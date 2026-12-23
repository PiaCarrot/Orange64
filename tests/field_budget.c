// Hold each view still. The emitted costs count generated meshes, including
// repeated work within a single render. Never linked into the game.
#include "../src/scene.h"
static unsigned fills[3];
#define IW_COUNT_FILL(i) (++fills[i])
#include "../src/scene.c"
#ifdef IW_COAST_TEST
static const struct {int area; float x,z; int partner;} sites[]={
    {HANGAR,31.4375f,171.25f,0},{HANGAR,17.5f,169.5f,0},
    {ROUTE,71.5f,148.5f,0},{ROUTE,117.5f,136.5f,0},
    {VALENCIA,163.5f,135.5f,0},{VALENCIA,154.5f,163.5f,0},
    {VALENCIA,181.5f,167.5f,0},{VALENCIA,177.5f,194.5f,0},
    {NORTH,71.5f,91.5f,0},{NORTH,87.5f,42.5f,0},{NORTH,81.5f,11.5f,0},
    {NORTH,51.5f,29.5f,0},{NORTH,106,5,0},
    {TANGELO,111.5f,149.5f,0},{TANGELO,79,135,0},{TANGELO,65,174,0},
    {ROUTE50,93,77,0},{ROUTE51,143,51,0},{ROUTE51,172,115,0},
    {JUNGLE,139,141,0},{ROUTE52,115,187,0},{MIKAN,125,57,0},
    {MIKAN,124,36,0},{RANCH,85,57,0},{THICKET,113,129,0},
    {ALTERING_CAVE,115.5f,129.5f,0},
    {NORTH,82.5f,.5f,BD_LAPRAS_PARTNER},{ROUTE51,146.5f,115.5f,BD_LAPRAS_PARTNER},
    {ROUTE51,146.5f,110.25f,BD_GHOLDENGO},{NORTH,91.5f,25.5f,BD_LAPRAS_PARTNER},
};
enum { STEPS=12, TICKS=6 };
#else
static const float sites[][2]={
    {31.4375f,171.25f},{17.5f,169.5f},{26.5f,156.5f},{48.5f,173.5f},
    {71.5f,148.5f},{117.5f,136.5f},{134.5f,149.5f},{163.5f,135.5f},
    {154.5f,163.5f},{181.5f,167.5f},{177.5f,194.5f},{71.5f,91.5f}
};
enum { STEPS=16, TICKS=6 };
#endif
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    Game g;
    start_game(&g);
    g.clock.source=43200;
    scene_init();
    hud_init();
    kernel_init();
    unsigned total=STEPS*sizeof(sites)/sizeof(*sites),shot=0,tick=0;
    for (;;) {
        surface_t *f=display_get();
        unsigned row=shot/STEPS,column=shot%STEPS;
#ifdef IW_COAST_TEST
        const typeof(*sites) *site=sites+row;
        if(!tick && !column)field_arrive(&g,site->area);
        g.x=site->x;g.z=site->z;
        g.area=area_at(g.x,g.z);
        g.yaw=column*6.2831853f/STEPS;
        g.distance=DEFAULT_DISTANCE;
        g.tilt=column%2?.118f:site->partner?.16f:DEFAULT_PITCH;
        g.dir=g.facing=site->partner?3.141593f:.24f;
        g.sailing=site->partner || tile(g.x,g.z)=='~';
        g.ride=g.sailing;
        g.mount=(Mount){.kind=site->partner?RIDE_SURF:RIDE_NONE,.species=site->partner,
            .rig=site->partner==BD_GHOLDENGO?MOUNT_COINS:MOUNT_BACK,.blend=1,.clock=.25f};
#else
        g.x=sites[row][0];g.z=sites[row][1];
        g.area=area_at(g.x,g.z);
        g.yaw=column==0?.54f:column==1?.48f:(column-2)*6.2831853f/(STEPS-2);
        g.distance=HIGH_DISTANCE;g.tilt=DEFAULT_PITCH;g.facing=.24f;
#endif
        g.time=(tick+8)*.0333333f;g.title_time=0;
        memset(fills,0,sizeof(fills));
        uint32_t start=TICKS_READ();
        scene_draw(&g,f);
        uint32_t work=TICKS_READ()-start;
        unsigned trees=0;
        for(int k=0;k<2;k++)for(Tree *tree=visible_tree[k];tree;tree=tree->next)trees++;
        unsigned words[]={2048+shot,tick,work*10000.f/TICKS_PER_SECOND,palm_active,
                          fills[0],trees,fills[1],fills[2],total};
        uint16_t *px=f->buffer;
        for(int k=0;k<9;k++)for(int i=0;i<12;i++) {
            uint16_t c=words[k]&(1u<<i)?0xffff:1;
            for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                px[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
        }
        if(++tick==TICKS) {tick=0;if(++shot==total)shot=0;}
        display_show(f);
    }
}
