// Five Crystal Cave maps share the field's collision quadrants and ledge
// cache. Only the foam, sparkling facets, exits and movable rocks are
// submitted anew each frame. Blocks with two half-pillars are drawn once.
enum { SHALE, CORAL, QUARTZ, NEEDLE, SHARDS, GEODE, OPEN_CUT, KNOLL };

static int crystal_kind(int x,int z) {
    // Same chip in several different metatiles. Bits run NW, NE, SW, SE
    // like the source's tilecoll entries. Distinguish rust from blue chips.
    static const uint8_t chips[0x60]={
        [0x10]=0x3c,[0x15]=0x28,[0x20]=7, [0x21]=3, [0x22]=11,
        [0x24]=5,[0x25]=2,[0x26]=10,[0x27]=1,[0x28]=13,[0x29]=12,[0x2a]=14,[0x2b]=4,
        [0x2c]=0x70,[0x2d]=0x30,[0x2e]=0xb0,[0x2f]=8,
        [0x30]=0x50,[0x31]=0x20,[0x32]=0xa0,[0x33]=0x10,
        [0x34]=0xd0,[0x35]=0xc0,[0x36]=0xe0,[0x37]=0x40,[0x3b]=0x80,
        [0x5b]=2,[0x5c]=1,[0x5d]=2,[0x5e]=1
    };
    int b=block_at(x,z);
    if(b==0x3f)return KNOLL;
    // The cave-in and both waterfalls are live surfaces, never cached.
    if(b==0x38 || ((x&~3)==116 && (z&~3)==88))return OPEN_CUT;
    if((unsigned)b>=sizeof(chips))return SHALE;
    unsigned mask=1<<((z&2)+((x&2)>>1));
    if(chips[b]&mask)return CORAL;
    if(chips[b]&(mask<<4))return QUARTZ;
    if(b==0x11 || b==0x15 || b==0x1e)return NEEDLE;
    if(b==0x12 || b==0x47 || b==0x54)return SHARDS;
    if(b==0x4a)return GEODE;
    return SHALE;
}

// Broad planes use the bright patch of the existing 64x32 stone page.
// A single highlight runs up the cleaved front face while its neighbour
// picks up the deep reflected blue from the lake.
static void crystal_cut(float x,float y,float z,float r,float h,float lean,int kind) {
    static const Color ore[][7]={
        {0x5b3549,0xe79b71,0xf7a26b,0xbc684c,0x95514a,0xe69960,0xbf6e4f},
        {0x183452,0x719db4,0x83cce3,0x5682b0,0x48568f,0x76aecc,0x42759b},
        {0x173462,0x31a1bd,0x86eff3,0x4781d9,0x3f589b,0x54d7f1,0x2e75c8}
    };
    unsigned bits=seed((int)x,(int)z);
    const Color *c=ore[kind-CORAL];
    Pt foot[6],rim[6];
    float drift=.057f*((int)(bits&7)-4);
    for(int i=0;i<6;i++) {
        static const float ax[]={1,.5f,-.5f,-1,-.5f,.5f};
        static const float az[]={0,.866f,.866f,0,-.866f,-.866f};
        float a=(ax[i]+drift*az[i])*r,b=(az[i]-drift*ax[i])*r;
        float edge=(kind==NEEDLE?.833f:.648f)+.017f*((bits>>(i*2))&7);
        // A crystal can straddle the lip of a gallery. Seat each facet
        // independently so the downhill side never hangs above the bed.
        foot[i]=P(x+a,fminf(y,ground_y(x+a,z+b))-.179f,z+b);
        rim[i]=P(x+a*edge+lean*.72f,y+h*(.594f+.055f*((bits>>(i*3))&3)),z+b*edge);
    }
    Pt tip=P(x+lean,y+h,z+.107f*r);
    for(int i=0;i<6;i++) {
        int j=(i+1)%6;
        Color face=c[i+1];
        // Vary the tail of the gradient to keep the facets legible at
        // grazing angles and on the lower-grade N64 framebuffer.
        Color toe=color_mix(c[0],face,i&1?73:41);
        tex(14,kind==NEEDLE?27:4,3,5,6,rim[i],rim[j],foot[j],foot[i],face,toe);
        tex(14,28,5,3,3,tip,tip,rim[j],rim[i],kind==CORAL?0xffc389:0xe6ffff,
            color_mix(face,kind==CORAL?0xfead65:0xe6ffff,(int[]){5,192,51,96,20,135}[i]));
    }
}

