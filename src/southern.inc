// Sunburst, Crystal Cave and the reserve. Keep the script state separate
// from the saved event bits. A line can span several pages and speakers,
// so only its final acknowledgement advances the scene.
enum {
    E_WORKSHOP=330,E_HELLO,E_HEARD,E_GRANDPA,E_JOIN,E_AGAIN,E_RACE,E_WAVE,
    E_SHOP_EXIT,E_SHOP_CLEAR,E_DOLL,E_DOLL_GOT,E_BRIDGE_OPEN,
    E_BRIDGE,E_BRIDGE_MATEO,E_BRIDGE_START,E_BRIDGE_LEAVE,E_BRIDGE_CLEAR,
    E_LEDGE,E_LIGHT,E_DESCENT,E_STAIRS,E_GONE,
    E_LAKE,E_LAKE_BACK,E_APOLOGY,E_SHAKE,E_REVEAL,E_RETURN,E_PROMISE,
    E_BROCK,E_FIGHT_ONIX,E_THANKS,E_HOME,E_PASSION,
    E_CHARCOAL,E_COAL_RECEIVE,E_STONE,E_GLASS,E_PRIMA,E_PRIZE,E_SHARE,E_HEAL,
    E_JENNY,E_WELCOME,E_RULES,E_SAFE
};

