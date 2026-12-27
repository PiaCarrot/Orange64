// Link this test with battle.c, battle_data.c, party.c, bag.c and care.c.
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Party party;
static Bag bag;
static PartyMon wild;
static Battle battle;
static BattleEvent events[100];
static char messages[100][2][36];
static int count;
static uint64_t seen;
static unsigned checks;
static bool used_move[1024];

static PartyMon generate(int id,int level,uint32_t seed) {
    PartyMon p;
    assert(party_generate(&p,id,level,seed));
    return p;
}

static BattleMon read_mon(const PartyMon *p) {
    BattleMon m;
    party_read(p,&m);
    return m;
}

static void only(PartyMon *p,int move) {
    BattleMon m=read_mon(p);
    memset(m.move,0,sizeof(m.move));
    memset(m.pp,0,sizeof(m.pp));
    m.move[0]=move;
    m.pp[0]=bd_move(move)->pp;
    party_write(p,&m);
}

static void setup(int species,int level,int foe,int foe_level,uint32_t seed) {
    party_init(&party);
    PartyMon player=generate(species,level,seed+42);
    assert(party_add(&party,&player));
    wild=generate(foe,foe_level,seed+77);
    bag_init(&bag);
    assert(bag_add(&bag,BAG_POKE_BALL,5) && bag_add(&bag,BAG_POTION,3));
    battle_init(&battle,&party,&bag,seed);
}

static void inspect(void) {
    assert(battle.phase==BATTLE_EVENT && battle.event.kind!=BE_NONE);
    assert(count<(int)(sizeof(events)/sizeof(*events)));
    events[count++]=battle.event;
    if (battle.event.critical) assert(battle.event.kind==BE_DAMAGE);
    if (battle.event.kind==BE_CRITICAL) assert(count>1 && events[count-2].critical);
    if (count>1 && events[count-2].critical) assert(battle.event.kind==BE_CRITICAL);
    assert(battle.event.side<=1 && (unsigned)battle.event.kind<=BE_FIELD);
    seen|=UINT64_C(1)<<battle.event.kind;
    if (battle.event.kind==BE_USED) {
        assert(battle.event.move<sizeof(used_move) && bd_move(battle.event.move));
        used_move[battle.event.move]=true;
    }
    char *a=messages[count-1][0],*b=messages[count-1][1];
    battle_text(&battle,a,b);
    if (battle.event.kind==BE_HEAL) assert(!strstr(a," HP.") && !strstr(b," HP."));
    if (battle.event.kind==BE_DAMAGE) assert(!a[0] && !b[0]);
    else assert(a[0] && strlen(a)<36 && strlen(b)<36);
    for (int i=0;i<2;i++) {
        const BattleMon *m=battle.mon+i;
        const PartyMon *p=i?&battle.wild:party_peek(&party,battle.active);
        BattleMon saved=read_mon(p);
        assert(m->hp<=m->max_hp && m->hp==saved.hp && m->max_hp==saved.max_hp);
        assert(m->status==saved.status && m->level==saved.level && m->exp==saved.exp);
        assert(m->item==saved.item && m->species==saved.species);
        assert(!memcmp(m->move,saved.move,sizeof(m->move)));
        assert(!memcmp(m->pp,saved.pp,sizeof(m->pp)));
        for (int j=0;j<7;j++) assert(battle.effect[i].stage[j]>=-6 && battle.effect[i].stage[j]<=6);
    }
    checks++;
}

static int occurred(BattleEventKind kind) {
    int total=0;
    for (int i=0;i<count;i++) total+=events[i].kind==kind;
    return total;
}

static void expect_text(BattleEventKind kind,const char *a,const char *b) {
    for (int i=0;i<count;i++)
        if (events[i].kind==kind && !strcmp(messages[i][0],a) && !strcmp(messages[i][1],b))
            return;
    fprintf(stderr,"Expected event %d: %s / %s\n",kind,a,b);
    for (int i=0;i<count;i++) fprintf(stderr,"%d: %s / %s\n",events[i].kind,messages[i][0],messages[i][1]);
    assert(0);
}

static void advance(void) {
    count=0;
    while (battle.phase==BATTLE_EVENT) {
        inspect();
        assert(battle_advance(&battle));
    }
    assert(!battle_advance(&battle));
}

static void begin(void) {
    assert(battle_begin(&battle,&wild));
    assert(!battle_begin(&battle,&wild));
    assert(!battle_choose(&battle,BATTLE_RUN,0));
    advance();
    assert(count==2 && events[0].kind==BE_APPEARED && events[1].kind==BE_SEND);
    assert(battle.phase==BATTLE_CHOICE && !battle.turn);
}

static void choose(BattleAction action,int slot) {
    assert(battle_can_choose(&battle,action,slot));
    assert(battle_choose(&battle,action,slot));
    advance();
}

static void starters(void) {
    static const struct {
        uint16_t id,moves[4];
        const char *line;
    } cases[]={
        {BD_BULBASAUR,{BD_TACKLE,BD_GROWL},"Go! Bulbasaur!"},
        {BD_CHARMANDER,{BD_SCRATCH,BD_GROWL},"Go! Charmander!"},
        {BD_SQUIRTLE,{BD_TACKLE,BD_TAIL_WHIP},"Go! Squirtle!"},
        {BD_DRATINI_PARTNER,{BD_TACKLE,BD_LEER},"Go! Dratini!"},
        {BD_EEVEE_PARTNER,{BD_TACKLE,BD_TAIL_WHIP,BD_GROWL,BD_HELPING_HAND},"Go! Eevee!"},
        {BD_PIKACHU_PARTNER,{BD_POUND,BD_GROWL,BD_NUZZLE,BD_TAIL_WHIP},"Go! Pikachu!"}
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++) {
        setup(cases[i].id,BD_STARTER_LEVEL,BD_PIDGEY,3,i+77);
        PartyMon *p=&party.slot[0];
        party_set_item(p,BAG_ORAN_BERRY);
        PartyMon before=*p;
        begin();
        expect_text(BE_SEND,cases[i].line,"");
        assert(battle.active==0 && battle.mon[0].level==5 && battle.mon[0].item==BAG_ORAN_BERRY);
        assert(!memcmp(battle.mon[0].move,cases[i].moves,sizeof(cases[i].moves)));
        assert(!memcmp(p,&before,sizeof(before)));
    }
}

static void stats(void) {
    BattleMon m={.species=BD_CHARMANDER,.level=5,.nature=3,.iv={31,31,31,31,31,31}};
    battle_recalc(&m);
    assert(!m.hp && m.max_hp==20 && m.atk==12 && m.def==10);
    assert(m.spe==13 && m.spa==10 && m.spd==11);
    for (int i=0;i<=24;i+=6) {
        m.nature=i;
        battle_recalc(&m);
        assert(m.atk==11 && m.def==10 && m.spe==13 && m.spa==12 && m.spd==11);
    }
    m.hp=14;
    m.level=6;
    battle_recalc(&m);
    assert(m.max_hp==22 && m.hp==16);
    m.level=100;
    m.ev[0]=252;
    m.ev[1]=252;
    battle_recalc(&m);
    assert(m.max_hp==282 && m.hp==276 && m.atk==203);
    assert(battle_xp_for_level(BD_CHARMANDER,5)==135);
    assert(battle_xp_for_level(BD_RATTATA,5)==125);
    assert(battle_xp_for_level(BD_RATTATA,100)==1000000);
}

static void win(void) {
    setup(BD_CHARMANDER,6,BD_PIDGEY,3,10);
    PartyMon *p=party_at(&party,0);
    party_owner(p,"Orange",0xa51d,true,2,17);
    party_set_nickname(p,"Peaches");
    p->bytes[PM_PERSONALITY]|=PARTY_SHINY;
    p->bytes[PM_PP]|=0xc0;
    BattleMon m=read_mon(p);
    m.hp-=3;
    m.exp=bd_xp(m.species,7)-1;
    party_write(p,&m);
    PartyMon before=*p;
    wild.bytes[PM_HP+1]=1;
    begin();
    expect_text(BE_APPEARED,"Wild Pidgey appeared!","");
    expect_text(BE_SEND,"Your foe's weak!","Get'm, Peaches!");
    assert(!battle_can_choose(&battle,BATTLE_MOVE,-1));
    assert(!battle_can_choose(&battle,BATTLE_MOVE,2));
    assert(!battle_can_choose(&battle,BATTLE_MOVE,4));
    assert(!battle_can_choose(&battle,BATTLE_SWITCH,0));
    assert(!battle_can_choose(&battle,BATTLE_SWITCH,6));
    assert(!battle_can_choose(&battle,BATTLE_LEARN,0));
    assert(!battle_choose(&battle,BATTLE_MOVE,17));
    assert(!battle.turn);
    choose(BATTLE_MOVE,0);
    assert(events[0].kind==BE_USED && events[0].move==BD_SCRATCH && !events[0].side);
    assert(events[1].kind==BE_DAMAGE && events[1].amount==1 && events[1].side);
    assert(occurred(BE_LEVEL)==1 && occurred(BE_LEARNED)==1 && occurred(BE_XP)==1);
    assert(occurred(BE_FAINT)==1 && occurred(BE_USED)==1);
    expect_text(BE_USED,"Peaches used","Scratch!");
    expect_text(BE_DAMAGE,"","");
    expect_text(BE_FAINT,"Enemy Pidgey fainted!","");
    expect_text(BE_XP,"Peaches gained","22 EXP.!");
    expect_text(BE_LEVEL,"Peaches grew to","level 7!");
    expect_text(BE_LEARNED,"Peaches learned","Ember!");
    assert(battle.phase==BATTLE_DONE && battle.result==BATTLE_WON);
    BattleMon after=read_mon(p);
    // 50*3/5 = 30, scaled by 16/19 twice and then 4/4, plus one.
    assert(after.exp==m.exp+22 && after.level==7 && after.ev[3]==1);
    assert(p->bytes[PM_HAPPINESS]==75);
    assert(after.hp==after.max_hp-3 && after.pp[0]==m.pp[0]-1);
    assert(after.move[2]==BD_EMBER && after.pp[2]==bd_move(BD_EMBER)->pp);
    assert((p->bytes[PM_PP]&0xc0)==0xc0);
    assert(!memcmp(p->bytes+PM_IVS,before.bytes+PM_IVS,6));
    assert(!memcmp(p->bytes+PM_ID,before.bytes+PM_ID,2));
    assert(!memcmp(p->bytes+PM_CAUGHT_BALL,before.bytes+PM_CAUGHT_BALL,3));
    assert(!memcmp(p->ot,before.ot,sizeof(p->ot)));
    assert(!memcmp(p->nickname,before.nickname,sizeof(p->nickname)));
    assert(!battle_choose(&battle,BATTLE_RUN,0));
}

static void experience(void) {
    // Two moves at the same level, including a voluntary decline.
    setup(BD_BULBASAUR,12,BD_PIDGEY,2,20);
    PartyMon *p=party_at(&party,0);
    BattleMon m=read_mon(p);
    m.exp=bd_xp(m.species,13)-1;
    m.ev[0]=252;
    m.ev[1]=252;
    m.ev[3]=6;
    party_write(p,&m);
    p->bytes[PM_PP+1]|=0xc0;
    begin();
    choose(BATTLE_MOVE,0);
    assert(battle.phase==BATTLE_LEARN_REQUIRED && battle.learn_move==BD_POISONPOWDER);
    assert(!battle_choose(&battle,BATTLE_LEARN,4) && !battle_choose(&battle,BATTLE_RUN,0));
    choose(BATTLE_LEARN,-1);
    assert(occurred(BE_DECLINED) && battle.phase==BATTLE_LEARN_REQUIRED);
    assert(battle.learn_move==BD_SLEEP_POWDER && battle.recipient==0);
    choose(BATTLE_LEARN,1);
    assert(occurred(BE_LEARNED) && battle.phase==BATTLE_DONE);
    m=read_mon(p);
    assert(m.level==13 && m.move[1]==BD_SLEEP_POWDER && m.ev[3]==6);
    assert(p->bytes[PM_HAPPINESS]==80);
    assert(p->bytes[PM_PP+1]==bd_move(BD_SLEEP_POWDER)->pp);

    // Two survivors receive independent level-scaled awards. Keep the
    // initial nickname on the first reward after a voluntary switch.
    setup(BD_SQUIRTLE,5,BD_RATTATA,3,822);
    PartyMon reserve=generate(BD_CHARMANDER,6,139);
    party_set_nickname(&party.slot[0],"Splash");
    party_set_nickname(&reserve,"Cinder");
    assert(party_add(&party,&reserve));
    only(&wild,BD_TAIL_WHIP);
    wild.bytes[PM_HP+1]=1;
    begin();
    choose(BATTLE_SWITCH,1);
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_XP)==2 && battle.result==BATTLE_WON);
    expect_text(BE_XP,"Splash gained","24 EXP.!");
    expect_text(BE_XP,"Cinder gained","22 EXP.!");
    assert(read_mon(&party.slot[0]).exp==bd_xp(BD_SQUIRTLE,5)+24);
    assert(read_mon(&party.slot[1]).exp==bd_xp(BD_CHARMANDER,6)+22);
    assert(!occurred(BE_PARTY_XP));

    // Group the reserves only after every participating fighter has
    // its own turn. A living capped reserve qualifies for the source's
    // party message but never receives a numeric award.
    for(int n=0;n<4;n++) {
        setup(BD_SQUIRTLE,12,BD_RATTATA,3,822);
        for(int i=1;i<5;i++) {
            PartyMon bench=generate(BD_BULBASAUR,9,82+i);
            if(i==4)bench=generate(BD_CHARIZARD,100,501);
            if(i==2 || (n==1 && i!=4) || n==3)bench.bytes[PM_HP]=bench.bytes[PM_HP+1]=0;
            assert(party_add(&party,&bench));
        }
        only(&party.slot[0],BD_SWIFT);
        only(&wild,BD_TAIL_WHIP);
        wild.bytes[PM_HP+1]=1;
        begin();
        battle.exp_share=n!=0;
        choose(BATTLE_MOVE,0);
        assert(battle.result==BATTLE_WON);
        bool share=n==2;
        assert(occurred(BE_XP)==(share?3:1));
        assert(occurred(BE_PARTY_XP)==(share || n==1));
        assert((read_mon(&party.slot[1]).exp>bd_xp(BD_BULBASAUR,9))==share);
        assert((read_mon(&party.slot[3]).exp>bd_xp(BD_BULBASAUR,9))==share);
        assert(read_mon(&party.slot[2]).exp==bd_xp(BD_BULBASAUR,9));
        if(share) {
            int awarded=0;
            for(int i=0;i<count;i++) {
                if(events[i].kind==BE_XP) {
                    assert(events[i].detail==(awarded!=0));
                    awarded++;
                }
                if(events[i].kind==BE_PARTY_XP)assert(awarded==3);
            }
            expect_text(BE_PARTY_XP,"The rest of the","party gained EXP.!");
        }
    }
}

