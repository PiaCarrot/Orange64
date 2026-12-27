// Isolated ROM. Run the in-place DMA and attribute restoration in both orders.
#include <libdragon.h>
#include <assert.h>
#include "bench_display.h"
#include "block_lz4.h"
#include "mesh_batch.h"

enum { ROOM=37152 };
static uint8_t prefixes[2][PREFIX_BYTES+32] __attribute__((aligned(16)));
static uint8_t slots[2][ROOM+32] __attribute__((aligned(16)));

static void fetch(void *dst,pi_addr_t addr,unsigned n) {
    data_cache_hit_invalidate(dst,n);
    dma_wait_finished(dma_read_async(dst,addr,n));
}

static bool load(uint8_t *dst,pi_addr_t pos,unsigned bytes,unsigned room,unsigned span,
                 Batch *prefix) {
    fetch(dst,pos,16);
    unsigned packed=*(uint16_t*)(dst+12);
    *(uint16_t*)(dst+12)=0;
    unsigned size=packed?((packed+15)&~15u):bytes-16;
    if (size+16!=span || span>bytes) return false;
    uint8_t *src=packed?dst+room-size:dst+16;
    fetch(src,pos+16,size);
    if (packed && decompress_lz4_full_inplace(src,packed,dst+16,bytes-16)!=(int)(bytes-16))
        return false;
    unsigned offset=*(uint32_t*)(dst+8);
    return offset<=bytes-8 && mesh_prepare((Batch*)(dst+offset),bytes-offset,
                    *(uint16_t*)(dst+2),dst[4],dst[5],prefix,NULL);
}

static bool same(const void *first,const void *second) {
    const Batch *a=first,*b=second;
    while (a->vertices) {
        if (memcmp(a,b,8) || memcmp(a->v,b->v,16*a->vertices+2*a->indices)) return false;
        a=next_batch(a);
        b=next_batch(b);
    }
    return !b->vertices;
}

int main(void) {
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,2,GAMMA_NONE,FILTERS_RESAMPLE);
    assert(dfs_init(DFS_DEFAULT_LOCATION)==DFS_ESUCCESS);
    pi_addr_t start=dfs_rom_addr("meshes.bin");
    assert(start);
    uint32_t head[4] __attribute__((aligned(16)));
    fetch(head,start,16);
    for(unsigned pass=0;pass<3;pass++) {
        uint64_t ticks[2]={0};
        pi_addr_t pos=start+16;
        unsigned tested=0,error=0;
        for (;tested<head[0] && !error;tested++) {
            uint32_t row[4] __attribute__((aligned(16)));
            fetch(row,pos,16);
            pos+=16;
            unsigned bytes=row[0],room=bytes+row[1];
            if (room>ROOM || room<bytes || bytes<32) {error=1;break;}
            memset(slots,0x5a,sizeof(slots));
            memset(prefixes,0x5a,sizeof(prefixes));
            for(unsigned j=0;j<2;j++) {
                unsigned k=(tested+j+pass)&1;
                uint32_t t=TICKS_READ();
                if (!load(slots[k]+16,pos+(k?row[2]:0),bytes,room,row[2+k],(Batch*)(prefixes[k]+16)))
                    error|=2u<<k;
                ticks[k]+=(uint32_t)(TICKS_READ()-t);
            }
            unsigned offset=*(uint32_t*)(slots[0]+24);
            if (!error && (memcmp(slots[0],slots[1],16+offset)
                    || !same(slots[0]+16+offset,slots[1]+16+offset)
                    || !same(prefixes[0]+16,prefixes[1]+16))) error|=8;
            for (int k=0;k<2;k++) for (int j=0;j<16;j++)
                if (slots[k][j]!=0x5a || slots[k][room+16+j]!=0x5a ||
                    prefixes[k][j]!=0x5a || prefixes[k][PREFIX_BYTES+16+j]!=0x5a) error|=16;
            pos+=row[2]+row[3];
        }
        if (!head[1] || pos-start!=head[2]) error|=32;
        result(pass+1,tested,ticks[0]*1000000/TICKS_PER_SECOND,ticks[1]*1000000/TICKS_PER_SECOND,
               head[0],error);
        wait_ms(120);
        if (error) break;
    }
    for (;;) wait_ms(1000);
}