static void coast_face(Game *g,int i);
static bool east_indoor(Adventure *a,Game *g) {
    Story *s=&a->story;
    if(s->room!=ROOM_MATEOS_HOUSE || s->fade>.03f ||
       (a->islands.east&EAST_MATEO) || !party_count(&a->party))return false;
    s->hero.stride=0;
    island_motion(s,g,CUT_FREE,E_WORKSHOP,.64f);
    return true;
}
static void east_walk(Adventure *a,Game *g,float dt) {
    Story *s=&a->story;
    if(s->room!=ROOM_MATEOS_HOUSE)return;
    float f=north_fraction(dt,s->wait);
    if(s->script==E_WORKSHOP) {
        walk(&s->hero,s->hero.x+(5-s->hero.x)*f,s->hero.z+(9-s->hero.z)*f,INDOORS,dt);
        return;
    }
    if(s->script!=E_SHOP_EXIT && s->script!=E_SHOP_CLEAR)return;
    int id=s->script==E_SHOP_EXIT?7:5;
    for(unsigned i=0;i<IS_COUNT(s->source);i++)if(s->source[i]==id) {
        StoryActor *r=resident_actor(s,i+1);
        walk(r,6,r->z+(11-r->z)*f,INDOORS,dt);
        s->hero.dir=atan2f(r->x-s->hero.x,r->z-s->hero.z);
    }
    (void)g;
}
static void east_gift(Adventure *a,Game *g,int item,uint32_t bit,IslandLine full) {
    if(a->islands.east&bit)return;
    if(bag_add(&a->bag,item,1)) {
        a->islands.east|=bit;
        gift_text(a,g,item,END_ISLE);
    } else tell(a,full,END_ISLE);
}
static void east_enter(Game *g,int obj,int cut) {
    int i=shore_find(g->area,LOCAL,obj);
    if(i<0)return;
    g->hidden&=~(UINT64_C(1)<<i);
    coast_face(g,i);
    g->direction=cut;
    g->title_time=0;
}
static void east_lake(Adventure *a,Game *g) {
    east_enter(g,1,CUT_LAKE);
    g->dir=g->facing=UP;
    island_motion(&a->story,g,CUT_LAKE,E_LAKE,1.44f);
}
static void east_prima(Adventure *a,Game *g) {
    east_enter(g,12,CUT_PRIMA);
    g->dir=g->facing=DOWN;
    g->guest_x=g->x;g->guest_z=shore_z(ROUTE55,12)+.5f;
    g->sfx=SFX_ENTER_DOOR;
    island_motion(&a->story,g,CUT_PRIMA,E_PRIMA,PRIMA_ARRIVAL);
}
static bool east_pass(Adventure *a,Game *g,int x,int z) {
    unsigned f=a->islands.east;
    if(g->area==SUNBURST && !(f&EAST_TREES) && (x==15 || x==16) && (z==40 || z==41)) {
        east_enter(g,11,CUT_BRIDGE);
        g->dir=g->facing=LEFT;
        tell(a,ISLE_SunburstIslandBrockText1,E_BRIDGE);
    } else if(g->area==CRYSTAL_B1F && !(f&EAST_B1F) && x>=17 && x<=20 && z>=22 && z<=24) {
        east_lake(a,g);
    } else if(g->area==ROUTE55 && !(f&EAST_PRIMA) && x>=13 && x<=16 && z==7) {
        east_prima(a,g);
    } else if(g->area==PINKAN && !(f&EAST_JENNY) && x==13 && (z==10 || z==11)) {
        float dir=g->dir,face=g->facing;
        east_enter(g,4,CUT_CALLOUT);
        g->dir=dir;g->facing=face;
        tell(a,ISLE_PinkanJennyStopText,E_JENNY);
    } else return false;
    return true;
}
static bool east_talk(Adventure *a,Game *g,int area,int room,int obj,bool bg) {
    unsigned f=a->islands.east;
    Story *s=&a->story;
    if(bg)return false;
    switch(room) {
    case ROOM_MATEOS_HOUSE:
        if(obj==4)tell(a,ISLE_CrystalOnixFigurineText,END_ISLE);
        else if(obj==6)tell(a,!(f&EAST_PASSION)?ISLE_MarissaText1:
                          f&EAST_BIG_DOLL?ISLE_MarissaText2:ISLE_MarissaText3,
                          (f&(EAST_PASSION|EAST_BIG_DOLL))==EAST_PASSION?E_DOLL:END_ISLE);
        else if(obj==8)tell(a,ISLE_MateoScriptText1,END_ISLE);
        else if(obj<4)tell(a,ISLE_MateosHouseCrystalText,END_ISLE);
        else return false;
        break;
    case ROOM_GLASSBLOWERS_HOUSE_1:
        if(obj!=3)return false;
        if(f&EAST_CHARCOAL)tell(a,ISLE_AlreadyGotCharcoalText,END_ISLE);
        else tell(a,ISLE_GlassBlower1Text1,E_CHARCOAL);
        break;
    case ROOM_GLASSBLOWERS_HOUSE_2:
        if(obj!=3)return false;
        ask(a,ISLE_Text_MillionDollarSunburstGlass,E_GLASS);
        break;
    case ROOM_OUTSIDE:
        if(area==SUNBURST) {
            if(obj==1) {g->cry=0;tell(a,ISLE_OnixRockText,END_ISLE);}
            else if(obj==8)tell(a,f&EAST_PASSION?ISLE_SunburstGlassblowerText2:ISLE_SunburstGlassblowerText,END_ISLE);
            else if(obj==9 || obj==10) {
                g->cry=BD_MARILL;
                tell(a,obj==9?ISLE_SunburstTraceyText:ISLE_SunburstMarillText,END_ISLE);
            } else return false;
        } else if(area==CRYSTAL_GATE) {
            if(obj==1)tell(a,ISLE_CrystalCaveGateGlassBlowerText1,END_ISLE);
            else if(obj==2 && (f&EAST_STONE))tell(a,ISLE_AlreadyGotHardStoneText,END_ISLE);
            else if(obj==2)tell(a,ISLE_CrystalCaveGateGlassBlower2Text1,E_STONE);
            else return false;
        } else if(area==CRYSTAL_1F && (obj==1 || obj==2)) {
            east_enter(g,2,CUT_DESCEND);
            tell(a,ISLE_CrystalCave1FMateoText1,E_LEDGE);
        } else if(area==CRYSTAL_B1F && obj<=3) {
            if((f&EAST_B1F) && obj<=2)g->direction=CUT_HOMECOMING;
            if(!(f&EAST_B1F))east_lake(a,g);
            else if(obj==1) {
                s->offer=CH_BROCK;
                if(f&EAST_BROCK)tell(a,ISLE_CrystalCaveB1FBrockText2,END_ISLE);
                else tell(a,ISLE_CrystalCaveB1FBrockText1,START_DUEL);
            } else if(obj==2)tell(a,ISLE_CrystalCaveB1FMateoText,END_ISLE);
            else if(!(f&EAST_BROCK)) {
                g->cry=0;
                tell(a,ISLE_CrystalCaveB1FCrystalOnixEventText5,END_ISLE);
            } else tell(a,ISLE_CrystalCaveB1FCrystalOnixText,E_FIGHT_ONIX);
        } else if(area==PINKAN && obj==4) {
            if(f&EAST_JENNY)tell(a,ISLE_PinkanJennyReminderText,END_ISLE);
            else tell(a,ISLE_PinkanJennyWelcomeText,E_RULES);
        } else return false;
        break;
    default:return false;
    }
    return true;
}

