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

static void pc_key(Controls c) {
    records_update(&a,&g,c,(MenuInput){0},.1f);
}
#define C_UP() pc_key((Controls){.team=true})
#define C_LEFT() pc_key((Controls){.edit_time=true})
#define C_DOWN() pc_key((Controls){.bag=true})

static void oak(void) {
    C_UP();
    assert(!a.dex && !r->action);
    a.dex=true;
    dex_see(&a.book,BD_MEOWTH_GALAR,true);
    dex_see(&a.book,BD_MEOWTH_ALOLA,true);
    dex_see(&a.book,BD_CLODSIRE,true);
    dex_see(&a.book,BD_UNOWN,true);
    dex_see(&a.book,BD_CHERRIM_SUNSHINE,true);
    dex_see(&a.book,BD_CHERRIM,true);
    dex_see(&a.book,BD_AEGISLASH_SHIELD,false);
    assert(a.book.dex_caught==2 && a.book.dex_seen==3);
    C_UP();assert(r->action==RECORD_ASK_OAK);
    STEP(.x=1);A();assert(!r->action && r->section==RECORD_DEX);
    C_UP();B();assert(!r->action);
    C_UP();A();
    assert(r->action==RECORD_RATING && r->rating.seen==2 &&
        r->rating.caught==1 && r->rating.total==400);
    B();assert(!r->action && !r->screen && a.mode==PLAY_RECORDS);
    const int ends[]={9,19,34,49,64,79,94,109,124,139,154,169,184,199,214,229,239,399};
    for(unsigned i=0;i<sizeof(ends)/sizeof(ends[0]);i++) {
        assert(!strcmp(dex_rating(ends[i]),dex_rating(i?1+ends[i-1]:0)));
        assert(strcmp(dex_rating(ends[i]),dex_rating(ends[i]+1)));
    }
    for(int i=1;i<=BD_CERULEDGE;i++)dex_see(&a.book,i,true);
    C_UP();A();
    assert(r->action==RECORD_RATING && r->rating.seen==400 && r->rating.caught==400);
    assert(g.sfx==SFX_CAUGHT_MON && strstr(dex_rating(400),"perfect"));
    A();assert(!r->action && !r->screen);
    a.book=(FieldDex){0};a.dex=false;
}

