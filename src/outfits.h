#pragma once
#include <stdbool.h>

// Boutique inventory order. Keep separate from resident and trainer roles.
typedef enum {
    OUTFIT_BASE, OUTFIT_SEIFUKU, OUTFIT_SANTA, OUTFIT_INDIGO,
    OUTFIT_ROCKET, OUTFIT_ROCKET_WHITE,
    OUTFIT_LAGOON, OUTFIT_BLOSSOM, OUTFIT_CITRUS, OUTFIT_MIDNIGHT,
    OUTFIT_COUNT
} OrangeOutfit;

// Set before drawing the frame. All field and battle passes inherit this
// look, including reflection passes. The studio supplies its own pose.
void actor_outfit(unsigned id,bool fitting);
