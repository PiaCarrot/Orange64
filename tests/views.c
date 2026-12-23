// Visual regression harness. Deliberately absent from the playable ROM.
// D-pad right / left step through shots, up and down skip five at a time.
#include "../src/scene.h"

typedef struct {
    float x,z,yaw,dir,tilt,dist;
    int role,dialog; // Put an islander on the beach for a portrait.
} View;
#define PORTRAIT(n) {11.5f,45.5f,.1f,.24f,.166f,3.32f,n,-1}
#define FIELD(x,z,a,f) {x,z,a,f,DEFAULT_PITCH,DEFAULT_DISTANCE,0,-1}
#define OVER(x,z,a,f) {x,z,a,f,DEFAULT_PITCH,HIGH_DISTANCE,0,-1}

#define AIR(x,z,a,t,d) {((x)-WEST-.5f)/2,((z)-.5f)/2,a,.18f,t,d,0,-1}

static const View shots[]={
    PORTRAIT(0), PORTRAIT(1), PORTRAIT(2), PORTRAIT(3), PORTRAIT(4), PORTRAIT(5),
    {57.5f,67.5f,1.69f,.28f,.22f,CLOSE_DISTANCE,0,-1},
    {57.5f,67.5f,3.16f,.28f,.22f,CLOSE_DISTANCE,0,-1},
    {57.5f,67.5f,5.02f,.28f,.22f,CLOSE_DISTANCE,0,-1},
    {57.5f,67.5f,.17f,.47f,.235f,CLOSE_DISTANCE,0,-1},
    FIELD(57.5f,67.5f,1.16f,1.4f), FIELD(34.5f,68.5f,-.19f,.05f),
    FIELD(11.5f,45.5f,.56f,.80f), FIELD(50.5f,69.5f,.37f,.92f),
    FIELD(54.25f,78.9f,-.38f,1.57f), FIELD(66,77,-.664f,1.57f),
    FIELD(71.5f,76.5f,-.23f,.19f), FIELD(75.3f,65.8f,.92f,-.98f),
    FIELD(24.0f,70.2f,-.72f,-.44f), FIELD(14.5f,68.5f,-.37f,.07f),
    FIELD(26.5f,76.4f,.16f,.65f), FIELD(18.5f,84.5f,.18f,.7f),
    FIELD(10.5f,55.5f,0,3.14f), FIELD(16.5f,39.5f,.32f,2.7f),
    FIELD(13.5f,21.5f,-.39f,-.6f), FIELD(20.5f,7.5f,.49f,2.71f),
    OVER(57.5f,68.5f,-.43f,.1f), OVER(34.5f,68.5f,-.43f,.1f),
    OVER(10.5f,43.5f,-.4f,.2f), OVER(46.5f,69.5f,-1.35f,.73f),
    FIELD(63.5f,87.5f,.4f,.4f), FIELD(60.5f,95.5f,-1.101f,-.2f),
    FIELD(17.5f,92.5f,.338f,.61f), FIELD(20.5f,60.5f,1.1f,1.62f),
    FIELD(59.5f,71.5f,.72f,1.123f), FIELD(40.5f,68.5f,1.59f,1.57f),
    FIELD(57.5f,67.5f,.49f,.73f), FIELD(57.5f,67.5f,1.01f,1.25f),
    FIELD(57.5f,67.5f,-.54f,-.30f), FIELD(57.5f,67.5f,1.27f,1.5f),
    FIELD(34.5f,68.5f,-1.25f,-1.01f), FIELD(34.5f,68.5f,1.15f,1.39f),
    FIELD(57.5f,67.5f,.91f,1.15f), FIELD(34.5f,68.5f,-.66f,-.42f),
    {73.57f,72.96f,1.33f,-1.48f,.116f,4.56f,0,-1},
    {74.04f,73.88f,.921f,-1.46f,.159f,6.9f,0,-1},
    {72.34f,76.4f,.127f,-.22f,.098f,9.0f,0,-1},
    {71.51f,74.4f,-.015f,-.11f,.14f,17.25f,0,-1},
    // Check that all seven signs have actual wooden sides and backs.
    AIR(158.32f,132.6f,-.066f,.135f,4.33f),
    AIR(158.32f,132.6f,-.49f,.178f,4.33f),
    AIR(158.32f,132.6f,2.78f,.165f,4.33f),
    AIR(158.32f,132.6f,-.025f,.24f,7.55f),
    AIR(166.2f,152.5f,.23f,.182f,4.33f),
    AIR(186.2f,148.4f,-.55f,.16f,4.33f),
    AIR(150.6f,146.3f,.36f,.16f,5.6f),
    AIR(116.4f,135.65f,.13f,.16f,4.33f),
    AIR(100.6f,144.35f,.16f,.16f,4.33f),
    AIR(60.65f,169.4f,.26f,.135f,4.33f),
    // Entrance trails, dense southern woods, clearings and the beach.
    AIR(101.35f,151.5f,3.15f,.21f,7.55f),
    AIR(101.6f,152.7f,2.93f,.20f,4.33f),
    AIR(101.5f,158.35f,.20f,.18f,7.55f),
    AIR(87.3f,163.65f,-.2f,.18f,10.f),
    AIR(82.3f,180.35f,.07f,.15f,9.22f),
    AIR(169.5f,169.4f,3.1f,.23f,7.55f),
    AIR(169.5f,173.15f,-2.92f,.23f,4.33f),
    AIR(169.5f,177.25f,.12f,.19f,7.55f),
    AIR(164.f,185.15f,-.13f,.22f,10.f),
    AIR(145.9f,185.f,.67f,.28f,10.f),
    // Whirlpool mouths and board stance from the shore and open water.
    AIR(53.2f,22.7f,.31f,.39f,8.65f),
    AIR(53.35f,21.4f,-.44f,.54f,4.35f),
    AIR(53.22f,17.2f,2.905f,.265f,8.f),
    AIR(209.05f,137.05f,.16f,.44f,7.2f),
    AIR(209.4f,132.6f,-2.85f,.58f,4.65f),
    AIR(72.5f,21.f,.31f,.16f,4.33f),
    AIR(72.5f,21.f,-1.05f,.19f,4.33f),
    AIR(72.5f,21.f,1.43f,.22f,4.33f),
    AIR(72.5f,21.f,2.97f,.29f,4.33f),
    AIR(72.5f,21.f,-2.12f,.22f,4.33f),
    // Follow the grass/cliff join across the approach and high plateau.
    AIR(49.25f,172.4f,.29f,.06f,8.f),
    AIR(46.5f,173.5f,.77f,.22f,15.5f),
    AIR(42.25f,175.25f,.18f,.08f,11.9f),
    AIR(43.55f,162.f,1.74f,.055f,9.f),
    AIR(37.25f,179.05f,.5f,.079f,13.8f),
    // Potion in grass, beach glass, and the breaker line by the inlet.
    AIR(65.0f,137.8f,.15f,.20f,4.58f),
    AIR(64.9f,138.0f,.19f,.22f,7.55f),
    AIR(63.7f,139.0f,-.47f,.176f,10.9f),
    AIR(90.7f,13.9f,-.11f,.18f,4.63f),
    AIR(90.7f,13.9f,.68f,.23f,7.55f),
    AIR(72.5f,21.f,.34f,.23f,9.f),
    AIR(76.5f,10.f,2.4f,.19f,9.65f),
    AIR(113.5f,177.f,-.18f,.19f,8.65f),
    AIR(202.5f,139.5f,-.36f,.14f,13.f),
    AIR(96.4f,64.5f,1.89f,.34f,8.1f),
    // Check both sides of the terraced paths at walking and map height.
    AIR(95.6f,149.6f,.19f,.16f,8.f),
    AIR(90.f,149.f,-.32f,.09f,22.f),
    AIR(96.35f,144.8f,2.90f,.375f,9.f),
    AIR(105.4f,140.1f,1.30f,.20f,8.65f),
    AIR(99.8f,143.7f,.92f,.135f,20.f),
    AIR(88.2f,172.65f,-.18f,.22f,9.f),
    AIR(87.f,169.f,.36f,.15f,18.f),
    AIR(172.4f,180.9f,.65f,.15f,10.f),
    AIR(170.3f,133.2f,.76f,.23f,10.f),
    AIR(119.f,177.4f,-.14f,.12f,15.f),
    // Look down the road, toward the coast and into the wooded banks.
    AIR(146.f,137.4f,1.24f,.14f,9.f),
    AIR(116.f,137.6f,1.81f,.24f,9.f),
    AIR(117.5f,137.5f,-.19f,.24f,10.f),
    AIR(105.5f,149.f,-1.2f,.15f,14.f),
    AIR(160.f,136.f,-.56f,.16f,21.f),
    AIR(71.5f,91.5f,.56f,.22f,10.f),
    AIR(153.6f,164.f,-.25f,.24f,14.f),
    AIR(156.3f,138.f,-1.74f,.157f,8.f),
    AIR(162.5f,135.5f,1.16f,.238f,7.55f),
    AIR(24.5f,164.5f,.05f,.157f,12.f),
    AIR(25.f,164.f,.32f,.012f,41.f),
    AIR(22.5f,170.4f,-.26f,.05f,39.f),
    AIR(26.5f,174.f,-.74f,-.19f,32.f),
    AIR(9.5f,180.5f,-.57f,.21f,9.f),
    AIR(46.5f,173.5f,.77f,.22f,15.5f),
    // Walk in from the east and look back from the water.
    AIR(53.5f,169.6f,1.57f,.123f,7.55f),
    AIR(45.5f,169.6f,1.23f,.208f,7.55f),
    AIR(25.5f,188.5f,-.4f,.27f,11.f),
    AIR(26.5f,191.f,.19f,-.4f,17.9f),
    AIR(19.5f,165.f,-.308f,.096f,34.f),
    // Whole headland, flight line, hangar doors and control tower.
    AIR(22.6f,168.5f,-.298f,.093f,43.0f),
    { -14.5f,82.5f,-.25f,.22f,.182f,9.f,0,-1},
    { -11.0f,79.0f,.36f,.6f,.214f,9.f,0,-1},
    { -14.5f,77.5f,-.16f,.17f,.16f,7.2f,0,-1},
    { -4.5f,80.f,.88f,.19f,.27f,12.25f,0,-1},
    // Front, patio and overhead views of the east entrance.
    {73.07f,73.10f,1.49f,-1.47f,.152f,5.9f,0,-1},
    {73.37f,74.13f,.94f,-1.94f,.174f,7.0f,0,-1},
    {71.80f,75.26f,.005f,-.54f,.33f,13.4f,0,-1},
    {71.8f,77.61f,-.02f,-.17f,.11f,7.65f,0,-1},
    // D-left from the portrait selects the exteriors, starting at Home.
    FIELD(56.5f,65.97f,.38f,1.03f), FIELD(56.5f,68.5f,-.58f,.25f),
    OVER(74.5f,75.5f,.62f,.52f), FIELD(3.75f,85.5f,-.38f,-.06f),
    FIELD(46.5f,81.5f,-.45f,.17f), FIELD(62.5f,78.5f,.35f,.54f),
    {69.3f,76.5f,-.48f,.08f,.152f,8.37f,0,-1},
    {72.11f,77.85f,.09f,.28f,.151f,8.2f,0,-1},
    OVER(57.5f,67.5f,-.33f,.24f), FIELD(58.5f,67.5f,.39f,.55f),
    FIELD(57.5f,67.5f,0,.14f)
};

