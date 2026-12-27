// The camera moves continuously. Only the visible list, wind and lights
// change each frame. Bake the same fixed-point quads once on first sight.
enum { LAND_RUNS=14+8+7*2+41 };
static struct {
    const T3DVertPacked *mesh;
    uint8_t next,quads;
} spans[LAND_RUNS+1];
static uint8_t head[BASALT+1],runs;
static void queue_span(int page,const T3DVertPacked *mesh,unsigned n) {
    assert(n>0 && n<=16 && (unsigned)page<=BASALT && runs<LAND_RUNS);
    int j=++runs;
    spans[j].mesh=mesh;
    spans[j].next=head[page];
    spans[j].quads=n;
    head[page]=j;
    arena_pages|=1u<<page;
}
static void arena_quads(const T3DVertPacked *mesh,int n) {
    t3d_vert_load(mesh,0,4*n);
    t3d_quad_draw_unindexed(0,n);
    t3d_tri_sync();
}
static void arena_submit(int page) {
    for(unsigned j=head[page];j;j=spans[j].next) {
        arena_quads(spans[j].mesh,spans[j].quads);
    }
}

// Field and stage vertices share the same world origin. Keep even the
// far row at the same resolution, including its alternating texture UVs.
static void ground_quad(T3DVertPacked *dst,int i,int j,bool beach,int terrain) {
    float v=origin_z,x=origin_x+i*3,z=v+j*3;
    float a=x+(i&1)*3,b=x+3-(i&1)*3;
    float c=z+(j&1)*3,d=z+3-(j&1)*3;
    // Shared edge colours also match when the two look-back shots
    // see through the clearing from opposite sides.
    Color top=fabsf(c-v)>6.1f?0x9dbde4:0xd3ddeb;
    Color low=fabsf(d-v)>6.1f?0x9dbde4:0xd3ddeb;
    if(beach) {
        top=fabsf(c-v)>6.1f?0xeee3cc:0xffefdb;
        low=fabsf(d-v)>6.1f?0xeee3cc:0xffefdb;
    }
    if(terrain) {
        static const Color tint[]={0,0xffce78,0x8aff8c,0xff9fe2,0xcb82eb};
        top=color_mix(top,tint[terrain],fabsf(c-v)>4.5f?46:160);
        low=color_mix(low,tint[terrain],fabsf(d-v)>4.5f?46:160);
    }
    quad_vertices(dst,beach?32:0,0,beach?32:16,beach?32:16,P(a,0,c),P(b,0,c),P(b,0,d),P(a,0,d),top,low);
}
static void clearing_init(void) {
    if(grove_use!=GROVE_BATTLE) {
        for(int i=0;i<7;i++)land->palm[i].prepared=0;
        for(int i=0;i<41;i++)land->shrub[i].facing=0;
        memset(land->waves,0,sizeof(land->waves));
        land->terrain=255;
        grove_use=GROVE_BATTLE;
    }
}
static void prepare_clearing(bool beach,int terrain,bool reverse) {
    const float u=origin_x,v=origin_z;
    clearing_init();
    unsigned key=terrain+(beach?8:0);
    if(land->terrain!=key) {
        memset(land->baked,0,sizeof(land->baked));
        land->terrain=key;
    }
    runs=0;
    memset(head,0,sizeof(head));
    int extent=cam_dist>13?7:4;
    int end=cam_dist>13?7:reverse?5:3;
    for(int i=-extent;i<extent;i++) {
        int lo=end,hi=-5;
        float x=u+i*3;
        for(int j=-4;j<end;j++) {
            if(!in_frustum(x+1.5f,0,v+j*3+1.5f,2.17f,.385f))continue;
            if(j<lo)lo=j;
            hi=j;
        }
        if(hi<lo)continue;
        T3DVertPacked *row=land->ground[7+i];
        unsigned bits=land->baked[7+i];
        for(int j=lo;j<=hi;j++)if(!(bits&(1u<<(j+4)))) {
            ground_quad(row+2*(6-j),i,j,beach,terrain);
            bits|=1u<<(j+4);
        }
        T3DVertPacked *p=row+2*(6-hi);
        if(bits!=land->baked[7+i]) {
            land->baked[7+i]=bits;
            data_cache_hit_writeback(p,64*(hi-lo+1));
        }
        queue_span(0,p,hi-lo+1);
    }
    for(int i=-4;i<4;i++) {
        int lo=3,hi=-1;
        float x=u+i*10;
        for(int j=0;j<3;j++) {
            if(!in_frustum(x+5,-.48f,v-12-j*7-3.5f,6.2f,.385f))continue;
            if(j<lo)lo=j;
            hi=j;
        }
        if(hi<lo)continue;
        T3DVertPacked *row=land->sea[4+i];
        for(int j=lo;j<=hi;j++)if(!(land->waves[4+i]&(1u<<j))) {
            float z=v-12-j*7;
            T3DVertPacked *q=row+2*(2-j);
            quad_vertices(q,0,0,64,32,P(x,-.48f,z-7),P(x+10,-.48f,z-7),
                P(x+10,-.48f,z),P(x,-.48f,z),0xc9ebfe,0xfffffe);
            land->waves[4+i]|=1u<<j;
            data_cache_hit_writeback(q,64);
        }
        queue_span(10,row+2*(2-hi),hi-lo+1);
    }
}

