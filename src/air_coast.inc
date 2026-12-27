// Low-poly counterparts of the field shelves and Sunburst street furniture.
// Roots and counters are placed on the baked flight mesh, independent of
// which field district is resident when the player takes off.
#pragma GCC push_options
#pragma GCC optimize ("Os")
enum { AIR_ROCK=1, AIR_CROWN, AIR_AWNING, AIR_CRATES, AIR_CASKS, AIR_RAIL, AIR_ICE, AIR_SNOW };
static void air_shelf(Pt root,int n,float w,float h,unsigned pick,bool close,bool ice) {
    float u=dx[n],v=dz[n];
    Pt toe[4],edge[4],back[4];
    for(int i=0;i<4;i++) {
        float s=(float[]){-1,-.39f,.23f,1}[i];
        float t=(i==0 || i==3)?-1.82f:.026f*((pick>>(i*3))&7);
        float a=root.x+s*w*v,b=root.z-s*w*u;
        toe[i]=P(a+t*u,root.y-.39f,b+t*v);
        float r=h*(.85f+.034f*((pick>>(i*5))&7)-.29f*fabsf(s));
        float j=t-.31f;
        edge[i]=P(a+j*u,root.y+r,b+j*v);
        back[i]=P(a-2.5f*u,root.y+r-1.63f,b-2.5f*v);
    }
    for(int i=0;i<3;i++) {
        Color sun=ice?(Color[]){0x96ccfa,0xdbffff,0xabd8ff}[i]:(Color[]){0xd9c1b4,0xfff2dd,0xdacfc9}[i];
        rock_course(root,edge[i],edge[i+1],toe[i+1],toe[i],sun,shade(sun,165),n);
        if(ice)tex(14,7,3,25,16,back[i],back[i+1],edge[i+1],edge[i],0xbcdeff,0xf8ffff);
        else rock_course(root,back[i],back[i+1],edge[i+1],edge[i],0xc8b391,0xf8edb8,n);
    }
    if(close && ice)frost_fringe(edge[1],edge[2],n,pick,1.39f);
    else if(close) {
        hanging_patch(edge[1],edge[2],n,pick,fminf(.64f*h,1.86f),false);
        cliff_growth(edge[1],n,.92f,pick,false);
    }
}

static void air_stall(float x,float y,float z,int shop,bool close) {
    float l=x-1.846f,r=x+1.846f,b=z-1.884f,f=z+1.884f;
    if(shop<4)yard_canopy(l,r,b,f,y,z-2,AWNING);
    else {
        tex(AWNING,40,0,16,16,P(l,y+3.21f,b),P(r,y+3.21f,b),
            P(r,y+2.81f,f),P(l,y+2.81f,f),0x975333,0xf8bf76);
        for(int i=0;i<8;i++) {
            float a=l+.4615f*i,d=a+.4615f;
            Color ink=i&1?0xfff1d7:0x479bff;
            gradient(P(a,y+2.81f,f),P(d,y+2.81f,f),P(d,y+2.32f,f),P(a,y+2.32f,f),ink,shade(ink,210));
        }
    }
    // Provide silhouettes from the sides too. Posts use a single sliver
    // of timber with its width facing the viewer.
    for(int i=0;i<4;i++) {
        float u=(i&1)?r-.19f:l+.19f,v=(i&2)?f-.38f:b+.29f;
        float a=cs*.119f,d=-sn*.119f;
        tex(WOOD,0,0,6,32,P(u-a,y+2.6f,v-d),P(u+a,y+2.6f,v+d),
            P(u+a,y-.18f,v+d),P(u-a,y-.18f,v-d),0xf7cf9a,0x9d7159);
    }
    box(x-1.72f,y-.2f,z-1.68f,3.44f,1.08f,3.24f,0xb47542);
    if(!close)return;
    Color cloth=(Color[]){0x456299,0x28997a,0x409cd9,0xaa5498,0xca6d37,0x30588d}[shop];
    tex(AWNING,57,0,6,2,P(l,y+.913f,z+.53f),P(r,y+.913f,z+.53f),
        P(r,y+.913f,f-.22f),P(l,y+.913f,f-.22f),cloth,shade(cloth,199));
    for(int i=0;i<3;i++) {
        float u=x+i-1.f;
        Color fruit=(Color[]){0x62daf9,0xffc553,0x9cde62}[i];
        tex(AWNING,48,16,16,16,P(u-.41f,y+1.34f,z+.94f),P(u+.41f,y+1.34f,z+.94f),
            P(u+.41f,y+.94f,z+1.51f),P(u-.41f,y+.94f,z+1.51f),fruit,shade(fruit,196));
    }
}

