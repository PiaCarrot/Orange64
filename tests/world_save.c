// Exercise the cartridge format beyond the maps currently linked into the ROM.
// Only the district event masks are synthetic. Use the real private codecs.
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include "../src/save.c"

_Static_assert(FIELD_AREA_LIMIT==251 && FIELD_DISTRICT_LIMIT==128 &&
               CH_LEGACY_ORDINARY==68 && CH_ORDINARY_CAPACITY==516,"v8 field limits");
_Static_assert(offsetof(SavedWorld,visits)==8 && offsetof(SavedWorld,stored)==32 &&
               offsetof(SavedWorld,wins)==896 && sizeof(SavedWorld)==952,"v8 offsets");

uint64_t shore_allowed(int district) {
    assert(district>=ISLAND_DISTRICTS && district<FIELD_DISTRICT_LIMIT);
    return district==20?UINT64_C(0x80000000000000ff):UINT64_MAX;
}

static void visit_boundaries(void) {
    FieldVisits full={0};
    assert(visits_fit(&full,0) && !visits_fit(&full,252) && !visits_fit(&full,UINT_MAX));
    for(unsigned i=0;i<FIELD_AREA_LIMIT;i++) {
        FieldVisits one={0};
        field_visit(&one,i);
        field_visit(&one,i);
        assert(field_visited(&one,i) && !visits_fit(&one,i) && visits_fit(&one,i+1));
        for(unsigned j=0;j<VISIT_WORDS;j++)
            assert(one.word[j]==(j==i/64?UINT64_C(1)<<(i%64):0));
        field_forget(&one,i);
        assert(visits_fit(&one,0));
        field_visit(&full,i);
    }
    assert(full.word[0]==UINT64_MAX && full.word[1]==UINT64_MAX && full.word[2]==UINT64_MAX);
    assert(full.word[3]==(UINT64_C(1)<<59)-1 && visits_fit(&full,251));
    // Fly-only stops, open sea and a negative sentinel cannot alias a visit.
    FieldVisits before=full;
    for(unsigned i=251;i<=255;i++) {
        field_visit(&full,i);
        assert(!field_visited(&full,i) && !memcmp(&full,&before,sizeof(full)));
        field_forget(&full,i);
        FieldVisits invalid=full;
        invalid.word[3]|=UINT64_C(1)<<(i-192);
        assert(!visits_fit(&invalid,251));
    }
    field_visit(&full,UINT_MAX);
    field_forget(&full,UINT_MAX);
    assert(!field_visited(&full,UINT_MAX) && !memcmp(&full,&before,sizeof(full)));
    for(unsigned n=251;n;n--) {
        assert(visits_fit(&full,n) && !visits_fit(&full,n-1));
        field_forget(&full,n-1);
    }
    assert(visits_fit(&full,0));
}

static void counts(void) {
    SavedWorld w={.areas=ISLAND_AREAS,.districts=ISLAND_DISTRICTS,.rooms=ISLAND_ROOMS};
    put16(w.trainers,CH_LEGACY_ORDINARY);
    assert(world_limits(&w)==SAVE_VALID);
    // Within hardware limits, newer catalogs must be protected rather than
    // treated as corrupt by a build containing fewer maps or trainers.
    struct {uint8_t *byte;unsigned current,limit;} fields[]={
        {&w.areas,AREAS,251},{&w.districts,DISTRICTS,128},{&w.rooms,ROOM_COUNT,255}
    };
    for(unsigned i=0;i<sizeof(fields)/sizeof(*fields);i++) {
        uint8_t *p=fields[i].byte;
        unsigned low=*p,active=fields[i].current,high=fields[i].limit;
        for(unsigned n=0;n<=UINT8_MAX;n++) {
            *p=n;
            SaveResult expected=n<low || n>high?SAVE_DAMAGED:n>active?SAVE_INCOMPATIBLE:SAVE_VALID;
            assert(world_limits(&w)==expected);
        }
        *p=low;
    }
    for(unsigned n=67;n<=517;n++) {
        put16(w.trainers,n);
        SaveResult expected=n<68 || n>516?SAVE_DAMAGED:n>CH_ORDINARY?SAVE_INCOMPATIBLE:SAVE_VALID;
        assert(world_limits(&w)==expected);
        if(n<68 || n>516)continue;
        // Include partial bytes as well as the last bit of the final byte.
        assert(world_flags(&w));
        if(n<516) {
            unsigned bit=n-68;
            w.wins[bit/8]|=1u<<(bit%8);
            assert(!world_flags(&w));
        }
    }
    for(unsigned i=0;i<sizeof(w.wins);i++)assert(w.wins[i]==255);
}

