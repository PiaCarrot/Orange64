// Use the pond material above the lip and accelerate the white water
// over the rock shelf. The two surfaces meet at bed[2].
static bool camp_visible(void) {
    return field_district==DIST_MANDARIN && in_view(108,5.25f,38.6f,10.5f);
}

// The upper pool and the spill share a waterline at the rounded lip.
static void camp_headwater(void) {
    static const struct {float z,h;int v;Color tint;} bed[]={
        {31.91f,CAMP_RISE,0,0x54b7ae},{37.9f,CAMP_RISE,19,0x73cec2},
        {39.71f,CAMP_RISE+.03f,25,0xaeebe0},{40.07f,CAMP_RISE+.07f,26,0xeafffa}
    };
    for(unsigned i=1;i<sizeof(bed)/sizeof(*bed);i++) {
        int t=bed[i-1].v*32,v=bed[i].v*32;
        float m=bed[i-1].z,n=bed[i].z,hi=bed[i-1].h,lo=bed[i].h;
        Color top=bed[i-1].tint,bottom=bed[i].tint;
        if(count>BATCH-4)submit();
        uv_point(P(112.14f,hi,m),1536,t,top);uv_point(P(112.14f,lo,n),1536,v,bottom);
        uv_point(P(103.86f,hi,m),512,t,top);uv_point(P(103.86f,lo,n),512,v,bottom);
    }
}

static void camp_strip(Pt a,Pt b,Pt c,Pt d,int u,int v,int w,int bottom,Color high,Color low) {
    if(count>BATCH-4)submit();
    uv_point(b,w,v,high);uv_point(c,w,bottom,low);
    uv_point(a,u,v,high);uv_point(d,u,bottom,low);
}

static float camp_refraction(int k) {
    return .19f*wave_sin(k*1.77f+clock_s*2.23f)+.11f*wave_sin(k*2.41f-clock_s*2.67f);
}

// Back the falling sheet with solid rock. Its reflection is broken into
// shared ripples at equal water depths, including where the two shoulders
// drop sharply. Fade the deep end of the reflection into the reflected sky.
static void camp_backing(void) {
    for(int i=0;i<5;i++) {
        float hi=CAMP_RISE*(1-i*.2f),lo=hi-CAMP_RISE*.2f;
        float far=41.84f-.2f*hi,near=41.84f-.2f*lo;
        camp_strip(P(104,hi,far),P(112,hi,far),P(112,lo,near),P(104,lo,near),
                   0,i*192,1024,(i+1)*192,0x94b9c4,0x94b9c4);
    }
}

static void camp_reflected_bank(void) {
    // Work from the shoreline to the crest. Project a rippled silhouette
    // from the baked heights instead of tracing the diagonal mesh edges.
    enum { ROWS_FALL=11 };
    float sway[ROWS_FALL+1];
    for(int j=0;j<=ROWS_FALL;j++)sway[j]=camp_refraction(j*2)*(.36f+.084f*j);
    Pt last[ROWS_FALL+1];
    Color tint[ROWS_FALL+1];
    for(int x=94;x<=122;x+=(x==104?8:2)) {
        bool falls=x==104 || x==112;
        float high=falls?CAMP_RISE:fmaxf(ground_y(x,40),ground_y(x,38));
        float reach=falls?42.12f:43.85f;
        Pt left={0},right={0};
        Color a=0,b=0;
        for(int j=0;j<=ROWS_FALL;j++) {
            float t=j*(1.f/ROWS_FALL);
            float depth=fmaxf(.02f,t*high);
            Pt p=P(x+sway[j],-depth,reach-(falls?.20f*depth:4.8f*t));
            int fade=(int)(256*fmaxf(ease(t,.38f,1),ease(fabsf(x-108.f),7,14)));
            Color rock=j&1?0x916f59:0x776250;
            Color c=color_mix(falls?0x6da6ac:rock,0x9ccedc,fade);
            if(x>94 && j) {
                if(count>BATCH-4)submit();
                face(count,count+1,count+2);face(count,count+2,count+3);
                vertex(left,a);vertex(right,b);vertex(p,c);vertex(last[j],tint[j]);
            }
            if(x>94) {left=last[j];a=tint[j];}
            last[j]=right=p;tint[j]=b=c;
        }
    }
}

