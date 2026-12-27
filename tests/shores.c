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
    {VALENCIA,163,135,1.16f,.21f,8},
    {ROUTE53,84,96,-1.48f,.33f,9},{ROUTE53,104,88,.26f,.28f,10},
    {ROUTE54,133,16,.18f,.25f,12},{ROUTE54,134,54,-.31f,.32f,10},
    {MANDARIN,96,128,-.39f,.25f,9},{MANDARIN,113,147,.34f,.38f,13},
    {MANDARIN,101,166,-.03f,.24f,9},{ROUTE68_SOUTH,110,97,.19f,.34f,11},
    {MILLSWEET,103,61,.21f,.27f,12},{MILLSWEET,110,49,-.19f,.31f,10},
    {MILLSWEET,82,45,.44f,.36f,8},{SUNBURST,84,189,.06f,.49f,9},
    {SUNBURST,89,136,.35f,.26f,10},{SUNBURST,127,151,-.25f,.36f,13},
    {CRYSTAL_1F,52,50,.11f,.34f,11},{CRYSTAL_1F,31,16,-.22f,.32f,7},
    {CRYSTAL_B1F,174,36,.07f,.25f,9},{CRYSTAL_B1F,182,56,.19f,.39f,7},
    {CRYSTAL_GATE,113,94,-.13f,.41f,11},{CRYSTAL_B2F,44,197,.21f,.39f,12},
    {CRYSTAL_TREASURE,176,182,-.09f,.76f,8},{ROUTE55,49,82,.11f,.29f,7},
    {ROUTE55,59,125,.31f,.29f,9},{ROUTE55,110,91,-.48f,.28f,11},
    {ROUTE55_COVE,56,39,.25f,.37f,12},{PINKAN,149,121,-.84f,.29f,8},
    {PINKAN,161,123,.27f,.30f,8},{PINKAN,167,142,.09f,.32f,9},
    {PINKAN,149,154,-.37f,.38f,11},{PINKAN,188,136,.77f,.34f,11},
    // All 25 eastern landings with their natural camera, plus close
    // views across the escarpments, behind the Gym and on the ice.
    {.area=ROUTE56_WEST},{.area=FUKUHARA},{FUKUHARA,164,103,-.61f,.15f,10.4f},
    {.area=ROUTE56_EAST},{ROUTE56_EAST,49,127,.06f,.24f,8.2f},
    {.area=KINNOW},{.area=ROUTE57},{.area=OVALE},{.area=GRAPEFRUITS},
    {.area=ROUTE58},{.area=ROUTE58_EAST},{.area=NAVEL},
    {NAVEL,162,89,-.52f,.26f,8.4f},{NAVEL,156,98,.57f,.25f,8.5f},
    {NAVEL,197,105,.93f,.24f,10.2f},{NAVEL,135,87,-.23f,.22f,10.2f},
    {.area=ROUTE59},{.area=MORO},{.area=FUKUHARA_1F},{.area=FUKUHARA_TUNNEL},
    {.area=FUKUHARA_2F},{.area=FUKUHARA_B1F},{.area=FUKUHARA_B2F},{.area=FUKUHARA_B3F},
    {.area=FUKUHARA_PAST},{.area=FUKUHARA_2F_PAST},
    {.area=NAVEL_1F},{NAVEL_1F,63,71,0,.36f,8.4f},
    {.area=NAVEL_2F},{NAVEL_2F,138,53,0,.38f,9.5f},
    {.area=NAVEL_B1F},{.area=NAVEL_GYM},
    {TANGELO,78,137,.16f,.28f,10}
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
            if(s->distance) {
                g.x=s->x+.5f;g.z=s->z+.5f;
                g.yaw=s->yaw;g.tilt=s->tilt;g.distance=s->distance;g.facing=.13f;
            }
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
