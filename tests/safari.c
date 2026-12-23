// Public turn loop, no renderer overrides and no ordinary player lead.
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Battle b;
static Party party;
static Bag bag;
static unsigned rng(uint32_t *seed) {
    uint32_t x=*seed;
    x^=x<<13;x^=x>>17;x^=x<<5;
    *seed=x;
    return x>>16;
}
static void begin(unsigned id,int balls,unsigned seed) {
    PartyMon wild;
    assert(party_generate(&wild,id,35,510));
    battle_init(&b,&party,&bag,seed);
    assert(battle_begin_safari(&b,&wild,balls));
    assert(b.phase==BATTLE_EVENT && b.event.kind==BE_APPEARED && b.safari.active);
    assert(b.index[0]==BATTLE_NO_SLOT && !b.participants && !b.trainer && !b.doubles);
    assert(battle_advance(&b));
    if(balls)assert(b.phase==BATTLE_CHOICE && !b.event.kind);
}
static void drain(void) {
    int n=0;
    while(b.phase==BATTLE_EVENT) {
        assert(++n<10);
        char top[36],bottom[36];
        battle_text(&b,top,bottom);
        assert(*top || *bottom);
        assert(b.event.kind!=BE_SEND && b.event.kind!=BE_XP && b.event.kind!=BE_USED);
        assert(battle_advance(&b));
    }
    assert(b.phase==BATTLE_DONE || b.phase==BATTLE_CHOICE);
}
static void all_species(bool rows) {
    int serial=0;
    for(int id=1;id<=BD_NUM_POKEMON;id++)for(int i=0;i<9;i++) {
        int mode=i%3;
        unsigned seed=id*30527+i*5193;
        begin(id,30,seed);
        assert(!battle_can_choose(&b,BATTLE_MOVE,0));
        assert(!battle_can_choose(&b,BATTLE_SWITCH,0));
        assert(!battle_can_target(&b,BATTLE_BALL,0,-1,BAG_MASTER_BALL,false));
        assert(!battle_can_mega(&b,0));
        unsigned rate=bd_species(id)->catch_rate;
        unsigned initial=b.safari.factor,escape=b.safari.escape;
        assert(initial==rate*4/51 && escape>=2 && escape<=9);
        unsigned factor=(id*7+i*17)%21;
        unsigned eating=i/3==1?1+id%5:0,angry=i/3==2?1+id%5:0;
        b.safari.factor=factor;
        b.safari.eating=eating;
        b.safari.angry=angry;
        uint32_t state=b.rng;
        unsigned foe=rng(&state)*100>>16,delay=rng(&state)*5>>16;
        BattleAction action=mode==0?BATTLE_BALL:mode==1?BATTLE_BAIT:BATTLE_ROCK;
        assert(battle_choose(&b,action,0));
        assert(b.event.kind==(mode?BE_SAFARI_TOSS:BE_THROW));
        bool flee=b.safari.flee;
        unsigned chance=angry?2*escape:eating?(escape<4?1:escape/4):escape;
        assert(flee==(foe<chance*5));
        assert(b.safari.balls==(mode?30:29));
        if(mode) {
            assert(b.rng==state && b.safari.angry<=6 && b.safari.eating<=6);
            assert(mode==1?!b.safari.angry:!b.safari.eating);
        }
        // Compare the immediate result and then the first waiting turn.
        // A Ball can end the encounter, so compare mood advancement only
        // when this was a prop toss with no flee decision.
        unsigned catch_now=b.safari.factor,food=b.safari.eating,rage=b.safari.angry;
        if(mode && !flee) {
            assert(battle_advance(&b) && b.event.kind==BE_EFFECT);
            assert(b.safari.eating==(food?food-1:0));
            assert(b.safari.angry==(rage?rage-1:0));
        }
        if(rows)printf("%d %d %u %u %u %u %d %u %u | %u %u %d %u %u %u %u %u %u\n",
            serial,id,rate,factor,eating,angry,mode,foe,delay,
            initial,escape,flee,catch_now,food,rage,b.safari.factor,b.safari.eating,b.safari.angry);
        serial++;
    }
}
static void mood_expiry(void) {
    begin(BD_RATTATA,30,25555);
    assert(b.safari.escape==2);
    b.safari.factor=1;
    b.safari.angry=1;
    // Force a non-fleeing, zero-shake failure. Expiring anger resets
    // the catch factor. Bait expiry leaves its lower factor in place.
    const int base=bd_species(BD_RATTATA)->catch_rate*4/51;
    for(int i=0;i<2;i++) {
        b.safari.eating=i;b.safari.angry=1-i;b.safari.factor=0;
        b.rng=15555;
        assert(battle_choose(&b,BATTLE_BALL,0));
        assert(!b.safari.flee && !b.critical_capture);
        assert(battle_advance(&b) && b.event.kind==BE_BREAK_FREE);
        assert(battle_advance(&b) && b.event.kind==BE_EFFECT);
        assert(!strcmp(b.event.message,"is watching carefully!"));
        assert(b.safari.factor==(i?0:base));
        drain();
    }
    uint32_t state=b.rng;
    assert(battle_choose(&b,BATTLE_RUN,0));
    assert(b.rng==state && b.event.kind==BE_FLED && b.event.side==0);
    drain();
    assert(b.result==BATTLE_FLED && b.phase==BATTLE_DONE);
}
static void captures(void) {
    // No Bag or party bonuses. Never issue a fourth shake or award XP.
    PartyMon lead;
    assert(party_generate(&lead,BD_CHARMANDER,5,493));
    assert(bag_add(&bag,BAG_SAFARI_BALL,4));
    unsigned caught=0,fled=0,discarded=0,full=0;
    for(int i=1;i<=1200;i++) {
        party=(Party){0};
        for(int k=0;k<(i%2?1:6);k++)assert(party_add(&party,&lead));
        begin(BD_RATTATA,1,35197u*i);
        b.allow_box=true;
        b.caught_count=552;
        assert(battle_choose(&b,BATTLE_BALL,0) && b.event.item==BAG_SAFARI_BALL);
        assert(b.safari.balls==0 && !b.critical_capture);
        int shakes=0;
        while(battle_advance(&b) && b.event.kind==BE_SHAKE)
            assert(++shakes==b.event.amount && shakes<=3);
        if(b.event.kind==BE_CAUGHT) {
            assert(shakes==3 && b.result==BATTLE_CAUGHT && b.boxed==!(i%2));
            const PartyMon *m=b.boxed?&b.wild:party_peek(&party,1);
            assert(party_species(m)==BD_RATTATA);
            assert((m->bytes[PM_CAUGHT_BALL]&63)==((BAG_SAFARI_BALL+1)&63));
            caught++;full+=b.boxed;
        } else {
            assert(b.event.kind==BE_BREAK_FREE && b.event.amount==shakes);
            assert(battle_advance(&b) && b.event.kind==BE_FIELD);
            assert(b.result==BATTLE_FLED);fled++;
            if(b.safari.flee)discarded++;
        }
        drain();
        assert(b.phase==BATTLE_DONE && !memcmp(&party.slot[0],&lead,sizeof(lead)));
        assert(!b.money && bag_quantity(&bag,BAG_SAFARI_BALL)==4);
    }
    assert(caught && full && fled && discarded);
    // Both storage destinations full. The failed attempt leaves the
    // player at the menu and the opponent receives no turn.
    assert(party.count==6);
    begin(BD_CHANSEY,5,1);
    assert(battle_choose(&b,BATTLE_BALL,0) && b.event.kind==BE_FIELD);
    drain();
    assert(b.phase==BATTLE_CHOICE && b.safari.balls==5 && !b.turn);
    assert(battle_choose(&b,BATTLE_ROCK,0));
    assert(b.safari.flee && b.event.kind==BE_SAFARI_TOSS);
    assert(battle_advance(&b) && b.event.kind==BE_FLED && b.event.side==1);
    drain();
    begin(BD_TAUROS,0,1);
    assert(b.event.kind==BE_FIELD);drain();
    assert(b.phase==BATTLE_DONE && b.result==BATTLE_FLED);
}
int main(int argc,char **argv) {
    bool rows=argc==2 && !strcmp(argv[1],"--rows");
    assert(argc==1 || rows);
    all_species(rows);
    if(rows)return 0;
    mood_expiry();captures();
    puts("Safari passed 4968 factor and mood cases and 1200 last-Ball turns, storage, flee and cancellation.");
}