// A freestanding outcrop occupies four collision squares. Give it one
// crown and a low, broken skirt down to the bedrock on all sides.
static void cave_outcrop(int x,int z) {
    unsigned bits=seed(x,z);
    float base=ground_y(x+2,z+2);
    float crown=base+1.39f+.033f*(bits&7);
    Pt toe[8],shoulder[8],top[8];
    for(int i=0;i<8;i++) {
        unsigned n=bits>>(3*i);
        float r=(i&1?2.16f:1.92f)+.028f*(n&7);
        float u=x+2+dx[i]*r,v=z+2+dz[i]*r;
        toe[i]=P(u,fminf(ground_y(u,v),base)-.14f,v);
        shoulder[i]=P(u-.25f*dx[i],crown-.64f+.032f*((n>>2)&7),v-.3f*dz[i]);
        top[i]=P(x+1.96f+dx[i]*(r-.62f),crown-.036f*(n&7),z+2+dz[i]*(r-.65f));
    }
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Color rim=shade(0xd6a586,205+((bits>>(3*i))&47));
        tex(14,i*8,10,24,22,shoulder[i],shoulder[j],toe[j],toe[i],shade(rim,167),0x522d42);
        tex(14,i*8,1,24,10,top[i],top[j],shoulder[j],shoulder[i],rim,shade(rim,216));
        Pt peak=P(x+2.18f,crown+.13f,z+1.77f);
        tex(0,0,i*3,18,14,peak,peak,top[j],top[i],0xb38268,shade(rim,190));
    }
}

static void crystal_block(int x,int z) {
    if(vault_rim(x,z))return;
    int k=crystal_kind(x,z);
    if(k==KNOLL) {
        if(!((x|z)&2))cave_outcrop(x,z);
        return;
    }
    if(k==SHALE) {
        if(terrace_bank(x,z))terrace_cap(x,z);
        else cavern_wall(x,z);
        return;
    }
    if(k==OPEN_CUT)return;
    unsigned r=seed(x,z);
    float y=ground_y(x+1,z+1);
    float delta=(r&7)*.049f;
    if(k==CORAL && x>150 && z>140)k=QUARTZ;
    if(k==CORAL || k==QUARTZ) {
        crystal_cut(x+1,y,z+1,1.014f,(k==CORAL?1.06f:1.227f)+delta,1.4f*delta-.21f,k);
    } else if(k==NEEDLE) {
        if(z&2)return;
        bool short_one=block_at(x,z)==0x1e && !(x&2);
        crystal_cut(x+1,y,z+(short_one?1:2),.877f,(short_one?1.98f:3.43f)+delta,
                    delta-.185f,NEEDLE);
        if(!short_one)crystal_cut(x+1.31f,y,z+3.006f,.561f,1.91f,.437f,NEEDLE);
    } else if(!((x|z)&2)) {
        if(k==GEODE)crystal_cut(x+2,y,z+2,1.87f,2.28f,.09f,QUARTZ);
        else {
            crystal_cut(x+2,y,z+1.741f,.948f,4.065f+delta,delta-.25f,NEEDLE);
            for(int i=-1;i<=1;i+=2)
                crystal_cut(x+2+i*.745f,y,z+2.51f,.681f,2.43f+i*.39f,i*.841f,NEEDLE);
        }
    }
}

