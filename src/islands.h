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
typedef struct {
    uint32_t flags,wins;
    uint16_t cave_block,held_block;
    uint8_t marill,center,last_heal,best;
} Islands;
