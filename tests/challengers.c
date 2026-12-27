// Exercise real map trainer rows, field battle starts, and results using
// the same permanent party, Bag, growth and economy as Adventure.
#include "adventure.h"
#include "challengers.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Adventure a;
static Game g;
static Battle *const battle=&a.duel.battle;
static unsigned duels,steps,presented;
static int xdir[]={0,0,-1,1},ydir[]={1,-1,0,0};

// Exercise every future slot even when the shipping roster ends at 68.
// In particular, no active script code may read a reserved ordinary bit.
static void extended_flags(void) {
    _Static_assert(CH_LEGACY_ORDINARY==68 && CH_ORDINARY_CAPACITY==516,"Trainer save layout");
    _Static_assert(sizeof(challenger_id(0,0))>=2 && sizeof(challenger_watching(NULL,0,NULL))>=2 &&
                   sizeof(challenger_sight(0,0,0,0,0,0,NULL))>=2,"Wide field trainer lookup");
    _Static_assert((int)NORTH_AGENT>CH_DANNY,"North story codes must be disjoint");
    a.challenger=a.duel.challenger=a.story.offer=CH_ORDINARY_CAPACITY;
    assert(a.challenger==516 && a.duel.challenger==516 && a.story.offer==516);
    a.challenger=a.duel.challenger=a.story.offer=0;
    Islands all={0};
    assert(!challenger_extra_mark(NULL,69) && !challenger_extra_won(NULL,69));
    const unsigned invalid[]={0,1,36,37,68,517,UINT16_MAX,~0u};
    for(unsigned i=0;i<sizeof(invalid)/sizeof(*invalid);i++) {
        assert(!challenger_extra_mark(&all,invalid[i]));
        assert(!challenger_extra_won(&all,invalid[i]));
    }
    for(unsigned slot=69;slot<=516;slot++) {
        Islands one={.wins=1,.wins_east=UINT32_C(1)<<31};
        assert(!challenger_extra_won(&all,slot));
        assert(challenger_extra_mark(&one,slot) && challenger_extra_mark(&one,slot));
        assert(one.wins==1 && one.wins_east==(UINT32_C(1)<<31));
        unsigned bit=slot-69;
        for(unsigned i=0;i<sizeof(one.wins_extra);i++)
            assert(one.wins_extra[i]==(i==bit/8?1u<<(bit%8):0));
        for(unsigned i=69;i<=516;i++)assert(challenger_extra_won(&one,i)==(i==slot));
        assert(challenger_extra_mark(&all,slot));
    }
    for(unsigned i=0;i<sizeof(all.wins_extra);i++)assert(all.wins_extra[i]==UINT8_MAX);
    assert(!all.wins && !all.wins_east);
    for(unsigned i=69;i<=516;i++)assert(challenger_defeated(&all,i)==(i<=CH_ORDINARY));
    for(unsigned i=CH_GRUNT;i<=CH_DANNY;i++)assert(!challenger_defeated(&all,i));
    assert(!challenger_defeated(&all,NORTH_AGENT) && !challenger_defeated(&all,NORTH_ZORUA));
    assert(!challenger_defeated(&all,0) && !challenger_defeated(NULL,1));
}

