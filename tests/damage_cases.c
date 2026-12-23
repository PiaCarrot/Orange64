// Emit a common set of battle inputs and the N64 results for iw_damage.rs.
// Include the real file to compare intermediate stage calculations without
// exporting a second damage API or changing the shipping game.
#include "../src/battle.c"
#include <assert.h>
#include <stdlib.h>

#define LENGTH(a) (sizeof(a)/sizeof(a[0]))
#define TAKE(a) ((a)[sample()%LENGTH(a)])

static uint32_t seed=3711956;
static uint32_t sample(void) {
    seed^=seed<<13;
    seed^=seed>>17;
    seed^=seed<<5;
    return seed;
}

enum { CASE_PLAIN, CASE_CHART, CASE_STAGES, CASE_ITEMS, CASE_ABILITIES, CASE_WEATHER, CASE_TERRAIN, CASE_MIXED,
       CASE_GEAR, CASE_PAIR, CASE_HIDE, CASE_BOOST, CASE_CHAIN, CASE_CONDITION, CASE_SIZE, CASE_MODES };
static const char *const modes[CASE_MODES]={"plain","chart","stages","items","abilities","weather","terrain","mixed",
    "gear","pair","hide","boost","chain","condition","size"};
static const int attacks[]={
    BD_POUND,BD_TACKLE,BD_SLASH,BD_HYPER_VOICE,BD_DOUBLE_EDGE,BD_MACH_PUNCH,BD_AURA_SPHERE,
    BD_WING_ATTACK,BD_AERIAL_ACE,BD_POISON_JAB,BD_POISON_STING,BD_EARTHQUAKE,BD_ROCK_SLIDE,
    BD_POWER_GEM,BD_BUG_BITE,BD_X_SCISSOR,BD_SHADOW_BALL,BD_SHADOW_CLAW,BD_IRON_HEAD,BD_FLASH_CANNON,
    BD_EMBER,BD_FLAMETHROWER,BD_WATER_GUN,BD_WATER_PULSE,BD_SURF,BD_VINE_WHIP,BD_LEAF_BLADE,
    BD_THUNDERBOLT,BD_THUNDERPUNCH,BD_PSYBEAM,BD_PSYCHIC_M,BD_ICE_BEAM,BD_ICE_PUNCH,
    BD_DRAGON_CLAW,BD_DRAGON_PULSE,BD_CRUNCH,BD_DARK_PULSE,BD_PLAY_ROUGH,BD_MOONBLAST
};
static const int types_available[]={BD_NORMAL,BD_FIGHTING,BD_FLYING,BD_POISON,BD_GROUND,BD_ROCK,BD_BUG,
    BD_GHOST,BD_STEEL,BD_FIRE,BD_WATER,BD_GRASS,BD_ELECTRIC,BD_PSYCHIC_TYPE,BD_ICE,BD_DRAGON,BD_DARK,BD_FAIRY};
static const int user_abilities[]={BD_ILLUMINATE,BD_ILLUMINATE,BD_HUGE_POWER,BD_HUSTLE,BD_TECHNICIAN,BD_ADAPTABILITY,
    BD_TOUGH_CLAWS,BD_SNIPER,BD_SHEER_FORCE,BD_SHARPNESS,BD_IRON_FIST,BD_RECKLESS,BD_STRONG_JAW,BD_MEGA_LAUNCHER,
    BD_OVERGROW,BD_BLAZE,BD_TORRENT,BD_SWARM,BD_STEELWORKER,BD_PERSISTANCE,BD_DRAGOON,BD_OVERCHARGED,BD_TINTED_LENS,
    BD_GUTS,BD_TOXIC_BOOST,BD_FLARE_BOOST,BD_SOLAR_POWER,BD_UNAWARE,BD_INFILTRATOR,BD_SAND_FORCE};
static const int target_abilities[]={BD_ILLUMINATE,BD_ILLUMINATE,BD_ILLUMINATE,BD_FUR_COAT,BD_MARVEL_SCALE,
    BD_THICK_FAT,BD_FILTER,BD_SOLID_ROCK,BD_MULTISCALE,BD_AURA_GUARD,BD_UNAWARE};