static float crystal_cover(int x,int z) {
    int k=crystal_kind(x,z);
    if(k==OPEN_CUT || (k==SHALE && terrace_bank(x,z)))return 0;
    if(k==CORAL || k==QUARTZ)return 1.45f;
    if(k==KNOLL)return 1.76f;
    return k==GEODE?2.27f:4.25f;
}

static void crystal_light(int area) {
    full_daylight=false;
    bool cold=area==CRYSTAL_TREASURE || area==CRYSTAL_B1F;
    light.fog=cold?0x162241:0x302039;
    light.ambient=0x12152b;
    light.stone=0xeee3ff;
    light.actor=0xeae6fc;
    light.bounce=0x242237;
    light.water=0xb6deff;
    light.reflection=0x0c1f37;
}

static void bind_ocean(void);
static inline void uv_point(Pt p,int u,int v,Color color);

// Match the source pools exactly, including the dark Dive square in B2F.
// A narrow skirt runs under dry tiles. Always use the same 4x4 lattice
// across the falls and pool to avoid T-junctions on the RDP.
static bool crystal_pool(int b) {
    return b==0x14 || (b>=0x16 && b<=0x1b) || b==0x1f || b==0x38 || b==0x49;
}

static void crystal_water(void) {
    if(game->area!=CRYSTAL_1F && game->area!=CRYSTAL_B1F && game->area!=CRYSTAL_B2F)return;
    const ShoreArea *a=&shores[game->area];
    bind_ocean();
    const uint8_t *cell=a->blocks;
    int stride=a->w>>2;
    for(int z=a->z;z<a->z+a->d;z+=4)for(int x=a->x;x<a->x+a->w;x+=4,cell++) {
        int block=*cell;
        if(!crystal_pool(block) &&
           (x==a->x || !crystal_pool(cell[-1])) && (x+4>=a->x+a->w || !crystal_pool(cell[1])) &&
           (z==a->z || !crystal_pool(cell[-stride])) && (z+4>=a->z+a->d || !crystal_pool(cell[stride])))continue;
        if(!in_view(x+2,crystal_level(x,z+2),z+2,4.54f))continue;
        bool cascade=block==0x38;
        float l=x,r=x+4,m=z,n=z+4;
        float hi=crystal_level(x,m),lo=crystal_level(x,n);
        Color top=cascade?0xc3f6ff:0x4086d0;
        Color bottom=cascade?(z==32?0xf4ffff:0x8adfea):top;
        int s=((x*8)&63)*32,t=((z*7)&31)*32;
        int u=s+32*32,v=t+28*32;
        if(cascade){t-=(int)(fmodf(clock_s*28,32.f)*32);v=t+28*32;}
        if(block==0x49) {
            // Four sloping strips meet a dark centre. Reuse the four
            // exact outer edges from the adjacent pool quads: splitting
            // an edge here can leave single-pixel cracks on the RDP.
            if(count>BATCH-20)submit();
            for(int i=0;i<4;i++)for(int j=0;j<4;j++) {
                int k=(2*(i+(j<2))+1)&7;
                int radius=j&1?1:2;
                int a=2+(dx[k]<0?-radius:radius),b=2+(dz[k]<0?-radius:radius);
                uv_point(P(x+a,0,z+b),s+a*256,t+b*224,j&1?0x182958:top);
            }
            for(int j=0;j<4;j++) {
                int a=j<2?3:1,b=(j&1)?3:1;
                uv_point(P(x+a,0,z+b),s+a*256,t+b*224,0x182958);
            }
            continue;
        }
        if(count>BATCH-4)submit();
        uv_point(P(r,hi,m),u,t,top);uv_point(P(r,lo,n),u,v,bottom);
        uv_point(P(l,hi,m),s,t,top);uv_point(P(l,lo,n),s,v,bottom);
    }
    submit();atlas_end();
    light_ink(light.stone,light.ambient);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}

static void crystal_flash(float x,float y,float z,float r) {
    for(int i=0;i<2;i++) {
        float w=i?r:.226f*r,h=i?.25f*r:1.42f*r;
        quad(P(x,y+h,z),P(x+w*cs,y,z-w*sn),P(x,y-h,z),P(x-w*cs,y,z+w*sn),0xf2ffff);
    }
}

