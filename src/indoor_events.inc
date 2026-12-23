#include "clinic.h"

// The controller can be polled below 60 Hz. Check crossings, not exact
// frames, so a held button or a skipped video frame never loses a ball.
static void clinic_tick(Adventure *a,Game *g,float dt) {
    Story *s=&a->story;
    int count=party_count(&a->party);
    bool lab=s->room==ROOM_LAB;
    int previous=s->clinic_frame,end=clinic_end(count)-(lab?CLINIC_FACE:0);
    int frame=(int)(end-60*fmaxf(0,s->wait-dt)+.5f);
    s->clinic_frame=frame;
    if(!lab && previous<CLINIC_TURN && frame>=CLINIC_TURN)s->host.dir=LEFT;
    if(previous<CLINIC_LOAD && frame>=CLINIC_LOAD) {
        party_heal(&a->party);
        a->care.poison=0;
        if(!lab)a->islands.last_heal=s->room;
        s->talk_line=0;
        g->cue=MUSIC_NONE;
    }
    if(clinic_balls(frame,count)>clinic_balls(previous,count))
        g->sfx=SFX_SECOND_PART_OF_ITEMFINDER;
    int chime=clinic_chime(count);
    if(previous<chime && frame>=chime) {
        g->cue=MUSIC_HEAL;
        g->replay_music=true;
    }
    if(lab && s->wait<=dt)g->cue=MUSIC_LAB;
    if(!lab && previous<end-CLINIC_FACE && frame>=end-CLINIC_FACE) {
        s->host.dir=DOWN;
        g->cue=MUSIC_POKEMON_CENTER;
    }
}

// IvysLab.asm uses HEALMACHINE_ELMS_LAB. The player loads the first
// ball immediately. There is no nurse, greeting, or new blackout point.
static void lab_heal(Adventure *a,Game *g) {
    Story *s=&a->story;
    int count=party_count(&a->party);
    if(!count)return;
    s->line=LINE_COUNT;
    s->script=HEAL_DONE;
    s->clinic_frame=CLINIC_LOAD-1;
    s->wait=(clinic_end(count)-CLINIC_LOAD-CLINIC_FACE)/60.f;
    clinic_tick(a,g,0);
}

static void clinic_return(Adventure *a) {
    Story *s=&a->story;
    s->clinic_frame=0;
    if(s->room==ROOM_LAB)return;
    // CheckPokerus examines the active days, not the old strain. This
    // check includes Eggs even though HealParty skips their stats.
    if(!(a->islands.flags&IS_POKERUS_NOTICE))
        for(int i=0;i<party_count(&a->party);i++)
            if(a->party.slot[i].bytes[PM_POKERUS]&15) {
                tell(a,ISLE_NursePokerusText,HEAL_NOTICE);
                return;
            }
    tell(a,ISLE_NurseReturnPokemonText,HEAL_BYE);
    // Preserve any additional pages introduced by proportional wrapping.
    if(!s->text[s->offset])s->wait=1.f+20.f/60;
}

static void clinic_goodbye(Adventure *a,Game *g) {
    Story *s=&a->story;
    tell(a,ISLE_NurseGoodbyeText,END_ISLE);
    s->host.dir=UP;
    g->wave_time=0;
    s->wait=20.f/60;
}

// TangeloIslandPokecenter1F and Route52Pokecenter1F both use an
// exclamation emote. Simon waits for Caterpie's 8625-sample cry first.
static void indoor_surprise(Story *s,Game *g,int next) {
    s->script=next;
    s->line=LINE_COUNT;
    s->wait=15.f/60;
    if(next==SIMON_TURN) {
        g->cry=BD_CATERPIE;
        s->wait+=8625.f/22050;
    }
    g->wave_time=0;
}

static void indoor_depart(Story *s,Game *g,int next) {
    s->script=next;
    s->line=LINE_COUNT;
    s->elapsed=0;
    // Choose the same bypass as VAR_FACING. Tracey can walk straight
    // down if approached from his left. Senta takes two steps either way.
    bool tracey=next==TRACEY_GONE;
    s->stage=tracey?s->hero.x>2.5f:s->hero.x>8.5f;
    s->wait=(tracey?4+s->stage:2)*(16.f/60);
    g->wave_time=0;
}

static bool indoor_wait(Adventure *a,Game *g,float dt) {
    Story *s=&a->story;
    float left=fmaxf(0,s->wait-dt);
    if(s->script==HEAL_DONE)clinic_tick(a,g,dt);
    else if(s->talk_line==ISLE_NurseGoodbyeText) {
        if(left<=10.f/60)s->host.dir=DOWN;
        s->wait=left;
        return true; // After the two turns the nurse awaits a button.
    } else if(s->script==TRACEY_TURN || s->script==SIMON_TURN) {
        if(left<=15.f/60) {
            StoryActor *m=resident_actor(s,s->focus);
            m->dir=atan2f(s->hero.x-m->x,s->hero.z-m->z);
            s->startled=true;
        }
    } else if(s->script==TRACEY_GONE || s->script==SENTA_GONE) {
        bool tracey=s->script==TRACEY_GONE;
        float remaining=left*(60.f/16);
        float x,z;
        if(tracey) {
            x=3-s->stage+fmaxf(0,remaining-4);
            z=7-fminf(4,remaining);
        } else {
            float first=fminf(1,fmaxf(0,remaining-1));
            float second=fminf(1,remaining);
            x=9-(s->stage?second:first);
            z=19-(s->stage?first:second);
        }
        walk(resident_actor(s,s->focus),x,z,INDOORS,dt);
    }
    return false;
}
