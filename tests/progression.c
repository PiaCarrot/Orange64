// This reaches the actual Bag, battle and post-battle prompts via the
// adventure loop. In particular, a full party must not lose a catch.
#include "adventure.h"
#include "encounter.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static Game g;
static Adventure a;
#define KEY(...) adventure_update(&a,&g,(Controls){__VA_ARGS__},.10f)
#define A() KEY(.action=true)
#define B() KEY(.cancel=true)
static void reset(void) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,89);
    a.dex=a.mom=a.prima=a.quick=true;
    g.dialog=-1;
}
static PartyMon *add(unsigned id,int level) {
    PartyMon m;
    assert(party_generate(&m,id,level,1234+a.party.count));
    party_owner(&m,a.name,a.trainer,a.female,1,1);
    assert(party_add(&a.party,&m));
    return &a.party.slot[a.party.count-1];
}
static void choose_item(uint16_t id) {
    Pack *p=&a.pack;
    if(p->screen==PACK_CLOSED)pack_open(p,NULL,true);
    unsigned pocket=bag_item(id)->pocket;
    p->pocket=pocket;
    int i=0;
    while(i<bag_count(&a.bag,pocket) && bag_id(&a.bag,pocket,i)!=id)i++;
    p->row[pocket]=i;
    assert(pack_item(p)==id);
    A();assert(p->screen==PACK_ACTION);
    A();
    if(p->screen==PACK_USE)A();
}
static void advance(void) {
    for(int i=0;i<600 && a.mode==PLAY_GROWTH;i++) {
        if(a.growth.screen==GROW_NAME || a.growth.screen==GROW_OFFER)B();
        else A();
    }
    assert(a.mode==PLAY_FIELD);
}
static void capture(int count) {
    reset();
    for(int k=0;k<count;k++)add(BD_BLASTOISE,55);
    assert(bag_add(&a.bag,BAG_MASTER_BALL,1));
    g.area=ROUTE;
    for(int z=0;z<HEIGHT;z++)for(int x=ROUTE_X;x<TOWN_X;x++)if(tile(x,z)=='g') {
        g.x=x+.5f;g.z=z+.5f;
        goto ready;
    }
    assert(0);
ready:
    a.care.poison=3;
    for(int i=0;i<2000;i++)if(adventure_wild(&a,&g))break;
    assert(a.mode==PLAY_BATTLE);
    Battle *b=&a.duel.battle;
    for(int i=0;i<500 && b->phase!=BATTLE_CHOICE;i++)KEY(0);
    assert(b->phase==BATTLE_CHOICE);
    const uint16_t id=b->mon[1].species;
    assert(id && dex_known(&a.book,id,false));
    a.duel.command=CMD_BAG;
    A();assert(a.pack.screen==PACK_LIST);
    choose_item(BAG_MASTER_BALL);
    assert(!a.pack.screen && !a.pack.notice);
    for(int i=0;i<800 && a.mode==PLAY_BATTLE;i++)KEY(.action=duel_prompt(&a.duel));
    assert(a.mode==PLAY_GROWTH && a.growth.screen==GROW_NAME);
    assert(!a.care.poison && !bag_quantity(&a.bag,BAG_MASTER_BALL));
    assert(dex_known(&a.book,id,true) && !boxes_count(&a.boxes,0));
    assert(a.growth.boxed==(count==6));
    A();assert(a.growth.screen==GROW_TYPING);
    A();A();B();A();assert(!strcmp(a.growth.name,"Aa"));
    KEY(.start=true);
    PartyMon caught;
    if(count==6) {
        assert(a.growth.screen==GROW_BOXED && boxes_get(&a.boxes,0,0,&caught));
        assert(a.party.count==6);
        assert(boxes_deposit(&a.boxes,&a.party,5,0,BOX_ANY)==BOX_OK);
        assert(boxes_withdraw(&a.boxes,&a.party,0,0)==BOX_OK);
        assert(!memcmp(caught.nickname,a.party.slot[5].nickname,PARTY_NAME_SIZE));
    } else {
        assert(a.party.count==count+1);
        caught=a.party.slot[count];
    }
    assert(party_species(&caught)==id && party_ball(&caught)==BAG_MASTER_BALL);
    char name[PARTY_NAME_SIZE];
    party_name(&caught,name);
    assert(!strcmp(name,"Aa"));
    advance();
}
static void evolution(bool cancel) {
    reset();
    PartyMon *m=add(BD_CHARMANDER,15);
    party_set_nickname(m,"Sparks");
    assert(bag_add(&a.bag,BAG_RARE_CANDY,1));
    choose_item(BAG_RARE_CANDY);
    assert(a.mode==PLAY_GROWTH && a.growth.screen==GROW_LEVEL);
    assert(m->bytes[PM_LEVEL]==16 && !bag_quantity(&a.bag,BAG_RARE_CANDY));
    for(int i=0;i<20 && a.growth.screen!=GROW_LOOK;i++)A();
    assert(a.growth.screen==GROW_LOOK && a.growth.target==BD_CHARMELEON);
    A();assert(a.growth.screen==GROW_CHANGE && g.cue==MUSIC_EVOLUTION);
    if(cancel) {B();assert(a.growth.screen==GROW_STOPPED);}
    advance();
    assert(a.pack.screen==PACK_LIST);
    assert(party_species(m)==(cancel?BD_CHARMANDER:BD_CHARMELEON));
    char name[PARTY_NAME_SIZE];
    party_name(m,name);assert(!strcmp(name,"Sparks"));
    assert(dex_known(&a.book,BD_CHARMELEON,true)!=cancel);
}
static void stone(void) {
    reset();
    PartyMon *m=add(BD_EEVEE,9);
    assert(bag_add(&a.bag,BAG_WATER_STONE,1));
    choose_item(BAG_WATER_STONE);
    assert(a.growth.screen==GROW_LOOK && a.growth.target==BD_VAPOREON);
    B();B(); // Cannot use B to duplicate or cancel a stone.
    assert(a.growth.screen==GROW_CHANGE);
    advance();
    assert(party_species(m)==BD_VAPOREON && !bag_quantity(&a.bag,BAG_WATER_STONE));
    char name[PARTY_NAME_SIZE];
    party_name(m,name);assert(!strcmp(name,"Vaporeon"));
}
static void eggs(void) {
    reset();
    add(BD_PICHU,1);add(BD_TOGEPI,1);
    progression_eggs(&a,&g,3);
    assert(a.growth.screen==GROW_HATCH);
    advance();
    assert(dex_known(&a.book,BD_PICHU,true) && dex_known(&a.book,BD_TOGEPI,true));
}
static void field_items(void) {
    reset();
    add(BD_PIKACHU,27);
    assert(bag_add(&a.bag,BAG_MAX_REPEL,2) && bag_add(&a.bag,BAG_SUPER_LURE,1));
    choose_item(BAG_MAX_REPEL);
    assert(a.pack.notice && a.repel==250);A();
    choose_item(BAG_MAX_REPEL);
    assert(a.pack.notice && bag_quantity(&a.bag,BAG_MAX_REPEL)==1);A();
    choose_item(BAG_SUPER_LURE);
    assert(!a.repel && a.lure==200);A();
    assert(bag_add(&a.bag,BAG_EXP_SHARE,1));
    choose_item(BAG_EXP_SHARE);assert(a.exp_share);A();
    choose_item(BAG_EXP_SHARE);assert(!a.exp_share);A();
    assert(bag_add(&a.bag,BAG_GOOD_ROD,1));
    g.sailing=true;g.x=1;g.z=1;
    choose_item(BAG_GOOD_ROD);
    assert(a.mode==PLAY_FIELD && a.pack.notice && strstr(a.pack.notice,"shore"));
}
static int field_option(const char *label,bool use) {
    Pack *p=&a.pack;
    pack_open(p,NULL,false);
    A();assert(p->screen==PACK_MEMBER);
    const char *names[PACK_CHOICES];
    int n=pack_choices(p,names),choice=-1;
    for(int i=0;i<n;i++)if(!strcmp(label,names[i])) {
        assert(choice<0);
        choice=i;
    }
    if(use) {assert(choice>=0);p->choice=choice;A();}
    else {B();B();assert(p->screen==PACK_CLOSED);}
    return choice<0?0:n;
}
static void travel(void) {
    assert(a.notice && !a.pack.screen && a.pack.field_action);
    if(a.pack.field_action==PACK_TELEPORT) {
        for(int i=0;i<14 && a.notice;i++)KEY(0);
    } else {KEY(0);assert(a.notice);A();}
    assert(g.sfx==SFX_WARP_TO && !a.notice && a.story.wait>0);
    for(int i=0;i<6 && a.pack.field_action;i++)KEY(.start=true);
    assert(!a.pack.field_action && !a.story.wait && g.sfx==SFX_WARP_FROM);
    assert(!g.map && !g.sailing && !a.steps && !a.chain);
    assert(a.last_area==g.area && field_district==g.district);
    assert(!solid(tile(g.x,g.z)));
    g.crossing=false; // main.c handles field priming
}
static void field_moves(void) {
    reset();
    PartyMon *p=add(BD_SQUIRTLE,7);
    add(BD_CHANSEY,27);
    assert(!field_option("Dig",false));
    assert(bag_add(&a.bag,BAG_TM_DIG,1) && bag_add(&a.bag,BAG_ESCAPE_ROPE,2));
    assert(field_option("Dig",false));
    p->bytes[PM_FORM]|=PARTY_EGG;
    assert(!field_option("Dig",false));
    p->bytes[PM_FORM]&=~PARTY_EGG;
    choose_item(BAG_ESCAPE_ROPE);
    assert(a.pack.notice && !a.pack.field_action && bag_quantity(&a.bag,BAG_ESCAPE_ROPE)==2);
    A();B();
    field_option("Dig",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();
    a.islands.flags=IS_ROCKETS|IS_LAPRAS;
    a.islands.wins=7;
    a.islands.center=ROOM_MIKAN_CENTER;
    a.islands.last_heal=ROOM_ROUTE_52_CENTER;
    a.islands.cave_block=BAG_GRASSY_BLOCK;
    a.islands.held_block=BAG_GRASSY_BLOCK+1;
    Islands before=a.islands;
    field_arrive(&g,ALTERING_CAVE);g.crossing=false;
    a.chain=9;a.steps=4;
    Party team=a.party;
    field_option("Dig",true);travel();
    assert(g.area==TANGELO && g.x>shore_x(TANGELO,6)-.1f && g.x<shore_x(TANGELO,6)+.1f);
    assert(g.z>=shore_z(TANGELO,7) && g.z<shore_z(TANGELO,8));
    assert(shore_hidden(&g,shore_find(TANGELO,LOCAL,4)));
    assert(!memcmp(&a.party,&team,sizeof(team)) && bag_quantity(&a.bag,BAG_TM_DIG)==1);
    assert(bag_quantity(&a.bag,BAG_ESCAPE_ROPE)==2 && !memcmp(&a.islands,&before,sizeof(before)));
    float x=g.x,z=g.z;
    BattleMon m;
    party_read(p,&m);
    m.move[0]=BD_DIG;m.move[1]=BD_TELEPORT;m.move[2]=BD_SWEET_SCENT;m.move[3]=BD_MILK_DRINK;
    memset(m.pp,0,sizeof(m.pp));m.item=BAG_ORAN_BERRY;m.hp=1;m.status=BS_BURN;
    party_write(p,&m);party_reconcile(&a.party);
    // Three menu actions, all four moves once, then Cancel. There are no HMs here.
    assert(field_option("Dig",false)==8);
    team=a.party;
    field_arrive(&g,ALTERING_CAVE);g.crossing=false;
    field_option("Teleport",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();
    a.partner_event=true;
    field_option("Dig",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();
    choose_item(BAG_ESCAPE_ROPE);travel();
    assert(g.area==TANGELO && g.x==x && g.z==z);
    assert(bag_quantity(&a.bag,BAG_ESCAPE_ROPE)==1 && !memcmp(&a.islands,&before,sizeof(before)));
    field_option("Teleport",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();
    a.partner_event=false;
    static const int spawn[][4]={
        {ROOM_MIKAN_CENTER,MIKAN,7,30},{ROOM_TANGELO_CENTER,TANGELO,15,8},
        {ROOM_ROUTE_52_CENTER,ROUTE52,9,54},{0,VALENCIA,3,3}
    };
    for(int i=0;i<4;i++) {
        a.islands.center=spawn[i][0];
        before=a.islands;
        g.sailing=g.map=true;
        field_option("Teleport",true);travel();
        assert(!memcmp(&a.party,&team,sizeof(team)) && !memcmp(&a.islands,&before,sizeof(before)));
        assert(g.area==spawn[i][1] && (g.visited&(1u<<g.area)));
        if(!a.islands.center) {
            assert(a.mode==PLAY_ROOM && a.story.room==ROOM_HOME_2F);
            assert(a.story.hero.x==3 && a.story.hero.z==3 && a.story.room_reveal==3);
        } else {
            assert(a.mode==PLAY_FIELD && a.story.room==ROOM_OUTSIDE);
            assert(g.x==shore_x(g.area,spawn[i][2]) && g.z==shore_z(g.area,spawn[i][3]));
        }
    }
    field_option("Teleport",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();
    field_option("Sweet Scent",true);A();
    assert(a.mode==PLAY_ROOM && a.notice && !a.pack.field_action);
}
static void use_scent(void) {
    for(int test=0;test<4;test++) {
        reset();
        PartyMon *p=add(BD_ODDISH,65);
        add(BD_CHARMANDER,15);
        BattleMon m;
        party_read(p,&m);m.move[0]=BD_SWEET_SCENT;m.pp[0]=0;
        party_write(p,&m);party_reconcile(&a.party);
        a.repel=125;
        a.partner_event=test==3;
        field_arrive(&g,test==3?ALTERING_CAVE:ROUTE);
        g.crossing=false;
        if(test==0) {
            assert(!g.sailing && tile(g.x,g.z)!='g' && ground_at(g.x,g.z)!='a');
        } else if(test==1) {
            for(int z=0;z<HEIGHT && tile(g.x,g.z)!='g';z++)
                for(int x=ROUTE_X;x<TOWN_X;x++)if(tile(x,z)=='g') {g.x=x+.5f;g.z=z+.5f;break;}
            assert(tile(g.x,g.z)=='g');
        } else if(test==2)g.sailing=true;
        else a.islands.cave_block=BAG_GRASSY_BLOCK;
        field_option("Sweet Scent",true);
        assert(a.notice && a.pack.field_action==PACK_SCENT);A();
        assert(!a.pack.field_action && a.repel==125 && !a.pack.screen);
        if(!test) {assert(a.mode==PLAY_FIELD && a.notice);B();continue;}
        Battle *b=&a.duel.battle;
        assert(a.mode==PLAY_BATTLE && !a.notice && b->doubles==(test==3));
        assert(b->location==(test==3?4:2) && b->location==b->wild.bytes[PM_LOCATION]);
        assert(b->surfing==(test==2) && !b->fishing);
        if(test==3)assert(b->environment==BENV_CAVE && party_species(&b->wild)==BD_PINECO &&
                          party_species(&b->wild_partner)==BD_PINECO);
    }
}
static void candy(void) {
    reset();
    PartyMon *mon=add(BD_RATTATA,96);
    Pack *p=&a.pack;
    assert(bag_add(&a.bag,BAG_RARE_CANDY,10));
    choose_item(BAG_RARE_CANDY);
    assert(p->screen==PACK_QUANTITY && p->quantity==1 && pack_candy_limit(p)==4);
    KEY(.reset=true);
    assert(pack_candy_level(p)==100 && p->quantity==4);
    B();assert(p->screen==PACK_USE && bag_quantity(&a.bag,BAG_RARE_CANDY)==10);
    A();KEY(.up=1);
    assert(pack_candy_level(p)==98);
    A();
    assert(a.mode==PLAY_GROWTH && mon->bytes[PM_LEVEL]==98);
    assert(bag_quantity(&a.bag,BAG_RARE_CANDY)==8);
    advance();
    reset();
    mon=add(BD_PIKACHU,25);
    assert(bag_add(&a.bag,BAG_EXP_CANDY_XL,99));
    choose_item(BAG_EXP_CANDY_XL);
    assert(p->screen==PACK_QUANTITY && pack_candy_limit(p)<99);
    KEY(.hour_step=1);
    assert(p->quantity==11);
    unsigned next=pack_candy_level(p);
    A();
    assert(a.mode==PLAY_GROWTH && mon->bytes[PM_LEVEL]==next);
    assert(bag_quantity(&a.bag,BAG_EXP_CANDY_XL)==88);
    advance();
}
static void map_growth(void) {
    // Real Bag path through both Sliggoo lines. The landmark also decides
    // the extra friendship for a level gained where the member was caught.
    for(int i=0;i<3;i++) {
        reset();
        field_arrive(&g,i==1?JUNGLE:MIKAN);
        g.crossing=false;
        g.weather.choice=i==0?SKY_RAIN:i==1?SKY_STORM:SKY_AUTO;
        PartyMon *m=add(i==1?BD_SLIGGOO_HISUI:BD_SLIGGOO,49);
        m->bytes[PM_LOCATION]=i==2?2:encounter_landmark(g.area);
        m->bytes[PM_HAPPINESS]=70;
        assert(bag_add(&a.bag,BAG_RARE_CANDY,1));
        choose_item(BAG_RARE_CANDY);
        assert(a.mode==PLAY_GROWTH && a.growth.screen==GROW_LEVEL);
        assert(a.growth.context.landmark==(i==1?7:9));
        assert(m->bytes[PM_HAPPINESS]==(i==2?75:80));
        advance();
        assert(party_species(m)==(i==0?BD_GOODRA:i==1?BD_GOODRA_HISUI:BD_SLIGGOO));
    }
    // Post-battle and Candy use the same source weather. Battle-only rain,
    // the preview dial, a storm outside the Gym and a cave cannot qualify.
    for(int i=0;i<5;i++) {
        reset();
        field_arrive(&g,i==3?ALTERING_CAVE:MIKAN);
        g.weather.choice=i<2?SKY_AUTO:SKY_STORM;
        if(i==1)g.weather.preview=SKY_RAIN;
        if(i==2) {a.mode=PLAY_ROOM;a.story.room=ROOM_MIKAN_GYM;}
        PartyMon *m=add(BD_SLIGGOO,49);
        progression_prepare(&a);
        assert(bag_add(&a.bag,BAG_RARE_CANDY,1));
        assert(bag_candy(&a.bag,BAG_RARE_CANDY,m,1,100));
        a.duel.battle.weather=i==0?BW_RAIN:BW_CLEAR;
        a.duel.battle.result=BATTLE_WON;
        progression_after(&a,&g);
        if(i==4) {
            assert(a.mode==PLAY_GROWTH && a.growth.target==BD_GOODRA);
            advance();
            assert(party_species(m)==BD_GOODRA);
        } else {
            assert(a.mode==(i==2?PLAY_ROOM:PLAY_FIELD));
            assert(party_species(m)==BD_SLIGGOO);
        }
    }
}
static void share(unsigned id,unsigned move) {
    reset();
    PartyMon *src=add(id,35),*dst=add(BD_RATTATA,22);
    BattleMon m,t;
    party_read(src,&m);
    party_read(dst,&t);
    m.move[0]=move;
    m.pp[0]=bd_move(move)->pp;
    m.item=BAG_ORAN_BERRY;
    t.hp=1;
    party_write(src,&m);
    party_write(dst,&t);
    Pack *p=&a.pack;
    pack_open(p,NULL,false);
    A();assert(p->screen==PACK_MEMBER);
    const char *words[PACK_CHOICES];
    int n=pack_choices(p,words);
    assert(n==5 && !strcmp(words[3],move==BD_MILK_DRINK?"Milk Drink":"Softboiled"));
    KEY(.up=1);KEY(0);KEY(.up=1);A();
    assert(p->screen==PACK_SHARE && p->origin==0 && p->mon==1);
    B();assert(p->mon==0 && p->screen==PACK_PARTY);
    A();KEY(.up=1);KEY(0);KEY(.up=1);A();A();
    assert(p->screen==PACK_PARTY && p->notice && !p->mon);
    BattleMon after;
    party_read(src,&after);
    assert(after.hp==m.max_hp-m.max_hp/5 && after.pp[0]==m.pp[0]);
    party_read(dst,&after);
    assert(after.hp==1+m.max_hp/5 || after.hp==t.max_hp);
}
static void shadow_contacts(void) {
    for(int kind=SHADOW_SKY;kind<=SHADOW_DEPTHS;kind++) {
        reset();
        a.starter=BD_BLASTOISE;
        add(BD_BLASTOISE,55);
        field_arrive(&g,ROUTE);
        g.roaming=true;
        RouteShadow object;
        for(int i=0;i<720;i++) {
            g.time=i/30.f;
            assert(route_shadow(&g,kind,&object));
            assert(tile(object.x,object.z)==(kind==SHADOW_SKY?':':'~'));
        }
        g.x=object.x;g.z=object.z;
        g.sailing=kind==SHADOW_DEPTHS;
        a.repel=20;
        KEY(0);
        assert(a.ambush==kind && a.notice && g.sfx==SFX_RAZOR_WIND);
        assert(!route_shadow(&g,kind,&object));
        for(int i=0;i<18 && a.mode==PLAY_FIELD;i++)KEY(0);
        Duel *d=&a.duel;
        assert(a.mode==PLAY_BATTLE && d->ambush==kind && !a.ambush);
        assert(!d->battle.doubles && !d->battle.fishing && a.transition>0);
        int id=d->battle.mon[1].species;
        if(kind==SHADOW_SKY) {
            assert(id==BD_WINGULL || id==BD_SPEAROW || id==BD_CHATOT);
            assert(!strcmp(d->line[1],"down from the sky!"));
        } else {
            assert(id==BD_REMORAID && d->battle.surfing);
            assert(!strcmp(d->line[1],"from the depths!"));
        }
        assert(dex_known(&a.book,id,false));
        for(int i=0;i<600 && d->battle.phase!=BATTLE_CHOICE;i++)KEY(0);
        assert(d->battle.phase==BATTLE_CHOICE);
        d->command=CMD_RUN;
        A();
        for(int i=0;i<600 && a.mode==PLAY_BATTLE;i++)KEY(0);
        assert(a.mode==PLAY_FIELD && !a.ambush && g.shadows_taken==kind);
        KEY(0);
        assert(!route_shadow(&g,kind,&object) && !a.ambush);
        field_arrive(&g,VALENCIA);KEY(0);
        field_arrive(&g,ROUTE);KEY(0);
        assert(route_shadow(&g,kind,&object));
    }
}
int main(void) {
    field_moves();use_scent();
    shadow_contacts();
    capture(6);capture(1);
    evolution(true);evolution(false);
    stone();eggs();field_items();candy();map_growth();
    share(BD_CHANSEY,BD_SOFTBOILED);share(BD_MILTANK,BD_MILK_DRINK);
    adventure_free(&a);
    puts("Field: catch, name, box, withdraw, level up, evolve, cancel, hatch and item use passed");
}