static void traded_experience(void) {
    // Lv. 3 Rattata gives 30 base EXP before bonuses. The game floors
    // each 1.5x step, then scales by 16/25, 16/25 and 4/5 and adds one.
    static const struct {
        uint16_t trainer,owner;
        bool egg,charm;
        unsigned gain;
        const char *text;
    } cases[]={
        {0x1234,0x1234,false,false,10,"10 EXP.!"},
        {0x1234,0x1235,false,false,14,"a boosted 14 EXP.!"},
        {0x1234,0x1334,false,false,14,"a boosted 14 EXP.!"},
        {0x1234,0x0000,false,false,14,"a boosted 14 EXP.!"},
        {0x0000,0x0001,false,false,14,"a boosted 14 EXP.!"},
        {0x0000,0x0000,false,false,10,"10 EXP.!"},
        {0x1234,0x1234,true, false,14,"14 EXP.!"},
        {0x1234,0x1234,false,true, 14,"14 EXP.!"},
        {0x1234,0x1234,true, true, 21,"21 EXP.!"},
        {0x1234,0x1235,true, true, 33,"a boosted 33 EXP.!"},
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        setup(BD_SQUIRTLE,12,BD_RATTATA,3,822);
        PartyMon *p=party_at(&party,0);
        party_owner(p,cases[i].owner==cases[i].trainer?"Ivy":"Orange",cases[i].owner,true,2,17);
        party_set_nickname(p,"Ripple");
        party_set_item(p,cases[i].egg?BAG_LUCKY_EGG:0);
        if (cases[i].charm) assert(bag_add(&bag,BAG_EXP_CHARM,1));
        only(p,BD_SWIFT);
        only(&wild,BD_SPLASH);
        wild.bytes[PM_HP+1]=1;
        begin();
        battle.trainer_id=cases[i].trainer;
        battle.trainer_id_known=true;
        choose(BATTLE_MOVE,0);
        assert(battle.result==BATTLE_WON && occurred(BE_XP)==1);
        assert(read_mon(p).exp==bd_xp(BD_SQUIRTLE,12)+cases[i].gain);
        expect_text(BE_XP,"Ripple gained",cases[i].text);
    }
}

static void forced_struggle(void) {
    // A choice item with one remaining legal move must still leave that
    // move selectable. Once exhausted, PP on the others cannot help.
    static const uint16_t items[]={BAG_CHOICE_BAND,BAG_CHOICE_SPECS,BAG_CHOICE_SCARF};
    assert(!battle_must_struggle(NULL));
    for (unsigned n=0;n<=sizeof(items)/sizeof(*items);n++) {
        setup(BD_SQUIRTLE,30,BD_RATTATA,60,121);
        only(&wild,BD_SPLASH);
        PartyMon *p=party_at(&party,0);
        only(p,BD_GROWL);
        BattleMon m=read_mon(p);
        m.item=n?items[n-1]:0;
        m.move[1]=BD_TACKLE;
        m.pp[1]=2;
        party_write(p,&m);
        assert(!battle_must_struggle(&battle));
        begin();
        assert(!battle_must_struggle(&battle));
        choose(BATTLE_MOVE,1);
        BattleEffects *e=&battle.effect[0];
        if (!n) {
            // Encore + Disable must not overwrite the selected Struggle.
            // Its original slot returns as soon as Disable expires.
            e->encore=3;
            e->disable=1;
            e->encore_move=e->disabled_move=BD_TACKLE;
        } else {
            assert(e->choice_move==BD_TACKLE && !battle_must_struggle(&battle));
            assert(!battle_can_choose(&battle,BATTLE_MOVE,0));
            assert(!battle_choose(&battle,BATTLE_MOVE,0));
            choose(BATTLE_MOVE,1);
        }
        int hp=battle.mon[0].hp;
        uint32_t seed=battle.rng;
        assert(battle_must_struggle(&battle));
        assert(battle_target_mask(&battle,0)==2 && battle.rng==seed);
        choose(BATTLE_MOVE,0);
        assert(e->last_move==BD_STRUGGLE && battle.mon[0].hp==hp-m.max_hp/4);
        assert(battle.mon[0].pp[0]==m.pp[0] && battle.mon[0].pp[1]==!n);
        if (!n) {
            assert(!battle_must_struggle(&battle) && e->encore && !e->disable);
            assert(!battle_can_choose(&battle,BATTLE_MOVE,0));
            choose(BATTLE_MOVE,1);
            assert(e->last_move==BD_TACKLE && !battle.mon[0].pp[1]);
        } else {
            assert(e->choice_move==BD_TACKLE && battle_must_struggle(&battle));
            e->embargo=2;
            assert(!battle_must_struggle(&battle) && battle_can_choose(&battle,BATTLE_MOVE,0));
        }
    }
}

static void capture(void) {
    setup(BD_PIKACHU_PARTNER,5,BD_RATTATA,14,208);
    party_set_item(&wild,BD_SITRUS_BERRY);
    party_owner(&wild,"Orange",4598,true,3,21);
    wild.bytes[PM_STATUS]=3;
    wild.bytes[PM_HP+1]=1;
    wild.bytes[PM_PERSONALITY]|=PARTY_SHINY|0x20;
    wild.bytes[PM_PP+2]--;
    begin();
    choose(BATTLE_BALL,0);
    assert(events[0].kind==BE_THROW && occurred(BE_SHAKE)==3 && occurred(BE_CAUGHT)==1);
    assert(occurred(BE_XP)==1 && !occurred(BE_USED));
    expect_text(BE_CAUGHT,"Gotcha! Rattata was caught!","");
    assert(battle.result==BATTLE_CAUGHT && bag_quantity(&bag,BAG_POKE_BALL)==4 && party_count(&party)==2);
    const PartyMon *caught=party_peek(&party,1);
    assert(party_shiny(caught) && party_species(caught)==BD_RATTATA);
    assert(read_mon(caught).ability==BD_GUTS);
    assert(!memcmp(caught->bytes+PM_ID,wild.bytes+PM_ID,PARTY_MON_SIZE-PM_ID));
    assert(!memcmp(caught->index,wild.index,sizeof(wild.index)));
    while (battle.phase==BATTLE_LEARN_REQUIRED) choose(BATTLE_LEARN,-1);
    assert(battle.phase==BATTLE_DONE);
    while (party_count(&party)<PARTY_CAPACITY) assert(party_add(&party,&wild));
    begin();
    assert(!battle_choose(&battle,BATTLE_BALL,0) && bag_quantity(&bag,BAG_POKE_BALL)==4);
    assert(!battle_can_choose(&battle,BATTLE_POTION,0));
    setup(BD_CHARMANDER,5,BD_SQUIRTLE,5,37);
    only(&wild,BD_TAIL_WHIP);
    begin();
    choose(BATTLE_BALL,0);
    assert(occurred(BE_BREAK_FREE)==1 && occurred(BE_USED)==1);
    assert(party_count(&party)==1 && bag_quantity(&bag,BAG_POKE_BALL)==4 && battle.phase==BATTLE_CHOICE);

    // RecordHeldItemLoss excludes Berries. Catching a wild Rattata
    // after it eats a Drash Berry must keep the cure and the PP it spent.
    setup(BD_SQUIRTLE,17,BD_RATTATA,3,29);
    only(&party.slot[0],BD_WITHDRAW);
    only(&wild,BD_TAIL_WHIP);
    party_set_item(&wild,BAG_DRASH_BERRY);
    wild.bytes[PM_STATUS]=BS_POISON;
    wild.bytes[PM_HP+1]=1;
    begin();
    choose(BATTLE_MOVE,0);
    expect_text(BE_CURED,"Enemy Rattata recovered","with Drash Berry.");
    battle.level_cap=17; // Verify a badge cap independently of the full Lv100 rules.
    choose(BATTLE_BALL,0);
    assert(battle.result==BATTLE_CAUGHT);
    BattleMon caught_mon=read_mon(&party.slot[1]);
    assert(!caught_mon.item && !caught_mon.status && caught_mon.hp==1);
    assert(caught_mon.pp[0]==bd_move(BD_TAIL_WHIP)->pp-1);
    assert(!occurred(BE_XP));
}

static void habitat_balls(void) {
    // Inspect the capture numerator after production chose and consumed
    // the Ball, before the first shake. This also catches double bonuses.
    enum { NIGHT=1, CAVE=2, FISH=4, SURF=8 };
    static const struct { int ball,area,flags,num,den; } cases[]={
        {BAG_DUSK_BALL,BENV_PLAIN,0,1,1},
        {BAG_DUSK_BALL,BENV_CAVE,0,3,1},
        {BAG_DUSK_BALL,BENV_CAVE,NIGHT|CAVE,3,1},
        {BAG_DUSK_BALL,BENV_PLAIN,CAVE,3,1},
        {BAG_DUSK_BALL,BENV_TALL_GRASS,NIGHT,3,1},
        {BAG_DIVE_BALL,BENV_UNDERWATER,0,7,2},
        {BAG_DIVE_BALL,BENV_POND,FISH,7,2},
        {BAG_DIVE_BALL,BENV_WATER,SURF|FISH,7,2},
        {BAG_DIVE_BALL,BENV_WATER,0,1,1}
    };
    for(unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        setup(BD_CHARMANDER,15,BD_BULBASAUR,15,170+i);
        assert(bag_add(&bag,cases[i].ball,1));begin();
        battle.environment=cases[i].area;
        battle.terrain=BT_GRASSY;
        battle.night=cases[i].flags&NIGHT;
        battle.cave=cases[i].flags&CAVE;
        battle.fishing=cases[i].flags&FISH;
        battle.surfing=cases[i].flags&SURF;
        int hp=battle.mon[1].max_hp;
        int expected=(hp*cases[i].num/cases[i].den)*bd_species(BD_BULBASAUR)->catch_rate/3/hp;
        assert(battle_choose_target(&battle,BATTLE_BALL,0,-1,cases[i].ball,false));
        assert(battle.event.kind==BE_THROW && battle.move_power==expected);
        assert(!bag_quantity(&bag,cases[i].ball));
    }
}

static void critical_capture(void) {
    unsigned outcomes=0;
    for(unsigned seed=1;seed<=1024 && outcomes!=3;seed++) {
        setup(BD_SQUIRTLE,17,BD_RATTATA,3,seed*0x9e3779b9u);
        only(&wild,BD_TAIL_WHIP);
        assert(bag_add(&bag,BAG_CATCHING_CHARM,1));
        begin();
        battle.caught_count=301;
        choose(BATTLE_BALL,0);
        // Ordinary captures have three shakes. A critical failure always
        // has one, so check the flag in the throw event before clearing.
        if(!events[0].detail)continue;
        assert(events[0].kind==BE_THROW && occurred(BE_SHAKE)==1);
        assert(bag_quantity(&bag,BAG_POKE_BALL)==4);
        if(occurred(BE_CAUGHT)) {
            assert(battle.shakes==4 && battle.critical_capture && party.count==2);
            expect_text(BE_CAUGHT,"Woah! Rattata","was caught!");
            outcomes|=1;
        } else {
            assert(!battle.critical_capture && party.count==1 && occurred(BE_USED)==1);
            expect_text(BE_BREAK_FREE,"Aww! It appeared","to be caught!");
            outcomes|=2;
        }
    }
    assert(outcomes==3);
}
static void capture_prompts(void) {
    // Full-health wild encounters exercise all four escape points. The
    // captured member keeps its met time, but the catch overwrites a stale
    // Ball code. A failed throw still permits exactly one wild reply.
    static const char *const text[][2]={
        {"Oh no! The Pokémon","broke free!"}, {"Aww! It appeared","to be caught!"},
        {"Aargh!","Almost had it!"}, {"Shoot! It was so","close too!"}
    };
    unsigned results=0;
    for (unsigned seed=1;seed<256 && results!=31;seed++) {
        setup(BD_SQUIRTLE,17,BD_RATTATA,3,seed*0x9e3779b9u);
        only(&wild,BD_TAIL_WHIP);
        wild.bytes[PM_CAUGHT_BALL]=0xe8;
        begin();
        choose(BATTLE_BALL,0);
        int shakes=occurred(BE_SHAKE);
        assert(shakes>=0 && shakes<=3 && bag_quantity(&bag,BAG_POKE_BALL)==4);
        if (battle.result==BATTLE_CAUGHT) {
            assert(shakes==3 && party.count==2 && !occurred(BE_USED));
            assert(party.slot[1].bytes[PM_CAUGHT_BALL]==0xc4);
            assert(party_ball(&party.slot[1])==BAG_POKE_BALL);
            assert(wild.bytes[PM_CAUGHT_BALL]==0xe8);
            results|=16;
        } else {
            expect_text(BE_BREAK_FREE,text[shakes][0],text[shakes][1]);
            expect_text(BE_USED,"Enemy Rattata used","Tail Whip!");
            assert(occurred(BE_USED)==1 && party.count==1 && battle.phase==BATTLE_CHOICE);
            results|=1u<<shakes;
        }
    }
    assert(results==31);
}

static void switch_prompts(void) {
    // Use a 100 HP fixture to check the exact 10%, 40% and 70% cutoffs.
    setup(BD_CHARMANDER,5,BD_RATTATA,3,42);
    PartyMon reserve=generate(BD_BULBASAUR,5,71);
    party_set_nickname(&reserve,"Fern");
    party_set_nickname(&party.slot[0],"Cinder");
    assert(party_add(&party,&reserve));
    only(&wild,BD_TAIL_WHIP);
    BattleMon foe=read_mon(&wild);
    foe.hp=foe.max_hp=100;
    party_write(&wild,&foe);
    begin();
    expect_text(BE_SEND,"Go! Cinder!","");
    choose(BATTLE_SWITCH,1);
    expect_text(BE_RECALL,"Cinder, that's enough!","Come back!");
    expect_text(BE_SEND,"Go! Fern!","");
    battle.mon[1].hp=70;
    choose(BATTLE_SWITCH,0);
    expect_text(BE_RECALL,"Fern, OK!","Come back!");
    expect_text(BE_SEND,"Go! Cinder!","");
    battle.mon[1].hp=40;
    choose(BATTLE_SWITCH,1);
    expect_text(BE_SEND,"Do it! Fern!","");
    battle.mon[1].hp=39;
    choose(BATTLE_SWITCH,0);
    expect_text(BE_RECALL,"Fern, come back!","");
    expect_text(BE_SEND,"Go for it, Cinder!","");
    battle.mon[1].hp=10;
    choose(BATTLE_SWITCH,1);
    expect_text(BE_SEND,"Go for it, Fern!","");
    battle.mon[1].hp=9;
    choose(BATTLE_SWITCH,0);
    expect_text(BE_SEND,"Your foe's weak!","Get'm, Cinder!");
    // A healed opponent must not turn a loss of HP into unsigned overflow.
    battle.mon[1].hp=100;
    choose(BATTLE_SWITCH,1);
    expect_text(BE_RECALL,"Cinder, that's enough!","Come back!");
    battle.mon[1].hp=30;
    choose(BATTLE_SWITCH,0);
    expect_text(BE_RECALL,"Fern, good!","Come back!");
    assert(battle.entry_hp==30);
    for (int i=0;i<7;i++) choose(BATTLE_MOVE,1);
    expect_text(BE_FAILED,"Enemy Rattata's Attack","won't drop anymore!");
    expect_text(BE_FAILED,"Cinder's Defense","won't drop anymore!");
}

