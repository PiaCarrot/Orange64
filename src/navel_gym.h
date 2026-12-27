#pragma once
// All strip coordinates, including the two staggered platforms, are
// movement squares in NavelGym.ablk. One square spans two field units.
enum { GYM_DECKS=27, GYM_ROUTES=40, GYM_PAIRS=10, GYM_DEFAULT=5 };
extern const uint8_t navel_decks[GYM_DECKS][3];  // x, z, width
extern const uint8_t navel_routes[GYM_ROUTES][4]; // x, z, length, color
extern const uint8_t navel_pairs[GYM_PAIRS][4]; // left x, z, left and right colors

static inline unsigned navel_gym_colors(const Game *g) {
    return g->gym_colors?g->gym_colors:GYM_DEFAULT;
}

static inline bool navel_gym_clinging(const Game *g) {
    return g->area==NAVEL_GYM && tile(g->x,g->z)=='C';
}

// Positive while showing the badge, negative during the return to the
// conversation. Bias the timestamps by one so time zero can show it.
static inline float navel_gym_presentation(const Game *g) {
    float t=g->time+1;
    float k=g->gym_badge>0?(t-g->gym_badge)*1.19f:(-g->gym_badge-t)*2.06f;
    return k<0?0:k>1?1:k;
}

void navel_gym_restore(const Game *g);
// Zero means no prompt. Positive values are one-based pairs. The car
// occupies six movement squares but responds as a single object.
int navel_gym_target(const Game *g);
