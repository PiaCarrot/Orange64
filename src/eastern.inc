// Fukuhara and Mt. Navel. These scene actions are
// transient. Persist only the source events, never an in-flight camera,
// actor index, or the intermediate state of the cable car.
enum {
    FUKU_MEET=900,FUKU_CHALLENGE,FUKU_AFTER,FUKU_HEAL,FUKU_DIRECTIONS,FUKU_EXIT,FUKU_GONE,
    AMBER_TAKE,AMBER_QUAKE,AMBER_FLASH,AMBER_MOON,AMBER_QUIET,
    CELEBI_ASK,CELEBI_TRAVEL,CELEBI_PAST,CELEBI_RETURN,
    DANNY_ENTER,DANNY_GONE,DANNY_HM,DANNY_INTRO,DANNY_SIGHT,DANNY_CABLE,DANNY_BACK,
    DANNY_LEAVES,DANNY_INSIDE,MT_CHALLENGE,MT_FAREWELL,MT_SHOVE,MT_RUN,MT_GONE,MT_DROP,
    CAR_BOARD,CAR_RIDE,CAR_ARRIVE,CAR_EXIT,RANGI_LEAVES,RANGI_GONE,KINNOW_TRAIN,EASTERN_END
};
static void coast_face(Game *g,int i);
static void eastern_guest(Game *g,int id,int x,int z,float facing) {
    int i=shore_find(g->area,LOCAL,id);
    if(i<0)return;
    g->hidden&=~(UINT64_C(1)<<i);
    coast_face(g,i);
    north_place(g,id,x,z,facing);
    g->direction=CUT_EAST;
    g->dir=g->facing=atan2f(g->guest_x-g->x,g->guest_z-g->z);
}
static void eastern_walk(Story *s,Game *g,int next,float duration) {
    north_pause(s,g,next,duration);
    g->direction=CUT_EAST;
}
static void eastern_done(Adventure *a,Game *g,uint32_t flag) {
    a->islands.east|=flag;
    // As Danny leaves, keep the last framing until the normal camera
    // eases back. Falling back to the initial talk angle for those few
    // frames whips the lens out over the edge of the summit stair.
    if(g->area!=NAVEL || g->direction!=CUT_EAST || !g->conversation) {
        g->direction=CUT_FREE;g->subject=0;
    }
    g->dialog=g->nearby=-1;
    g->npc_stride=g->stride=g->summit_pan=0;
    g->cue=0;
    island_flags(a,g);
}
// Coordinate warps in the source do not require a door at the destination.
static void eastern_land(Adventure *a,Game *g,int area,int x,int z,float dir) {
    island_land(a,g,area,1);
    g->x=shore_x(area,x);g->z=shore_z(area,z);g->dir=g->facing=dir;
    g->sailing=false;g->speed=g->stride=0;
    g->sfx=SFX_WARP_FROM;
}
void island_ancient_return(Adventure *a,Game *g) {
    a->islands.east|=EAST_TRAVEL_COMPLETE;
    island_flags(a,g);
    g->sfx=SFX_WARP_TO;
    north_pause(&a->story,g,CELEBI_RETURN,1.05f);
}
static bool eastern_talk(Adventure *a,Game *g,int area,int room,int id,bool bg) {
    uint32_t flags=a->islands.east;
    if(room!=ROOM_OUTSIDE) {
        if(bg || !cable_station(room))return false;
        if(id==5 && room==ROOM_NAVEL_UPPER) {
            tell(a,ISLE_NavelUpperStationRangi_Dialogue,RANGI_LEAVES);
        } else if(id!=1)return false;
        else if(!(flags&EAST_DANNY_GYM))tell(a,ISLE_NavelCableLocked_Text,END_ISLE);
        else ask(a,room==ROOM_NAVEL_UPPER?ISLE_NavelUpperStationBoard_Prompt:
                 ISLE_NavelLowerStationBoard_Prompt,CAR_BOARD);
        return true;
    }
    switch(area) {
    case KINNOW: {
        // ID 1 is the original KinnowIslandJamesFather object. The other
        // residents give directions using the landmarks on this map.
        static const struct {const char *name,*line;} locals[]={
            {"James's father",
             "My son James has always loved Bottle Caps. I still collect them for him.\n"
             "Perhaps someday he'll come home to see them.\n"
             "If you bring me caps, I'll train your Pokémon. A Silver Cap sets one IV to 31. "
             "A Gold Cap sets all six to 31.\nThe improvement is permanent. Shall we begin?"},
            {"Skater","See the awning back there? That's the Skateboard Shop. "
             "Once you've bought a finish, they'll put it back on for free!"},
            {"Courier","I've got one letter left, and it's for the captain. "
             "For once I know exactly where to find him!"},
            {"Office worker","I work on the top floor. When the Showboat comes in, "
             "everyone ends up at my window."},
            {"Deckhand","Hear that tapping? That's the cast warming up. "
             "Every performer on this boat is a Pokémon!"},
            {"Sightseer","I've walked past this palm three times. "
             "I keep looking up at the towers and missing my turn!"},
            {"Harbourmaster","The Showboat's tied up here on the south quay. "
             "Take the wooden gangway to get aboard."},
            {"Visitor","Welcome to Kinnow! Keep straight on this road for the Pokémon Center. "
             "The port's on your right."},
            {"Youngster","I wrote my first letter at the Mail Store. "
             "I gave it to my Pokémon to hold. Now he won't give it back!"}
        };
        if(bg || id<1 || (unsigned)id>IS_COUNT(locals))return false;
        caption(a,locals[id-1].name,locals[id-1].line,id==1?KINNOW_TRAIN:END_ISLE,id==1);
        break;
    }
    case FUKUHARA_1F:
        if(bg || id!=1 || (flags&EAST_FUKUHARA_TRACEY))return false;
        tell(a,ISLE_FukuharaTraceyComeOverText,END_ISLE);break;
    case FUKUHARA_B3F:
        if(!bg || (id!=3 && id!=4))return false;
        g->dir=g->facing=UP;
        if(flags&EAST_BLOOD_MOON)tell(a,ISLE_FukuharaOldAmberEmptyText,END_ISLE);
        else ask(a,ISLE_FukuharaOldAmberPromptText,AMBER_TAKE);
        break;
    case FUKUHARA_2F_PAST:
        if(bg || id!=1)return false;
        return adventure_ancient(a,g);
    case GRAPEFRUITS:
        if(bg || id!=14)return false;
        tell(a,ISLE_SevenGrapefruitsNPC3Text,END_ISLE);break;
    case NAVEL:
        if(bg)return false;
        if(id==4 && !(flags&EAST_DANNY_CAVE))tell(a,ISLE_DannyNavelText1,DANNY_ENTER);
        else if(id==3 && !(flags&EAST_DANNY_GYM)) {
            eastern_guest(g,3,20,10,atan2f(g->x-north_x(g,20),g->z-north_z(g,10)));
            tell(a,ISLE_NavelSummitDanny_Gift,DANNY_HM);
        } else return false;
        break;
    default:return false;
    }
    return true;
}
static bool eastern_door(Adventure *a,Game *g,int area,int index) {
    uint32_t flags=a->islands.east;
    if(area==NAVEL) {
        int id=index==6 && !(flags&EAST_DANNY_CAVE)?4:
               (index==8 || index==9) && !(flags&EAST_DANNY_GYM)?3:0;
        if(id) {
            coast_face(g,shore_find(NAVEL,LOCAL,id));
            return eastern_talk(a,g,NAVEL,ROOM_OUTSIDE,id,false);
        }
    }
    return false;
}
static bool eastern_pass(Adventure *a,Game *g,int x,int z,float old_x,float old_z) {
    uint32_t flags=a->islands.east;
    Story *s=&a->story;
    const ShoreArea *m=&shores[g->area];
    // Coordinate events fire on entry to a source tile, not continuously
    // as the analog stick moves inside it.
    if(((int)old_x-m->x)/SPAN==x && ((int)old_z-m->z)/SPAN==z)return false;
    switch(g->area) {
    case FUKUHARA_1F:
        if(x!=16 || (z!=4 && z!=5) || (flags&EAST_FUKUHARA_TRACEY))break;
        eastern_guest(g,1,18,5,LEFT);
        g->cue=MUSIC_TRACEY_ENCOUNTER;
        eastern_walk(s,g,FUKU_MEET,z==4?.43f:.23f);return true;
    case FUKUHARA_2F:
        if((x!=4 && x!=5) || (z!=4 && z!=5) ||
           g->celebi_declined || (flags&EAST_TRAVEL_COMPLETE))break;
        for(int i=0;i<party_count(&a->party);i++) {
            const PartyMon *p=party_peek(&a->party,i);
            if(!party_is_egg(p) && party_species(p)==BD_CELEBI) {
                int j=shore_find(FUKUHARA_2F,CREATURE,1);
                if(j<0)break;
                party_name(p,s->name);
                g->celebi_declined=true;
                g->hidden&=~(UINT64_C(1)<<j);
                coast_face(g,j);g->cry=BD_CELEBI;
                north_pause(s,g,CELEBI_ASK,.63f);return true;
            }
        }
        break;
    case NAVEL_2F: {
        const ShoreWarp *p=shore_gate(g->area,(int)g->x,(int)g->z);
        if(p && p->side=='u') {
            s->offer=p->index;g->sfx=SFX_WARP_TO;
            g->speed=g->stride=0;north_pause(s,g,MT_DROP,.52f);return true;
        }
        if((x!=24 && x!=25) || z!=31 || (flags&EAST_NAVEL_CROSS))break;
        s->values[0]=x;
        eastern_guest(g,1,x,26,DOWN);
        g->cue=MUSIC_CROSS_ENCOUNTER;
        eastern_walk(s,g,MT_CHALLENGE,1.08f);return true;
    }
    case NAVEL:
        if(x==18 && z==16 && !(flags&(EAST_DANNY_CALLED|EAST_DANNY_GYM))) {
            eastern_guest(g,3,20,10,DOWN);
            a->islands.east|=EAST_DANNY_CALLED;
            tell(a,ISLE_NavelIslandDannyCallsDown_Dialogue,END_ISLE);
            return true;
        }
        break;
    }
    return false;
}

