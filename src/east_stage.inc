// Landmarks whose field art is part of the encounter, not a generic sign.
// Positions are in the same two-unit cells used by the source warps.
static void eastern_light(const Game *g) {
    full_daylight=false;
    bool cold=field_district==DIST_MT_NAVEL;
    bool moon=fukuhara_moon(g);
    light.fog=cold?0x132f57:moon?0x56172d:0x331d27;
    light.ambient=cold?0x101e38:moon?0x321126:0x291827;
    light.stone=cold?0xe2f5ff:moon?0xffb49c:0xffe2bd;
    light.actor=cold?0xe6f3ff:moon?0xffc8b9:0xffecd9;
    light.bounce=cold?0x243248:0x371c21;
    light.water=moon?0xfc60ae:0xa8ccde;
    light.reflection=moon?0x421754:0x151428;
}

// Keep the source ice holes unambiguously different from the two-way
// ladders. A broken rim, the blue inner wall and three fracture lines
// remain visible at a steep angle during a slide.
static void ice_break(float x,float z) {
    if(!visible(x,z,2.5f))return;
    float y=ground_y(x,z)+.044f;
    static const float r[]={.94f,.82f,.89f,.78f,.94f,.81f,.94f,.79f};
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Pt a=P(x+dx[i]*r[i],y,z+dz[i]*r[i]),b=P(x+dx[j]*r[j],y,z+dz[j]*r[j]);
        Pt u=P(x+dx[i]*r[i]*.83f,y+.069f,z+dz[i]*r[i]*.83f);
        Pt v=P(x+dx[j]*r[j]*.83f,y+.069f,z+dz[j]*r[j]*.83f);
        Pt l=P(x+dx[i]*r[i]*.62f,y+.018f,z+dz[i]*r[i]*.62f+.031f);
        Pt m=P(x+dx[j]*r[j]*.62f,y+.018f,z+dz[j]*r[j]*.62f+.031f);
        gradient(a,b,v,u,i&1?0x89bfde:0x9dd4ed,0xf0fcff);
        gradient(u,v,m,l,i<3?0x3a7da8:0x214b75,0x08162c);
        tri(l,m,P(x,y+.01f,z),0x09152a);
        if(i%3==0) {
            Pt p=P(a.x+.25f*dx[i]-.086f*dz[i],y,a.z+.25f*dz[i]+.086f*dx[i]);
            tri(a,P(a.x+.095f*dz[i],y,a.z-.095f*dx[i]),p,0x1e4160);
            tri(p,P(p.x+.04f*dz[i],y,p.z-.04f*dx[i]),
                P(p.x+.19f*dx[i]+.118f*dz[i],y,p.z+.19f*dz[i]-.118f*dx[i]),0x234866);
        }
    }
}

static void amber_seam(void) {
    float x=shore_x(FUKUHARA_B3F,8)+1,z=shore_z(FUKUHARA_B3F,5)+.81f;
    if(!visible(x,z,3.5f))return;
    float y=ground_y(x,z);
    for(int i=-1;i<=1;i++) {
        float h=i?.59f:.72f;
        float u=x+i*.82f;
        disc(u,y+.031f,z,.91f,.66f,0x54323c);
        gem(u,y,z,.91f,h,.67f,0x9f5744);
        gem(u-.105f,y+.23f,z+.021f,.77f,h,.63f,0xbe7650);
    }
    disc(x,y+.885f,z,.47f,.39f,0x54323c);
    if(game->blood_moon)return;
    float t=y+1.226f;
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Pt a=P(x+dx[i]*.445f,t,z+dz[i]*.327f),b=P(x+dx[j]*.445f,t,z+dz[j]*.327f);
        Pt c=P(x+dx[i]*.248f-.053f,t+.253f,z+dz[i]*.263f);
        Pt d=P(x+dx[j]*.248f-.053f,t+.253f,z+dz[j]*.263f);
        tri(a,b,P(x+.051f,t-.42f,z),i&1?0xd44d13:0x992f0b);
        gradient(c,d,b,a,0xffdf5c,i&1?0xff9e19:0xf2840d);
        tri(c,d,P(x-.043f,t+.39f,z),i==3?0xfffadb:0xffc82c);
    }
    float twinkle=wave_sin(clock_s*2.12f);
    if(twinkle>.62f)crystal_flash(x+.137f,t+.26f,z+.22f,(twinkle-.62f)*.62f);
}

