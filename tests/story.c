// End-to-end script tests. The long outdoor walks between locations
// use known landings. Inside, the same Controls as the cartridge move
// through the source collision grid and activate warps and coord_events.
#include "adventure.h"
#include "house_stairs.h"
#include "clinic.h"
#include "save.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static Game g;
static Adventure a;
static Story *const s=&a.story;
static int steps,cries[BD_NUM_POKEMON+1],lecture_cues;
#define idle() frame((Controls){0})
#define accept() frame((Controls){.action=true})
#define cancel() frame((Controls){.cancel=true})
#define poke(k) frame((Controls){.k=true})

static void frame(Controls c) {
    adventure_update(&a,&g,c,1.f/30);
    steps++;
    if(a.mode==PLAY_LECTURE) {
        if(g.sfx==SFX_THROW_BALL) {assert(lecture_cues==0);lecture_cues++;}
        if(g.sfx==SFX_BALL_POOF) {assert(lecture_cues==1);lecture_cues++;}
        if(g.cry==BD_BUTTERFREE_VALENCIA) {assert(lecture_cues==2);lecture_cues++;}
    }
    if(g.cry) {assert(g.cry<=BD_NUM_POKEMON);cries[g.cry]++;}
    if(s->line)for(int j=0;j<2;j++)assert(story_width(s->page[j])<=STORY_WIDTH);
}
// Simulate switching off the console at normal stops in all six
// starter routes, then play the remaining route with the restored state.
static uint8_t cartridge[SAVE_STORAGE];
static bool peek_flash(void *p,unsigned off,unsigned n) {
    memcpy(p,cartridge+off,n);
    return true;
}
static bool put_flash(const void *p,unsigned off) {
    memcpy(cartridge+off,p,SAVE_SECTOR);
    return true;
}
static void checkpoint(void) {
    const SaveDevice device={peek_flash,put_flash};
    SaveInfo old=save_probe(&device);
    int mode=(int)a.mode,room=s->room;
    uint16_t starter=a.starter,trainer=a.trainer;
    uint32_t seed=a.seed;
    Party party=a.party;
    Bag bag=a.bag;
    assert(save_allowed(&a,&g));
    assert(save_store(&device,&old,&a,&g,-1)==SAVE_VALID);
    adventure_free(&a);
    field_reset(&g);
    adventure_init(&a,&g,1);
    story_open(&a,&g);
    SaveInfo found=save_probe(&device);
    assert(found.generation==old.generation && found.checksum==old.checksum);
    assert(save_resume(&device,&found,&a,&g,-1)==SAVE_VALID);
    assert((int)a.mode==mode && (mode!=PLAY_ROOM || room==s->room));
    assert(a.starter==starter && a.trainer==trainer && a.seed==seed);
    assert(!memcmp(&a.party,&party,sizeof(party)) && !memcmp(&a.bag,&bag,sizeof(bag)));
}
static void reach(int id) {
    for(int i=0;i<2200;i++) {
        if(!s->length && a.mode!=PLAY_BATTLE && (int)s->line==id)return;
        if(!s->length && a.mode!=PLAY_BATTLE && s->line)accept();
        else idle();
    }
    fprintf(stderr,"Wanted %d, at line %d, ask %d, mode %d, room %d, %.3f %.3f\n",
            id,s->line,s->ask,a.mode,s->room,s->hero.x,s->hero.z);
    assert(0);
}
static void press(int x,int y,int frames) {
    for(int i=0;i<frames;i++)frame((Controls){.right=x*.5f,.up=y*.5f,.digital=true});
    idle();
}
static void choose(int n) {
    assert(s->ask && n<story_options(s->ask));
    while(s->text[s->offset])accept();
    while(s->choice!=n)press(0,-1,1);
    accept();
}
static void outside(float x,float z) {
    assert(a.mode==PLAY_FIELD);
    g.x=x;g.z=z;g.sailing=false;g.area=area_at(x,z);
    field_visit(&g.visited,g.area); // Same bookkeeping as walking up to the event.
    g.yaw=0;idle();
}
static void begin(bool eevee,bool custom) {
    lecture_cues=0;
    start_game(&g);
    adventure_init(&a,&g,26974);
    story_open(&a,&g);
    assert(!a.party.count && a.mode==PLAY_TITLE);
    assert(a.female && !strcmp(a.name,"Orange"));
    poke(start);
    assert(a.mode==PLAY_CLOCK && g.clock.editing && s->setup==WAKE_DOZE);
    cancel();
    assert(a.mode==PLAY_TITLE && !g.clock.editing && g.cue==MUSIC_LAB);
    accept();
    assert(a.mode==PLAY_CLOCK && s->setup==WAKE_DOZE && g.cue==MUSIC_INTRO);
    accept();accept();
    assert(s->setup==WAKE_HOUR && g.clock.editing);
    int h=s->hour,m=s->minute,d=s->weekday;
    if(custom) {
        press(1,0,1);accept();press(-1,0,1);accept(); // No, adjust the hour.
        assert(s->setup==WAKE_HOUR && s->hour==(h+1)%24);
    }
    accept();accept();
    assert(s->setup==WAKE_MINUTE);
    if(custom) {
        press(-1,0,1);accept();cancel();
        assert(s->setup==WAKE_MINUTE && s->minute==(m+59)%60);
    }
    accept();accept();accept();
    assert(s->setup==WAKE_DAY);
    if(custom) {
        press(1,0,1);accept();press(0,1,1);accept();
        assert(s->setup==WAKE_DAY && s->weekday==(d+1)%7);
    }
    accept();accept();accept();
    assert(s->setup==WAKE_CALL);
    accept();
    assert(s->setup==WAKE_BLINK && !g.clock.editing);
    assert(g.clock.weekday==(custom?(d+1)%7:d));
    assert(island_seconds(&g.clock)/60==s->hour*60+s->minute);
    for(int i=0;i<85;i++)idle();
    assert(a.mode==PLAY_LECTURE);
    reach(LINE_IVY_SPEECH_2);
    if(custom) {
        choose(0);
        assert(s->ask==ASK_KEYBOARD);
        cancel();
        assert(s->ask==ASK_NAME);
        choose(0);
        accept();accept();poke(start);
        assert(!strcmp(a.name,"Aa"));
    } else choose(1);
    reach(LINE_NONE);
    assert(a.mode==PLAY_FLYOVER && g.flight.landing && g.costume<0);
    assert(lecture_cues==3);
    if(custom)poke(start);
    for(int i=0;i<330 && a.mode==PLAY_FLYOVER;i++)idle();
    assert(!g.flight.active && !g.costume);
    assert(a.mode==PLAY_ROOM && s->room==ROOM_HOME_2F);
    assert(s->hero.x==3 && s->hero.z==3 && cries[BD_BUTTERFREE_VALENCIA]==1);
    checkpoint();
    press(1,0,60);press(0,1,46);
    assert(s->room==ROOM_HOME_1F && s->host.sit==1);
    checkpoint();
    float top=house_elevation(s->room,s->hero.x,s->hero.z);
    assert(top>1.7f);
    press(0,-1,29);
    float mid=house_elevation(s->room,s->hero.x,s->hero.z);
    assert(mid>0 && mid<top && !s->door_lock);
    press(0,-1,31);
    assert(!house_elevation(s->room,s->hero.x,s->hero.z));
    reach(LINE_MOM_DOLL);
    assert(g.cue==MUSIC_MOM && !s->host.sit && s->hero.z>=4);
    cancel();assert(!a.mom && s->ask==ASK_DOLL);
    choose(eevee);
    reach(LINE_NONE);
    assert(a.mom && a.doll==(eevee?BD_EEVEE_PARTNER:BD_PIKACHU_PARTNER));
    press(0,-1,31);press(-1,0,130);press(0,-1,33);
    assert(g.flight.active && a.mode==PLAY_FIELD);
    while(g.flight.active)idle();
    assert(cries[BD_WINGULL]==1);
    checkpoint();
    outside(125.6f,138.5f);
    press(-1,0,2);assert(s->line==LINE_GATE_BLOCKED);
    reach(LINE_NONE);
    outside(163.5f,132.93f);
    accept();assert(s->room==ROOM_HOME_1F);
    press(0,1,16);press(0,-1,19);
    assert(a.mode==PLAY_FIELD && !g.flight.active);
    outside(143.5f,160.95f);accept();assert(s->room==ROOM_NEIGHBOR);
    press(0,1,79);
    assert(s->chair.state==SEAT_REST && s->hero.sit==1);
    accept();assert(s->line==LINE_NEIGHBOR);
    reach(LINE_NONE);assert(bag_quantity(&a.bag,BAG_SEA_MAP)==1);
    press(0,-1,66);assert(a.mode==PLAY_FIELD);
}
static void lab(int pick,bool skip) {
    if(pick==5) {
        outside(218,165.5f);accept();assert(s->line==LINE_CROSS_1);
        while(s->text[s->offset])accept();
        float seaward=g.guest_dir;
        accept();assert(g.cross_turn>0 && !g.guest_speaking);
        for(int i=0;i<9;i++)accept();
        assert(g.gaze>.8f && g.guest_dir==seaward && s->line==LINE_CROSS_1);
        for(int i=0;i<8;i++)accept();
        assert(g.guest_dir<seaward && g.npc_stride>0);
        reach(LINE_CROSS_2);
        assert(!g.cross_turn && !g.gaze && cosf(g.guest_dir-seaward)<-.99f);
        reach(LINE_NONE);assert(a.cross && a.mode==PLAY_FIELD);
    }
    outside(191.5f,148.86f);accept();
    assert(s->room==ROOM_LAB && a.mode==PLAY_ROOM);
    reach(LINE_IVY_CHOOSE);
    assert(s->hero.x==9 && s->host.x==10);
    reach(LINE_NONE);
    checkpoint();
    a.menu.skip_nicknames=skip;
    if(pick<3) {
        // Pass below the professor before turning up to the counter.
        press(0,-1,15);press(1,0,30+15*pick);press(0,1,15);
        for(int i=0;i<5;i++)idle();
        accept();
        const int ids[]={LINE_TAKE_BULBASAUR,LINE_TAKE_CHARMANDER,LINE_TAKE_SQUIRTLE};
        assert((int)s->line==ids[pick]);
        choose(1);reach(LINE_NONE);assert(!s->preview && !a.starter);
        accept();choose(0);
        reach(LINE_RECEIVED_STARTER);
        while(s->text[s->offset])accept();
        accept();
        assert(s->line==(skip?LINE_IVY_DIRECTIONS:LINE_NICKNAME));
        if(!skip && pick==1) {
            choose(0);assert(s->ask==ASK_KEYBOARD);
            accept();accept();accept();cancel();poke(start);
            char nick[11];party_name(party_at(&a.party,0),nick);
            assert(!strcmp(nick,"Aa"));
        } else if(!skip)choose(1);
    } else {
        press(-1,0,45);
        assert(s->line==LINE_IVY_WALK_OFFER);
        choose(1);reach(LINE_NONE);
        press(-1,0,28);
        choose(0);
        reach(LINE_RECEIVED_ALT);
        assert(a.mode==PLAY_TOUR && a.duel.demo==DUEL_PARTNER);
        assert(a.duel.battle.result==BATTLE_CAUGHT);
        accept();
        if(skip)assert(s->line==LINE_TOUR_7);
        else choose(1);
        assert(!bag_quantity(&a.bag,BAG_POKE_BALL));
    }
    const uint16_t ids[]={1,4,7,BD_PIKACHU_PARTNER,BD_EEVEE_PARTNER,BD_DRATINI_PARTNER};
    assert(a.starter==ids[pick] && a.party.count==1 && party_species(party_at(&a.party,0))==ids[pick]);
    if(skip) {
        char name[PARTY_NAME_SIZE];
        party_name(party_at(&a.party,0),name);
        assert(!strcmp(name,bd_species(a.starter)->name));
    }
    assert(party_ball(party_at(&a.party,0))==BAG_POKE_BALL);
    reach(LINE_IVY_GS_BALL);assert(a.dex && s->downstairs);
    reach(LINE_NONE);
    assert(s->room==ROOM_LAB_B1 && !a.mission);
    checkpoint();
    press(0,-1,15);assert(s->line==LINE_IVY_TAKE_GS);
    reach(LINE_NONE);
    accept();assert(s->line==LINE_GOT_GS);
    assert(bag_quantity(&a.bag,BAG_GS_BALL_KEY)==1 && !bag_quantity(&a.bag,BAG_GS_BALL));
    reach(LINE_NONE);
    assert(a.mission && !s->host.role);
    checkpoint();
    press(-1,0,30);press(0,-1,45);
    assert(s->room==ROOM_LAB);
    press(1,0,30);press(0,-1,35);
    assert(a.mode==PLAY_FIELD && !g.flight.active);
}
static void prima(bool yes) {
    outside(95.15f,148.9f);
    press(-1,0,3);
    assert(a.mode==PLAY_TOUR && g.cue==MUSIC_PRIMA);
    reach(LINE_PRIMA_3);
    assert(bag_quantity(&a.bag,BAG_POKE_BALL)==5);
    choose(!yes);
    reach(LINE_PRIMA_6);
    if(yes) {
        assert(g.cue==MUSIC_PRIMA_AFTER && a.duel.demo==DUEL_PRIMA && cries[BD_BELLSPROUT_VALENCIA]==1);
    } else assert(g.cue==MUSIC_PRIMA && !cries[BD_BELLSPROUT_VALENCIA]);
    reach(LINE_NONE);
    assert(a.mode==PLAY_FIELD && a.prima && !g.cue);
    checkpoint();
    outside(94.8f,148.9f);
    assert(a.mode==PLAY_FIELD && a.party.count==1 && bag_quantity(&a.bag,BAG_POKE_BALL)==5);
}

