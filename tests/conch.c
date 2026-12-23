// Production beach positions, camera and reach curve. D-pad advances.
#include "../src/scene.h"
#include <math.h>
int main(void) {
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();
    rdpq_init();
    Game game;
    start_game(&game);
    scene_init();
    hud_init();
    int shot=0;
    for(;;) {
        surface_t *frame=display_get();
        joypad_poll();
        joypad_buttons_t p=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        shot=(shot+10+p.d_right-p.d_left)%10;
        int i=shot==2 || shot==8?11:12;
        float x=spots[i].x+.5f,z=spots[i].z+.5f;
        game.x=x-.96f;game.z=z+.84f;
        game.yaw=shot==2?-.68f:shot==3?1.45f:shot==4?-2.72f:.24f;
        game.facing=2.31f;
        game.area=area_at(game.x,game.z);
        game.sailing=false;
        game.title_time=game.time=0;
        game.tilt=shot==9?.82f:.36f;
        game.distance=shot==1?DEFAULT_DISTANCE:CLOSE_DISTANCE;
        game.gathering=shot==5 || shot==6 || shot==7;
        if(game.gathering) {
            game.x=x-.474f;
            game.z=z+.416f;
        }
        game.dialog=game.gathering?i:-1;
        game.reach=game.gathering?.24f+.178f*(shot-5):0;
        game.time=4.68f;
        game.framing=0;
        if(shot==0 || shot==3 || shot==4 || shot==9) {
            game.distance=1.83f;
            game.framing=1.73f;
            game.talk_x=(x-game.x)/game.framing;
            game.talk_z=(z-game.z)/game.framing;
            game.tilt+=.11f;
        }
        scene_draw(&game,frame);
        hud_draw(&game,frame);
        display_show(frame);
    }
}