static const int user_items[]={0,0,BAG_CHOICE_BAND,BAG_CHOICE_SPECS,BAG_MUSCLE_BAND,BAG_WISE_GLASSES,
    BAG_PINK_BOW,BAG_POLKADOT_BOW,BAG_CHARCOAL,BAG_MYSTIC_WATER,BAG_SOFT_SAND,BAG_MAGNET,
    BAG_EXPERT_BELT,BAG_LIFE_ORB,BAG_PUNCHING_GLOVE};
static const int target_items[]={0,BAG_EVIOLITE,BAG_ASSAULT_VEST};
static const int states[]={0,0,0,BS_POISON,BS_BURN,BS_PARALYSIS};

static const int area_hits[]={BD_SURF,BD_EARTHQUAKE,BD_ROCK_SLIDE,BD_DAZZLING_GLEAM,BD_HEAT_WAVE,
    BD_HYPER_VOICE,BD_TWISTER,BD_DISCHARGE,BD_BLIZZARD,BD_ICY_WIND,BD_BULLDOZE};
static const int double_hits[]={BD_SURF,BD_WHIRLPOOL,BD_GUST,BD_TWISTER,BD_EARTHQUAKE,
    BD_STOMP,BD_BODY_SLAM,BD_DRAGON_RUSH};
static const int elements[]={BD_SOLARBEAM,BD_FLAMETHROWER,BD_EMBER,BD_SURF,BD_WATER_GUN,
    BD_BLIZZARD,BD_HEAT_WAVE,BD_THUNDERBOLT,BD_WATER_PULSE,BD_PSYSHOCK,BD_PSYSTRIKE,BD_SACRED_SWORD};
static const int accessories[][2]={
    {BD_LATIAS,BAG_SOUL_DEW},{BD_LATIOS,BAG_SOUL_DEW},{BD_CUBONE,BAG_THICK_CLUB},
    {BD_MAROWAK,BAG_THICK_CLUB},{BD_LAPRAS_PARTNER,BAG_AURORA_ORB},{BD_PIKACHU,BAG_LIGHT_BALL},
    {BD_PIKACHU_PARTNER,BAG_LIGHT_BALL},{BD_CHARMANDER,BAG_METRONOME_I}};
static const int shields[][2]={{BD_DITTO,BAG_METAL_POWDER},{BD_DITTO,BAG_MAGIC_POWDER},
    {BD_EEVEE,BAG_EEVIUM},{BD_EEVEE_PARTNER,BAG_EEVIUM},{BD_SQUIRTLE,BAG_EVIOLITE},{BD_SQUIRTLE,0}};

static const int chains[]={BD_FURY_CUTTER,BD_ROLLOUT,BD_ICE_BALL,BD_ECHOED_VOICE,BD_RAGE_FIST,
    BD_GRAV_APPLE,BD_MISTY_EXPLOSION,BD_TRUMP_CARD};
static const int conditional[]={BD_FACADE,BD_PUNISHMENT,BD_REVENGE,BD_AVALANCHE,BD_PAYBACK,
    BD_BRINE,BD_ASSURANCE,BD_WAKE_UP_SLAP,BD_SMELLINGSALT,BD_HEX,BD_VENOSHOCK,BD_INFERNAL_PARADE,
    BD_ACROBATICS,BD_KNOCK_OFF,BD_BARB_BARRAGE,BD_FREEZE_DRY};
static const int variable[]={BD_ERUPTION,BD_WATER_SPOUT,BD_WRING_OUT,BD_CRUSH_GRIP,
    BD_LOW_KICK,BD_GRASS_KNOT,BD_GYRO_BALL};
static const int targets_by_weight[]={BD_SQUIRTLE,BD_ONIX,BD_MUK,BD_LARVITAR,BD_PARASECT,
    BD_STEELIX,BD_DRAGONITE,BD_WAILORD,BD_MUNCHLAX,BD_CLEFABLE,BD_PIKACHU,BD_CUBONE};