static void dex(void) {
    FieldDex *d=&a.book;
    FieldDex proof={0};
    for(int i=BD_NUM_POKEMON;i>=1;i--)dex_see(&proof,i,true);
    assert(proof.caught_count==BD_FORM_POKEMON-1 && dex_capture_count(&proof)==400);
    assert(dex_registered_count(&proof)==498 && !dex_needs_exact(&proof));
    proof=(FieldDex){0};
    dex_see(&proof,BD_STEELIX_CRYSTAL_MEGA,true);
    assert(dex_registered(&proof,BD_STEELIX_CRYSTAL,true));
    assert(!dex_registered(&proof,BD_STEELIX,true) && dex_known(&proof,BD_STEELIX,true));
    assert(dex_registered_count(&proof)==1 && !dex_capture_count(&proof));
    dex_see(&proof,BD_STEELIX_CRYSTAL,true);
    assert(dex_registered_count(&proof)==1);
    dex_see(&proof,BD_STEELIX_MEGA,true);
    dex_see(&proof,BD_STEELIX,true);
    assert(proof.caught_count==1 && dex_registered_count(&proof)==2 && dex_capture_count(&proof)==1);
    dex_see(&proof,BD_AEGISLASH_SHIELD,true);
    dex_see(&proof,BD_AEGISLASH,true);
    dex_see(&proof,BD_CHERRIM,true);
    dex_see(&proof,BD_CHERRIM_SUNSHINE,true);
    dex_see(&proof,BD_MIMIKYU_BUSTED,true);
    assert(dex_registered(&proof,BD_MIMIKYU,true) && dex_registered_count(&proof)==5);
    assert(dex_capture_count(&proof)==4 && proof.numbered_seen==4);
    // Compare each cached subtotal against a full registration scan. Test
    // battle-only sightings before their parents and repeated registrations.
    FieldDex mixed={0};
    for(int k=BD_NUM_POKEMON;k>0;k--) {
        dex_see(&mixed,k,k%3==1);
        dex_see(&mixed,k,k%3==1);
        DexCount n=dex_counts(&mixed,DEX_GROUP_BASE);
        unsigned seen=0,caught=0;
        for(int j=1;j<=BD_CERULEDGE;j++) {
            seen+=dex_registered(&mixed,j,false);
            caught+=dex_registered(&mixed,j,true);
        }
        assert(n.seen==seen && n.caught==caught && n.total==400);
    }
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
    assert(d->seen_count==2 && d->caught_count==1 && records_count(&a)==2);
    assert(dex_known(d,BD_STEELIX,false) && !dex_known(d,BD_STEELIX,true));
    assert(dex_known(d,BD_CHARIZARD_MEGA_X,true) && !dex_known(d,BD_CHARMANDER,false));
    assert(records_forms(d,BD_CHARIZARD)==3 && records_forms(d,BD_STEELIX)==1);
    assert(records_species(&a,0)==BD_CHARIZARD);
    records_update(&a,&g,(Controls){.hour_step=-1},(MenuInput){.x=-1},.1f);
    assert(records_species(&a,0)==BD_CHARIZARD_MEGA_Y && r->row==0);
    STEP(.y=-1);
    assert(!r->dex_form && records_species(&a,r->row)==BD_STEELIX_CRYSTAL_MEGA);
    uint16_t held=records_species(&a,r->row);
    A();
    assert(g.cry==held && held);
    Z();
    assert(r->all && records_species(&a,r->row)==held && records_count(&a)==BD_NUM_DEX_POKEMON);
    for(int i=1;i<=BD_NUM_POKEMON;i++) {
        dex_see(d,i,true);
        dex_see(d,i,true);
    }
    assert(d->seen_count==BD_NUM_DEX_POKEMON && d->caught_count==d->seen_count);
    assert(d->dex_seen==400 && d->dex_caught==400);
    bool found[BD_NUM_POKEMON+1]={0};
    int stars[3]={0};
    for(int i=0;i<BD_NUM_DEX_POKEMON;i++) {
        uint16_t id=records_species(&a,i);
        assert(id && id<=BD_NUM_DEX_POKEMON);
        stars[bd_dex_mark(id)]++;
        r->row=i;
        for(int j=0;j<records_forms(d,id);j++) {
            r->dex_form=j;
            uint16_t form=records_species(&a,i);
            assert(bd_base_species(form)==id && form && !found[form]);
            found[form]=true;
        }
        r->dex_form=0;
    }
    for(int i=1;i<=BD_NUM_POKEMON;i++)assert(found[i]);
    assert(stars[0]==400 && stars[1]==11 && stars[2]==7);
    const unsigned totals[]={0,400,11,7,400,80,50};
    for(int group=DEX_GROUP_NUMBERED;group<DEX_GROUPS;group++) {
        DexCount x=dex_counts(d,group);
        assert(x.total==totals[group] && x.seen==x.total);
        assert(x.caught==(group==DEX_GROUP_MEGA?0:x.total));
    }
    held=records_species(&a,r->row);
    Z();
    assert(!r->all && records_species(&a,r->row)==held && records_count(&a)==BD_NUM_DEX_POKEMON);
    records_update(&a,&g,(Controls){.team=true,.orbit=-1},(MenuInput){0},.1f);
    assert(r->alternate && r->yaw<0);
    assert(!r->dex.imperial);
    Z();assert(r->dex.imperial && r->alternate && !r->all && records_species(&a,r->row)==held);
    Z();assert(!r->dex.imperial && r->alternate && !r->all);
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
    Z();assert(r->pocket==BAG_MEDICINE);
    C_DOWN();assert(!r->action); // No Toss action on a Bag row.
    Z();assert(r->pocket==BAG_PC && !bag_count(&a.bag,BAG_PC));
    C_UP();C_DOWN();C_LEFT();C_RIGHT();A();assert(!r->action);
    assert(bag_pc_add(&a.bag,BAG_REVIVE,112));
    assert(bag_pc_add(&a.bag,BAG_ORAN_BERRY,6));
    STEP(.y=1);C_RIGHT();assert(r->action==RECORD_READ);
    STEP(.x=1);assert(r->pocket==BAG_PC);B();
    C_LEFT();assert(r->row==2 && bag_stack(&a.bag,BAG_PC,r->row)==13);
    C_UP();STEP(.y=-1);B();assert(!r->action && r->row==2);
    C_UP();STEP(.y=-1);A();
    assert(!r->action && r->row==1 && bag_stack(&a.bag,BAG_PC,1)==13);
    C_DOWN();Z();B();assert(!r->action && bag_pc_quantity(&a.bag,BAG_REVIVE)==112);
    C_DOWN();Z();A();
    assert(r->action==RECORD_CONFIRM && r->selection==1 && r->number==13);
    A();assert(!r->action && bag_pc_quantity(&a.bag,BAG_REVIVE)==112);
    C_DOWN();Z();A();STEP(.y=-1);B();assert(!r->action);
    C_DOWN();STEP(.x=1);A();STEP(.y=1);A();
    assert(bag_stack(&a.bag,BAG_PC,1)==2 && bag_stack(&a.bag,BAG_PC,2)==99);
    A();Z();A();assert(bag_quantity(&a.bag,BAG_REVIVE)==2 && bag_stack(&a.bag,BAG_PC,1)==99);
    C_DOWN();Z();A();STEP(.x=-1);A();
    assert(!r->action && !r->row && !r->first && !bag_pc_quantity(&a.bag,BAG_REVIVE));
    C_DOWN();Z();A();STEP(.x=1);A();
    assert(!r->action && !r->row && !r->first && !bag_count(&a.bag,BAG_PC));
    assert(bag_pc_add(&a.bag,BAG_ORAN_BERRY,1));
    C_DOWN();assert(r->action==RECORD_CONFIRM && r->selection==1);
    STEP(.x=1);A();assert(!bag_count(&a.bag,BAG_PC));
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
    a.rewards.mom=REWARD_MAX_MONEY-205;
    STEP(.y=1,.ok=true);assert(r->action==RECORD_AMOUNT);
    A();assert(a.notice && r->action==RECORD_AMOUNT);a.notice=NULL;
    Z();assert(r->number==205);
    B();assert(a.rewards.money==3017 && a.rewards.mom==REWARD_MAX_MONEY-205);
    A();STEP(.x=1);STEP(.y=-1);assert(r->number==205);A();
    assert(a.rewards.money==2812 && a.rewards.mom==REWARD_MAX_MONEY);
    A();assert(!r->action && a.notice);a.notice=NULL;
    STEP(.y=1,.ok=true);Z();assert(r->number==REWARD_MAX_MONEY-2812);A();
    assert(a.rewards.money==REWARD_MAX_MONEY && a.rewards.mom==2812);
    A();assert(!r->action && a.notice);a.notice=NULL;
    rewards_init(&a.rewards);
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
// Search by exact sightings. A search changes the open page, never the
// permanent flags, the Sea Map destination or the in-world clock.
static void search(void) {
    a.book=(FieldDex){0};
    a.mode=PLAY_FIELD;
    a.north.jobs=0;
    g.visited=(FieldVisits){{area_bit(MILLSWEET)|area_bit(NORTH)}};
    dex_see(&a.book,BD_MEOWTH_GALAR,true);
    dex_see(&a.book,BD_MEOWTH_ALOLA,true);
    dex_see(&a.book,BD_CHERRIM_SUNSHINE,false);
    dex_see(&a.book,BD_STEELIX_CRYSTAL_MEGA,false);
    records_direct(&a,&g,RECORD_DEX);
    DexBrowse *v=&r->dex;
    assert(v->count==3 && !v->filtered);
    STEP(.start=true);
    for(int i=0;i<DEX_GROUP_BASE;i++)STEP(.x=1);
    assert(v->matches==1);
    A();assert(v->count==1 && records_species(&a,0)==BD_CHERRIM);
    B();assert(!v->filtered && v->count==3 && records_species(&a,r->row)==BD_CHERRIM_SUNSHINE);
    B();
    a.book=(FieldDex){0};
    records_direct(&a,&g,RECORD_DEX);
    dex_see(&a.book,BD_MEOWTH,true);
    dex_see(&a.book,BD_MEOWTH_ALOLA,true);
    dex_see(&a.book,BD_MEOWTH_GALAR,false);
    STEP(.start=true);
    assert(v->panel==DEX_QUERY && v->matches==3 && !records_mega(&a.book));
    STEP(.y=-1);assert(v->cursor==DEX_GO);
    STEP(.y=1);STEP(.x=-1);assert(v->draft.group==DEX_GROUP_FORMS && v->matches==2);
    STEP(.x=-1);assert(v->draft.group==DEX_GROUP_BASE && v->matches==1);
    Z();STEP(.y=1);STEP(.x=1);
    assert(v->matches==2); // caught
    STEP(.x=1);assert(v->matches==1); // seen only
    Z();STEP(.y=2);STEP(.x=1);
    assert(v->matches==1 && records_type(v->draft.type[0])==BD_NORMAL);
    STEP(.y=1);STEP(.x=-1);STEP(.x=-1);STEP(.x=-1);
    assert(records_type(v->draft.type[1])==BD_DARK && !v->matches);
    A();assert(a.notice && v->panel==DEX_QUERY);
    a.notice=NULL;
    STEP(.y=-1);STEP(.x=-1);assert(v->matches==1);
    A();assert(v->filtered && records_count(&a)==1 && records_species(&a,0)==BD_MEOWTH_ALOLA);
    A();assert(g.cry==BD_MEOWTH_ALOLA);
    STEP(.start=true);Z();B();assert(v->filtered && records_species(&a,0)==BD_MEOWTH_ALOLA);
    B();assert(r->screen==RECORD_DEX && !v->filtered && records_species(&a,0)==BD_MEOWTH_ALOLA);
    dex_see(&a.book,BD_MAGIKARP,true);
    STEP(.y=1);
    assert(records_species(&a,r->row)==BD_MAGIKARP);
    Game before=g;
    records_update(&a,&g,(Controls){.bag=true},(MenuInput){0},.1f);
    assert(v->panel==DEX_AREA && v->places && !v->time);
    for(int i=0;i<DEX_TIMES;i++) {
        assert(v->time==i);
        for(int j=0;j<v->places;j++) {
            assert(v->habitat[j].methods && field_visited(&g.visited,v->habitat[j].area));
            STEP(.y=-1);
        }
        assert(!v->top);
        STEP(.x=1);
    }
    B();assert(v->panel==DEX_LIST && records_species(&a,r->row)==BD_MAGIKARP);
    g.sfx=before.sfx;assert(!memcmp(&before,&g,sizeof(g)));
    for(int i=1;i<=BD_NUM_POKEMON;i++)dex_see(&a.book,i,true);
    assert(records_mega(&a.book));
    // Compute an independent, stable reference list. Equal names keep
    // GBC family order and all forms of each family remain together.
    unsigned alphabet[BD_NUM_POKEMON],length=0;
    for(unsigned i=1;i<=BD_NUM_DEX_POKEMON;i++) {
        unsigned family=bd_dex_species(i),link=family;
        for(unsigned id=1;id<=BD_NUM_POKEMON;id++) {
            if(bd_base_species(id)!=family)continue;
            if(id!=family) {
                assert(bd_next_form(link)==id);
                link=id;
            }
            unsigned pos=length++;
            while(pos && strcmp(bd_species(id)->name,bd_species(alphabet[pos-1])->name)<0) {
                alphabet[pos]=alphabet[pos-1];
                pos--;
            }
            alphabet[pos]=id;
        }
        assert(!bd_next_form(link));
    }
    assert(length==BD_NUM_POKEMON && !bd_next_form(0) && !bd_next_form(UINT16_MAX));
    assert(!bd_dex_alphabetical(0) && !bd_dex_alphabetical(BD_NUM_POKEMON+1));
    for(unsigned i=0;i<length;i++)assert(bd_dex_alphabetical(i+1)==alphabet[i]);
    FieldDex proof=a.book;
    STEP(.start=true);Z();STEP(.y=DEX_ORDER);STEP(.x=1);A();
    assert(v->count==BD_NUM_POKEMON);
    for(unsigned i=0;i<length;i++)assert(v->result[i]==alphabet[i]);
    for(int i=0;i<DEX_GROUPS;i++) {
        STEP(.start=true);Z();
        for(int j=0;j<i;j++)STEP(.x=1);
        assert(v->draft.group==i);
        A();assert(v->matches==v->count && v->count);
        for(int j=0;j<v->count;j++) {
            unsigned id=records_species(&a,j);
            assert(id && id==v->result[j]);
            if(i>0 && i<=3)assert(bd_dex_mark(bd_base_species(id))==i-1);
            if(i==DEX_GROUP_BASE)assert(v->count==400 && id<=BD_CERULEDGE);
            if(i==DEX_GROUP_FORMS)assert(id>=BD_FORM_POKEMON && id<BD_AEGISLASH_SHIELD);
            if(i==DEX_GROUP_MEGA)assert(id>=BD_FIRST_MEGA_POKEMON && id!=BD_MARSHADOW_ZENITH);
        }
    }
    for(unsigned i=1;i<DEX_SEARCH_TYPES;i++) {
        STEP(.start=true);Z();STEP(.y=DEX_TYPE_A);
        for(unsigned j=0;j<i;j++)STEP(.x=1);
        A();assert(v->count && v->matches==v->count);
        unsigned type=records_type(i);
        for(int j=0;j<v->count;j++) {
            const BdSpecies *s=bd_species(v->result[j]);
            assert(s->type[0]==type || s->type[1]==type);
        }
    }
    a.north.jobs|=NORTH_JUMP_DEX;
    STEP(.y=-1);
    int row=r->row,first=r->first;
    STEP(.start=true);STEP(.y=-1);A();assert(r->screen==RECORD_JUMP);
    B();assert(r->screen==RECORD_DEX && v->panel==DEX_QUERY && r->row==row && r->first==first);
    B();B();B();assert(a.mode==PLAY_FIELD);
    assert(!memcmp(&proof,&a.book,sizeof(proof)));
}

static void cabinet(void) {
    // Use a completely full storage fixture and a completely full party.
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,789);
    PartyMon first,other,egg,copy;
    assert(party_generate(&first,BD_MEOWTH_GALAR,28,23));
    assert(party_generate(&other,BD_GARDEVOIR,39,6));
    party_set_item(&first,BAG_GARDEVOIRITE);
    party_set_nickname(&first,"Bluebell");
    egg=other;
    egg.bytes[PM_FORM]|=PARTY_EGG;
    for(int i=0;i<PARTY_CAPACITY;i++)assert(party_add(&a.party,&other));
    assert(boxes_store(&a.boxes,&first));
    assert(boxes_store(&a.boxes,&other));
    assert(boxes_store(&a.boxes,&egg));
    for(int i=3;i<BOX_COUNT*BOX_CAPACITY;i++)assert(boxes_store(&a.boxes,&other));
    assert(!boxes_can_store(&a.boxes));
    for(int b=0;b<BOX_COUNT;b++)for(int s=0;s<BOX_CAPACITY;s++) {
        BoxIcon icon;
        assert(boxes_icon(&a.boxes,b,s,&icon) && boxes_get(&a.boxes,b,s,&copy));
        assert(icon.species==party_species(&copy) && icon.item==party_item(&copy));
        assert(icon.egg==party_is_egg(&copy) && icon.shiny==party_shiny(&copy));
    }
    a.boxes.active=0;
    Party saved=a.party;
    PcBrowse *v=&r->pc;
    records_open(&a,&g);
    STEP(.y=1,.ok=true);assert(r->screen==RECORD_BOX);
    pc_key((Controls){.edit_time=1});
    assert(v->panel==PC_SETTINGS);
    STEP(.y=1,.ok=true);
    unsigned original=a.boxes.theme[0];
    assert(v->panel==PC_THEME && v->cursor==original);
    STEP(.x=1);B();assert(v->panel==PC_SETTINGS && a.boxes.theme[0]==original);
    A();
    for(int i=0;i<BOX_THEME_COUNT;i++) {
        assert(v->cursor==(original+i)%BOX_THEME_COUNT);
        STEP(.x=1);
    }
    STEP(.x=-1);A();
    assert(v->panel==PC_GRID && a.boxes.theme[0]==original-1);
    pc_key((Controls){.edit_time=1});
    A();A();Z();assert(v->panel==PC_SETTINGS);
    char label[BOX_NAME_SIZE];
    boxes_name(&a.boxes,0,label);
    assert(!strcmp(label,"BOX 1"));
    A();STEP(.start=true);assert(v->panel==PC_NAME);
    A();assert(v->cursor==26);A();B();STEP(.x=1);STEP(.y=1,.ok=true);
    v->cursor=62;A();STEP(.start=true);
    boxes_name(&a.boxes,0,label);
    assert(!strcmp(label,"Ab") && v->panel==PC_GRID);
    pc_key((Controls){.edit_time=1});
    A();for(int i=0;i<11;i++)A();
    assert(strlen(v->name)==BOX_NAME_SIZE-1);Z();
    STEP(.y=1);STEP(.y=1,.ok=true);STEP(.x=-1);
    assert(v->panel==PC_JUMP && !a.boxes.active && v->cursor==BOX_COUNT-1);
    A();assert(a.boxes.active==BOX_COUNT-1 && !v->panel);
    pc_key((Controls){.hour_step=1});assert(!a.boxes.active);
    pc_key((Controls){.team=1});
    Pack *p=&v->viewer;
    assert(v->panel==PC_SUMMARY && g.cry==BD_MEOWTH_GALAR);
    Z();assert(p->summary_page==SUMMARY_STATS);
    Z();assert(p->summary_page==SUMMARY_MEMO);
    STEP(.x=1);assert(r->row==1 && g.cry==BD_GARDEVOIR && p->summary_page==SUMMARY_MEMO);
    STEP(.x=-1);Z();assert(!r->row && p->summary_page==SUMMARY_MOVES);
    Z();
    pc_key((Controls){.team=1,.orbit=-1});
    assert(p->detail && p->yaw<0);B();assert(!p->detail);
    STEP(.x=1);assert(r->row==1 && g.cry==BD_GARDEVOIR && p->summary_page==SUMMARY_STATS);
    STEP(.x=1);assert(!g.cry && party_is_egg(party_peek(p->party,0)));
    B();pc_key((Controls){.bag=1});assert(!v->panel && a.notice);
    a.notice=NULL;
    STEP(.x=-1);STEP(.x=-1);
    assert(!r->row && !r->team);
    // Keep the original holder on cancel. Empty hands take an item,
    // occupied hands swap, even across full boxes with the party at six.
    bag_init(&a.bag);
    Bag before_move=a.bag;
    PartyMon *partner=party_at(&a.party,0);
    party_set_item(partner,BAG_SITRUS_BERRY);
    party_reconcile(&a.party);
    pc_key((Controls){.bag=1});STEP(.y=1);STEP(.y=1,.ok=true);
    assert(r->action==RECORD_HELD_ITEM && !v->panel && p->held==BAG_GARDEVOIRITE);
    STEP(.x=1);STEP(.x=1);A();
    assert(a.notice && r->action==RECORD_HELD_ITEM);a.notice=NULL;
    assert(boxes_get(&a.boxes,0,0,&copy) && party_item(&copy)==BAG_GARDEVOIRITE);
    STEP(.x=-1);B();
    assert(!r->action && boxes_get(&a.boxes,0,1,&copy) && !party_item(&copy));
    STEP(.x=-1);
    pc_key((Controls){.bag=1});STEP(.y=1);STEP(.y=1,.ok=true);
    pc_key((Controls){.hour_step=-1});
    assert(r->action==RECORD_HELD_ITEM && a.boxes.active==BOX_COUNT-1);
    A();assert(!r->action && !a.notice);
    assert(boxes_get(&a.boxes,0,0,&copy) && !party_item(&copy));
    assert(boxes_get(&a.boxes,BOX_COUNT-1,0,&copy) && party_item(&copy)==BAG_GARDEVOIRITE);
    pc_key((Controls){.bag=1});STEP(.y=1);STEP(.y=1,.ok=true);
    Z();A();assert(!r->action && !a.notice && party_item(partner)==BAG_GARDEVOIRITE);
    assert(boxes_get(&a.boxes,BOX_COUNT-1,0,&copy) && party_item(&copy)==BAG_SITRUS_BERRY);
    pc_key((Controls){.bag=1});STEP(.y=1);STEP(.y=1,.ok=true);
    Z();pc_key((Controls){.hour_step=1});A();
    assert(!r->team && !r->action && !a.notice && !party_item(partner));
    assert(boxes_get(&a.boxes,0,0,&copy) && party_item(&copy)==BAG_GARDEVOIRITE);
    assert(!memcmp(&before_move,&a.bag,sizeof(before_move)));
    assert(boxes_move_item(&a.boxes,&a.party,BOX_COUNT-1,0,BOX_PARTY,0,BAG_ORAN_BERRY)==BOX_INVALID);
    party_set_item(partner,BAG_FLOWER_MAIL);
    assert(boxes_move_item(&a.boxes,&a.party,BOX_COUNT-1,0,BOX_PARTY,0,BAG_SITRUS_BERRY)==BOX_MAIL);
    assert(party_item(partner)==BAG_FLOWER_MAIL);
    assert(boxes_get(&a.boxes,BOX_COUNT-1,0,&copy) && party_item(&copy)==BAG_SITRUS_BERRY);
    a.party=saved;
    // Cancel a swap, then accept. The Bag and slot move together and the
    // source database pointer survives even without any free box slots.
    bag_init(&a.bag);assert(bag_add(&a.bag,BAG_ORAN_BERRY,1));
    pc_key((Controls){.bag=1});
    assert(v->panel==PC_ITEM && p->screen==PACK_ITEM);
    A();assert(p->screen==PACK_OFFER && pack_item(p)==BAG_ORAN_BERRY);
    A();assert(p->screen==PACK_EXCHANGE && p->choice==1);
    A();assert(p->screen==PACK_OFFER && bag_quantity(&a.bag,BAG_ORAN_BERRY));
    A();STEP(.y=-1);A();
    assert(p->notice && !bag_quantity(&a.bag,BAG_ORAN_BERRY) && bag_quantity(&a.bag,BAG_GARDEVOIRITE));
    assert(boxes_get(&a.boxes,0,0,&copy) && party_item(&copy)==BAG_ORAN_BERRY);
    assert(party_species(&copy)==BD_MEOWTH_GALAR);
    char nick[PARTY_NAME_SIZE];party_name(&copy,nick);assert(!strcmp(nick,"Bluebell"));
    B();assert(!v->panel);
    pc_key((Controls){.bag=1});STEP(.y=1,.ok=true);
    assert(boxes_get(&a.boxes,0,0,&copy) && !party_item(&copy));
    assert(bag_quantity(&a.bag,BAG_ORAN_BERRY)==1);B();
    assert(bag_add(&a.bag,BAG_FLOWER_MAIL,1));
    assert(!boxes_equip(&a.boxes,0,0,&a.bag,&copy,BAG_FLOWER_MAIL));
    assert(!boxes_equip(&a.boxes,0,1,&a.bag,&copy,BAG_ORAN_BERRY));
    assert(!boxes_equip(&a.boxes,0,2,&a.bag,&egg,BAG_ORAN_BERRY));
    assert(!memcmp(&saved,&a.party,sizeof(saved)) && !boxes_can_store(&a.boxes));
    // The same controls on the left address real party members.
    Z();pc_key((Controls){.team=1});STEP(.x=-1);B();
    assert(r->team && r->selection==PARTY_CAPACITY-1 && !v->panel);
    pc_key((Controls){.bag=1});A();B();B();
    assert(!v->panel && !memcmp(&saved,&a.party,sizeof(saved)));
    A();pc_key((Controls){.edit_time=1,.team=1});
    assert(!v->panel && r->action==RECORD_CARRY);B();
    // Research always starts on No, protects even a full PC on cancel
    // and resolves the original member before changing a single slot.
    Bag previous=a.bag;
    Z();
    for(int attempt=0;attempt<3;attempt++) {
        pc_key((Controls){.edit_time=1});
        STEP(.y=1);STEP(.y=1);STEP(.y=1,.ok=true);
        assert(v->panel==PC_IVY && !v->cursor && !r->team);
        assert(v->ivy.reward==BAG_EXP_CANDY_XS && party_species(&v->ivy.mon)==BD_MEOWTH_GALAR);
        assert(!memcmp(&a.bag,&previous,sizeof(previous)) && !boxes_can_store(&a.boxes));
        if(!attempt)A();
        else {
            STEP(.x=1,.ok=true);
            assert(v->panel==PC_IVY && v->cursor);
            if(attempt==1)B();
            else A();
        }
    }
    assert(v->panel==PC_FAREWELL && g.cry==BD_MEOWTH_GALAR);
    assert(!boxes_species(&a.boxes,0,0) && boxes_count(&a.boxes,0)==19);
    int got=bag_quantity(&previous,BAG_EXP_CANDY_XS)+1;
    A();assert(v->panel==PC_GRID && bag_quantity(&a.bag,BAG_EXP_CANDY_XS)==got);
    Z();assert(r->selection==5);
    pc_key((Controls){.edit_time=1});
    STEP(.y=1);STEP(.y=1);STEP(.y=1,.ok=true);assert(v->panel==PC_IVY);
    STEP(.x=-1);A();
    assert(v->panel==PC_FAREWELL && party_count(&a.party)==5 && r->selection==4);
    A();B();B();
    assert(a.mode==PLAY_FIELD);
}

#include "training.inc"
int main(void) {
    start_game(&g);
    adventure_init(&a,&g,15);
    records_open(&a,&g);
    oak();dex();storage();items();savings();
    B();
    assert(a.mode==PLAY_FIELD && g.sfx==SFX_SHUT_DOWN_PC);
    difficulty();
    lessons();
    assert(a.islands.flags==(IS_ROCKETS|IS_NET));
    a.mode=PLAY_ROOM;
    records_open(&a,&g);B();
    assert(a.mode==PLAY_ROOM);
    search();
    cabinet();
    adventure_free(&a);
    puts("PC menus: sightings, forms, type/ABC search, habitats, party, boxes, item storage, savings and training passed");
}
