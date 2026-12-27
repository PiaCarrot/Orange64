// Host tests against the real generated IslandWalker tables. Link with
// src/battle.c src/battle_data.c src/bag.c src/party.c src/care.c, no N64 SDK required.
#include "battle.h"
#ifdef BATTLE_TEST_TRAINERS
#include "trainers.h"
#endif
#include <assert.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Party party,enemy;
static Bag bag;
static Battle b;
static unsigned checks,turns,total_damage;
static int sample,subject;
static BattleEvent logbook[1024];
static unsigned logged;
static uint32_t stream=0x71031445u;

#define CHECK(cond) do { if (!(cond)) { \
    fprintf(stderr,"sample %d subject %d phase %d turn %u step %u actor %u move %u target %u\n",\
        sample,subject,b.phase,b.turn,b.step,b.acting,b.move,b.target); \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#cond); abort(); \
} } while (0)

static uint32_t next(void) {
    stream=1664525u*stream+1013904223u;
    return stream>>8;
}
static BattleMon snapshot(const PartyMon *m) {
    BattleMon result;
    party_read(m,&result);
    return result;
}
static void load(Party *p,int id,int lv,int move,int item) {
    PartyMon raw;
    CHECK(party_generate(&raw,id,lv,next()));
    BattleMon m=snapshot(&raw);
    m.item=item;
    if (move) {
        memset(m.move,0,sizeof(m.move));
        memset(m.pp,0,sizeof(m.pp));
        m.move[0]=move;
        m.pp[0]=bd_move(move)->pp;
    }
    party_write(&raw,&m);
    CHECK(party_add(p,&raw));
}
static void reset(void) {
    party_init(&party);
    party_init(&enemy);
    bag_init(&bag);
    battle_init(&b,&party,&bag,next());
    logged=0;
}
static void setup(int move,int target_move) {
    reset();
    load(&party,BD_CHARMANDER,35,move,0);
    load(&enemy,BD_SNORLAX,48,target_move,0);
}
static unsigned events(int kind,int s) {
    unsigned n=0;
    for (unsigned i=0;i<logged;i++) if ((int)logbook[i].kind==kind &&
                                        (s<0 || logbook[i].side==s)) n++;
    return n;
}
static void inspect(void) {
    BattleEvent e=b.event;
    CHECK(e.kind>BE_NONE && e.kind<=BE_FIELD && e.side<4);
    CHECK(logged<sizeof(logbook)/sizeof(*logbook));
    logbook[logged++]=e;
    char a[36],z[36];
    memset(a,0xff,sizeof(a)); memset(z,0xff,sizeof(z));
    battle_text(&b,a,z);
    CHECK(memchr(a,0,sizeof(a)) && memchr(z,0,sizeof(z)));
    if (e.kind==BE_DAMAGE) {
        CHECK(!*a && !*z && b.acting<4 && b.acting!=e.side && e.side==e.target);
        CHECK(e.amount>=0 && e.detail>0 && bd_move(e.move));
        total_damage+=e.amount;
    } else CHECK(*a && !e.critical);
    if (e.kind==BE_USED) CHECK(e.target<4 && bd_move(e.move) && e.detail<=1);
    if (e.kind==BE_MEGA) CHECK(b.mon[e.side].species==e.amount);
    if (e.kind==BE_CRITICAL) CHECK(logged>=2 && logbook[logged-2].critical);
    for (int s=0;s<4;s++) if (b.index[s]!=BATTLE_NO_SLOT) {
        CHECK(b.index[s]<PARTY_CAPACITY);
        CHECK(b.index[s]!=b.index[s^2]);
        BattleMon m=b.mon[s];
        CHECK(m.level && m.level<=100 && bd_species(m.species));
        CHECK(m.hp<=m.max_hp && m.max_hp>0);
        for (int i=0;i<7;i++) CHECK(abs(b.effect[s].stage[i])<=6);
        for (int i=0;i<4;i++) CHECK(!m.move[i] || bd_move(m.move[i]));
        const PartyMon *raw=s%2?(b.trainer?party_peek(&enemy,b.index[s]):s==1?
                            &b.wild:&b.wild_partner):party_peek(&party,b.index[s]);
        CHECK(raw);
        BattleMon durable=snapshot(raw);
        CHECK(m.hp==durable.hp && m.status==durable.status && m.item==durable.item);
        CHECK(durable.species==b.effect[s].original_species);
    }
    checks++;
}
static void drain(void) {
    logged=0;
    while (b.phase==BATTLE_EVENT || b.phase==BATTLE_LEARN_REQUIRED) {
        if (b.phase==BATTLE_LEARN_REQUIRED) {
            CHECK(b.recipient<party.count && bd_move(b.learn_move));
            CHECK(battle_choose(&b,BATTLE_LEARN,-1));
            continue;
        }
        inspect();
        CHECK(battle_advance(&b));
    }
    CHECK(!battle_advance(&b));
    CHECK(b.phase==BATTLE_CHOICE || b.phase==BATTLE_SWITCH_REQUIRED ||
          (b.phase==BATTLE_DONE && b.result!=BATTLE_ONGOING));
}
static void start(bool trainer,bool doubles) {
    CHECK(trainer?battle_begin_trainer(&b,&enemy,doubles):
          doubles?battle_begin_double(&b,&enemy.slot[0],&enemy.slot[1]):
          battle_begin(&b,&enemy.slot[0]));
    drain();
    // An Intimidate on entry can trigger an Eject Pack before turn one.
    CHECK((b.phase==BATTLE_CHOICE || b.phase==BATTLE_SWITCH_REQUIRED) && b.turn==0);
}
static void act(BattleAction action,int slot,int target,uint16_t item,bool mega) {
    CHECK(battle_can_target(&b,action,slot,target,item,mega));
    CHECK(battle_choose_target(&b,action,slot,target,item,mega));
    drain();
}
static void move(int slot) { act(BATTLE_MOVE,slot,-1,0,false); }
static void auto_action(void) {
    if (b.phase==BATTLE_SWITCH_REQUIRED) {
        int i=0;
        while (i<party.count && !battle_can_choose(&b,BATTLE_SWITCH,i)) i++;
        CHECK(i<party.count);
        act(BATTLE_SWITCH,i,-1,0,false);
        return;
    }
    CHECK(b.phase==BATTLE_CHOICE && b.chooser<4 && !(b.chooser&1) && b.mon[b.chooser].hp);
    int slot=next()%4;
    for (int n=0;n<4;n++) {
        if (battle_can_choose(&b,BATTLE_MOVE,slot)) {
            unsigned mask=battle_target_mask(&b,slot);
            int target=-1;
            if (mask && (next()&1)) {
                int start=next()%4;
                for (int i=0;i<4;i++) if (mask&(1u<<((start+i)%4))) {
                    target=(start+i)%4;
                    break;
                }
            }
            bool mega=battle_can_target(&b,BATTLE_MOVE,slot,target,0,true);
            act(BATTLE_MOVE,slot,target,0,mega);
            return;
        }
        slot=(slot+1)%4;
    }
    CHECK(0 && "no legal move or Struggle");
}
static void play(unsigned max_turns) {
    unsigned first=b.turn;
    unsigned choices=0;
    while (b.phase!=BATTLE_DONE && b.turn<max_turns) {
        CHECK(++choices<max_turns*8u+20u);
        auto_action();
    }
    turns+=b.turn-first;
}

static void move_sweep(void) {
    sample=1;
    int tested=0;
    for (subject=1;subject<=BD_NUM_ATTACKS;subject++) {
        const BdMove *m=bd_move(subject);
        CHECK(m);
        setup(subject,BD_SPLASH);
        if (subject==BD_FLING) party_set_item(&party.slot[0],BAG_IRON_BALL);
        if (subject==BD_NATURAL_GIFT) party_set_item(&party.slot[0],BAG_ORAN_BERRY);
        if (subject==BD_SNORE || subject==BD_SLEEP_TALK) party.slot[0].bytes[PM_STATUS]=3;
        start(false,false);
        move(0);
        CHECK(events(BE_USED,0));
        bool used=false;
        for (unsigned j=0;j<logged;j++)
            if (logbook[j].kind==BE_USED && logbook[j].side==0 && logbook[j].move==subject) used=true;
        CHECK(used);
        if (b.phase==BATTLE_CHOICE && b.effect[0].charging) {
            unsigned pp=b.mon[0].pp[0];
            move(0);
            CHECK(b.mon[0].pp[0]==pp);
        }
        play(4);
        tested++;
    }
    printf("Exercised all %d move IDs\n",tested);
}
static void species_sweep(void) {
    sample=2;
    bool seen[BD_NUM_ABILITIES+1]={0};
    for (subject=1;subject<=BD_NUM_POKEMON;subject++) {
        const BdSpecies *sp=bd_species(subject);
        CHECK(sp);
        for (int k=0;k<3;k++) {
            if (k && (!sp->ability[k] || sp->ability[k]==sp->ability[0])) continue;
            reset();
            load(&party,subject,100,0,0);
            load(&enemy,BD_SNORLAX,100,BD_TACKLE,0);
            party.slot[0].bytes[PM_PERSONALITY]=(party.slot[0].bytes[PM_PERSONALITY]&~0x60)|(k<<5);
            BattleMon m=snapshot(&party.slot[0]);
            CHECK(m.ability==sp->ability[k] && m.level==100 && m.exp==bd_xp(subject,100));
            seen[m.ability]=true;
            start(true,false);
            play(3);
            CHECK(snapshot(&party.slot[0]).exp==m.exp);
        }
    }
    unsigned assigned=0;
    for (subject=1;subject<=BD_NUM_ABILITIES;subject++) {
        CHECK(bd_ability_name(subject));
        if (seen[subject]) assigned++;
        // Artificial assignments reach IDs not present in the source roster.
        setup(BD_TACKLE,BD_TACKLE);
        start(true,false);
        b.mon[0].ability=subject;
        b.mon[1].ability=1+subject%BD_NUM_ABILITIES;
        play(3);
    }
    printf("Exercised all %d species at Lv100, %d abilities (%u assigned naturally)\n",
           BD_NUM_POKEMON,BD_NUM_ABILITIES,assigned);
}
static void held_sweep(void) {
    sample=3;
    int held=0;
    for (unsigned i=0;i<bag_num_items();i++) {
        const BagItem *item=bag_at(i);
        CHECK(item);
        if (!item->can_hold) continue;
        subject=item->id;
        setup(BD_TACKLE,BD_TACKLE);
        party_set_item(&party.slot[0],subject);
        party_set_item(&enemy.slot[0],subject);
        start(true,false);
        play(3);
        held++;
    }
    printf("Exercised %d holdable items\n",held);
}
static void random_teams(unsigned count) {
    sample=4;
    unsigned finished=0;
    for (unsigned n=0;n<count;n++) {
        subject=n;
        reset();
        int size=1+next()%6;
        for (int i=0;i<2*size;i++) {
            Party *p=(i&1)?&enemy:&party;
            int id=1+next()%BD_NUM_POKEMON;
            const BagItem *item=bag_at(next()%bag_num_items());
            load(p,id,20+next()%81,0,item->can_hold?item->id:0);
            PartyMon *raw=&p->slot[p->count-1];
            BattleMon m=snapshot(raw);
            if (n%3) for (int j=0;j<4;j++) {
                m.move[j]=1+next()%BD_NUM_ATTACKS;
                m.pp[j]=bd_move(m.move[j])->pp;
            }
            party_write(raw,&m);
        }
        bool doubles=size>1 && n%4;
        bool trainer=n%5!=0;
        b.trainer_split=trainer && doubles && size==6 && n&1?3:0;
        start(trainer,doubles);
        b.mega_key[0]=b.mega_key[1]=true;
        b.exp_share=n&1;
        play(100);
        if (b.phase==BATTLE_DONE) finished++;
        else {
            // Preserve team generation across changes to the length of
            // the stall check. The late turns only advance this battle.
            uint32_t saved=stream;
            play(1000);
            CHECK(b.phase==BATTLE_DONE);
            stream=saved;
        }
    }
    printf("Random teams completed %u in 100 turns and %u in extra turns\n",finished,count-finished);
}


