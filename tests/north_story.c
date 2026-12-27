// Real object resolution, field triggers, script continuations, menus,
// turn order, end-of-battle callbacks and a private FlashRAM. Only long
// walks between parts of the story are skipped in this fixture.
#include "adventure.h"
#include "island_text.h"
#include "jump_paint.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "fixture_cart.h"

static Adventure a;
static Game g;
static Story *const s=&a.story;
static bool read_line[ISLE_COUNT+1];
static int battles,frames;
static unsigned studio_shutters;
static const SaveDevice flash={read_at,write_at};
static void fail(int line,const char *expr) {
    fprintf(stderr,"north_story:%d %s. Area %d room %d at %.2f %.2f mode %d, line %d action %d ask %d %s\n",
            line,expr,g.area,s->room,a.mode==PLAY_ROOM?s->hero.x:g.x,
            a.mode==PLAY_ROOM?s->hero.z:g.z,a.mode,s->talk_line,s->script,s->ask,s->text);
    abort();
}
#define CHECK(c) do {if(!(c))fail(__LINE__,#c);} while(0)
#define SAW(line) CHECK(read_line[ISLE_##line])
#define Q(id) bag_quantity(&a.bag,id)
static void frame(Controls c) {
    if(a.mode==PLAY_ROOM && s->room==ROOM_RADIO_B2 && s->wait>0 && story_cover(s)==120) {
        // Looker escorts the rescued Pokémon out before Yellow hands
        // over the Gear. Both cast changes should occur behind a shutter.
        CHECK(s->line==LINE_COUNT && !s->talk_line);
        if(a.north.gear&NORTH_PHONE) {
            CHECK(!s->props && !(radio_layout(&a)&RADIO_EMPTY));
            studio_shutters|=2;
        } else {
            CHECK(s->props&(1u<<6));
            studio_shutters|=1;
        }
    }
    if(s->line==LINE_COUNT && !s->wait) {
        read_line[s->talk_line]=true;
        CHECK(strcmp(s->text,"There's nothing else here."));
        CHECK(story_width(s->page[0])<=STORY_WIDTH && story_width(s->page[1])<=STORY_WIDTH);
    }
    adventure_update(&a,&g,c,1.f/30);
    g.crossing=false;
    frames++;
}
#define PRESS(...) frame((Controls){__VA_ARGS__})
static void idle(void) {PRESS(0);}
static void ok(void) {PRESS(.action=true);}
static void read_to_prompt(void) {
    int limit=680;
    while(a.mode!=PLAY_BATTLE && (a.notice || s->line || a.mode==PLAY_GROWTH)) {
        CHECK(--limit);
        if(s->ask==ASK_KEYBOARD || (s->ask && !s->text[s->offset]))break;
        if(s->wait>0)idle();else ok();
    }
}
static void answer(int choice) {
    read_to_prompt();
    CHECK(s->ask==ASK_YES || s->ask==ASK_ISLAND);
    CHECK(choice<0 || choice<(s->ask==ASK_YES?2:s->options));
    if(choice<0)PRESS(.cancel=true);
    else {
        for(int i=0;i<choice;i++) {PRESS(.up=-1);idle();}
        CHECK(s->choice==choice);
        ok();
    }
}
static void enter_name(const char *name) {
    read_to_prompt();
    CHECK(s->ask==ASK_KEYBOARD);
    if(!name) {PRESS(.cancel=true);return;}
    for(const char *p=name;*p;p++) {
        int k=0;
        while(story_letter(k)!=*p)CHECK(++k<STORY_COLUMNS*STORY_ROWS);
        s->choice=k;ok();
    }
    PRESS(.start=true);
}
static void reset(void) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,8);
    a.female=true;
    adventure_quick(&a,&g);
    PartyMon *m=party_at(&a.party,0);
    CHECK(m && party_generate(m,BD_DRAGONITE,100,410));
    party_owner(m,a.name,a.trainer,true,IW_DAY,1);
    BattleMon b;
    party_read(m,&b);
    memset(b.move,0,sizeof(b.move));memset(b.pp,0,sizeof(b.pp));
    b.move[0]=BD_AERIAL_ACE;b.pp[0]=bd_move(b.move[0])->pp;
    party_write(m,&b);
    a.party.species[0]=m->bytes[PM_SPECIES];
    g.clock=(IslandClock){.source=12*3600,.preview=-2};
}
static void coast(int area) {
    CHECK(a.mode!=PLAY_BATTLE && !s->line);
    a.mode=PLAY_FIELD;
    *s=(Story){.room=ROOM_OUTSIDE};
    field_arrive(&g,area);
    g.crossing=false;
    island_restore(&a,&g);
    CHECK(g.area==area);
}
static void field_step(int x,int z) {
    g.x=shore_x(g.area,x)-.35f;g.z=shore_z(g.area,z)-.2f;
    g.nearby=-1;g.yaw=0;g.dir=g.facing=1.57f;g.sailing=false;
    PRESS(.right=1);
    CHECK(s->line==LINE_COUNT);
    read_to_prompt();
}
static void outdoor(int type,int id) {
    int i=shore_find(g.area,type,id);
    CHECK(i>=0 && !shore_hidden(&g,i));
    g.x=spot_x(&spots[i]);g.z=spot_z(&spots[i])+1.32f;
    g.dir=g.facing=3.14159265f;
    g.nearby=i;
    ok();
    CHECK(s->line==LINE_COUNT && s->object==id);
    read_to_prompt();
}
static void room(int id) {
    CHECK(!s->line && !s->ask && a.mode!=PLAY_BATTLE);
    a.mode=PLAY_ROOM;
    *s=(Story){.room=id};
    island_restore(&a,&g);
    g.dialog=-1;
}
static void face(int x,int z,int dx,int dz) {
    CHECK(indoor_walkable(s->room,x,z));
    s->hero=(StoryActor){.x=x,.z=z,.dir=atan2f(dx,dz)};
    s->door_lock=false;
}
static void talk(int x,int z,int dx,int dz) {
    face(x,z,dx,dz);
    CHECK(story_target(&a));
    ok();
    CHECK(s->line==LINE_COUNT || a.mode==PLAY_BATTLE);
    read_to_prompt();
}
static void backup(void) {
    CHECK(north_valid(&a.north));
    NorthStory saved=a.north;
    SaveInfo info=save_probe(&flash);
    CHECK(save_allowed(&a,&g));
    CHECK(save_store(&flash,&info,&a,&g,-1)==SAVE_VALID);
    reset();info=save_probe(&flash);
    CHECK(save_resume(&flash,&info,&a,&g,-1)==SAVE_VALID);
    CHECK(!memcmp(&saved,&a.north,sizeof(saved)));
}
static void win(int code,int class_id,int id) {
    read_to_prompt();
    CHECK(a.mode==PLAY_BATTLE && a.challenger==code && a.duel.challenger==code);
    Duel *d=&a.duel;
    Battle *b=&d->battle;
    if(code==NORTH_ZORUA)CHECK(!b->trainer && b->mon[1].species==BD_ZORUA && b->mon[1].level==30);
    else CHECK(d->trainer && d->trainer->class_id==class_id && d->trainer->id==id);
    int limit=20000,orders=0;
    bool guest=false,reply=false;
    while(a.mode==PLAY_BATTLE) {
        CHECK(--limit>0);
        if(d->ending==DUEL_REPLY)reply=true;
        if(code==NORTH_PAIR && b->phase==BATTLE_CHOICE) {
            CHECK(b->chooser==0 && !(b->participants&64));
            CHECK(d->trainer->partner_class==75 && b->guest_class==82);
            if(!guest) {
                CHECK(b->index[1]==0 && b->index[3]==3 && b->index[2]==BATTLE_GUEST_SLOT);
                CHECK(b->mon[2].species==BD_RATICATE && b->mon[2].level==20 && b->mon[2].item==BAG_LEFTOVERS);
                CHECK(b->mon[2].move[0]==BD_HYPER_FANG && b->mon[2].move[1]==BD_SUPER_FANG);
                CHECK(b->mon[2].move[2]==BD_WATER_GUN && b->mon[2].move[3]==BD_BITE);
                guest=true;
            }
        }
        if(code==NORTH_PAIR && b->phase==BATTLE_EVENT && b->event.kind==BE_USED &&
            b->event.side==2)orders++;
        ok();
    }
    CHECK(!a.challenger && b->result==BATTLE_WON);
    if(code==NORTH_PAIR)CHECK(guest && orders && a.party.count==1);
    if(code!=NORTH_ZORUA)CHECK(reply);
    battles++;
    read_to_prompt();
    CHECK(a.mode==PLAY_ROOM);
}
// Reach the lobby switch and both stairs by normal movement. Stop on
// an actual doorway or scene trigger, which may fire half a tile early.
static void walk_to(int x,int z) {
    int room=s->room;
    for(int i=0;i<170;i++) {
        if(s->room!=room || s->line)return;
        float dx=x-s->hero.x,dz=z-s->hero.z;
        if(fabsf(dx)>.08f)PRESS(.right=dx>0?1:-1);
        else if(fabsf(dz)>.08f)PRESS(.up=dz>0?-1:1);
        else {idle();return;}
    }
    CHECK(false);
}
// The source route takes three teleports and five spinner chains
// before Butch, then one more pad after he clears the single-file hall.
// A sentry can see the player during the walk, so clear its challenge
// normally and resume the same leg. Never steer while a spinner owns it.
static void hall(int x,int z,int end_x,int end_z) {
    static const uint8_t grunts[][2]={{31,2},{31,3},{31,4},{31,5},{66,1},{66,2},{31,6},{66,3}};
    for(int i=0;i<240;i++) {
        CHECK(a.mode==PLAY_ROOM && s->room==ROOM_RADIO_B1);
        if(s->line) {
            read_to_prompt();
            unsigned k=a.challenger-NORTH_GRUNT;
            CHECK(k<8);
            win(NORTH_GRUNT+k,grunts[k][0],grunts[k][1]);
            continue;
        }
        if(!s->jump) {
            if(fabsf(s->hero.x-end_x)<.08f && fabsf(s->hero.z-end_z)<.08f) {
                idle();
                if(!s->line && !s->jump)return;
                continue;
            }
            float dx=x-s->hero.x,dz=z-s->hero.z;
            if(fabsf(dx)>.08f)PRESS(.right=dx>0?1:-1);
            else PRESS(.up=dz>0?-1:1);
        } else idle();
    }
    CHECK(false);
}
static void passage(int x,int z) {hall(x,z,x,z);}
static void radio_story(void) {
    reset();
    coast(ROUTE53);outdoor(LOCAL,1);
    SAW(Route53JennyText);
    a.islands.flags|=IS_CISSY;
    island_flags(&a,&g);
    CHECK(shore_hidden(&g,shore_find(ROUTE53,LOCAL,4)));
    coast(MANDARIN);
    room(ROOM_CUT_MASTER_HOUSE);talk(6,4,-1,0);
    SAW(MandarinNorthCutMasterText1);
    CHECK(!Q(BAG_HM_CUT));
    coast(MANDARIN);g.mount.kind=RIDE_BOARD;field_step(15,11);
    CHECK(!g.mount.kind);
    SAW(MandarinNorthLookerText1);SAW(MandarinNorthLookerText3);
    CHECK(shore_hidden(&g,shore_find(MANDARIN,LOCAL,1)));
    CHECK(shore_hidden(&g,shore_find(MANDARIN,CREATURE,7)));
    room(ROOM_RADIO_LOBBY);
    talk(3,9,0,-1);
    win(NORTH_AGENT,66,4);
    walk_to(1,9);walk_to(1,3);walk_to(3,3);walk_to(3,7);walk_to(8,7);
    ok();answer(-1);
    CHECK(!(radio_layout(&a)&RADIO_STAIRS));
    ok();answer(0);read_to_prompt();
    SAW(RaticateRadioLobbyLookerText2);
    CHECK(radio_layout(&a)&RADIO_STAIRS);
    walk_to(3,7);walk_to(3,3);walk_to(1,3);walk_to(1,9);
    walk_to(6,9);walk_to(6,11);walk_to(11,11);walk_to(11,10);
    CHECK(s->room==ROOM_RADIO_B1 && s->door_lock);
    walk_to(39,3);walk_to(32,3);
    win(NORTH_LOOKER,77,1);
    CHECK(s->script==NORTH_CODE_PROMPT);
    enter_name("041");read_to_prompt();
    CHECK(!strcmp(north_code(&a),"041") && !strcmp(a.name,"Orange"));
    SAW(RaticateRadioB1FLookerText3);
    backup();CHECK(!strcmp(north_code(&a),"041"));
    hall(24,3,39,11);passage(39,23);hall(32,23,0,3);
    hall(0,6,5,8);passage(5,13);hall(7,13,4,18);
    passage(9,18);passage(9,11);hall(8,11,8,7);
    passage(12,7);hall(12,12,12,17);passage(12,13);
    passage(14,13);hall(14,12,14,5);hall(14,3,0,39);
    passage(11,39);passage(11,33);passage(14,33);
    passage(14,38);ok();read_to_prompt();
    SAW(RaticateRadioB1FGrunt1AfterText);
    passage(14,27);passage(17,27);ok();
    win(NORTH_BUTCH,74,1);
    CHECK(north_hidden(&a,-1,ROOM_RADIO_B1,13));
    CHECK(!(radio_layout(&a)&RADIO_PANEL));
    passage(21,27);passage(21,24);passage(26,24);passage(26,19);
    hall(20,19,36,39);passage(36,32);passage(34,32);passage(34,31);ok();
    win(NORTH_CASSIDY,75,1);
    CHECK(radio_layout(&a)&RADIO_PANEL);
    SAW(RaticateRadioB1FLookerAfterHealingText);
    BattleMon lead;
    party_read(&a.party.slot[0],&lead);
    CHECK(lead.pp[0]==bd_move(lead.move[0])->pp && lead.hp==lead.max_hp);
    walk_to(32,31);
    CHECK(s->room==ROOM_RADIO_B2 && s->door_lock);
    walk_to(6,12);walk_to(7,12);walk_to(7,11);read_to_prompt();
    SAW(RaticateRadioB2F_TrapText);SAW(RaticateRadioB2F_BroadcastText);
    walk_to(7,7);
    studio_shutters=0;
    win(NORTH_PAIR,74,2);
    CHECK(studio_shutters==3);
    SAW(RaticateRadioB2FYellowPartnerText);SAW(YellowGivesPokegearText);
    CHECK(a.north.gear==63 && (radio_layout(&a)&RADIO_EMPTY) && !s->visitors && !s->props);
    talk(13,4,0,1);CHECK(Q(BAG_BLACKGLASSES));
    coast(MANDARIN);backup();
    CHECK(!shore_hidden(&g,shore_find(MANDARIN,CREATURE,7)));
    field_step(25,20);
    SAW(MandarinNorthCrossText);
    room(ROOM_CUT_MASTER_HOUSE);
    CHECK(north_hidden(&a,-1,s->room,3));
    talk(5,5,0,-1);CHECK(Q(BAG_HM_CUT));
    SAW(MandarinNorthCutMasterText2);SAW(MandarinNorthCutMasterText3);
    coast(MANDARIN);
    for(int i=0;i<spot_count;i++)if(spots[i].type==TREE && spots[i].x==shores[MANDARIN].x+17)
        g.taken|=UINT64_C(1)<<i;
    field_restore_obstacles(&g);
    field_step(8,24);
    SAW(MandarinNorthZoruaHelpedText);CHECK(north_granny_helped(&a));
    room(ROOM_ABANDONED_HOUSE);face(2,6,0,-1);
    for(int i=0;i<602;i++)idle();
    CHECK(s->talk_line>=ISLE_AbandonedHouseWhisperGetOutText && s->talk_line<=ISLE_AbandonedHouseWhisperMomText);
    read_to_prompt();
    CHECK(bag_add(&a.bag,BAG_EXCEL_SCOPE,1));
    room(ROOM_ABANDONED_HOUSE);face(2,6,0,-1);idle();answer(0);
    CHECK(radio_layout(&a)&RADIO_ZORUA);
    talk(7,2,0,-1);
    win(NORTH_ZORUA,0,0);
    CHECK(!(radio_layout(&a)&RADIO_ZORUA));
}

