// Start at the Route 55 landing and cross Pinkan, every eastern gate and
// the mountain on the way to Moro. Return through the optional areas using
// the Field Test kit. No position or map writes on the live walk.
#define main existing_journey_tests
#include "journey.c"
#undef main
#include "deep.h"

enum { CELLS=WIDTH*HEIGHT, FRONTIER=4*(WIDTH+HEIGHT), SPOTS=64 };
static Game queue[FRONTIER];
static int path[CELLS],length;
static struct {int to[4];bool via,back,terminal;} node[CELLS];
static bool safe[DISTRICTS][CELLS];
static int approach[SPOTS],sea[AREAS],direction[AREAS];
static bool afloat[SPOTS];
static uint64_t reached[DISTRICTS],used[DISTRICTS];
static unsigned steps,cells,scans,rides,items,talks,passages,objects;
static unsigned contacts,quiet,awakened;
static const int step_x[]={1,0,-1,0},step_z[]={0,1,0,-1};
static int at(const Game *p) {return (int)p->z*WIDTH+(int)p->x;}
static bool accessible(int area,int type,int id) {
    int i=shore_find(area,type,id);
    REQUIRE(i>=0 && i<spot_count);
    return approach[i]!=0;
}
static bool fall(const Game *p) {
    if(p->area!=NAVEL_2F)return false;
    const ShoreWarp *w=shore_gate(p->area,p->x,p->z);
    return w && w->side=='u';
}
static bool event_tile(const Game *p) {
    int x=((int)p->x-shores[p->area].x)/SPAN,z=((int)p->z-shores[p->area].z)/SPAN;
    if(p->area==FUKUHARA_1F && !(a.islands.east&EAST_FUKUHARA_TRACEY))
        return x==16 && (z==4 || z==5);
    if(p->area==NAVEL_2F && !(a.islands.east&EAST_NAVEL_CROSS))
        return (x==24 || x==25) && z==31;
    return false;
}
static bool move(Game *p,float x,float z) {
    // Movement between interaction frames uses update() to keep collision
    // and directional motion deterministic without random wild encounters.
    // Commit a whole ledge hop or ice slide as a single directed edge.
    for(int n=0;n<18;n++) {
        float dx=x-p->x,dz=z-p->z,d=hypotf(dx,dz);
        if(d<.0003f)return true;
        float pace=p->mount.kind==RIDE_SURF?p->mount.pace:1.22f;
        float speed=RUN_SPEED*(p->sailing?pace:1)*(tile(p->x,p->z)=='g'?.89f:1);
        Controls stick={.right=dx/d,.up=-dz/d,.digital=true,.reset=true};
        float px=p->x,pz=p->z;
        update(p,stick,fminf(d,.1875f)/speed);
        REQUIRE(!p->crossing && !p->map && p->dialog<0);
        if(p->hop || ice_moving(p)) {
            for(int i=0;(p->hop || ice_moving(p)) && i<240;i++)
                update(p,(Controls){0},1.f/30);
            REQUIRE(!p->hop && !ice_moving(p));
            return true;
        }
        if(px==p->x && pz==p->z)return false;
    }
    return false;
}
static bool frozen(const Game *p) {
    return p->district==DIST_MT_NAVEL && shore_base(p->area,p->x,p->z)=='I';
}
static bool surf(Game *p,int dx,int dz) {
    int x=(int)p->x+dx,z=(int)p->z+dz;
    // Face the shore using a short stick input, then let the avatar finish
    // turning. On the actual walk use A, the ride prompt and the full jump.
    update(p,(Controls){.right=dx,.up=-dz,.digital=true,.reset=true},1.f/60);
    for(int n=0;n<18;n++)update(p,(Controls){0},1.f/30);
    float u,v;
    if(!surf_approach(p,&u,&v) || (int)u!=x || (int)v!=z)return false;
    if(p==&g) {
        idle();
        REQUIRE(g.mount.hint==PACK_SURF);
        ok();REQUIRE(a.notice && a.pack.field_action==PACK_SURF);
        ok();
        for(int n=0;n<24 && g.mount.launch;n++)idle();
        REQUIRE(g.sailing && g.mount.kind==RIDE_SURF && !g.mount.launch);
        REQUIRE((int)g.x==x && (int)g.z==z);
        rides++;
    } else {
        // The flood fill needs only the exact approach computed by Surf.
        p->x=u;p->z=v;p->sailing=true;
    }
    return true;
}
static bool step(Game *p,int dir) {
    p->shore_lock=true;
    int dx=step_x[dir],dz=step_z[dir];
    int x=(int)p->x+dx,z=(int)p->z+dz;
    float u,v;
    int area=shore_landing(p,dx,dz,&u,&v);
    if(area>=0) {
        if(!sea[area]) {
            Game q=*p;
            for(int n=0;n<6 && !q.crossing;n++)
                update(&q,(Controls){.right=dx,.up=-dz,.digital=true,.reset=true},1.f/30);
            if(q.crossing) {
                REQUIRE(q.area==area);
                sea[area]=at(p);
                direction[area]=dir;
            }
            shore_bind(p);
        }
        return false;
    }
    if(frozen(p))
        return move(p,p->x+dx,p->z+dz);
    char t=tile(x,z);
    if(solid(t) && !(t=='v' && dz==1) && !(t=='>' && dx==1) && !(t=='<' && dx==-1))return false;
    if(!p->sailing && t=='~' && !surf(p,dx,dz))return false;
    if(!move(p,x+.5f,z+.5f))return false;
    // Always stop in the shallows, even when a mount could skim across.
    if(p->mount.kind==RIDE_SURF && tile(p->x,p->z)!='~') {
        for(int n=0;p->sailing && n<12;n++)update(p,(Controls){0},1.f/30);
        REQUIRE(!p->sailing);
        if(p==&g)idle();
        else p->mount=(Mount){0};
    }
    return true;
}
static void center(void) {
    if(!frozen(&g))REQUIRE(move(&g,(int)g.x+.5f,(int)g.z+.5f));
}
static void search(void) {
    REQUIRE(a.mode==PLAY_FIELD && !s->line && !a.notice && g.dialog<0);
    island_flags(&a,&g);
    center();
    update(&g,(Controls){0},1.f/30);
    memset(node,0,sizeof(node));
    memset(approach,0,sizeof(approach));
    memset(sea,0,sizeof(sea));
    int root=at(&g);
    length=1;path[0]=root;queue[0]=g;node[root].via=true;
    for(int k=0;k<length;k++) {
        int j=path[k];
        const Game *p=queue+k%FRONTIER;
        REQUIRE(at(p)==j);
        if(fall(p) || event_tile(p)) {node[j].terminal=true;continue;}
        int i=p->nearby;
        if(i>=0 && (!approach[i] || (afloat[i] && !p->sailing && spots[i].type!=DEPTH))) {
            approach[i]=j;
            afloat[i]=p->sailing;
            reached[p->district]|=UINT64_C(1)<<i;
        }
        for(int d=0;d<4;d++) {
            Game q=*p;
            if(!step(&q,d))continue;
            // District-local edges cannot walk around the gatehouse.
            if(q.area!=p->area) {
                REQUIRE(q.area!=NAVEL && p->area!=NAVEL && q.area!=MORO && p->area!=MORO);
                if(q.area==KINNOW || p->area==KINNOW)REQUIRE(q.x>=134.21f && q.x<137.79f);
            }
            int v=at(&q);
            REQUIRE(v>0 && v<CELLS);
            node[j].to[d]=v;
            if(node[v].via)continue;
            REQUIRE(length-k<FRONTIER);
            queue[length%FRONTIER]=q;
            node[v].via=true;
            path[length++]=v;
        }
    }
    node[root].back=true;
    bool added;
    do {
        added=false;
        for(int k=length-1;k>0;k--) {
            int j=path[k];
            if(node[j].back)continue;
            for(int d=0;d<4;d++)if(node[node[j].to[d]].back) {
                node[j].back=true;
                added=true;
                break;
            }
        }
    }while(added);
    // The one-way drop from upper Ovale returns to the already checked
    // Route 57. Only the story and pit triggers end a path without a turn.
    for(int k=0;k<length;k++) {
        int j=path[k];
        if(node[j].back)safe[g.district][j]=true;
        else if(!node[j].terminal && !safe[g.district][j]) {
            fprintf(stderr,"No return from %d,%d\n",j%WIDTH,j/WIDTH);
            REQUIRE(0);
        }
    }
    scans++;cells+=length;
}

