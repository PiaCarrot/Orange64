#include "battle_data.h"
#include "world.h"
#include <stddef.h>

typedef struct { uint8_t defense, value; } Match;
typedef struct { uint8_t percent, group; } WildPeriod;
typedef struct { uint16_t species, item, form; } MegaRule;
typedef struct { uint8_t a, b; int8_t c; uint8_t d, e; } Growth;
#include "battle_data_tables.inc"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

const BdSpecies *bd_species(uint16_t id) {
    return id && id <= BD_NUM_POKEMON ? roster + (id-1) : NULL;
}

uint16_t bd_parent_species(uint16_t species) {
    if (species > BD_NUM_POKEMON) return 0;
    return species < BD_FORM_POKEMON ? species : form_parent[species-BD_FORM_POKEMON];
}

uint16_t bd_base_species(uint16_t species) {
    // Some Megas have a regional form as their immediate parent.
    while (species >= BD_FORM_POKEMON) species = bd_parent_species(species);
    return species;
}

uint16_t bd_dex_number(uint16_t species) {
    if (!bd_species(species)) return 0;
    uint16_t code = dex_numbers[species-1];
    return code <= BD_NUM_DEX_POKEMON ? code : 0;
}

uint8_t bd_dex_mark(uint16_t species) {
    if (!bd_species(species)) return 0;
    uint16_t code = dex_numbers[species-1];
    return code > BD_NUM_DEX_POKEMON ? (uint8_t)(65536u-code) : 0;
}

uint16_t bd_dex_species(unsigned index) {
    return index && index <= COUNT(dex_order) ? dex_order[index-1] : 0;
}

uint16_t bd_dex_alphabetical(unsigned index) {
    return index && index <= COUNT(dex_alpha) ? dex_alpha[index-1] : 0;
}

uint16_t bd_next_form(uint16_t species) {
    if (species > BD_NUM_POKEMON || !dex_next[species]) return 0;
    return BD_FORM_POKEMON - 1 + dex_next[species];
}

const char *bd_ability_name(uint16_t id) {
    return id < COUNT(ability_names) ? ability_names[id] : ability_names[0];
}

const BdMove *bd_move(uint16_t id) {
    return id && id <= BD_NUM_ATTACKS ? techniques + (id-1) : NULL;
}

const char *bd_type_name(uint8_t type) {
    return type < COUNT(type_names) && type_names[type] ? type_names[type] : "???";
}

int bd_matchup(uint8_t attack, uint8_t defense) {
    if (attack < COUNT(match_offset)-1)
        for (unsigned i = match_offset[attack]; i < match_offset[attack+1]; ++i)
            if (matchup[i].defense == defense) return matchup[i].value;
    return 10;
}

void bd_matchup_steps(uint8_t attack,uint8_t first,uint8_t second,bool freeze_dry,uint8_t steps[2]) {
    steps[0]=steps[1]=10;
    if (attack>=COUNT(match_offset)-1) return;
    unsigned n=0;
    for (unsigned i=match_offset[attack]; i<match_offset[attack+1]; i++) {
        if (matchup[i].defense!=first && matchup[i].defense!=second) continue;
        steps[n++]=freeze_dry && matchup[i].defense==BD_WATER?20:matchup[i].value;
        if (n==2 || first==second) break;
    }
    // Preserve the regular mode's Freeze-Dry override under Normalize.
    // Normal has no Water row. Inverse Mode requests only Ice vs Water.
    if (freeze_dry && attack==BD_NORMAL && n<2 && (first==BD_WATER || second==BD_WATER))
        steps[n]=20;
}

bool bd_resistance_first(uint8_t attack, uint8_t first, uint8_t second, bool freeze_dry) {
    if (first==second) return false;
    uint8_t steps[2];
    bd_matchup_steps(attack,first,second,freeze_dry,steps);
    return steps[0]==5;
}

uint32_t bd_xp(uint16_t species, int level) {
    const BdSpecies *s = bd_species(species);
    if (!s || level <= 1) return 0;
    if (level > BD_LEVEL_CAP) level = BD_LEVEL_CAP;
    if (s->growth == BD_GROWTH_ERRATIC) return erratic_xp[level-1];
    if (s->growth == BD_GROWTH_FLUCTUATING) return fluctuating_xp[level-1];
    // CalcExpAtLevel truncates only the cubic term before the additions.
    const Growth *g = growth_rates + s->growth;
    int square = level * level;
    return (uint32_t)(g->a * square * level / g->b + g->c * square + g->d * level - g->e);
}

enum { LEARN_RADIX = BD_NUM_ATTACKS+1 };

uint8_t bd_level_moves(uint16_t species, int level, uint16_t moves[4]) {
    if (!moves) return 0;
    unsigned count = 0;
    if (bd_species(species)) {
        // FillMoves stops at the first higher level and rejects duplicates
        // only while they remain in the four slots. Keep source list order.
        for (const uint16_t *p = learn_words + learn_start[species-1]; *p; ++p) {
            if (*p / LEARN_RADIX > level) break;
            uint16_t move = *p % LEARN_RADIX;
            unsigned i = 0;
            while (i < count && moves[i] != move) ++i;
            if (i != count) continue;
            if (count == BD_MOVE_SLOTS) {
                for (i = 1; i < count; ++i) moves[i-1] = moves[i];
                --count;
            }
            moves[count++] = move;
        }
    }
    for (unsigned i = count; i < BD_MOVE_SLOTS; ++i) moves[i] = BD_NO_MOVE;
    return (uint8_t)count;
}