static void remaining_trainers(void) {
    reset();coast(MANDARIN);
    static const int rows[][6]={
        {37,37,1,0,31,3},{10,27,-1,0,31,4},{34,36,-1,0,31,5},{33,22,0,-1,66,1},
        {9,16,-1,0,66,2},{37,33,1,0,31,6},{24,36,-1,0,66,3},{10,31,1,0,20,1}
    };
    for(unsigned j=0;j<sizeof(rows)/sizeof(rows[0]);j++) {
        room(ROOM_RADIO_B1);
        const int *p=rows[j];
        talk(p[0],p[1],p[2],p[3]);
        win(NORTH_GRUNT+1+j,p[4],p[5]);
        party_heal(&a.party);
    }
    room(ROOM_RADIO_B1);
    // One tile outside a fixed sentry's lane passes without a challenge.
    face(15,37,0,1);idle();CHECK(!s->line);
    face(14,37,0,1);idle();CHECK(s->talk_line==ISLE_RaticateRadioB1FGrunt1SeenText);
    win(NORTH_GRUNT,31,2);
    talk(14,35,-1,0);
    CHECK(Q(BAG_ESCAPE_ROPE) && north_hidden(&a,-1,s->room,10));
    talk(9,2,-1,0);CHECK(Q(BAG_SMOKE_BALL));
    talk(21,36,-1,0);CHECK(Q(BAG_TM_THIEF));
    talk(2,18,0,-1);CHECK(Q(BAG_ETHER));
    talk(8,35,-1,0);SAW(RaticateRadioPC1Text);
    coast(MANDARIN);backup();CHECK((a.north.items&15)==15);
}
static void tutors(void) {
    reset();coast(MANDARIN);
    PartyMon raw;
    CHECK(party_generate(&raw,BD_PIKACHU,42,19));
    party_owner(&raw,"Visitor",1234,false,IW_DAY,1);
    CHECK(party_add(&a.party,&raw));
    room(ROOM_NAME_RATER_HOUSE);
    talk(2,5,0,-1);answer(0);answer(1);answer(0);enter_name("Spark");read_to_prompt();
    char name[PARTY_NAME_SIZE];
    party_name(&a.party.slot[1],name);CHECK(!strcmp(name,"Spark"));
    party_name(&a.party.slot[0],name);CHECK(strcmp(name,"Spark") && !strcmp(a.name,"Orange"));
    talk(2,5,0,-1);answer(0);answer(1);answer(0);enter_name(NULL);read_to_prompt();
    party_name(&a.party.slot[1],name);CHECK(!strcmp(name,"Spark"));
    CHECK(bag_add(&a.bag,BAG_HEART_SCALE,1));
    int before=Q(BAG_HEART_SCALE);
    talk(5,5,0,-1);answer(0);answer(1);answer(-1);read_to_prompt();
    CHECK(Q(BAG_HEART_SCALE)==before);
    talk(5,5,0,-1);answer(0);answer(1);
    CHECK(s->ask==ASK_ISLAND && s->options>1);
    unsigned move=s->values[0];
    answer(0);read_to_prompt();
    if(s->ask) {answer(2);read_to_prompt();}
    BattleMon b;
    party_read(&a.party.slot[1],&b);
    CHECK(Q(BAG_HEART_SCALE)==before-1 && b.move[2]==move);
}
static void tank(void) {talk(10,3,0,-1);}
static void register_lab(void) {talk(6,4,0,-1);}
static void angler(void) {talk(2,5,0,-1);}
static void fish_form(PartyMon *m,int i) {
    m->bytes[PM_FORM]=(m->bytes[PM_FORM]&~PARTY_FORM_MASK)|(i&PARTY_FORM_MASK);
}
static void millsweet(void) {
    reset();coast(ROUTE68_SOUTH);outdoor(SIGN,1);SAW(Route68SouthSignText);
    coast(MILLSWEET);outdoor(SIGN,1);SAW(MillsweetCampSignText);
    outdoor(LOCAL,1);SAW(MillsweetCampFisherText);
    outdoor(LOCAL,3);SAW(MillsweetCampFisher3Text);
    PartyMon fish;
    CHECK(party_generate(&fish,BD_MAGIKARP,10,2));
    party_owner(&fish,"Angler",71,false,IW_DAY,1);
    party_set_nickname(&fish,"Flips");
    fish.bytes[PM_FORM]|=PARTY_EGG;
    north_observe(&a,&fish,true);CHECK(!a.north.caught[0]);
    fish.bytes[PM_FORM]&=~PARTY_EGG;
    for(int i=0;i<32;i++) {
        fish_form(&fish,i);
        north_observe(&a,&fish,i<8);
    }
    CHECK(a.north.seen[3]==255 && a.north.caught[0]==255 && !a.north.caught[1]);
    room(ROOM_MILLSWEET_LAB);
    tank();SAW(MillsweetLabTankText);
    register_lab();answer(-1);CHECK(!a.north.jobs);
    register_lab();answer(0);read_to_prompt();
    SAW(PlayerReceivedJumpDexText);
    CHECK((a.north.jobs&NORTH_JUMP_DEX) && !s->line && !s->ask);
    // His reward unlocks the same 3D records app right here in the lab.
    PRESS(.reset=true);PRESS(.up=1);idle();ok();
    CHECK(a.records.screen==RECORD_JUMP && north_patterns(a.north.caught)==8);
    PRESS(.cancel=true);PRESS(.cancel=true);
    CHECK(a.mode==PLAY_ROOM && s->room==ROOM_MILLSWEET_LAB);
    // A full pocket must leave the research prize available on retry.
    Bag empty=a.bag;
    for(unsigned i=0;bag_add(&a.bag,BAG_MAX_LURE,1);i++)CHECK(i<30000);
    register_lab();
    CHECK(!(a.north.awards&1));SAW(MillsweetLabNoRoomText);
    a.bag=empty;
    register_lab();CHECK((a.north.awards&1) && Q(BAG_MAX_LURE));
    for(int i=8;i<32;i++) {fish_form(&fish,i);north_observe(&a,&fish,true);}
    register_lab();CHECK(Q(BAG_PEARL_STRING));
    register_lab();CHECK(Q(BAG_EXP_CANDY_XL));
    register_lab();CHECK(Q(BAG_TM_HYPER_BEAM) && a.north.awards==15);
    tank();SAW(MillsweetLabIncubatorIntroText);
    tank();answer(0);read_to_prompt();SAW(IncubatorLastMonText);
    BattleMon m;
    party_read(&fish,&m);
    m.nature=1; // Lonely doubles spicy, dislikes sour.
    m.exp=bd_xp(BD_MAGIKARP,11)-1;
    memset(m.iv,10,sizeof(m.iv));
    m.item=BAG_FLOWER_MAIL;party_write(&fish,&m);
    CHECK(party_add(&a.party,&fish));
    tank();answer(0);answer(0);read_to_prompt();SAW(IncubatorOnlyMagikarpText);
    tank();answer(0);answer(1);read_to_prompt();SAW(IncubatorRemoveMailText);
    party_set_item(&a.party.slot[1],BAG_LEFTOVERS);
    a.party.slot[0].bytes[PM_HP]=a.party.slot[0].bytes[PM_HP+1]=0;
    tank();answer(0);answer(1);read_to_prompt();SAW(IncubatorLastHealthyMonText);
    CHECK(a.party.count==2 && !(s->props&16));party_heal(&a.party);
    tank();answer(0);answer(1);read_to_prompt();SAW(IncubatorDepositedText);
    CHECK(a.party.count==1 && (s->props&16) && !north_hidden(&a,-1,s->room,4));
    NorthStory damaged=a.north;
    memset(damaged.growth,0,sizeof(damaged.growth));
    CHECK(!north_valid(&damaged));
    north_step(&a);
    coast(MILLSWEET);backup();
    room(ROOM_MILLSWEET_LAB);
    CHECK(s->props&16);
    CHECK(bag_add(&a.bag,BAG_CHERI_BERRY,1) && bag_add(&a.bag,BAG_ASPEAR_BERRY,1));
    tank();answer(1);
    CHECK(strstr(s->text,"Lv. 11"));
    read_to_prompt();answer(2);CHECK(s->options==3);
    answer(s->values[0]==BAG_CHERI_BERRY?0:1);read_to_prompt();
    CHECK(!Q(BAG_CHERI_BERRY));SAW(IncubatorLovedText);
    answer(2);answer(0);read_to_prompt();CHECK(!Q(BAG_ASPEAR_BERRY));SAW(IncubatorNoEffectText);
    CHECK(bag_add(&a.bag,BAG_CHERI_BERRY,102));
    answer(2);CHECK(s->options==2 && strstr(s->labels[0],"x102"));
    answer(-1);read_to_prompt();CHECK(Q(BAG_CHERI_BERRY)==102);
    answer(0);read_to_prompt();SAW(IncubatorWithdrawnText);
    CHECK(a.party.count==2 && !(s->props&16) && !a.north.tank[0]);
    PartyMon *p=&a.party.slot[1];party_read(p,&m);
    char nick[PARTY_NAME_SIZE];party_name(p,nick);
    CHECK(!strcmp(nick,"Flips") && (p->bytes[PM_FORM]&PARTY_FORM_MASK)==31);
    CHECK(m.level==11 && m.iv[0]==11 && m.iv[1]==12 && m.iv[2]==10 && m.item==BAG_LEFTOVERS);
    room(ROOM_MAGIKARP_HOUSE);
    angler();SAW(MagikarpLengthRaterText_WorldsLargestMagikarp);
    angler();answer(0);read_to_prompt();SAW(MagikarpLengthRaterText_NotMagikarp);
    angler();answer(1);read_to_prompt();CHECK(a.north.best==43);
    CHECK(a.north.awards==15);
    memset(m.iv,31,sizeof(m.iv));party_write(p,&m);
    angler();answer(1);read_to_prompt();
    CHECK(a.north.best==105 && !memcmp(a.north.ot,p->ot,7) && Q(BAG_RARE_CANDY));
    angler();answer(1);read_to_prompt();CHECK(Q(BAG_PP_MAX));
    angler();answer(1);read_to_prompt();CHECK(Q(BAG_TM_FACADE) && a.north.awards==127);
    int candies=Q(BAG_RARE_CANDY);
    angler();answer(1);read_to_prompt();CHECK(Q(BAG_RARE_CANDY)==candies);
    coast(MILLSWEET);backup();
}
static PondFish const *hooked(void) {
    CHECK(a.pond.hook<POND_COUNT);
    return &a.pond.fish[a.pond.hook];
}
static void pond_ticks(Controls c,int ticks) {
    PartyMon unused;
    for(int i=0;i<ticks;i++)CHECK(!millsweet_step(&a,&g,c,1.f/60,&unused));
}
static bool cast_line(void) {
    pond_ticks((Controls){.action=true,.reel=true},1);
    CHECK(a.pond.phase==POND_CAST && g.sfx==SFX_CUT);
    for(int t=0;t<230 && a.pond.phase!=POND_HOOK;t++)pond_ticks((Controls){0},1);
    return a.pond.phase==POND_HOOK;
}
static void pond_cancel(void) {
    pond_ticks((Controls){.cancel=true},1);
    CHECK(!a.pond.phase && !g.cue);
}
static bool rest_pull(void) {
    return ((a.pond.fight+1)&127)>=POND_STRUGGLE;
}
static void land_fish(PartyMon *m) {
    PondFish fish=*hooked();
    int t=0;
    while(a.pond.phase==POND_HOOK) {
        pond_ticks((Controls){.reel=rest_pull()},1);
        CHECK(++t<500 && a.pond.tension==0);
    }
    CHECK(a.pond.phase==POND_LAND && g.sfx==SFX_WATER_GUN);
    pond_ticks((Controls){.cancel=true},19);
    CHECK(a.pond.phase==POND_LAND && hooked()->x==132 && hooked()->y==32);
    CHECK(millsweet_step(&a,&g,(Controls){0},1.f/60,m));
    CHECK(!a.pond.phase && !g.cue && party_shiny(m)==fish.shiny);
    CHECK(party_species(m)==(fish.feebas?BD_FEEBAS:BD_MAGIKARP));
    CHECK((m->bytes[PM_FORM]&PARTY_FORM_MASK)==(fish.feebas?0:fish.form));
    CHECK(m->bytes[PM_LEVEL]==(a.pond.rod==BAG_BAMBOO_ROD?10:a.pond.rod==BAG_GOOD_ROD?20:40));
}
static void fishing(void) {
    static const uint16_t rods[]={BAG_BAMBOO_ROD,BAG_GOOD_ROD,BAG_SUPER_ROD};
    reset();
    coast(MANDARIN);
    CHECK(!millsweet_enabled(&a,&g) && !millsweet_begin(&a,&g,rods[0]));
    coast(MILLSWEET);CHECK(millsweet_enabled(&a,&g));
    outdoor(LOCAL,2);answer(-1);
    CHECK(millsweet_enabled(&a,&g));
    outdoor(LOCAL,2);answer(0);read_to_prompt();SAW(MillsweetNormalFishingText);
    coast(MILLSWEET);backup();
    CHECK(!millsweet_enabled(&a,&g) && !millsweet_begin(&a,&g,rods[0]));
    outdoor(LOCAL,2);answer(0);read_to_prompt();SAW(MillsweetPondFishingText);
    CHECK(millsweet_enabled(&a,&g) && !millsweet_begin(&a,&g,BAG_POTION));
    CHECK(millsweet_begin(&a,&g,rods[0]) && g.cue==MUSIC_MAGIKARP);
    CHECK(!millsweet_begin(&a,&g,rods[1]));
    pond_ticks((Controls){.right=.25f},4);CHECK(a.pond.aim==66);
    pond_ticks((Controls){.right=-1},30);CHECK(a.pond.x==20);
    pond_ticks((Controls){.right=1},55);CHECK(a.pond.x==116);
    pond_ticks((Controls){.action=true},1);
    pond_ticks((Controls){.reel=true},60);
    CHECK(a.pond.phase==POND_AIM);
    pond_cancel();

    uint32_t patterns=0;
    bool rare=false,alcove=false;
    int escaped=0,landed=0;
    PartyMon m;
    for(unsigned seed=1;seed<=8192 && !(patterns==UINT32_MAX && rare && alcove);seed++) {
        a.seed=seed;
        CHECK(millsweet_begin(&a,&g,rods[seed%3]));
        CHECK(!a.pond.fish[0].feebas && !a.pond.fish[1].feebas && !a.pond.fish[2].feebas);
        if(!alcove && a.pond.alcove) {
            PondFish *f=a.pond.fish+1;
            pond_ticks((Controls){0},600);CHECK(f->x==128 && a.pond.alcove==2);
            pond_ticks((Controls){0},144);CHECK(f->x==80 && a.pond.alcove==3);
            pond_ticks((Controls){0},24);CHECK(f->x==128 && a.pond.alcove==1);
            alcove=true;
        }
        if((patterns==UINT32_MAX && !a.pond.fish[3].feebas) || !cast_line()) {
            pond_cancel();continue;
        }
        if(escaped<2) {
            if(!escaped) {
                pond_ticks((Controls){.reel=true},47);CHECK(a.pond.tension==94);
                pond_ticks((Controls){.reel=true},1);CHECK(g.sfx==SFX_DOUBLESLAP);
            } else {
                pond_ticks((Controls){0},179);CHECK(a.pond.slack==179);
                pond_ticks((Controls){0},1);
            }
            CHECK(a.pond.phase==POND_AIM && !a.pond.slack && !a.pond.tension);
            CHECK(hooked()->y==58+16*a.pond.hook);
            pond_cancel();escaped++;continue;
        }
        land_fish(&m);landed++;
        if(party_species(&m)==BD_FEEBAS)rare=true;
        else patterns|=UINT32_C(1)<<(m.bytes[PM_FORM]&PARTY_FORM_MASK);
    }
    CHECK(rare && alcove && patterns==UINT32_MAX && escaped==2);
    millsweet_shiny_reward(&a);
    CHECK(millsweet_begin(&a,&g,rods[1]));
    CHECK(a.pond.fish[3].shiny && !a.pond.fish[3].feebas);
    pond_cancel();coast(MILLSWEET);backup();
    int attempts=0;
    do {
        CHECK(++attempts<200 && millsweet_begin(&a,&g,rods[2]));
        CHECK(a.pond.fish[3].shiny && !a.pond.fish[3].feebas);
        if(cast_line() && a.pond.hook==3)break;
        pond_cancel();
    } while(true);
    uint8_t before=a.north.jobs;
    land_fish(&m);
    CHECK(a.north.jobs!=before && party_shiny(&m));
    printf("Pond landed %d fish across all 32 patterns and Feebas.\n",landed+1);
}
// A real bag selection from the eastern edge of the tiny central bank.
static void rod(void) {
    int id=BAG_BAMBOO_ROD;
    g.x=shore_x(MILLSWEET,17);g.z=shore_z(MILLSWEET,13);
    g.yaw=g.dir=g.facing=0;g.nearby=-1;g.sailing=false;
    CHECK(tile(g.x,g.z)!='~' && tile(g.x,g.z+2)=='~');
    if(!Q(id))CHECK(bag_add(&a.bag,id,1));
    PRESS(.start=true);PRESS(.bag=true);CHECK(a.pack.screen==PACK_LIST);
    for(int i=0;i<BAG_POCKETS && a.pack.pocket!=BAG_KEY;i++)PRESS(.hour_step=1);
    for(int i=0;i<bag_count(&a.bag,BAG_KEY) && pack_item(&a.pack)!=id;i++) {
        PRESS(.up=-1);idle();
    }
    CHECK(pack_item(&a.pack)==id);
    ok();CHECK(a.pack.screen==PACK_ACTION);
    ok();CHECK(!a.pack.screen && !g.map && !save_allowed(&a,&g));
}
static void fish_battle(void) {
    reset();coast(MILLSWEET);
    rod();CHECK(a.pond.phase==POND_AIM && !g.fishing.rod);
    PRESS(.cancel=true);
    CHECK(!a.pond.phase && save_allowed(&a,&g));
    outdoor(LOCAL,2);answer(0);read_to_prompt();
    rod();CHECK(!a.pond.phase && g.fishing.rod==BAG_BAMBOO_ROD);
    for(int i=0;i<27;i++)idle();
    PRESS(.cancel=true);
    for(int i=0;i<25;i++)idle();
    CHECK(!g.fishing.rod && save_allowed(&a,&g) && !a.notice);
    outdoor(LOCAL,2);answer(0);read_to_prompt();

    CHECK(bag_add(&a.bag,BAG_MASTER_BALL,1));
    rod();
    CHECK(a.pond.phase==POND_AIM && g.cue==MUSIC_MAGIKARP);
    for(int attempt=0;a.pond.phase!=POND_HOOK;attempt++) {
        CHECK(attempt<30);
        PRESS(.action=true,.reel=true);
        for(int i=0;i<115 && a.pond.phase!=POND_HOOK;i++)idle();
        if(a.pond.phase!=POND_HOOK)for(int i=0;i<40 && a.pond.phase!=POND_AIM;i++)PRESS(.reel=true);
    }
    PondFish fish=*hooked();
    CHECK(!fish.feebas && !save_allowed(&a,&g));
    for(int i=0;i<250 && a.mode!=PLAY_BATTLE;i++)PRESS(.reel=rest_pull());
    Battle *b=&a.duel.battle;
    CHECK(a.mode==PLAY_BATTLE && !a.pond.phase && !b->trainer && b->fishing);
    CHECK(b->environment==BENV_POND && b->mon[1].species==BD_MAGIKARP && b->mon[1].level==10);
    CHECK((b->wild.bytes[PM_FORM]&PARTY_FORM_MASK)==fish.form && party_shiny(&b->wild)==fish.shiny);
    int k=fish.form>>3,bit=1<<(fish.form&7);
    CHECK((a.north.seen[k]&bit) && !(a.north.caught[k]&bit));
    for(int i=0;i<900 && b->phase!=BATTLE_CHOICE;i++)ok();
    CHECK(b->phase==BATTLE_CHOICE);
    PRESS(.up=-1);idle();PRESS(.up=-1);idle();ok();
    CHECK(a.pack.screen==PACK_LIST && a.pack.pocket==BAG_BALLS);
    for(int i=0;i<bag_count(&a.bag,BAG_BALLS) && pack_item(&a.pack)!=BAG_MASTER_BALL;i++) {
        PRESS(.up=-1);idle();
    }
    CHECK(pack_item(&a.pack)==BAG_MASTER_BALL);ok();ok();
    for(int i=0;i<2400 && a.mode==PLAY_BATTLE;i++)ok();
    CHECK(b->result==BATTLE_CAUGHT && a.mode!=PLAY_BATTLE && (a.north.caught[k]&bit));
    CHECK((a.party.slot[1].bytes[PM_FORM]&PARTY_FORM_MASK)==fish.form);
    battles++;
}

