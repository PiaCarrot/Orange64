// Indoor actors use the source indices, even if a time gate or quest
// removes a preceding object. Props use a separate collision bit mask.
typedef struct {uint8_t room,x,z,id,role,dir,periods;} Resident;
typedef struct {uint8_t room,x,z,id;} Furnishing;
#include "residents.inc"
#define IS_COUNT(array) (sizeof(array)/sizeof((array)[0]))

static bool island_room(int room) {
    return room>=ROOM_POKECENTER_2F && room<ROOM_COUNT;
}
static bool clinic(int room) { return pokemon_center(room); }
int island_interior_music(int room,const Game *g) {
    if(clinic(room) || room==ROOM_POKECENTER_2F ||
       room==ROOM_TRADE_CENTER || room==ROOM_COLOSSEUM || room==ROOM_TIME_CAPSULE)
        return MUSIC_POKEMON_CENTER;
    switch(room) {
        case ROOM_TANGELO_MART:case ROOM_MIKAN_MART:case ROOM_MANDARIN_MART:case ROOM_NAVEL_MART:
        case ROOM_KINNOW_MART:
            return MUSIC_POKEMON_MART;
        case ROOM_ABANDONED_HOUSE:return MUSIC_NONE;
        case ROOM_MANDARIN_HOUSE:case ROOM_CUT_MASTER_HOUSE:case ROOM_NAME_RATER_HOUSE:
        case ROOM_RADIO_LOBBY:return MUSIC_CIANWOOD_CITY;
        case ROOM_RADIO_B1:case ROOM_RADIO_B2:return MUSIC_RATICATE_RADIO;
        case ROOM_MILLSWEET_LAB:case ROOM_MAGIKARP_HOUSE:case ROOM_ROUTE_55_MANIACS_HOUSE:
            return MUSIC_RANCH_THEME;
        case ROOM_MATEOS_HOUSE:case ROOM_GLASSBLOWERS_HOUSE_1:case ROOM_GLASSBLOWERS_HOUSE_2:
        case ROOM_SUNBURST_HOUSE:return MUSIC_MORO_ISLAND;
        case ROOM_CURIO_SHOP:return MUSIC_IMAKUNI_THEME;
        case ROOM_ROUTE_57_GATE:case ROOM_SHELL_HOUSE:
        case ROOM_KINNOW_MAIL:case ROOM_KINNOW_SKATE:return MUSIC_SMALL_TOWN_ORANGE;
        case ROOM_ROUTE_56_GATE:case ROOM_ROUTE_58_GATE:case ROOM_ROUTE_59_GATE:
        case ROOM_NAVEL_LOWER:case ROOM_NAVEL_UPPER:case ROOM_NAVEL_HOUSE:
            return island_period(&g->clock)==IW_NITE?MUSIC_SQUISHY_NIGHT:MUSIC_SQUISHY;
        case ROOM_PINKAN_HOUSE:return island_period(&g->clock)==IW_NITE?
            MUSIC_PINKAN_ISLAND_NIGHT:MUSIC_PINKAN_ISLAND;
        case ROOM_MIKAN_GYM:return MUSIC_GYM;
        case ROOM_RANCH_HOUSE:case ROOM_RANCH_BARN:return MUSIC_RANCH_THEME;
        case ROOM_THICKET_HOUSE:case ROOM_CISSYS_HOUSE:return MUSIC_NATIONAL_PARK;
        case ROOM_JUNGLE_HOUSE:return MUSIC_TANGELO_JUNGLE;
        case ROOM_ROUTE_51_GATE:case ROOM_ROUTE_51_GATE_2F:
        case ROOM_ROUTE_52_GATE:case ROOM_ROUTE_52_GATE_2F:
            return island_period(&g->clock)==IW_NITE?MUSIC_EARLY_ORANGE_ROUTE_NIGHT:MUSIC_EARLY_ORANGE_ROUTE;
        case ROOM_ROUTE_53_GATE:case ROOM_ROUTE_53_GATE_2F:
            return island_period(&g->clock)==IW_NITE?MUSIC_SOME_ROUTE_ORANGE_NIGHT:MUSIC_SOME_ROUTE_ORANGE;
        case ROOM_LAB:case ROOM_LAB_B1:return MUSIC_LAB;
        case ROOM_HANGAR:return island_period(&g->clock)==IW_NITE?MUSIC_ROUTE_NIGHT:MUSIC_ROUTE;
        default:return room>=ROOM_MIKAN_HOUSE?MUSIC_MIKAN_ISLAND:
                       island_room(room)?MUSIC_SMALL_TOWN_ORANGE:MUSIC_VALENCIA;
    }
}
static StoryActor *resident_actor(Story *s,int n) {
    assert(n>0 && (unsigned)n<=IS_COUNT(s->source));
    return n==1?&s->host:n==2?&s->helper:&s->visitor[n-3];
}
static bool present(const Adventure *a,const Resident *r,int period) {
    uint32_t flags=a->islands.flags;
    if(!(r->periods&(1<<period)))return false;
    if(r->room>=ROOM_ABANDONED_HOUSE && north_hidden(a,-1,r->room,r->id))return false;
    if(r->room==ROOM_CURIO_SHOP && r->id<8 && curio_purchased(a,r->id))return false;
    switch(r->room) {
    case ROOM_NAVEL_UPPER:
        if(r->id==5)return bag_shells(&a->bag)>=20 && !(a->islands.east&EAST_RANGI);
        break;
    case ROOM_MATEOS_HOUSE:
        if(r->id==5 || r->id==7)return !(a->islands.east&EAST_MATEO);
        if(r->id==4 || r->id==8)return a->islands.east&EAST_PASSION;
        break;
    case ROOM_POKECENTER_2F:return r->id!=3;
    case ROOM_TRADE_CENTER:case ROOM_COLOSSEUM:return false;
    case ROOM_TANGELO_CENTER:
        return r->id!=5 || (flags&(IS_ROCKETS|IS_TRACEY_CENTER))==IS_ROCKETS;
    case ROOM_MIKAN_GYM:
        if(r->id==15)return !(flags&IS_SENTA_LEFT);
        if(r->id==2 || (r->id>=5 && r->id<=7))return a->female;
        if(r->id==3 || (r->id>=8 && r->id<=10))return !a->female;
        break;
    case ROOM_ROUTE_53_GATE:if(r->id==4)return !(flags&IS_SCAN);break;
    case ROOM_CISSYS_HOUSE:return flags&IS_SENTA_LEFT;
    case ROOM_TANGELO_SOUTH_HOUSE:case ROOM_THICKET_HOUSE:case ROOM_JUNGLE_HOUSE:
        return r->id!=2 || !story_indoor_gift(a,r->room);
    }
    return true;
}
static void island_cast(Adventure *a,const Game *g) {
    Story *s=&a->story;
    s->host=s->helper=(StoryActor){0};
    memset(s->source,0,sizeof(s->source));
    s->period=island_period(&g->clock);
    s->visitors=s->props=0;
    if(s->room==ROOM_HANGAR) {
        // An island ticket agent, the mechanic and a waiting passenger.
        s->host=player(2,1,DOWN,ACT_AIDE);
        s->helper=player(11,3,LEFT,ACT_FISHER);
        s->visitor[0]=player(5,5,DOWN,ACT_YOUNGSTER);
        s->visitor[0].sit=1;
        s->visitors=1;
        s->source[0]=1;s->source[1]=2;s->source[2]=3;
        return;
    }
    int people=0;
    for(unsigned i=0;i<IS_COUNT(residents);i++) {
        const Resident *r=&residents[i];
        if(r->room!=s->room || !present(a,r,s->period))continue;
        if(!r->role) {s->props|=1u<<r->id;continue;}
        assert((unsigned)people<IS_COUNT(s->source));
        s->source[people++]=r->id;
        StoryActor *m=resident_actor(s,people);
        int seat=indoor_chair(s->room,r->x,r->z);
        float dir=seat==1?RIGHT:seat==-1?LEFT:seat==2?DOWN:
                  (float[]){DOWN,UP,LEFT,RIGHT}[r->dir];
        *m=player(r->x,r->z,dir,r->role);
        m->sit=seat?1:0;
    }
    s->visitors=people>2?people-2:0;
}
static int island_prop(const Story *s,int x,int z) {
    if(s->props)for(unsigned i=0;i<IS_COUNT(residents);i++) {
        const Resident *r=&residents[i];
        if(r->room==s->room && !r->role && (s->props&(1u<<r->id)) &&
           r->x==x && r->z==z)return r->id;
    }
    return 0;
}
// Keep the Itemfinder and the actual interaction in sync. A radio prize
// uses north.items, independent of the first three room pickups.
enum { BG_NORMAL, BG_HIDDEN, BG_TAKEN };
static int room_pickup(const Adventure *a,const Furnishing *r) {
    unsigned taken;
    if(r->room==ROOM_ROUTE_51_GATE && r->id==3)taken=a->islands.flags&IS_NET;
    else if(r->room==ROOM_TANGELO_MART && r->id==1)taken=a->islands.flags&IS_PREMIER;
    else if(r->room==ROOM_RANCH_BARN && r->id==1)taken=a->islands.flags&IS_REVIVE;
    else if(r->room==ROOM_RADIO_B1 && r->id==13)taken=a->north.items&(1u<<3);
    else if(r->room==ROOM_RADIO_B2 && r->id==1)taken=a->north.items&(1u<<4);
    else return BG_NORMAL;
    return taken?BG_TAKEN:BG_HIDDEN;
}
bool story_itemfinder(const Adventure *a) {
    const Story *s=&a->story;
    int x=roundf(s->hero.x),z=roundf(s->hero.z);
    for(unsigned i=0;i<IS_COUNT(furnishings);i++) {
        const Furnishing *r=&furnishings[i];
        if(r->room==s->room && itemfinder_range(r->x-x,r->z-z) &&
           room_pickup(a,r)==BG_HIDDEN)return true;
    }
    return false;
}
static int island_bg(const Adventure *a,int x,int z) {
    int room=a->story.room;
    if(room==ROOM_HANGAR) {
        if(z==2 && x>=1 && x<=4)return 1;
        if(z==2 && x>=5 && x<=13)return 2;
        if(z==5 && x==8)return 3;
        if((x==13 && z==3) || (x>=12 && x<=13 && z==5))return 4;
        return 0;
    }
    for(unsigned i=0;i<IS_COUNT(furnishings);i++) {
        const Furnishing *r=&furnishings[i];
        if(r->room!=room || x!=r->x || z!=r->z)continue;
        if(room_pickup(a,r)==BG_TAKEN)continue;
        return r->id;
    }
    return 0;
}

