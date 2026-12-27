#pragma once
#include "overworld.h"

// Static terrain decorations are indexed by the baker in exactly the same
// sector order as the floor. Heights are still taken from the active mesh.
enum { SEA_OPEN, SEA_DRY, SEA_COAST, SEA_CURRENT };
enum { BLUFF=1,REEF,GRASS,FLOWERS,GLINT };
enum { SCENERY_PROPS=3300, SCENERY_WOODS=512, SCENERY_PALMS=88,
       SCENERY_COUNT=COLS*ROWS, SCENERY_MAGIC=0x49574f33, SCENERY_PACKED=0x49574f35, SCENERY_WIDE=96 };
// Tree geometry depends on the plant, not just the size of its mesh.
// Both walking and flight read these baked tags. Keep in sync with air_routes.py.
enum { GROVE_WOOD, GROVE_BAMBOO, GROVE_PINK, GROVE_BLUSH, GROVE_PALM };
typedef struct {
    uint8_t x,z,kind,radius;
    int16_t y;
} Prop;
// A signed 1/512 ground height is exact on the regular triangle grid.
// Displaced cliffs use INT16_MIN and resolve their true height in place.
typedef struct {uint8_t x,z;int16_t y;} Trunk;
static inline float trunk_y(Trunk p) {
    return p.y==INT16_MIN?ground_y(p.x+.5f,p.z+.5f):p.y*(1.f/512);
}
typedef struct {
    uint32_t magic,districts,offset[((DISTRICTS+5)/4)*4-2];
} SceneryIndex;
typedef struct {
    uint32_t district,props,woods,palms;
    uint8_t sea[ROWS][COLS],pad;
    Trunk trees[SCENERY_WOODS],coconuts[SCENERY_PALMS];
    uint8_t canopy[((SCENERY_WOODS+SCENERY_PALMS+31)/32)*16];
} SceneryDetails;
static inline unsigned grove_kind(const SceneryDetails *s,unsigned i) {
    return (s->canopy[i>>1]>>((i&1)*4))&15;
}
_Static_assert(sizeof(Trunk)==4 && sizeof(Prop)==6 && sizeof(SceneryIndex)%16==0 &&
               sizeof(SceneryDetails)%16==0 && (SCENERY_COUNT+1)%8==0,
               "Every scenery transfer starts on a cache line");

static inline unsigned seed(int x,int z) {
    unsigned h=(unsigned)x*317179u+(unsigned)z*1203191u;
    h=(h^(h>>11))*2654435769u;
    return h^(h>>16);
}
static inline bool wet(char t) {return t=='h'||t=='p'||t=='~'||t==' '||t==','||t=='o';}
static inline bool cliff(int x,int z) {
    if(ground_at(x,z)!='#')return false;
    const ClimbFace *f=climb_wall();
    return !f || (x|1)!=f->x || (z|1)!=f->z;
}
static inline bool fence(int x,int z) {
    int b=block_at(x,z);
    return !field_district && (b==0x45 || b==0x47);
}
