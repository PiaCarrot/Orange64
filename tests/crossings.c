// Regression tests for the two southern trails and the two reef channels.
// Only movement and the normal A action change collision during these tests.
#include "world.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool reachable[HEIGHT][WIDTH];
static int queue[WIDTH*HEIGHT];

static void visit(int x,int z,int *n) {
    if(solid(tile(x,z)) || reachable[z][x]) return;
    reachable[z][x]=true;
    queue[(*n)++]=z*WIDTH+x;
}

static void routes(void) {
    int n=0;
    memset(reachable,0,sizeof(reachable));
    for(int i=0;i<AREAS;i++)if(shores[i].district==DIST_VALENCIA)visit(landing[i][0],landing[i][1],&n);
    for(int j=0;j<n;j++) {
        int x=queue[j]%WIDTH,z=queue[j]/WIDTH;
        for(int k=0;k<4;k++) {
            int dx=(int[]){0,0,1,-1}[k],dz=(int[]){1,-1,0,0}[k];
            int u=x+dx,v=z+dz;
            if(crosses_bluff(x,z,u,v))continue;
            if((dx==1 && tile(u,v)=='>') || (dz==1 && tile(u,v)=='v')) {
                u+=dx*BANK_WIDTH;v+=dz*BANK_WIDTH;
            }
            visit(u,v,&n);
        }
    }
}

static void gate(Game *g,int x,int z,bool water,int rate) {
    float dt=1.f/rate;
    g->x=x+(water?0:.5f);
    g->z=z+(water?2.9f:-2.8f);
    g->yaw=0;
    g->sailing=water;
    Controls forward={.up=water?1:-1};
    for(int i=0;i<rate;i++)update(g,forward,dt);
    float line=water?g->z-z:z-g->z;
    assert(line>.20f+water && line<.35f+water);
    int index=g->nearby;
    assert(index>=0 && spots[index].x==x && spots[index].z==z);
    assert(spots[index].type==(water?WHIRLPOOL:TREE));
    update(g,(Controls){.action=true},dt);
    assert(g->dialog==index && collected(g,index) && !g->gathering && !g->found);
    assert(g->sound==(water?SPLASH:SILENT));
    assert(g->sfx==(water?SFX_NONE:SFX_CUT));
    update(g,(Controls){0},dt);
    assert(g->sfx==SFX_NONE);
    for(int i=1;i<rate;i++)update(g,(Controls){0},dt);
    update(g,(Controls){.cancel=true},dt);
    assert(g->dialog<0);
    for(int i=0;i<rate/2;i++)update(g,forward,dt);
    assert(water?g->z<z-1:g->z>z+1);
    assert(!g->hop && !solid(tile(g->x,g->z)));
}

static void progression(void) {
    for(int hz=20;hz<=60;hz+=10) {
        Game g;start_game(&g);
        routes();
        assert(reachable[154][101] && reachable[174][169]);
        assert(reachable[21][53] && reachable[137][209]);
        assert(!reachable[161][103] && !reachable[177][169]);
        assert(!reachable[17][53] && !reachable[133][209]);
        gate(&g,101,155,false,hz);
        routes();
        assert(reachable[161][103] && reachable[183][83] && !reachable[177][169]);
        gate(&g,169,175,false,hz);
        routes();
        assert(reachable[177][169] && reachable[185][165]);
        gate(&g,53,19,true,hz);
        routes();
        assert(reachable[17][53] && !reachable[133][209]);
        gate(&g,209,135,true,hz);
        routes();
        assert(reachable[133][209]);
        assert(!g.found && tile(53,19)=='~' && tile(209,135)=='~');
        update(&g,(Controls){.start=true},.05f);
        update(&g,(Controls){.next=true},.05f);
        update(&g,(Controls){.action=true},.05f);
        assert(!g.map && tile(101,155)=='.' && tile(169,175)=='.');
        assert(tile(53,19)=='~' && tile(209,135)=='~');
    }
    puts("Passed both Cut trails, both Whirlpool channels, independent access and travel persistence");
}

static void balance(void) {
    for(int hz=20;hz<=60;hz+=10) for(int sign=-1;sign<=1;sign+=2) {
        Game g;start_game(&g);
        float dt=1.f/hz;
        g.x=63;g.z=81;g.dir=g.facing=3.14159265f;g.yaw=0;
        g.sailing=true;
        for(int k=0;k<hz*3/4;k++)update(&g,(Controls){.up=1},dt);
        assert(g.sailing && g.ride>.96f && fabsf(g.bank)<.01f);
        float peak=0;
        for(int k=0;k<hz/4;k++) {
            update(&g,(Controls){.right=-sign},dt);
            peak=fmaxf(peak,sign*g.bank);
            BoardTilt t=board_tilt(&g);
            assert(fabsf(t.cr*t.cr+t.sr*t.sr-1)<.00001f);
            assert(fabsf(t.cp*t.cp+t.sp*t.sp-1)<.00001f);
        }
        assert(peak>.18f);
        for(int k=0;k<hz;k++) update(&g,(Controls){0},dt);
        assert(g.sailing && g.ride<.01f && fabsf(g.bank)<.01f);
        update(&g,(Controls){.start=true},dt);
        update(&g,(Controls){.action=true},dt);
        assert(!g.ride && !g.bank && !g.sailing);
    }
    puts("Passed port and starboard turns, speed blend, settling and dismount at 20-60 Hz");
}

static void district_bounds(void) {
    // Exercise the generic path with translated, adjacent and stacked maps.
    ShoreArea maps[]={
        {.district=127,.x=4,.z=8,.w=12,.d=8},
        {.district=127,.x=16,.z=8,.w=12,.d=8},
        {.district=126,.x=4,.z=8,.w=12,.d=8},
    };
    assert(shore_match(maps,3,127,4,8)==0);
    assert(shore_match(maps,3,127,15,15)==0);
    assert(shore_match(maps,3,127,16,8)==1);
    assert(shore_match(maps,3,126,4,8)==2);
    assert(shore_match(maps,3,127,4,16)==-1);
    assert(shore_match(maps,3,127,-1,8)==-1);
    assert(shore_match(maps,3,125,4,8)==-1);
    maps[1].x=12;
    assert(shore_match(maps,3,127,12,8)==-1);
    assert(shore_match(maps,3,127,11,8)==0);
    assert(shore_area(DISTRICTS,TOWN_X,TOWN_Z)==-1);
    assert(shore_area(DIST_VALENCIA,0,ROUTE_Z)==HANGAR);
    for(int i=0;i<AREAS;i++) {
        const ShoreArea *m=shores+i;
        if(i==HANGAR)continue;
        assert(m->w && m->d);
        for(int x=m->x;x<m->x+m->w;x++)for(int z=m->z;z<m->z+m->d;z++)
            assert(shore_area(m->district,x,z)==i);
    }
}

int main(void) {
    district_bounds();
    progression();
    balance();
}
