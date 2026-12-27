#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Original party_struct offsets (macros/ram.asm and wPartyMon1 in pokeiw.sym).
// Multi-byte counters are big-endian. The separate species/item/move indices
// are little-endian, matching Link_BuildIndexList. No C bit fields or packing.
enum {
    PM_SPECIES=0, PM_ITEM=1, PM_MOVES=2, PM_ID=6, PM_EXP=8, PM_EVS=11,
    PM_IVS=17, PM_PERSONALITY=21, PM_FORM=22, PM_PP=23, PM_HAPPINESS=27,
    PM_POKERUS=28, PM_CAUGHT_BALL=29, PM_CAUGHT_LEVEL=30, PM_LOCATION=31,
    PM_LEVEL=32, PM_STATUS=33, PM_UNUSED=34, PM_HP=35, PM_MAX_HP=37,
    PM_ATK=39, PM_DEF=41, PM_SPE=43, PM_SPA=45, PM_SPD=47,
    PARTY_MON_SIZE=49, PARTY_NAME_SIZE=11, PARTY_CAPACITY=6,
    PARTY_MON_INDICES=12, PARTY_INDEX_SIZE=72, PARTY_DATA_SIZE=434,
    PARTY_SHINY=0x80, PARTY_FEMALE=0x80, PARTY_EGG=0x40, PARTY_PINK=0x20,
    PARTY_FORM_MASK=31, PARTY_EGG_ID=0xfd
};
typedef struct PartyMon {
    uint8_t bytes[PARTY_MON_SIZE];
    uint8_t ot[PARTY_NAME_SIZE], nickname[PARTY_NAME_SIZE];
    uint8_t index[PARTY_MON_INDICES];
} PartyMon;

static inline bool party_is_egg(const PartyMon *m) {
    return m && (m->bytes[PM_FORM]&PARTY_EGG);
}

typedef struct Party {
    uint8_t count, species[PARTY_CAPACITY+1];
    PartyMon slot[PARTY_CAPACITY];
} Party;

struct BattleMon;
void party_init(Party *party);
int party_count(const Party *party);
PartyMon *party_at(Party *party,int index);
const PartyMon *party_peek(const Party *party,int index);
bool party_add(Party *party,const PartyMon *mon);
bool party_swap(Party *party,int a,int b);
uint16_t party_move_id(const PartyMon *mon,int slot);
bool party_swap_moves(PartyMon *mon,int a,int b);
const char *party_nature_name(unsigned nature);
bool party_generate(PartyMon *mon,uint16_t species,uint8_t level,uint32_t seed);
void party_read(const PartyMon *src,struct BattleMon *out);
void party_write(PartyMon *dst,const struct BattleMon *in);
void party_heal(Party *party);
int party_boosted_pp(int base,int boosts);
int party_pp_max(const PartyMon *mon,int slot);
void party_reconcile(Party *party);
// Read-only projection of the original caught data. An unset Ball has
// no icon in the memo, even when the battle animation uses a default.
typedef struct {
    char name[PARTY_NAME_SIZE];
    uint16_t trainer,ball;
    uint8_t location,level;
    bool hatched,gender_known,female;
} PartyOrigin;
PartyOrigin party_origin(const PartyMon *mon);
void party_owner(PartyMon *mon,const char *name,uint16_t id,bool female,int period,uint8_t location);
void party_set_nickname(PartyMon *mon,const char *name);
void party_name(const PartyMon *mon,char out[PARTY_NAME_SIZE]);
uint16_t party_species(const PartyMon *mon);
// Full Ball item index from caught data. Missing or invalid codes resolve
// to the ordinary Poké Ball, as in LoadTradeBallPalette.
uint16_t party_ball(const PartyMon *mon);
bool party_shiny(const PartyMon *mon);
uint16_t party_item(const PartyMon *mon);
void party_set_item(PartyMon *mon,uint16_t item);

// Raw wPokemonData through wPartyMonNicknamesEnd, plus the separate
// stable index data. No link framing, save checksums, or serial I/O.
bool party_import(Party *party,const uint8_t *data,size_t len,const uint8_t *indices,size_t size);
bool party_export(const Party *party,uint8_t *data,size_t len,uint8_t *indices,size_t size);