// Unlocks share the same PC controls used by the cartridge. Verify every
// saved form bit, the four campaign calls, optional Faith, bad reception,
// and the separate preview/cancel/commit paths of the phone clock.
static void pc_step(int y) {PRESS(.up=-y);idle();}
static void end_pc(void) {
    PRESS(.cancel=true);PRESS(.cancel=true);
    CHECK(a.mode==PLAY_FIELD || a.mode==PLAY_ROOM);
    if(g.map)PRESS(.cancel=true);
}
static void open_pc(int screen) {
    if(a.mode==PLAY_FIELD) {PRESS(.start=true);CHECK(g.map);}
    PRESS(.reset=true);
    CHECK(a.mode==PLAY_RECORDS);
    for(int i=0;i<RECORD_ROWS && a.records.section!=screen;i++)pc_step(-1);
    ok();CHECK(a.records.screen==screen);
}
static void phone(int contact,const char *word,int length) {
    char line[GEAR_TEXT];
    Records *r=&a.records;
    CHECK(r->row==contact);
    ok();CHECK(r->action==GEAR_RING && g.sfx==SFX_CALL);
    int rings=1;
    for(int i=0;i<40 && r->action==GEAR_RING;i++) {
        idle();if(g.sfx==SFX_CALL)rings++;
    }
    CHECK(rings==2);
    for(int i=0;i<length;i++) {
        CHECK(r->action==GEAR_TALK && r->menu==i);
        CHECK(gear_message(&a,line)==(i+1<length));
        CHECK(*line && (i || strstr(line,word)));
        if(i+1<length)ok();
    }
    ok();
    CHECK(g.sfx==SFX_HANG_UP && r->action==GEAR_IDLE);
}
static void northern_records(void) {
    reset();coast(VALENCIA);
    Records *r=&a.records;
    uint8_t tabs[RECORD_ROWS];
    CHECK(records_tabs(&a,tabs)==5 && tabs[4]==RECORD_CHALLENGE);
    a.north.jobs|=NORTH_JUMP_DEX;
    CHECK(records_tabs(&a,tabs)==6 && tabs[5]==RECORD_JUMP);
    PartyMon fish;
    CHECK(party_generate(&fish,BD_MAGIKARP,8,15));
    for(int i=0;i<32;i++) {
        fish.bytes[PM_FORM]=i;
        if(i%3)north_observe(&a,&fish,i%3==1);
    }
    open_pc(RECORD_JUMP);
    CHECK(north_patterns(a.north.seen)==21 && north_patterns(a.north.caught)==11);
    for(int i=0;i<32;i++) {
        CHECK(r->row==i && i>=r->first && i<r->first+8 && *jump_name(i));
        ok();CHECK(g.cry==(i%3?BD_MAGIKARP:0));
        PRESS(.orbit=1);CHECK(r->yaw>0.f);
        pc_step(1);CHECK(!r->yaw);
    }
    CHECK(!r->row && !r->first);
    PRESS(.right=-1);idle();CHECK(r->row==31 && r->first==24);
    end_pc();
    a.north.gear=63;
    a.north.jobs&=~NORTH_JUMP_DEX;
    CHECK(records_tabs(&a,tabs)==6 && tabs[5]==RECORD_GEAR);
    a.north.jobs|=NORTH_JUMP_DEX;
    CHECK(records_tabs(&a,tabs)==7 && tabs[5]==RECORD_GEAR && tabs[6]==RECORD_JUMP);
    backup();
    open_pc(RECORD_GEAR);
    phone(GEAR_MOM,"kiddo",2);pc_step(1);
    phone(GEAR_IVY,a.name,2);pc_step(1);
    phone(GEAR_AGENT,north_code(&a),3);pc_step(1);
    phone(GEAR_YELLOW,"Trovitopolis",3);pc_step(1);
    CHECK(!r->row && !gear_contact(&a,GEAR_FAITH));
    end_pc();

    coast(ALTERING_CAVE);open_pc(RECORD_GEAR);ok();
    CHECK(r->action==GEAR_OFFLINE && g.sfx==SFX_NO_SIGNAL);
    ok();CHECK(!r->action);
    end_pc();
    coast(VALENCIA);g.nearby=30;ok();
    CHECK(s->room==ROOM_HOME_1F);
    open_pc(RECORD_GEAR);
    phone(GEAR_MOM,"talk to that person",1);end_pc();

    coast(VALENCIA);g.nearby=32;ok();
    CHECK(s->room==ROOM_IVY_HOUSE);
    talk(1,3,0,-1);answer(1);CHECK(s->line==LINE_FAITH);
    answer(1);CHECK(!gear_contact(&a,GEAR_FAITH));
    talk(1,3,0,-1);answer(0);CHECK(g.sfx==SFX_REGISTER_PHONE_NUMBER);
    read_to_prompt();SAW(FaithOfferNumberText);SAW(FaithRegisteredNumberText);
    CHECK(s->line==LINE_FAITH && gear_contact(&a,GEAR_FAITH));answer(1);
    ok();CHECK(s->line==LINE_FAITH);answer(1);
    backup();open_pc(RECORD_GEAR);pc_step(-1);
    CHECK(r->row==GEAR_FAITH);
    int now=island_seconds(&g.clock),day=g.clock.weekday;
    for(int j=0;j<3;j++) {
        ok();ok();CHECK(r->action==GEAR_TALK);
        if(!j)pc_step(1);
        ok();ok();
        if(!j) {CHECK(r->action==GEAR_IDLE);continue;}
        CHECK(r->action==GEAR_CLOCK && !g.clock.editing);
        pc_step(-1);PRESS(.right=1);idle();pc_step(-1);PRESS(.right=1);idle();pc_step(-1);
        CHECK(r->number==13*3600+60 && r->source==(day+1)%7);
        CHECK(island_seconds(&g.clock)==now && g.clock.weekday==day);
        if(j==1)PRESS(.cancel=true);else ok();
        CHECK(!g.clock.editing && r->action==GEAR_IDLE);
        CHECK(island_seconds(&g.clock)==(j==1?now:13*3600+60));
        CHECK(g.clock.weekday==(j==1?day:(day+1)%7));
    }
    end_pc();backup();
    CHECK(island_seconds(&g.clock)==13*3600+60 && g.clock.weekday==(day+1)%7);
}
// Check the material shortcut against the full texture function. A skipped
// scale page would otherwise be hard to notice until the fish turns.
static void fish_colors(void) {
    static const uint8_t width[]={32,32,32,32,16,4,16,16,16,16,16,16,16,32,16,16};
    static const uint8_t height[]={32,32,64,32,32,4,16,32,32,32,32,16,32,32,16,32};
    static uint16_t sample[32][16][8][8];
    uint16_t orange=pigment(27,9,3);
    for(int mat=0;mat<16;mat++) {
        bool changed=false;
        for(int i=0;i<32;i++)for(int y=0;y<8;y++)for(int x=0;x<8;x++) {
            int u=x*width[mat]/8,v=y*height[mat]/8;
            uint16_t c=jump_texel(orange,mat,u,v,i,false);
            sample[i][mat][y][x]=c;
            changed|=c!=orange;
            CHECK((c&1) && (i || c==orange));
            CHECK(jump_texel(orange-1,mat,u,v,i,false)==orange-1);
            if(!jump_patch(mat))CHECK(jump_texel(orange,mat,u,v,i,true)==orange);
        }
        CHECK(changed==jump_patch(mat));
        // Every compressed mask must match the procedural formula, with
        // both palettes. Guard the pixels on either side of each page.
        int w=width[mat],h=height[mat];
        static uint16_t page[2048+2],expected[2048+2];
        CHECK(w*h<=2048);
        for(int form=0;form<32;form++)for(int shiny=0;shiny<=1;shiny++) {
            for(int i=0;i<w*h;i++) {
                uint16_t c=pigment(7+i%25,shiny?25:2,i%7);
                if(i%43==0)c=0;
                else if(i%29==0)c=0xffff;
                page[1+i]=c;
                expected[1+i]=jump_texel(c,mat,i%w,i/w,form,shiny);
            }
            expected[0]=expected[1+w*h]=page[0]=page[1+w*h]=0x7123;
            jump_paint(page+1,mat,w,h,form,shiny);
            CHECK(!memcmp(page,expected,(2+w*h)*sizeof(*page)));
        }
    }
    for(int i=0;i<32;i++)for(int j=0;j<i;j++)
        CHECK(memcmp(sample[i],sample[j],sizeof(sample[i])));
    // The orange mask has a white body. The black mask has a slate
    // body. In the Calico Or/Gold source the spots are the gold part.
    CHECK(jump_texel(orange,0,16,8,25,false)==orange);
    CHECK(jump_texel(orange,11,4,6,25,false)==pigment(30,30,31));
    CHECK(jump_texel(orange,0,16,8,27,false)==pigment(5,5,8));
    CHECK(jump_texel(orange,11,4,6,27,false)==pigment(14,16,19));
    CHECK(jump_texel(orange,0,16,8,5,false)==pigment(29,25,6));
    CHECK(jump_texel(orange,0,0,0,5,false)==orange);
    CHECK(pinkan_texel(orange,false)!=pinkan_texel(orange,true));
    for(int i=0;i<65536;i++) {
        uint16_t p=pinkan_texel(i,false),q=pinkan_texel(i,true);
        if(i&1)CHECK((p&1) && (q&1));
        else CHECK(p==i && q==i);
    }
}
int main(void) {
    fish_colors();
    memset(cartridge,0xff,sizeof(cartridge));
    radio_story();
    remaining_trainers();
    tutors();
    millsweet();
    fishing();
    fish_battle();
    northern_records();
    adventure_free(&a);
    printf("Northern campaign passed %d battles in %d frames.\n",battles,frames);
    return 0;
}