// Replay directions from the current point using the directed edges. A
// ledge, a one-way ice slide or a dismount can make the reverse illegal.
static void walk_to(int target) {
    static int parent[CELLS],turn[CELLS],order[CELLS];
    center();
    int root=at(&g),n=1;
    if(!node[root].via || !target || !node[target].via)
        fprintf(stderr,"Missing walk from %d,%d to %d,%d\n",root%WIDTH,root/WIDTH,target%WIDTH,target/WIDTH);
    REQUIRE(node[root].via && target && node[target].via);
    memset(parent,0,sizeof(parent));
    parent[root]=-1;order[0]=root;
    for(int k=0;k<n && !parent[target];k++) {
        int j=order[k];
        for(int d=0;d<4;d++) {
            int v=node[j].to[d];
            if(!v || parent[v])continue;
            parent[v]=j;turn[v]=d;
            order[n++]=v;
        }
    }
    REQUIRE(parent[target]);
    n=0;
    for(int j=target;j!=root;j=parent[j])order[n++]=j;
    while(n>0) {
        int j=order[--n];
        if(!step(&g,turn[j]) || at(&g)!=j) {
            fprintf(stderr,"Walk missed %d,%d on input %d\n",j%WIDTH,j/WIDTH,turn[j]);
            REQUIRE(0);
        }
        steps++;
    }
}
static void reach(int i) {
    if(i<0 || i>=spot_count || !approach[i])fprintf(stderr,"Missing approach %d\n",i);
    REQUIRE(i>=0 && i<spot_count && approach[i]);
    walk_to(approach[i]);
    REQUIRE(g.nearby==i);
    used[g.district]|=UINT64_C(1)<<i;
}
static void cross_at(int area,int x,int z,int d) {
    walk_to(z*WIDTH+x);
    // Check the whole seam at several frame lengths. On the westward
    // crossing from Route 58, adding 112 once rounded a substep just below
    // x=24 to the far side of Ovale's last cell and stopped the traveller.
    for(int hz=20;hz<=60;hz+=10) {
        Game q=g;
        for(int n=0;n<14 && !q.crossing;n++)
            update(&q,(Controls){.right=step_x[d],.up=-step_z[d],.digital=true,.reset=true},1.f/hz);
        REQUIRE(q.crossing && q.area==area && !solid(tile(q.x,q.z)));
        shore_bind(&g);
    }
    for(int n=0;n<6 && !g.crossing;n++)
        update(&g,(Controls){.right=step_x[d],.up=-step_z[d],.digital=true,.reset=true},1.f/30);
    REQUIRE(g.crossing && g.area==area && !solid(tile(g.x,g.z)));
    g.crossing=false;
    search();
}
static void channel(int area) {
    if(!sea[area])fprintf(stderr,"Missing channel to %d\n",area);
    REQUIRE(sea[area]);
    cross_at(area,sea[area]%WIDTH,sea[area]/WIDTH,direction[area]);
}
static void remove_block(int i) {
    REQUIRE(i>=0 && !collected(&g,i));
    if(spots[i].type==SMASH && !approach[i]) {
        // Returning via B1F, the ladder takes priority until Orange walks
        // up to the rock. The 2x2 landing still leaves room for that turn.
        REQUIRE(g.area==FUKUHARA_1F && g.nearby==shore_find(g.area,DOOR,3));
        for(int n=0;n<16 && g.nearby!=i;n++)
            update(&g,(Controls){.up=1,.digital=true,.reset=true},1.f/30);
        REQUIRE(g.nearby==i);
    } else reach(i);
    ok();dismiss();
    REQUIRE(collected(&g,i));
    if(g.dialog>=0)ok();
    idle();search();
}
static void whirlpool(int area,bool unlock) {
    int i=shore_find(area,WHIRLPOOL,0);
    reach(i);
    REQUIRE(tile(spots[i].x,spots[i].z)=='w' && !collected(&g,i));
    // Simultaneous approach and button press must not select the standalone
    // field's permissive interaction when the previous hit was stale.
    g.nearby=-1;ok();
    REQUIRE(!collected(&g,i) && g.nearby==i && !s->line && g.dialog<0);
    ok();
    if(!unlock) {
        REQUIRE(s->talk_line==ISLE_MayPassWhirlpoolText);
        dismiss();REQUIRE(!collected(&g,i));
        return;
    }
    REQUIRE(s->talk_line==ISLE_AskWhirlpoolText);
    for(int n=0;!s->ask || s->text[s->offset];n++) {REQUIRE(n<90);ok();}
    cancel();dismiss();REQUIRE(!collected(&g,i));
    seen[ISLE_UseWhirlpoolText]=0;ok();dismiss();
    REQUIRE(seen[ISLE_UseWhirlpoolText] && collected(&g,i) && tile(spots[i].x,spots[i].z)=='~');
    idle();search();
}
static void escape_wild(void) {
    Duel *d=&a.duel;
    REQUIRE(a.mode==PLAY_BATTLE && !d->battle.doubles && !d->battle.fishing);
    for(int n=0;d->battle.phase!=BATTLE_CHOICE;n++){REQUIRE(n<600);idle();}
    d->command=CMD_RUN;
    ok();
    for(int n=0;a.mode==PLAY_BATTLE;n++){REQUIRE(n<600);idle();}
    REQUIRE(a.mode==PLAY_FIELD && !a.ambush);
    idle();
}
static void ambush(int i) {
    bool air=shore_events[i].area==FUKUHARA;
    unsigned kind=air?SHADOW_SKY:SHADOW_DEPTHS;
    walk_to(approach[i]);
    REQUIRE(g.area==shore_events[i].area && g.sailing!=air);
    // Check the full path against live collision, then intercept it on
    // the east side of the loop. Test step and A contacts under Repel.
    Game sample=g;
    RouteShadow p;
    float low=WIDTH,high=0;
    for(int n=0;n<720;n++) {
        sample.time=n/30.f;
        REQUIRE(shore_shadow(&sample,i,&p)==(int)kind);
        REQUIRE(air?!solid(tile(p.x,p.z)) && tile(p.x,p.z)!='~':tile(p.x,p.z)=='~');
        low=fminf(low,p.x);high=fmaxf(high,p.x);
    }
    REQUIRE(high-low>3.9f);
    int mark=spots[i].z*WIDTH+(int)roundf(high)-1;
    walk_to(mark);
    bool press=contacts&1;
    for(int n=0;;n++) {
        REQUIRE(n<450 && shore_shadow(&g,i,&p)==(int)kind);
        if(g.nearby==i && hypotf(g.x-p.x,g.z-p.z)<.8f)break;
        idle();
    }
    a.repel=255;
    if(press)ok();
    else frame((Controls){.right=1,.digital=true,.reset=true});
    REQUIRE(a.ambush==kind && a.notice && g.sfx==SFX_RAZOR_WIND);
    REQUIRE(!shore_shadow(&g,i,&p) && !collected(&g,i));
    for(int n=0;a.ambush;n++){REQUIRE(n<50);idle();}
    Duel *d=&a.duel;
    REQUIRE(a.mode==PLAY_BATTLE && d->ambush==kind && d->battle.surfing!=air);
    REQUIRE(d->battle.environment==(air?BENV_TALL_GRASS:BENV_WATER));
    bool matched=false;
    for(int j=0;j<100;j++)
        if(encounter_shadow_at(g.area,kind,j).species==d->battle.mon[1].species)matched=true;
    REQUIRE(matched);
    escape_wild();
    REQUIRE((g.shadows_taken&shadow_bit(shore_events[i].value)) && !shore_shadow(&g,i,&p));
    used[g.district]|=UINT64_C(1)<<i;
    contacts++;
}
// Each check stands on a reachable cave floor or water tile. Before
// Old Amber the encounter gate rejects without even drawing a species.
static void cave_wild(bool sea) {
    int j=0;
    for(int k=0;k<length;k++) {
        int v=path[k];
        if(node[v].back && ground_at(v%WIDTH,v/WIDTH)==(sea?'~':'a') &&
           tile(v%WIDTH,v/WIDTH)==(sea?'~':'a')) {j=v;break;}
    }
    REQUIRE(j);
    walk_to(j);
    REQUIRE(g.sailing==sea && g.district==DIST_FUKUHARA_CAVE);
    a.repel=0;
    unsigned seed=a.seed;
    if(!g.blood_moon) {
        for(int n=0;n<64;n++)REQUIRE(!adventure_wild(&a,&g));
        REQUIRE(a.seed==seed);
        quiet++;
    } else {
        for(int n=0;!adventure_wild(&a,&g);n++)REQUIRE(n<256);
        REQUIRE(a.duel.battle.surfing==sea && a.duel.battle.environment==BENV_CAVE);
        escape_wild();
        awakened++;
    }
    a.repel=255;
}
static void gather(void) {
    for(int i=0;i<spot_count;i++) {
        int type=spots[i].type;
        if(!approach[i] || !node[approach[i]].back || collected(&g,i))continue;
        if(type==DEPTH && !(used[g.district]>>i&1)) {
            ambush(i);
            continue;
        }
        if(type==LOCAL) {
            const ShoreEvent *e=shore_events+i;
            int code=challenger_id(e->area,e->index);
            if(code<=CH_OLD_ORDINARY || code>CH_ORDINARY || (used[g.district]>>i&1))continue;
            reach(i);ok();
            REQUIRE(s->line && s->talk_line==island_trainer(e->area,ROOM_OUTSIDE,e->index,ISLE_AFTER));
            dismiss();talks++;
            continue;
        }
        if(type<SHELL || type>DIG)continue;
        uint16_t id=shore_events[i].value;
        int count=type==SHELL?bag_shells(&a.bag):bag_quantity(&a.bag,id);
        reach(i);ok();
        if(s->line) {
            REQUIRE(s->talk_line==ISLE_AskDigSpotText && !g.sailing);
            dismiss();
            if(dig_shell(i)) {
                REQUIRE(g.area==ROUTE58_EAST && g.unearthed.type==SHELL);
                REQUIRE(!collected(&g,i) && bag_shells(&a.bag)==count);
                idle();
                REQUIRE(g.nearby==i && !dig_required(&g,i));
                ok();
            }
        }
        for(int n=0;g.gathering && n<80;n++)idle();
        REQUIRE(!g.gathering && g.dialog==i && collected(&g,i));
        REQUIRE((type==SHELL?bag_shells(&a.bag):bag_quantity(&a.bag,id))==count+1);
        ok();idle();
        REQUIRE(g.dialog<0 && !a.notice);
        items++;
    }
}
static void enter(int area,int door_id,int dest) {
    reach(shore_find(area,DOOR,door_id));
    ok();
    REQUIRE(a.mode==PLAY_FIELD && g.area==dest && !solid(tile(g.x,g.z)));
    for(int i=0;i<14;i++)idle();
    passages++;
    search();
}
static void gate(int area,int door_id,int dest,int dx,int dz) {
    const ShoreWarp *w=shore_exit(area,door_id);
    reach(shore_find(area,DOOR,door_id));
    ok();
    REQUIRE(a.mode==PLAY_ROOM && s->room==indoor_by_map(w->to));
    for(int i=0;i<180 && a.mode==PLAY_ROOM;i++)
        frame((Controls){.right=dx,.up=-dz,.digital=true});
    REQUIRE(a.mode==PLAY_FIELD && g.area==dest && !solid(tile(g.x,g.z)));
    for(int i=0;i<14;i++)idle();
    passages++;
    search();
}
static void interiors(void) {
    for(int i=0;i<spot_count;i++)if(spots[i].type==DOOR && approach[i]) {
        int area=shore_events[i].area,index=shore_events[i].index;
        const ShoreWarp *w=shore_exit(area,index);
        int room=indoor_by_map(w->to);
        if(room<0 || east_gate(room))continue;
        reach(i);ok();
        REQUIRE(a.mode==PLAY_ROOM && s->room==room);
        idle();
        for(int n=0;n<24 && a.mode==PLAY_ROOM;n++)frame((Controls){.up=-1});
        REQUIRE(a.mode==PLAY_FIELD && g.area==area && !solid(tile(g.x,g.z)));
        passages++;
    }
}
static int square(int area,int x,int z) {
    return (int)shore_z(area,z)*WIDTH+(int)shore_x(area,x);
}
static void climb(int area,int x,int z,int sign) {
    int h=area==FUKUHARA?2:1;
    walk_to(square(area,x,z+sign*h));
    update(&g,(Controls){.up=sign,.digital=true,.reset=true},1.f/30);
    ok();REQUIRE(s->ask==ASK_YES);dismiss();
    REQUIRE(g.climb);
    for(int t=0;g.climb && t<60;t++)idle();
    REQUIRE(!g.climb && at(&g)==square(area,x,z-sign*h));
    search();
}
static float stick(float v) {
    return v==0?0:copysignf(fminf(1,.14f+.81f*fabsf(v)),v);
}
// Find a chain of adjoining submerged cells. Follow it by steering a real
// mount, including braking around corners and crossing into the next bank.
static void swim(int col,int row,bool crossing) {
    Mount *m=&g.mount;
    int area=m->place;
    DiveGrid grid=deep_grid(area);
    int width=2*grid.cx,height=2*grid.cz;
    enum { MAX=40*40 };
    int prev[MAX]={0},order[MAX];
    int from=deep_j(area,m->z)*width+deep_i(area,m->x),dest=row*width+col;
    REQUIRE(width*height<=MAX && from>=0 && from<width*height && dest>=0 && dest<width*height);
    prev[from]=-1;order[0]=from;
    int n=1;
    for(int k=0;k<n && !prev[dest];k++) {
        int j=order[k];
        for(int d=0;d<4;d++) {
            int x=j%width+step_x[d],z=j/width+step_z[d],v=z*width+x;
            if(x<0 || z<0 || x>=width || z>=height || prev[v] || deep_wall(dive_cell(area,x,z)))continue;
            prev[v]=j+1;order[n++]=v;
        }
    }
    REQUIRE(prev[dest]);
    n=0;
    for(int j=dest;j!=from;j=prev[j]-1)order[n++]=j;
    while(n || crossing) {
        bool cross=!n;
        int j=cross?dest:order[--n];
        float tx=4*(j%width-grid.cx)+2,tz=4*(j/width-grid.cz)+2;
        if(cross)tz+=area==GRAPEFRUITS?-4:4;
        for(int k=0;m->place==area;k++) {
            REQUIRE(k<180 && m->kind==RIDE_DIVE && a.mode==PLAY_FIELD && !a.notice);
            float dist=hypotf(tx-m->x,tz-m->z);
            if(dist<.15f && m->velocity<.5f)break;
            float angle=remainderf(m->heading-atan2f(tx-m->x,tz-m->z),6.2831853f);
            float power=fabsf(angle)<.22f?fminf(.94f,dist*1.5f/(5.2f*m->pace)):0;
            frame((Controls){.right=stick(angle*12),.up=stick(power)});
        }
        if(cross) {REQUIRE(m->place!=area);return;}
        REQUIRE(m->place==area);
    }
}
static void treasure(void) {
    Mount *m=&g.mount;
    for(int i=0;i<DIVE_SITES;i++)if(deep_active(m,i) && dive_sites[i].item) {
        Opening p=deep_site(i);
        int id=dive_sites[i].item,count=bag_quantity(&a.bag,id);
        swim(deep_i(m->place,p.x),deep_j(m->place,p.z),false);
        for(int n=0;!m->dive_target && n<50;n++)frame((Controls){.descend=true});
        REQUIRE(m->dive_target==i+1);
        ok();
        REQUIRE(a.notice && !deep_active(m,i) && bag_quantity(&a.bag,id)==count+1);
        ok();
        for(int n=0;m->y<-5.6f && n<50;n++)frame((Controls){.rise=true});
        REQUIRE(m->y>=-5.6f && m->kind==RIDE_DIVE);
    }
    REQUIRE(a.islands.dive_items==31);
}
static void dive(int area,int x,int z,int dest,int u,int v) {
    walk_to(square(area,x,z));
    REQUIRE(g.area==area && dive_patch(area,g.x,g.z));
    REQUIRE(move(&g,shore_x(area,x),shore_z(area,z)));
    idle();REQUIRE(g.mount.hint==PACK_DIVE);
    ok();REQUIRE(a.notice && a.pack.field_action==PACK_DIVE);
    ok();REQUIRE(g.mount.kind==RIDE_DIVE);
    a.repel=255;
    if(area==ROUTE56_WEST)treasure();
    if(area!=dest) {
        if(area==GRAPEFRUITS)swim(2,0,true);
        else swim(6,27,true);
        REQUIRE(g.mount.place==dest);
    }
    DiveGrid target=deep_grid(dest);
    swim(u-target.dx,v-target.dz,false);
    REQUIRE(g.mount.hint);
    for(int n=0;n<90 && g.mount.kind==RIDE_DIVE;n++)frame((Controls){.rise=true});
    REQUIRE(g.area==dest && g.mount.kind==RIDE_SURF && g.sailing);
    REQUIRE(hypotf(shore_x(dest,u)-g.x,shore_z(dest,v)-g.z)<.5f);
    search();
}
static void ancient(void) {
    PartyMon mon;
    REQUIRE(party_generate(&mon,BD_CELEBI,45,101) && party_add(&a.party,&mon));
    walk_to(square(FUKUHARA_2F,4,6));
    for(int n=0;n<12 && !s->line;n++)frame((Controls){.up=1,.digital=true,.reset=true});
    REQUIRE(s->line);
    dismiss();
    REQUIRE(g.area==FUKUHARA_PAST);
    search();
    enter(FUKUHARA_PAST,1,FUKUHARA_2F_PAST);
    reach(shore_find(FUKUHARA_2F_PAST,CREATURE,1));ok();
    REQUIRE(a.mode==PLAY_BATTLE && a.duel.battle.fixed_trap);
    for(int i=0;a.mode==PLAY_BATTLE;i++) {REQUIRE(i<18000);ok();}
    REQUIRE(a.duel.battle.result==BATTLE_WON);
    dismiss();
    REQUIRE(g.area==FUKUHARA_2F && (a.islands.east&EAST_TRAVEL_COMPLETE));
    search();
}
static void south_rail(int dir) {
    walk_to(square(GRAPEFRUITS,dir<0?39:28,32));
    idle();
    REQUIRE(g.mount.hint==PACK_LOAN);
    ok();
    REQUIRE(g.mount.kind==RIDE_BOARD && g.mount.loan);
    bool riding=false;
    for(int n=0;n<130;n++) {
        frame((Controls){.right=dir,.digital=true,.reset=true,.fast=true});
        if(on_rail(&g))riding=true;
        else if(riding)break;
    }
    REQUIRE(riding && !g.sailing && !on_rail(&g) && g.mount.kind==RIDE_NONE);
    REQUIRE(dir<0?g.x<90:g.x>=110);
    search();
}
static void upper_rail(bool east) {
    int x=east?58:61,z=east?8:18;
    walk_to(square(GRAPEFRUITS,x,z));
    REQUIRE(move(&g,shore_x(GRAPEFRUITS,x),shore_z(GRAPEFRUITS,z)));
    idle();
    REQUIRE(g.mount.hint==PACK_LOAN);
    ok();
    REQUIRE(g.mount.kind==RIDE_BOARD && g.mount.loan);
    if(!east) {
        for(int j=0;j<90 && g.x>145.08f;j++)
            frame((Controls){.right=-1,.digital=true,.reset=true});
        REQUIRE(fabsf(g.x-145)<.1f && on_rail(&g));
    }
    for(int j=0;j<90 && fabsf(g.z-89)>.06f;j++)
        frame((Controls){.up=east?-1:1,.digital=true,.reset=true});
    REQUIRE(fabsf(g.z-89)<.1f);
    frame((Controls){.right=east?-1:1,.fast=true,.digital=true,.reset=true});
    REQUIRE(rail_transfer(&g));
    for(int j=0;g.hop;j++){REQUIRE(j<30);idle();}
    if(east) {
        for(int j=0;j<90 && g.z<100.9f;j++)
            frame((Controls){.up=-1,.digital=true,.reset=true});
        for(int j=0;j<90 && g.x<154.2f;j++)
            frame((Controls){.right=1,.digital=true,.reset=true});
        REQUIRE(g.x>=154);
    } else {
        for(int j=0;j<90 && g.z>81.9f;j++)
            frame((Controls){.up=1,.digital=true,.reset=true});
        REQUIRE(g.z<82);
    }
    REQUIRE(!on_rail(&g) && !g.sailing && g.mount.kind==RIDE_NONE);
    search();
}
static void face_story(int area,int x,int z,int dx,int dz,int code) {
    int j=square(area,x,z);
    if(!node[j].via)j--;
    if(!node[j].via)j-=WIDTH;
    if(!node[j].via)j++;
    walk_to(j);
    for(int n=0;n<18 && !s->line;n++)
        frame((Controls){.right=dx,.up=-dz,.digital=true,.reset=true});
    REQUIRE(s->line);
    if(code)duel(code,true);else dismiss();
    search();
}
static void report(void) {
    for(int d=DIST_FUKUHARA;d<=DIST_MT_NAVEL;d++)for(int i=0;i<shore_count(d);i++) {
        const ShoreEvent *e;
        const Spot *spot=shore_object(d,i,&e);
        if(e->area==FUKUHARA_B1F && spot->type==LOCAL)continue; // Source debug warp.
        // These three enter through scripts instead of an A-button hit.
        if(e->area==FUKUHARA_1F && spot->type==LOCAL)REQUIRE(a.islands.east&EAST_FUKUHARA_TRACEY);
        else if(e->area==FUKUHARA_2F && spot->type==CREATURE)REQUIRE(a.islands.east&EAST_TRAVEL_COMPLETE);
        else if(e->area==NAVEL_2F && spot->type==LOCAL && e->index==1)REQUIRE(a.islands.east&EAST_NAVEL_CROSS);
        else if(!(reached[d]>>i&1)) {
            fprintf(stderr,"Unreachable object %d in area %d (%s)\n",e->index,e->area,spot->label);
            REQUIRE(0);
        }
        if(spot->type>=SHELL && spot->type<=WHIRLPOOL)REQUIRE(shore_objects(&g,d)>>i&1);
        objects++;
    }
    REQUIRE(talks==CH_EAST_ORDINARY-5 && items==57);
    REQUIRE(contacts==5 && quiet==6 && awakened==3);
}

