// The land and open sea have already filled Z. The uncovered pixels
// inside the banks can see a small, inverted scene below the water.
// The pond pass then blends over it and writes the real surface depth.
// This needs neither a second framebuffer nor a readback.
static bool reflected_in_pond(float x,float height,float z) {
    // Trace a ray from the virtual point to the eye, stopping at y=0.
    float t=height/(eye_y+height);
    float u=x+(eye_x-x)*t,v=z+(eye_z-z)*t;
    return in_view(u,0,v,1.5f) && ground_at(u,v)=='p' &&
        crystal_level(u,v)<.01f;
}

static void pond_ledge(int x,int z,int sx,int sz,float rise) {
    Pt p=crest(x,z),q=crest(x+sx,z+sz);
    p.y=-fmaxf(p.y,rise);
    q.y=-fmaxf(q.y,rise);
    p.x+=.13f*wave_sin(clock_s*1.5f+x+z);
    q.x+=.13f*wave_sin(clock_s*1.5f+x+sx+z+sz);
    gradient(P(x,-.01f,z),P(x+sx,-.01f,z+sz),q,p,0x745742,0x59463c);
    gradient(p,q,P(q.x,q.y-.16f,q.z),P(p.x,p.y-.16f,p.z),0x4b6a32,0x82ac48);
}

static void pond_bank(void) {
    if(field_district==DIST_TANGELO) {
        for(int i=68;i<76;i+=2)pond_ledge(i,124,2,0,1.47f);
        // Planks and a shaded eave on the west bank.
        for(int i=0;i<4;i++)
            gradient(P(67.86f,-i*.72f,123),P(67.86f,-i*.72f,129),
                     P(67.86f,-(i+1)*.72f,129),P(67.86f,-(i+1)*.72f,123),
                     0xcf937d,0x946e63);
        quad(P(68.19f,-2.92f,122),P(68.19f,-2.92f,129),P(67.24f,-4.2f,129),P(67.24f,-4.2f,122),0x235068);
    } else if(field_district==DIST_MIKAN) {
        for(int i=0;i<2;i++)pond_ledge(72,36+2*i,0,2,1.1f);
        for(int i=0;i<4;i++) {
            float x=72.44f+2*i;
            gradient(P(x,-.1f,40),P(x+.26f,-.1f,40),P(x+.26f,-1.28f,40),P(x,-1.28f,40),0x805438,0xb67d51);
        }
        gradient(P(72,-.69f,40),P(80,-.69f,40),P(80,-.9f,40),P(72,-.9f,40),0x864928,0xb17f4e);
        gradient(P(72,-1.24f,41),P(80,-1.24f,41),P(80,-4,41),P(72,-4,41),0xaa8349,0xb26a48);
        gradient(P(71,-4,40),P(81,-4,40),P(81,-6,42),P(71,-6,42),0x6d1532,0xac3531);
    }
    // Millsweet reflects the actual shoulders in camp_reflected_bank().
}

static void pond_palm(Palm *p) {
    unsigned h=p->seed;
    float k=.85f+.041f*(h%9),x=p->x,y=p->y,z=p->z;
    float u=x+((int)(h>>8&31)-15)*.045f,v=z+((int)(h>>14&31)-15)*.038f;
    float top=y+4.13f*k;
    float a=.205f*cs,b=-.205f*sn;
    gradient(P(x-a,y,z-b),P(x+a,y,z+b),P(u+a,top,v+b),P(u-a,top,v-b),0x714940,0x35494c);
    float sw=.12f*wave_sin(clock_s*2+x);
    for(int i=0;i<8;i++) {
        float w=(i&1?2.02f:2.6f)*k,ux=dx[i],uz=dz[i];
        float lift=(i&1?1.12f:.47f)*k;
        float mx=u+ux*w*.52f,mz=v+uz*w*.52f,hi=top+lift+sw;
        Pt l=P(mx+.49f*uz,hi,mz-.49f*ux),r=P(mx-.49f*uz,hi-.31f,mz+.49f*ux);
        Pt tip=P(u+ux*w,top+lift-.69f*w+sw,v+uz*w);
        Color leaf=i&1?0x36773a:0x25542f;
        tri(P(u,top,v),l,r,leaf);
        tri(l,r,tip,shade(leaf,206));
    }
}

