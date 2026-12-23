// Keep the same animation clocks through every renderer revision. Include
// returns to the field so reuse of the tree buffers cannot hide stale meshes.
#include "../src/scene.h"
#include "../src/monsters.h"
#include <math.h>
static Adventure a;
static Game g;
#ifdef IW_COACH_VIEWS
// Prime both slots, open a wide view in both directions, then come
// straight back to the first view at the same animation time.
enum { VIEWS=106, STEPS=4, SETS=1 };
static Trainer coaches;
static void coach_view(Duel *d,unsigned k,unsigned tick) {
    coaches.class_id=1+k;
    coaches.partner_class=1+(k+1)%VIEWS;
    d->trainer=&coaches;
    d->clock=g.time=3.25f;
    g.clock.source=43200;
    d->wide=tick==1 || tick==2;
    d->camera=d->wide?(Lens){0,.44f,0,tick==1?.53f:-.41f,.31f,15.f}:d->home;
}
#else
enum { VIEWS=64, STEPS=4, SETS=4 };
#endif
static void team(void) {
    adventure_init(&a,&g,83347);
    practice_enter(&a,&g);
    practice_update(&a,&g,(Controls){0},(MenuInput){.x=1},1.f/30);
    practice_update(&a,&g,(Controls){0},(MenuInput){.start=true},1.f/30);
    Duel *d=&a.duel;
    assert(a.mode==PLAY_BATTLE && d->battle.doubles);
    for(int i=0;i<300 && d->battle.phase!=BATTLE_CHOICE;i++)duel_update(d,(MenuInput){.ok=duel_prompt(d)},.1f);
    assert(d->battle.phase==BATTLE_CHOICE);
#ifdef IW_COACH_VIEWS
    assert(d->trainer && d->trainer->partner_class);
    coaches=*d->trainer;
#endif
}
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    start_game(&g);
    scene_init();hud_init();
    kernel_init();
    team();
    Duel *d=&a.duel;
    unsigned tick=0,shot=0;
    heap_stats_t memory={0};
    for(;;) {
        surface_t *f=display_get();
#ifdef IW_COACH_VIEWS
        bool field=false;
        coach_view(d,shot,tick);
#else
        unsigned k=shot%VIEWS,group=shot/VIEWS;
        bool moves=group==SETS-1;
        bool field=!moves && k%16==0;
        g.clock.source=(unsigned[]){43200,68400,81000,43200}[group];
        g.time=(shot*STEPS+tick+7)*(1.f/30);
        g.x=k<32?31.4375f:163.5f;
        g.z=k<32?171.25f:135.5f;
        g.area=area_at(g.x,g.z);
        g.yaw=(k&16)?.54f:1.18f;g.distance=HIGH_DISTANCE;g.tilt=DEFAULT_PITCH;
        if(field)monsters_unload();
        else if(moves) {
            static const uint16_t attacks[]={BD_FLAMETHROWER,BD_GUST,BD_ROCK_SLIDE,BD_FLY,
                BD_QUICK_ATTACK,BD_THUNDERBOLT,BD_ICE_BEAM,BD_DRAGON_CLAW};
            if(!tick && !(k%8)) {
                unsigned actor=(k/8)&3;
                d->choosing=d->aiming=d->details=false;
                d->battle.terrain=0;
                duel_show_move_from(d,attacks[k/8],actor,actor^1);
                d->showcase=false;
                // The trainer close-up changes the same caption's top plate.
                d->ordering=true;
                d->old_hp[1]=d->battle.mon[1].hp-(k%16?0:16);
            }
            if(tick==2 && k%8==0)d->ordering=false;
            duel_replay_move(d,1.f/30);
        } else {
            d->battle.environment=group==1?BENV_SAND:BENV_GRASS;
            d->battle.terrain=group==2?(k/8)%5:0;
            d->choosing=d->details=d->aiming=false;
            d->camera=d->home;
            d->elapsed=k<=8?.7f:5.0f+5.30f*(k-9)/54.f;
            d->clock=g.time;
            duel_update(d,(MenuInput){0},1.f/30);
            if(k>42) {
                d->wide=true;
                d->camera=(Lens){.5f,.58f,0,(k-43)*6.2831853f/21,.33f,k%2?10.67f:16.81f};
            }
            if(k>29 && k<35)d->choosing=true;
        }
#endif
        uint32_t start=TICKS_READ();
        if(field)scene_draw(&g,f);
        else {scene_duel(&g,d,f);hud_duel(d,f);}
        uint32_t work=TICKS_READ()-start;
        if(!tick)sys_get_heap_stats(&memory);
        unsigned words[]={2048+shot,tick,work*10000.f/TICKS_PER_SECOND,
                          memory.free>>10,VIEWS*SETS,STEPS};
        uint16_t *px=f->buffer;
        for(int j=0;j<6;j++)for(int i=0;i<12;i++) {
            uint16_t c=words[j]&(1u<<i)?0xffff:1;
            for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                px[y*320+12+j*48+i*4+x]=c;
        }
        display_show(f);
        if(++tick==STEPS) {
            tick=0;
            if(++shot==VIEWS*SETS) {
                // Leave the last measured frame on screen after the sweep.
                for (;;) wait_ms(1000);
            }
        }
    }
}
