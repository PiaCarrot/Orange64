// Exercise the same object lookup, choices and story reader as the controller.
// Position the hero at a legal approach tile between the separate conversations.
#include "adventure.h"
#include "island_text.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {uint8_t room,x,z,id,role,dir,periods;} Resident;
typedef struct {uint8_t room,x,z,id;} Furnishing;
#include "residents.inc"
#define COUNT(a) (sizeof(a)/sizeof(*(a)))

static Adventure a;
static Game g;
static Story *const s=&a.story;
static unsigned presses,pages,encounters;
static int hour;
static bool started;

static void clock_at(int h) {
    hour=h;
    g.clock=(IslandClock){.source=h*3600,.preview=-2};
}
static void fresh(void) {
    if (started) adventure_free(&a);
    started=true;
    start_game(&g);
    adventure_init(&a,&g,0x1633);
    adventure_quick(&a,&g);
    clock_at(12);
    assert(a.mode==PLAY_FIELD && party_count(&a.party)==1 && a.starter);
}
static void fail_at(const char *expected,unsigned line) {
    fprintf(stderr,"island_tasks.c:%u expected %s, area %d room %d obj %u bg %d, "
            "hour %d, line %u action %u, ask %u, flags %08x: %s\n",line,expected,
            g.area,s->room,s->object,s->background,hour,s->talk_line,s->script,s->ask,
            (unsigned)a.islands.flags,s->text);
    assert(0);
}
#define REQUIRE(e) do {if (!(e)) fail_at(#e,__LINE__);} while (0)
#define EXPECT(id) REQUIRE(s->line==LINE_COUNT && s->talk_line==ISLE_##id)
#define HAS(flag) ((a.islands.flags & (flag))!=0)
#define Q(id) bag_quantity(&a.bag,(id))

static void key(MenuInput m) {
    Controls c={.action=m.ok,.cancel=m.back,.start=m.start};
    if (a.mode==PLAY_ROOM) story_update(&a,&g,c,m,1.f/30);
    else {
        REQUIRE(a.mode==PLAY_FIELD);
        REQUIRE(story_field(&a,&g,c,m,1.f/30));
    }
    presses++;
    if (s->line) {
        REQUIRE(s->line==LINE_COUNT || s->line==LINE_NICKNAME);
        REQUIRE(strcmp(s->text,"There's nothing else here."));
        for (int i=0;i<2;i++) REQUIRE(story_width(s->page[i])<=STORY_WIDTH);
    }
}
static void advance(void) {key((MenuInput){.ok=true});}
static void last_page(void) {
    REQUIRE(s->line==LINE_COUNT || s->line==LINE_NICKNAME);
    unsigned n=0;
    while (s->text[s->offset]) {REQUIRE(++n<60);advance();pages++;}
}
static void answer_line(void) {
    last_page();
    REQUIRE(!s->ask);
    advance();
}
static void finish(void) {
    unsigned n=0;
    while(s->line) {REQUIRE(++n<18);answer_line();}
    REQUIRE(!s->ask);
}
static void choose(int index) {
    last_page();
    REQUIRE(s->ask==ASK_ISLAND || s->ask==ASK_YES);
    int count=s->ask==ASK_YES?2:s->options;
    REQUIRE(index>=0 && index<count && s->choice==0);
    for (int i=0;i<index;i++) key((MenuInput){.y=1});
    REQUIRE(s->choice==index);
    advance();
}
static void back(void) {
    last_page();
    REQUIRE(s->ask==ASK_ISLAND || s->ask==ASK_YES);
    key((MenuInput){.back=true});
}
static int option_for(unsigned item) {
    REQUIRE(s->ask==ASK_ISLAND);
    for (int i=0;i<s->options;i++) if (s->values[i]==item) return i;
    return -1;
}
static bool occupied(int r,int x,int z) {
    for (unsigned i=0;i<COUNT(residents);i++) {
        const Resident *p=residents+i;
        if (p->room!=r || p->x!=x || p->z!=z) continue;
        if (s->props&(1<<p->id)) return true;
        for (unsigned j=0;j<COUNT(s->source);j++) if(s->source[j]==p->id) return true;
    }
    return false;
}
static bool approach(int r,int x,int z,int dir) {
    // South of the object, then north, west and east. The second
    // distance is for the gates and other attendants behind counters.
    static const int dx[]={0,0,-1,1},dz[]={1,-1,0,0};
    for (int dist=1;dist<=2;dist++) for (int k=0;k<4;k++) {
        if (dir>=0 && k!=dir) continue;
        if (dist==2 && (indoor_walkable(r,x+dx[k],z+dz[k]) || occupied(r,x+dx[k],z+dz[k]))) continue;
        int ix=x+dist*dx[k],iz=z+dist*dz[k];
        if (!indoor_walkable(r,ix,iz) || occupied(r,ix,iz)) continue;
        s->hero.x=ix;
        s->hero.z=iz;
        s->hero.dir=atan2f(-dx[k],-dz[k]);
        if (story_target(&a)) return true;
    }
    return false;
}
static bool room_target(int r,int index,bool bg,int direction) {
    REQUIRE(!s->line && !s->ask);
    a.mode=PLAY_ROOM;
    *s=(Story){.room=r};
    island_restore(&a,&g);
    if (bg) {
        for (unsigned i=0;i<COUNT(furnishings);i++) {
            const Furnishing *p=furnishings+i;
            if (p->room==r && p->id==index) return approach(r,p->x,p->z,direction);
        }
    } else {
        for (unsigned i=0;i<COUNT(residents);i++) {
            const Resident *p=residents+i;
            if (p->room==r && p->id==index && occupied(r,p->x,p->z))
                return approach(r,p->x,p->z,direction);
        }
    }
    return false;
}
static void indoors(int room,int index,bool bg,int direction) {
    if (!room_target(room,index,bg,direction)) {
        fprintf(stderr,"Cannot approach room %d, %s %d\n",room,bg?"background":"resident",index);
        REQUIRE(false);
    }
    advance();
    REQUIRE(s->object==index && s->background==bg);
    encounters++;
}
static void talk(int room,int index) {indoors(room,index,false,-1);}
static void outdoor(int area,int kind,int index) {
    REQUIRE(!s->line && !s->ask);
    a.mode=PLAY_FIELD;
    *s=(Story){.room=ROOM_OUTSIDE};
    field_arrive(&g,area);
    island_restore(&a,&g);
    int n=shore_find(area,kind,index);
    REQUIRE(n>=0 && !shore_hidden(&g,n));
    g.x=spot_x(&spots[n]); g.z=spot_z(&spots[n])+1.4f;
    g.dir=g.facing=3.14159265f;
    g.nearby=n;
    advance();
    encounters++;
}
static void fill(uint16_t item) {
    unsigned n=0;
    while (bag_add(&a.bag,item,1)) assert(++n<30000);
    assert(n);
}
static void roll(unsigned bound,unsigned target) {
    // Select a reproducible input seed for the actual story RNG.
    for(uint32_t t=1;t<100000;t++) {
        uint32_t v=t*1664525u+1013904223u;
        if ((((uint64_t)v*bound)>>32)==target) {a.seed=t;return;}
    }
    assert(0);
}