static void round_trip(void) {
    static Adventure a;
    static Game g;
    static SaveImage im;
    uint64_t masks[FIELD_DISTRICT_LIMIT];
    a.mode=PLAY_FIELD;
    g.dig_warp=(3<<8)|50;
    g.found=255;
    assert(!needs_world(&a,&g));
    pack_islands(&im.islands,&a,&g,true,true,false);
    put16(im.end.version,WARDROBE_FORMAT);
    im.data.found=255;
    im.world.found_hi=1;
    assert(loaded_finds(&im)==255 && im.islands.local==0xf2 && loaded_dig(&im)==g.dig_warp);
    g.found=256;
    assert(needs_world(&a,&g));
    g.found=0;
    g.dig_warp=(4<<8)|50;
    assert(needs_world(&a,&g));
    // 51..63 still fit six bits, but are outside the legacy catalog.
    for(unsigned area=51;area<=64;area++) {
        g.dig_warp=(1<<8)|area;
        assert(needs_world(&a,&g));
    }
    g.dig_warp=0;
    field_visit(&g.visited,250);
    assert(needs_world(&a,&g));
    field_forget(&g.visited,250);
    assert(!needs_world(&a,&g));
    assert(challenger_extra_mark(&a.islands,69));
    assert(needs_world(&a,&g));
    assert(challenger_extra_mark(&a.islands,516));
    assert(!challenger_extra_mark(&a.islands,68) && !challenger_extra_mark(&a.islands,517));

    const uint8_t ids[]={0,15,16,31,32,63,64,65,127,128,130,191,192,250};
    for(unsigned i=0;i<sizeof(ids);i++)field_visit(&g.visited,ids[i]);
    for(unsigned i=0;i<FIELD_DISTRICT_LIMIT;i++)masks[i]=(UINT64_C(1)<<63)|i;
    memcpy(g.stored,masks,sizeof(g.stored));
    g.district=127;
    g.dig_warp=0xfffa; // Door 255, area 250.
    g.found=0x12bd;
    im.data.found=g.found;
    put16(im.end.version,WORLD_FORMAT);
    pack_islands(&im.islands,&a,&g,true,true,true);
    SavedWorld *w=&im.world;
    memset(w,0xa5,sizeof(*w));
    pack_world(w,&g.visited,masks,a.islands.wins_extra,251,128,255,516,g.found,g.dig_warp);
    const uint8_t header[]={251,128,255,0x12,2,4,255,250};
    assert(!memcmp(w,header,sizeof(header)) && !im.islands.local && im.islands.district==127);
    assert(loaded_dig(&im)==0xfffa && loaded_finds(&im)==0x12bd);
    assert(world_flags(w));
    assert(u16(im.islands.visited)==0x8001 && u16(im.islands.visited_hi)==0x8001);
    assert(u32(im.islands.visits)==UINT32_C(0x80000001));
    FieldVisits copy={{UINT64_C(0x8000000180018001),UINT64_MAX,UINT64_MAX,UINT64_MAX}};
    restore_visits(&copy,w);
    assert(!memcmp(&copy,&g.visited,sizeof(copy)));
    assert(w->visits[0][0]==0x80 && w->visits[0][7]==3);
    assert(w->visits[1][0]==0x80 && w->visits[1][7]==5);
    assert(w->visits[2][0]==4 && w->visits[2][7]==1);
    for(unsigned i=0;i<FIELD_DISTRICT_LIMIT;i++) {
        const uint8_t *bits=i<10?im.islands.stored[i]:i<20?im.islands.outer[i-10]:w->stored[i-20];
        assert(u64(bits)==masks[i]);
    }
    assert(w->stored[107][0]==0x80 && w->stored[107][7]==127);
    assert(w->wins[0]==1 && w->wins[55]==0x80);
    Islands decoded={0};
    memcpy(decoded.wins_extra,w->wins,sizeof(w->wins));
    for(unsigned i=69;i<=516;i++)assert(challenger_extra_won(&decoded,i)==(i==69 || i==516));
    w->districts=127;
    assert(!world_flags(w));
    w->districts=128;
    w->stored[0][6]|=1; // This event does not exist in the synthetic district 20.
    assert(!world_flags(w));
    pack_world(w,&g.visited,masks,a.islands.wins_extra,251,21,255,516,0,0);
    assert(world_flags(w) && u64(w->stored[0])==masks[20]);
    for(unsigned i=1;i<108;i++)assert(!u64(w->stored[i]));
}

