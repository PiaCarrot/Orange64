// Physical approaches and return paths through Mikan. The journey fixture
// supplies the party, story buttons and battle driver. Its warp shortcuts
// are deliberately unused. All positions here come from movement or doors.
#define main journey_checks
#include "journey.c"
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
static bool step(Game *p,int dir) {
    int dx=unit[dir][0],dz=unit[dir][1];
    int x=(int)p->x+dx,z=(int)p->z+dz;
    char t=tile(x,z);
    if(solid(t) && !(t=='v' && dz==1) && !(t=='>' && dx==1))return false;
    // Each search is district-local. Test the actual open-water edge
    // transitions separately, since these swap the live tile/actor bank.
    if(p->area==NORTH && ((x<WEST && z<shores[TANGELO].d-4) || z<0))return false;
    if(p->area==TANGELO && x>=shores[TANGELO].x+shores[TANGELO].w &&
       z>=shores[TANGELO].z+4)return false;
    if(p->area==ROUTE51 && z>=shores[ROUTE51].z+shores[ROUTE51].d &&
       x<shores[ROUTE51].x+shores[NORTH].w)return false;
    return advance(p,x+.5f,z+.5f);
}
static void visit(const Game *p,int at) {
    int i=p->nearby;
    if(i<0)return;
    REQUIRE(i<SPOTS);
    int type=field_spot(p,i)->type;
    // A hidden A-button find can sit below the water. A soft Dig spot
    // needs a usable land approach, even if the nearest route was Surf.
    if(p->sailing && type!=WHIRLPOOL && type!=DEPTH && type!=LOCAL && type!=DIG)return;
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
static void open_sea(int area,int x,int z,int dir) {
    walk_to(z*WIDTH+x);
    for(int n=0;n<6 && !g.crossing;n++) {
        update(&g,(Controls){.digital=true,.reset=true,
                .right=unit[dir][0],.up=-unit[dir][1]},1.f/30);
    }
    REQUIRE(g.crossing && g.area==area && !solid(tile(g.x,g.z)));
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

static void wall(bool up) {
    int z=up?53:49;
    walk_to(WIDTH*z+157);
    // A short input turns Orange toward the face from the landing.
    update(&g,(Controls){.up=up?1:-1,.digital=true,.reset=true},1.f/30);
    ok();
    if(up) {
        REQUIRE(s->line && !s->ask);dismiss();
        REQUIRE(bag_add(&a.bag,BAG_HM_ROCK_CLIMB,1));
        REQUIRE(bag_field_user(&a.bag,&a.party,BD_ROCK_CLIMB)>=0);
        ok();
    }
    REQUIRE(s->ask==ASK_YES);dismiss();
    REQUIRE(g.climb);
    for(int t=0;g.climb && t<55;t++)idle();
    REQUIRE(!g.climb && (int)g.z==(up?49:53));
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
    wall(true);
    collect_at(tm);
    wall(false);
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
    for(int d=0;d<DISTRICTS;d++)for(int i=0;i<shore_count(d);i++) {
        // Jenny is scripted into Cross's exit scene. Her invisible
        // staging point is never a stand-alone field interaction.
        if(d==DIST_JUNGLE && i==9)continue;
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
    forest_strip(m->x,m->z+m->d,m->w,4);
    forest_strip(m->x-4,m->z,4,m->d);
    forest_strip(m->x+m->w,m->z,4,m->d);
}

int main(void) {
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
    open_sea(TANGELO,48,30,2);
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
    cross_gate(MIKAN,5,THICKET,0,0);buildings_from_here();
    forest_ring(THICKET);
    finds();
    cross_gate(THICKET,1,MIKAN,0,0);
    cross_gate(ROUTE52,2,JUNGLE,0,1);
    cross_gate(JUNGLE,2,ROUTE51,1,0);
    open_sea(NORTH,146,115,1);
    open_sea(ROUTE51,82,0,3);
    open_sea(NORTH,111,150,0);
    // These side channels on the opposite shores are separated from
    // the main beaches by rock. Each is reachable only from North.
    open_sea(ROUTE51,73,0,3);
    open_sea(NORTH,137,115,1);
    open_sea(TANGELO,48,11,2);
    open_sea(NORTH,111,131,0);
    walk_to(135*WIDTH+163);
    REQUIRE(g.area==VALENCIA && bag_shells(&a.bag)==4);
    tally();adventure_free(&a);
    return 0;
}
