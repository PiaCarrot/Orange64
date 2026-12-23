// The 4x4 wrapping tile window and separation of terrain detail from
// collisions follow Junkrunner64's overworld_load.c and overworld.h.
// Copyright (c) 2026 James Lambert, see Junkrunner64-LICENSE.md.
#include "overworld.h"
#include "indoors.h"
#include <libdragon.h>
#include <math.h>
#include <stdio.h>
#include <malloc.h>
#include <string.h>

enum { SECTOR_BYTES=16384, INPLACE_MARGIN=128, IMAGE_OFFSET=(512+COLS*ROWS*2+15)&~15 };
typedef struct {char magic[4];uint32_t count,check;} PageHeader;
typedef struct {uint32_t offset,size;} PageEntry;
// Every page is independently addressable. Keep one four-by-four
// window per side of the two open sea crossings on expanded hardware.
// Only the original window is shared with rooms, actors and battle FX.
typedef struct {
    uint8_t images[WINDOW][WINDOW][SECTOR_BYTES+INPLACE_MARGIN];
    uint16_t terrain[24576/2];
    uint16_t tags[WINDOW][WINDOW];
    PageEntry directory[COLS*ROWS];
    FILE *stream;
    int pages;
    unsigned district;
    uint8_t *slots;
} __attribute__((aligned(16))) PageWindow;
static PageWindow shared,*tangelo,*resident=&shared;
// With 4 MiB of RAM, both shores share a single 4x4 ring of pages.
// Each shore has its own permutation of the physical slots. A second
// logical view costs 16 bytes instead of a second 258 KiB image store.
enum { SLOTS=WINDOW*WINDOW, ALL_SLOTS=(1u<<SLOTS)-1, PAGE_SIDE=1024 };
_Static_assert(SLOTS==16 && COLS*ROWS<PAGE_SIDE,"Sector tag layout");
static uint8_t side_slots[2][SLOTS];
static unsigned pinned;
static FILE *sector_stream(unsigned district) {
    static FILE *files[2];
    FILE **entry=&files[district!=0];
    if(!*entry) {
        *entry=fopen(district?"rom:/shores.bin":"rom:/field.bin","rb");
        assertf(*entry,"Could not locate district %u",district);
        setvbuf(*entry,NULL,_IONBF,0);
    }
    return *entry;
}
static Sector active[COLS*ROWS];
static pi_addr_t horizon,archive,opposite;
static bool rooms_loaded;
static unsigned room_bank;
typedef struct {uint32_t meta,bytes,pages,horizon;} Territory;
static struct {char magic[4];uint32_t count,pad[2];Territory entry[6];} regions __attribute__((aligned(16)));

// Distant tiles are uncompressed, aligned and directly addressable in ROM.
// The caller builds the terrain vertices while this transfer is in flight.
uint64_t overworld_read_far(unsigned page,void *dst) {
    pi_addr_t address=horizon;
    if(page>COLS*ROWS) {
        page-=COLS*ROWS;
        address=opposite;
        assert(field_district<2 && page<=COLS*ROWS);
    } else assert(page && page<=(unsigned)resident->pages);
    data_cache_hit_invalidate(dst,1024);
    return dma_read_async(dst,address+1024*(page-1),1024);
}

void overworld_init(void) {
    int status=dfs_init(DFS_DEFAULT_LOCATION);
    assertf(status==0,"Could not mount field DFS (%d)",status);
    archive=dfs_rom_addr("shores.bin");
    assert(archive && dfs_rom_size("shores.bin")>=(int)sizeof(regions));
    data_cache_hit_invalidate(&regions,sizeof(regions));
    dma_read(&regions,archive,sizeof(regions));
    assert(!memcmp(regions.magic,"IWS1",4) && regions.count==6);
    if(!tangelo && get_memory_size()>=8*1024*1024) {
        tangelo=memalign(16,sizeof(*tangelo));
        if(tangelo)tangelo->stream=NULL;
    }
    for(int i=0;i<SLOTS;i++)side_slots[0][i]=side_slots[1][i]=i;
    overworld_set_district(field_district);
}