static void crystal_foam(float x) {
    if(!in_view(x,3.25f,32,6.88f))return;
    // The two blue-veined wall blocks carry tiny deposits, sheltered
    // behind the spray. The actor can still cross the full pool below.
    for(int i=-1;i<=1;i+=2) {
        float u=x+i*2.89f;
        float y=.115f;
        float h=i==1?1.78f:1.21f;
        int glint=ease(wave_sin(2.75f*clock_s+u),.61f,.96f)*230;
        cavern_prism(u,y,35.94f,h,.47f,.26f*i,.39f,0,glint);
        cavern_prism(u+.44f*i,y-.054f,35.96f,.61f*h,.28f,.36f*i,.43f,0,glint/2);
    }
    // White water at the crest and a widening fan of foam at the foot.
    gradient(P(x-1.995f,6.518f,27.34f),P(x+1.995f,6.518f,27.34f),
             P(x+1.995f,6.857f,28),P(x-1.995f,6.857f,28),0x67c7fb,0xf3ffff);
    gradient(P(x-1.995f,6.857f,28),P(x+1.995f,6.857f,28),
             P(x+1.995f,6.251f,28.5f),P(x-1.995f,6.251f,28.5f),0xf3ffff,0x9ceaf3);
    for(int i=0;i<14;i++) {
        unsigned r=seed(i,x);
        float u=x-1.766f+.264f*i;
        float t=fmodf(clock_s*(.74f+.02f*(r&7))+.016f*((r>>7)&63),1.f);
        float z=28+7.73f*t;
        float h=crystal_level(x,z)+.057f;
        float length=fminf(36-z,1.05f+t*1.39f);
        float w=(i%3?.16f:.285f)*(1-.354f*t);
        gradient(P(u,h,z),P(u+w*.3f,h,z),
                 P(u+w,h-length*.8125f,z+length),P(u-.018f,h-length*.8125f,z+length),
                 0x80d3e8,0xf2ffff);
        float a=.381f*wave_sin(i*6.64f+clock_s*3.23f),v=36.421f+a;
        gradient(P(u-.25f,.202f,35.88f),P(u+.29f,.168f,35.88f),
                 P(u+.24f,.053f,v+.69f),P(u-.19f,.051f,v+.69f),0xfaffff,0x65b9e3);
        if(i%3)crystal_flash(u,.12f+(3.96f+a)*t*(1-t),36+.845f*t,.126f*(1-t));
    }
}

// Same cut stone for the live cave-in, Strength boulders and the vault.
// Stagger the cleavage plane and vary the slope of each facet.
static void crystal_boulder(float x,float z,float size,unsigned bits) {
    float y=ground_y(x,z);
    bool blue=game->area==CRYSTAL_TREASURE;
    // Keep the movable rock planted, including during a push. The brown
    // cave-in sits on a ledge, so its shadow stays inside the rubble.
    disc(x,y+.023f,z+.045f,1.013f*size,1.045f*size,blue?0x18334a:0x492d38);
    float lean=.035f*((int)(bits&7)-4);
    Pt foot[6],rim[6];
    for(int i=0;i<6;i++) {
        int k=(int[]){0,1,3,4,5,7}[i];
        float u=(dx[k]+lean*dz[k])*size,v=(dz[k]-lean*dx[k])*size;
        foot[i]=P(x+(blue?1.037f:.92f)*u,y-.142f,z+(blue?1.32f:1.046f)*v);
        rim[i]=P(x+(blue?.868f:.761f)*u,y+size*(.71f+.047f*((bits>>(i*3))&7)),z+(blue?1.03f:.785f)*v);
    }
    Pt p=P(x+lean,y+(1.434f+.021f*((bits>>12)&7))*size,z-.079f);
    for(int i=0;i<6;i++) {
        int j=(i+1)%6;
        unsigned t=(unsigned[]){154,215,234,160,197,238}[i];
        Color c=shade(blue?0x7cdfef:0xe5926c,t);
        gradient(rim[i],rim[j],foot[j],foot[i],c,blue?0x173956:0x5b3348);
        gradient(p,p,rim[j],rim[i],blue?0xd6ffff:0xffd599,shade(c,i&1?225:154));
    }
    float t=wave_sin(clock_s*2.5f+.32f*(bits&255));
    if(blue && t>.81f)crystal_flash(x+.21f,p.y,z,(t-.81f)*.85f);
}