static void trainers(void) {
    Islands bits={0},all={.wins=UINT64_MAX,.wins_east=UINT32_MAX};
    memset(all.wins_extra,0xff,sizeof(all.wins_extra));
    for(unsigned code=1;code<=CH_ORDINARY;code++) {
        int area=challenger_area(code);
        const EncounterTrainer *r=challenger_row(code);
        assert(r && challenger_id(area,r->object)==code);
        assert(challenger_object(code)==r->object);
        Islands isolate=all;
        assert(!challenger_defeated(&bits,code));
        if(code<=CH_OLD_ORDINARY) {
            bits.wins|=UINT64_C(1)<<(code-1);
            isolate.wins^=UINT64_C(1)<<(code-1);
        } else if(code<=CH_LEGACY_ORDINARY) {
            bits.wins_east|=1u<<(code-CH_OLD_ORDINARY-1);
            isolate.wins_east^=1u<<(code-CH_OLD_ORDINARY-1);
        } else {
            unsigned bit=code-CH_LEGACY_ORDINARY-1;
            assert(challenger_extra_mark(&bits,code));
            isolate.wins_extra[bit/8]^=1u<<(bit%8);
        }
        assert(challenger_defeated(&bits,code));
        assert(!challenger_can_lose(code));
        assert(!challenger_visible(code,-1,false) && !challenger_visible(code,4,true));
        for(int female=0;female<=1;female++)for(int k=0;k<4;k++) {
            bool visible=(r->periods&(1<<k)) && (area!=ENCOUNTER_MIKAN_GYM ||
                         (r->object<8)==female);
            assert(challenger_visible(code,k,female)==visible);
            for(int tick=0;tick<240;tick+=11) {
                float time=tick/30.f;
                unsigned facing=challenger_facing(code,time);
                assert(facing<4 && (r->spin || facing==r->facing));
                int x=r->x,y=r->y;
                assert(!challenger_sight(area,x,y,k,female,time,&isolate));
                assert(!challenger_sight(area,x+1,y+1,k,female,time,&isolate));
                for(int dir=0;dir<4;dir++)for(int n=1;n<=r->sight+1;n++) {
                    int u=x+n*xdir[dir],v=y+n*ydir[dir];
                    bool seen=visible && n<=r->sight && u>=0 && v>=0;
                    bool walk=seen && dir==(int)facing;
                    assert(challenger_sight(area,u,v,k,female,time,&isolate)==(walk?code:0));
                    assert(!challenger_sight(area,u,v,k,female,time,&all));
                }
            }
        }
    }
    assert(bits.wins==(UINT64_C(1)<<CH_OLD_ORDINARY)-1);
    assert(bits.wins_east==UINT32_MAX);
    assert(!challenger_id(-1,1) && !challenger_id(ENCOUNTER_MIKAN_GYM,0));
    assert(!challenger_row(0) && !challenger_row(CH_ORDINARY+1) && !challenger_defeated(&all,~0u));
    assert(!challenger_sight(VALENCIA,20,11,IW_NITE,true,0,0));
    // Clockwise Chad's actual map-object default is RIGHT.
    int chad=challenger_id(ROUTE52,7);
    assert(challenger_facing(chad,0)==3 && challenger_facing(chad,.54f)==0);
    assert(challenger_facing(chad,1.07f)==2 && challenger_facing(chad,1.61f)==1);
    int barry=challenger_id(ROUTE56_WEST,1);
    assert(challenger_facing(barry,0)==2 && challenger_facing(barry,.54f)==0);
    assert(challenger_facing(barry,1.07f)==3 && challenger_facing(barry,1.61f)==1);
    int random=challenger_id(ROUTE52,5);
    int last=-1,since=0;
    for(int f=0;f<6000;f++) {
        int dir=challenger_facing(random,(f+.1f)/60.f);
        if(last!=dir) {
            if(f)assert(!(since%2) && since>=2 && since<=62);
            last=dir;since=0;
        }
        since++;
    }
    assert(challenger_id(TANGELO,5)==CH_GRUNT && challenger_id(TANGELO,9)==CH_TRACEY);
    assert(challenger_id(JUNGLE,6)==CH_CROSS && challenger_id(ENCOUNTER_MIKAN_GYM,4)==CH_CISSY);
    assert(challenger_can_lose(CH_TRACEY) && challenger_can_lose(CH_CROSS));
    assert(!challenger_can_lose(CH_GRUNT) && !challenger_can_lose(CH_CISSY));
    assert(challenger_id(FUKUHARA_1F,1)==CH_FUKUHARA_TRACEY);
    assert(challenger_id(NAVEL_2F,1)==CH_NAVEL_CROSS && challenger_id(NAVEL_GYM,1)==CH_DANNY);
    assert(!challenger_can_lose(CH_FUKUHARA_TRACEY) && !challenger_can_lose(CH_NAVEL_CROSS));
    assert(challenger_id(OVALE,3)==50 && challenger_id(NAVEL_GYM,6)==68);
}

