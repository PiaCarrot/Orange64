// Physical approaches and return paths through Pinkan. The journey fixture
// supplies the party, story buttons and battle driver. Its warp shortcuts
// are deliberately unused. All positions here come from movement or doors.
#define main journey_checks
#include "journey.c"
#include "save.h"
#undef main

// Reachable checkpoints are copies of the field state after real stick inputs.
// Never inject a position or equate an open destination with a legal step.
// Use the movement loop directly between interaction frames to avoid the RNG
// of wild encounters. Keep the live terrain, actors, collected bits and sea.
enum { CELLS=WIDTH*HEIGHT, SPOTS=64, FRONTIER=4*(WIDTH+HEIGHT) };
static Game pending[FRONTIER];
static bool from_sea[SPOTS];
static struct { int via, to[4], step, back; } graph[CELLS];
static int list[CELLS], length, near[SPOTS];
static uint64_t reached[DISTRICTS];
static unsigned scans,moves,cells;
static const int unit[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
static int cell(const Game *p) {return (int)p->x+WIDTH*(int)p->z;}
static bool advance(Game *p,float x,float z) {
    for(int n=0;n<18;n++) {
        float dx=x-p->x,dz=z-p->z,dist=hypotf(dx,dz);
        if(dist<.0003f)return true;
        float speed=RUN_SPEED*(p->sailing?1.22f:1)*(tile(p->x,p->z)=='g'?.89f:1);
        Controls stick={.right=dx/dist,.up=-dz/dist,.digital=true,.reset=true};
        // 3/16 of a field unit per tick. These short strides and the final
        // adjustment all pass through the usual substep collision checks.
        float px=p->x,pz=p->z;
        update(p,stick,fminf(dist,.1875f)/speed);
        REQUIRE(!p->crossing && !p->map && p->dialog<0);
        if(p->hop) {
            for(int i=0;p->hop && i<30;i++)update(p,(Controls){0},1.f/30);
            REQUIRE(!p->hop);
            return true;
        }
        if(px==p->x && pz==p->z)return false;
    }
    return false;
}
// Once we have used the reserve loan, include whole grinds as directed
// edges in the return search. A walking shortcut over a one-way ledge
// can drop us back on the far side of all three tracks.
static bool loan_available;
static bool track_edge(Game *p,int dx,int dz) {
    if(!loan_available || p->sailing || on_rail(p))return false;
    p->mount=(Mount){.kind=RIDE_BOARD,.loan=true};
    bool crossed=false;
    for(int frame=0;frame<72;frame++) {
        Controls c={.up=-dz,.right=dx,.digital=true,.reset=true};
        if(!crossed && on_rail(p)=='V') {
            c.up=0;c.right=skate_rail(p->x+2,p->z)=='V'?1:-1;
            c.fast=true;
            crossed=true;dz=-1;
        }
        update(p,c,1.f/30);
        if(!on_rail(p)) {
            if(frame<1)continue;
            p->mount=(Mount){0};
            return advance(p,(int)p->x+.5f,(int)p->z+.5f);
        }
    }
    return false;
}
static bool step(Game *p,int dir) {
    int dx=unit[dir][0],dz=unit[dir][1];
    int x=(int)p->x+dx,z=(int)p->z+dz;
    char t=tile(x,z);
    if(solid(t) && !(t=='v' && dz==1) && !(t=='>' && dx==1) && !(t=='<' && dx==-1))return false;
    // Each search is district-local. Test the actual open-water edge
    // transitions separately, since these swap the live tile/actor bank.
    float tx,tz;
    if(shore_landing(p,dx,dz,&tx,&tz)>=0)return false;
    if(p->area==PINKAN && skate_rail(x,z))return track_edge(p,dx,dz);
    // The fixture uses quick travel to reach the test maps. After the
    // rescue, use real Surf approaches even when the fixture would let
    // Orange walk straight into the sea. Include prompt priority.
    p->shore_lock=!!(a.islands.flags&IS_LAPRAS);
    if(p->shore_lock && !p->sailing && t=='~') {
        p->facing=atan2f(dx,dz);
        if(!surf_approach(p,&tx,&tz) || (int)tx!=x || (int)tz!=z)return false;
        p->x=tx;p->z=tz;p->sailing=true;
    }
    return advance(p,x+.5f,z+.5f);
}
static void visit(const Game *p,int at) {
    int i=p->nearby;
    if(i<0)return;
    REQUIRE(i<SPOTS);
    int type=field_spot(p,i)->type;
    // A hidden A-button find can sit below the water. A soft Dig spot
    // needs a usable land approach, even if the nearest route was Surf.
    if(p->sailing && type!=WHIRLPOOL && type!=DEPTH && type!=LOCAL && type!=DIG && type!=CREATURE)return;
    if(type==DEPTH && !p->sailing)return;
    reached[p->district]|=UINT64_C(1)<<i;
    if(!near[i] || (from_sea[i] && !p->sailing)) {
        near[i]=at;
        from_sea[i]=p->sailing;
    }
}
static void search(void) {
    REQUIRE(a.mode==PLAY_FIELD && !s->line && !a.notice && g.dialog<0);
    island_flags(&a,&g);
    REQUIRE(advance(&g,(int)g.x+.5f,(int)g.z+.5f));
    update(&g,(Controls){0},1.f/30);
    memset(graph,0,sizeof(graph));
    memset(near,0,sizeof(near));
    int root=cell(&g);
    length=1;list[0]=root;pending[0]=g;graph[root].via=-1;
    for(int k=0;k<length;k++) {
        int at=list[k];
        visit(&pending[k%FRONTIER],at);
        for(int d=0;d<4;d++) {
            Game p=pending[k%FRONTIER];
            if(!step(&p,d))continue;
            int j=cell(&p);
            REQUIRE(j>0 && j<CELLS && j!=at);
            graph[at].to[d]=j;
            if(graph[j].via)continue;
            REQUIRE(length-k<FRONTIER);
            pending[length%FRONTIER]=p;
            graph[j].via=at;
            graph[j].step=d;
            list[length++]=j;
        }
    }
    // Directed reachability back to the start. In particular, ledge hops,
    // upper walls and the steep headland are not reversible by assumption.
    graph[root].back=-1;
    bool added;
    do {
        added=false;
        for(int k=length-1;k>0;k--) {
            int j=list[k];
            if(graph[j].back)continue;
            for(int d=0;d<4;d++)if(graph[graph[j].to[d]].back) {
                graph[j].back=d+1;
                added=true;
                break;
            }
        }
    }while(added);
    scans++;cells+=length;
    for(int k=0;k<length;k++) {
        int j=list[k];
        if(!graph[j].back)
            fprintf(stderr,"No return in district %d from %d,%d\n",g.district,j%WIDTH,j/WIDTH);
        REQUIRE(graph[j].back);
    }
}
// Replay the directions from this particular entry point, never a warp.
static void walk_to(int j) {
    static int path[CELLS];
    int n=0;
    if(j<=0 || !graph[j].back)
        fprintf(stderr,"No path to cell %d,%d in district %d\n",j%WIDTH,j/WIDTH,g.district);
    REQUIRE(j>0 && graph[j].back);
    REQUIRE(advance(&g,(int)g.x+.5f,(int)g.z+.5f));
    // Pickups and opening obstacles preserve the previously legal route.
    // Retrace checked return edges before replaying the outgoing path.
    while(cell(&g)!=list[0]) {
        int u=cell(&g),d=graph[u].back-1;
        REQUIRE(d>=0 && step(&g,d) && cell(&g)==graph[u].to[d]);
        moves++;
    }
    while(j!=list[0]) {
        path[n++]=j;
        j=graph[j].via;
    }
    while(n>0) {
        j=path[--n];
        REQUIRE(step(&g,graph[j].step) && cell(&g)==j);
        moves++;
    }
}

static void approach(int i) {
    if(i<0 || i>=spot_count || !near[i])
        fprintf(stderr,"Missing approach to object %d in district %d\n",i,g.district);
    REQUIRE(i>=0 && i<spot_count && near[i]);
    walk_to(near[i]);
    REQUIRE(g.nearby==i);
}
static void unlock(void) {
    for(int i=0;i<spot_count;i++)if((spots[i].type==TREE || spots[i].type==WHIRLPOOL) &&
        !collected(&g,i)) {
        approach(i);ok();
        REQUIRE(g.dialog==i && collected(&g,i));
        ok();idle();
    }
    search();
}
static void dig_up(int i) {
    approach(i);ok();
    REQUIRE(s->talk_line==ISLE_AskDigSpotText && !g.sailing);
    dismiss();
    REQUIRE(g.unearthed.type==SHELL || g.gathering);
}
static void collect_at(int i) {
    if(dig_required(&g,i))dig_up(i);
    else {approach(i);ok();}
    for(int n=0;g.gathering && n<80;n++)idle();
    REQUIRE(!g.gathering && g.dialog==i && collected(&g,i));
    ok();idle();
    REQUIRE(g.dialog<0);
}
static void open_edge(int area,int x,int z,int dir) {
    walk_to(z*WIDTH+x);
    for(int n=0;n<6 && !g.crossing;n++) {
        update(&g,(Controls){.digital=true,.reset=true,
                .right=unit[dir][0],.up=-unit[dir][1]},1.f/30);
    }
    REQUIRE(g.crossing && g.area==area && !solid(tile(g.x,g.z)));
    if(area==THICKET)REQUIRE(g.x==x+.5f-48 && g.z<136 && g.z>135.6f && g.grove>0);
    if(area==MIKAN)REQUIRE(g.x==x+.5f+48 && g.z>=8 && g.z<8.4f);
    g.crossing=false;
    search();
}

static unsigned digs,sea_finds;
static void finds(void) {
    for(int i=0;i<spot_count;i++) {
        if(spots[i].type==BURIED) {
            collect_at(i);
            digs++;
        } else if(spots[i].type==DIG && !collected(&g,i) && near[i] && from_sea[i]) {
            collect_at(i);
            sea_finds++;
        }
    }
}

static void cross_gate(int area,int exit,int dest,int dx,int dz) {
    int i=shore_find(area,DOOR,exit);
    approach(i);ok();
    if(dx || dz) {
        REQUIRE(a.mode==PLAY_ROOM && s->room==indoor_by_map(shore_exit(area,exit)->to));
        for(int t=0;t<180 && a.mode==PLAY_ROOM;t++)
            frame((Controls){.right=dx,.up=-dz,.digital=true});
    }
    REQUIRE(a.mode==PLAY_FIELD && g.area==dest && !solid(tile(g.x,g.z)));
    for(int t=0;t<15;t++)idle();
    search();
}

// Try every outward-facing door from its reachable approach. Return
// through its own mat, including the west/east gates and the barn.
static int visits;
static void buildings_from_here(void) {
    for(int i=0;i<spot_count;i++)if(spots[i].type==DOOR) {
        const ShoreWarp *w=shore_events?shore_exit(shore_events[i].area,shore_events[i].index):NULL;
        if(w && indoor_by_map(w->to)<0)continue;
        approach(i);int area=g.area;
        ok();
        REQUIRE(a.mode==PLAY_ROOM && (!w || s->room==indoor_by_map(w->to)));
        idle();
        int dx=0,dz=1;
        if(w) {
            if(!s->hero.x){dx=-1;dz=0;}
            else if(s->hero.x==indoor_width(s->room)-1){dx=1;dz=0;}
            else if(s->hero.z<=2)dz=-1;
        } else if(s->room!=ROOM_HANGAR) {
            for(int f=0;f<7;f++)frame((Controls){.up=1});
        }
        for(int f=0;f<22 && a.mode==PLAY_ROOM;f++)frame((Controls){.up=-dz,.right=dx});
        REQUIRE(a.mode==PLAY_FIELD && g.area==area && !solid(tile(g.x,g.z)));
        visits++;
    }
}

static void wall(int x,int face,bool up) {
    int z=face+(up?2:-2);
    walk_to(WIDTH*z+x);
    // A short input turns Orange toward the face from the landing.
    update(&g,(Controls){.up=up?1:-1,.digital=true,.reset=true},1.f/30);
    ok();
    if(up && !bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB)) {
        REQUIRE(s->line && !s->ask);dismiss();
        REQUIRE(bag_add(&a.bag,BAG_HM_ROCK_CLIMB,1));
        REQUIRE(bag_field_user(&a.bag,&a.party,BD_ROCK_CLIMB)>=0);
        ok();
    }
    REQUIRE(s->ask==ASK_YES);dismiss();
    REQUIRE(g.climb);
    for(int t=0;g.climb && t<55;t++)idle();
    REQUIRE(!g.climb && (int)g.z==face+(up?-2:2) && (int)g.x==x);
    search();
}
static void peak(void) {
    int tm=shore_find(ROUTE51,ITEM,5);
    REQUIRE(tm>=0 && !near[tm] && !graph[49*WIDTH+157].via);
    PartyMon m;
    REQUIRE(party_generate(&m,BD_RHYDON,40,88));
    BattleMon b;party_read(&m,&b);
    b.move[0]=BD_ROCK_SMASH;b.pp[0]=bd_move(BD_ROCK_SMASH)->pp;
    party_write(&m,&b);
    REQUIRE(party_add(&a.party,&m));
    wall(157,51,true);
    collect_at(tm);
    wall(157,51,false);
}
static void tangelo(void) {
    set_lead(true);
    for(int j=1;j<=2;j++) {
        approach(shore_find(TANGELO,CREATURE,j));ok();
        REQUIRE(s->talk_line==ISLE_TangeloMarillScriptText);
        dismiss();
        REQUIRE(a.islands.marill==j);
        search();
    }
    approach(shore_find(TANGELO,CREATURE,3));ok();
    REQUIRE(s->talk_line==ISLE_TangeloRocketText1);
    duel(CH_GRUNT,true);
    REQUIRE(a.islands.flags&IS_ROCKETS);
    search();
    approach(shore_find(TANGELO,DOOR,6));ok();
    REQUIRE(a.mode==PLAY_ROOM && s->room==ROOM_TANGELO_CENTER);
    for(int n=0;n<20;n++)frame((Controls){.up=1});
    ok();REQUIRE(s->talk_line==ISLE_TraceyTangeloCenterText1);
    dismiss();REQUIRE(a.islands.flags&IS_TRACEY_CENTER);
    for(int n=0;n<25 && a.mode==PLAY_ROOM;n++)frame((Controls){.up=-1});
    REQUIRE(a.mode==PLAY_FIELD && g.area==TANGELO);
    search();
    approach(shore_find(TANGELO,LOCAL,9));ok();
    duel(CH_TRACEY,true);
    REQUIRE(a.islands.flags&IS_TRACEY_BATTLE);
    search();
    approach(shore_find(TANGELO,CREATURE,10));ok();
    REQUIRE(s->talk_line==ISLE_LaprasText);
    dismiss();REQUIRE((a.islands.flags&IS_LAPRAS) && bag_quantity(&a.bag,BAG_HM_SURF));
    set_lead(false);
    search();
}
static void rocks(void) {
    for(int i=0;i<spot_count;i++)if(spots[i].type==SMASH) {
        approach(i);ok();
        REQUIRE(s->talk_line==ISLE_AskRockSmashText);
        for(int n=0;n<40 && (s->ask==ASK_NONE || s->text[s->offset]);n++)ok();
        REQUIRE(s->ask==ASK_YES);cancel();dismiss();
        REQUIRE(!collected(&g,i));
    }
}
static void rival(void) {
    g.clock.source=22*3600;
    search();
    set_lead(true);
    approach(shore_find(JUNGLE,LOCAL,6));ok();
    duel(CH_CROSS,true);
    REQUIRE(a.islands.flags&IS_CROSS);
    set_lead(false);search();
}
static void tally(void) {
    int all=0;
    // This end-to-end walk finishes on Pinkan. The following districts
    // have their own entrance, coordinate-event and climb tests in eastern.c.
    for(int d=0;d<DIST_FUKUHARA;d++)for(int i=0;i<shore_count(d);i++) {
        // Jenny is scripted into Cross's exit scene. Her invisible
        // staging point is never a stand-alone field interaction.
        if(d==DIST_JUNGLE && i==9)continue;
        // These events are cutscene anchors with their own moving actors.
        if(d==DIST_SUNBURST && (i==37 || i==38))continue; // Brock & Mateo
        if(d==DIST_MANDARIN && i==3)continue;              // Cross at Cut Master's
        if(d==DIST_PINKAN && i==11)continue;               // Prima on Route 55
        if(!(reached[d]&(UINT64_C(1)<<i)))fprintf(stderr,"Unreachable district %d object %d\n",d,i);
        REQUIRE(reached[d]&(UINT64_C(1)<<i));
        all++;
    }
    REQUIRE(digs==9 && sea_finds==4 && visits==37);
    printf("Field routes: %u steps, %u cells across %u sweeps, %d objects, "
           "%d doors, %u digs, %u sea finds, 4 conches.\n",
           moves,cells,scans,all,visits,digs,sea_finds);
}

