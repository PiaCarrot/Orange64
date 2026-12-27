// No save device or controller. Probe physical cartridge offsets, then
// exercise the same DragonFS lookup used by the game's streamed assets.
#include <libdragon.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MIB (1u << 20)

static void read_block(uint32_t *data, pi_addr_t address) {
    data_cache_hit_invalidate(data, 16);
    dma_wait_finished(dma_read_async(data, address, 16));
}

static void result(unsigned size, unsigned mask, unsigned address, unsigned error) {
    surface_t *frame = display_get();
    uint16_t *px = frame->buffer;
    memset(px, 0, 320*240*2);
    unsigned words[] = {0xa62c, size, mask, address, error};
    for (int j=0; j<5; j++)
        for (int i=0; i<32; i++)
            for (int y=0; y<6; y++) for (int x=0; x<7; x++)
                px[(10+j*10+y)*320+24+i*8+x] = words[j] & (1u<<i) ? 0xffff : 1;
    bool passed = (size == 64 ? mask == 3 : size == 128 && mask == 63) &&
                  address >= 0x10000000+(size-1)*MIB && !error;
    graphics_set_color(graphics_make_color(255, 255, 255, 255), 0);
    graphics_draw_text(frame, 24, 88, "Orange 64 / cartridge address test");
    char details[40];
    snprintf(details, sizeof(details), "%u MiB   PI mask %02X", size, mask);
    graphics_draw_text(frame, 24, 112, details);
    snprintf(details, sizeof(details), "DragonFS %08X   status %u", address, error);
    graphics_draw_text(frame, 24, 128, details);
    graphics_draw_text(frame, 24, 160, error == 1 ? "Checking DragonFS..." :
                       passed ? "PASS" : "FAIL");
    display_show(frame);
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240, DEPTH_16_BPP, 2, GAMMA_NONE, FILTERS_RESAMPLE);
    uint32_t data[4] __attribute__((aligned(16)));
    read_block(data, 0x10000000+2*MIB);
    const unsigned size = data[0];
    const unsigned offsets[] = {3*MIB, 64*MIB-16, 64*MIB, 72*MIB, 96*MIB, 128*MIB-16};
    unsigned mask = 0;
    if (size == 64 || size == 128) {
        for (unsigned i=0; i<sizeof(offsets)/sizeof(*offsets); i++) {
            unsigned p = offsets[i];
            if (p >= size*MIB) break;
            read_block(data, 0x10000000+p);
            if (data[0] == p && data[1] == ~p && data[2] == 0x891abeef && data[3] == i)
                mask |= 1u<<i;
        }
    }
    result(size, mask, 0, 1);
    int error = dfs_init(DFS_DEFAULT_LOCATION);
    pi_addr_t address = 0;
    if (error == DFS_ESUCCESS) {
        address = dfs_rom_addr("stamp.bin");
        if (address) {
            read_block(data, address);
            error = memcmp(data, "IslandWalker64QA", 16) ? 4 : 0;
        } else error = 3;
    }
    result(size, mask, address, error);
    for (;;) wait_ms(1000);
}