// Keep the wall and its pools of crystal light in the battle ground's
// coordinate frame. A reverse cut sees the other side of the same chamber.
// Each row is a half-unit x/z, height in tenths, and mineral color.
static const int8_t chamber_lodes[][4]={
    {-14,-13,19,0},{-6,-20,10,1},{3,-20,19,0},{18,-9,9,1},
    {19,3,18,0},{12,16,13,1},{2,19,21,0},{-10,17,10,0},
    {-18,9,20,1},{-19,-3,9,0}
};
enum { LODES=sizeof(chamber_lodes)/sizeof(*chamber_lodes) };
_Static_assert(sizeof(land->shrub[0].crown)==16*64,"One RSP load per wall section");

static void chamber_light(void) {
    full_daylight=false;
    light.fog=0x28223b;
    light.ambient=0x22162c;
    light.stone=0xb1abd7;
    light.bounce=0x291a36;
    light.actor=0xd4c4de;
    light.water=0xb6deff;
    light.reflection=0x0c1f37;
}

static void slab_corner(T3DVertPacked *q,int n,int i,int j,Color c) {
    // Jitter the shared UV endpoints. The floor stays welded, including
    // diagonals, without repeating a conspicuous symmetrical stone pattern.
    unsigned h=seed(i+4,j+91);
    int s=36*(i&1)+(h&27),t=22*(j&1)+((h>>8)&9);
    put_corner(q,n,P(origin_x+(i-5)*3,0,origin_z+(j-5)*3),c,s*32+8,t*32+8);
}

static void chamber_mesh(int terrain) {
    // The first eight shrub crowns each have exactly one RSP load of
    // space. Four adjacent columns per octant share the same fold edges.
    static const Color rock[]={0x130d26,0x876897,0x575182,0x876ea2,0x100822};
    static const uint8_t v[]={21,5,8,0},span[]={11,17,16,32};
    Pt a[5],b[5];
    for(int i=0;i<=32;i++) {
        int index=i&31;
        unsigned h=seed(index,91);
        float r=10.9f+.020f*(h&127),k=.012f*((h>>8)&127);
        float x=cosf(index*.19634954f),z=sinf(index*.19634954f);
        b[0]=P(origin_x+x*r,-.14f,origin_z+z*r);
        b[1]=P(origin_x+x*(r+.63f),.48f+.24f*k,origin_z+z*(r+.63f));
        b[2]=P(origin_x+x*(r+1.24f),1.24f+k,origin_z+z*(r+1.24f));
        b[3]=P(origin_x+x*(r+.19f),3.1f+1.47f*k,origin_z+z*(r+.19f));
        b[4]=P(origin_x+x*(r-2.14f),12.f,origin_z+z*(r-2.14f));
        if(i) {
            StageShrub *slice=land->shrub+((i-1)>>2);
            slice->facing=0; // require a fresh shrub if grass follows the cave
            T3DVertPacked *dst=slice->crown+8*((i-1)&3);
            int gain=127+((h>>16)&127);
            for(int j=0;j<4;j++) {
                Color lo=shade(rock[j],j==2?gain/2:gain);
                quad_vertices(dst+2*j,(h>>23)&31,v[j],32,span[j],
                    a[j+1],b[j+1],b[j],a[j],shade(rock[j+1],gain),lo);
            }
            if(!(i&3))data_cache_hit_writeback(slice->crown,sizeof(slice->crown));
        }
        memcpy(a,b,sizeof(a));
    }
    static const Color aura[]={0xa897ac,0xffce78,0x8aff8c,0xff9fe2,0xcb82eb};
    Color line[2][11];
    for(int i=0;i<=10;i++) {
        int x=(i-5)*3;
        Color *curr=line[i&1],*prev=line[!(i&1)];
        for(int j=0;j<=10;j++) {
            int z=(j-5)*3;
            float r=x*x+z*z;
            Color c=color_mix(aura[terrain],0x0b0718,(int)(244*ease(r,3,154)));
            for(int m=0;m<LODES;m++) {
                const int8_t *p=chamber_lodes[m];
                float u=x-p[0]*.5f,w=z-p[1]*.5f;
                float f=1-ease(u*u+w*w,0,26);
                if(f>0)c=color_mix(c,p[3]?0xeb65f8:0x25e2ff,(int)(f*p[2]*10));
            }
            curr[j]=c;
            if(!i || !j)continue;
            T3DVertPacked *q=land->ground[i-1]+2*(j-1);
            slab_corner(q,0,i,j-1,curr[j-1]);
            slab_corner(q,1,i,j,curr[j]);
            slab_corner(q,2,i-1,j-1,prev[j-1]);
            slab_corner(q,3,i-1,j,prev[j]);
        }
        if(i)data_cache_hit_writeback(land->ground[i-1],10*64);
    }
}

