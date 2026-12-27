// Senta's Shooting Gallery. Preserve engine/games/target_practice.asm's
// 160 x 144 hit space and integer timing independently of the N64 display.
#include "trials.h"
#include "adventure.h"

enum { OVERHAND=1, UNDERHAND, LOB, LOW };
enum { LEFT=1, RIGHT, UP=4, DOWN=8 };
enum { RANGE=160, CAN_Y=72, FOLLOWUP=48, COOLDOWN=14, GRIP=7, PULL=4 };
typedef struct { uint8_t x,rise,lower,launch,side,first,second; } Wave;
static const Wave waves[]={
    { 64, 0,192,40,LEFT, LOB,      0},
    {128, 0,192,40,RIGHT,UNDERHAND,0},
    { 24, 0,192,40,RIGHT,OVERHAND, 0},
    { 96, 0,192,40,LEFT, LOW,      0},
    { 48, 0,192,40,LEFT, UNDERHAND,0},

    {112, 0,128,36,RIGHT,OVERHAND, 0},
    { 32, 0,124,24,LEFT, LOB,      LOW},
    { 80,44,146, 0,RIGHT,UNDERHAND,0},
    {136, 0,122,36,RIGHT,LOW,      OVERHAND},
    { 56,48,148, 0,LEFT, LOB,      0},
    {104,60,164, 0,LEFT, UNDERHAND,OVERHAND},

    { 40, 0,108,24,LEFT, LOW,      0},
    {120, 0,112,32,RIGHT,OVERHAND, UNDERHAND},
    { 64,48,144, 0,RIGHT,LOB,      0},
    { 24,68,172, 0,LEFT, LOW,      LOB},
    {104, 0,100,20,RIGHT,UNDERHAND,LOW},
    { 48, 0,104,16,LEFT, OVERHAND, 0},
    {136,52,148, 0,RIGHT,LOW,      0},
    { 80,56,164, 0,LEFT, LOB,      UNDERHAND}
};
static const uint8_t first_wave[]={0,5,11,19};
static const TrialPoint apex[]={{0,0},{44,16},{104,24},{80,16},{80,36}};

int trials_medal(unsigned hits) {
    return (hits>=20)+(hits>=30)+(hits>=40)+(hits>=TRIAL_PERFECT);
}
void trials_open(Adventure *a,Game *g) {
    a->trials=(Trials){.active=true,.return_cue=g->cue};
    g->cue=MUSIC_BUENAS_PASSWORD;
}
void trials_case(Adventure *a,unsigned medal) {
    a->trials.rank=medal>4?4:medal;
    a->trials.top=0;
    a->trials.show_case=true;
}
static void start_round(Trials *t,Game *g) {
    t->phase=TRIAL_COUNT;
    t->wave=first_wave[t->round];
    t->timer=192;
    t->shots=15+5*t->round;
    t->aim=(TrialPoint){80,CAN_Y};
    for(int i=0;i<3;i++)t->target[i].y=0;
    g->sfx=SFX_STOP_SLOT;
}
static void release(Trials *t) {
    t->grip=t->lock=0;
}
static void next_wave(Trials *t) {
    t->phase=TRIAL_PLAY;
    t->frame=0;
    t->tick=3;
    t->target[0]=(TrialPoint){waves[t->wave].x,CAN_Y+16};
    t->target[1].y=t->target[2].y=0;
    release(t);
}

static void plate(TrialPoint *p,int arc,int flight,int side) {
    if(!arc || flight<0 || (flight && !p->y))return;
    if(flight>=RANGE){p->y=0;return;}
    p->x=side==RIGHT?RANGE-1-flight:flight;
    int d=apex[arc].x-flight;
    p->y=apex[arc].y+(d*d+168)/336;
}
static void advance(Trials *t,const Wave *w) {
    // Fractional remainder carries between frames. Even when two target
    // steps land on a tick there is only one steering and fire pass.
    t->tick+=3+2*t->round;
    while(t->tick>=4) {
        t->tick-=4;
        int f=t->frame++;
        uint8_t *y=&t->target[0].y;
        if(*y && f>=w->rise) {
            if(f<w->rise+8)*y-=2;
            else if(f>=w->lower && (*y+=2)>=CAN_Y+16)*y=0;
        }
        plate(&t->target[1],w->first,f-w->launch,w->side);
        plate(&t->target[2],w->second,f-w->launch-FOLLOWUP,w->side);
    }
}

