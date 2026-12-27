#pragma once
#include "story.h"
#include "practice.h"
#include "care.h"
#include "mart.h"
#include "trials.h"
#include "islands.h"
#include "records.h"
#include "start_menu.h"
#include "progression.h"
#include "rewards.h"
#include "north_story.h"
#include "yambera.h"
#include "key_views.h"
#include "boutique.h"

typedef enum {
    PLAY_FIELD, PLAY_BATTLE, PLAY_TITLE, PLAY_CLOCK,
    PLAY_LECTURE, PLAY_FLYOVER, PLAY_ROOM, PLAY_TOUR, PLAY_PRACTICE,
    PLAY_RECORDS, PLAY_GROWTH, PLAY_YAMBERA, PLAY_BOUTIQUE
} PlayMode;
typedef struct Adventure {
    PlayMode mode;
    Story story;
    Party party;
    Bag bag;
    Pack pack;
    StartMenu menu;
    Mart mart;
    Trials trials;
    MenuRepeat input;
    Duel duel;
    Practice practice;
    uint32_t seed, played;
    float play_fraction;
    uint16_t trainer,starter;
    char name[8];
    bool female,quick,mom,cross,dex,mission,prima;
    int doll;
    float steps,seconds,transition;
    float zoom_hold,zoom_cooldown;
    bool scatter;
    const char *notice;
    FieldDex book;
    Boxes boxes;
    Rewards rewards;
    CareState care;
    Progression growth;
    Records records;
    bool exp_share, partner_event, crystal_event;
    bool ancient_event;
    uint8_t lure, repel, chain, last_day;
    int last_area;
    uint16_t unclaimed[PARTY_CAPACITY*2];
    uint8_t unclaimed_count;
    float poison;
    uint8_t ambush;
    float ambush_time;
    char report[84];
    bool outdoors;
    uint8_t island_gifts;
    uint16_t challenger;
    Islands islands;
    NorthStory north;
    MillsweetPond pond;
    PartyMon hooked;
    Yambera yambera;
    KeyViews views;
    Wardrobe wardrobe;
    Boutique boutique;
} Adventure;

// Curio Shop object number. The bed uses a background event (9).
static inline bool curio_purchased(const Adventure *a,int item) {
    return item>=2 && item<=9 && (a->islands.curio&(1u<<item))!=0;
}

void adventure_init(Adventure *a,Game *g,uint32_t seed);
void adventure_free(Adventure *a);
void adventure_days(Adventure *a,Game *g,unsigned days);
void adventure_quick(Adventure *a,Game *g);
void adventure_test_hms(Bag *bag);
void adventure_update(Adventure *a,Game *g,Controls c,float dt);
uint16_t summary_cry(const Pack *p);
void summary_controls(Pack *p,Game *g,Controls c,MenuInput *input,float dt);
bool adventure_wild(Adventure *a,Game *g);
bool adventure_ambush(Adventure *a,Game *g,unsigned kind,unsigned bit);
bool adventure_crystal(Adventure *a,Game *g);
bool adventure_ancient(Adventure *a,Game *g);
void crystal_return(Adventure *a,Game *g);
bool adventure_rock(Adventure *a,Game *g,bool tree);
int adventure_gift(Adventure *a,const Game *g,uint16_t id);
int adventure_named_gift(Adventure *a,const Game *g,uint16_t id,const char *nickname);
bool adventure_partner(Adventure *a,const Game *g,uint16_t id);
void adventure_remember(Adventure *a,uint16_t id);
