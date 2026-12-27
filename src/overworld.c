// The 4x4 wrapping tile window and separation of terrain detail from
// collisions follow Junkrunner64's overworld_load.c and overworld.h.
// Copyright (c) 2026 James Lambert, see Junkrunner64-LICENSE.md.
#include "overworld.h"
#include "field_tags.h"
#include "indoors.h"
#include "atlas_stream.h"
#include "collision_rows.h"
#include "shore_archive.h"
#include "mikan.h"
#include <libdragon.h>
#include <math.h>
#include <stdio.h>
#include <malloc.h>
#include <string.h>

enum { IMAGE_OFFSET=(512+COLS*ROWS*2+15)&~15 };
typedef struct {char magic[4];uint32_t count,check,rate;} PageHeader;
typedef struct {uint32_t offset,size;} PageEntry;
enum { DIRECTORY_OFFSET=sizeof(PageHeader)+sizeof(GroundBook) };
_Static_assert(DIRECTORY_OFFSET==4368,"IWG2 directory layout");
// Every page is independently addressable. Keep one four-by-four
// window per side of the two open sea crossings on expanded hardware.
// Only the original window is shared with rooms, actors and battle FX.
typedef struct {
    uint8_t images[WINDOW][WINDOW][GROUND_SECTOR];
    uint16_t terrain[24576/2];
    SectorTag tags[WINDOW][WINDOW];
    PageEntry directory[COLS*ROWS];
    FILE *stream;
    int pages;
    unsigned district;
    uint8_t *slots;
} __attribute__((aligned(16))) PageWindow;
// Allocate on world startup. On a base console the Expansion Pak notice
// needs its framebuffer before a single terrain page is requested.
static PageWindow *shared,*secondary,*resident,*neighbor;
// Without a second cache both shores share a single 4x4 ring of pages.
// Each shore has its own permutation of the physical slots. A second
// logical view costs 16 bytes instead of a second 258 KiB image store.
enum { SLOTS=WINDOW*WINDOW, ALL_SLOTS=(1u<<SLOTS)-1 };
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
static pi_addr_t horizon,archive,opposite,home_far;
static unsigned home_table,home_count;
static bool rooms_loaded;
static unsigned room_bank;
typedef struct {uint32_t meta,bytes,pages,horizon;} Territory;
static struct {uint32_t magic,count,swatches,pad;Territory entry[DISTRICTS];} regions __attribute__((aligned(16)));
_Static_assert((int)DISTRICTS<=SHORE_MAX_BANKS && sizeof(regions)==16*(1+DISTRICTS),
               "Terrain directory capacity");

static inline pi_addr_t shore_horizon(unsigned district) {
    return archive+shore_far_offset(DISTRICTS,regions.entry[district].horizon);
}

