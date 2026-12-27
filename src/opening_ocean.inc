// Opening tracking shot. The bottom of the reef is 14 units below the
// surface. Keep the swimmers, wave crests and the flight path in one space
// so the camera can rise, break the surface and turn after the lead bird.
static void ocean_solid(bool depth) {
    submit();
    rdpq_mode_zbuf(depth,depth);
    rdpq_mode_alphacompare(0);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT|(depth?T3D_FLAG_DEPTH:0));
}
static void ocean_blend(bool depth) {
    submit();
    rdpq_mode_push();
    ocean_solid(depth);
    rdpq_mode_zbuf(depth,false);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
}
static void ocean_blend_end(void) {
    submit();
    rdpq_mode_pop();
}
static void ocean_fan(Pt p,float w,float h,Color c,int inner,int outer) {
    if(count>BATCH-25)submit();
    int k=count;
    sky_point(p,c,inner);
    for(int i=0;i<24;i++) {
        float a=i*.26179939f;
        sky_point(P(p.x+w*cosf(a),p.y+h*sinf(a),p.z),c,outer);
        face(k,k+i+1,k+1+(i+1)%24);
    }
}

// A profile follows the skyline, the break from sunlight to shadow and
// the ragged lower edge. Vary the thickness of the sunlit rim across
// each bank. The veil at the bottom lets the sky show through.
typedef struct {int8_t x,top,rim,base,light;} CloudStroke;
static const CloudStroke cloud_west[]={
    {-82,10,10,10,45},{-63,19,14,4,54},{-40,20,17,1,68},{-30,28,25,3,72},
    {-22,29,26,7,78},{-17,27,24,6,65},{-14,34,32,6,86},{-8,38,34,5,88},
    {-2,38,34,4,93},{3,42,40,5,106},{10,41,37,4,116},{17,36,25,5,120},
    {20,29,23,7,121},{27,31,27,8,102},{34,28,18,10,117},{38,21,14,8,126},
    {46,21,18,8,102},{53,17,11,7,119},{57,12,9,6,101},{71,10,7,5,91},
    {83,7,7,7,74}
};
static const CloudStroke cloud_east[]={
    {-82,4,4,4,95},{-60,9,7,3,103},{-54,15,12,4,116},{-46,18,15,5,98},
    {-38,18,14,4,80},{-33,24,17,4,119},{-23,26,22,4,113},{-16,24,19,5,97},
    {-5,37,28,3,124},{4,40,36,6,119},{10,40,35,7,105},{17,36,31,8,92},
    {23,39,33,9,99},{27,38,32,7,78},{33,46,35,8,111},{41,48,42,6,102},
    {49,46,42,6,94},{59,36,32,5,90},{62,28,22,6,74},{73,24,18,7,76},
    {95,10,10,10,62}
};
static const CloudStroke cloud_spindrift[]={
    {-92,1,1,1,92},{-62,5,4,1,96},{-42,6,4,0,95},{-32,11,6,-2,112},
    {-23,12,8,-1,105},{-16,10,6,0,93},{-7,16,10,2,118},{6,17,14,4,84},
    {14,14,10,4,71},{21,10,7,2,68},{38,8,6,1,66},{64,2,2,2,75}
};
static const CloudStroke cloud_plume[]={
    {-87,-7,-7,-7,38},{-52,3,-1,-6,64},{-42,7,5,-3,71},{-30,9,5,0,68},
    {-25,9,7,1,76},{-12,16,13,2,91},{-4,17,13,4,102},{6,15,9,5,92},
    {15,17,14,9,81},{25,17,14,11,91},{38,15,14,12,87},{77,20,20,20,64}
};
static const CloudStroke cloud_rake[]={
    {-61,2,2,2,106},{-31,8,6,2,105},{-20,7,5,2,94},{-13,11,8,1,98},
    {-1,13,10,5,87},{17,11,7,6,83},{50,12,12,12,74}
};
static const CloudStroke cloud_haze[]={
    {-64,1,1,1,92},{-32,6,4,1,97},{-25,5,4,1,98},{-16,8,6,1,119},
    {-4,8,5,2,110},{3,5,3,0,118},{21,4,3,0,107},{58,1,1,1,110}
};
static const CloudStroke cloud_feather[]={
    {-57,4,4,4,67},{-32,9,6,3,72},{-16,9,7,1,86},{-4,16,13,2,112},
    {4,16,12,1,123},{10,10,8,2,117},{26,8,5,1,102},{51,1,1,1,89}
};
static const CloudStroke cloud_filament[]={
    {-58,0,0,0,110},{-24,4,2,0,121},{4,4,3,1,116},{12,6,4,2,108},
    {25,6,5,3,96},{53,4,4,4,83}
};
static const CloudStroke cloud_crown[]={
    {-80,-9,-9,-9,73},{-48,0,-3,-5,108},{-23,6,2,-1,98},{-16,13,10,1,113},
    {-7,16,12,4,101},{0,15,11,3,79},{11,24,19,6,120},{19,26,23,9,111},
    {32,25,19,14,91},{38,21,17,15,82},{51,22,20,17,70},{73,22,22,22,60}
};
typedef struct {
    const CloudStroke *point;
    uint8_t n;
    int8_t x,y,z,w,h;
    uint8_t alpha;
} OceanCloud;
#define CLOUD(name,...) {cloud_##name,sizeof(cloud_##name)/sizeof(CloudStroke),__VA_ARGS__}
static void ocean_clouds(float t,bool noon) {
    // Leave clear air between the two rising banks for the flock.
    static const OceanCloud dusk[]={
        CLOUD(crown,  11,37,61,13,13,197),
        CLOUD(plume, -17,23,58,12,10,179),
        CLOUD(rake,   -8,22,62, 8, 6,124),
        CLOUD(haze,  -23, 3,63,10, 8,141),
        CLOUD(west,  -34, 9,57,10,11,245),
        CLOUD(east,   35,20,60,11,11,244),
        CLOUD(spindrift,35,20,60,11,11,181),
        CLOUD(feather,-31,9,57, 9,10,183),
        CLOUD(filament,29,3,59,11,10,137)
    };
    static const OceanCloud day[]={
        CLOUD(crown,   29,43,59,14,12,235),
        CLOUD(plume,  -15,36,66,12,10,191),
        CLOUD(feather,-26,18,56,10, 9,187),
        CLOUD(west,   -27, 5,53,10, 7,249),
        CLOUD(east,    29, 8,56,10,10,244)
    };
    const OceanCloud *bank=noon?day:dusk;
    unsigned banks=noon?sizeof(day)/sizeof(*day):sizeof(dusk)/sizeof(*dusk);
    for(unsigned i=0;i<banks;i++) {
        const OceanCloud *q=&bank[i];
        float drift=noon?1.8f*wave_sin(.132f*t+.72f*i):(t-17)*(.16f+.009f*(60-q->z));
        float x=q->x+drift,d=q->z;
        if(q->y+d*st>d*.56f || fabsf(x*cs+d*sn)>d*.73f+q->w*1.85f)continue;
        assert(3*q->n<=BATCH);
        if(count+3*q->n>BATCH)submit();
        float u=eye_x+x,v=eye_y+q->y,z=eye_z-d;
        float w=q->w*.02f,h=q->h*.02f;
        int k=count;
        for(int j=0;j<q->n;j++) {
            const CloudStroke *p=&q->point[j];
            int sun=p->light*2;
            Color top=noon?color_mix(0xe0f3ff,0xfffee9,sun):color_mix(0xf5897e,0xfff9a9,sun);
            Color rim=noon?color_mix(0x95c9f6,0xeeffff,sun):color_mix(0xb13f76,0xffba62,sun);
            Color base=noon?0x7db7ea:0xbb4e7b;
            float a=u+w*p->x;
            int alpha=j==0 || j==q->n-1?0:q->alpha;
            sky_point(P(a,v+h*p->top,z),top,alpha);
            sky_point(P(a,v+h*p->rim,z),rim,alpha*7/8);
            sky_point(P(a,v+h*p->base,z),base,alpha/2);
            // Each strip tapers to a point at both ends.
            if(j) {
                if(j>1) {face(k,k+1,k+3);face(k+1,k+2,k+4);}
                if(j<q->n-1) {face(k+1,k+3,k+4);face(k+2,k+4,k+5);}
                k+=3;
            }
        }
    }
}
#undef CLOUD