static void crystal_passage(int index,bool south) {
    int area=game->area;
    const ShoreWarp *w=shore_exit(area,index);
    if(!w)return;
    float x=shore_x(area,w->x),z=shore_z(area,w->z);
    if(!visible(x,z,3.59f))return;
    float y=ground_y(x,z)+.052f;
    int s=south?1:-1;
    bool blue=area==CRYSTAL_TREASURE || area==CRYSTAL_B2F || area==NAVEL;
    cave_portal(x,y,z,s,false,blue);
    float edge=z+.883f*s;
    if((eye_z-edge)*s>0)return;
    float a=y+1.84f,b=y+2.33f;
    gradient(P(x-.98f,a,edge),P(x+.98f,a,edge),P(x+.98f,y,edge),P(x-.98f,y,edge),
             0x0b0d20,blue?0x24364e:0x302340);
    quad(P(x-.49f,b,edge),P(x+.49f,b,edge),P(x+.98f,a,edge),P(x-.98f,a,edge),0x0b0d20);
}

// Carry the same chipped edge all the way around the shaft, even on the
// slight slope in the Fukuhara tunnel. The lower rungs narrow into shade.
static void ladder_well(float x,float y,float z) {
    // The return warp puts Orange .57 units south of centre. Leave a
    // solid strip of floor there for her feet and the contact shadow.
    static const float corner[8][2]={
        {-.63f,-.89f},{.66f,-.89f},{.91f,-.55f},{.91f,.26f},
        {.61f,.49f},{-.52f,.49f},{-.91f,.31f},{-.91f,-.62f}
    };
    bool frost=field_district==DIST_MT_NAVEL;
    Color lip=frost?0xc6efff:0xd39377,rock=frost?0x345c8c:0x5c3741;
    Pt outer[8],rim[8],well[8],center=P(x,y+.017f,z);
    unsigned bits=seed(x,z);
    for(int i=0;i<8;i++) {
        float u=corner[i][0],v=corner[i][1];
        float h=y+.109f+.015f*((bits>>(i*2))&3);
        outer[i]=P(x+u,y-.18f,z+v);
        rim[i]=P(x+.85f*u,h,z+.85f*v);
        well[i]=P(x+.69f*u,center.y,z+.69f*v);
    }
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Color c=shade(lip,206+((bits>>(i*3))&47));
        gradient(rim[i],rim[j],outer[j],outer[i],c,rock);
        gradient(rim[i],rim[j],well[j],well[i],shade(rock,185),0x16122a);
        tri(well[i],well[j],center,0x100f23);
    }
    for(int j=0;j<2;j++) {
        float w=.505f-.104f*j;
        floor_rect(x-w,y+.045f,z-.219f+j*.365f,2*w,.128f-j*.037f,j?0x51334a:0xa46249);
    }
}

