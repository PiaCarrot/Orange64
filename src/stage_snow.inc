// Snow on the pass, ice inside Mt. Navel, and the four-colour climbing gym.
// The backdrop belongs to the map. The battle's physical environment still
// comes from the exact collision under the player (including tall grass).
#include "battle_ground.h"
#pragma GCC push_options
#pragma GCC optimize ("Os")
enum { WINTER_NONE, WINTER_PASS, WINTER_ICE, WINTER_GYM };

static int winter_stage(int area,const Duel *d) {
    const Battle *b=&d->battle;
    if(d->practice || b->tournament || b->safari.active || b->surfing || b->fishing ||
       b->environment==BENV_WATER || b->environment==BENV_UNDERWATER)return WINTER_NONE;
    if(area==NAVEL_GYM)return WINTER_GYM;
    if(ice_cave(area))return WINTER_ICE;
    return area==NAVEL || area==ROUTE58_EAST?WINTER_PASS:WINTER_NONE;
}
static void winter_light(int set) {
    if(set==WINTER_GYM) {
        gym_light();
    } else if(set==WINTER_ICE) {
        full_daylight=false;
        light.fog=0x12233b;light.stone=0xb5e4ff;light.ambient=0x0d1932;
        light.actor=0xc7e8ff;light.bounce=0x142742;
    } else {
        light.ridge=color_mix(light.ridge,light.cloud,182);
        light.ridge_shade=color_mix(light.ridge_shade,light.sky,140);
        light.ridge_base=color_mix(light.ridge_base,light.horizon,154);
    }
}
static Color winter_shadow(int set) {
    return set==WINTER_GYM?0x285369:set==WINTER_ICE?0x275083:0x7199bf;
}

// Reuse the clearing's floor and shrub slots. Each octant and each prop
// occupies one 16-quad DMA run. All positions are fixed across camera cuts.
static T3DVertPacked *winter_mesh(int slot) {
    StageShrub *s=land->shrub+slot;
    s->facing=0;
    return s->crown;
}
static void winter_quad(T3DVertPacked *q,Pt a,Pt b,Pt c,Pt d,Color hi,Color lo) {
    quad_vertices(q,0,0,1,1,a,b,c,d,hi,lo);
}
static void winter_rim(bool ice) {
    Pt prev[5],curr[5];
    for(int i=0;i<=32;i++) {
        int k=i&31;
        unsigned n=seed(k,453);
        float x=cosf(k*.19634954f),z=sinf(k*.19634954f);
        float r=9.26f+.014f*(n&63),h=.037f*((n>>8)&127);
        float peak=ice?3.8f+.43f*h:3.8f+h+(k%3==0?2.3f:0);
        float radius=ice?r+1.58f:r+8.4f;
        curr[0]=P(origin_x+x*r,-.25f,origin_z+z*r);
        curr[1]=P(origin_x+x*(r+1.5f),.64f+.13f*h,origin_z+z*(r+1.5f));
        curr[2]=P(origin_x+x*(r+2.55f),1.04f+.29f*h,origin_z+z*(r+2.55f));
        curr[3]=P(origin_x+x*radius,peak*.77f,origin_z+z*radius);
        float cap=ice?r-1:radius+2.1f;
        curr[4]=P(origin_x+x*cap,ice?13.f:peak,origin_z+z*cap);
        if(i) {
            T3DVertPacked *q=winter_mesh((i-1)>>2)+8*((i-1)&3);
            int gain=164+((n>>17)&91);
            Color high=shade(ice?0x7dfbff:0xffffff,gain);
            Color cliff=shade(ice?0x2695c7:0x839abb,gain);
            winter_quad(q,prev[1],curr[1],curr[0],prev[0],ice?0x94e7ff:0xf5fbff,ice?0x246098:0x8faecd);
            winter_quad(q+2,prev[2],curr[2],curr[1],prev[1],high,ice?0x3884ad:0xc3e7fa);
            winter_quad(q+4,prev[3],curr[3],curr[2],prev[2],cliff,ice?0x194e87:0x60769a);
            winter_quad(q+6,prev[4],curr[4],curr[3],prev[3],ice?0x132447:high,ice?high:shade(high,233));
        }
        memcpy(prev,curr,sizeof prev);
    }
}

