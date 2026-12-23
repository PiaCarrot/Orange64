#pragma once
#include "story.h"
#include "practice.h"
#include "care.h"
#include "mart.h"
#include "trials.h"
#include "islands.h"
#include "records.h"
#include "progression.h"
#include "rewards.h"

typedef enum {
    PLAY_FIELD, PLAY_BATTLE, PLAY_TITLE, PLAY_TIMELINE, PLAY_CLOCK,
    PLAY_LECTURE, PLAY_FLYOVER, PLAY_ROOM, PLAY_TOUR, PLAY_PRACTICE,
    PLAY_RECORDS, PLAY_GROWTH
} PlayMode;
typedef struct Adventure {
    PlayMode mode;
    Story story;
    Party party;
    Bag bag;
    Pack pack;
    Mart mart;
    Trials trials;
    MenuRepeat input;
    Duel duel;
    Practice practice;
    uint32_t seed, played;
    float play_fraction;
    uint16_t trainer,starter;
    char name[8];
    bool female,quick,mega,mom,cross,dex,mission,prima;
    int doll;
    float steps,seconds,transition;
    bool scatter;
    const char *notice;
    FieldDex book;
    Boxes boxes;
    Rewards rewards;
    CareState care;
    Progression growth;
    Records records;
    bool exp_share, partner_event;
    uint8_t lure, repel, chain, last_day;
    int last_area;
    uint16_t unclaimed[PARTY_CAPACITY*2];
    uint8_t unclaimed_count;
    float poison;
    uint8_t ambush;
    float ambush_time;
    char report[84];
    bool outdoors;
    uint8_t island_gifts,challenger;
    Islands islands;
} Adventure;
void adventure_init(Adventure *a,Game *g,uint32_t seed);
void adventure_free(Adventure *a);
void adventure_days(Adventure *a,Game *g,unsigned days);
void adventure_quick(Adventure *a,Game *g);
void adventure_update(Adventure *a,Game *g,Controls c,float dt);
bool adventure_wild(Adventure *a,Game *g);
bool adventure_rock(Adventure *a,Game *g,bool tree);
int adventure_gift(Adventure *a,const Game *g,uint16_t id);
bool adventure_partner(Adventure *a,const Game *g,uint16_t id);
void adventure_remember(Adventure *a,uint16_t id);
