// Follow the first story route entirely on foot. Every waypoint is a
// destination for stick input, including the two halves of the tidal seam.
#include "adventure.h"
#include "island_text.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static Adventure a;
static Game g;
static int frames, wading;

static void tick(Controls input,float dt) {
    adventure_update(&a,&g,input,dt);
    if(a.mode!=PLAY_FIELD || a.notice)
        fprintf(stderr,"Area %d at %.2f, %.2f: mode %d, %s\n",
                g.area,g.x,g.z,a.mode,a.notice?a.notice:"");
    assert(a.mode==PLAY_FIELD && !a.notice && !a.quick && !g.map);
    assert(g.shore_lock && !g.sailing && g.mount.kind==RIDE_NONE);
    assert(tile(g.x,g.z)!='~' && !bag_quantity(&a.bag,BAG_HM_SURF));
    frames++;
    if(ground_at(g.x,g.z)==',')wading++;
}

// Trim the last stride at each corner. All collision and event checks run.
static void walk(int x,int z) {
    for(int n=0;n<300;n++) {
        float dx=x+.5f-g.x,dz=z+.5f-g.z,d=hypotf(dx,dz);
        if(d<.001f)return;
        float speed=RUN_SPEED*(tile(g.x,g.z)=='g'?.89f:1);
        tick((Controls){.right=dx/d,.up=-dz/d,.digital=true},fminf(1.f/30,d/speed));
        assert(!g.crossing && !a.story.line);
    }
    fprintf(stderr,"Blocked at %.2f, %.2f walking to %d, %d\n",g.x,g.z,x,z);
    assert(0);
}

static void cross(bool west) {
    float z=g.z;
    assert(tile(g.x,g.z)==',');
    assert(g.area==(west?NORTH:TANGELO));
    assert(z>=(west?28:148) && z<(west?30:150));
    for(int i=0;!g.crossing && i<6;i++)
        tick((Controls){.right=west?-1:1,.digital=true},1.f/30);
    assert(g.crossing && g.area==(west?TANGELO:NORTH));
    assert(g.district==field_district && g.district==(west?DIST_TANGELO:DIST_VALENCIA));
    assert((int)g.x==(west?111:48) && fabsf(g.z-z-(west?120:-120))<.001f);
    assert(tile(g.x,g.z)==',');
    g.crossing=false; // The renderer consumes the bank change here.
}

int main(void) {
    start_game(&g);
    adventure_init(&a,&g,8);
    assert(adventure_partner(&a,&g,BD_CHARMANDER));
    // As in the expedition fixture, keep wild encounters off the walking trace.
    assert(party_generate(party_at(&a.party,0),BD_CHARMANDER,18,37));
    a.repel=250;
    a.mom=a.dex=a.mission=a.prima=true;
    tick((Controls){.reset=true},1.f/30);
    assert(g.area==VALENCIA && !bag_quantity(&a.bag,BAG_SEA_MAP));
    static const int trail[][2]={
        {163,140},{119,140},{119,147},{108,147},{108,148},{92,148},
        {92,127},{87,127},{87,131},{83,131},{83,132},{63,132},
        {63,99},{69,99},{69,97},{71,97},{71,93},{76,93},{76,59},
        {74,59},{74,57},{72,57},{72,51},{70,51},{70,49},{62,49},
        {62,47},{60,47},{60,35},{54,35},{54,33},{52,33},{52,31},
        {48,31}
    };
    for(unsigned i=0;i<sizeof(trail)/sizeof(*trail);i++)
        walk(trail[i][0],trail[i][1]);
    assert(field_visited(&g.visited,ROUTE) && wading);
    // The next strip south is still shallow on North, but the
    // corresponding entry to Tangelo would put Orange on deep water.
    for(int n=0;n<8;n++)tick((Controls){.right=-1,.digital=true},1.f/30);
    assert(!g.crossing && g.area==NORTH && (int)g.x==48);
    walk(48,29);
    cross(true);
    // Both sides of the seam still use local sea collision.
    for(int n=0;n<8;n++)tick((Controls){.up=-1,.digital=true},1.f/30);
    assert(!g.crossing && (int)g.z==149 && tile(g.x,150)=='~');
    walk(111,149);

    walk(100,149);walk(100,143);walk(96,143);walk(96,139);
    // Stepping into the first coordinate event should call Marill over
    // without an A press, before Orange can get as far as its idle spot.
    for(int n=0;n<8 && !a.story.line;n++)
        tick((Controls){.right=-1,.digital=true},1.f/30);
    int marill=shore_find(TANGELO,CREATURE,1);
    assert(marill>=0 && g.dialog==marill && g.direction==CUT_MARILL);
    assert(a.story.talk_line==ISLE_TangeloMarillScriptText);
    for(int i=0;i<180 && a.story.line;i++)tick((Controls){.action=true},1.f/30);
    assert(!a.story.line && a.islands.marill==1);

    walk(96,139);walk(96,143);walk(100,143);walk(100,149);walk(111,149);walk(111,148);
    cross(false);
    walk(48,31);
    for(int n=0;n<8;n++)tick((Controls){.up=-1,.digital=true},1.f/30);
    assert(!g.crossing && (int)g.z==31 && tile(g.x,32)=='~');
    printf("Tangelo: %d story frames, %d wading, Marill and both crossings without Surf.\n",
           frames,wading);
    adventure_free(&a);
    return 0;
}
