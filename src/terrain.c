#include "overworld.h"
#include <assert.h>
#include <string.h>

static const GroundMap *ground;
static inline const GroundSample *sample_at(int x,int z) {
    unsigned page=ground->base[(x>>3)+(z>>3)*GROUND_COLS];
    return &ground->samples[page+((x>>1)&3)+((z&6)<<1)];
}
static const GroundCut crystal[]={
#include "ground_cuts_8.inc"
    {255,255,{0}}
};
static const GroundCut pinkan[]={
#include "ground_cuts_9.inc"
    {255,255,{0}}
};
static const GroundCut fukuhara[]={
#include "ground_cuts_10.inc"
    {255,255,{0}}
};
static const GroundCut kinnow[]={
#include "ground_cuts_11.inc"
    {255,255,{0}}
};
static const GroundCut ovale[]={
#include "ground_cuts_12.inc"
    {255,255,{0}}
};
static const GroundCut grapefruits[]={
#include "ground_cuts_13.inc"
    {255,255,{0}}
};
static const GroundCut navel[]={
#include "ground_cuts_14.inc"
    {255,255,{0}}
};
static const GroundCut moro[]={
#include "ground_cuts_15.inc"
    {255,255,{0}}
};
static const GroundCut past[]={
#include "ground_cuts_17.inc"
    {255,255,{0}}
};
static const GroundCut *const district_cuts[DISTRICTS]={
    [DIST_CRYSTAL]=crystal,[DIST_PINKAN]=pinkan,
    [DIST_FUKUHARA]=fukuhara,[DIST_KINNOW]=kinnow,[DIST_ROUTE57]=ovale,
    [DIST_GRAPEFRUITS]=grapefruits,[DIST_NAVEL]=navel,[DIST_MORO]=moro,
    [DIST_FUKUHARA_PAST]=past,
};
static const GroundCut *cuts;
static uint8_t first_cut[COLS*ROWS];

void ground_init(const GroundMap *data,unsigned district) {
    ground=data;
    const GroundCut *next=district<DISTRICTS?district_cuts[district]:NULL;
    if(next==cuts)return;
    cuts=next;
    if(!cuts)return;
    memset(first_cut,0,sizeof(first_cut));
    for(int i=0;cuts[i].x!=255;i++) {
        assert(i<255);
        int s=cuts[i].x/8+COLS*(cuts[i].z/8);
        if(!first_cut[s])first_cut[s]=i+1;
    }
}

const GroundCut *ground_cut(int x,int z) {
    if(!cuts || (unsigned)x>=WIDTH || (unsigned)z>=HEIGHT)return NULL;
    int first=first_cut[x/8+COLS*(z/8)];
    if(!first)return NULL;
    for(const GroundCut *p=cuts+first-1; !(((x^p->x)|(z^p->z))&~7);p++)
        if(p->x==x && p->z==z)return p;
    return NULL;
}

uint16_t ground_splits(int x,int z) {
    if(!cuts)return 0;
    int first=first_cut[x/8+COLS*(z/8)];
    if(!first)return 0;
    uint16_t mask=0;
    for(const GroundCut *p=cuts+first-1; !(((x^p->x)|(z^p->z))&~7);p++)
        mask|=1u<<((p->x&6)/2+2*(p->z&6));
    return mask;
}

float ground_corner(int x,int z,int corner) {
    const GroundCut *p=ground_cut(x,z);
    if(p)return p->y[corner]*(1.f/128);
    return vertex_y(x+2*(corner&1),z+(corner&2));
}

float vertex_y(int x,int z) {
    return sample_at(x,z)->elevation*(1.f/128);
}

// A two-unit terrain strip folds into a narrow rocky face. Its adjoining
// grass stretches to the very same vertices. Both detail levels and the
// floor query use the identical signed, fixed-point displacements.
static inline int shift_x(int d) {return (d&16?80:0)-(d&32?80:0);}
static inline int shift_z(int d) {return (d&64?80:0)-(d&128?80:0);}

uint32_t ground_vertex(int x,int z,int16_t *pos) {
    GroundSample v=*sample_at(x,z);
    pos[0]=(x-WIDTH/2)*128+shift_x(v.detail);
    pos[1]=v.elevation;
    pos[2]=(z-HEIGHT/2)*128+shift_z(v.detail);
    return v.brightness*0x010101u+(v.detail&15);
}

typedef struct {float x,z,h;} Corner;
static inline Corner corner(int x,int z) {
    GroundSample v=*sample_at(x,z);
    return (Corner){x+shift_x(v.detail)*(1.f/128),z+shift_z(v.detail)*(1.f/128),
                    v.elevation*(1.f/128)};
}
static inline float side(Corner a,Corner b,float x,float z) {
    return (b.x-a.x)*(z-a.z)-(b.z-a.z)*(x-a.x);
}

// Follow the crossed edge if the original grid cell has shrunk. The
// largest shift is less than one tile in each axis. A corner may require
// two steps. Only the narrow strips and their immediate neighbours use it.
static float bank_height(float x,float z,int u,int v) {
    for (int n=0;n<4;n++) {
        Corner a=corner(u,v),b=corner(u+2,v),c=corner(u,v+2),d=corner(u+2,v+2);
        float diag=side(a,d,x,z);
        if (diag<0) {
            float top=side(a,b,x,z),right=side(b,d,x,z);
            if (top<0) {v-=2;continue;}
            if (right<0) {u+=2;continue;}
            return (right*a.h-diag*b.h+top*d.h)/(right-diag+top);
        }
        float bottom=side(d,c,x,z),left=side(c,a,x,z);
        if (bottom<0) {v+=2;continue;}
        if (left<0) {u-=2;continue;}
        return (bottom*a.h+diag*c.h+left*d.h)/(bottom+diag+left);
    }
    assert(0 && "Invalid bank triangulation");
    return 0;
}

float ground_y(float x,float z) {
    if (x<0 || z<0 || x>=WIDTH || z>=HEIGHT) return 0;
    int u=(int)x&~1,v=(int)z&~1;
    if(cuts) {
        const GroundCut *p=ground_cut(u,v);
        if(p) {
            float a=(x-u)*.5f,b=(z-v)*.5f;
            if(a>b)return ((1-a)*p->y[0]+(a-b)*p->y[1]+b*p->y[3])*(1.f/128);
            return ((1-b)*p->y[0]+(b-a)*p->y[2]+a*p->y[3])*(1.f/128);
        }
    }
    const GroundSample *tl=sample_at(u,v);
    const GroundSample *tr=(u&6)==6?sample_at(u+2,v):tl+1;
    const GroundSample *bl=(v&6)==6?sample_at(u,v+2):tl+4;
    const GroundSample *br=(u&6)==6?sample_at(u+2,v+2):bl+1;
    if ((tl->detail|tr->detail|bl->detail|br->detail)&0xf0)
        return bank_height(x,z,u,v);
    float a=(x-u)*.5f,b=(z-v)*.5f;
    float h=tl->elevation,k=br->elevation;
    if (a>b) return ((1-a)*h+(a-b)*tr->elevation+b*k)*(1.f/128);
    return ((1-b)*h+(b-a)*bl->elevation+a*k)*(1.f/128);
}
