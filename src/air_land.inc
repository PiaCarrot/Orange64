// A single overhead atlas spans the outdoor districts. Pages are read only
// when they enter the frustum. Both halves of the field window are idle
// during Fly, and the partner keeps its own small field allocation.
// Both layouts keep all 64 slots and 118 mesh strips live. Only the
// larger directory needs the unused top half of the effects loan.

#include "air_routes.h"
enum { AIR_MESHES=118, AIR_ORCHARD=5, AIR_FIR=6, AIR_ALPINE=64, AIR_HARBOR=128 };
typedef struct {
    AirDirectory index;
    uint16_t tag[AIR_SLOTS];
#if !AIR_WIDE
    AirRelief relief[AIR_SLOTS];
#endif
    T3DMat4FP falls;
    T3DVertPacked verts[AIR_MESHES][13];
#if AIR_WIDE
    AirRelief *relief;
#endif
} AirView;
#if AIR_WIDE
enum { AIR_RELIEF_OFFSET=STAGE_FX_BYTES-AIR_SLOTS*sizeof(AirRelief) };
_Static_assert(AIR_RELIEF_OFFSET==16384 && AIR_RELIEF_OFFSET%16==0,"Fly relief loan");
#else
_Static_assert(offsetof(AirView,relief)%16==0,"Fly relief DMA alignment");
#endif
_Static_assert(offsetof(AirView,verts)%16==0,"Fly mesh alignment");
_Static_assert(sizeof(AirTile)*AIR_SLOTS<=STAGE_SIDE_BYTES && sizeof(AirView)<=STAGE_SIDE_BYTES,"air cache size");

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

// The camera can launch from any bank. These roofs and tree crowns carry
// their own regional colors in the Fly pages rather than sampling the
// palette of the district Orange happened to leave.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static void air_roof(float x,float y,float z,float u,float v,float rise,Color cover,Color gable) {
    Pt a=P(x-u,y,z-v),b=P(x+u,y,z-v),c=P(x+u,y,z+v),d=P(x-u,y,z+v);
    Pt l=P(x-u,y+rise,z),r=P(x+u,y+rise,z);
    gradient(a,b,r,l,shade(cover,172),shade(cover,220));
    gradient(l,r,c,d,cover,shade(cover,201));
    tri(a,d,l,shade(gable,192));tri(b,c,r,gable);
}

static void air_museum(float x,float y,float z,float w,float d) {
    // Moro's large brick hall, deep entrance steps and columned portico.
    float l=x-.5f*w,r=x+.5f*w,f=z+.5f*d;
    box(l,y-.84f,f-d,w,5.39f,d-1.55f,0xbe6845);
    box(l-.16f,y+4.23f,f-d-.14f,w+.32f,.45f,d-1.29f,0xf5ddae);
    air_roof(x,y+4.65f,z-.78f,w*.5f+.26f,d*.5f-.54f,1.66f,0xc3563f,0xa44735);
    box(l+.27f,y-.36f,f-1.86f,w-.54f,.81f,1.95f,0xcdaf94);
    float a=x-3.78f,b=x+3.78f;
    for(int i=0;i<3;i++)box(a,y+.18f*i,f-1.8f,7.56f,.26f,2.48f-.40f*i,0xffedd0);
    wall(x-1.36f,y+.54f,f-1.47f,2.72f,3.67f,0x403448);
    for(int i=0;i<4;i++) {
        float u=a+.45f+i*2.22f;
        box(u-.272f,y+.46f,f-.94f,.544f,3.91f,.55f,0xffebbd);
        box(u-.396f,y+3.94f,f-1.06f,.792f,.396f,.792f,0xfff5d9);
    }
    for(int s=-1;s<=1;s+=2)for(int i=0;i<2;i++) {
        float u=s<0?l+.69f+1.95f*i:r-1.93f-1.95f*i;
        wall(u,y+1.46f,f-1.47f,1.23f,1.99f,0x244664);
        wall(u-.076f,y+3.46f,f-1.44f,1.382f,.22f,0xffedc2);
    }
    box(a-.213f,y+4.23f,f-1.82f,7.986f,.535f,1.99f,0xfff3ce);
    Pt p=P(a-.22f,y+4.71f,f+.196f),q=P(b+.22f,y+4.71f,f+.196f),t=P(x,y+6.27f,f+.196f);
    tri(p,q,t,0xffeac2);
    for(int s=-1;s<=1;s+=2) {
        Pt side=s<0?p:q;
        gradient(t,side,P(side.x,side.y,f-2.61f),P(x,t.y,f-2.61f),
                 s<0?0xaf4939:0xdd7252,0x903a2a);
    }
}