// Firs frame the pass. Keep them outside the metal window frame when
// viewed from inside the gym. Ice crystals replace them underground.
static Pt winter_site(int i,bool gym) {
    unsigned n=seed(i,722);
    float a=.39269908f*i+.003f*(n&31),r=(gym?12.1f:9.47f)+.024f*((n>>5)&31);
    return P(origin_x+cosf(a)*r,0,origin_z+sinf(a)*r);
}
static void winter_spire(int i,bool ice,bool gym) {
    T3DVertPacked *q=winter_mesh(8+i);
    unsigned n=seed(i,481);
    Pt base=winter_site(i,gym),corner[4][5];
    float height=(ice?1.65f:3.11f)+.019f*(n&127),wide=(ice?.243f:.304f)*height;
    float lean=ice?.18f*height*(i&1?-1:1):0;
    for(int k=0;k<4;k++) {
        int side=(k*2+i)&7;
        float x=wide*dx[side],z=wide*dz[side];
        corner[k][0]=P(base.x+x,-.17f,base.z+z);
        if(ice) {
            corner[k][1]=P(base.x+x*.81f+lean*.23f,.24f*height,base.z+z*.81f);
            corner[k][2]=P(base.x+x*.79f+lean*.58f,.57f*height,base.z+z*.79f);
            corner[k][3]=P(base.x+x*.74f+lean*.81f,.76f*height,base.z+z*.74f);
        } else {
            corner[k][1]=P(base.x+x*.44f,.38f*height,base.z+z*.44f);
            corner[k][2]=P(base.x+x*.78f,.31f*height,base.z+z*.78f);
            corner[k][3]=P(base.x+x*.42f,.596f*height,base.z+z*.42f);
        }
        corner[k][4]=P(base.x+lean,height,base.z);
    }
    for(int k=0;k<4;k++) {
        Pt *a=corner[k],*b=corner[(k+1)&3];
        int gain=179+((n>>(k*5))&73);
        Color cap=shade(ice?0xafffff:0xf5fdff,gain);
        Color low=shade(ice?0x42c5ef:0x154358,gain);
        winter_quad(q,a[1],b[1],b[0],a[0],ice?low:cap,ice?0x2870b6:low);
        winter_quad(q+2,a[2],b[2],b[1],a[1],ice?cap:0x488498,ice?low:0x10394a);
        winter_quad(q+4,a[3],b[3],b[2],a[2],ice?low:cap,ice?cap:low);
        winter_quad(q+6,a[4],b[4],b[3],a[3],0xf9ffff,cap);
        q+=8;
    }
}

// Eight steel bays leave a panoramic slot between the two climbing
// strips. Their deck markings and grips use the puzzle's actual colours.
static Pt bay_point(int i,float x,float y,float depth) {
    return P(origin_x+dx[i]*depth-dz[i]*x,y,origin_z+dz[i]*depth+dx[i]*x);
}
static void winter_bay(int i) {
    T3DVertPacked *rim=winter_mesh(24+i),*holds=winter_mesh(32+i);
    const float w=3.58f,r=8.64f;
    #define BAY(u,v,d) bay_point(i,u,v,d)
    #define PANEL(q,x0,x1,t,b,d,h,l) winter_quad(q,BAY(x0,t,d),BAY(x1,t,d),BAY(x1,b,d),BAY(x0,b,d),h,l)
    PANEL(rim,-w,w,1.16f,-.2f,r,0x417990,0x132339);
    PANEL(rim+2,-w,w,.23f,.0f,r-.04f,0xb86233,0x753c2c);
    PANEL(rim+4,-w,w,1.3f,1.11f,r-.04f,0xffdf91,0xb86d37);
    PANEL(rim+6,-w,w,10.f,4.31f,r,0x122130,0x30485b);
    PANEL(rim+8,-w,w,4.55f,4.04f,r-.06f,0x688390,0x192838);
    PANEL(rim+10,-1.39f,1.39f,4.38f,4.22f,r-.12f,0xfff5cf,0xffcf75);
    for(int k=0;k<2;k++) {
        float x=k?2.85f:-2.85f;
        int c=(i&1)*2+k;
        Color light=gym_ink[c],dark=gym_dark[c];
        T3DVertPacked *p=rim+12+k*10;
        PANEL(p,x-.73f,x+.73f,4.98f,0,r-.14f,0x34546d,0x1a2e40);
        PANEL(p+2,x-.49f,x+.49f,4.71f,.15f,r-.21f,0x192c40,0x0c1626);
        PANEL(p+4,x-.09f,x+.09f,4.69f,.12f,r-.24f,light,dark);
        float metal=x*.711f;
        PANEL(p+6,metal-.11f,metal+.11f,4.46f,.17f,r-.18f,0x75919e,0x22394b);
        winter_quad(p+8,BAY(x-.15f,.016f,r),BAY(x+.15f,.016f,r),
                    BAY(x*.68f+.15f,.016f,5.76f),BAY(x*.68f-.15f,.016f,5.76f),light,dark);
        for(int j=0;j<4;j++) {
            float u=x+((k+j)&1?.13f:-.13f),y=.72f+j*.98f;
            PANEL(holds,u-.29f,u+.29f,y+.16f,y,r-.39f,light,dark);
            winter_quad(holds+2,BAY(u-.29f,y+.23f,r-.19f),BAY(u+.29f,y+.23f,r-.19f),
                        BAY(u+.29f,y+.16f,r-.39f),BAY(u-.29f,y+.16f,r-.39f),color_mix(light,0xffffff,144),light);
            holds+=4;
        }
    }
    #undef PANEL
    #undef BAY
}

