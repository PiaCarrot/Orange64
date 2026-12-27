// Compile with tests/texture_pages.mk. This test ROM only reads its own DFS.
#include <libdragon.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

static inline void read_rom(void *dst,pi_addr_t source,unsigned bytes) {
    data_cache_hit_invalidate(dst,bytes);
    dma_wait_finished(dma_read_async(dst,source,bytes));
}
#include "../src/texture_page.h"
#include "../src/packet_dma.h"
#include "../src/coach_stream.h"
#include "../src/actor_mesh.h"

typedef struct __attribute__((aligned(16))) {
    uint32_t size;
    uint16_t mode[2];
    uint32_t span[2];
} Pair;
_Static_assert(sizeof(Pair)==16,"DMA row");
static uint16_t out[2][16384+16] __attribute__((aligned(16)));

static unsigned micros(unsigned ticks) {
    return ((uint64_t)ticks*1000000)/TICKS_PER_SECOND;
}

static void result(unsigned pass,unsigned tested,unsigned old,unsigned packed,unsigned total,unsigned error,
                   unsigned loads,unsigned worst,unsigned peak) {
    surface_t *f=display_get();
    uint16_t *px=f->buffer;
    memset(px,0,320*240*2);
    unsigned words[]={0xb521,pass,tested,old,packed,total,error,loads,micros(worst),micros(peak)};
    for(unsigned j=0;j<sizeof(words)/sizeof(*words);j++)
        for(unsigned i=0;i<32;i++) {
            uint16_t color=words[j]&(1u<<i)?0xffff:1;
            for(int y=0;y<6;y++)for(int x=0;x<7;x++)
                px[(10+j*10+y)*320+24+i*8+x]=color;
        }
    display_show(f);
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,2,GAMMA_NONE,FILTERS_RESAMPLE);
    assert(dfs_init(DFS_DEFAULT_LOCATION)==DFS_ESUCCESS);
    pi_addr_t start=dfs_rom_addr("pages.bin");
    assert(start);
    uint32_t header[4] __attribute__((aligned(16)));
    read_rom(header,start,16);
    for(unsigned pass=0;pass<3;pass++) {
        pi_addr_t p=start+16;
        unsigned us[2]={0},error=0,done=0;
        unsigned batch[2]={0},loads=0,worst=0,peak=0;
        for(unsigned i=0;i<header[0];i++) {
            Pair row;
            read_rom(&row,p,16);
            p+=16;
            bool last=(row.size>>31)!=0;
            row.size&=0x7fffffffu;
            bool mesh=header[3]==3;
            assert(row.size<=(mesh?32560:4096) && row.size && !(row.size&15));
            unsigned geometry=row.size-((mesh && last)?4096:0);
            if(mesh)assert(geometry && geometry<=row.size);
            for(unsigned side=0;side<2;side++) {
                unsigned k=side^(pass&1);
                pi_addr_t here=p+(k?row.span[0]:0);
                unsigned room=mesh?packet_room(row.size,row.mode[k]):row.size+(header[3]==1?64:0);
                assert(room+32<=sizeof(out[k]));
                uint16_t *pixels=&out[k][8];
                memset(out[k],0x5a,room+32);
                data_cache_hit_writeback_invalidate(out[k],room+32);
                uint32_t before=TICKS_READ();
                bool ok;
                if(mesh) {
                    ok=packet_fetch(pixels,room,here,row.size,row.mode[k]);
                    if(ok && k)ok=coach_restore((uint8_t *)pixels,geometry);
                    if(ok)actor_prepare((uint8_t *)pixels,k!=0);
                } else if(header[3]==1) {
                    ok=packet_fetch(pixels,room,here,row.size,row.mode[k]);
                    if(ok && row.mode[k])data_cache_hit_writeback(pixels,row.size);
                } else {
                    ok=load_page(pixels,here,here+row.span[k],row.size,row.mode[k]);
                }
                unsigned ticks=TICKS_READ()-before;
                us[k]+=ticks;
                batch[k]+=ticks;
                if(!ok)error|=1u<<k;
                for(int j=0;j<8;j++)
                    if(out[k][j]!=0x5a5a || pixels[room/2+j]!=0x5a5a)error|=4;
            }
            if(memcmp(out[0]+8,out[1]+8,row.size))error|=8;
            if(last || mesh) {
                assert(header[3]==2 || mesh);
                if(batch[1]>batch[0]+worst)worst=batch[1]-batch[0];
                if(batch[1]>peak)peak=batch[1];
                batch[0]=batch[1]=0;
                loads++;
            }
            if(error)break;
            done++;
            p+=row.span[0]+row.span[1];
        }
        if(header[3]==2 && (!loads || batch[0] || batch[1]))error|=16;
        result(pass+1,done,micros(us[0]),micros(us[1]),header[0],error,loads,worst,peak);
        wait_ms(120);
        if(error)break;
    }
    for(;;)wait_ms(1000);
}