static void ocean_backdrop(float t) {
    static const struct {float slope;Color reef,sky;} band[]={
        {-.94f,0x082950,0x4fa4b9},{-.19f,0x085f94,0xffab57},
        {-.036f,0x067caf,0xffd35c},{.032f,0x149dc6,0xffda74},
        {.16f,0x20c7d9,0xffad44},{.33f,0x48e2e3,0xf27540},
        {.56f,0xacf8f0,0xe15a59},{.94f,0xd4fff4,0xba669a},
        {1.65f,0xd4fff4,0x7389bf}
    };
    int air=256*ease(eye_y,-.11f,.16f);
    ocean_solid(false);
    float z=eye_z-48;
    for(unsigned i=1;i<sizeof(band)/sizeof(*band);i++) {
        float a=eye_y+band[i].slope*48,b=eye_y+band[i-1].slope*48;
        Color top=color_mix(band[i].reef,band[i].sky,air);
        Color bottom=color_mix(band[i-1].reef,band[i-1].sky,air);
        gradient(P(eye_x-72,a,z),P(eye_x+72,a,z),P(eye_x+72,b,z),P(eye_x-72,b,z),top,bottom);
    }
    if(!air)return;
    Pt sun=P(eye_x+11.4f,eye_y+5.1f,eye_z-54);
    ocean_blend(false);
    ocean_fan(sun,27,23,0xffb02b,238,0);
    ocean_fan(sun,14,13,0xffdf65,255,0);
    ocean_fan(sun,6.8f,6.8f,0xffed8c,255,0);
    ocean_fan(sun,3.4f,3.4f,0xfffbe1,255,255);
    ocean_clouds(t,false);
    ocean_blend_end();
}

