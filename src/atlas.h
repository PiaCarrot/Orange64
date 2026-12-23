#pragma once
#include <libdragon.h>

// First page per source in tools/field_atlas.py. Material indices are
// unchanged. All pages use the original 64 x 32 UV grid.
enum { ATLAS_ISLAND=0, ATLAS_BORDER=16, ATLAS_IVY=21,
       ATLAS_HANGAR=25, ATLAS_HERO=29, ATLAS_BAMBOO=38, ATLAS_CANE_LINE=39, ATLAS_COUNT=40 };

// Indexed pages occupy the lower 2 KiB of TMEM. End the batch before
// a direct-color material, which is free to use the entire 4 KiB.
void atlas_upload(unsigned page,const rdpq_texparms_t *parms);
void atlas_read_rgba16(unsigned page,uint16_t *dest);
static inline void atlas_end(void) {
    rdpq_mode_tlut(TLUT_NONE);
}