// Empty padding is solid too, but appears as ocean. Check the first
// complete border block while each district is actually resident.
static void forest_strip(int x,int z,int w,int d) {
    for(int v=z;v<z+d;v++)for(int u=x;u<x+w;u++) {
        char t=tile(u,v);
        if(!forest(t))fprintf(stderr,"Gap in district %d at %d,%d: '%c'\n",g.district,u,v,t);
        REQUIRE(forest(t));
    }
}
static void forest_ring(int area) {
    const ShoreArea *m=&shores[area];
    forest_strip(m->x,m->z-4,m->w,4);
    if(area==THICKET) {
        forest_strip(m->x,m->z+m->d,100-m->x,4);
        forest_strip(116,m->z+m->d,m->x+m->w-116,4);
        // Only the two source quadrants open to the path around the bend.
        for(int x=m->x;x<m->x+m->w;x++)REQUIRE(solid(tile(x,135))==(x<112 || x>=116));
    } else forest_strip(m->x,m->z+m->d,m->w,4);
    forest_strip(m->x-4,m->z,4,m->d);
    forest_strip(m->x+m->w,m->z,4,m->d);
}

static void chop(int i) {
    REQUIRE(spots[i].type==TREE && !collected(&g,i));
    approach(i);ok();
    REQUIRE(g.dialog==i && collected(&g,i));
    ok();idle();
    search();
}
// Explore the three submerged networks using the same steering, turning
// circle, ascent limits and transition trigger as a controller. Route
// planning knows the terrain but never writes to the mount or player.
#include "deep.h"
static unsigned dives,waypoints;
static float steering(float v) {
    return v==0?0:copysignf(fminf(1,.14f+.81f*fabsf(v)),v);
}
static void swim_to(int x,int z) {
    Mount *m=&g.mount;
    int area=m->place;
    Opening origin=deep_origin(area),pass=deep_pass(area);
    bool tunnel=x<0;
    int stride=deep_cx(area)*2,rows=deep_cz(area)*2;
    int from=deep_j(area,m->z)*stride+deep_i(area,m->x);
    int dest=deep_j(area,tunnel?pass.z:2*(z-origin.z))*stride+
             deep_i(area,tunnel?pass.x:2*(x-origin.x));
    enum {MAX=52*60};
    int prev[MAX]={0},queue[MAX];
    int count=1;
    queue[0]=from;prev[from]=-1;
    for(int i=0;i<count && !prev[dest];i++) {
        int id=queue[i];
        for(int j=0;j<4;j++) {
            int u=id%stride+unit[j][0],v=id/stride+unit[j][1],at=u+v*stride;
            if((unsigned)u>=(unsigned)stride || (unsigned)v>=(unsigned)rows ||
               prev[at] || deep_wall(dive_cell(area,u,v)))continue;
            prev[at]=id+1;
            queue[count++]=at;
        }
    }
    REQUIRE(prev[dest]);
    count=0;
    for(int j=dest;j!=from;j=prev[j]-1)queue[count++]=j;
    while(count && m->place==area) {
        int cell=queue[--count];
        float tx=4*(cell%stride-deep_cx(area))+2;
        float tz=4*(cell/stride-deep_cz(area))+2;
        waypoints++;
        for(int tick=0;m->place==area;tick++) {
            if(tick==170)fprintf(stderr,"Dive %u: %d %.2f %.2f -> %.2f %.2f at depth %.2f\n",
                                 dives,area,m->x,m->z,tx,tz,m->y);
            REQUIRE(tick<170 && m->kind==RIDE_DIVE && a.mode==PLAY_FIELD);
            float d=hypotf(tx-m->x,tz-m->z);
            if(d<.15f && m->velocity<.5f)break;
            float angle=remainderf(m->heading-atan2f(tx-m->x,tz-m->z),6.2831853f);
            float throttle=fabsf(angle)<.22f?fminf(.94f,d*1.5f/(5.2f*m->pace)):0;
            frame((Controls){.right=steering(angle*12),.up=steering(throttle)});
        }
    }
    if(tunnel)REQUIRE(m->place!=area);
    else REQUIRE(m->place==area && m->hint);
}
static void passage(int x,int z,int dest,int u,int v) {
    walk_to(z*WIDTH+x);
    a.repel=255;
    REQUIRE(dive_patch(g.area,x,z));
    REQUIRE(advance(&g,x,z));
    for(int i=0;i<4;i++)idle();
    REQUIRE(g.mount.hint==PACK_DIVE);
    ok();REQUIRE(a.notice && a.pack.field_action==PACK_DIVE);ok();
    REQUIRE(g.mount.kind==RIDE_DIVE);
    if(dest!=g.area)swim_to(-1,-1);
    swim_to(u,v);
    for(int i=0;i<80 && g.mount.kind==RIDE_DIVE;i++)frame((Controls){.rise=true});
    REQUIRE(g.area==dest && g.mount.kind==RIDE_SURF && g.sailing);
    REQUIRE(fabsf(g.x-u)<.5f && fabsf(g.z-v)<.5f);
    dives++;
    search();
}
static void push(int object,int x,int z,int dx,int dz,int n) {
    walk_to(z*WIDTH+x);
    REQUIRE(advance(&g,x+.54f*dx,z+.54f*dz));
    idle();REQUIRE(g.nearby==object);
    ok();dismiss();REQUIRE(g.strength.ready);
    int left=n;
    for(int t=0;left && t<35*n;t++) {
        frame((Controls){.up=-dz,.right=dx,.digital=true,.reset=true});
        if(g.sfx==SFX_STRENGTH)left--;
    }
    REQUIRE(!left);
    for(int t=0;g.strength.moving && t<14;t++)idle();
    REQUIRE(!g.strength.moving && spots[object].x==x+2*(n+1)*dx &&
            spots[object].z==z+2*(n+1)*dz);
    // Simulated branches must not push another stone in the live layout.
    g.strength.ready=false;
    search();
}
static void vault_paths(void) {
    // The outer galleries lead to the twin stairs. The two inner strips
    // are rock, and no path reaches the rear of the formation before a
    // push. search() uses the game's update() for every edge.
    REQUIRE(g.area==CRYSTAL_TREASURE && !near[31] && !near[32]);
    for(int side=-1;side<=1;side+=2) {
        int stair=176+3*side;
        REQUIRE(graph[166*WIDTH+stair].via && graph[171*WIDTH+stair].via);
        for(int z=168;z<180;z++)for(int x=170;x<182;x++)
            if(x<172 || x>=180 || z>=174)REQUIRE(!graph[z*WIDTH+x].via);
        walk_to(171*WIDTH+stair);
        for(int rate=20;rate<=60;rate+=10) {
            // Push diagonally into the gap at the foot of each side
            // wall, then run directly south with Strength switched off.
            Game probe=g;
            probe.strength.ready=false;
            for(int i=0;i<2*rate;i++) {
                Controls stick={.right=i<rate?side:0,.up=-1,.digital=true,.reset=true};
                update(&probe,stick,1.f/rate);
                REQUIRE(probe.x>172 && probe.x<180 && probe.z<174);
                REQUIRE(probe.nearby!=31 && probe.nearby!=32 && !probe.strength.moving);
            }
            REQUIRE(probe.z>173 && fabsf(probe.x-176)>3.5f);
        }
    }
}
static void soft_sand(void) {
    // A real walk in from the gate. Drop south from the same corner
    // that leads west on the way out, then try the former bypass.
    walk_to(157*WIDTH+103);
    REQUIRE(g.area==ROUTE55 && step(&g,1) && cell(&g)==160*WIDTH+103);
    REQUIRE(!advance(&g,103.5f,159.5f) && g.z>160);
    REQUIRE(advance(&g,101.5f,161.5f));
    REQUIRE(!advance(&g,99.5f,161.5f) && g.x>100);
    // (42,45) is the opening. No Surf or jump is required to go up.
    REQUIRE(advance(&g,102.5f,161.5f) && advance(&g,105.5f,161.5f));
    REQUIRE(advance(&g,105.5f,159.5f) && advance(&g,105.5f,157.5f));
    REQUIRE(!g.sailing && advance(&g,102.5f,157.5f));
    REQUIRE(step(&g,2) && cell(&g)==157*WIDTH+99);
    REQUIRE(!advance(&g,100.5f,157.5f) && g.x<100);
    REQUIRE(!near[25]); // The Cove is still behind Dive.
}