int main(void) {
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();
    rtc_init();
    rdpq_init();
    Game game;
    start_game(&game);
    time_t stamp=time(NULL);
    game.clock.hardware=rtc_get_source()!=RTC_SOURCE_NONE;
    island_sync(&game.clock,stamp,stamp);
    scene_init();
    hud_init();
    int shot=0,n=sizeof(shots)/sizeof(*shots);
    bool turntable=false,benchmark=false;
    int serial=0;
    for (;;) {
        surface_t *frame=display_get();
        joypad_poll();
        joypad_buttons_t p=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        shot=(shot+n+p.d_right-p.d_left+5*(p.d_down-p.d_up))%n;
        if (p.a) {turntable=!turntable;shot=0;}
        if(p.start) {benchmark=!benchmark;shot=10;}
        const View *v=&shots[shot];
        game.x=WEST+v->x*2+.5f;game.z=v->z*2+.5f;
        game.yaw=v->yaw;game.tilt=v->tilt;game.facing=v->dir;
        game.costume=v->role;
        game.distance=v->dist;game.time=8.31f;game.title_time=0;
        game.dialog=v->dialog;
        if(shot>=6 && !turntable && !benchmark) {
            joypad_buttons_t b=joypad_get_buttons(JOYPAD_PORT_1);
            if(b.r)game.dialog=9;
            if(b.l)game.dialog=11;
            if(b.z)game.dialog=7;
            if(b.b)game.dialog=10;
        }
        game.area=area_at(game.x,game.z);
        game.sailing=tile(game.x,game.z)=='~';
        game.taken=shot<6?UINT64_MAX:0;
        if(!turntable && !benchmark && shot<6) {
            joypad_buttons_t b=joypad_get_buttons(JOYPAD_PORT_1);
            game.time=4.31f;
            if(b.c_right) game.facing=1.67f;
            if(b.c_left) game.facing=-.67f;
            if(b.c_up) game.facing=3.25f;
            if(b.c_down) game.facing=.1f;
            if(b.c_right && b.c_down) game.facing=.87f;
            if(b.c_left && b.c_up) game.facing=2.46f;
            if(b.c_right && b.c_up) game.facing=-1.47f;
            if(b.c_left && b.c_down) game.facing=-2.26f;
            if(b.l) game.distance=DEFAULT_DISTANCE;
            if(b.r) game.distance=2.84f;
            if(b.l && b.r) game.distance=5.78f;
            if(b.z) game.time=6.13f+19.14f-game.costume*1.71f;
            if(b.b) game.time=3.3f;
            game.long_idle_mix=b.b && b.z;
            game.idle_variant=b.r && b.l?HANDS_ON_HIPS:WRISTBAND;
            if(game.long_idle_mix) {
                game.time=4.38f;
                game.long_idle=.4f;
            }
        }
        if(turntable) {
            joypad_buttons_t b=joypad_get_buttons(JOYPAD_PORT_1);
            game.x=WEST+115.5f;game.z=135.5f;game.yaw=.91f;
            game.facing=.97f+(shot%12)*.5235988f;
            game.tilt=DEFAULT_PITCH;
            game.distance=b.r?CLOSE_DISTANCE:b.l?HIGH_DISTANCE:DEFAULT_DISTANCE;
            game.costume=(shot/12)%3;
            game.stride=b.b||b.z;
            game.gait=b.b;
            game.long_idle_mix=b.c_up;
            game.long_idle=(shot%12)/12.f;
            game.speed=b.b?7.5f:0;
            game.phase=(shot%12)*.523599f;
            game.sailing=false;
            game.taken=UINT64_MAX;
            if(b.c_down || b.c_up) game.facing=.93f;
            if(b.c_left) game.facing=2.48f;
            if(b.c_right) game.facing=-.74f;
        }
        if(benchmark) {
            game.stride=game.gait=1;
            game.speed=7.5f;
            game.time+=serial*.057f;
            game.phase=(serial%12)*.5235988f;
        }
#ifdef MEASURE_LAYER
        extern int layer;
        layer=shot-10;
        game.x=WEST+115.5f;game.z=135.5f;
        game.yaw=.91f;game.facing=1.15f;
        game.distance=DEFAULT_DISTANCE;
        game.tilt=DEFAULT_PITCH;
        game.sailing=false;
#endif
        scene_draw(&game,frame);
        hud_draw(&game,frame);
        if(benchmark) {
            // Encode the number of completed game renders into the frame.
            // Repeated VIs display this same number. The marker is QA-only.
            serial++;
            uint16_t *pixels=frame->buffer;
            for(int y=5;y<9;y++) for(int x=12;x<60;x++)
                pixels[y*320+x]=(serial & (1<<((x-12)/4))) ? 0xffff:1;
        }
        display_show(frame);
    }
}