static void interrupted_escape(void) {
    for (unsigned seed=1;seed<=32;seed++) {
        setup(BD_BULBASAUR,5,BD_RATTATA,17,seed);
        only(&wild,BD_TAIL_WHIP);
        begin();
        choose(BATTLE_RUN,0);
        if (battle.result==BATTLE_FLED) continue;
        expect_text(BE_NO_ESCAPE,"Can't escape!","");
        assert(battle.escapes==1);
        choose(BATTLE_MOVE,1);
        assert(battle.escapes==0);
        return;
    }
    assert(0);
}

static void switching(void) {
    setup(BD_BULBASAUR,5,BD_RATTATA,2,440);
    only(&wild,BD_TAIL_WHIP);
    for (int i=1;i<PARTY_CAPACITY;i++) {
        PartyMon reserve=generate(i==5?BD_PIKACHU_PARTNER:BD_EEVEE_PARTNER,5,500+i);
        assert(party_add(&party,&reserve));
    }
    party_set_item(&party.slot[0],BD_ORAN_BERRY);
    party.slot[0].bytes[PM_HP+1]=7;
    PartyMon untouched=party.slot[3];
    begin();
    int pp=battle.mon[0].pp[1];
    choose(BATTLE_MOVE,1); // Growl costs one PP even on a later switch.
    assert(battle.mon[0].pp[1]==pp-1 && occurred(BE_HEAL)==1);
    assert(!battle.mon[0].item && battle.mon[0].hp==17);
    choose(BATTLE_SWITCH,5);
    assert(events[0].kind==BE_RECALL && events[1].kind==BE_SEND);
    assert(battle.active==5 && battle.mon[0].species==BD_PIKACHU_PARTNER);
    assert(!battle_can_choose(&battle,BATTLE_SWITCH,5));
    assert(read_mon(&party.slot[0]).pp[1]==pp-1 && !read_mon(&party.slot[0]).item);
    assert(battle.effect[0].stage[1]==-1); // Incoming member took Tail Whip.
    assert(battle.mon[0].move[2]==BD_NUZZLE);
    while (battle.phase==BATTLE_CHOICE) {
        assert(battle.turn<=6);
        choose(BATTLE_MOVE,2);
    }
    assert(battle.result==BATTLE_WON && occurred(BE_XP)==2);
    assert(read_mon(&party.slot[0]).ev[3]==1 && read_mon(&party.slot[5]).ev[3]==1);
    assert(!memcmp(&untouched,&party.slot[3],sizeof(untouched)));
    // Pursuit is the exception to switch priority.
    setup(BD_CHARMANDER,10,BD_RATTATA,13,153);
    PartyMon reserve=generate(BD_PIDGEY,7,500);
    assert(party_add(&party,&reserve));
    only(&wild,BD_PURSUIT);
    begin();
    choose(BATTLE_SWITCH,1);
    assert(events[0].kind==BE_USED && events[0].move==BD_PURSUIT && events[0].side);
    assert(occurred(BE_SEND) && battle.active==1);
    assert(read_mon(&party.slot[0]).hp<read_mon(&party.slot[0]).max_hp);
    assert(!memcmp(&reserve.bytes[PM_HP],&party.slot[1].bytes[PM_HP],2));
}

static void fainting(void) {
    setup(BD_SQUIRTLE,5,BD_RATTATA,17,48);
    only(&wild,BD_QUICK_ATTACK);
    for (int i=1;i<PARTY_CAPACITY;i++) {
        PartyMon next=generate(BD_DRATINI_PARTNER,5,300+i);
        assert(party_add(&party,&next));
    }
    for (int i=0;i<PARTY_CAPACITY;i++) party.slot[i].bytes[PM_HP+1]=1;
    begin();
    for (int i=0;i<PARTY_CAPACITY;i++) {
        int pp=battle.mon[0].pp[0];
        choose(BATTLE_MOVE,0);
        assert(events[0].side && events[0].move==BD_QUICK_ATTACK && occurred(BE_FAINT)==1);
        assert(!battle.mon[0].hp && !read_mon(&party.slot[i]).hp);
        assert(party.slot[i].bytes[PM_HAPPINESS]==69);
        assert(battle.mon[0].pp[0]==pp && occurred(BE_USED)==1);
        if (i+1<PARTY_CAPACITY) {
            assert(battle.phase==BATTLE_SWITCH_REQUIRED);
            assert(battle_can_choose(&battle,BATTLE_RUN,0));
            assert(!battle_can_choose(&battle,BATTLE_MOVE,0));
            assert(!battle_can_choose(&battle,BATTLE_SWITCH,0));
            assert(!battle_can_choose(&battle,BATTLE_POTION,0));
            unsigned turn=battle.turn;
            choose(BATTLE_SWITCH,i+1);
            assert(occurred(BE_SEND)==1 && !occurred(BE_RECALL));
            assert(battle.turn==turn && battle.phase==BATTLE_CHOICE);
        }
    }
    assert(battle.result==BATTLE_LOST && battle.phase==BATTLE_DONE);
    assert(!battle_can_choose(&battle,BATTLE_RUN,0));
    assert(!battle_begin(&battle,&wild));
    party_heal(&party);
    begin();
    assert(!battle.active && battle.mon[0].hp==battle.mon[0].max_hp);
    assert(!battle.mon[0].status);
}

static void escape_after_faint(void) {
    enum { FASTER, SLOWER, RUN_AWAY, LOCKED };
    for (int mode=FASTER;mode<=LOCKED;mode++) {
        setup(BD_SQUIRTLE,mode==FASTER?60:5,BD_RATTATA,17,48);
        only(&wild,BD_QUICK_ATTACK);
        PartyMon reserve=generate(BD_DRATINI_PARTNER,5,301);
        assert(party_add(&party,&reserve));
        party.slot[0].bytes[PM_HP]=0;
        party.slot[0].bytes[PM_HP+1]=1;
        begin();
        if (mode>=RUN_AWAY) battle.mon[0].ability=BD_RUN_AWAY;
        battle.fixed_trap=mode==LOCKED;
        choose(BATTLE_MOVE,0);
        assert(battle.phase==BATTLE_SWITCH_REQUIRED && !battle.mon[0].hp);
        assert(occurred(BE_FAINT)==1 && !occurred(BE_SEND));
        char one[36],two[36];
        battle_text(&battle,one,two);
        assert(!strcmp(one,"Use next Pokémon?") && !*two);
        assert(battle_can_choose(&battle,BATTLE_SWITCH,1));
        assert(!battle_can_choose(&battle,BATTLE_BALL,0));
        unsigned turn=battle.turn;
        battle.rng=123456; // Next escape roll is 181, out of reach at Lv. 5.
        choose(BATTLE_RUN,0);
        assert(count==1 && !events[0].move && !events[0].side && !events[0].item);
        assert(!read_mon(&party.slot[0]).hp && !memcmp(&party.slot[1],&reserve,sizeof(reserve)));
        assert(battle.turn==turn && battle.active==0);
        if (mode==FASTER || mode==RUN_AWAY) {
            assert(battle.phase==BATTLE_DONE && battle.result==BATTLE_FLED);
            assert(events[0].kind==BE_FLED);
            if (mode==FASTER) expect_text(BE_FLED,"Got away safely!","");
            else expect_text(BE_FLED,"Squirtle","fled using Run Away!");
        } else {
            expect_text(BE_NO_ESCAPE,"Can't escape!","");
            assert(battle.phase==BATTLE_SWITCH_REQUIRED && battle.result==BATTLE_ONGOING);
            battle_text(&battle,one,two);
            assert(!strcmp(one,"Choose the next Pokémon.") && !*two);
            assert(!battle_choose(&battle,BATTLE_RUN,0) && !battle_advance(&battle));
            choose(BATTLE_SWITCH,1);
            assert(count==1 && events[0].kind==BE_SEND && battle.active==1);
            assert(battle.phase==BATTLE_CHOICE && battle.turn==turn);
        }
    }
}

static void techniques(void) {
    // Teach the reusable TM in the field. Even repeated direct hits at
    // one HP leave the target alive for a catch.
    setup(BD_CHARMANDER,5,BD_PIDGEY,3,1142);
    only(&wild,BD_SAND_ATTACK);
    wild.bytes[PM_HP+1]=2;
    assert(bag_collect(&bag,"TM 54"));
    assert(bag_use(&bag,BAG_TM_FALSE_SWIPE,&party.slot[0],-1));
    begin();
    choose(BATTLE_MOVE,2);
    assert(occurred(BE_DAMAGE)==1 && battle.mon[1].hp==1);
    assert(battle.mon[0].pp[2]==39 && !occurred(BE_FAINT));
    choose(BATTLE_MOVE,2);
    assert(battle.mon[1].hp==1 && !occurred(BE_FAINT));
    choose(BATTLE_BALL,0);
    assert(battle.result==BATTLE_CAUGHT && read_mon(&party.slot[1]).hp==1);

    setup(BD_PIKACHU_PARTNER,9,BD_PIDGEY,10,19);
    only(&wild,BD_SAND_ATTACK);
    begin();
    choose(BATTLE_MOVE,2); // Nuzzle
    assert(occurred(BE_STATUS) && occurred(BE_EFFECTIVE));
    assert(battle.mon[1].status==BS_PARALYSIS && battle.mon[1].hp);
    assert(events[0].kind==BE_USED && events[0].move==BD_NUZZLE);

    setup(BD_CHARMANDER,10,BD_PIDGEY,5,19);
    wild.bytes[PM_PERSONALITY]&=~0x20; // Keen Eye
    only(&wild,BD_TACKLE);
    begin();
    choose(BATTLE_MOVE,3);
    assert(occurred(BE_IMMUNE) && battle.mon[1].ability==BD_KEEN_EYE);
    assert(!battle.effect[1].stage[5]);

    setup(BD_EEVEE_PARTNER,15,BD_RATTATA,14,19);
    only(&wild,BD_FOCUS_ENERGY);
    only(&party.slot[0],BD_CHARM);
    begin();
    for (int i=1;i<=3;i++) {
        choose(BATTLE_MOVE,0);
        assert(battle.effect[1].stage[0]==-2*i && battle.effect[1].focus);
    }
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_FAILED)==2 && battle.effect[1].stage[0]==-6);

    setup(BD_NIDORAN_F,12,BD_RATTATA,14,19);
    only(&party.slot[0],BD_DOUBLE_KICK);
    only(&wild,BD_TAIL_WHIP);
    begin();
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_DAMAGE)==2 && occurred(BE_EFFECTIVE)==1);
    assert(battle.mon[0].pp[0]==bd_move(BD_DOUBLE_KICK)->pp-1);

    setup(BD_PIDGEY,9,BD_RATTATA,14,12);
    only(&wild,BD_TAIL_WHIP);
    party_set_item(&wild,0);
    for (int i=0;i<4;i++) party.slot[0].bytes[PM_PP+i]=0;
    begin();
    int hp=battle.mon[0].hp;
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_RESIDUAL) && !battle.mon[0].pp[0]);
    assert(battle.mon[0].hp==hp-hp/4);

    setup(BD_EEVEE_PARTNER,15,BD_RATTATA,14,24);
    only(&wild,BD_TAIL_WHIP);
    party_set_item(&wild,BD_DRASH_BERRY);
    only(&party.slot[0],BD_COVET);
    begin();
    choose(BATTLE_MOVE,0);
    assert(battle.mon[0].item==BD_DRASH_BERRY && !battle.mon[1].item);
    assert(read_mon(&party.slot[0]).item==BD_DRASH_BERRY);

    setup(BD_DRATINI_PARTNER,15,BD_RATTATA,14,24);
    only(&wild,BD_TAIL_WHIP);
    only(&party.slot[0],BD_DRAGON_TAIL);
    begin();
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_DAMAGE)==1 && battle.result==BATTLE_FLED);
    assert(!occurred(BE_XP));
}

static void status_and_items(void) {
    setup(BD_BULBASAUR,9,BD_RATTATA,14,19);
    only(&party.slot[0],BD_LEECH_SEED);
    only(&wild,BD_TAIL_WHIP);
    party.slot[0].bytes[PM_HP+1]=12;
    wild.bytes[PM_STATUS]=BS_BURN;
    begin();
    int hp=battle.mon[1].hp,drain=hp/8;
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_RESIDUAL)==2 && occurred(BE_HEAL)==1);
    assert(battle.mon[1].hp==hp-drain-hp/16 && battle.mon[0].hp==12+drain);
    assert(battle.effect[1].seeded);
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_FAILED));

    setup(BD_NIDORAN_F,14,BD_PIDGEY,2,55);
    only(&wild,BD_SAND_ATTACK);
    party.slot[0].bytes[PM_HP+1]=5;
    begin();
    choose(BATTLE_POTION,0);
    assert(occurred(BE_HEAL)==1 && battle.mon[0].hp==25 && bag_quantity(&bag,BAG_POTION)==2);
    assert(battle.mon[1].pp[0]==bd_move(BD_SAND_ATTACK)->pp-1);
    assert(bag_remove(&bag,BAG_POTION,2));
    assert(!battle_can_choose(&battle,BATTLE_POTION,0));

    setup(BD_RATTATA,7,BD_BULBASAUR,8,10);
    only(&wild,BD_GROWL);
    party_set_item(&party.slot[0],BAG_MICLE_BERRY);
    party.slot[0].bytes[PM_HP+1]=1;
    begin();
    choose(BATTLE_MOVE,1);
    assert(battle.effect[0].stage[5]==1 && !battle.mon[0].item);

    setup(BD_RATTATA,7,BD_BULBASAUR,8,10);
    only(&wild,BD_GROWL);
    party_set_item(&party.slot[0],BD_DRASH_BERRY);
    party.slot[0].bytes[PM_STATUS]=BS_POISON;
    begin();
    choose(BATTLE_MOVE,1);
    assert(occurred(BE_CURED) && !battle.mon[0].status && !battle.mon[0].item);
    assert(!occurred(BE_RESIDUAL));

    setup(BD_CHARMANDER,5,BD_SQUIRTLE,5,66);
    only(&wild,BD_TAIL_WHIP);
    party.slot[0].bytes[PM_STATUS]=2;
    begin();
    int pp=battle.mon[0].pp[0];
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_BLOCKED) && battle.mon[0].pp[0]==pp);
    assert(read_mon(&party.slot[0]).status==1);
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_CURED) && battle.mon[0].pp[0]==pp-1 && !battle.mon[0].status);

    setup(BD_BULBASAUR,5,BD_RATTATA,17,506);
    only(&wild,BD_TAIL_WHIP);
    begin();
    choose(BATTLE_RUN,0);
    assert(occurred(BE_NO_ESCAPE)==1 && occurred(BE_USED)==1);
    while (battle.phase==BATTLE_CHOICE) {
        assert(battle.turn<=9);
        choose(BATTLE_RUN,0);
    }
    assert(battle.result==BATTLE_FLED && !occurred(BE_XP));
}

