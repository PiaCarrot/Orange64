// Millsweet Fishing, engine/events/millsweet_fishing.asm. One logical
// tick is a Game Boy VBlank. Stage positions are in the original pond's
// coordinate system so movement and hit tests never depend on projection.
bool millsweet_enabled(const Adventure *a,const Game *g) {
    return g->area==MILLSWEET && !(a->north.jobs&N_NORMAL_FISHING);
}
void millsweet_shiny_reward(Adventure *a) {
    a->north.jobs|=N_INTRO_SHINY;
}
static void pond_aim(MillsweetPond *p) {
    p->phase=POND_AIM;
    p->x=p->aim;p->y=36;
    p->steer=0;
    p->tension=p->slack=0;
}
static void pond_rest(MillsweetPond *p) {
    p->alcove=1;
    p->rest=600;
    p->delay=0;
}
bool millsweet_begin(Adventure *a,Game *g,uint16_t rod) {
    if(!millsweet_enabled(a,g) || a->pond.phase || !north_healthy(&a->party,-1) ||
       (rod!=BAG_BAMBOO_ROD && rod!=BAG_GOOD_ROD && rod!=BAG_SUPER_ROD))return false;
    MillsweetPond *p=&a->pond;
    *p=(MillsweetPond){.rod=rod,.aim=64};
    pond_aim(p);
    for(unsigned i=0;i<POND_COUNT;i++) {
        PondFish *f=&p->fish[i];
        f->x=24+chance(a,64);f->y=58+16*i;
        f->form=chance(a,32);
        f->shiny=chance(a,4096)==0;
        f->right=chance(a,2);
        f->speed=1+chance(a,4);
        f->cooldown=chance(a,4);
    }
    PondFish *deep=&p->fish[POND_COUNT-1];
    if(a->north.jobs&N_INTRO_SHINY)deep->shiny=1;
    else deep->feebas=chance(a,256)<8;
    if(!chance(a,8)) {
        p->fish[1].x=128;p->fish[1].y=80;p->fish[1].right=0;
        pond_rest(p);
    }
    g->speed=g->stride=0;
    g->cue=MUSIC_MAGIKARP;
    return true;
}

// The shy fish visits open water independently of its bait checks. Its
// 10-second wait does not prevent a bite at the mouth of the alcove.
static void pond_alcove(MillsweetPond *p,PondFish *f) {
    switch(p->alcove) {
    case 1:if(!--p->rest)p->alcove=2;break;
    case 2:
        if(++p->delay==3) {
            p->delay=0;f->right=0;
            if(--f->x==80)p->alcove=3;
        }
        break;
    case 3:
        f->right=1;
        f->x+=2;
        if(f->x>=128)pond_rest(p);
        break;
    }
}
static void pond_swim(MillsweetPond *p) {
    for(int i=0;i<POND_COUNT;i++) {
        PondFish *f=&p->fish[i];
        if(p->phase>=POND_HOOK && i==p->hook) {
            f->x=p->x;f->y=p->y;
            f->right=p->phase==POND_LAND || (p->fight&127)>=POND_STRUGGLE;
            continue;
        }
        if(i==1 && p->alcove)pond_alcove(p,f);
        if(f->cooldown) {f->cooldown--;continue;}
        f->cooldown=f->speed;
        int dx=p->x-f->x,dy=p->y-f->y;
        if(p->phase==POND_SINK && dy>=-8 && dy<=8 && dx>=-24 && dx<=24) {
            f->right=dx>=0;
            if(dx>=-5 && dx<=5) {
                p->phase=POND_HOOK;
                p->hook=i;
                p->slack=p->tension=p->fight=0;
                if(i==1)p->alcove=0;
            }
        }
        if(i==1 && p->alcove)continue;
        if(f->right?f->x>=116:f->x<12)f->right^=1;
        else f->x+=f->right?1:-1;
    }
}