// IA8 carries brightness and transmission separately. Narrow streams
// merge into sheets as the texture runs down the rock.
static void waterfall_texture(void) {
    static uint8_t flow[32][64] __attribute__((aligned(16)));
    if(!flow[0][0]) {
        float w[64];
        for(int i=0;i<64;i++)w[i]=sinf(i*.09817477f);
        for(int y=0;y<32;y++)for(int x=0;x<64;x++) {
            int u=x*7+(int)(3*w[2*y]+1.8f*w[(4*y+x)&63]);
            float p=w[(u+2*y)&63]*.49f+w[(x*3-2*y)&63]*.46f+
                    w[(x*16+2*y)&63]*.2f+w[(x*27-2*y)&63]*.2f;
            float v=fminf(1,fmaxf(0,.46f+p*.41f));
            int a=6+(int)(9*v);
            flow[y][x]=((int)(12+3.9f*v)<<4)|a;
        }
        data_cache_hit_writeback(flow,sizeof(flow));
    }
    surface_t img=surface_make_linear(flow,FMT_IA8,64,32);
    rdpq_texparms_t repeat={.s={.repeats=REPEAT_INFINITE},.t={.repeats=REPEAT_INFINITE}};
    rdpq_tex_upload(TILE0,&img,&repeat);
}

static void camp_cascade(bool reflect) {
    bool mirror=reflect && eye_z>42 && in_view(108,-3,42,12);
    atlas_end();
    light_ink(light.stone,light.ambient);
    light_texture(false);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    atlas_upload(14,NULL);
    camp_backing();
    submit();
    if(mirror) {
        light_solid();
        t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
        camp_reflected_bank();
        submit();
        t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    }
    atlas_end();
    light_ink(light.water,light.reflection);
    light_texture(true);
    waterfall_texture();
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    int flow=(int)(fmodf(clock_s*43.f,32.f)*32);
    static const struct {float z,h;int v;Color tint;} fall[]={
        {40.07f,CAMP_RISE+.07f,0,0xf7ffff},{40.30f,9.82f,8,0xc7f5f4},
        {41.09f,5.64f,43,0xbfeff5},{41.93f,1.23f,70,0xc8f5f1},
        {42.29f,.21f,76,0xf2ffff}
    };
    for(unsigned i=1;i<sizeof(fall)/sizeof(*fall);i++) {
        float m=fall[i-1].z,n=fall[i].z,hi=fall[i-1].h,lo=fall[i].h;
        camp_strip(P(103.86f,hi,m),P(112.14f,hi,m),P(112.14f,lo,n),P(103.86f,lo,n),
                   0,fall[i-1].v*32-flow,2048,fall[i].v*32-flow,fall[i-1].tint,fall[i].tint);
    }
    if(mirror) {
        Pt left=P(103.86f,-.02f,42.35f),right=P(112.14f,-.02f,42.35f);
        for(int i=1;i<=21;i++) {
            float dx=camp_refraction(i),h=-i*.5f,z=42.35f+h*.213f;
            Pt l=P(103.86f+dx,h,z),r=P(112.14f+dx,h,z);
            int u=(int)(dx*132);
            camp_strip(left,right,r,l,u,(i-1)*112+flow,u+2048,i*112+flow,
                       i<=2?0xfaffff:0xceffff,i==21?0xf8ffff:0xb1eeff);
            left=l;right=r;
        }
    }
    submit();
    rdpq_mode_blender(0);
}

