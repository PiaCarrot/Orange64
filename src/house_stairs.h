#pragma once
#include "indoors.h"

// Tile positions follow PlayersHouse1F. Both columns of the runner meet
// Mom's row at z=3.5. The original (11,0) warp is on the landing.
enum { HOUSE_STEPS=8 };
#define STAIR_FOOT 3.5f
#define STAIR_RUN (3.f/HOUSE_STEPS)
#define STAIR_RISE .223f

static inline float house_elevation(int room,float x,float z) {
    if(room!=ROOM_HOME_1F || x<9.5f || z>=STAIR_FOOT)return 0;
    // Ease the hip across each riser. Keep the rest of the step level.
    float n=(STAIR_FOOT-z)/STAIR_RUN;
    n+=n<.34f?n:.34f;
    if(n<=0)return 0;
    if(n>=HOUSE_STEPS)return STAIR_RISE*HOUSE_STEPS;
    int step=(int)n;
    float t=(n-step)/.68f;
    if(t>1)t=1;
    return (step+t*t*(3-2*t))*STAIR_RISE;
}
