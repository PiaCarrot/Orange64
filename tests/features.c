// Native fixed-seed screenshots and CPU cost samples. A/B browse cases,
// Z toggles telemetry and R/L jump. Exercises all 600 PC records with the
// same actor, audio, menu and DMA paths as the cartridge.
#include "../src/scene.h"
#include "../src/monsters.h"
#include <string.h>
#include <math.h>
static Adventure a;
static Game g;
static int page=0;
static bool trace=true;
static int elapsed;
// C-left starts a repeatable sound stress run without leaving the
// four-actor battlefield. Full boxes stay resident through every fade.
static int sweep=-1,fx_index,selection=-1;
static bool long_session;
// C-down checks each custom effect, including the far side attacking
// in doubles. Repeated rows are intentional. C-up skips to the next one.
static const struct {uint16_t id;uint8_t format;} scenes[]={
    {BD_SURF,0},{BD_WHIRLPOOL,0},{BD_MUDDY_WATER,0},{BD_SURF,3},{BD_WHIRLPOOL,1},
    {BD_ROCK_SLIDE,2},{BD_ROCK_THROW,0},{BD_STONE_EDGE,0},{BD_ROCK_TOMB,1},{BD_EARTHQUAKE,0},
    {BD_FLAMETHROWER,0},{BD_EMBER,0},{BD_FIRE_BLAST,1},{BD_ICE_BEAM,0},
    {BD_HYDRO_PUMP,0},{BD_WATER_GUN,1},{BD_HYPER_BEAM,0},{BD_SOLARBEAM,1},{BD_VINE_WHIP,0},
    {BD_AURA_SPHERE,0},{BD_SHADOW_BALL,0},{BD_ENERGY_BALL,1},{BD_MOONBLAST,0},
    {BD_RAZOR_LEAF,0},{BD_LEAF_STORM,0},{BD_MAGICAL_LEAF,1},{BD_PSYBEAM,0},
    {BD_AURORA_BEAM,0},{BD_BUBBLEBEAM,0},{BD_HYDRO_CANNON,0},{BD_SCALD,0},
    {BD_POWER_WHIP,0},{BD_DRAGON_PULSE,1},{BD_DRAGONBREATH,0},{BD_FIRE_SPIN,0},
    {BD_THUNDERBOLT,0},{BD_BLAST_BURN,0},{BD_SANDSTORM,0},
    {BD_SUBSTITUTE,0},{BD_SUBSTITUTE,1},{BD_FLY,0},{BD_DIG,1},
    {BD_BOUNCE,2},{BD_DIVE,3},{BD_SKY_ATTACK,0},{BD_SKULL_BASH,0},
    {BD_SANDSTORM,1},{BD_SUNNY_DAY,0},{BD_RAIN_DANCE,3},{BD_HAIL,2},{BD_SNOWSCAPE,0},
    {BD_TRICK_ROOM,1},{BD_ELECTRIC_TERRAIN,0},
    {BD_TACKLE,0},{BD_QUICK_ATTACK,1},{BD_BODY_SLAM,2},{BD_SEISMIC_TOSS,0},{BD_SEISMIC_TOSS,1},
    {BD_JUMP_KICK,2},{BD_FLARE_BLITZ,0},{BD_VOLT_TACKLE,1},{BD_AQUA_JET,3},
    {BD_DRAGON_RUSH,0},{BD_BRAVE_BIRD,1},{BD_EXTREMESPEED,2},{BD_SEISMIC_TOSS,3},
    {BD_THUNDERPUNCH,0},{BD_SKY_ATTACK,1},{BD_GIGA_IMPACT,2},
    {BD_METRONOME,0},{BD_BELLY_DRUM,1},{BD_SPIKES,2},{BD_TAUNT,0},
    {BD_HELPING_HAND,2},{BD_TICKLE,1},{BD_AGILITY,0},{BD_DOUBLE_TEAM,0},
    {BD_SPLASH,3},{BD_NATURE_POWER,0},{BD_ROLE_PLAY,0},
    {BD_SCRATCH,1},{BD_CUT,0},{BD_SWORDS_DANCE,0},{BD_FURY_SWIPES,0},
    {BD_REST,0},{BD_GROWL,1},{BD_LEER,0},{BD_SING,1},{BD_SWIFT,2},
    {BD_THUNDER_WAVE,1},{BD_POISON_STING,0},{BD_ABSORB,0},{BD_BLIZZARD,2},
    {BD_RECOVER,0},{BD_FOCUS_ENERGY,0},{BD_ATTRACT,0},{BD_PSYCHIC_M,0},
    {BD_FLY,1},{BD_FIRE_PUNCH,0},{BD_WRAP,0},{BD_THUNDER,2}
};
#define SCENES (sizeof(scenes)/sizeof(scenes[0]))
static const uint8_t highlights[]={0,1,3,5,9,10,12,13,15,20,24,35};
// Z + C-down + D-down runs a short, clean comparison of ground,
// aerial and underwater approaches. This is a QA input only.
typedef struct {uint8_t scene; uint16_t lead;} Shot;
static const Shot impacts[]={
    {54,BD_CHARMANDER},{53,BD_TAUROS},{56,BD_MACHAMP},{40,BD_PIDGEOT},
    {41,BD_CHARMANDER},{59,BD_ARCANINE},{60,BD_VENUSAUR},{43,BD_CHARIZARD},
    {55,BD_SNORLAX},{65,BD_CHARIZARD}
};
// Z + C-down + D-up runs a second reel with the playtest's original
// field score, attack sounds and renderer. The fixture chooses the lead
// and move. It never changes the move list in the playable release.
static const Shot effects[]={
    {82,BD_CHARIZARD},{20,BD_GENGAR},{69,BD_CLEFAIRY},{76,BD_PIKACHU},
    {87,BD_JIGGLYPUFF},{70,BD_SNORLAX},{99,BD_DRAGONITE},{100,BD_ZAPDOS},
    {71,BD_CLOYSTER},{73,BD_EEVEE},{74,BD_AIPOM},{10,BD_CHARMANDER}
};
static const Shot *film;
static int shots;
static int reel=-1;
// A full-rate rehearsal of every ID using the ordinary production
// renderer, command state, cry bank, score player and RSP skinning.
static void replay_fx(int i) {
    elapsed=0;
    fx_index=i>BD_NUM_ATTACKS?1:i;
    duel_show_move(&a.duel,fx_index);
}