static void seats(void) {
    // All four seats use the same source coordinates as the visible chairs.
    // Approach from both sides of each table at both walking and run speeds.
    for(int room=0;room<ROOM_COUNT;room++) {
        int west=dining_left(room);
        if(west<0)continue;
        for(int j=0;j<4;j++) {
            start_game(&g);
            adventure_init(&a,&g,8);
            a.mode=PLAY_ROOM;a.mom=true;
            int x=west+(j>=2?3:0),z=3+(j&1);
            int dir=z==4?1:-1;
            // This fixture tests each chair vacant first. Preserve the
            // test cast rather than spawning its normal seated resident.
            *s=(Story){.room=room,.room_reveal=3,.period=island_period(&g.clock),
                       .hero={.x=x,.z=z+dir*1.12f,.role=ACT_ORANGE}};
            assert(indoor_walkable(room,x,z));
            // A light nudge should never move Orange through a chair.
            for(int k=0;k<75;k++)frame((Controls){.up=dir*.226f});
            assert(s->chair.state==SEAT_FREE && fabsf(s->hero.z-z)>.46f);
            press(0,dir,3);
            assert(!s->hero.sit && s->chair.state==SEAT_FREE);
            float from=s->hero.z;
            for(int k=0;k<55;k++)frame((Controls){.up=dir*(j&1?.52f:1.f)});
            assert(s->chair.state==SEAT_REST && s->hero.sit==1);
            assert(s->hero.x==x && s->hero.z==z && !s->hero.stride);
            assert((j<2?1:-1)*sinf(s->hero.dir)>.99f);
            // Holding the same direction must not bounce the player out.
            if(j&1) {
                cancel();
                press(0,dir,29);
            } else {
                press(0,-dir,1);
                for(int k=0;k<27;k++)idle();
            }
            assert(s->chair.state==SEAT_FREE && !s->hero.sit);
            assert(fabsf(s->hero.z-from)<.0001f);
            // A fresh push after a neutral input stands up.
            press(0,dir,40);
            press(1,0,1);
            for(int k=0;k<27;k++)idle();
            assert(!s->hero.sit && s->chair.state==SEAT_FREE);
            // A person in a chair remains solid and reachable to talk.
            s->hero.z=z+dir*1.12f;
            s->host=(StoryActor){.x=x,.z=z,.sit=1,.role=ACT_MOM};
            press(0,dir,42);
            assert(!s->hero.sit && s->chair.state==SEAT_FREE && story_target(&a)!=LINE_NONE);
        }
    }
}