// Physical sight is measured from the rendered trainer. The runner can
// use the verge of a path or pass behind a spinner at full stick.
static void field_sight(void) {
    start_game(&g);
    field_arrive(&g,ROUTE50);
    int i=shore_find(ROUTE50,LOCAL,1),code=challenger_id(ROUTE50,1);
    assert(i>=0 && code==1);
    float x=spot_x(spots+i),z=spot_z(spots+i);
    g.x=x+4;g.z=z;
    assert(challenger_watching(&g,true,0)==code);
    g.speed=RUN_SPEED;
    assert(challenger_watching(&g,true,0)==code);
    g.z=z+.76f;
    assert(!challenger_watching(&g,true,0));
    g.z=z;g.x=x+4.55f;
    assert(!challenger_watching(&g,true,0));
    g.x=x+4;
    g.hidden=UINT64_C(1)<<i;
    assert(!challenger_watching(&g,true,0));
    g.hidden=0;
    assert(!challenger_watching(&g,true,&(Islands){.wins=UINT64_C(1)<<(code-1)}));
    uint8_t *between=&tiles[(int)z][(int)x+2],saved=*between;
    const char blockers[]="HK#cb";
    for(unsigned n=0;n<sizeof(blockers)-1;n++) {
        *between=blockers[n];
        assert(!challenger_watching(&g,true,0));
    }
    *between=saved;
    assert(challenger_watching(&g,true,0)==code);
    // Rose (Route 50, slot 3) starts down. The 3D camera's absolute
    // clock may be far into a session when the player enters the map.
    code=challenger_id(ROUTE50,3);
    i=shore_find(ROUTE50,LOCAL,3);
    assert(i>=0 && !challenger_facing(code,0));
    g.x=spot_x(spots+i);g.z=spot_z(spots+i)-2;
    g.time=90;g.trainer_time=0;
    assert(!challenger_watching(&g,true,0));
    g.z+=4;
    assert(challenger_watching(&g,true,0)==code);
    g.trainer_time=2;
    field_arrive(&g,ROUTE52);
    assert(!g.trainer_time && challenger_facing(challenger_id(ROUTE52,7),g.trainer_time)==3);
}

static void reset(unsigned code,bool challenge,bool charm) {
    start_game(&g);
    adventure_init(&a,&g,code+10);
    // The battle pose must never select opponents or change their IVs.
    g.challenge=!challenge;
    if(challenge)a.islands.flags|=IS_CHALLENGE_MODE;
    int area=challenger_area(code);
    bool indoor=area==ENCOUNTER_MIKAN_GYM;
    g.area=indoor?MIKAN:area;
    g.clock.source=22*3600;
    g.clock.offset=0;
    g.weather.choice=SKY_STORM;
    a.mode=indoor?PLAY_ROOM:PLAY_FIELD;
    a.female=code<23 || code>25;
    a.exp_share=true;
    if(charm)assert(bag_add(&a.bag,BAG_MEGA_CHARM,1));
    assert(bag_add(&a.bag,BAG_EXP_SHARE,1));
}
static void add(bool strong,bool alive) {
    PartyMon mon;
    assert(party_generate(&mon,strong?BD_DRAGONITE:BD_RATTATA,strong?100:1,37));
    party_owner(&mon,a.name,a.trainer,a.female,IW_DAY,1);
    BattleMon m;
    party_read(&mon,&m);
    m.hp=!alive?0:strong?m.max_hp:1;
    m.item=0;
    memset(m.move,0,sizeof(m.move));
    memset(m.pp,0,sizeof(m.pp));
    m.move[0]=strong?BD_AERIAL_ACE:BD_SPLASH;
    m.pp[0]=bd_move(m.move[0])->pp;
    party_write(&mon,&m);
    mon.bytes[PM_HAPPINESS]=70;
    assert(party_add(&a.party,&mon));
}