static void dive_routes(void) {
    REQUIRE(bag_add(&a.bag,BAG_HM_DIVE,1));
    REQUIRE(bag_add(&a.bag,BAG_HM_STRENGTH,1));
    REQUIRE(!near[3] && !near[10] && !near[25]);
    passage(113,175,ROUTE55,29,177);
    REQUIRE(near[3]);
    passage(29,177,ROUTE55,113,175);
    passage(87,115,ROUTE55,111,77);
    REQUIRE(near[10] && near[13] && near[17] && near[25]);
    approach(25);REQUIRE(g.area==ROUTE55_COVE);
    passage(111,77,ROUTE55,87,115);
    passage(59,125,CRYSTAL_B2F,45,197);
    REQUIRE(near[23] && !near[24]);
    push(23,41,177,-1,0,1);
    cross_gate(CRYSTAL_B2F,1,CRYSTAL_TREASURE,0,0);
    // The vault's lower aisle is walkable but its north edge is a wall.
    // First clear the centre lane and slide the west stone aside.
    REQUIRE(!near[31] && !near[32]);
    vault_paths();
    push(27,177,173,0,1,2);
    REQUIRE(near[26] && near[28] && !near[31] && !near[32]);
    push(26,177,177,-1,0,1);
    REQUIRE(near[31] && !near[32]);
    collect_at(31);
    REQUIRE(bag_quantity(&a.bag,BAG_HUGE_CRYSTAL)==1);
    // Returning resets the stones and keeps the collected cell empty.
    cross_gate(CRYSTAL_TREASURE,1,CRYSTAL_B2F,0,0);
    cross_gate(CRYSTAL_B2F,1,CRYSTAL_TREASURE,0,0);
    REQUIRE(collected(&g,31) && !near[32] && spots[27].z==175 && spots[26].x==175);
    push(29,173,173,0,1,2);
    push(26,173,177,1,0,1);
    REQUIRE(near[32]);
    collect_at(32);
    REQUIRE(bag_quantity(&a.bag,BAG_TM_DAZZLING_GLEAM)==1);
    cross_gate(CRYSTAL_TREASURE,1,CRYSTAL_B2F,0,0);
    REQUIRE(near[23] && !graph[197*WIDTH+45].via);
    push(23,37,177,1,0,2); // clear both the lower corridor and the dock
    passage(45,197,ROUTE55,59,125);
}
static void reserve_ride(int x,int z,int dx,int dz,int gap) {
    walk_to(WIDTH*z+x);
    REQUIRE(!on_rail(&g) && !bag_quantity(&a.bag,BAG_SKATEBOARD));
    a.repel=250;
    for(int i=0;i<10;i++)frame((Controls){.right=dx,.up=-dz,.digital=true});
    REQUIRE(!on_rail(&g) && g.mount.hint==PACK_LOAN);
    ok();REQUIRE(g.mount.kind==RIDE_BOARD && g.mount.loan);
    loan_available=true;
    for(int i=0;i<9 && !on_rail(&g);i++)frame((Controls){.right=dx,.up=-dz,.digital=true});
    REQUIRE(on_rail(&g) && g.mount.grinding && !save_allowed(&a,&g));
    cancel();REQUIRE(on_rail(&g) && g.mount.kind==RIDE_BOARD);
    if(gap) {
        for(int i=0;i<26;i++)frame((Controls){.up=-1,.digital=true});
        REQUIRE(on_rail(&g)=='V');
        for(int i=0;i<8;i++)frame((Controls){.right=gap,.digital=true});
        REQUIRE(!g.hop && !rail_gap(g.x,g.z) && on_rail(&g)=='V');
        float start=g.x;
        // At either end, following the HUD must work through a full orbit,
        // including the boundaries where the nearest direction changes.
        for(int i=0;i<64;i++) {
            Game sample=g;
            sample.yaw=i*(6.283185307f/64);
            int key=rail_jump_control(&sample);
            Controls hop={.fast=true,.digital=true,.right=(key==RAIL_RIGHT)-(key==RAIL_LEFT),
                          .up=(key==RAIL_UP)-(key==RAIL_DOWN)};
            update(&sample,hop,1.f/30);
            REQUIRE(sample.hop && sample.hop_x*gap>3.5f);
        }
        frame((Controls){.right=gap,.digital=true,.fast=true});
        REQUIRE(rail_transfer(&g));
        int crossing=0;
        for(int i=0;i<20 && g.hop;i++) {
            REQUIRE(rail_transfer(&g) && !g.sailing && ground_at(g.x,g.z)=='~');
            if(rail_gap(g.x,g.z))crossing++;
            idle();
        }
        REQUIRE(crossing>=7 && !g.sailing && g.sound!=SPLASH);
        REQUIRE(!g.hop && (g.x-start)*gap>3.5f && on_rail(&g)=='V');
        dz=-1;
    }
    for(int i=0;i<48 && on_rail(&g);i++)frame((Controls){.right=dx,.up=-dz,.digital=true});
    REQUIRE(!on_rail(&g) && !g.mount.kind && !bag_quantity(&a.bag,BAG_SKATEBOARD));
    idle();search();
}
static void reserve(void) {
    REQUIRE(!near[33]);
    reserve_ride(185,157,0,1,-1);
    REQUIRE(near[33] && near[27] && near[32]);
    approach(33);ok();REQUIRE(a.mode==PLAY_ROOM && s->room==ROOM_PINKAN_HOUSE);
    idle();
    for(int i=0;i<90 && a.mode==PLAY_ROOM;i++)frame((Controls){.up=-1,.digital=true});
    REQUIRE(a.mode==PLAY_FIELD && g.area==PINKAN);
    search();
    reserve_ride(170,153,-1,0,0);
    reserve_ride(161,144,0,-1,0);
    REQUIRE(near[30]);
    approach(30);ok();dismiss();idle();
    reserve_ride(161,133,0,1,0);
    reserve_ride(157,153,1,0,0);
    reserve_ride(181,161,0,1,1);
    loan_available=false;search();
}
static void east_routes(void) {
    set_lead(true);
    a.repel=255;
    a.islands.wins=(UINT64_C(1)<<CH_OLD_ORDINARY)-1;
    cross_gate(MIKAN,11,ROUTE53,1,0); // walk around the PokéScan aide
    REQUIRE(near[0] && near[1] && !near[15] && !near[39]);
    a.islands.flags|=IS_CISSY;
    search();
    REQUIRE(!near[5] && !near[7] && near[39]);
    // Cross the pier both ways before the Cut Master opens the shortcuts.
    open_edge(MANDARIN,133,8,3);
    REQUIRE(near[38] && near[39]);
    REQUIRE(near[0] && near[28] && near[29] && near[30] && from_sea[30]);
    a.north.events=15; // complete the radio story (tested in north_story.c)
    search();
    chop(26);chop(27);
    REQUIRE(near[10] && near[18] && !near[11] && !near[16]);
    wall(77,135,true);
    REQUIRE(near[11] && near[16]);
    wall(77,135,false);
    open_edge(ROUTE54,101,171,1);
    REQUIRE(near[35] && near[36] && !near[56]);
    chop(15);chop(26);
    REQUIRE(near[5] && near[7]);
    a.islands.east|=EAST_MATEO;
    search();
    chop(60);
    REQUIRE(near[59]);
    a.islands.east|=EAST_TREES;
    search();
    cross_gate(SUNBURST,5,CRYSTAL_GATE,0,0);
    REQUIRE(near[17] && !near[22]);
    cross_gate(CRYSTAL_GATE,1,SUNBURST,0,0);
    cross_gate(SUNBURST,6,CRYSTAL_1F,0,0);
    cross_gate(CRYSTAL_1F,3,CRYSTAL_GATE,0,0);
    REQUIRE(near[19]);
    cross_gate(CRYSTAL_GATE,2,CRYSTAL_1F,0,0);
    a.islands.east|=EAST_1F|EAST_B1F;
    cross_gate(CRYSTAL_1F,2,CRYSTAL_B1F,0,0);
    REQUIRE(near[13] && !near[14]);
    REQUIRE(bag_add(&a.bag,BAG_HM_WATERFALL,1));
    walk_to(36*WIDTH+174);
    update(&g,(Controls){.up=1,.digital=true,.reset=true},1.f/30);
    ok();dismiss();
    REQUIRE(g.climb);
    for(int i=0;g.climb && i<60;i++)idle();
    REQUIRE(!g.climb && g.z==26);
    search();
    REQUIRE(near[14]);
    walk_to(26*WIDTH+174);
    for(int i=0;!g.climb && i<40;i++)frame((Controls){.up=-1,.digital=true,.reset=true});
    REQUIRE(g.climb);
    for(int i=0;g.climb && i<60;i++)idle();
    REQUIRE(!g.climb && g.z==38);
    a.islands.east|=EAST_B1F_END|EAST_BROCK|EAST_ONIX|EAST_PASSION;
    search();
    cross_gate(CRYSTAL_B1F,1,CRYSTAL_1F,0,0);
    cross_gate(CRYSTAL_1F,1,SUNBURST,0,0);
    cross_gate(SUNBURST,5,CRYSTAL_GATE,0,0);
    REQUIRE(near[18] && near[22]);
    a.islands.east|=EAST_PRIMA|EAST_JENNY;
    cross_gate(CRYSTAL_GATE,3,ROUTE55,0,0);
    unlock();
    soft_sand();
    reserve();
    dive_routes();
    cross_gate(ROUTE55,1,CRYSTAL_GATE,0,0);
    cross_gate(CRYSTAL_GATE,1,SUNBURST,0,0);
    cross_gate(ROUTE53,2,MIKAN,-1,0);
}

