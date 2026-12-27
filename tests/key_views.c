// Field item screen behavior from engine/items/{berry_log,pokescan}.asm.
#include "adventure.h"
#include "deep.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fixture_cart.h"

static Adventure a;
static Game g;
static KeyViews *const v=&a.views;
static const float dt=1.0f/30.0f;

static const SaveDevice device={read_at,write_at};

static void reload_forms(unsigned format) {
    FieldDex old=a.book;
    SaveInfo info=save_probe(&device);
    assert(save_store(&device,&info,&a,&g,-1)==SAVE_VALID);
    const uint8_t *ver=cartridge+info.slot*SAVE_BANK+SAVE_COMMIT+8;
    assert(((unsigned)ver[0]<<8|ver[1])==format);
    adventure_free(&a);field_reset(&g);adventure_init(&a,&g,123);
    info=save_probe(&device);
    assert(save_resume(&device,&info,&a,&g,-1)==SAVE_VALID);
    assert(!memcmp(&old,&a.book,sizeof(old)));
}
static void regional_flags(void) {
    assert(!dex_needs_exact(&a.book));
    dex_see(&a.book,BD_BELLSPROUT_VALENCIA,false);
    assert(dex_needs_exact(&a.book));
    reload_forms(5);
    assert(!dex_registered(&a.book,BD_BELLSPROUT,false));
    assert(dex_known(&a.book,BD_BELLSPROUT,false));
    dex_see(&a.book,BD_BELLSPROUT,false);
    dex_see(&a.book,BD_BELLSPROUT_VALENCIA,true);
    assert(dex_needs_exact(&a.book));
    reload_forms(5);
    assert(!dex_registered(&a.book,BD_BELLSPROUT,true));
    assert(dex_registered(&a.book,BD_BELLSPROUT_VALENCIA,true));
    assert(a.book.caught_count==2 && dex_registered_count(&a.book)==2 && dex_capture_count(&a.book)==1);
    dex_see(&a.book,BD_BELLSPROUT,true);
    assert(!dex_needs_exact(&a.book));
    reload_forms(1);
    assert(a.book.caught_count==2 && dex_registered_count(&a.book)==3 && dex_capture_count(&a.book)==2);
}
static void press(char key) {
    assert(v->active);
    MenuInput k=menu_keys(&a.input,(key=='R')-(key=='L'),(key=='U')-(key=='D'),
                          0,key=='A',key=='B',false,false,dt);
    key_views_update(&a,&g,(Controls){0},k,dt);
    menu_keys(&a.input,0,0,0,false,false,false,false,dt);
}
static void open_item(uint16_t id) {
    assert(!v->active && key_views_open(&a,&g,id));
    assert(v->active && v->item==id && !v->cursor && !v->scroll && !v->detail);
}
static void reload_log(int expected) {
    uint8_t seen[BAG_LOG_BYTES];
    memcpy(seen,v->berries,sizeof(seen));
    SaveInfo info=save_probe(&device);
    assert(save_store(&device,&info,&a,&g,-1)==SAVE_VALID);
    adventure_free(&a);
    field_reset(&g);adventure_init(&a,&g,123);
    assert(!berry_log_seen(v,80));
    info=save_probe(&device);
    assert(save_resume(&device,&info,&a,&g,-1)==SAVE_VALID);
    assert(!v->active && !v->detail && !v->cursor && !v->scroll);
    assert(!memcmp(seen,v->berries,sizeof(seen)));
    open_item(BAG_BERRY_LOG);
    assert(v->count==expected);
    press('B');
}
static void berries(void) {
    assert(!key_views_open(&a,&g,BAG_BERRY_LOG) && !v->active);
    assert(bag_add(&a.bag,BAG_BERRY_LOG,1));
    assert(bag_add(&a.bag,BAG_CHERI_BERRY,1) && bag_remove(&a.bag,BAG_CHERI_BERRY,1));
    assert(bag_pc_add(&a.bag,BAG_GREPA_BERRY,1));
    assert(bag_add(&a.bag,BAG_PECHA_BERRY,100) && bag_add(&a.bag,BAG_PINKAN_BERRY,1));
    open_item(BAG_BERRY_LOG);
    assert(!save_allowed(&a,&g));
    assert(v->count==2 && berry_log_seen(v,0) && berry_log_seen(v,80));
    assert(!berry_log_seen(v,1) && !berry_log_seen(v,81));
    press('A');press('D');assert(v->detail && v->cursor==0);
    press('B');assert(!v->detail);
    press('D');press('A');assert(!v->detail && v->cursor==1);
    press('L');assert(!v->cursor);
    press('R');assert(v->cursor==6 && v->scroll==1);
    press('L');press('U');assert(v->cursor==80 && v->scroll==75);
    press('R');assert(v->cursor==80 && v->scroll==75);
    press('D');assert(!v->cursor && !v->scroll);
    press('B');assert(!v->active);
    assert(bag_remove(&a.bag,BAG_PECHA_BERRY,100) && bag_remove(&a.bag,BAG_PINKAN_BERRY,1));
    reload_log(2);
    open_item(BAG_BERRY_LOG);
    press('A');assert(v->detail && !bag_quantity(&a.bag,BAG_PECHA_BERRY));
    press('B');press('B');
    for(int i=1;i<80;i++) {
        uint16_t item=BAG_PECHA_BERRY+i;
        assert(bag_add(&a.bag,item,1));
        open_item(BAG_BERRY_LOG);
        assert(v->count==2+i && berry_log_seen(v,i));
        press('B');
        assert(bag_remove(&a.bag,item,1));
    }
    for(int i=0;i<10;i++)assert(v->berries[i]==255);
    assert(v->berries[10]==1);
    reload_log(81);
}