static void hide_person(Game *g,int area,int index) {
    int i=shore_find(area,LOCAL,index);
    if(i<0)i=shore_find(area,CREATURE,index);
    if(i>=0)g->hidden|=UINT64_C(1)<<i;
}
static void sync_feeder(const Islands *m,Game *g) {
    int block=field_district==DIST_PINKAN?m->pinkan_block:
              field_district==DIST_CAVE?m->cave_block:0;
    g->feeder=block>=BAG_GRASSY_BLOCK && block<=BAG_CRUNCHYBLOCK?
              1+block-BAG_GRASSY_BLOCK:0;
}
static bool cleared_tree(const Adventure *a,const Spot *p,const ShoreEvent *e) {
    if(p->type!=TREE)return false;
    if(e->area==SUNBURST)return (a->islands.east&EAST_TREES)!=0;
    return e->area==MANDARIN && p->x==shore_x(MANDARIN,8) &&
           p->z==shore_z(MANDARIN,24) && north_granny_helped(a);
}
void island_flags(Adventure *a,Game *g) {
    sync_feeder(&a->islands,g);
    g->peer_hidden=g->hidden=0;
    if(field_district==DIST_SUNBURST) {
        // The south beach is visible before the port changes banks.
        for(int i=0,n=shore_count(DIST_MANDARIN);i<n;i++) {
            const ShoreEvent *e;
            const Spot *p=shore_object(DIST_MANDARIN,i,&e);
            if(e->area!=MANDARIN)continue;
            if(((p->type==LOCAL || p->type==CREATURE) &&
                north_hidden(a,MANDARIN,ROOM_OUTSIDE,e->index)) ||
               cleared_tree(a,p,e))
                g->peer_hidden|=UINT64_C(1)<<i;
        }
    }
    a->story.interact_area=g->area;
    a->story.period=island_period(&g->clock);
    const Islands *m=&a->islands;
    g->blood_moon=(m->east&EAST_BLOOD_MOON)!=0;
    if(eastern_shore(field_district)) {
        g->peer_hidden=COAST_STAGED;
        if(m->east&EAST_DANNY_CAVE)g->peer_hidden|=COAST_DANNY_CAVE;
        if(m->east&EAST_DANNY_GYM)g->peer_hidden|=COAST_DANNY_GYM;
    }
    switch(field_district) {
    case DIST_FUKUHARA_CAVE:
        if(m->east&EAST_FUKUHARA_TRACEY)hide_person(g,FUKUHARA_1F,1);
        hide_person(g,FUKUHARA_2F,1);
        hide_person(g,FUKUHARA_B1F,1); // GBC debug warp to Golden Island
        break;
    case DIST_FUKUHARA_PAST:
        if(m->east&EAST_TRAVEL_COMPLETE)hide_person(g,FUKUHARA_2F_PAST,1);
        break;
    case DIST_MT_NAVEL:
        hide_person(g,NAVEL_2F,1); // Cross skates in on the trigger
        break;
    }
    if(field_district==DIST_TANGELO) {
        for(int i=1;i<=3;i++)if(i!=m->marill+1 || (m->flags&IS_ROCKETS))hide_person(g,TANGELO,i);
        if(m->flags&IS_ROCKETS)for(int i=4;i<=8;i++)hide_person(g,TANGELO,i);
        if(!(m->flags&IS_TRACEY_CENTER) || (m->flags&IS_TRACEY_BATTLE))hide_person(g,TANGELO,9);
        if(!(m->flags&IS_TRACEY_CENTER) || (m->flags&IS_LAPRAS))hide_person(g,TANGELO,10);
    } else if(field_district==DIST_JUNGLE) {
        if(m->flags&IS_CROSS)for(int i=6;i<=9;i++)hide_person(g,JUNGLE,i);
        hide_person(g,JUNGLE,10);
        int t=island_period(&g->clock);
        if(t!=IW_EVE && t!=IW_NITE)hide_person(g,JUNGLE,15);
    }
    if(field_district==DIST_SUNBURST) {
        if(m->east&EAST_MATEO) {
            hide_person(g,SUNBURST,9);
            hide_person(g,SUNBURST,10);
        }
        hide_person(g,SUNBURST,11);
        hide_person(g,SUNBURST,12);
        if(radio_layout(a)&RADIO_EMPTY)hide_person(g,SUNBURST,13);
    } else if(field_district==DIST_CRYSTAL) {
        if(m->east&EAST_1F)for(int j=1;j<=2;j++)hide_person(g,CRYSTAL_1F,j);
        if(m->east&EAST_B1F_END) {
            for(int j=1;j<=2;j++)hide_person(g,CRYSTAL_B1F,j);
            hide_person(g,CRYSTAL_GATE,1);
        }
        if(!(m->east&EAST_B1F) || (m->east&EAST_ONIX))hide_person(g,CRYSTAL_B1F,3);
        if(!(m->east&EAST_PASSION))hide_person(g,CRYSTAL_GATE,2);
        field_crystal_pass(m->east&EAST_B1F_END);
    }
    if(field_district>=DIST_SUNBURST && shore_events) {
        for(int i=0;i<spot_count;i++) {
            int type=spots[i].type;
            const ShoreEvent *e=&shore_events[i];
            if((type==LOCAL || type==CREATURE) &&
               (north_hidden(a,e->area,ROOM_OUTSIDE,e->index) ||
                (eastern_shore(field_district) && coast_person_hidden(g,e->area,e->index))))
                g->hidden|=UINT64_C(1)<<i;
            if(cleared_tree(a,spots+i,e))g->taken|=UINT64_C(1)<<i;
        }
        field_restore_obstacles(g);
    }
    if(g->nearby>=spot_count || (g->nearby>=0 && shore_hidden(g,g->nearby)))g->nearby=-1;
}