static void open_window(PageWindow *w,unsigned district) {
    if(w->stream && w->district==district)return;
    const Territory *t=&regions.entry[district];
    assert(t->bytes>=IMAGE_OFFSET && t->bytes<=sizeof(w->terrain) && !(t->bytes&15));
    data_cache_hit_invalidate(w->terrain,t->bytes);
    dma_read(w->terrain,archive+t->meta,t->bytes);
    uint8_t *slots=(!tangelo && district<=DIST_TANGELO)?side_slots[district]:NULL;
    if(!slots || !w->slots)memset(w->tags,0,sizeof(w->tags));
    w->slots=slots;
    FILE *stream=sector_stream(district);
    int err=fseek(stream,t->pages,SEEK_SET);
    assert(!err);
    PageHeader h;
    size_t read=fread(&h,sizeof(h),1,stream);
    assert(read==1 && !memcmp(h.magic,"IWG1",4) && h.count>0 && h.count<=COLS*ROWS);
    w->pages=(int)h.count;
    read=fread(w->directory,sizeof(*w->directory),h.count,stream);
    assert(read==h.count);
    for(int i=0;i<w->pages;i++)w->directory[i].offset+=t->pages;
    w->district=district;
    w->stream=stream;
}

void overworld_set_district(unsigned district) {
    assert(district<regions.count);
    const Territory *t=&regions.entry[district];
    rooms_loaded=false;
    resident=tangelo && district==DIST_TANGELO?tangelo:&shared;
    open_window(resident,district);
    if(tangelo && district<=DIST_TANGELO)
        open_window(district?&shared:tangelo,1-district);
    horizon=district?archive+t->horizon:dfs_rom_addr("horizon.ci8");
    opposite=district?dfs_rom_addr("horizon.ci8"):archive+regions.entry[1].horizon;
    assert(horizon && (district || dfs_rom_size("horizon.ci8")==resident->pages*1024));
    overworld_ground(false);
}

bool overworld_ground(bool peer) {
    const PageWindow *w=resident;
    if(peer) {
        if(!tangelo || field_district>DIST_TANGELO)return false;
        w=field_district?&shared:tangelo;
    }
    ground_init((const GroundMap *)((const uint8_t *)w->terrain+IMAGE_OFFSET));
    return true;
}

// Floor plans and field sectors are never rendered together. Borrow
// one slot, retiring its tag before the next outdoor view.
// Each bank individually fits one field page. Never hold both atlases.
void indoor_set_atlas(unsigned bank) {
    assert(bank<INDOOR_BANKS);
    if(room_bank!=bank) {
        room_bank=bank;
        rooms_loaded=false;
    }
}
uint16_t *indoor_pages(void) {
    enum { BYTES=INDOOR_BYTES };
    _Static_assert(BYTES<=sizeof(shared.images[0][0]),"Indoor pages must fit in one field slot");
    if(!rooms_loaded) {
        pi_addr_t addr=dfs_rom_addr("indoors.ci4");
        assert(addr && dfs_rom_size("indoors.ci4")==BYTES*INDOOR_BANKS);
        shared.tags[0][0]=0;
        data_cache_hit_invalidate(shared.images,BYTES);
        dma_read(shared.images,addr+room_bank*BYTES,BYTES);
        rooms_loaded=true;
    }
    return (uint16_t *)shared.images;
}

// In close-ups, one or two models occupy contiguous, 16-byte-aligned
// ranges *after* the indoor atlas. Retire only sectors overwritten by
// this particular mesh. Field actors still need the full 4x4 window.
void *overworld_borrow(int side,unsigned size) {
    enum { SLOT=sizeof(shared.images[0][0]), OFFSET=3*SLOT, STRIDE=9*SLOT/2, VERTICES=12*SLOT };
    _Static_assert((unsigned)OFFSET>=INDOOR_BYTES,"Indoor atlas overlaps models");
    _Static_assert(OFFSET+2*STRIDE<=VERTICES && VERTICES+65536<=sizeof(shared.images),
                   "Battle poses and model buffers must fit");
    _Static_assert(!(STRIDE&15),"DMA alignment");
    _Static_assert(2*SLOT>=32768 && (unsigned)SLOT>=INDOOR_BYTES,"Battle FX bank overlaps atlas");
    if((unsigned)side>3 || size>(side==3?32768u:side==2?65536u:STRIDE))return NULL;
    unsigned first=side==3?SLOT:OFFSET+side*STRIDE;
    for(unsigned i=first/SLOT;i<(first+size+SLOT-1)/SLOT;i++)
        shared.tags[i/WINDOW][i%WINDOW]=0;
    return (uint8_t *)shared.images+first;
}

static void read_page(FILE *stream,unsigned offset,int length,uint8_t *buf,int id) {
    int capacity=sizeof(shared.images[0][0]);
    int err=fseek(stream,offset,SEEK_SET);
    assert(!err);
    bool ok=asset_loadf_into(stream,&length,buf,&capacity);
    assertf(ok && length==SECTOR_BYTES,"Bad sector %d (%d bytes)",id,length);
    data_cache_hit_writeback(buf,SECTOR_BYTES);
}

