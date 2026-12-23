#include "save.h"
#include "challengers.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t flash[SAVE_STORAGE],backup[SAVE_STORAGE];
static int allowance=-1,writes;
static bool bad_read,bad_write;
static int fail_after_program,fail_reads;

static bool read_flash(void *dst,unsigned off,unsigned n) {
    assert(!(off&1) && off+n<=sizeof(flash));
    if(bad_read)return false;
    if(fail_reads) {fail_reads--;return false;}
    memcpy(dst,flash+off,n);
    return true;
}
static bool write_flash(const void *src,unsigned off) {
    assert(!(off%SAVE_SECTOR) && off+SAVE_SECTOR<=sizeof(flash));
    ++writes;
    memset(flash+off,255,SAVE_SECTOR);
    unsigned n=SAVE_SECTOR;
    if(allowance>=0) {
        if((unsigned)allowance<n)n=allowance;
        allowance-=(int)n;
    }
    memcpy(flash+off,src,n);
    if(bad_write)flash[off]^=32;
    if(fail_after_program && off%SAVE_BANK==0) {
        fail_reads=fail_after_program;
        fail_after_program=0;
    }
    return n==SAVE_SECTOR;
}
static const SaveDevice dev={read_flash,write_flash};
static Game g;
static Adventure a;
static uint8_t meta[BOX_METADATA_SIZE],db[BOX_DATABASE_SIZE];
static uint8_t check_meta[BOX_METADATA_SIZE],check_db[BOX_DATABASE_SIZE];
static const int64_t stamp=1800000000;

