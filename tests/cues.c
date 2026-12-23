// Cue timing belongs to the animation clock. Check the emitted order
// under both normal cadence and skipped frames, independent of the mixer.
#include "adventure.h"
#include <assert.h>
#include <stdio.h>

static Pack pack;
static Duel scene(BattleEvent e) {
    Duel d={.pack=&pack,.duration=7,.battle={.phase=BATTLE_EVENT,.event=e}};
    d.battle.mon[0].species=BD_CHARMANDER;
    d.battle.mon[1].species=BD_RATTATA;
    d.start[e.side]=e.critical?.51f:.37f;
    return d;
}

enum { ROAR=256 };
static void sequence(Duel d,float dt,const int *wanted) {
    while(d.elapsed<4) {
        duel_update(&d,(MenuInput){0},dt);
        if(d.sfx) {
            assert(*wanted==d.sfx);
            wanted++;
        }
        if(d.cry) {
            assert(*wanted==ROAR+d.cry);
            wanted++;
        }
    }
    assert(!*wanted);
}

#define EXPECT(event,...) sequence(scene((BattleEvent){.kind=event}),dt,(int[]){__VA_ARGS__,0})
static void play(float dt) {
    const int factors[]={5,10,20};
    const int sounds[]={SFX_NOT_VERY_EFFECTIVE,SFX_DAMAGE,SFX_SUPER_EFFECTIVE};
    for(int i=0;i<3;i++) for(int side=0;side<2;side++) for(int crit=0;crit<2;crit++) {
        BattleEvent e={.kind=BE_DAMAGE,.side=side,.detail=factors[i],.critical=crit,.amount=1};
        sequence(scene(e),dt,(int[]){sounds[i],0});
        e.amount=0;
        sequence(scene(e),dt,(int[]){0});
    }
    EXPECT(BE_FLED,SFX_RUN);
    sequence(scene((BattleEvent){.kind=BE_FLED,.move=1}),dt,(int[]){0});
    EXPECT(BE_FAINT,SFX_KINESIS,SFX_FAINT);
    EXPECT(BE_RECALL,SFX_BALL_POOF);
    EXPECT(BE_APPEARED,ROAR+BD_RATTATA);
    EXPECT(BE_THROW,SFX_THROW_BALL,SFX_BALL_POOF,SFX_CHANGE_DEX_MODE,SFX_BALL_BOUNCE);
    Duel special=scene((BattleEvent){.kind=BE_THROW});
    special.battle.critical_capture=true;
    sequence(special,dt,(int[]){SFX_RAZOR_WIND,SFX_THROW_BALL,SFX_BALL_POOF,SFX_CHANGE_DEX_MODE,SFX_BALL_BOUNCE,0});
    EXPECT(BE_SHAKE,SFX_BALL_WOBBLE);
    EXPECT(BE_CAUGHT,SFX_CAUGHT_MON);
    for(int i=0;i<2;i++) {
        Duel d=scene((BattleEvent){.kind=BE_SEND});
        d.sent=i;
        sequence(d,dt,(int[]){SFX_THROW_BALL,SFX_BALL_POOF,ROAR+BD_CHARMANDER,0});
    }
    Duel incoming=scene((BattleEvent){.kind=BE_SEND,.side=1});
    incoming.trainer=trainer_at(TRAINER_BLUE);
    incoming.incoming=true;
    sequence(incoming,dt,(int[]){SFX_THROW_BALL,SFX_BALL_POOF,ROAR+BD_RATTATA,0});
    Duel d=scene((BattleEvent){0});
    d.battle.phase=BATTLE_CHOICE;
    duel_update(&d,(MenuInput){.back=true},dt);
    assert(d.sfx==SFX_READ_TEXT_2 && d.command==CMD_RUN);
    duel_update(&d,(MenuInput){0},dt);
    assert(!d.sfx);
}

static void fruit(bool full) {
    Adventure a;
    Game g;
    start_game(&g);
    adventure_init(&a,&g,42);
    adventure_quick(&a,&g);
    int i=0;
    while(i<spot_count && spots[i].type!=BERRY)i++;
    assert(i<spot_count);
    int before=0;
    if(full) {
        // A full stack alone still leaves room for a new stack.
        while(bag_add(&a.bag,BAG_ORAN_BERRY,BAG_STACK_MAX))before+=BAG_STACK_MAX;
        assert(before>0);
    }
    g.dialog=i;
    g.gathering=true;
    g.reach=GRASP_TIME-.08f;
    int count=0;
    for(int step=0;step<24;step++) {
        adventure_update(&a,&g,(Controls){0},1.f/30);
        assert(g.sound!=GOT && g.sfx!=SFX_ITEM);
        if(g.sfx==SFX_BERRY_FANFARE) {
            assert(g.reach>=GRASP_TIME && collected(&g,i));
            count++;
        }
    }
    assert(count==!full && collected(&g,i)==!full);
    assert(bag_quantity(&a.bag,BAG_ORAN_BERRY)==(full?before:1));
}

int main(void) {
    fruit(false);
    fruit(true);
    play(1.f/60);
    play(1.f/30);
    play(.077f);
    play(.125f);
    puts("Battle cue order and damage sounds verified at four frame rates");
    return 0;
}