static void crystal_ladder(int index,bool rising) {
    int area=game->area;
    const ShoreWarp *w=shore_exit(area,index);
    float x=shore_x(area,w->x),z=shore_z(area,w->z);
    if(!visible(x,z,3.92f))return;
    float y=ground_y(x,z)+.071f;
    float h=rising?3.85f:.84f;
    if(!rising)ladder_well(x,y,z);
    float edge=z-.574f;
    for(int i=-1;i<=1;i+=2) {
        float u=x+i*.543f;
        if(area==CRYSTAL_B1F)for(int k=0;k<2;k++) {
            // The ends of these brackets sink into the folds of the wall.
            float v=y+.394f+2.57f*k;
            box(u-.07f,v,z-1.79f,.14f,.144f,1.208f,0x77524a);
            box(u-.093f,v,edge-.126f,.186f,.144f,.25f,0x816265);
        }
        box(u-.074f,y-.112f,edge-.11f,.148f,h+.216f,.208f,0xbf774c);
        box(u-.09f,y+h-.221f,edge-.126f,.18f,.166f,.25f,0xd4b594);
    }
    for(int j=0;j<(rising?9:2);j++) {
        float t=y+.162f+j*.428f;
        box(x-.556f,t,edge-.025f,1.113f,.129f,.189f,0xedab65);
    }
}

static void crystal_minerals(void) {
    y_base=0;
    submit();
    light_ink(0xfff9ff,0x110e22);
    light_solid();
    switch(game->area) {
    case CRYSTAL_1F:
        cavern_exit(CRYSTAL_1F,1);
        crystal_ladder(2,false);
        crystal_passage(3,false);
        break;
    case CRYSTAL_B1F:
        crystal_ladder(1,true);
        crystal_foam(174);crystal_foam(190);
        break;
    case CRYSTAL_GATE:
        cavern_exit(CRYSTAL_GATE,1);
        crystal_passage(2,false);
        cavern_exit(CRYSTAL_GATE,3);
        if(tile(117,91)=='#' && visible(118,90,3.76f))
            for(int z=89;z<=91;z+=2)for(int x=117;x<=119;x+=2)
                crystal_boulder(x,z,z==89?1.55f:1.28f,seed(x,z));
        break;
    case CRYSTAL_B2F:
        crystal_passage(1,false);
        if(in_view(46,.2f,198,2.71f)) {
            for(int j=0;j<7;j++) {
                float t=fmodf(clock_s*.71f+j*.794f,1.f),u=46+1.087f*dx[j],v=198+.82f*dz[j];
                float h=.083f+.46f*t,r=.03f+.034f*t;
                quad(P(u,h+r,v),P(u+r*cs,h,v-r*sn),P(u,h-r,v),P(u-r*cs,h,v+r*sn),
                     t<.76f?0xafeafd:0x597ab5);
            }
        }
        break;
    case CRYSTAL_TREASURE:
        crystal_passage(1,true);
        // A few chips at the feet of the sidewalls, outside every rock
        // lane. Keep the two pickup squares and push destinations clear.
        for(int i=0;i<3;i++) {
            float x=i==1?180.37f:171.63f,z=(float[]){169.54f,174.1f,177.1f}[i];
            if(!visible(x,z,1.35f))continue;
            float y=ground_y(x,z)+.98f,lean=i==1?-.17f:.17f;
            cavern_prism(x,y,z,.72f+i*.07f,.286f,lean,.08f,0,36);
            cavern_prism(x,y,z+.34f,.51f,.19f,-lean,.15f,0,0);
        }
        break;
    default:break;
    }
    const ShoreArea *a=&shores[game->area];
    const uint8_t *cell=a->blocks;
    for(int z=a->z;z<a->z+a->d;z+=4)for(int x=a->x;x<a->x+a->w;x+=4,cell++) {
        int b=*cell;
        if(b!=0x11 && b!=0x15 && b!=0x12 && b!=0x47 && b!=0x54)continue;
        float u=x+(b==0x11 || b==0x15?1:2),v=z+2;
        float d=(u-eye_x)*(u-eye_x)+(v-eye_z)*(v-eye_z);
        if(d>25*25)continue;
        float spark=wave_sin(clock_s*2.92f+x*7.21f+z*4.73f);
        if(spark<.57f)continue;
        float h=(u==x+1?3.43f:4.065f)+(seed(x,z)&7)*.049f;
        crystal_flash(u+sn*.23f,ground_y(x+1,z+1)+h,v-.181f+cs*.23f,(spark-.57f)*.69f);
    }
    submit();light_ink(light.stone,light.ambient);
}