static int clamp_axis(int x,int lo,int hi) {
    return x<lo?lo:x>hi?hi:x;
}
static int target_at(const Trials *t) {
    for(int i=0;i<3;i++) {
        TrialPoint p=t->target[i];
        if(p.y && (unsigned)(p.x-t->aim.x+8)<=16 && (unsigned)(p.y-t->aim.y+8)<=16)
            return i+1;
    }
    return 0;
}
static void follow(Trials *t,int edge) {
    if(!t->grip)return;
    TrialPoint p=t->target[t->lock-1];
    if(!p.y || p.y>CAN_Y+8 || (t->round && (p.x<8 || p.x>RANGE-8))) {
        release(t);
        return;
    }
    t->aim.x+=clamp_axis(clamp_axis(p.x,edge,RANGE-edge)-t->aim.x,-PULL,PULL);
    t->aim.y+=clamp_axis(clamp_axis(p.y,edge,CAN_Y)-t->aim.y,-PULL,PULL);
}
static void steer(Trials *t,int dirs) {
    int edge=t->round?16:8,pressed=dirs&~t->dirs;
    t->dirs=dirs;
    if(t->phase==TRIAL_PLAY)follow(t,edge);
    if(!dirs)return;
    if(t->grip && t->phase==TRIAL_PLAY) {
        if(!pressed && --t->grip)return;
        t->grip=0;
    }
    if(pressed)t->move_ticks=0;
    int step=2;
    if(++t->move_ticks>=4){t->move_ticks=2;step=3;}
    int x=(dirs&LEFT)?-step:(dirs&RIGHT)?step:0;
    int y=(dirs&UP)?-step:(dirs&DOWN)?step:0;
    t->aim.x=clamp_axis(t->aim.x+x,edge,RANGE-edge);
    t->aim.y=clamp_axis(t->aim.y+y,edge,CAN_Y);
    if(t->phase!=TRIAL_PLAY)return;
    int lock=target_at(t);
    if(!lock)release(t);
    // A rejected target cannot re-grab until the sight leaves its rim.
    else if(lock!=t->lock) {
        t->lock=lock;
        t->grip=GRIP+1;
        t->move_ticks=0;
    }
}
static void shoot(Trials *t,Game *g,bool fire) {
    if(t->cooldown){t->cooldown--;return;}
    if(!fire)return;
    release(t);
    t->shots--;
    t->shot=t->aim;
    t->cooldown=COOLDOWN;
    t->hit=target_at(t);
    if(t->hit) {
        t->target[t->hit-1].y=0;
        t->hits++;
        g->sfx=t->hit==1?SFX_CAN_TAP:SFX_PLATE_CRASH;
    }
}
static void results(Adventure *a,Game *g) {
    Trials *t=&a->trials;
    t->phase=TRIAL_RESULTS;
    t->timer=0;
    if(t->hits>t->best)t->best=t->hits;
    int medal=trials_medal(t->hits);
    if(medal && !bag_quantity(&a->bag,BAG_MEDAL_CASE))bag_add(&a->bag,BAG_MEDAL_CASE,1);
    g->cue=MUSIC_MEDAL_NONE+medal;
    g->replay_music=true;
}
static void tick(Adventure *a,Game *g,int dirs) {
    Trials *t=&a->trials;
    bool fire=t->fire;
    t->fire=false;
    if(t->phase==TRIAL_RESULTS) {
        // The original plays its fanfare on top of the range music.
        // Return to the song after each one-shot. A/B can interrupt it.
        static const uint16_t resume[]={206,74,210,218,366};
        if(t->timer<366 && ++t->timer==resume[trials_medal(t->hits)])
            g->cue=MUSIC_BUENAS_PASSWORD;
        return;
    }
    if(t->finish){t->finish=false;results(a,g);return;}
    switch(t->phase) {
    case TRIAL_COUNT:
        steer(t,dirs);
        if(!--t->timer)next_wave(t);
        else if(t->timer%48==0)g->sfx=t->timer==48?SFX_PECK:SFX_STOP_SLOT;
        break;
    case TRIAL_PLAY: {
        const Wave *w=waves+t->wave;
        advance(t,w);
        steer(t,dirs);
        shoot(t,g,fire);
        int last=w->launch+(w->second?FOLLOWUP:0);
        if(!t->shots)t->phase=TRIAL_DRAIN;
        else if(t->frame>=last+RANGE || (t->frame>last && !t->target[0].y &&
                 !t->target[1].y && !t->target[2].y)) {
            if(++t->wave==first_wave[t->round+1])t->phase=TRIAL_DRAIN;
            else next_wave(t);
        }
        break;
    }
    case TRIAL_DRAIN:
        if(t->cooldown)t->cooldown--;
        else {t->phase=TRIAL_PAUSE;t->timer=24;}
        break;
    case TRIAL_PAUSE:
        if(!--t->timer) {
            if(t->round==2)results(a,g);
            else {t->round++;start_round(t,g);}
        }
        break;
    }
}

#include "wave_race.inc"

bool trials_update(Adventure *a,Game *g,Controls c,MenuInput key,float dt) {
    Trials *t=&a->trials;
    if(t->show_case) {
        if(key.back)t->show_case=false;
        else t->top=clamp_axis(t->top+key.y,0,5);
        return true;
    }
    if(!t->active)return false;
    g->time+=dt;
    if(t->racing){wave_update(a,g,c,key,dt);return true;}
    if(t->phase==TRIAL_GUIDE || (t->phase==TRIAL_RESULTS &&
       t->timer>=TRIAL_FLASH+(t->hits==TRIAL_PERFECT?TRIAL_EVOLVE:0))) {
        if(key.back) {
            t->active=false;
            g->cue=t->return_cue;
        } else if(key.ok) {
            *t=(Trials){.active=true,.return_cue=t->return_cue,.best=t->best};
            g->cue=MUSIC_BUENAS_PASSWORD;
            start_round(t,g);
        }
        if(!t->active || t->phase!=TRIAL_RESULTS)return true;
    }
    t->fire|=key.ok;
    t->finish|=key.start;
    int dirs=(c.right<-.25f?LEFT:c.right>.25f?RIGHT:0) |
             (c.up>.25f?UP:c.up<-.25f?DOWN:0);
    t->fraction+=dt*60;
    while(t->fraction>=1) {
        t->fraction-=1;
        tick(a,g,dirs);
    }
    return true;
}
