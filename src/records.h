#pragma once
#include "boxes.h"
#include "pack.h"
#include "world.h"
#include "encounter.h"

struct Adventure;

// Cartridge flags describe individual sightings. The family masks and
// totals are derived by dex_see, including when loading an older save.
enum { DEX_BYTES=(BD_NUM_POKEMON+8)/8, DEX_FAMILY_BYTES=(BD_FORM_POKEMON+7)/8 };
typedef struct {
    uint8_t seen[DEX_BYTES], owned[DEX_BYTES];
    uint8_t family_seen[DEX_FAMILY_BYTES], family_owned[DEX_FAMILY_BYTES];
    uint16_t seen_count, caught_count; // listed families, including bonus entries
    uint16_t dex_seen, dex_caught;     // the 400 numbered families only
    uint16_t registered_count;
    uint16_t numbered_seen, capture_count; // exact GBC flags for entries 1 through 400
} FieldDex;

enum { RECORD_HOME, RECORD_DEX, RECORD_BOX, RECORD_ITEMS, RECORD_MONEY,
       RECORD_TRAINING, RECORD_CHALLENGE, RECORD_GEAR, RECORD_JUMP };
// Rows 0-4 retain the original order. The last two unlock independently.
enum { RECORD_ROWS=7 };
int records_tabs(const struct Adventure *a,uint8_t tabs[RECORD_ROWS]);
enum { GEAR_IDLE, GEAR_RING, GEAR_TALK, GEAR_OFFLINE, GEAR_CLOCK };
enum { GEAR_MOM, GEAR_IVY, GEAR_AGENT, GEAR_YELLOW, GEAR_FAITH, GEAR_COUNT };
enum { GEAR_TEXT=112 };
const char *gear_name(int contact);
bool gear_contact(const struct Adventure *a,int contact);
bool gear_message(const struct Adventure *a,char text[GEAR_TEXT]);
enum { RECORD_DROPDOWN, RECORD_CARRY, RECORD_AMOUNT, RECORD_CONFIRM, RECORD_REPLACE, RECORD_HELD_ITEM,
       RECORD_TOSS, RECORD_READ, RECORD_ASK_OAK, RECORD_RATING };
enum { TRAIN_HOME, TRAIN_REMIND, TRAIN_TUTOR, TRAIN_DELETE, TRAIN_CAP, TRAIN_APPLIANCE };
enum { TRAIN_MAX=32, TRAIN_ROWS=8 };
// A temporary menu, never part of a save record. IDs are always 16-bit.
typedef struct {
    uint16_t id[TRAIN_MAX];
    int count;
} TrainingList;
TrainingList training_options(const struct Adventure *a);

// A search indexes exact sightings, including independently seen regional
// forms. These rows and habitat results only live while the PC is open.
enum { DEX_GROUP_ALL, DEX_GROUP_NUMBERED, DEX_GROUP_BLACK, DEX_GROUP_WHITE,
       DEX_GROUP_BASE, DEX_GROUP_FORMS, DEX_GROUP_MEGA, DEX_GROUPS };
typedef struct { unsigned seen, caught, total; } DexCount;
DexCount dex_counts(const FieldDex *d,unsigned group);
const char *dex_rating(unsigned caught);
enum { DEX_COLLECTION, DEX_STATUS, DEX_TYPE_A, DEX_TYPE_B, DEX_ORDER,
       DEX_GO, DEX_JUMP };
enum { DEX_LIST, DEX_QUERY, DEX_AREA };
enum { DEX_SEARCH_TYPES=19, DEX_TIMES=5 };
typedef struct {
    uint8_t group,status,type[2],abc;
} DexQuery;
typedef struct {
    DexQuery active, draft;
    uint8_t panel, cursor, time, places, top;
    bool filtered, jump, imperial;
    int16_t last_row, last_first;
    uint16_t count, matches;
    uint16_t result[BD_NUM_POKEMON];
    EncounterHabitat habitat[AREAS];
} DexBrowse;

enum { PC_GRID, PC_SETTINGS, PC_NAME, PC_THEME, PC_JUMP, PC_SUMMARY, PC_ITEM, PC_IVY, PC_FAREWELL };
enum { BOX_RENAME, BOX_PALETTE, BOX_SELECT, BOX_IVY, BOX_DONE, BOX_OPTIONS };
typedef struct {
    Pack viewer;
    union { Party preview; IvyOffer ivy; };
    char name[BOX_NAME_SIZE];
    uint8_t panel,choice,cursor;
} PcBrowse;

typedef struct {
    int16_t row, first, selection, source;
    uint32_t number;
    uint8_t screen, action, section, menu, from, pocket;
    bool team, from_team, alternate, all, direct;
    uint8_t back, area, dex_form;
    float yaw;
    // Mutually exclusive screens use the same transient workspace.
    union { DexBrowse dex; PcBrowse pc; DexCount rating; uint16_t storage_item; };
} Records;

void dex_see(FieldDex *dex,uint16_t species,bool owned);
// The Pokédex shows family totals. GBC script checks count regional
// forms separately and resolve battle-only forms to their parent.
bool dex_known(const FieldDex *dex,uint16_t species,bool owned);
bool dex_registered(const FieldDex *dex,uint16_t species,bool owned);
unsigned dex_registered_count(const FieldDex *dex);
unsigned dex_capture_count(const FieldDex *dex);
bool dex_needs_exact(const FieldDex *dex);
uint16_t records_species(const struct Adventure *a,int row);
int records_count(const struct Adventure *a);
unsigned records_type(unsigned slot);
bool records_mega(const FieldDex *d);
int records_forms(const FieldDex *d,uint16_t id);
void records_open(struct Adventure *a,Game *g);
void records_direct(struct Adventure *a,Game *g,int screen);
void records_update(struct Adventure *a,Game *g,Controls c,MenuInput key,float dt);
const char *records_tab(int section);
const char *records_option(int row);