static void winter_meshes(int set,int terrain) {
    static const Color aura[]={0,0xffce78,0x8aff8c,0xff9fe2,0xcb82eb};
    bool gym=set==WINTER_GYM,ice=set==WINTER_ICE;
    winter_rim(ice);
    for(int i=0;i<16;i++)winter_spire(i,ice,gym);
    if(gym)for(int i=0;i<8;i++)winter_bay(i);
    for(int i=0;i<(gym?40:24);i++)
        data_cache_hit_writeback(land->shrub[i].crown,sizeof(land->shrub[i].crown));
    for(int i=0;i<10;i++) {
        for(int j=0;j<10;j++) {
            T3DVertPacked *q=land->ground[i]+j*2;
            for(int k=0;k<4;k++) {
                int x=3*(i-4-(k>>1)),z=3*(j-5+(k&1));
                unsigned n=seed(x+21,z+33);
                float r=ease(x*x+z*z,6,114);
                Color top=gym?0x84c9d0:ice?0xb5edff:0xf9ffff;
                Color low=gym?0x235366:ice?0x4587c1:0x98bbdb;
                Color c=color_mix(top,low,(int)(r*195)+(n&53));
                if(gym && ((i+j)&1))c=shade(c,236);
                if(terrain)c=color_mix(c,aura[terrain],(int)(138-96*r));
                put_corner(q,k,P(origin_x+x,0,origin_z+z),c,0,0);
            }
        }
        data_cache_hit_writeback(land->ground[i],10*64);
    }
}
static void winter_arena(int set,int terrain,float now) {
    clearing_init();
    int key=24+set*8+terrain;
    if(land->terrain!=key) {
        land->terrain=key;
        winter_meshes(set,terrain);
    }
    arena_floor_rows();
    bool gym=set==WINTER_GYM;
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        float x=origin_x+(dx[i]+dx[j])*6,z=origin_z+(dz[i]+dz[j])*6;
        if(arena_background(x,z) && in_frustum(x,3,z,10.9f,.385f))
            arena_quads(land->shrub[i].crown,16);
        if(gym) {
            Pt p=bay_point(i,0,2.5f,8.64f);
            if(!arena_prop(p.x,p.y,p.z,5.3f))continue;
            arena_quads(land->shrub[24+i].crown,16);
            arena_quads(land->shrub[32+i].crown,16);
        }
    }
    for(int i=0;i<16;i++) {
        Pt p=winter_site(i,gym);
        if(arena_prop(p.x,2,p.z,3.7f))arena_quads(land->shrub[8+i].crown,16);
    }
    if(gym) {
        for(int i=-1;i<=1;i+=2) {
            floor_rect(origin_x-4.88f,.008f,origin_z+i*4.82f-.06f,9.76f,.12f,0xd4fbf1);
            floor_rect(origin_x+i*4.82f-.06f,.008f,origin_z-4.76f,.12f,9.52f,0xd4fbf1);
        }
        disc(origin_x,.008f,origin_z,1.22f,1.22f,0xfcc16d);
        disc(origin_x,.016f,origin_z,1.07f,1.07f,0x497989);
    }
    for(int i=0;i<24;i++) {
        float k=wave_sin(now*2.13f+i*1.73f);
        if(k<.78f)continue;
        unsigned n=seed(i,219);
        float r=gym?12.1f:6.8f+.028f*(n&127);
        Pt p=bay_point(i&7,((int)((n>>12)&127)-64)*.046f,gym?1.9f+.017f*(n&127):.12f,r);
        if(arena_prop(p.x,p.y,p.z,.23f))glint(p,(k-.78f)*.57f,.22f,0xc9faff);
    }
}
#pragma GCC pop_options
