#pragma once
#include <stdint.h>
// Every opt-in gift has its own pending and delivered state. Map item
// flags are separate and stay in Game::stored, one mask per district.
enum {
    IS_ROCKETS=1u<<0, IS_TRACEY_CENTER=1u<<1, IS_TRACEY_BATTLE=1u<<2,
    IS_LAPRAS=1u<<3, IS_CROSS=1u<<4, IS_CISSY=1u<<5, IS_TM_SCALD=1u<<6,
    IS_SENTA_LEFT=1u<<7, IS_PRACTICE=1u<<8, IS_BALL_GUY=1u<<9,
    IS_PINKAN=1u<<10, IS_STASH_BEGUN=1u<<11, IS_ELDER=1u<<12,
    IS_GRANDDAUGHTER=1u<<13, IS_FEEDERS=1u<<14, IS_PAT=1u<<15,
    IS_BAMBOO=1u<<16, IS_ROD=1u<<17, IS_LUNA=1u<<18, IS_SCAN=1u<<19,
    IS_CHARLIE=1u<<20, IS_REVIVE=1u<<21, IS_PREMIER=1u<<22,
    IS_MOMENT=1u<<23, IS_CYND=1u<<24, IS_TOTO=1u<<25, IS_CHIK=1u<<26,
    IS_NET=1u<<27, IS_POKERUS_NOTICE=1u<<28,
    // The campaign option lives on the adventure. Game.challenge is a
    // trainer pose used by the renderer, independent of this setting.
    IS_CHALLENGE_MODE=1u<<29, IS_FLAGS_MAX=(1u<<30)-1,
    // These two bits only apply to the Field Test with its flight kit.
    IS_ORANGE_COVE=1u<<30, IS_ORANGE_GROVE=1u<<31
};
// Independent of the first badge flags, whose bit positions are frozen
// in the Mikan save format. A single feeder can attract a swarm at a time.
enum {
    EAST_MATEO=1u<<0, EAST_1F=1u<<1, EAST_B1F=1u<<2, EAST_BROCK=1u<<3,
    EAST_ONIX=1u<<4, EAST_PASSION=1u<<5, EAST_BIG_DOLL=1u<<6, EAST_STONE=1u<<7,
    EAST_CHARCOAL=1u<<8, EAST_DIG=1u<<9, EAST_PRIMA=1u<<10, EAST_JENNY=1u<<11,
    EAST_TREES=1u<<12, EAST_POND_OFF=1u<<13, EAST_B1F_END=1u<<14,
    EAST_PIER=1u<<15, EAST_ORANGE_RAIL=1u<<16,
    EAST_FUKUHARA_TRACEY=1u<<17, EAST_NAVEL_CROSS=1u<<18,
    EAST_DANNY_CAVE=1u<<19, EAST_DANNY_GYM=1u<<20,
    EAST_DANNY=1u<<21, EAST_TM_AVALANCHE=1u<<22,
    EAST_ORANGE_SUNBURST=1u<<23, EAST_ORANGE_PINKAN=1u<<24,
    EAST_BLOOD_MOON=1u<<25, EAST_TRAVEL_COMPLETE=1u<<26,
    EAST_DANNY_CALLED=1u<<27, EAST_RANGI=1u<<28,
    EAST_MAX=(1u<<29)-1
};
typedef struct {
    uint64_t wins;
    uint32_t flags,east,wins_east;
    uint16_t curio,wave_best,pinkan_block;
    uint16_t cave_block,held_block;
    uint8_t marill,center,last_heal,best,dive_items;
    uint8_t wins_extra[56]; // Ordinary trainers 69..516, least significant bit first.
} Islands;

static inline unsigned island_badges(const Islands *m) {
    return !!(m->flags&IS_CISSY)+!!(m->east&EAST_DANNY);
}

// The first two fruit retain their original bits in older adventures.
enum { FRUIT_COVE=1, FRUIT_GROVE=2, FRUIT_RAIL=4, FRUIT_SUNBURST=8, FRUIT_PINKAN=16 };
static inline uint8_t sky_oranges(const Islands *islands) {
    return (islands->flags>>30) | (islands->east&EAST_ORANGE_RAIL?FRUIT_RAIL:0) |
           (islands->east&EAST_ORANGE_SUNBURST?FRUIT_SUNBURST:0) |
           (islands->east&EAST_ORANGE_PINKAN?FRUIT_PINKAN:0);
}
