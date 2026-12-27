// Exercise normal controller, party, cutscene and collision rules. Include
// the journey harness for its field setup, dialogue and input runner.
#define main journey_checks
#include "journey.c"
#undef main
#include "save.h"

static void member(int species,int move,bool egg) {
    PartyMon p;
    REQUIRE(party_generate(&p,species,36,88));
    BattleMon b;party_read(&p,&b);
    memset(b.move,0,sizeof b.move);memset(b.pp,0,sizeof b.pp);
    if(move) {
        b.move[0]=move;b.pp[0]=bd_move(move)->pp;
    }
    party_write(&p,&b);
    party_owner(&p,a.name,a.trainer,true,IW_DAY,1);
    if(egg)p.bytes[PM_FORM]|=PARTY_EGG;
    else if(move) {
        party_set_nickname(&p,"Scout");
        p.bytes[PM_FORM]|=PARTY_PINK;
        p.bytes[PM_PERSONALITY]|=PARTY_SHINY;
    }
    REQUIRE(party_add(&a.party,&p));
}

static void team(int area,int move,int species) {
    reset(true);
    a.quick=false;
    a.repel=245;
    a.islands.wins=(UINT64_C(1)<<CH_OLD_ORDINARY)-1;
    coast(area);
    party_init(&a.party);
    // The egg knows the move, and the next member can use the machine.
    // The actual non-egg move user wins even with a full 16-bit species ID.
    member(BD_RHYDON,move,true);
    member(move==BD_CUT?BD_CHARMANDER:BD_RHYDON,0,false);
    member(species,move,false);
}

static void selected(int kind,const Party *before) {
    const FieldPartner *p=&g.assist.user;
    const PartyMon *scout=party_peek(before,2);
    REQUIRE(g.assist.kind==kind && g.assist.area==g.area);
    REQUIRE(p->species>255 && p->species==party_species(scout));
    REQUIRE(p->shiny && p->form==scout->bytes[PM_FORM] && (p->form&PARTY_PINK));
    REQUIRE(!memcmp(before,&a.party,sizeof a.party));
}

static int first_obstacle(int type) {
    int i=0;
    while(i<spot_count && spots[i].type!=type)i++;
    REQUIRE(i<spot_count);
    return i;
}

