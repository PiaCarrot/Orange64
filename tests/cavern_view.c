// Draw the same instant with and without the player. The diagnostic
// cartridge alone wraps actor_draw_field, leaving her shadow in place.
#include "../src/scene.h"
#include "../src/monsters.h"
#include <string.h>
#include <math.h>
static bool skip_hero;
void __real_actor_draw_field(const Game *,int,float,float,float,float,bool,bool,bool,float,FieldStance,float *);
void __wrap_actor_draw_field(const Game *g,int role,float x,float y,float z,float dir,
                             bool speaks,bool far,bool across,float step,FieldStance stance,float *lips) {
    static float last_lips[6];
    if(skip_hero && role==ACT_ORANGE) {
        if(lips)memcpy(lips,last_lips,sizeof(last_lips));
        return;
    }
    __real_actor_draw_field(g,role,x,y,z,dir,speaks,far,across,step,stance,lips);
    if(lips && role==ACT_ORANGE)memcpy(last_lips,lips,sizeof(last_lips));
}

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
    {ALTERING_CAVE,95,91,3.14159f,.36f,8},
    {ALTERING_CAVE,139,119,1.88000f,0.480f,7.500f},
    {ALTERING_CAVE,101,117,3.14159f,.36f,8},
    {ALTERING_CAVE,119,115,3.14159f,.36f,16},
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
    // Shelf ends, stair cheeks, waterfalls, both cave mouths and the vault.
    {CRYSTAL_1F,15,21,.15f,.36f,9},
    {CRYSTAL_1F,29,15,-1.17f,.36f,8},
    {CRYSTAL_1F,31,16,-.22f,.32f,7},
    {CRYSTAL_1F,21,24,-.1f,.36f,11},
    {CRYSTAL_1F,35,50,3.14159f,.34f,8},
    {CRYSTAL_1F,41,44,2.23f,.36f,7},
    {CRYSTAL_1F,45,15,-.03f,.36f,9},
    {CRYSTAL_1F,52,50,.11f,.34f,11},
    {CRYSTAL_B1F,158,41,.37f,.35f,10},
    {CRYSTAL_B1F,160,46,-.1f,.35f,9},
    {CRYSTAL_B1F,174,36,.07f,.25f,9},
    {CRYSTAL_B1F,182,56,.19f,.39f,7},
    {CRYSTAL_GATE,103,91,3.14159f,.36f,9},
    {CRYSTAL_GATE,129,111,3.14159f,.36f,9},
    {CRYSTAL_GATE,113,94,-.13f,.41f,11},
    {CRYSTAL_GATE,117,99,.08f,.34f,10},
    {CRYSTAL_GATE,117,110,-.12f,.29f,8},
    {CRYSTAL_B2F,44,189,-.43f,.36f,9},
    {CRYSTAL_B2F,45,155,.14f,.29f,8},
    {CRYSTAL_B2F,46,200,3.14159f,.36f,10},
    {CRYSTAL_B2F,44,197,.21f,.39f,12},
    {CRYSTAL_TREASURE,176,182,-.09f,.76f,8},
    {CRYSTAL_TREASURE,173,164,3.14159f,.43f,13},
    {CRYSTAL_TREASURE,176,177,3.14159f,.43f,8},
    {CRYSTAL_TREASURE,173,169,.37f,.36f,7},
    {CRYSTAL_TREASURE,169,170,-1.56f,.36f,8},
    {CRYSTAL_TREASURE,179,168,-.81f,.36f,8},
    // The tunnel, short internal edges and ladders on both sides of a warp.
    {FUKUHARA_1F,39,17,3.14159f,.36f,9},
    {FUKUHARA_1F,21,35,3.14159f,.24f,10},
    {FUKUHARA_1F,21,35,-.25f,.24f,10},
    {FUKUHARA_TUNNEL,109,13,3.14159f,.36f,8},
    {FUKUHARA_TUNNEL,93,13,.15f,.24f,9},
    {FUKUHARA_TUNNEL,123,24,.16f,.24f,8},
    {FUKUHARA_2F,161,21,3.14159f,.24f,8},
    {FUKUHARA_B1F,71,129,.1f,.24f,10},
    {FUKUHARA_B1F,29,74,3.14159f,.36f,11},
    {FUKUHARA_B1F,71,127,-.15f,.36f,9},
    {FUKUHARA_B2F,142,102,3.14159f,.36f,9},
    {FUKUHARA_B2F,123,136,.24f,.36f,9},
    {FUKUHARA_B2F,129,101,-.87f,.34f,10},
    {FUKUHARA_B2F,161,101,.02f,.31f,8},
    {FUKUHARA_B3F,31,187,.1f,.32f,9},
    {FUKUHARA_B3F,31,187,3.14159f,.32f,9},
    {FUKUHARA_2F_PAST,125,53,3.14159f,.32f,8},
    // Ice beds, three floor holes, entry walls and the basement returns.
    {NAVEL_1F,17,71,3.14159f,.36f,10},
    {NAVEL_1F,63,71,0,.36f,8.4f},
    {NAVEL_1F,57,31,1.41f,.35f,9},
    {NAVEL_2F,138,53,0,.38f,9.5f},
    {NAVEL_2F,138,87,3.14159f,.36f,8},
    {NAVEL_2F,123,76,3.14159f,.34f,8},
    {NAVEL_2F,103,69,3.14159f,.34f,8},
    {NAVEL_B1F,57,131,.11f,.24f,9},
    {NAVEL_B1F,57,128,1.18f,.24f,9},
    {NAVEL_B1F,99,167,.09f,.34f,8},
    // The outer ice apron from above, the chipped shafts at close range
    // and ladders on the near side of the camera's line of sight.
    {NAVEL_1F,16,30,-1.21f,.33f,6},
    {NAVEL_1F,18,30,3.14159f,.36f,17.9f},
    {NAVEL_2F,136,30,.89f,.42f,7},
    {NAVEL_2F,137,89,3.14159f,.36f,17.9f},
    {NAVEL_B1F,57,126,-1.94f,.36f,17.9f},
    {FUKUHARA_B3F,31,188,.11f,.24f,6},
    {FUKUHARA_B1F,71,128,.25f,.24f,7},
    {FUKUHARA_B2F,161,101,.11f,.72f,16},
    {CRYSTAL_1F,31,17,.31f,.31f,6},
    {CRYSTAL_B1F,159,40,3.14159f,.24f,9},
    {CRYSTAL_B2F,46,188,.81f,.36f,10},
};
// Revisit the opening shot after every district swap.
enum { SITES=sizeof(views)/sizeof(*views),COUNT=SITES+1,TICKS=6 };
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    static Game g;
    static Adventure a;
    start_game(&g);
    adventure_init(&a,&g,8);
    adventure_quick(&a,&g);
    g.clock.source=43200;
    scene_init();
    hud_init();
    sound_init();
    kernel_init();
    int shot=0,tick=0;
    for (;;) {
        surface_t *f=display_get();
        const Site *s=&views[shot%SITES];
        uint32_t start=TICKS_READ();
        if(!tick) {
            monsters_unload();
            field_arrive(&g,s->area);
            g.crossing=false;
            g.x=s->x+.5f;g.z=s->z+.5f;
            g.yaw=s->yaw;g.tilt=s->tilt;g.distance=s->distance;g.facing=.13f;
            g.title_time=0;g.sailing=tile(g.x,g.z)=='~';
            g.clock.source=43200;
            island_flags(&a,&g);
            assert(!solid(tile(g.x,g.z)));
        }
        skip_hero=tick==TICKS-2;
        g.time=(tick+8-(tick==TICKS-1))*.0333333f;
        sound_update(&g);
        scene_draw(&g,f);
        uint32_t work=TICKS_READ()-start;
        heap_stats_t heap;
        sys_get_heap_stats(&heap);
        unsigned words[]={2048+shot,tick,work*10000.f/TICKS_PER_SECOND,
                          (heap.free>>10),g.area,field_district,s->distance*100.f,skip_hero,COUNT};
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
