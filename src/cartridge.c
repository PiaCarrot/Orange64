#include <libdragon.h>
#include "scene.h"
#include "overworld.h"
#include "monsters.h"

// Saving is synchronous on the title, chart or PC. No combatants are
// drawing. Retire any cached close-ups before borrowing their terrain
// pages. Slot zero here starts three pages after the indoor atlas.
void *save_stage(unsigned bytes) {
    rspq_wait();
    monsters_enter_field();
    return overworld_borrow(0,bytes);
}

// These are the page primitives behind flashram_write in the pinned RDK.
// They are exported by the SDK, but src/flashram_internal.h isn't installed.
// Keep the declarations together and check chip geometry at initialization.
extern bool flashram_erase_sector_at_page(unsigned page);
extern bool flashram_program_page(unsigned page,const void *data);

static bool read_flash(void *p,unsigned off,unsigned n) {
    sound_service();
    return flashram_read(p,off,n)==(int)n;
}
static bool program(const void *p,unsigned off) {
    if(off%SAVE_SECTOR || off>SAVE_STORAGE-SAVE_SECTOR)return false;
    unsigned base=off/SAVE_PAGE;
    sound_service();
    if(!flashram_erase_sector_at_page(base))return false;
    for(unsigned step=0;step<SAVE_SECTOR/SAVE_PAGE;step++) {
        if(!(step&3))sound_service();
        unsigned i=save_page_index(off,step);
        const uint8_t *page=(const uint8_t *)p+i*SAVE_PAGE;
        unsigned n=0;
        while(n<SAVE_PAGE && page[n]==255)n++;
        if(n!=SAVE_PAGE && !flashram_program_page(base+i,page))return false;
    }
    sound_service();
    return true;
}
const SaveDevice *save_cartridge(void) {
    static const SaveDevice device={read_flash,program};
    flashram_info_t info;
    if(!flashram_init(NULL,&info) || info.total_size!=SAVE_STORAGE ||
       info.sector_size!=SAVE_SECTOR || info.page_size!=SAVE_PAGE)return NULL;
    return &device;
}
