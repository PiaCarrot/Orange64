// Test-only Transfer Pak, backed by a synthetic in-memory cartridge.
// The ordinary and hardware builds always link src/transfer_device.c.
#ifdef NDEBUG
#undef NDEBUG
#endif
#define GBC_FIXTURE_ONLY
#include "gbc_cart.c"
#include "transfer_device.h"
#include <stdlib.h>

static uint8_t *image;
static bool online;
static bool start(unsigned port) {
    if(!image) {
        image=malloc(GBC_SRAM_SIZE);
        if(!image)return false;
        gbc_test_fixture(image);
    }
    return online=port==4 || port==0;
}
static void stop(void) {online=false;}
static bool load_page(unsigned n,uint8_t *to) {
    if(!online || n>=GBC_PAGE_COUNT)return false;
    memcpy(to,image+n*GBC_PAGE_SIZE,GBC_PAGE_SIZE);
    return true;
}
static bool save_page(unsigned n,const uint8_t *from) {
    if(!online || n>=GBC_PAGE_COUNT || gbc_page_order(n)>=9)return false;
    memcpy(image+n*GBC_PAGE_SIZE,from,GBC_PAGE_SIZE);
    return true;
}
static const char *error(void) {return "No test cartridge on this port.";}
const TransferDevice *transfer_cartridge(void) {
    static const TransferDevice device={start,load_page,save_page,stop,error};
    return &device;
}