// Use equal stats so only the ability, slot, status or HP threshold changes.
// All experiments go through the normal party records and turn events.
static PartyMon *raw_side(int side) { return side?&wild:&party.slot[0]; }

static void ability_match(int side,int attacker,int move,int defender,unsigned seed) {
    setup(side?defender:attacker,15,side?attacker:defender,15,seed);
    for (int i=0;i<=1;i++) {
        PartyMon *p=raw_side(i);
        p->bytes[PM_PERSONALITY]&=~0x60;
        only(p,i==side?move:BD_TAIL_WHIP);
        BattleMon m=read_mon(p);
        m.atk=m.spa=m.def=m.spd=25;
        m.spe=i==side?40:10;
        m.max_hp=m.hp=60;
        m.item=BD_NO_ITEM;
        party_write(p,&m);
    }
}

static int hit_amount(int side) {
    for (int i=0;i<count;i++)
        if (events[i].kind==BE_DAMAGE && events[i].side!=side) return events[i].amount;
    return -1;
}

static void pinch_abilities(int side) {
    // With seed 45 the first hit is noncritical with 255/255 variation.
    // ApplyPinchAbilityBoost adds half, then STAB adds half again.
    static const struct { int id,ability,move,normal,boost; } cases[]={
        {BD_BULBASAUR,BD_OVERGROW,BD_VINE_WHIP,13,19},
        {BD_CHARMANDER,BD_BLAZE,BD_EMBER,12,18},
        {BD_SQUIRTLE,BD_TORRENT,BD_WATER_GUN,12,18},
        {BD_DRATINI_PARTNER,BD_DRAGOON,BD_TWISTER,12,18},
        {BD_EEVEE_PARTNER,BD_PERSISTANCE,BD_TACKLE,12,18},
        {BD_PIKACHU_PARTNER,BD_OVERCHARGED,BD_NUZZLE,7,10}
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        for (int slot=0;slot<=1;slot++) for (int above=0;above<=1;above++) {
            ability_match(side,cases[i].id,cases[i].move,BD_RATTATA,45);
            raw_side(side)->bytes[PM_HP+1]=20+above;
            raw_side(side)->bytes[PM_PERSONALITY]|=slot<<5;
            begin();
            assert(battle.mon[side].ability==cases[i].ability);
            choose(BATTLE_MOVE,0);
            assert(hit_amount(side)==(above?cases[i].normal:cases[i].boost));
        }
        bool eevee=cases[i].id==BD_EEVEE_PARTNER;
        ability_match(side,cases[i].id,eevee?BD_BITE:BD_TACKLE,BD_RATTATA,45);
        raw_side(side)->bytes[PM_HP+1]=1;
        begin();
        choose(BATTLE_MOVE,0);
        assert(hit_amount(side)==(eevee?11:8));
    }
    // The move table labels Struggle Normal but the source treats it as typeless.
    // Wild Struggle skips the move-selection roll. This seed gives the
    // same noncritical maximum damage with or without that first roll.
    ability_match(side,BD_EEVEE_PARTNER,BD_TACKLE,BD_RATTATA,4191);
    raw_side(side)->bytes[PM_HP+1]=20;
    raw_side(side)->bytes[PM_PP]=0;
    begin();
    choose(BATTLE_MOVE,0);
    assert(events[0].move==BD_STRUGGLE && hit_amount(side)==10);
}

static void rattata_abilities(int side) {
    static const struct { int slot,status,move,amount; } cases[]={
        {0,0,BD_TACKLE,12}, {0,BS_BURN,BD_TACKLE,7}, {0,BS_POISON,BD_TACKLE,12},
        {1,0,BD_TACKLE,12}, {1,BS_BURN,BD_TACKLE,16}, {1,BS_POISON,BD_TACKLE,16},
        {1,BS_BURN,BD_GUST,8}, {1,BS_POISON,BD_GUST,8}
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        ability_match(side,BD_RATTATA,cases[i].move,BD_RATTATA,45);
        raw_side(side)->bytes[PM_PERSONALITY]|=cases[i].slot<<5;
        raw_side(side)->bytes[PM_STATUS]=cases[i].status;
        begin();
        assert(battle.mon[side].ability==(cases[i].slot?BD_GUTS:BD_RUN_AWAY));
        choose(BATTLE_MOVE,0);
        assert(hit_amount(side)==cases[i].amount);
    }

    // Only player-initiated escape is available in these wild encounters.
    if (side) return;
    for (int slot=0;slot<=1;slot++) {
        setup(BD_RATTATA,2,BD_PIDGEY,17,53);
        only(&wild,BD_TAIL_WHIP);
        uint8_t *personality=&party.slot[0].bytes[PM_PERSONALITY];
        *personality=(*personality&~0x60)|(slot<<5);
        party.slot[0].bytes[PM_STATUS]=BS_PARALYSIS;
        begin();
        choose(BATTLE_RUN,0);
        if (slot) assert(occurred(BE_NO_ESCAPE)==1 && battle.phase==BATTLE_CHOICE);
        else {
            assert(battle.result==BATTLE_FLED && !occurred(BE_USED));
            expect_text(BE_FLED,"Rattata","fled using Run Away!");
        }
    }
}

static void rivalry(int side) {
    for (int female=0;female<=1;female++) for (int other=0;other<=1;other++) {
        // Deliberately inconsistent form bits exercise fixed-gender precedence.
        // Neutral Peck deals 7 before a truncated quarter is added/subtracted.
        ability_match(side,female?BD_NIDORAN_F:BD_NIDORAN_M,BD_PECK,BD_RATTATA,45);
        raw_side(side)->bytes[PM_PERSONALITY]|=0x20;
        raw_side(side)->bytes[PM_FORM]=female?0:PARTY_FEMALE;
        raw_side(1-side)->bytes[PM_FORM]=other?PARTY_FEMALE:0;
        begin();
        assert(battle.mon[side].ability==BD_RIVALRY);
        choose(BATTLE_MOVE,0);
        assert(hit_amount(side)==(female==other?8:6));
        const PartyMon *p=side?&battle.wild:&party.slot[0];
        assert(p->bytes[PM_FORM]==(female?0:PARTY_FEMALE));
    }
}

static void poison_point(int side) {
    // On seed 239 the first contact roll is 75, just below 30 percent.
    // Seed 67 rolls 76. Knockouts and zero-damage contact never poison.
    static const struct { unsigned seed; int move,hp,status; } cases[]={
        {239,BD_TACKLE,60,BS_POISON}, {67,BD_TACKLE,60,0},
        {239,BD_TACKLE,1,0}, {239,BD_FALSE_SWIPE,1,0},
        {239,BD_STRUGGLE,60,BS_POISON},
        {239,BD_FALSE_SWIPE,2,BS_POISON},
        {14,BD_POISON_STING,60,0}, {14,BD_RAZOR_LEAF,60,0}, {14,BD_GUST,60,0},
        {6,BD_DOUBLE_KICK,60,BS_POISON} // first contact fails, second succeeds
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        ability_match(side,BD_RATTATA,cases[i].move,BD_NIDORAN_F,cases[i].seed);
        raw_side(1-side)->bytes[PM_HP+1]=cases[i].hp;
        party_set_nickname(raw_side(1-side),"Thorn");
        begin();
        assert(battle.mon[1-side].ability==BD_POISON_POINT);
        choose(BATTLE_MOVE,0);
        assert(hit_amount(side)>=0 && battle.mon[side].status==cases[i].status);
        if (cases[i].status) {
            expect_text(BE_STATUS,side?"Thorn's Poison Point":"Enemy Thorn's Poison Point",
                        side?"poisoned Enemy Rattata!":"poisoned Rattata!");
            if (cases[i].move==BD_DOUBLE_KICK) {
                int hits=0;
                for (int j=0;j<count;j++) {
                    if (events[j].kind==BE_DAMAGE) hits++;
                    if (events[j].kind==BE_STATUS) assert(hits==2);
                }
            }
        }
    }
    ability_match(side,BD_BULBASAUR,BD_TACKLE,BD_NIDORAN_M,239);
    begin();
    choose(BATTLE_MOVE,0);
    assert(!battle.mon[side].status); // Poison type
    ability_match(side,BD_RATTATA,BD_TACKLE,BD_NIDORAN_M,239);
    raw_side(side)->bytes[PM_STATUS]=BS_BURN;
    begin();
    choose(BATTLE_MOVE,0);
    assert(battle.mon[side].status==BS_BURN);
    ability_match(side,BD_RATTATA,BD_TACKLE,BD_NIDORAN_M,239);
    party_set_item(raw_side(side),BD_DRASH_BERRY);
    begin();
    choose(BATTLE_MOVE,0);
    assert(occurred(BE_CURED) && !occurred(BE_RESIDUAL));
    assert(!battle.mon[side].status && !battle.mon[side].item);
}

static void pidgey_abilities(int side) {
    int target=1-side;
    for (int slot=0;slot<=1;slot++) {
        ability_match(side,BD_CHARMANDER,side?BD_SMOKESCREEN:BD_SAND_ATTACK,BD_PIDGEY,45);
        raw_side(target)->bytes[PM_PERSONALITY]|=slot<<5;
        begin();
        assert(battle.mon[target].ability==(slot?BD_TANGLED_FEET:BD_KEEN_EYE));
        choose(BATTLE_MOVE,0);
        assert(battle.effect[target].stage[5]==-slot);
        if (!slot) expect_text(BE_IMMUNE,side?"Pidgey's":"Enemy Pidgey's",
                               "Keen Eye prevents accuracy loss!");
    }
    ability_match(side,BD_RATTATA,BD_TAIL_WHIP,BD_PIDGEY,45);
    begin();
    choose(BATTLE_MOVE,0);
    assert(battle.effect[target].stage[1]==-1);

    // The opening moves cannot cause confusion. Set the volatile battle
    // flag directly and probe both sides of each 8-bit accuracy threshold.
    static const struct { unsigned seed; int acc,eva,move; bool miss; } cases[]={
        {95,0,0,BD_TACKLE,false}, {4223,0,0,BD_TACKLE,true}, // 126,127
        {87,-1,0,BD_TACKLE,false}, {4215,-1,0,BD_TACKLE,true}, // 94,95
        {4106,1,0,BD_TACKLE,false}, {42,1,0,BD_TACKLE,true}, // 168,169
        {4106,2,1,BD_TACKLE,true}, // 423 * 75% / 2 = 158
        {53,3,0,BD_TACKLE,false}, // 510 / 2 = 255, no premature cap
        {53,0,0,BD_GROWL,true}, {53,-6,0,BD_WHIRLWIND,false},
        {53,-6,0,BD_STRUGGLE,false}, {53,-6,0,BD_FOCUS_ENERGY,false},
        {53,-6,0,BD_WITHDRAW,false}, {53,-6,0,BD_HELPING_HAND,false}
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        ability_match(side,BD_RATTATA,cases[i].move,BD_PIDGEY,cases[i].seed);
        raw_side(target)->bytes[PM_PERSONALITY]|=0x20;
        begin();
        assert(!battle.effect[target].confused);
        battle.effect[target].confused=true;
        battle.effect[side].stage[5]=cases[i].acc;
        battle.effect[target].stage[6]=cases[i].eva;
        choose(BATTLE_MOVE,0);
        assert(occurred(BE_MISS)==cases[i].miss);
        assert(!battle.mon[target].status);
        if (cases[i].move==BD_TACKLE) assert(occurred(BE_DAMAGE)==!cases[i].miss);
    }
    // A confused Keen Eye holder or a Tangled Feet holder with only a
    // persistent status must take the ordinary 100%-accurate hit.
    for (int slot=0;slot<=1;slot++) {
        ability_match(side,BD_RATTATA,BD_TACKLE,BD_PIDGEY,53);
        raw_side(target)->bytes[PM_PERSONALITY]|=slot<<5;
        raw_side(target)->bytes[PM_STATUS]=slot?BS_PARALYSIS:0;
        begin();
        battle.effect[side].confused=slot;
        battle.effect[target].confused=!slot;
        choose(BATTLE_MOVE,0);
        assert(hit_amount(side)>0);
    }
}

static void abilities(void) {
    for (int side=0;side<=1;side++) {
        pinch_abilities(side);
        rattata_abilities(side);
        rivalry(side);
        poison_point(side);
        pidgey_abilities(side);
    }
    ability_match(0,BD_PIDGEY,BD_GUST,BD_RATTATA,53);
    party.slot[0].bytes[PM_PERSONALITY]|=0x20|PARTY_SHINY;
    PartyMon saved=party.slot[0],reserve=generate(BD_CHARMANDER,15,123);
    assert(party_add(&party,&reserve));
    begin();
    battle.effect[0].confused=true;
    choose(BATTLE_SWITCH,1);
    assert(!battle.effect[0].confused);
    choose(BATTLE_SWITCH,0);
    assert(!battle.effect[0].confused && battle.mon[0].ability==BD_TANGLED_FEET);
    assert(!memcmp(&saved,&party.slot[0],sizeof(saved)));
    puts("Both slots and all 12 regular abilities checked");
}

static void sweep(int id,int level,int opponent,int enemy_level,int opening,unsigned seed) {
    setup(id,level,opponent,enemy_level,seed);
    begin();
    while (battle.phase!=BATTLE_DONE) {
        if (battle.phase==BATTLE_LEARN_REQUIRED) {
            char a[36],b[36];
            battle_text(&battle,a,b);
            assert(a[0] && b[0]);
            choose(BATTLE_LEARN,seed%4);
            continue;
        }
        assert(battle.phase==BATTLE_CHOICE && battle.turn<300);
        // Rotate the starting slot to exercise status-only sets and
        // eventually exhaust PP if the two members cannot hurt each other.
        int slot=(opening+battle.turn)%4,tries=0;
        while (!battle_can_choose(&battle,BATTLE_MOVE,slot)) {
            slot=(slot+1)%4;
            assert(++tries<=4);
        }
        choose(BATTLE_MOVE,slot);
    }
    assert(battle.result==BATTLE_FLED || battle.result==BATTLE_WON || battle.result==BATTLE_LOST);
}

static void roster(void) {
    const int ids[]={BD_BULBASAUR,BD_CHARMANDER,BD_SQUIRTLE,BD_DRATINI_PARTNER,
                     BD_EEVEE_PARTNER,BD_PIKACHU_PARTNER,BD_NIDORAN_F,BD_NIDORAN_M,
                     BD_PIDGEY,BD_RATTATA};
    const int levels[]={2,3,5,14,17};
    int cases=0;
    for (int i=0;i<10;i++) for (int lv=1;lv<=17;lv++)
        for (int j=6;j<10;j++) for (int k=0;k<5;k++) {
            uint32_t seed=(++cases)*0x9e3779b9u;
            sweep(ids[i],lv,ids[j],levels[k],j,seed);
            Party saved=party;
            BattleResult result=battle.result;
            uint32_t rng=battle.rng;
            unsigned turn=battle.turn;
            sweep(ids[i],lv,ids[j],levels[k],j,seed);
            assert(!memcmp(&saved,&party,sizeof(saved)));
            assert(result==battle.result && rng==battle.rng && turn==battle.turn);
        }
    int moves=0;
    for (int i=1;i<1024;i++) if (bd_move(i) && used_move[i]) moves++;
    assert(moves>=44); // The full ID sweep is in tests/battle_full.c.
    for (int i=1;i<=BE_DECLINED;i++) assert(seen&(1u<<i));
    printf("%d wild matchups replayed twice, %d moves, %d event types\n",cases,moves,BE_DECLINED);
}