// Coarse and detailed fills are serialized. A far DMA overlaps only the
// generation of its vertices, so it can borrow the near decoder's plane.
static uint8_t plane[GROUND_PLANE] __attribute__((aligned(16)));
// Only these tags occupy additional storage. The four aligned samples sit
// above the shore plane and are evicted before a home sector uses the tail.
static GroundIndex far_index_cache;
static void fetch_far_offsets(uint8_t *dst,uint32_t address,unsigned size) {
    data_cache_hit_invalidate(dst,GROUND_INDEX_STRIDE);
    dma_read(dst,address,size);
}
static unsigned far_bytes;
static uint64_t queue_distant(unsigned district,unsigned page,pi_addr_t address,void *dst) {
    assert(!far_bytes && district<DISTRICTS && page && page<=COLS*ROWS);
    unsigned bytes=1024;
    const Territory *t=&regions.entry[district];
    if(shore_packed(DISTRICTS,district,regions.swatches,t->horizon)) {
        const PageWindow *w=resident->district==district?resident:
                           neighbor && neighbor->district==district?neighbor:NULL;
        unsigned start,end;
        if(w) {
            assert(page<=(unsigned)w->pages);
            unsigned end_of_table=t->bytes+(district?0:home_table);
            const uint16_t *offset=w->terrain+end_of_table/2-page;
            start=offset[0];end=offset[-1];
        } else {
            pi_addr_t index_end=district?archive+t->pages:home_far;
            const uint8_t *offset=ground_offset_pair(&far_index_cache,plane,index_end,
                district?t->bytes:home_table,page,fetch_far_offsets);
            assert(offset);
            start=ground_word(offset);end=ground_word(offset-2);
        }
        assert(end>start && end-start<=128);
        address+=8*start;
        bytes=8*(end-start);
        if(bytes<1024) {
            far_bytes=bytes;
            dst=plane;
        }
    } else address+=1024*(page-1);
    // A compact DMA ends inside the dedicated 16-byte-aligned plane. Its
    // length is a multiple of eight, so including the final cache line
    // still invalidates at most the first 1,024 bytes of that scratch.
    // A literal page fills the entire aligned FarMesh image as before.
    data_cache_hit_invalidate(dst,(bytes+15u)&~15u);
    return dma_read_async(dst,address,bytes);
}
uint64_t overworld_read_distant(unsigned district,unsigned page,void *dst) {
    assert(district<DISTRICTS);
    pi_addr_t address=district?shore_horizon(district):home_far;
    return queue_distant(district,page,address,dst);
}
uint64_t overworld_read_far(unsigned page,void *dst) {
    pi_addr_t address=horizon;
    unsigned district=resident->district;
    if(page>COLS*ROWS) {
        page-=COLS*ROWS;
        address=opposite;
        district^=1;
        assert(paired_shore(field_district) && page<=COLS*ROWS);
    } else assert(page && page<=(unsigned)resident->pages);
    return queue_distant(district,page,address,dst);
}
void overworld_finish_distant(uint64_t ticket,void *dst) {
    dma_wait_finished(ticket);
    if(!far_bytes)return;
    bool ok=ground_far_decode(plane,far_bytes,dst);
    assertf(ok,"Invalid material page (%u bytes)",far_bytes);
    far_bytes=0;
    if(!ok)memset(dst,0,1024);
    data_cache_hit_writeback(dst,1024);
}

// Save probing borrows a page for checksums before scene_init mounts
// DragonFS. The first borrower owns the allocation for this boot.
static void ensure_shared(void) {
    if(shared)return;
    shared=memalign(16,sizeof(*shared));
    assertf(shared,"Cannot allocate terrain cache");
    shared->stream=NULL;
    shared->slots=NULL;
    resident=shared;
}

static void mount_field(void) {
    static bool mounted;
    if(mounted)return;
    int status=dfs_init(DFS_DEFAULT_LOCATION);
    assertf(status==0,"Could not mount field DFS (%d)",status);
    mounted=true;
}

void overworld_collision(unsigned district,uint8_t grid[HEIGHT][WIDTH],
                         FieldCell *cells,unsigned *used) {
    static _Alignas(16) uint8_t book[ROW_HEADER];
    static pi_addr_t file;
    if(!file) {
        mount_field();
        file=dfs_rom_addr("collision.bin");
        int length=dfs_rom_size("collision.bin");
        assertf(file && length>=ROW_HEADER,"Missing district collision maps");
        read_motion(book,file,sizeof(book));
        assertf(collision_index(book,length),"Invalid collision directory");
    }
    bool ok=collision_fetch(book,file,district,grid,cells,used);
    assertf(ok,"Invalid collision rows for district %u",district);
}

