#pragma once

#include "party.h"

// IslandWalker's wStepCount, wPoisonStepCount, wHappinessStepCount. Initialize
// once to zero. Keep these across maps, resetting poison on MAPSETUP_RELOADMAP.
typedef struct {
    uint8_t steps, poison, happiness;
} CareState;

typedef struct {
    const char *name;
    uint16_t trainer;
    uint8_t period, landmark; // original time ID and GetWorldMapLocation
    bool female, instant_hatch;
} CareContext;

// All result fields are party slot masks. poison includes the final cure tick.
// ready is set before hatch processing. With no context, use care_hatch later.
typedef struct {
    uint8_t poison, cured, hatched, friendship, ready;
} CareStep;
typedef struct {
    uint8_t juice, mail, pokerus;
} CareAfter;

enum { CARE_EGG_LEVEL=5, CARE_HATCH_HAPPINESS=120, CARE_CAUGHT_EGG_LEVEL=1 };

// In the same order as the HAPPINESS_* constants and happiness_changes.asm.
typedef enum {
    CARE_GAINLEVEL=1, CARE_USEDITEM, CARE_USEDXITEM, CARE_GYMBATTLE, CARE_LEARNMOVE,
    CARE_FAINTED, CARE_POISONFAINT, CARE_BEATENBYSTRONGFOE,
    CARE_OLDERCUT1, CARE_OLDERCUT2, CARE_OLDERCUT3,
    CARE_YOUNGCUT1, CARE_YOUNGCUT2, CARE_YOUNGCUT3,
    CARE_BITTERPOWDER, CARE_ENERGYROOT, CARE_REVIVALHERB, CARE_GROOMING,
    CARE_GAINLEVELATHOME, CARE_BERRY_PLUS10, CARE_BERRY_PLUS20,
    CARE_BERRY_PLUS30, CARE_BERRY_MINUS30
} CareEvent;

// One call per counted map step. Skip link-room and interrupted steps,
// including a lure/repel expiry. A ready egg preempts the poison pulse.
CareStep care_step(CareState *state, Party *party, const CareContext *ctx);
unsigned care_egg_rate(const Party *party);
// Prepare a level-five gift or pre-generated offspring before party_add.
// Keep inherited moves, IVs, personality, Ball and Magikarp pattern. Pass
// lock_form only for a Valencia family whose species an Everstone locked.
bool care_make_egg(PartyMon *mon, bool lock_form);
bool care_hatch(Party *party, unsigned slot, const CareContext *ctx);
unsigned care_egg_odds(unsigned compatibility, bool oval_charm);

// Signed actual change after thresholds, caught Ball, held Bell and bounds.
int care_adjust(PartyMon *mon, int delta);
int care_change(PartyMon *mon, CareEvent event);
int care_level_up(PartyMon *mon, uint8_t landmark);
int care_faint(PartyMon *mon, unsigned foe_level);
uint8_t care_gym(Party *party);
// Happiness only, after a successful use. For candies call care_level_up on
// a level gain. Do not also award the item's old, unmodified happiness gain.
int care_item(PartyMon *mon, uint16_t item);
void care_trade(PartyMon *mon);

// Softboiled or Milk Drink in the party menu. Transfers one fifth of the
// user's max HP to a different injured teammate. Does not spend PP.
bool care_share_hp(Party *party, unsigned giver, unsigned recipient);

// Ready for hidden-item tables. Consume a second roll only for Super Luck.
uint8_t care_field_roll(const Party *party, uint32_t *seed);
// Isolated held-item factor for XP calculators. The battle core already
// applies this factor once, before level scaling.
uint32_t care_lucky_egg_xp(const PartyMon *mon, uint32_t xp);
// After pickup and evolution on a regular non-link victory. Skip Safari and
// facility battles. This is separate from the overworld step counters.
CareAfter care_after_win(Party *party, uint32_t *seed);
// RTC days elapsed, not steps. Returns slots whose active infection ended.
uint8_t care_days(Party *party, unsigned days);
