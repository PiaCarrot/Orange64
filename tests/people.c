// Rotate the production meshes through every exposed angle at native resolution.
// Left / right step 15 degrees. A and B switch people. Z steps through framing.
// L and R change the LOD, C-down speaks and C-up plays the wave.
#include "../src/scene.h"
#include "../src/light.h"
#include <t3d/t3d.h>
#include <math.h>
#ifndef LAST_ROLE
#define LAST_ROLE (ACT_COUNT-1)
#endif
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    static Game game;
    start_game(&game);
    scene_init();
    T3DViewport v=t3d_viewport_create();
    t3d_viewport_set_projection(&v,T3D_DEG_TO_RAD(40),.22f*SCALE,20*SCALE);
    kernel_init();
    int degrees=0,role=0,view=0,lod=0;
    float pitch=0;
    for(;;) {
        surface_t *s=display_get();
        joypad_poll();
        joypad_buttons_t b=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        joypad_buttons_t held=joypad_get_buttons(JOYPAD_PORT_1);
        degrees+=15*(b.d_right-b.d_left);
        pitch+=.12f*(b.d_up-b.d_down);
        role=(role+b.a-b.b+LAST_ROLE+1)%(LAST_ROLE+1);
        view=(view+b.z)%3;
        lod=(lod+b.r-b.l+3)%3;
        game.distance=lod==0?3:lod==1?7:17;
        game.tilt=0;
        if(b.start)game.other_mom=!game.other_mom;
        if(b.c_up) game.wave_time=1.84f;
        if(game.wave_time>0 || held.c_down) {
            game.time+=1.f/30;
            game.wave_time=fmaxf(0,game.wave_time-1.f/30);
        }
        float y=view==0?(role==ACT_MOM?1.823f:1.69f):view==1?1.12f:1.42f;
        float d=view==0?1.29f:view==1?3.87f:2.16f;
        t3d_viewport_look_at(&v,&(fm_vec3_t){{0,(y+d*sinf(pitch))*SCALE,d*cosf(pitch)*SCALE}},
            &(fm_vec3_t){{0,y*SCALE,0}},&(fm_vec3_t){{0,1,0}});
        full_daylight=true;
        rdpq_attach(s,display_get_zbuf());
        t3d_frame_start();
        t3d_viewport_attach(&v);
        t3d_screen_clear_color(RGBA32(78,146,186,255));
        t3d_screen_clear_depth();
        rdpq_mode_antialias(AA_NONE);
        rdpq_mode_zbuf(true,true);
        actors_begin();
        actor_draw(&game,role,0,0,0,degrees*(3.14159265f/180),held.c_down||game.wave_time>0,lod==2);
        rdpq_detach_wait();
        display_show(s);
    }
}