static void pond_escape(MillsweetPond *p) {
    PondFish *f=&p->fish[p->hook];
    f->x=96;f->y=58+16*p->hook;
    pond_aim(p);
}
static void pond_reel(MillsweetPond *p,Game *g,bool pull) {
    if(!(p->fight&127))g->sfx=SFX_BIND;
    p->fight++;
    if(pull) {
        p->slack=0;
        if((p->fight&127)<POND_STRUGGLE) {
            p->tension+=2;
            if(p->tension>=POND_TENSION) {
                g->sfx=SFX_DOUBLESLAP;
                pond_escape(p);
                return;
            }
            if(p->frame&3)return;
        } else if(p->tension)p->tension--;
        if(p->x<132)p->x++;
        if(p->y>56)p->y--;
        else p->y=56;
        if(p->x==132 && p->y==56) {
            p->phase=POND_LAND;
            p->landing=0;
            g->sfx=SFX_WATER_GUN;
        }
    } else {
        p->tension=p->tension>3?p->tension-3:0;
        if(++p->slack>=180)pond_escape(p);
        else if(!(p->frame&7) && p->x>=16) {
            p->x--;
            if(p->y<110)p->y++;
        }
    }
}
static void pond_lure(MillsweetPond *p,Game *g,Controls c) {
    p->frame++;
    bool pull=c.reel || c.action;
    switch(p->phase) {
    case POND_AIM:
        // D-pad and a full stick retain the original two pixels per tick.
        // Fractional travel makes short analog adjustments possible.
        if(fabsf(c.right)>.16f) {
            p->steer+=2.f*c.right;
            int step=(int)p->steer,target=p->aim+step;
            p->steer-=step;
            p->x=p->aim=target<20?20:target>116?116:target;
        } else p->steer=0;
        if(c.action) {
            p->phase=POND_CAST;
            p->x=132;p->y=28;
            p->velocity=-12;p->quarter=0;
            g->sfx=SFX_CUT;
        }
        break;
    case POND_CAST: {
        p->x=p->x>p->aim+6?p->x-6:p->aim;
        if(p->velocity<16)p->velocity++;
        int height=4*p->y+p->quarter+p->velocity;
        p->quarter=height&3;
        p->y=height/4;
        if(p->y>=36) {p->y=36;p->phase=POND_SINK;}
        break;
    }
    case POND_SINK:
        if(!(p->frame&1) && p->y<114)p->y++;
        if(pull) {
            p->x+=2;
            p->y=p->y>38?p->y-2:36;
            if(p->x>=130)pond_aim(p);
        }
        break;
    case POND_HOOK:pond_reel(p,g,pull);break;
    }
}
static bool pond_land(Adventure *a,PartyMon *landed) {
    MillsweetPond *p=&a->pond;
    const PondFish *f=&p->fish[p->hook];
    BdEncounter fish={f->feebas?BD_FEEBAS:BD_MAGIKARP,
        p->rod==BAG_SUPER_ROD?40:p->rod==BAG_GOOD_ROD?20:10};
    if(!encounter_pond(landed,&a->party,fish,f->form,f->shiny,&a->seed))return false;
    // The original consumes the intro bonus when the fourth fish enters
    // battle. Releasing the line, missing a cast or leaving preserves it.
    if(p->hook==POND_COUNT-1)a->north.jobs&=~N_INTRO_SHINY;
    return true;
}
bool millsweet_step(Adventure *a,Game *g,Controls c,float dt,PartyMon *landed) {
    MillsweetPond *p=&a->pond;
    if(!p->phase)return false;
    if((c.cancel && p->phase!=POND_LAND) || !millsweet_enabled(a,g)) {
        p->phase=POND_OFF;
        g->cue=0;
        return false;
    }
    p->clock+=dt*60.f;
    while(p->clock>=1.f) {
        p->clock-=1.f;
        if(p->phase!=POND_LAND) {
            pond_lure(p,g,c);
            pond_swim(p);
        } else {
            if(p->landing<12) {p->y-=2;pond_swim(p);}
            if(++p->landing==20) {
                p->phase=POND_OFF;
                g->cue=0;
                return pond_land(a,landed);
            }
        }
        c.action=false;
    }
    return false;
}