static bool last_mon(unsigned code) {
    return code==CH_CISSY || code==CH_PRIMA || code==CH_FUKUHARA_TRACEY || code==CH_DANNY;
}
static void last_message(void) {
    Duel *d=&a.duel;
    Story *s=&a.story;
    unsigned serial=d->serial,rng=battle->rng;
    if(a.challenger!=CH_CISSY) {
        const char *name=a.challenger==CH_PRIMA?"Prima":a.challenger==CH_FUKUHARA_TRACEY?"Tracey":"Danny";
        assert(d->last_mon==s && !strcmp(s->speaker,name) && *s->page[0]);
        for(int i=0;i<10;i++)duel_update(d,(MenuInput){0},1.f/30.f);
        assert(d->ordering && d->serial==serial && battle->rng==rng);
        // story_page debounces the confirm button for .235s on each page.
        for(int i=0;i<96 && d->ordering;i++)duel_update(d,(MenuInput){.ok=true},1.f/30.f);
        assert(!d->last_mon && !d->ordering && d->incoming && d->visible[1]);
        if(a.challenger==CH_DANNY)assert(d->song==MUSIC_DRAKE_BATTLE && battle->mon[1].species==BD_NIDOQUEEN);
        return;
    }
    assert(a.challenger==CH_CISSY && d->last_mon==s && !strcmp(s->speaker,"Cissy"));
    assert(!strcmp(s->page[0],"You're making waves..."));
    assert(!strcmp(s->page[1],"It's getting hot in here!"));
    assert(battle->mon[1].species==BD_WARTORTLE);
    for(int page=1;page<=2;page++) {
        for(int n=0;n<60;n++) {
            duel_update(d,(MenuInput){0},1.f/30.f);
            assert(d->ordering && d->serial==serial && !d->elapsed && !d->visible[1]);
            assert(d->song==MUSIC_ORANGE_ISLANDS_GYM_BATTLE);
            assert(s->page_number==page && !d->cry && !d->sfx && battle->rng==rng);
        }
        duel_update(d,(MenuInput){.ok=page==1,.back=page==2},1.f/30.f);
        if(page==1) {
            char last[202];
            snprintf(last,sizeof(last),"%s%s%s",s->page[0],*s->page[1]?" ":"",s->page[1]);
            assert(!strcmp(last,"Let's show them how it's done, Wartortle!"));
        }
    }
    assert(!d->last_mon && !d->ordering && d->incoming && d->visible[1]);
    assert(!d->elapsed && d->song==MUSIC_DRAKE_BATTLE && battle->rng==rng);
    assert(battle->event.kind==BE_SEND && battle->event.side==1);
}