static void arena_floor_rows(void) {
    for(int i=0;i<10;i++) {
        int lo=10,hi=-1;
        for(int j=0;j<10;j++) {
            if(!in_frustum(origin_x+3*i-13.5f,0,origin_z+3*j-13.5f,2.17f,.385f))continue;
            if(j<lo)lo=j;
            hi=j;
        }
        if(hi>=lo)arena_quads(land->ground[i]+2*lo,hi-lo+1);
    }
}
// Fold the rim of the lake into the chamber wall, leaving a ledge under
// each cascade. These use the wall texture already resident in TMEM.
static void lake_ledge(float x,float z) {
    if(!arena_background(x,z) || !in_frustum(x,2.7f,z-1,4.85f,.385f))return;
    static const float edge[][3]={
        {-3.28f,5.99f,4.18f},{-2.13f,2.72f,5.18f},{-1.42f,1.94f,4.64f},
        {-1.08f,2.62f,4.41f},{.64f,2.50f,4.26f},{1.52f,1.80f,4.61f},
        {2.45f,2.93f,4.89f},{3.18f,5.99f,4.54f}
    };
    for(int j=0;j<7;j++) {
        if(count>BATCH-12)submit();
        int gain=156+(int)(seed(j,49)&79);
        for(int k=0;k<3;k++)for(int side=1;side>=0;side--) {
            const float *e=edge[j+side];
            float u=x+e[0],v=z-e[1];
            Pt p[]={P(u,e[2]+.64f,z-6.5f),P(u,e[2],v),
                    P(u,e[2]*.34f,v+.54f),P(u,-.22f,v+.89f)};
            static const Color ink[]={0x47395d,0x9583ae,0x55426d,0x251934};
            int s=(j%3*15+side*20)*32;
            uv_point(p[k],s,0,shade(ink[k],gain));
            uv_point(p[k+1],s,31*32,shade(ink[k+1],gain));
        }
    }
}

static void cave_arena(int terrain,float now,bool flooded) {
    clearing_init();
    if(land->terrain!=16+terrain) {
        land->terrain=16+terrain;
        chamber_mesh(terrain);
    }
    // The field uses the same 64x32 intensity page for its purple shale.
    // Submit immutable spans directly so only one texture upload is needed.
    light_ink(0x7b779d,0x221632);
    light_texture(false);
    rdpq_mode_filter(FILTER_BILINEAR);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    cavern_material();
    if(!flooded)arena_floor_rows();
    else if(game->area==CRYSTAL_B1F) {
        for(int i=-1;i<=1;i+=2)lake_ledge(origin_x+i*4.5f,origin_z-8.2f);
        submit();
    }
    light_ink(light.stone,light.ambient);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        float x=origin_x+(dx[i]+dx[j])*6,z=origin_z+(dz[i]+dz[j])*6;
        if(arena_background(x,z) && in_frustum(x,3,z,6.4f,.385f))
            arena_quads(land->shrub[i].crown,16);
    }
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    light_ink(0xfff9ff,0x120b20);
    light_solid();
    for(int i=0;i<LODES;i++) {
        const int8_t *p=chamber_lodes[i];
        float x=origin_x+p[0]*.5f,z=origin_z+p[1]*.5f,h=p[2]*.1f;
        if(!arena_background(x,z) || !in_frustum(x,h*.5f,z,1.52f,.385f))continue;
        float nx=-p[0]*.05f,nz=-p[1]*.05f,r=.16f*h;
        int glow=(int)(ease(wave_sin(now*2.844f+i*4.11f),.71f,.99f)*245);
        float base=flooded?-.18f:0;
        cavern_prism(x,base,z,h,r,nx*r,nz*r,p[3],glow);
        for(int j=-1;j<=1;j+=2) {
            float s=j*r;
            cavern_prism(x+s*nz*1.3f,base,z-s*nx*1.3f,h*(j>0?.72f:.53f),r*.64f,
                nx*r+nz*s*.72f,nz*r-nx*s*.72f,p[3],glow/2);
        }
        if(glow>136)
            glint(P(x+r*(nx+.47f*sn),.89f*h,z+r*(nz+.47f*cs)),(glow-136)*.00145f,.21f,0xfaffff);
    }
    submit();
    light_ink(light.stone,light.ambient);
}