void island_restore(Adventure *a,Game *g) {
    Story *s=&a->story;
    island_flags(a,g);
    if(island_room(s->room)) {
        s->panel_x=s->panel_z=-1;
        island_cast(a,g);
        g->cue=island_interior_music(s->room,g);
    }
}
static void island_land(Adventure *a,Game *g,int area,int index) {
    const ShoreWarp *p=shore_exit(area,index);
    assert(p);
    uint16_t dig_warp=shore_dig_entry(g,area,index);
    field_arrive(g,area);
    g->dig_warp=dig_warp;
    island_flags(a,g);
    float dir=p->side=='U'?UP:p->side=='R'?LEFT:p->side=='L'?RIGHT:p->side=='S'?UP:DOWN;
    g->x=shore_x(area,p->x)+.03f;
    g->z=shore_z(area,p->z)+.03f;
    // Leave enough clearance to interact with either half of the door.
    float x=g->x+sinf(dir)*.54f,z=g->z+cosf(dir)*.54f;
    if(!solid(tile(x,z))) {g->x=x;g->z=z;}
    g->yaw=.065f;
    g->dir=g->facing=dir;
    g->sailing=tile(g->x,g->z)=='~';
    g->cue=0;g->sfx=SFX_EXIT_BUILDING;
    Story *s=&a->story;
    s->room=ROOM_OUTSIDE;
    s->focus=s->length=s->visitors=s->props=0;
    s->line=LINE_NONE;s->ask=ASK_NONE;
    s->fade=.33f;s->door_lock=true;
    a->mode=PLAY_FIELD;
}
// Teleport remembers the last Center entered, even without treatment.
// Dig and Escape Rope share the last outdoor entrance. Single-exit caves,
// direct field arrivals and older records have a safe default on each map.
void island_return(Adventure *a,Game *g,bool teleport) {
    if(!teleport) {
        const ShoreWarp *exit=shore_dig_exit(g->area,g->dig_warp);
        if(!exit) {
            int mouth=g->area;
            switch(g->district) {
            case DIST_CRYSTAL:if(mouth!=CRYSTAL_GATE)mouth=CRYSTAL_1F;break;
            case DIST_FUKUHARA_CAVE:if(mouth>=FUKUHARA_B1F)mouth=FUKUHARA_1F;break;
            case DIST_MT_NAVEL:mouth=NAVEL_1F;break;
            }
            exit=shore_exit(mouth,1);
        }
        island_land(a,g,shore_by_id(exit->to),exit->index);
    } else if(clinic(a->islands.center)) {
        const IndoorWarp *exit=indoor_at(a->islands.center,1);
        int area=shore_by_id(exit->map);
        island_land(a,g,area,exit->index);
        // All three spawn points sit one tile south of the door.
        const ShoreWarp *door=shore_exit(area,exit->index);
        g->x=shore_x(area,door->x);
        g->z=shore_z(area,door->z+1);
        g->dir=g->facing=DOWN;
        g->sailing=false;
    } else {
        field_arrive(g,VALENCIA);
        island_flags(a,g);
        enter(a,g,ROOM_HOME_2F,3,3,DOWN);
        a->story.room_reveal=3;
    }
    a->last_area=g->area;
    a->chain=0;
    a->steps=0;
    g->sfx=SFX_WARP_FROM;
}
static void island_enter(Adventure *a,Game *g,int room,int index) {
    const IndoorWarp *p=indoor_at(room,index);
    assert(p);
    if(clinic(room))a->islands.center=room;
    float dir=p->x==0?RIGHT:p->x==indoor_width(room)-1?LEFT:
              p->z<=2?DOWN:UP;
    if(room==ROOM_MIKAN_GYM && index==4)dir=DOWN;
    enter(a,g,room,p->x,p->z,dir);
    island_cast(a,g);
}
static bool eastern_door(Adventure *a,Game *g,int area,int index);
static void island_door(Adventure *a,Game *g,int i) {
    const ShoreEvent *e=shore_events+i;
    if(eastern_door(a,g,e->area,e->index))return;
    const ShoreWarp *p=shore_exit(e->area,e->index);
    assert(p);
    int room=indoor_by_map(p->to);
    if(room>=0)island_enter(a,g,room,p->index);
    else {
        int area=shore_by_id(p->to);
        if(area>=0)island_land(a,g,area,p->index);
    }
}

