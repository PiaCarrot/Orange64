#pragma once
#include "boxes.h"

// IslandWalker MBC30. Addresses in this API are offsets in a flat SRAM
// snapshot, never Game Boy CPU addresses. No hardware I/O here.
enum {
    GBC_HEADER_SIZE = 0x50, // ROM $0100-$014f
    GBC_BANK_SIZE = 8192, GBC_SRAM_SIZE = 8 * GBC_BANK_SIZE,
    GBC_PAGE_SIZE = 32, GBC_PAGE_COUNT = GBC_SRAM_SIZE / GBC_PAGE_SIZE,
    GBC_MAX_DIRTY = 16 // upper bound per gbc_put on a clean snapshot
};

typedef enum {
    GBC_OK, GBC_EMPTY, GBC_INVALID, GBC_DAMAGED, GBC_INCOMPATIBLE,
    GBC_FULL, GBC_NO_SAVE, GBC_RECOVERY, GBC_READ_ONLY
} GbcResult;

typedef struct {
    uint8_t *sram; // owned by caller, must remain unchanged outside gbc_put
    uint32_t identity;
    uint16_t trainer_id;
    char trainer_name[PARTY_NAME_SIZE];
    uint8_t party_count, active_box;
    bool writable;
    unsigned core, metadata;
} GbcCart;

bool gbc_header_valid(const uint8_t header[GBC_HEADER_SIZE]);
// A journal hint based on immutable trainer fields only. Also available
// after a torn write. Always verify the old/new bytes of journaled pages.
uint32_t gbc_identity(const uint8_t *sram, size_t size);
GbcResult gbc_open(GbcCart *cart, uint8_t *sram, size_t size);
const char *gbc_result_text(GbcResult result);

// Box and slot are zero-based. BOX_PARTY is available for inspection.
// Occupancy and previews are cheap. Use gbc_get before any transfer.
unsigned gbc_box_count(const GbcCart *cart, unsigned box);
void gbc_box_name(const GbcCart *cart, unsigned box, char out[BOX_NAME_SIZE]);
uint16_t gbc_slot_species(const GbcCart *cart, unsigned box, unsigned slot);
GbcResult gbc_get(const GbcCart *cart, unsigned box, unsigned slot, PartyMon *out);

// Only changes the supplied SRAM snapshot. A NULL mon removes a PC slot.
// On failure the snapshot is left unchanged. The caller must journal all
// changed pages before writing any of them and verify the result on disk.
GbcResult gbc_put(GbcCart *cart, unsigned box, unsigned slot, const PartyMon *mon);
// Sort modified 32-byte page numbers (0..2047) by ascending priority.
// New records come first, the authoritative backup PC pointers last.
unsigned gbc_page_order(unsigned page);
