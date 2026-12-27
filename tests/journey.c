// Entry, interaction and progression checks for the playable islands.
// This drives the actual field/room update and battle UI. Only the long
// walks between fixtures are skipped, never the doors or answer handlers.
#include "adventure.h"
#include "challengers.h"
#include "clinic.h"
#include "island_text.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Game g;
static Adventure a;
static Story *const s=&a.story;
static unsigned frames,doors,stairs,duels,coord_events;
static unsigned char seen[ISLE_COUNT+1];

#define REQUIRE(b) do {if(!(b)) { \
    fprintf(stderr,"journey:%d: %s (map %d, room %d, at %.2f %.2f, " \
            "mode %d, line %d action %d, nearby %d, scene %d, %s)\n", \
            __LINE__,#b,g.area,s->room,a.mode==PLAY_ROOM?s->hero.x:g.x, \
            a.mode==PLAY_ROOM?s->hero.z:g.z,a.mode,s->talk_line,s->script, \
            g.nearby,g.dialog,a.notice?a.notice:s->text);assert(0);}}while(0)
static void frame(Controls c) {
    if(s->line==LINE_COUNT && s->talk_line)seen[s->talk_line]=1;
    adventure_update(&a,&g,c,1.f/30.f);
    // The cartridge consumes this when it primes the new terrain.
    g.crossing=false;
    frames++;
}
#define idle() frame((Controls){0})
#define ok() frame((Controls){.action=true})
#define cancel() frame((Controls){.cancel=true})
static void dismiss(void) {
    int limit=360;
    while(s->line || a.notice) {
        REQUIRE(--limit>0);
        if(s->line==LINE_NICKNAME && s->ask==ASK_YES && !s->text[s->offset])cancel();
        else ok();
    }
}
static void set_lead(bool strong) {
    PartyMon *m=party_at(&a.party,0);
    assert(m);
    assert(party_generate(m,strong?BD_DRAGONITE:BD_RATTATA,strong?100:1,37));
    party_owner(m,a.name,a.trainer,a.female,IW_DAY,1);
    BattleMon b;
    party_read(m,&b);
    b.hp=strong?b.max_hp:1;
    memset(b.move,0,sizeof(b.move));
    memset(b.pp,0,sizeof(b.pp));
    b.move[0]=strong?BD_AERIAL_ACE:BD_SPLASH;
    b.pp[0]=bd_move(b.move[0])->pp;
    party_write(m,&b);
    a.party.species[0]=m->bytes[PM_SPECIES];
}
static void reset(bool strong) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,8);
    a.female=true;
    adventure_quick(&a,&g);
    set_lead(strong);
    memset(seen,0,sizeof(seen));
}
static void coast(int area) {
    REQUIRE(!s->line && !a.notice && a.mode!=PLAY_BATTLE);
    a.mode=PLAY_FIELD;
    s->room=ROOM_OUTSIDE;
    s->focus=s->visitors=s->props=0;
    s->hero=(StoryActor){0};s->host=s->helper=(StoryActor){0};
    s->door_lock=false;
    field_arrive(&g,area);
    g.crossing=false;
    island_flags(&a,&g);
    REQUIRE(g.area==area && g.district==shores[area].district);
    REQUIRE(!solid(tile(g.x,g.z)));
}
static void near_spot(int i) {
    REQUIRE(i>=0 && i<spot_count && !shore_hidden(&g,i));
    const Spot *p=spots+i;
    const float dx[]={0,-1,1,0,0,-1,1,0},dz[]={1,0,0,-1,1,0,0,-1};
    for(int j=0;j<8;j++) {
        g.x=spot_x(p)+dx[j]*(j>=4?.81f:1.18f);
        g.z=spot_z(p)+dz[j]*(j>=4?.81f:1.18f);
        if(solid(tile(g.x,g.z)))continue;
        g.sailing=tile(g.x,g.z)=='~';
        g.dir=g.facing=atan2f(-dx[j],-dz[j]);
        g.nearby=-1;idle();
        if(g.nearby==i)return;
    }
    fprintf(stderr,"spot %d (%d/%d) at %d,%d\n",i,shore_events[i].area,shore_events[i].index,p->x,p->z);
    REQUIRE(g.nearby==i);
}
static void door(int area,int idx) {
    coast(area);
    const ShoreWarp *out=shore_exit(area,idx);
    REQUIRE(out);
    int i=shore_find(area,DOOR,idx);
    near_spot(i);
    ok();
    int room=indoor_by_map(out->to);
    if(room>=0) {
        const IndoorWarp *e=indoor_at(room,out->index);
        REQUIRE(e && a.mode==PLAY_ROOM && s->room==room && s->door_lock);
        REQUIRE(s->hero.x==e->x && s->hero.z==e->z && indoor_walkable(room,e->x,e->z));
        REQUIRE(g.cue==island_interior_music(room,&g));
        idle();
        REQUIRE(a.mode==PLAY_ROOM && s->room==room);
    } else {
        int dest=shore_by_id(out->to);
        REQUIRE(a.mode==PLAY_FIELD && dest>=0 && g.area==dest && !solid(tile(g.x,g.z)));
        REQUIRE(shore_gate(dest,g.x,g.z)==shore_exit(dest,out->index));
    }
    doors++;
}
static void warp(int room,const IndoorWarp *w) {
    s->room=room;
    a.mode=PLAY_ROOM;
    island_restore(&a,&g);
    s->door_lock=false;
    s->hero=(StoryActor){.x=w->x,.z=w->z,.role=ACT_ORANGE};
    s->chair=(Chair){0};
    int h=indoor_height(room),width=indoor_width(room);
    int up=w->z<=2?1:-1;
    if((w->z<h-1 || room==ROOM_RANCH_BARN) && (w->x==0 || w->x==width-1))
        frame((Controls){.right=w->x==0?-1:1});
    else frame((Controls){.up=up});
    if(w->index==255) {
        REQUIRE(a.mode==PLAY_ROOM && s->room==a.islands.center);
    } else if(room==ROOM_HANGAR) {
        REQUIRE(w->target==ROOM_OUTSIDE && w->map==0xfe01);
        REQUIRE(a.mode==PLAY_FIELD && g.area==HANGAR && !solid(tile(g.x,g.z)));
        REQUIRE(g.x==(w->index==1?20.5f:26.5f) && g.z==152.5f);
    } else if(w->target==ROOM_OUTSIDE) {
        int dest=shore_by_id(w->map);
        if(dest<0) {
            REQUIRE(room==ROOM_ROUTE_53_GATE && a.notice && a.mode==PLAY_ROOM);
            ok();
        } else {
            REQUIRE(a.mode==PLAY_FIELD && g.area==dest && !solid(tile(g.x,g.z)));
            REQUIRE(shore_gate(dest,g.x,g.z)==shore_exit(dest,w->index));
        }
    } else if(room==ROOM_MIKAN_GYM && w==indoor_at(room,4)) {
        REQUIRE(s->room==room && !s->door_lock);
    } else {
        const IndoorWarp *dest=indoor_at(w->target,w->index);
        REQUIRE(a.mode==PLAY_ROOM && s->room==w->target && dest);
        REQUIRE(s->hero.x==dest->x && s->hero.z==dest->z);
        REQUIRE(indoor_walkable(s->room,dest->x,dest->z));
    }
    stairs++;
}
// Walk the final stretch with analog input. Landing directly on a warp
// misses closed approaches, an overlapping sign, or an unreachable porch.
static void walk_up(int area,int spot,char side,int room,int target) {
    coast(area);
    a.repel=250; // Keep this short doorway probe independent of the wild encounter roll.
    REQUIRE(spot>=0 && spot<spot_count && spots[spot].type==DOOR);
    int dx=(side=='R')-(side=='L'),dz=dx?0:side=='S'?1:-1;
    // The Treasure Room has a one-way lip directly north of its stair.
    // Approach along the level part of the passage.
    if(area==CRYSTAL_TREASURE) {dx=1;dz=0;}
    // Only the top ledge runs into the exits. The next row is a cliff.
    // Mt. Navel ladders are recessed against the south edge of the ice.
    if(area>=NAVEL_1F && area<=NAVEL_B1F && side=='l') {dx=0;dz=1;}
    float x=spot_x(spots+spot),z=spot_z(spots+spot);
    int back=4;
    while(back>=2 && solid(tile(x-back*dx,z-back*dz)))back--;
    REQUIRE(back>=2);
    g.x=x-back*dx;g.z=z-back*dz;g.yaw=0;
    g.sailing=tile(g.x,g.z)=='~';
    for(int step=0;step<32;step++) {
        frame((Controls){.up=-dz*.83f,.right=dx*.83f});
        // Recessed cave steps can be walked right over. Stop over the
        // stair itself and exercise the same-frame A interaction there.
        if(cave_area(area) && hypotf(g.x-x,g.z-z)<.68f)break;
    }
    REQUIRE(g.nearby==spot && a.mode==PLAY_FIELD);
    // A can land on the first movement tick in range before the field
    // script has seen this door. Simulate the previous frame's stale hit.
    g.nearby=-1;
    ok();
    REQUIRE(g.dialog<0 && !s->line && !s->ask && !a.notice);
    if(room>=0)REQUIRE(a.mode==PLAY_ROOM && s->room==room && s->door_lock);
    else REQUIRE(a.mode==PLAY_FIELD && g.area==target);
}
// The bamboo trail and mountain falls have separate walking tests.
// The three lower-floor landing points are not doors.
static bool regular_gate(int area,int j) {
    return !(area==MIKAN && (j==5 || j==6)) && !(area==THICKET && j<=2) &&
           !(area==NAVEL_1F && j>=5) &&
           !(area==NAVEL_2F && j>=3);
}
static void walkups(void) {
    static const int valencia[]={ROOM_HOME_1F,ROOM_NEIGHBOR,ROOM_IVY_HOUSE,ROOM_LAB,ROOM_LAB};
    reset(true);
    for(int i=0;i<5;i++)walk_up(VALENCIA,30+i,'D',valencia[i],-1);
    for(int i=0;i<2;i++) {
        walk_up(HANGAR,36+i,'D',ROOM_HANGAR,-1);
        REQUIRE(s->visitors==1 && s->visitor[0].sit && g.cue==island_interior_music(ROOM_HANGAR,&g));
        // Arrive via one entrance, cross the hall and leave by the other.
        idle();
        for(int k=0;k<53;k++)frame((Controls){.right=i?-1:1});
        frame((Controls){.up=-1});
        REQUIRE(a.mode==PLAY_FIELD && g.area==HANGAR && g.x==(i?20.5f:26.5f));
        REQUIRE(g.z==152.5f && !g.cue && !solid(tile(g.x,g.z)));
    }
    walk_up(HANGAR,36,'D',ROOM_HANGAR,-1);
    for(int k=0;k<36;k++)frame((Controls){.up=1});
    ok();
    REQUIRE(s->line==LINE_COUNT && s->focus==1 && !strcmp(s->speaker,"Ticket agent"));
    dismiss();
    // Test each doorway independently of the Route 55 arrival scene
    // and the Boarder looking across the Mt. Navel stair.
    a.islands.wins_east=UINT32_MAX;
    a.islands.east|=EAST_PRIMA|EAST_DANNY_CAVE|
                   EAST_DANNY_GYM|EAST_FUKUHARA_TRACEY|EAST_NAVEL_CROSS;
    for(int area=TANGELO;area<AREAS;area++) {
        for(int j=1;j<=shores[area].exits;j++) {
            if(!regular_gate(area,j))continue;
            coast(area);
            const ShoreWarp *out=shore_exit(area,j);
            REQUIRE(out);
            walk_up(area,shore_find(area,DOOR,j),out->side,indoor_by_map(out->to),shore_by_id(out->to));
        }
    }
}
static void passageways(void) {
    reset(true);
    a.islands.wins=(UINT64_C(1)<<CH_OLD_ORDINARY)-1;
    a.islands.wins_east=UINT32_MAX;
    a.islands.east=EAST_MATEO|EAST_TREES|EAST_PRIMA|EAST_JENNY|EAST_B1F|EAST_B1F_END|EAST_ONIX|
        EAST_DANNY_CAVE|EAST_DANNY_GYM|EAST_FUKUHARA_TRACEY|EAST_NAVEL_CROSS;
    // All staircases, including the hidden radio flight and B2 panel.
    // The progression test exercises these in their locked states too.
    a.north.events=15;
    a.north.wins[0]=255;a.north.wins[1]=63;
    REQUIRE((radio_layout(&a)&(RADIO_STAIRS|RADIO_PANEL))==(RADIO_STAIRS|RADIO_PANEL));
    for(int area=TANGELO;area<AREAS;area++) {
        coast(area);
        for(int j=1;j<=shores[area].exits;j++)if(regular_gate(area,j))door(area,j);
    }
    a.islands.center=ROOM_MIKAN_CENTER;
    for(int room=ROOM_POKECENTER_2F;room<ROOM_COUNT;room++) {
        for(int j=1;indoor_at(room,j);j++) {
            coast(MIKAN);
            const IndoorWarp *w=indoor_at(room,j);
            warp(room,w);
        }
    }
    REQUIRE(doors==122 && stairs==162);
}
static void outside(int area,int kind,int obj) {
    REQUIRE(a.mode==PLAY_FIELD && g.area==area && !s->line);
    int i=shore_find(area,kind,obj);
    near_spot(i);
    ok();
    REQUIRE(s->line==LINE_COUNT && s->object==obj);
}
static void face(float x,float z,float dir) {
    s->hero.x=x;s->hero.z=z;s->hero.dir=dir;
    s->hero.sit=0;
    REQUIRE(indoor_walkable(s->room,roundf(x),roundf(z)));
    s->door_lock=false;
}
static void walk_on(int x,int z) {
    g.x=shore_x(g.area,x)-1.055f;g.z=shore_z(g.area,z)+.05f;
    g.nearby=-1;g.yaw=0;g.dir=g.facing=1.57f;
    g.sailing=tile(g.x,g.z)=='~';
    frame((Controls){.right=1});
    coord_events++;
}
static void duel(int code,bool win) {
    dismiss();
    REQUIRE(a.mode==PLAY_BATTLE && a.challenger==code && a.transition>0);
    REQUIRE(g.cue==(int)duel_trainer_music(a.duel.trainer,false));
    int limit=16000;
    const bool leader=code==CH_CISSY || code==CH_BROCK;
    bool finale=false,black=false;
    unsigned endings=0;
    Duel *d=&a.duel;
    while(a.mode==PLAY_BATTLE) {
        REQUIRE(--limit>0);
        if(g.cue==MUSIC_DRAKE_BATTLE) {
            REQUIRE(leader);
            finale=true;
        }
        if(d->ending==DUEL_FADE && d->elapsed>=d->duration) {
            black=true;
            REQUIRE(!win || d->clock>=d->victory_until+DUEL_FADE_TIME-.001f);
        }
        if(d->ending && duel_prompt(d) && !(endings & 1u<<d->ending)) {
            // Read each victory page slowly. No repeated payment or script
            // side effects, and the battle song must stay in its victory loop.
            int page=d->ending;
            unsigned wallet=a.rewards.money,flags=a.islands.flags;
            if(page==DUEL_REPLY)REQUIRE(s->line==LINE_COUNT && s->talk_line && *s->page[0]);
            for(int i=0;i<45;i++)idle();
            REQUIRE(a.mode==PLAY_BATTLE && d->ending==page && duel_prompt(d));
            REQUIRE(a.rewards.money==wallet && a.islands.flags==flags);
            REQUIRE((unsigned)g.cue==duel_trainer_music(d->trainer,true));
            endings|=1u<<page;
        }
        // Deliberately lose to the final Wartortle with Memento.
        if(d->battle.phase==BATTLE_SHIFT_OFFER)cancel();
        else if(finale && !win && a.duel.choosing)frame((Controls){.right=1,.action=true});
        else ok();
    }
    REQUIRE(black && finale==leader);
    REQUIRE(!!(endings & 1u<<DUEL_DEFEATED)==win);
    REQUIRE(!!(endings & 1u<<DUEL_REPLY)==win);
    REQUIRE(!!(endings & 1u<<DUEL_MONEY)==!!(d->prize.wallet || d->prize.mom));
    REQUIRE(a.duel.battle.result==(win?BATTLE_WON:BATTLE_LOST));
    REQUIRE(!a.challenger && a.mode!=PLAY_BATTLE);
    duels++;
    dismiss();
    REQUIRE(a.mode==PLAY_FIELD || a.mode==PLAY_ROOM);
    REQUIRE(g.cue==(a.mode==PLAY_ROOM?island_interior_music(s->room,&g):0));
}