static void stash_path(bool granddaughter) {
    fresh();
    assert(bag_add(&a.bag,BAG_SECRET_STASH,1));
    clock_at(5);
    talk(ROOM_TANGELO_WEST_HOUSE,2);
    EXPECT(TangeloWestHouseCooltrainerFText);
    finish();
    indoors(ROOM_TANGELO_WEST_HOUSE,1,false,2);
    EXPECT(TangeloWestHouseOldmanText4);
    finish();
    talk(ROOM_TANGELO_WEST_HOUSE,1);
    EXPECT(TangeloWestHouseOldmanText);
    answer_line();
    EXPECT(TangeloWestHouseOldmanText2);
    answer_line();
    EXPECT(TangeloWestHouseOldmanText3);
    finish();
    assert(!HAS(IS_STASH_BEGUN));
    clock_at(10);
    REQUIRE(!room_target(ROOM_TANGELO_WEST_HOUSE,2,false,-1));
    talk(ROOM_TANGELO_WEST_HOUSE,3);
    EXPECT(TangeloWestHouseLedgerText);
    finish();
    talk(ROOM_TANGELO_WEST_HOUSE,1);
    EXPECT(TangeloWestHouseSidequestText);
    finish();
    REQUIRE(HAS(IS_STASH_BEGUN) && Q(BAG_SECRET_STASH)==1 && !Q(BAG_NUGGET));
    clock_at(17);
    talk(ROOM_TANGELO_WEST_HOUSE,1);
    EXPECT(TangeloWestHouseSidequestText6);
    finish();
    talk(ROOM_TANGELO_WEST_HOUSE,2);
    EXPECT(TangeloWestHouseSidequestText7);
    back();
    REQUIRE(!s->line && Q(BAG_SECRET_STASH)==1);
    clock_at(granddaughter?20:16);
    fill(BAG_NUGGET);
    int full=Q(BAG_NUGGET);
    for (int attempt=0;attempt<2;attempt++) {
        talk(ROOM_TANGELO_WEST_HOUSE,granddaughter?2:1);
        if (granddaughter) {
            EXPECT(TangeloWestHouseSidequestText7);
            choose(0);
            EXPECT(TangeloWestHouseSidequestText8);
        } else {
            EXPECT(TangeloWestHouseSidequestText3);
            answer_line();
            EXPECT(TangeloWestHouseSidequestText4);
            REQUIRE(g.sfx==SFX_POISON);
        }
        answer_line();
        if (!attempt) {
            EXPECT(TangeloWestHouseNoRoom);
            REQUIRE(!HAS(IS_ELDER|IS_GRANDDAUGHTER) && Q(BAG_SECRET_STASH)==1 && Q(BAG_NUGGET)==full);
            assert(bag_remove(&a.bag,BAG_NUGGET,1));
        } else {
            EXPECT(ReceivedItemText);
            REQUIRE(!Q(BAG_SECRET_STASH) && Q(BAG_NUGGET)==full);
            REQUIRE(HAS(IS_ELDER)!=granddaughter && HAS(IS_GRANDDAUGHTER)==granddaughter);
        }
        finish();
    }
    clock_at(22);
    talk(ROOM_TANGELO_WEST_HOUSE,1);
    REQUIRE(s->talk_line==(granddaughter?ISLE_TangeloWestHouseSidequestText10:ISLE_TangeloWestHouseSidequestText5));
    finish();
    talk(ROOM_TANGELO_WEST_HOUSE,2);
    REQUIRE(s->talk_line==(granddaughter?ISLE_TangeloWestHouseSidequestText9:ISLE_TangeloWestHouseSidequestText11));
    finish();
    assert(Q(BAG_NUGGET)==full);
}

