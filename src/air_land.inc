// A single overhead atlas spans the outdoor districts. Pages are read only
// when they enter the frustum. Both halves of the field window are idle
// during Fly, and the partner keeps its own small field allocation.
enum { AIR_SLOTS=64, AIR_COLUMNS=20, AIR_ROWS=45 };
typedef struct {
    uint8_t x,z,y,style,w,d;
} AirProp;
typedef struct {
    uint8_t image[1024],height[25],shade[25],n,pad[5];
    AirProp decor[12];
} AirTile;
typedef struct {
    uint32_t magic;
    uint16_t columns,rows;
    uint32_t pages,step;
    uint16_t page[AIR_ROWS][AIR_COLUMNS],pad[4],ink[256];
} AirDirectory;
typedef struct {
    AirDirectory index;
    uint16_t tag[AIR_SLOTS];
    T3DVertPacked verts[AIR_SLOTS][13];
} AirView;
_Static_assert(sizeof(AirTile)==1152 && sizeof(AirDirectory)==2336,"air_routes.py layout");
_Static_assert(sizeof(AirTile)*AIR_SLOTS<=73728 && sizeof(AirView)<=73728,"air cache size");

static bool air_visible(float x,float y,float z,float radius,float range) {
    float a=x-eye_x,b=z-eye_z,h=y-eye_y,along=-(sn*a+cs*b);
    float depth=ct*along-st*h;
    return depth+radius>.3f && depth-radius<range && fabsf(cs*a-sn*b)<depth*.71f+radius*1.25f
           && fabsf(st*along+ct*h)<depth*.54f+radius*1.15f;
}
static void travel_fog(Color c,float near,float far) {
    rdpq_set_fog_color(light_rgba(c,255));
    rdpq_mode_fog(RDPQ_FOG_STANDARD);
    t3d_fog_set_range(SCALE*near,SCALE*far);
    t3d_fog_set_enabled(true);
}
static void travel_solid(void) {
    submit();
    atlas_end();
    rdpq_mode_alphacompare(0);
    light_ink(light.stone,light.ambient);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}
