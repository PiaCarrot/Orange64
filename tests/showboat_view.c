// Isolated Showboat and pier. Press A to advance or B to go back.
#include "../src/scene.c"

typedef struct {
    float x,y,z,bearing,pitch,distance;
    bool actor,night;
} PortView;
static const PortView views[]={
    {174,4.41f,96,3.14f,.28f,30,false,false},
    {175,4.33f,96,2.36f,.19f,27,false,false},
    {173,4.41f,96,-2.16f,.20f,27,false,false},
    {175,4.21f,96,.83f,.156f,28,false,false},
    {176,2.4f,84,3.14f,.24f,7.5f,true,false},
    {176,2.4f,90,3.14f,.23f,7.5f,true,false},
    {176,2.45f,92.62f,3.14f,.19f,5.6f,true,false},
    {173,2.4f,92,1.53f,.32f,7.5f,true,false},
    {176,2.4f,91,0,.47f,7.5f,true,false},
    {185,2.4f,84,2.83f,.246f,7.6f,true,false},
    {174,4.35f,96,-2.39f,.56f,26,false,true},
    {176,2.42f,91,3.14f,.226f,6.8f,true,true},
    {175,3.5f,92,3.14f,1.2f,31,false,false},
    {175,3.5f,95,1.56f,.165f,27,false,false},
    {175,3.5f,95,-1.56f,.165f,27,false,false}
};
// Local field x/z, rider altitude before automatic roof clearance.
// Rows with the actor flag use the actual mounted chase view.
static const PortView approaches[]={
    {175,12,124,0,.41f,8,false,false},
    {173,20,110,.37f,.67f,8,false,false},
    {146,32,114,-.36f,.65f,8,false,false},
    {168,11.5f,91,0,.59f,8,false,false},
    {145.5f,11.5f,79.5f,0,.69f,8,false,false},
    {145.5f,11.5f,79.5f,-2.08f,.49f,8,false,false},
    {123,12,50,-1.44f,.88f,8,false,false},
    {164,11.5f,37,3.14f,1.1f,8,false,false},
    {191,18,53,2.23f,.58f,8,false,false},
    {185,11.5f,117,.55f,.33f,8,false,true},
    {152,22,94,0,.53f,8,false,true},
    {175,11.5f,121,0,.45f,8,true,false},
    {145.5f,11.5f,79.5f,0,.53f,8,true,false},
    {163,11.5f,46,3.14f,.79f,8,true,false},
    // Western beach, northwest bend, northern tree line and a low
    // mounted approach over the crest towards the harbour.
    {79,12,86,-.49f,.55f,8,false,false},
    {91,12,7,-2.42f,.63f,8,false,false},
    {156,12,-4,3.14f,.72f,8,false,false},
    {150,11.5f,-6,3.14f,.45f,8,true,false}
};
static void flight(Game *g,surface_t *frame,const PortView *p) {
    Opening o=sky_offset(KINNOW);
    g->mount=(Mount){.kind=RIDE_FLY,.rig=MOUNT_BACK,.species=BD_PIDGEOT,
        .x=o.x+p->x,.z=o.z+p->z,.y=p->y,.heading=p->bearing+3.14159265f-.205f,
        .tilt=p->pitch-.435f,.clock=g->time};
    g->clock.source=(p->night?21:13)*3600;
    if(p->actor) {
        scene_excursion(g,frame);
        return;
    }
    light_update(g);
    AirView *atlas=air_prepare();
    float h=p->y+air_rise(&atlas->index,&g->mount);
    begin_stage(g,frame,P(0,h,0),p->bearing,p->pitch,p->distance,54,true);
    air_land(&g->mount,atlas);
    begin_models();
    houses_air_draw();
    finish_display();
    resident_ride=RIDE_FLY;
}
static void harbour(Game *g,surface_t *frame,const PortView *p) {
    g->mount=(Mount){0};
    g->x=p->actor?p->x:176;
    g->z=p->actor?p->z:79;
    g->clock.source=(p->night?21:13)*3600;
    light_update(g);
    begin_stage(g,frame,P(p->x-origin_x,p->y,p->z-origin_z),p->bearing,p->pitch,p->distance,54,true);
    travel_fog(light.fog,24,88);
    travel_ocean(0,0,0);
    floor_rect(150,1,74,40,12,0xc3b8af);
    floor_rect(164,1,90,20,4,0xe9b07d);
    floor_rect(174,1,86,4,4,0xe9b07d);
    unsigned old=field_district;
    field_district=DIST_KINNOW;
    showboat_draw();
    field_district=old;
    begin_models();
    rdpq_mode_fog(0);t3d_fog_set_enabled(false);
    if(p->actor) {
        actors_begin();
        actor_draw(g,ACT_ORANGE,p->x-origin_x,1,p->z-origin_z,0,false,false);
    }
    finish_display();
}
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    static Game g;
    start_game(&g);
    scene_init();kernel_init();
    enum { GROUND=sizeof(views)/sizeof(*views),VIEWS=GROUND+sizeof(approaches)/sizeof(*approaches) };
    unsigned n=0;
    for(;;) {
        surface_t *frame=display_get();
        joypad_poll();
        joypad_buttons_t p=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        n=(n+VIEWS+p.a-p.b)%VIEWS;
        g.time+=1.f/30;
        if(n<GROUND)harbour(&g,frame,views+n);
        else flight(&g,frame,approaches+n-GROUND);
        display_show(frame);
    }
}