static void rod_and_shops(void) {
    fresh();
    int room=ROOM_MIKAN_HOUSE;
    talk(room,1);
    EXPECT(MikanFishingPoleCrafterText1);
    finish();
    REQUIRE(HAS(IS_PAT));
    talk(room,1);
    EXPECT(MikanFishingPoleCrafterText3);
    finish();
    outdoor(MIKAN,LOCAL,8);
    EXPECT(MikanGrannyText);
    finish();
    assert(bag_add(&a.bag,BAG_TINY_BAMBOO,2));
    talk(room,1);
    EXPECT(MikanFishingPoleCrafterText4);
    back();
    REQUIRE(!HAS(IS_BAMBOO) && Q(BAG_TINY_BAMBOO)==2);
    talk(room,1);
    choose(0);
    EXPECT(MikanFishingPoleCrafterText5);
    answer_line();
    EXPECT(MikanFishingPoleCrafterText6);
    finish();
    REQUIRE(HAS(IS_BAMBOO) && Q(BAG_TINY_BAMBOO)==1);
    talk(room,1);
    EXPECT(MikanFishingPoleCrafterText7);
    finish();
    for (int farm=0;farm<2;farm++) {
        unsigned price=farm?800:500;
        uint16_t item=farm?BAG_MOOMOO_MILK:BAG_SPIDER_SILK;
        for (int option=0;option<4;option++) {
            a.rewards.money=option==1?price-1:price;
            if (option==2) fill(item);
            if (option==3) assert(bag_remove(&a.bag,item,Q(item)));
            unsigned funds=a.rewards.money;
            int quantity=Q(item);
            if (farm) talk(ROOM_RANCH_BARN,4);
            else outdoor(MIKAN,LOCAL,8);
            REQUIRE(s->talk_line==(farm?ISLE_MikanRanchMooMooSellerText:ISLE_MikanGrannyText3));
            choose(option==0);
            if (option==0) REQUIRE(s->talk_line==(farm?ISLE_MikanRanchMooMooSellerRefusedText:ISLE_MikanGrannyRefusedText));
            if (option==1) REQUIRE(s->talk_line==(farm?ISLE_MikanRanchMooMooSellerNotEnoughMoneyText:ISLE_MikanGrannyNotEnoughMoneyText));
            if (option==2) REQUIRE(s->talk_line==(farm?ISLE_MikanRanchMooMooSellerNoRoomText:ISLE_MikanGrannyNoRoomText));
            if (option==3) {
                REQUIRE(s->talk_line==(farm?ISLE_MikanRanchMooMooSellerThankYouText:ISLE_MikanGrannyThankYouText));
                REQUIRE(g.sfx==SFX_TRANSACTION && !a.rewards.money && Q(item)==1);
            } else REQUIRE(a.rewards.money==funds && Q(item)==quantity);
            finish();
        }
    }
    talk(room,1);
    EXPECT(MikanFishingPoleCrafterText8);
    back();
    REQUIRE(!HAS(IS_ROD) && Q(BAG_SPIDER_SILK)==1);
    talk(room,1);
    choose(0);
    EXPECT(MikanFishingPoleCrafterText9);
    answer_line();
    EXPECT(ReceivedItemText);
    answer_line();
    EXPECT(MikanFishingPoleCrafterText10);
    finish();
    REQUIRE(HAS(IS_ROD) && !Q(BAG_SPIDER_SILK) && Q(BAG_BAMBOO_ROD)==1);
    talk(room,1);
    EXPECT(MikanFishingPoleCrafterText2);
    finish();
    outdoor(MIKAN,LOCAL,8);
    EXPECT(MikanGrannyText2);
    finish();
}

static void ball_guy(int h,bool day) {
    fresh();
    clock_at(h);
    int wanted=day?BAG_HEAL_BALL:BAG_DUSK_BALL;
    int other=day?BAG_DUSK_BALL:BAG_HEAL_BALL;
    fill(wanted);
    outdoor(TANGELO,LOCAL,12);
    REQUIRE(s->talk_line==(day?ISLE_TangeloBallGuyDayText:ISLE_TangeloBallGuyNightText));
    answer_line();
    EXPECT(TangeloPokeballGuyNoRoom);
    finish();
    REQUIRE(!HAS(IS_BALL_GUY));
    assert(bag_remove(&a.bag,wanted,Q(wanted)));
    outdoor(TANGELO,LOCAL,12);
    answer_line();
    EXPECT(ReceivedItemText);
    answer_line();
    EXPECT(TangeloBallGuyAlreadyGotText);
    finish();
    REQUIRE(HAS(IS_BALL_GUY) && Q(wanted)==1 && Q(other)==0);
    clock_at(day?22:6);
    outdoor(TANGELO,LOCAL,12);
    EXPECT(TangeloBallGuyAlreadyGotText);
    finish();
    REQUIRE(Q(wanted)==1 && !Q(other));
}

static void hidden_and_gates(void) {
    static const struct {int room,index,item;unsigned flag;} hidden[]={
        {ROOM_TANGELO_MART,1,BAG_PREMIER_BALL,IS_PREMIER},
        {ROOM_RANCH_BARN,1,BAG_REVIVE,IS_REVIVE},
        {ROOM_ROUTE_51_GATE,3,BAG_NET_BALL,IS_NET},
    };
    for (unsigned i=0;i<COUNT(hidden);i++) {
        fresh();
        int item=hidden[i].item,room=hidden[i].room,index=hidden[i].index;
        fill(item);
        int full=Q(item);
        indoors(room,index,true,-1);
        REQUIRE(!HAS(hidden[i].flag) && Q(item)==full);
        finish();
        assert(bag_remove(&a.bag,item,2));
        indoors(room,index,true,-1);
        EXPECT(ReceivedItemText);
        REQUIRE(HAS(hidden[i].flag) && Q(item)==full-1);
        finish();
        // A shelf may still be interactive, but the hidden item is gone.
        if (room_target(room,index,true,-1)) {advance();finish();}
        REQUIRE(Q(item)==full-1);
    }
    static const int gates[]={ROOM_ROUTE_51_GATE_2F,ROOM_ROUTE_52_GATE_2F,ROOM_ROUTE_53_GATE_2F};
    static const int views[]={ISLE_TangeloJungleRoute51Gate2FBinocularsDayText,
        ISLE_TangeloJungleRoute52Gate2FBinocularsDayText,ISLE_MikanIslandRoute53Gate2FBinocularsDayText};
    static const int hours[]={5,12,18,22},offsets[]={0,0,1,2};
    fresh();
    for (unsigned i=0;i<COUNT(gates);i++) {
        field_arrive(&g,(int[]){ROUTE51,ROUTE52,MIKAN}[i]);
        for (unsigned k=0;k<COUNT(hours);k++) {
            clock_at(hours[k]);
            indoors(gates[i],1+(k%2),true,0);
            REQUIRE(s->talk_line==views[i]+offsets[k]);
            int remote=i==0?ROUTE52:i==1 && k==3?MIKAN:THICKET;
            REQUIRE(story_lookout(s)==remote);
            // Looking ahead must not reveal a fast travel destination
            // or leave collision, signposts or doors in the distant bank.
            static uint8_t before[HEIGHT][WIDTH];
            for(int z=0;z<HEIGHT;z++)for(int x=0;x<WIDTH;x++)before[z][x]=tile(x,z);
            const Spot *home=spots;
            Game live=g,view=g;
            field_arrive(&view,remote);
            REQUIRE(field_district==shores[remote].district);
            finish();
            REQUIRE(home==spots && field_district==g.district);
            REQUIRE(live.district==g.district && live.area==g.area && !memcmp(&live.visited,&g.visited,sizeof(g.visited)));
            REQUIRE(live.taken==g.taken && !memcmp(live.stored,g.stored,sizeof(g.stored)));
            REQUIRE(live.x==g.x && live.z==g.z);
            for(int z=0;z<HEIGHT;z++)for(int x=0;x<WIDTH;x++)REQUIRE(before[z][x]==tile(x,z));
            REQUIRE(!story_lookout(s));
        }
        indoors(gates[i],1,true,2);
        REQUIRE(s->talk_line==views[i]+3 && !story_lookout(s));
        finish();
    }
}

