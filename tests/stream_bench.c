// Exercise the actual PI loaders with all frames. Compare before any interpolation.
#include <libdragon.h>
#include <assert.h>
#include "actor_keys.h"
#include "bench_display.h"
#include "menu_pages.h"
#include "cast_stream.h"
#include "atlas_stream.h"
#include "word_archive.h"
#include "collision_rows.h"
#include "tile_rows.h"
#include "../build/tile_rows.inc"

static ActorIndex index_data;
static Key frames[2][2*CAST_JOINTS+2] __attribute__((aligned(16)));

static void report(unsigned pass,unsigned entries,uint64_t ticks[2],unsigned error) {
    result(pass+1,entries,ticks[0]*1000000/TICKS_PER_SECOND,ticks[1]*1000000/TICKS_PER_SECOND,
           entries,error);
    wait_ms(120);
    if(error)for(;;)wait_ms(1000);
}

static void poses(unsigned pass) {
    pi_addr_t before=dfs_rom_addr("raw.bin"),after=dfs_rom_addr("motion.bin");
    unsigned size=CAST_JOINTS*sizeof(Key),n=dfs_rom_size("raw.bin")/size;
    unsigned take=pass<3?2:1;
    uint64_t ticks[2]={0};
    unsigned error=0;
    if(!before || !actor_index(&index_data,after,dfs_rom_size("motion.bin"),n)) error=1;
    // One case requests a completely new pair. The next keeps the previous
    // second sample and reads only its successor during continuous playback.
    memset(frames,0x5a,sizeof(frames));
    for(unsigned i=0;i+1<n && !error;i++) {
        for(int t=0;t<2;t++) {
            unsigned k=(t+i+pass)&1;
            uint32_t started=TICKS_READ();
            if(k) {
                if(!actor_read(&index_data,after,i+2-take,take,&frames[1][1]))error=2;
            } else {
                data_cache_hit_invalidate(&frames[0][1],size*2);
                dma_wait_finished(dma_read_async(&frames[0][1],before+i*size,size*2));
            }
            ticks[k]+=(uint32_t)(TICKS_READ()-started);
        }
        if(memcmp(&frames[0][1+(2-take)*CAST_JOINTS],&frames[1][1],size*take)) error|=4;
        if(memcmp(&frames[0][0],&frames[1][0],16)
           || memcmp(&frames[0][1+2*CAST_JOINTS],&frames[1][1+take*CAST_JOINTS],16)) error|=8;
    }
    report(pass,n-1,ticks,error);
}

enum { SHEET=11568, ICON=304 };
static uint8_t packet[3][SHEET+32] __attribute__((aligned(16)));
static void menu(unsigned pass) {
    bool charts=pass<9;
    const char *packed=charts?"chart.bin":"bag.icons";
    pi_addr_t raw=dfs_rom_addr(charts?"chart.raw":"bag.raw");
    unsigned size=charts?SHEET:ICON,n=charts?DISTRICTS:633;
    MenuPages pages={0};
    uint64_t ticks[2]={0};
    unsigned error=!raw;
    memset(packet,0xa7,sizeof(packet));
    for(unsigned i=0;i<n && !error;i++) {
        for(int t=0;t<2;t++) {
            unsigned k=(t+i+pass)&1;
            uint32_t start=TICKS_READ();
            if(k) {
                if(!menu_page(&pages,packed,n,size,i,packet[1]+16,packet[2]+16))error=2;
                if(charts)data_cache_hit_writeback(packet[1]+16,size);
            } else {
                data_cache_hit_invalidate(packet[0]+16,size);
                dma_wait_finished(dma_read_async(packet[0]+16,raw+i*size,size));
            }
            ticks[k]+=(uint32_t)(TICKS_READ()-start);
        }
        if(memcmp(packet[0]+16,packet[1]+16,size))error|=4;
        for(int k=1;k<3;k++)
            if(memcmp(packet[0],packet[k],16) || memcmp(packet[0]+size+16,packet[k]+size+16,16))
                error|=8;
    }
    report(pass,n,ticks,error);
}