static void setup(void) {
    start_game(&g);
    adventure_init(&a,&g,510);
    a.dex=true;
    for(int i=1;i<=BD_NUM_POKEMON;i++)dex_see(&a.book,i,true);
    for(int k=0;k<BOX_COUNT*BOX_CAPACITY;k++) {
        PartyMon m;
        assert(party_generate(&m,1+((k*27+5)%(BD_FIRST_MEGA_POKEMON-1)),6+(k%90),17u+k));
        assert(boxes_store(&a.boxes,&m));
    }
    assert(!boxes_can_store(&a.boxes));
    a.boxes.active=0;
    practice_enter(&a,&g);
    a.party=a.practice.roster;
    bag_add(&a.bag,BAG_POTION,9);
    bag_add(&a.bag,BAG_POKE_BALL,5);
    bag_add(&a.bag,BAG_AMULET_COIN,1);
    bag_add(&a.bag,BAG_CHARIZARDITE_X,1);
    bag_add(&a.bag,BAG_EXP_CANDY_XL,2);
    bag_pc_add(&a.bag,BAG_ORAN_BERRY,22);
    bag_pc_add(&a.bag,BAG_EXP_CANDY_L,11);
    bag_pc_add(&a.bag,BAG_RARE_CANDY,2);
    bag_add(&a.bag,BAG_HEART_SCALE,8);
    bag_add(&a.bag,BAG_GOLD_CAP,5);
    bag_add(&a.bag,BAG_SILVER_CAP,3);
    a.rewards.money=26485;
    a.rewards.mom=5023;
}
enum {
    PC,DEX,DEX_INFO,BOX,ITEMS,MONEY,TEAM,SUMMARY,ABILITY,MOVE,
    PRACTICE,RENTAL,EDIT,SELECT,CATCH,TYPE,BOXED,HATCH,EGG,EVOLVE,CHANGE,CONGRATS,
    SINGLE,DETAIL,CHOOSE,DUO,SEA,FISH,SEA_PAIR,NIGHT,RETURN,EGG_PARTY,EGG_SUMMARY,EGG_BAG,
    TRIAL_PC,TRAINING,MEMORY,TUTOR,REPLACE,TRAIN_CONFIRM,CAPS,APPLIANCE,CANDY,SHARING,
    RAIN,SUN,SAND,HAIL,SNOW,FOG,VOLT,BLOOM,MIST,PSYCH,ROOM,OVERLAP,BOLT,COUNT};