static void encounters(void) {
    // Run parallel courses across Route 50. Rose faces south, so the
    // northern one passes behind her. Only the southern one stops Orange.
    for(int front=0;front<2;front++) {
        reset(true);
        coast(ROUTE50);
        int i=shore_find(ROUTE50,LOCAL,3);
        REQUIRE(i>=0);
        float tx=spot_x(spots+i);
        g.x=tx-4.1f;
        g.z=spot_z(spots+i)+(front?1.9f:-1.9f);
        g.yaw=0;g.dir=g.facing=1.57f;
        for(int tick=0;tick<30 && !s->line;tick++)frame((Controls){.right=1});
        if(front) {
            REQUIRE(s->line==LINE_COUNT && g.dialog==i);
            REQUIRE(s->offer==challenger_id(ROUTE50,3) && fabsf(g.x-tx)<.61f);
        } else REQUIRE(g.x>tx+1 && !s->line && g.dialog<0);
    }
    reset(true);
    coast(ROUTE50);
    int code=challenger_id(ROUTE50,1);
    outside(ROUTE50,LOCAL,1);
    REQUIRE(s->offer==code && island_music(&g)==MUSIC_ORANGE_ENCOUNTER);
    duel(code,true);
    outside(ROUTE50,LOCAL,1);
    REQUIRE(!g.cue && s->talk_line==island_trainer(ROUTE50,ROOM_OUTSIDE,1,ISLE_AFTER));
    dismiss();
    reset(false);
    coast(ROUTE50);
    walk_on(1,29);
    REQUIRE(s->offer==code && island_music(&g)==MUSIC_ORANGE_ENCOUNTER);
    duel(code,false);
    REQUIRE(g.area==VALENCIA && !g.cue && !a.islands.wins);

    // The gym's ordinary trainers have the same encounter cue. Even a
    // failed start (no one fit for battle) must give the room its song back.
    reset(true);
    door(MIKAN,7);
    a.party.slot[0].bytes[PM_HP]=a.party.slot[0].bytes[PM_HP+1]=0;
    face(17,12,-1.5708f);idle();
    code=challenger_id(ENCOUNTER_MIKAN_GYM,5);
    REQUIRE(s->offer==code && island_music(&g)==MUSIC_ORANGE_ENCOUNTER);
    dismiss();
    REQUIRE(a.mode==PLAY_ROOM && !a.challenger && island_music(&g)==MUSIC_GYM);
    set_lead(true);idle();
    REQUIRE(s->offer==code && g.cue==MUSIC_ORANGE_ENCOUNTER);
    duel(code,true);
    REQUIRE(a.mode==PLAY_ROOM && island_music(&g)==MUSIC_GYM);
}