static void aria(void) {
    int room=ROOM_ARIAS_HOUSE;
    fresh();
    talk(room,1);
    EXPECT(AriaTooBusyText);
    finish();
    a.islands.flags|=IS_CISSY;
    talk(room,1);
    EXPECT(AriaWantsToGossipText);
    back();
    EXPECT(AriaGossipRefusedText);
    finish();
    REQUIRE(!HAS(IS_LUNA));
    static const int theme[]={ISLE_Gossip1Text,ISLE_Gossip1Text,ISLE_Gossip2Text,
        ISLE_Gossip2Text,ISLE_Gossip3Text,ISLE_Gossip3Text,ISLE_Gossip4Text,
        ISLE_Gossip4Text,ISLE_Gossip5Text,ISLE_Gossip2Text};
    static const int prize[]={0,0,0,0,BAG_STARDUST,BAG_STARDUST,BAG_STAR_PIECE,
        BAG_STAR_PIECE,BAG_GLITTER_MAIL,BAG_MOON_STONE,0,0};
    for (unsigned i=0;i<COUNT(prize);i++) {
        talk(room,1);
        EXPECT(AriaWantsToGossipText);
        choose(0);
        EXPECT(AriaLetsGossipText);
        roll(10,i%10);
        answer_line();
        REQUIRE(s->talk_line==theme[i%10]);
        if (s->talk_line==ISLE_Gossip2Text) {
            answer_line();
            EXPECT(Gossip2Text_Part2);
            answer_line();
            EXPECT(LunaText);
            REQUIRE(g.cry==BD_CLEFAIRY);
            answer_line();
            EXPECT(Gossip2Text2);
        }
        finish();
        REQUIRE(HAS(IS_LUNA));
        talk(room,2);
        EXPECT(LunaText);
        REQUIRE(g.cry==BD_CLEFAIRY);
        roll(12,i);
        Bag previous=a.bag;
        answer_line();
        if (prize[i]) {
            EXPECT(ReceivedItemText);
            assert(bag_add(&previous,prize[i],1));
        } else REQUIRE(!s->line);
        finish();
        REQUIRE(!HAS(IS_LUNA) && !memcmp(&a.bag,&previous,sizeof(previous)));
        talk(room,2);
        EXPECT(LunaText);
        finish();
        REQUIRE(!memcmp(&a.bag,&previous,sizeof(previous)));
    }
    fill(BAG_MOON_STONE);
    a.islands.flags|=IS_LUNA;
    talk(room,2);
    roll(12,9);
    answer_line();
    EXPECT(LunaNoRoomText);
    finish();
    REQUIRE(!HAS(IS_LUNA));
}

static void gift_name(int species,bool type) {
    REQUIRE(s->line==LINE_NICKNAME && s->ask==ASK_YES && strstr(s->text,bd_species(species)->name));
    REQUIRE(!dex_known(&a.book,species,true));
    choose(0);
    REQUIRE(s->ask==ASK_KEYBOARD && s->naming);
    if(type) {
        advance();advance();key((MenuInput){.start=true});
    } else {
        key((MenuInput){.back=true});
        REQUIRE(s->ask==ASK_YES);
        back();
    }
    REQUIRE(!s->naming);
}
static void gifts(void) {
    static const int rooms[]={ROOM_TANGELO_SOUTH_HOUSE,ROOM_JUNGLE_HOUSE,ROOM_THICKET_HOUSE};
    static const int mons[]={BD_CYNDAQUIL,BD_TOTODILE,BD_CHIKORITA};
    static const unsigned flags[]={IS_CYND,IS_TOTO,IS_CHIK};
    static const int first[]={ISLE_TangeloGentlemanText2,ISLE_TotodileTangeloText2,ISLE_ChikoritaMikanText2};
    static const int offer[]={ISLE_CyndaquilGiftText1,ISLE_TotodileGiftText1,ISLE_ChikoritaGiftText1};
    static const int got[]={ISLE_ReceivedCyndaquilText,ISLE_ReceivedTotodileText,ISLE_ReceivedChikoritaText};
    fresh();
    PartyMon starter=*party_peek(&a.party,0);
    for (int i=0;i<3;i++) {
        int r=rooms[i];
        a.menu.skip_nicknames=i==2;
        talk(r,2);
        REQUIRE(s->talk_line==first[i] && !s->ask && !HAS(flags[i]));
        finish();
        talk(r,1);
        REQUIRE(s->talk_line==offer[i] && HAS(flags[i]));
        finish();
        talk(r,2);
        REQUIRE(g.cry==mons[i]);
        back();
        REQUIRE(!s->line && party_count(&a.party)==1+i && !(a.island_gifts&(1<<i)));
        talk(r,2);
        choose(0);
        if(i!=2)gift_name(mons[i],i==0);
        REQUIRE(s->talk_line==got[i]);
        finish();
        REQUIRE(party_count(&a.party)==2+i && a.island_gifts==(2<<i)-1);
        const PartyMon *m=party_peek(&a.party,i+1);
        char name[PARTY_NAME_SIZE];
        party_name(m,name);
        REQUIRE(!strcmp(name,i==0?"Aa":bd_species(mons[i])->name));
        REQUIRE(!memcmp(&starter,party_peek(&a.party,0),sizeof(starter)));
        BattleMon got_mon;
        party_read(m,&got_mon);
        REQUIRE(got_mon.species==mons[i] && got_mon.level==5 && got_mon.item==BAG_ORAN_BERRY);
        REQUIRE(dex_known(&a.book,mons[i],true));
        REQUIRE(!room_target(r,2,false,-1));
        talk(r,1);
        REQUIRE(s->talk_line==offer[i]+1);
        finish();
    }
    fresh();
    const PartyMon *lead=party_peek(&a.party,0);
    while (party_count(&a.party)<PARTY_CAPACITY) assert(party_add(&a.party,lead));
    for (int i=0;i<BOX_COUNT*BOX_CAPACITY;i++) assert(boxes_store(&a.boxes,lead));
    talk(rooms[0],1);
    finish();
    talk(rooms[0],2);
    choose(0);
    EXPECT(CyndaquilPartyFullText);
    finish();
    REQUIRE(!a.island_gifts && !dex_known(&a.book,BD_CYNDAQUIL,true));
    boxes_free(&a.boxes);boxes_init(&a.boxes);
    talk(rooms[0],2);
    choose(0);
    gift_name(BD_CYNDAQUIL,true);
    EXPECT(ReceivedCyndaquilText);
    REQUIRE(strstr(s->text,"PC"));
    finish();
    REQUIRE(a.island_gifts==1 && boxes_count(&a.boxes,0)==1 && boxes_species(&a.boxes,0,0)==BD_CYNDAQUIL);
    PartyMon stored;
    char name[PARTY_NAME_SIZE];
    REQUIRE(boxes_get(&a.boxes,0,0,&stored));
    party_name(&stored,name);
    REQUIRE(!strcmp(name,"Aa"));
    REQUIRE(party_count(&a.party)==PARTY_CAPACITY && dex_known(&a.book,BD_CYNDAQUIL,true));
}