// The tag belongs to the storage being borrowed, even when it currently
// contains the *other* shore. No active or queued tile shares its address.
static uint8_t *load_image(PageWindow *w,int u,int v,int id,int *budget) {
    assert(id>0 && id<=w->pages);
    int x=u&(WINDOW-1),z=v&(WINDOW-1);
    if(w->slots) {
        unsigned at=w->slots[z*WINDOW+x];
        pinned|=1u<<at;
        x=at%WINDOW;z=at/WINDOW;
    }
    uint8_t *buf=w->images[z][x];
    unsigned key=id+w->district*PAGE_SIDE;
    if(w->tags[z][x]!=key) {
        if(!*budget)return NULL;
        --*budget;
        read_page(w->stream,w->directory[id-1].offset,w->directory[id-1].size,buf,id);
        w->tags[z][x]=key;
    }
    return buf;
}

uint8_t *overworld_peer_image(int u,int v,int id,int *budget) {
    if(!tangelo || field_district>DIST_TANGELO)return NULL;
    PageWindow *w=field_district?&shared:tangelo;
    assert(w->district==1-field_district);
    return load_image(w,u,v,id,budget);
}

int overworld_prepare(float x,float z,float focus_x,float focus_z,float sn,float cs,
                      float range,float half_width,int budget) {
    rooms_loaded=false;
    pinned=0;
    OverworldStep state;
    overworld_start(&state,x,z,sn,cs,range,half_width);
    int bx=(int)floorf(focus_x/SECTOR+.5f)-2;
    int bz=(int)floorf(focus_z/SECTOR+.5f)-2;
    int n=0;
    const uint16_t *index=resident->terrain+256;
    OverworldSlice row;
    do {
        row=overworld_step(&state);
        int v=row.y;
        for (int u=row.min_x;u<row.max_x;u++) {
            int id=index[v*COLS+u];
            if (!id) continue;
            assert(id<=resident->pages);
            bool close=(unsigned)(u-bx)<WINDOW && (unsigned)(v-bz)<WINDOW;
            if(close && !load_image(resident,u,v,id,&budget))return -1;
            active[n++]=(Sector){u,v,id,close};
        }
    } while(row.has_more);
    return n;
}

// Run only after the active view is locked for this frame. Protect every
// tile it will draw and every preloaded target hit. Reassign one unpinned
// slot, reading the matching directory entry without changing terrain.
void overworld_approach(const uint16_t *pages,int left,int top) {
    if(!resident->slots || pinned==ALL_SLOTS)return;
    unsigned side=resident->district^1,available=ALL_SLOTS&~pinned;
    uint8_t *map=side_slots[side];
    int key=0,logical=0;
    static const uint8_t order[SLOTS]={5,6,9,10,1,2,4,7,8,11,13,14,0,3,12,15};
    for(int i=0;i<SLOTS;i++) {
        int u=left+order[i]%WINDOW,v=top+order[i]/WINDOW;
        if((unsigned)u>=COLS || (unsigned)v>=ROWS)continue;
        unsigned id=pages[v*COLS+u];
        if(!id)continue;
        int k=(v&(WINDOW-1))*WINDOW+(u&(WINDOW-1)),at=map[k];
        if(shared.tags[at/WINDOW][at%WINDOW]==id+side*PAGE_SIDE)
            available&=~(1u<<at);
        else if(!key) {logical=k;key=id;}
    }
    if(!available || !key)return;
    int slot=__builtin_ctz(available),other=0;
    while(other<SLOTS && map[other]!=slot)other++;
    assert(other<SLOTS);
    map[other]=map[logical];map[logical]=slot;
    FILE *stream=sector_stream(side);
    unsigned base=regions.entry[side].pages;
    PageEntry entry;
    assert(key<=COLS*ROWS);
    unsigned offset=base+sizeof(PageHeader)+(key-1)*sizeof(entry);
    int err=fseek(stream,offset,SEEK_SET);
    assert(!err);
    size_t n=fread(&entry,sizeof(entry),1,stream);
    assert(n==1);
    read_page(stream,base+entry.offset,entry.size,shared.images[slot/WINDOW][slot%WINDOW],key);
    shared.tags[slot/WINDOW][slot%WINDOW]=key+side*PAGE_SIDE;
}

const Sector *overworld_sector(int i) {return &active[i];}
uint16_t *overworld_palette(void) {return resident->terrain;}
uint8_t *overworld_image(const Sector *s) {
    assert(s->detail);
    int x=s->x&(WINDOW-1),z=s->z&(WINDOW-1);
    if(resident->slots) {
        unsigned at=resident->slots[z*WINDOW+x];
        x=at%WINDOW;z=at/WINDOW;
    }
    return resident->images[z][x];
}
