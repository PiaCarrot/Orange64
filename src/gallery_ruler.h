#pragma once
#include <math.h>
#include "practice.h"

typedef struct {
    uint8_t idle,turn,angle,lift;
    int8_t left,right;
} GalleryFit;
#include "gallery_fit.inc"

// The gallery and its offline guide use the same on-cartridge ruler.
// Cap the space a decimetre occupies for the smallest subjects.
#define GALLERY_RULER .222f

static inline float gallery_ratio(unsigned base,unsigned form,unsigned actor) {
    DuelSize s=duel_size(actor);
    // Compare Megas at their actual battle proportions. Measuring to
    // the tip of a tail would cancel the idle-pose correction.
    if(form>=BD_FIRST_MEGA_POKEMON && form<=BD_VICTREEBEL_VALENCIA_MEGA)
        return s.height/.14f;
    if(base==BD_GIMMIGHOUL && form==BD_GIMMIGHOUL_ROAMING)
        return 3*s.height/duel_size(BD_GIMMIGHOUL).height;
    return duel_stature(actor)*s.height/s.top;
}

// The two input caps already include the chosen pose and camera angle.
// Inspect fills each pedestal independently. Otherwise, let whichever
// actor needs more room set the shared scale.
static inline void gallery_magnify(const unsigned id[2],const float fit[2],
                                   const float cap[2],bool inspect,float out[2]) {
    if(inspect) {
        for(int i=0;i<2;i++)out[i]=cap[i]/fit[i];
        return;
    }
    float ratio[2],ruler=GALLERY_RULER;
    for(int i=0;i<2;i++) {
        ratio[i]=gallery_ratio(id[0],id[1],id[i]);
        ruler=fminf(ruler,cap[i]/ratio[i]);
    }
    for(int i=0;i<2;i++)out[i]=fminf(cap[i],ruler*ratio[i])/fit[i];
}
