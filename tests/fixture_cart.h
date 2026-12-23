// In-memory 128 KiB FlashRAM fixture. No player data is opened.
#pragma once
#include "save.h"
#include <stdlib.h>

static uint8_t cartridge[SAVE_STORAGE];
static bool read_at(void *p,unsigned off,unsigned n) {
    assert(off<=sizeof(cartridge) && n<=sizeof(cartridge)-off);
    memcpy(p,cartridge+off,n);
    return true;
}
static bool write_at(const void *p,unsigned off) {
    assert(off+SAVE_SECTOR<=sizeof(cartridge));
    memcpy(cartridge+off,p,SAVE_SECTOR);
    return true;
}