static void air_east_home(float x,float y,float z,const AirProp *p) {
    int style=(p->style&63)-4;
    bool cold=(p->style&AIR_ALPINE)!=0;
    bool lift=cold && style==LODGE_STYLE;
    if(style==HALL_STYLE) {air_museum(x,y,z,p->w,p->d);return;}
    float u=p->w*.5f,v=p->d*.5f,h=style==GYM_STYLE?4.32f:3.26f;
    if(style==CAVE_STYLE) {
        gem(x,y-.45f,z,u+.53f,4.06f,v+1,0x536797);
        gem(x,y+1.08f,z-.22f,u+.43f,2.87f,v+.84f,0xd9f7ff);
        if(cs>0)wall(x-1,y-.41f,z+v+.27f,2,2.38f,0x182a48);
        return;
    }
    Color stripe=style==MART_STYLE?0x358cd2:style==CENTER_STYLE?0xe14a4c:
                 style==GYM_STYLE?0x9d334a:lift?0x904568:cold?0x50668a:0x337ba4;
    Color wall_color=cold?0xc99d77:0xffecd5;
    box(x-u,y-1,z-v,2*u,h+1,2*v,wall_color);
    box(x-u-.062f,y+1.26f,z-v-.062f,2*u+.124f,1.03f,2*v+.124f,0x427192);
    box(x-u-.16f,y+h-.57f,z-v-.16f,2*u+.32f,.57f,2*v+.32f,stripe);
    if(cs>0) {
        wall(x-.89f,y-.143f,z+v+.118f,1.78f,2.59f,0x362d3e);
        for(int s=-1;s<=1;s+=2)
            wall(x+s*u*.62f-.415f,y+1.39f,z+v+.108f,.83f,.78f,0xade3f6);
    }
    if(style==FLAT_STYLE) {
        box(x-u-.28f,y+h,z-v-.26f,2*u+.56f,.24f,2*v+.52f,0x3478bc);
    } else {
        float rise=cold?2.15f:1.45f;
        bool service=style==CENTER_STYLE || style==MART_STYLE;
        Color roof=service?stripe:cold?0xecffff:0x4285bc;
        air_roof(x,y+h,z,u+.33f,v+.39f,rise,roof,stripe);
        if(cold && service)box(x-u-.31f,y+h,z-v-.41f,2*u+.62f,.38f,2*v+.82f,0xd3edff);
        if(lift) {
            box(x-1.56f,y+h+.85f,z-.88f,3.12f,1.56f,1.76f,0x47667e);
            box(x-1.74f,y+h+2.38f,z-.99f,3.48f,.28f,1.98f,0xf3ffff);
        }
    }
}

