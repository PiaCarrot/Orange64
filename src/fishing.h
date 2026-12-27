#pragma once
#include "world.h"
#include <math.h>

typedef struct {
    int from,to;
    float mix,pitch,bend,air,back;
} RodPose;

static inline float rod_ease(float x) {
    x=fminf(1.f,fmaxf(0.f,x));
    return x*x*(3-2*x);
}

// Rod waiting at the water's edge. Only the breeze animates the hands.
static inline RodPose waiting_rod(float time) {
    float mix=.03f+.029f*cosf(time*3.14f);
    return (RodPose){.to=2,.mix=mix,.pitch=.55f-.395f*mix,
                     .bend=.08f+.024f*sinf(time*5.1f),.air=1};
}

// One clock drives the wrist keys, tip deflection, bobber and ripples.
// The pond shares these poses with field fishing. Its line follows the
// bait simulation after release, even when the player changes direction.
static inline RodPose rod_pose(const Game *g) {
    const CastLine *f=&g->fishing;
    float age=f->time,hook=age-f->stop;
    RodPose k={.air=rod_ease((age-.34f)/.42f),.back=rod_ease((hook-.11f)/.47f)};
    if(age<.29f) {
        k.from=0;k.to=1;k.mix=rod_ease(age/.29f);
        k.bend=.39f*sinf(age*10.83f);
    } else if(age<.52f) {
        k.from=1;k.to=2;k.mix=rod_ease((age-.29f)/.23f);
        k.bend=-.54f*sinf((age-.29f)*13.66f);
    } else if(age<.94f) {
        k.from=2;k.to=0;k.mix=rod_ease((age-.52f)/.42f);
        k.bend=.37f*(1-k.mix)*cosf((age-.52f)*19.3f);
    } else if(f->pond && f->bite) {
        k.from=f->landing?3:0;k.to=f->landing?4:3;
        k.mix=f->landing?rod_ease(hook/.18f):.27f+.61f*f->tension+.085f*sinf(g->time*9);
        k.bend=f->landing?.57f*(1-k.mix):.47f+.58f*f->tension;
    } else if(hook<0) {
        return waiting_rod(g->time);
    } else if(hook<.23f) {
        k.from=0;k.to=3;k.mix=rod_ease(hook/.23f);
        k.bend=f->bite?.32f+.43f*k.mix:.18f;
    } else {
        k.from=3;k.to=f->bite?4:0;k.mix=rod_ease((hook-.23f)/.34f);
        k.bend=(f->bite?.76f:.21f)*(1-k.mix);
    }
    static const float elevation[]={.55f,2.13f,.155f,1.17f,1.46f};
    k.pitch=elevation[k.from]+(elevation[k.to]-elevation[k.from])*k.mix;
    return k;
}
