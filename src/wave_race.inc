// Cissy's Wave Race, from IslandWalker's engine/games/wave_race.asm.
// Distances are eighth-pixels. Carry input edges between video frames and
// step both riders on the original clock, irrespective of scene complexity.
enum { WAVE_LIMIT=8*WAVE_FINISH, WAVE_DIVE=12 };
typedef struct { uint8_t offset,profile; } WavePeak;
static const WavePeak wave_course[WAVE_PAGES]={
    {48, 0},{48, 0},{48,40},{56, 0},{44,40},{52,40},{39, 0},{50,80},
    {57,40},{40, 0},{52,80},{43,40},{49,80},{57, 0},{39, 0},{46,80},
    {56,80},{42, 0},{50,40},{40, 0},{54,80},{43,80},{57,40},{47,80},
    {40, 0},{56,80},{39,40},{48,40},{55,80},{41, 0},{49,80},{52,80}
};
static const uint8_t wave_profiles[120]={
    14,14,14,14,14,13,13,13,13,12,
    12,12,11,11,10,10, 9, 9, 8, 8,
     7, 6, 6, 5, 5, 4, 4, 3, 3, 2,
     2, 2, 1, 1, 1, 1, 0, 0, 0, 0,
    20,20,20,20,20,19,19,19,18,18,
    17,16,16,15,15,14,13,12,12,11,
    10, 9, 8, 8, 7, 6, 5, 5, 4, 4,
     3, 2, 2, 1, 1, 1, 0, 0, 0, 0,
    25,25,25,25,24,24,24,23,23,22,
    21,21,20,19,18,17,16,15,14,13,
    13,12,11,10, 9, 8, 7, 6, 5, 4,
     4, 3, 2, 2, 1, 1, 1, 0, 0, 0
};
static const uint8_t wave_airtime[WAVE_JUMP+16]={
     0, 2, 4, 6, 7, 9,10,12,
    13,14,15,16,17,18,18,19,
    19,20,20,20,20,20,20,20,
    19,19,18,18,17,16,15,14,
    13,12,10, 9, 7, 6, 4, 2,
     0, 1, 3, 4, 5, 5, 6, 6,
     6, 6, 6, 5, 5, 4, 3, 1
};

int trials_wave_crest(unsigned x) {
    const WavePeak *peak=wave_course+((x>>8)&(WAVE_PAGES-1));
    return (int8_t)(peak->offset+88-(x&255));
}
int trials_wave_height(unsigned x) {
    int dx=trials_wave_crest(x);
    if(dx<0)dx=-dx;
    return dx>=40?0:wave_profiles[wave_course[(x>>8)&(WAVE_PAGES-1)].profile+dx];
}
unsigned trials_wave_time(const WaveRace *r) {
    // 1 + 44189/65536 hundredths per refresh, formerly held in BCD.
    return (r->frame*109725u)>>16;
}
int trials_wave_medal(unsigned time) {
    return time?1+(time<5600)+(time<5200)+(time<4800):0;
}
void trials_wave_open(Adventure *a,Game *g,uint16_t best) {
    a->trials=(Trials){.active=true,.racing=true,.return_cue=g->cue,.race.best=best};
    g->cue=MUSIC_BUENAS_PASSWORD;
}