static void scroll_to(const char *label) {
    const char *names[PACK_CHOICES];
    int n=pack_choices(&a.pack,names);
    for(int i=0;i<n;i++) {
        if(!strcmp(names[a.pack.choice],label))return;
        frame((Controls){.up=-1});idle();
    }
    fprintf(stderr,"missing %s (%d choices): %s\n",label,n,n?names[0]:"");
    REQUIRE(false);
}
static void field_use(int slot,uint16_t move) {
    frame((Controls){.start=true});REQUIRE(g.map);
    frame((Controls){.team=true});REQUIRE(a.pack.screen==PACK_PARTY);
    for(int i=0;i<slot;i++) {frame((Controls){.up=-1});idle();}
    ok();REQUIRE(a.pack.mon==slot && a.pack.screen==PACK_MEMBER);
    scroll_to("Field");ok();
    REQUIRE(a.pack.screen==PACK_FIELD_MENU);
    scroll_to(bd_move(move)->name);ok();
    REQUIRE(!a.pack.field_action && !a.pack.field_move);
}
static void keep_obstacle(void) {
    team(ROUTE53,BD_CUT,BD_ZOROARK_HISUI);
    REQUIRE(bag_add(&a.bag,BAG_HM_CUT,1) && bag_add(&a.bag,BAG_HM_STRENGTH,1));
    int i=first_obstacle(TREE);
    near_spot(i);
    field_use(1,BD_STRENGTH);
    REQUIRE(a.pack.screen==PACK_FIELD_MENU && a.pack.notice && !s->line && !s->field_pick);
    REQUIRE(!collected(&g,i) && !g.strength.ready && !g.assist.kind);
    ok();cancel();REQUIRE(a.pack.screen==PACK_MEMBER);
    frame((Controls){.start=true});idle();
    REQUIRE(!a.pack.screen && !g.map && !collected(&g,i));
    // A direct interaction prefers Scout. The manual command deliberately
    // uses the compatible, untrained Charmander in the previous slot.
    REQUIRE(bag_field_user(&a.bag,&a.party,BD_CUT)==2);
    field_use(1,BD_CUT);
    REQUIRE(!g.map && !a.pack.screen && s->line && s->ask!=ASK_YES);
    for(int t=0;!g.assist.kind;t++) {REQUIRE(t<30 && !collected(&g,i));ok();}
    REQUIRE(!collected(&g,i) && g.assist.kind==ASSIST_CUT && g.assist.user.species==BD_CHARMANDER);
    for(int t=0;!collected(&g,i);t++) {REQUIRE(t<30);idle();}
    REQUIRE(g.assist.contact==g.time && !s->field_pick && !s->line && g.dialog<0);
}
static void sea_moves(void) {
    team(MILLSWEET,BD_WATERFALL,BD_LAPRAS);
    REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1));
    REQUIRE(bag_add(&a.bag,BAG_HM_WATERFALL,1));
    g.x=106.92f;g.z=44.82f;g.dir=g.facing=3.14159f;g.sailing=true;
    for(int i=0;i<15;i++)idle();
    REQUIRE(g.mount.kind==RIDE_SURF && facing_waterfall(&g)==106);
    field_use(2,BD_WATERFALL);
    REQUIRE(s->talk_line==ISLE_UseWaterfallText && !strcmp(s->name,"Scout"));
    dismiss();
    REQUIRE(g.climb && !s->field_pick);
    for(int i=0;g.climb;i++) {REQUIRE(i<60);idle();}
    REQUIRE(g.z<36 && g.sailing);
    for(int j=0;j<2;j++) {
        int map=j?ROUTE59:FUKUHARA;
        team(map,BD_WHIRLPOOL,BD_LAPRAS);
        REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1) && bag_add(&a.bag,BAG_HM_WHIRLPOOL,1));
        int i=shore_find(map,WHIRLPOOL,0);
        near_spot(i);
        REQUIRE(!collected(&g,i));
        field_use(2,BD_WHIRLPOOL);
        REQUIRE(!a.pack.screen && s->talk_line==ISLE_UseWhirlpoolText && !strcmp(s->name,"Scout"));
        REQUIRE(!collected(&g,i));
        dismiss();
        REQUIRE(!s->field_pick && collected(&g,i) && tile(spots[i].x,spots[i].z)=='~');
    }
}

static void shake_tree(void) {
    team(GRAPEFRUITS,BD_HEADBUTT,BD_SEEL);
    const ShoreArea *where=shores+GRAPEFRUITS;
    for(int z=where->z;z<where->z+where->d;z++)
        for(int x=where->x;x<where->x+where->w;x++) {
            if(solid(tile(x,z)) || tile(x,z)=='~' || !forest(tile(x,z-1)))continue;
            g.x=x+.5f;g.z=z+.5f;g.dir=g.facing=3.14159f;
            idle();
            if(g.nearby>=0 || g.sailing)continue;
            a.seed=1155;
            int before=bag_quantity(&a.bag,BAG_GREPA_BERRY);
            field_use(2,BD_HEADBUTT);
            REQUIRE(s->talk_line==ISLE_UseHeadbuttText && !strcmp(s->name,"Scout"));
            dismiss();
            REQUIRE(!s->field_pick && bag_quantity(&a.bag,BAG_GREPA_BERRY)==before+1);
            return;
        }
    REQUIRE(false);
}