static void orchard(void) {
    PartyMon mon;
    REQUIRE(party_generate(&mon,BD_SEEL,5,34) && party_add(&a.party,&mon));
    bool found=false;
    for(int k=0;k<length && !found;k++) {
        int j=path[k],x=j%WIDTH,z=j/WIDTH;
        if(!node[j].back || tile(x,z)=='~')continue;
        for(int d=0;d<4;d++) {
            if(!forest(tile(x+step_x[d],z+step_z[d])))continue;
            walk_to(j);
            if(g.nearby>=0 || g.sailing)break;
            frame((Controls){.right=step_x[d],.up=-step_z[d],.digital=true,.reset=true});
            for(int f=0;f<18;f++)idle();
            if(g.nearby<0)found=true;
            break;
        }
    }
    REQUIRE(found && g.area==GRAPEFRUITS);
    int grepa=bag_quantity(&a.bag,BAG_GREPA_BERRY);
    a.repel=250;
    // FieldItemRandom rolls 175 and 222. The last orchard slot replaces
    // Pink Apricorn with Grepa, and the next trial should give no item.
    a.seed=1155;
    ok();REQUIRE(s->talk_line==ISLE_AskHeadbuttText);
    dismiss();
    REQUIRE(bag_quantity(&a.bag,BAG_GREPA_BERRY)==grepa+1);
    a.seed=1629;
    seen[ISLE_HeadbuttNothingText]=0;
    ok();dismiss();
    REQUIRE(seen[ISLE_HeadbuttNothingText] && bag_quantity(&a.bag,BAG_GREPA_BERRY)==grepa+1);
    Bag before=a.bag;
    a.repel=0;a.lure=200;
    ok();dismiss();
    REQUIRE(a.mode==PLAY_BATTLE && !memcmp(&before,&a.bag,sizeof(Bag)));
    escape_wild();
    a.lure=0;a.repel=255;
}

