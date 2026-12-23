// The second terrain bank is free for the whole dive. Reuse a small set
// of native vertex runs, including the outer basalt ring. Each clump has
// a different rigid transform. Only the kelp tips move between frames.
enum {
    CORAL_NONE, ROCK_A, ROCK_B, ROCK_C, ROCK_D,
    FAN_PINK, FAN_GOLD, HIGH_PINK, HIGH_GOLD,
    GRASS_A, GRASS_B, GRASS_C, GRASS_D, SPONGE, CORAL_SHAPES,
    REEF_PIECES=17*17+64
};
typedef struct {
    T3DVertPacked v[32] __attribute__((aligned(16)));
    int n;
} GardenMesh;
typedef struct {
    float x,y,z;
    uint8_t stone,growth;
} ReefFeature;
typedef struct {
    uint32_t magic,area;
    int size;
    GardenMesh shape[CORAL_SHAPES];
    ReefFeature feature[REEF_PIECES];
    T3DMat4FP pose[REEF_PIECES] __attribute__((aligned(16)));
} Garden;
_Static_assert(sizeof(Garden)<=73728,"garden cache");

static inline Pt garden_point(float u,float y,float v) {
    return P(origin_x+u,y,origin_z+v);
}
static void frond(GardenMesh *mesh,Pt a,Pt b,Pt c,Pt d,Color light_tip,Color root) {
    assert(mesh->n<16);
    quad_vertices(mesh->v+mesh->n*2,0,0,1,1,a,b,c,d,light_tip,root);
    mesh->n++;
}
static void reef_boulder(GardenMesh *mesh,unsigned n) {
    Pt a[6],b[6];
    for(int i=0;i<6;i++) {
        float t=i*1.04719755f+(n&63)*.05f;
        float u=1.45f*cosf(t),v=1.45f*sinf(t);
        float radius=.57f+.038f*((n>>(i*3))&7);
        float top=.84f-.034f*((n>>(3*i+5))&7);
        a[i]=garden_point(u*radius,top,v*radius);
        b[i]=garden_point(u,-1.27f,v);
    }
    for(int i=0;i<6;i++) {
        int j=(i+1)%6;
        quad_vertices(mesh->v+2*i,(i&1)*13,1,18,30,a[i],a[j],b[j],b[i],
                      i&1?0x94bfae:0x6caaa8,0x1e456a);
    }
    quad_vertices(mesh->v+12,1,1,28,16,a[0],a[1],a[2],a[3],0x83dbc1,0x62baab);
    quad_vertices(mesh->v+14,1,15,28,15,a[3],a[4],a[5],a[0],0x62baab,0x83dbc1);
    mesh->n=8;
}

static void sea_kelp(GardenMesh *mesh,float t,int phase) {
    float drift=wave_sin(t*1.83f+phase*1.617f);
    mesh->n=0;
    for(int i=0;i<4;i++) {
        int j=(phase+3*i)&7;
        float u=dx[j],v=dz[j],w=.17f;
        float height=.64f+.14f*i;
        Pt l=garden_point(-v*w*.27f,0,u*w*.27f),r=garden_point(v*w*.27f,0,-u*w*.27f);
        float a=u*height*.25f+drift*.078f,b=v*height*.25f;
        Pt left=garden_point(a-v*w*.54f,.54f*height,b+u*w*.54f);
        Pt right=garden_point(a+v*w*.54f,.54f*height,b-u*w*.54f);
        Pt tip=garden_point(a+u*.14f+.156f*drift,height,b+v*.14f);
        frond(mesh,left,right,r,l,0x4cc694,0x0f524a);
        frond(mesh,tip,tip,right,left,i&1?0xacf578:0x57e2ac,0x46ba8f);
    }
    data_cache_hit_writeback(mesh->v,mesh->n*64);
}

static void fan_coral(GardenMesh *mesh,bool pink,bool high) {
    Color stem=pink?0xe43463:0xe35422,edge=pink?0xff9bac:0xffce60;
    float y=high?.61f:.05f;
    mesh->n=0;
    for(int i=-2;i<=2;i++) {
        float u=.271f*i,h=y+1.2f-.159f*abs(i);
        float v=.071f*i*i;
        Color a=i&1?shade(edge,208):edge;
        frond(mesh,garden_point(u-.061f,h,v),garden_point(u+.061f,h,v),
              garden_point(.15f,y,-.063f),garden_point(-.15f,y,.063f),a,stem);
        for(int k=-1;k<=1;k+=2) {
            float p=u+k*.16f,q=v+k*.131f;
            frond(mesh,garden_point(p-.036f,h+.281f,q),garden_point(p+.036f,h+.281f,q),
                  garden_point(u+.061f,h-.051f,v),garden_point(u-.061f,h-.051f,v),0xffebc3,a);
        }
    }
}

static void reef_sponges(GardenMesh *mesh) {
    mesh->n=0;
    for(int j=0;j<2;j++) {
        Pt rim[4],inner[4],foot[4];
        float u=j?.193f:-.193f,v=.165f*j,y=j?.94f:.73f;
        for(int k=0;k<4;k++) {
            float x=dx[k*2]*.31f,z=dz[k*2]*.31f;
            rim[k]=garden_point(u+x,y,v+z);
            inner[k]=garden_point(u+x*.56f,y-.01f,v+z*.56f);
            foot[k]=garden_point(u*.87f+x*.6f,0,v+z*.63f);
        }
        for(int k=0;k<4;k++) {
            int l=(k+1)&3;
            frond(mesh,rim[k],rim[l],foot[l],foot[k],k&1?0xea85be:0xb070be,0x4c286f);
            frond(mesh,rim[k],rim[l],inner[l],inner[k],0xffd8ba,0xac4c92);
        }
    }
}