// The source's detour goes south of Orange and then west. In 3D
// the tile on the south side is the top of a flight of stairs. Pass
// Orange on the clear half of the landing and aim inside the jambs.
static void danny_gym_entry(Game *g,bool around,float t,float dt) {
    float x=north_x(g,20),z=north_z(g,10);
    float entrance=shore_x(NAVEL,around?18:19)+(around?.32f:-.32f);
    float front=shore_z(NAVEL,9)-.69f;
    float lane=around && g->z>shore_z(NAVEL,10)?z-1.21f:z;
    float across=x-entrance;
    float d=t*(x-entrance+z-front);
    float approach=z-lane;
    z-=fminf(d,approach);
    d=fmaxf(0,d-approach);
    x-=fminf(d,across);
    z-=fmaxf(0,d-across);
    guest_walk_to(g,x,z,t,dt);
}

static void eastern_motion(Adventure *a,Game *g,float dt) {
    Story *s=&a->story;
    if(s->script<FUKU_MEET || s->script>=EASTERN_END || !s->stage)return;
    float t=1.f-fmaxf(0,s->wait-dt)*1000.f/s->stage,k=north_fraction(dt,s->wait);
    t=fmaxf(0,fminf(1,t));
    switch(s->script) {
    case FUKU_MEET:north_player(g,16,5,k,dt);break;
    case FUKU_CHALLENGE:north_outside(g,18,5,"l",t,dt);break;
    case FUKU_GONE:north_outside(g,17,5,"rrrrrr",t,dt);break;
    case AMBER_FLASH:case AMBER_MOON:case AMBER_QUIET:
        g->tremor=sinf(t*3.14159f)*(s->script==AMBER_MOON?1.f:.55f);break;
    case CELEBI_PAST:case CELEBI_RETURN:
        g->portal=t*t;break;
    case DANNY_GONE:
        // Continue beyond the warp tile center into the hewn passage.
        guest_walk_to(g,north_x(g,12)-.5f*t,north_z(g,20)-3.12f*t,t,dt);
        break;
    case DANNY_CABLE: // Give the camera a line of sight to the summit station.
        g->guest_dir=RIGHT;g->summit_pan=t*t*(3-2*t);break;
    case DANNY_BACK:g->guest_dir=atan2f(g->x-g->guest_x,g->z-g->guest_z);break;
    case DANNY_INSIDE:danny_gym_entry(g,s->values[0],t,dt);break;
    case MT_CHALLENGE:
        north_player(g,s->values[0],31,k,dt);g->dir=g->facing=UP;
        north_outside(g,s->values[0],26,"dddd",t*t*(3-2*t),dt);break;
    case MT_RUN:
        north_player(g,49-s->values[0],31,k,dt);g->dir=g->facing=UP;
        north_outside(g,s->values[0],30,"d",t,dt);break;
    case MT_GONE:north_outside(g,s->values[0],31,s->values[0]==24?"dd":"dld",t,dt);break;
    case MT_DROP:g->portal=-t;break;
    case CAR_RIDE: {
        StoryActor *r=north_actor(s,1);
        north_walk(r,6,6,"uul",t,dt);
        walk(&s->hero,s->hero.x+(6-s->hero.x)*k,s->hero.z+(4-s->hero.z)*k,INDOORS,dt);
        break;
    }
    case CAR_ARRIVE:g->cable=copysignf(fmaxf(.001f,t*t*(3-2*t)),g->cable);break;
    case CAR_EXIT:
        north_walk(&s->hero,6,4,"ddd",t,dt);
        north_walk(north_actor(s,1),5,4,"rdd",t,dt);break;
    case RANGI_GONE: {
        StoryActor *r=north_actor(s,5);
        if(r) {
            r->sit=fmaxf(0,1-6*t);
            north_walk(r,4,10,s->values[0]?"drr":"rrd",fmaxf(0,(t-.15f)/.85f),dt);
        }
        break;
    }
    }
}
static void eastern_answer(Adventure *a,Game *g,int action,bool yes) {
    Story *s=&a->story;
    switch(action) {
    case KINNOW_TRAIN:
        if(!yes || !party_count(&a->party)) {
            caption(a,"James's father","I'll be here, waiting for James.",END_ISLE,false);
        } else {
            g->dialog=-1;
            records_direct(a,g,RECORD_TRAINING);
            a->records.menu=TRAIN_CAP;
            a->records.source=-1;
        }
        break;
    case FUKU_MEET:
        g->dir=g->facing=RIGHT;
        eastern_walk(s,g,FUKU_CHALLENGE,.31f);break;
    case FUKU_CHALLENGE:
        s->offer=CH_FUKUHARA_TRACEY;
        tell(a,ISLE_FukuharaTraceyChallengeText,START_DUEL);break;
    case FUKU_AFTER:tell(a,ISLE_FukuharaTraceyAfterBattleText,FUKU_HEAL);break;
    case FUKU_HEAL:
        party_heal(&a->party);a->care.poison=0;
        g->cue=MUSIC_HEAL;g->replay_music=true;
        eastern_walk(s,g,FUKU_DIRECTIONS,2.1f);break;
    case FUKU_DIRECTIONS:
        g->cue=0;
        tell(a,ISLE_FukuharaTraceyRoute56Text,FUKU_EXIT);break;
    case FUKU_EXIT:eastern_walk(s,g,FUKU_GONE,1.76f);break;
    case FUKU_GONE:eastern_done(a,g,EAST_FUKUHARA_TRACEY);break;
    case AMBER_TAKE:
        if(!yes)break;
        if(bag_add(&a->bag,BAG_OLD_AMBER,1))gift_text(a,g,BAG_OLD_AMBER,AMBER_QUAKE);
        else caption(a,NULL,"There's no room in that pocket.",END_ISLE,false);
        break;
    case AMBER_QUAKE:
        g->sfx=SFX_STRENGTH;
        north_pause(s,g,AMBER_FLASH,.77f);break;
    case AMBER_FLASH:
        g->sfx=SFX_STRENGTH;
        north_pause(s,g,AMBER_MOON,1.05f);break;
    case AMBER_MOON:
        g->sfx=SFX_STRENGTH;g->blood_moon=true;
        north_pause(s,g,AMBER_QUIET,1.23f);break;
    case AMBER_QUIET:g->tremor=0;eastern_done(a,g,EAST_BLOOD_MOON);break;
    case CELEBI_ASK:passage(a,ISLE_FukuharaCelebiTimeTravelText,s->name,CELEBI_TRAVEL,true);break;
    case CELEBI_TRAVEL:
        if(!yes) {eastern_done(a,g,0);break;}
        g->sfx=SFX_WARP_TO;
        north_pause(s,g,CELEBI_PAST,1.05f);break;
    case CELEBI_PAST:eastern_land(a,g,FUKUHARA_PAST,8,10,UP);break;
    case CELEBI_RETURN:eastern_land(a,g,FUKUHARA_2F,4,6,DOWN);break;
    case DANNY_ENTER:
        eastern_guest(g,4,12,20,UP);
        eastern_walk(s,g,DANNY_GONE,.68f);break;
    case DANNY_GONE:g->sfx=SFX_ENTER_DOOR;eastern_done(a,g,EAST_DANNY_CAVE);break;
    case DANNY_HM:
        if(bag_add(&a->bag,BAG_HM_ROCK_CLIMB,1))gift_text(a,g,BAG_HM_ROCK_CLIMB,DANNY_INTRO);
        else caption(a,NULL,"There's no room in that pocket.",END_ISLE,false);
        break;
    case DANNY_INTRO:tell(a,ISLE_NavelSummitDanny_Introduction,DANNY_SIGHT);break;
    case DANNY_SIGHT:eastern_walk(s,g,DANNY_CABLE,.76f);break;
    case DANNY_CABLE:tell(a,ISLE_NavelSummitDanny_CableCar,DANNY_BACK);break;
    case DANNY_BACK:
        g->summit_pan=0;
        g->guest_dir=atan2f(g->x-g->guest_x,g->z-g->guest_z);
        tell(a,ISLE_NavelSummitDanny_Farewell,DANNY_LEAVES);break;
    case DANNY_LEAVES:
        s->values[0]=fabsf(g->x-north_x(g,19))<1.7f && fabsf(g->z-north_z(g,10))<1.7f;
        eastern_walk(s,g,DANNY_INSIDE,s->values[0]?1.65f:1.34f);break;
    case DANNY_INSIDE:
        g->sfx=SFX_ENTER_DOOR;eastern_done(a,g,EAST_DANNY_GYM|EAST_DANNY_CALLED);break;
    case MT_CHALLENGE:
        s->offer=CH_NAVEL_CROSS;
        tell(a,ISLE_MtNavelCrossEncounter_Challenge,START_DUEL);break;
    case MT_FAREWELL:tell(a,ISLE_MtNavelCrossEncounter_Farewell,MT_SHOVE);break;
    case MT_SHOVE:
        g->sfx=SFX_TACKLE;eastern_walk(s,g,MT_RUN,.37f);break;
    case MT_RUN:
        eastern_walk(s,g,MT_GONE,.72f);break;
    case MT_GONE:eastern_done(a,g,EAST_NAVEL_CROSS);break;
    case MT_DROP: {
        const ShoreWarp *p=shore_exit(NAVEL_1F,s->offer);
        assert(p);
        eastern_land(a,g,NAVEL_1F,p->x,p->z,DOWN);g->sfx=SFX_TACKLE;break;
    }
    case CAR_BOARD:
        if(yes) {s->focus=0;north_pause(s,g,CAR_RIDE,1.23f);}
        break;
    case CAR_RIDE: {
        bool up=s->room==ROOM_NAVEL_LOWER;
        island_land(a,g,NAVEL,up?1:2);
        g->cable=up?.001f:-.001f;
        g->title_time=0;
        north_pause(s,g,CAR_ARRIVE,4.4f);
        break;
    }
    case CAR_ARRIVE: {
        bool up=g->cable>0;
        g->cable=0;
        island_land(a,g,NAVEL,up?2:1);
        enter(a,g,up?ROOM_NAVEL_UPPER:ROOM_NAVEL_LOWER,6,4,DOWN);
        island_cast(a,g);
        StoryActor *r=north_actor(s,1);
        if(r) {r->x=5;r->z=4;r->dir=RIGHT;}
        north_pause(s,g,CAR_EXIT,1.1f);break;
    }
    case CAR_EXIT:s->hero.dir=DOWN;break;
    case RANGI_LEAVES:
        s->values[0]=s->hero.x>4.5f;
        s->focus=0;north_pause(s,g,RANGI_GONE,.91f);break;
    case RANGI_GONE:
        a->islands.east|=EAST_RANGI;
        island_cast(a,g);g->sfx=SFX_EXIT_BUILDING;break;
    }
}