// Tangelo Jungle. Keep two rings of the field's broadleaf trees in the
// existing shrub cache. A deep, blue-green bank shuts out the seascape.
// The remaining slots carry the bank and the fans at the forest edge.
static bool jungle_stage(const Duel *d) {
    return !d->practice && d->battle.environment!=BENV_CAVE &&
           d->battle.location==encounter_landmark(JUNGLE);
}
static void canopy_light(void) {
    full_daylight=false;
    light.stone=color_mix(light.stone,0x4e8b9c,89);
    light.ambient=color_mix(light.ambient,0x06565d,102);
    light.leaf=color_mix(light.leaf,0x7cb2b1,76);
    light.leaf_shade=color_mix(light.leaf_shade,0x0c3e37,68);
    light.bounce=color_mix(light.bounce,0x0c2918,75);
}
static void canopy_tree(T3DVertPacked *leaves,T3DVertPacked *trunk,float x,float z,unsigned h,bool far) {
    float k=(far?1.76f:1.07f)+(h&7)*.069f;
    float y=(far?1.91f:-.22f)+((h>>4)&7)*.22f;
    // At the forest floor only the rounded tops of the bushes emerge.
    if(!trunk) {k+=.29f;y=-3.89f*k;}
    float a=x+((int)(h>>9&15)-7)*.126f,b=z+((int)(h>>15&15)-7)*.097f;
    Pt ring[3][6];
    crown_shape(ring,a,y,b,k,h);
    Color top=h&16?0xfeffbb:0xceffdc;
    for(int j=0;j<6;j++) {
        int l=(j+1)%6;
        Color mid=shade(top,163+(h>>(j*4)&63));
        quad_vertices(leaves+2*j,0,0,32,18,ring[0][j],ring[0][l],ring[1][l],ring[1][j],top,mid);
        quad_vertices(leaves+12+2*j,32,14,32,18,ring[1][j],ring[1][l],ring[2][l],ring[2][j],mid,0x476878);
        if(!trunk)continue;
        float u=(ring[0][j].x-a)*.21f,v=(ring[0][j].z-b)*.21f;
        float s=(ring[0][l].x-a)*.21f,t=(ring[0][l].z-b)*.21f,r=y+3.72f*k;
        Color bark=shade(0xffdfaa,187+(int)(44*(v-u+t-s)));
        quad_vertices(trunk+2*j,32,1,30,30,P(a+u,r,b+v),P(a+s,r,b+t),
            P(x+s*1.86f,-.21f,z+t*1.86f),P(x+u*1.86f,-.21f,z+v*1.86f),bark,0x957859);
    }
    for(int j=0;j<2;j++) {
        Pt *r=ring[2*j];Color c=j?0x435d64:top;
        quad_vertices(leaves+24+4*j,0,0,32,18,r[0],r[1],r[2],r[3],c,c);
        quad_vertices(leaves+26+4*j,32,0,32,18,r[3],r[4],r[5],r[0],c,c);
    }
}
static void jungle_fan(T3DVertPacked *q,float x,float z,int sector,unsigned h,float size,int count) {
    static const int offset[]={2,-2,0,1,-1,3,0,1};
    Color tint=h&4?0xffec97:h&8?0xb6eb99:0xe2ffd3;
    for(int j=0;j<count;j++) {
        int i=(sector+4+offset[j])&7;
        float k=size*(.95f+((h>>(j*3))&7)*.042f);
        bool fan=j>5;
        float run=fan?0:(1.18f-j*.1f)*k;
        float tip=fan?.78f*k:(.57f+.249f*j)*k;
        float width=fan?1.78f*k:.436f*k;
        float a=x+dx[i]*run,b=z+dz[i]*run;
        float s=dz[i]*width,t=-dx[i]*width,f=fan?1:.67f;
        quad_vertices(q+2*j,fan?32:0,0,32,32,P(a-s,tip,b-t),P(a+s,tip,b+t),
            P(x+f*s,-.15f,z+f*t),P(x-f*s,-.15f,z-f*t),tint,0x4c876d);
    }
}
static T3DVertPacked *jungle_bush(int i) {
    return i<7?land->palm[i].leaf:land->shrub[40].crown;
}
static T3DVertPacked *jungle_frond(int i) {
    return i<7?land->palm[i].bark:land->shrub[40].base;
}
static void canopy_sector(int i) {
    StageShrub *bank=land->shrub+32+i;
    float s=dx[i],t=dz[i];
    for(int j=0;j<2;j++) {
        int n=i*2+j;
        unsigned h=seed(n,392);
        // Keep the path behind Cross clear of the closest trunks.
        // Stagger the gaps in the distant canopy.
        float l=(j?1:-1)*(1.59f+(h&15)*.118f);
        float r=10.19f+(h>>6&15)*.146f;
        if(i==6 && j)l=1.08f;
        float x=origin_x+s*r-t*l,z=origin_z+t*r+s*l;
        StageShrub *p=land->shrub+n;
        canopy_tree(p->crown,p->base,x,z,h,false);
        p->facing=0;
        r+=5.8f;
        l=l*1.36f-1.11f;
        p+=16;
        canopy_tree(p->crown,p->base,origin_x+s*r-t*l,origin_z+t*r+s*l,seed(n,302),true);
        p->facing=0;
        l=(j?1:-1)*(1.95f+.107f*(h>>17&15));
        if(i==6 && j)l=.43f;
        if(i==7 && !j)l=-1.21f;
        r=8.92f+.1f*(h>>13&7);
        jungle_fan(bank->crown+16*j,origin_x+s*r-t*l,origin_z+t*r+s*l,i,h,
                   i==6 && j?.95f:i==7 && !j?.75f:1.04f+(h>>11&7)*.093f,8);
        // Adjacent banks share their endpoints on an octagon.
        Pt e[2][4];
        for(int side=0;side<2;side++) {
            float f=(j+side-1)*.41421356f,u=s-t*f,v=t+s*f;
            e[side][0]=P(origin_x+13.2f*u,-.22f,origin_z+13.2f*v);
            e[side][1]=P(origin_x+17.8f*u,1.68f,origin_z+17.8f*v);
            e[side][2]=P(origin_x+20.5f*u,5.62f,origin_z+20.5f*v);
            e[side][3]=P(origin_x+18.8f*u,17.4f,origin_z+18.8f*v);
        }
        static const Color tone[]={0x3f7169,0x84ccb2,0xebffdf,0x407056};
        for(int k=0;k<3;k++)
            quad_vertices(bank->base+6*j+2*k,j*32,0,32,32,e[0][k+1],e[1][k+1],
                          e[1][k],e[0][k],tone[k+1],tone[k]);
    }
    unsigned h=seed(i,522);
    float l=i==6?-1.2f:((int)(h&31)-15)*.24f;
    canopy_tree(jungle_bush(i),NULL,origin_x+s*12.6f-t*l,origin_z+t*12.6f+s*l,h,false);
    l=i==6?-3.78f:i==7?.41f:h&8?-4.04f:.76f;
    jungle_fan(jungle_frond(i),origin_x+s*8.8f-t*l,origin_z+t*8.8f+s*l,i,h,.84f,6);
    if(i<7)land->palm[i].prepared=0;
    else land->shrub[40].facing=0;
    for(int j=0;j<3;j++) {
        float span=i==6 && j==2?6.98f:(j-1)*4.71f;
        float a=origin_x+s*17.1f-t*span,b=origin_z+t*17.1f+s*span;
        float w=.31f+.051f*(h>>j&7),u=((int)(h>>(j+9)&15)-7)*.26f;
        quad_vertices(land->sea[i]+2*j,32,1,30,30,
            P(a-t*(u+w),7,b+s*(u+w)),P(a-t*(u-w),7,b+s*(u-w)),
            P(a+t*w,0,b-s*w),P(a-t*w,0,b+s*w),0x829a99,0x98bb9d);
    }
    land->waves[i]=0;
    data_cache_hit_writeback(jungle_bush(i),16*64);
    data_cache_hit_writeback(jungle_frond(i),6*64);
    data_cache_hit_writeback(land->sea[i],3*64);
    bank->facing=0;
    data_cache_hit_writeback(bank,sizeof(*bank));
    data_cache_hit_writeback(land->shrub+2*i,2*sizeof(*bank));
    data_cache_hit_writeback(land->shrub+16+2*i,2*sizeof(*bank));
}
static void jungle_corner(T3DVertPacked *q,int n,int i,int j,Color c) {
    unsigned h=seed(i+1,j+83);
    put_corner(q,n,P(origin_x+3*(i-5),0,origin_z+3*(j-5)),c,
        16+372*(i&1)+(h&79),16+372*(j&1)+((h>>8)&79));
}
static void jungle_floor(int terrain) {
    Color corners[2][11];
    for(int i=0;i<=10;i++)for(int j=0;j<=10;j++) {
        int x=i-5,z=j-5,r=x*x+z*z;
        unsigned h=seed(i+51,j+92);
        int sun=r<10?99+(h&149):r<15?40+(h&127):(h&63);
        Color c=color_mix(0x254d91,0xffffce,sun);
        if(terrain) {
            static const Color tint[]={0,0xffce78,0x8aff8c,0xff9fe2,0xcb82eb};
            c=color_mix(c,tint[terrain],r<9?165:42);
        }
        Color *now=corners[i&1],*prev=corners[1-(i&1)];
        now[j]=c;
        if(!i || !j)continue;
        T3DVertPacked *q=land->ground[i-1]+2*(j-1);
        jungle_corner(q,0,i,j-1,now[j-1]);
        jungle_corner(q,1,i,j,c);
        jungle_corner(q,2,i-1,j-1,prev[j-1]);
        jungle_corner(q,3,i-1,j,prev[j]);
    }
    // At full zoom-out the lens may look back through the near stand
    // of trees. Continue the clearing to the camera in four spare rows.
    for(int i=0;i<4;i++) {
        float s=dx[i*2],t=dz[i*2];
        for(int j=0;j<10;j++) {
            float a=j*3-15,b=a+3;
            float x=s*15-a*t,z=t*15+a*s,u=s*15-b*t,v=t*15+b*s;
            quad_vertices(land->ground[10+i]+2*j,0,0,16,16,
                P(origin_x+x,0,origin_z+z),P(origin_x+u,0,origin_z+v),
                P(origin_x+3*u,0,origin_z+3*v),P(origin_x+3*x,0,origin_z+3*z),
                0x41577c,0x14394d);
        }
    }
    data_cache_hit_writeback(land->ground,sizeof(land->ground));
}
static void jungle_arena(int terrain) {
    clearing_init();
    if(land->terrain!=24+terrain) {
        if((land->terrain&~7)!=24)for(int i=0;i<8;i++)canopy_sector(i);
        jungle_floor(terrain);
        land->terrain=24+terrain;
    }
    light_ink(light.stone,light.ambient);
    light_texture(true);
    rdpq_mode_filter(FILTER_BILINEAR);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    atlas_upload(0,NULL);
    arena_floor_rows();
    for(int i=0;i<4;i++)
        if((eye_x-origin_x)*dx[i*2]+(eye_z-origin_z)*dz[i*2]>13)
            arena_quads(land->ground[10+i],10);
    unsigned visible=0;
    for(int i=0;i<8;i++) {
        float x=origin_x+dx[i]*11,z=origin_z+dz[i]*11;
        if(arena_background(x,z) && in_frustum(x,3,z,7.1f,.385f))visible|=1u<<i;
    }
    // Near first so the Z buffer rejects the shaded layers behind it.
    rdpq_mode_alphacompare(112);
    light_ink(light.leaf,light.leaf_shade);
    atlas_upload(TROPICAL,NULL);
    for(int i=0;i<8;i++)if(visible&(1u<<i)) {
        arena_quads(land->shrub[32+i].crown,16);
        arena_quads(jungle_frond(i),6);
    }
    rdpq_mode_alphacompare(0);
    atlas_upload(7,NULL);
    Color mist=color_mix(light.fog,0x3b806c,165);
    for(int j=0;j<2;j++) {
        light_ink(j?shade(light.stone,132):light.stone,j?shade(mist,115):light.ambient);
        for(int i=0;i<16;i++)if(visible&(1u<<(i/2)))arena_quads(land->shrub[16*j+i].base,6);
    }
    light_ink(shade(light.stone,88),shade(mist,132));
    for(int i=0;i<8;i++)if(visible&(1u<<i))arena_quads(land->sea[i],3);
    atlas_upload(ATLAS_HANGAR+3,NULL);
    light_ink(shade(light.leaf,165),shade(mist,50));
    for(int i=0;i<8;i++)if(visible&(1u<<i))arena_quads(jungle_bush(i),16);
    for(int j=0;j<2;j++) {
        light_ink(j?shade(light.leaf,141):light.leaf,j?shade(mist,90):light.leaf_shade);
        for(int i=0;i<16;i++)if(visible&(1u<<(i/2)))arena_quads(land->shrub[16*j+i].crown,16);
    }
    light_ink(shade(light.leaf,107),shade(mist,171));
    for(int i=0;i<8;i++)if(visible&(1u<<i))arena_quads(land->shrub[32+i].base,6);
    atlas_end();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    light_ink(light.stone,light.ambient);
    light_solid();
    for(int i=0;i<8;i++)if(visible&(1u<<i))for(int j=-2;j<=2;j++) {
        unsigned h=seed(i+7,j+31);
        float u=dx[i],v=dz[i],r=7.8f+(h&15)*.107f;
        float x=origin_x+u*r-v*1.54f*j,z=origin_z+v*r+u*1.54f*j;
        tuft(x,z,.89f+(h>>16&7)*.079f,.41f+(h>>8&7)*.074f,0);
        if(j==(i%3?1:-1))tuft(x-.45f*u,z-.45f*v,.74f,.71f,32);
    }
}