static void choose_trade(int slot) {
    talk(ROOM_ROUTE_53_GATE_2F,1);
    EXPECT(CharlieTradeIntroText);
    choose(0);
    REQUIRE(s->options==party_count(&a.party)+1);
    if (slot<0) back();
    else choose(option_for(slot+1));
}
static void charlie(bool charm) {
    fresh();
    int room=ROOM_ROUTE_53_GATE_2F;
    talk(room,1);
    EXPECT(CharlieTradeIntroText);
    back();
    EXPECT(CharlieTradeCancelText);
    finish();
    choose_trade(-1);
    EXPECT(CharlieTradeCancelText);
    finish();
    choose_trade(0);
    EXPECT(CharlieTradeWrongText);
    finish();
    PartyMon candidate;
    assert(party_generate(&candidate,BD_NINCADA,17,0x867));
    assert(party_add(&a.party,&candidate));
    PartyMon *offer=party_at(&a.party,1);
    offer->bytes[PM_FORM]|=PARTY_EGG;
    party_reconcile(&a.party);
    choose_trade(1);
    EXPECT(CharlieTradeWrongText);
    finish();
    REQUIRE(party_is_egg(offer));
    offer->bytes[PM_FORM]&=~PARTY_EGG;
    party_reconcile(&a.party);
    party_set_item(offer,BAG_SURF_MAIL);
    PartyMon held=*offer;
    choose_trade(1);
    EXPECT(CharlieTradeWrongText);
    finish();
    REQUIRE(!HAS(IS_CHARLIE) && !memcmp(offer,&held,sizeof(held)) && !Q(BAG_SURF_MAIL));
    party_set_item(offer,BAG_ORAN_BERRY);
    held=*offer;
    fill(BAG_ORAN_BERRY);
    int full=Q(BAG_ORAN_BERRY);
    choose_trade(1);
    EXPECT(CantCarryItemText);
    finish();
    REQUIRE(!HAS(IS_CHARLIE) && !memcmp(offer,&held,sizeof(held)) && Q(BAG_ORAN_BERRY)==full);
    assert(!dex_known(&a.book,BD_VOLTORB,true));
    assert(bag_remove(&a.bag,BAG_ORAN_BERRY,1));
    while (party_count(&a.party)<PARTY_CAPACITY) assert(party_add(&a.party,&candidate));
    if (charm) assert(bag_add(&a.bag,BAG_SHINY_CHARM,1));
    Party previous=a.party;
    // Make the second draw land between the normal and charm thresholds.
    for (a.seed=1;a.seed<100000;a.seed++) {
        uint32_t v=a.seed*1664525u+1013904223u;
        v=(v*1664525u+1013904223u)>>16;
        if (v>=BD_SHINY_NUMERATOR && v<3*BD_SHINY_NUMERATOR) break;
    }
    assert(a.seed<100000);
    choose_trade(1);
    EXPECT(CharlieTradeCompleteText);
    REQUIRE(HAS(IS_CHARLIE) && Q(BAG_ORAN_BERRY)==full && g.cry==BD_VOLTORB);
    finish();
    REQUIRE(dex_known(&a.book,BD_VOLTORB,true));
    REQUIRE(party_count(&a.party)==PARTY_CAPACITY && party_species(offer)==BD_VOLTORB);
    REQUIRE(offer->bytes[PM_ID]*256u+offer->bytes[PM_ID+1]==42464);
    REQUIRE(offer->bytes[PM_LOCATION]==0xfe && offer->bytes[PM_CAUGHT_LEVEL]==17);
    REQUIRE(party_ball(offer)==BAG_GREAT_BALL && !(offer->bytes[PM_CAUGHT_BALL]&0xc0));
    REQUIRE(party_shiny(offer)==charm && offer->bytes[PM_HAPPINESS]==BD_BASE_HAPPINESS);
    for (int i=0;i<PARTY_CAPACITY;i++) if (i!=1)
        REQUIRE(!memcmp(party_peek(&previous,i),party_peek(&a.party,i),sizeof(PartyMon)));
    BattleMon mon;
    party_read(offer,&mon);
    REQUIRE(mon.level==17 && mon.item==BAG_MAGNET && mon.hp==mon.max_hp);
    static const uint16_t moves[]={BD_TACKLE,BD_CHARGE,BD_THUNDERSHOCK,BD_SCREECH};
    for (int i=0;i<4;i++) REQUIRE(mon.move[i]==moves[i] && mon.pp[i]==bd_move(moves[i])->pp);
    talk(room,1);
    EXPECT(CharlieTradeAfterText);
    finish();
}
static void charity(void) {
    fresh();
    int room=ROOM_ROUTE_53_GATE;
    talk(room,4);
    EXPECT(PokeScanTextIntroduction);
    answer_line();
    EXPECT(PokeScanTextNeedMore);
    REQUIRE(strstr(s->text,"19"));
    finish();
    for (int id=1;a.book.caught_count<19;id++) dex_see(&a.book,id,true);
    assert(a.book.caught_count==19);
    dex_see(&a.book,BD_CLODSIRE,false);
    talk(room,4);
    answer_line();
    EXPECT(PokeScanTextNeedMore);
    REQUIRE(!strcmp(s->extra,"1") && !HAS(IS_SCAN));
    finish();
    dex_see(&a.book,BD_CLODSIRE,true);
    talk(room,4);
    answer_line();
    EXPECT(PokeScanTextReward);
    answer_line();
    EXPECT(ReceivedItemText);
    answer_line();
    EXPECT(PokeScanTextInstructions);
    finish();
    REQUIRE(Q(BAG_POKESCAN)==1 && HAS(IS_SCAN));
    REQUIRE(!room_target(room,4,false,-1));

    // A distinct regional form earns the twentieth credit. Battle-only
    // transformations of an already registered species do not.
    fresh();
    for(int id=1;id<=19;id++)dex_see(&a.book,id,true);
    dex_see(&a.book,BD_CHARIZARD_MEGA_Y,true);
    REQUIRE(dex_registered_count(&a.book)==19);
    dex_see(&a.book,BD_CATERPIE_VALENCIA,true);
    REQUIRE(a.book.caught_count==19 && dex_registered_count(&a.book)==20);
    talk(room,4);
    answer_line();
    EXPECT(PokeScanTextReward);
    finish();
    REQUIRE(Q(BAG_POKESCAN)==1 && HAS(IS_SCAN));
}