// Hold the camera across the speaker changes. Let Orange turn in place
// instead of restarting the shot and the greeting on each new page.
static void crystal_speaker(Game *g,int id) {
    int i=shore_find(CRYSTAL_B1F,LOCAL,id);
    if(i<0)return;
    g->dialog=i;g->subject=id;
    g->dir=atan2f(spot_x(spots+i)-g->x,spot_z(spots+i)-g->z);
}
void crystal_return(Adventure *a,Game *g) {
    a->islands.east|=EAST_ONIX;
    a->mode=PLAY_FIELD;
    a->story.room=ROOM_OUTSIDE;
    g->x=shore_x(CRYSTAL_B1F,19)+.5f;g->z=shore_z(CRYSTAL_B1F,23)+.5f;
    g->mount=(Mount){0};
    g->sailing=false;
    g->dir=g->facing=UP;
    g->yaw=0;g->conversation=0;
    island_flags(a,g);
    east_enter(g,1,CUT_HOMECOMING);
    a->story.fade=.36f;
    tell(a,ISLE_CrystalCaveB1FCrystalOnixText2,E_THANKS);
}
static void east_answer(Adventure *a,Game *g,int action,bool yes) {
    Story *s=&a->story;
    Islands *m=&a->islands;
    switch(action) {
    case E_WORKSHOP:
        s->hero.stride=0;s->door_lock=false;
        north_face(s,5);
        tell(a,ISLE_MateosHouseBrockText1,E_HELLO);break;
    case E_HELLO:north_face(s,5);tell(a,ISLE_MateosHouseBrockText2,E_HEARD);break;
    case E_HEARD:north_face(s,7);tell(a,ISLE_MateosHouseBrockText3,E_GRANDPA);break;
    case E_GRANDPA:north_face(s,5);tell(a,ISLE_MateosHouseBrockText4,E_JOIN);break;
    case E_JOIN:north_face(s,7);ask(a,ISLE_MateosHouseBrockText5,E_AGAIN);break;
    case E_AGAIN:
        if(yes)tell(a,ISLE_MateosHouseBrockText7,E_RACE);
        else ask(a,ISLE_MateosHouseBrockText6,E_AGAIN);
        break;
    case E_RACE:island_motion(s,g,CUT_FREE,E_SHOP_EXIT,.62f);break;
    case E_SHOP_EXIT:
        g->sfx=SFX_EXIT_BUILDING;
        if(north_actor(s,7))north_actor(s,7)->role=0;
        north_face(s,5);tell(a,ISLE_MateosHouseBrockText8,E_WAVE);break;
    case E_WAVE:island_motion(s,g,CUT_FREE,E_SHOP_CLEAR,.84f);break;
    case E_SHOP_CLEAR:
        g->sfx=SFX_EXIT_BUILDING;
        m->east|=EAST_MATEO;island_flags(a,g);island_cast(a,g);break;
    case E_DOLL:g->sound=GOT;tell(a,ISLE_GotBigOnixText,E_DOLL_GOT);break;
    case E_DOLL_GOT:m->east|=EAST_BIG_DOLL;tell(a,ISLE_GotBigOnixText2,END_ISLE);break;
    case E_BRIDGE:island_motion(s,g,CUT_BRIDGE_WALK,E_BRIDGE_MATEO,1.12f);break;
    case E_BRIDGE_MATEO:tell(a,ISLE_SunburstIslandBrockText2,E_BRIDGE_START);break;
    case E_BRIDGE_START:
        east_enter(g,12,CUT_BRIDGE_WALK);
        g->dir=g->facing=LEFT;g->shot_time=1.2f;
        s->wait=.82f;s->line=LINE_COUNT;s->script=E_BRIDGE_LEAVE;
        break;
    case E_BRIDGE_LEAVE:tell(a,ISLE_SunburstIslandBrockText3,E_BRIDGE_CLEAR);break;
    case E_BRIDGE_CLEAR:
        g->dir=g->facing=UP;
        island_motion(s,g,CUT_BRIDGE_LEAVE,E_BRIDGE_OPEN,1.6f);break;
    case E_BRIDGE_OPEN:m->east|=EAST_TREES;island_flags(a,g);break;
    case E_LEDGE:g->subject=1;tell(a,ISLE_CrystalCave1FMateoText2,E_LIGHT);break;
    case E_LIGHT:g->subject=2;tell(a,ISLE_CrystalCave1FMateoText3,E_DESCENT);break;
    case E_DESCENT:tell(a,ISLE_CrystalCave1FMateoText4,E_STAIRS);break;
    case E_STAIRS:island_motion(s,g,CUT_DESCEND,E_GONE,1.07f);g->subject=0;break;
    case E_GONE:m->east|=EAST_1F;island_flags(a,g);break;
    case E_LAKE:g->subject=0;tell(a,ISLE_CrystalCaveB1FCrystalOnixEventText1,E_LAKE_BACK);break;
    case E_LAKE_BACK:
        g->direction=CUT_HOMECOMING;g->shot_time=0;
        tell(a,ISLE_CrystalCaveB1FCrystalOnixEventText2,E_APOLOGY);break;
    case E_APOLOGY:tell(a,ISLE_CrystalCaveB1FCrystalOnixEventText3,E_SHAKE);break;
    case E_SHAKE:
        g->sfx=SFX_STRENGTH;island_motion(s,g,CUT_TREMOR,E_REVEAL,1.32f);break;
    case E_REVEAL:
        m->east|=EAST_B1F;island_flags(a,g);
        g->cry=BD_ONIX_CRYSTAL;g->sound=SPLASH;
        island_motion(s,g,CUT_CRYSTAL,E_RETURN,1.94f);break;
    case E_RETURN:g->subject=0;tell(a,ISLE_CrystalCaveB1FCrystalOnixEventText4,E_PROMISE);break;
    case E_PROMISE:
        g->direction=CUT_HOMECOMING;g->shot_time=0;
        tell(a,ISLE_CrystalCaveB1FCrystalOnixEventText5,END_ISLE);
        break;
    case E_BROCK:m->east|=EAST_BROCK;tell(a,ISLE_CrystalCaveB1FBrockText2,END_ISLE);break;
    case E_FIGHT_ONIX:adventure_crystal(a,g);break;
    case E_THANKS:
        crystal_speaker(g,2);
        tell(a,a->female?ISLE_CrystalCaveB1FCrystalOnixText3a:ISLE_CrystalCaveB1FCrystalOnixText3,E_HOME);
        break;
    case E_HOME:
        g->dir=LEFT;
        island_motion(s,g,CUT_GOODBYE,E_PASSION,1.47f);break;
    case E_PASSION:
        m->east|=EAST_B1F_END|EAST_PASSION|EAST_1F|EAST_MATEO|EAST_TREES;
        island_flags(a,g);g->sfx=SFX_EXIT_BUILDING;break;
    case E_CHARCOAL:tell(a,ISLE_GlassBlower1Text2,E_COAL_RECEIVE);break;
    case E_COAL_RECEIVE:east_gift(a,g,BAG_CHARCOAL,EAST_CHARCOAL,ISLE_NoRoomForCharcoalText);break;
    case E_STONE:east_gift(a,g,BAG_HARD_STONE,EAST_STONE,ISLE_NoRoomForHardStoneText);break;
    case E_GLASS:tell(a,yes?ISLE_Text_ThoughtKidsWereLoaded:ISLE_Text_RefusedToBuySunburstGlass,END_ISLE);break;
    case E_PRIMA:
        if(challenger_defeated(m,CH_PRIMA))tell(a,ISLE_Route55LoreleiText_YouWon,E_SHARE);
        else {s->offer=CH_PRIMA;tell(a,ISLE_Route55LoreleiText_Seen,START_DUEL);}
        break;
    case E_PRIZE:tell(a,ISLE_Route55LoreleiText_YouWon,E_SHARE);break;
    case E_SHARE:
        if(bag_quantity(&a->bag,BAG_EXP_SHARE))tell(a,ISLE_Route55LoreleiExpShareText,E_HEAL);
        else if(bag_add(&a->bag,BAG_EXP_SHARE,1))gift_text(a,g,BAG_EXP_SHARE,E_SHARE);
        else {island_flags(a,g);caption(a,"Prima","Free up a little room and meet me here again.",END_ISLE,false);}
        break;
    case E_HEAL:
        party_heal(&a->party);m->east|=EAST_PRIMA;
        island_motion(s,g,CUT_GOODBYE,E_SAFE,PRIMA_TURN+PRIMA_WALK);break;
    case E_JENNY:
        island_motion(s,g,CUT_RESERVE,E_WELCOME,.89f+reserve_detour(g->z));
        break;
    case E_WELCOME:
        g->dir=LEFT;
        tell(a,ISLE_PinkanJennyWelcomeText,E_RULES);break;
    case E_RULES:
        m->east|=EAST_JENNY;
        if(g->direction==CUT_RESERVE)island_motion(s,g,CUT_RESUME,E_SAFE,1.04f+reserve_detour(g->z));
        break;
    case E_SAFE:island_flags(a,g);break;
    }
}