// Mikan Gym uses the island room atlas already resident for the challenge.
// Its hot-water setting also occurs outdoors, so check the venue and mode.
static bool mikan_stage(const Duel *d) {
    const Battle *b=&d->battle;
    return b->environment==BENV_HOT_WATER && d->trainer && !d->practice &&
           b->location==encounter_landmark(ENCOUNTER_MIKAN_GYM);
}
static void room_surface(int mat,Pt a,Pt b,Pt c,Pt d,Color high,Color low);
static void pool_top(int material,float x,float z,float y,float w,float h,Color tint) {
    room_surface(material,P(x,y,z),P(x+w,y,z),P(x+w,y,z+h),P(x,y,z+h),tint,tint);
}

#include "bath.inc"

static void pool_stage(const Duel *d,int terrain) {
    const float u=origin_x,v=origin_z;
    indoor_set_atlas(1);
    // Two CI4 pages. The surface slides as one sheet beneath fixed docks.
    float flow=.095f*wave_sin(1.48f*d->clock);
    static const Color tint[]={0xb3ffdc,0xffd082,0x8dffac,0xffaecf,0xec8aff};
    for(int i=-4;i<4;i++)for(int j=-4;j<4;j++) {
        float x=u+3*i+flow,z=v+3*j;
        if(in_frustum(x+1.5f,-.34f,z+1.5f,2.19f,.385f))
            pool_top(IT_IS_POOL,x,z,-.34f,3,3,tint[terrain]);
    }
    // Carry the bathhouse walls around the pool. From the wide lens
    // outside the room, omit only the walls between the eye and the ring.
    for(int i=0;i<4;i++) {
        float a=dx[2*i],b=dz[2*i];
        if((eye_x-u)*b-(eye_z-v)*a>=10.8f)continue;
        for(int j=-3;j<3;j++) {
            float x=u+10.8f*b+3.6f*j*a,z=v-10.8f*a+3.6f*j*b;
            if(!in_frustum(x+1.8f*a,3,z+1.8f*b,6.85f,.385f))continue;
            bath_wall(x,z,3.6f*a,3.6f*b,j==-3 || j==2);
        }
    }
    // The seal, gold rails and twin falls mirror island_gym. Only the
    // rails have geometry behind the seal. Its opaque CI4 square is the
    // entire front face to avoid depth fights in the long introductory shot.
    for(int side=-1;side<=1;side+=2) {
        float z=v+10.52f*side;
        if((eye_z-z)*side>0 || !in_frustum(u,1.9f,z,6.35f,.385f))continue;
        if(side<0) {
            for(int j=0;j<2;j++) {
                box(u-1.28f+j*2.45f,.27f,z,.11f,2.26f,.29f,0xffcb70);
                box(u-1.28f,.16f+j*2.37f,z,2.56f,.11f,.29f,0xeea151);
            }
            room_surface(IT_IS_WATER_SEAL,P(u-1.17f,2.53f,z+.23f),P(u+1.17f,2.53f,z+.23f),
                         P(u+1.17f,.27f,z+.23f),P(u-1.17f,.27f,z+.23f),0xffffff,0xc0faff);
        }
        for(int j=-1;j<=1;j+=2) {
            float x=u+j*4.11f,w=z-.42f*side;
            box(x-.71f,-.42f,z-.14f,1.42f,4.81f,.28f,0x633229);
            box(x-.76f,4.17f,z-.46f,1.52f,.20f,.92f,0xd18d47);
            spring_crest(u+6.65f*j,w,1.08f,.94f,2.156f);
            spring_fall(x,w,.55f,4.17f,-.35f,d->clock,j*7);
            disc(x,-.234f,w-.31f*side,1.07f+j*flow,.68f,0x6ed4e5);
            disc(x,-.17f,w-.18f*side,.83f-j*flow,.45f,0xdffffa);
        }
    }
    // The outer lanes retain the painted jump stones seen on the way in.
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2) {
        float x=u+6.36f*i,z=v+2.17f*j;
        if(!in_frustum(x,0,z,.95f,.385f))continue;
        box(x-.52f,-.37f,z-.47f,1.04f,.37f,.94f,0x404e6a);
        disc(x,.022f,z,.82f,.75f,0x7b899b);
        disc(x,.046f,z,.67f,.59f,0xa5a99f);
        for(int k=-1;k<=1;k+=2)tri(P(x-.45f*i,.072f,z),P(x+.36f*i,.072f,z+.4f*k),
                                      P(x+.14f*i,.072f,z),0xffde64);
    }
    // The planks carry the trainers. Each battler stands on its own
    // octagonal stepping stone, aligned with its real attack origin.
    bool entry=d->battle.phase==BATTLE_EVENT && d->battle.event.kind==BE_APPEARED;
    for(int i=0;i<2;i++) {
        float x,z;
        duel_stand(d,i,&x,&z);
        if(entry && i) {x=1.87f;z=.02f;}
        float left=u+x-(i?2.0f:1.5f),back=v+z-.72f;
        if(in_frustum(left+2.48f,-.18f,back+.72f,2.72f,.385f)) {
            box(left,-.4f,back,4.95f,.36f,1.44f,0x795031);
            for(int j=0;j<3;j++)pool_top(IT_IS_DECK,left+1.65f*j,back,0,1.65f,1.44f,0xffe7a1);
            for(int j=0;j<4;j++) {
                box(left-.04f+4.75f*(j&1),-.42f,back-.04f+1.23f*(j>>1),
                    .28f,.52f,.29f,0xbb7a38);
            }
        }
        if(entry)continue;
        duel_position(d,i,&x,&z);
        x+=u;z+=v;
        if(!in_frustum(x,-.17f,z,1.87f,.385f))continue;
        for(int k=0;k<8;k++) {
            int j=(k+1)&7;
            float l=x+1.71f*dx[k],r=x+1.71f*dx[j],a=z+1.12f*dz[k],b=z+1.12f*dz[j];
            unsigned lightness=215+40*dx[k];
            gradient(P(l,-.032f,a),P(r,-.032f,b),P(r,-.36f,b),P(l,-.36f,a),
                     shade(0x85a0b7,lightness),shade(0x375270,lightness));
        }
        disc(x,-.032f,z,1.71f,1.12f,0x7b899b);
        disc(x,0,z,1.49f,.99f,0xb1b6ab);
    }
}