static void reef_place(Garden *garden,float x,float y,float z,float size,float h,
                       int angle,unsigned rock,unsigned growth) {
    assert(garden->size<REEF_PIECES);
    int k=garden->size++;
    garden->feature[k]=(ReefFeature){x,y,z,rock,growth};
    T3DMat4FP *rot=garden->pose+k;
    t3d_mat4fp_identity(rot);
    t3d_mat4fp_set_float(rot,0,0,size*dx[angle]);
    t3d_mat4fp_set_float(rot,0,2,size*dz[angle]);
    t3d_mat4fp_set_float(rot,2,0,-size*dz[angle]);
    t3d_mat4fp_set_float(rot,2,2,size*dx[angle]);
    t3d_mat4fp_set_float(rot,1,1,h);
    t3d_mat4fp_set_pos(rot,(float[]){x*SCALE,y*SCALE,z*SCALE});
}
static void plant_reef(Garden *garden,unsigned area) {
    garden->size=0;
    garden->area=area;
    garden->magic=0x4957464e;
    for(int j=0;j<4;j++) {
        reef_boulder(garden->shape+ROCK_A+j,seed(j,442));
        fan_coral(garden->shape+FAN_PINK+j,!(j&1),j>1);
    }
    reef_sponges(garden->shape+SPONGE);
    for(int j=0;j<32;j++) {
        float a=.19634954f*j;
        unsigned n=seed(j,294);
        float r=40.7f+.18f*(n&7),u=sinf(a),v=cosf(a);
        reef_place(garden,r*u,-16.5f,r*v,3.64f,16.5f+.34f*((n>>7)&31),
                   (n>>4)&7,ROCK_A+(n&3),0);
        reef_place(garden,(r-2.85f)*u,-15,(r-2.85f)*v,1.89f,5.3f+.51f*((n>>5)&15),
                   n&7,ROCK_A+((n>>4)&3),0);
    }
    for(int j=-8;j<=8;j++)for(int i=-8;i<=8;i++) {
        ReefPatch patch=reef_patch(area,i,j);
        float u=patch.x,v=patch.z;
        if(u*u+v*v>36*36)continue;
        unsigned n=patch.variation;
        int rock=reef_rock(patch)?ROCK_A+((n>>8)&3):0,growth=0;
        if(reef_fan(patch))growth=(rock?HIGH_PINK:FAN_PINK)+((n>>6)&1);
        else if((n&3)==2 || (n&7)==3)growth=GRASS_A+((n>>5)&3);
        else if((n&7)==4)growth=SPONGE;
        if(!rock && !growth)continue;
        reef_place(garden,u,reef_bottom(u,v)-.29f,v,patch.size,patch.size,(n>>17)&7,rock,growth);
    }
    data_cache_hit_writeback(garden->shape,sizeof(garden->shape));
    data_cache_hit_writeback(garden->pose,garden->size*sizeof(T3DMat4FP));
}
static inline void reef_draw(const Garden *garden,int slot,int shape) {
    const GardenMesh *p=garden->shape+shape;
    t3d_matrix_set(garden->pose+slot,true);
    t3d_vert_load(p->v,0,p->n*4);
    t3d_quad_draw_unindexed(0,p->n);
    t3d_tri_sync();
}
static void sea_garden(const Mount *m) {
    Garden *garden=overworld_borrow(1,sizeof(Garden));
    if(resident_ride!=RIDE_DIVE || garden->magic!=0x4957464e || garden->area!=(unsigned)game->area)
        plant_reef(garden,game->area);
    float s=origin_x-m->x,t=origin_z-m->z;
    ReefSand *sand=overworld_borrow(0,sizeof(ReefSand));
    t3d_matrix_push(&sand->shift);
    t3d_matrix_push_pos(1);
    light_texture(true);
    light_ink(light.stone,light.ambient);
    rdpq_mode_filter(FILTER_BILINEAR);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    atlas_upload(BASALT,NULL);
    uint16_t near[REEF_PIECES];
    int n=0;
    for(int k=0;k<garden->size;k++) {
        const ReefFeature *p=garden->feature+k;
        float x=s+p->x,z=t+p->z;
        if(k<64) {
            if(air_visible(x,-7,z,9,35))reef_draw(garden,k,p->stone);
            continue;
        }
        if(!air_visible(x,p->y+1,z,3.1f,29))continue;
        float range=(x-eye_x)*(x-eye_x)+(z-eye_z)*(z-eye_z);
        if(range<6)continue;
        if(p->stone)reef_draw(garden,k,p->stone);
        if(p->growth && range<22*22)near[n++]=k;
    }
    travel_solid();
    light_ink(light.stars>110?0x8879a4:0xefd9dc,light.stars>110?0x061430:0x032035);
    for(int j=0;j<4;j++)sea_kelp(garden->shape+GRASS_A+j,m->clock,j);
    for(int j=0;j<n;j++) {
        int k=near[j];
        reef_draw(garden,k,garden->feature[k].growth);
    }
    t3d_matrix_pop(2);
}
