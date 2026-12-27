#pragma once
#include "deep.h"
#include "scenery.h"

// Place each outcrop once in the local dive grid. The controller and the
// renderer use the same centres. Keep clear water under the entry shaft.
typedef struct {
    float x,z,size;
    unsigned variation;
} ReefPatch;

static inline ReefPatch reef_patch(int area,int i,int j) {
    unsigned n=seed(i+134+area*53,j+238+area*97);
    float x=i*4.f+(n&31)*.09f,z=j*4.f+((n>>8)&31)*.09f;
    return (ReefPatch){x,z,.78f+((n>>12)&7)*.107f,n};
}
static inline bool reef_rock(ReefPatch p) {
    return (p.variation&1) && p.x*p.x+p.z*p.z>3.2f*3.2f;
}
static inline bool reef_fan(ReefPatch p) {
    return (p.variation&3)==1 || (p.variation&15)==8;
}

// The sand slopes continuously. Round the edge of each reef head into a
// gentle rise so the flippers slide over it without a sudden upward snap.
static inline float reef_clearance(int area,float x,float z) {
    float sand=reef_bottom(x,z),floor=sand;
    int cx=(int)floorf(x*.25f),cz=(int)floorf(z*.25f);
    for(int j=cz-2;j<=cz+1;j++)for(int i=cx-2;i<=cx+1;i++) {
        char cell=dive_cell(area,deep_cx(area)+i,deep_cz(area)+j);
        if(deep_wall(cell) || cell=='g' || cell=='S' || cell=='D')continue;
        if(deep_reserved(area,deep_cx(area)+i,deep_cz(area)+j))continue;
        ReefPatch p=reef_patch(area,i,j);
        if(!reef_rock(p))continue;
        float u=p.x-x,v=p.z-z,d=u*u+v*v;
        if(d>=24)continue;
        float top=reef_bottom(p.x,p.z)+.84f*p.size;
        floor=fmaxf(floor,sand+(top-sand)*ride_ease((24-d)*.056f));
    }
    return floor;
}
