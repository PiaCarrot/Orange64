#pragma once
#include "boxes.h"
#include "challengers.h"
#include "rewards.h"
#include "world.h"

struct Adventure;

uint16_t radio_item(unsigned k);

// Stored directly in the save extension. The two little bitmaps use the
// 32 zero-based Magikarp forms. The tank uses the PC's checked savemon
// format, with the accumulated experience outside the immutable record.
typedef struct {
    uint8_t events,jobs,gear,awards,items,wins[2];
    uint8_t seen[4],caught[4];
    uint8_t best,ot[7];
    char rival[8];
    uint8_t growth[3],tank[BOX_RECORD_SIZE];
} NorthStory;
_Static_assert(sizeof(NorthStory)==86,"NorthStory save layout");

enum {
    // Keep current battle codes until new trainers fill the gap. The
    // saved NorthStory bits are always relative to NORTH_AGENT.
    NORTH_AGENT=CH_DANNY<192?192:CH_DANNY+1,
    NORTH_LOOKER,NORTH_GRUNT,NORTH_NAMBA=NORTH_GRUNT+8,
    NORTH_BUTCH,NORTH_CASSIDY,NORTH_PAIR,NORTH_ZORUA
};
static inline bool north_challenger(unsigned code) {
    return code>=NORTH_AGENT && code<=NORTH_ZORUA;
}

enum { NORTH_JUMP_DEX=2,NORTH_PHONE=3,NORTH_FAITH=64 };
int north_patterns(const uint8_t map[4]);
const char *jump_name(unsigned form);
bool north_hidden(const struct Adventure *a,int area,int room,int object);
bool north_granny_helped(const struct Adventure *a);
enum { NORTH_CODE_PROMPT=698,NORTH_NICKNAME=699 };
const char *north_code(const struct Adventure *a);
unsigned radio_layout(const struct Adventure *a);
void north_step(struct Adventure *a);
void north_record(struct Adventure *a);
void north_observe(struct Adventure *a,const PartyMon *mon,bool caught);
RewardPayout north_finish(struct Adventure *a,Game *g,unsigned code,unsigned badges);
bool north_valid(const NorthStory *n);

// Nonsaved rod state. Coordinates use the source pond's logical 160x144
// grid, waterline y=36, angler on the right bank at x=136. A hooked
// fish pulls against the player while (fight & 127) < POND_STRUGGLE.
enum {
    POND_OFF,POND_AIM,POND_CAST,POND_SINK,POND_HOOK,POND_LAND,
    POND_COUNT=4,POND_TENSION=96,POND_STRUGGLE=64
};
typedef struct {
    uint8_t x,y,right,form,shiny,feebas,speed,cooldown;
} PondFish;
typedef struct {
    PondFish fish[POND_COUNT];
    uint8_t phase,frame,aim,x,y,hook,tension,slack,fight,landing;
    uint8_t quarter,alcove,delay;
    int8_t velocity;
    uint16_t rod,rest;
    float clock,steer;
} MillsweetPond;

bool millsweet_enabled(const struct Adventure *a,const Game *g);
bool millsweet_begin(struct Adventure *a,Game *g,uint16_t rod);
bool millsweet_step(struct Adventure *a,Game *g,Controls c,float dt,PartyMon *landed);
void millsweet_shiny_reward(struct Adventure *a);
