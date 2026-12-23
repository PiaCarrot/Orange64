// Test cartridge only. Start + D-pad cycles through starting positions
// set up using the same scripts and input as the end-to-end host tests.
#include "../src/scene.h"
#include "../src/monsters.h"
#include "../src/departure.h"
#define main verify_routes
#include "story.c"
#undef main
#undef poke
#undef idle
#undef accept
#undef cancel

enum { HOUSE, LAB, NEIGHBOR, IVY, BEACH, SECRET, AUNT, POOL, STAIRS, NUM_SAMPLES, GRASS, LAGOON };
static void chapter(int i) {
    memset(cries,0,sizeof(cries));
    begin(i==BEACH,false);
    if(i==HOUSE)outside(163.5f,133.15f);
    if(i==LAGOON) {
        outside(218,165.5f);frame((Controls){.action=true});
        reach(LINE_NONE);assert(a.cross);
    }
    if(i==LAB || i==BEACH || i==SECRET || i==STAIRS || i==POOL || i==GRASS || i==LAGOON)
        outside(191.5f,148.78f);
    if(i==NEIGHBOR)outside(143.5f,160.95f);
    if(i==IVY)outside(171.5f,152.95f);
    if(i==SECRET)outside(217.99f,165.5f);
    if(i==BEACH || i==GRASS || i==LAGOON) {
        frame((Controls){.action=true});
        reach(LINE_NONE);
        press(-1,0,46);
        if(i!=BEACH) {
            choose(0);reach(i==LAGOON?LINE_TOUR_9:LINE_TOUR_4);
            for(int n=0;n<24;n++)frame((Controls){0});
        }
    }
    if(i==AUNT || i==POOL || i==STAIRS) {
        lab(1);
        if(i==AUNT)outside(98.5f,149.14f);
        else {
            outside(191.5f,148.88f);
            frame((Controls){.action=true});
            if(i==POOL) {s->hero.x=11;s->hero.z=6.9f;s->hero.dir=0;}
            else {s->hero.x=0;s->hero.z=4;s->hero.dir=0;}
        }
    }
    g.time=0;
    g.sound=SILENT;
    g.cry=0;
    g.sfx=SFX_NONE;
    g.title_time=0;
    g.wave_time=0;
    s->fade=0;
}
static void grove(int i) {
    // The six real field objects, approached from the trail.
    start_game(&g);
    adventure_init(&a,&g,26974);
    adventure_quick(&a,&g);
    int sample=(i+4)%6;
    for(int j=0;j<spot_count;j++) {
        if(spots[j].type!=TREE && spots[j].type!=BERRY)continue;
        if(sample--)continue;
        g.x=spots[j].x+.5f;
        g.z=spots[j].z+2.08f;
        g.yaw=0;g.dir=g.facing=3.14159265f;
        g.title_time=0;
        frame((Controls){0});
        break;
    }
}
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    display_set_fps_limit(30);
    joypad_init();rdpq_init();
    int i=HOUSE;
    bool portrait=false;
    float seconds=0;
    chapter(i);
    scene_init();hud_init();sound_init();kernel_init();
    uint32_t last=TICKS_READ();
    for(;;) {
        surface_t *image=display_get();
        uint32_t now=TICKS_READ();
        float dt=fminf(.125f,(now-last)/(float)TICKS_PER_SECOND);last=now;
        joypad_poll();
        joypad_inputs_t axes=joypad_get_inputs(JOYPAD_PORT_1);
        joypad_buttons_t b=axes.btn,p=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        if(p.start || (b.start && (p.d_up||p.d_down||p.d_left||p.d_right))) {
            i=(i+NUM_SAMPLES+b.d_right-b.d_left+3*(b.d_up-b.d_down))%NUM_SAMPLES;
            portrait=b.z&&b.r;
            if(b.a || b.b) {
                // Check that the landing and later departure share a perch.
                start_game(&g);adventure_init(&a,&g,26974);
                *s=(Story){0};
                if(b.a) {a.mode=PLAY_FLYOVER;arrival_start(&g);}
                else {a.mode=PLAY_FIELD;departure_start(&g);}
            } else if(b.c_down || b.c_up) {
                // Inspect either side of the dining table after the gift.
                chapter(HOUSE);
                frame((Controls){.action=true});
                assert(s->room==ROOM_HOME_1F);
                s->hero.x=b.c_up?7:4;
                s->hero.z=5.55f;
                s->hero.dir=3.14159265f;
                s->door_lock=false;
                s->fade=0;
            } else if(portrait || (b.l && b.r)) {
                start_game(&g);adventure_init(&a,&g,26974);
                a.mode=portrait?PLAY_LECTURE:PLAY_ROOM;
                *s=(Story){.room=portrait?ROOM_OUTSIDE:ROOM_HOME_2F,.desk=1,.ball_time=-1,
                           .shot={.67f,1.14f,-.79f,-.445f,.04f,3.57f},
                           .hero={.x=3,.z=3,.role=ACT_ORANGE}};
                g.cue=portrait?MUSIC_INTRO:MUSIC_VALENCIA;
                seconds=0;
            } else if(b.z)grove(i);
            else chapter(b.l?LAGOON:b.r?GRASS:i);
        } else if(portrait) {
            seconds+=dt;g.time+=dt;
            s->shot.yaw+=(b.c_right-b.c_left)*dt*1.04f;
            s->shot.distance=fminf(4.3f,fmaxf(2.07f,s->shot.distance+dt*(b.l-b.r)));
            s->ball_time=fmodf(seconds,4.4f)-1.08f;
            if(s->ball_time>1.36f)s->ball_time=-1;
        } else if(!b.start) {
            Controls c={.action=p.a,.cancel=p.b,.reset=p.z,.fast=b.b,.orbit=b.c_right-b.c_left,
                        .zoom=b.l-b.r,.phase_step=p.d_right-p.d_left,.hour_step=p.r-p.l};
            movement_input(&c,axes.stick_x,axes.stick_y,b.d_right-b.d_left,b.d_up-b.d_down,b.b);
            adventure_update(&a,&g,c,dt);
        }
        sound_update(&g);
        if(a.pack.screen)hud_pack(&a.pack,a.female,a.seconds,image);
        else if(a.transition>0) {
            scene_transition(&g,&a,image);
        } else if(a.mode==PLAY_BATTLE) {
            scene_duel(&g,&a.duel,image);hud_duel(&a.duel,image);
        } else if(a.mode==PLAY_FIELD || a.mode==PLAY_TOUR) {
            if(!g.flight.active && !g.dratini)monsters_unload();
            scene_draw(&g,image);hud_story(&g,&a,image);
        } else {
            scene_story(&g,&a,image);hud_story(&g,&a,image);
        }
        if(a.notice)hud_notice(image,a.notice);
        display_show(image);
    }
}