static void hp(Party *p,int i,int amount) {
    PartyMon *raw=&p->slot[i];
    BattleMon m=snapshot(raw);
    CHECK(amount<=m.max_hp);
    m.hp=amount;
    party_write(raw,&m);
}
static void extra_move(Party *p,int i,int slot,int id) {
    PartyMon *raw=&p->slot[i];
    BattleMon m=snapshot(raw);
    m.move[slot]=id;
    m.pp[slot]=bd_move(id)->pp;
    party_write(raw,&m);
}

static void doubles_commands(void) {
    sample=5;subject=1;
    setup(BD_TACKLE,BD_SPLASH);
    load(&party,BD_SQUIRTLE,35,BD_HELPING_HAND,0);
    load(&party,BD_BULBASAUR,35,BD_VINE_WHIP,0);
    load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    extra_move(&party,0,1,BD_EARTHQUAKE);
    extra_move(&party,0,2,BD_GROWL);
    start(true,true);
    CHECK(events(BE_APPEARED,1)==1 && events(BE_SEND,-1)==4);
    CHECK(!b.chooser && !battle_can_choose(&b,BATTLE_RUN,0));
    CHECK(battle_target_mask(&b,0)==14 && battle_target_mask(&b,1)==14);
    CHECK(battle_target_mask(&b,2)==10 && !battle_target_mask(&b,3));
    CHECK(!battle_can_target(&b,BATTLE_MOVE,0,0,0,false));
    CHECK(!battle_can_target(&b,BATTLE_MOVE,0,4,0,false));
    CHECK(!battle_can_target(&b,BATTLE_MOVE,0,-2,0,false));
    CHECK(!battle_can_choose(&b,BATTLE_SWITCH,1));
    uint32_t rng=b.rng;
    int pp=b.mon[0].pp[0];
    act(BATTLE_SWITCH,2,-1,0,false);
    CHECK(!logged && !b.turn && b.rng==rng && b.chooser==2);
    CHECK(!battle_can_choose(&b,BATTLE_SWITCH,2));
    CHECK(battle_undo(&b) && !battle_undo(&b) && !b.chooser);
    act(BATTLE_MOVE,0,3,0,false);
    CHECK(battle_target_mask(&b,0)==1 && b.rng==rng && b.mon[0].pp[0]==pp);
    CHECK(battle_undo(&b) && !b.chooser);
    act(BATTLE_MOVE,0,3,0,false);
    act(BATTLE_MOVE,0,0,0,false);
    CHECK(b.turn==1 && events(BE_USED,-1)==4 && events(BE_DAMAGE,-1)==1 && events(BE_DAMAGE,3)==1);
    CHECK(b.mon[0].pp[0]==pp-1 && !b.chooser && b.mon[1].hp==b.mon[1].max_hp);
    CHECK(logbook[0].kind==BE_USED && logbook[0].side==2 && logbook[0].move==BD_HELPING_HAND);
    move(2); move(0);
    CHECK(b.effect[1].stage[0]==-1 && b.effect[3].stage[0]==-1 && !b.effect[2].stage[0]);
    move(1); move(0);
    CHECK(events(BE_DAMAGE,1)==1 && events(BE_DAMAGE,2)==1 && events(BE_DAMAGE,3)==1);
    CHECK(!events(BE_DAMAGE,0));
    subject=2;
    setup(BD_THUNDER_WAVE,BD_SPLASH);
    load(&party,BD_BULBASAUR,35,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    start(false,true);
    b.mon[3].ability=BD_LIGHTNINGROD;
    act(BATTLE_MOVE,0,1,0,false);
    move(0);
    CHECK(b.effect[3].stage[3]==1 && !b.mon[1].status && !b.mon[3].status);
    subject=3;
    setup(BD_SURF,BD_SPLASH);
    load(&party,BD_BULBASAUR,35,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    start(true,true);
    b.mon[2].ability=BD_TELEPATHY;
    move(0); move(0);
    CHECK(!events(BE_DAMAGE,2) && events(BE_DAMAGE,3) && events(BE_DAMAGE,1));
}
static void tournament(void) {
    sample=6;subject=1;
    reset();
    for (int i=0;i<2;i++) load(&party,BD_MEWTWO,95,BD_SWIFT,0);
    for (int i=0;i<6;i++) {
        load(&enemy,BD_RATTATA,5,BD_SPLASH,0);
        hp(&enemy,i,1);
    }
    b.trainer_split=3;
    CHECK(battle_begin_trainer(&b,&enemy,true));
    b.tournament=true;
    drain();
    CHECK(bag_add(&bag,BAG_POKE_BALL,1) && bag_add(&bag,BAG_X_ATTACK,1));
    CHECK(!battle_can_choose(&b,BATTLE_BALL,0) && !battle_can_choose(&b,BATTLE_RUN,0));
    CHECK(!battle_can_target(&b,BATTLE_ITEM,0,-1,BAG_X_ATTACK,false));
    for (int i=0;i<3;i++) {
        subject=i+1;
        CHECK(b.index[1]==i && b.index[3]==3+i);
        move(0); move(0);
        CHECK(events(BE_FAINT,1)==1 && events(BE_FAINT,3)==1 && !events(BE_XP,-1));
        if (i<2) CHECK(events(BE_SEND,1)==1 && events(BE_SEND,3)==1);
    }
    CHECK(b.turn==3 && b.result==BATTLE_WON && b.phase==BATTLE_DONE);
    CHECK(b.team[1].faint_count==6 && !snapshot(&party.slot[0]).ev[3]);
    subject=4;
    setup(BD_SPLASH,BD_SPLASH);
    hp(&enemy,0,1);
    enemy.slot[0].bytes[PM_STATUS]=BS_BURN;
    start(true,false);
    b.trainer_items[1]=BAG_FULL_RESTORE;
    move(0);
    CHECK(events(BE_HEAL,1) && !b.trainer_items[1] && b.mon[1].hp==b.mon[1].max_hp &&
          !b.mon[1].status && !bag_quantity(&bag,BAG_FULL_RESTORE));
}
static void mega(void) {
    sample=7;subject=1;
    reset();
    load(&party,BD_CHARIZARD,45,BD_SPLASH,BAG_CHARIZARDITE_X);
    load(&party,BD_VENUSAUR,45,BD_SPLASH,BAG_VENUSAURITE);
    load(&party,BD_BLASTOISE,45,BD_SPLASH,BAG_BLASTOISINITE);
    load(&enemy,BD_CHARIZARD,45,BD_SPLASH,BAG_CHARIZARDITE_Y);
    load(&enemy,BD_BLASTOISE,45,BD_SPLASH,BAG_BLASTOISINITE);
    start(true,true);
    CHECK(!battle_can_mega(&b,0) && !battle_can_mega(&b,4));
    b.mega_key[0]=b.mega_key[1]=true;
    b.mega_mask[1]=2;
    CHECK(battle_can_mega(&b,0) && battle_can_mega(&b,2));
    CHECK(!battle_can_mega(&b,1) && battle_can_mega(&b,3));
    act(BATTLE_MOVE,0,-1,0,true);
    CHECK(!battle_can_mega(&b,2) && !battle_can_target(&b,BATTLE_MOVE,0,-1,0,true));
    CHECK(!b.mega_used[0] && b.mon[0].species==BD_CHARIZARD && battle_undo(&b));
    act(BATTLE_MOVE,0,-1,0,true);
    move(0);
    CHECK(events(BE_MEGA,0)==1 && events(BE_MEGA,3)==1 &&
          b.mon[0].species==BD_CHARIZARD_MEGA_X && b.mon[3].species==BD_BLASTOISE_MEGA);
    CHECK(b.mon[0].ability==bd_species(BD_CHARIZARD_MEGA_X)->ability[0]);
    CHECK(party_species(&party.slot[0])==BD_CHARIZARD && party_species(&enemy.slot[1])==BD_BLASTOISE);
    CHECK(!battle_can_mega(&b,2));
    act(BATTLE_SWITCH,2,-1,0,false); move(0);
    CHECK(b.mon[0].species==BD_BLASTOISE && !battle_can_mega(&b,0));
    act(BATTLE_SWITCH,0,-1,0,false); move(0);
    CHECK(b.mon[0].species==BD_CHARIZARD_MEGA_X && !events(BE_MEGA,-1));
    for (int i=1;i<4;i+=2) { b.mon[i].hp=1; b.mon[i].status=BS_BURN; }
    move(0); move(0);
    CHECK(b.result==BATTLE_WON && b.phase==BATTLE_DONE && b.mon[0].species==BD_CHARIZARD);
    CHECK(snapshot(&party.slot[0]).item==BAG_CHARIZARDITE_X);
    CHECK(snapshot(&enemy.slot[1]).item==BAG_BLASTOISINITE);

    unsigned stones=0;
    for (unsigned i=0;i<bag_num_items();i++) {
        int id=bag_at(i)->id;
        for (int species=1;species<=BD_NUM_POKEMON;species++) {
            int to=bd_mega(species,id);
            if (!to) continue;
            subject=species;
            reset();
            load(&party,species,50,BD_SPLASH,id);
            load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
            start(false,false);
            b.mega_key[0]=true;
            act(BATTLE_MOVE,0,-1,0,true);
            CHECK(b.mon[0].species==to && events(BE_MEGA,0)==1);
            CHECK(party_species(&party.slot[0])==species && snapshot(&party.slot[0]).item==id);
            b.mon[0].ability=BD_RUN_AWAY;
            act(BATTLE_RUN,0,-1,0,false);
            CHECK(b.phase==BATTLE_DONE && b.mon[0].species==species);
            stones++;
        }
    }
    CHECK(stones==52);
    printf("Checked %u Mega form/stone pairs and reversion\n",stones);
}
static void energy(void) {
    sample=8;
    for (subject=0;subject<3;subject++) {
        setup(subject==2?BD_SOLARBEAM:BD_DIG,BD_TACKLE);
        if (subject==1) party_set_item(&party.slot[0],BAG_POWER_HERB);
        start(false,false);
        b.mon[0].spe=999;
        b.mon[1].atk=1;
        if (subject==2) b.weather=BW_SUN;
        int pp=b.mon[0].pp[0],hp0=b.mon[0].hp;
        move(0);
        CHECK(logbook[0].kind==BE_USED && logbook[0].side==0 && logbook[0].detail==(subject==0));
        if (!subject) {
            CHECK(b.effect[0].charging && b.mon[0].hp==hp0 && !events(BE_DAMAGE,1));
            CHECK(!battle_can_choose(&b,BATTLE_RUN,0));
            move(0);
            CHECK(logbook[0].detail==0);
        }
        CHECK(!b.effect[0].charging && events(BE_DAMAGE,1) && b.mon[0].pp[0]==pp-1);
        CHECK(!b.mon[0].item);
    }
    subject=3;
    setup(BD_HYPER_BEAM,BD_SPLASH);
    start(false,false);
    b.mon[0].ability=BD_NO_GUARD;
    move(0);
    CHECK(b.effect[0].recharging);
    int pp=b.mon[0].pp[0];
    move(0);
    CHECK(!events(BE_USED,0) && b.mon[0].pp[0]==pp && !b.effect[0].recharging);
    subject=4;
    setup(BD_DOUBLE_KICK,BD_SPLASH);
    start(false,false);
    b.mon[0].ability=BD_MERCILESS;
    b.mon[1].status=BS_POISON;
    move(0);
    CHECK(events(BE_CRITICAL,1)==2 && b.critical_hits[0]==2);
    b.critical_hits[0]=254;
    move(0);
    CHECK(b.critical_hits[0]==255);
}


static void catch_and_boxes(void) {
    sample=9;
    for (subject=BAG_MASTER_BALL;subject<=BAG_GS_BALL;subject++) {
        setup(BD_SPLASH,BD_SPLASH);
        CHECK(bag_add(&bag,subject,1));
        hp(&enemy,0,1);
        enemy.slot[0].bytes[PM_STATUS]=BS_BURN;
        start(false,false);
        b.caught_count=700;
        b.surfing=b.night=b.fishing=b.caught_species=true;
        act(BATTLE_BALL,0,-1,subject,false);
        CHECK(!bag_quantity(&bag,subject) && events(BE_THROW,0)==1);
        CHECK(events(BE_CAUGHT,1)+events(BE_BREAK_FREE,1)==1);
        if (b.result==BATTLE_CAUGHT) {
            CHECK(party.count==2 && !b.boxed && party_ball(&party.slot[1])==subject);
            if (subject==BAG_HEAL_BALL) {
                BattleMon caught=snapshot(&party.slot[1]);
                CHECK(!caught.status && caught.hp==caught.max_hp);
            }
        }
    }
    subject=1;
    setup(BD_SWIFT,BD_SPLASH);
    load(&enemy,BD_SQUIRTLE,45,BD_SPLASH,0);
    while (party.count<6) load(&party,BD_BULBASAUR,20,BD_SPLASH,0);
    hp(&enemy,0,1);
    CHECK(bag_add(&bag,BAG_MASTER_BALL,1));
    start(false,true);
    b.allow_box=true;
    CHECK(!battle_can_target(&b,BATTLE_BALL,0,-1,BAG_MASTER_BALL,false));
    move(0); move(0);
    CHECK(b.phase==BATTLE_CHOICE && events(BE_FAINT,1) && b.mon[3].hp);
    b.allow_box=false;
    CHECK(!battle_can_target(&b,BATTLE_BALL,0,-1,BAG_MASTER_BALL,false));
    b.allow_box=true;
    CHECK(!battle_can_target(&b,BATTLE_BALL,0,-1,BAG_GS_BALL_KEY,false));
    CHECK(!battle_can_target(&b,BATTLE_BALL,0,-1,65535,false));
    act(BATTLE_BALL,0,-1,BAG_MASTER_BALL,false);
    CHECK(!battle_can_target(&b,BATTLE_BALL,0,-1,BAG_MASTER_BALL,false));
    move(0);
    CHECK(b.phase==BATTLE_DONE && b.result==BATTLE_CAUGHT && b.boxed && party.count==6);
    CHECK(events(BE_CAUGHT,3) && party_species(&b.wild)==BD_SQUIRTLE);
    CHECK(party_ball(&b.wild)==BAG_MASTER_BALL);
    subject=2;
    setup(BD_SPLASH,BD_SPLASH);
    CHECK(bag_add(&bag,BAG_MASTER_BALL,1));
    start(true,false);
    CHECK(!battle_can_target(&b,BATTLE_BALL,0,-1,BAG_MASTER_BALL,false));
    CHECK(!battle_can_choose(&b,BATTLE_RUN,0));
}
static void item_actions(void) {
    sample=10;subject=1;
    setup(BD_SPLASH,BD_SPLASH);
    load(&party,BD_BULBASAUR,25,BD_LEECH_SEED,0);
    hp(&party,1,0);
    CHECK(bag_add(&bag,BAG_REVIVE,1) && bag_add(&bag,BAG_X_ATTACK,1));
    CHECK(bag_add(&bag,BAG_FULL_HEAL,1) && bag_add(&bag,BAG_ETHER,1));
    CHECK(bag_add(&bag,BAG_POKE_DOLL,1));
    start(false,false);
    CHECK(!battle_can_target(&b,BATTLE_ITEM,0,-1,BAG_REVIVE,false));
    CHECK(!battle_can_target(&b,BATTLE_ITEM,-1,-1,BAG_REVIVE,false));
    CHECK(!battle_can_target(&b,BATTLE_ITEM,0,-1,BAG_FULL_HEAL,false));
    CHECK(!battle_can_target(&b,BATTLE_ITEM,0,-1,BAG_ETHER,false));
    CHECK(!battle_can_target(&b,BATTLE_ITEM,0,5,BAG_ETHER,false));
    act(BATTLE_ITEM,1,-1,BAG_REVIVE,false);
    BattleMon reserve=snapshot(&party.slot[1]);
    CHECK(reserve.hp && reserve.hp==reserve.max_hp/2 && !bag_quantity(&bag,BAG_REVIVE));
    act(BATTLE_ITEM,0,-1,BAG_X_ATTACK,false);
    CHECK(b.effect[0].stage[0]==2 && !bag_quantity(&bag,BAG_X_ATTACK));
    b.effect[0].confused=true;
    act(BATTLE_ITEM,0,-1,BAG_FULL_HEAL,false);
    CHECK(!b.effect[0].confused && !bag_quantity(&bag,BAG_FULL_HEAL));
    move(0);
    CHECK(b.mon[0].pp[0]<bd_move(BD_SPLASH)->pp);
    act(BATTLE_ITEM,0,0,BAG_ETHER,false);
    CHECK(b.mon[0].pp[0]==bd_move(BD_SPLASH)->pp && !bag_quantity(&bag,BAG_ETHER));
    act(BATTLE_ITEM,0,-1,BAG_POKE_DOLL,false);
    CHECK(!bag_quantity(&bag,BAG_POKE_DOLL) && b.result==BATTLE_FLED);
    subject=2;
    setup(BD_FLING,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_FLAME_ORB);
    extra_move(&party,0,1,BD_RECYCLE);
    start(true,false);
    move(0);
    CHECK(!b.mon[0].item && b.mon[1].status==BS_BURN);
    move(1);
    CHECK(b.mon[0].item==BAG_FLAME_ORB && !b.lost_item[0][0]);
    subject=3;
    setup(BD_TRICK,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_LEFTOVERS);
    party_set_item(&enemy.slot[0],BAG_WISE_GLASSES);
    start(true,false);
    move(0);
    CHECK(b.mon[0].item==BAG_WISE_GLASSES && b.mon[1].item==BAG_LEFTOVERS);
    b.mon[1].hp=1;
    b.mon[1].status=BS_BURN;
    move(0);
    CHECK(b.result==BATTLE_WON && snapshot(&party.slot[0]).item==BAG_LEFTOVERS &&
          snapshot(&enemy.slot[0]).item==BAG_WISE_GLASSES);
}
static void switching_and_hazards(void) {
    sample=11;subject=1;
    setup(BD_SWORDS_DANCE,BD_SPLASH);
    extra_move(&party,0,1,BD_BATON_PASS);
    load(&party,BD_CHARMANDER,35,BD_U_TURN,0);
    start(true,false);
    move(0); move(1);
    CHECK(b.phase==BATTLE_SWITCH_REQUIRED && b.turn==2 && b.effect[0].stage[0]==2);
    CHECK(!battle_can_choose(&b,BATTLE_SWITCH,0) && !battle_can_choose(&b,BATTLE_MOVE,0));
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(b.turn==2 && b.active==1 && b.effect[0].stage[0]==2 && events(BE_SEND,0));
    move(0);
    CHECK(b.phase==BATTLE_SWITCH_REQUIRED);
    act(BATTLE_SWITCH,0,-1,0,false);
    CHECK(!b.effect[0].stage[0] && b.turn==3);
    subject=2;
    setup(BD_SPLASH,BD_STEALTH_ROCK);
    load(&party,BD_CHARIZARD,40,BD_SPLASH,0);
    load(&party,BD_CHARIZARD,40,BD_SPLASH,BAG_HEAVY_DUTY_BOOTS);
    start(true,false);
    move(0);
    CHECK(b.team[0].stealth_rock);
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(b.mon[0].hp==b.mon[0].max_hp-b.mon[0].max_hp/2);
    act(BATTLE_SWITCH,2,-1,0,false);
    CHECK(b.mon[0].hp==b.mon[0].max_hp);
    b.mon[1].ability=BD_SHADOW_TAG;
    CHECK(!battle_can_choose(&b,BATTLE_SWITCH,0));
    b.mon[0].item=BAG_SHED_SHELL;
    CHECK(battle_can_choose(&b,BATTLE_SWITCH,0));
    subject=3;
    setup(BD_SPLASH,BD_SPIKES);
    load(&party,BD_SQUIRTLE,40,BD_SPLASH,0);
    load(&party,BD_SQUIRTLE,40,BD_SPLASH,0);
    hp(&party,1,1);
    start(true,false);
    move(0);
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(events(BE_FAINT,0)==1 && b.phase==BATTLE_SWITCH_REQUIRED && b.turn==2);
    CHECK(!battle_choose(&b,BATTLE_RUN,0));
    act(BATTLE_SWITCH,2,-1,0,false);
    CHECK(b.active==2 && b.mon[0].hp && b.mon[0].hp<b.mon[0].max_hp);
}
static void timers(void) {
    sample=12;subject=1;
    setup(BD_RAIN_DANCE,BD_SPLASH);
    extra_move(&party,0,1,BD_SPLASH);
    extra_move(&party,0,2,BD_GRASSY_TERRAIN);
    extra_move(&party,0,3,BD_TRICK_ROOM);
    party_set_item(&party.slot[0],BAG_DAMP_ROCK);
    start(true,false);
    move(0);
    CHECK(b.weather==BW_RAIN && b.weather_turns==7);
    move(2);
    CHECK(b.terrain==BT_GRASSY && b.terrain_turns==4);
    move(3);
    CHECK(b.trick_room==4);
    for (int i=0;i<3;i++) move(1);
    CHECK(!b.terrain && b.trick_room==1 && b.weather_turns==2);
    move(1); move(1);
    CHECK(!b.trick_room && !b.weather && !b.weather_turns);
    subject=2;
    setup(BD_YAWN,BD_SPLASH);
    extra_move(&party,0,1,BD_SPLASH);
    start(false,false);
    b.mon[1].ability=BD_NO_ABILITY;
    move(0);
    CHECK(!b.mon[1].status && b.effect[1].yawn==1);
    move(1);
    CHECK((b.mon[1].status&BS_SLEEP) && !b.effect[1].yawn);
    subject=3;
    setup(BD_WISH,BD_SPLASH);
    extra_move(&party,0,1,BD_SPLASH);
    hp(&party,0,1);
    start(true,false);
    move(0);
    CHECK(b.wish[0]==1 && b.mon[0].hp==1);
    move(1);
    CHECK(b.mon[0].hp==1+b.mon[0].max_hp/2 && !b.wish[0]);
    subject=4;
    setup(BD_FUTURE_SIGHT,BD_SPLASH);
    extra_move(&party,0,1,BD_SPLASH);
    start(true,false);
    move(0);
    CHECK(b.future[1]==2 && !events(BE_DAMAGE,1));
    move(1);move(1);
    CHECK(!b.future[1] && b.mon[1].hp<b.mon[1].max_hp && events(BE_RESIDUAL,1));
}
static void gains(void) {
    sample=13;subject=1;
    reset();
    load(&party,BD_MEWTWO,99,BD_SWIFT,BAG_LUCKY_EGG);
    load(&party,BD_CHARMANDER,18,BD_GROWL,BAG_POWER_WEIGHT);
    load(&enemy,BD_RATTATA,100,BD_SPLASH,0);
    hp(&enemy,0,1);
    PartyMon *raw=&party.slot[0];
    BattleMon m=snapshot(raw);
    m.exp=bd_xp(m.species,100)-1;
    party_write(raw,&m);
    party.slot[1].bytes[PM_POKERUS]=1;
    start(true,false);
    b.exp_share=true;
    move(0);
    CHECK(b.phase==BATTLE_DONE && b.result==BATTLE_WON && events(BE_XP,-1)==2);
    CHECK(events(BE_PARTY_XP,0)==1);
    CHECK(snapshot(raw).level==100 && snapshot(raw).exp==bd_xp(m.species,100));
    CHECK(snapshot(&party.slot[1]).ev[0]==16 && snapshot(&party.slot[1]).ev[3]==2);
    subject=2;
    setup(BD_PAY_DAY,BD_SPLASH);
    start(false,false);
    move(0);
    CHECK(b.money==b.mon[0].level*2u);
}


static void eevium(void) {
    sample=14;subject=1;
    reset();
    load(&party,BD_EEVEE_PARTNER,44,BD_LAST_RESORT,BAG_EEVIUM);
    extra_move(&party,0,1,BD_TRUMP_CARD);
    load(&enemy,BD_SNORLAX,80,BD_KNOCK_OFF,0);
    start(false,false);
    CHECK(b.mon[0].move[0]==BD_EVO_BOOST && b.mon[0].move[1]==BD_VEE_CREATE);
    b.mon[1].atk=1;
    move(0);
    CHECK(b.mon[0].item==BAG_EEVIUM && b.effect[0].stage[0]==2 && b.effect[0].stage[5]==0);
    b.mon[0].ability=BD_NO_GUARD;
    move(1);
    CHECK(b.effect[0].stage[1]==1 && b.effect[0].stage[2]==1 && b.effect[0].stage[4]==1);
    BattleMon saved=snapshot(&party.slot[0]);
    CHECK(saved.move[0]==BD_LAST_RESORT && saved.move[1]==BD_TRUMP_CARD &&
          saved.pp[0]==4 && saved.pp[1]==4 && saved.item==BAG_EEVIUM);
    subject=2;
    reset();
    load(&party,BD_SNORLAX,50,BD_SPLASH,0);
    load(&enemy,BD_EEVEE_PARTNER,40,BD_LAST_RESORT,BAG_EEVIUM);
    CHECK(bag_add(&bag,BAG_MASTER_BALL,1));
    start(false,false);
    move(0);
    CHECK(b.mon[1].move[0]==BD_EVO_BOOST);
    act(BATTLE_BALL,0,-1,BAG_MASTER_BALL,false);
    saved=snapshot(&party.slot[1]);
    CHECK(saved.species==BD_EEVEE_PARTNER && saved.move[0]==BD_LAST_RESORT &&
          saved.pp[0]==4 && saved.item==BAG_EEVIUM);
}
static void wild_boss(void) {
    sample=15;
    for (subject=0;subject<2;subject++) {
        reset();
        int id=subject?BD_MARSHADOW:BD_CHARIZARD;
        load(&party,BD_MEWTWO,90,BD_PSYCHIC_M,0);
        load(&enemy,id,15,BD_SPLASH,subject?0:BAG_CHARIZARDITE_Y);
        CHECK(bag_add(&bag,BAG_POKE_BALL,2));
        CHECK(battle_begin(&b,&enemy.slot[0]));
        b.wild_mega=true;
        drain();
        CHECK(b.phase==BATTLE_CHOICE && events(BE_MEGA,1)==1 &&
              b.mon[1].species==(subject?BD_MARSHADOW_ZENITH:BD_CHARIZARD_MEGA_Y));
        act(BATTLE_BALL,0,-1,0,false);
        CHECK(b.phase==BATTLE_CHOICE && events(BE_THROW,0)==1 && !events(BE_CAUGHT,1));
        CHECK(bag_quantity(&bag,BAG_POKE_BALL)==1);
        if (subject) for (int phase=2;phase<=3;phase++) {
            move(0);
            CHECK(b.boss_phase==phase && b.mon[1].hp==b.mon[1].max_hp && !events(BE_XP,0));
            CHECK(b.effect[1].stage[0]==phase-1 && !b.boss_weakened);
        }
        move(0);
        CHECK(b.boss_weakened && b.phase==BATTLE_CHOICE && !b.boss_phase);
        CHECK(!battle_can_choose(&b,BATTLE_MOVE,0) && battle_can_choose(&b,BATTLE_RUN,0));
        CHECK(b.mon[1].hp==1 && b.mon[1].species==id && events(BE_XP,0)==1);
        if (subject) {
            act(BATTLE_BALL,0,-1,0,false);
            CHECK(b.result==BATTLE_CAUGHT && !events(BE_XP,0) && party_species(&party.slot[1])==id);
        } else {
            act(BATTLE_RUN,0,-1,0,false);
            CHECK(b.result==BATTLE_WON && party.count==1 && !events(BE_XP,0));
        }
    }
}
static void map_effects(void) {
    sample=16;
    static const int ids[]={BD_TRI_ATTACK,BD_POWER_GEM,BD_EARTH_POWER,BD_SURF,
        BD_ICE_BEAM,BD_LAVA_PLUME,BD_ENERGY_BALL,BD_STUN_SPORE,BD_BUBBLEBEAM,
        BD_HYDRO_PUMP,BD_MOONBLAST,BD_THUNDERBOLT,BD_PSYCHIC_M,BD_DARK_PULSE,
        BD_SCALD,BD_EARTHQUAKE,BD_ROCK_SLIDE};
    static const int types[]={BD_NORMAL,BD_ROCK,BD_GROUND,BD_WATER,BD_ICE,BD_FIRE,
        BD_GRASS,BD_GRASS,BD_WATER,BD_WATER,BD_FAIRY,BD_ELECTRIC,BD_PSYCHIC_TYPE,
        BD_DARK,BD_WATER,BD_GROUND,BD_GROUND};
    for (subject=0;subject<=BENV_ROCK;subject++) {
        setup(BD_NATURE_POWER,BD_SPLASH);
        extra_move(&party,0,1,BD_CAMOUFLAGE);
        start(false,false);
        b.environment=subject;
        move(1);
        CHECK(b.effect[0].type[0]==types[subject] && b.effect[0].type[1]==types[subject]);
        move(0);
        CHECK(events(BE_USED,0)==2);
        int called=0;
        for (unsigned i=0;i<logged;i++) if (logbook[i].kind==BE_USED && !logbook[i].side)
            called=logbook[i].move;
        CHECK(called==ids[subject]);
    }
}

#ifdef BATTLE_TEST_TRAINERS
static void campaign(void) {
    sample=17;
    unsigned doubles=0,finished=0;
    for (unsigned i=0;i<trainer_count();i++) {
        reset();
        subject=i;
        const Trainer *t=trainer_at(i);
        CHECK(t && trainer_party(i,&enemy,next()));
        // Mirror the source trainer party so both sides are at the
        // intended level and use the actual held items and movesets.
        party=enemy;
        b.trainer_split=t->split;
        CHECK(battle_begin_trainer(&b,&enemy,t->doubles));
        b.trainer_class[0]=t->class_id;
        b.trainer_class[1]=t->partner_class;
        b.mega_mask[0]=b.mega_mask[1]=t->mega_mask;
        b.mega_key[0]=b.mega_key[1]=t->mega;
        b.tournament=t->tournament;
        memcpy(b.trainer_items,t->items,sizeof(t->items));
        drain();
        if (t->doubles) doubles++;
        if (t->split) CHECK(b.index[1]==0 && b.index[3]==t->split);
        play(300);
        if (b.phase==BATTLE_DONE) finished++;
        if (b.phase==BATTLE_DONE && b.tournament) {
            CHECK(!b.money && !b.coins && !b.overflow_count);
            for (int j=0;j<party.count;j++) {
                CHECK(snapshot(&party.slot[j]).item==b.tournament_item[0][j]);
                CHECK(snapshot(&enemy.slot[j]).item==b.tournament_item[1][j]);
            }
        }
    }
    printf("Trainer mirrors completed %u of %u in 300 turns, %u doubles lineups\n",
           finished,trainer_count(),doubles);
}
#endif


static void held_interactions(void) {
    sample=18;subject=1;
    setup(BD_DRAGON_DANCE,BD_SPLASH);
    party_set_item(&enemy.slot[0],BAG_MIRROR_HERB);
    start(true,false);
    move(0);
    CHECK(!b.mon[1].item && b.effect[1].stage[0]==1 && b.effect[1].stage[2]==1);
    CHECK(events(BE_STAT,0)==2 && events(BE_STAT,1)==2);
    subject=2;
    setup(BD_TACKLE,BD_TACKLE);
    party_set_item(&party.slot[0],BAG_CUSTAP_BERRY);
    hp(&party,0,1);
    start(false,false);
    b.mon[1].spe=999;
    move(0);
    int first=-1;
    for (unsigned i=0;i<logged;i++) if (logbook[i].kind==BE_USED) {first=logbook[i].side;break;}
    CHECK(first==0 && !snapshot(&party.slot[0]).item);
    subject=3;
    setup(BD_TACKLE,BD_TACKLE);
    party_set_item(&party.slot[0],BAG_FOCUS_SASH);
    start(false,false);
    b.mon[1].atk=999;
    b.mon[1].spe=999;
    b.mon[0].def=1;
    move(0);
    CHECK(b.mon[0].hp==1 && !b.mon[0].item);
    b.mon[0].ability=BD_RUN_AWAY;
    act(BATTLE_RUN,0,-1,0,false);
    CHECK(snapshot(&party.slot[0]).item==BAG_FOCUS_SASH);
    subject=4;
    setup(BD_TRANSFORM,BD_SPLASH);
    BattleMon old=snapshot(&party.slot[0]);
    start(false,false);
    move(0);
    BattleMon copy=snapshot(&party.slot[0]);
    CHECK(b.effect[0].transformed && b.mon[0].species==BD_SNORLAX);
    CHECK(!memcmp(b.mon[0].iv,b.mon[1].iv,6) && b.mon[0].move[0]==BD_SPLASH && b.mon[0].pp[0]==5);
    CHECK(copy.species==old.species && !memcmp(copy.iv,old.iv,sizeof(old.iv)));
    CHECK(copy.move[0]==BD_TRANSFORM && copy.pp[0]==old.pp[0]-1);
    subject=5;
    setup(BD_FIRE_PUNCH,BD_SPLASH);
    start(false,false);
    b.mon[1].ability=BD_CRYSTAL_MEMORY;
    move(0);
    CHECK(events(BE_EFFECTIVE,1)==1 && b.effect[1].stage[4]==2);
    subject=6;
    setup(BD_SWORDS_DANCE,BD_SPLASH);
    start(true,false);
    b.mon[0].ability=BD_SIMPLE;
    move(0);
    CHECK(b.effect[0].stage[0]==4);
    b.mon[0].ability=BD_CONTRARY;
    move(0);
    CHECK(b.effect[0].stage[0]==2);
    subject=7;
    setup(BD_SPLASH,BD_SPLASH);
    load(&party,BD_SQUIRTLE,40,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
    hp(&enemy,0,1);hp(&enemy,1,1);
    start(true,true);
    b.trainer_items[0]=BAG_SUPER_POTION;
    b.trainer_items[1]=BAG_HYPER_POTION;
    move(0);move(0);
    CHECK(events(BE_HEAL,1)==1 && !events(BE_HEAL,3));
    CHECK(b.mon[1].hp==201 && b.mon[3].hp==1 && b.trainer_items[0]==BAG_SUPER_POTION);
    CHECK(!b.trainer_items[1]);
    subject=8;
    setup(BD_SPLASH,BD_SPLASH);
    hp(&enemy,0,1);
    start(true,false);
    b.trainer_items[0]=BAG_SUPER_POTION;
    move(0);
    CHECK(b.mon[1].hp==51 && !b.trainer_items[0]);
}


static void recovery(void) {
    sample=19;subject=1;
    setup(BD_KNOCK_OFF,BD_RECYCLE);
    party_set_item(&enemy.slot[0],BAG_ORAN_BERRY);
    CHECK(bag_add(&bag,BAG_MASTER_BALL,1));
    start(false,false);
    b.mon[0].spe=999;
    move(0);
    CHECK(!b.mon[1].item && !b.lost_item[1][0] && b.knocked_off[1][0]==BAG_ORAN_BERRY);
    CHECK(events(BE_FAILED,1));
    act(BATTLE_BALL,0,-1,BAG_MASTER_BALL,false);
    CHECK(snapshot(&party.slot[1]).item==BAG_ORAN_BERRY);
    subject=2;
    setup(BD_TRICK,BD_DIG);
    extra_move(&party,0,1,BD_SWIFT);
    party_set_item(&party.slot[0],BAG_POWER_HERB);
    party_set_item(&enemy.slot[0],BAG_LEFTOVERS);
    start(true,false);
    b.mon[0].spe=999;
    b.mon[1].atk=1;
    move(0);
    CHECK(b.mon[0].item==BAG_LEFTOVERS && !b.mon[1].item && !b.effect[1].charging);
    b.mon[1].hp=1;
    move(1);
    CHECK(b.result==BATTLE_WON && snapshot(&party.slot[0]).item==BAG_POWER_HERB);
    CHECK(snapshot(&enemy.slot[0]).item==BAG_LEFTOVERS && !b.overflow_count);
    subject=3;
    setup(BD_FLING,BD_SPLASH);
    extra_move(&party,0,1,BD_THIEF);
    party_set_item(&party.slot[0],BAG_QUICK_POWDER);
    party_set_item(&enemy.slot[0],BAG_WISE_GLASSES);
    start(false,false);
    b.mon[0].ability=BD_RUN_AWAY;
    b.mon[0].atk=1;
    move(0);
    CHECK(!b.mon[0].item);
    move(1);
    CHECK(b.mon[0].item==BAG_WISE_GLASSES && !b.mon[1].item);
    move(0);
    CHECK(!b.mon[0].item);
    act(BATTLE_RUN,0,-1,0,false);
    CHECK(snapshot(&party.slot[0]).item==BAG_QUICK_POWDER);
    CHECK(bag_quantity(&bag,BAG_WISE_GLASSES)==1 && !b.overflow_count);
    for (int full=0;full<=1;full++) {
        subject=4+full;
        setup(BD_FLING,BD_SPLASH);
        extra_move(&party,0,1,BD_THIEF);
        party_set_item(&party.slot[0],BAG_QUICK_POWDER);
        party_set_item(&enemy.slot[0],BAG_WISE_GLASSES);
        CHECK(bag_add(&bag,BAG_WISE_GLASSES,192*BAG_STACK_MAX));
        if (full) CHECK(bag_pc_add(&bag,BAG_WISE_GLASSES,100*BAG_STACK_MAX));
        start(false,false);
        b.mon[0].ability=BD_RUN_AWAY;
        b.mon[0].atk=1;
        move(0);
        move(1);
        act(BATTLE_RUN,0,-1,0,false);
        CHECK(snapshot(&party.slot[0]).item==BAG_WISE_GLASSES);
        CHECK(!bag_quantity(&bag,BAG_QUICK_POWDER));
        CHECK(bag_pc_quantity(&bag,BAG_QUICK_POWDER)==1-full);
        CHECK(b.overflow_count==full && (!full || b.overflow_item[0]==BAG_QUICK_POWDER));
    }
}

static void advanced_abilities(void) {
    sample=20;subject=1;
    reset();
    load(&party,BD_ZOROARK,50,BD_SPLASH,0);
    load(&party,BD_SQUIRTLE,40,BD_SPLASH,0);
    load(&party,BD_SQUIRTLE,40,BD_SPLASH,0);
    load(&party,BD_EEVEE,40,BD_SPLASH,0);
    party.slot[0].bytes[PM_PERSONALITY]&=~PARTY_SHINY;
    party.slot[1].bytes[PM_PERSONALITY]&=~PARTY_SHINY;
    party.slot[2].bytes[PM_PERSONALITY]|=PARTY_SHINY;
    party.slot[3].bytes[PM_FORM]|=PARTY_EGG;
    load(&enemy,BD_SNORLAX,20,BD_SWIFT,0);
    CHECK(battle_begin(&b,&enemy.slot[0]));
    CHECK(b.effect[0].illusion==BD_SQUIRTLE && b.effect[0].illusion_slot==2);
    CHECK(battle_shiny(&b,0) && !battle_shiny(&b,2) && !battle_shiny(NULL,0));
    drain();
    move(0);
    CHECK(!b.effect[0].illusion && !battle_shiny(&b,0));
    subject=2;
    setup(BD_TRANSFORM,BD_SPLASH);
    party.slot[0].bytes[PM_PERSONALITY]|=PARTY_SHINY;
    enemy.slot[0].bytes[PM_PERSONALITY]&=~PARTY_SHINY;
    start(false,false);
    b.mon[1].ability=BD_DRIZZLE;
    move(0);
    CHECK(b.effect[0].transformed && battle_shiny(&b,0) && !battle_shiny(&b,1));
    CHECK(b.weather==BW_RAIN);
    subject=3;
    setup(BD_ROLE_PLAY,BD_PROTECT);
    start(false,false);
    b.mon[0].status=BS_BURN;
    b.mon[1].ability=BD_WATER_VEIL;
    b.effect[0].stage[5]=-6;
    b.effect[0].flash_fire=true;
    b.effect[1].substitute=20;
    move(0);
    CHECK(b.mon[0].ability==BD_WATER_VEIL && !b.mon[0].status && !b.effect[0].flash_fire);
    CHECK(!snapshot(&party.slot[0]).status);
    subject=4;
    setup(BD_SKILL_SWAP,BD_SPLASH);
    start(false,false);
    b.mon[0].ability=BD_WONDER_GUARD;
    b.mon[1].ability=BD_DRIZZLE;
    move(0);
    CHECK(events(BE_FAILED,0) && !b.weather);
    b.mon[0].ability=BD_LIMBER;
    b.mon[1].status=BS_PARALYSIS;
    move(0);
    CHECK(b.mon[0].ability==BD_DRIZZLE && b.mon[1].ability==BD_LIMBER);
    CHECK(!b.mon[1].status && b.weather==BW_RAIN);
    subject=5;
    setup(BD_GASTRO_ACID,BD_SPLASH);
    extra_move(&party,0,1,BD_SPLASH);
    start(false,false);
    b.mon[1].ability=BD_NEUTRALIZING_GAS;
    b.mon[0].ability=BD_DRIZZLE;
    move(1);
    CHECK(b.gas_mask==1 && !b.weather);
    move(0);
    CHECK(!b.gas_mask && b.effect[1].suppressed && b.weather==BW_RAIN);
    subject=6;
    setup(BD_THUNDER_WAVE,BD_SPLASH);
    start(false,false);
    b.mon[0].ability=BD_MOLD_BREAKER;
    b.mon[1].ability=BD_LIMBER;
    b.effect[0].stage[5]=6;
    move(0);
    CHECK(events(BE_STATUS,1) && !b.mon[1].status);
    subject=7;
    setup(BD_THUNDER_WAVE,BD_SPLASH);
    party_set_item(&enemy.slot[0],BAG_ABILITY_SHIELD);
    start(false,false);
    b.mon[0].ability=BD_MOLD_BREAKER;
    b.mon[1].ability=BD_LIMBER;
    b.effect[0].stage[5]=6;
    move(0);
    CHECK(!events(BE_STATUS,1) && !b.mon[1].status);
    subject=8;
    setup(BD_THUNDER_WAVE,BD_SPLASH);
    load(&party,BD_BULBASAUR,35,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    start(false,true);
    b.mon[1].ability=b.mon[3].ability=BD_LIGHTNINGROD;
    b.mon[1].spe=10;
    b.mon[3].spe=400;
    act(BATTLE_MOVE,0,1,0,false); move(0);
    CHECK(!b.effect[1].stage[3] && b.effect[3].stage[3]==1);
    b.trick_room=3;
    act(BATTLE_MOVE,0,3,0,false); move(0);
    CHECK(b.effect[1].stage[3]==1 && b.effect[3].stage[3]==1);
    b.mon[1].spe=b.mon[3].spe=100;
    act(BATTLE_MOVE,0,3,0,false); move(0);
    CHECK(b.effect[1].stage[3]==2 && b.effect[3].stage[3]==1);
    b.mon[0].ability=BD_STALWART;
    act(BATTLE_MOVE,0,3,0,false); move(0);
    CHECK(b.effect[1].stage[3]==2 && b.effect[3].stage[3]==2);
    subject=9;
    setup(BD_MAKE_IT_RAIN,BD_PAY_DAY);
    party_set_item(&party.slot[0],BAG_LUCK_INCENSE);
    start(false,false);
    b.mon[0].ability=BD_RUN_AWAY;
    b.mon[1].atk=1;
    move(0);
    CHECK(b.amulet_coin && b.money==35*5+48*2);
    b.mon[0].spe=999;
    b.mon[1].hp=1;
    move(0);
    CHECK(b.result==BATTLE_WON && b.money==2*(35*10+48*2));
}

static void friendship(void) {
    uint32_t saved=stream;
    sample=21; subject=1;
    setup(BD_SPLASH,BD_SPLASH);
    for (int i=1;i<6;i++) load(&party,BD_BULBASAUR,14,BD_SPLASH,0);
    for (int i=0;i<6;i++) party.slot[i].bytes[PM_HAPPINESS]=70;
    party.slot[1].bytes[PM_HAPPINESS]=100;
    party.slot[2].bytes[PM_HAPPINESS]=200;
    party.slot[3].bytes[PM_CAUGHT_BALL]=(BAG_LUXURY_BALL+1)&63;
    party_set_item(&party.slot[3],BAG_SOOTHE_BELL);
    party.slot[4].bytes[PM_FORM]|=PARTY_EGG;
    hp(&party,5,0);
    CHECK(battle_begin_trainer(&b,&enemy,false));
    b.trainer_class[0]=1; // Cissy
    drain();
    int expected[]={73,102,201,79,70,70};
    for (int i=0;i<6;i++) CHECK(party.slot[i].bytes[PM_HAPPINESS]==expected[i]);
    act(BATTLE_SWITCH,3,-1,0,false);
    CHECK(party.slot[3].bytes[PM_HAPPINESS]==79);
    CHECK(bag_add(&bag,BAG_X_ATTACK,2));
    b.mon[0].ability=BD_CONTRARY;
    b.effect[0].stage[0]=6;
    act(BATTLE_ITEM,3,-1,BAG_X_ATTACK,false);
    CHECK(party.slot[3].bytes[PM_HAPPINESS]==82 && b.effect[0].stage[0]==4);
    b.effect[0].stage[0]=-6;
    CHECK(!battle_can_target(&b,BATTLE_ITEM,3,-1,BAG_X_ATTACK,false));
    CHECK(bag_quantity(&bag,BAG_X_ATTACK)==1);
    for (subject=2;subject<=5;subject++) {
        setup(BD_SWIFT,BD_SPLASH);
        PartyMon *raw=party_at(&party,0);
        BattleMon m=snapshot(raw);
        m.exp=bd_xp(m.species,36)-1;
        party_write(raw,&m);
        raw->bytes[PM_HAPPINESS]=70;
        raw->bytes[PM_LOCATION]=12;
        enemy.slot[0].bytes[PM_LOCATION]=subject==2?5:12;
        hp(&enemy,0,1);
        start(subject!=5,false);
        b.level_cap=36;
        b.location=subject==2?12:subject==3?13:0;
        move(0);
        CHECK(b.result==BATTLE_WON && events(BE_LEVEL,0)==1);
        CHECK(raw->bytes[PM_HAPPINESS]==(subject==2 || subject==5?80:75));
    }
    setup(BD_SPLASH,BD_SWIFT);
    party.slot[0].bytes[PM_HAPPINESS]=180;
    party.slot[0].bytes[PM_CAUGHT_BALL]=(BAG_ROCKET_BALL+1)&63;
    hp(&party,0,1);
    start(false,false);
    move(0);
    CHECK(b.result==BATTLE_LOST && !party.slot[0].bytes[PM_HAPPINESS]);
    stream=saved;
}
static bool saw_move(int s,int id) {
    for (unsigned i=0;i<logged;i++)
        if (logbook[i].kind==BE_USED && logbook[i].side==s && logbook[i].move==id) return true;
    return false;
}
static void smart_trainers(void) {
    uint32_t saved=stream;
    sample=22; subject=1;
    reset();
    load(&party,BD_GASTLY,50,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,40,BD_SWIFT,0);
    extra_move(&enemy,0,1,BD_PSYCHIC_M);
    start(true,false);
    b.trainer_class[0]=1;
    move(0);
    CHECK(saw_move(1,BD_PSYCHIC_M) && !saw_move(1,BD_SWIFT));
    subject=2;
    setup(BD_SPLASH,BD_STOCKPILE);
    extra_move(&enemy,0,1,BD_SWALLOW);
    start(true,false);
    b.trainer_class[0]=1;
    move(0);
    CHECK(saw_move(1,BD_STOCKPILE) && b.effect[1].stockpile==1);
    b.mon[1].hp=1;
    move(0);
    CHECK(saw_move(1,BD_SWALLOW) && !b.effect[1].stockpile && b.mon[1].hp>1);
    subject=3;
    setup(BD_SPLASH,BD_SPIKES);
    for (int i=0;i<3;i++) load(&party,BD_NIDORAN_M,15,BD_SPLASH,0);
    extra_move(&enemy,0,1,BD_TACKLE);
    start(true,false);
    b.mon[1].atk=1;
    b.trainer_class[0]=1;
    move(0);
    CHECK(saw_move(1,BD_SPIKES) && b.team[0].spikes==1);
    // Redundant.Spikes tests the single layer already placed above.
    move(0);
    CHECK(saw_move(1,BD_TACKLE));
    stream=saved;
}
static void wild_events(void) {
    uint32_t saved=stream;
    sample=23;
    for (subject=0;subject<5;subject++) {
        reset();
        load(&party,BD_CHARMANDER,35,BD_SPLASH,0);
        load(&enemy,subject==3?BD_SNORLAX:BD_RAIKOU,48,BD_SPLASH,0);
        if (subject==2) enemy.slot[0].bytes[PM_STATUS]=4;
        start(subject==4,false);
        if (subject==1) b.mon[0].ability=BD_SHADOW_TAG;
        b.roaming=subject==3;
        move(0);
        bool leave=subject==0 || subject==3;
        CHECK(events(BE_FLED,1)==leave && (b.result==BATTLE_FLED)==leave);
    }
    int drops[2]={0};
    for (subject=0;subject<1024;subject++) {
        setup(BD_SWIFT,BD_SPLASH);
        hp(&enemy,0,1);
        start(false,false);
        if (subject&1) {
            CHECK(bag_add(&bag,BAG_MASTER_BALL,1));
            act(BATTLE_BALL,0,-1,BAG_MASTER_BALL,false);
            CHECK(b.result==BATTLE_CAUGHT);
        } else {
            move(0);
            CHECK(b.result==BATTLE_WON);
        }
        drops[subject&1]+=bag_quantity(&bag,bd_species(BD_SNORLAX)->drop);
    }
    for (int i=0;i<2;i++) CHECK(drops[i]>=25 && drops[i]<86);
    stream=saved;
}

static void status_items(void) {
    uint32_t saved=stream;
    sample=24;
    static const int ids[]={BAG_PEWTER_ARARE,BAG_SEVENTH_HEAVEN,BAG_PERSIM_BERRY,
        BAG_REPED_BERRY,BAG_LUM_BERRY,BAG_HEAL_POWDER,BAG_FULL_RESTORE,BAG_FULL_HEAL};
    for (unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++) {
        subject=ids[i];
        setup(BD_SPLASH,BD_SPLASH);
        party.slot[0].bytes[PM_HAPPINESS]=70;
        CHECK(bag_add(&bag,subject,1));
        start(false,false);
        CHECK(!battle_can_target(&b,BATTLE_ITEM,0,-1,subject,false));
        b.effect[0].embargo=3;
        CHECK(!battle_can_target(&b,BATTLE_ITEM,0,-1,subject,false));
        b.effect[0].confused=true;
        CHECK(battle_can_target(&b,BATTLE_ITEM,0,-1,subject,false)==
              (subject==BAG_PERSIM_BERRY || subject==BAG_REPED_BERRY));
        b.effect[0].embargo=0;
        act(BATTLE_ITEM,0,-1,subject,false);
        CHECK(!b.effect[0].confused && !bag_quantity(&bag,subject));
        CHECK(party.slot[0].bytes[PM_HAPPINESS]==(subject==BAG_HEAL_POWDER?65:70));
    }
    subject=1;
    setup(BD_SPLASH,BD_SPLASH);
    party.slot[0].bytes[PM_STATUS]=3;
    party.slot[0].bytes[PM_HAPPINESS]=70;
    CHECK(bag_add(&bag,BAG_HEAL_POWDER,1));
    start(false,false);
    b.effect[0].nightmare=b.effect[0].confused=true;
    act(BATTLE_ITEM,0,-1,BAG_HEAL_POWDER,false);
    CHECK(!b.effect[0].confused && !b.effect[0].nightmare && !b.mon[0].status);
    CHECK(party.slot[0].bytes[PM_HAPPINESS]==65);
    subject=2;
    setup(BD_SPLASH,BD_SWIFT);
    load(&party,BD_SNORLAX,60,BD_SWIFT,0);
    load(&party,BD_NIDORAN_M,34,BD_SWIFT,0);
    hp(&party,0,1);
    hp(&party,2,0);
    hp(&enemy,0,1);
    CHECK(bag_add(&bag,BAG_REVIVE,2));
    start(false,false);
    move(0);
    CHECK(b.phase==BATTLE_SWITCH_REQUIRED);
    act(BATTLE_SWITCH,1,-1,0,false);
    act(BATTLE_ITEM,0,-1,BAG_REVIVE,false);
    act(BATTLE_ITEM,2,-1,BAG_REVIVE,false);
    unsigned xp0=snapshot(&party.slot[0]).exp;
    unsigned xp2=snapshot(&party.slot[2]).exp;
    move(0);
    CHECK(b.result==BATTLE_WON && events(BE_XP,0)==2);
    CHECK(snapshot(&party.slot[0]).exp>xp0 && snapshot(&party.slot[2]).exp==xp2);
    stream=saved;
}

static void tournament_rewards(void) {
    uint32_t saved=stream;
    sample=25;
    for (subject=0;subject<2;subject++) {
        setup(BD_PAY_DAY,BD_SPLASH);
        load(&party,BD_GIMMIGHOUL,25,BD_SPLASH,0);
        party.slot[1].bytes[PM_PERSONALITY]=(party.slot[1].bytes[PM_PERSONALITY]&~0x60)|0x40;
        CHECK(snapshot(&party.slot[1]).ability==BD_COIN_COLLECTOR);
        party_set_item(&party.slot[0],BAG_ORAN_BERRY);
        hp(&party,0,1);
        hp(&enemy,0,1);
        CHECK(battle_begin_trainer(&b,&enemy,false));
        b.tournament=subject;
        drain();
        b.mon[0].ability=BD_NO_GUARD;
        move(0);
        CHECK(b.phase==BATTLE_DONE && b.result==BATTLE_WON && !b.overflow_count);
        if (subject) {
            CHECK(!b.coins && !b.money && !events(BE_XP,-1));
            CHECK(snapshot(&party.slot[0]).item==BAG_ORAN_BERRY);
        } else {
            CHECK(b.coins>=1 && b.coins<=50 && b.money==70 && events(BE_XP,-1));
            CHECK(!snapshot(&party.slot[0]).item);
        }
        CHECK(!bag_quantity(&bag,BAG_ORAN_BERRY));
    }
    stream=saved;
}

#include "battle_parity.inc"
#include "battle_handlers.inc"
#include "battle_impacts.inc"

// engine/battle/move_effects/uproar.asm and doubles_field_songs.asm.
// A song can change a slower battler's action in this very turn. Compare
// the order of the emitted events too, including the saved party status.
static void turn_fixture(int attack,int reply,bool pair) {
    setup(attack,reply);
    extra_move(&party,0,1,BD_SPLASH);
    if (pair) {
        load(&party,BD_SQUIRTLE,35,BD_SPLASH,0);
        load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    }
    start(true,pair);
    for (int s=0;s<(pair?4:2);s++) {
        b.mon[s].ability=BD_NO_ABILITY;
        b.mon[s].spe=180-20*s;
    }
}

static void song_turns(void) {
    uint32_t saved=stream;
    sample=80;
    for (subject=0;subject<4;subject++) {
        int singer=subject&1,listener=singer^1;
        bool listener_first=subject>=2;
        turn_fixture(singer?BD_SPLASH:BD_UPROAR,singer?BD_UPROAR:BD_SPLASH,false);
        b.mon[singer].spa=15;
        b.mon[singer].spe=listener_first?50:240;
        b.mon[listener].status=4;
        b.effect[listener].nightmare=true;
        move(0);
        CHECK(events(BE_BLOCKED,listener)==(unsigned)listener_first);
        CHECK(events(BE_CURED,listener)==1 && !b.mon[listener].status && !b.effect[listener].nightmare);
        CHECK(!events(BE_RESIDUAL,listener) && events(BE_DAMAGE,listener)==1);
        unsigned i=0;
        while (i<logged && logbook[i].kind!=BE_DAMAGE && logbook[i].kind!=BE_CURED) i++;
        CHECK(i<logged && logbook[i].kind==BE_CURED);
        CHECK(b.effect[singer].uproar==2);
    }
    // Uproar lasts exactly three attacks, consumes PP once, and ends
    // before the slower target tries to Rest on the third turn.
    subject=4;
    turn_fixture(BD_UPROAR,BD_REST,false);
    int cost=bd_move(BD_UPROAR)->pp-1;
    for (int turn=1;turn<=3;turn++) {
        move(0);
        CHECK(saw_move(0,BD_UPROAR) && saw_move(1,BD_REST));
        CHECK(b.mon[0].pp[0]==cost && b.effect[0].uproar==3-turn && !b.effect[0].confused);
        CHECK(battle_can_choose(&b,BATTLE_MOVE,1)==(turn==3));
        CHECK(b.mon[1].status==(turn==3?3:0));
    }
    // Soundproof and Cacophony prevent both the attack and the wake.
    // A blocked first attempt or continuation must not lock in a retry.
    for (subject=5;subject<9;subject++) {
        turn_fixture(BD_UPROAR,subject==7?BD_PROTECT:BD_SPLASH,false);
        if (subject!=7) {
            move(0);
            CHECK(b.effect[0].uproar==2);
            b.mon[1].status=4;
            if (subject==5) b.mon[1].ability=BD_SOUNDPROOF;
            if (subject==6) b.mon[1].ability=BD_CACOPHONY;
            if (subject==8) b.effect[1].type[0]=b.effect[1].type[1]=BD_GHOST;
        }
        move(0);
        CHECK(!events(BE_DAMAGE,1) && !b.effect[0].uproar && !b.effect[0].confused);
        if (subject!=7) CHECK(!events(BE_CURED,-1) && b.mon[1].status==3);
        CHECK(battle_can_choose(&b,BATTLE_MOVE,1));
    }
    for (subject=9;subject<12;subject++) {
        turn_fixture(BD_UPROAR,BD_SPLASH,true);
        for (int i=1;i<4;i++) b.mon[i].status=4;
        b.mon[2].ability=subject==9?BD_NO_ABILITY:subject==10?BD_CACOPHONY:BD_SOUNDPROOF;
        move(0);move(0);
        CHECK(events(BE_CURED,-1)==(subject==9?3u:2u));
        CHECK(!b.mon[1].status && !b.mon[3].status);
        CHECK(b.mon[2].status==(subject==9?0:3));
        CHECK(saw_move(2,BD_SPLASH)==(subject==9));
    }

    // Each Perish Song recipient gets its own ability check. Good as
    // Gold protects other slots, including the singer's own partner.
    for (subject=12;subject<15;subject++) {
        bool pair=subject!=12;
        turn_fixture(BD_PERISH_SONG,BD_SPLASH,pair);
        b.mon[0].ability=BD_GOOD_AS_GOLD;
        b.mon[1].ability=subject==14?BD_SOUNDPROOF:BD_GOOD_AS_GOLD;
        if (pair) {
            b.mon[2].ability=subject==14?BD_CACOPHONY:BD_GOOD_AS_GOLD;
            b.mon[3].ability=BD_NO_ABILITY;
        }
        move(0);
        if (pair) move(0);
        CHECK(b.effect[0].perish==3 && !b.effect[1].perish);
        if (pair) CHECK(!b.effect[2].perish && b.effect[3].perish==3);
    }
    stream=saved;
}

static void sleep_turns(void) {
    uint32_t saved=stream;
    sample=81;
    // DoYawn checks Substitute and Safeguard on application. The pending
    // sleep checks current terrain and abilities, but not a new shield.
    for (subject=0;subject<8;subject++) {
        turn_fixture(BD_YAWN,BD_SPLASH,false);
        if (subject==0) b.team[1].safeguard=3;
        if (subject==1) b.effect[1].substitute=20;
        move(0);
        CHECK(!b.mon[1].status && b.effect[1].yawn==(subject>=2));
        if (subject==2) b.team[1].safeguard=3;
        if (subject==3) b.effect[1].substitute=20;
        if (subject==4) b.mon[1].ability=BD_VITAL_SPIRIT;
        if (subject==5) b.terrain=BT_MISTY;
        if (subject==6 || subject==7) b.terrain=BT_ELECTRIC;
        if (subject==7) b.mon[1].ability=BD_LEVITATE;
        move(1);
        bool asleep=subject==2 || subject==3 || subject==7;
        CHECK(!b.effect[1].yawn && !!(b.mon[1].status&BS_SLEEP)==asleep);
        CHECK(events(BE_STATUS,1)==(unsigned)asleep);
    }
    // StartRampageOrUproar never locks a sleeping caller into a rampage.
    // Uproar itself is excluded from the Sleep Talk pool.
    static const int calls[]={BD_THRASH,BD_PETAL_DANCE,BD_OUTRAGE,BD_UPROAR};
    for (unsigned i=0;i<sizeof(calls)/sizeof(*calls);i++) {
        subject=calls[i];
        setup(BD_SLEEP_TALK,BD_SPLASH);
        extra_move(&party,0,1,subject);
        party.slot[0].bytes[PM_STATUS]=4;
        start(true,false);
        b.mon[0].ability=BD_NO_GUARD;
        move(0);
        CHECK(saw_move(0,subject)==(subject!=BD_UPROAR));
        CHECK(!b.effect[0].rampage && !b.effect[0].uproar && !b.effect[0].confused);
        CHECK(b.mon[0].status==3 && b.mon[0].pp[1]==bd_move(subject)->pp);
        CHECK(battle_can_choose(&b,BATTLE_MOVE,1));
    }
    stream=saved;
}

static void lock_on_turns(void) {
    uint32_t saved=stream;
    sample=82;
    // CheckHit.LockOn spends the mark even when a digging attack misses
    // a flying target. A self-directed action never checks the target.
    static const struct {int attack,charge;bool lands;} cases[]={
        {BD_EARTHQUAKE,BD_FLY,false}, {BD_MAGNITUDE,BD_BOUNCE,false},
        {BD_TACKLE,BD_FLY,true}, {BD_TACKLE,BD_DIG,true},
        {BD_SURF,BD_DIVE,true}, {BD_SWIFT,BD_PHANTOM_FORCE,true}
    };
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        subject=cases[i].attack;
        setup(i%2?BD_LOCK_ON:BD_MIND_READER,BD_SPLASH);
        extra_move(&party,0,1,BD_SPLASH);
        extra_move(&party,0,2,subject);
        start(true,false);
        b.mon[0].ability=b.mon[1].ability=BD_NO_ABILITY;
        b.mon[0].spe=50;
        b.mon[1].spe=190;
        move(0);
        CHECK(b.effect[0].lock_on && b.effect[0].lock_target==1);
        move(1);
        CHECK(b.effect[0].lock_on);
        b.mon[1].move[0]=cases[i].charge;
        b.mon[1].pp[0]=bd_move(cases[i].charge)->pp;
        b.weather=BW_SAND;
        b.weather_turns=3;
        move(2);
        CHECK(b.effect[1].charging && !b.effect[0].lock_on);
        CHECK((dealt(1)>0)==cases[i].lands);
        CHECK(events(BE_MISS,0)==(unsigned)!cases[i].lands);
        bool hidden=cases[i].charge==BD_DIG || cases[i].charge==BD_DIVE;
        CHECK(events(BE_RESIDUAL,1)==(unsigned)!hidden);
    }
    // An attack on the unmarked enemy in doubles leaves the link intact.
    subject=BD_LOCK_ON;
    setup(subject,BD_SPLASH);
    extra_move(&party,0,1,BD_TACKLE);
    load(&party,BD_SQUIRTLE,35,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    start(true,true);
    act(BATTLE_MOVE,0,3,0,false);move(0);
    CHECK(b.effect[0].lock_on && b.effect[0].lock_target==3);
    act(BATTLE_MOVE,1,1,0,false);move(0);
    CHECK(dealt(1)>0 && b.effect[0].lock_on && b.effect[0].lock_target==3);
    act(BATTLE_MOVE,1,3,0,false);move(0);
    CHECK(dealt(3)>0 && !b.effect[0].lock_on);
    stream=saved;
}

static void command_order(void) {
    uint32_t saved=stream;
    sample=83;
    // Each ability changes a 100:145 race only under the matching condition.
    static const struct {int ability,weather,terrain,status;} races[]={
        {BD_CHLOROPHYLL,BW_SUN,0,0}, {BD_SWIFT_SWIM,BW_RAIN,0,0},
        {BD_SLUSH_RUSH,BW_HAIL,0,0}, {BD_SLUSH_RUSH,BW_SNOW,0,0},
        {BD_SAND_RUSH,BW_SAND,0,0}, {BD_SURGE_SURFER,0,BT_ELECTRIC,0},
        {BD_QUICK_FEET,0,0,BS_POISON}
    };
    for (unsigned i=0;i<sizeof(races)/sizeof(*races);i++) {
        subject=races[i].ability;
        turn_fixture(BD_SPLASH,BD_SPLASH,false);
        b.mon[0].spe=100;
        b.mon[1].spe=145;
        b.mon[0].ability=subject;
        move(0);
        CHECK(first_move_side()==1);
        b.weather=races[i].weather;
        b.weather_turns=3;
        b.terrain=races[i].terrain;
        b.mon[0].status=races[i].status;
        move(0);
        CHECK(first_move_side()==0);
        b.trick_room=3;
        move(0);
        CHECK(first_move_side()==1);
    }
    // Prankster moves Splash into Quick Attack's bracket. Trick Room
    // reverses the tie in brackets but never crosses their boundary.
    subject=BD_PRANKSTER;
    turn_fixture(BD_SPLASH,BD_QUICK_ATTACK,false);
    b.mon[1].atk=10;
    b.mon[0].ability=BD_PRANKSTER;
    move(0);
    CHECK(first_move_side()==0);
    b.trick_room=3;
    move(0);
    CHECK(first_move_side()==1);
    b.mon[0].ability=BD_NO_ABILITY;
    b.mon[0].spe=10;
    move(0);
    CHECK(first_move_side()==1);
    stream=saved;
}

// Compare the actual turn loop with the direct cartridge cases in
// battle_held.inc, including the item slot that reaches the party.
static void passive_items(void) {
    uint32_t saved=stream;
    sample=84;
    static const struct {int item,ability,hp,end,kept;} recovery[]={
        {BAG_ORAN_BERRY,BD_ILLUMINATE,50,60,0},
        {BAG_SITRUS_BERRY,BD_ILLUMINATE,50,80,0},
        {BAG_SITRUS_BERRY,BD_ILLUMINATE,51,51,1},
        {BAG_FIGY_BERRY,BD_ILLUMINATE,25,75,0},
        {BAG_FIGY_BERRY,BD_ILLUMINATE,26,26,1},
        {BAG_FIGY_BERRY,BD_GLUTTONY,50,100,0},
        {BAG_FIGY_BERRY,BD_RIPEN,25,101,0},
        {BAG_BERRY_JUICE,BD_ILLUMINATE,50,70,0},
        {BAG_LEFTOVERS,BD_ILLUMINATE,25,25,1},
        {BAG_BLACK_SLUDGE,BD_ILLUMINATE,25,25,1}
    };
    for (int s=0;s<2;s++) for (unsigned i=0;i<sizeof(recovery)/sizeof(*recovery);i++) {
        subject=recovery[i].item;
        turn_fixture(BD_SPLASH,BD_SPLASH,false);
        b.mon[s].item=subject;
        b.mon[s].ability=recovery[i].ability;
        b.mon[s].max_hp=101;
        b.mon[s].hp=recovery[i].hp;
        party_write(s?&enemy.slot[0]:&party.slot[0],&b.mon[s]);
        b.effect[s].heal_block=3;
        b.effect[s].type[1]=BD_POISON;
        move(0);
        CHECK(b.effect[s].heal_block==2 && b.mon[s].hp==recovery[i].end);
        CHECK(events(BE_HEAL,s)==!recovery[i].kept);
        CHECK(b.mon[s].item==(recovery[i].kept?subject:0));
        CHECK(b.lost_item[s][0]==(recovery[i].kept?0:subject));
    }
    // HalveBC floors activation thresholds to one. A full-health
    // Shedinja consumes its Oran without gaining or displaying extra HP.
    static const int single_hp[]={BAG_ORAN_BERRY,BAG_LIECHI_BERRY,BAG_CUSTAP_BERRY};
    for (unsigned i=0;i<sizeof(single_hp)/sizeof(*single_hp);i++) {
        subject=single_hp[i];
        reset();
        load(&party,BD_SHEDINJA,35,BD_SPLASH,subject);
        load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
        start(true,false);
        b.mon[0].spe=20;
        b.mon[1].spe=120;
        move(0);
        CHECK(b.mon[0].max_hp==1 && b.mon[0].hp==1 && !events(BE_HEAL,0));
        CHECK(!b.mon[0].item && b.lost_item[0][0]==subject);
        CHECK(b.effect[0].stage[0]==(subject==BAG_LIECHI_BERRY));
        CHECK(first_move_side()==(subject==BAG_CUSTAP_BERRY?0:1));
    }
    // A berry delivered by Fling uses ApplyExternalBerry instead and
    // must still respect Heal Block.
    subject=BD_FLING;
    for (int block=0;block<=1;block++) {
        turn_fixture(BD_FLING,BD_SPLASH,false);
        b.mon[0].item=BAG_ORAN_BERRY;
        b.effect[1].heal_block=3*block;
        move(0);
        CHECK(!b.mon[0].item && events(BE_DAMAGE,1)==1);
        CHECK(events(BE_HEAL,1)==!block);
    }
    // All-zero random bytes always select Attack. A capped roll keeps
    // Starf, and a later roll can consume it when the cap is gone.
    subject=BAG_STARF_BERRY;
    turn_fixture(BD_SPLASH,BD_SPLASH,false);
    b.rng=0;
    b.mon[0].hp=1;
    b.mon[0].item=subject;
    b.effect[0].stage[0]=6;
    move(0);
    CHECK(b.mon[0].item==subject && !b.lost_item[0][0]);
    b.effect[0].stage[0]=0;
    move(0);
    CHECK(!b.mon[0].item && b.lost_item[0][0]==subject && b.effect[0].stage[0]==2);
    // Leppa activates as the last PP is spent. The restored PP and
    // the consumed item must survive writing the active party member.
    subject=BAG_LEPPA_BERRY;
    turn_fixture(BD_SPLASH,BD_SPLASH,false);
    b.mon[0].item=subject;
    b.mon[0].ability=BD_RIPEN;
    b.mon[0].pp[0]=1;
    move(0);
    BattleMon durable=snapshot(&party.slot[0]);
    CHECK(!durable.item && durable.pp[0]==20 && b.mon[0].pp[0]==20);
    stream=saved;
}

int main(int argc,char **argv) {
    setbuf(stdout,NULL);
    parity();
    handlers();
    impact_turns();
    song_turns();
    sleep_turns();
    lock_on_turns();
    command_order();
    passive_items();
    puts("Checked held recovery, Heal Block, Starf rolls and PP consumption");
    puts("Checked field songs, delayed sleep, Sleep Talk, Lock-On and move order");
    tournament_rewards();
    status_items();
    friendship();
    smart_trainers();
    wild_events();
    advanced_abilities();
    recovery();
    held_interactions();
    eevium();
    wild_boss();
    map_effects();
    catch_and_boxes();
    item_actions();
    switching_and_hazards();
    timers();
    gains();
    doubles_commands();
    tournament();
    mega();
    energy();
    move_sweep();
    species_sweep();
    held_sweep();
    random_teams(argc>1?(unsigned)atoi(argv[1]):512);
#ifdef BATTLE_TEST_TRAINERS
    campaign();
#endif
    printf("%u battle events, %u turns, %u damage, sizeof(Battle)=%zu\n",
           checks,turns,total_damage,sizeof(Battle));
}