static void pinkan_seller(void) {
    fresh();
    outdoor(TANGELO,LOCAL,11);
    REQUIRE(a.mart.active && mart_count(&a)==3);
    a.mart.active=false;
    assert(bag_add(&a.bag,BAG_PINKAN_BERRY,2));
    outdoor(TANGELO,LOCAL,11);
    EXPECT(BerrySellerGotPinkText);
    back();
    REQUIRE(!HAS(IS_PINKAN) && Q(BAG_PINKAN_BERRY)==2 && a.mart.active && mart_count(&a)==3);
    a.mart.active=false;
    outdoor(TANGELO,LOCAL,11);
    choose(0);
    EXPECT(BerrySellerGavePinkText);
    finish();
    REQUIRE(HAS(IS_PINKAN) && Q(BAG_PINKAN_BERRY)==1);
    outdoor(TANGELO,LOCAL,11);
    REQUIRE(a.mart.active && mart_count(&a)==4 && mart_item(&a,3)==BAG_PINKAN_BERRY);
}

static void feeder(void) {outdoor(ALTERING_CAVE,SIGN,1);}
static void grandkid(void) {
    talk(ROOM_BERRY_MASTER_HOUSE,3);
    EXPECT(MikanBerryGDMenuText);
    REQUIRE(s->ask==ASK_ISLAND && s->options==4);
}
static void color_lists(void) {
    choose(1);
    EXPECT(MikanBerryGDExplainText);
    answer_line();
    unsigned j=0;
    for (int c=0;c<5;c++) {
        EXPECT(MikanBerryGDColorsText);
        REQUIRE(s->options==6);
        choose(c);
        REQUIRE(s->offer==BAG_GRASSY_BLOCK+c);
        unsigned pages_read=0;
        for (;;) {
            REQUIRE(++pages_read<=5 && s->options<=7 && s->values[s->options-1]==0);
            bool next=false;
            for (int i=0;i<s->options-1;i++) {
                if (s->values[i]&0x8000) {
                    REQUIRE(i==s->options-2);
                    if (s->values[i]!=0x8000) {choose(i);next=true;}
                    break;
                }
                REQUIRE(j<COUNT(berry_colors));
                REQUIRE(s->values[i]==berry_colors[j].item && berry_colors[j].block==s->offer);
                REQUIRE(!strcmp(s->labels[i],bag_display_name(s->values[i])));
                j++;
            }
            if (!next) break;
        }
        back();
    }
    REQUIRE(j+1==COUNT(berry_colors) && berry_colors[j].item==BAG_ENIGMA_BERRY);
    EXPECT(MikanBerryGDColorsText);
    back();
    EXPECT(MikanBerryGDMenuText);
}
static void block_choice(int berry) {
    grandkid();
    choose(0);
    for (int i=0;;i++) {
        REQUIRE(i<20);
        EXPECT(MikanBerryGDWhatKindShouldIMakeText);
        REQUIRE(s->ask==ASK_ISLAND && option_for(BAG_RED_APRICORN)<0);
        int j=option_for(berry);
        if (j>=0) {choose(j);break;}
        int next=s->options-2;
        REQUIRE(next>=0 && s->values[next]>0x8000);
        choose(next);
    }
    EXPECT(MakePokeblockFromBerry_ConfirmText);
    REQUIRE(strstr(s->text,bag_display_name(berry)) && s->ask==ASK_YES);
}