static void bake_stage_palm(StagePalm *p,float x,float z,float h,float bend) {
    float u=x+bend;
    for(int i=0;i<6;i++) {
        static const float c6[]={1,.5f,-.5f,-1,-.5f,.5f,1};
        static const float s6[]={0,.8660254f,.8660254f,0,-.8660254f,-.8660254f,0};
        float c=c6[i]*h*.042f,s=s6[i]*h*.042f,e=c6[i+1]*h*.042f,f=s6[i+1]*h*.042f;
        quad_vertices(p->bark+10-2*i,32,1,30,30,P(u+c,h,z+s),P(u+e,h,z+f),P(x+1.7f*e,0,z+1.7f*f),
            P(x+1.7f*c,0,z+1.7f*s),0xffecc5,0xbc9067);
    }
    float sa=sinf(x*.19f),ca=cosf(x*.19f);
    for(int i=0;i<8;i++) {
        float w=(i%2?.15f:.195f)*h,l=(i%2?.45f:.655f)*h,rise=(i%2?.27f:.11f)*h;
        float s=sa*dx[i]+ca*dz[i],c=ca*dx[i]-sa*dz[i],y=h+rise;
        float mid=u+c*l*.54f,q=z+s*l*.54f;
        Pt l0=P(u+.4f*w*s,h,z-.4f*w*c),r0=P(u-.4f*w*s,h,z+.4f*w*c);
        Pt l1=P(mid+w*s,y,q-w*c),r1=P(mid-w*s,y,q+w*c);
        Pt l2=P(u+c*l+w*s*.36f,y-l*.68f,z+s*l-w*c*.36f);
        Pt r2=P(u+c*l-w*s*.36f,y-l*.68f,z+s*l+w*c*.36f);
        quad_vertices(p->leaf+30-4*i,i%2?0:32,0,32,18,l0,r0,r1,l1,0xabc495,0xf9ffc4);
        quad_vertices(p->leaf+28-4*i,i%2?0:32,17,32,15,l1,r1,r2,l2,0xe5f7c2,0x98c778);
    }
    p->x=x;
    p->prepared=1;
    data_cache_hit_writeback(p,sizeof(*p));
}
static void arena_palm(int i,float x,float z,float h,float bend) {
    if(!arena_background(x,z))return;
    bool trunk=in_frustum(x+.5f*bend,.5f*h,z,.59f*h,.385f);
    bool leaves=in_frustum(x+bend,.91f*h,z,.73f*h,.385f);
    if(!trunk && !leaves)return;
    StagePalm *p=&land->palm[i];
    if(!p->prepared || p->x!=x)bake_stage_palm(p,x,z,h,bend);
    if(trunk)queue_span(7,p->bark,6);
    if(leaves)queue_span(12,p->leaf,16);
}

