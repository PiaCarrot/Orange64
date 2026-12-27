#pragma once

#include "airways.h"

// One original movement cell is two field units and four swimming units.
// Local coordinates straddle zero so even the ends of Route 55 fit s16.7.
typedef struct { int8_t cx,cz,dx,dz; } DiveGrid;
static inline DiveGrid deep_grid(int area) {
    // Half the submerged grid dimensions and the source divemap offset,
    // both in GBC movement cells. The offset is signed at the north seam.
    switch(area) {
    case ROUTE55:return (DiveGrid){26,30,0,0};
    case CRYSTAL_B2F:return (DiveGrid){7,8,8,18};
    case ROUTE56_WEST:return (DiveGrid){20,20,0,0};
    case GRAPEFRUITS:return (DiveGrid){22,8,22,-2};
    case ROUTE58:return (DiveGrid){5,14,18,4};
    default:return (DiveGrid){0};
    }
}
static inline bool deep_map(int area) {return deep_grid(area).cx!=0;}
static inline int deep_cx(int area) {return deep_grid(area).cx;}
static inline int deep_cz(int area) {return deep_grid(area).cz;}
static inline int deep_i(int area,float x) {return deep_cx(area)+(int)floorf(.25f*x);}
static inline int deep_j(int area,float z) {return deep_cz(area)+(int)floorf(.25f*z);}
static inline char deep_at(int area,float x,float z) {
    return dive_cell(area,deep_i(area,x),deep_j(area,z));
}
static inline Opening deep_origin(int area) {
    const ShoreArea *s=shores+area;
    DiveGrid p=deep_grid(area);
    return (Opening){s->x+SPAN*(p.cx+p.dx),s->z+SPAN*(p.cz+p.dz)};
}
static inline bool deep_tunnel(int area) {return area==ROUTE55 || area==CRYSTAL_B2F;}
static inline Opening deep_pass(int area) {
    return area==ROUTE55?(Opening){-34,-74}:(Opening){2,22};
}
static inline bool deep_wall(char c) {
    return c=='#' || c=='d' || c=='^';
}
enum { DIVE_FREE, DIVE_ASK, DIVE_STRIKE, DIVE_SITES=10 };
typedef struct {uint8_t area,col,row,hidden;uint16_t item;} DiveSite;
extern const DiveSite dive_sites[DIVE_SITES];
static inline bool deep_active(const Mount *m,int i) {
    return m->place==dive_sites[i].area && !(m->dive_taken&(1u<<i));
}
static inline Opening deep_site(int i) {
    const DiveSite *p=dive_sites+i;
    float x=4*(p->col-deep_cx(p->area))+2,z=4*(p->row-deep_cz(p->area))+2;
    // A background item lives in the bank. Its sparkle and action point
    // sit on the exposed face where the original player would look.
    if(p->hidden) {
        if(!deep_wall(dive_cell(p->area,p->col,p->row+1)))z+=2.68f;
        else if(!deep_wall(dive_cell(p->area,p->col+1,p->row)))x+=2.68f;
    }
    return (Opening){x,z};
}
// Reserve both sides of a hidden item's bank so a decorative reef or
// shelf can't bury its sparkle. Cleared rocks stay clear on this trip.
static inline bool deep_reserved(int area,int col,int row) {
    if(deep_tunnel(area))return false;
    for(int i=0;i<DIVE_SITES;i++) {
        const DiveSite *p=dive_sites+i;
        if(p->area!=area)continue;
        if(p->col==col && p->row==row)return true;
        if(!p->hidden || (p->col!=col && p->row!=row))continue;
        Opening o=deep_site(i);
        if(deep_i(area,o.x)==col && deep_j(area,o.z)==row)return true;
    }
    return false;
}
static inline bool deep_clear(int area,float x,float z,float radius) {
    int i=deep_i(area,x-radius),j=deep_j(area,z-radius);
    int w=deep_i(area,x+radius),h=deep_j(area,z+radius);
    for(int v=j;v<=h;v++)for(int u=i;u<=w;u++)
        if(deep_wall(dive_cell(area,u,v)))return false;
    return true;
}
// Signed distance to light, clamped to one cell either way. A carrier
// must be fully inside the patch to rise. The dark roof slopes down
// smoothly as the swimmer leaves the light.
static inline float deep_edge(int area,float x,float z) {
    int i=deep_i(area,x),j=deep_j(area,z);
    bool lit=dive_cell(area,i,j)=='j';
    float d2=16.f;
    for(int b=j-1;b<=j+1;b++)for(int a=i-1;a<=i+1;a++) {
        if((dive_cell(area,a,b)=='j')==lit)continue;
        float u=fmaxf(0,fabsf(x-4*(a-deep_cx(area))-2)-2);
        float v=fmaxf(0,fabsf(z-4*(b-deep_cz(area))-2)-2);
        d2=fminf(d2,u*u+v*v);
    }
    return (lit?-1:1)*sqrtf(d2);
}