static void simulate(bool victory,bool show) {
    if(show) {
        bool spoke=false;
        for(int n=0;!a.duel.finished;n++) {
            assert(n<12000);
            if(a.duel.ordering && battle->event.kind==BE_SEND) {
                assert(!spoke);
                last_message();
                spoke=true;
            }
            if(a.challenger==CH_CISSY && a.duel.song==MUSIC_DRAKE_BATTLE)assert(spoke);
            if(battle->phase==BATTLE_CHOICE) {
                assert(!battle_can_choose(battle,BATTLE_RUN,0));
                assert(!battle_can_choose(battle,BATTLE_BALL,0));
            }
            bool stay=battle->phase==BATTLE_SHIFT_OFFER;
            duel_update(&a.duel,(MenuInput){.ok=!stay,.back=stay},1.f/30.f);
            presented++;
        }
        assert(spoke==(last_mon(a.challenger) && victory));
        assert(battle->phase==BATTLE_DONE && battle->result==(victory?BATTLE_WON:BATTLE_LOST));
        if(victory)assert(a.duel.song==duel_trainer_music(a.duel.trainer,true));
        duels++;
        return;
    }
    for(unsigned n=0;battle->phase!=BATTLE_DONE;n++) {
        assert(n<4000);
        steps++;
        if(battle->phase==BATTLE_EVENT)assert(battle_advance(battle));
        else if(battle->phase==BATTLE_CHOICE) {
            assert(!battle_can_choose(battle,BATTLE_RUN,0));
            assert(!battle_can_choose(battle,BATTLE_BALL,0));
            assert(battle_choose(battle,BATTLE_MOVE,0));
        } else if(battle->phase==BATTLE_SHIFT_OFFER)
            assert(battle_choose(battle,BATTLE_SWITCH,-1));
        else if(battle->phase==BATTLE_LEARN_REQUIRED)
            assert(battle_choose(battle,BATTLE_LEARN,-1));
        else assert(!"unexpected player action");
    }
    assert(battle->result==(victory?BATTLE_WON:BATTLE_LOST));
    duels++;
}
static void challenge(unsigned code,bool cm,bool charm,bool victory) {
    reset(code,cm,charm);
    add(false,false);add(victory,true);
    unsigned id=code>CH_ORDINARY?encounter_story(code-CH_GRUNT,cm):challenger_row(code)->index;
    const Trainer *tr=trainer_at(id);
    assert(tr);
    bool indoor=challenger_area(code)==ENCOUNTER_MIKAN_GYM || challenger_area(code)==NAVEL_GYM;
    assert(challenger_begin(&a,&g,code));
    assert(!!a.duel.last_mon==last_mon(code));
    assert(a.mode==PLAY_BATTLE && a.challenger==code && a.duel.trainer==tr);
    assert(!a.duel.practice && battle->trainer && battle->active==1);
    assert(battle->party==&a.party && battle->bag==&a.bag && battle->enemy==&a.practice.opponent);
    assert(battle->trainer_id==a.trainer && battle->trainer_id_known && battle->exp_share);
    assert(battle->location==encounter_landmark(challenger_area(code)));
    assert(battle->mega_key[0]==charm && battle->mega_key[1]==tr->mega);
    assert(battle->weather==(indoor?BW_CLEAR:BW_RAIN));
    assert(battle->terrain==(indoor?BT_NONE:BT_ELECTRIC));
    assert(battle_environment(battle)==(challenger_area(code)==NAVEL_GYM?BENV_PLAIN:
                                        indoor?BENV_HOT_WATER:BENV_ELECTRIC));
    assert((battle->environment==BENV_HOT_WATER)==(challenger_area(code)==ENCOUNTER_MIKAN_GYM));
    assert(battle->enemy->count==tr->count && g.cue==(int)duel_trainer_music(tr,false));
    assert(a.growth.old_count==2 && a.growth.level[1]==(victory?100:1));
    assert(a.party.slot[0].bytes[PM_HAPPINESS]==70);
    assert(a.party.slot[1].bytes[PM_HAPPINESS]==70); // opening challenge, before SEND
    assert(!challenger_begin(&a,&g,code));
    if(cm)for(int i=0;i<battle->enemy->count;i++) {
        BattleMon foe;
        party_read(&battle->enemy->slot[i],&foe);
        for(int j=0;j<6;j++)assert(foe.iv[j]==31);
    }
    uint64_t *wins=&a.islands.wins;
    uint32_t base=a.rewards.money;
    a.rewards.saving=REWARD_SAVE_HALF;
    assert(!challenger_finish(&a,&g,code,wins,1).wallet && a.challenger==code);
    simulate(victory,(!cm && !charm) || last_mon(code));
    if(victory) {
        // The Lv100 lead cannot gain level friendship here. The Gym bonus
        // belongs to InitEnemyTrainer's single pass over living party slots.
        assert(a.party.slot[0].bytes[PM_HAPPINESS]==70);
        assert(a.party.slot[1].bytes[PM_HAPPINESS]==(code==CH_CISSY || code==CH_BROCK || code==CH_DANNY?73:70));
    }
    assert(!challenger_finish(&a,&g,0,wins,1).wallet && a.challenger==code);
    RewardPayout pay=challenger_finish(&a,&g,code,wins,1);
    assert(a.challenger==0);
    if(victory) {
        unsigned expected=trainer_base_reward(id)*4;
        assert(pay.trainer==expected && pay.mom==expected/2);
        assert(a.rewards.money==base+pay.wallet && a.rewards.mom==pay.mom);
        assert(*wins==(code==CH_CISSY?0x3fu<<19:code<=CH_OLD_ORDINARY?UINT64_C(1)<<(code-1):0));
        assert(a.islands.wins_east==(code==CH_DANNY?0x1fu<<27:code>CH_OLD_ORDINARY &&
                                     code<=CH_LEGACY_ORDINARY?1u<<(code-CH_OLD_ORDINARY-1):0));
    } else {
        assert(!pay.trainer && !pay.mom && !pay.wallet && !*wins && !a.islands.wins_east);
        assert(a.rewards.money==base-(challenger_can_lose(code)?0:16));
    }
    for(unsigned slot=CH_LEGACY_ORDINARY+1;slot<=CH_ORDINARY_CAPACITY;slot++)
        assert(challenger_extra_won(&a.islands,slot)==(victory && slot==code && code<=CH_ORDINARY));
    Rewards saved=a.rewards;
    challenger_finish(&a,&g,code,wins,1);
    assert(!memcmp(&saved,&a.rewards,sizeof(saved)));
    adventure_free(&a);
}
// Use a short practice lineup to exercise the trainer-class rules independent
// of the map script. The second active foe also counts toward CheckLastEnemyMon.
static void replacement(const char *name,int count,bool doubles,bool finale) {
    reset(1,false,false);
    add(true,true);
    if(doubles && finale)add(true,true);
    const Trainer *tr=NULL;
    for(unsigned i=0;i<trainer_count();i++)
        if(!strcmp(trainer_at(i)->name,name)) {tr=trainer_at(i);break;}
    assert(tr);
    Trainer test=*tr;
    test.doubles=doubles;
    Party enemy;
    party_init(&enemy);
    for(int i=0;i<count;i++) {
        PartyMon mon;
        assert(party_generate(&mon,BD_RATTATA,1,27+i) && party_add(&enemy,&mon));
    }
    Duel *d=&a.duel;
    assert(duel_trainer(d,&a.pack,&g,a.name,&test,&enemy,1234));
    bool replaced=false,heard=false;
    for(int i=0;i<4000 && !d->finished;i++) {
        assert(!d->last_mon);
        if(d->sent && d->incoming && battle->event.kind==BE_SEND && (battle->event.side&1)) {
            replaced=true;
            assert((d->song==MUSIC_DRAKE_BATTLE)==finale);
        }
        if(d->song==MUSIC_DRAKE_BATTLE) {assert(replaced);heard=true;}
        duel_update(d,(MenuInput){.ok=true},1.f/30.f);
    }
    assert(d->finished && heard==finale && replaced==(count>1));
    adventure_free(&a);
}