static bool island_warp(Adventure *a,Game *g,const IndoorWarp *w,Controls c) {
    Story *s=&a->story;
    int room=s->room;
    if(!w)return false;
    bool outward=w->target==ROOM_OUTSIDE && w->index!=255;
    int surface=indoor_collision(room,w->x,w->z);
    if(room==ROOM_RADIO_LOBBY || room==ROOM_RADIO_B1) {
        surface=radio_collision(room,w->x,w->z,radio_layout(a));
        if(surface==IN_WALL || surface==IN_FLOOR)return false;
    }
    if(outward || (w->z==indoor_height(room)-1 && surface!=IN_WARP_PANEL)) {
        if(surface==IN_WARP_CARPET_LEFT || (w->x==0 && w->z<indoor_height(room)-1)) {if(c.right>-.16f || s->hero.x>.13f)return false;}
        else if(surface==IN_WARP_CARPET_RIGHT || w->x==indoor_width(room)-1) {if(c.right<.16f || s->hero.x<w->x-.13f)return false;}
        else if(w->z<=2) {if(c.up<.16f || s->hero.z>w->z+.13f)return false;}
        else if(c.up>-.16f || s->hero.z<w->z-.13f)return false;
    }
    if(room==ROOM_HANGAR && outward) {
        // Both exit mats are two tiles wide and each returns to its own
        // door, even if the player entered from the opposite side.
        field_arrive(g,HANGAR);
        const Spot *door=spots+(w->index==1?36:37);
        g->x=spot_x(door);g->z=spot_z(door)+2;
        g->dir=g->facing=DOWN;g->yaw=.04f;
        g->cue=0;g->sfx=SFX_EXIT_BUILDING;
        s->room=ROOM_OUTSIDE;
        s->focus=s->length=s->visitors=s->props=0;
        s->line=LINE_NONE;s->ask=ASK_NONE;
        s->fade=.33f;s->door_lock=true;
        a->mode=PLAY_FIELD;
        return true;
    }
    if(w->index==255) {
        int center=a->islands.center;
        island_enter(a,g,clinic(center)?center:ROOM_TANGELO_CENTER,3);
    } else if(outward) {
        int area=shore_by_id(w->map);
        if(area<0) {
            s->door_lock=true;
            g->sfx=SFX_BUMP;
            return true;
        }
        island_land(a,g,area,w->index);
    } else {
        if(room==ROOM_MIKAN_GYM && w==indoor_at(room,4))return false;
        island_enter(a,g,w->target,w->index);
        if(surface==IN_WARP_PANEL && (room==ROOM_RADIO_B1 || room==ROOM_RADIO_B2))
            g->sfx=SFX_WARP_FROM;
    }
    return true;
}

