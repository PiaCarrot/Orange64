// End-to-end Transfer Pak fault tests. There is no filesystem or hardware I/O.
#define GBC_FIXTURE_ONLY
#include "gbc_cart.c"
#include "transfer.h"
#include <stdlib.h>

static Adventure a;
static Game g;
static SaveMenu menu;
static LinkReader reader;
static const int64_t stamp=1800000000;
static uint8_t flash[SAVE_STORAGE],gb[GBC_SRAM_SIZE],before[GBC_SRAM_SIZE],after[GBC_SRAM_SIZE];
static unsigned reads,writes,programs,cut_sram,cut_flash,cut_at,fail_read;
static bool connected,bad_pak,dead_flash,silence;
static const TransferPlan swap={.source=0,.from=0,.target=0,.to=0};
static const TransferPlan copy={.import=true,.source=0,.target=29};

static bool flash_read(void *out,unsigned off,unsigned bytes) {
    assert(off+bytes<=sizeof(flash));
    if(dead_flash)return false;
    memcpy(out,flash+off,bytes);
    return true;
}
static bool flash_write(const void *in,unsigned off) {
    assert(off%SAVE_SECTOR==0 && off+SAVE_SECTOR<=sizeof(flash));
    assert(!dead_flash);
    memset(flash+off,255,SAVE_SECTOR);
    if(++programs==cut_flash) {
        memcpy(flash+off,in,cut_at);
        dead_flash=true;
        return false;
    }
    memcpy(flash+off,in,SAVE_SECTOR);
    // Lose the acknowledgements for the journal and N64 commit page.
    return !silence || (off%SAVE_BANK==SAVE_SECTOR || off%SAVE_BANK==2*SAVE_SECTOR);
}
static const SaveDevice n64={flash_read,flash_write};

static bool power(unsigned port) {
    assert(port<=4 && !connected);
    return connected=!bad_pak;
}
static void off(void) {
    connected=false;
}
static bool read_pak(unsigned page,uint8_t *out) {
    assert(connected && page<GBC_PAGE_COUNT);
    if(++reads==fail_read)return false;
    memcpy(out,gb+page*GBC_PAGE_SIZE,GBC_PAGE_SIZE);
    return true;
}
static bool write_pak(unsigned page,const uint8_t *in) {
    assert(connected && page<GBC_PAGE_COUNT && gbc_page_order(page)<9);
    assert(save_link_state(&n64)==SAVE_LINK_PENDING);
    unsigned bytes=++writes==cut_sram?cut_at:GBC_PAGE_SIZE;
    memcpy(gb+page*GBC_PAGE_SIZE,in,bytes);
    return writes!=cut_sram;
}
static const char *reason(void) { return "Disconnected."; }
static const TransferDevice pak={power,read_pak,write_pak,off,reason};

static void reset_io(void) {
    transfer_close(&reader);
    assert(!connected);
    reads=writes=programs=cut_sram=cut_flash=cut_at=fail_read=0;
    dead_flash=bad_pak=silence=false;
}
static void init(void) {
    reset_io();
    memset(flash,255,sizeof(flash));
    gbc_test_fixture(gb);
    memcpy(before,gb,sizeof(gb));
    adventure_free(&a);
    field_reset(&g);
    adventure_init(&a,&g,1234);
    a.mode=PLAY_ROOM;
    a.story=(Story){.room=ROOM_HOME_2F,.hero={.x=3,.z=3}};
    g.clock=(IslandClock){.source=54321,.weekday=3,.offset=111};
    PartyMon m=member(BD_DRAGONITE,BD_LEFTOVERS);
    party_owner(&m,"Orange",a.trainer,true,1,3);
    party_set_nickname(&m,"Cloud");
    assert(boxes_store(&a.boxes,&m));
    dex_see(&a.book,BD_DRAGONITE,true);
    records_open(&a,&g);
    menu=(SaveMenu){.info=save_probe(&n64),.linked=true};
    assert(save_store(&n64,&menu.info,&a,&g,stamp)==SAVE_VALID);
    assert(menu.info.generation==1 && menu.info.slot==0);
    reset_io();
}
static LinkResult read_all(bool verify) {
    LinkResult result;
    do result=transfer_read(&reader,&pak,4,verify,47);while(result==LINK_BUSY);
    return result;
}
static void scan(void) {
    assert(read_all(false)==LINK_OK && !connected);
    assert(read_all(true)==LINK_OK && connected && reader.page==GBC_PAGE_COUNT);
}
static LinkResult commit(TransferPlan plan) {
    LinkResult result=transfer_commit(&reader,&pak,&n64,&menu,&a,&g,stamp,plan);
    transfer_close(&reader);
    return result;
}
static void reload(void) {
    adventure_free(&a);
    field_reset(&g);
    adventure_init(&a,&g,1234);
    menu.info=save_probe(&n64);
    assert(save_resume(&n64,&menu.info,&a,&g,stamp)==SAVE_VALID);
    records_open(&a,&g);
}
static void check(bool traded) {
    assert(!menu.info.protected);
    assert(!memcmp(gb,traded?after:before,sizeof(gb)));
    assert(menu.info.generation==(traded?2u:1u));
    assert(boxes_species(&a.boxes,0,0)==(traded?BD_LAPRAS:BD_DRAGONITE));
    assert(dex_registered(&a.book,BD_LAPRAS,true)==traded);
    GbcCart c;
    PartyMon out,received;
    assert(gbc_open(&c,gb,sizeof(gb))==GBC_OK && c.writable);
    assert(gbc_get(&c,0,0,&out)==GBC_OK);
    assert(boxes_get(&a.boxes,0,0,&received));
    assert(party_species(&out)==(traded?BD_DRAGONITE:BD_LAPRAS));
    assert(party_item(&out)==(traded?BD_LEFTOVERS:BD_ORAN_BERRY));
    assert(party_item(&received)==(traded?BD_ORAN_BERRY:BD_LEFTOVERS));
    assert(party_shiny(traded?&received:&out));
    char nick[PARTY_NAME_SIZE];
    party_name(traded?&received:&out,nick);
    assert(!strcmp(nick,"Sea Breeze"));
    party_name(traded?&out:&received,nick);
    assert(!strcmp(nick,"Cloud"));
    assert(save_link_state(&n64)==SAVE_EMPTY);
}

