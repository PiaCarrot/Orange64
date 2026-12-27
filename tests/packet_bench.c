// Isolated cartridge. Compare every expanded byte, including both stamp
// palettes and each district's collision-independent decoration records.
#include "../src/houses.c"
#include "bench_display.h"
#include "../src/prop_stream.h"
#include "../src/battle_data.h"
#include "../src/stamp_cache.h"

enum { ROOM=19824 };
static uint8_t slots[2][ROOM+32] __attribute__((aligned(16)));

static void report(unsigned pass,unsigned count,uint64_t ticks[2],unsigned error) {
    result(pass,count,ticks[0]*1000000/TICKS_PER_SECOND,ticks[1]*1000000/TICKS_PER_SECOND,
           count,error);
    wait_ms(120);
    if(error)for(;;)wait_ms(1000);
}

static pi_addr_t stream(unsigned pass,pi_addr_t addr,unsigned count) {
    unsigned error=0;
    uint64_t ticks[2]={0};
    for(unsigned i=0;i<count;i++) {
        static uint16_t index[784] __attribute__((aligned(16)));
        uint32_t row[4] __attribute__((aligned(16)));
        read_packet(row,addr,sizeof(row));
        addr+=sizeof(row);
        if(row[3]) {
            read_packet(index,addr,sizeof(index));
            addr+=sizeof(index);
        }
        unsigned size=row[0],n=row[1],room=row[2];
        if(!n || room>ROOM || size>room || n>size) {error=1;break;}
        for(unsigned j=0;j<2;j++) {
            unsigned k=(pass+i+j)&1;
            uint8_t *out=slots[k]+16;
            memset(out-16,0x5a,16);
            memset(out+room,0x5a,16);
            uint32_t begin=TICKS_READ();
            if(k) {
                if(row[3]) {
                    if(!fetch_props(out,room,addr+size,n,index))error|=32;
                } else if(!packet_fetch(out,room,addr+size,size,n==size?0:n))error|=2;
            } else read_packet(out,addr,size);
            if(pass<=3)data_cache_hit_writeback(out,size);
            ticks[k]+=(uint32_t)(TICKS_READ()-begin);
            for(int a=0;a<16;a++)if(out[a-16]!=0x5a || out[room+a]!=0x5a)error|=4;
        }
        if(memcmp(slots[0]+16,slots[1]+16,size))error|=8;
        addr+=size+((n+15u)&~15u);
    }
    report(pass,count,ticks,error);
    return addr;
}

static void full_atlas(unsigned pass) {
    pi_addr_t before=dfs_rom_addr("facades.raw"),after=dfs_rom_addr("facades.bin");
    unsigned size=dfs_rom_size("facades.raw"),length=dfs_rom_size("facades.bin");
    uint64_t ticks[2]={0};
    HouseAtlas *a=NULL;
    // Both versions allocate and validate once, then retain their decoded
    // styles. The original bank copied the texture pages to a separate array.
    static HousePage pages[HOUSE_PAGES] __attribute__((aligned(16)));
    for(unsigned i=0;i<2;i++) {
        unsigned k=(i+pass)&1;
        uint32_t begin=TICKS_READ();
        if(k)open_houses(after,length);
        else {
            a=memalign(16,sizeof(*a)+size);
            assert(a);
            read_packet(a->data,before,size);
            const HouseDirectory *d=(HouseDirectory *)a->data;
            memcpy(pages,a->data+sizeof(*d),sizeof(pages));
            data_cache_hit_writeback(pages,sizeof(pages));
            for(int j=0;j<HOUSE_STYLES;j++)
                decode_model(a->style+j,d->entry+j,a->data+d->entry[j].offset,0);
        }
        ticks[k]=(uint32_t)(TICKS_READ()-begin);
    }
    unsigned error=!atlas || !a;
    if(!error && memcmp(a->data+sizeof(HouseDirectory),atlas->data+sizeof(HouseDirectory),
                        size-sizeof(HouseDirectory)))error|=2;
    if(!error && memcmp(house_pages,pages,sizeof(pages)))error|=4;
    free(a);
    free(atlas);
    atlas=NULL;
    house_pages=NULL;
    report(pass,1,ticks,error);
}

static void redraw(unsigned pass) {
    pi_addr_t raw=dfs_rom_addr("stamps.raw");
    uint64_t ticks[2]={0};
    enum { REDRAWS=12 };
    unsigned error=0,first=1+(pass-13)*STAMP_SLOTS;
    for(unsigned i=0;i<STAMP_SLOTS;i++)assert(cached_stamp(first+i));
    for(int j=0;j<REDRAWS;j++)for(unsigned i=0;i<STAMP_SLOTS;i++) {
        unsigned id=first+i;
        uint16_t pairs[8] __attribute__((aligned(16)));
        uint32_t begin=TICKS_READ();
        read_packet(pairs,raw+16+4*(id&~3u),16);
        unsigned at=16*pairs[2*(id%4)],bytes=16*pairs[2*(id%4)+1];
        read_packet(slots[0],raw+at,bytes);
        ticks[0]+=(uint32_t)(TICKS_READ()-begin);
        begin=TICKS_READ();
        const PartyStamp *p=cached_stamp(id);
        ticks[1]+=(uint32_t)(TICKS_READ()-begin);
        if(!p || memcmp(p,slots[0],bytes))error=1;
    }
    report(pass,REDRAWS*STAMP_SLOTS,ticks,error);
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,2,GAMMA_NONE,FILTERS_RESAMPLE);
    assert(dfs_init(DFS_DEFAULT_LOCATION)==DFS_ESUCCESS);
    pi_addr_t start=dfs_rom_addr("packets.bin"),addr=start+16;
    unsigned head[4] __attribute__((aligned(16)));
    read_packet(head,start,16);
    for(unsigned type=0;type<3;type++) {
        pi_addr_t base=addr;
        for(unsigned p=1;p<=3;p++)addr=stream(3*type+p,base,head[type]);
    }
    assert(addr-start==head[3]);
    for(unsigned p=10;p<=12;p++)full_atlas(p);
    for(unsigned p=13;p<=15;p++)redraw(p);
    for(;;)wait_ms(1000);
}