static void clear_mist(void) {
    team(ALTERING_CAVE,BD_DEFOG,BD_PIDGEOT);
    g.clock.source=12*3600;
    for(int t=0;t<65;t++)idle();
    REQUIRE(field_weather(&g)==SKY_FOG && g.weather.visible==SKY_FOG && g.weather.strength==1);
    field_use(2,BD_DEFOG);
    REQUIRE(!g.map && !a.pack.screen && s->line && g.weather.defogged && g.sfx==SFX_RAZOR_WIND);
    dismiss();
    REQUIRE(!field_weather(&g) && g.weather.strength>0);
    g.clock.source=21*3600;
    for(int t=0;t<50;t++)idle();
    REQUIRE(!field_weather(&g) && !g.weather.visible && !g.weather.strength && g.weather.night);
    field_use(2,BD_DEFOG);
    REQUIRE(a.pack.screen==PACK_FIELD_MENU && a.pack.notice && !s->line);
    ok();frame((Controls){.start=true});
    coast(ROUTE53);coast(ALTERING_CAVE);
    REQUIRE(!g.weather.defogged && field_weather(&g)==SKY_FOG);
}

static void approach_press(void) {
    team(VALENCIA,BD_CUT,BD_ZOROARK_HISUI);
    int i=first_obstacle(TREE);
    g.x=spot_x(spots+i);g.z=spot_z(spots+i)+2.20f;
    g.dir=g.facing=3.14159265f;g.yaw=0;
    idle();REQUIRE(g.nearby<0);
    frame((Controls){.action=true,.up=1});
    REQUIRE(g.nearby==i && !collected(&g,i) && !s->line && g.dialog<0);
    ok();dismiss();
    REQUIRE(seen[ISLE_CanCutText] && !collected(&g,i) && !g.assist.kind);
}

static void field_test_cut(void) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,8);
    story_open(&a,&g);
    frame((Controls){.reset=true}); // Z on the title
    REQUIRE(a.mode==PLAY_FIELD && a.quick && !a.practice.active);
    REQUIRE(bag_field_user(&a.bag,&a.party,BD_CUT)==0);
    int i=first_obstacle(TREE);
    g.x=spot_x(spots+i);g.z=spot_z(spots+i)+2.20f;
    g.dir=g.facing=3.14159265f;g.yaw=0;
    idle();REQUIRE(g.nearby<0);
    frame((Controls){.action=true,.up=1});
    REQUIRE(g.nearby==i && !collected(&g,i) && !s->line && g.dialog<0);
    ok();REQUIRE(s->ask==ASK_YES && s->talk_line==ISLE_AskCutText);
    for(int t=0;s->line && !g.assist.kind;t++) {REQUIRE(t<30);ok();}
    REQUIRE(g.assist.kind==ASSIST_CUT && g.assist.user.species==BD_CHARMANDER);
    for(int t=0;!collected(&g,i);t++) {REQUIRE(t<30);idle();}
    REQUIRE(g.assist.contact==g.time && g.sfx==SFX_CUT);
}

static void strike(int kind,bool rental) {
    bool cut=kind==ASSIST_CUT;
    team(cut?ROUTE53:ALTERING_CAVE,cut?BD_CUT:BD_ROCK_SMASH,cut?BD_ZOROARK_HISUI:BD_PANGORO);
    if(cut) {
        REQUIRE(bag_add(&a.bag,BAG_HM_CUT,1));
        REQUIRE(bag_field_user(&a.bag,&a.party,BD_CUT)==2);
    }
    a.quick=rental;
    int i=first_obstacle(cut?TREE:SMASH);
    near_spot(i);
    Party before=a.party;
    ok();REQUIRE(s->ask==ASK_YES);
    while(s->text[s->offset])ok();
    cancel();dismiss();
    REQUIRE(!collected(&g,i) && !g.assist.kind);
    idle();
    if(!cut || rental)field_use(2,cut?BD_CUT:BD_ROCK_SMASH);
    else ok();
    for(int t=0;s->line && !g.assist.kind;t++) {REQUIRE(t<30);ok();}
    selected(kind,&before);
    REQUIRE(g.assist.object==i && !strcmp(s->name,"Scout"));
    float x=g.x,z=g.z;
    for(int t=0;!collected(&g,i);t++) {
        REQUIRE(t<30 && !save_allowed(&a,&g));
        REQUIRE(s->wait>0 && g.x==x && g.z==z && g.dialog==i);
        frame((Controls){.action=true,.up=1,.team=true,.cancel=true,.start=true});
    }
    float elapsed=g.time-g.assist.start;
    REQUIRE(elapsed>=ASSIST_STRIKE-.001f && elapsed<ASSIST_STRIKE+.035f);
    REQUIRE(g.sfx==(cut?SFX_CUT:SFX_PLATE_CRASH) && g.assist.contact==g.time);
    selected(kind,&before);
    if(!cut) {
        REQUIRE(s->wait>0 && a.mode==PLAY_FIELD);
        int t=0;
        while(s->wait>0) {REQUIRE(++t<25);idle();REQUIRE(g.sfx!=SFX_PLATE_CRASH);}
        REQUIRE(t>=20);
    }
    REQUIRE(!s->line && g.dialog<0 && collected(&g,i));
}