// These scenarios include four positions and, in some cases, a vacant
// lead. Keep the earlier two-battler replay and its exact counts intact.
static void field_drain(void) {
    count=0;
    while (battle.phase==BATTLE_EVENT || battle.phase==BATTLE_LEARN_REQUIRED) {
        if (battle.phase==BATTLE_LEARN_REQUIRED) {
            assert(battle_choose(&battle,BATTLE_LEARN,-1));
            continue;
        }
        BattleEvent e=battle.event;
        assert(e.side<4 && count<100 && e.kind>BE_NONE && e.kind<=BE_FIELD);
        assert(!e.critical || e.kind==BE_DAMAGE);
        if (e.kind==BE_CRITICAL) assert(count && events[count-1].critical);
        if (count && events[count-1].critical) assert(e.kind==BE_CRITICAL);
        events[count++]=e;
        for (int s=0;s<4;s++) if (battle.index[s]!=BATTLE_NO_SLOT) {
            BattleMon *m=&battle.mon[s];
            const PartyMon *raw=(s&1)?(battle.trainer?
                party_peek(battle.enemy,battle.index[s]):s==1?&battle.wild:&battle.wild_partner):
                party_peek(&party,battle.index[s]);
            BattleMon saved=read_mon(raw);
            assert(m->hp<=m->max_hp && m->hp==saved.hp && m->status==saved.status);
            assert(m->item==saved.item && battle.index[s]!=battle.index[s^2]);
        }
        assert(battle_advance(&battle));
    }
}
static void field_choice(BattleAction action,int slot,int target) {
    assert(battle_choose_target(&battle,action,slot,target,0,false));
    field_drain();
}
static void field_move(int slot,int target) { field_choice(BATTLE_MOVE,slot,target); }
static void field_switch(int slot) { field_choice(BATTLE_SWITCH,slot,-1); }
static int field_events(BattleEventKind kind,int side) {
    int total=0;
    for (int i=0;i<count;i++) total+=events[i].kind==kind && events[i].side==side;
    return total;
}
static void combo(PartyMon *raw,int first,int second) {
    only(raw,first);
    if (second) {
        BattleMon m=read_mon(raw);
        m.move[1]=second; m.pp[1]=bd_move(second)->pp;
        party_write(raw,&m);
    }
}
static void join_party(int species,int level,int first,int second) {
    PartyMon raw=generate(species,level,51+party.count);
    combo(&raw,first,second);
    party_set_item(&raw,0);
    assert(party_add(&party,&raw));
}
static void shift_style(void) {
    enum { YES, NO, SET, ROOTED, RETREAT, SHED, GHOST, ALONE, PAIR, PIVOT, BOTH, MASK };
    for (int mode=YES;mode<=MASK;mode++) {
        Party enemy;
        party_init(&enemy);
        setup(mode==GHOST?BD_GENGAR:BD_CHARIZARD,65,BD_RATTATA,4,642);
        only(&party.slot[0],mode==PIVOT?BD_U_TURN:mode==BOTH?BD_EXPLOSION:BD_AERIAL_ACE);
        party_set_item(&party.slot[0],mode==SHED?BAG_SHED_SHELL:0);
        if (mode!=ALONE) join_party(BD_BULBASAUR,50,BD_AERIAL_ACE,0);
        if (mode==PAIR) join_party(BD_CHANSEY,48,BD_SPLASH,0);
        only(&wild,BD_SPLASH);
        assert(party_add(&enemy,&wild));
        PartyMon reserve=generate(mode==MASK?BD_ZORUA:BD_SQUIRTLE,5,745);
        only(&reserve,BD_SPLASH);
        party_set_item(&reserve,0);
        assert(party_add(&enemy,&reserve));
        if (mode==MASK || mode==PAIR) {
            reserve=generate(BD_PIDGEY,8,875);
            only(&reserve,BD_SPLASH);
            assert(party_add(&enemy,&reserve));
        }
        assert(battle_begin_trainer(&battle,&enemy,mode==PAIR));
        battle.shift_style=mode!=SET;
        field_drain();
        battle.effect[0].ingrain=mode==ROOTED || mode==GHOST;
        battle.effect[0].no_retreat=mode==RETREAT || mode==SHED;
        field_move(0,mode==BOTH?-1:1);
        if (mode==PAIR) field_move(0,1);
        assert(field_events(BE_FAINT,1)==1);
        if (mode==PIVOT || mode==BOTH) {
            // U-turn has already opened the picker. Explosion replaces
            // both sides. Neither should offer a second free switch.
            assert(battle.phase==BATTLE_SWITCH_REQUIRED && !battle_can_choose(&battle,BATTLE_RUN,0));
            field_switch(1);
            assert(battle.phase==BATTLE_CHOICE && battle.active==1 && battle.index[1]==1);
            continue;
        }
        if (mode==SET || mode==ROOTED || mode==RETREAT || mode==ALONE || mode==PAIR) {
            assert(battle.phase==BATTLE_CHOICE && field_events(BE_SEND,1)==1);
            continue;
        }
        assert(!occurred(BE_SEND) && battle.phase==BATTLE_SHIFT_OFFER);
        assert(battle.index[1]==1 && battle.chooser==0 && battle.mon[0].hp);
        assert(!battle_choose(&battle,BATTLE_RUN,0) && !battle_choose(&battle,BATTLE_MOVE,0));
        assert(!battle_choose(&battle,BATTLE_SWITCH,0) && !battle_choose(&battle,BATTLE_SWITCH,2));
        assert(battle_can_choose(&battle,BATTLE_SWITCH,1) && battle_can_choose(&battle,BATTLE_SWITCH,-1));
        char one[36],two[36];
        battle_text(&battle,one,two);
        assert(!strcmp(one,mode==MASK?"Pidgey is up next.":"Squirtle is up next."));
        assert(!strcmp(two,"Change Pokémon?"));
        assert(!battle_advance(&battle));
        unsigned turn=battle.turn;
        bool stay=mode==NO || mode==MASK;
        field_switch(stay?-1:1);
        assert(battle.phase==BATTLE_CHOICE && battle.turn==turn && battle.active==!stay);
        assert(events[0].kind==BE_SEND && events[0].side==1);
        assert(!occurred(BE_USED) && field_events(BE_RECALL,0)==!stay);
        assert(battle.reward_mask[1]==(1u<<battle.active));
        if (!stay) {
            assert(events[1].kind==BE_RECALL && events[2].kind==BE_SEND && events[2].side==0);
            unsigned old=read_mon(&party.slot[0]).exp;
            field_move(0,1);
            assert(battle.phase==BATTLE_DONE && battle.result==BATTLE_WON);
            assert(read_mon(&party.slot[0]).exp==old);
        }
    }
}
static void field_pair(int species,int level,int move) {
    PartyMon other=generate(species,level,971);
    only(&other,move);
    party_set_item(&other,0);
    assert(battle_begin_double(&battle,&wild,&other));
    field_drain();
    assert(battle.phase==BATTLE_CHOICE && battle.chooser==0);
}
static void trap_links(void) {
    for (int leave=0;leave<=2;leave+=2) {
        setup(BD_RATTATA,20,BD_SNORLAX,60,789);
        combo(&party.slot[0],BD_WRAP,BD_SPLASH);
        party_set_item(&party.slot[0],BAG_BINDING_BAND);
        join_party(BD_BULBASAUR,25,BD_MEAN_LOOK,BD_SPLASH);
        join_party(BD_SQUIRTLE,25,BD_SPLASH,0);
        only(&wild,BD_SPLASH);
        party_set_item(&wild,0);
        field_pair(BD_SNORLAX,60,BD_SPLASH);
        battle.mon[0].ability=BD_NO_GUARD;
        field_move(0,1);
        field_move(0,1);
        BattleEffects *e=&battle.effect[1];
        assert(e->binding>=3 && e->binder==0 && e->binding_move==BD_WRAP && e->binding_band);
        assert(e->trapped && e->trapper==2 && field_events(BE_RESIDUAL,1)==1);
        int before=battle.mon[1].hp,turns=e->binding;
        // The original remembers Binding Band at the time Wrap connects.
        battle.mon[0].item=0;
        party_set_item(&party.slot[0],0);
        if (leave==0) { field_switch(2); field_move(1,-1); }
        else { field_move(1,-1); field_switch(2); }
        assert(battle.index[leave]==2);
        if (leave==0) {
            assert(!e->binding && !e->binding_move && !e->binding_band);
            assert(e->trapped && e->trapper==2 && battle.mon[1].hp==before);
        } else {
            assert(e->binding==turns-1 && e->binder==0 && !e->trapped);
            assert(before-battle.mon[1].hp==battle.mon[1].max_hp/6);
        }
    }
    setup(BD_RATTATA,30,BD_SNORLAX,25,789);
    only(&party.slot[0],BD_SPLASH); only(&wild,BD_MEAN_LOOK);
    join_party(BD_BULBASAUR,25,BD_SPLASH,0);
    assert(battle_begin(&battle,&wild)); field_drain();
    battle.mon[0].ability=BD_RUN_AWAY;
    field_move(0,-1);
    assert(battle.effect[0].trapped && !battle_can_choose(&battle,BATTLE_SWITCH,1));
    battle.mon[0].item=BAG_SHED_SHELL;
    assert(battle_can_choose(&battle,BATTLE_SWITCH,1));
    battle.mon[0].item=0;
    field_choice(BATTLE_RUN,0,-1);
    assert(battle.result==BATTLE_FLED);
    for (int anchor=0;anchor<2;anchor++) {
        setup(BD_SNORLAX,70,BD_BULBASAUR,22,417);
        combo(&party.slot[0],BD_SPLASH,BD_BATON_PASS);
        join_party(BD_SNORLAX,70,BD_SPLASH,0);
        only(&wild,anchor?BD_ANCHOR_SHOT:BD_MEAN_LOOK);
        assert(battle_begin(&battle,&wild)); field_drain();
        battle.mon[0].spe=1;
        field_move(0,-1);
        assert(battle.effect[0].trapped && battle.effect[0].anchor==anchor);
        field_move(1,-1);
        assert(battle.phase==BATTLE_SWITCH_REQUIRED);
        assert(!battle_choose(&battle,BATTLE_RUN,0));
        field_switch(1);
        assert(battle.index[0]==1 && battle.effect[0].trapped==!anchor);
        assert(battle_can_choose(&battle,BATTLE_SWITCH,0)==anchor);
    }
}

