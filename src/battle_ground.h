#pragma once
#include "world.h"

static inline bool ice_cave(int area) {
    return area==NAVEL_1F || area==NAVEL_2F || area==NAVEL_B1F;
}
// InitBattleEnvironment consults the player's standing collision. The
// movement grid merges ice with cave floor and snow with short grass.
// Read the permanent quadrants so Nature Power can still tell them apart.
static inline bool frozen_floor(const Game *g) {
    if(g->area!=NAVEL && !ice_cave(g->area))return false;
    char t=shore_base(g->area,g->x,g->z);
    return t=='I' || t=='s';
}
