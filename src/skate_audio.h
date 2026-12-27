#pragma once
#include <stdint.h>
#include "world.h"

// One contact voice, driven by the same 22,050 Hz noise as surf and
// tall grass. All filter state belongs to the audio thread, not the RNG
// that governs encounters. Front and back wheels hit the same seams.
enum { SKATE_OFF, SKATE_AIR, SKATE_WHEELS, SKATE_TRUCKS, SKATE_DECK };
typedef struct { int low,band; } SkateFilter;
typedef struct {
    SkateFilter body,edge,beam;
    int contact,material,drive,level,goal,impact;
    int phase,until_seam,second_truck,bump,grain,texture,pulse;
} SkateVoice;

static inline void skate_frame(SkateVoice *v,const Game *g) {
    int mode=SKATE_OFF;
    if(g->mount.kind==RIDE_BOARD && g->mount.skating && !g->map && !g->clock.editing) {
        float f=board_slide(g);
        if(g->hop || (f>.11f && f<.89f))mode=SKATE_AIR;
        else if(g->speed>.19f)mode=on_rail(g)?(f>.5f?SKATE_DECK:SKATE_TRUCKS):SKATE_WHEELS;
    }
    int old=v->contact;
    v->contact=mode;
    if(mode<SKATE_WHEELS) {
        v->goal=0;
        v->impact=0;
        return;
    }
    v->drive=g->speed>=14?224:(int)(g->speed*16);
    v->goal=42+v->drive*3/4;
    if(mode!=old) {
        // One landing, not a footstep each time the walk cycle loops.
        if(old==SKATE_AIR || (old==SKATE_WHEELS && mode!=old)) {
            v->impact=old==SKATE_AIR?342:240;
            v->pulse=mode==SKATE_WHEELS?3240:3880;
        }
        v->material=mode;
        v->bump=v->second_truck=0;
        v->until_seam=28000;
    }
}

// State variable bandpass. f is 2*sin(pi*frequency/rate) in Q10.
static inline int skate_band(SkateFilter *s,int x,int f,int damping) {
    s->low+=(f*s->band)>>10;
    s->band+=(f*(x-s->low-((s->band*damping)>>4)))>>10;
    return s->band;
}

static inline int skate_next(SkateVoice *v,int noise) {
    if(v->level<v->goal)v->level++;
    else if(v->level>v->goal)v->level--;
    else if(!v->level && !v->impact)return 0;
    bool wheels=v->material==SKATE_WHEELS,wood=v->material==SKATE_DECK;
    int speed=v->drive;
    v->phase=(v->phase+speed)&65535;
    int turn=v->phase<32768?v->phase:65535-v->phase;
    // Short uneven rattles follow distance, so they slow down naturally
    // while coasting. An axle drags a brighter note out of the steel.
    int advance=(speed+2)/5;
    if((v->until_seam-=advance)<=0) {
        v->bump=wheels?232:121;
        v->pulse=wheels?1830:980;
        v->second_truck=wheels?13300:0;
        v->until_seam=(wheels?32300:89400)+(noise&16383);
    }
    if(v->second_truck>0 && (v->second_truck-=advance)<=0) {
        v->bump=164;
        v->pulse=1390;
    }
    if(v->grain--<=0) {
        v->texture=(noise>>8);
        v->grain=120+(noise&255);
    }
    int grit=94+(turn>>8)+v->bump+(v->texture>>1);
    if(v->bump)v->bump-=(v->bump+63)>>6;
    int pop=v->impact;
    if(pop)v->impact-=(pop+255)>>8;
    int source=noise>>3;
    int tone,edge;
    if(wheels) {
        tone=skate_band(&v->body,source,44+(speed>>2),6);
        edge=skate_band(&v->edge,source,126+(speed>>1),10);
        tone=2*tone+(edge>>1)+(source>>2);
    } else {
        tone=skate_band(&v->body,source,wood?142:264+(speed>>2),wood?5:2);
        edge=skate_band(&v->edge,source,wood?431:583,4);
        tone=(tone>>1)+(edge>>2)+(source>>3);
        if(wood)tone+=tone>>1;
    }
    // The axle excites the hollow rail at touchdown and at each joint.
    // A lower, short-lived knock comes from the laminated wooden deck.
    v->beam.band+=v->pulse;
    v->pulse=0;
    int ring=skate_band(&v->beam,source>>(wheels?5:4),wheels?112:wood?181:389,1);
    int scrape=((tone*grit)>>8)*v->level;
    int clack=(tone+(source>>2))*pop+ring*(v->level+pop);
    int out=(scrape+clack)>>8;
    return out>12000?12000:out< -12000?-12000:out;
}