static void block_recipes(void) {
    fresh();
    feeder();
    EXPECT(AlteringCaveStrangeDeviceText);
    finish();
    int r=ROOM_BERRY_MASTER_HOUSE;
    talk(r,1);
    EXPECT(MikanBerryMasterText);
    answer_line();
    EXPECT(ReceivedItemText);
    answer_line();
    EXPECT(MikanBerryMasterText2);
    finish();
    REQUIRE(Q(BAG_BERRY_LOG)==1);
    talk(r,1);
    EXPECT(MikanBerryMasterText2);
    finish();
    REQUIRE(Q(BAG_BERRY_LOG)==1);
    talk(r,2);
    EXPECT(MikanBerryMasterWifeText);
    finish();
    talk(r,3);
    EXPECT(MikanBerryGDIntroductionText);
    answer_line();
    EXPECT(MikanBerryGDMenuText);
    REQUIRE(HAS(IS_FEEDERS));
    choose(2);
    EXPECT(MikanBerryGDTalkText);
    answer_line();
    EXPECT(MikanBerryGDMenuText);
    color_lists();
    assert(bag_add(&a.bag,BAG_RED_APRICORN,1));
    choose(0);
    EXPECT(MakePokeblockFromBerry_NotBerryText);
    answer_line();
    EXPECT(MikanBerryGDMenuText);
    back();
    REQUIRE(!s->line && !a.islands.held_block && Q(BAG_RED_APRICORN)==1);
    feeder();
    EXPECT(AlteringCaveDontHaveBlockText);
    finish();
    // All 81 recipes, even late berries, fit alongside an Apricorn.
    for (unsigned j=0;j<COUNT(berry_colors);j++) assert(bag_add(&a.bag,berry_colors[j].item,1));
    grandkid();
    choose(0);
    REQUIRE(s->options==7 && option_for(BAG_RED_APRICORN)<0);
    back();
    EXPECT(MikanBerryGDMenuText);
    back();
    block_choice(BAG_ENIGMA_BERRY);
    back();
    EXPECT(MikanBerryGDMenuText);
    back();
    REQUIRE(Q(BAG_ENIGMA_BERRY)==1);
    for (int j=(int)COUNT(berry_colors)-1;j>=0;j--) {
        int berry=berry_colors[j].item,result=berry_colors[j].block;
        int before=Q(result);
        block_choice(berry);
        roll(5,1);
        uint32_t seed=a.seed;
        choose(0);
        EXPECT(MikanBerryGDBlockIsDoneText);
        REQUIRE(g.sfx==SFX_BERRY_FANFARE && a.islands.held_block==result && !Q(berry));
        REQUIRE((a.seed==seed)==(berry==BAG_ENIGMA_BERRY));
        answer_line();
        if (berry==BAG_ENIGMA_BERRY) {
            EXPECT(MikanBerryGDBurnedItText);
            answer_line();
        }
        EXPECT(ReceivedItemText);
        REQUIRE(!a.islands.held_block && Q(result)==before+1);
        answer_line();
        EXPECT(MikanBerryGDComeAgainText);
        finish();
    }
    REQUIRE(Q(BAG_RED_APRICORN)==1 && bag_count(&a.bag,BAG_BERRIES)==1);
    for (int i=0;i<6;i++) {
        int wanted=BAG_GRASSY_BLOCK+i,before=Q(wanted);
        REQUIRE(before>0);
        feeder();
        EXPECT(AlteringCaveFeederWantToPutInABlock);
        back();
        REQUIRE(!a.islands.cave_block);
        feeder();
        choose(0);
        EXPECT(AlteringCaveFeederWhatKindText);
        REQUIRE(s->options==7 && option_for(wanted)==i);
        back();
        REQUIRE(!a.islands.cave_block && Q(wanted)==before);
        feeder();
        choose(0);
        choose(i);
        EXPECT(AlteringCaveFeederPlacedBlockText);
        finish();
        REQUIRE(a.islands.cave_block==wanted && Q(wanted)==before-1);
        REQUIRE(g.feeder==1+wanted-BAG_GRASSY_BLOCK);
        feeder();
        EXPECT(WantToRemoveBlockAlteringCaveFeederText);
        back();
        REQUIRE(a.islands.cave_block==wanted);
        feeder();
        choose(0);
        EXPECT(RemovedBlockAlteringCaveFeederText);
        finish();
        REQUIRE(!a.islands.cave_block && Q(wanted)==before-1 && !g.feeder);
    }
    // No fifth color in the bag: require a dense, filtered feeder list.
    for (int j=BAG_GRASSY_BLOCK;j<=BAG_CRUNCHYBLOCK;j++)
        if (j!=BAG_ZAPPY_BLOCK && Q(j)) assert(bag_remove(&a.bag,j,Q(j)));
    feeder();
    choose(0);
    REQUIRE(s->options==2 && option_for(BAG_ZAPPY_BLOCK)==0);
    back();
}

static void held_block(void) {
    fresh();
    a.islands.flags|=IS_FEEDERS;
    assert(bag_add(&a.bag,BAG_LUM_BERRY,2));
    fill(BAG_GRASSY_BLOCK);
    int held=Q(BAG_GRASSY_BLOCK);
    block_choice(BAG_LUM_BERRY);
    roll(5,0);
    choose(0);
    EXPECT(MikanBerryGDBlockIsDoneText);
    answer_line();
    EXPECT(MikanBerryGDBurnedItText);
    answer_line();
    EXPECT(MikanBerryGDNoRoomText);
    finish();
    REQUIRE(a.islands.held_block==BAG_CRUNCHYBLOCK && Q(BAG_LUM_BERRY)==1);
    talk(ROOM_BERRY_MASTER_HOUSE,3);
    EXPECT(MikanBerryGDBlockIsDoneText);
    answer_line();
    EXPECT(MikanBerryGDBurnedItText);
    answer_line();
    EXPECT(MikanBerryGDNoRoomText);
    finish();
    assert(bag_remove(&a.bag,BAG_GRASSY_BLOCK,held));
    talk(ROOM_BERRY_MASTER_HOUSE,3);
    EXPECT(MikanBerryGDBlockIsDoneText);
    finish();
    REQUIRE(!a.islands.held_block && Q(BAG_CRUNCHYBLOCK)==1 && Q(BAG_LUM_BERRY)==1);
    grandkid();
    back();
    REQUIRE(Q(BAG_CRUNCHYBLOCK)==1 && Q(BAG_LUM_BERRY)==1);
}

