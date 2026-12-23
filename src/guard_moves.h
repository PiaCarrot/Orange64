#pragma once
#include "battle_data.h"

// Keep the stage geometry and the lens on the same subject.
static inline bool guard_team(unsigned move) {
    return move==BD_REFLECT || move==BD_LIGHT_SCREEN || move==BD_SAFEGUARD;
}
static inline bool guard_move(unsigned move) {
    switch(move) {
        case BD_PROTECT:case BD_DETECT:case BD_KINGS_SHIELD:
        case BD_BANEFUL_BUNKER:case BD_MAGIC_COAT:case BD_BARRIER:
        case BD_IRON_DEFENSE:case BD_HARDEN:case BD_DEFENSE_CURL:
        case BD_ENDURE:case BD_ACID_ARMOR:case BD_SHELTER:return true;
        default:return guard_team(move);
    }
}