static void air_landmark(float x,float z,const AirProp *p) {
    x+=p->x*.125f;z+=p->z*.125f;
    float y=p->y/16.f;
    float xx=x-eye_x,zz=z-eye_z,r2=xx*xx+zz*zz;
    bool close=r2<36*36;
    unsigned pick=seed(p->x+17*p->style,p->z+31*p->w);
    if(p->style==AIR_ROCK || p->style==AIR_ICE) {
        if(!air_visible(x,y+2,z,5.32f,63))return;
        air_shelf(P(x,y,z),p->w>>5,.25f*(p->w&31),.25f*p->d,pick,close,p->style==AIR_ICE);
    } else if(p->style==AIR_CROWN || p->style==AIR_SNOW) {
        if(!air_visible(x,y+1,z,2.72f,67))return;
        float size=(p->d?1.57f:1.14f)+.056f*(pick&7);
        int n=p->w;
        // Fold a leafy cap over the top so the green line survives
        // a near-vertical look down from high flight.
        float ux=dx[n]*size,uz=dz[n]*size;
        Pt a=P(x-uz,y+size*.52f,z+ux),b=P(x+uz,y+size*.52f,z-ux);
        if(p->style==AIR_SNOW) {
            tex(14,7,3,25,16,P(a.x-ux,y+.22f,a.z-uz),P(b.x-ux,y+.22f,b.z-uz),
                P(b.x+ux,y-.08f,b.z+uz),P(a.x+ux,y-.08f,a.z+uz),0xe7ffff,0x99cbf4);
            if(close)frost_fringe(a,b,n,pick,1.24f);
            return;
        }
        tex(TROPICAL,32,0,32,32,P(a.x-ux,y+.22f,a.z-uz),P(b.x-ux,y+.22f,b.z-uz),
            P(b.x+ux,y-.08f,b.z+uz),P(a.x+ux,y-.08f,a.z+uz),0xe3ff9a,0x7abe71);
        cliff_growth(P(x,y-.12f,z),n,size,pick,false);
    } else if(!air_visible(x,y+1.6f,z,3.65f,74))return;
    else if(p->style==AIR_AWNING)air_stall(x,y,z,p->w,close);
    else if(p->style==AIR_RAIL) {
        bool side=p->w==0x48 || p->w==0x4a;
        if(side)x+=p->w==0x48?-1:1;
        else z+=1;
        for(int i=-1;i<=1;i+=2)
            box(x-.14f+(side?0:1.75f*i),y-.18f,z-.14f+(side?1.75f*i:0),.28f,1.34f,.28f,0xbca181);
        box(x-(side?.09f:2),y+.67f,z-(side?2:.09f),side?.18f:4,.24f,side?4:.18f,0xddc19c);
    } else if(r2<52*52) {
        float w=p->w==2?1.70f:.78f;
        bool barrels=p->style==AIR_CASKS;
        box(x-w,y-.15f,z-1.64f,w*2,1.04f,3.28f,barrels?0x824525:0x995b31);
        for(int i=0;i<p->w;i++)for(int j=-1;j<=1;j+=2) {
            float u=x-w+(i+.5f)*2*w/p->w,v=z+.82f*j;
            Color c=barrels?0xf5ce85:((i+j+p->d)&1)?0xf1a741:0x82cf74;
            tex(AWNING,barrels?40:48,barrels?0:16,16,16,
                P(u-.77f,y+1.04f,v-.75f),P(u+.77f,y+1.04f,v-.75f),
                P(u+.77f,y+.92f,v+.75f),P(u-.77f,y+.92f,v+.75f),c,shade(c,214));
        }
    }
}

// Draw Millsweet in its original coordinates. A single matrix places the
// whole watercourse in the moving sky frame. The rock backing, animated
// water, lip and spray are the ones used at the foot of the falls.
static void air_falls(const Mount *m,T3DMat4FP *shift) {
    Opening offset=sky_offset(MILLSWEET);
    float x=origin_x+offset.x-m->x,z=origin_z+offset.z-m->z;
    if(!air_visible(x+106,5,z+44,23,90))return;
    t3d_mat4fp_identity(shift);
    float delta[]={x*SCALE,0,z*SCALE};
    t3d_mat4fp_set_pos(shift,delta);
    data_cache_hit_writeback(shift,sizeof(*shift));
    t3d_matrix_push(shift);
    rdpq_mode_push();
    camp_cascade(false);
    light_ink(light.water,light.reflection);
    light_texture(true);
    pond_texture();
    camp_headwater();
    // Shared colour samples. The shallow lip follows the fishing island,
    // and the fan of white foam falls away into the deeper central pool.
    static const Color pond[6][7]={
        {0xbde5b5,0x80bbb1,0x417983,0xa6fbef,0x407a88,0xa5d8ac,0xa8ddba},
        {0x96d2be,0x46888f,0x36707e,0x6dccc1,0x385f67,0x74bca4,0x97dab3},
        {0xb6e6b5,0x69b8b1,0x327c82,0x4b9f96,0x4eaa9e,0x5fac9f,0x98d8ae},
        {0xb6e6b5,0x7ac0bc,0x449093,0x6abbb0,0x63b8ac,0x4e989a,0xaae8bb},
        {0xb6e6b5,0x93cbb6,0x59aba9,0x53a5a6,0x4d9ba0,0x79c7b6,0xb1e6b8},
        {0xc8f3c0,0xaee1bc,0xa0dcbc,0x94d4b8,0x91cdb3,0x99dcbc,0xb3ebba},
    };
    for(int j=0;j<5;j++)for(int i=0;i<6;i++) {
        if(count>BATCH-4)submit();
        for(int k=0;k<4;k++) {
            int a=i+(k<2),b=j+(k&1);
            uv_point(P(84+8*a,.0625f,40+4*b),a*1024,b*512,pond[b][a]);
        }
    }
    submit();
    rdpq_mode_pop();
    travel_solid();
    float u=x+108-eye_x,v=z+40-eye_z;
    if(air_visible(x+108,5,z+40,10,50))camp_foam(u*u+v*v);
    submit();
    t3d_matrix_pop(1);
}
#pragma GCC pop_options
