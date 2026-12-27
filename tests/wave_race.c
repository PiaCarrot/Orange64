// Run the original 32-crest Wave Race clock through the public controls.
#include "adventure.h"
#include "trials.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Adventure a;
static Game g;
static Trials *const t=&a.trials;
static WaveRace *const r=&a.trials.race;
static const MenuInput idle={0}, jump={.ok=true},ice={.back=true},stop={.start=true};

static void ride_input(int dx,MenuInput key,float dt) {
    g.sfx=SFX_NONE;
    assert(trials_update(&a,&g,(Controls){.right=dx,.digital=true},key,dt));
}
static void tick(int dx,MenuInput key) { ride_input(dx,key,109725.f/6553600); }
static void wait_for_ticks(int n) { while(n-->0)tick(0,idle); }
static void open_race(unsigned best) {
    memset(&a,0,sizeof(a));bag_init(&a.bag);
    a.mode=PLAY_ROOM;
    g.cue=MUSIC_MIKAN_ISLAND;
    trials_wave_open(&a,&g,best);
    assert(t->active && t->racing && t->phase==TRIAL_GUIDE);
    assert(g.cue==MUSIC_BUENAS_PASSWORD && r->best==best);
}
static void count_in(void) {
    tick(0,jump);
    assert(t->phase==TRIAL_COUNT && t->timer==192 && g.sfx==SFX_STOP_SLOT);
    for(int i=0;i<3;i++) {
        wait_for_ticks(48);
        assert(g.sfx==(i==2?SFX_PECK:SFX_STOP_SLOT));
    }
    wait_for_ticks(48);
    assert(t->phase==TRIAL_PLAY && !r->frame && !r->distance && !r->opponent);
}
static void controls(void) {
    open_race(5240);tick(0,ice);
    assert(!t->active && !t->racing && g.cue==MUSIC_MIKAN_ISLAND);
    open_race(5240);tick(0,jump);tick(0,stop);
    assert(t->phase==TRIAL_RESULTS && !r->landed && !r->won && r->best==5240);
    wait_for_ticks(TRIAL_FLASH);
    count_in();tick(0,jump);
    assert(r->jump==15 && !r->stunt && g.sfx==SFX_SURF_JUMP);
    wait_for_ticks(15);assert(!r->jump && !r->pp && r->distance==256);
    wait_for_ticks(42);assert(trials_wave_crest(r->distance>>3)==WAVE_WINDOW);
    // A fresh direction and A in the same frame are legal. Split them
    // over two short video ticks to exercise edge latching.
    ride_input(1,jump,.008f);
    assert(!r->jump);
    ride_input(0,idle,.009f);
    assert(r->jump==39 && r->trick && r->dive==11 && g.sfx==SFX_SURF_FLIP);
    wait_for_ticks(39);
    assert(!r->jump && !r->trick && r->momentum==80 && r->pp==2);
    assert(g.sfx==SFX_SURF_LAND && r->motivation==2 && r->flash==18);
    tick(0,ice);assert(!r->boost && r->pp==2);
    r->pp=8;r->drag=10;
    unsigned before=r->distance;tick(0,ice);
    assert(r->distance==before+32 && r->boost==111 && !r->pp && !r->drag);
    assert(g.sfx==SFX_SHINE && r->response==39);
    wait_for_ticks(38);assert(r->response==1 && !r->jet);
    wait_for_ticks(1);assert(!r->response && r->jet==23+5*r->motivation);
    tick(0,stop);
    assert(t->phase==TRIAL_RESULTS && !r->landed && !r->won && r->best==5240);
    assert(!bag_quantity(&a.bag,BAG_MEDAL_CASE));
}
static void missteps(void) {
    open_race(0);count_in();
    wait_for_ticks(58);tick(1,idle);tick(1,jump);
    assert(r->stunt && !r->trick); // held, not pressed
    wait_for_ticks(28);
    assert(r->jump==11);
    tick(-1,idle);wait_for_ticks(10);
    assert(r->drag==46 && !r->pp && !r->trick && g.sfx==SFX_SURF_CRASH);
    open_race(0);count_in();wait_for_ticks(79);
    assert(r->drag==24 && trials_wave_crest(r->distance>>3)==-22);
    r->distance=r->opponent=8*WAVE_FINISH-16;
    tick(0,idle);tick(0,idle);
    assert(r->landed && !r->won);
    open_race(0);count_in();
    r->distance=r->opponent=8*WAVE_FINISH-16;
    tick(0,idle);
    assert(r->landed && !r->won);
}

// Steer by visible crests. Spend the gauge after every fourth dive.
static unsigned full_race(int hz,bool compete,unsigned best) {
    open_race(best);count_in();
    int dives=0,beams=0;
    while(t->phase==TRIAL_PLAY) {
        int dx=trials_wave_crest(r->distance>>3);
        bool go=compete && dx>=-12 && dx<=12 && !r->jump;
        bool boost=compete && r->pp==8;
        dives+=go;beams+=boost;
        ride_input(go,(MenuInput){.ok=go,.back=boost},1.f/hz);
        assert(r->frame<6000 && r->motivation<=8 && r->pp<=8);
    }
    assert(t->phase==TRIAL_DRAIN && r->landed && r->won==compete);
    unsigned time=trials_wave_time(r),distance=r->distance,opponent=r->opponent;
    printf("Wave Race %d Hz, %d dives, %d Ice Beams, %u.%02u s, %s wins\n",
           hz,dives,beams,time/100,time%100,r->won?"Lapras":"Blastoise");
    while(t->phase==TRIAL_DRAIN)tick(0,idle);
    assert(r->distance==distance && r->opponent==opponent && trials_wave_time(r)==time);
    assert(t->phase==TRIAL_RESULTS);
    if(compete) {
        assert(dives==32 && beams==8);
        assert(g.cue==MUSIC_MEDAL_NONE+trials_wave_medal(time) && g.replay_music);
        assert(r->best==(!best || best>time?time:best));
    } else assert(!r->best && g.cue==MUSIC_BUENAS_PASSWORD);
    assert(bag_quantity(&a.bag,BAG_MEDAL_CASE)==compete);
    wait_for_ticks(366);assert(g.cue==MUSIC_BUENAS_PASSWORD);
    unsigned record=r->best;
    count_in();assert(r->best==record && !r->pp && !r->won);
    tick(0,stop);wait_for_ticks(TRIAL_FLASH);tick(0,ice);
    assert(!t->active && g.cue==MUSIC_MIKAN_ISLAND);
    return time;
}
int main(void) {
    assert(!trials_wave_medal(0) && trials_wave_medal(5600)==1);
    assert(trials_wave_medal(5599)==2 && trials_wave_medal(5200)==2);
    assert(trials_wave_medal(5199)==3 && trials_wave_medal(4800)==3);
    assert(trials_wave_medal(4799)==4);
    assert(trials_wave_height(136)==14 && trials_wave_height(648)==20);
    assert(trials_wave_height(31*256+140)==25);
    controls();missteps();
    assert(full_race(30,false,0)==7289);
    assert(full_race(60,true,0)==4704);
    assert(full_race(30,true,5560)==4706);
    assert(full_race(20,true,3100)==4706);
    return 0;
}
