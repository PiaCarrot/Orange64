#pragma once
#include "pack.h"
#include "world.h"
#include "growth.h"

struct Adventure;
typedef enum {
    GROW_LOOK, GROW_CHANGE, GROW_RESULT, GROW_STOPPED, GROW_LEVEL,
    GROW_OFFER, GROW_FORGET, GROW_LEARNED, GROW_SKIP,
    GROW_HATCH, GROW_EMERGE, GROW_HATCHED, GROW_NAME, GROW_TYPING, GROW_BOXED,
    GROW_ENTRY
} GrowthScreen;

#define CHANGE_SECONDS 3.60f
#define HATCH_SECONDS 2.30f
enum { GROW_MAX_MOVES=64 };
typedef struct {
    GrowthContext context;
    float elapsed, yaw;
    uint16_t source, target;
    uint16_t moves[GROW_MAX_MOVES];
    uint8_t level[PARTY_CAPACITY], old_count;
    uint8_t restore_song;
    uint8_t slot, remaining, hatching, count, next, screen, back, choice;
    bool bag, victory, caught, boxed, evolved, new_form, imperial;
    char name[PARTY_NAME_SIZE];
} Progression;

uint8_t progression_cap(const struct Adventure *a);
void progression_prepare(struct Adventure *a);
void progression_after(struct Adventure *a,Game *g);
bool progression_item(struct Adventure *a,Game *g,uint16_t id);
void progression_eggs(struct Adventure *a,Game *g,uint8_t hatched);
void progression_update(struct Adventure *a,Game *g,Controls c,MenuInput k,float dt);
const PartyMon *progression_member(const struct Adventure *a);