// Ordered, deduplicated lists, including regional IDs above 255.
static void expect(int method,const uint16_t *list,size_t n) {
    assert(v->method==method && v->count==n && v->cursor==0 && v->scroll==0);
    assert(!memcmp(v->species,list,n*sizeof(*list)));
}
#define LIST(method,...) do { \
    const uint16_t ids[]={__VA_ARGS__}; \
    expect(POKESCAN_##method,ids,sizeof(ids)/sizeof(*ids)); \
} while(0)

static void field_scan(void) {
    assert(!key_views_open(&a,&g,BAG_POKESCAN));
    assert(bag_add(&a.bag,BAG_POKESCAN,1));
    assert(!key_views_open(&a,&g,BAG_PECHA_BERRY));
    a.mode=PLAY_FIELD;g.area=ROUTE;g.clock.source=LOCAL_NOON;
    Bag before=a.bag;
    FieldDex book=a.book;
    a.seed=0x275192u;
    open_item(BAG_POKESCAN);
    LIST(GRASS,BD_BELLSPROUT_VALENCIA,BD_NIDORAN_F,BD_NIDORAN_M,BD_PIDGEY,BD_ZIGZAGOON,BD_PIKIPEK,BD_CATERPIE_VALENCIA);
    press('U');assert(v->cursor==6 && v->scroll==4);
    press('D');assert(!v->cursor && !v->scroll);
    press('D');press('D');assert(v->cursor==2 && v->scroll==1);
    press('L');LIST(DEPTHS,BD_REMORAID);
    press('L');LIST(SKY,BD_SPEAROW,BD_WINGULL,BD_CHATOT);
    press('L');LIST(TREES,BD_SPINARAK,BD_LEDYBA,BD_AIPOM,BD_EXEGGCUTE);
    press('L');LIST(SUPER,BD_KRABBY,BD_CORSOLA,BD_KINGLER);
    press('L');LIST(GOOD,BD_TENTACOOL,BD_KRABBY,BD_CORSOLA);
    press('A');LIST(GOOD,BD_TENTACOOL,BD_KRABBY,BD_STARYU);
    press('L');LIST(BAMBOO,BD_TENTACOOL,BD_REMORAID,BD_KRABBY);
    press('L');LIST(SURF,BD_TENTACOOL,BD_WINGULL,BD_HOPPIP,BD_LUVDISC);
    press('L');LIST(GRASS,BD_ODDISH_VALENCIA,BD_NIDORAN_F,BD_NIDORAN_M,BD_HOOTHOOT,BD_RATTATA,BD_PARAS_VALENCIA);
    press('A');assert(v->period==IW_MORN && v->count==6 && v->species[3]==BD_PIKIPEK);
    press('A');assert(v->period==IW_DAY);
    press('B');
    a.mode=PLAY_ROOM;
    open_item(BAG_POKESCAN);
    press('R');press('U');press('A');assert(!v->count && !v->cursor && v->period==IW_NITE);
    press('B');a.mode=PLAY_FIELD;
    assert(a.seed==0x275192u && !memcmp(&a.bag,&before,sizeof(before)) && !memcmp(&a.book,&book,sizeof(book)));
    assert(v->berries[10]==1 && v->berries[0]==255);
}