static void basement(void) {
    enter(FUKUHARA,1,FUKUHARA_1F);
    REQUIRE(!accessible(FUKUHARA_1F,DOOR,3));
    remove_block(shore_find(FUKUHARA_1F,SMASH,2));
    enter(FUKUHARA_1F,3,FUKUHARA_B1F);
    gather();
    cave_wild(false);cave_wild(true);
    enter(FUKUHARA_B1F,2,FUKUHARA_B2F);
    gather();
    cave_wild(false);cave_wild(true);
    enter(FUKUHARA_B2F,2,FUKUHARA_B3F);
    gather();
    cave_wild(false);
    reach(shore_find(g.area,SIGN,3));ok();dismiss();
    REQUIRE(g.blood_moon && bag_quantity(&a.bag,BAG_OLD_AMBER)==1);
    cave_wild(false);
    enter(FUKUHARA_B3F,1,FUKUHARA_B2F);
    enter(FUKUHARA_B2F,1,FUKUHARA_B1F);
    cave_wild(false);cave_wild(true);
    enter(FUKUHARA_B1F,3,FUKUHARA_TUNNEL);
    enter(FUKUHARA_TUNNEL,1,FUKUHARA);
    gather();
    dive(ROUTE56_WEST,32,6,ROUTE56_WEST,10,34);
    gather();
    dive(ROUTE56_WEST,10,34,ROUTE56_WEST,32,6);
    enter(FUKUHARA,3,FUKUHARA_TUNNEL);
    enter(FUKUHARA_TUNNEL,2,FUKUHARA_B1F);
    enter(FUKUHARA_B1F,1,FUKUHARA_1F);
    remove_block(shore_find(FUKUHARA_1F,SMASH,2));
    enter(FUKUHARA_1F,1,FUKUHARA);
}

