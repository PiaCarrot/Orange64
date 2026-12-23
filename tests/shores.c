// Exercise the same renderer as the cartridge, including reloading the
// starting island after all the field banks have taken turns in RDRAM.
#include "../src/scene.h"
#include "../src/monsters.h"
#include <string.h>
#include <math.h>
typedef struct {int area,x,z;float yaw,tilt,distance;} Site;
static const Site views[]={
    {TANGELO,78,137,.16f,.28f,10},{TANGELO,61,136,-.33f,.32f,12},
    {TANGELO,53,171,.05f,.11f,6},{TANGELO,43,136,-.07f,.27f,10},
    {ROUTE50,81,95,-.44f,.29f,12},{ROUTE51,167,88,.18f,.35f,13},
    {ROUTE51,149,51,.09f,.23f,10},{JUNGLE,139,141,-.60f,.28f,9},
    {JUNGLE,114,81,.33f,.21f,9},{JUNGLE,140,79,-.20f,.29f,9},
    {ROUTE52,115,187,-.48f,.26f,12},{ROUTE52,116,103,-.29f,.23f,11},
    {MIKAN,119,72,-.20f,.35f,14},{MIKAN,125,40,.16f,.21f,12},
    {MIKAN,126,30,-.17f,.18f,8},{MIKAN,138,53,-.6f,.39f,16},
    {RANCH,85,57,.29f,.30f,9},{RANCH,68,54,.44f,.33f,13},
    {RANCH,69,55,-.28f,.19f,8},{THICKET,113,129,.19f,.26f,10},
    {THICKET,131,98,-.25f,.27f,10},{THICKET,97,92,.24f,.22f,9},
    {ALTERING_CAVE,115,129,.12f,.36f,10},{ALTERING_CAVE,95,104,.38f,.34f,9},
    {ALTERING_CAVE,96,116,-.31f,.29f,8},{HANGAR,17,169,-.19f,.27f,12},
    {NORTH,71,91,.04f,.28f,8},{ROUTE,116,137,.22f,.21f,9},
    {VALENCIA,163,135,1.16f,.21f,8},{TANGELO,78,137,.16f,.28f,10}
};
enum { COUNT=sizeof(views)/sizeof(*views),TICKS=6 };
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    static Game g;
    static Adventure a;
    start_game(&g);
    adventure_init(&a,&g,8);adventure_quick(&a,&g);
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
            island_flags(&a,&g);
        }
        g.time=(tick+8)*.0333333f;
        sound_update(&g);
        scene_draw(&g,f);
        uint32_t work=TICKS_READ()-start;
        heap_stats_t heap;
        sys_get_heap_stats(&heap);
        unsigned words[]={2048+shot,tick,work*10000.f/TICKS_PER_SECOND,
                          (heap.free>>10),g.area,field_district,0,0,2*COUNT};
        uint16_t *px=f->buffer;
        for(int k=0;k<9;k++)for(int i=0;i<12;i++) {
            uint16_t c=words[k]&(1u<<i)?0xffff:1;
            for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                px[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
        }
        if(++tick==TICKS) {tick=0;if(++shot==2*COUNT)shot=0;}
        display_show(f);
    }
}