unsigned bd_moves_at_level(uint16_t species, int level, uint16_t *moves, unsigned capacity) {
    if (!bd_species(species) || level < 1 || level > BD_LEVEL_CAP) return 0;
    unsigned count = 0;
    // LearnLevelMoves scans the entire list. Ralts and Banette have a
    // lower-level entry following a higher one in the original source.
    for (const uint16_t *p = learn_words + learn_start[species-1]; *p; ++p) {
        if (*p / LEARN_RADIX != level) continue;
        if (moves && count < capacity) moves[count] = *p % LEARN_RADIX;
        ++count;
    }
    return count;
}

uint8_t bd_learn_moves(uint16_t species, int level, uint16_t moves[4]) {
    unsigned n = bd_moves_at_level(species, level, moves, BD_MOVE_SLOTS);
    if (moves) for (unsigned i = n; i < BD_MOVE_SLOTS; ++i) moves[i] = BD_NO_MOVE;
    return (uint8_t)(n > BD_MOVE_SLOTS ? BD_MOVE_SLOTS : n);
}

uint16_t bd_tm_move(uint16_t item) {
    unsigned i = (unsigned)item - BD_FIRST_TMHM_ITEM;
    return i < BD_NUM_TMS+BD_NUM_HMS ? machines[i] : BD_NO_MOVE;
}

bool bd_hm_move(uint16_t move) {
    // home/hm_moves.asm lists the same nine moves as HM01..HM09.
    for (unsigned i = BD_NUM_TMS; i < BD_NUM_TMS+BD_NUM_HMS; ++i)
        if (machines[i] == move) return true;
    return false;
}

uint16_t bd_tutor_move(unsigned index) {
    static const uint16_t script[] = { BD_FLAMETHROWER, BD_THUNDERBOLT, BD_ICE_BEAM };
    if (index < COUNT(script)) return script[index];
    index -= COUNT(script);
    return index < BD_NUM_TUTORS ? machines[BD_NUM_TMS + BD_NUM_HMS + index] : BD_NO_MOVE;
}

uint16_t bd_level_entry(uint16_t species, unsigned index, unsigned *level) {
    if (level) *level = 0;
    if (!bd_species(species)) return BD_NO_MOVE;
    // Identical sets share offsets. The next species is not a boundary.
    const uint16_t *entry = learn_words + learn_start[species-1];
    while (index && *entry) { --index; ++entry; }
    uint16_t word = *entry;
    if (level) *level = word / LEARN_RADIX;
    return word % LEARN_RADIX;
}

bool bd_can_learn_tm(uint16_t species, uint16_t move) {
    if (!bd_species(species)) return false;
    for (unsigned i = 0; i < COUNT(machines); ++i)
        if (machines[i] == move) return (machine_bits[species-1][i/8] & (1u << (i%8))) != 0;
    return false;
}

const BdEvolution *bd_evolutions(uint16_t species, unsigned *count) {
    unsigned n = bd_species(species) ? evo_start[species] - evo_start[species-1] : 0;
    if (count) *count = n;
    return n ? evolutions + evo_start[species-1] : NULL;
}

bool bd_can_evolve(uint16_t species) {
    unsigned n;
    const BdEvolution *rules = bd_evolutions(species, &n);
    for (unsigned i = 0; i < n; ++i)
        if (rules[i].method != BD_EVOLVE_NEVER) return true;
    return false;
}

bool bd_eviolite(uint16_t species) {
    // engine/items/defensive_items.asm checks for any nonzero method.
    return bd_evolutions(species, NULL) != NULL;
}

uint8_t bd_evolution_moves(uint16_t species, uint16_t moves[4]) {
    unsigned n = 0;
    if (bd_species(species)) {
        const uint16_t *p = evo_moves + evo_moves_start[species-1];
        while (n < BD_MOVE_SLOTS && p[n]) {
            if (moves) moves[n] = p[n];
            ++n;
        }
    }
    if (moves) for (unsigned i = n; i < BD_MOVE_SLOTS; ++i) moves[i] = BD_NO_MOVE;
    return (uint8_t)n;
}

uint16_t bd_evolution_move(uint16_t species) {
    return bd_species(species) ? evo_moves[evo_moves_start[species-1]] : BD_NO_MOVE;
}

uint16_t bd_mega_item(uint16_t species) {
    if (species == BD_DRAGONITE_PARTNER) species = BD_DRAGONITE;
    for (unsigned i = 0; i < COUNT(mega_rules); ++i)
        if (mega_rules[i].species == species) return mega_rules[i].item;
    return BD_NO_ITEM;
}