static void wave_motivate(WaveRace *r) {
    r->motivation=clamp_axis(r->motivation+2,0,8);
}
static void wave_input(WaveRace *r,Game *g,bool leap) {
    if(r->ice && r->pp==WAVE_CHARGE) {
        r->pp=r->drag=0;
        r->boost=112;
        r->response=40;
        wave_motivate(r);
        g->sfx=SFX_SHINE;
    }
    if(!r->jump && leap) {
        unsigned x=r->distance>>3;
        int dx=trials_wave_crest(x);
        r->launch=trials_wave_height(x);
        r->stunt=dx>=-WAVE_WINDOW && dx<=WAVE_WINDOW;
        r->jump=r->stunt?WAVE_JUMP:16;
        if(!r->stunt)r->momentum=0;
        g->sfx=SFX_SURF_JUMP;
    }
    if(r->stunt && !r->trick && r->pressed) {
        r->trick=true;
        r->dive=WAVE_DIVE;
        g->sfx=SFX_SURF_FLIP;
    }
}
static void wave_advance(WaveRace *r) {
    if(r->opponent<WAVE_LIMIT) {
        // React to clean dives and Ice Beam. Cissy never reads Lapras's lead.
        static const uint8_t pace[]={17,17,18,18,19,19,20,21,23};
        if(!(r->frame&63) && r->motivation)r->motivation--;
        if(r->response) {
            if(!--r->response)r->jet=24+5*r->motivation;
        } else if((r->frame&511)==192 && !r->jet)r->jet=32;
        r->opponent+=pace[r->motivation];
        if(r->jet){r->jet--;r->opponent+=9;}
    }
    int speed=16;
    if(r->momentum){r->momentum--;speed=21;}
    if(r->boost){r->boost--;speed+=11;}
    if(r->drag){r->drag--;speed=11;}
    r->distance+=speed;
}
static void wave_jump(WaveRace *r,Game *g) {
    if(r->flash)r->flash--;
    unsigned x=r->distance>>3;
    r->lift=trials_wave_height(x);
    if(!r->jump) {
        int dx=trials_wave_crest(x);
        if(!r->boost && dx>=-WAVE_WINDOW-4 && dx< -WAVE_WINDOW)r->drag=24;
    } else if(--r->jump) {
        if(r->stunt && r->dive)r->dive--;
        int y=r->launch+wave_airtime[r->jump+(r->stunt?0:WAVE_JUMP)];
        if(y>r->lift)r->lift=y;
        if(r->launch && (r->jump<16 || (r->jump&1)))r->launch--;
    } else {
        r->stunt=false;
        if(!r->trick)return;
        r->trick=false;
        if(r->dive) {
            r->dive=r->momentum=r->boost=0;
            r->drag=46;
            g->sfx=SFX_SURF_CRASH;
        } else {
            wave_motivate(r);
            r->momentum=80;
            r->flash=18;
            r->pp=clamp_axis(r->pp+2,0,WAVE_CHARGE);
            g->sfx=SFX_SURF_LAND;
        }
    }
}
static void wave_result(Adventure *a,Game *g) {
    Trials *t=&a->trials;
    WaveRace *r=&t->race;
    t->phase=TRIAL_RESULTS;
    t->timer=0;
    if(!r->won)return;
    unsigned time=trials_wave_time(r);
    if(!r->best || time<r->best)r->best=time;
    if(!bag_quantity(&a->bag,BAG_MEDAL_CASE))bag_add(&a->bag,BAG_MEDAL_CASE,1);
    g->cue=MUSIC_MEDAL_NONE+trials_wave_medal(time);
    g->replay_music=true;
}
static void wave_step(Adventure *a,Game *g) {
    Trials *t=&a->trials;
    WaveRace *r=&t->race;
    if(t->phase==TRIAL_RESULTS) {
        static const uint16_t resume[]={0,74,210,218,366};
        if(t->timer<366 && ++t->timer==resume[r->won?trials_wave_medal(trials_wave_time(r)):0])
            g->cue=MUSIC_BUENAS_PASSWORD;
        return;
    }
    if(t->phase==TRIAL_DRAIN) {
        if(++t->timer==16)g->sfx=SFX_SURF_JUMP;
        if(t->timer==52)g->sfx=SFX_SURF_LAND;
        if(t->timer==WAVE_BEACH+WAVE_HOLD)wave_result(a,g);
    } else if(t->finish) {
        wave_result(a,g);
    } else if(t->phase==TRIAL_COUNT) {
        if(!--t->timer)t->phase=TRIAL_PLAY;
        else if(!(t->timer%48))g->sfx=t->timer==48?SFX_PECK:SFX_STOP_SLOT;
    } else {
        r->frame++;
        wave_input(r,g,t->fire);
        wave_advance(r);
        wave_jump(r,g);
        if(r->distance>=WAVE_LIMIT) {
            // Freeze both clocks. The original sends ties to Blastoise.
            r->won=r->opponent<WAVE_LIMIT;
            r->landed=true;
            r->boost=r->jet=r->flash=r->jump=r->lift=r->drag=r->momentum=0;
            r->stunt=r->trick=false;
            t->phase=TRIAL_DRAIN;
            t->timer=0;
        }
    }
    t->fire=t->finish=false;
    r->ice=false;
    r->pressed=0;
}
static void wave_update(Adventure *a,Game *g,Controls c,MenuInput key,float dt) {
    Trials *t=&a->trials;
    WaveRace *r=&t->race;
    int dirs=(c.right<-.25f?LEFT:c.right>.25f?RIGHT:0) |
             (c.up>.25f?UP:c.up<-.25f?DOWN:0);
    if(t->phase==TRIAL_GUIDE || (t->phase==TRIAL_RESULTS && t->timer>=TRIAL_FLASH)) {
        if(key.back) {
            t->active=t->racing=false;
            g->cue=t->return_cue;
            return;
        }
        if(key.ok) {
            *t=(Trials){.active=true,.racing=true,.phase=TRIAL_COUNT,.timer=192,
                .return_cue=t->return_cue,.race={.best=r->best,.dirs=dirs}};
            g->cue=MUSIC_BUENAS_PASSWORD;
            g->sfx=SFX_STOP_SLOT;
            return;
        }
        if(t->phase==TRIAL_GUIDE)return;
    }
    t->fire|=key.ok;
    t->finish|=key.start;
    r->ice|=key.back;
    r->pressed|=dirs&~r->dirs;
    r->dirs=dirs;
    t->fraction+=dt*(6553600.f/109725.f);
    while(t->fraction>=1.f) {
        t->fraction-=1.f;
        wave_step(a,g);
    }
}