// Perspective grid with the detail concentrated near the waterline. Sample
// the same travelling swells for the mesh and the white tips of the wake.
// A bounded phase gives the two sides of a crest the same slope when the
// animation loops. Keep the per-vertex oscillator in single precision.
static inline float ocean_sine(float phase) {
    float x=phase*.159154943f;
    x-=(int)(x+copysignf(.5f,x));
    x*=8-16*fabsf(x);
    return x*(.775f+.225f*fabsf(x));
}
static float ocean_swell(float x,float z,float t) {
    return .112f*ocean_sine(.77f*x+1.62f*z-2.4f*t)+.058f*ocean_sine(2.15f*x-.73f*z+1.73f*t)
          +.043f*ocean_sine(1.84f*x+3.67f*z-3.7f*t);
}
static void ocean_surface(float t,bool noon) {
    if(st<-.40f || eye_y<-9.8f)return;
    static const float range[]={
        .2f,.46f,.83f,1.27f,1.83f,2.41f,3.07f,3.86f,4.7f,5.6f,6.7f,7.95f,9.5f,
        11.3f,13.4f,16.1f,19.7f,24.5f,31.6f,42,59,85
    };
    enum {N=15,ROWS=sizeof(range)/sizeof(*range)};
    float x0=eye_x-origin_x,z0=eye_z-origin_z;
    bool below=eye_y<0;
    float sun=noon?0:.211f;
    if(below)ocean_blend(true);
    else submit();
    sea_lace(1,26+4*wave_sin(t*.83f),32+fmodf(1.73f*t,64.f));
    rdpq_set_prim_color(RGBA32(225,255,250,below?120:108));
    rdpq_mode_combiner(RDPQ_COMBINER2((TEX0,0,PRIM_ALPHA,0),(0,0,0,SHADE),
                                     (PRIM,SHADE,COMBINED,SHADE),(0,0,0,SHADE)));
    for(int row=0;row<ROWS-1;row+=3) {
        if(range[row+3]*.73f<fabsf(eye_y)-.27f || (below && range[row]>26))continue;
        for(int j=row;j<=row+3;j++) {
            float d=range[j],far=ease(d,10,76);
            float span=.097f*d;
            unsigned alpha=255*ease(eye_y,-9.8f,-5.1f)*(1-ease(d,7,26));
            for(int i=0;i<N;i++) {
                float r=(i-7)*span;
                float x=x0-d*sn+r*cs,z=z0-d*cs-r*sn;
                float h=ocean_swell(x,z,t),p=ocean_sine(.92f*x-1.8f*z+2*t);
                Color c;
                if(below) {
                    c=color_mix(0x159cbe,0x77f7ef,95+30*p+270*h);
                    c=color_mix(c,0x148db9,225*far);
                } else {
                    float width=noon?.41f:.29f;
                    float blaze=ease(width-fabsf((i-7)*.097f-sn-sun+.045f*p),0,width);
                    c=color_mix(noon?0x116abb:0x08619e,noon?0x77dafa:0x21cfcd,89+31*p+270*h);
                    c=color_mix(c,noon?0x7bd7ff:0x509bc3,186*far);
                    c=color_mix(c,noon?0xffffff:0xffc15c,blaze*(143+47*p+260*h));
                }
                uv_point(garden_point(x,h,z),x*216,z*239+h*310,c);
                if(below)*t3d_vertbuffer_get_color(vtx,cursor+count-1)=(c<<8)|alpha;
            }
        }
        water_strips(3,N);
    }
    if(below)ocean_blend_end();
    ocean_solid(true);
    if(below)return;
    // A trail of reflected sunlight breaks into flecks on moving crests.
    for(int i=0;i<88;i++) {
        unsigned f=seed(i,84);
        float d=3.2f+(f&255)*.112f;
        float x=x0+(sun+(((int)(f>>8)&255)-127)*(noon?.00134f:.001f))*d;
        float z=z0-d;
        float pulse=ocean_sine(4.6f*t+(f>>16)*.003f);
        if(pulse<-.24f)continue;
        float r=d*(.007f+.016f*pulse);
        float h=ocean_swell(x,z,t)+.071f+.005f*d;
        Color c=noon?0xffffff:pulse>.55f?0xffffdc:0xffca78;
        gradient(garden_point(x-r,h,z),garden_point(x+r,h,z),
                 garden_point(x+.64f*r,h-.004f*d,z+.018f*d),
                 garden_point(x-.8f*r,h-.004f*d,z+.018f*d),c,noon?0xc7f4ff:0xffd679);
    }
}

