// The kelp battle shares the two existing I4 tiles with Dive. No extra
// texture bank is resident while the models and move effects are loaded.
static void sea_lace(int layer,float u,float v);
static void travel_solid(void);
static void travel_fog(Color c,float near,float far);
static void water_bubble(Pt p,float r,int alpha);

static void trench_light(void) {
    full_daylight=false;
    light.stone=0x83ced4;light.ambient=0x09253d;
    light.leaf=0x4ac8ab;light.leaf_shade=0x063e59;
    // Keep the cool bounce below the point where Orange's cheek and
    // eyelid shades saturate. The same actor values work on a close cut.
    light.actor=0xddddec;light.bounce=0x06162f;
    light.fog=0x0a608b;
}

static void trench_sand(bool caustic,float t) {
    if(caustic) {
        rdpq_mode_push();
        rdpq_mode_zbuf(true,false);
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
        rdpq_set_prim_color(RGBA32(188,255,250,128));
        sea_lace(1,32+5*wave_sin(t*.63f),32+6*wave_sin(t*.96f));
        rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,PRIM),(TEX0,0,PRIM,0)));
    } else {
        sea_lace(0,0,0);
        rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(0,0,0,1)));
    }
    for(int j=-4;j<4;j++)for(int i=-4;i<4;i++) {
        if(!in_frustum(origin_x+i*6+3,0,origin_z+j*6+3,4.46f,.385f))continue;
        if(count>BATCH-4)submit();
        for(int k=0;k<4;k++) {
            int x=(i+(k<2))*6,z=(j+(k&1))*6;
            float y=-.052f*fmaxf(0,x*x+z*z-72)*.16f;
            int sun=238-(x*x+z*z)*2;
            Color c=color_mix(0x187d96,0xe6f8ce,sun>0?sun:0);
            uv_point(P(origin_x+x,y,origin_z+z),(k<2)*2048,(k&1)*2048,c);
        }
    }
    submit();
    if(caustic)rdpq_mode_pop();
    travel_solid();
}

static void trench_arena(float t) {
    rdpq_mode_zbuf(false,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    gradient(screen_at(-5,-5,40,.384f),screen_at(325,-5,40,.384f),
             screen_at(325,245,40,.384f),screen_at(-5,245,40,.384f),0x2f9fc0,0x022a51);
    submit();
    rdpq_mode_zbuf(true,true);
    travel_fog(0x0b6085,9.5f,29.f);
    trench_sand(false,t);trench_sand(true,t);

    // Layered stone fans behind the field break up the horizon even
    // during the wide command camera and the reverse throw angle.
    for(int i=0;i<28;i++) {
        unsigned n=seed(i,1481);
        float a=.22439948f*i,u=sinf(a),v=cosf(a);
        float r=16.3f+.18f*(n&15);
        float x=origin_x+r*u,z=origin_z+r*v;
        float height=1.2f+.52f*((n>>5)&15);
        if(!arena_prop(x,height*.43f,z,6))continue;
        float w=1.74f+.071f*((n>>10)&15);
        Color top=i&1?0x49a4a9:0x3a859d;
        Pt rim[6],foot[6];
        for(int j=0;j<6;j++) {
            float p=cosf(j*1.0472f),q=sinf(j*1.0472f);
            rim[j]=P(x+.79f*w*p,height+.19f*((n>>(j*3))&7),z+.76f*w*q);
            foot[j]=P(x+w*1.22f*p,-3,z+w*1.26f*q);
        }
        for(int j=0;j<6;j++) {
            int k=(j+1)%6;
            gradient(rim[j],rim[k],foot[k],foot[j],j&1?top:shade(top,174),0x052f56);
            tri(rim[j],rim[k],P(x,height+1.5f,z),0x61b4ab);
        }
    }

    for(int i=0;i<52;i++) {
        float theta=i*2.399963f;
        unsigned n=seed(103,i);
        float r=8.87f+.104f*(n&31);
        float x=origin_x+r*sinf(theta),z=origin_z+r*cosf(theta);
        if(!arena_prop(x,1.1f,z,2.92f))continue;
        for(int j=-2;j<=2;j++) {
            float q=j*.36f,h=1.26f+.16f*((n>>6)&15)-.14f*j*j;
            float drift=wave_sin(t*1.23f+i+j*.38f)*.27f;
            float a=x+q*cs,b=z-q*sn;
            float u=a+cs*(drift*.45f+q*.48f),v=b-sn*(drift*.45f+q*.48f);
            Color root=0x0e536a,mid=i%4?0x209c94:0xd37b83;
            Color tip=i%4?0x9ce682:0xffc486;
            gradient(P(u-cs*.15f,h*.61f,v+sn*.15f),P(u+cs*.15f,h*.61f,v-sn*.15f),
                     P(a+.07f,-.74f,b),P(a-.07f,-.74f,b),mid,root);
            Pt top=P(u+cs*(drift+.16f*q),h,v-sn*(drift+.16f*q));
            gradient(top,top,P(u+cs*.15f,h*.61f,v-sn*.15f),P(u-cs*.15f,h*.61f,v+sn*.15f),tip,mid);
        }
    }
    submit();
    // Tiny3D fog uses vertex alpha. Release it before the soft beams
    // and bubbles take ownership of alpha for translucency.
    t3d_fog_set_enabled(false);
    rdpq_mode_fog(0);
    rdpq_mode_push();
    rdpq_mode_zbuf(true,false);
    rdpq_mode_alphacompare(0);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    for(int i=0;i<17;i++) {
        float a=i*2.399963f,r=6.79f+.68f*(i%5);
        float x=origin_x+r*sinf(a),z=origin_z+r*cosf(a);
        if(!arena_prop(x,4,z,5))continue;
        float f=weather_phase(1.41f+i*.83f+t*(.18f+.007f*i));
        // The orbit camera can approach the kelp ring. Keep the near
        // wall of bubbles clear of the lens and of the command panel.
        if((x-eye_x)*(x-eye_x)+(z-eye_z)*(z-eye_z)>14.f)
            water_bubble(P(x+wave_sin(t+i)*.27f,.39f+8.61f*f,z),.069f+.026f*(i&3),167);
        if(i&1)continue;
        if(count>BATCH-6)submit();
        int base=count;
        float width=.68f+.24f*(i%4)+.22f*wave_sin(t+i);
        for(int j=-1;j<=1;j++) {
            sky_point(P(x+cs*width*j+1.36f,13,z-sn*width*j),0xcdffff,j?0:98);
            sky_point(P(x+cs*width*j*1.63f,-.33f,z-sn*width*j*1.63f),0x81edff,j?0:8);
        }
        face(base,base+1,base+3);face(base,base+3,base+2);
        face(base+2,base+3,base+5);face(base+2,base+5,base+4);
    }
    submit();
    rdpq_mode_pop();
    travel_solid();
}