void overworld_init(void) {
    mount_field();
    archive=dfs_rom_addr("shores.bin");
    int archive_bytes=dfs_rom_size("shores.bin");
    assert(archive && archive_bytes>=(int)sizeof(regions));
    data_cache_hit_invalidate(&regions,sizeof(regions));
    dma_read(&regions,archive,sizeof(regions));
    assert(regions.count==DISTRICTS && shore_archive_header(regions.magic,regions.count,
                                                            regions.swatches,regions.pad));
    for(unsigned d=0;d<DISTRICTS;d++) {
        const Territory *t=&regions.entry[d];
        unsigned end=d+1<DISTRICTS?regions.entry[d+1].meta:(unsigned)archive_bytes;
        assert(shore_archive_entry(DISTRICTS,d,t->meta,t->bytes,t->pages,t->horizon,end));
    }
    // Home has its own DFS file. Its reversed far table fits after the
    // height data in the existing window, with no permanent page buffer.
    pi_addr_t file=dfs_rom_addr("horizon.ci8");
    struct {uint32_t magic,count,table,length;} home __attribute__((aligned(16)));
    assert(file && dfs_rom_size("horizon.ci8")>=16);
    data_cache_hit_invalidate(&home,sizeof(home));
    dma_read(&home,file,sizeof(home));
    assert(home.magic==0x49574648 && home.count && home.count<=COLS*ROWS &&
           home.length==(unsigned)dfs_rom_size("horizon.ci8") && home.length>16+home.table);
    home_count=home.count;
    home_table=home.table;
    if(home_table) {
        assert(home_table==((4+2*(home_count+1)+15)&~15u) &&
               regions.entry[0].bytes+home_table<=sizeof(resident->terrain));
        if(DISTRICTS<=32)regions.swatches|=1u;
        else regions.entry[0].horizon=SHORE_FAR_TAG;
    } else assert(home.length==16+1024*home_count);
    home_far=file+16+home_table;
    ensure_shared();
    if(!secondary && get_memory_size()>=8*1024*1024) {
        secondary=memalign(16,sizeof(*secondary));
        if(secondary) {secondary->stream=NULL;secondary->slots=NULL;}
    }
    for(int i=0;i<SLOTS;i++)side_slots[0][i]=side_slots[1][i]=i;
    overworld_set_district(field_district);
}

static void open_window(PageWindow *w,unsigned district) {
    if(w->stream && w->district==district)return;
    ground_index_clear(&far_index_cache);
    const Territory *t=&regions.entry[district];
    assert(t->bytes>=IMAGE_OFFSET && t->bytes<=sizeof(w->terrain) && !(t->bytes&15));
    data_cache_hit_invalidate(w->terrain,t->bytes);
    dma_read(w->terrain,archive+t->meta,t->bytes);
    if(!district && home_table) {
        uint16_t *toc=w->terrain+t->bytes/2;
        data_cache_hit_invalidate(toc,home_table);
        dma_read(toc,home_far-home_table,home_table);
    }
    uint8_t *slots=(!secondary && district<=DIST_TANGELO)?side_slots[district]:NULL;
    if(!slots || !w->slots)memset(w->tags,0,sizeof(w->tags));
    w->slots=slots;
    FILE *stream=sector_stream(district);
    int err=fseek(stream,t->pages,SEEK_SET);
    assert(!err);
    PageHeader h;
    size_t read=fread(&h,sizeof(h),1,stream);
    assert(read==1 && !memcmp(h.magic,"IWG2",4) && h.count>0 && h.count<=COLS*ROWS &&
           h.rate==(unsigned)ground_rate(district));
    if(!district)assert(h.count==home_count);
    w->pages=(int)h.count;
    err=fseek(stream,t->pages+DIRECTORY_OFFSET,SEEK_SET);
    assert(!err);
    read=fread(w->directory,sizeof(*w->directory),h.count,stream);
    assert(read==h.count);
    for(int i=0;i<w->pages;i++)w->directory[i].offset+=t->pages;
    w->district=district;
    w->stream=stream;
}

static bool bamboo_bank(unsigned district) {
    return district==DIST_MIKAN || district==DIST_THICKET;
}

void overworld_set_district(unsigned district) {
    assert(district<regions.count);
    ground_index_clear(&far_index_cache);
    rooms_loaded=false;
    // A crossing changes which window is local. Keep the directory,
    // terrain and the 4x4 patch already visible on the far side.
    bool paired=secondary && paired_shore(district);
    bool ready=secondary && secondary->stream && secondary->district==district &&
               (eastern_shore(district) || bamboo_bank(district));
    resident=(paired && (district&1)) || ready?secondary:shared;
    neighbor=paired?(resident==secondary?shared:secondary):NULL;
    open_window(resident,district);
    if(neighbor)open_window(neighbor,district^1);
    horizon=district?shore_horizon(district):home_far;
    if(paired_shore(district))
        opposite=district==DIST_TANGELO?home_far:shore_horizon(district^1);
    assert(horizon);
    overworld_ground(false);
}