static void ocean_rock(float x,float z,float r,float h,int n,bool distant) {
    if(!air_visible(origin_x+x,-14+h*.5f,origin_z+z,r*1.3f+h*.5f,32))return;
    Color cap=distant?0x1884a4:0x92e3ca;
    Color side=distant?0x08739f:0x3a8ca1;
    if(count>BATCH-17 || index_count>6*BATCH-72)submit();
    int k=count;
    vertex(garden_point(x,-14+h,z),cap);
    for(int i=0;i<8;i++) {
        unsigned f=seed(i,n);
        float w=r*(.71f+.017f*(f&15));
        float y=-14+h*(.78f+.014f*((f>>8)&15));
        vertex(garden_point(x+w*dx[i],y,z+w*dz[i]),shade(side,214+40*dx[i]));
        vertex(garden_point(x+1.24f*r*dx[i],-14.4f,z+1.17f*r*dz[i]),distant?0x096694:0x0a446b);
        int a=k+1+2*i,b=k+1+2*((i+1)&7);
        face(k,a,b);face(a,b,a+1);face(a+1,b,b+1);
    }
}
static void ocean_kelp(float x,float z,float h,int n,float t) {
    if(!air_visible(origin_x+x,-14+h*.5f,origin_z+z,h,26))return;
    for(int i=-2;i<=2;i++) {
        float phase=i*2.37f+n;
        float a=h*(1-.15f*abs(i)),u=.16f*h*i,v=.19f*h*ocean_sine(phase);
        Color top=i&1?0x8af7a3:0x51edb2,low=0x064463;
        if(count>BATCH-10)submit();
        int k=count;
        for(int j=0;j<=4;j++) {
            float b=.25f*j;
            float sway=ocean_sine(phase+1.83f*t-5.28f*b);
            float w=j==4?0:.064f*h*(1-.49f*b);
            float q=x+u*b+.127f*h*b*sway;
            Color c=color_mix(low,top,j*64);
            vertex(garden_point(q-w,-14+b*a,z+b*v-.04f*sway),c);
            vertex(garden_point(q+w,-14+b*a,z+b*v+.04f*sway),c);
            if(j) {
                face(k,k+1,k+3);face(k,k+3,k+2);
                k+=2;
            }
        }
    }
}
static void ocean_coral(float x,float z,float size,bool gold) {
    Color root=gold?0xeb6532:0xbc3269,tip=gold?0xffe782:0xff9f9a;
    for(int i=-2;i<=2;i++) {
        float u=size*i*.23f,y=-14+size*(1.2f-.12f*abs(i)+.09f*dx[i+3]);
        float w=.079f*size;
        Pt a=garden_point(x+u,y,z+.22f*size*dx[i+2]);
        Pt b=garden_point(x+u*.64f,-14+.4f*size,z);
        gradient(P(a.x-w,a.y,a.z),P(a.x+w,a.y,a.z),P(b.x+w,b.y,b.z),P(b.x-w,b.y,b.z),tip,root);
        gradient(P(b.x-w,b.y,b.z),P(b.x+w,b.y,b.z),garden_point(x+.1f,-14,z),garden_point(x-.1f,-14,z),root,0x793761);
        for(int s=-1;s<=1;s+=2) {
            Pt c=P(a.x+2.35f*s*w,a.y-1.65f*w,a.z+.11f);
            gradient(P(c.x-.51f*w,c.y,c.z),P(c.x+.51f*w,c.y,c.z),
                     P(a.x+w,a.y-4.7f*w,a.z),P(a.x-w,a.y-4.7f*w,a.z),tip,root);
        }
    }
}

