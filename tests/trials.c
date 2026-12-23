// Run the gallery on the field controls. The perfect run uses only
// measured screen positions, digital directions and discrete A presses.
#include "adventure.h"
#include "trials.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Adventure a;
static Game g;
static Trials *const t=&a.trials;
static const MenuInput go={.ok=true},back={.back=true},end={.start=true},idle={0};

static void input(int x,int y,MenuInput k,float seconds) {
    Controls c={.right=x*.5f,.up=-y*.5f,.digital=true};
    g.sfx=SFX_NONE;
    assert(trials_update(&a,&g,c,k,seconds));
}
static void frame(int x,int y,MenuInput k) { input(x,y,k,1.f/60); }
static void skip(int n) { while(n-->0) frame(0,0,idle); }
static void init(void) {
    memset(&a,0,sizeof(a));
    a.mode=PLAY_ROOM;
    g.cue=MUSIC_MIKAN_ISLAND;
    bag_init(&a.bag);
    trials_open(&a,&g);
    assert(t->active && t->phase==TRIAL_GUIDE && g.cue==MUSIC_BUENAS_PASSWORD);
}

static void controls(void) {
    init(); frame(0,0,back);
    assert(!t->active && !t->best && g.cue==MUSIC_MIKAN_ISLAND);
    assert(!trials_update(&a,&g,(Controls){0},idle,1.f/60));
    init();frame(0,0,go);
    assert(t->phase==TRIAL_COUNT && g.sfx==SFX_STOP_SLOT && t->timer==192);
    frame(-1,-1,go); assert(t->aim.x==78 && t->aim.y==70 && t->shots==15);
    for(int i=0;i<3;i++)frame(-1,-1,idle);
    assert(t->aim.x==71 && t->aim.y==63);
    for(int i=0;i<44;i++)frame(-1,-1,idle);
    assert(t->aim.x==8 && t->aim.y==8 && t->timer==144 && g.sfx==SFX_STOP_SLOT);
    skip(96); assert(t->timer==48 && g.sfx==SFX_PECK);
    skip(48); assert(t->phase==TRIAL_PLAY && t->target[0].y==88);
    frame(0,0,go);assert(t->shots==14 && !t->hits && t->cooldown==14);
    skip(13);frame(0,0,go); assert(!t->cooldown && t->shots==14);
    frame(0,0,go); assert(t->shots==13);
    frame(0,0,end); assert(t->phase==TRIAL_RESULTS);
    frame(0,0,back); assert(t->active);
    skip(30);frame(0,0,go);assert(t->phase==TRIAL_COUNT && t->shots==15);
    frame(0,0,end);skip(30);frame(0,0,back);assert(!t->active);
    assert(!bag_quantity(&a.bag,BAG_MEDAL_CASE));
}
static void sight(void) {
    init();frame(0,0,go);skip(192);
    for(int i=0;i<4;i++)frame(-1,0,idle);
    assert(t->target[0].y==82 && !t->grip);
    frame(-1,0,idle);
    assert(t->target[0].y==80 && t->grip==8 && t->lock==1);
    frame(-1,0,idle);assert(t->grip==7 && t->aim.x==65);
    frame(1,0,idle);assert(!t->grip && t->lock==1);
    frame(0,0,go);assert(t->hits==1 && !t->lock && g.sfx==SFX_CAN_TAP);
    while(t->frame<41)skip(1);
    assert(t->target[1].x==0 && t->target[1].y==35);
    while(t->frame<121)skip(1);
    assert(t->target[1].x==80 && t->target[1].y==16);
    while(t->phase==TRIAL_PLAY && t->wave==0)skip(1);
    assert(t->wave==1 && t->target[0].x==128);
    while(t->frame<145)skip(1);
    assert(t->target[1].x==55 && t->target[1].y==24);
}

static void gallery(int ticks,bool shoot) {
    init();
    frame(0,0,go);
    int cans=0,plates=0,steps=0,round=-1;
    bool pressed=false;
    while(t->phase!=TRIAL_RESULTS) {
        int x=0,y=0;
        bool fire=false;
        assert((steps+=ticks)<6800);
        if(t->round!=round) {
            assert(t->phase==TRIAL_COUNT && t->shots==15+5*t->round);
            if(shoot)assert(t->hits==(t->round==0?0:t->round==1?10:25));
            round=t->round;
        }
        if(t->phase==TRIAL_PLAY && shoot) {
            // Take the first visible target. The can comes first only
            // while it rises, to leave room for both same-side plates.
            for(int i=0;i<3;i++) {
                TrialPoint p=t->target[i];
                if(!p.y || p.y>80)continue;
                int dx=p.x-t->aim.x,dy=p.y-t->aim.y;
                x=(dx>2)-(dx< -2);
                y=(dy>2)-(dy< -2);
                fire=!pressed && !t->cooldown && abs(dx)<=6 && abs(dy)<=6;
                break;
            }
        }
        input(x,y,fire?go:idle,ticks*(1.f/60));
        pressed=fire;
        if(g.sfx==SFX_CAN_TAP)cans++;
        if(g.sfx==SFX_PLATE_CRASH)plates++;
    }
    printf("%d Hz: %d cans, %d plates, %d hits, %d ticks\n",60/ticks,cans,plates,t->hits,steps);
    assert(round==2 && t->hits==(shoot?45:0) && t->hits==t->best);
    if(!shoot)return;
    assert(cans==19 && plates==26 && g.cue==MUSIC_MEDAL_NONE+4);
    assert(bag_quantity(&a.bag,BAG_MEDAL_CASE)==1 && !a.party.count);
    skip(TRIAL_FLASH+TRIAL_EVOLVE-2);frame(0,0,go);assert(t->phase==TRIAL_RESULTS);
    skip(2);frame(0,0,go);assert(t->phase==TRIAL_COUNT && t->round==0 && !t->hits);
    frame(0,0,end);skip(30);frame(0,0,back);
    assert(!t->active && t->best==45 && bag_quantity(&a.bag,BAG_MEDAL_CASE)==1);
}
static void medals(void) {
    init();
    int edges[]={20,30,40,45};
    for(int i=0;i<4;i++) {
        assert(trials_medal(edges[i]-1)==i && trials_medal(edges[i])==i+1);
        trials_open(&a,&g);
        frame(0,0,go);t->hits=edges[i];frame(0,0,end);
        assert(bag_quantity(&a.bag,BAG_MEDAL_CASE)==1 && t->best==edges[i]);
        assert(g.cue==MUSIC_MEDAL_NONE+i+1);
        skip(380);assert(g.cue==MUSIC_BUENAS_PASSWORD);
        frame(0,0,back);
        trials_case(&a,i+1);
        assert(t->show_case && t->rank==i+1 && t->top==0);
        for(int j=0;j<7;j++)frame(0,0,(MenuInput){.y=1});
        assert(t->top==5);
        for(int j=0;j<7;j++)frame(0,0,(MenuInput){.y=-1});
        assert(!t->top);
        frame(0,0,back);assert(!t->show_case);
    }
}
int main(void) {
    controls();sight();medals();
    gallery(1,false);gallery(1,true);gallery(2,true);
    printf("Senta's gallery and Medal Case passed (%zu bytes)\n",sizeof(Trials));
    return 0;
}
