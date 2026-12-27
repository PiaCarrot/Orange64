#pragma once
#include "adventure.h"

// One adventure, alternating generations on independent FlashRAM sectors.
// The final sector in each bank is reserved for Transfer Pak recovery.
enum {
    SAVE_SECTOR=16384, SAVE_BANK=65536, SAVE_STORAGE=2*SAVE_BANK,
    SAVE_COMMIT=4608, SAVE_PAGE=128, SAVE_FORMAT=1,
    SAVE_WORLD=SAVE_COMMIT+SAVE_PAGE,
    SAVE_LINK_LOG=SAVE_BANK-SAVE_SECTOR, SAVE_LINK_LOCK=SAVE_STORAGE-SAVE_SECTOR
};
// The two control sectors share a fixed commit location, even if a newer
// game uses pages after it. Other sectors (including the link lock) keep
// their ascending write order.
static inline unsigned save_page_index(unsigned offset,unsigned step) {
    if(offset%SAVE_BANK || step<SAVE_COMMIT/SAVE_PAGE)return step;
    return step==SAVE_SECTOR/SAVE_PAGE-1?SAVE_COMMIT/SAVE_PAGE:step+1;
}
typedef struct {
    bool (*read)(void *dest,unsigned offset,unsigned bytes);
    bool (*write_sector)(const void *src,unsigned offset);
} SaveDevice;

typedef enum {
    SAVE_EMPTY, SAVE_VALID, SAVE_DAMAGED, SAVE_INCOMPATIBLE,
    SAVE_UNAVAILABLE, SAVE_NO_MEMORY, SAVE_FAILED, SAVE_UNSAFE, SAVE_LINK_PENDING
} SaveResult;

typedef struct {
    SaveResult status;
    uint32_t generation, checksum, played;
    uint16_t trainer, caught;
    uint8_t slot, area, count;
    int16_t room;
    bool quick, recovered, protected;
    char name[8];
} SaveInfo;

// A stamp is the local cartridge RTC in seconds, or -1 for a software clock.
SaveInfo save_probe(const SaveDevice *device);
bool save_allowed(const Adventure *a,const Game *g);
SaveResult save_store(const SaveDevice *dev,SaveInfo *info,const Adventure *a,const Game *g,int64_t stamp);
// A pre-commit hook is called after validating the entire next generation,
// before programming any of it. Never issue a second save from this hook.
typedef bool (*SavePrepare)(void *ctx,const SaveInfo *next);
SaveResult save_store_if(const SaveDevice *dev,SaveInfo *info,const Adventure *a,const Game *g,
                         int64_t stamp,SavePrepare prepare,void *ctx);
SaveResult save_link_state(const SaveDevice *dev);
extern const uint8_t save_link_magic[8];
uint32_t save_crc32(const void *data,unsigned length);
SaveResult save_resume(const SaveDevice *dev,const SaveInfo *info,Adventure *a,Game *g,int64_t stamp);
unsigned save_payload_bytes(void);

enum { SAVE_CLOSED, SAVE_ASK, SAVE_OVERWRITE, SAVE_WRITING, SAVE_REPORT };
typedef struct SaveMenu {
    SaveInfo info;
    int page;
    bool fresh, choice, linked, resumed, retry, close_start;
    MenuRepeat keys;
    const char *message;
} SaveMenu;
bool save_input(SaveMenu *menu,const SaveDevice *device,Adventure *a,Game *g,Controls c,float dt,int64_t stamp);

#ifdef __mips__
const SaveDevice *save_cartridge(void);
void *save_stage(unsigned bytes);
#endif