// A frozen cascade on 2F and a shorter one on B1F. The opaque ledge curls
// back into the top of the wall. Each pendant has a separate silhouette.
static void ice_curtain(const IceFall *b) {
    float x=b->x,z=b->z,y=ground_y(x,z);
    if(!in_view(x+b->width*.5f,y+1.8f,z,b->width*.5f+1.6f))return;
    float left=x-.18f,front=z+.38f,lift=y+3.43f;
    for(int i=0;i<b->width*2;i++) {
        unsigned v=seed(b->x+i,b->z);
        float right=x+(i+1)*.5f+.019f*(int)(v&7);
        float lip=z+.36f+.041f*((v>>4)&7);
        float h=y+3.36f+.038f*((v>>7)&7);
        Pt a=P(left,lift,front),c=P(right,h,lip);
        Pt d=P(left,lift-.31f,front+.07f),e=P(right,h-.31f,lip+.07f);
        gradient(a,c,P(right,h+.17f,z-.88f),P(left,lift+.17f,z-.88f),0xf2ffff,0x62b2d4);
        gradient(a,c,e,d,0xecfcff,0x7bd6f5);
        float middle=(left+right)*.5f;
        float drop=.74f+.11f*((v>>11)&15)+.24f*wave_sin(1.64f*i);
        Pt ridge=P(middle,(h+lift)*.5f-.58f,(front+lip)*.5f+.215f);
        Pt low=P(middle+.02f*(int)((v>>16)&3),h-drop,(front+lip)*.5f+.21f);
        tri(d,e,ridge,0xb2ecff);
        tri(d,ridge,low,i&1?0x4ca7e2:0x5bb9ee);
        tri(ridge,e,low,i&1?0xcbffff:0x91e5ff);
        gradient(d,e,P(right,h-.68f,z-.42f),P(left,lift-.68f,z-.42f),
                 0x65b9ed,0x234376);
        float blink=wave_sin(clock_s*2.38f+i*1.87f);
        if(blink>.94f && i%3==0)crystal_flash(low.x,low.y,low.z+.02f,(blink-.94f)*2.13f);
        left=right;front=lip;lift=h;
    }
}

// Each shaft keeps hard edges between its six facets. One bright face
// catches the travelling highlight, then the light passes to the next tip.
static void ice_shard(float x,float y,float z,float r,float h,float lean_x,float lean_z,float time) {
    static const float ring[6][2]={{1,0},{.5f,.866f},{-.5f,.866f},{-1,0},{-.5f,-.866f},{.5f,-.866f}};
    static const Color face_ink[]={0x23bcee,0x8cf9ff,0x367ce2,0x4ed7ff,0xb2ffff,0x1373d5};
    Pt root[6],neck[6];
    for(int i=0;i<6;i++) {
        float u=ring[i][0]*r,v=ring[i][1]*r;
        root[i]=P(x+u,y,z+v);
        neck[i]=P(x+.83f*u+.78f*lean_x,y+h*(i==1?.705f:.77f),z+.83f*v+.78f*lean_z);
    }
    Pt peak=P(x+lean_x,y+h,z+lean_z);
    float gleam=wave_sin(time);
    for(int i=0;i<6;i++) {
        int j=(i+1)%6;
        Color c=color_mix(face_ink[i],0xe5ffff,(int)(31+30*gleam));
        gradient(neck[i],neck[j],root[j],root[i],c,
                 color_mix(i%2?0x2750a8:0x143479,c,i==1?120:51));
        if(count>BATCH-3)submit();
        face(count,count+1,count+2);
        vertex(neck[i],c);
        vertex(neck[j],color_mix(c,0xffffff,100));
        vertex(peak,i%3?0xfaffff:0x68e9ff);
    }
    if(gleam>.68f)crystal_flash(peak.x+sn*.038f,peak.y+.012f,peak.z+cs*.038f,(gleam-.68f)*.71f);
}

static void ice_cluster(const IceBed *bed) {
    // Offsets originate in the fractured seam, not at the floor of
    // individual tiles. Even the small 2F bed has a clear centre spike.
    static const float shards[][6]={
        {-.13f,-.22f,.68f,3.64f,-.39f,-.28f},
        { .64f, .13f,.51f,2.54f, .83f,-.08f},
        {-.71f, .17f,.52f,2.17f,-.94f, .17f},
        { .26f, .43f,.44f,1.96f, .18f,1.03f},
        { .64f,-.62f,.35f,2.33f, .46f,-.6f},
        {-.69f,-.55f,.39f,1.72f,-.71f,-.7f},
        {-.52f, .60f,.31f,1.27f,-.25f, .83f},
        { .79f, .61f,.23f,1.12f, .66f, .45f}};
    float x=bed->x,z=bed->z,y=ground_y(x,z);
    if(!in_view(x,y+1.6f,z,3.8f))return;
    float w=bed->cells==7?1.24f:1.f;
    for(int i=0;i<8;i++) {
        const float *s=shards[i];
        ice_shard(x+w*s[0],y+.09f,z+w*s[1],w*s[2],s[3]+.13f*(w-1),
                  s[4]*w,s[5]*w,clock_s*2.34f+i*2.39f);
    }
}

