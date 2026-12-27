#pragma once
#include "scene.h"

typedef struct {
    uint32_t deep, shore, horizon, sky, zenith, fog;
    uint32_t cloud, cloud_low, ridge, ridge_shade, ridge_base;
    uint32_t stone, ambient, leaf, leaf_shade, water, reflection;
    uint32_t actor, bounce, tile;
    uint32_t lamps, stars, sunrise, sunset, moon;
} LightSet;

extern LightSet light;
extern bool full_daylight;
void light_update(const Game *g);
const LightSet *light_noon(void);
uint16_t *light_palette(void);

static inline uint32_t color_mix(uint32_t a,uint32_t b,unsigned n) {
    unsigned m=256-n;
    return (((a&0xff00ff)*m+(b&0xff00ff)*n)>>8 & 0xff00ff)
         | (((a&0xff00)*m+(b&0xff00)*n)>>8 & 0xff00);
}

static inline color_t light_rgba(uint32_t rgb,uint8_t alpha) {
    return RGBA32(rgb>>16,(rgb>>8)&255,rgb&255,alpha);
}

static inline void light_ink(uint32_t key,uint32_t ambient) {
    if (full_daylight) return;
    rdpq_set_prim_color(light_rgba(key,255));
    rdpq_set_env_color(light_rgba(ambient,255));
}

// The RDP grades the original texel * vertex shade, so cached geometry
// and every LOD can change together. Cutouts keep their original alpha.
static inline void light_texture(bool cutout) {
    if (full_daylight) {
        if (cutout) rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(0,0,0,TEX0)));
        else rdpq_mode_combiner(RDPQ_COMBINER_TEX_SHADE);
    } else if (cutout) {
        rdpq_mode_combiner(RDPQ_COMBINER2((TEX0,0,SHADE,0),(0,0,0,TEX0),
                                          (COMBINED,0,PRIM,ENV),(0,0,0,COMBINED)));
    } else {
        rdpq_mode_combiner(RDPQ_COMBINER2((TEX0,0,SHADE,0),(TEX0,0,SHADE,0),
                                          (COMBINED,0,PRIM,ENV),(0,0,0,COMBINED)));
    }
}
static inline void light_solid(void) {
    if (full_daylight) rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    else rdpq_mode_combiner(RDPQ_COMBINER1((SHADE,0,PRIM,ENV),(0,0,0,SHADE)));
}