static void coast_quest(void) {
    reset(true);
    coast(TANGELO);
    REQUIRE(shore_hidden(&g,shore_find(TANGELO,LOCAL,9)));
    walk_on(31,10);REQUIRE(s->talk_line==ISLE_TangeloMarillScriptText);
    dismiss();REQUIRE(a.islands.marill==1);
    walk_on(21,17);REQUIRE(s->talk_line==ISLE_TangeloMarillScriptText);
    dismiss();REQUIRE(a.islands.marill==2);
    walk_on(15,25);REQUIRE(s->talk_line==ISLE_TangeloRocketText1);
    duel(CH_GRUNT,true);
    REQUIRE(a.islands.flags&IS_ROCKETS);
    REQUIRE(seen[ISLE_TangeloRocketText2] && seen[ISLE_TangeloRocketWinText] &&
            seen[ISLE_TangeloTraceyText1] && g.dialog<0);
    for(int i=1;i<=10;i++)REQUIRE(shore_hidden(&g,shore_find(TANGELO,-1,i)));
    door(TANGELO,6);
    REQUIRE(s->room==ROOM_TANGELO_CENTER);
    face(3,4,3.14159f);ok();
    REQUIRE(s->talk_line==ISLE_TraceyTangeloCenterText1);
    dismiss();
    REQUIRE(a.islands.flags&IS_TRACEY_CENTER);
    REQUIRE(seen[ISLE_TraceyTangeloCenterText2]);
    face(3,3,3.14159f);ok();
    REQUIRE(s->line==LINE_COUNT);
    dismiss();
    REQUIRE(a.islands.last_heal==ROOM_TANGELO_CENTER);
    warp(ROOM_TANGELO_CENTER,indoor_at(ROOM_TANGELO_CENTER,1));
    outside(TANGELO,LOCAL,9);
    REQUIRE(s->talk_line==ISLE_TraceyTangeloText1);
    duel(CH_TRACEY,true);
    REQUIRE(a.islands.flags&IS_TRACEY_BATTLE);
    REQUIRE(seen[ISLE_TraceyTangeloText3] && g.dialog<0);
    outside(TANGELO,CREATURE,10);
    REQUIRE(s->talk_line==ISLE_LaprasText);
    while(s->ask==ASK_NONE || s->text[s->offset])ok();
    cancel();
    REQUIRE(!(a.islands.flags&IS_LAPRAS) && a.party.count==1);
    outside(TANGELO,CREATURE,10);
    dismiss();
    REQUIRE((a.islands.flags&IS_LAPRAS) && a.party.count==2);
    REQUIRE(party_species(&a.party.slot[1])==BD_LAPRAS_PARTNER);
    REQUIRE(bag_quantity(&a.bag,BAG_HM_SURF)==1);
    coast(JUNGLE);
    outside(JUNGLE,LOCAL,6);
    duel(CH_CROSS,true);
    REQUIRE(seen[ISLE_TangeloCrossEncounterText] && !seen[ISLE_TangeloCrossDratiniText]);
    REQUIRE((a.islands.flags&IS_CROSS) && seen[ISLE_TangeloJungleCrossText_HeLost]);
    coast(TANGELO);
    REQUIRE(shore_hidden(&g,shore_find(TANGELO,CREATURE,10)));
}
static void losses(void) {
    reset(false);
    coast(TANGELO);
    unsigned before=a.rewards.money;
    outside(TANGELO,LOCAL,5);
    duel(CH_GRUNT,false);
    REQUIRE(a.rewards.money<before && g.area==VALENCIA && !(a.islands.flags&IS_ROCKETS));
    a.islands.flags|=IS_ROCKETS|IS_TRACEY_CENTER;
    coast(TANGELO);
    before=a.rewards.money;
    outside(TANGELO,LOCAL,9);
    duel(CH_TRACEY,false);
    REQUIRE(a.rewards.money==before && g.area==TANGELO && (a.islands.flags&IS_TRACEY_BATTLE));
    coast(JUNGLE);
    a.starter=BD_DRATINI_PARTNER;
    outside(JUNGLE,LOCAL,6);
    duel(CH_CROSS,false);
    REQUIRE(seen[ISLE_TangeloCrossDratiniText] && !seen[ISLE_TangeloCrossEncounterText]);
    REQUIRE(a.rewards.money==before && g.area==JUNGLE && (a.islands.flags&IS_CROSS));
    REQUIRE(seen[ISLE_TangeloJungleCrossText_HeWon] && seen[ISLE_TangeloOfficerText] &&
            seen[ISLE_TangeloOfficerKeepAtItText]);
    a.islands.last_heal=ROOM_TANGELO_CENTER;
    set_lead(true);
    BattleMon lead;
    party_read(a.party.slot,&lead);
    lead.move[1]=BD_MEMENTO;
    lead.pp[1]=bd_move(BD_MEMENTO)->pp;
    party_write(a.party.slot,&lead);
    door(MIKAN,7);
    face(9,2,3.14159f);
    ok();
    REQUIRE(g.cue==MUSIC_GYM);
    duel(CH_CISSY,false);
    REQUIRE(g.area==TANGELO && s->room==ROOM_TANGELO_CENTER && a.mode==PLAY_ROOM);
    REQUIRE(island_music(&g)==MUSIC_POKEMON_CENTER);
    REQUIRE(a.rewards.money<before && !a.islands.wins && !(a.islands.flags&IS_CISSY));
}
static void hop(int x,int z,int tx,int tz) {
    face(x,z,0);
    int limit=130;
    do {
        REQUIRE(--limit>0);
        idle();
        REQUIRE(s->hop_height>=0 && s->hop_height<1);
    } while(s->jump>0);
    REQUIRE(s->hero.x==tx && s->hero.z==tz);
    REQUIRE(!s->hop_height && !s->line);
}
static void gym(void) {
    reset(true);
    door(MIKAN,7);
    REQUIRE(s->room==ROOM_MIKAN_GYM);
    s->period=island_period(&g.clock);
    hop(2,14,2,12);
    hop(2,10,6,8);
    hop(7,8,9,2);
    face(9,2,3.14159f);
    ok();
    REQUIRE(s->talk_line==ISLE_CissyBeforeBattleText);
    duel(CH_CISSY,true);
    REQUIRE(a.mode==PLAY_ROOM && s->room==ROOM_MIKAN_GYM && g.cue==MUSIC_GYM);
    REQUIRE((a.islands.flags&(IS_CISSY|IS_TM_SCALD))==(IS_CISSY|IS_TM_SCALD));
    REQUIRE(a.islands.wins==0x3fu<<19 && bag_quantity(&a.bag,BAG_TM_SCALD)==1);
    REQUIRE(seen[ISLE_CissyBeatenText] && seen[ISLE_PlayerReceivedCoralEyeBadgeText]);
    REQUIRE(seen[ISLE_CissyAfterBattleText]); // also on the first visit
    ok();REQUIRE(s->talk_line==ISLE_WaveRaceInvite_Invite);
    while(s->text[s->offset])ok();
    cancel();REQUIRE(s->talk_line==ISLE_CissyAfterBattleText);dismiss();
    REQUIRE(!a.trials.active);
    REQUIRE(bag_quantity(&a.bag,BAG_TM_SCALD)==1);
    warp(ROOM_MIKAN_GYM,indoor_at(ROOM_MIKAN_GYM,3));
    face(9,18,-1.5708f);ok();
    REQUIRE(s->talk_line==ISLE_MikanGymSentaText2);
    dismiss();REQUIRE(a.islands.flags&IS_SENTA_LEFT);
    door(THICKET,4);
    face(1,3,1.5708f);ok();dismiss();
    REQUIRE((a.islands.flags&IS_PRACTICE) && a.trials.active);
    REQUIRE(seen[ISLE_SentaPracticeScript_Rules]);
}
static void clinic_checks(int area,int room,int count,int hz) {
    reset(true);
    const IndoorWarp *exit=indoor_at(room,1);
    REQUIRE(exit && shore_by_id(exit->map)==area);
    door(area,exit->index);
    REQUIRE(s->room==room && g.cue==MUSIC_POKEMON_CENTER);
    face(3,3,3.14159f);
    PartyMon *m=party_at(&a.party,0);
    m->bytes[PM_STATUS]=8;
    m->bytes[PM_PP]=0xc0;
    m->bytes[PM_POKERUS]=0x30; // A cured strain alone does not trigger the speech.
    a.care.poison=3;
    while(party_count(&a.party)<count)REQUIRE(party_add(&a.party,m));
    PartyMon *last=&a.party.slot[count-1];
    if(count==6) {
        last->bytes[PM_FORM]|=PARTY_EGG;
        last->bytes[PM_POKERUS]=0x31;
    }
    PartyMon original=*last;
    g.mute_music=count==2;
    for(int visit=0;visit<3;visit++) {
        ok();
        for(int i=0;s->ask!=ASK_YES || s->text[s->offset];i++) {REQUIRE(i<15 && s->line);ok();}
        if(!visit) {
            cancel();
            REQUIRE(s->talk_line==ISLE_NurseGoodbyeText && s->host.dir>3);
            dismiss();
            REQUIRE(m->bytes[PM_STATUS] && !s->clinic_frame && a.islands.last_heal!=room);
            REQUIRE(a.care.poison==3 && !(a.islands.flags&IS_POKERUS_NOTICE));
            continue;
        }
        ok();
        REQUIRE(s->talk_line==ISLE_NurseTakePokemonText && s->wait);
        int loads=0,songs=0,changes=0,t=0;
        bool bright=false;
        while(s->wait && (s->talk_line==ISLE_NurseTakePokemonText || !s->talk_line)) {
            REQUIRE(++t<hz*7);
            adventure_update(&a,&g,(Controls){.action=true,.right=1},1.f/hz);
            int f=s->clinic_frame;
            if(g.sfx==SFX_SECOND_PART_OF_ITEMFINDER) {
                REQUIRE(abs(f-30*(loads+1))<=60/hz);
                loads++;
            }
            if(g.replay_music) {
                REQUIRE(g.cue==MUSIC_HEAL && abs(f-30*(count+1))<=60/hz);
                songs++;
            }
            if(f>=30 && f<30*(count+1))REQUIRE(g.cue==MUSIC_NONE);
            if(f>=20 && f<30*(count+1)+110)REQUIRE(s->host.dir<-1.5f);
            if(f)REQUIRE(clinic_balls(f,count)==loads);
            bool light=clinic_bright(f,count);
            changes+=bright!=light;
            bright=light;
            REQUIRE(g.mute_music==(count==2) && s->hero.x==3 && s->hero.z==3);
        }
        REQUIRE(abs(t*60-(150+30*count)*hz)<=60);
        REQUIRE(loads==count && songs==1 && changes==8 && s->host.dir==0);
        REQUIRE(!s->clinic_frame && !a.care.poison && a.islands.last_heal==room);
        REQUIRE(g.cue==MUSIC_POKEMON_CENTER);
        REQUIRE(!m->bytes[PM_STATUS] && (m->bytes[PM_PP]&63)==party_pp_max(m,0));
        REQUIRE((m->bytes[PM_PP]&0xc0)==0xc0 && m->bytes[PM_POKERUS]==0x30);
        if(count==6)REQUIRE(!memcmp(&original,last,sizeof(original)));
        REQUIRE(s->talk_line==(count==6 && visit==1?ISLE_NursePokerusText:ISLE_NurseReturnPokemonText));
        dismiss();
        REQUIRE(!!(a.islands.flags&IS_POKERUS_NOTICE)==(count==6));
    }
    // PC_GUY and PC_GIRL share a solid two-person settee by the door.
    // Even a full stick cannot enter an occupied cushion or cross a back.
    for(int z=6;z<=7;z++) {
        REQUIRE(!indoor_walkable(room,0,z) && indoor_chair(room,0,z)==1);
        face(1,z,-1.5708f);
        for(int i=0;i<36;i++)frame((Controls){.right=-1});
        bool occupied=room==ROOM_SUNBURST_CENTER || (z==6 && room!=ROOM_ROUTE_52_CENTER);
        if(occupied) {
            REQUIRE(s->chair.state==SEAT_FREE && s->hero.x>.68f);
            ok();
            REQUIRE(s->focus>0 && s->talk_line);
            REQUIRE(!strcmp(s->speaker,room==ROOM_MIKAN_CENTER || z==7?"PC Girl":"PC Guy"));
            int i=s->focus;
            StoryActor *seat=i==1?&s->host:i==2?&s->helper:&s->visitor[i-3];
            REQUIRE(seat->x==0 && seat->z==z && seat->sit==1 && sinf(seat->dir)>.99f);
            dismiss();
        } else {
            REQUIRE(s->chair.state==SEAT_REST && s->hero.x==0 && s->hero.z==z);
            REQUIRE(s->hero.sit==1 && sinf(s->hero.dir)>.99f);
            if(room!=ROOM_ROUTE_52_CENTER) {
                ok();
                REQUIRE(s->talk_line && s->focus>0);
                dismiss();
            }
            cancel();
            for(int i=0;i<27;i++)idle();
            REQUIRE(s->chair.state==SEAT_FREE && !s->hero.sit && s->hero.x>.68f);
        }
        idle();
    }
    face(0,5,0);
    for(int i=0;i<25;i++)frame((Controls){.up=-1});
    REQUIRE(s->chair.state==SEAT_FREE && s->hero.z<5.32f);
}

