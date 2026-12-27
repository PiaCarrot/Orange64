#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bag.h"
#include "party.h"
#include "battle_data.h"
#include "visits.h"

enum { ENCOUNTER_NORMAL, ENCOUNTER_MARCH, ENCOUNTER_LULLABY };

// Story battles resolve through the same immutable roster as Battle Practice.
enum {
    ENCOUNTER_GRUNT, ENCOUNTER_TRACEY, ENCOUNTER_CROSS, ENCOUNTER_CISSY,
    ENCOUNTER_BROCK, ENCOUNTER_PRIMA, ENCOUNTER_FUKUHARA_TRACEY,
    ENCOUNTER_NAVEL_CROSS, ENCOUNTER_DANNY, ENCOUNTER_STORIES
};
enum { ENCOUNTER_MIKAN_GYM=0xff }; // indoor trainer lookup only
typedef struct {
    uint8_t x,y,sight; // map-local tiles, sight 0 means talk only
    uint8_t facing:4; // 0 down, 1 up, 2 left, 3 right
    uint8_t spin:4; // 0 fixed, 1 slow, 2 fast, 3 clockwise, 4 square, 5 patrol, 6 counterclockwise
    uint16_t index; // zero-based trainer_at row
    uint8_t object; // one-based map object
    uint8_t periods; // test with 1u << island_period()
} EncounterTrainer;
_Static_assert(sizeof(EncounterTrainer)==8,"Keep field trainer rows compact");

// Cissy is scripted. Gym objects 5-7 are on the female route, 8-10 male.
const EncounterTrainer *encounter_trainers(int area,unsigned *count);
unsigned encounter_story(int story,bool challenge); // UINT16_MAX for an unknown story
uint8_t encounter_landmark(int area); // source caught-location ID, 0 for unknown
uint8_t encounter_dive_landmark(void);
const char *encounter_met_name(unsigned location); // LANDMARK_UNDERWATER

typedef struct {
    const Party *party;
    const Bag *bag;
    int area,period; // field area and island_period()
    bool water,lure,repel,forced;
    uint8_t shadow; // SHADOW_SKY or SHADOW_DEPTHS on maps with a corresponding group
    uint16_t rod; // 0 for steps or BAG_BAMBOO_ROD / BAG_GOOD_ROD / BAG_SUPER_ROD
    bool sandstorm,thunderstorm,shooting_stars;
    bool swarm_bonus; // active swarm shiny odds, independent of table
    uint8_t fishing_chain; // consecutive bites before this cast, reset on shiny or map change
    uint8_t music; // optional march (includes the Ruins signal) or lullaby
    bool *starfall; // optional output flag for maintaining the field music
    PartyMon *partner; // optional second wild mon, only for ordinary field steps
    uint16_t swarm_block; // Block at the local feeder, 0 for ordinary encounters
    bool submerged; // area identifies the surface map. Kelp and rocks have separate groups.
    bool tree,rock; // Headbutt or Rock Smash, mutually exclusive with shadows and rods
    bool sweet_scent; // choose directly from the encounter table without a step roll
} EncounterContext;

// Original SelectShadowMon thresholds. A Lure restricts the roll to 80..99.
BdEncounter encounter_shadow(unsigned kind,unsigned roll);
BdEncounter encounter_shadow_at(int area,unsigned kind,unsigned roll);

// Roll a single step or cast. Forced requests skip only the encounter
// chance. On failure out remains unchanged. The field supplies location,
// OT and met time via party_owner after a successful roll. With a partner,
// check party_species(ctx->partner) before starting a doubles encounter.
bool encounter_generate(PartyMon *out,const EncounterContext *ctx,uint32_t *seed);

// A landed fish has a known species, level, pattern and shininess.
// Apply ordinary lead traits without re-rolling its pond appearance.
bool encounter_pond(PartyMon *out,const Party *party,BdEncounter fish,uint8_t form,bool shiny,uint32_t *seed);

// PokeScan_BuildList order. Species are unique, in first-slot order.
enum { POKESCAN_GRASS, POKESCAN_SURF, POKESCAN_BAMBOO, POKESCAN_GOOD,
       POKESCAN_SUPER, POKESCAN_TREES, POKESCAN_ROCKS, POKESCAN_STARS,
       POKESCAN_ELECTRIC, POKESCAN_SKY, POKESCAN_DEPTHS, POKESCAN_METHODS,
       POKESCAN_MAX_MONS=32 };
unsigned encounter_scan(const EncounterContext *c,unsigned method,bool blocked,bool pond,
                        uint16_t out[POKESCAN_MAX_MONS]);

// Area view for an exact, already seen species. HABITAT_GRASS includes cave
// floors. A dive site belongs to its surface map, never a synthetic table ID.
enum {
    HABITAT_GRASS=1u<<0, HABITAT_SURF=1u<<1, HABITAT_FISH=1u<<2,
    HABITAT_TREE=1u<<3, HABITAT_ROCK=1u<<4, HABITAT_SKY=1u<<5,
    HABITAT_DEPTHS=1u<<6, HABITAT_DIVE=1u<<7, HABITAT_DIVE_ROCK=1u<<8,
    HABITAT_POND=1u<<9
};
typedef struct {
    uint8_t area;
    uint16_t methods;
} EncounterHabitat;
// Pass island_period() or -1 for all times. Returns the number written in
// field area order, at most one row for each bit in visited. The caller can
// remove locked areas from visited before requesting the list.
unsigned encounter_habitats(uint16_t species,int period,const FieldVisits *visited,
                            EncounterHabitat *out,unsigned capacity);