static void bush_crown(float x,float z,float h,float wide,T3DVertPacked *dst) {
    for (int i=0;i<8;i++) {
        int j=(i+1)&7;
        float r=wide*(i&1?.611f:.717f),s=wide*(i&1?.717f:.611f);
        Pt a=P(x+.26f*dx[i],1.18f*h,z+.25f*dz[i]);
        Pt b=P(x+.26f*dx[j],1.18f*h,z+.25f*dz[j]);
        Pt d=P(x+r*dx[i],(i&1?.746f:.67f)*h,z+r*dz[i]);
        Pt e=P(x+s*dx[j],(i&1?.67f:.746f)*h,z+s*dz[j]);
        Pt f=P(x+.34f*dx[i],.297f*h,z+.34f*dz[i]);
        Pt g=P(x+.34f*dx[j],.297f*h,z+.34f*dz[j]);
        int u=32+8*(i&1);
        quad_vertices(dst+30-4*i,u,2,8,12,a,b,e,d,0xffffce,0xcceb93);
        quad_vertices(dst+28-4*i,u,12,8,10,d,e,g,f,0xcceb93,0x629073);
    }
}

static void shrub_quad(T3DVertPacked *dst,int at,Pt a,Pt b,Pt c,Pt d,Color color) {
    put_corner(dst,at,a,color,0,0);put_corner(dst,at+1,b,color,0,0);
    put_corner(dst,at+2,c,color,0,0);put_corner(dst,at+3,d,color,0,0);
}