static void pond_woods(int x,int z,int width,Palm **canes,unsigned clusters) {
    // Reuse the same cached world vertices and index strips as the
    // upright trees. The reflection matrix supplies the inversion.
    Tree *reflected[6];
    int n=0;
    for(int i=wood_row[z-15];i<wood_row[z+15] && n<6;i++) {
        Tree *t=trees+i;
        if(fabsf(t->x-x)<=width && reflected_in_pond(t->x,t->y+3.9f*t->k,t->z))
            reflected[n++]=t;
    }
    if(!n && !clusters)return;
    light_texture(true);
    light_ink(light.leaf,light.leaf_shade);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    for(unsigned grove=GROVE_WOOD;grove<=GROVE_BLUSH;grove++) {
        bool ready=grove==GROVE_BAMBOO && clusters;
        if(ready) {
            wood_material(grove);
            for(unsigned i=0;i<clusters;i++) {
                Palm *p=canes[i];
                T3DVertPacked *v=scene_actor_vertices(32);
                bake_canes(v,p->x,p->y,p->z,.91f+.034f*(p->seed%8),p->seed,(p->seed>>11)&1);
                data_cache_hit_writeback(v,sizeof(*v)*16);
                wood_geometry(v,grove);
            }
        }
        for(int i=0;i<n;i++) {
            Tree *t=reflected[i];
            if(t->grove!=grove)continue;
            if(!ready) {wood_material(grove);ready=true;}
            wood_geometry(tree_mesh(t),grove);
        }
    }
    atlas_end();
    rdpq_mode_alphacompare(0);
}

static void pond_figure(void) {
    // Share the actual low-detail character mesh and pose. A slight
    // shear lets the image drift at the head while the feet stay put.
    float x=game->x,z=game->z,y=player_height(game),dir=game->facing;
    int role=ACT_ORANGE;
    FieldStance stance=STANCE_GROUND;
    if(game->sailing || game->costume!=ACT_ORANGE || game->mount.kind ||
       (!reflected_in_pond(x,y+.86f,z) && !reflected_in_pond(x,y+1.71f,z))) {
        if(field_district!=DIST_MANDARIN)return;
        x=109.5f;z=51.5f;y=field_height(x,z);dir=0;
        if(!reflected_in_pond(x,y+1.37f,z))return;
        role=ACT_FISHER;stance=STANCE_ANGLE;
    }
    actors_begin_reflection();
    actor_draw_step(game,role,x-origin_x,y,z-origin_z,dir,false,true,true,0,stance);
}

static bool pond_mirror(void) {
    bool camp=field_district==DIST_MANDARIN;
    float x=camp?105:field_district==DIST_MIKAN?76:72;
    float z=camp?51:field_district==DIST_MIKAN?38:126;
    if(eye_y<=0 || !in_view(x,0,z,camp?20:5))return false;
    atlas_end();
    light_ink(light.stone,light.ambient);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    // A continuous sky replaces the horizon edge under a steep camera.
    // It sits behind the tallest reflected geometry.
    float w=camp?44:24;
    gradient(P(x-w,-12,z-w),P(x+w,-12,z-w),P(x+w,-12,z+w),P(x-w,-12,z+w),
             0x85bfdc,0xb9e0e8);
    pond_bank();
    submit();
    static T3DMat4FP flip;
    T3DMat4 m={.m={{1,0,0,0},{.037f*wave_sin(clock_s*2.46f),-1,.029f*wave_sin(clock_s*1.92f),0},
                    {0,0,1,0},{0,0,0,1}}};
    t3d_mat4_to_fixed_3x4(&flip,&m);
    data_cache_hit_writeback(&flip,sizeof(flip));
    t3d_matrix_push(&flip);
    Palm *canes[6];
    unsigned count=0,clusters=0;
    for(unsigned i=0;i<palm_count && count<6;i++) {
        Palm *p=&palms[i];
        if(fabsf(p->x-x)>(camp?28:15) || fabsf(p->z-z)>18)continue;
        if(!reflected_in_pond(p->x,p->y+4,p->z) && !reflected_in_pond(p->x,p->y+1.4f,p->z))continue;
        if(p->grove==GROVE_BAMBOO)canes[clusters++]=p;
        else pond_palm(p);
        count++;
    }
    submit();
    pond_woods(x,z,camp?28:15,canes,clusters);
    pond_figure();
    t3d_matrix_pop(1);
    return true;
}

static void pond_circles(void) {
    static const uint8_t patches[][2]={{94,48},{101,53},{106,47},{110,57},
        {116,51},{100,58},{113,46},{90,43},{74,38},{78,38},{70,126},{74,126}};
    bool camp=field_district==DIST_MANDARIN;
    int start=camp?0:field_district==DIST_MIKAN?8:10;
    for(int i=start;i<start+(camp?8:2);i++) {
        float x=patches[i][0],z=patches[i][1];
        float t=clock_s*.28f+i*.38197f;
        float k=(t-(int)t)*2.4f;
        if(k>1 || !in_view(x,0,z,1.4f))continue;
        float w=.059f*(1-k);
        ripple(x,z,.12f+.97f*k,w,0xc5f7e4,0x22);
        if(k>.2f)ripple(x,z,k-.11f,w*.55f,0xacf3e9,0x49);
    }
}