static void trainer_surfaces(void) {
    // Ryan's Venonat and Maya's Psyduck carry Secret Power. The
    // player can face Maya from sand or from a shallow puddle.
    static const struct { int code,x,y; BattleEnvironment ground; int called; } rows[]={
        {12,11,17,BENV_GRASS,BD_ENERGY_BALL},
        {14,11,16,BENV_SAND,BD_EARTH_POWER},
        {14,11,14,BENV_PLAIN,BD_TRI_ATTACK},
        {18,17,18,BENV_TALL_GRASS,BD_STUN_SPORE},
        {16,16,28,BENV_WATER,BD_SURF},
        {60,2,8,BENV_SNOW,BD_ICE_BEAM},
        {61,2,8,BENV_SNOW,BD_ICE_BEAM},
        {62,2,10,BENV_SNOW,BD_ICE_BEAM},
    };
    for(unsigned i=0;i<sizeof(rows)/sizeof(*rows);i++) {
        int code=rows[i].code,area=challenger_area(code);
        reset(code,false,false);
        shore_switch(&g,shores[area].district);
        g.x=shore_x(area,rows[i].x);g.z=shore_z(area,rows[i].y);
        g.weather=(FieldWeather){0};
        g.sailing=rows[i].ground==BENV_WATER;
        add(true,true);
        BattleMon m;
        party_read(&a.party.slot[0],&m);
        m.move[0]=BD_NATURE_POWER;m.pp[0]=bd_move(m.move[0])->pp;
        party_write(&a.party.slot[0],&m);
        assert(challenger_begin(&a,&g,code));
        assert(battle_environment(battle)==rows[i].ground);
        while(battle->phase==BATTLE_EVENT)assert(battle_advance(battle));
        assert(battle_choose(battle,BATTLE_MOVE,0));
        bool called=false;
        while(battle->phase==BATTLE_EVENT) {
            BattleEvent e=battle->event;
            if(e.kind==BE_USED && e.side==0 && e.move==rows[i].called)called=true;
            assert(battle_advance(battle));
        }
        assert(called);
        adventure_free(&a);
    }
}