static void main_route(void) {
    channel(ROUTE56_WEST);
    REQUIRE(!sea[ROUTE56_EAST]);
    whirlpool(FUKUHARA,false);
    gather();interiors();
    enter(FUKUHARA,1,FUKUHARA_1F);
    REQUIRE(!accessible(FUKUHARA_1F,DOOR,2));
    face_story(FUKUHARA_1F,15,5,1,0,CH_FUKUHARA_TRACEY);
    REQUIRE(!accessible(FUKUHARA_1F,DOOR,3));
    gather();
    cave_wild(false);
    enter(FUKUHARA_1F,2,ROUTE56_EAST);
    gather();
    whirlpool(ROUTE56_EAST,false);
    REQUIRE(!sea[FUKUHARA] && !accessible(KINNOW,DOOR,1));
    gate(ROUTE56_EAST,4,ROUTE56_EAST,0,-1);
    // Walk from the southern gate to every resident, including the
    // deckhand across the gangway, and back to the pavement.
    for(int id=1;id<=9;id++) {
        reach(shore_find(KINNOW,LOCAL,id));
        REQUIRE(!g.sailing && g.area==KINNOW);
        if(id==5)REQUIRE(g.z>=90 && g.z<94 && g.x>=164 && g.x<184);
    }
    for(int i=3;i<=6;i++)REQUIRE(accessible(KINNOW,DOOR,i));
    interiors();
    gate(KINNOW,1,ROUTE57,1,0);
    gather();
    channel(GRAPEFRUITS);
    gather();
    REQUIRE(!sea[ROUTE58]);
    remove_block(shore_find(GRAPEFRUITS,TREE,0));
    channel(ROUTE58);
    gather();
    channel(OVALE);
    gather();
    channel(ROUTE58);
    interiors();
    gate(ROUTE58_EAST,1,NAVEL,1,0);
    REQUIRE(!accessible(NAVEL,DOOR,7) && !accessible(NAVEL,DOOR,8));
    interiors();
    reach(shore_find(NAVEL,LOCAL,4));ok();dismiss();
    REQUIRE(a.islands.east&EAST_DANNY_CAVE);
    search();
    enter(NAVEL,6,NAVEL_1F);
    gather();
    enter(NAVEL_1F,2,NAVEL_B1F);
    gather();
    enter(NAVEL_B1F,2,NAVEL_1F);
    enter(NAVEL_1F,4,NAVEL_2F);
    REQUIRE(!accessible(NAVEL_2F,DOOR,2));
    face_story(NAVEL_2F,24,30,0,1,CH_NAVEL_CROSS);
    gather();
    enter(NAVEL_2F,2,NAVEL);
    face_story(NAVEL,18,15,0,1,0);
    reach(shore_find(NAVEL,LOCAL,3));ok();dismiss();
    REQUIRE((a.islands.east&EAST_DANNY_GYM) && bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB));
    search();
    interiors();
    // The separate Navel Gym driver handles its climbing puzzle.
    reach(shore_find(NAVEL,DOOR,8));ok();idle();
    REQUIRE(g.area==NAVEL_GYM && g.nearby==shore_find(NAVEL_GYM,DOOR,1));
    ok();idle();REQUIRE(g.area==NAVEL);
    passages+=2;search();
    climb(NAVEL,14,13,-1);
    climb(NAVEL,12,15,-1);
    climb(NAVEL,6,17,-1);
    climb(NAVEL,6,17,1);
    climb(NAVEL,22,17,-1);
    gate(NAVEL,4,ROUTE58_EAST,-1,0);
    cross_at(GRAPEFRUITS,45,155,1);
    upper_rail(true);
    gather();
    orchard();
    south_rail(-1);
    gather();
    reach(shore_find(GRAPEFRUITS,CREATURE,14));ok();dismiss();
    channel(ROUTE59);
    gather();
    REQUIRE(!accessible(MORO,DOOR,1));
    gate(ROUTE59,1,MORO,0,1);
    REQUIRE(!a.quick && !bag_quantity(&a.bag,BAG_SKATEBOARD));
    REQUIRE(!bag_quantity(&a.bag,BAG_HM_DIVE) && !bag_quantity(&a.bag,BAG_HM_WHIRLPOOL));
    remove_block(shore_find(MORO,TREE,0));
    gate(MORO,2,ROUTE59,0,-1);
    cross_at(GRAPEFRUITS,129,44,3);
    gather();
    channel(ROUTE59);
    whirlpool(ROUTE59,false);
}