static void camp_foam(float dist);
static void camp_spray(void) {
    if(!camp_visible())return;
    // Clumps of fern grow on the outcrops on either side of the stream.
    for(int i=0;i<4;i++)for(int j=0;j<2;j++) {
        int x=(j?112:102)+(j?1:-1)*(i&1)*2,z=36+2*i;
        Pt p=crest(x+2,z),q=crest(x,z+2);
        float w=1.08f+.21f*i;
        float u=(p.x+q.x)*.5f,y=(p.y+q.y)*.5f,v=(p.z+q.z)*.5f;
        tex(TROPICAL,32,0,32,32,P(u-w,y+1,v+.18f),P(u+w,y+1,v-.18f),
            P(u+w,y-.63f,v),P(u-w,y-.63f,v),0xfdffba,0x739879);
        tex(TROPICAL,0,0,32,32,P(u-1,y+.31f,v+1.08f),P(u+1,y+.31f,v+1.08f),
            P(u+.41f,y-.33f,v),P(u-.41f,y-.33f,v),0xd3f685,0x71ad61);
    }
    camp_foam((eye_x-108)*(eye_x-108)+(eye_z-40)*(eye_z-40));
}

static void camp_foam(float dist) {
    if(dist>42*42)return;
    // Share every crest and skirt edge. Individual splashes can stretch
    // apart as they move without leaving notches along the top of the falls.
    Pt lip={0},curl={0},drop={0},foot={0},foam={0};
    for(int i=0;i<=17;i++) {
        float u=103.86f+i*(8.28f/17);
        float wave=wave_sin(clock_s*3.06f+1.13f*i);
        float swell=wave_sin(clock_s*4.38f-2.29f*i);
        Pt a=P(u,CAMP_RISE+.052f,39.62f);
        Pt b=P(u,CAMP_RISE+.16f+.038f*wave+.026f*swell,40.08f);
        Pt c=P(u,CAMP_RISE-.48f+.105f*wave,40.33f);
        Pt d=P(u,.56f+.14f*swell,42.27f);
        Pt e=P(u,.069f,43.53f+.28f*wave+.122f*swell);
        if(i) {
            gradient(lip,a,b,curl,0xc1f2ef,0xeeffff);
            gradient(curl,b,c,drop,0xffffff,0xc8f7f5);
            gradient(foot,d,e,foam,0xfaffff,0xa9e7d9);
        }
        lip=a;curl=b;drop=c;foot=d;foam=e;
    }
    for(int i=0;i<17;i++) {
        unsigned r=seed(i,108);
        float u=104.18f+i*.48f;
        float wave=wave_sin(clock_s*3.06f+4.22f*i);
        float k=fmodf(clock_s*(.83f+(r&7)*.033f)+((r>>7)&127)*.0078125f,1.f);
        float y=10.08f-(k+k*k)*4.76f,z=40.32f+(10.08f-y)*.19f;
        float len=fminf(y-.39f,.55f+1.63f*k);
        float w=.10f+.035f*((r>>5)&3);
        gradient(P(u,y,z),P(u+w*.46f,y,z),
                 P(u+w,y-len,z+len*.19f),P(u-.023f,y-len,z+len*.19f),
                 0xb6e0e4,0xefffff);
        if(dist<23*23) {
            if(eye_y>CAMP_RISE) {
                float v=32.42f+6.95f*k;
                float h=CAMP_RISE+.048f;
                float s=(.12f+.41f*k)*(1.f-wave*.28f);
                float a=u+.09f*wave;
                gradient(P(a,h,v),P(a+w,h,v-.025f),P(a+w*.64f,h,v+s),
                         P(a+w*.28f,h,v+s),0x8ad5c7,0xd7fff9);
            }
            float dz=fmodf(2*k,1.f),air=4*dz*(1-dz);
            float size=(.036f+((r>>9)&3)*.014f)*air;
            crystal_flash(u+.15f*wave,.25f+air*(.83f+.21f*wave),42.36f+dz*1.17f,size);
        }
    }
}