// Play Cissy with legal level-up moves, no player EVs, and supplies
// available by Mikan. Retain Vine Whip by declining Growth on Bellsprout.
static bool supplies(int item) {
    return battle_choose_target(battle,BATTLE_ITEM,battle->index[0],-1,item,false);
}
static void gym_command(void) {
    const BattleMon *m=battle->mon;
    const BattleEffects *e=battle->effect;
    if(m->species==BD_LUXIO || m->species==BD_FLAAFFY) {
        if(e->stage[4]<4 && supplies(BAG_X_SP_DEF))return;
        if(m->hp+20<=m->max_hp && supplies(BAG_POTION))return;
        if((m->status&BS_BURN) && supplies(BAG_BURN_HEAL))return;
        if(m->species==BD_LUXIO && e->stage[0]<4 && supplies(BAG_X_ATTACK))return;
        if(m->species==BD_FLAAFFY && e->stage[3]<4 && supplies(BAG_X_SP_ATK))return;
    }
    int best=-1,slot=-1;
    for(int i=0;i<4;i++)if(battle_can_choose(battle,BATTLE_MOVE,i)) {
        const BdMove *v=bd_move(m->move[i]);
        int score=0;
        if(v && v->category!=BD_STATUS) {
            int f=battle_matchup(battle,0,1,v->id),t=battle_move_type(battle,0,v->id);
            score=(f<0?10:f)*v->power*(v->accuracy?v->accuracy:100);
            if(t==e->type[0] || t==e->type[1])score+=score/2;
            if(v->id==BD_DRAGON_TAIL)score/=2; // Cissy forces party order
        }
        if(score>best){best=score;slot=i;}
    }
    assert(slot>=0 && battle_choose(battle,BATTLE_MOVE,slot));
}
static bool gym_attempt(int starter,bool cm,uint32_t seed) {
    reset(CH_CISSY,cm,false);
    a.seed=seed;
    assert(adventure_partner(&a,&g,starter));
    BattleMon lead;
    party_read(&a.party.slot[0],&lead);
    assert(lead.level==5 && lead.ability==bd_species(starter)->ability[0]);
    assert(lead.item==BAG_ORAN_BERRY);
    lead.level=16;
    lead.exp=bd_xp(starter,16);
    bd_level_moves(starter,16,lead.move);
    for(int i=0;i<4;i++)lead.pp[i]=lead.move[i]?bd_move(lead.move[i])->pp:0;
    battle_recalc(&lead);
    lead.hp=lead.max_hp;
    party_write(&a.party.slot[0],&lead);
    static const uint16_t team[]={BD_POOCHYENA,BD_LUXIO,BD_BELLSPROUT_VALENCIA,
                                  BD_LAPRAS_PARTNER,BD_FLAAFFY};
    for(int i=0;i<5;i++) {
        PartyMon raw;
        assert(party_generate(&raw,team[i],16,seed+2017*i));
        party_set_item(&raw,BAG_ORAN_BERRY);
        if(team[i]==BD_BELLSPROUT_VALENCIA) {
            BattleMon m;
            party_read(&raw,&m);
            m.move[0]=BD_VINE_WHIP;
            m.pp[0]=bd_move(m.move[0])->pp;
            party_write(&raw,&m);
        }
        party_owner(&raw,a.name,a.trainer,a.female,IW_DAY,2);
        assert(party_add(&a.party,&raw));
    }
    assert(bag_add(&a.bag,BAG_POTION,4) && bag_add(&a.bag,BAG_BURN_HEAL,2));
    assert(bag_add(&a.bag,BAG_X_SP_DEF,4) && bag_add(&a.bag,BAG_X_ATTACK,2));
    a.menu.level_limits=true;
    assert(bag_add(&a.bag,BAG_X_SP_ATK,2) && challenger_begin(&a,&g,CH_CISSY));
    assert(battle->level_cap==16);
    assert(!battle->doubles && battle->enemy->count==3+cm);
    assert(battle->trainer_items[0]==BAG_SUPER_POTION && battle->trainer_items[1]==BAG_POTION);
    static const int ability[][4]={{BD_SNIPER,BD_CURSED_BODY,BD_TORRENT},
                                   {BD_CURSED_BODY,BD_SNIPER,BD_OWN_TEMPO,BD_TORRENT}};
    static const int held[][4]={{0,0,BAG_RINDO_BERRY},
                                {BAG_COLBUR_BERRY,BAG_RINDO_BERRY,BAG_SITRUS_BERRY,BAG_RINDO_BERRY}};
    int sent=0;
    for(int n=0;battle->phase!=BATTLE_DONE;n++) {
        assert(n<5000);
        if(battle->phase==BATTLE_EVENT) {
            if(battle->event.kind==BE_SEND && battle->event.side==1) {
                const BattleMon *m=battle->mon+1;
                assert(sent<3+cm && battle->index[1]==sent);
                assert(m->ability==ability[cm][sent] && m->item==held[cm][sent]);
                if(cm)for(int i=0;i<6;i++)assert(m->iv[i]==31);
                sent++;
            }
            assert(battle_advance(battle));
        } else if(battle->phase==BATTLE_CHOICE)gym_command();
        else if(battle->phase==BATTLE_SHIFT_OFFER) {
            assert(battle->shift_style && battle->index[1]==sent);
            assert(battle_choose(battle,BATTLE_SWITCH,-1));
        }
        else if(battle->phase==BATTLE_SWITCH_REQUIRED) {
            int slot=0;
            while(slot<6 && !battle_can_choose(battle,BATTLE_SWITCH,slot))slot++;
            assert(slot<6 && battle_choose(battle,BATTLE_SWITCH,slot));
        } else assert(battle->phase==BATTLE_LEARN_REQUIRED && battle_choose(battle,BATTLE_LEARN,-1));
    }
    bool win=battle->result==BATTLE_WON;
    assert(win?sent==3+cm:battle->result==BATTLE_LOST);
    challenger_finish(&a,&g,CH_CISSY,&a.islands.wins,0);
    assert(a.islands.wins==(win?0x3fu<<19:0));
    adventure_free(&a);
    return win;
}
static void starter_routes(void) {
    const int starters[]={BD_BULBASAUR,BD_CHARMANDER,BD_SQUIRTLE,
                          BD_DRATINI_PARTNER,BD_EEVEE_PARTNER,BD_PIKACHU_PARTNER};
    for(int i=0;i<6;i++)for(int cm=0;cm<=1;cm++) {
        unsigned wins=0;
        for(unsigned k=1;k<=8;k++)wins+=gym_attempt(starters[i],cm,0x3798000u*CH_CISSY+982331*k+101);
        assert(wins>0);
    }
    puts("Cleared regular and Challenge Cissy with each starter leading a Lv16 capped party");
}