static void restart_and_resolve(void) {
    reset_io();
    reload();
    bool traded=menu.info.generation==2;
    if(save_link_state(&n64)==SAVE_LINK_PENDING) {
        // No normal save can advance a pending trade or erase its log.
        assert(save_store(&n64,&menu.info,&a,&g,stamp)==SAVE_LINK_PENDING);
        assert(!programs);
        scan();
        assert(transfer_recover(&reader,&pak,&n64,&menu.info)==(traded?LINK_FINISHED:LINK_UNDONE));
        assert(!connected);
    }
    check(traded);
    reload();
    check(traded);
}

static void test_import(void) {
    init();
    scan();
    assert(commit(copy)==LINK_SAVED);
    assert(writes==0 && !memcmp(before,gb,sizeof(gb)));
    reload();
    char name[BOX_NAME_SIZE];
    boxes_name(&a.boxes,29,name);
    assert(!strcmp(name,"Lagoon") && boxes_count(&a.boxes,29)==4);
    GbcCart c;
    assert(gbc_open(&c,gb,sizeof(gb))==GBC_OK);
    for(unsigned i=0;i<BOX_CAPACITY;i++) {
        PartyMon old,m;
        assert(boxes_species(&a.boxes,29,i)==gbc_slot_species(&c,0,i));
        if(!boxes_get(&a.boxes,29,i,&m))continue;
        assert(gbc_get(&c,0,i,&old)==GBC_OK && dex_registered(&a.book,party_species(&m),true));
        uint8_t b[52],v[52];
        assert(boxes_encode(b,&old) && boxes_encode(v,&m) && !memcmp(b,v,52));
    }
    assert(boxes_species(&a.boxes,0,0)==BD_DRAGONITE);
    scan();
    assert(commit(copy)==LINK_NOT_EMPTY);
    assert(writes==0 && !memcmp(before,gb,sizeof(gb)));
    scan();
    assert(commit((TransferPlan){.import=true,.source=29,.target=28})==LINK_SAVED);
    assert(boxes_species(&a.boxes,28,19)==BD_MOLTRES_GALAR);
    init();
    scan();
    cut_flash=1;cut_at=113;
    assert(commit(copy)==LINK_WRITE_FAILED);
    assert(!boxes_count(&a.boxes,29) && !dex_registered(&a.book,BD_LAPRAS,true));
    restart_and_resolve();
}