// The greeting takes over the controls while the indoor lens eases toward
// the selected clerk. Leaving either counter must restore room movement.
static void clerk_checks(int room,int shop) {
    reset(true);
    const IndoorWarp *exit=indoor_at(room,1);
    REQUIRE(exit);
    door(shore_by_id(exit->map),exit->index);
    int z=shop==SHOP_X?2:3;
    face(3,z,-1.5708f);
    ok();
    REQUIRE(a.mart.active && a.mart.screen==MART_GREETING && a.mart.shop==shop);
    for(int i=0;i<16;i++)idle();
    REQUIRE(s->focus && s->look>.9f && s->hero.x==3 && s->hero.z==z);
    cancel();
    REQUIRE(a.mart.active && a.mart.screen==MART_GOODBYE);
    ok();
    REQUIRE(!a.mart.active && !s->focus);
    for(int i=0;i<24;i++)idle();
    REQUIRE(s->look<.02f && a.mode==PLAY_ROOM);
    frame((Controls){.up=-1});
    REQUIRE(s->hero.z>z);
}

static void departures(bool tracey,bool approach_right) {
    reset(true);
    a.islands.flags=tracey?IS_ROCKETS:IS_CISSY;
    door(tracey?TANGELO:MIKAN,tracey?6:7);
    float x=tracey?3:8,z=tracey?3:18;
    face(x+(approach_right?1:-1),z,approach_right?-1.5708f:1.5708f);
    ok();
    REQUIRE(s->talk_line==(tracey?ISLE_TraceyTangeloCenterText1:ISLE_MikanGymSentaText2));
    int flag=tracey?IS_TRACEY_CENTER:IS_SENTA_LEFT;
    int walking=0,emote=0;
    for(int i=0;s->line;i++) {
        REQUIRE(i<110 && !(a.islands.flags&flag));
        if(s->startled)emote++;
        if(s->wait && !s->talk_line) {
            int f=s->focus;
            REQUIRE(f>=1 && f<=7);
            const StoryActor *m=f==1?&s->host:f==2?&s->helper:&s->visitor[f-3];
            REQUIRE(hypotf(m->x-s->hero.x,m->z-s->hero.z)>.85f);
            if(m->stride>0)walking++;
        }
        ok();
        REQUIRE(g.cue==(tracey?MUSIC_POKEMON_CENTER:MUSIC_GYM));
    }
    REQUIRE(walking>=12 && (tracey?emote>=5:emote==0));
    REQUIRE((a.islands.flags&flag) && g.sfx==SFX_EXIT_BUILDING);
    for(int i=0;i<7;i++)REQUIRE(s->source[i]!=(tracey?5:15));
}

