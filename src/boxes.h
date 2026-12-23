#pragma once
#include "party.h"

enum {
    BOX_COUNT = 30, BOX_CAPACITY = 20, BOX_ANY = 255,
    BOX_NAME_SIZE = 10, BOX_THEME_COUNT = 29,
    BOX_RECORD_SIZE = 52, BOX_BANK_COUNT = 4, BOX_BANK_ENTRIES = 157,
    BOX_METADATA_SIZE = BOX_COUNT * (BOX_CAPACITY*2 + BOX_NAME_SIZE),
    BOX_DATABASE_SIZE = BOX_BANK_COUNT * BOX_BANK_ENTRIES * BOX_RECORD_SIZE
};

// Numeric codes 0..5 follow SwapStorageBoxSlots. Allocation failures
// must be distinguishable from corrupt data when loading FlashRAM.
typedef enum {
    BOX_OK, BOX_NO_MEMORY, BOX_PARTY_FULL, BOX_FULL, BOX_LAST_HEALTHY,
    BOX_MAIL, BOX_INVALID, BOX_EMPTY, BOX_CORRUPT
} BoxResult;

typedef struct Boxes {
    struct BoxPage *page[BOX_COUNT], *reserve;
    uint8_t names[BOX_COUNT][BOX_NAME_SIZE-1]; // source charmap, no extra terminator
    uint8_t theme[BOX_COUNT];
    uint8_t active; // all public slots and box numbers are zero based
} Boxes;

// Owns its storage. Initialize once, never clone by assignment, free before
// reinitializing. There is no allocation until the first deposit or reserve.
void boxes_init(Boxes *pc);
void boxes_free(Boxes *pc);
unsigned boxes_count(const Boxes *pc, unsigned box);
uint16_t boxes_species(const Boxes *pc, unsigned box, unsigned slot);
bool boxes_get(const Boxes *pc, unsigned box, unsigned slot, PartyMon *out);
void boxes_name(const Boxes *pc, unsigned box, char out[BOX_NAME_SIZE]);
bool boxes_set_name(Boxes *pc, unsigned box, const char *name);

// A successful prepare guarantees space for one catch until the next PC
// mutation. Unused reservation space is shared by subsequent operations.
bool boxes_can_store(const Boxes *pc);
bool boxes_prepare(Boxes *pc);
bool boxes_store(Boxes *pc, const PartyMon *mon);

// BOX_ANY chooses the first empty destination slot for deposit and move.
// Withdraw appends to the party. Swaps with an empty slot are deposits.
BoxResult boxes_deposit(Boxes *pc, Party *p, unsigned party_slot, unsigned box, unsigned slot);
BoxResult boxes_withdraw(Boxes *pc, Party *p, unsigned box, unsigned slot);
BoxResult boxes_swap(Boxes *pc, Party *p, unsigned party_slot, unsigned box, unsigned slot);
BoxResult boxes_move(Boxes *pc, unsigned from_box, unsigned from_slot, unsigned to_box, unsigned to_slot);

// IslandWalker savemon_struct, newbox and pokedb. The database buffer
// concatenates the four logical banks, each with 157 consecutive records.
// The current box and backup metadata live elsewhere in the source save.
// No save-file headers, bank padding or backup/orphan records are exported.
bool boxes_encode(uint8_t record[BOX_RECORD_SIZE], const PartyMon *mon);
bool boxes_decode(PartyMon *out, const uint8_t record[BOX_RECORD_SIZE]);
// Validate all record indices, metadata and payloads without allocating pages.
bool boxes_validate(const uint8_t *metadata, size_t meta_size, const uint8_t *database, size_t db_size);
bool boxes_export(const Boxes *pc, uint8_t *metadata, size_t meta_size,
                  uint8_t *database, size_t db_size);
BoxResult boxes_import_result(Boxes *pc, const uint8_t *metadata, size_t meta_size,
                              const uint8_t *database, size_t db_size);
bool boxes_import(Boxes *pc, const uint8_t *metadata, size_t meta_size,
                  const uint8_t *database, size_t db_size);
