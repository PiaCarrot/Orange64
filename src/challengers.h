#pragma once
#include "encounter.h"
#include "rewards.h"
#include "world.h"

struct Adventure;
// IDs 1..25 map to bits 0..24 of Islands.wins. The scripted encounters
// use independent story flags, never extra bits in the ordinary win mask.
enum {
    CH_NONE=0, CH_ORDINARY=25,
    CH_GRUNT, CH_TRACEY, CH_CROSS, CH_CISSY
};
uint8_t challenger_id(int area,int object);
const EncounterTrainer *challenger_row(unsigned code); // ordinary trainers only
int challenger_area(unsigned code);  // ENCOUNTER_MIKAN_GYM for all indoor challenges
int challenger_object(unsigned code); // one-based map object, zero if invalid
int challenger_facing(unsigned code,float seconds); // 0 down, 1 up, 2 left, 3 right
bool challenger_visible(unsigned code,int period,bool female);
bool challenger_defeated(uint32_t wins,unsigned code);
bool challenger_can_lose(unsigned code);
uint8_t challenger_sight(int area,int x,int y,int period,bool female,float seconds,uint32_t wins);
// Outdoor sight originates at the actual rendered actor. Use the same
// lane and facing at every stick deflection, including running.
uint8_t challenger_watching(const Game *g,bool female,uint32_t wins);

// Ordinary and scripted parties use the permanent player party and Bag.
// Begin records the active challenger. Finish consumes that code once.
// The caller handles dialogue, healing, evolution, rooms, warps and flags.
bool challenger_begin(struct Adventure *a,Game *g,unsigned code);
RewardPayout challenger_finish(struct Adventure *a,Game *g,unsigned code,uint32_t *wins,unsigned badges);