int main(void) {
    seats();
    for(int id=1;id<LINE_COUNT;id++) {
        Story text={0};
        strcpy(text.text,story_text(id));
        int k=0;
        do {
            story_page(&text);
            for(int j=0;j<2;j++)assert(story_width(text.page[j])<=STORY_WIDTH);
            assert(++k<40);
        } while(text.text[text.offset]);
    }
    for(int skip=0;skip<2;skip++)for(int i=0;i<6;i++) {
        memset(cries,0,sizeof(cries));
        begin(i==4,i==1);lab(i,skip);prima(i%2);
    }
    start_game(&g);
    adventure_init(&a,&g,8);story_open(&a,&g);poke(reset);
    assert(a.quick && a.mode==PLAY_FIELD && a.starter==BD_CHARMANDER);
    assert(party_count(&a.party)==3 && bag_quantity(&a.bag,BAG_SKATEBOARD));
    assert(bag_field_user(&a.bag,&a.party,BD_FLY)==2);
    assert(bag_field_user(&a.bag,&a.party,BD_SURF)==1);
    assert(bag_field_user(&a.bag,&a.party,BD_DIVE)==1);
    outside(163.5f,132.93f);
    accept();
    assert(s->room==ROOM_HOME_1F && s->host.sit==1 && a.mom);
    press(0,1,26);press(1,0,30);press(0,1,47);
    assert(s->chair.state==SEAT_REST && story_target(&a)==LINE_MOM_STARTER);
    accept();reach(LINE_NONE);
    a.islands.flags|=IS_CISSY;
    a.party.slot[0].bytes[PM_STATUS]=8;
    assert(story_target(&a)==LINE_MOM_FIRST_BADGE);
    accept();
    assert(s->line==LINE_MOM_FIRST_BADGE && strstr(s->text,"Coral-Eye Badge"));
    reach(LINE_NONE);
    assert(!a.party.slot[0].bytes[PM_STATUS]);
    cancel();press(0,-1,32);press(-1,0,30);press(0,-1,36);
    assert(a.mode==PLAY_FIELD && !g.flight.active);
    outside(191.5f,148.86f);accept();
    assert(s->room==ROOM_LAB && a.mode==PLAY_ROOM && indoor_walkable(ROOM_LAB,2,2));
    s->hero.x=2;s->hero.z=2;s->hero.dir=3.14159f;
    s->door_lock=false;
    uint16_t starter=a.starter;
    a.starter=0;
    assert(story_target(&a)==LINE_LAB_NO_HEAL);
    a.starter=starter;
    assert(story_target(&a)==LINE_LAB_HEAL);
    PartyMon *lead=&a.party.slot[0];
    lead->bytes[PM_STATUS]=8;
    lead->bytes[PM_POKERUS]=0x31;
    a.islands.last_heal=ROOM_MIKAN_CENTER;
    a.care.poison=3;
    float dir=s->host.dir;
    accept();choose(1);
    assert(!s->clinic_frame && !s->line && lead->bytes[PM_STATUS]);
    accept();choose(0);
    assert(s->clinic_frame==30 && g.cue==MUSIC_NONE && !a.care.poison);
    assert(g.sfx==SFX_SECOND_PART_OF_ITEMFINDER && !lead->bytes[PM_STATUS]);
    int frames=0,songs=0,balls=1,count=party_count(&a.party);
    int duration=(clinic_end(count)-CLINIC_LOAD-CLINIC_FACE)/2;
    while(s->line) {
        assert(++frames<=duration+1);
        accept();
        assert(s->host.dir==dir && !s->talk_line);
        if(g.sfx) {
            assert(g.sfx==SFX_SECOND_PART_OF_ITEMFINDER);
            assert(s->clinic_frame==CLINIC_LOAD+balls*CLINIC_BALL);
            balls++;
        }
        if(g.replay_music) {assert(g.cue==MUSIC_HEAL);songs++;}
    }
    assert(frames>=duration && balls==count && songs==1 && g.cue==MUSIC_LAB && !s->clinic_frame);
    assert(a.islands.last_heal==ROOM_MIKAN_CENTER && !(a.islands.flags&IS_POKERUS_NOTICE));
    printf("Verified seating, opening, six starters, gifts, nicknames and both Prima choices in %d updates\n",steps);
    return 0;
}