const uint16_t *overworld_pages(bool peer) {
    const PageWindow *w=peer?neighbor:resident;
    return w?w->terrain+256:NULL;
}
bool overworld_ground(bool peer) {
    const PageWindow *w=resident;
    if(peer) {
        if(!neighbor)return false;
        w=neighbor;
    }
    ground_init((const GroundMap *)((const uint8_t *)w->terrain+IMAGE_OFFSET),w->district);
    return true;
}

// At the Grapefruit straits three neighboring banks can be visible at
// once. Only the shore closest to the landing needs a second near window.
// Keep the other two on ordinary horizon pages. Called before submission.
bool overworld_focus(unsigned district) {
    assert(eastern_shore(district) && eastern_shore(field_district) && district!=field_district);
    if(!secondary)return false;
    neighbor=resident==secondary?shared:secondary;
    open_window(neighbor,district);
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
static void load_atlas(void *target,const char *file,unsigned first,unsigned count,unsigned stride) {
    pi_addr_t addr=dfs_rom_addr(file);
    int length=dfs_rom_size(file);
    unsigned bytes=count*stride;
    if(length<16 || !atlas_fetch(target,bytes+ATLAS_TAIL,addr,length,first,count,stride)) {
        assertf(false,"Invalid atlas %s",file);
        memset(target,0,bytes);
    }
    data_cache_hit_writeback(target,bytes);
}

void overworld_yambera_art(void *target,unsigned capacity) {
    assert(capacity>=65536+ATLAS_TAIL);
    if(capacity>=65536+ATLAS_TAIL)load_atlas(target,"yambera.atl",0,2,32768);
}

uint16_t *indoor_pages(void) {
    _Static_assert(INDOOR_BYTES+ATLAS_TAIL<=sizeof(shared->images[0][0]),"Indoor atlas slot");
    if(!rooms_loaded) {
        shared->tags[0][0]=0;
        load_atlas(shared->images,"indoors.atl",room_bank,1,INDOOR_BYTES);
        rooms_loaded=true;
    }
    return (uint16_t *)shared->images;
}

// In close-ups, one or two models occupy contiguous, 16-byte-aligned
// ranges *after* the indoor atlas. Retire only sectors overwritten by
// this particular mesh. Field actors still need the full 4x4 window.
void *overworld_borrow(int side,unsigned size) {
    // Two 37,152-byte rigs exceed the old 4.5-sector loan by 576 bytes.
    // Pack from the end so the FX bank starts in the unused 1,600 bytes
    // after the room palettes and texels. All four loans remain disjoint.
    enum { SLOT=sizeof(shared->images[0][0]), STAGE=sizeof(shared->images)-STAGE_LIMIT,
           MODELS=STAGE-2*STAGE_SIDE_BYTES, FX=MODELS-STAGE_FX_BYTES };
    _Static_assert(FX>=INDOOR_BYTES+ATLAS_TAIL,
                   "Battle buffers overlap the indoor atlas");
    _Static_assert(!((STAGE|MODELS|FX|STAGE_MODEL_BYTES)&15),"DMA alignment");
    if((unsigned)side>3 || size>(side==3?STAGE_FX_BYTES:
                                 side==2?STAGE_LIMIT:STAGE_SIDE_BYTES))return NULL;
    ensure_shared();
    unsigned first=side==3?FX:side==2?STAGE:MODELS+side*STAGE_SIDE_BYTES;
    for(unsigned i=first/SLOT;i<(first+size+SLOT-1)/SLOT;i++)
        shared->tags[i/WINDOW][i%WINDOW]=0;
    return (uint8_t *)shared->images+first;
}

// Give each open window its own codebook. The original two channels
// also prefetch into a single window by district parity on 4 MiB.
typedef struct {
    GroundBook book;
    uint8_t rows[256];
} GroundCache;
static const GroundCache *ground_book(FILE *stream,unsigned district) {
    static GroundCache books[2] __attribute__((aligned(16)));
    static unsigned loaded[2];
    unsigned slot=district&1;
    if(secondary && eastern_shore(district))
        slot=(district==resident->district)==(resident==secondary);
    GroundBook *book=&books[slot].book;
    if(loaded[slot]!=district+1) {
        loaded[slot]=0;
        unsigned pos=regions.entry[district].pages+sizeof(PageHeader);
        if(fseek(stream,pos,SEEK_SET) || fread(book,sizeof(*book),1,stream)!=1 ||
           !ground_book_valid(book))return NULL;
        ground_rows(book,books[slot].rows);
        loaded[slot]=district+1;
    }
    return &books[slot];
}

static void read_page(FILE *stream,unsigned district,unsigned offset,unsigned length,uint8_t *buf,int id) {
    assert(!far_bytes);
    const GroundCache *cache=ground_book(stream,district);
    unsigned rate=ground_rate(district);
    if(rate==GROUND_HOME)ground_index_clear(&far_index_cache);
    bool ok=cache && length<=GROUND_SECTOR && !fseek(stream,offset,SEEK_SET) &&
            fread(buf,1,length,stream)==length &&
            ground_decode_rows(&cache->book,buf,length,plane,rate,cache->rows);
    assertf(ok,"Bad sector %u/%d (%u bytes)",district,id,length);
    if(ok)ground_retile(plane,buf,rate);
    else memset(buf,0,GROUND_SECTOR);
    data_cache_hit_writeback(buf,GROUND_SECTOR);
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
    SectorTag key=sector_tag(w->district,id);
    if(w->tags[z][x]!=key) {
        if(!*budget)return NULL;
        --*budget;
        read_page(w->stream,w->district,w->directory[id-1].offset,w->directory[id-1].size,buf,id);
        w->tags[z][x]=key;
    }
    return buf;
}

uint8_t *overworld_peer_image(int u,int v,int id,int *budget) {
    if(!neighbor)return NULL;
    assert(neighbor->district==(field_district^1) || eastern_shore(field_district));
    return load_image(neighbor,u,v,id,budget);
}

// The spare window is idle on the bamboo path. Warm one destination page
// on frames that needed no local reads. Use the usual slot tags so rooms
// and battle models can still invalidate any part of the shared window.
static void bamboo_arrival(int left,float x,float z) {
    bool north=resident->district==DIST_MIKAN;
    if(fabsf(x-(north?CANE_NORTH_X:CANE_SOUTH_X))>5 ||
       fabsf(z-(north?CANE_NORTH_Z:CANE_SOUTH_Z))>8)return;
    PageWindow *w=resident==secondary?shared:secondary;
    open_window(w,north?DIST_THICKET:DIST_MIKAN);
    // Cover the four rows around the Thicket gate and the first four
    // on Mikan. The horizontal shift is an exact number of sectors.
    int top=north?CANE_SOUTH_Z/SECTOR-WINDOW/2-1:0;
    left+=(north?CANE_SHIFT_X:-CANE_SHIFT_X)/SECTOR;
    const uint16_t *index=w->terrain+256;
    int budget=1;
    for(int j=0;j<WINDOW;j++)for(int i=0;i<WINDOW;i++) {
        int u=left+i,v=top+j;
        if((unsigned)u>=COLS || (unsigned)v>=ROWS)continue;
        int id=index[v*COLS+u];
        if(id)load_image(w,u,v,id,&budget);
        if(!budget)return;
    }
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
    if(secondary && budget==SLOTS && bamboo_bank(resident->district)) {
        // Leave the first render after changing banks to the scenery.
        // camera() centers the window four units ahead of Orange. Undo
        // that offset for the gate test, keeping it for the page column.
        static unsigned last;
        if(last==resident->district)bamboo_arrival(bx,focus_x+sn*4,focus_z+cs*4);
        last=resident->district;
    }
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
        if(shared->tags[at/WINDOW][at%WINDOW]==sector_tag(side,id))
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
    unsigned offset=base+DIRECTORY_OFFSET+(key-1)*sizeof(entry);
    int err=fseek(stream,offset,SEEK_SET);
    assert(!err);
    size_t n=fread(&entry,sizeof(entry),1,stream);
    assert(n==1);
    read_page(stream,side,base+entry.offset,entry.size,shared->images[slot/WINDOW][slot%WINDOW],key);
    shared->tags[slot/WINDOW][slot%WINDOW]=sector_tag(side,key);
}

const Sector *overworld_sector(int i) {return &active[i];}
unsigned overworld_district(void) {return resident->district;}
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
