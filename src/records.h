#pragma once
#include "boxes.h"
#include "pack.h"
#include "world.h"

struct Adventure;

// Keep sightings per form, counting each base species only once for the
// regional totals and the critical-capture calculation.
enum { DEX_BYTES=(BD_NUM_POKEMON+8)/8 };
typedef struct {
    uint8_t seen[DEX_BYTES], owned[DEX_BYTES];
    uint16_t seen_count, caught_count;
} FieldDex;

enum { RECORD_HOME, RECORD_DEX, RECORD_BOX, RECORD_ITEMS, RECORD_MONEY,
       RECORD_TRAINING, RECORD_CHALLENGE };
// The final row is Training during a temporary field trial. The campaign
// option is only available on a regular PC.
enum { RECORD_ROWS=RECORD_MONEY+1 };
static inline int records_entry(int row,bool trial) {
    return row<RECORD_ROWS?row:trial?RECORD_TRAINING:RECORD_CHALLENGE;
}
enum { RECORD_DROPDOWN, RECORD_CARRY, RECORD_AMOUNT, RECORD_CONFIRM, RECORD_REPLACE };
enum { TRAIN_HOME, TRAIN_REMIND, TRAIN_TUTOR, TRAIN_DELETE, TRAIN_CAP, TRAIN_APPLIANCE };
enum { TRAIN_MAX=32, TRAIN_ROWS=8 };
// A temporary menu, never part of a save record. IDs are always 16-bit.
typedef struct {
    uint16_t id[TRAIN_MAX];
    int count;
} TrainingList;
TrainingList training_options(const struct Adventure *a);

typedef struct {
    int16_t row, first, selection, source;
    uint32_t number;
    uint8_t screen, action, section, menu, from, pocket;
    bool team, from_team, alternate, all;
    uint8_t back, area;
    float yaw;
} Records;

void dex_see(FieldDex *dex,uint16_t species,bool owned);
bool dex_known(const FieldDex *dex,uint16_t species,bool owned);
unsigned dex_capture_count(const FieldDex *dex);
uint16_t records_species(const struct Adventure *a,int row);
int records_count(const struct Adventure *a);
void records_open(struct Adventure *a,Game *g);
void records_update(struct Adventure *a,Game *g,Controls c,MenuInput key,float dt);
const char *records_tab(int section);
const char *records_option(int row);