static void arena_shrub(int slot,float x,float z,float h,Color ink) {
    // Keep the two discs and the three camera-facing trunk faces.
    // Restart the little strips at the common point of each fan.
#define NEXT(i) (0x8000|(i))
    static int16_t strip[] __attribute__((aligned(16)))={
        1,2,0,3, NEXT(3),4,0,5, NEXT(5),6,0,7,
        NEXT(9),10,8,11, NEXT(13),14,12,15, NEXT(17),18,16,19,
        NEXT(21),22,20,23, NEXT(23),24,20,25, NEXT(25),26,20,27
    };
#undef NEXT
    enum { N=sizeof(strip)/sizeof(*strip) };
    static bool ready;
    if(!ready) {
        t3d_indexbuffer_convert(strip,N);
        data_cache_hit_writeback(strip,sizeof(strip));
        ready=true;
    }
    StageShrub *b=&land->shrub[slot];
    unsigned side=1u+2u*(eye_x>x-.098f+.196f*.5f)+(eye_z>z-.092f+.184f*.5f);
    if(!b->facing || b->x!=x) {
        bush_crown(x,z,h,h>1.2f?1.54f:1,b->crown);
        b->x=x;
        b->facing=0;
        data_cache_hit_writeback(b->crown,sizeof(b->crown));
    }
    if(b->facing!=side) {
        float w=h>1.2f?1.54f:1;
        float a=x-.098f,c=z-.092f,y=-.16f,t=y+.77f*h;
        float f=c+((side-1)&1?.184f:0),s=a+((side-1)&2?.196f:0);
        T3DVertPacked *v=b->base;
        for(int i=0;i<8;i++) {
            put_corner(v,i,P(x+dx[i]*(.57f*w),.039f,z+dz[i]*(.47f*w)),0x40823a,0,0);
            put_corner(v,20+i,P(x+dx[i]*.273f,1.181f*h,z+dz[i]*.26f),ink,0,0);
        }
        shrub_quad(v,8,P(a,t,c),P(a+.196f,t,c),P(a+.196f,t,c+.184f),P(a,t,c+.184f),0x995032);
        shrub_quad(v,12,P(a,y,f),P(a+.196f,y,f),P(a+.196f,t,f),P(a,t,f),shade(0x995032,224));
        shrub_quad(v,16,P(s,y,c),P(s,y,c+.184f),P(s,t,c+.184f),P(s,t,c),shade(0x995032,177));
        b->facing=side;
        data_cache_hit_writeback(v,sizeof(b->base));
    }
    t3d_vert_load(b->base,0,28);
    t3d_tri_draw_strip_and_sync(strip,N);
    queue_span(9,b->crown,16);
}