static void return_route(void) {
    // Field Test supplies the additional HMs for the optional coves.
    a.quick=true;
    adventure_test_hms(&a.bag);
    REQUIRE(bag_field_user(&a.bag,&a.party,BD_WHIRLPOOL)>=0);
    whirlpool(ROUTE59,true);
    channel(GRAPEFRUITS);
    gather();
    channel(ROUTE59);
    cross_at(GRAPEFRUITS,112,44,3);
    south_rail(1);
    upper_rail(false);
    channel(ROUTE58);
    cross_at(GRAPEFRUITS,87,155,1);
    dive(GRAPEFRUITS,30,0,ROUTE58,20,6);
    gather();
    dive(ROUTE58,20,6,GRAPEFRUITS,62,10);
    dive(GRAPEFRUITS,62,10,GRAPEFRUITS,30,0);
    channel(ROUTE58);
    cross_at(GRAPEFRUITS,45,155,1);
    channel(ROUTE57);
    gate(ROUTE57,2,KINNOW,-1,0);
    gate(ROUTE56_EAST,3,ROUTE56_EAST,0,1);
    whirlpool(ROUTE56_EAST,true);
    gather();
    channel(FUKUHARA);
    RouteShadow bird;
    REQUIRE(shore_shadow(&g,shore_find(FUKUHARA,DEPTH,4),&bird)==SHADOW_SKY);
    whirlpool(FUKUHARA,true);
    basement();
    climb(FUKUHARA,37,14,1);
    gather();
    enter(FUKUHARA,4,FUKUHARA_2F);
    ancient();
    gather();
    enter(FUKUHARA_2F,1,FUKUHARA);
    climb(FUKUHARA,37,14,-1);
    channel(PINKAN);
}