static void special_scan(void) {
    g.area=VALENCIA;g.weather.choice=SKY_STARFALL;g.clock.source=18*3600;
    assert(island_period(&g.clock)==IW_EVE);
    open_item(BAG_POKESCAN);assert(v->period==IW_NITE);
    press('L');LIST(ROCKS,BD_KRABBY,BD_GEODUDE,BD_SHUCKLE);
    press('B');g.clock.source=23*3600;
    open_item(BAG_POKESCAN);
    press('L');LIST(STARS,BD_CLEFFA,BD_CLEFAIRY,BD_CLEFABLE,BD_STARYU,BD_STARMIE);
    press('A');assert(v->period==IW_MORN && v->method==POKESCAN_ROCKS);
    press('B');g.weather.choice=SKY_STORM;
    open_item(BAG_POKESCAN);
    press('L');LIST(ELECTRIC,BD_PICHU,BD_ELEKID,BD_PIKACHU,BD_RAICHU,BD_CHINCHOU,BD_STUNFISK,BD_RAICHU_ALOLA);
    press('B');g.weather.choice=SKY_AUTO;
    PartyMon m;
    assert(party_generate(&m,BD_PIKACHU,16,79));
    int slot=0;
    while(slot<3 && bd_species(BD_PIKACHU)->ability[slot]!=BD_LIGHTNINGROD)slot++;
    assert(slot<3);
    m.bytes[PM_PERSONALITY]=19|(slot<<5);
    m.bytes[PM_HP]=m.bytes[PM_HP+1]=0;
    party_init(&a.party);
    assert(party_add(&a.party,&m));
    open_item(BAG_POKESCAN);press('L');assert(v->method==POKESCAN_ELECTRIC);press('B');
    a.party.slot[0].bytes[PM_FORM]|=PARTY_EGG;
    open_item(BAG_POKESCAN);press('L');assert(v->method==POKESCAN_ROCKS);press('B');
    party_init(&a.party);
}

static void toggle_pond(void) {
    // Use the camp fisher's actual menu so Pokéscan and casting must agree
    // on the same saved switch, regardless of its internal bit position.
    bool before=millsweet_enabled(&a,&g);
    int i=shore_find(MILLSWEET,LOCAL,2);
    assert(i>=0 && !v->active && !a.story.line);
    g.nearby=i;g.x=spot_x(spots+i);g.z=spot_z(spots+i)+1.5f;
    adventure_update(&a,&g,(Controls){.action=true},dt);
    assert(a.story.line && a.story.ask==ASK_YES);
    for(int k=0;k<20 && a.story.line;k++)adventure_update(&a,&g,(Controls){.action=true},dt);
    assert(!a.story.line && before!=millsweet_enabled(&a,&g));
}
static void local_scan(void) {
    g.clock.source=7*3600;
    field_arrive(&g,MILLSWEET);island_flags(&a,&g);
    assert(millsweet_enabled(&a,&g));
    open_item(BAG_POKESCAN);LIST(BAMBOO,BD_MAGIKARP,BD_FEEBAS);
    press('R');LIST(GOOD,BD_MAGIKARP,BD_FEEBAS);
    press('R');LIST(SUPER,BD_MAGIKARP,BD_FEEBAS);
    press('B');toggle_pond();
    open_item(BAG_POKESCAN);LIST(BAMBOO,BD_MAGIKARP);
    press('R');LIST(GOOD,BD_MAGIKARP,BD_GYARADOS);
    press('R');LIST(SUPER,BD_MAGIKARP,BD_GYARADOS);
    press('B');toggle_pond();
    open_item(BAG_POKESCAN);LIST(BAMBOO,BD_MAGIKARP,BD_FEEBAS);
    press('B');g.area=FUKUHARA_1F;
    open_item(BAG_POKESCAN);assert(!v->count);
    press('B');a.islands.east|=EAST_BLOOD_MOON;
    open_item(BAG_POKESCAN);LIST(GRASS,BD_KABUTO,BD_KABUTOPS);
    press('R');LIST(SURF,BD_KABUTO,BD_KABUTOPS,BD_OMANYTE);
    press('B');g.area=PINKAN;a.islands.pinkan_block=BD_GRASSY_BLOCK;
    open_item(BAG_POKESCAN);LIST(GRASS,BD_PARAS,BD_YANMA,BD_EXEGGCUTE,BD_HERACROSS);
    press('B');g.area=ALTERING_CAVE;a.islands.cave_block=BD_CRUNCHYBLOCK;
    open_item(BAG_POKESCAN);LIST(GRASS,BD_STANTLER,BD_HOUNDOUR);
    press('B');g.mount.kind=RIDE_DIVE;g.mount.place=ROUTE58;
    open_item(BAG_POKESCAN);LIST(GRASS,BD_SHELLDER,BD_CORSOLA,BD_MAREANIE,BD_CLAUNCHER,BD_SKRELP,BD_RELICANTH);
    press('R');LIST(ROCKS,BD_KRABBY,BD_STUNFISK);
    press('R');assert(v->method==POKESCAN_GRASS);
    press('B');g.mount.kind=0;
}