static void test_refusals(void) {
    init();
    bad_pak=true;
    assert(read_all(false)==LINK_READ_FAILED && !connected);
    reset_io();
    fail_read=123;
    assert(read_all(false)==LINK_READ_FAILED && !connected);
    assert(read_all(true)==LINK_INVALID);
    reset_io();
    assert(read_all(false)==LINK_OK);
    gb[0x4ff0]^=1;
    assert(read_all(true)==LINK_DIFFERENT && !connected);
    assert(commit(swap)==LINK_LOCKED && !writes && !programs);
    init();
    scan();
    menu.linked=false;
    assert(commit(swap)==LINK_LOCKED && !writes && !programs);
    menu.linked=true;
    scan();
    assert(commit((TransferPlan){.source=BOX_PARTY})==LINK_INVALID);
    scan();
    assert(transfer_commit(&reader,&pak,&n64,&menu,&a,&g,stamp,(TransferPlan){.to=19})==LINK_EMPTY);
    assert(!connected);
    gb[0x4ff0]^=1;
    assert(read_all(true)==LINK_DIFFERENT);
    gb[0x4ff0]^=1;
    scan();
    menu.info.checksum++;
    assert(commit(swap)==LINK_WRITE_FAILED && !writes && !programs);
    menu.info.checksum--;
    scan();
    flash[SAVE_LINK_LOG+321]=0;
    assert(commit(swap)==LINK_WRITE_FAILED && !writes && !programs);
    check(false);
    init();
    scan();
    cut_sram=2;cut_at=19;
    assert(commit(swap)==LINK_INTERRUPTED);
    reset_io();
    gb[0x4ff0]^=1;
    scan();
    assert(transfer_recover(&reader,&pak,&n64,&menu.info)==LINK_DIFFERENT && !writes && !programs);
    gb[0x4ff0]^=1;
    // The adjacent boxed monster shares a page with the edited pointer.
    gb[0x8001]^=0x40;
    scan();
    assert(transfer_recover(&reader,&pak,&n64,&menu.info)==LINK_DIFFERENT && !writes && !programs);
    gb[0x8001]^=0x40;
    flash[SAVE_LINK_LOG+51]^=1;
    scan();
    assert(transfer_recover(&reader,&pak,&n64,&menu.info)==LINK_CORRUPT && !writes && !programs);
    flash[SAVE_LINK_LOG+51]^=1;
    scan();
    menu.info.generation++;
    assert(transfer_recover(&reader,&pak,&n64,&menu.info)==LINK_RESTART && !writes && !programs);
    menu.info.generation--;
    scan();
    cut_sram=1;cut_at=3;
    assert(transfer_recover(&reader,&pak,&n64,&menu.info)==LINK_INTERRUPTED);
    restart_and_resolve();
}

static void test_faults(void) {
    init();
    scan();
    assert(commit(swap)==LINK_SAVED);
    unsigned n=writes,m=programs;
    assert(n>=4 && n<=GBC_MAX_DIRTY && m>=5);
    memcpy(after,gb,sizeof(after));
    check(true);
    restart_and_resolve();
    for(unsigned i=1;i<=n;i++)for(unsigned k=0;k<=GBC_PAGE_SIZE;k++) {
        init();
        scan();
        cut_sram=i;cut_at=k;
        assert(commit(swap)==LINK_INTERRUPTED && writes==i);
        restart_and_resolve();
    }
    for(unsigned i=1;i<=n*2;i++) {
        init();
        scan();
        fail_read=reads+i;
        assert(commit(swap)==LINK_INTERRUPTED);
        restart_and_resolve();
    }
    const unsigned boundaries[]={0,1,7,8,12,36,64,119,120,127,128,511,1200,
                                 SAVE_COMMIT-1,SAVE_COMMIT+8,SAVE_COMMIT+9,SAVE_COMMIT+10,
                                 SAVE_COMMIT+11,SAVE_COMMIT+22,SAVE_SECTOR};
    for(unsigned i=1;i<=m;i++)for(unsigned k=0;k<sizeof(boundaries)/sizeof(*boundaries);k++) {
        init();
        scan();
        cut_flash=i;cut_at=boundaries[k];
        LinkResult result=commit(swap);
        assert(result==LINK_INTERRUPTED || result==LINK_WRITE_FAILED);
        restart_and_resolve();
        if(i<=2) {
            scan();
            assert(commit(swap)==LINK_SAVED);
            check(true);
        } else {
            assert(save_store(&n64,&menu.info,&a,&g,stamp)==SAVE_VALID);
        }
    }
    init();
    scan();
    silence=true; // All bytes written despite a lost acknowledgement.
    assert(commit(swap)==LINK_SAVED);
    restart_and_resolve();
    printf("Trade passed. %u SRAM pages, %u FlashRAM writes, %u interruption cases.\n",
           n,m,(unsigned)(n*35+m*sizeof(boundaries)/sizeof(*boundaries)));
}

int main(void) {
    start_game(&g);
    test_faults();
    test_import();
    test_refusals();
    reset_io();
    adventure_free(&a);
    puts("Box imports, recovery, validation and read-only safeguards passed.");
    return 0;
}