static void sky_point(Pt p,Color c,int alpha);
static void light_pool(float x,float y,float z,float r,int power,bool floor,Color hot,Color rim) {
    if(count>BATCH-9 || index_count>6*BATCH-24)submit();
    int k=count;
    sky_point(P(x,y,z),hot,power);
    for(int i=0;i<8;i++) {
        float u=dx[i]*r,v=dz[i]*r;
        Pt p=floor?P(x+u,y,z+v):P(x+cs*u-st*sn*v,y+ct*v,z-sn*u-st*cs*v);
        sky_point(p,rim,0);
        face(k,k+i+1,k+1+((i+1)&7));
    }
}

// A row of lamps spans multiple batches. Set the blend mode before
// light_pool can flush even the first batch of translucent vertices.
static void begin_pools(void) {
    assert(!count);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}
static void end_pools(void) {
    submit();
    rdpq_mode_blender(0);
    rdpq_mode_zbuf(true,true);
}

static void ice_aura(float x,float y,float z,float r,int power,bool floor) {
    light_pool(x,y,z,r,power,floor,0xa2ffff,0x25dafa);
}

// The scene's alpha channel carries fog until the end of the opaque pass.
// The two light pools use real depth and do not paint over the player.
static void ice_bloom(void) {
    begin_pools();
    for(unsigned i=0;i<sizeof(ice_beds)/sizeof(ice_beds[0]);i++) {
        const IceBed *b=ice_beds+i;
        if(b->area!=game->area)continue;
        float x=b->x,z=b->z,y=ground_y(x,z);
        if(!in_view(x,y+1.65f,z,5))continue;
        float dx=x-game->x,dz=z-game->z;
        float k=1-ease(dx*dx+dz*dz,100,380);
        if(k<=0)continue;
        float pulse=.5f+.5f*wave_sin(clock_s*2.34f+i);
        int alpha=(int)(k*(105+51*pulse));
        ice_aura(x,y+.052f,z,4.82f+pulse*.4f,alpha,true);
        ice_aura(x+sn*ct*.98f,y+1.87f+st*.98f,z+cs*ct*.98f,3.3f+pulse*.46f,alpha/2,false);
        ice_aura(x-.37f+sn*ct*.41f,y+3.38f+st*.41f,z-.3f+cs*ct*.41f,1.27f,alpha*2/3,false);
    }
    end_pools();
}

// Only scratch the ice currently behind the two planted shoes. Reject
// each streak at the same boundary as the reflection so none reaches rock.
static void glide_powder(void) {
    if(!ice_moving(game) || !game->ice_balance)return;
    float dx=game->ice.dx,dz=game->ice.dz;
    float y=field_height(game->x,game->z)+.032f;
    for(int i=-1;i<=1;i+=2) {
        float u=.16f*i;
        float x=game->x+u*dz,z=game->z-u*dx;
        for(int j=0;j<4;j++) {
            float k=clock_s*3.64f+.25f*j+.066f*i;
            k-=floorf(k);
            float d=.12f+k*2.56f,w=.16f*i*k;
            float a=x-dx*d+dz*w,b=z-dz*d-dx*w;
            if(shore_base(game->area,a,b)!='I' ||
               shore_base(game->area,a+.47f*dx,b+.47f*dz)!='I')continue;
            float r=(1-k)*.059f*game->ice_balance;
            tri(P(a+.47f*dx,y,b+.47f*dz),P(a+dz*r,y,b-dx*r),
                P(a-dz*r,y,b+dx*r),j&1?0xc2eaff:0xf0ffff);
            if(k<.52f) {
                float surge=k*(.52f-k)*3.1f;
                float t=a+.48f*w*dz,v=b-.48f*w*dx;
                tri(P(t,y+surge+r,v),P(t+r*cs,y+surge-r,v-r*sn),
                    P(t-r*cs,y+surge,v+r*sn),0xedffff);
            }
        }
    }
}