static void new_game(void) {
    adventure_free(&a);
    field_reset(&g);
    adventure_init(&a,&g,1234);
}
static void full_game(void) {
    new_game();
    adventure_quick(&a,&g);
    strcpy(a.name,"Ashling");
    a.mega=a.cross=a.exp_share=true;
    a.story.downstairs=a.story.wingull=true;
    a.played=137*3600+1234;
    a.steps=1.375f;a.care=(CareState){245,3,171};a.lure=99;a.repel=44;a.chain=5;
    a.unclaimed[0]=BAG_ORAN_BERRY;a.unclaimed_count=1;
    a.rewards=(Rewards){2345666,4321092,899,4,0x18};
    a.doll=BD_EEVEE_PARTNER;
    for(unsigned i=1;i<=BD_NUM_POKEMON;i++)dex_see(&a.book,i,i%3==0);
    PartyMon m;
    for(int i=0;i<5;i++) {
        assert(party_generate(&m,i==2?BD_TOGEPI:BD_GARDEVOIR,i==2?CARE_EGG_LEVEL:33+i,10+i));
        party_set_item(&m,BAG_ORAN_BERRY);
        party_owner(&m,a.name,a.trainer,true,1,2);
        if(i==2)assert(care_make_egg(&m,false));
        assert(party_add(&a.party,&m));
    }
    a.party.slot[0].bytes[PM_HP+1]=1;
    a.party.slot[0].bytes[PM_POKERUS]=0xb3;
    assert(bag_add(&a.bag,BAG_TM_FALSE_SWIPE,4));
    assert(bag_add(&a.bag,BAG_MEGA_CHARM,1));
    assert(bag_pc_add(&a.bag,BAG_ORAN_BERRY,13));
    for(unsigned i=0;i<BOX_CAPACITY*BOX_COUNT;i++) {
        assert(party_generate(&m,i%2?BD_SHINX:BD_BULBASAUR,5+i%91,4455+i));
        party_owner(&m,a.name,a.trainer,true,1,2);
        if(i%2)party_set_item(&m,BAG_ORAN_BERRY);
        if(i%7==0)m.bytes[PM_PERSONALITY]|=PARTY_SHINY;
        assert(boxes_store(&a.boxes,&m));
    }
    assert(!boxes_can_store(&a.boxes));
    a.boxes.active=28;
    assert(boxes_set_name(&a.boxes,28,"Island"));
    a.boxes.theme[29]=12;
    assert(boxes_export(&a.boxes,meta,sizeof(meta),db,sizeof(db)));
    field_arrive(&g,HANGAR);
    g.x+=.15f;g.z+=.875f;g.yaw=7.055f;g.tilt=.61f;g.distance=10;
    g.sailing=true;g.mute_music=true;g.shadows_taken=2;
    g.clock=(IslandClock){.source=86383,.weekday=5,.hardware=true};
    for(int i=0;i<spot_count;i++) {
        if(spots[i].type==TREE || spots[i].type==WHIRLPOOL || spots[i].type==BERRY) {
            g.taken|=UINT64_C(1)<<i;
            g.found+=spots[i].type==BERRY;
        }
    }
    field_restore_obstacles(&g);
    g.map=true;
}
static void test_empty_room(void) {
    memset(flash,255,sizeof(flash));
    SaveInfo info=save_probe(&dev);
    assert(info.status==SAVE_EMPTY && save_probe(NULL).status==SAVE_UNAVAILABLE);
    new_game();
    a.mode=PLAY_ROOM;
    a.story=(Story){.room=ROOM_HOME_2F,.hero={.x=3,.z=3}};
    g.clock=(IslandClock){.source=54321,.weekday=3,.offset=111};
    records_open(&a,&g);
    assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    assert(info.room==ROOM_HOME_2F && info.generation==1 && !info.count && writes==1);
    new_game();
    assert(save_resume(&dev,&info,&a,&g,stamp+235)==SAVE_VALID);
    assert(a.mode==PLAY_ROOM && a.story.room==ROOM_HOME_2F && a.story.hero.x==3);
    assert(!a.party.count && !a.starter && !a.mom && !a.story.wingull);
    assert(!g.clock.hardware && g.clock.weekday==3 && island_seconds(&g.clock)==54432);
    assert(a.pack.party==&a.party && a.pack.bag==&a.bag);
    a.story.room=ROOM_LAB;a.story.selecting=true;
    a.story.host=(StoryActor){.role=ACT_IVY,.x=11,.z=2,.dir=.33f};
    assert(save_store(&dev,&info,&a,&g,-1)==SAVE_VALID);
    new_game();
    assert(save_resume(&dev,&info,&a,&g,-1)==SAVE_VALID);
    assert(a.story.room==ROOM_LAB && a.story.selecting && a.story.host.role==ACT_IVY);
    assert(a.story.host.dir==.33f && g.cue==MUSIC_LAB);
}
static void test_full(void) {
    memset(flash,0,sizeof(flash));
    SaveInfo info=save_probe(&dev);
    assert(info.status==SAVE_EMPTY);
    full_game();
    Party party=a.party;
    Bag bag=a.bag;
    FieldDex book=a.book;
    Game world=g;
    uint32_t seed=a.seed;
    writes=0;
    assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    assert(writes==3 && info.status==SAVE_VALID && info.slot==0 && info.generation==1);
    assert(info.count==6 && info.caught==book.caught_count && info.trainer==a.trainer);
    assert(info.played==a.played && !strcmp(info.name,"Ashling") && info.quick && info.mega);
    new_game();
    g.clock=(IslandClock){.hardware=true,.source=18,.weekday=4};
    info=save_probe(&dev);
    assert(save_resume(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    assert(a.pack.party==&a.party && a.pack.bag==&a.bag);
    assert(!memcmp(&party,&a.party,sizeof(party)) && !memcmp(&bag,&a.bag,sizeof(bag)));
    assert(!memcmp(&book,&a.book,sizeof(book)) && !strcmp(a.name,"Ashling") && a.trainer==info.trainer);
    assert(a.seed==seed && a.mega && a.cross && a.exp_share && a.quick && a.prima);
    assert(a.rewards.money==2345666 && a.rewards.mom==4321092 && a.rewards.coins==899);
    assert(a.doll==BD_EEVEE_PARTNER && a.steps==1.375f && a.chain==5 && a.repel==44);
    assert(a.story.wingull && a.story.downstairs && a.care.steps==245 && a.unclaimed[0]==BAG_ORAN_BERRY);
    assert(a.boxes.active==28 && !boxes_can_store(&a.boxes));
    assert(boxes_export(&a.boxes,check_meta,sizeof(check_meta),check_db,sizeof(check_db)));
    assert(!memcmp(meta,check_meta,sizeof(meta)) && !memcmp(db,check_db,sizeof(db)));
    assert(g.taken==world.taken && g.found==world.found && g.shadows_taken==2);
    assert(!g.map && g.x==world.x && g.z==world.z && g.yaw==world.yaw && g.area==HANGAR);
    assert(g.sailing && g.mute_music && g.distance==10 && island_seconds(&g.clock)==86383);
    for(int i=0;i<spot_count;i++)if(spots[i].type==TREE || spots[i].type==WHIRLPOOL) {
        char t=tile(spots[i].x,spots[i].z);assert(t!='w' && t!='c');
    }
    assert(save_resume(&dev,&info,&a,&g,stamp-30)==SAVE_VALID);
    assert(g.clock.weekday==5 && a.rewards.fruit==0x18 && a.party.slot[0].bytes[PM_POKERUS]==0xb3);
    assert(save_resume(&dev,&info,&a,&g,stamp+19)==SAVE_VALID);
    assert(g.clock.weekday==6 && island_seconds(&g.clock)==2 && !a.rewards.fruit && !g.found);
    assert(a.party.slot[0].bytes[PM_POKERUS]==0xb2 && a.last_day==6);
    assert(save_resume(&dev,&info,&a,&g,stamp+DAY_SECONDS*7)==SAVE_VALID);
    assert(g.clock.weekday==5 && island_seconds(&g.clock)==86383 && !a.rewards.fruit);
    assert(a.party.slot[0].bytes[PM_POKERUS]==0xb0);
    a.played=999;
    assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    assert(writes==6 && info.generation==2 && info.slot==1);
    a.played++;
    assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    assert(writes==7 && info.generation==3 && info.slot==0);
}
static void test_interruption(void) {
    SaveInfo live=save_probe(&dev);
    assert(live.generation==3 && live.slot==0 && live.played==1000);
    memcpy(backup,flash,sizeof(flash));
    new_game();full_game();
    assert(boxes_move(&a.boxes,1,2,2,3)==BOX_OK);
    // Modify both the first and last database sectors. A slot swap
    // between boxes alone can leave the indexed data unchanged.
    assert(boxes_swap(&a.boxes,&a.party,0,0,0)==BOX_OK);
    assert(boxes_swap(&a.boxes,&a.party,1,29,19)==BOX_OK);
    assert(boxes_export(&a.boxes,check_meta,sizeof(check_meta),check_db,sizeof(check_db)));
    assert(memcmp(check_db,backup+SAVE_BANK+SAVE_SECTOR,SAVE_SECTOR));
    assert(memcmp(check_db+SAVE_SECTOR,backup+SAVE_BANK+2*SAVE_SECTOR,31200-SAVE_SECTOR));
    a.played=777;
    for(int cut=0;cut<=2*SAVE_SECTOR+SAVE_COMMIT;cut+=SAVE_PAGE) {
        memcpy(flash,backup,sizeof(flash));
        allowance=cut;
        assert(save_store(&dev,&live,&a,&g,stamp)==SAVE_FAILED);
        assert(!memcmp(backup,flash,SAVE_BANK));
        SaveInfo current=save_probe(&dev);
        assert(current.status==SAVE_VALID && current.generation==3 && current.played==1000);
    }
    // A partial signature can never authorize a read.
    memcpy(flash,backup,sizeof(flash));
    allowance=2*SAVE_SECTOR+SAVE_COMMIT+5;
    assert(save_store(&dev,&live,&a,&g,stamp)==SAVE_FAILED);
    assert(save_probe(&dev).generation==3);
    allowance=-1;
    memcpy(flash,backup,sizeof(flash));
    flash[SAVE_BANK+SAVE_SECTOR+7]^=1;
    SaveInfo primary=save_probe(&dev);
    assert(primary.status==SAVE_VALID && primary.generation==3 && !primary.recovered);
    memcpy(flash,backup,sizeof(flash));
    bad_read=true;
    assert(save_store(&dev,&live,&a,&g,stamp)==SAVE_UNAVAILABLE);
    assert(save_resume(&dev,&live,&a,&g,stamp)==SAVE_UNAVAILABLE);
    assert(!memcmp(backup,flash,sizeof(flash)) && a.played==777);
    bad_read=false;bad_write=true;
    assert(save_store(&dev,&live,&a,&g,stamp)==SAVE_FAILED);
    bad_write=false;
    for(int j=0;j<4;j++) {
        memcpy(flash,backup,sizeof(flash));
        unsigned at[]={12,SAVE_COMMIT+12,SAVE_SECTOR+257,2*SAVE_SECTOR+1219};
        flash[at[j]]^=32;
        assert(save_resume(&dev,&live,&a,&g,stamp)==SAVE_DAMAGED && a.played==777);
        SaveInfo other=save_probe(&dev);
        assert(other.status==SAVE_VALID && other.recovered && other.generation==2 && other.played==999);
        assert(save_store(&dev,&live,&a,&g,stamp)==SAVE_FAILED);
        assert(save_resume(&dev,&other,&a,&g,stamp)==SAVE_VALID && a.played==999);
        a.played=777;
    }
    memcpy(flash,backup,sizeof(flash));
    flash[SAVE_COMMIT+9]=2;
    SaveInfo old=save_probe(&dev);
    assert(old.status==SAVE_VALID && old.protected && old.generation==2);
    assert(save_store(&dev,&old,&a,&g,stamp)==SAVE_INCOMPATIBLE);
    flash[SAVE_BANK+SAVE_COMMIT+9]=2;
    assert(save_probe(&dev).status==SAVE_INCOMPATIBLE);
    memcpy(flash,backup,sizeof(flash));
    flash[0]^=1;flash[SAVE_BANK]^=1;
    assert(save_probe(&dev).status==SAVE_DAMAGED);
    a.practice.active=true;
    assert(save_store(&dev,&live,&a,&g,stamp)==SAVE_UNSAFE);
    a.practice.active=false;a.mode=PLAY_BATTLE;
    assert(!save_allowed(&a,&g));
    a.mode=PLAY_ROOM;a.story.chair.state=SEAT_ENTER;
    assert(!save_allowed(&a,&g));
}
static bool key(SaveMenu *menu,Controls input) {
    return save_input(menu,&dev,&a,&g,input,1.f/30,stamp);
}

static void test_controls(void) {
    memset(flash,255,sizeof(flash));
    new_game();
    SaveMenu menu={.info=save_probe(&dev)};
    Controls L={.hour_step=-1},ok={.action=true},back={.cancel=true},down={.up=-1};
    g.map=true;
    assert(key(&menu,L) && menu.page==SAVE_ASK && menu.choice);
    assert(key(&menu,back) && !menu.page && save_probe(&dev).status==SAVE_EMPTY);
    assert(key(&menu,L) && key(&menu,ok) && menu.page==SAVE_WRITING);
    assert(save_probe(&dev).status==SAVE_EMPTY);
    assert(key(&menu,back) && menu.page==SAVE_REPORT && menu.linked);
    assert(key(&menu,ok) && menu.info.generation==1);
    new_game();story_open(&a,&g);
    assert(key(&menu,down) && menu.fresh);
    assert(!key(&menu,ok) && !menu.linked);
    a.mode=PLAY_FIELD;g.map=true;a.played=100;
    assert(key(&menu,L) && key(&menu,ok) && menu.page==SAVE_OVERWRITE && !menu.choice);
    assert(key(&menu,ok) && !menu.page && save_probe(&dev).generation==1);
    assert(key(&menu,L) && key(&menu,ok) && key(&menu,down) && key(&menu,ok));
    assert(menu.page==SAVE_WRITING && key(&menu,ok) && menu.info.generation==2);
    assert(key(&menu,ok) && !menu.page);
    new_game();story_open(&a,&g);
    assert(!key(&menu,(Controls){.reset=true}));
    adventure_quick(&a,&g);g.map=true;
    assert(key(&menu,L) && menu.page==SAVE_REPORT && key(&menu,back));
    assert(save_probe(&dev).generation==2);
    new_game();story_open(&a,&g);
    assert(key(&menu,ok) && menu.resumed && menu.linked);
    assert(!a.quick && a.mode==PLAY_FIELD && a.played==100);
    a.mode=PLAY_ROOM;a.story.room=ROOM_HOME_2F;
    records_open(&a,&g);
    assert(key(&menu,L) && key(&menu,ok) && menu.page==SAVE_WRITING);
    assert(key(&menu,ok) && menu.info.room==ROOM_HOME_2F && menu.info.generation==3);
}

static void test_verify_retry(void) {
    memset(flash,255,sizeof(flash));
    new_game();
    g.map=true;writes=0;
    SaveMenu menu={.info=save_probe(&dev)};
    Controls L={.hour_step=-1},ok={.action=true},back={.cancel=true},down={.up=-1};
    // One transient read error after programming. Rescue by reading the
    // checksum again. Neither attempt may program the same sector twice.
    fail_after_program=1;
    assert(key(&menu,L) && key(&menu,ok) && key(&menu,ok));
    assert(menu.page==SAVE_REPORT && menu.linked && menu.info.generation==1 && writes==1);
    assert(key(&menu,back));
    // If verification stays unavailable the UI must not report success.
    a.played=101;
    fail_after_program=4;
    assert(key(&menu,L) && key(&menu,ok) && key(&menu,ok));
    assert(menu.retry && menu.page==SAVE_REPORT && menu.info.generation==1 && writes==2);
    assert(g.sfx!=SFX_SAVE && key(&menu,back));
    assert(key(&menu,L) && menu.page==SAVE_REPORT && menu.retry && key(&menu,back));
    // On repair the new file is real. Cancel is the default when asked
    // whether to replace it. An explicit subsequent save must work.
    fail_reads=0;
    assert(key(&menu,L) && !menu.retry && !menu.linked && menu.info.generation==2);
    assert(key(&menu,ok) && menu.page==SAVE_OVERWRITE && !menu.choice);
    assert(key(&menu,ok) && writes==2 && !menu.page);
    assert(key(&menu,L) && key(&menu,ok) && key(&menu,down) && key(&menu,ok));
    assert(menu.page==SAVE_WRITING && key(&menu,ok));
    assert(menu.info.generation==3 && menu.linked && writes==3);
}

enum { V1_BODY=4198, V2_BODY=4266, AREA=79, POSITION=86, TAKEN=118, HERO=126 };
static unsigned get16(const uint8_t *p) {return (p[0]<<8)|p[1];}
static void put32(uint8_t *p,uint32_t n) {
    p[0]=n>>24;p[1]=n>>16;p[2]=n>>8;p[3]=n;
}
static void put_position(uint8_t *p,float f) {
    uint32_t u;
    memcpy(&u,&f,4);put32(p,u);
}
// Independently re-sign invalid test records to exercise decoding after
// verification. The CRC alone cannot guarantee a valid map or script.
static uint32_t crc32(uint32_t crc,const uint8_t *p,unsigned n) {
    while(n--) {
        crc^=*p++;
        for(int i=0;i<8;i++)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
    }
    return crc;
}
static SaveInfo sign_again(SaveInfo info) {
    uint8_t *base=flash+info.slot*SAVE_BANK,*e=base+SAVE_COMMIT;
    uint32_t crc=crc32(UINT32_MAX,e,18);
    crc=crc32(crc,base,get16(e+10));
    info.checksum=~crc32(crc,base+SAVE_SECTOR,get16(e+16));
    put32(e+18,info.checksum);
    return info;
}
static void arrival(int area) {
    field_arrive(&g,area);
    g.crossing=false; // Main finishes the travel screen before accepting input.
    assert(g.district==shores[area].district && field_district==g.district);
    assert(!solid(tile(g.x,g.z)) && area_at(g.x,g.z)==area);
}
static void progress(void) {
    a.islands=(Islands){.flags=IS_FLAGS_MAX,.wins=(1u<<CH_ORDINARY)-1,
        .cave_block=BAG_LOVELY_BLOCK,.held_block=BAG_CRUNCHYBLOCK,
        .marill=2,.center=ROOM_ROUTE_52_CENTER,.last_heal=ROOM_MIKAN_CENTER,.best=TRIAL_PERFECT};
    a.island_gifts=7;
    for(int i=0;i<AREAS;i++) {
        arrival(i);
        for(int j=0;j<spot_count;j++)
            if((spots[j].type>=SHELL && spots[j].type<=WHIRLPOOL) || spots[j].type==SMASH)
                g.taken|=UINT64_C(1)<<j;
        field_restore_obstacles(&g);
    }
    g.found=shore_total();
    assert(g.area==ALTERING_CAVE && g.found>spot_count);
    assert((g.taken&63)==63 && !(g.stored[g.district]&63));
    assert(g.visited==(1u<<AREAS)-1);
}
static SaveInfo upgraded(void) {
    memset(flash,255,sizeof(flash));
    SaveInfo info=save_probe(&dev);
    full_game();g.sailing=false;
    assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    assert(get16(flash+SAVE_COMMIT+8)==1 && get16(flash+SAVE_COMMIT+10)==V1_BODY);
    for(unsigned i=V1_BODY;i<SAVE_COMMIT;i++)assert(flash[i]==255);
    new_game();
    g.clock.hardware=true;
    assert(save_resume(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    assert(!a.island_gifts && !a.islands.flags && !a.islands.wins && !a.islands.cave_block);
    assert(!g.district && g.visited==((1u<<VALENCIA)|(1u<<HANGAR)));
    progress();
    assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
    const uint8_t *base=flash+SAVE_BANK;
    assert(info.generation==2 && info.slot==1);
    assert(get16(base+SAVE_COMMIT+8)==2 && get16(base+SAVE_COMMIT+10)==V2_BODY);
    for(unsigned i=V2_BODY;i<SAVE_COMMIT;i++)assert(base[i]==255);
    assert(!memcmp(base+V1_BODY-BOX_METADATA_SIZE,flash+V1_BODY-BOX_METADATA_SIZE,BOX_METADATA_SIZE));
    assert(!memcmp(base+SAVE_SECTOR,flash+SAVE_SECTOR,SAVE_BANK-SAVE_SECTOR));
    return info;
}
// Before leaving Valencia the option can be the only extended bit.
// Enabling it selects v2. Turning it back off still permits a v1 record.
static void test_challenge(void) {
    memset(flash,255,sizeof(flash));
    SaveInfo info=save_probe(&dev);
    new_game();adventure_quick(&a,&g);
    assert(!a.islands.flags && !g.challenge);
    for(int on=1;on>=0;on--) {
        records_open(&a,&g);
        records_update(&a,&g,(Controls){0},(MenuInput){.y=-1,.ok=true},1.f/30);
        uint32_t expected=on?IS_CHALLENGE_MODE:0;
        assert(a.islands.flags==expected && !g.challenge);
        assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
        assert(get16(flash+info.slot*SAVE_BANK+SAVE_COMMIT+8)==1u+(unsigned)on);
        new_game();info=save_probe(&dev);
        assert(save_resume(&dev,&info,&a,&g,stamp)==SAVE_VALID);
        assert(a.mode==PLAY_FIELD && a.islands.flags==expected && !g.challenge);
    }
}
static void test_islands(void) {
    SaveInfo info=upgraded();
    Game world=g;
    Islands islands=a.islands;
    new_game();
    g.clock=(IslandClock){.hardware=true,.source=7,.weekday=2};
    SaveInfo found=save_probe(&dev);
    assert(found.generation==2 && found.area==ALTERING_CAVE && found.checksum==info.checksum);
    assert(!field_district);
    assert(save_resume(&dev,&found,&a,&g,stamp)==SAVE_VALID);
    assert(a.mode==PLAY_FIELD && a.story.room==ROOM_OUTSIDE);
    assert(field_district==DIST_CAVE && g.district==world.district && g.area==ALTERING_CAVE);
    assert(g.x==world.x && g.z==world.z && !g.crossing && !solid(tile(g.x,g.z)));
    assert(!memcmp(&islands,&a.islands,sizeof(islands)) && a.island_gifts==7);
    assert(!memcmp(world.stored,g.stored,sizeof(g.stored)) && g.taken==world.taken);
    assert(g.visited==world.visited && g.found==world.found && g.found==shore_total());
    assert(a.boxes.active==28 && !boxes_can_store(&a.boxes));
    assert(boxes_export(&a.boxes,check_meta,sizeof(check_meta),check_db,sizeof(check_db)));
    assert(!memcmp(meta,check_meta,sizeof(meta)) && !memcmp(db,check_db,sizeof(db)));
    // A district switch resets the smashable rocks and restores the
    // correct tree and Whirlpool collisions even after loading in a cave.
    for(int i=0;i<AREAS;i++) {
        arrival(i);
        for(int j=0;j<spot_count;j++) {
            const Spot *p=spots+j;
            if(p->type==SMASH)assert(!collected(&g,j));
            if(p->type==TREE || p->type==WHIRLPOOL) {
                assert(collected(&g,j));
                assert(tile(p->x,p->z)!='c' && tile(p->x,p->z)!='w');
            }
        }
    }
    // RTC rollover must affect fruit and active Pokérus once. The cave,
    // gym, gifts and other permanent pickups must survive unchanged.
    assert(save_resume(&dev,&info,&a,&g,stamp+19)==SAVE_VALID);
    assert(g.clock.weekday==6 && island_seconds(&g.clock)==2);
    assert(!a.rewards.fruit && a.party.slot[0].bytes[PM_POKERUS]==0xb2);
    assert(!memcmp(&islands,&a.islands,sizeof(islands)) && a.island_gifts==7);
    int fruit=0;
    for(int i=0;i<DISTRICTS;i++) {
        uint64_t trees=shore_berries(i);
        assert(shore_objects(&g,i)==(shore_objects(&world,i)&~trees));
        while(trees) {trees&=trees-1;fruit++;}
    }
    assert(fruit>4 && g.found==world.found-fruit);
    assert(save_store(&dev,&info,&a,&g,stamp+19)==SAVE_VALID);
    assert(info.slot==0 && info.generation==3 && get16(flash+SAVE_COMMIT+8)==2);
    new_game();
    g.clock.hardware=true;
    assert(save_resume(&dev,&info,&a,&g,stamp+20)==SAVE_VALID);
    assert(a.party.slot[0].bytes[PM_POKERUS]==0xb2 && g.found==world.found-fruit);
    arrival(VALENCIA);
    assert(save_store(&dev,&info,&a,&g,stamp+20)==SAVE_VALID);
    assert(get16(flash+SAVE_BANK+SAVE_COMMIT+8)==2);
    new_game();
    assert(save_resume(&dev,&info,&a,&g,-1)==SAVE_VALID);
    assert(!g.district && a.islands.best==45 && a.islands.wins==(1u<<CH_ORDINARY)-1);
}

static void test_island_damage(void) {
    SaveInfo valid=upgraded();
    int wall_x=-1,wall_z=-1;
    const ShoreArea *cave=&shores[ALTERING_CAVE];
    for(int z=cave->z;wall_x<0 && z<cave->z+cave->d;z++)
        for(int x=cave->x;x<cave->x+cave->w;x++)
            if(solid(tile(x,z))) {wall_x=x;wall_z=z;break;}
    assert(wall_x>=0);
    uint8_t *base=flash+SAVE_BANK;
    memcpy(backup,flash,sizeof(flash));
    // Each byte of the new record participates in the checksum.
    for(int i=V1_BODY;i<V2_BODY;i++) {
        base[i]^=1;
        SaveInfo old=save_probe(&dev);
        assert(old.status==SAVE_VALID && old.generation==1 && old.recovered && !old.protected);
        base[i]^=1;
    }
    // Test truncation between body, extension and commit. The earlier
    // generation is never overwritten while the other is being prepared.
    for(int i=V1_BODY;i<=V2_BODY;i++) {
        memcpy(flash,backup,sizeof(flash));
        memset(base+i,255,SAVE_SECTOR-i);
        SaveInfo old=save_probe(&dev);
        assert(old.generation==1 && old.slot==0);
        assert(!memcmp(flash,backup,SAVE_BANK));
    }
    memcpy(flash,backup,sizeof(flash));base[SAVE_COMMIT+9]=3;
    SaveInfo legacy=save_probe(&dev);
    assert(legacy.generation==1 && legacy.protected);
    assert(save_store(&dev,&legacy,&a,&g,stamp)==SAVE_INCOMPATIBLE);
    // Deliberately retain the live 600-slot PC during failed restores.
    arrival(VALENCIA);
    a.played=293;
    g.taken=shore_berries(DIST_VALENCIA);
    field_restore_obstacles(&g);
    static Adventure active;
    static Game world;
    static uint8_t before[HEIGHT][WIDTH];
    FieldCell cells[256];
    memcpy(&world,&g,sizeof(g));memcpy(&active,&a,sizeof(a));
    memcpy(before,tiles,sizeof(before));memcpy(cells,field_cells,sizeof(cells));
    const Building *homes=buildings;
    const Spot *objects=spots;
    const ShoreEvent *events=shore_events;
    static const unsigned edits[][2]={
        {AREA,1},{TAKEN,128},{V1_BODY,64},{V1_BODY,128},{V1_BODY+4,128},{V1_BODY+8,1},{V1_BODY+10,1},
        {V1_BODY+12,1},{V1_BODY+13,128},{V1_BODY+14,128},{V1_BODY+15,128},
        {V1_BODY+16,8},{V1_BODY+17,1},{V1_BODY+18,16},{V1_BODY+18,128},
        {V1_BODY+20,128},{V1_BODY+60,128}
    };
    unsigned n=sizeof(edits)/sizeof(*edits);
    for(unsigned i=0;i<=n+1;i++) {
        memcpy(flash,backup,sizeof(flash));
        bool wall=i==n+1;
        if(i<n)base[edits[i][0]]^=edits[i][1];
        else if(!wall)put32(base+POSITION,0x7fc01234u);
        else {
            // Inside the bounds of the shared field grid but on an
            // impassable cave wall. Probing never needs to load a map.
            put_position(base+POSITION,wall_x+.5f);
            put_position(base+POSITION+4,wall_z+.5f);
        }
        SaveInfo bad=sign_again(valid);
        if(!wall)assert(save_probe(&dev).generation==1);
        SaveResult result=save_resume(&dev,&bad,&a,&g,stamp);
        if(result!=SAVE_DAMAGED)fprintf(stderr,"Invalid island case %u returned %d\n",i,result);
        assert(result==SAVE_DAMAGED);
        assert(!memcmp(&g,&world,sizeof(g)) && !memcmp(&a,&active,sizeof(a)));
        assert(!memcmp(before,tiles,sizeof(before)) && !memcmp(cells,field_cells,sizeof(cells)));
        assert(field_district==DIST_VALENCIA && homes==buildings && objects==spots && events==shore_events);
        assert(spot_count==shore_count(DIST_VALENCIA) && building_count==BUILDING_COUNT);
    }
    memcpy(flash,backup,sizeof(flash));
    assert(save_resume(&dev,&valid,&a,&g,stamp)==SAVE_VALID);
    assert(g.district==DIST_CAVE && field_district==DIST_CAVE && !boxes_can_store(&a.boxes));
}

static int outside(int room) {
    if(room<ROOM_POKECENTER_2F)return VALENCIA;
    switch(room) {
    case ROOM_HANGAR:return HANGAR;
    case ROOM_ROUTE_51_GATE:case ROOM_ROUTE_51_GATE_2F:return ROUTE51;
    case ROOM_JUNGLE_HOUSE:return JUNGLE;
    case ROOM_ROUTE_52_GATE:case ROOM_ROUTE_52_GATE_2F:case ROOM_ROUTE_52_CENTER:return ROUTE52;
    case ROOM_RANCH_HOUSE:case ROOM_RANCH_BARN:return RANCH;
    case ROOM_THICKET_HOUSE:case ROOM_CISSYS_HOUSE:return THICKET;
    default:return room>=ROOM_MIKAN_CENTER?MIKAN:TANGELO;
    }
}
static void enter_room(int room) {
    arrival(outside(room));
    a.mode=PLAY_ROOM;
    a.story=(Story){.room=room,.hero.dir=.883f,.host.sit=1};
    for(int z=indoor_height(room)-1;z>=0;z--)for(int x=0;x<indoor_width(room);x++) {
        if(indoor_collision(room,x,z)!=IN_FLOOR)continue;
        a.story.hero.x=x+.04f;a.story.hero.z=z;
        if(room>=ROOM_POKECENTER_2F)island_restore(&a,&g);
        return;
    }
    assert(!"No walkable room tile");
}
static void test_destinations(void) {
    memset(flash,255,sizeof(flash));
    SaveInfo info=save_probe(&dev);
    for(int i=0;i<AREAS;i++) {
        new_game();arrival(i);
        // A single delivered gift is enough to require the new format
        // even if Orange has already returned to the original islands.
        a.island_gifts=1;
        if(g.district==DIST_JUNGLE)a.islands.flags=IS_CROSS;
        island_flags(&a,&g);
        uint16_t visited=g.visited;
        uint64_t hidden=g.hidden;
        assert(save_store(&dev,&info,&a,&g,-1)==SAVE_VALID);
        assert(get16(flash+info.slot*SAVE_BANK+SAVE_COMMIT+8)==2);
        new_game();arrival(i==ALTERING_CAVE?MIKAN:ALTERING_CAVE);
        assert(save_resume(&dev,&info,&a,&g,stamp)==SAVE_VALID);
        assert(!a.islands.wins && a.island_gifts==1);
        assert(g.area==i && g.selection==i && g.visited==visited && g.hidden==hidden);
        assert(field_district==shores[i].district && g.district==field_district);
        assert(g.x==landing[i][0]+.5f && g.z==landing[i][1]+.5f);
        assert(a.last_area==i && !g.crossing && !solid(tile(g.x,g.z)));
    }
    for(int i=0;i<ROOM_COUNT;i++) {
        new_game();
        g.clock=(IslandClock){.source=12*3600,.weekday=2,.hardware=true};
        a.islands.center=ROOM_TANGELO_CENTER;
        a.islands.flags=IS_SENTA_LEFT|IS_ROCKETS|IS_TRACEY_CENTER|IS_NET;
        enter_room(i);
        Story old=a.story;
        if(i>=ROOM_POKECENTER_2F) {
            // Dynamic people are derived again, never frozen on disk.
            a.story.host.x=999;a.story.helper.role=ACT_COUNT;
        }
        records_open(&a,&g);
        assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
        assert(info.room==i && info.area==outside(i));
        new_game();
        g.clock.hardware=true;
        assert(save_resume(&dev,&info,&a,&g,stamp)==SAVE_VALID);
        assert(a.mode==PLAY_ROOM && a.story.room==i && g.area==outside(i));
        assert(a.story.hero.x==old.hero.x && a.story.hero.z==old.hero.z && a.story.hero.dir==old.hero.dir);
        assert(a.islands.center==ROOM_TANGELO_CENTER && (a.islands.flags&IS_NET));
        assert(a.story.host.x==old.host.x && a.story.helper.role==old.helper.role);
        assert(a.story.visitors==old.visitors && a.story.props==old.props);
        assert(!memcmp(a.story.source,old.source,sizeof(old.source)));
        assert(g.cue==island_interior_music(i,&g));
        if(i==ROOM_ROUTE_51_GATE) {
            assert(a.story.source[0]==1 && g.cue==MUSIC_EARLY_ORANGE_ROUTE);
            assert(save_resume(&dev,&info,&a,&g,stamp+10*3600)==SAVE_VALID);
            assert(a.story.source[0]==2 && g.cue==MUSIC_EARLY_ORANGE_ROUTE_NIGHT);
            assert(a.story.period==IW_NITE && island_seconds(&g.clock)==22*3600);
        }
        if(i==ROOM_MIKAN_GYM) {
            uint8_t *p=flash+info.slot*SAVE_BANK;
            put_position(p+HERO,0);put_position(p+HERO+4,0);
            SaveInfo bad=sign_again(info);
            assert(save_resume(&dev,&bad,&a,&g,stamp)==SAVE_DAMAGED);
            assert(a.story.hero.x==old.hero.x && a.story.hero.z==old.hero.z);
            put_position(p+HERO,old.hero.x);put_position(p+HERO+4,old.hero.z);
            assert(sign_again(info).checksum==info.checksum);
        }
    }
}

static void test_transient(void) {
    new_game();enter_room(ROOM_MIKAN_GYM);
    records_open(&a,&g);
    SaveMenu menu={.info=save_probe(&dev)};
    assert(save_allowed(&a,&g));
    Controls L={.hour_step=-1};
    int before=writes;
    a.trials.active=true;assert(!save_allowed(&a,&g) && !key(&menu,L));a.trials.active=false;
    a.trials.show_case=true;assert(!save_allowed(&a,&g) && !key(&menu,L));a.trials.show_case=false;
    a.mart.active=true;assert(!save_allowed(&a,&g) && !key(&menu,L));a.mart.active=false;
    a.story.jump=.6f;
    assert(save_store(&dev,&menu.info,&a,&g,stamp)==SAVE_UNSAFE);
    a.story.jump=0;
    a.story.hop_height=.8f;assert(!save_allowed(&a,&g));a.story.hop_height=0;
    a.story.wait=1;assert(!save_allowed(&a,&g));a.story.wait=0;
    a.story.script=14;assert(!save_allowed(&a,&g));a.story.script=0;
    a.story.talk_line=8;assert(!save_allowed(&a,&g));a.story.talk_line=0;
    a.challenger=CH_CISSY;assert(!save_allowed(&a,&g));a.challenger=0;
    g.crossing=true;assert(!save_allowed(&a,&g));g.crossing=false;
    assert(writes==before && save_allowed(&a,&g));
}

int main(int argc,char **argv) {
    start_game(&g);
    if(argc==2 && !strcmp(argv[1],"--full-fixture")) {
        memset(flash,255,sizeof(flash));
        SaveInfo info=save_probe(&dev);
        full_game();
        g.sailing=false;
        assert(save_store(&dev,&info,&a,&g,stamp)==SAVE_VALID);
        assert(fwrite(flash,1,sizeof(flash),stdout)==sizeof(flash));
        adventure_free(&a);
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--island-fixture")) {
        upgraded();
        assert(fwrite(flash,1,sizeof(flash),stdout)==sizeof(flash));
        adventure_free(&a);
        return 0;
    }
    assert(argc==1);
    test_empty_room();
    test_full();
    test_interruption();
    test_controls();
    test_verify_retry();
    test_challenge();
    test_islands();
    test_island_damage();
    test_destinations();
    test_transient();
    adventure_free(&a);
    printf("Cartridge saves: %u bytes maximum, v1/v2, 600 stored + 6 party, %d areas, %d rooms, RTC and recovery OK\n",
        save_payload_bytes(),AREAS,ROOM_COUNT);
    return 0;
}