static void battle(bool pair,bool sea,bool fishing) {
    PartyMon m,n;
    assert(party_generate(&m,sea?BD_GYARADOS:BD_RATTATA,48,161));
    assert(party_generate(&n,sea?BD_WINGULL:BD_PIDGEY,50,49));
    g.sailing=sea && !fishing;
    Duel *d=&a.duel;
    assert(duel_wild_pair(d,&a.pack,&g,a.name,&m,pair?&n:NULL,496));
    d->battle.fishing=fishing;
    d->battle.environment=sea?BENV_WATER:BENV_GRASS;
    g.cue=d->song;
    if(page==RETURN)return;
    for(int j=0;j<240 && d->battle.phase!=BATTLE_CHOICE;j++)duel_update(d,(MenuInput){.ok=duel_prompt(d)},.12f);
    assert(d->battle.phase==BATTLE_CHOICE);
    d->choosing=page==CHOOSE;
    d->details=page==DETAIL || page==CHOOSE;
    duel_arrange(d);
    d->camera=d->home;
}
#include "size_replay.inc"
#include "coach_replay.inc"
#include "capture_replay.inc"
static void select_page(int i) {
    page=(i+COUNT)%COUNT;
    a.party=a.practice.roster;
    pack_init(&a.pack,&a.party,&a.bag);
    g.clock.source=page==NIGHT?22*3600:13*3600;
    g.sailing=false;
    g.cue=MUSIC_LAB;
    elapsed=0;
    a.practice.field_test=page>=TRIAL_PC;
    if(page>=RAIN) {
        battle(page==OVERLAP || page==ROOM,page==RAIN || page==HAIL,false);
        Battle *b=&a.duel.battle;
        if(page<=FOG)b->weather=1+page-RAIN;
        if(page>=VOLT && page<=PSYCH)b->terrain=1+page-VOLT;
        if(page==ROOM || page==OVERLAP)b->trick_room=4;
        if(page==OVERLAP) {
            b->weather=BW_RAIN;b->terrain=BT_GRASSY;
            b->weather_turns=6;b->terrain_turns=3;
            a.duel.details=true;
        }
        if(page==BOLT)duel_show_move(&a.duel,BD_THUNDERBOLT);
    } else if(page==CANDY || page==SHARING) {
        assert(party_generate(a.party.slot,BD_CHANSEY,40,49));
        a.pack.screen=page==SHARING?PACK_SHARE:PACK_QUANTITY;
        if(page==SHARING) {
            a.pack.mon=1;
            a.party.slot[1].bytes[PM_HP]=0;
            a.party.slot[1].bytes[PM_HP+1]=25;
        } else {
            int k=bag_item(BAG_EXP_CANDY_XL)->pocket;
            a.pack.pocket=k;
            while(a.pack.row[k]<bag_count(&a.bag,k) && pack_item(&a.pack)!=BAG_EXP_CANDY_XL)a.pack.row[k]++;
            a.pack.quantity=2;
        }
    } else if(page>=TRIAL_PC) {
        a.records=(Records){.screen=page==TRIAL_PC?RECORD_HOME:RECORD_TRAINING,.area=ROUTE,
                              .section=RECORD_TRAINING,.source=-1};
        if(page==APPLIANCE)assert(party_generate(a.party.slot,BD_ROTOM,67,92));
        if(page==TUTOR)assert(party_generate(a.party.slot,BD_PIKACHU,50,68));
        if(page>TRAINING)a.records.menu=page==CAPS?TRAIN_CAP:page==APPLIANCE?
            TRAIN_APPLIANCE:page==TUTOR?TRAIN_TUTOR:TRAIN_REMIND;
        if(page==REPLACE || page==TRAIN_CONFIRM) {
            a.records.source=1;
            a.records.action=page==REPLACE?RECORD_REPLACE:RECORD_CONFIRM;
        }
        if(page==CAPS)a.records.row=4;
        if(page==APPLIANCE)a.records.row=1;
    } else if(page>=EGG_PARTY) {
        PartyMon *raw=&a.party.slot[0];
        assert(party_generate(raw,BD_PICHU,CARE_EGG_LEVEL,191) && care_make_egg(raw,false));
        raw->bytes[PM_HAPPINESS]=7;
        party_reconcile(&a.party);
        a.pack.screen=page==EGG_PARTY?PACK_PARTY:page==EGG_SUMMARY?PACK_SUMMARY:PACK_GIVE;
    } else if(page<=MONEY) {
        static const int menu[]={RECORD_HOME,RECORD_DEX,RECORD_DEX,RECORD_BOX,RECORD_ITEMS,RECORD_MONEY};
        a.records=(Records){.section=1,.screen=menu[page],.alternate=page==DEX_INFO,.pocket=BAG_PC};
        if(page==DEX || page==DEX_INFO) {
            int k=0;
            while(k<BD_NUM_POKEMON && records_species(&a,k)!=BD_GARDEVOIR)k++;
            assert(k<BD_NUM_POKEMON);
            a.records.first=k-3;a.records.row=k;
        }
    } else if(page<=MOVE) {
        a.pack.screen=page==TEAM?PACK_PARTY:PACK_SUMMARY;
        a.pack.detail=page>=ABILITY;
        a.pack.topic=page==MOVE?1:0;
    } else if(page<=SELECT) {
        static const int screen[]={TEST_LOBBY,TEST_TEAM,TEST_MEMBER,TEST_LIST};
        a.practice.screen=screen[page-PRACTICE];
        a.practice.member=5;
        a.practice.list=PICK_SPECIES;
        a.practice.first=BD_GARDEVOIR-4;
        a.practice.row=BD_GARDEVOIR-1;
    } else if(page<=CONGRATS) {
        static const int screen[]={GROW_NAME,GROW_TYPING,GROW_BOXED,GROW_HATCH,GROW_EMERGE,
                                   GROW_LOOK,GROW_CHANGE,GROW_RESULT};
        int id=page<=BOXED?BD_WINGULL:page<=EGG?BD_PICHU:
               page==CONGRATS?BD_CHARMELEON:BD_CHARMANDER;
        assert(party_generate(&a.party.slot[0],id,16,88));
        a.growth=(Progression){.screen=screen[page-CATCH],
            .slot=0,.source=page<=EGG?id:BD_CHARMANDER,.target=page<=EGG?id:BD_CHARMELEON};
        if(page==TYPE)strcpy(a.growth.name,"Gale");
    } else battle(page==DUO || page==SEA_PAIR,page>=SEA,page==FISH);
}
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    display_set_fps_limit(30);joypad_init();rdpq_init();
    setup();
    scene_init();hud_init();
    while(!scene_prime(&g)) {}
    sound_init();kernel_init();
    select_page(0);
    for(;;) {
        surface_t *s=display_get();
        uint32_t now=TICKS_READ();
        joypad_poll();
        joypad_buttons_t b=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        if(b.start) {
            // Link the regular field and story code into this test too.
            // A smaller diagnostic ELF would overstate available memory.
            adventure_update(&a,&g,(Controls){0},1.f/30);
            if(b.c_up) {
                scene_story(&g,&a,s);
                hud_story(&g,&a,s);
            } else {
                scene_draw(&g,s);
                hud_draw(&g,s);
            }
            display_show(s);
            continue;
        }
        if(b.c_left || b.c_right || b.a || b.b || b.l || b.r)selection=-1;
        if(b.c_left || b.c_right || b.a || b.b || b.l || b.r || b.d_down || b.d_up || b.c_down)coach_review=false;
        if(b.d_up && !b.c_down) {
            selection=sweep=-1;fx_index=elapsed=0;
            page=SINGLE;trace=true;
            scripted_catch(&a.party,&a.bag,&a.pack,&a.duel,&g,b.d_right?1:b.d_left?7:13);
            g.cue=a.duel.song;
        }
        if(b.d_down && !b.c_down) {
            if(b.c_up)command_replay();
            else size_replay();
        }
        if(!b.d_up && !b.c_down && (b.d_right || b.d_left))coach_replay(b.d_left,b.c_up);
        if(b.c_left) {select_page(DUO);sweep=0;fx_index=0;trace=true;}
        if(b.c_down || (selection>=0 && (b.c_up ||
           (a.duel.battle.event.kind!=BE_USED && a.duel.elapsed+1.f/30>=a.duel.duration+.53f)))) {
            if(b.c_down) {
                reel=b.z?0:-1;
                film=b.z && b.d_down?impacts:b.z && b.d_up?effects:NULL;
                shots=film==impacts?sizeof(impacts)/sizeof(*impacts):
                      film==effects?sizeof(effects)/sizeof(*effects):sizeof(highlights);
                long_session=b.d_left;
                trace=true;
            } else if(reel>=0)reel=(reel+1)%shots;
            selection=reel>=0?(film?film[reel].scene:highlights[reel]):b.c_down?0:(selection+1)%SCENES;
            sweep=-1;elapsed=0;
            page=BOLT;fx_index=scenes[selection].id;
            int style=scenes[selection].format;
            int side=(style&1) && film!=effects?style:0;
            int target=fx_index==BD_HELPING_HAND?2:style==2?3:side^1;
            a.party=a.practice.roster;
            if(film)assert(party_generate(&a.party.slot[0],film[reel].lead,50,66));
            pack_init(&a.pack,&a.party,&a.bag);
            battle(style>=2,style==3,false);
            // A late move on the full sweep may cost more than a cold
            // replay. C-down + left samples the ten-minute mark directly.
            if(long_session) a.duel.clock=g.time=a.seconds=609.f;
            duel_show_move_from(&a.duel,fx_index,side,target);
        }
        if(b.c_right) {
            sweep=-1;
            select_page(BOLT);
            trace=true;
            replay_fx(1);
        }
        if(b.z)trace=!trace;
        if(b.a||b.b||b.r||b.l)select_page(page+b.a-b.b+10*(b.r-b.l));
        g.time+=1.f/30;
        a.seconds+=1.f/30;
        a.growth.elapsed=page==CHANGE?1.8f:page==EGG?1.1f:elapsed/30.f;
        if(page==BOLT) {
            if(selection<0 && fx_index && a.duel.battle.event.kind!=BE_USED &&
               a.duel.elapsed+1.f/30>=a.duel.duration+.53f)replay_fx(fx_index+1);
            duel_replay_move(&a.duel,1.f/30);
        }
        else if((page>=SINGLE && page<=RETURN) || page>=RAIN)duel_update(&a.duel,(MenuInput){0},1.f/30);
        if(coach_review) {
            Duel *d=&a.duel;
            float x,z,px,pz;
            duel_stand(d,1,&x,&z);duel_position(d,1,&px,&pz);
            float angle=atan2f(px-x,pz-z);
            d->elapsed=.095f;
            d->camera=(Lens){x,1.134f,z,angle+(elapsed<14?0:elapsed<28?1.44f:2.85f),.027f,3.64f};
        }
        g.cry=a.duel.cry;
        g.sfx=a.duel.sfx;
        g.overlay_sfx=a.duel.overlay_sfx;
        if(sweep>=0) {
            g.area=VALENCIA;
            g.cue=(sweep/90)%MUSIC_COUNT;
            sweep++;
        }
        sound_update(&g);
        uint32_t update=TICKS_READ()-now;
        if(page>=RAIN)scene_duel(&g,&a.duel,s);
        else if(page<=MONEY || (page>=TRIAL_PC && page<=APPLIANCE))hud_records(&a,s);
        else if(page<=MOVE || page>=EGG_PARTY)hud_pack(&a.pack,true,a.seconds,s);
        else if(page<=SELECT)hud_practice(&a,&g,s);
        else if(page<=CONGRATS)scene_growth(&g,&a,s);
        else scene_duel(&g,&a.duel,s);
        uint32_t draw=TICKS_READ()-now-update;
        if(page>SELECT && page<=CONGRATS)hud_growth(&a,s);
        else if(!coach_review && ((page>=SINGLE && page<=RETURN) || page>=RAIN))hud_duel(&a.duel,s);
        uint32_t work=TICKS_READ()-now;
        assert(!audio_starves());
        if(trace) {
            heap_stats_t stats;
            sys_get_heap_stats(&stats);
            float scale=10000.f/TICKS_PER_SECOND;
            uint32_t values[]={sweep<0?page:g.cue,elapsed,work*scale,update*scale,draw*scale,(work-update-draw)*scale,stats.free>>11};
            if(fx_index) {
                values[0]=selection<0?1024+fx_index:2048+selection;
                unsigned progress=(unsigned)(1000*a.duel.elapsed/a.duel.duration);
                if(a.duel.battle.event.kind!=BE_USED)progress+=1000;
                else if(move_fx_has_charge(fx_index))
                    progress=a.duel.fx.charge?progress*28/100:280+progress*72/100;
                values[3]=progress;
            }
            uint16_t *px=s->buffer;
            for(int k=0;k<7;k++)for(int i=0;i<12;i++) {
                uint16_t c=values[k]&(1u<<i)?0xffff:1;
                for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                    px[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
            }
        }
        elapsed++;
        display_show(s);
    }
}