static CastDirectory cast_index;
static uint8_t mesh[2][ACTOR_BYTES+256] __attribute__((aligned(16)));
static void costumes(unsigned pass) {
    pi_addr_t raw=dfs_rom_addr("people.raw"),file=dfs_rom_addr("people.bin");
    uint64_t ticks[2]={0};
    unsigned error=!raw || !cast_open(&cast_index,file,dfs_rom_size("people.bin"));
    unsigned offset=0,checks=0;
    for(unsigned i=0;i<CAST_ROWS && !error;i++) {
        for(unsigned j=0;j<CAST_SLOTS;j++) {
            CastPacket p=cast_index.packets[i][j];
            if(!p.bytes)continue;
            unsigned packed=p.packed==p.bytes?0:p.packed;
            unsigned room=j<2?packet_room(p.bytes,packed):4096+64;
            if(room+32>sizeof(mesh[0])) {error=2;break;}
            memset(mesh,0xa7,sizeof(mesh));
            for(int t=0;t<2;t++) {
                unsigned k=(t+i+j+pass)&1;
                uint32_t start=TICKS_READ();
                if(k) {
                    if(!packet_fetch(mesh[1]+16,room,file+16*p.line,p.bytes,packed))error=4;
                    if(j>=2)data_cache_hit_writeback(mesh[1]+16,p.bytes);
                } else {
                    data_cache_hit_invalidate(mesh[0]+16,p.bytes);
                    dma_wait_finished(dma_read_async(mesh[0]+16,raw+offset,p.bytes));
                }
                ticks[k]+=(uint32_t)(TICKS_READ()-start);
            }
            if(memcmp(mesh[0],mesh[1],16+p.bytes) ||
               memcmp(mesh[0]+16+room,mesh[1]+16+room,16))error|=8;
            offset+=p.bytes;
            checks++;
        }
    }
    if(offset!=PEOPLE_LENGTH)error|=16;
    report(pass,checks,ticks,error);
}

// Yambera builds its mesh only after both pages are ready. The last
// packet borrows a few mesh lines just as the room packets borrow the
// unused end of a sector. Compare after writeback, including guard lines.
static _Alignas(16) uint8_t art[2][65536+ATLAS_TAIL+32];
static void atlas(unsigned pass) {
    bool town=pass>=18;
    pi_addr_t raw=dfs_rom_addr(town?"yambera.bin":"indoors.ci4");
    const char *name=town?"yambera.atl":"indoors.atl";
    pi_addr_t address=dfs_rom_addr(name);
    unsigned size=dfs_rom_size(name),stride=town?32768:14784,count=town?2:1;
    unsigned bytes=stride*count,room=bytes+ATLAS_TAIL;
    uint64_t ticks[2]={0};
    unsigned error=(!raw || !address),checks=0;
    for(unsigned i=0;i<12 && !error;i++) {
        unsigned first=town?0:i%3;
        memset(art,0x5a,sizeof art);
        for(unsigned t=0;t<2;t++) {
            unsigned k=(t+i+pass)&1;
            uint32_t start=TICKS_READ();
            if(k) {
                if(!atlas_fetch(art[1]+16,room,address,size,first,count,stride))error=2;
                data_cache_hit_writeback(art[1]+16,bytes);
            } else read_motion(art[0]+16,raw+first*stride,bytes);
            ticks[k]+=(uint32_t)(TICKS_READ()-start);
        }
        data_cache_hit_invalidate(art[1]+16,bytes);
        if(memcmp(art[0],art[1],16+bytes) ||
           memcmp(art[0]+16+room,art[1]+16+room,16))error|=4;
        checks++;
    }
    report(pass,checks,ticks,error);
}

