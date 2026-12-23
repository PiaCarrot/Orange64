// Indoor actors use the source indices, even if a time gate or quest
// removes a preceding object. Props use a separate collision bit mask.
typedef struct {uint8_t room,x,z,id,role,dir,periods;} Resident;
typedef struct {uint8_t room,x,z,id;} Furnishing;
#include "residents.inc"
#define IS_COUNT(array) (sizeof(array)/sizeof((array)[0]))

static bool island_room(int room) {
    return room>=ROOM_POKECENTER_2F && room<ROOM_COUNT;
}
static bool clinic(int room) {
    return room==ROOM_TANGELO_CENTER || room==ROOM_ROUTE_52_CENTER || room==ROOM_MIKAN_CENTER;
}
int island_interior_music(int room,const Game *g) {
    if(clinic(room) || room==ROOM_POKECENTER_2F ||
       room==ROOM_TRADE_CENTER || room==ROOM_COLOSSEUM || room==ROOM_TIME_CAPSULE)
        return MUSIC_POKEMON_CENTER;
    switch(room) {
        case ROOM_TANGELO_MART:case ROOM_MIKAN_MART:return MUSIC_POKEMON_MART;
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
    assert(n>0 && n<=7);
    return n==1?&s->host:n==2?&s->helper:&s->visitor[n-3];
}
static bool present(const Adventure *a,const Resident *r,int period) {
    uint32_t flags=a->islands.flags;
    if(!(r->periods&(1<<period)))return false;
    switch(r->room) {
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
        assert(people<7);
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
        if(room==ROOM_ROUTE_51_GATE && r->id==3 && (a->islands.flags&IS_NET))continue;
        if(r->id==1 && ((room==ROOM_TANGELO_MART && (a->islands.flags&IS_PREMIER)) ||
                        (room==ROOM_RANCH_BARN && (a->islands.flags&IS_REVIVE))))continue;
        return r->id;
    }
    return 0;
}

static void hide_person(Game *g,int area,int index) {
    int i=shore_find(area,LOCAL,index);
    if(i<0)i=shore_find(area,CREATURE,index);
    if(i>=0)g->hidden|=UINT64_C(1)<<i;
}
void island_flags(Adventure *a,Game *g) {
    g->hidden=0;
    a->story.interact_area=g->area;
    a->story.period=island_period(&g->clock);
    const Islands *m=&a->islands;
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
    field_arrive(g,area);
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
// Dig and Escape Rope instead use this cave's single reverse warp.
void island_return(Adventure *a,Game *g,bool teleport) {
    if(!teleport) {
        const ShoreWarp *exit=shore_exit(ALTERING_CAVE,1);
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
static void island_door(Adventure *a,Game *g,int i) {
    const ShoreEvent *e=shore_events+i;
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
    if(outward || w->z==indoor_height(room)-1) {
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
            a->notice="Route 53 is beyond this stretch of the islands.";
            g->sfx=SFX_BUMP;
            return true;
        }
        island_land(a,g,area,w->index);
    } else {
        if(room==ROOM_MIKAN_GYM && w==indoor_at(room,4))return false;
        island_enter(a,g,w->target,w->index);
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