static const float ocean_shells[][4]={{-1.48f,1.74f,1.1f,.38f},{-.26f,-1.8f,1.26f,-.38f},{1.88f,.35f,1.17f,-.51f}};
static void ocean_reef(float t) {
    for(int i=0;i<11;i++) {
        unsigned f=seed(i,10);
        ocean_rock(-17+i*3.4f,-13+(f&7)*.36f,2.3f,1.6f+((f>>6)&7)*.53f,i,true);
    }
    if(t>9.85f)return;
    // A sunken sand bar, with a broad channel between the shelves. The
    // second pass shares its points exactly, so the caustics follow the bar.
    submit();
    for(int layer=0;layer<2 && t<8.45f;layer++) {
        if(layer) {
            ocean_blend(true);
            rdpq_set_prim_color(RGBA32(216,255,240,182));
            sea_lace(1,30+5*sinf(t*.79f),28+4*sinf(t*.95f));
            rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,PRIM),(TEX0,0,PRIM,0)));
        } else {
            sea_lace(0,0,0);
            rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(0,0,0,1)));
        }
        for(int row=0;row<11;row+=3) {
            if(t>6.9f && row<6)continue;
            for(int j=row;j<=row+3;j++)for(int i=-7;i<=7;i++) {
                float x=i*2.1f,z=8-j*2.2f;
                Color c=color_mix(0xfff7bb,0x279eb5,256*ease(j,3,9));
                uv_point(garden_point(x,-14,z),i*893,j*913,c);
            }
            water_strips(3,15);
        }
        if(layer)ocean_blend_end();
    }
    ocean_solid(true);
    ocean_rock(6.05f,-1.4f,2.94f,4.13f,10,false);
    ocean_rock(4.85f,.66f,2.0f,2.73f,1,false);
    ocean_rock(3.96f,2.26f,1.65f,1.58f,5,false);
    ocean_rock(-6.3f,-2.8f,2.7f,2.27f,6,false);
    ocean_rock(-4.14f,1.88f,1.73f,1.24f,4,false);
    ocean_rock(-2.49f,-3.7f,1.44f,.86f,7,false);
    for(int i=0;i<9;i++) {
        unsigned f=seed(i,12);
        float x=(int)(f&255)*.031f-4;
        float z=((f>>8)&255)*.026f-3;
        ocean_rock(x,z,.11f+.016f*((f>>16)&15),.06f+.014f*((f>>13)&15),i,false);
    }
    static const float beds[][3]={
        {-3.16f,2.11f,2.57f},{-2.46f,3.55f,1.51f},{-.47f,3.68f,.96f},
        {.63f,3.56f,1.24f},{2.89f,2.14f,2.4f},
        {-1.79f,-2.61f,2.41f},{1.93f,-3.76f,2.67f},{-3.95f,-4.01f,3.15f}
    };
    for(unsigned i=0;i<sizeof(beds)/sizeof(*beds);i++)
        ocean_kelp(beds[i][0],beds[i][1],beds[i][2],i,t);
    if(t>7.61f)return;
    ocean_coral(-2.33f,2.24f,.88f,false);
    ocean_coral(2.27f,2.25f,.91f,true);
    ocean_coral(.78f,-1.85f,1.14f,false);
    ocean_coral(-3.83f,.27f,1.29f,true);
    ocean_blend(true);
    for(unsigned i=0;i<3;i++) {
        const float *a=ocean_shells[i];
        for(int j=0;j<8;j++) {
            int next=(j+1)&7,k;
            if(count>BATCH-3)submit();
            k=count;
            sky_point(garden_point(a[0],-13.976f,a[1]),0x005070,154);
            sky_point(garden_point(a[0]+.71f*dx[j],-13.976f,a[1]+.51f*dz[j]),0x005070,0);
            sky_point(garden_point(a[0]+.71f*dx[next],-13.976f,a[1]+.51f*dz[next]),0x005070,0);
            face(k,k+1,k+2);
        }
    }
    ocean_blend_end();
}