static void mandarin_edge(void) {
    reset(true);
    for(int after=0;after<2;after++) {
        // Before and after the radio crew leaves, check the silhouettes
        // against the actual loaded actors and the cleared Cut tree.
        a.north.events=after?0xff:0;
        coast(ROUTE54);
        uint64_t far=g.peer_hidden;
        REQUIRE(far);
        g.x=133.25f;g.z=8.09f;g.yaw=0;g.sailing=false;g.trainer_time=37;
        g.wake_count=g.print_count=1;
        g.wake[0]=(Wake){.x=113,.z=9};
        g.prints[0]=(Footprint){.x=148,.z=10};
        update(&g,(Controls){.right=.6f,.up=.8f},1.f/30);
        REQUIRE(g.crossing && g.area==MANDARIN && g.trainer_time>37);
        REQUIRE(fabsf(g.x-101.4f)<.0001f && fabsf(g.z-171.89f)<.0001f);
        REQUIRE(fabsf(g.speed-RUN_SPEED)<.003f);
        REQUIRE(g.wake[0].x==81 && g.wake[0].z==173);
        REQUIRE(g.prints[0].x==116 && g.prints[0].z==174);
        g.crossing=false;island_flags(&a,&g);
        REQUIRE(far==(g.hidden|g.taken));
        update(&g,(Controls){.right=-.6f,.up=-.8f},1.f/30);
        REQUIRE(g.area==ROUTE54 && g.crossing);
        REQUIRE(fabsf(g.x-133.25f)<.0001f && fabsf(g.z-8.09f)<.0001f);
        REQUIRE(g.wake[0].x==113 && g.wake[0].z==9);
        REQUIRE(g.prints[0].x==148 && g.prints[0].z==10);
    }
    g.crossing=false;g.x=133;g.z=8;
    REQUIRE(shore_edge(&g,0,-.000001f));
    REQUIRE(g.z<172 && g.z>171.99f && !solid(tile(g.x,g.z)));
    // Do not step through the tree line where the road narrows.
    coast(ROUTE54);g.x=137;g.z=8.45f;g.yaw=0;g.sailing=false;
    for(int i=0;i<20;i++)update(&g,(Controls){.up=1},1.f/30);
    REQUIRE(g.area==ROUTE54 && !g.crossing && g.z>8);
    g.x=113;g.z=8.11f;g.sailing=true;
    update(&g,(Controls){.up=1},1.f/30);
    REQUIRE(g.area==MANDARIN && g.sailing && g.crossing);
    g.crossing=false;
    update(&g,(Controls){.up=-1},1.f/30);
    REQUIRE(g.area==ROUTE54 && g.sailing && g.crossing);
}
int main(void) {
    mandarin_edge();
    // Start at the normal Valencia spawn with the introductory lesson done.
    // Supply TM28 and later HM09 explicitly, as in the Dig and climb tests.
    reset(false);
    REQUIRE(bag_add(&a.bag,BAG_TM_DIG,1));
    search();
    REQUIRE(!near[V_BOX] && !near[11] && !near[12]);
    unlock();buildings_from_here();
    REQUIRE(!near[V_SEASHELL]);
    collect_at(V_BOX);search();
    dig_up(V_SEASHELL);
    idle();REQUIRE(g.nearby==V_SEASHELL);search();
    collect_at(V_SEASHELL);REQUIRE(!g.unearthed.type);
    collect_at(11);collect_at(12);
    finds();
    open_edge(TANGELO,48,30,2);
    forest_strip(112,32,80,4);  // Route 51 north
    forest_strip(192,36,4,80);
    forest_strip(176,116,16,4); // last four blocks beyond the sea connection
    for(int x=112;x<176;x++)REQUIRE(!forest(tile(x,116)));
    unlock();buildings_from_here();
    finds();tangelo();peak();
    cross_gate(TANGELO,1,ALTERING_CAVE,0,0);rocks();
    cross_gate(ALTERING_CAVE,1,TANGELO,0,0);
    cross_gate(ROUTE51,1,JUNGLE,-1,0);
    forest_ring(JUNGLE);
    unlock();buildings_from_here();
    finds();rival();
    cross_gate(JUNGLE,4,ROUTE52,0,-1);
    forest_strip(96,204,52,4); // behind the south gate
    forest_strip(92,8,4,20);   // Mikan west, before the ranch
    forest_strip(92,68,4,8);   // and after it
    int last=shore_find(ROUTE52,SHELL,11);
    REQUIRE(last>=0 && !near[last]);
    unlock();buildings_from_here();
    collect_at(last);
    REQUIRE(bag_shells(&a.bag)==4);finds();
    REQUIRE(shore_find(MIKAN,DOOR,5)<0 && shore_find(MIKAN,DOOR,6)<0);
    open_edge(THICKET,161,8,3);
    for(int n=0;n<25;n++)idle();
    REQUIRE(!g.grove && g.nearby<0);
    buildings_from_here();
    forest_ring(THICKET);
    finds();
    REQUIRE(shore_find(THICKET,DOOR,1)<0 && shore_find(THICKET,DOOR,2)<0);
    open_edge(MIKAN,115,135,1);
    for(int n=0;n<20;n++)idle();
    REQUIRE(g.grove==1 && g.nearby<0);
    east_routes();
    cross_gate(ROUTE52,2,JUNGLE,0,1);
    cross_gate(JUNGLE,2,ROUTE51,1,0);
    open_edge(NORTH,146,115,1);
    open_edge(ROUTE51,82,0,3);
    open_edge(NORTH,111,150,0);
    // These side channels on the opposite shores are separated from
    // the main beaches by rock. Each is reachable only from North.
    open_edge(ROUTE51,73,0,3);
    open_edge(NORTH,137,115,1);
    open_edge(TANGELO,48,11,2);
    open_edge(NORTH,111,131,0);
    walk_to(135*WIDTH+163);
    REQUIRE(g.area==VALENCIA && bag_shells(&a.bag)==4);
    // The back of the checkpoint is visible only via the Field Test
    // chart before Cissy. Story travel above came back the whole way.
    a.islands.flags&=~IS_CISSY;
    coast(SUNBURST);
    search();
    REQUIRE(near[2] && near[3] && !near[13]);
    tally();
    printf("Dive routes: %u trips, %u underwater turns and steps.\n",dives,waypoints);
    adventure_free(&a);
    return 0;
}
