#pragma once
#include <stdbool.h>
#include <stdint.h>

// Original IslandWalker indices. Keep both bytes for species, items and moves.
#include "battle_data_ids.inc"

enum { BD_LEVEL_CAP=100, BD_MOVE_SLOTS=4, BD_STARTER_LEVEL=5 };

enum {
    BD_MOVE_CONTACT        = 1u <<  0,
    BD_MOVE_SOUND          = 1u <<  1,
    BD_MOVE_BULLET         = 1u <<  2,
    BD_MOVE_HIGH_CRIT      = 1u <<  3,
    BD_MOVE_SNATCHABLE     = 1u <<  4,
    BD_MOVE_NO_METRONOME   = 1u <<  5,
    BD_MOVE_NO_ASSIST      = 1u <<  6,
    BD_MOVE_NO_SLEEP_TALK  = 1u <<  7,
    BD_MOVE_NO_MIRROR_MOVE = 1u <<  8,
    BD_MOVE_NO_COPYCAT     = 1u <<  9,
    BD_MOVE_PUNCH          = 1u << 10,
    BD_MOVE_BITE           = 1u << 11,
    BD_MOVE_PULSE          = 1u << 12,
    BD_MOVE_SLICE          = 1u << 13,
    BD_MOVE_RECOIL         = 1u << 14,
    BD_MOVE_RECKLESS       = 1u << 15,
    BD_MOVE_WIND           = 1u << 16,
    BD_MOVE_POWDER         = 1u << 17,
    BD_MOVE_ALWAYS_HIT     = 1u << 18
};

typedef struct {
    const char *name;
    uint16_t id, base_exp;
    uint8_t hp, atk, def, spe, spa, spd;  // Speed precedes the special stats
    uint8_t yield[6];
    uint8_t type[2], catch_rate, growth, gender, ability[3]; // third is hidden or BD_NO_ABILITY
    uint16_t item[2], drop; // wild held items after regional substitutions, battle drop
    uint16_t weight, height; // hectograms and decimetres
    uint16_t battle_weight; // GetSpeciesWeight uses PokemonBodyData in tenths of a pound
    uint8_t happiness, hatch_cycles, egg[2];
} BdSpecies;

typedef struct {
    const char *name;
    uint16_t id;
    uint8_t effect, power, type, category, accuracy, pp, chance;
    int8_t priority;
    uint8_t target;
    uint32_t flags;
} BdMove;

typedef struct {
    uint16_t species;
    uint8_t level;
} BdEncounter;

// Original argument order after the method and before the destination.
// EVOLVE_STAT uses param=comparison, extra=level. EVOLVE_TRADE uses
// UINT16_MAX for no required item. HOLD/LEVEL_TIME/ITEM_TIME use a time
// mask in extra, HAPPINESS_TIME uses BD_TR_MORNDAY or BD_TR_EVENITE
// in param. ITEM_MOVE_TYPE uses param=item, extra=move and other=type.
typedef struct {
    uint16_t species, param, extra, other;
    uint8_t method;
} BdEvolution;

// Returned pointers have static lifetime. Single-type species repeat their
// type, so apply the second multiplier only for a distinct second type.
const BdSpecies *bd_species(uint16_t id);
uint16_t bd_parent_species(uint16_t species); // one form link
uint16_t bd_base_species(uint16_t species);   // all links, still an IslandWalker ID
uint16_t bd_dex_number(uint16_t species);     // numbered Orange Dex entry or zero
uint8_t bd_dex_mark(uint16_t species);        // 1 solid star, 2 outline, 0 ordinary
uint16_t bd_dex_species(unsigned index);      // one-based NewPokedexOrder, including forms
uint16_t bd_dex_alphabetical(unsigned index); // one-based display name order
uint16_t bd_next_form(uint16_t species);     // next gallery form, zero at the end
const char *bd_ability_name(uint16_t id);
const BdMove *bd_move(uint16_t id);
const char *bd_type_name(uint8_t type);
int bd_matchup(uint8_t attack, uint8_t defense);   // 0, 5, 10 or 20 tenths
// Return both chart multipliers in IslandWalker's table order. Missing
// entries are neutral. A repeated defending type applies exactly once.
void bd_matchup_steps(uint8_t attack,uint8_t first,uint8_t second,bool freeze_dry,uint8_t steps[2]);
// When one defensive type resists and the other is weak, the order in
// TypeMatchups matters. A division can discard a point before doubling.
bool bd_resistance_first(uint8_t attack, uint8_t first, uint8_t second, bool freeze_dry);
uint32_t bd_xp(uint16_t species, int level);     // Total XP at levels 1..100
// Last four level-up moves, oldest first. Returns count and clears empty slots.
uint8_t bd_level_moves(uint16_t species, int level, uint16_t moves[4]);
// Learn only at this level. The general version returns the full count even
// when the output buffer is shorter or NULL, e.g. for long level-one lists.
uint8_t bd_learn_moves(uint16_t species, int level, uint16_t moves[4]);
unsigned bd_moves_at_level(uint16_t species, int level, uint16_t *moves, unsigned capacity);
uint16_t bd_tm_move(uint16_t item); // TM or HM item to move
bool bd_can_learn_tm(uint16_t species, uint16_t move); // also handles tutors
bool bd_hm_move(uint16_t move); // protected from normal move replacement
// First the three moves taught by MoveTutor, then the 14 add_mt entries.
enum { BD_TUTOR_COUNT = 3 + BD_NUM_TUTORS };
uint16_t bd_tutor_move(unsigned index); // zero-based, 0 if out of bounds
// Iterate by learnset index to preserve the Move Reminder's original order.
uint16_t bd_level_entry(uint16_t species, unsigned index, unsigned *level);

const BdEvolution *bd_evolutions(uint16_t species, unsigned *count);
bool bd_can_evolve(uint16_t species);
bool bd_eviolite(uint16_t species); // also includes EVOLVE_NEVER ancestry
uint8_t bd_evolution_moves(uint16_t species, uint16_t moves[4]);
uint16_t bd_evolution_move(uint16_t species);
uint16_t bd_mega(uint16_t species, uint16_t item);
uint16_t bd_mega_item(uint16_t species);

// Pass a field area and island_period() value. Roll for encounter chance
// separately from the percentile used to choose a species and level.
unsigned bd_rate(int area, int period);
int bd_pinkan_table(uint16_t block);
int bd_reef_table(void); // Route 55 kelp
int bd_dive_table(int area); // submerged land-style table, -1 if absent
int bd_cave_table(uint16_t block); // encounter area key for the active Altering Cave swarm
BdEncounter bd_roll(int area, int period, unsigned roll);
unsigned bd_water_rate(int area, int period);
const BdEncounter *bd_wild_slots(int area,int period,bool water,unsigned *count);
BdEncounter bd_water_roll(int area, int period, unsigned roll);
BdEncounter bd_wild_roll(int area, int period, bool water, bool lure, unsigned roll);
// Roll uniformly in [0, bd_wild_weight(...)) for ability type filtering.
// A negative type disables filtering. An empty filtered pool returns zero.
unsigned bd_wild_weight(int area, int period, bool water, bool lure, int type);
BdEncounter bd_wild_select(int area, int period, bool water, bool lure, int type, unsigned roll);
