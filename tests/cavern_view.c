// Exercise the same renderer as the cartridge, including reloading the
// starting island after all the field banks have taken turns in RDRAM.
#include "../src/scene.h"
#include "../src/monsters.h"
#include <string.h>
#include <math.h>
typedef struct {int area,x,z;float yaw,tilt,distance;} Site;
static const Site views[]={
    {ALTERING_CAVE,115,129,0.12000f,0.360f,10.000f},
    {ALTERING_CAVE,95,104,0.38000f,0.340f,9.000f},
    {ALTERING_CAVE,96,116,-0.31000f,0.290f,8.000f},
    {ALTERING_CAVE,117,127,3.14159f,0.210f,7.600f},
    {ALTERING_CAVE,117,130,3.14159f,0.270f,8.500f},
    {ALTERING_CAVE,108,119,0.24000f,0.210f,12.300f},
    {ALTERING_CAVE,115,112,0.37000f,0.380f,10.000f},
    {ALTERING_CAVE,123,111,0.10000f,0.320f,8.700f},
    {ALTERING_CAVE,125,117,2.44000f,0.310f,8.000f},
    {ALTERING_CAVE,96,89,0.01000f,0.350f,9.000f},
    {ALTERING_CAVE,101,97,2.56000f,0.410f,6.000f},
    {ALTERING_CAVE,139,119,1.88000f,0.480f,7.500f},
    {ALTERING_CAVE,85,94,-0.50000f,0.350f,5.400f},
    {ALTERING_CAVE,130,84,2.80000f,0.310f,8.400f},
    {ALTERING_CAVE,93,111,-1.25000f,0.280f,8.000f},
    {ALTERING_CAVE,98,110,0.22000f,0.310f,7.200f},
    {ALTERING_CAVE,115,129,0.00000f,0.240f,8.900f},
    {ALTERING_CAVE,115,129,0.78540f,0.240f,8.900f},
    {ALTERING_CAVE,115,129,1.57080f,0.240f,8.900f},
    {ALTERING_CAVE,115,129,2.35619f,0.240f,8.900f},
    {ALTERING_CAVE,115,129,3.14159f,0.240f,8.900f},
    {ALTERING_CAVE,115,129,3.92699f,0.240f,8.900f},
    {ALTERING_CAVE,115,129,4.71239f,0.240f,8.900f},
    {ALTERING_CAVE,115,129,5.49779f,0.240f,8.900f},
    {ALTERING_CAVE,95,104,0.00000f,0.240f,7.600f},
    {ALTERING_CAVE,95,104,0.78540f,0.240f,7.600f},
    {ALTERING_CAVE,95,104,1.57080f,0.240f,7.600f},
    {ALTERING_CAVE,95,104,2.35619f,0.240f,7.600f},
    {ALTERING_CAVE,95,104,3.14159f,0.240f,7.600f},
    {ALTERING_CAVE,95,104,3.92699f,0.240f,7.600f},
    {ALTERING_CAVE,95,104,4.71239f,0.240f,7.600f},
    {ALTERING_CAVE,95,104,5.49779f,0.240f,7.600f},
    {ALTERING_CAVE,114,119,0.00000f,0.560f,17.900f},
    {ALTERING_CAVE,114,119,1.57080f,0.560f,17.900f},
    {ALTERING_CAVE,114,119,3.14159f,0.560f,17.900f},
    {ALTERING_CAVE,114,119,4.71239f,0.560f,17.900f},
    {ALTERING_CAVE,94,94,0.00000f,0.190f,4.340f},
    {ALTERING_CAVE,94,94,1.57080f,0.190f,4.340f},
    {ALTERING_CAVE,94,94,3.14159f,0.190f,4.340f},
    {ALTERING_CAVE,94,94,4.71239f,0.190f,4.340f},
};
enum { COUNT=sizeof(views)/sizeof(*views),TICKS=6 };
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    static Game g;
    start_game(&g);
    g.clock.source=43200;
    scene_init();
    hud_init();
    sound_init();
    kernel_init();
    int shot=0,tick=0;
    for (;;) {
        surface_t *f=display_get();
        const Site *s=&views[shot%COUNT];
        uint32_t start=TICKS_READ();
        if(!tick) {
            monsters_unload();
            field_arrive(&g,s->area);
            g.crossing=false;
            g.x=s->x+.5f;g.z=s->z+.5f;
            g.yaw=s->yaw;g.tilt=s->tilt;g.distance=s->distance;g.facing=.13f;
            g.title_time=0;g.sailing=tile(g.x,g.z)=='~';
            g.clock.source=shot<COUNT?43200:82980;
        }
        g.time=(tick+8)*.0333333f;
        sound_update(&g);
        scene_draw(&g,f);
        uint32_t work=TICKS_READ()-start;
        heap_stats_t heap;
        sys_get_heap_stats(&heap);
        unsigned words[]={2048+shot,tick,work*10000.f/TICKS_PER_SECOND,
                          (heap.free>>10),g.area,field_district,0,0,COUNT};
        uint16_t *px=f->buffer;
        for(int k=0;k<9;k++)for(int i=0;i<12;i++) {
            uint16_t c=words[k]&(1u<<i)?0xffff:1;
            for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                px[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
        }
        if(++tick==TICKS) {tick=0;if(++shot==COUNT)shot=0;}
        display_show(f);
    }
}