uint16_t bd_mega(uint16_t species, uint16_t item) {
    // FindMegaEvolution maps this one partner explicitly. Other regional
    // forms must match the exact species and item in MegaEvolutionTable.
    if (species == BD_DRAGONITE_PARTNER) species = BD_DRAGONITE;
    for (unsigned i = 0; i < COUNT(mega_rules); ++i)
        if (mega_rules[i].species == species && mega_rules[i].item == item)
            return mega_rules[i].form;
    return BD_NO_SPECIES;
}

// Virtual tables do not consume a visit bit or a Fly destination.
enum {
    CAVE_FIRST=0x100, CAVE_COUNT=BD_CRUNCHYBLOCK-BD_GRASSY_BLOCK+1,
    DIVE_FIRST=CAVE_FIRST+2*CAVE_COUNT, DIVE_END=DIVE_FIRST+COUNT(dive_maps)
};
_Static_assert(CAVE_COUNT == 6 && COUNT(grass_periods) == AREAS+DIVE_END-CAVE_FIRST, "Encounter table order");
int bd_cave_table(uint16_t block) {
    if (block < BD_GRASSY_BLOCK || block > BD_CRUNCHYBLOCK) return ALTERING_CAVE;
    return CAVE_FIRST + block-BD_GRASSY_BLOCK;
}

int bd_pinkan_table(uint16_t block) {
    if (block < BD_GRASSY_BLOCK || block > BD_CRUNCHYBLOCK) return PINKAN;
    return CAVE_FIRST+CAVE_COUNT+block-BD_GRASSY_BLOCK;
}
int bd_dive_table(int area) {
    for (unsigned i=0;i<COUNT(dive_maps);i++)
        if (dive_maps[i]==area) return DIVE_FIRST+i;
    return -1;
}
int bd_reef_table(void) {return bd_dive_table(ROUTE55);}

static const WildPeriod *wild_period(int area, int period, bool water) {
    if (!water && area >= CAVE_FIRST && area < DIVE_END) area = AREAS+area-CAVE_FIRST;
    else if ((unsigned)area >= AREAS) return NULL;
    if (period == IW_EVE) period = IW_NITE; // GetTimeOfDayNotEve
    if (period != IW_MORN && period != IW_DAY && period != IW_NITE) return NULL;
    const WildPeriod *p = water ? &water_periods[area][period] : &grass_periods[area][period];
    return p->percent ? p : NULL;
}

unsigned bd_rate(int area, int period) {
    const WildPeriod *p = wild_period(area, period, false);
    return p ? p->percent : 0;
}

unsigned bd_water_rate(int area, int period) {
    const WildPeriod *p = wild_period(area, period, true);
    return p ? p->percent : 0;
}

const BdEncounter *bd_wild_slots(int area,int period,bool water,unsigned *count) {
    const WildPeriod *p=wild_period(area,period,water);
    unsigned n=water?COUNT(water_weights[0]):COUNT(grass_weights[0]);
    if(count)*count=p?n:0;
    return p?(water?water_slots:grass_slots)+p->group*n:NULL;
}

static bool eligible(const BdEncounter *slot, int type) {
    if (type < 0) return true;
    const BdSpecies *s = bd_species(slot->species);
    return s && (s->type[0] == type || s->type[1] == type);
}

unsigned bd_wild_weight(int area, int period, bool water, bool lure, int type) {
    const WildPeriod *p = wild_period(area, period, water);
    if (!p) return 0;
    if (type < 0) return 100;
    const uint8_t *weights = water ? water_weights[lure] : grass_weights[lure];
    unsigned n = water ? COUNT(water_weights[0]) : COUNT(grass_weights[0]);
    const BdEncounter *slots = (water ? water_slots : grass_slots) + p->group*n;
    unsigned total = 0;
    for (unsigned i = 0; i < n; ++i)
        if (weights[i] && eligible(slots + i, type)) total += weights[i];
    return total;
}

BdEncounter bd_wild_select(int area, int period, bool water, bool lure, int type, unsigned roll) {
    unsigned total = bd_wild_weight(area, period, water, lure, type);
    if (!total) return (BdEncounter){0};
    const WildPeriod *p = wild_period(area, period, water);
    const uint8_t *weights = water ? water_weights[lure] : grass_weights[lure];
    unsigned n = water ? COUNT(water_weights[0]) : COUNT(grass_weights[0]);
    const BdEncounter *slots = (water ? water_slots : grass_slots) + p->group*n;
    unsigned pick = roll % total;
    for (unsigned i = 0; i < n; ++i) {
        if (!weights[i] || !eligible(slots + i, type)) continue;
        if (pick < weights[i]) return slots[i];
        pick -= weights[i];
    }
    return (BdEncounter){0};
}

BdEncounter bd_wild_roll(int area, int period, bool water, bool lure, unsigned roll) {
    return bd_wild_select(area, period, water, lure, -1, roll);
}

BdEncounter bd_roll(int area, int period, unsigned roll) {
    return bd_wild_roll(area, period, false, false, roll);
}

BdEncounter bd_water_roll(int area, int period, unsigned roll) {
    return bd_wild_roll(area, period, true, false, roll);
}