// A dome with paired eye sockets is embedded in the exposed face of
// the limestone. The surrounding chips pick up light from the seam.
static void shell_relief(const BuriedShell *b) {
    float x=b->x,d=b->side,z=b->z+d;
    if((eye_z-z)*d<0 || !visible(x,z,1.94f))return;
    float u=x-game->x,v=z-game->z;
    if(u*u+v*v>16*16)return;
    float y=ground_y(x,z)+1.25f;
    float k=(b->x==41 && b->z==15)?1.f:.85f;
    Color ochre=red_moon?0xe7863c:0xdfa95c;
    Color umber=red_moon?0x982520:0x75422e;
    Color lip=red_moon?0xffb957:0xffdca0;
    Pt rim[8],brow[8];
    for(int i=0;i<8;i++) {
        rim[i]=P(x+.896f*k*dx[i],y+.692f*k*dz[i],z-.27f*d);
        brow[i]=P(x+.678f*k*dx[i],y+.5f*k*dz[i],z+.157f*d);
    }
    Pt crown=P(x-.072f,y+.083f,z+.42f*d);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        int l=(int)(195+55*dz[i]);
        gradient(brow[i],brow[j],rim[j],rim[i],shade(ochre,l),shade(umber,l));
        if(count>BATCH-3)submit();
        face(count,count+1,count+2);
        vertex(brow[i],shade(ochre,l));
        vertex(brow[j],shade(ochre,l));
        vertex(crown,lip);
    }
    for(int s=-1;s<=1;s+=2) {
        float a=x+s*.269f*k,h=y+.042f,z1=z+.372f*d;
        Pt top=P(a,h+.115f*k,z1),bot=P(a,h-.107f*k,z1);
        quad(top,P(a+s*.078f*k,h,z1-.023f*d),bot,P(a-s*.079f*k,h,z1+.041f*d),0x372328);
        for(int i=0;i<2;i++) {
            float n=x+s*(.133f+i*.237f)*k;
            tri(P(n-.089f*k,y-.341f*k,z+.203f*d),P(n+.095f*k,y-.337f*k,z+.206f*d),
                P(n+s*.042f*k,y-(.644f-i*.076f)*k,z+.184f*d),i?ochre:lip);
        }
    }
}

// Let loose leaves catch the upward current around the party before
// the flash, and draw them inward on the return to the present.
static void time_current(void) {
    if(game->portal<=.01f || (game->area!=FUKUHARA_2F && game->area!=FUKUHARA_2F_PAST))return;
    float x=game->x,z=game->z,y=field_height(x,z);
    float p=sqrtf(game->portal),fade=ease(p,.02f,.34f)*(1-ease(p,.72f,1.f));
    bool back=game->area==FUKUHARA_2F_PAST;
    for(int i=0;i<18;i++) {
        float t=p*1.4f+i*.457f;
        t-=floorf(t);
        float a=i*2.4f+clock_s*(back?-5.3f:5.3f);
        float r=(1.1f+.36f*sinf(a*.5f))*(back?1.21f-.67f*p:.62f+.6f*p);
        float h=y+.21f+(back?1-t:t)*2.33f;
        float u=x+r*cosf(a),v=z+r*sinf(a);
        float w=fade*(.05f+.13f*wave_sin(3.14159f*t));
        if(i%3==0)crystal_flash(u,h,v,w);
        else {
            Pt l=P(u-w*sinf(a),h+w*.72f,v+w*cosf(a));
            Pt b=P(u+w*sinf(a),h-w*.73f,v-w*cosf(a));
            tri(l,P(u+w*.57f,h+.3f*w,v),b,0xedff7a);
            tri(b,P(u-w*.57f,h-.3f*w,v),l,0x72eda2);
        }
    }
}

static void east_landmarks(void) {
    int area=game->area;
    if(!eastern_cavern() && area!=NAVEL && area!=FUKUHARA &&
       area!=ROUTE56_EAST && area!=FUKUHARA_PAST)return;
    y_base=0;
    submit();light_ink(0xfff9ff,0x110e22);light_solid();
    for(int i=1;i<=shores[area].exits;i++) {
        const ShoreWarp *w=shore_exit(area,i);
        if(w->side=='l')crystal_ladder(i,cavern_ladder_up(area,i));
        else if(w->side=='S' && eastern_cavern())cavern_exit(area,i);
        else if(w->side=='u' && area==NAVEL_2F)ice_break(shore_x(area,w->x),shore_z(area,w->z));
        else if(w->side=='D' && (w->to==shores[NAVEL_1F].map || w->to==shores[NAVEL_2F].map ||
                w->to==shores[FUKUHARA_1F].map || w->to==shores[FUKUHARA_2F].map ||
                w->to==shores[FUKUHARA_TUNNEL].map || w->to==shores[FUKUHARA_2F_PAST].map))
            crystal_passage(i,false);
    }
    if(field_district==DIST_MT_NAVEL) {
        glide_powder();
        for(unsigned i=0;i<sizeof(ice_falls)/sizeof(ice_falls[0]);i++)
            if(area==ice_falls[i].area)ice_curtain(ice_falls+i);
        for(unsigned i=0;i<sizeof(ice_beds)/sizeof(ice_beds[0]);i++)
            if(area==ice_beds[i].area)ice_cluster(ice_beds+i);
    }
    if(field_district==DIST_FUKUHARA_CAVE) {
        for(unsigned i=0;i<sizeof(buried_shells)/sizeof(*buried_shells);i++)
            if(buried_shells[i].area==area)shell_relief(buried_shells+i);
    }
    time_current();
    if(area==FUKUHARA_B3F)amber_seam();
    submit();light_ink(light.stone,light.ambient);
}