static void words(unsigned pass) {
    const char *files[]={"bag.notes","island.bin","info.bin"};
    _Alignas(16) uint8_t line[16],source[768],result[768];
    uint64_t ticks[2]={0};
    unsigned checks=0,error=0;
    for(unsigned bank=0;bank<WORD_BANKS && !error;bank++) {
        pi_addr_t base=dfs_rom_addr(files[bank]);
        if(!base) {error=1;break;}
        read_motion(line,base,16);
        unsigned count=bank==WORD_NOTES?(unsigned)dfs_rom_size(files[bank])/112:atlas_half(line+4);
        if(bank==WORD_INFO)count+=atlas_half(line+6)+atlas_half(line+8);
        for(unsigned i=0;i<count && !error;i++) {
            unsigned bytes=112,offset=i*112,decoded=0,category=0;
            memset(result,0xab,sizeof result);
            for(unsigned t=0;t<2;t++) {
                unsigned k=(t+i+pass)&1;
                uint32_t start=TICKS_READ();
                if(k) {
                    decoded=word_record(bank,count,i,result+16,736);
                } else {
                    if(bank!=WORD_NOTES) {
                        read_motion(line,base,16);
                        read_motion(line,base+16*(1+i/4),16);
                        const uint8_t *entry=line+4*(i&3);
                        bool story=bank==WORD_STORY;
                        offset=atlas_half(entry)*(story?2:16);
                        bytes=story?atlas_half(entry+2):entry[2];
                        category=entry[3];
                    }
                    read_motion(source,base+(offset&~15u),(bytes+(offset&15)+15u)&~15u);
                }
                ticks[k]+=(uint32_t)(TICKS_READ()-start);
            }
            if(bank==WORD_NOTES)bytes=1+strlen((char *)source);
            if(bank==WORD_INFO)source[bytes++]=category;
            if(bytes!=decoded || memcmp(source+(offset&15),result+16,bytes))error=2;
            if(result[15]!=0xab || result[16+decoded]!=0xab)error|=4;
            checks++;
        }
    }
    report(pass,checks,ticks,error);
}

static void collisions(unsigned pass) {
    static _Alignas(16) uint8_t book[ROW_HEADER],grids[2][HEIGHT][WIDTH];
    static FieldCell cells[2][256];
    unsigned used[2]={0};
    pi_addr_t file=dfs_rom_addr("collision.bin");
    uint64_t ticks[2]={0};
    unsigned checks=0,error=0;
    if(!file || dfs_rom_size("collision.bin")<ROW_HEADER)error=1;
    if(!error) {
        read_motion(book,file,sizeof(book));
        if(!collision_index(book,dfs_rom_size("collision.bin")))error=2;
    }
    for(unsigned i=0;i<DISTRICTS && !error;i++) {
        unsigned d=(i+pass)%DISTRICTS;
        for(unsigned turn=0;turn<2;turn++) {
            unsigned k=(turn+i+pass)&1;
            uint32_t stamp=TICKS_READ();
            if(k) {
                if(!collision_fetch(book,file,d,grids[k],cells[k],&used[k]))error=3;
            } else tile_rows(grids[k],cells[k],&used[k],shore_rows+shore_at[d]);
            ticks[k]+=(uint32_t)(TICKS_READ()-stamp);
        }
        if(used[0]!=used[1] || memcmp(cells[0],cells[1],used[0]*sizeof(FieldCell)) ||
           memcmp(grids[0],grids[1],ROW_GRID))error=4;
        checks++;
    }
    report(pass,checks,ticks,error);
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,2,GAMMA_NONE,FILTERS_RESAMPLE);
    assert(dfs_init(DFS_DEFAULT_LOCATION)==DFS_ESUCCESS);
    for(unsigned p=0;p<6;p++)poses(p);
    for(unsigned p=6;p<12;p++)menu(p);
    for(unsigned p=12;p<15;p++)costumes(p);
    for(unsigned p=15;p<21;p++)atlas(p);
    for(unsigned p=21;p<24;p++)words(p);
    for(unsigned p=24;p<27;p++)collisions(p);
    for(;;)wait_ms(1000);
}