static void ocean_current(float t) {
    float pulse=t+6.4f;
    ocean_blend(true);
    // Split the light into narrow cores and soft penumbras. As the eye
    // rises the moving columns shorten against the underside of the waves.
    for(int i=0;i<11;i++) {
        unsigned r=seed(i,41);
        float x=-8+(r&255)*.068f,z=3.15f-((r>>8)&255)*.046f;
        float w=.35f+.074f*((r>>16)&15);
        float drift=.38f*wave_sin(i*3.4f+t*.65f);
        if(count>BATCH-6)submit();
        int k=count;
        for(int j=-1;j<=1;j++) {
            int alpha=j?0:68+23*wave_sin(t*.91f+i*1.23f);
            sky_point(garden_point(x+j*w*.59f,-.02f,z),0xe5fff9,alpha);
            sky_point(garden_point(x-4.78f+drift+j*w*1.22f,-14,z+.8f),0x96fff0,alpha/3);
        }
        face(k,k+1,k+3);face(k,k+3,k+2);face(k+2,k+3,k+5);face(k+2,k+5,k+4);
    }
    for(int i=0;i<8;i++) {
        unsigned r=seed(i,58);
        float x=-5.72f+(r&255)*.045f,z=-3.2f+((r>>8)&255)*.031f;
        if(i<3) {x=ocean_shells[i][0];z=ocean_shells[i][1];}
        for(int j=0;j<8;j++) {
            unsigned q=seed(j,25+i);
            float f=weather_phase(pulse*(.078f+.006f*i)+i*.71f+.125f*j+(q&15)*.003f);
            float y=-13.33f+13.22f*f;
            float u=x+.19f*wave_sin(f*22+i*1.47f+t*.4f)+.87f*f;
            float size=(.033f+.0048f*((q>>9)&15))*(.71f+.54f*f);
            water_bubble(garden_point(u,y,z+.17f*wave_sin(j+t)),size,205);
        }
    }
    for(int i=0;i<87;i++) {
        unsigned f=seed(i,33);
        float u=(f&255)*.05f-6.3f+.33f*wave_sin(t+i);
        float v=5.6f-((f>>8)&255)*.045f;
        float y=-13.8f+13.6f*weather_phase(.02f*pulse+((f>>16)&255)/256.f);
        Pt p=garden_point(u,y,v);
        if(!air_visible(p.x,p.y,p.z,.037f,22))continue;
        float r=.011f+.002f*(f>>29);
        int a=124+72*wave_sin(t*1.33f+i);
        if(count>BATCH-3)submit();
        int k=count;
        sky_point(P(p.x-r,p.y-r,p.z),0xbffbff,a);
        sky_point(P(p.x+r,p.y,p.z),0xbffbff,a);
        sky_point(P(p.x,p.y+r,p.z),0xffffff,a);
        face(k,k+1,k+2);
    }
    ocean_blend_end();
}

static void ocean_divers(float t) {
    float pulse=t+6.4f;
    if(t<7.16f) {
        for(int i=0;i<3;i++) {
            const float *a=ocean_shells[i];
            monster_draw(0,a[0],-13.98f,a[1],a[3],a[2],pulse*.83f+i*.56f);
        }
        float x=(t-1.5f)*2.18f;
        if(fabsf(x)<5.84f)monster_draw(1,x,-11.15f+.21f*wave_sin(t*2.7f),2.12f+.56f*wave_sin(t*1.47f),
                     1.35f+.19f*wave_sin(t*1.82f),1.04f,pulse*1.24f);
    }
    if(t>3.25f && t<9.12f) {
        // A second shoal catches the light farther out behind the reef.
        for(int i=0;i<3;i++) {
            float x=(t-5.6f)*3.65f-i*1.53f;
            float y=-8.87f+i*.52f+.21f*wave_sin(2*t+3*i);
            if(fabsf(x)>9.44f)continue;
            monster_draw(1,x,y,-5-(i&1)*1.5f,1.32f,.83f+i*.046f,pulse+i*.48f);
        }
    }
    if(t<7.86f || t>=12.8f)return;
    // Parallax separates the two nearer fish from their smaller escorts.
    // Leave a clear space around both patterned bodies as the lens rises.
    static const struct {int side;float center,y,z,h,speed;} school[]={
        {2,9.24f,-3.27f,-2.70f,1.53f,4.26f},
        {0,9.99f,-5.03f, 1.82f,1.48f,3.71f},
        {1,10.65f,-3.62f,.58f,1.66f,3.58f},
        {3,11.30f,-1.94f,-1.56f,1.43f,4.03f},
        {2,11.89f,-3.13f,1.15f,1.15f,5.46f}
    };
    for(unsigned i=0;i<sizeof(school)/sizeof(*school);i++) {
        if(school[i].side==1 && t<9.12f)continue;
        float x=(t-school[i].center)*school[i].speed;
        float y=school[i].y+.18f*wave_sin(t*2.49f+i);
        float z=school[i].z+.29f*wave_sin(t*2.1f+i);
        if(fabsf(x)>(eye_z-origin_z-z)*.63f+1.46f)continue;
        monster_swim(school[i].side,.17f);
        monster_draw(school[i].side,x,y,z,1.37f+.19f*wave_sin(t*2+i),school[i].h,pulse*.85f+i*.41f);
    }
}

