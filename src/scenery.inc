// Read the sea sectors, tree roots and sorted prop list for this district.
// The prop storage is still idle here, so borrow its beginning for the
// small directory instead of allocating a second persistent book of trees.
#include "packet_dma.h"
#include "prop_stream.h"
typedef struct { uint16_t details,list; } SceneryLengths;
typedef struct {
    SceneryIndex index;
    SceneryLengths stream[(DISTRICTS+3)&~3];
    uint32_t join,roots[2],reserved;
} DistrictDirectory;
typedef struct { unsigned at; SceneryLengths stream; } DistrictPacket;
static uint16_t prop_start[SCENERY_COUNT+1] __attribute__((aligned(16)));
static union {
    DistrictDirectory book;
    SceneryDetails info;
    Prop list[SCENERY_PROPS+4];
} scenery __attribute__((aligned(16)));
_Static_assert(sizeof(shoals)<=SCENERY_PROPS*2,"reef cache exceeds saved space");
_Static_assert(sizeof(SceneryDetails)+sizeof(prop_start)==5072 && sizeof(scenery)==19824,
               "sync IWO5 sizes in tools/field_packets.py");
_Static_assert(COLS==29 && ROWS==27 && sizeof(Prop)==6,"prop_stream.h layout");

static DistrictPacket district_packet(unsigned id,unsigned length) {
    const DistrictDirectory *book=&scenery.book;
    assert(id<DISTRICTS);
    DistrictPacket p={book->index.offset[id],book->stream[id]};
    unsigned span=((p.stream.details+15u)&~15u)+((p.stream.list+15u)&~15u);
    assert(!(p.at&15) && p.at>=sizeof(*book) && p.at<=length && span<=length-p.at);
    return p;
}

static void load_district_packet(pi_addr_t src,unsigned size,unsigned stored) {
    if(!size && !stored)return;
    if(!stored || stored>size || !packet_fetch(&scenery,sizeof(scenery),src,size,stored<size?stored:0))
        assertf(false,"Bad scenery packet %u/%u",stored,size);
}

static const SceneryDetails *district_details(pi_addr_t file,DistrictPacket p) {
    load_district_packet(file+p.at,sizeof(SceneryDetails)+sizeof(prop_start),p.stream.details);
    return &scenery.info;
}

// The two short root strips sit immediately after the directory. The first
// is visible from town, the second from the Route 54 side.
static void mandarin_scenery(pi_addr_t file,unsigned length) {
    const DistrictDirectory *book=&scenery.book;
    unsigned side=field_district==DIST_MANDARIN?0:1;
    assert(book->join==0x49574a31 && book->roots[0]<=512 && book->roots[1]<=512);
    unsigned n=book->roots[side],size=(4*n+15u)&~15u;
    unsigned at=sizeof(*book)+(side?((book->roots[0]*4+15u)&~15u):0);
    assert(at+size<=length && size<=sizeof(opposite_view.root));
    if(size)read_motion(opposite_view.root,file+at,size);
    opposite_view.row[ROWS]=n;
}
static void reset_border(void *room,unsigned bytes);
static void load_scenery(void) {
    pi_addr_t file=dfs_rom_addr("scenery.bin");
    int bytes=dfs_rom_size("scenery.bin");
    assert(file && bytes>=(int)sizeof(scenery.book));
    read_motion(&scenery.book,file,sizeof(scenery.book));
    assert(scenery.book.index.magic==SCENERY_PACKED && scenery.book.index.districts==DISTRICTS);
    DistrictPacket local=district_packet(field_district,bytes);
    if(mandarin_visible)mandarin_scenery(file,bytes);
    const SceneryDetails *info=district_details(file,local);
    assert(info->district==field_district && info->props<=SCENERY_PROPS &&
           info->palms<=PALMS && info->woods<=SCENERY_WOODS);
    memcpy(sea,info->sea,sizeof(sea));
    memset(shore_tag,0,sizeof(shore_tag));
    palm_count=palm_active=0;
    if(!outer_reef) {memset(shoals,0,sizeof(shoals));reef_tick=0;}
    memset(palm_cache,0,sizeof(palm_cache));
    memset(palms,0,sizeof(palms));
    if(banks_detail && !coast_palms)coast_palms=malloc(COAST_PALMS*sizeof(*coast_palms));
    if(coast_palms)memset(coast_palms,0,COAST_PALMS*sizeof(*coast_palms));
    for(unsigned i=0;i<info->palms;i++) {
        int x=info->coconuts[i].x,z=info->coconuts[i].z;
        plant_palm(x+.5f,trunk_y(info->coconuts[i]),z+.5f,seed(x-WEST,z),
                   grove_kind(info,SCENERY_WOODS+i));
    }
    if(field_district==DIST_KINNOW)
        for(unsigned i=0;i<sizeof(city_palms)/sizeof(*city_palms);i++) {
            int x=city_palms[i][0],z=city_palms[i][1];
            plant_palm(x,1.42f,z,seed(x-WEST,z),GROVE_PALM);
        }
    init_woods(info);
    group_bank();
    unsigned size=(info->props*sizeof(Prop)+15)&~15u;
    memcpy(prop_start,(const uint8_t *)&scenery+sizeof(*info),sizeof(prop_start));
    assert(prop_start[SCENERY_COUNT]==info->props);
    pi_addr_t props=file+local.at+((local.stream.details+15u)&~15u);
    if(!fetch_props(&scenery,sizeof(scenery),props,local.stream.list,prop_start))
        assertf(false,"Invalid props in district %u",field_district);
    memset(&mid_reef,0,sizeof(mid_reef));
    if(sizeof(scenery)-size>=REEF_STORAGE) {
        mid_reef.data=(unsigned char *)&scenery+size;
        size+=REEF_STORAGE;
    }
    reset_border((unsigned char *)&scenery+size,sizeof(scenery)-size);
}
