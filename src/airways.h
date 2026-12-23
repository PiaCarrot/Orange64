#pragma once
#include "world.h"
#include <math.h>

// Covers the outdoor groups in shore_data. Adjacent transfer gates face
// one another over narrow forest belts. No offsets enter a saved position.
enum { SKY_ORCHARD=AREAS, SKY_GROVE, SKY_PLACES, SKY_SEA=255 };
static inline Opening sky_offset(int area) {
    if(area>=THICKET)return (Opening){-10,-522};
    if(area>=ROUTE52)return (Opening){-58,-394};
    if(area==JUNGLE)return (Opening){-62,-254};
    if(area>=TANGELO)return (Opening){-64,area==TANGELO?-120:-116};
    return (Opening){0,0};
}
static inline Opening fly_landing(int area) {
    if(area==SKY_ORCHARD)return (Opening){12,119};
    if(area==SKY_GROVE)return (Opening){27,-141};
    Opening o=sky_offset(area);
    return (Opening){o.x+landing[area][0]+.5f,o.z+landing[area][1]+.5f};
}
static inline const char *sky_name(int area) {
    return area==SKY_ORCHARD?"Hangar Cove":area==SKY_GROVE?"Canopy Grove":
           (unsigned)area<AREAS?names[area]:"Open Sea";
}
#define SKY_X0 (-57.f)
#define SKY_X1 246.f
#define SKY_Z0 (-464.f)
#define SKY_Z1 232.f
#define SKY_FLOOR 11.5f
#define SKY_TOP 37.5f
#define REEF_RADIUS 35.f
#define REEF_WINDOW 3.8f

// Interpolate over the same diagonal the sand triangle strip uses.
extern const int16_t reef_nodes[49][49];
static inline float reef_bottom(float x,float z) {
    float u=fminf(48,fmaxf(0,24+.5f*x)),v=fminf(48,fmaxf(0,24+.5f*z));
    int i=u<48?(int)u:47,j=v<48?(int)v:47;
    u-=i;v-=j;
    const int16_t (*p)[49]=reef_nodes+j;
    float top=p[0][i],bottom=p[1][i+1];
    return (u>v?(1-u)*top+(u-v)*p[0][i+1]+v*bottom:
                 (1-v)*top+(v-u)*p[1][i]+u*bottom)/128.f;
}
static inline float reef_dist2(float x,float z,Opening w) {
    float u=x-w.x,v=z-w.z;
    return u*u+v*v;
}
static inline float ride_ease(float f) {
    f=f<0?0:f>1?1:f;
    return f*f*(3-2*f);
}