// Index into the source battle-command list in iw_damage.rs. The command
// can set register d after DamageStats or change damage before the roll.
static int power_command(const BdMove *m) {
    switch (m->effect) {
    case BD_EFFECT_LOW_KICK:return 1;
    case BD_EFFECT_WRING_OUT:return 2;
    case BD_EFFECT_ERUPTION:return 3;
    case BD_EFFECT_TRUMP_CARD:return 4;
    case BD_EFFECT_REVENGE:return 5;
    case BD_EFFECT_PAYBACK:return 6;
    case BD_EFFECT_FACADE:return 7;
    case BD_EFFECT_SMELLINGSALT:return 8;
    case BD_EFFECT_WAKE_UP_SLAP:case BD_EFFECT_BRINE:case BD_EFFECT_ASSURANCE:
    case BD_EFFECT_GYRO_BALL:case BD_EFFECT_PUNISHMENT:return 9;
    case BD_EFFECT_ROLLOUT:return 10;
    }
    return 0;
}
static bool emit_case(unsigned serial,unsigned k,int mode) {
    Battle b={0};
    Party player={0},opponent={0};
    b.party=&player; b.enemy=&opponent;
    int a=k%2,d=a^1;
    b.index[2]=b.index[3]=ABSENT;
    bool varied=mode>=CASE_MIXED;
    int id=TAKE(attacks);
    if (mode==CASE_PAIR) id=TAKE(area_hits);
    if (mode==CASE_HIDE) id=TAKE(double_hits);
    if (mode==CASE_BOOST) id=TAKE(elements);
    if (mode==CASE_CHAIN) id=TAKE(chains);
    if (mode==CASE_CONDITION) id=TAKE(conditional);
    if (mode==CASE_SIZE) id=TAKE(variable);
    const BdMove *m=bd_move(id);
    assert(m && m->power && m->category!=BD_STATUS);
    int level=1+sample()%100;
    int attack=6+sample()%435;
    int defense=6+sample()%435;
    int boost=0,guard=0;
    if (mode==CASE_STAGES || varied) {
        boost=(int)(sample()%13)-6;
        guard=(int)(sample()%13)-6;
    }
    b.mon[a]=(BattleMon){.species=BD_CHARMANDER,.level=level,.hp=300,.max_hp=300,.ability=BD_ILLUMINATE,
        .atk=attack,.def=109,.spe=109,.spa=attack,.spd=109};
    b.mon[d]=(BattleMon){.species=BD_SQUIRTLE,.level=level,.hp=300,.max_hp=300,.ability=BD_ILLUMINATE,
        .atk=109,.def=defense,.spe=109,.spa=109,.spd=defense};
    b.effect[a].stage[ATK]=b.effect[a].stage[SPA]=boost;
    b.effect[d].stage[DEF]=b.effect[d].stage[SPD]=guard;
    b.effect[a].type[0]=b.effect[a].type[1]=BD_NORMAL;
    b.effect[d].type[0]=b.effect[d].type[1]=BD_NORMAL;
    bool crit=mode!=CASE_PLAIN && mode!=CASE_CHART && sample()%4==0;
    int screen=(mode==CASE_STAGES || varied) && sample()%4==0?24:0;
    b.team[d].light_screen=b.team[d].reflect=screen?3:0;
    if (mode==CASE_ITEMS || varied) {
        b.mon[a].item=TAKE(user_items);
        b.mon[d].item=TAKE(target_items);
    }
    if (mode==CASE_ABILITIES || varied) {
        b.mon[a].ability=TAKE(user_abilities);
        b.mon[d].ability=TAKE(target_abilities);
        b.mon[a].hp=sample()%2?100:300;
        b.mon[d].hp=sample()%2?196:300;
        b.mon[a].status=TAKE(states);
        b.mon[d].status=TAKE(states);
    }
    if (mode==CASE_WEATHER || varied) b.weather=1+sample()%6;
    if (mode==CASE_TERRAIN || varied) b.terrain=1+sample()%4;
    if (mode==CASE_CHART || mode==CASE_WEATHER || mode==CASE_TERRAIN || mode==CASE_ABILITIES || mode==CASE_ITEMS || varied) {
        b.effect[a].type[0]=sample()%2?m->type:TAKE(types_available);
        b.effect[a].type[1]=TAKE(types_available);
        b.effect[d].type[0]=TAKE(types_available);
        b.effect[d].type[1]=TAKE(types_available);
    }
    unsigned hidden=0,vanish=0;
    if (mode==CASE_PAIR) {
        b.doubles=true;
        b.index[2]=b.index[3]=1;
        b.mon[2].hp=b.mon[3].hp=300;
        b.mon[partner(d)].ability=sample()%2?BD_FRIEND_GUARD:BD_ILLUMINATE;
        b.mon[partner(a)].ability=BD_ILLUMINATE;
        b.spread=sample()%3!=0;
        if (sample()%2) b.team[d].light_screen=b.team[d].reflect=screen=24;
    }
    if (mode==CASE_GEAR) {
        const int *left=TAKE(accessories);
        const int *right=TAKE(shields);
        b.mon[a].species=left[0]; b.mon[a].item=left[1];
        b.mon[d].species=right[0]; b.mon[d].item=right[1];
        if (left[1]==BAG_METRONOME_I) {
            b.effect[a].metronome_move=id;
            b.effect[a].metronome=sample()%6;
        }
    }
    if (mode==CASE_BOOST) {
        if (sample()%2) b.mon[a].item=BAG_UTILITY_UMBRELLA;
        if (sample()%2) b.mon[d].item=BAG_UTILITY_UMBRELLA;
        if (sample()%3==0) b.mon[a].ability=BD_MEGA_SOL;
        if (sample()%5==0) b.mon[a].ability=BD_STALWART;
        b.weather=1+sample()%6;
    }
    if (mode==CASE_HIDE) {
        if (id==BD_SURF || id==BD_WHIRLPOOL) { hidden=96; vanish=BD_DIVE; }
        else if (id==BD_EARTHQUAKE) { hidden=32; vanish=BD_DIG; }
        else if (id==BD_GUST || id==BD_TWISTER) { hidden=64; vanish=sample()%2?BD_FLY:BD_BOUNCE; }
        else b.effect[d].minimized=true;
        b.effect[d].charging=vanish!=0;
        b.effect[d].locked_move=vanish;
    }
    if (mode==CASE_CHAIN) {
        b.effect[a].fury=sample()%3;
        b.effect[a].rollout=sample()%5;
        b.effect[a].curled=sample()%2;
        b.effect[a].rage_hits=sample()%7;
        b.echoed_voice=1+sample()%5;
        b.gravity=sample()%2;
        b.mon[a].pp[0]=sample()%6;
        if (sample()%3==0) b.mon[a].ability=BD_TECHNICIAN;
    }
    if (mode==CASE_CONDITION) {
        b.effect[d].acted=sample()%2;
        b.effect[d].turn_hits=sample()%2?INDIRECT_LOSS:0;
        b.effect[a].turn_hits=sample()%2?BD_PHYSICAL:0;
        if (sample()%2) b.mon[d].hp=1+sample()%150;
        if (id==BD_WAKE_UP_SLAP && sample()%2) b.mon[d].status=3;
        if (id==BD_SMELLINGSALT && sample()%2) b.mon[d].status=BS_PARALYSIS;
        if ((id==BD_VENOSHOCK || id==BD_BARB_BARRAGE) && sample()%2) b.mon[d].status=BS_POISON;
        if (id==BD_ACROBATICS && sample()%2) b.mon[a].item=0;
        if (id==BD_FREEZE_DRY && sample()%2) b.effect[d].type[0]=BD_WATER;
    }
    if (mode==CASE_SIZE) {
        b.mon[a].hp=1+sample()%300;
        b.mon[d].hp=1+sample()%300;
        b.mon[a].spe=1+sample()%500;
        b.mon[d].spe=1+sample()%500;
        if (m->effect==BD_EFFECT_LOW_KICK) {
            b.mon[d].species=TAKE(targets_by_weight);
            if (sample()%2) b.mon[d].item=BAG_FLOAT_STONE;
            if (sample()%2) b.mon[d].ability=sample()%2?BD_HEAVY_METAL:BD_LIGHT_METAL;
        }
        if (id==BD_ERUPTION && sample()%2) b.mon[d].ability=BD_DRY_SKIN;
        if (id==BD_GYRO_BALL && sample()%2) b.mon[a].item=BAG_CHOICE_SCARF;
    }
    b.acting=a; b.target=d;
    int type=move_type(&b,a,m),factor=type_factor(&b,a,d,m,type);
    if(!factor)return false; // Immunity has a separate resolution path.
    Strike x={.actor=a,.target=d,.category=m->category,.type=type,.factor=factor,.hit=1,.crit=crit,.spread=b.spread};
    int result=base_damage(&b,m,&x),multiplier=217+serial%39;
    int rolled=rollout_damage(&b,a,m,result);
    rolled=before_variation(&b.effect[d],id,rolled);
    rolled=after_variation(&b.effect[d],id,varied_damage(rolled,multiplier));
    factor=hit_factor(defense_ability(&b,a,d),type,factor);
    int ab=ability(&b,a),other=defense_ability(&b,a,d);
    int effa=adjusted_stat(&b,a,a,m->category==BD_PHYSICAL?ATK:SPA,crit,other==BD_UNAWARE,ab,false,false);
    bool physical=m->category==BD_PHYSICAL || id==BD_PSYSHOCK || id==BD_PSYSTRIKE;
    int effd=adjusted_stat(&b,d,d,physical?DEF:SPD,crit || ab==BD_STALWART,
        ab==BD_UNAWARE || id==BD_SACRED_SWORD,other,false,screen && !b.doubles && !crit && ab!=BD_INFILTRATOR);
    while(effa>255 || effd>255) {
        effa=max_i(1,effa/4);
        effd=max_i(1,effd/4);
    }
    int input[]={serial,a,level,id,m->effect,m->power,m->category|m->type,crit,b.weather,b.terrain,
        screen,attack,defense,7+boost,7+guard,b.mon[a].species,b.mon[d].species,b.mon[a].ability,
        b.mon[d].ability,b.mon[a].item,b.mon[d].item,b.mon[a].status,b.mon[d].status,b.mon[a].hp,b.mon[d].hp,
        b.effect[a].type[0],b.effect[a].type[1],b.effect[d].type[0],b.effect[d].type[1],
        multiplier,b.doubles,b.spread,b.mon[partner(d)].ability,b.effect[a].metronome,
        b.effect[d].minimized,hidden,vanish};
    for(unsigned j=0;j<LENGTH(input);j++)printf("%d ",input[j]);
    if (mode>=CASE_CHAIN) {
        int extra[]={power_command(m),b.mon[a].pp[0],b.effect[d].acted,!!b.effect[d].turn_hits,
            !!b.effect[a].turn_hits,b.gravity,b.mon[a].spe,b.mon[d].spe,b.effect[a].rollout,b.effect[a].fury,
            b.effect[a].rage_hits,b.echoed_voice,b.effect[a].curled};
        for (unsigned j=0;j<LENGTH(extra);j++) printf("%d ",extra[j]);
    }
    printf("| %d %d %d %d %d %d %d %d %s %s\n",effa,effd,variable_power(&b,m,&x),level,
           calculated_damage(&b,m,&x),factor,result,rolled,modes[mode],m->name);
    return true;
}

#include "capture_cases.inc"

int main(int argc,char **argv) {
    unsigned n=argc>1?(unsigned)atoi(argv[1]):256,serial=0;
    if (argc>2 && !strcmp(argv[2],"balls")) { capture_cases(n); return 0; }
    for(int mode=0;mode<CASE_MODES;mode++) {
        if (argc>2 && strcmp(modes[mode],argv[2])) continue;
        seed=3711956+mode;
        for(unsigned i=0;i<n;)if(emit_case(serial,i,mode)) {i++;serial++;}
    }
    return 0;
}