int main(void) {
    extended_flags();
    trainers();
    field_sight();
    trainer_surfaces();
    starter_routes();
    replacement("Cissy",1,false,false);
    replacement("Cissy",2,false,true);
    replacement("Cissy",3,true,false);
    replacement("Cissy",3,true,true);
    replacement("Red",2,false,false);
    replacement("Lance",2,false,false);
    replacement("Blue",2,false,true);
    reset(1,false,false);
    assert(!challenger_begin(&a,&g,1));
    add(true,true);
    assert(!challenger_begin(&a,&g,0) && !challenger_begin(&a,&g,CH_DANNY+1));
    a.islands.wins=1;
    assert(!challenger_begin(&a,&g,1));
    a.practice.active=true;
    assert(!challenger_begin(&a,&g,2));
    adventure_free(&a);
    for(unsigned i=1;i<=CH_DANNY;i++) {
        for(int mode=0;mode<4;mode++)challenge(i,mode&1,mode&2,true);
        if(i==1 || i>=CH_GRUNT)challenge(i,true,true,false);
    }
    printf("Verified %d trainers, %d flag slots and %d story challenges, sight, spin, friendship and payouts (%u duels, %u events, %u UI frames)\n",
           CH_ORDINARY,CH_ORDINARY_CAPACITY,ENCOUNTER_STORIES,duels,steps,presented);
    return 0;
}