static bool gym_jump(Story *s,Game *g,float dt) {
    if(s->room!=ROOM_MIKAN_GYM)return false;
    StoryActor *p=&s->hero;
    if(s->jump>0) {
        s->jump=fmaxf(0,s->jump-dt/.41f);
        float t=1-s->jump;
        p->x=s->jump_from_x+t*(s->jump_x-s->jump_from_x);
        p->z=s->jump_from_z+t*(s->jump_z-s->jump_from_z);
        s->hop_height=3.82f*t*s->jump;
        p->phase+=dt*1.8f;p->stride=.48f;
        if(s->jump>0)return true;
        p->x=s->jump_x;p->z=s->jump_z;p->stride=0;
        g->sfx=SFX_SURF_LAND;
        return false; // Resolve trainer sight on this landing before another hop.
    }
    int x=roundf(p->x),z=roundf(p->z);
    int from=indoor_collision(s->room,x,z);
    if(from<IN_HOP_RIGHT || from>IN_HOP_DOWN) {s->panel_x=s->panel_z=-1;return false;}
    if(x==s->panel_x && z==s->panel_z)return false;
    int dx=(from==IN_HOP_RIGHT)-(from==IN_HOP_LEFT);
    int dz=(from==IN_HOP_DOWN)-(from==IN_HOP_UP);
    int tx=x+dx*2,tz=z+dz*2;
    if(!indoor_walkable(s->room,tx,tz) || occupant(s,tx,tz) || island_prop(s,tx,tz))return false;
    s->panel_x=x;s->panel_z=z;
    s->jump=1;s->jump_from_x=p->x;s->jump_from_z=p->z;
    s->jump_x=tx;s->jump_z=tz;
    p->dir=atan2f(dx,dz);
    g->sfx=SFX_SURF_JUMP;
    return true;
}
