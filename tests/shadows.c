// Route 49 encounter framing. L and R reset to the sky and water lanes.
#include "../src/scene.h"
#include "../src/adventure.h"
#include "../src/monsters.h"

static Game g;
static Adventure a;

static void lane(bool sea) {
    field_reset(&g);
    adventure_init(&a,&g,89);
    adventure_quick(&a,&g);
    field_arrive(&g,ROUTE);
    g.x=sea?113.5f:67.5f;
    g.z=sea?181.5f:129.5f;
    g.sailing=sea;
    g.time=sea?2.6f:1.55f;
    g.yaw=sea?.52f:-.58f;
    g.title_time=0;
    g.roaming=true;
}
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    display_set_fps_limit(30);
    joypad_init();
    rdpq_init();
    start_game(&g);
    lane(false);
    scene_init();
    hud_init();
    while(!scene_prime(&g)) {}
    sound_init();
    kernel_init();
    bool travelling=false;
    for(;;) {
        surface_t *s=display_get();
        joypad_poll();
        joypad_buttons_t b=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        if(b.l || b.r) {
            rspq_wait();
            monsters_unload();
            adventure_free(&a);
            lane(b.r);
            travelling=true;
        }
        if(!travelling)adventure_update(&a,&g,(Controls){.action=b.a,.cancel=b.b},1.f/30);
        sound_update(&g);
        if(travelling) {
            travelling=!scene_prime(&g);
            hud_travel(&g,s);
        } else if(a.transition>0) {
            scene_transition(&g,&a,s);
        } else if(a.mode==PLAY_BATTLE) {
            scene_duel(&g,&a.duel,s);
            hud_duel(&a.duel,s);
        } else {
            monsters_unload();
            scene_draw(&g,s);
            hud_draw(&g,s);
        }
        if(a.notice)hud_notice(s,a.notice);
        assert(!audio_starves());
        display_show(s);
    }
}
