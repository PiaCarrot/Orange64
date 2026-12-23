#pragma once
#include <stdint.h>

// Capacities include the terminating zero. All text is reflowable UTF-8.
enum { INFO_DESCRIPTION_BYTES=64, INFO_CATEGORY_BYTES=24, INFO_DEX_BYTES=144 };
typedef struct {
    uint16_t height, weight;       // decimetres and hectograms
    uint16_t height_us, weight_us; // feet*100 + inches and tenths of a pound
    char category[INFO_CATEGORY_BYTES]; // e.g. "Seed", without "Pokémon"
    char text[INFO_DEX_BYTES];
} InfoDex;

// Use permanent IslandWalker IDs, including distinct species/form IDs.
// Each function owns a one-row cache. Its pointer remains valid until
// the next call to that function for another ID. Invalid IDs or failed
// reads return NULL. Ability 0 has its original "No special ability." text.
const char *info_move(uint16_t move);
const char *info_ability(uint16_t ability);
const InfoDex *info_dex(uint16_t species);