// In flight the currently loaded district can be thousands of units
// away. Use Navel's own two platform levels, 1.125 and 12.625, in this
// moving coordinate frame, and the same sag as the ride on the ground.
static void air_ropeway(const Mount *m) {
    Opening o=sky_offset(NAVEL);
    float x=origin_x+o.x-m->x,z=origin_z+o.z-m->z;
    if(!air_visible(x+173,14,z+87,19,86))return;
    Pt start=P(x+167.13f,1.125f+8.845f,z+99);
    for(int i=0;i<2;i++) {
        Pt p=navel_span(start,11.5f,i);
        box(p.x+1.643f,p.y-9.02f,p.z-.224f,.454f,9.1f,.448f,0x49536f);
        box(p.x-.818f,p.y-.237f,p.z-.363f,3.141f,.486f,.726f,0x865579);
        box(p.x-.857f,p.y+.249f,p.z-.406f,3.219f,.128f,.812f,0xeafaff);
    }
    Pt a=start;
    for(int i=1;i<=6;i++) {
        Pt b=navel_span(start,11.5f,i*(1.f/6.f));
        for(int j=-1;j<=1;j+=2) {
            float u=j*.362f;
            gradient(cable_local(a,u-.071f,.059f,0),cable_local(b,u-.071f,.059f,0),
                     cable_local(b,u+.071f,-.059f,0),cable_local(a,u+.071f,-.059f,0),
                     i>4?0xb4d4ed:0x465a6e,0x30394f);
        }
        a=b;
    }
}

static void air_east_tree(float x,float y,float z,unsigned n,bool fir) {
    float w=1.65f+.057f*(n&7),h=3.8f+.158f*((n>>3)&7);
    box(x-.18f,y-.45f,z-.18f,.36f,2.44f,.36f,0x63402d);
    if(fir) {
        gem(x,y+.88f,z,w,h*.62f,w,0x236565);
        gem(x,y+1.73f,z,w*.9f,h*.61f,w*.9f,0x267775);
        gem(x,y+2.51f,z,w*.72f,h-2.51f,w*.72f,0xcef3ff);
    } else {
        gem(x,y+2.73f,z,w,1.59f,w,0x72b445);
        gem(x,y+2.73f,z,w,-1.49f,w,0x388352);
        for(int i=0;i<4;i++) {
            float a=x+w*.71f*dx[i*2],b=z+w*.71f*dz[i*2];
            gem(a,y+3.01f,b,.356f,.45f,.356f,0xffcc52);
            gem(a,y+3.01f,b,.356f,-.34f,.356f,0xf48522);
        }
    }
}
#pragma GCC pop_options

