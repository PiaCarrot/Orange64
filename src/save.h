#pragma once
#include "adventure.h"

// One adventure, alternating generations on independent FlashRAM sectors.
// The spare sector in each bank is left untouched for future data.
enum {
    SAVE_SECTOR=16384, SAVE_BANK=65536, SAVE_STORAGE=2*SAVE_BANK,
    SAVE_COMMIT=4608, SAVE_PAGE=128, SAVE_FORMAT=1
};
typedef struct {
    bool (*read)(void *dest,unsigned offset,unsigned bytes);
    bool (*write_sector)(const void *src,unsigned offset);
} SaveDevice;

typedef enum {
    SAVE_EMPTY, SAVE_VALID, SAVE_DAMAGED, SAVE_INCOMPATIBLE,
    SAVE_UNAVAILABLE, SAVE_NO_MEMORY, SAVE_FAILED, SAVE_UNSAFE
} SaveResult;

typedef struct {
    SaveResult status;
    uint32_t generation, checksum, played;
    uint16_t trainer, caught;
    uint8_t slot, area, count;
    int8_t room;
    bool quick, mega, recovered, protected;
    char name[8];
} SaveInfo;

// A stamp is the local cartridge RTC in seconds, or -1 for a software clock.
SaveInfo save_probe(const SaveDevice *device);
bool save_allowed(const Adventure *a,const Game *g);
SaveResult save_store(const SaveDevice *dev,SaveInfo *info,const Adventure *a,const Game *g,int64_t stamp);
SaveResult save_resume(const SaveDevice *dev,const SaveInfo *info,Adventure *a,Game *g,int64_t stamp);
unsigned save_payload_bytes(void);

enum { SAVE_CLOSED, SAVE_ASK, SAVE_OVERWRITE, SAVE_WRITING, SAVE_REPORT };
typedef struct SaveMenu {
    SaveInfo info;
    int page;
    bool fresh, choice, linked, resumed, retry;
    MenuRepeat keys;
    const char *message;
} SaveMenu;
bool save_input(SaveMenu *menu,const SaveDevice *device,Adventure *a,Game *g,Controls c,float dt,int64_t stamp);

#ifdef __mips__
const SaveDevice *save_cartridge(void);
void *save_stage(unsigned bytes);
#endif
