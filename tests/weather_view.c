// Camera pairs for timing and native captures. No instrumentation in the game.
#include "../src/scene.h"
#include "../src/light.h"

typedef struct {float x,z,yaw,tilt;} Look;
static const Look view[]={
    {71.5f,91.5f,.56f,.085f},
    {17.5f,169.5f,2.89f,.085f},
    {117.5f,137.5f,-.19f,DEFAULT_PITCH},
    {163.5f,135.5f,1.16f,DEFAULT_PITCH},
    {73.5f,60.5f,2.1f,.085f},
    {109.5f,75.5f,-.65f,DEFAULT_PITCH},
    {31.4375f,171.25f,.54f,DEFAULT_PITCH},
    {71.5f,148.5f,.48f,DEFAULT_PITCH},
};
enum { LOOKS=sizeof(view)/sizeof(*view), TICKS=6 };

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    Game g;
    start_game(&g);
    scene_init();
    hud_init();
    kernel_init();
    unsigned shot=0,tick=0;
    for(;;) {
        surface_t *f=display_get();
        unsigned site=shot%LOOKS;
        int kind=shot/LOOKS;
        const Look *v=&view[site];
        g.x=v->x;g.z=v->z;g.area=area_at(g.x,g.z);
        g.yaw=v->yaw;g.tilt=v->tilt;g.facing=g.yaw+.3f;
        g.distance=site>=6?HIGH_DISTANCE:DEFAULT_DISTANCE;
        g.sailing=ground_at(g.x,g.z)=='~';
        g.clock.source=3600*(kind<=SKY_STARFALL || site==5?22:12);
        g.weather.visible=kind;
        g.weather.strength=kind?1:0;
        g.weather.age=(kind==SKY_STORM && site==4?8.78f:1.28f)+.033333f*tick;
        g.title_time=0;
        g.time=shot*3.f;
        if(!tick)light_update(&g);
        g.time+=1.9f+.033333f*tick;
        uint32_t start=TICKS_READ();
        scene_draw(&g,f);
        uint32_t work=TICKS_READ()-start;
        unsigned words[]={0x951,shot,tick,work*10000.f/TICKS_PER_SECOND,SKY_WEATHERS*LOOKS};
        uint16_t *px=f->buffer;
        for(int k=0;k<5;k++)for(int i=0;i<12;i++) {
            uint16_t c=words[k]&(1u<<i)?0xffff:1;
            for(int x=0;x<4;x++)px[12+k*48+i*4+x]=c;
        }
        if(++tick==TICKS) {tick=0;if(++shot==SKY_WEATHERS*LOOKS)shot=0;}
        display_show(f);
    }
}