static void ocean_wake(float x,float z,float t) {
    ocean_blend(true);
    for(int i=0;i<40;i++) {
        unsigned f=seed(i,16);
        float age=weather_phase(t*(.29f+.03f*(i%3))+(f&255)/256.f);
        float u=x-1.64f+8.7f*age;
        float v=z+(.75f+1.31f*age+.019f*((f>>8)&31))*(i&1?1:-1);
        float y=ocean_swell(u,v,t)+.14f;
        float r=.14f+.24f*age+.006f*((f>>16)&31);
        int a=236*(1-age);
        if(count>BATCH-4)submit();
        int k=count;
        sky_point(garden_point(u-r,y,v),0xfaffff,a);
        sky_point(garden_point(u+.4f*r,y+.062f,v+.048f),0xd6ffff,a);
        sky_point(garden_point(u+r,y-.022f,v+.171f),0x7bffff,a/4);
        sky_point(garden_point(u-.32f*r,y-.03f,v+.12f),0xebffff,a/2);
        face(k,k+1,k+2);face(k,k+2,k+3);
    }
    ocean_blend_end();
}

// Hold a constant airspeed through the banking turn. The entry and exit
// tangents also set the bird's heading, including during the final push in.
static Pt ocean_lead(float t,float *yaw) {
    const float start=-.86f,turn=1.26f,speed=3.04f;
    float a=t-19.7f,b=fmaxf(0,fminf(2.98f,a)),line=a-b;
    *yaw=start+turn*b;
    float x=-3.45f+speed*((cosf(start)-cosf(*yaw))/turn+line*sinf(*yaw));
    float z=-2.78f+speed*((sinf(*yaw)-sinf(start))/turn+line*cosf(*yaw));
    float y=5.66f-1.32f*ease(t,14.5f,20)+3.71f*ease(t,21.4f,27.4f);
    return P(x,y+.105f*wave_sin(t*2.17f),z);
}
static void ocean_flock(float t,Pt lead,float yaw) {
    static const float flock[][4]={
        {-4.2f,5.37f,-13.6f,.81f},{-1.48f,6.83f,-10.6f,.86f},
        {2.24f,5.21f,-8.22f,.92f},{6.58f,6.69f,-9.71f,.83f}
    };
    for(int i=0;i<4;i++) {
        float x=flock[i][0]+(17.61f-t)*(2.43f+.14f*i);
        float z=flock[i][2]+(t-17.61f)*1.37f;
        float y=flock[i][1]+.34f*wave_sin(t*1.9f+2.71f*i);
        if(!air_visible(origin_x+x,y,origin_z+z,1.65f,36))continue;
        monsters_bank_rider(.21f*wave_sin(t*1.44f+i),.04f,0,0);
        monsters_flight(.45f);
        monster_draw(2,x,y,z,-1.02f+.14f*wave_sin(t+i),flock[i][3],t*.942f+i*.317f);
    }
    float bank=ease(t,19.1f,20.41f)-ease(t,21.75f,23.31f);
    monsters_bank_rider(-.71f*bank+.12f*wave_sin(t*2.36f),-.23f*ease(t,21.7f,23.6f),0,0);
    monsters_flight(.37f+.52f*ease(t,21,24.1f));
    monster_draw(2,lead.x,lead.y,lead.z,yaw,1.24f,t*.86f);
}
static void ocean_exposure(Color c,float amount) {
    if(amount<=0)return;
    ocean_blend(false);
    int alpha=255*amount;
    for(int i=0;i<4;i++)
        // Cover the wider, banked Wingull viewport as well as the reef.
        sky_point(screen_at(i==0 || i==3?-4:324,i<2?-4:244,4,.645f),c,alpha);
    face(0,1,2);face(0,2,3);
    ocean_blend_end();
}