static void page_order(void) {
    enum { PAGES=SAVE_SECTOR/SAVE_PAGE, COMMIT=SAVE_COMMIT/SAVE_PAGE };
    for(unsigned off=0;off<SAVE_STORAGE;off+=SAVE_SECTOR) {
        bool seen[PAGES]={0},control=off%SAVE_BANK==0;
        for(unsigned step=0;step<PAGES;step++) {
            unsigned page=save_page_index(off,step);
            assert(page<PAGES && !seen[page]);
            seen[page]=true;
            if(control)assert((page==COMMIT)==(step==PAGES-1));
            else assert(page==step);
        }
        for(unsigned i=0;i<PAGES;i++)assert(seen[i]);
    }
}

// Preserve the order of every existing field bit and district mask even
// when several maps have an identical GBC name, label or room layout.
static void old_slots(void) {
    const int areas[] = {
        VALENCIA, ROUTE, NORTH, HANGAR, TANGELO, ROUTE50, ROUTE51, JUNGLE,
        ROUTE52, MIKAN, RANCH, THICKET, ALTERING_CAVE, ROUTE53, ROUTE54,
        MANDARIN, ROUTE68_SOUTH, MILLSWEET, SUNBURST, CRYSTAL_1F, CRYSTAL_B1F,
        CRYSTAL_GATE, CRYSTAL_B2F, CRYSTAL_TREASURE, ROUTE55, ROUTE55_COVE,
        PINKAN, ROUTE56_WEST, FUKUHARA, ROUTE56_EAST, KINNOW, ROUTE57, OVALE,
        GRAPEFRUITS, ROUTE58, ROUTE58_EAST, NAVEL, ROUTE59, MORO, FUKUHARA_1F,
        FUKUHARA_TUNNEL, FUKUHARA_2F, FUKUHARA_B1F, FUKUHARA_B2F, FUKUHARA_B3F,
        FUKUHARA_PAST, FUKUHARA_2F_PAST, NAVEL_1F, NAVEL_2F, NAVEL_B1F, NAVEL_GYM
    };
    const int districts[] = {
        DIST_VALENCIA, DIST_TANGELO, DIST_JUNGLE, DIST_MIKAN, DIST_THICKET,
        DIST_CAVE, DIST_SUNBURST, DIST_MANDARIN, DIST_CRYSTAL, DIST_PINKAN,
        DIST_FUKUHARA, DIST_KINNOW, DIST_ROUTE57, DIST_GRAPEFRUITS, DIST_NAVEL,
        DIST_MORO, DIST_FUKUHARA_CAVE, DIST_FUKUHARA_PAST, DIST_MT_NAVEL, DIST_NAVEL_GYM
    };
    for(unsigned i=0;i<sizeof(areas)/sizeof(*areas);i++)assert(areas[i]==(int)i);
    for(unsigned i=0;i<sizeof(districts)/sizeof(*districts);i++)assert(districts[i]==(int)i);
}

int main(void) {
    old_slots();
    visit_boundaries();
    counts();
    round_trip();
    page_order();
    puts("v8 world save verified: 251 areas, 128 districts, 516 trainer slots, Dig and FlashRAM order");
    return 0;
}
