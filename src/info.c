#include "info.h"
#include "battle_data.h"
#include <string.h>
#include "word_archive.h"

// The host reads the editable IWI1 bank. The cartridge reads the same
// rows with the category byte appended by tools/word_archive.py.
enum {
    MOVE_ROWS=BD_NUM_ATTACKS, ABILITY_ROWS=BD_NUM_ABILITIES+1,
    DEX_FIRST=MOVE_ROWS+ABILITY_ROWS, ROWS=DEX_FIRST+BD_NUM_POKEMON,
    FIRST_BLOCK=1+(ROWS+3)/4, MAX_ROW=8+INFO_CATEGORY_BYTES+INFO_DEX_BYTES
};
_Static_assert(MAX_ROW%16 == 0 && MAX_ROW <= 255, "info DMA row size");

typedef struct {
    uint8_t data[MAX_ROW+1];
    unsigned bytes, category;
} Row;
typedef struct {
    char text[INFO_DESCRIPTION_BYTES];
    uint16_t key;
} Description;

static unsigned u16(const uint8_t *p) {return p[0]*256u + p[1];}
#if defined(__mips__) || defined(IW_CART_WORDS)
static bool read_row(unsigned slot, Row *row) {
    unsigned size=word_record(WORD_INFO,ROWS,slot,row->data,sizeof row->data);
    if(size<3 || row->data[size-2])return false;
    row->category=row->data[size-1];
    row->bytes=size-1;
    return true;
}
#else
#include <stdio.h>
static uint32_t u32(const uint8_t *p) {return (u16(p)<<16) | u16(p+2);}
#ifndef INFO_FILE
#define INFO_FILE "filesystem/info.bin"
#endif
typedef FILE *Source;
static unsigned open_bank(Source *s) {
    *s = fopen(INFO_FILE, "rb");
    if (!*s) return 0;
    setvbuf(*s, NULL, _IONBF, 0);
    if (fseek(*s, 0, SEEK_END)) return 0;
    long bytes = ftell(*s);
    return bytes > 0 && bytes <= 0x100000 ? (unsigned)bytes : 0;
}
static bool read_bank(Source s, unsigned offset, void *dest, unsigned bytes) {
    return !fseek(s, (long)offset, SEEK_SET) && fread(dest, 1, bytes, s) == bytes;
}
static void close_bank(Source s) {if (s) fclose(s);}

static bool read_row(unsigned slot, Row *row) {
    _Alignas(16) uint8_t line[16];
    Source source;
    unsigned total = open_bank(&source);
    bool ok = false;
    if (slot >= ROWS || total <= FIRST_BLOCK*16 || total%16 ||
        !read_bank(source, 0, line, 16) || memcmp(line, "IWI1", 4) ||
        u16(line+4) != MOVE_ROWS || u16(line+6) != ABILITY_ROWS ||
        u16(line+8) != BD_NUM_POKEMON || u16(line+10) != FIRST_BLOCK ||
        u32(line+12) != total) goto done;
    if (!read_bank(source, 16*(1+slot/4), line, 16)) goto done;
    const uint8_t *entry = line + 4*(slot%4);
    unsigned start = 16*u16(entry);
    row->bytes = entry[2];
    row->category = entry[3];
    unsigned padded = (row->bytes+15) & ~15u;
    if (start < FIRST_BLOCK*16 || start >= total || row->bytes < 2 ||
        padded > total-start || padded > sizeof row->data) goto done;
    if (!read_bank(source, start, row->data, padded)) goto done;
    ok = row->data[row->bytes-1] == 0;
done:
    close_bank(source);
    return ok;
}

#endif

static const char *description(Description *cache, unsigned slot) {
    if (cache->key != slot+1) {
        Row row;
        if (!read_row(slot, &row) || row.category || row.bytes > sizeof cache->text ||
            memchr(row.data, 0, row.bytes-1)) return NULL;
        memcpy(cache->text, row.data, row.bytes);
        cache->key = slot+1;
    }
    return cache->text;
}

const char *info_move(uint16_t id) {
    // Keep both sides of a lesson resident across frames. When the
    // player moves to the next slot only its description needs a read.
    static Description cache[2];
    static unsigned last;
    if(!id || id>MOVE_ROWS)return NULL;
    if(cache[last].key!=id)last^=1;
    return description(&cache[last],id-1);
}
const char *info_ability(uint16_t id) {
    static Description cache;
    return id < ABILITY_ROWS ? description(&cache, MOVE_ROWS+id) : NULL;
}
const InfoDex *info_dex(uint16_t id) {
    static InfoDex entry;
    static uint16_t last;
    if (!id || id > BD_NUM_POKEMON) return NULL;
    if (last != id) {
        Row row;
        if (!read_row(DEX_FIRST+id-1, &row) ||
            row.category < 2 || row.category > sizeof entry.category ||
            row.bytes < 8+row.category+2) return NULL;
        const uint8_t *name = row.data+8, *text = name+row.category;
        unsigned bytes = row.bytes-8-row.category;
        if (bytes > sizeof entry.text || name[row.category-1] ||
            memchr(name, 0, row.category-1) || memchr(text, 0, bytes-1)) return NULL;
        entry.height = u16(row.data);
        entry.weight = u16(row.data+2);
        entry.height_us = u16(row.data+4);
        entry.weight_us = u16(row.data+6);
        memcpy(entry.category, name, row.category);
        memcpy(entry.text, text, bytes);
        last = id;
    }
    return &entry;
}
