#pragma once
#include "world.h"
#include "pack.h"
#include "encounter.h"

enum {
    BAG_LOG_ENTRIES=BAG_PINKAN_BERRY-BAG_PECHA_BERRY+1,
    BAG_LOG_BYTES=(BAG_LOG_ENTRIES+7)/8, BAG_LOG_ROWS=6
};
typedef struct {
    uint8_t berries[BAG_LOG_BYTES]; // wBerryLogFlags, the only persistent field
    bool active,detail,reverse,submerged;
    uint8_t cursor,scroll,count,method,period,area;
    uint16_t item,species[POKESCAN_MAX_MONS];
} KeyViews;

static inline bool berry_log_seen(const KeyViews *v,unsigned index) {
    return index<BAG_LOG_ENTRIES && (v->berries[index>>3]&(1u<<(index&7)));
}
struct Adventure;
bool key_views_open(struct Adventure *a,Game *g,uint16_t item);
void key_views_update(struct Adventure *a,Game *g,Controls c,MenuInput k,float dt);

// CheckForHiddenItems uses a 10 by 9 screen in original movement cells.
// Its right edge is one tile farther from the hero than its left edge.
static inline bool itemfinder_range(int dx,int dz) {
    return dx>=-4 && dx<=5 && dz>=-4 && dz<=4;
}
bool itemfinder_ping(const struct Adventure *a,const Game *g);