static void calm_battle(bool doubles) {
    setup(BD_RATTATA,45,BD_RATTATA,45,333);
    only(&party.slot[0],BD_SPLASH);
    only(&wild,BD_SPLASH);
    party_set_item(&party.slot[0],0);
    party_set_item(&wild,0);
    if (doubles) {
        join_party(BD_RATTATA,45,BD_SPLASH,0);
        field_pair(BD_RATTATA,45,BD_SPLASH);
    } else {
        assert(battle_begin(&battle,&wild));
        field_drain();
    }
}
static void idle_turn(void) {
    field_move(0,-1);
    if (battle.phase==BATTLE_CHOICE && battle.chooser==2) field_move(0,-1);
}
static int first_event_side(BattleEventKind kind) {
    for (int i=0;i<count;i++) if (events[i].kind==kind) return events[i].side;
    return -1;
}
static void speed_order(void) {
    // SnapshotResidualOrder ignores Trick Room in singles. DoublesSpeedKey
    // inverts the saved order as well as the commands.
    for (int pair=0;pair<2;pair++) {
        calm_battle(pair);
        battle.trick_room=3;
        battle.mon[0].spe=430;
        battle.mon[1].spe=10;
        battle.mon[0].status=battle.mon[1].status=BS_POISON;
        idle_turn();
        assert(first_event_side(BE_USED)==1 && first_event_side(BE_RESIDUAL)==pair);
    }
    setup(BD_CHARIZARD,45,BD_BLASTOISE,45,3817);
    only(&party.slot[0],BD_SPLASH);only(&wild,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_CHARIZARDITE_Y);
    party_set_item(&wild,BAG_BLASTOISINITE);
    Party enemy;
    party_init(&enemy);
    assert(party_add(&enemy,&wild) && battle_begin_trainer(&battle,&enemy,false));
    field_drain();
    battle.trick_room=4;
    battle.mon[0].spe=180;battle.mon[1].spe=60;
    battle.mega_key[0]=battle.mega_key[1]=true;
    assert(battle_choose_target(&battle,BATTLE_MOVE,0,-1,0,true));
    field_drain();
    assert(occurred(BE_MEGA)==2 && first_event_side(BE_MEGA)==0);
    assert(first_event_side(BE_USED)==1);
    // A weather boost caps the stored stat at 999 before an Iron Ball
    // halves it. Choice Scarf, Quick Powder and Tailwind can exceed 999.
    calm_battle(false);
    battle.mon[0].spe=620;
    battle.mon[0].ability=BD_SWIFT_SWIM;
    battle.mon[0].item=BAG_IRON_BALL;
    battle.weather=BW_RAIN;
    battle.weather_turns=3;
    battle.mon[1].spe=500;
    idle_turn();
    assert(first_event_side(BE_USED)==1);
    // Gyro Ball uses the same two effective Speeds. Scaling the pair from
    // 550:720 to 1100:1440 must leave the exact damage roll unchanged.
    int first=0;
    for (int scale=1;scale<=2;scale++) {
        setup(BD_CHARMANDER,50,BD_SNORLAX,65,1112);
        only(&party.slot[0],BD_GYRO_BALL);only(&wild,BD_SPLASH);
        party_set_item(&wild,0);
        assert(battle_begin(&battle,&wild));field_drain();
        battle.team[0].tailwind=battle.team[1].tailwind=3;
        battle.mon[0].spe=275*scale;
        battle.mon[1].spe=360*scale;
        int hp=battle.mon[1].hp;
        idle_turn();
        assert(first_event_side(BE_USED)==1 && hp>battle.mon[1].hp);
        if (scale==1) first=hp-battle.mon[1].hp;
        else assert(first==hp-battle.mon[1].hp);
    }
}
static void entry_effects(void) {
    // Check_Entrance_Ability resolves both sides' herbs before commands.
    static const struct {
        int ability,item,attack,speed;
        bool consumed;
    } reactions[]={
        {BD_UNBURDEN,BAG_WHITE_HERB,0,0,true},
        {BD_CONTRARY,BAG_CLEAR_AMULET,1,0,false},
        {BD_RATTLED,BAG_ADRENALINE_ORB,-1,2,true},
        {BD_INNER_FOCUS,BAG_ADRENALINE_ORB,0,1,true},
        {BD_DEFIANT,BAG_CLEAR_AMULET,0,0,false},
        {BD_DEFIANT,0,1,0,false}
    };
    for (unsigned i=0;i<sizeof(reactions)/sizeof(*reactions);i++) {
        setup(BD_RATTATA,30,BD_ARCANINE,45,723);
        party_set_item(&party.slot[0],reactions[i].item);
        assert(battle_begin(&battle,&wild));
        battle.mon[0].ability=reactions[i].ability;
        battle.mon[1].ability=BD_INTIMIDATE;
        field_drain();
        assert(!battle.turn && battle.phase==BATTLE_CHOICE);
        assert(battle.effect[0].stage[0]==reactions[i].attack);
        assert(battle.effect[0].stage[2]==reactions[i].speed);
        assert(battle.mon[0].item==(reactions[i].consumed?0:reactions[i].item));
        assert(battle.effect[0].unburden==(i==0));
    }
    // A replacement's Intimidate has to pass the Substitute check.
    setup(BD_CHANSEY,40,BD_RATTATA,4,857);
    Party enemy;
    party_init(&enemy);
    combo(&party.slot[0],BD_SUBSTITUTE,BD_SEISMIC_TOSS);
    only(&wild,BD_SPLASH);
    assert(party_add(&enemy,&wild));
    PartyMon next=generate(BD_GYARADOS,35,47);
    next.bytes[PM_PERSONALITY]&=~0x60;
    assert(read_mon(&next).ability==BD_INTIMIDATE && party_add(&enemy,&next));
    assert(battle_begin_trainer(&battle,&enemy,false));
    field_drain();
    field_move(0,-1);
    field_move(1,1);
    assert(battle.index[1]==1 && battle.effect[0].substitute && !battle.effect[0].stage[0]);

    // Download compares stored defenses. Assault Vest is only applied
    // during damage calculation, while Fur Coat changes the stored stat.
    for (int mode=0;mode<4;mode++) {
        setup(BD_PORYGON,30,BD_RATTATA,27,43);
        party_set_item(&wild,mode==0?BAG_ASSAULT_VEST:0);
        assert(battle_begin(&battle,&wild));
        battle.mon[0].ability=BD_DOWNLOAD;
        battle.mon[1].ability=mode==1?BD_FUR_COAT:BD_GUTS;
        battle.mon[1].def=mode==0?120:mode==2?100:70;
        battle.mon[1].spd=100;
        field_drain();
        assert(battle.effect[0].stage[0]==(mode==3) && battle.effect[0].stage[3]==(mode!=3));
    }
    // DoublesLoadFoeFor selects the opposite lane for awareness. Only
    // abilities with their own doubles handlers visit both opponents.
    const int senses[]={BD_FOREWARN,BD_ANTICIPATION,BD_SUPERSWEET_SYRUP,BD_FRISK,BD_DOWNLOAD};
    for (unsigned i=0;i<sizeof(senses)/sizeof(*senses);i++) {
        setup(BD_RATTATA,35,BD_RATTATA,24,180);
        join_party(BD_SQUIRTLE,42,BD_SPLASH,0);
        only(&wild,BD_TACKLE);
        party_set_item(&wild,BAG_CHOICE_BAND);
        PartyMon other=generate(BD_RATTATA,25,55);
        only(&other,BD_FISSURE);
        party_set_item(&other,BAG_ASSAULT_VEST);
        assert(battle_begin_double(&battle,&wild,&other));
        battle.mon[0].ability=senses[i];
        battle.mon[1].def=60;battle.mon[1].spd=100;
        battle.mon[3].def=145;battle.mon[3].spd=100;
        field_drain();
        switch(senses[i]) {
        case BD_FOREWARN:
            assert(field_events(BE_EFFECT,0)==1);
            for(int j=0;j<count;j++) if(events[j].kind==BE_EFFECT && !events[j].side)
                assert(events[j].amount==BD_TACKLE);
            break;
        case BD_ANTICIPATION:assert(!field_events(BE_EFFECT,0));break;
        case BD_SUPERSWEET_SYRUP:
            assert(battle.effect[1].stage[6]==-1 && !battle.effect[3].stage[6]);
            break;
        case BD_FRISK:
            assert(field_events(BE_EFFECT,1)==1 && field_events(BE_EFFECT,3)==1);
            break;
        case BD_DOWNLOAD:assert(!battle.effect[0].stage[0] && battle.effect[0].stage[3]==1);break;
        }
    }
}
static void entry_hazards(void) {
    // PlaceEntryHazard has one Spikes flag, two Toxic Spikes flags
    // and one Stealth Rock flag. All failed layers still cost PP.
    const int hazards[]={BD_SPIKES,BD_TOXIC_SPIKES,BD_STEALTH_ROCK};
    for (int i=0;i<3;i++) {
        setup(BD_RATTATA,34,BD_RATTATA,27,43);
        only(&party.slot[0],hazards[i]);
        only(&wild,BD_SPLASH);
        assert(battle_begin(&battle,&wild));
        field_drain();
        int layers=i==1?2:1,pp=battle.mon[0].pp[0];
        for (int n=1;n<=layers+1;n++) {
            field_move(0,-1);
            assert(battle.mon[0].pp[0]==pp-n);
            assert(field_events(BE_FAILED,0)==(n>layers));
            assert(battle.team[1].spikes==(i==0));
            assert(battle.team[1].toxic_spikes==(i==1?(n>1?2:1):0));
            assert(battle.team[1].stealth_rock==(i==2));
        }
    }
    // ApplyToxicSpikes checks grounding and absorption before the boots.
    // Immediate status berries must resolve before any action or poison tick.
    static const struct {
        int species,item,poison;
        bool spikes,absorb,cure;
    } cases[]={
        {BD_RATTATA,0,BS_POISON|BS_TOXIC,true,false,false},
        {BD_RATTATA,BAG_HEAVY_DUTY_BOOTS,0,false,false,false},
        {BD_RATTATA,BAG_AIR_BALLOON,0,false,false,false},
        {BD_RATTATA,BAG_PECHA_BERRY,0,true,false,true},
        {BD_RATTATA,BAG_LUM_BERRY,0,true,false,true},
        {BD_MAGNEMITE,0,0,true,false,false},
        {BD_NIDORAN_M,0,0,true,true,false},
        {BD_NIDORAN_M,BAG_HEAVY_DUTY_BOOTS,0,false,true,false},
        {BD_ZUBAT,BAG_HEAVY_DUTY_BOOTS,0,false,false,false},
        {BD_ZUBAT,BAG_IRON_BALL,0,true,true,false}
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        setup(BD_RATTATA,35,BD_RATTATA,24,180);
        join_party(cases[i].species,35,BD_SPLASH,0);
        party_set_item(&party.slot[1],cases[i].item);
        only(&wild,BD_SPLASH);
        assert(battle_begin(&battle,&wild));
        field_drain();
        battle.team[0].spikes=1;
        battle.team[0].toxic_spikes=2;
        field_switch(1);
        assert(battle.mon[0].status==cases[i].poison);
        assert(battle.mon[0].item==(cases[i].cure?0:cases[i].item));
        assert(battle.team[0].toxic_spikes==(cases[i].absorb?0:2));
        int hp=battle.mon[0].max_hp;
        assert(battle.mon[0].hp==hp-(cases[i].spikes?hp/8:0)-(cases[i].poison?hp/16:0));
        if (cases[i].cure) {
            assert(field_events(BE_CURED,0)==1);
            int k=0;
            while (k<count && events[k].kind!=BE_CURED && events[k].kind!=BE_USED) k++;
            assert(k<count && events[k].kind==BE_CURED);
        }
    }
}
static void hazard_moves(void) {
    // DoDefog lowers evasion before clearing Mist. Field or weather
    // removal can succeed even when no stat change is possible.
    for (int mode=0;mode<5;mode++) {
        setup(BD_RATTATA,35,BD_RATTATA,24,180);
        only(&party.slot[0],BD_DEFOG);
        only(&wild,BD_HARDEN);
        assert(battle_begin(&battle,&wild));
        field_drain();
        if (mode==0) {
            battle.team[0].spikes=1;
            battle.team[0].reflect=4;
            battle.team[1].mist=battle.team[1].light_screen=battle.team[1].safeguard=4;
            battle.team[1].toxic_spikes=2;
            battle.terrain=BT_GRASSY;
            battle.terrain_turns=255;
        } else if (mode<4) {
            battle.effect[1].stage[6]=-6;
            if (mode<3) {
                battle.weather=BW_FOG;
                battle.weather_turns=255;
                if (mode==2) battle.mon[1].ability=BD_CLOUD_NINE;
            }
        }
        field_move(0,1);
        assert(!battle.weather && !battle.weather_turns && !battle.terrain && !battle.terrain_turns);
        assert(!battle.team[0].spikes && !battle.team[1].toxic_spikes);
        assert(!battle.team[1].mist && !battle.team[1].light_screen && !battle.team[1].safeguard);
        assert(battle.team[0].reflect==(mode==0?3:0));
        assert(battle.effect[1].stage[6]==(mode==0?0:mode==4?-1:-6));
        assert(field_events(BE_FAILED,1)==(mode==3));
        assert(field_events(BE_FIELD,0)==(mode<3));
    }
    // Both on-hit hazard commands check Sheer Force before touching
    // either side, including a hit that only damages a Substitute.
    for (int mode=0;mode<8;mode++) {
        bool spin=mode&1,sheer=mode&2,doll=mode&4;
        setup(BD_RATTATA,35,BD_CHANSEY,55,180);
        only(&party.slot[0],spin?BD_RAPID_SPIN:BD_STONE_AXE);
        only(&wild,BD_SPLASH);
        assert(battle_begin(&battle,&wild));
        field_drain();
        battle.mon[0].ability=sheer?BD_SHEER_FORCE:BD_GUTS;
        battle.mon[1].ability=BD_NO_GUARD;
        battle.effect[1].substitute=doll?200:0;
        battle.team[0].spikes=1;
        battle.team[0].toxic_spikes=2;
        battle.team[0].stealth_rock=true;
        battle.effect[0].binding=3;
        battle.effect[0].seeded=true;
        battle.effect[0].seeder=1;
        field_move(0,1);
        bool kept=!spin || sheer;
        assert(battle.team[1].stealth_rock==(!spin && !sheer));
        assert(battle.team[0].stealth_rock==kept && battle.team[0].spikes==kept);
        assert(battle.team[0].toxic_spikes==(kept?2:0));
        assert(battle.effect[0].seeded==kept && battle.effect[0].binding==(kept?2:0));
        assert(battle.effect[0].stage[2]==!kept);
    }
}
static void escape_rules(void) {
    // BattleMenu_Run returns a blocked attempt straight to the menu.
    // Only losing a Speed roll hands the enemy an action.
    for (int mode=0;mode<5;mode++) {
        calm_battle(false);
        battle.mon[0].ability=BD_GUTS;
        battle.fixed_trap=mode==0;
        battle.effect[0].ingrain=mode==1;
        battle.effect[0].trapped=mode==2;
        battle.effect[0].binding=mode==3?2:0;
        if (mode==4) battle.mon[1].ability=BD_SHADOW_TAG;
        unsigned rng=battle.rng;
        field_choice(BATTLE_RUN,0,-1);
        assert(battle.phase==BATTLE_CHOICE && !battle.turn && !battle.escapes);
        assert(count==1 && events[0].kind==BE_NO_ESCAPE && rng==battle.rng);
    }
    // A blocked second choice preserves the player's first command.
    calm_battle(true);
    battle.fixed_trap=true;
    field_move(0,-1);
    assert(battle.chooser==2 && battle.ready==1);
    field_choice(BATTLE_RUN,0,-1);
    assert(battle.chooser==2 && battle.ready==1 && !battle.turn && battle_undo(&battle));
    // ApplyHeldEscapeSpeeds reads stored Speed plus equipment. Tailwind
    // doesn't enter this formula, even when it changes move order.
    for (int mode=0;mode<3;mode++) {
        setup(BD_BULBASAUR,5,BD_RATTATA,17,506);
        only(&wild,BD_TAIL_WHIP);
        begin();
        battle.mon[0].spe=90;
        battle.mon[1].spe=130;
        if (mode==1) battle.team[0].tailwind=2;
        if (mode==2) battle.mon[0].item=BAG_CHOICE_SCARF;
        choose(BATTLE_RUN,0);
        if (mode==2) assert(battle.result==BATTLE_FLED);
        else assert(occurred(BE_NO_ESCAPE)==1 && occurred(BE_USED)==1);
    }
}
static void exit_abilities(void) {
    for (int mode=0;mode<4;mode++) {
        setup(BD_CHANSEY,70,BD_RATTATA,3,626);
        only(&party.slot[0],BD_SEISMIC_TOSS);only(&wild,BD_SPLASH);
        party_set_item(&party.slot[0],0);
        party.slot[0].bytes[PM_STATUS]=BS_BURN;
        Party enemy;
        party_init(&enemy);
        if (mode==2) {
            assert(party_add(&enemy,&wild) && battle_begin_trainer(&battle,&enemy,false));
        } else assert(battle_begin(&battle,&wild));
        field_drain();
        battle.mon[0].ability=mode==3?BD_REGENERATOR:BD_NATURAL_CURE;
        battle.mon[0].hp-=20;
        assert(battle.mon[0].status==BS_BURN);
        int hp=battle.mon[0].hp;
        if (mode==1 || mode==3) field_choice(BATTLE_RUN,0,-1);
        else field_move(0,1);
        assert(battle.phase==BATTLE_DONE);
        BattleMon saved=read_mon(&party.slot[0]);
        if (mode==3) assert(saved.status==BS_BURN && saved.hp==hp);
        else assert(!saved.status);
    }
}
static void weather_timing(void) {
    for (int rock=0;rock<2;rock++) {
        setup(BD_RATTATA,45,BD_RATTATA,45,333);
        combo(&party.slot[0],BD_SANDSTORM,BD_SPLASH);
        only(&wild,BD_SPLASH);
        party_set_item(&party.slot[0],rock?BAG_SMOOTH_ROCK:0);
        party_set_item(&wild,0);
        assert(battle_begin(&battle,&wild)); field_drain();
        int max=battle.mon[0].max_hp;
        field_move(0,-1);
        int ticks=rock?7:4;
        assert(battle.weather==BW_SAND && battle.weather_turns==ticks);
        for (int i=0;i<ticks;i++) field_move(1,-1);
        assert(battle.weather==BW_CLEAR && !battle.weather_turns);
        assert(battle.mon[0].hp==max-(max/16)*ticks && !field_events(BE_RESIDUAL,0));
    }
    const int moves[]={BD_DIG,BD_DIVE,BD_FLY};
    for (unsigned i=0;i<3;i++) {
        setup(BD_RATTATA,45,BD_RATTATA,45,221);
        only(&party.slot[0],moves[i]);
        only(&wild,BD_SPLASH);
        party_set_item(&party.slot[0],0);
        assert(battle_begin(&battle,&wild)); field_drain();
        battle.weather=BW_HAIL; battle.weather_turns=255;
        field_move(0,-1);
        assert(battle.effect[0].charging && battle.weather_turns==255);
        assert(field_events(BE_RESIDUAL,0)==(moves[i]==BD_FLY));
    }
    calm_battle(false);
    battle.weather=BW_RAIN; battle.weather_turns=1;
    battle.terrain=BT_GRASSY; battle.terrain_turns=1;
    battle.mon[0].ability=BD_HYDRATION;
    battle.mon[0].status=BS_PARALYSIS;
    battle.mon[0].hp=10;
    idle_turn();
    assert(battle.weather==BW_CLEAR && battle.terrain==BT_NONE);
    assert(battle.mon[0].status==BS_PARALYSIS && battle.mon[0].hp==10+battle.mon[0].max_hp/16);
    battle.terrain=BT_GRASSY; battle.terrain_turns=255;
    battle.weather=BW_RAIN; battle.weather_turns=255;
    idle_turn();
    assert(!battle.mon[0].status && battle.terrain_turns==255 && battle.weather_turns==255);
}
static void late_abilities(void) {
    calm_battle(false);
    battle.mon[0].ability=BD_PLUS;
    battle.mon[1].ability=BD_MINUS;
    for (int i=0;i<7;i++) idle_turn();
    assert(battle.effect[0].stage[3]==6 && !battle.effect[0].stage[4]);
    assert(battle.effect[1].stage[4]==6 && !battle.effect[1].stage[3]);
    calm_battle(true);
    battle.mon[0].ability=BD_PLUS;
    battle.mon[2].ability=BD_MINUS;
    idle_turn();
    assert(!battle.effect[0].stage[3] && !battle.effect[2].stage[4]);
    bool cured=false;
    for (unsigned i=1;i<=64 && !cured;i++) {
        calm_battle(true);
        battle.rng=0x9e3779b9u*i;
        battle.mon[0].ability=BD_HEALER;
        battle.mon[2].status=BS_POISON;
        idle_turn();
        cured=!battle.mon[2].status;
        // The healer cannot preempt this turn's poison damage.
        assert(field_events(BE_RESIDUAL,2)==1);
        assert(battle.mon[2].max_hp-battle.mon[2].hp==battle.mon[2].max_hp/8);
    }
    assert(cured);
}
static void simultaneous_faints(void) {
    // HandleWeather applies damage to both positions before ending a
    // singles fight, even if the faster combatant faints first.
    calm_battle(false);
    battle.weather=BW_SAND; battle.weather_turns=2;
    battle.mon[0].hp=battle.mon[1].hp=1;
    battle.mon[1].spe=500;
    idle_turn();
    assert(occurred(BE_FAINT)==2 && occurred(BE_RESIDUAL)==2);
    assert(battle.result==BATTLE_LOST && !battle_remaining(&battle,true));
    // A surviving reserve ends this wild double KO in a win. With a
    // living opponent, only singles offer to escape after residual damage.
    for (int mode=0;mode<3;mode++) {
        calm_battle(mode==2);
        join_party(BD_SQUIRTLE,45,BD_SPLASH,0);
        battle.mon[0].hp=1; battle.mon[0].status=BS_POISON;
        if (!mode) {battle.mon[1].hp=1; battle.mon[1].status=BS_POISON;}
        idle_turn();
        if (!mode) {
            assert(battle.phase==BATTLE_DONE && battle.result==BATTLE_WON);
            assert(!battle_can_choose(&battle,BATTLE_RUN,0));
        } else {
            assert(battle.phase==BATTLE_SWITCH_REQUIRED && !battle.chooser);
            assert(battle_can_choose(&battle,BATTLE_RUN,0)==(mode==1));
            field_switch(mode);
            assert(battle.phase==BATTLE_CHOICE && battle.active==mode);
        }
    }
    // In doubles every poisoned battler participates before any of the
    // resulting KOs can award the match.
    calm_battle(true);
    for (int i=0;i<4;i++) if (i!=2) {
        battle.mon[i].hp=1; battle.mon[i].status=BS_POISON;
        battle.mon[i].spe=i==0?1:500;
    }
    idle_turn();
    int hurts=0;
    for (int i=0;i<count;i++) {
        hurts+=events[i].kind==BE_RESIDUAL;
        if (events[i].kind==BE_FAINT) assert(hurts==3);
    }
    assert(occurred(BE_FAINT)==3 && battle.result==BATTLE_WON);
    assert(!read_mon(&party.slot[0]).hp && read_mon(&party.slot[1]).hp);
    // DoublesCheckFaints processes the side opposite the active user
    // first. It keeps that side's first decision through all four KOs.
    for (int actor=0;actor<2;actor++) {
        setup(BD_RATTATA,45,BD_RATTATA,45,201);
        only(&party.slot[0],actor==0?BD_EXPLOSION:BD_SPLASH);
        only(&wild,actor==1?BD_EXPLOSION:BD_SPLASH);
        party_set_item(&party.slot[0],0);
        party_set_item(&wild,0);
        join_party(BD_RATTATA,45,BD_SPLASH,0);
        field_pair(BD_RATTATA,45,BD_SPLASH);
        for (int s=0;s<4;s++) battle.mon[s].hp=1;
        battle.mon[actor].spe=500;
        idle_turn();
        assert(occurred(BE_FAINT)==4);
        int n=0;
        for (int i=0;i<count;i++) if (events[i].kind==BE_FAINT) {
            assert(events[i].side==2*(n&1)+((n>>1)^actor^1));
            n++;
        }
        assert(battle.result==(actor?BATTLE_LOST:BATTLE_WON));
    }
}