static void air_home(float x,float y,float z,const AirProp *p) {
    int k=(p->style&63)-4;
    bool alpine=p->style&AIR_ALPINE,harbor=p->style&AIR_HARBOR;
    bool grove=k==LODGE_STYLE && p->w==8;
    // On Expansion Pak use the same window cuts, door jambs and snow
    // cornices as the corresponding shore, regardless of departure map.
    if(!(alpine && k==CAVE_STYLE) && air_visible(x,y+2,z,4+.5f*(p->w+p->d),66)) {
        int variant=k;
        if(alpine || harbor || grove) {
            unsigned bank=alpine?DIST_NAVEL:harbor?DIST_MORO:DIST_GRAPEFRUITS;
            Building lot={.x=alpine?shores[NAVEL].x:0,.style=k};
            variant=neighbor_style(bank,&lot);
        }
        if(houses_air_add(variant,x,y,z))return;
    }
    if((alpine || harbor) && k!=NS_GATE_STYLE && k!=EW_GATE_STYLE) {
        air_east_home(x,y,z,p);return;
    }
    if(k==HANGAR_STYLE) {air_hangar(x,y,z);return;}
    if(k==CAVE_STYLE) {basalt(x,z,p->w*.69f,p->d*.76f,4,.08f,8142,false,1);return;}
    bool lab=k==LAB_STYLE,gym=k==GYM_STYLE,market=k==MART_STYLE,care=k==CENTER_STYLE;
    bool cottage=k==HOME_STYLE || k==LOW_STYLE || k==BEACH_STYLE || k==CISSY_STYLE;
    Color c=market?0x4884c7:care?0xd0463f:gym?0x3b8487:grove?0xc07536:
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
// Bamboo reads mostly as stalks from the beach and as a feathery crown
// from above. Keep the sprays in world space when the flight camera banks.
static void air_grove(float x,float y,float z,const AirProp *p) {
    unsigned n=p->w;
    if(p->d==AIR_FIR || p->d==AIR_ORCHARD) {
        air_east_tree(x,y,z,n,p->d==AIR_FIR);
        return;
    }
    float w=2.38f+(n&7)*.133f,h=3.41f+((n>>3)&7)*.27f;
    int page=TREELINE,side=n&1;
    Color hi=0xffffff,lo=0x7e9c63;
    if(p->d==GROVE_BAMBOO) {
        float u=x-eye_x,v=z-eye_z,d2=u*u+v*v;
        h+=1.05f;
        float top=y+h;
        if(d2<32*32) {
            // Two leaning stems. Each one ends in a sloped, textured
            // spray so a steep overhead view never loses the leaves.
            for(int j=0;j<2;j++) {
                int i=(n+4*j)&7;
                float a=dx[i]*.81f,b=dz[i]*.81f;
                float cx=x+a,cz=z+b,t=top-.72f*j;
                float r=.195f*cs,s=-.195f*sn;
                tex(CANE_BOW,j*8,0,8,32,P(cx-r,t,cz-s),P(cx+r,t,cz+s),
                    P(x+.58f*a+r,y-.4f,z+.58f*b+s),P(x+.58f*a-r,y-.4f,z+.58f*b-s),
                    0xfff6c2,0x8abc66);
                i=(i+1+2*j)&7;
                float q=dx[i]*2.13f,k=dz[i]*2.13f;
                tex(CANE_BOW,16,0,48,32,
                    P(cx-q-.51f*k,t+.69f,cz-k+.51f*q),P(cx+q-.51f*k,t+.46f,cz+k+.51f*q),
                    P(cx+q+.51f*k,t-1.18f,cz+k-.51f*q),P(cx-q+.51f*k,t-1.37f,cz-k-.51f*q),
                    j?0xd8f39e:0xffffd2,0x8bb772);
            }
            return;
        }
        page=CANE_LINE;
        hi=0xf8ffd2;lo=0x90b66a;
    } else if(p->d==GROVE_PINK || p->d==GROVE_BLUSH) {
        page=PINK_LINE;
        side=p->d==GROVE_PINK;
        lo=0xc1ac92;
    }
    float a=cs*w,b=-sn*w,f=.63f*w;
    tex(page,side*32,0,32,32,
        P(x-a-f*sn,y+h,z-b-f*cs),P(x+a-f*sn,y+h,z+b-f*cs),
        P(x+a+f*sn,y-.42f,z+b+f*cs),P(x-a+f*sn,y-.42f,z-b+f*cs),hi,lo);
}
static void air_prop(float x,float z,const AirProp *p) {
    x+=p->x*.125f;z+=p->z*.125f;
    float y=p->y/16.f;
    if(p->style>=4) {
        if(air_visible(x,y+2,z,4+.57f*(p->w+p->d),93))air_home(x,y,z,p);
    } else if(air_visible(x,y+1.38f,z,3.26f,72)) {
        if(p->style==0) {
            unsigned n=seed(p->x,p->z);
            float k=.83f+.081f*(n&7);
            basalt(x,z,1.11f*k,.86f*k,.59f+.056f*(n>>7&15),.61f*(n&7),n,false,1);
        }
        else if(p->style==1)air_grove(x,y,z,p);
        else air_palm(x,y,z,p->w);
    }
}
#include "air_coast.inc"
#include "air_kinnow.inc"
static pi_addr_t air_rom;
static AirView *air_prepare(void) {
    if(!air_rom)air_rom=dfs_rom_addr("routes.bin");
    AirView *cache=overworld_borrow(1,sizeof(AirView));
    AirDirectory *dir=&cache->index;
    if(resident_ride!=RIDE_FLY || !air_format(dir->magic)) {
#if AIR_WIDE
        // Only balloon geometry uses this loan during Fly. Keep its low
        // half intact and claim the high half until field drawing resumes.
        uint8_t *effects=overworld_borrow(3,STAGE_FX_BYTES);
        cache->relief=(AirRelief *)(effects+AIR_RELIEF_OFFSET);
#endif
        int size=dfs_rom_size("routes.bin");
        bool ok=air_rom && size>=(int)sizeof(*dir);
        if(ok) {
            data_cache_hit_invalidate(dir,sizeof(*dir));
            dma_read(dir,air_rom,sizeof(*dir));
            ok=air_directory_valid(dir,size);
        }
        assertf(ok,"Invalid Fly directory");
        if(!ok)memset(dir,0,sizeof(*dir));
        memset(cache->tag,0,sizeof(cache->tag));
    }
    return cache;
}

static unsigned air_height(const AirDirectory *dir,unsigned u,unsigned v) {
    unsigned cell=dir->page[v][u];
    if(cell<AIR_HIT)return cell;
    if(cell<AIR_PAGE)cell=dir->rank[cell-AIR_HIT];
    unsigned page=dir->row[v]+cell-AIR_PAGE;
    return page<dir->pages?dir->flags[page]&63:0;
}

// The directory also holds a continuous clearance envelope. Only the low
// end of the flight range follows the ridges. Keep high flight level.
static float air_rise(const AirDirectory *dir,const Mount *m) {
    float x=fminf(AIR_COLUMNS-1.001f,fmaxf(0,(m->x-(AIR_ORIGIN_X+8))/16));
    float z=fminf(AIR_ROWS-1.001f,fmaxf(0,(m->z-(AIR_ORIGIN_Z+8))/16));
    int u=x,v=z;
    float a=x-u,b=z-v;
    float top=(1-a)*air_height(dir,u,v)+a*air_height(dir,u+1,v);
    float low=(1-a)*air_height(dir,u,v+1)+a*air_height(dir,u+1,v+1);
    float ridge=((1-b)*top+b*low)*.25f*(1-ride_ease((m->y-SKY_FLOOR)/(SKY_TOP-SKY_FLOOR)));
    return fmaxf(ridge,air_kinnow_rise(m));
}

// The two stage loans, each slot, and every packet boundary are 16-byte
// aligned. Use the same VR4300 hit operations as libdragon, eight lines
// per loop, then exactly the remaining whole lines. No rounding into a
// neighboring slot or across a pending PI transfer is permitted here.
enum { AIR_INVALIDATE=0x11, AIR_WRITEBACK=0x19 };
static inline __attribute__((always_inline))
void air_cache_lines(void *addr,unsigned bytes,unsigned op) {
    assert(!(((uintptr_t)addr|bytes)&15));
#if defined(__mips__) && defined(__OPTIMIZE__)
    uint8_t *p=addr;
    for(;bytes>=128;p+=128,bytes-=128) {
        __asm__ volatile(
            "cache %0,0(%1)\n\tcache %0,16(%1)\n\t"
            "cache %0,32(%1)\n\tcache %0,48(%1)\n\t"
            "cache %0,64(%1)\n\tcache %0,80(%1)\n\t"
            "cache %0,96(%1)\n\tcache %0,112(%1)"
            :: "i"(op), "r"(p) : "memory");
    }
    for(;bytes;p+=16,bytes-=16)
        __asm__ volatile("cache %0,0(%1)" :: "i"(op), "r"(p) : "memory");
#else
    if(op==AIR_INVALIDATE)data_cache_hit_invalidate(addr,bytes);
    else data_cache_hit_writeback(addr,bytes);
#endif
}

// The image and its occupied description share a transfer. A relief's
// used prefix goes directly to its own slot. Both are cache-line aligned.
static bool air_fill(AirView *cache,AirTile *tile,unsigned slot,unsigned id) {
    AirDirectory *dir=&cache->index;
    unsigned v=(id-1)/AIR_COLUMNS,u=(id-1)%AIR_COLUMNS;
    uint8_t *cell=&dir->page[v][u];
    unsigned page=dir->row[v]+*cell-AIR_PAGE;
    AirPacket packet;
    if(*cell<AIR_PAGE || page>=dir->row[v+1] || !air_packet(dir,page,&packet))return false;
    pi_addr_t addr=air_rom+sizeof(*dir)+packet.offset;
    uint8_t *p=(uint8_t *)tile;
    unsigned skip=air_prefix(&packet),bytes=packet.image+packet.body;
    air_cache_lines(p+skip,bytes,AIR_INVALIDATE);
    uint64_t ticket=dma_read_raw_async(p+skip,addr,bytes);
    if(packet.detail) {
        air_cache_lines(cache->relief+slot,packet.detail,AIR_INVALIDATE);
        ticket=dma_read_raw_async(cache->relief+slot,addr+bytes,packet.detail);
    }
    if(cache->tag[slot]) {
        unsigned old=cache->tag[slot]-1;
        dir->page[old/AIR_COLUMNS][old%AIR_COLUMNS]=dir->rank[slot];
        cache->tag[slot]=0;
    }
    air_clear_padding(&packet,tile,cache->relief+slot);
    // A compressed prefix is still uninitialized until the packet arrives.
    // A transparent image is reconstructed but never queued for the RDP.
    if(skip && !air_expands(&packet) && air_needs_surface(dir,&packet))
        air_cache_lines(p,skip,AIR_WRITEBACK);
    // The PI queue is ordered. Wait for the final transfer before
    // reading either record or modifying any DMA destination.
    dma_wait_finished(ticket);
    if(!air_restore(&packet,tile))return false;
    if(air_expands(&packet))air_cache_lines(p,1024,AIR_WRITEBACK);
    else if(packet.trailing)air_cache_lines(p+packet.image,1024-packet.image,AIR_WRITEBACK);
    air_surface_slot(dir,slot,&packet);
    dir->rank[slot]=*cell;
    cache->tag[slot]=id;
    *cell=AIR_HIT+slot;
    return true;
}
static void air_land(const Mount *m,AirView *cache) {
    AirDirectory *dir=&cache->index;
    AirTile *tiles=overworld_borrow(0,AIR_SLOTS*sizeof(AirTile));
    typedef struct {float x,z;uint16_t id;int16_t slot;} VisibleTile;
    VisibleTile show[AIR_SLOTS];
    uint64_t live=0;
    int n=0;
    int mid_x=(int)floorf((m->x-AIR_ORIGIN_X)/16),mid_z=(int)floorf((m->z-AIR_ORIGIN_Z)/16);
    // Visit concentric square perimeters in row order. Each inner
    // row contributes only its two endpoints, keeping tie order stable.
    for(int r=0;r<=8;r++)
    for(int j=mid_z-r;j<=mid_z+r;j++) {
        if((unsigned)j>=AIR_ROWS || dir->row[j]==dir->row[j+1])continue;
        int step=abs(j-mid_z)==r?1:2*r;
        for(int i=mid_x-r;i<=mid_x+r;i+=step) {
            if((unsigned)i>=AIR_COLUMNS)continue;
            uint8_t code=dir->page[j][i];
            if(code<AIR_HIT)continue;
            float x=origin_x+AIR_ORIGIN_X+16*i-m->x,z=origin_z+AIR_ORIGIN_Z+16*j-m->z;
            if(!air_visible(x+8,7.8f,z+8,15.6f,94))continue;
            int k=code<AIR_PAGE?code-AIR_HIT:AIR_SLOTS;
            unsigned id=1+j*AIR_COLUMNS+i;
            if(k<AIR_SLOTS && cache->tag[k]!=id)continue;
            int at=n;
            if(n<AIR_SLOTS)n++;
            else {
                // A steep view along a dense coast can see the corners
                // of more than 64 pages. Prefer the nearest depths over
                // a page in the fog on an earlier square ring. All page
                // bounds have the same Y, so only the forward term varies.
                float farthest=-sn*x-cs*z;
                for(int t=0;t<n;t++) {
                    float depth=-sn*show[t].x-cs*show[t].z;
                    if(depth>farthest) {farthest=depth;at=t;}
                }
                if(at==n)continue;
                if(show[at].slot<AIR_SLOTS)live&=~(UINT64_C(1)<<show[at].slot);
            }
            show[at]=(VisibleTile){x,z,id,k};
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
        bool ok=air_fill(cache,tiles+next,next,id);
        assertf(ok,"Bad Fly page %u",id);
        if(!ok)return;
    }
    travel_fog(light.fog,45,93);
    light_ink(light.stone,light.ambient);
    light_texture(true);
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut(dir->ink,0,256);
    rdpq_mode_filter(FILTER_BILINEAR);rdpq_mode_alphacompare(116);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    page_width=0;rdpq_set_tile(TILE1,FMT_RGBA16,0,0,NULL);
    int used_meshes=0;
    for(int i=0;i<n;i++) {
        int slot=show[i].slot;
        // The cutout pass cannot draw an entirely transparent surface.
        // Keep its place in show[] for the separate prop and landmark pass.
        if(!air_surface_visible(dir,slot))continue;
        const AirTile *tile=tiles+slot;
        float middle=tile->peak/32.f;
        if(!air_visible(show[i].x+8,middle,show[i].z+8,11.5f+.34f*middle,94))continue;
        const AirRelief *extra=&cache->relief[slot];
        int bands=tile->profile?4:1;
        if(used_meshes+bands>AIR_MESHES) {
            // Never recycle a strip the RSP can still be reading.
            rspq_wait();
            used_meshes=0;
        }
        ground_page(tile->image,32);
        for(int band=0;band<bands;band++) {
            T3DVertPacked *v=cache->verts[used_meshes++];
            for(int a=0;a<25;a++) {
                int u=a%5,t=a/5;
                if(bands==1) {u*=2;t*=2;}
                else {u+=(band&1)*4;t+=(band&2)*2;}
                int h,l;
                if((t|u)&1) {
                    // Four midpoints on an even row, nine on an odd one.
                    int j=(t>>1)*13+((t&1)?4+u:(u>>1));
                    h=extra->height[j];l=extra->shade[j];
                } else {
                    int j=(t>>1)*5+(u>>1);
                    h=tile->height[j];l=tile->shade[j];
                }
                Pt p=P(show[i].x+2*u,h/16.f,show[i].z+2*t);
                put_corner(v,a,p,l*0x010101u,u*128-16,t*128-16);
            }
            data_cache_hit_writeback(v,26*16);
            t3d_vert_load(v,0,26);
            t3d_tri_draw_strip_and_sync(ground_strip,40);
        }
    }
    rdpq_mode_tlut(TLUT_NONE);rdpq_mode_alphacompare(0);
    // Leave enough depth precision between the global sea sheet and
    // shallow pools even when looking across the island from high up.
    travel_ocean(m->x,m->z,-.25f);
    air_falls(m,&cache->falls);
    air_ropeway(m);
    air_kinnow(m);
    houses_air_begin(eye_x,eye_z);
    for(int i=0;i<n;i++) {
        const AirTile *tile=tiles+show[i].slot;
        for(int k=0;k<tile->n;k++)air_prop(show[i].x,show[i].z,tile->decor+k);
        const AirRelief *extra=&cache->relief[show[i].slot];
        for(int k=0;k<tile->marks;k++)air_landmark(show[i].x,show[i].z,extra->mark+k);
    }
}