static void residents_and_guards(void) {
    static const struct {uint8_t room,first,last;} locals[]={
        {ROOM_TANGELO_EAST_HOUSE,1,2}, {ROOM_TANGELO_CENTER,2,4}, {ROOM_TANGELO_MART,2,3},
        {ROOM_ROUTE_51_GATE,3,3}, {ROOM_ROUTE_51_GATE_2F,1,3}, {ROOM_ROUTE_52_GATE_2F,1,1},
        {ROOM_MIKAN_CENTER,2,4}, {ROOM_MIKAN_MART,3,3}, {ROOM_RANCH_HOUSE,1,1},
        {ROOM_RANCH_BARN,1,3}, {ROOM_ROUTE_53_GATE,3,3}
    };
    fresh();
    for (unsigned i=0;i<COUNT(locals);i++) {
        int room=locals[i].room;
        for (int j=locals[i].first;j<=locals[i].last;j++) {
            talk(room,j);
            REQUIRE(s->talk_line && s->talk_line==island_default(g.area,room,false,j));
            if (room==ROOM_RANCH_BARN) REQUIRE(g.cry==(j==3?BD_TAUROS:BD_MILTANK));
            finish();
        }
    }
    for (int i=0;i<2;i++) {
        roll(2,i);
        talk(ROOM_TANGELO_NORTH_HOUSE,1);
        REQUIRE(s->talk_line==(i?ISLE_TangeloNorthHouseOfficerJennyText2:ISLE_TangeloNorthHouseOfficerJennyText1));
        finish();
    }
    talk(ROOM_ROUTE_52_CENTER,2);
    EXPECT(BugCatcherSimonText1);
    answer_line();
    REQUIRE(g.cry==BD_CATERPIE);
    for(int i=0;i<24 && s->wait>0;i++)advance();
    EXPECT(BugCatcherSimonText2);
    finish();
    REQUIRE(s->helper.dir<-1.56f && s->helper.dir>-1.58f);
    talk(ROOM_ROUTE_52_CENTER,3);
    EXPECT(Route52PCCaterpieText);
    REQUIRE(g.cry==BD_CATERPIE);
    finish();
    static const int gates[]={ROOM_ROUTE_51_GATE,ROOM_ROUTE_52_GATE,ROOM_ROUTE_53_GATE};
    for (unsigned i=0;i<COUNT(gates);i++) {
        for (int night=0;night<2;night++) {
            clock_at(night?22:12);
            talk(gates[i],1+night);
            REQUIRE(s->talk_line==island_default(g.area,gates[i],false,1+night));
            finish();
        }
    }
    a.islands.flags|=IS_CISSY;
    talk(ROOM_ROUTE_53_GATE,3);
    EXPECT(MikanIslandRoute53GateSightseerText2);
    finish();
    static const struct {uint8_t area,first,last;} fields[]={
        {ROUTE50,9,9}, {ROUTE51,6,7}, {MIKAN,6,7}, {MIKAN,9,9}, {RANCH,1,5}
    };
    clock_at(12);
    for (unsigned i=0;i<COUNT(fields);i++) {
        int area=fields[i].area;
        for (int j=fields[i].first;j<=fields[i].last;j++) {
            bool animal=area==RANCH && j<=4;
            outdoor(area,animal?CREATURE:LOCAL,j);
            REQUIRE(s->talk_line && s->talk_line==island_default(area,ROOM_OUTSIDE,false,j));
            if (animal) REQUIRE(g.cry==(j==4?BD_TAUROS:BD_MILTANK));
            finish();
        }
    }
}

static void oak_challenge(void) {
    fresh();
    REQUIRE(!a.menu.oak);
    a.islands.flags|=IS_CHALLENGE_MODE;
    talk(ROOM_MIKAN_GYM,4);
    EXPECT(CissyBeforeBattleText);
    const uint16_t starters[]={BD_PIKACHU_PARTNER,BD_EEVEE_PARTNER,BD_DRATINI_PARTNER,BD_BULBASAUR};
    for(unsigned i=0;i<COUNT(starters);i++) {
        fresh();
        a.menu.oak=true;
        a.starter=starters[i];
        a.book=(FieldDex){0};
        unsigned need=i<2?107:109;
        for(unsigned id=1;id<need;id++)dex_see(&a.book,id,true);
        // Seeing the last one and catching a species omitted by
        // NUM_DEX_BEFORE_FORMS_BYTES must not release the challenge.
        dex_see(&a.book,need,false);
        dex_see(&a.book,BD_CERULEDGE+1,true);
        dex_see(&a.book,BD_BELLSPROUT_VALENCIA,true);
        REQUIRE(a.book.caught_count==need && dex_capture_count(&a.book)==need-1);
        talk(ROOM_MIKAN_GYM,4);
        REQUIRE(s->talk_line==(i<2?ISLE_CissyOakChallengePikaOrEeveeText:ISLE_CissyOakChallengeText));
        finish();
        REQUIRE(!HAS(IS_CISSY) && a.mode==PLAY_ROOM);
        dex_see(&a.book,need,true);
        talk(ROOM_MIKAN_GYM,4);
        EXPECT(CissyBeforeBattleText);
    }
    // Turning Oak on after a win cannot block an outstanding TM.
    fresh();
    a.islands.flags|=IS_CISSY;
    a.menu.oak=true;
    talk(ROOM_MIKAN_GYM,4);
    EXPECT(CissyExplainTMText);
}

static void lapras(void) {
    fresh();
    a.islands.flags|=IS_ROCKETS|IS_TRACEY_CENTER|IS_TRACEY_BATTLE;
    for (int accept=0;accept<2;accept++) {
        outdoor(TANGELO,CREATURE,10);
        EXPECT(LaprasText);
        REQUIRE(g.cry==BD_LAPRAS_PARTNER && !s->ask);
        answer_line();
        REQUIRE(s->ask==ASK_YES && s->talk_line==island_next(ISLE_LaprasText));
        choose(!accept);
        if (!accept) {
            REQUIRE(!s->line && !HAS(IS_LAPRAS) && party_count(&a.party)==1);
            REQUIRE(!Q(BAG_HM_SURF));
        }
    }
    REQUIRE(!HAS(IS_LAPRAS) && !Q(BAG_HM_SURF));
    gift_name(BD_LAPRAS_PARTNER,true);
    EXPECT(ReceivedLaprasText);
    REQUIRE(party_count(&a.party)==2 && HAS(IS_LAPRAS) && !Q(BAG_HM_SURF));
    answer_line();
    EXPECT(GetSurfHMText);
    REQUIRE(!Q(BAG_HM_SURF));
    answer_line();
    EXPECT(ReceivedItemText);
    finish();
    REQUIRE(Q(BAG_HM_SURF)==1 && shore_hidden(&g,shore_find(TANGELO,CREATURE,10)));
    BattleMon mon;
    party_read(party_peek(&a.party,1),&mon);
    REQUIRE(mon.species==BD_LAPRAS_PARTNER && mon.level==5 && mon.item==BAG_ORAN_BERRY);
}

int main(void) {
    residents_and_guards();
    oak_challenge();
    lapras();
    stash_path(false);
    stash_path(true);
    rod_and_shops();
    ball_guy(5,true);
    ball_guy(16,true);
    ball_guy(17,false);
    ball_guy(22,false);
    hidden_and_gates();
    aria();
    gifts();
    charlie(false);
    charlie(true);
    charity();
    pinkan_seller();
    block_recipes();
    held_block();
    adventure_free(&a);
    printf("Island quests: %u conversations, %u page advances, %u inputs, %zu recipes\n",
           encounters,pages,presses,COUNT(berry_colors));
    return 0;
}
