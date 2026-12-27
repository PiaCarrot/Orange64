// Only the boutique cartridge includes this entry point. It has its own
// in-memory wardrobe and wallet. A cold boot always starts a new visit.
#include "../src/hud.c"
int main(void) {
    debug_init_isviewer();
    if(get_memory_size()<8*1024*1024) {
        display_init(RESOLUTION_320x240,DEPTH_16_BPP,1,GAMMA_NONE,FILTERS_RESAMPLE);
        surface_t *f=display_get();
        hud_memory_pak(f);
        display_show(f);
        for(;;)wait_ms(250);
    }
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    display_set_fps_limit(fminf(30.f,display_get_refresh_rate()*.5f));
    joypad_init();
    rdpq_init();
    static Game g;
    start_game(&g);
    g.clock.source=13*3600;
    g.cue=MUSIC_NONE;
    scene_init();
    sound_init();
    kernel_init();

    Boutique shop;
    Wardrobe clothes;
    wardrobe_init(&clothes);
    boutique_open(&shop);
    enum { TRIAL_MONEY=8500 };
    uint32_t wallet=TRIAL_MONEY;
    float angle=0;
    MenuRepeat last={0};
    uint32_t tick=TICKS_READ();
    for(;;) {
        surface_t *frame=display_get();
        uint32_t now=TICKS_READ();
        float dt=fminf(.08f,(now-tick)/(float)TICKS_PER_SECOND);
        tick=now;
        g.time+=dt;
        joypad_poll();
        joypad_inputs_t in=joypad_get_inputs(JOYPAD_PORT_1);
        joypad_buttons_t btn=in.btn,p=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        float x=btn.d_right-btn.d_left,y=btn.d_up-btn.d_down;
        if(!(x || y)){x=in.stick_x/75.f;y=in.stick_y/75.f;}
        if(btn.l || btn.r){x=btn.r-btn.l;y=0;}
        MenuInput key=menu_keys(&last,x,y,0,p.a,p.b,p.start,p.z,dt);
        // Refill only the trial wallet after leaving. This lets testers
        // buy the whole rack and still exercise insufficient funds.
        if(shop.screen==BOUTIQUE_LEAVE && key.z) {
            wallet=TRIAL_MONEY;
            g.sfx=SFX_READ_TEXT_2;
        } else g.sfx=boutique_input(&shop,&clothes,&wallet,key);
        float target=shop.turn*.52359878f;
        angle+=remainderf(target-angle,6.28318531f)*fminf(1,dt*15);
        angle=remainderf(angle,6.28318531f);
        sound_update(&g);
        boutique_scene(&g,frame,&shop,angle);
        boutique_hud(frame,&shop,&clothes,wallet);
        display_show(frame);
    }
}
