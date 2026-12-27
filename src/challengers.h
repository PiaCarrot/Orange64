#pragma once
#include "encounter.h"
#include "islands.h"
#include "rewards.h"
#include "world.h"

struct Adventure;
// IDs 1..36 use wins and 37..68 use wins_east. Append new map groups
// after Danny's five Gym trainers and increase CH_EXTRA_ORDINARY.
// Scripted encounters follow the active roster and use separate flags.
enum {
    CH_NONE=0, CH_OLD_ORDINARY=36, CH_EAST_ORDINARY=32,
    CH_LEGACY_ORDINARY=CH_OLD_ORDINARY+CH_EAST_ORDINARY,
    CH_EXTRA_CAPACITY=8*sizeof(((Islands *)0)->wins_extra),
    CH_ORDINARY_CAPACITY=CH_LEGACY_ORDINARY+CH_EXTRA_CAPACITY,
    CH_EXTRA_ORDINARY=0,
    CH_ORDINARY=CH_LEGACY_ORDINARY+CH_EXTRA_ORDINARY,
    CH_GRUNT, CH_TRACEY, CH_CROSS, CH_CISSY, CH_BROCK, CH_PRIMA,
    CH_FUKUHARA_TRACEY, CH_NAVEL_CROSS, CH_DANNY
};
_Static_assert(CH_ORDINARY<=CH_ORDINARY_CAPACITY,"Expand trainer storage before adding more groups");

// Raw save slots, independent of the active roster. Only call these with
// ordinary trainer slots. A battle code may denote a scripted encounter.
static inline bool challenger_extra_won(const Islands *islands,unsigned slot) {
    unsigned bit=slot-(CH_LEGACY_ORDINARY+1u);
    return islands && bit<CH_EXTRA_CAPACITY && (islands->wins_extra[bit/8]&(1u<<(bit%8)));
}
static inline bool challenger_extra_mark(Islands *islands,unsigned slot) {
    unsigned bit=slot-(CH_LEGACY_ORDINARY+1u);
    if(!islands || bit>=CH_EXTRA_CAPACITY)return false;
    islands->wins_extra[bit/8]|=1u<<(bit%8);
    return true;
}
uint16_t challenger_id(int area,int object);
const EncounterTrainer *challenger_row(unsigned code); // ordinary trainers only
int challenger_area(unsigned code);  // Mikan uses a room ID, Navel Gym uses its field ID.
int challenger_object(unsigned code); // one-based map object, zero if invalid
int challenger_facing(unsigned code,float seconds); // 0 down, 1 up, 2 left, 3 right
bool challenger_visible(unsigned code,int period,bool female);
bool challenger_defeated(const Islands *islands,unsigned code);
bool challenger_can_lose(unsigned code);
uint16_t challenger_sight(int area,int x,int y,int period,bool female,float seconds,const Islands *islands);
// Outdoor sight originates at the actual rendered actor. Use the same
// lane and facing at every stick deflection, including running.
uint16_t challenger_watching(const Game *g,bool female,const Islands *islands);

// Ordinary and scripted parties use the permanent player party and Bag.
// Begin records the active challenger. Finish consumes that code once.
// The caller handles dialogue, healing, evolution, rooms, warps and flags.
bool challenger_begin(struct Adventure *a,Game *g,unsigned code);
RewardPayout challenger_finish(struct Adventure *a,Game *g,unsigned code,uint64_t *wins,unsigned badges);