static void faint_abilities(void) {
    static const uint8_t copied[]={BD_WONDER_GUARD,BD_NEUTRALIZING_GAS,BD_TRACE,BD_DRIZZLE};
    for (int i=0;i<4;i++) {
        calm_battle(true);
        battle.mon[0].ability=BD_POWER_OF_ALCHEMY;
        battle.mon[2].ability=copied[i];
        battle.mon[2].status=BS_POISON;
        battle.mon[2].hp=1;
        idle_turn();
        assert(field_events(BE_FAINT,2)==1);
        bool weather=copied[i]==BD_DRIZZLE;
        assert(battle.mon[0].ability==(weather?BD_DRIZZLE:BD_POWER_OF_ALCHEMY));
        assert(battle.weather==(weather?BW_RAIN:BW_CLEAR));
    }
    // A selected ally uses the opposing battler area for CheckFaint.
    // Moxie and Battle Bond use the direct KO, unlike stat-drop responses.
    for (int i=0;i<3;i++) {
        setup(BD_RATTATA,45,BD_RATTATA,45,312);
        only(&party.slot[0],BD_TACKLE);
        only(&wild,BD_SPLASH);
        join_party(BD_RATTATA,45,i==2?BD_DESTINY_BOND:BD_SPLASH,0);
        field_pair(BD_RATTATA,45,BD_SPLASH);
        battle.mon[0].ability=i==1?BD_BATTLE_BOND:BD_MOXIE;
        battle.mon[2].hp=1;
        battle.mon[2].spe=500;
        field_move(0,2);
        field_move(0,-1);
        assert(field_events(BE_FAINT,2)==1);
        if (i==2) {
            assert(field_events(BE_FAINT,0)==1 && battle.result==BATTLE_LOST);
        } else {
            assert(battle.effect[0].stage[0]==1);
            assert(battle.effect[0].stage[2]==i && battle.effect[0].stage[3]==i);
            assert(battle.team[0].bond_used==(i==1));
        }
    }
}
static void berserk_reactions(void) {
    // Twister hits both foes. A Sitrus Berry can take one back above
    // half before FinishBerserkReactions checks the queued crossing.
    for (int force=0;force<2;force++) {
        setup(BD_SQUIRTLE,15,BD_SNORLAX,60,81);
        only(&party.slot[0],BD_TWISTER);
        only(&wild,BD_SPLASH);
        party_set_item(&wild,BAG_SITRUS_BERRY);
        join_party(BD_RATTATA,15,BD_SPLASH,0);
        field_pair(BD_SNORLAX,60,BD_SPLASH);
        battle.mon[0].ability=force?BD_SHEER_FORCE:BD_NO_ABILITY;
        for (int d=1;d<4;d+=2) {
            battle.mon[d].ability=BD_BERSERK;
            battle.mon[d].hp=battle.mon[d].max_hp/2+1;
        }
        idle_turn();
        assert(occurred(BE_DAMAGE)==2);
        assert(!battle.mon[1].item && battle.mon[1].hp>battle.mon[1].max_hp/2);
        assert(battle.mon[3].hp<=battle.mon[3].max_hp/2);
        assert(!battle.effect[1].stage[3] && battle.effect[3].stage[3]==!force);
        assert(!battle.effect[1].berserk && !battle.effect[3].berserk);
        idle_turn();
        assert(battle.effect[3].stage[3]==!force); // remaining below half never retriggers
    }
}

static void switch_fixture(int move,int item) {
    setup(BD_SNORLAX,70,BD_SQUIRTLE,14,7001);
    only(&party.slot[0],BD_SPLASH);
    only(&wild,move);
    party_set_item(&party.slot[0],item);
    party_set_item(&wild,0);
    join_party(BD_RATTATA,45,BD_SPLASH,0);
    assert(battle_begin(&battle,&wild));
    field_drain();
}
static void switch_item_reactions(void) {
    for (int force=0;force<2;force++) {
        switch_fixture(BD_BUBBLE,BAG_EJECT_BUTTON);
        battle.mon[1].ability=force?BD_SHEER_FORCE:BD_NO_ABILITY;
        idle_turn();
        assert(occurred(BE_DAMAGE)==1 && !battle.effect[0].hit_switch);
        if (force) {
            assert(battle.phase==BATTLE_CHOICE && battle.mon[0].item==BAG_EJECT_BUTTON);
        } else {
            assert(battle.phase==BATTLE_SWITCH_REQUIRED && !battle.mon[0].item);
            assert(!battle_choose(&battle,BATTLE_RUN,0));
            field_switch(1);
            assert(battle.index[0]==1 && battle.phase==BATTLE_CHOICE);
        }
    }
    switch_fixture(BD_KNOCK_OFF,BAG_EJECT_BUTTON);
    idle_turn();
    assert(battle.phase==BATTLE_CHOICE && !battle.mon[0].item);
    assert(battle.knocked_off[0][0]==BAG_EJECT_BUTTON);
    // The first hit cannot consume a Button on a holder that faints
    // to the second one. The prompt here is a normal KO replacement.
    switch_fixture(BD_DOUBLE_KICK,BAG_EJECT_BUTTON);
    battle.mon[0].ability=BD_SHELL_ARMOR;
    battle.mon[0].hp=5; battle.mon[0].def=600;
    idle_turn();
    assert(occurred(BE_DAMAGE)==2 && field_events(BE_FAINT,0)==1);
    assert(battle.phase==BATTLE_SWITCH_REQUIRED && battle.mon[0].item==BAG_EJECT_BUTTON);
    field_switch(1);
    assert(read_mon(&party.slot[0]).item==BAG_EJECT_BUTTON);
    for (int parting=0;parting<2;parting++) {
        switch_fixture(parting?BD_PARTING_SHOT:BD_GROWL,BAG_EJECT_PACK);
        idle_turn();
        assert(battle.effect[0].stage[0]==-1 && !battle.effect[0].eject_pack);
        if (parting) {
            assert(battle.effect[0].stage[3]==-1);
            assert(battle.phase==BATTLE_CHOICE && battle.mon[0].item==BAG_EJECT_PACK);
        } else {
            assert(battle.phase==BATTLE_SWITCH_REQUIRED && !battle.mon[0].item);
            field_switch(1);
            assert(battle.index[0]==1 && battle.phase==BATTLE_CHOICE);
        }
    }
    for (int mode=0;mode<5;mode++) {
        // No legal user replacement leaves Red Card intact. With a
        // replacement, Suction Cups/Ingrain prevent expulsion only.
        setup(BD_SQUIRTLE,14,BD_SNORLAX,70,874);
        only(&party.slot[0],BD_BUBBLE);
        only(&wild,BD_SPLASH);
        party_set_item(&party.slot[0],0);
        party_set_item(&wild,BAG_RED_CARD);
        if (mode) join_party(BD_RATTATA,45,BD_SPLASH,0);
        assert(battle_begin(&battle,&wild));
        field_drain();
        battle.mon[0].ability=mode==1?BD_SUCTION_CUPS:mode==2?BD_SHEER_FORCE:BD_NO_ABILITY;
        battle.effect[0].ingrain=mode==3;
        idle_turn();
        assert(occurred(BE_DAMAGE)==1 && !battle.effect[1].hit_switch);
        bool kept=mode==0 || mode==2;
        assert(battle.mon[1].item==(kept?BAG_RED_CARD:0));
        if (mode==4) assert(battle.phase==BATTLE_DONE && battle.result==BATTLE_FLED);
        else assert(battle.phase==BATTLE_CHOICE && battle.index[0]==0);
    }
}

static void trainer_item_switches(void) {
    static Party enemy;
    for (int mode=0;mode<4;mode++) {
        setup(BD_SQUIRTLE,18,BD_SNORLAX,70,7001);
        only(&party.slot[0],BD_U_TURN);
        party_set_item(&party.slot[0],0);
        join_party(BD_RATTATA,45,BD_SPLASH,0);
        party_init(&enemy);
        only(&wild,BD_SPLASH);
        party_set_item(&wild,mode==2?BAG_RED_CARD:BAG_EJECT_BUTTON);
        assert(party_add(&enemy,&wild));
        party_set_item(&wild,0);
        assert(party_add(&enemy,&wild));
        assert(battle_begin_trainer(&battle,&enemy,false));
        if (mode==1 || mode==3) battle.trainer_class[0]=1; // Cissy forces party order
        battle.tournament=mode==3;
        field_drain();
        idle_turn();
        if (mode==1) {
            assert(battle.phase==BATTLE_SWITCH_REQUIRED && battle.chooser==0);
            field_switch(1);
            assert(battle.index[0]==1 && !battle.index[1] && battle.mon[1].item==BAG_EJECT_BUTTON);
        } else {
            // A Card forces the user out. A Button replaces the target.
            // Neither switch leaves an extra U-Turn prompt behind.
            assert(!read_mon(&enemy.slot[0]).item);
            assert(battle.index[0]==(mode==2) && battle.index[1]==(mode!=2));
        }
        assert(battle.phase==BATTLE_CHOICE);
    }
}
static void start_contact(int move,int ability,int ours,int theirs) {
    setup(BD_RATTATA,45,BD_SNORLAX,60,9001);
    only(&party.slot[0],move);
    only(&wild,BD_SPLASH);
    party_set_item(&party.slot[0],ours);
    party_set_item(&wild,theirs);
    assert(battle_begin(&battle,&wild));
    field_drain();
    battle.mon[0].ability=BD_NO_ABILITY;
    battle.mon[1].ability=ability;
}
static void contact_reactions(void) {
    for (int barbs=0;barbs<2;barbs++) for (int lethal=0;lethal<2;lethal++) {
        start_contact(BD_TACKLE,barbs?BD_IRON_BARBS:BD_ROUGH_SKIN,0,0);
        int loss=battle.mon[0].max_hp/(barbs?8:16);
        if (lethal) battle.mon[1].hp=1;
        idle_turn();
        int recoil=0;
        for (int i=0;i<count;i++) if (events[i].kind==BE_RESIDUAL && !events[i].side)
            recoil+=events[i].amount;
        assert(recoil==(lethal && !barbs?0:loss));
    }
    start_contact(BD_TACKLE,BD_PERISH_BODY,0,0);
    battle.effect[1].perish=2;
    idle_turn();
    assert(battle.effect[0].perish==3 && battle.effect[1].perish==1);
    start_contact(BD_DRAIN_PUNCH,BD_NO_ABILITY,0,BAG_ROCKY_HELMET);
    battle.mon[0].hp=1; battle.mon[0].atk=100;
    idle_turn();
    int restored=0;
    for (int i=0;i<count;i++) {
        if (events[i].kind==BE_HEAL) restored=events[i].amount;
        if (events[i].kind==BE_RESIDUAL) assert(restored>0);
    }
    assert(field_events(BE_RESIDUAL,0)==1 && battle.phase==BATTLE_CHOICE);
    assert(battle.mon[0].hp==1+restored-battle.mon[0].max_hp/6);
    for (int mode=0;mode<4;mode++) {
        start_contact(BD_THUNDERPUNCH,BD_PICKPOCKET,BAG_LIFE_ORB,0);
        if (mode==1) battle.mon[0].ability=BD_SHEER_FORCE;
        if (mode==2) battle.effect[0].substitute=10;
        if (mode==3) battle.mon[0].hp=1;
        idle_turn();
        assert(!battle.effect[1].pickpocket);
        if (mode==0) {
            assert(!battle.mon[0].item && battle.mon[1].item==BAG_LIFE_ORB);
            assert(battle.mon[0].hp==battle.mon[0].max_hp-battle.mon[0].max_hp/10);
        } else {
            assert(!battle.mon[1].item && battle.mon[0].item==BAG_LIFE_ORB);
            if (mode==3) assert(battle.result==BATTLE_LOST);
        }
    }
}