int main(void) {
    reset(true);
    // Play ordinary trainers' after-battle conversations. Their complete
    // battle roster and the gym challenge are driven by separate tests.
    a.quick=false;
    a.islands.flags|=IS_LAPRAS|IS_CISSY;
    a.islands.wins=(UINT64_C(1)<<CH_OLD_ORDINARY)-1;
    a.islands.wins_east=(UINT32_C(1)<<(CH_EAST_ORDINARY-5))-1;
    a.islands.east|=EAST_PRIMA|EAST_JENNY;
    REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1) && bag_add(&a.bag,BAG_HM_CUT,1));
    REQUIRE(bag_add(&a.bag,BAG_TM_DIG,1) && bag_add(&a.bag,BAG_SHELL_BOX,1));
    PartyMon mon;
    REQUIRE(party_generate(&mon,BD_RHYDON,40,17) && party_add(&a.party,&mon));
    a.repel=255;
    coast(ROUTE55);
    search();
    main_route();
    return_route();
    report();
    printf("Pinkan to Moro and back, %u steps, %u cells in %u scans, %u Surf rides, "
           "%u objects, %u field items, 5 reef treasures, %u trainers, %u doors, "
           "%u ambushes, Headbutt and %u Blood Moon encounters\n",
           steps,cells,scans,rides,objects,items,talks,passages,contacts,awakened);
    adventure_free(&a);
    return 0;
}
