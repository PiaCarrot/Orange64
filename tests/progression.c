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
static void capture(int count,bool skip) {
    reset();
    a.menu.skip_nicknames=skip;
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
    char original[PARTY_NAME_SIZE];
    party_name(&b->wild,original);
    assert(*original);
    assert(id && dex_known(&a.book,id,false));
    a.duel.command=CMD_BAG;
    A();assert(a.pack.screen==PACK_LIST);
    choose_item(BAG_MASTER_BALL);
    assert(!a.pack.screen && !a.pack.notice);
    for(int i=0;i<800 && a.mode==PLAY_BATTLE;i++)KEY(.action=duel_prompt(&a.duel));
    assert(!a.care.poison && !bag_quantity(&a.bag,BAG_MASTER_BALL));
    assert(dex_known(&a.book,id,true));
    assert(a.growth.boxed==(count==6));
    assert(a.mode==PLAY_GROWTH && a.growth.screen==GROW_ENTRY && !a.growth.new_form);
    assert(g.cry==id && progression_member(&a)==(count==6?&b->wild:&a.party.slot[count]));
    // The catch remains on the page, even with nicknames disabled. Do
    // not deposit a boxed catch or accept the last battle press twice.
    A();assert(a.growth.screen==GROW_ENTRY);
    KEY(.reset=true,.orbit=1);assert(a.growth.imperial && a.growth.yaw>0);
    KEY(.team=true);assert(g.cry==id && !boxes_count(&a.boxes,0));
    KEY(.reset=true);assert(!a.growth.imperial && !g.cry);
    if(skip)B();else A();
    if(!skip) {
        assert(a.mode==PLAY_GROWTH && a.growth.screen==GROW_NAME && !boxes_count(&a.boxes,0));
        A();assert(a.growth.screen==GROW_TYPING);
        A();A();B();A();assert(!strcmp(a.growth.name,"Aa"));
        KEY(.start=true);
    } else assert(a.mode==(count==6?PLAY_GROWTH:PLAY_FIELD));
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
    assert(!strcmp(name,skip?original:"Aa"));
    advance();
}
static void first_entry(void) {
    // Real and shared forms, the ordinary 400 and both sets of stars.
    const int ids[]={BD_MEOWTH_ALOLA,BD_MEOWTH,BD_MEOWTH_GALAR,BD_MEOWTH_ALOLA,
        BD_MELTAN,BD_MEW,BD_STEELIX_CRYSTAL_MEGA,BD_STEELIX_CRYSTAL};
    FieldDex book={0};
    for(unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++) {
        reset();
        a.book=book;
        a.menu.skip_nicknames=true;
        unsigned id=ids[i];
        unsigned count=book.dex_caught;
        add(BD_BLASTOISE,50);
        progression_prepare(&a);
        PartyMon *m=add(id,22);
        m->bytes[PM_PERSONALITY]|=PARTY_SHINY;
        dex_see(&a.book,id,false);
        a.duel.battle.result=BATTLE_CAUGHT;
        progression_after(&a,&g);
        if(i==3 || i==7)assert(a.mode==PLAY_FIELD);
        else {
            assert(a.growth.screen==GROW_ENTRY && a.mode==PLAY_GROWTH);
            assert(a.growth.new_form==(i==1 || i==2));
            assert(party_shiny(progression_member(&a)) && g.cry==id);
            KEY(0);KEY(0);KEY(.start=true);
            assert(a.mode==PLAY_FIELD);
        }
        assert(a.book.dex_caught==count+(!bd_dex_mark(bd_base_species(id)) && i!=1 && i!=2 && i!=3 && i!=7));
        book=a.book;
    }
    reset();
    a.dex=false;
    add(BD_BULBASAUR,10);
    progression_prepare(&a);
    add(BD_MEOWTH,12);
    a.duel.battle.result=BATTLE_CAUGHT;
    progression_after(&a,&g);
    assert(a.mode==PLAY_GROWTH && a.growth.screen==GROW_NAME && dex_registered(&a.book,BD_MEOWTH,true));
    B();assert(a.mode==PLAY_FIELD);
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
static void eggs(bool skip) {
    reset();
    a.menu.skip_nicknames=skip;
    add(BD_PICHU,1);add(BD_TOGEPI,1);
    progression_eggs(&a,&g,3);
    assert(a.growth.screen==GROW_HATCH);
    int hatch=0,prompts=0;
    for(int i=0;i<600 && a.mode==PLAY_GROWTH;i++) {
        if(a.growth.screen==GROW_HATCHED)hatch++;
        if(a.growth.screen==GROW_NAME) {prompts++;B();}
        else A();
    }
    assert(hatch==2 && prompts==(skip?0:2) && a.mode==PLAY_FIELD);
    assert(dex_known(&a.book,BD_PICHU,true) && dex_known(&a.book,BD_TOGEPI,true));
}
static void spray_step(bool lure) {
    if(lure)a.lure=1;
    else a.repel=1;
    a.steps=SPAN-.01f;
    KEY(.up=1,.digital=true);
    assert(a.steps<SPAN-.01f && a.mode==PLAY_FIELD && a.pack.screen==PACK_CLOSED);
}
static void auto_sprays(bool lure) {
    reset();
    add(BD_PIKACHU,27);
    const int base=lure?BAG_LURE:BAG_REPEL,super=lure?BAG_SUPER_LURE:BAG_SUPER_REPEL,
              max=lure?BAG_MAX_LURE:BAG_MAX_REPEL,other=lure?BAG_MAX_REPEL:BAG_MAX_LURE;
    const char *off=lure?"The Lure wore off.":"Repel's effect wore off.";
    assert(bag_add(&a.bag,base,1) && bag_add(&a.bag,other,1) && bag_add(&a.bag,super,1));
    assert(bag_add(&a.bag,max,2) && bag_pc_add(&a.bag,max,1));
    assert(!a.menu.auto_repel);
    spray_step(lure);
    assert(a.notice && !strcmp(a.notice,off) && !a.repel && !a.lure && bag_quantity(&a.bag,max)==2);
    A();
    a.menu.auto_repel=true;
    const int duration[]={250,250,200,100},item[]={max,max,super,base};
    for(int i=0;i<4;i++) {
        spray_step(lure);
        assert((lure?a.lure:a.repel)==duration[i] && !(lure?a.repel:a.lure));
        assert(!a.notice && !a.pack.notice && bag_quantity(&a.bag,item[i])==(i==0));
    }
    spray_step(lure);
    assert(a.notice && !strcmp(a.notice,off) && !a.repel && !a.lure);
    assert(bag_quantity(&a.bag,other)==1 && bag_pc_quantity(&a.bag,max)==1);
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
    int field=0;
    while(field<n && strcmp(names[field],"Field"))field++;
    if(field==n) {assert(!use);B();B();assert(!p->screen);return 0;}
    p->choice=field;A();assert(p->screen==PACK_FIELD_MENU);
    n=pack_choices(p,names);
    for(int i=0;i<n;i++)if(!strcmp(label,names[i])) {
        assert(choice<0);
        choice=i;
    }
    if(use) {assert(choice>=0);p->choice=choice;A();}
    else {B();assert(p->choice==field);B();B();assert(p->screen==PACK_CLOSED);}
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
    assert(a.pack.notice && !a.pack.field_action);A();B();B();B();assert(!a.pack.screen);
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
    // The field submenu has four learned moves once each, then Back.
    assert(field_option("Dig",false)==5);
    team=a.party;
    field_arrive(&g,ALTERING_CAVE);g.crossing=false;
    field_option("Teleport",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();B();assert(!a.pack.screen);
    a.partner_event=true;
    field_option("Dig",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();B();assert(!a.pack.screen);
    choose_item(BAG_ESCAPE_ROPE);travel();
    assert(g.area==TANGELO && g.x==x && g.z==z);
    assert(bag_quantity(&a.bag,BAG_ESCAPE_ROPE)==1 && !memcmp(&a.islands,&before,sizeof(before)));
    field_option("Teleport",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();B();assert(!a.pack.screen);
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
        assert(g.area==spawn[i][1] && field_visited(&g.visited,g.area));
        if(!a.islands.center) {
            assert(a.mode==PLAY_ROOM && a.story.room==ROOM_HOME_2F);
            assert(a.story.hero.x==3 && a.story.hero.z==3 && a.story.room_reveal==3);
        } else {
            assert(a.mode==PLAY_FIELD && a.story.room==ROOM_OUTSIDE);
            assert(g.x==shore_x(g.area,spawn[i][2]) && g.z==shore_z(g.area,spawn[i][3]));
        }
    }
    field_option("Teleport",true);
    assert(a.pack.notice && !a.pack.field_action);A();B();B();B();assert(!a.pack.screen);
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
static void level_limit_options(void) {
    // Exercise the actual quantity screen, including its preview and the
    // count removed from the Bag. Level Limits only checks earned badges.
    static const struct { bool limits,cissy,danny; int cap; } states[]={
        {true,false,false,16},{true,true,false,33},{true,false,true,33},
        {true,true,true,100},{false,false,false,100}
    };
    for(unsigned i=0;i<sizeof(states)/sizeof(*states);i++)for(int exp=0;exp<2;exp++) {
        reset();
        a.menu.level_limits=states[i].limits;
        a.menu.inverse=i&1;
        if(states[i].cissy)a.islands.flags|=IS_CISSY;
        if(states[i].danny)a.islands.east|=EAST_DANNY;
        int cap=states[i].cap;
        PartyMon *m=add(BD_PIKACHU,cap-3);
        progression_prepare(&a);
        assert(a.duel.battle.level_cap==cap && a.duel.battle.inverse==a.menu.inverse);
        int id=!exp?BAG_RARE_CANDY:cap==16?BAG_EXP_CANDY_XS:cap==33?BAG_EXP_CANDY_S:BAG_EXP_CANDY_L;
        int needed=3;
        if(exp) {
            int amount=bag_item(id)->manual;
            needed=(bd_xp(BD_PIKACHU,cap)-bd_xp(BD_PIKACHU,cap-3)+amount-1)/amount;
        }
        assert(needed>1 && needed<99 && bag_add(&a.bag,id,99));
        choose_item(id);
        assert(a.pack.screen==PACK_QUANTITY && pack_candy_limit(&a.pack)==needed);
        KEY(.reset=true);
        assert(a.pack.quantity==needed && pack_candy_level(&a.pack)==(unsigned)cap);
        A();
        assert(a.mode==PLAY_GROWTH && m->bytes[PM_LEVEL]==cap);
        advance();
        choose_item(id);
        assert(a.pack.notice && !pack_candy_limit(&a.pack) && m->bytes[PM_LEVEL]==cap);
        assert(bag_quantity(&a.bag,id)==99-needed);
    }
    // Turning limits on above the cap preserves the member's level and
    // EXP. The next Bag use immediately sees a badge or a settings change.
    for(int badge=0;badge<2;badge++) {
        reset();
        PartyMon *m=add(BD_PIKACHU,24);
        PartyMon old=*m;
        a.menu.level_limits=true;
        assert(bag_add(&a.bag,BAG_RARE_CANDY,12));
        choose_item(BAG_RARE_CANDY);
        assert(a.pack.notice && !memcmp(&old,m,sizeof(old)) && bag_quantity(&a.bag,BAG_RARE_CANDY)==12);
        B();
        if(badge)a.islands.flags|=IS_CISSY;
        else a.menu.level_limits=false;
        pack_open(&a.pack,NULL,true);
        choose_item(BAG_RARE_CANDY);
        assert(a.pack.screen==PACK_QUANTITY && pack_candy_limit(&a.pack)==(badge?9:12));
    }
    for(int inverse=0;inverse<2;inverse++) {
        reset();
        a.menu.inverse=inverse;
        a.menu.level_limits=true;
        a.islands.flags|=IS_CISSY;
        PartyMon *m=add(BD_INKAY,29);
        assert(bag_add(&a.bag,BAG_RARE_CANDY,1));
        choose_item(BAG_RARE_CANDY);
        assert(a.mode==PLAY_GROWTH && m->bytes[PM_LEVEL]==30);
        advance();
        assert(party_species(m)==(inverse?BD_MALAMAR:BD_INKAY));
    }
    puts("Level Limits passed Rare Candy and Exp. Candy menus at 16, 33 and 100, plus Inverse Mode Inkay");
}
static void capped_experience(void) {
    for(int badge=0;badge<2;badge++) {
        reset();
        a.menu.inverse=a.menu.level_limits=a.menu.skip_nicknames=true;
        a.exp_share=true;
        if(badge)a.islands.flags|=IS_CISSY;
        int cap=badge?33:16;
        unsigned maximum=bd_xp(BD_BLASTOISE,cap);
        for(int i=0;i<4;i++) {
            PartyMon *raw=add(BD_BLASTOISE,i<2?cap-1:cap+i-2);
            BattleMon m;
            party_read(raw,&m);
            if(i<2)m.exp=maximum-1;
            party_write(raw,&m);
        }
        assert(bag_add(&a.bag,BAG_EXP_SHARE,1) && bag_add(&a.bag,BAG_MASTER_BALL,1));
        g.area=ROUTE;
        for(int z=0;z<HEIGHT && tile(g.x,g.z)!='g';z++)
            for(int x=ROUTE_X;x<TOWN_X;x++)if(tile(x,z)=='g') {g.x=x+.5f;g.z=z+.5f;break;}
        for(int i=0;i<2000;i++)if(adventure_wild(&a,&g))break;
        assert(a.mode==PLAY_BATTLE);
        Battle *b=&a.duel.battle;
        assert(b->level_cap==cap && b->inverse && b->exp_share);
        for(int i=0;i<500 && b->phase!=BATTLE_CHOICE;i++)KEY(0);
        assert(b->phase==BATTLE_CHOICE);
        a.duel.command=CMD_BAG;
        A();
        choose_item(BAG_MASTER_BALL);
        for(int i=0;i<1200 && a.mode==PLAY_BATTLE;i++) {
            if(b->phase==BATTLE_LEARN_REQUIRED && !a.duel.declining)B();
            else KEY(.action=duel_prompt(&a.duel) || b->phase==BATTLE_LEARN_REQUIRED);
        }
        assert(b->result==BATTLE_CAUGHT && a.party.count==5);
        advance();
        // The lead and a reserve receive their last EXP point. The
        // capped and over-level reserves get EVs and retain their EXP.
        for(int i=0;i<4;i++) {
            BattleMon m;
            party_read(&a.party.slot[i],&m);
            assert(m.level==cap+(i==3) && m.exp==bd_xp(BD_BLASTOISE,m.level));
            assert(m.ev[0]+m.ev[1]+m.ev[2]+m.ev[3]+m.ev[4]+m.ev[5]>0);
        }
    }
    reset();
    PartyMon fish;
    assert(party_generate(&fish,BD_MAGIKARP,15,44) && boxes_encode(a.north.tank,&fish));
    memcpy(a.north.growth,fish.bytes+PM_EXP,3);
    a.menu.level_limits=true;
    assert(north_valid(&a.north));
    for(int stage=0;stage<3;stage++) {
        if(stage==1)a.islands.flags|=IS_CISSY;
        if(stage==2)a.islands.east|=EAST_DANNY;
        unsigned from=bd_xp(BD_MAGIKARP,stage==0?15:stage==1?16:33);
        unsigned to=stage==2?from+2:bd_xp(BD_MAGIKARP,stage?33:16);
        for(unsigned k=from;k<to+(stage<2);k++)north_step(&a);
        const uint8_t *n=a.north.growth;
        assert(((unsigned)n[0]<<16 | n[1]<<8 | n[2])==to);
    }
    puts("Wild catch, Exp. Share, over-level EVs and Millsweet incubator limits passed");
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
    assert(n==6 && !strcmp(words[4],"Field"));
    KEY(.up=1);KEY(0);KEY(.up=1);A();
    assert(p->screen==PACK_FIELD_MENU && pack_choices(p,words)==2);
    assert(!strcmp(words[0],move==BD_MILK_DRINK?"Milk Drink":"Softboiled"));A();
    assert(p->screen==PACK_SHARE && p->origin==0 && p->mon==1);
    B();assert(p->mon==0 && p->screen==PACK_PARTY);
    A();KEY(.up=1);KEY(0);KEY(.up=1);A();A();A();
    assert(p->screen==PACK_PARTY && p->notice && !p->mon);
    BattleMon after;
    party_read(src,&after);
    assert(after.hp==m.max_hp-m.max_hp/5 && after.pp[0]==m.pp[0]);
    party_read(dst,&after);
    assert(after.hp==1+m.max_hp/5 || after.hp==t.max_hp);
}
// Use the real Start menu and adventure input path: C-Up also handles item
// rearrangement and summary detail, and A normally plays a cry in Summary.
static void menu_keys_in_game(const char *keys) {
    while(*keys) {
        char key=*keys++;
        KEY(.start=key=='S',.team=key=='T',.action=key=='A',.cancel=key=='B',
            .reset=key=='Z',.edit_time=key=='C',.up=(key=='U')-(key=='D'),
            .right=(key=='>')-(key=='<'),.hour_step=(key=='R')-(key=='L'));
        KEY(0);
    }
}
static int menu_index(const char *label) {
    const char *rows[PACK_CHOICES];
    int n=pack_choices(&a.pack,rows);
    for(int i=0;i<n;i++)if(!strcmp(rows[i],label))return i;
    return -1;
}
static void menu_choose(const char *label) {
    int i=menu_index(label);
    assert(i>=0);
    for(int k=0;a.pack.choice!=i;k++) {assert(k<PACK_CHOICES);menu_keys_in_game("D");}
    menu_keys_in_game("A");
}
static void open_team(void) {
    field_arrive(&g,VALENCIA);
    menu_keys_in_game("ST");
    assert(a.pack.screen==PACK_PARTY && a.pack.mon==0);
}
static void machine_menu(void) {
    reset();
    bag_init(&a.bag);
    assert(bag_add(&a.bag,BAG_TM_FALSE_SWIPE,1));
    assert(bag_add(&a.bag,BAG_HM_CUT,1));
    PartyMon *raw=add(BD_CHARIZARD,41),*egg=add(BD_PIDGEY,1),*small=add(BD_CHARIZARD,14);
    egg->bytes[PM_FORM]|=PARTY_EGG;
    BattleMon m;
    party_read(raw,&m);
    m.move[0]=BD_FLY;m.move[1]=BD_TACKLE;m.move[2]=BD_STRENGTH;m.move[3]=BD_GROWL;
    for(int i=0;i<BD_MOVE_SLOTS;i++)m.pp[i]=2;
    party_write(raw,&m);
    raw->bytes[PM_PP+1]|=0x80;
    raw->bytes[PM_PP+3]|=0x40;
    party_read(small,&m);
    m.move[0]=BD_TACKLE;
    for(int i=1;i<BD_MOVE_SLOTS;i++)m.move[i]=m.pp[i]=0;
    party_write(small,&m);
    party_reconcile(&a.party);
    Party before=a.party;
    const Bag bag=a.bag;
    Pack *p=&a.pack;
    field_arrive(&g,VALENCIA);
    pack_open(p,NULL,true);
    menu_keys_in_game("AA");
    assert(p->screen==PACK_TEACH && p->machine==BAG_TM_FALSE_SWIPE);
    menu_keys_in_game("DA");
    assert(p->notice && p->screen==PACK_TEACH && bag_lesson(p->bag,p->machine,egg)==LESSON_EGG);
    menu_keys_in_game("AUA");
    assert(p->screen==PACK_COMPARE && p->move==1);
    menu_keys_in_game("UA");
    assert(p->notice && p->screen==PACK_COMPARE && p->move==0);
    menu_keys_in_game("ADA");
    assert(p->screen==PACK_FORGET && p->choice==1);
    menu_keys_in_game("AAB");
    assert(p->screen==PACK_COMPARE && p->move==1);
    assert(!memcmp(&before,&a.party,sizeof(before)) && !memcmp(&bag,&a.bag,sizeof(bag)));
    menu_keys_in_game("A<A");
    assert(p->notice && strstr(p->notice,"False Swipe") && p->screen==PACK_LIST);
    assert(party_move_id(raw,0)==BD_FLY && party_move_id(raw,1)==BD_FALSE_SWIPE);
    assert(raw->bytes[PM_PP+1]==bd_move(BD_FALSE_SWIPE)->pp && raw->bytes[PM_PP+3]==0x42);
    menu_keys_in_game("AAAA");
    assert(p->notice && p->screen==PACK_TEACH && strstr(p->notice,"Already"));
    menu_keys_in_game("ABDAADDA");
    assert(p->screen==PACK_COMPARE && p->machine==BAG_HM_CUT && p->move==1);
    menu_keys_in_game("A");
    assert(p->notice && p->screen==PACK_LIST && party_move_id(small,0)==BD_TACKLE &&
           party_move_id(small,1)==BD_CUT && !party_move_id(small,2));
    assert(!memcmp(&bag,&a.bag,sizeof(bag)));
    // A stale confirmation must never drop a different move.
    menu_keys_in_game("AAAUUAA");
    assert(p->screen==PACK_FORGET && p->mon==0 && p->move==1);
    assert(party_swap_moves(raw,1,3));
    before=a.party;
    menu_keys_in_game("<A");
    assert(p->notice && p->screen==PACK_TEACH && !memcmp(&a.party,&before,sizeof(before)));
}
static void party_move_menu(void) {
    reset();
    Pack *p=&a.pack;
    PartyMon *raw=add(BD_SQUIRTLE,29),*egg=add(BD_PIDGEY,1),*other=add(BD_RATTATA,2);
    egg->bytes[PM_FORM]|=PARTY_EGG;
    BattleMon m;
    party_read(other,&m);
    for(int i=1;i<4;i++)m.move[i]=m.pp[i]=0;
    party_write(other,&m);
    party_read(raw,&m);
    // Tackle and Dive have the same low byte. Include a used-up move,
    // two different PP Up counts and an HM to catch partial slot swaps.
    m.move[0]=BD_TACKLE;m.move[1]=BD_SURF;m.move[2]=BD_DIVE;m.move[3]=BD_SHELL_SMASH;
    m.pp[0]=4;m.pp[1]=0;m.pp[2]=2;m.pp[3]=7;
    party_write(raw,&m);
    raw->bytes[PM_PP]|=0x80;raw->bytes[PM_PP+2]|=0xc0;
    party_reconcile(&a.party);
    Party before=a.party;
    assert(!party_swap_moves(egg,0,1) && !party_swap_moves(other,0,1));
    assert(!party_swap_moves(raw,-1,1) && !party_swap_moves(raw,0,4));
    assert(!strcmp(party_nature_name(3),"Adamant") && !strcmp(party_nature_name(31),"?"));
    open_team();
    menu_keys_in_game("A");menu_choose("Moves");
    assert(p->screen==PACK_MOVES && p->move==0 && p->origin<0);
    menu_keys_in_game("U");
    assert(p->move==3);
    menu_keys_in_game("DARDDB");
    assert(!p->mon && !p->move && p->origin<0 && !memcmp(&before,&a.party,sizeof(before)));
    menu_keys_in_game("ADDA");
    assert(p->move==2 && p->origin<0 && !p->mon);
    party_read(raw,&m);
    assert(m.move[0]==BD_DIVE && m.move[2]==BD_TACKLE && m.pp[0]==2 && m.pp[2]==4);
    assert(raw->bytes[PM_MOVES]==before.slot[0].bytes[PM_MOVES+2]);
    assert(raw->bytes[PM_MOVES+2]==before.slot[0].bytes[PM_MOVES]);
    assert(raw->bytes[PM_PP]==0xc2 && raw->bytes[PM_PP+2]==0x84);
    assert(party_pp_max(raw,0)==party_pp_max(&before.slot[0],2));
    assert(party_pp_max(raw,2)==party_pp_max(&before.slot[0],0));
    menu_keys_in_game("AUUARRA");
    assert(p->mon==2 && !p->move && p->origin<0 && !memcmp(&before,&a.party,sizeof(before)));
    menu_keys_in_game("L");
    assert(!p->mon);
    menu_keys_in_game("RB");
    assert(p->screen==PACK_PARTY && p->mon==2);
    menu_keys_in_game("UA");
    assert(p->mon==1 && menu_index("Moves")==-1 && menu_index("Item")==-1);
    menu_choose("Switch");menu_keys_in_game("DB");
    assert(p->screen==PACK_PARTY && p->mon==1 && !memcmp(&before,&a.party,sizeof(before)));
    menu_keys_in_game("UAAZ");
    assert(p->screen==PACK_SUMMARY && p->summary_page==SUMMARY_STATS && !p->detail);
    menu_keys_in_game("Z");
    assert(p->summary_page==SUMMARY_MEMO);
    menu_keys_in_game("U");
    assert(p->summary_page==SUMMARY_STATS);
    menu_keys_in_game("T");
    assert(p->detail);
    menu_keys_in_game("BB");
    assert(p->screen==PACK_PARTY);
    Battle *battle=&a.duel.battle;
    battle->phase=BATTLE_SWITCH_REQUIRED;
    pack_open(p,battle,false);
    pack_update(p,&(MenuInput){.ok=true});
    assert(menu_index("Switch")==0 && menu_index("Summary")==1);
    assert(menu_index("Moves")==-1 && menu_index("Item")==-1);
}
static void full_member_menu(void) {
    reset();
    PartyMon *mon=add(BD_MEW,40);
    add(BD_SQUIRTLE,8);
    BattleMon m;
    party_read(mon,&m);
    m.move[0]=BD_DIG;m.move[1]=BD_TELEPORT;m.move[2]=BD_SWEET_SCENT;m.move[3]=BD_MILK_DRINK;
    m.item=BAG_ORAN_BERRY;
    party_write(mon,&m);
    assert(bag_add(&a.bag,BAG_HM_FLY,1) && bag_add(&a.bag,BAG_HM_SURF,1));
    assert(bag_add(&a.bag,BAG_HM_DIVE,1) && bag_add(&a.bag,BAG_TM_DIG,1));
    open_team();
    menu_keys_in_game("A");
    static const char *const rows[]={"Summary","Switch","Moves","Item","Field","Back"};
    for(int i=0;i<6;i++) {
        assert(a.pack.choice==i && menu_index(rows[i])==i);
        menu_keys_in_game("D");
    }
    assert(!a.pack.choice);
    menu_choose("Field");
    static const char *const actions[]={"Dig","Teleport","Sweet Scent","Milk Drink","Fly","Surf","Dive","Back"};
    for(int i=0;i<8;i++) {
        assert(a.pack.choice==i && menu_index(actions[i])==i);
        menu_keys_in_game("D");
    }
    assert(!a.pack.choice);
    menu_keys_in_game("UA");
    assert(a.pack.screen==PACK_MEMBER && a.pack.choice==menu_index("Field"));
    menu_keys_in_game("B");
    assert(a.pack.screen==PACK_PARTY);
}
static void party_item_menu(void) {
    reset();
    Pack *p=&a.pack;
    add(BD_PIDGEY,7);
    PartyMon *mon=add(BD_SQUIRTLE,9),*egg=add(BD_RATTATA,1);
    egg->bytes[PM_FORM]|=PARTY_EGG;
    party_reconcile(&a.party);
    const int ids[]={BAG_ORAN_BERRY,BAG_SITRUS_BERRY,BAG_POTION,BAG_SEA_MAP,BAG_TM_DIG,BAG_FLOWER_MAIL};
    for(int i=0;i<6;i++)assert(bag_add(&a.bag,ids[i],1));
    Bag bag=a.bag;
    Party party=a.party;
    open_team();
    menu_keys_in_game("DA");menu_choose("Item");menu_choose("Take");
    assert(p->screen==PACK_ITEM && p->notice && p->mon==1);
    menu_keys_in_game("BB");
    assert(p->screen==PACK_MEMBER && menu_index("Item")==p->choice);
    menu_keys_in_game("AATCZ");
    assert(p->screen==PACK_OFFER && p->mon==1 && p->pocket==BAG_MEDICINE);
    menu_keys_in_game("B");
    assert(p->screen==PACK_ITEM && p->choice==0 && p->mon==1);
    menu_keys_in_game("ALLLA");
    assert(p->pocket==BAG_KEY && p->notice);
    menu_keys_in_game("BRA");
    assert(p->pocket==BAG_TMS && p->notice);
    assert(!memcmp(&a.bag,&bag,sizeof(bag)) && !memcmp(&a.party,&party,sizeof(party)));
    menu_keys_in_game("BRA");
    assert(p->screen==PACK_PARTY && p->mon==1 && p->notice && party_item(mon)==BAG_ORAN_BERRY);
    assert(!bag_quantity(&a.bag,BAG_ORAN_BERRY) && strstr(p->notice,"Oran"));
    bag=a.bag;party=a.party;
    menu_keys_in_game("BA");menu_choose("Item");menu_choose("Give");menu_keys_in_game("A");
    assert(p->screen==PACK_EXCHANGE && p->choice==1 && p->held==BAG_ORAN_BERRY && p->offered==BAG_SITRUS_BERRY);
    menu_keys_in_game("AAB");
    assert(p->screen==PACK_OFFER && pack_item(p)==BAG_SITRUS_BERRY && p->mon==1);
    assert(!memcmp(&a.bag,&bag,sizeof(bag)) && !memcmp(&a.party,&party,sizeof(party)));
    menu_keys_in_game("A<A");
    assert(p->screen==PACK_PARTY && p->notice && party_item(mon)==BAG_SITRUS_BERRY);
    assert(!bag_quantity(&a.bag,BAG_SITRUS_BERRY) && bag_quantity(&a.bag,BAG_ORAN_BERRY)==1);
    // Hand the Sitrus Berry across the party. Refuse an Egg, cancel,
    // swap two held items, then move to a member with empty hands.
    bag=a.bag;
    PartyMon *lead=party_at(&a.party,0);
    party_set_item(lead,BAG_GARDEVOIRITE);
    party_reconcile(&a.party);
    party=a.party;
    menu_keys_in_game("BA");menu_choose("Item");menu_choose("Move");
    assert(p->screen==PACK_MOVE_ITEM && p->origin==1 && p->held==BAG_SITRUS_BERRY);
    menu_keys_in_game("DA");
    assert(p->notice && p->screen==PACK_MOVE_ITEM && p->mon==2);
    menu_keys_in_game("BB");
    assert(p->screen==PACK_ITEM && p->mon==1 && !memcmp(&party,&a.party,sizeof(party)));
    menu_keys_in_game("AUA");
    assert(p->screen==PACK_PARTY && !p->notice && !p->mon);
    assert(party_item(lead)==BAG_SITRUS_BERRY && party_item(mon)==BAG_GARDEVOIRITE);
    party_set_item(mon,BAG_NONE);
    menu_keys_in_game("A");menu_choose("Item");menu_choose("Move");menu_keys_in_game("DA");
    assert(p->screen==PACK_PARTY && !p->notice && p->mon==1);
    assert(!party_item(lead) && party_item(mon)==BAG_SITRUS_BERRY);
    assert(!memcmp(&bag,&a.bag,sizeof(bag)));
    // Reverse direction from the Bag. Refuse an Egg, then cancel even
    // after highlighting Yes. The same target and stack remain selected.
    bag=a.bag;party=a.party;
    menu_keys_in_game("ZA");menu_choose("Give");menu_keys_in_game("DA");
    assert(p->screen==PACK_GIVE && p->mon==2 && p->notice);
    menu_keys_in_game("BUA<");
    assert(p->screen==PACK_EXCHANGE && !p->choice && p->offered==BAG_ORAN_BERRY);
    menu_keys_in_game("B");
    assert(p->screen==PACK_GIVE && p->mon==1 && pack_item(p)==BAG_ORAN_BERRY);
    assert(!memcmp(&a.bag,&bag,sizeof(bag)) && !memcmp(&a.party,&party,sizeof(party)));
    menu_keys_in_game("A>A");
    assert(p->screen==PACK_LIST && p->notice && p->mon==1 && party_item(mon)==BAG_ORAN_BERRY);
    assert(pack_item(p)==BAG_SITRUS_BERRY && !bag_quantity(&a.bag,BAG_ORAN_BERRY));
    menu_keys_in_game("BZA");menu_choose("Item");menu_choose("Take");
    assert(p->notice && !party_item(mon) && bag_quantity(&a.bag,BAG_ORAN_BERRY)==1);
    menu_keys_in_game("BA");menu_choose("Item");menu_keys_in_game("ARRRRA");
    assert(p->notice && party_item(mon)==BAG_FLOWER_MAIL);
    bag=a.bag;party=a.party;
    menu_keys_in_game("BA");menu_choose("Item");menu_choose("Give");
    for(int i=0;p->pocket!=BAG_MEDICINE;i++) {assert(i<BAG_POCKETS);menu_keys_in_game("R");}
    menu_keys_in_game("A");
    assert(p->notice && strstr(p->notice,"Mail"));
    assert(!memcmp(&a.bag,&bag,sizeof(bag)) && !memcmp(&a.party,&party,sizeof(party)));
}
static void full_pocket_menu(void) {
    reset();
    Pack *p=&a.pack;
    PartyMon *mon=add(BD_RATTATA,8);
    party_set_item(mon,BAG_REVIVE);
    assert(bag_add(&a.bag,BAG_POTION,80*99));
    Bag bag=a.bag;
    Party party=a.party;
    open_team();
    menu_keys_in_game("A");menu_choose("Item");menu_choose("Take");
    assert(p->notice && strstr(p->notice,"room"));
    menu_keys_in_game("B");menu_choose("Give");menu_keys_in_game("A<A");
    assert(p->screen==PACK_OFFER && p->notice && strstr(p->notice,"room"));
    assert(!memcmp(&a.bag,&bag,sizeof(bag)) && !memcmp(&a.party,&party,sizeof(party)));
    assert(bag_remove(&a.bag,BAG_POTION,98));
    menu_keys_in_game("BA<A");
    assert(p->screen==PACK_PARTY && p->notice && party_item(mon)==BAG_POTION);
    assert(bag_quantity(&a.bag,BAG_POTION)==79*99 && bag_quantity(&a.bag,BAG_REVIVE)==1);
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
    machine_menu();
    party_move_menu();full_member_menu();party_item_menu();full_pocket_menu();
    puts("Party: controller move swaps, PP Ups, Egg skips, Give, Take, confirmation and full-pocket rollback passed");
    field_moves();use_scent();
    shadow_contacts();
    for(int i=0;i<2;i++) {capture(6,i);capture(1,i);eggs(i);auto_sprays(i);}
    first_entry();
    evolution(true);evolution(false);
    stone();field_items();candy();level_limit_options();capped_experience();map_growth();
    share(BD_CHANSEY,BD_SOFTBOILED);share(BD_MILTANK,BD_MILK_DRINK);
    adventure_free(&a);
    puts("Field: catch, name, box, withdraw, level up, evolve, cancel, hatch and item use passed");
}
