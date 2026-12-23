#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "bag.h"
#include "party.h"
#include "battle_data.h"

enum { ENCOUNTER_NORMAL, ENCOUNTER_MARCH, ENCOUNTER_LULLABY };

// The six scripted parties resolve through the same immutable roster as
// Battle Practice. Grunt and Tracey have no separate Challenge Mode team.
enum { ENCOUNTER_GRUNT, ENCOUNTER_TRACEY, ENCOUNTER_CROSS, ENCOUNTER_CISSY, ENCOUNTER_STORIES };
enum { ENCOUNTER_MIKAN_GYM=0xff }; // indoor trainer lookup only
typedef struct {
    uint8_t x,y,sight; // map-local tiles, sight 0 means talk only
    uint8_t facing; // 0 down, 1 up, 2 left, 3 right
    uint8_t spin; // 0 fixed, 1 slow, 2 fast, 3 clockwise
    uint8_t index,object; // zero-based trainer_at row, one-based map object
    uint8_t periods; // test with 1u << island_period()
} EncounterTrainer;

// Cissy is scripted. Gym objects 5-7 are on the female route, 8-10 male.
const EncounterTrainer *encounter_trainers(int area,unsigned *count);
unsigned encounter_story(int story,bool challenge); // UINT8_MAX for an unknown story
uint8_t encounter_landmark(int area); // source caught-location ID, 0 for unknown

typedef struct {
    const Party *party;
    const Bag *bag;
    int area,period; // field area and island_period()
    bool water,lure,repel,forced;
    uint8_t shadow; // SHADOW_SKY (Route 49) or SHADOW_DEPTHS (Route 49, Jungle)
    uint16_t rod; // 0 for steps or BAG_BAMBOO_ROD / BAG_GOOD_ROD / BAG_SUPER_ROD
    bool sandstorm,thunderstorm,shooting_stars;
    bool swarm_bonus; // active swarm shiny odds, independent of table
    uint8_t fishing_chain; // consecutive bites before this cast, reset on shiny or map change
    uint8_t music; // optional march (includes the Ruins signal) or lullaby
    bool *starfall; // optional output flag for maintaining the field music
    PartyMon *partner; // optional second wild mon, only for ordinary field steps
    uint16_t swarm_block; // active Altering Cave Block item, 0 for ordinary encounters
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