// Reach both desks from the actual stair landing. The source receptionist
// moves only after a successful link. Neither warp should be bypassable.
static void room_walk(int x,int z) {
    for(int n=0;n<110;n++) {
        float dx=x-s->hero.x,dz=z-s->hero.z;
        if(fabsf(dx)>.09f)frame((Controls){.right=dx>0?1:-1});
        else if(fabsf(dz)>.09f)frame((Controls){.up=dz>0?-1:1});
        else return;
    }
    REQUIRE(false);
}
static void link_lobby(void) {
    reset(true);door(TANGELO,6);
    room_walk(2,4);
    room_walk(9,4);
    for(int i=0;i<36 && s->room==ROOM_TANGELO_CENTER;i++)frame((Controls){.up=1});
    REQUIRE(s->room==ROOM_POKECENTER_2F && s->hero.x==0 && s->hero.z==7);
    room_walk(0,4);
    Party party=a.party;
    uint16_t starter=a.starter;
    for(int i=0;i<2;i++) {
        int x=i?9:5;
        room_walk(x,4);
        for(int n=0;n<22;n++)frame((Controls){.up=1});
        REQUIRE(s->room==ROOM_POKECENTER_2F && s->hero.z>2.5f && s->hero.z<3);
        a.starter=0;
        ok();
        REQUIRE(s->talk_line==(i?ISLE_Text_BattleRoomClosed:ISLE_Text_TradeRoomClosed));
        dismiss();
        a.starter=starter;
        for(int yes=0;yes<2;yes++) {
            ok();
            REQUIRE(s->talk_line==(i?ISLE_Text_BattleReceptionistIntro:ISLE_Text_TradeReceptionistIntro));
            for(int k=0;s->text[s->offset];k++) {REQUIRE(k<8);ok();}
            REQUIRE(s->ask==ASK_YES);
            if(yes) {
                ok();REQUIRE(s->line==LINE_COUNT && strstr(s->text,"isn't available"));
                dismiss();
            } else cancel();
            REQUIRE(!s->line && !s->ask && s->room==ROOM_POKECENTER_2F);
            REQUIRE(!memcmp(&a.party,&party,sizeof(party)));
        }
        room_walk(x,4);
    }
    room_walk(7,4);
    for(int n=0;n<9;n++)frame((Controls){.up=1});
    ok();
    REQUIRE(s->line==LINE_COUNT && !s->speaker[0] && strstr(s->text,a.name) && strstr(s->text,"0 wins"));
    dismiss();
    room_walk(7,4);
    room_walk(13,4);
    for(int n=0;n<24;n++)frame((Controls){.up=1});
    REQUIRE(s->room==ROOM_POKECENTER_2F && roundf(s->hero.z)==2);
    REQUIRE(!indoor_warp(s->room,13,2) && !story_target(&a));
    room_walk(13,4);room_walk(0,4);
    for(int i=0;i<28 && s->room==ROOM_POKECENTER_2F;i++)frame((Controls){.up=-1});
    REQUIRE(s->room==ROOM_TANGELO_CENTER && s->hero.x==9 && s->hero.z==0);
}
static void gym_route(bool female) {
    reset(true);
    a.female=female;
    door(MIKAN,7);
    int side=female?14:5;
    room_walk(side,19);
    room_walk(side,17);
    room_walk(female?17:2,17);
    for(int i=0;i<3;i++) {
        int obj=(female?5:8)+i;
        int code=challenger_id(ENCOUNTER_MIKAN_GYM,obj);
        for(int n=0;!s->line;n++) {
            REQUIRE(n<120);
            frame((Controls){.up=1});
        }
        REQUIRE(!s->jump && !s->hop_height && s->offer==code);
        REQUIRE(s->talk_line==island_trainer(ENCOUNTER_MIKAN_GYM,ROOM_MIKAN_GYM,obj,ISLE_SEEN));
        REQUIRE(g.cue==MUSIC_ORANGE_ENCOUNTER);
        duel(code,true);
        REQUIRE(challenger_defeated(&a.islands,code));
    }
    // Return to the center path and take the final chain to Cissy.
    for(int n=0;s->hero.z!=2 || s->jump;n++) {
        REQUIRE(n<140 && !s->line);
        frame((Controls){.right=female?-1:1});
    }
    REQUIRE(roundf(s->hero.x)==9);
    for(int n=0;n<7;n++)frame((Controls){.up=1});
    ok();REQUIRE(s->talk_line==ISLE_CissyBeforeBattleText);
    duel(CH_CISSY,true);
    REQUIRE((a.islands.flags&IS_CISSY) && a.islands.wins==0x3fu<<19);
}
static void retry_tm(void) {
    reset(true);
    a.islands.flags=IS_CISSY;
    a.islands.wins=0x3fu<<19;
    door(MIKAN,7);
    face(9,2,3.14159f);
    REQUIRE(bag_add(&a.bag,BAG_TM_SCALD,BAG_STACK_MAX));
    ok();dismiss();
    REQUIRE(!(a.islands.flags&IS_TM_SCALD) && seen[ISLE_CissyAfterBattleText]);
    REQUIRE(bag_remove(&a.bag,BAG_TM_SCALD,1));
    seen[ISLE_CissyAfterBattleText]=0;
    ok();dismiss();
    REQUIRE((a.islands.flags&IS_TM_SCALD) && seen[ISLE_CissyAfterBattleText]);
    REQUIRE(bag_quantity(&a.bag,BAG_TM_SCALD)==BAG_STACK_MAX);
}
int main(void) {
    walkups();passageways();encounters();coast_quest();losses();gym();
    clinic_checks(TANGELO,ROOM_TANGELO_CENTER,1,20);
    clinic_checks(ROUTE52,ROOM_ROUTE_52_CENTER,2,30);
    clinic_checks(MIKAN,ROOM_MIKAN_CENTER,6,60);
    clinic_checks(SUNBURST,ROOM_SUNBURST_CENTER,6,30);
    clinic_checks(MANDARIN,ROOM_MANDARIN_CENTER,2,20);
    clerk_checks(ROOM_TANGELO_MART,SHOP_TANGELO);
    clerk_checks(ROOM_MIKAN_MART,SHOP_MIKAN);
    clerk_checks(ROOM_MIKAN_MART,SHOP_X);
    clerk_checks(ROOM_MANDARIN_MART,SHOP_MANDARIN);
    clerk_checks(ROOM_MANDARIN_MART,SHOP_X);
    for(int i=0;i<4;i++)departures(i&1,i&2);
    retry_tm();
    link_lobby();
    gym_route(true);
    gym_route(false);
    adventure_free(&a);
    printf("Island journey: %u landings, %u exits and stairs, %u story steps, %u battles in %u updates.\n",
           doors,stairs,coord_events,duels,frames);
    return 0;
}