static void travel_ocean(float pan_x,float pan_z,float y) {
    // World-locked UVs keep the ripple pattern still as the camera rotates.
    submit();
    bind_ocean();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    for(int j=-4;j<=4;j++)for(int i=-4;i<=4;i++) {
        float x=origin_x+(int)floorf(pan_x/32)*32-pan_x+32*i;
        float z=origin_z+(int)floorf(pan_z/32)*32-pan_z+32*j;
        if(!air_visible(x+16,y,z+16,23,108))continue;
        if(count>BATCH-4)submit();
        uv_point(P(x+32,y,z),4096,0,0x57c1f3);
        uv_point(P(x+32,y,z+32),4096,4096,0x57c1f3);
        uv_point(P(x,y,z),0,0,0x57c1f3);
        uv_point(P(x,y,z+32),0,4096,0x57c1f3);
    }
    travel_solid();
}
static void air_hangar(float x,float y,float z) {
    float u=x-11.f,v=z+4;
    box(u,y-1,z-4,12,5.63f,8,0xf1f6fc);
    box(u-.07f,y+.89f,v-8.1f,12.14f,2.42f,8.2f,0x679bbd);
    box(u+9,y+4.58f,z-.25f,3,1.88f,3.39f,0xe8eefd);
    box(u+8.9f,y+4.69f,z-.43f,3.2f,1.16f,3.75f,0x5985a5);
    box(u+19,y-1,v-8,3,3.9f,7.3f,0xe2e2df);
    box(u+12,y-1,v-8,7,5.57f,8,0xded8c9);
    if(cs>0)wall(u+12.28f,y,v+.04f,6.44f,4.09f,0x435264);
    for(int j=0;j<6;j++) {
        float a=3.14159265f*j/6,b=3.14159265f*(j+1)/6;
        float l=u+15.5f+3.56f*cosf(a),r=u+15.5f+3.56f*cosf(b);
        float h=y+4.38f+2.32f*sinf(a),t=y+4.38f+2.32f*sinf(b);
        Pt p=P(l,h,v+.11f),q=P(r,t,v+.11f),c=P(l,h,v-8.12f),d=P(r,t,v-8.12f);
        Color shade_a=shade(0xe26532,163+33*(j<3?j:5-j));
        gradient(p,q,d,c,0xda652e,shade_a);
        tri(p,q,P(u+15.5f,y+4.22f,v+.11f),0xe79a6a);
        tri(c,d,P(u+15.5f,y+4.22f,v-8.12f),0xad4b2a);
    }
}
static void air_home(float x,float y,float z,const AirProp *p) {
    int k=p->style-4;
    if(air_visible(x,y+2,z,4+.5f*(p->w+p->d),66) && houses_air_add(k,x,y,z))return;
    if(k==HANGAR_STYLE) {air_hangar(x,y,z);return;}
    if(k==CAVE_STYLE) {basalt(x,z,p->w*.69f,p->d*.76f,4,.08f,8142,false,1);return;}
    bool lab=k==LAB_STYLE,gym=k==GYM_STYLE,market=k==MART_STYLE,care=k==CENTER_STYLE;
    bool cottage=k==HOME_STYLE || k==LOW_STYLE || k==BEACH_STYLE || k==CISSY_STYLE;
    Color c=market?0x4884c7:care?0xd0463f:gym?0x3b8487:
            k==EW_GATE_STYLE || k==NS_GATE_STYLE?0x58668c:0xa64746;
    float u=p->w*.5f,v=p->d*.5f,h=y+(gym || lab?4.53f:3.11f);
    box(x-u,y-1,z-v,u*2,h-y+1,v*2,gym?0xd9a566:lab?0xfffcfd:0xffefc9);
    box(x-u-.02f,y+1,z-v-.03f,u*2+.04f,1.07f,v*2+.06f,0x6590a5);
    if(cs>0)wall(x-.83f,y,z+v+.05f,1.66f,2.37f,0x67463a);
    if(lab) {
        box(x-2.11f,h,z-2,4.22f,2.1f,4.04f,0xfafaff);
        box(x-2.16f,h+.32f,z-2.04f,4.32f,1.48f,4.16f,0x4978a7);
        u=2.11f;v=2.04f;h+=2.1f;c=0xbc573c;
    }
    u+=.46f;v+=.5f;
    float r=u*.54f,l=h+(lab?1.22f:1.94f);
    Pt a=P(x-u,h,z-v),b=P(x+u,h,z-v),d=P(x+u,h,z+v),e=P(x-u,h,z+v);
    Pt left=P(x-r,l,z),right=P(x+r,l,z);
    if(cottage) {
        tex(4,0,0,64,30,right,left,a,b,0xc8b7bc,0xa998b7);
        tex(4,0,0,64,30,left,right,d,e,0xffffff,0xe9cdba);
    } else {
        gradient(a,b,right,left,shade(c,164),shade(c,218));
        gradient(left,right,d,e,c,shade(c,216));
    }
    tri(a,e,left,shade(c,188));tri(b,d,right,shade(c,242));
    if(gym)box(x-.36f*u,h,z+.29f*v,.72f*u,1.19f,.73f*v,0x365a72);
}
static void air_palm(float x,float y,float z,unsigned n) {
    float h=y+3.11f+(n&15)*.109f;
    float u=x+.16f*((int)(n>>4&7)-3),v=z+.12f*((int)(n>>5&7)-3);
    float d2=(x-eye_x)*(x-eye_x)+(z-eye_z)*(z-eye_z);
    // A textured trunk and a radial spray still read from a steep bank.
    // The frond bends at its midrib on the nearer trees.
    float a=cs*.174f,b=-sn*.174f;
    tex(7,33,1,28,30,P(u-a,h,v-b),P(u+a,h,v+b),
        P(x+a*1.36f,y-.42f,z+b*1.36f),P(x-a*1.36f,y-.42f,z-b*1.36f),0xe8c090,0x9d794f);
    bool close=d2<31.f*31.f;
    int step=d2<48.f*48.f?1:2;
    for(int j=0;j<8;j+=step) {
        int i=(j+n)&7;
        float l=j&1?2.35f:2.76f;
        float cx=dx[i]*l,cz=dz[i]*l;
        float wx=dz[i]*(step>1?1.18f:.81f),wz=-dx[i]*(step>1?1.18f:.81f);
        float tip=h-(j&1?.21f:.74f);
        int page=(i&1)*32;
        Pt left=P(u-wx*.58f,h,v-wz*.58f),right=P(u+wx*.58f,h,v+wz*.58f);
        Pt end=P(u+cx+wx*.63f,tip,v+cz+wz*.63f),start=P(u+cx-wx*.63f,tip,v+cz-wz*.63f);
        if(close) {
            float k=h+(j&1?.86f:.51f);
            Pt lo=P(u+cx*.52f-wx,k,v+cz*.52f-wz),hi=P(u+cx*.52f+wx,k,v+cz*.52f+wz);
            tex(12,page,0,32,18,left,right,hi,lo,0xabbc8d,0xf8ffbb);
            tex(12,page,17,32,15,lo,hi,end,start,0xe1f8af,0x8eba79);
        } else tex(12,page,0,32,32,left,right,end,start,0xdcffb8,0x8ebe7a);
    }
}
static void air_prop(float x,float z,const AirProp *p) {
    x+=p->x*.125f;z+=p->z*.125f;
    float y=p->y/12.f;
    if(p->style>=4) {
        if(air_visible(x,y+2,z,4+.57f*(p->w+p->d),93))air_home(x,y,z,p);
    } else if(air_visible(x,y+1.38f,z,3.26f,72)) {
        if(p->style==0) {
            unsigned n=seed(p->x,p->z);
            float k=.83f+.081f*(n&7);
            basalt(x,z,1.11f*k,.86f*k,.59f+.056f*(n>>7&15),.61f*(n&7),n,false,1);
        }
        else if(p->style==1) {
            // Pitch the crown towards the lens. A top is still visible
            // looking vertically down, unlike an upright tree billboard.
            float w=2.38f+(p->w&7)*.133f,h=3.41f+((p->w>>3)&7)*.27f;
            float a=cs*w,b=-sn*w,f=.63f*w;
            tex(TREELINE,(p->w&1)*32,0,32,32,
                P(x-a-f*sn,y+h,z-b-f*cs),P(x+a-f*sn,y+h,z+b-f*cs),
                P(x+a+f*sn,y-.42f,z+b+f*cs),P(x-a+f*sn,y-.42f,z-b+f*cs),
                0xffffff,0x7e9c63);
        } else air_palm(x,y,z,p->w);
    }
}
static void air_land(const Mount *m) {
    static pi_addr_t rom;
    if(!rom)rom=dfs_rom_addr("routes.bin");
    AirTile *tiles=overworld_borrow(0,AIR_SLOTS*sizeof(AirTile));
    AirView *cache=overworld_borrow(1,sizeof(AirView));
    AirDirectory *dir=&cache->index;
    if(resident_ride!=RIDE_FLY || dir->magic!=0x49574632) {
        data_cache_hit_invalidate(dir,sizeof(*dir));dma_read(dir,rom,sizeof(*dir));
        assert(dir->magic==0x49574632 && dir->step==sizeof(AirTile));
        memset(cache->tag,0,sizeof(cache->tag));
    }
    typedef struct {float x,z;uint16_t id;int16_t slot;} VisibleTile;
    VisibleTile show[AIR_SLOTS];
    uint64_t live=0;
    int n=0;
    int mid_x=(int)floorf((m->x+64)/16),mid_z=(int)floorf((m->z+480)/16);
    for(int r=0;r<=8 && n<AIR_SLOTS;r++)
    for(int j=mid_z-r;j<=mid_z+r && n<AIR_SLOTS;j++) {
        if((unsigned)j>=AIR_ROWS)continue;
        for(int i=mid_x-r;i<=mid_x+r && n<AIR_SLOTS;i++) {
            if((unsigned)i>=AIR_COLUMNS || (abs(i-mid_x)<r && abs(j-mid_z)<r))continue;
            unsigned id=dir->page[j][i];
            if(!id)continue;
            float x=origin_x-64+16*i-m->x,z=origin_z-480+16*j-m->z;
            if(!air_visible(x+8,2.7f,z+8,13.4f,94))continue;
            int k=0;
            while(k<AIR_SLOTS && cache->tag[k]!=id)k++;
            show[n++]=(VisibleTile){x,z,id,k};
            if(k<AIR_SLOTS)live|=UINT64_C(1)<<k;
        }
    }
    // Mark existing hits before choosing a replacement. No two visible
    // pages can share a texture between command submission and the DP fence.
    int next=0;
    for(int i=0;i<n;i++)if(show[i].slot==AIR_SLOTS) {
        while(live&(UINT64_C(1)<<next))next++;
        live|=UINT64_C(1)<<next;
        unsigned id=show[i].id;
        show[i].slot=next;
        cache->tag[next]=id;
        data_cache_hit_invalidate(tiles+next,sizeof(AirTile));
        dma_read(tiles+next,rom+sizeof(*dir)+(id-1)*sizeof(AirTile),sizeof(AirTile));
    }
    travel_fog(light.fog,45,93);
    light_ink(light.stone,light.ambient);
    light_texture(true);
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut(dir->ink,0,256);
    rdpq_mode_filter(FILTER_BILINEAR);rdpq_mode_alphacompare(116);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    page_width=0;rdpq_set_tile(TILE1,FMT_RGBA16,0,0,NULL);
    for(int i=0;i<n;i++) {
        const AirTile *tile=tiles+show[i].slot;
        T3DVertPacked *v=cache->verts[i];
        for(int a=0;a<25;a++) {
            int u=a%5,t=a/5;
            Pt p=P(show[i].x+4*u,tile->height[a]/12.f,show[i].z+4*t);
            put_corner(v,a,p,tile->shade[a]*0x010101u,u*256-16,t*256-16);
        }
        data_cache_hit_writeback(v,26*16);
        ground_page(tile->image,32);
        t3d_vert_load(v,0,26);
        t3d_tri_draw_strip_and_sync(ground_strip,40);
    }
    rdpq_mode_tlut(TLUT_NONE);rdpq_mode_alphacompare(0);
    travel_ocean(m->x,m->z,0);
    houses_air_begin(eye_x,eye_z);
    for(int i=0;i<n;i++) {
        const AirTile *tile=tiles+show[i].slot;
        for(int k=0;k<tile->n;k++)air_prop(show[i].x,show[i].z,tile->decor+k);
    }
}
