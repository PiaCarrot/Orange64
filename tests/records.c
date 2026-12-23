// Exercise the same cursor and PC transactions used by the N64 menus.
#include "adventure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Game g;
static Adventure a;
static Records *r=&a.records;
#define STEP(...) records_update(&a,&g,(Controls){0},(MenuInput){__VA_ARGS__},1.f/30)
#define A() STEP(.ok=true)
#define B() STEP(.back=true)
#define Z() STEP(.z=true)
#define C_RIGHT() STEP(.more=true)

static void dex(void) {
    FieldDex *d=&a.book;
    FieldDex proof={0};
    for(int i=BD_NUM_POKEMON;i>=1;i--)dex_see(&proof,i,true);
    assert(proof.caught_count==BD_FORM_POKEMON-1 && dex_capture_count(&proof)==400);
    proof=(FieldDex){0};
    dex_see(&proof,BD_CLODSIRE,true);
    dex_see(&proof,BD_UNOWN,true);
    dex_see(&proof,BD_CERULEDGE,true);
    assert(proof.caught_count==3 && dex_capture_count(&proof)==1);
    A();
    assert(a.notice && !r->screen);
    a.notice=NULL;a.dex=true;
    A();
    assert(r->screen==RECORD_DEX && !records_count(&a));
    STEP(.y=1,.ok=true);
    assert(!g.cry && !r->row);
    dex_see(d,0,true);
    dex_see(d,UINT16_MAX,true);
    assert(!d->caught_count && !d->seen_count);
    dex_see(d,BD_STEELIX_CRYSTAL_MEGA,false);
    dex_see(d,BD_CHARIZARD_MEGA_Y,true);
    dex_see(d,BD_CHARIZARD_MEGA_X,true);
    dex_see(d,BD_CHARIZARD,true);
    assert(d->seen_count==2 && d->caught_count==1 && records_count(&a)==5);
    assert(dex_known(d,BD_STEELIX,false) && !dex_known(d,BD_STEELIX,true));
    assert(dex_known(d,BD_CHARIZARD_MEGA_X,true) && !dex_known(d,BD_CHARMANDER,false));
    STEP(.y=-1);
    uint16_t held=records_species(&a,r->row);
    A();
    assert(g.cry==held && held);
    Z();
    assert(r->all && records_species(&a,r->row)==held && records_count(&a)==BD_NUM_POKEMON);
    bool found[BD_NUM_POKEMON+1]={0};
    for(int i=0;i<BD_NUM_POKEMON;i++) {
        uint16_t id=records_species(&a,i);
        assert(id && id<=BD_NUM_POKEMON && !found[id]);
        found[id]=true;
        dex_see(d,id,true);
        dex_see(d,id,true);
    }
    assert(d->seen_count==BD_FORM_POKEMON-1 && d->caught_count==d->seen_count);
    Z();
    assert(!r->all && records_species(&a,r->row)==held && records_count(&a)==BD_NUM_POKEMON);
    records_update(&a,&g,(Controls){.team=true,.orbit=-1},(MenuInput){0},.1f);
    assert(r->alternate && r->yaw<0);
    B();
}
static void storage(void) {
    PartyMon m;
    assert(party_generate(&m,BD_GARDEVOIR,35,111));
    party_set_nickname(&m,"Sea");
    party_set_item(&m,BD_GARDEVOIRITE);
    assert(party_add(&a.party,&m));
    STEP(.y=1,.ok=true);
    assert(r->screen==RECORD_BOX && !r->team);
    Z();C_RIGHT();
    assert(a.notice && a.party.count==1);
    a.notice=NULL;
    assert(party_generate(&m,BD_WINGULL,8,99) && party_add(&a.party,&m));
    A();assert(r->action==RECORD_CARRY);
    B();assert(!r->action && r->team);
    A();Z();A();
    assert(a.party.count==1 && boxes_species(&a.boxes,0,0)==BD_GARDEVOIR);
    A();
    records_update(&a,&g,(Controls){.hour_step=-1},(MenuInput){.x=-1},.1f);
    STEP(.y=-1);STEP(.x=1);A();
    assert(a.boxes.active==BOX_COUNT-1 && !boxes_count(&a.boxes,0));
    assert(boxes_species(&a.boxes,BOX_COUNT-1,16)==BD_GARDEVOIR);
    A();Z();A();
    assert(a.party.count==1 && party_species(&a.party.slot[0])==BD_GARDEVOIR);
    BattleMon read;
    party_read(&a.party.slot[0],&read);
    char name[PARTY_NAME_SIZE];
    party_name(&a.party.slot[0],name);
    assert(read.item==BD_GARDEVOIRITE && strcmp(name,"Sea")==0);
    Z();C_RIGHT();
    assert(a.party.count==2 && !boxes_count(&a.boxes,BOX_COUNT-1));
    assert(party_species(&a.party.slot[1])==BD_WINGULL);
    Z();STEP(.y=1);C_RIGHT();
    assert(a.party.count==1 && boxes_count(&a.boxes,BOX_COUNT-1)==1);
    B();
}
static void items(void) {
    STEP(.y=1,.ok=true);
    assert(r->screen==RECORD_ITEMS && r->pocket==BAG_PC);
    assert(bag_add(&a.bag,BAG_POTION,26));
    assert(bag_add(&a.bag,BAG_BAMBOO_ROD,1));
    for(int i=0;i<BAG_POCKETS && r->pocket!=BAG_MEDICINE;i++) {
        STEP(.x=1);
        assert(r->pocket!=BAG_KEY && r->pocket!=BAG_TMS);
    }
    assert(r->pocket==BAG_MEDICINE);
    A();Z();B();
    assert(!bag_pc_quantity(&a.bag,BAG_POTION));
    A();STEP(.x=1);A();
    assert(bag_pc_quantity(&a.bag,BAG_POTION)==11 && bag_quantity(&a.bag,BAG_POTION)==15);
    Z();A();Z();A();
    assert(!bag_pc_quantity(&a.bag,BAG_POTION) && bag_quantity(&a.bag,BAG_POTION)==26);
    B();
}
static void savings(void) {
    a.rewards.money=3017;a.rewards.mom=0;a.rewards.saving=0;
    STEP(.y=1,.ok=true);
    assert(r->screen==RECORD_MONEY);
    A();STEP(.x=-1);STEP(.y=-1);A();
    assert(a.rewards.mom==10 && a.rewards.money==3007);
    STEP(.y=1,.ok=true);Z();A();
    assert(a.rewards.mom==0 && a.rewards.money==3017);
    STEP(.y=1,.ok=true);assert(a.rewards.saving==1);
    A();assert(a.rewards.saving==2);
    A();assert(a.rewards.saving==4);
    A();assert(!a.rewards.saving);
    B();
}
static void difficulty(void) {
    assert(!a.islands.flags && !g.challenge);
    a.islands.flags=IS_ROCKETS|IS_NET;
    records_open(&a,&g);
    STEP(.y=-1);
    assert(r->section==RECORD_CHALLENGE);
    B();
    assert(a.mode==PLAY_FIELD && a.islands.flags==(IS_ROCKETS|IS_NET));
    records_open(&a,&g);
    STEP(.y=-1,.ok=true);
    assert(r->screen==RECORD_HOME && r->section==RECORD_CHALLENGE);
    assert(a.islands.flags==(IS_ROCKETS|IS_NET|IS_CHALLENGE_MODE) && !g.challenge);
    B();
    assert(a.mode==PLAY_FIELD && (a.islands.flags&IS_CHALLENGE_MODE));
    records_open(&a,&g);
    STEP(.y=4,.ok=true);
    assert(a.islands.flags==(IS_ROCKETS|IS_NET));
    A();A();
    assert(a.islands.flags==(IS_ROCKETS|IS_NET) && !g.challenge);
    B();
}
#include "training.inc"
int main(void) {
    start_game(&g);
    adventure_init(&a,&g,15);
    records_open(&a,&g);
    dex();storage();items();savings();
    B();
    assert(a.mode==PLAY_FIELD && g.sfx==SFX_SHUT_DOWN_PC);
    difficulty();
    lessons();
    assert(a.islands.flags==(IS_ROCKETS|IS_NET));
    a.mode=PLAY_ROOM;
    records_open(&a,&g);B();
    assert(a.mode==PLAY_ROOM);
    adventure_free(&a);
    puts("PC menus: sightings, forms, party, boxes, item storage, savings and training passed");
}
