#pragma once
#include "bag.h"
#include "party.h"

typedef struct {
    Bag *bag;              // required for consuming a stone, unnecessary for previews
    uint16_t item, coins;  // used evolution item or zero, Gimmighoul coin balance
    uint8_t period;        // IW_MORN, IW_DAY, IW_NITE or IW_EVE, not a bit mask
    uint8_t landmark;
    uint8_t critical_hits; // this slot's hits in one won, offline, non-facility battle
    bool trade, rain, inverse; // rain includes overworld storms. Inkay needs Inverse Mode.
    bool shedinja_added;   // output from a successful growth_apply
    uint8_t item_row;      // 1-based selected stack. Zero for a scripted evolution.
} GrowthContext;

// Use a normal context (item=0, trade=false) after a level gain or eligible
// critical-hit victory. Trade and forced-item triggers are mutually exclusive.
// Preview never changes game state. Apply revalidates and commits one stage.
uint16_t growth_evolution(const Party *p, unsigned slot, const GrowthContext *ctx);
bool growth_apply(Party *p, unsigned slot, uint16_t target, GrowthContext *ctx);

// For level gains, pass the previous level and evolved=false. After evolution
// pass evolved=true to offer evolution moves first, then this species' moves
// at its current level. The return value includes entries beyond capacity.
unsigned growth_moves(const PartyMon *m, int from_level, bool evolved,
                      uint16_t *out, unsigned capacity);

// GetRemindableMoves returns unique moves at or below the current level in
// source order. The list excludes known moves and is capped before output.
enum { GROWTH_REMINDER_MAX = 32 };
unsigned growth_reminder(const PartyMon *m, uint16_t *out, unsigned capacity);
// Only consumes a Heart Scale if learning succeeds. As with TMs, -1 fills
// a vacancy. Choose a non-HM slot when all four moves are occupied.
bool growth_remind(Bag *bag, PartyMon *m, uint16_t move, int slot);
// The dedicated Move Deleter can remove HMs but cannot delete the last move.
bool growth_forget(PartyMon *m, int slot);
// Heat/Wash/Frost/Fan/Mow are 1..5. Reselecting the same appliance reverts
// to ordinary Rotom. Mark the returned species caught unless zero.
// Query the exact resulting move and its slot before asking for confirmation.
uint16_t growth_appliance(const PartyMon *m,unsigned appliance,int *slot);
uint16_t growth_rotom(Party *p, unsigned slot, unsigned appliance);

// When ctx.shedinja_added, call after resolving Ninjask's move prompts.
bool growth_sync_shedinja(Party *p, unsigned ninjask_slot);