static void climb(int area,float x,float z) {
    team(area,BD_ROCK_CLIMB,BD_TYPHLOSION_HISUI);
    REQUIRE(bag_add(&a.bag,BAG_HM_ROCK_CLIMB,1));
    g.x=x;g.z=z+2;g.dir=g.facing=3.14159265f;
    Party before=a.party;
    for(int down=0;down<2;down++) {
        if(down)g.dir=g.facing=0;
        idle();
        if(down)field_use(2,BD_ROCK_CLIMB);
        else ok();
        dismiss();
        REQUIRE(g.climb==1 && g.assist.z0==z+(down?-2:2));
        selected(ASSIST_CLIMB,&before);
        int t=0;
        while(g.climb) {REQUIRE(++t<55 && !save_allowed(&a,&g));idle();}
        REQUIRE(t>=52 && g.x==x && g.z==z+(down?2:-2));
        REQUIRE(save_allowed(&a,&g));
        selected(ASSIST_CLIMB,&before);
    }
}

static void shove(bool continuous) {
    team(CRYSTAL_TREASURE,BD_STRENGTH,BD_ARCANINE_HISUI);
    REQUIRE(bag_add(&a.bag,BAG_HM_STRENGTH,1));
    int i=shore_find(g.area,BOULDER,3);
    g.x=177;g.z=173.5f;g.dir=g.facing=g.yaw=0;
    idle();REQUIRE(g.nearby==i);
    Party before=a.party;
    if(continuous)field_use(2,BD_STRENGTH);
    else ok();
    dismiss();
    REQUIRE(g.strength.ready && g.strength.user.species==BD_ARCANINE_HISUI && !g.assist.kind);
    float launch=0,first_contact=0;
    int pushes=0;
    for(int k=0;k<100;k++) {
        float last=field_rock_z(&g,i);
        frame((Controls){.up=continuous || !launch?-1:0});
        if(!g.assist.kind)continue;
        selected(ASSIST_PUSH,&before);
        if(!launch)launch=g.assist.start;
        REQUIRE(launch==g.assist.start && g.assist.object==i && !g.strength.brace);
        float now=field_rock_z(&g,i);
        REQUIRE(now>=last && now-last<.25f && now>g.z+1);
        if(g.sfx==SFX_STRENGTH) {
            REQUIRE(now>last && g.assist.contact==g.time);
            if(!pushes) {
                first_contact=g.time;
                REQUIRE(first_contact-launch>=.46f);
            } else REQUIRE(g.time-first_contact<1.3f);
            pushes++;
        } else if(!pushes)REQUIRE(now==175);
    }
    REQUIRE(pushes==(continuous?2:1) && spots[i].z==175+pushes*2);
    REQUIRE(!g.strength.moving && save_allowed(&a,&g));
}

int main(void) {
    keep_obstacle();clear_mist();sea_moves();shake_tree();
    approach_press();
    field_test_cut();
    strike(ASSIST_CUT,false);
    strike(ASSIST_CUT,true);
    strike(ASSIST_SMASH,false);
    climb(ROUTE51,157,51);climb(MANDARIN,77,135);
    shove(false);shove(true);
    adventure_free(&a);
    printf("Field partners: menu selection, Defog, nicknames, 16-bit forms, egg priority, HM gates, strike frames, both cliffs and continuous Strength in %u inputs.\n",frames);
    return 0;
}