static void weather_abilities(void) {
    setup(BD_SLOWKING_GALAR,45,BD_RATTATA,45,171);
    only(&party.slot[0],BD_SPLASH);
    only(&wild,BD_SPLASH);
    party.slot[0].bytes[PM_PERSONALITY]&=~0x60;
    party.slot[0].bytes[PM_STATUS]=BS_PARALYSIS;
    assert(battle_begin(&battle,&wild));
    field_drain();
    assert(battle.mon[0].ability==BD_CURIOUS_MEDICINE);
    assert(!battle.mon[0].status && !read_mon(&party.slot[0]).status);

    // ApplyHydration passes through CuriousMedicineEntry. Its doubles
    // branch resets the living partner's stages, even without a status.
    for (int mode=0;mode<4;mode++) {
        calm_battle(mode>0);
        battle.weather=BW_RAIN; battle.weather_turns=2;
        battle.mon[0].ability=BD_HYDRATION;
        if (mode==3) battle.mon[0].item=BAG_UTILITY_UMBRELLA;
        if (mode!=2) battle.mon[0].status=BS_POISON;
        if (mode>0) {
            battle.effect[2].stage[0]=2;
            battle.effect[2].stage[6]=-3;
        }
        idle_turn();
        assert(battle.mon[0].status==(mode==1 || mode==3?BS_POISON:0));
        assert(battle.effect[2].stage[0]==(mode==3?2:0));
        assert(battle.effect[2].stage[6]==(mode==3?-3:0));
    }
    start_contact(BD_GROWTH,BD_NO_ABILITY,BAG_UTILITY_UMBRELLA,0);
    battle.mon[0].ability=BD_MEGA_SOL;
    battle.weather=BW_SAND; battle.weather_turns=2;
    idle_turn();
    assert(battle.effect[0].stage[0]==2 && battle.effect[0].stage[3]==2);
    assert(field_events(BE_RESIDUAL,0)==1 && battle.weather==BW_SAND);
    start_contact(BD_SOLARBEAM,BD_NO_ABILITY,BAG_UTILITY_UMBRELLA,0);
    battle.mon[0].ability=BD_MEGA_SOL;
    battle.weather=BW_RAIN; battle.weather_turns=2;
    idle_turn();
    assert(!battle.effect[0].charging && field_events(BE_DAMAGE,1)==1);
    // Mega Sol does not change weather for the other side's move.
    int damage=0;
    for (int sol=0;sol<2;sol++) {
        start_contact(BD_WATER_GUN,sol?BD_MEGA_SOL:BD_NO_ABILITY,0,0);
        battle.weather=BW_RAIN; battle.weather_turns=2;
        idle_turn();
        int loss=battle.mon[1].max_hp-battle.mon[1].hp;
        if (!sol) damage=loss;
        assert(damage && damage==loss);
    }
}

static void doubles_attack(int move) {
    setup(BD_SQUIRTLE,50,BD_SNORLAX,60,914);
    only(&party.slot[0],move);
    only(&wild,BD_SPLASH);
    party_set_item(&party.slot[0],0);
    party_set_item(&wild,0);
    join_party(BD_SNORLAX,60,BD_SPLASH,0);
    field_pair(BD_SNORLAX,60,BD_SPLASH);
    for (int s=0;s<4;s++) battle.mon[s].ability=BD_NO_ABILITY;
}
static void mold_breaker_reactions(void) {
    for (int mode=0;mode<4;mode++) {
        doubles_attack(BD_EXPLOSION);
        if (mode) battle.mon[0].ability=BD_MOLD_BREAKER;
        battle.mon[mode==3?2:3].ability=BD_DAMP;
        if (mode==2) battle.mon[3].item=BAG_ABILITY_SHIELD;
        idle_turn();
        bool bypass=mode==1;
        assert(occurred(BE_DAMAGE)==(bypass?3:0) && field_events(BE_FAINT,0)==bypass);
    }
    for (int mode=0;mode<3;mode++) {
        start_contact(BD_AURA_SPHERE,BD_CRYSTAL_MEMORY,0,mode==2?BAG_ABILITY_SHIELD:0);
        if (mode) battle.mon[0].ability=BD_MOLD_BREAKER;
        idle_turn();
        assert(field_events(BE_DAMAGE,1)==1 && battle.effect[1].stage[4]==(mode==1?0:2));
    }
    for (int slot=1;slot<4;slot+=2) {
        int loss[4];
        for (int mode=0;mode<4;mode++) {
            doubles_attack(BD_DRAGON_PULSE);
            if (mode>=2) battle.mon[0].ability=BD_MOLD_BREAKER;
            if (mode) battle.mon[slot].ability=BD_FLOWER_GIFT;
            if (mode==3) battle.mon[slot].item=BAG_ABILITY_SHIELD;
            battle.weather=BW_SUN; battle.weather_turns=2;
            field_move(0,1);
            field_move(0,-1);
            assert(field_events(BE_DAMAGE,1)==1);
            loss[mode]=battle.mon[1].max_hp-battle.mon[1].hp;
        }
        assert(loss[0]>loss[1] && loss[0]==loss[2] && loss[1]==loss[3]);
    }
}

static void inverse_chart(void) {
    // Every combination of attacking and displayed defending types,
    // respecting both orders and a single type repeated in both fields.
    static const int move[]={BD_SCRATCH,BD_KARATE_CHOP,BD_GUST,BD_SLUDGE,BD_EARTHQUAKE,
        BD_ROCK_THROW,BD_X_SCISSOR,BD_SHADOW_BALL,BD_IRON_HEAD,BD_EMBER,BD_WATER_GUN,
        BD_VINE_WHIP,BD_THUNDERSHOCK,BD_CONFUSION,BD_ICE_BEAM,BD_DRAGON_CLAW,BD_BITE,BD_MOONBLAST};
    enum { TYPES=sizeof(move)/sizeof(*move) };
    int type[TYPES];
    for(int i=0;i<TYPES;i++) {
        type[i]=bd_move(move[i])->type;
        for(int j=0;j<i;j++) assert(type[j]!=type[i]);
    }
    calm_battle(false);
    battle.mon[0].ability=battle.mon[1].ability=BD_NO_ABILITY;
    uint32_t seed=battle.rng;
    for(int inv=0;inv<2;inv++) {
        battle.inverse=inv;
        for(int a=0;a<TYPES;a++)for(int i=0;i<TYPES;i++)for(int j=0;j<TYPES;j++) {
            battle.effect[1].type[0]=type[i];
            battle.effect[1].type[1]=type[j];
            int x=bd_matchup(type[a],type[i]),y=bd_matchup(type[a],type[j]);
            if(inv) {
                x=x==20?5:x==10?10:20;
                y=y==20?5:y==10?10:20;
            }
            int hint=battle_matchup(&battle,0,1,move[a]);
            assert(hint==(i==j?x:x*y/10));
        }
    }
    assert(battle.rng==seed);
    // Hidden abilities and Illusion must not leak through the move menu.
    battle.mon[1].ability=BD_VOLT_ABSORB;
    battle.effect[1].illusion=BD_GYARADOS;
    assert(battle_matchup(&battle,0,1,BD_THUNDERBOLT)==2);
    assert(battle_matchup(&battle,0,1,BD_FREEZE_DRY)==2);
    assert(battle_matchup(&battle,0,1,BD_STRUGGLE)==10);
    assert(battle_matchup(&battle,0,1,BD_THUNDER_WAVE)<0);
}
static void inverse_target(int move,int first,int second,int ability,int item) {
    start_contact(move,ability,0,item);
    battle.inverse=true;
    battle.mon[0].ability=BD_NO_GUARD;
    battle.effect[1].type[0]=first;
    battle.effect[1].type[1]=second;
}
static int inverse_hit(int hint,int message) {
    assert(battle_matchup(&battle,0,1,battle.mon[0].move[0])==hint);
    idle_turn();
    assert(field_events(BE_DAMAGE,1)==!!message);
    assert(field_events(BE_EFFECTIVE,1)==(message>10));
    assert(field_events(BE_RESISTED,1)==(message && message<10));
    for(int i=0;i<count;i++) if(events[i].kind==BE_DAMAGE && events[i].side==1) {
        assert(events[i].detail==message);
        return events[i].amount;
    }
    return 0;
}
static void inverse_battles(void) {
    // The source inverts damage one row at a time. Its generic
    // CheckTypeMatchup instead turns a combined zero into 20.
    inverse_target(BD_THUNDERBOLT,BD_NORMAL,BD_NORMAL,0,0);
    int base=inverse_hit(10,10);
    inverse_target(BD_THUNDERBOLT,BD_GROUND,BD_GRASS,0,0);
    int quad=inverse_hit(40,20);
    assert(base>1 && quad>=4*base && quad<4*base+4);
    inverse_target(BD_THUNDERBOLT,BD_GROUND,BD_FLYING,0,0);
    assert(inverse_hit(10,20)==base);
    inverse_target(BD_THUNDERBOLT,BD_GROUND,BD_WATER,0,0);
    int mixed=inverse_hit(10,20);
    assert(mixed>=base-1 && mixed<=base);
    inverse_target(BD_THUNDERBOLT,BD_GROUND,BD_GROUND,BD_VOLT_ABSORB,0);
    inverse_hit(20,0);
    inverse_target(BD_SCRATCH,BD_GHOST,BD_GHOST,0,BAG_RING_TARGET);
    inverse_hit(20,20);
    inverse_target(BD_SCRATCH,BD_GHOST,BD_GHOST,0,0);
    battle.mon[0].ability=BD_SCRAPPY;
    inverse_hit(10,10);
    inverse_target(BD_SCRATCH,BD_GHOST,BD_GHOST,0,0);
    battle.effect[1].identified=true;
    inverse_hit(10,20);
    inverse_target(BD_CONFUSION,BD_DARK,BD_DARK,0,0);
    battle.effect[1].miracle=true;
    inverse_hit(10,10);
    inverse_target(BD_FREEZE_DRY,BD_WATER,BD_WATER,0,0);
    inverse_hit(5,5);
    inverse_target(BD_EMBER,BD_GRASS,BD_GRASS,BD_CRYSTAL_BODY,0);
    inverse_hit(5,20);
    inverse_target(BD_WATER_GUN,BD_WATER,BD_WATER,BD_CRYSTAL_MEMORY,0);
    inverse_hit(20,5);
    for(int i=0;i<7;i++) {
        inverse_target(BD_EARTHQUAKE,BD_FLYING,BD_FLYING,i==1?BD_LEVITATE:0,
                       i==2?BAG_AIR_BALLOON:i==4?BAG_IRON_BALL:0);
        if(i==3)battle.effect[1].magnet=2;
        if(i==5)battle.gravity=2;
        if(i==6)battle.effect[1].ingrain=true;
        inverse_hit(i>=5?10:20,i>=5?10:i>0 && i<4?0:20);
    }
    // Status-type immunities and ability protections are separate.
    inverse_target(BD_THUNDER_WAVE,BD_GROUND,BD_GROUND,0,0);
    idle_turn();
    assert(battle.mon[1].status==BS_PARALYSIS);
    inverse_target(BD_THUNDER_WAVE,BD_ELECTRIC,BD_ELECTRIC,0,0);
    idle_turn();
    assert(!battle.mon[1].status);
    inverse_target(BD_TOXIC,BD_STEEL,BD_STEEL,0,0);
    idle_turn();
    assert(!battle.mon[1].status);
    inverse_target(BD_SLUDGE,BD_STEEL,BD_STEEL,0,0);
    inverse_hit(20,20);
    assert(!battle.mon[1].status);
    for(int inv=0;inv<2;inv++) {
        setup(BD_GASTLY,35,BD_RATTATA,24,180);
        only(&wild,BD_TACKLE);
        assert(battle_begin(&battle,&wild));
        battle.inverse=inv;
        battle.mon[0].ability=BD_ANTICIPATION;
        field_drain();
        assert(field_events(BE_EFFECT,0)==inv);
        join_party(BD_CHARIZARD,90,BD_SPLASH,0);
        battle.team[0].stealth_rock=true;
        battle.mon[1].move[0]=BD_SPLASH;
        field_switch(1);
        int hp=battle.mon[0].max_hp;
        assert(battle.mon[0].hp==hp-hp/(inv?32:2));
    }
    puts("All 11664 normal and inverse type previews, immunities, abilities and hazard damage passed");
}
int main(void) {
    starters();
    stats();
    win();
    experience();
    traded_experience();
    forced_struggle();
    capture();
    capture_prompts();
    habitat_balls();critical_capture();
    switch_prompts();
    interrupted_escape();
    switching();
    fainting();
    escape_after_faint();
    techniques();
    status_and_items();
    abilities();
    roster();
    shift_style();
    mold_breaker_reactions();
    inverse_chart();
    inverse_battles();
    weather_abilities();
    contact_reactions();
    trainer_item_switches();
    switch_item_reactions();
    faint_abilities();
    berserk_reactions();
    speed_order();
    entry_effects();
    entry_hazards();
    hazard_moves();
    escape_rules();
    exit_abilities();
    weather_timing();
    late_abilities();
    simultaneous_faints();
    trap_links();
    printf("Wild battle checks passed (%u events)\n",checks);
}