static void itemfinder(void) {
    // Exercise the actual registered item in every hidden-item room.
    assert(bag_add(&a.bag,BAG_ITEMFINDER,1));
    a.pack.registered=BAG_ITEMFINDER;
    a.mode=PLAY_ROOM;
    static const struct {int room,x,z;unsigned flag,radio;} room[]={
        {ROOM_TANGELO_MART,9,7,IS_PREMIER,0},{ROOM_ROUTE_51_GATE,1,9,IS_NET,0},
        {ROOM_RANCH_BARN,2,3,IS_REVIVE,0},{ROOM_RADIO_B1,2,17,0,8},{ROOM_RADIO_B2,13,5,0,16}
    };
    for(unsigned i=0;i<sizeof(room)/sizeof(*room);i++) {
        a.story.room=room[i].room;
        a.story.hero.x=room[i].x;a.story.hero.z=room[i].z-1;
        registered_use(&a,&g);
        assert(a.notice && strstr(a.notice,"a hidden item nearby") && g.sfx==SFX_SECOND_PART_OF_ITEMFINDER);
        a.notice=NULL;
        a.islands.flags|=room[i].flag;
        a.north.items|=room[i].radio;
        registered_use(&a,&g);
        assert(a.notice && !strcmp(a.notice,"No hidden items nearby."));
        a.notice=NULL;
    }
    // Test every outdoor hidden item against the source screen edges. Mask
    // the other events so neither a nearby item nor a dig spot can interfere.
    a.mode=PLAY_FIELD;
    int total=0;
    for(int area=0;area<AREAS;area++) {
        field_arrive(&g,area);
        for(int i=0;i<spot_count;i++) {
            const Spot *p=spots+i;
            if(p->type!=DIG && !dig_required(&g,i))continue;
            if((shore_events?shore_events[i].area:area_at(p->x,p->z))!=area)continue;
            g.taken=UINT64_MAX^(UINT64_C(1)<<i);
            g.x=p->x;g.z=p->z;
            if(p->type!=DIG || (!shore_events && i==V_BOX)) {
                assert(!itemfinder_ping(&a,&g));
                continue;
            }
            total++;
            for(int dx=-5;dx<=6;dx++)for(int dz=-5;dz<=5;dz++) {
                g.x=p->x-dx*SPAN;g.z=p->z-dz*SPAN;
                assert(itemfinder_ping(&a,&g)==(dx>=-4 && dx<=5 && dz>=-4 && dz<=4));
            }
            g.x=p->x;g.z=p->z;
            g.taken=UINT64_MAX;assert(!itemfinder_ping(&a,&g));
            g.taken=0;g.area=area==VALENCIA?HANGAR:VALENCIA;
            assert(!itemfinder_ping(&a,&g));
            g.area=area;
        }
        g.taken=0;
    }
    assert(total==61);
    g.mount.kind=RIDE_DIVE;g.mount.place=ROUTE56_WEST;
    for(int i=0;i<DIVE_SITES;i++)if(dive_sites[i].hidden) {
        Opening p=deep_site(i);g.mount.x=p.x;g.mount.z=p.z;
        assert(itemfinder_ping(&a,&g));
        g.mount.dive_taken|=1u<<i;
        assert(!itemfinder_ping(&a,&g));
    }
}

int main(void) {
    memset(cartridge,255,sizeof(cartridge));
    start_game(&g);adventure_init(&a,&g,123);adventure_quick(&a,&g);
    regional_flags();
    berries();
    field_scan();
    special_scan();
    local_scan();
    itemfinder();
    adventure_free(&a);
    printf("Field items: %d Berry Log entries and saves, %d scan methods, 68 hidden items\n",
           BAG_LOG_ENTRIES,POKESCAN_METHODS);
}