static void opening_ocean(Game *g,surface_t *surface,float t) {
    // Stagger the rigs and reuse the inactive battle slots before
    // they enter frame. A jump directly to any part of the shot is valid.
    if(t<7.16f)monster_load(0,BD_SHELLDER,false);
    if(t<9.12f)monster_load(1,BD_LUVDISC,false);
    if(t>-5.20f && t<12.8f)monster_load_form(2,BD_MAGIKARP,false,BD_MAGIKARP_ORANGE_2_TONE);
    if(t>-4.00f && t<12.8f)monster_load_form(3,BD_MAGIKARP,false,BD_MAGIKARP_GRAY_DIAMOND);
    // Pass the two reef slots to the front of the school as the reef
    // leaves frame. Four patterns share the same bank of four slots.
    if(t>7.24f && t<12.8f)monster_load_form(0,BD_MAGIKARP,false,BD_MAGIKARP_APRICOT_TIGER);
    if(t>=9.12f && t<12.8f)monster_load_form(1,BD_MAGIKARP,false,BD_MAGIKARP_PINK_DAPPLE);
    if(t>=12.8f && t<22.8f)monster_load(0,BD_LAPRAS_PARTNER,false);
    if(t>=13.05f)monster_load_field(2,BD_WINGULL,false);

    float open=ease(t,-6.4f,.8f),rise=ease(t,4.63f,15.42f);
    float x=-.84f+.82f*open+.39f*ease(t,0,5.9f)-.55f*rise;
    float y=-12.65f+.82f*open+.20f*ease(t,-1,4.2f)+13.1f*rise;
    float z=12.9f-3.5f*open-1.5f*ease(t,-.2f,5.3f)+.4f*rise;
    float pitch=-.04f+.145f*open-.23f*ease(t,4.2f,7.9f)
               +.09f*ease(t,10.2f,13.35f)-.048f*ease(t,13.5f,15.2f);
    float yaw=-.04f*(ease(t,0,7)-ease(t,7,12))+.1f*ease(t,14,20);
    float heading;
    Pt lead=ocean_lead(t,&heading);
    if(t>19) {
        float track=ease(t,19,21.9f),follow=ease(t,21.23f,23.69f);
        float approach=6.95f-5.91f*ease(t,23.5f,25.9f);
        float lift=ease(t,19.65f,23.15f);
        y+=1.48f*lift;
        x+=follow*(lead.x-.213f*approach-x);
        z+=follow*(lead.z+approach-z);
        y+=follow*(lead.y-.439f*approach-y);
        float u=x-lead.x,v=z-lead.z;
        yaw+=(atan2f(u,v)-yaw)*track;
        pitch+=(atan2f(y-lead.y,sqrtf(u*u+v*v))-pitch)*track;
    }
    LightSet prior=light;
    bool daylight=full_daylight;
    full_daylight=true;
    arena_pages=0;
    Pt target=P(x-8*sinf(yaw)*cosf(pitch),y-8*sinf(pitch),z-8*cosf(yaw)*cosf(pitch));
    begin_stage(g,surface,target,yaw,pitch,8,46,false);
    clock_s=t+6.4f;
    ocean_backdrop(t);
    ocean_solid(true);
    if(t<14)ocean_reef(t);
    ocean_surface(t,false);
    begin_models();
    if(t<13.1f) {
        full_daylight=false;
        light.actor=0xdeffff;light.bounce=0x00182b;
        if(t>7.86f)light.actor=0xfff7e6;
        ocean_divers(t);
        full_daylight=true;
        ocean_current(t);
    }
    if(t>=13.1f) {
        if(t<22.8f) {
            float u=(18.27f-t)*2.37f,v=-3.67f+(t-17)*.41f;
            monster_draw(0,u,-1.64f+.126f*wave_sin(t*2.29f),v,-1.33f,4.86f,t*.83f);
            ocean_wake(u,v,t);
        }
        ocean_flock(t,lead,heading);
    }
    if(t<0)ocean_exposure(0x00091c,1-.24f*ease(t,-6.4f,-1.47f)-.76f*ease(t,-1.38f,0));
    if(t>12 && t<14)ocean_exposure(0xffffde,.94f*(1-ease(fabsf(y),0,.56f)));
    if(t>24)ocean_exposure(0xfff9db,ease(t,24.36f,25.57f));
    finish_display();
    light=prior;
    full_daylight=daylight;
}
