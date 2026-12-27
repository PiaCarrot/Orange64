// Exercise the same command helpers as an N64 bout. Including battle.c
// exposes internal stages to the optional original-ROM test only.
#include <assert.h>
#include "../src/battle.c"

static Battle b;

static void pair(int side,int ab) {
    memset(&b,0,sizeof b);
    b.index[2]=b.index[3]=BATTLE_NO_SLOT;
    b.acting=side;
    b.target=side^1;
    for (int i=0;i<2;i++) {
        b.mon[i].species=BD_CHARMANDER;
        b.mon[i].hp=b.mon[i].max_hp=100;
        b.mon[i].ability=i==side?ab:BD_ILLUMINATE;
    }
}

static void brackets(int side) {
    // Look up every runtime move in the original ROM, including the
    // second page of indexes and both positive and negative brackets.
    for (int boost=0;boost<2;boost++) {
        int ab=boost?BD_PRANKSTER:BD_ILLUMINATE;
        pair(side,ab);
        for (int id=1;id<=BD_NUM_ATTACKS;id++) {
            const BdMove *m=bd_move(id);
            if (m) printf("priority %d %d %d | %d\n",side,ab,id,priority(&b,side,m));
        }
    }
}

// The original substatus bits are shared by Fly and Bounce (64),
// Dig (32) and the submerged or vanishing moves (96).
static const int hide[][2]={{0,0},{BD_FLY,64},{BD_BOUNCE,64},{BD_DIG,32},
                            {BD_DIVE,96},{BD_PHANTOM_FORCE,96},{BD_SHADOW_FORCE,96}};

static void grounding(int side) {
    for (int flags=0;flags<64;flags++) {
        int ab=flags&1?BD_LEVITATE:BD_ILLUMINATE;
        pair(side,ab);
        BattleEffects *e=b.effect+side;
        e->type[0]=e->type[1]=flags&2?BD_FLYING:BD_NORMAL;
        e->ingrain=!!(flags&4);
        e->magnet=!!(flags&8);
        e->roost=!!(flags&16);
        b.gravity=!!(flags&32);
        for (unsigned k=0;k<sizeof(hide)/sizeof(*hide);k++) {
            e->charging=!!hide[k][0];
            e->locked_move=hide[k][0];
            printf("ground %d %d %d %d %d %d %d %d | %d\n",side,ab,e->type[0],e->ingrain,
                   e->magnet,e->roost,b.gravity,hide[k][1],terrain_grounded(&b,side));
        }
    }
}

static void hiding(int side) {
    static const int moves[]={BD_TACKLE,BD_EARTHQUAKE,BD_FISSURE,BD_MAGNITUDE,BD_SKY_UPPERCUT,
                              BD_GUST,BD_WHIRLWIND,BD_THUNDER,BD_HURRICANE,BD_TWISTER,
                              BD_SURF,BD_WHIRLPOOL,BD_SWIFT,BD_SHADOW_BALL};
    for (unsigned i=0;i<sizeof(hide)/sizeof(*hide);i++) {
        pair(side,BD_ILLUMINATE);
        b.weather=BW_SAND;
        b.effect[side].charging=!!hide[i][0];
        b.effect[side].locked_move=hide[i][0];
        weather_turn(&b,side);
        printf("weather %d %d %d %d | %d\n",side,BD_ILLUMINATE,hide[i][0],hide[i][1],
               b.mon[side].hp==b.mon[side].max_hp);
        for (int lock=0;lock<2;lock++) for (unsigned j=0;j<sizeof(moves)/sizeof(*moves);j++) {
            pair(side,BD_ILLUMINATE);
            int foe=side^1;
            b.effect[side].lock_on=lock;
            b.effect[side].lock_target=foe;
            b.effect[foe].charging=!!hide[i][0];
            b.effect[foe].locked_move=hide[i][0];
            // Use an all-zero stream so ordinary accuracy always succeeds.
            // The GBC comparison stops at the two hiding checks. Bit 0
            // reports a hit. Bit 1 reports an unspent Lock-On mark.
            bool landed=hit(&b,bd_move(moves[j]));
            printf("hiding %d %d %d %d %d %d | %d\n",side,BD_ILLUMINATE,hide[i][0],hide[i][1],
                   moves[j],lock,landed+2*!!b.effect[side].lock_on);
        }
    }
}

static void sleep_checks(int side) {
    static const int abilities[]={BD_ILLUMINATE,BD_CACOPHONY,BD_SOUNDPROOF,BD_SWEET_VEIL,
                                  BD_LEAF_GUARD,BD_INSOMNIA,BD_VITAL_SPIRIT,BD_EARLY_BIRD};
    for (unsigned j=0;j<sizeof(abilities)/sizeof(*abilities);j++) {
        int ab=abilities[j];
        for (int noise=0;noise<2;noise++) for (int sun=0;sun<2;sun++) {
            pair(side,ab);
            b.weather=sun?BW_SUN:BW_CLEAR;
            b.effect[side^1].uproar=noise;
            printf("yawn %d %d %d %d | %d\n",side,ab,noise,b.weather,
                   !status_blocked(&b,side^1,side,BS_SLEEP,true));
        }
    }
    for (int left=1;left<=3;left++) for (int hit=0;hit<2;hit++) {
        pair(side,BD_ILLUMINATE);
        b.effect[side].uproar=left;
        end_uproar(&b,side,hit);
        printf("uproar %d %d %d %d | %d\n",side,b.mon[side].ability,left,hit,b.effect[side].uproar);
    }
}

static void speed_cases(int side) {
    static const int abilities[]={BD_ILLUMINATE,BD_CHLOROPHYLL,BD_SWIFT_SWIM,
                                  BD_SLUSH_RUSH,BD_SAND_RUSH,BD_SURGE_SURFER,BD_QUICK_FEET};
    static const int raw[]={1,59,100,219,321,499,500};
    static const int status[]={0,BS_PARALYSIS,BS_FREEZE,BS_BURN,BS_POISON,3};
    for (unsigned j=0;j<sizeof(abilities)/sizeof(*abilities);j++) {
        int ab=abilities[j];
        pair(side,ab);
        for (int stage=0;stage<=12;stage++) for (int w=BW_CLEAR;w<=BW_FOG;w++) {
            for (unsigned k=0;k<sizeof(status)/sizeof(*status);k++) {
                unsigned n=stage+2*w+3*k+j;
                int speed=raw[n%(sizeof(raw)/sizeof(*raw))];
                b.mon[side].spe=speed;
                b.mon[side].status=status[k];
                b.effect[side].stage[SPE]=stage-6;
                b.terrain=n&2?BT_ELECTRIC:BT_NONE;
                b.weather=w;
                b.team[side].tailwind=n&1;
                printf("speed %d %d %d %d %d %d %d %d | %d\n",side,ab,speed,stage+1,
                       status[k],w,b.terrain==BT_ELECTRIC,b.team[side].tailwind,battle_speed(&b,side,true));
            }
        }
    }
}

// Recover the ordinary CheckHit threshold by trying every possible byte.
// A threshold of 255 is an automatic hit and must leave the RNG untouched.
static void accuracy_cases(int s) {
    enum { GRAV=1, DONE=2, OTHER=4, CONFUSED=8, IDENTIFIED=16,
           MIRACLE=32, NO_LENS=64, NO_POWDER=128 };
    static const struct {
        int move,attacker,defender,user_item,target_item,weather,flags;
    } cases[]={
        {BD_ROCK_SLIDE,0,0,0,0,0,0},
        {BD_FIRE_BLAST,0,0,BAG_WIDE_LENS,0,0,0},
        {BD_FIRE_BLAST,0,0,BAG_WIDE_LENS,0,0,NO_LENS},
        {BD_FOCUS_BLAST,0,0,BAG_ZOOM_LENS,0,0,0},
        {BD_FOCUS_BLAST,0,0,BAG_ZOOM_LENS,0,0,DONE},
        {BD_FOCUS_BLAST,0,0,BAG_ZOOM_LENS,0,0,DONE|OTHER},
        {BD_TACKLE,0,0,0,BAG_BRIGHTPOWDER,0,0},
        {BD_TACKLE,0,0,0,BAG_BRIGHTPOWDER,0,NO_POWDER},
        {BD_SING,BD_COMPOUNDEYES,0,BAG_WIDE_LENS,BAG_BRIGHTPOWDER,BW_FOG,GRAV},
        {BD_ROCK_SLIDE,BD_HUSTLE,BD_SAND_VEIL,BAG_ZOOM_LENS,BAG_LAX_INCENSE,BW_SAND,DONE},
        {BD_FIRE_SPIN,BD_HUSTLE,BD_SNOW_CLOAK,BAG_ZOOM_LENS,BAG_BRIGHTPOWDER,BW_HAIL,DONE|GRAV},
        {BD_THUNDER,0,BD_SNOW_CLOAK,BAG_WIDE_LENS,BAG_LAX_INCENSE,BW_SNOW,0},
        {BD_THUNDER,0,0,BAG_WIDE_LENS,BAG_BRIGHTPOWDER,BW_SUN,0},
        {BD_HURRICANE,BD_COMPOUNDEYES,BD_TANGLED_FEET,BAG_ZOOM_LENS,0,BW_SUN,DONE|CONFUSED},
        {BD_HYDRO_PUMP,0,BD_TANGLED_FEET,0,0,BW_FOG,0},
        {BD_ZAP_CANNON,0,BD_TANGLED_FEET,0,BAG_BRIGHTPOWDER,BW_FOG,CONFUSED},
        {BD_SPORE,0,BD_WONDER_SKIN,BAG_WIDE_LENS,0,0,0},
        {BD_SAND_ATTACK,BD_MOLD_BREAKER,BD_WONDER_SKIN,0,0,0,0},
        {BD_GUNK_SHOT,BD_UNAWARE,0,0,0,0,0},
        {BD_SING,0,BD_UNAWARE,BAG_WIDE_LENS,BAG_BRIGHTPOWDER,0,0},
        {BD_SACRED_SWORD,0,0,0,BAG_BRIGHTPOWDER,0,0},
        {BD_TACKLE,BD_MINDS_EYE,0,0,0,BW_FOG,0},
        {BD_ROCK_SLIDE,0,0,BAG_ZOOM_LENS,BAG_LAX_INCENSE,0,DONE|IDENTIFIED},
        {BD_HYDRO_PUMP,0,0,0,0,0,MIRACLE},
        {BD_THUNDER,0,0,0,0,BW_SUN,0},
        {BD_HURRICANE,0,0,0,0,BW_SUN,0},
        {BD_HURRICANE,BD_CLOUD_NINE,0,BAG_WIDE_LENS,0,BW_SUN,0},
        {BD_SAND_ATTACK,BD_MOLD_BREAKER,BD_WONDER_SKIN,0,BAG_ABILITY_SHIELD,0,0},
        {BD_GUNK_SHOT,BD_MOLD_BREAKER,BD_SAND_VEIL,0,0,BW_SAND,0},
        {BD_ZAP_CANNON,BD_MOLD_BREAKER,BD_TANGLED_FEET,0,0,0,CONFUSED},
        {BD_HYDRO_PUMP,BD_COMPOUNDEYES,BD_NEUTRALIZING_GAS,0,0,0,0},
        {BD_HYDRO_PUMP,BD_COMPOUNDEYES,BD_NEUTRALIZING_GAS,BAG_ABILITY_SHIELD,0,0,0},
    };
    uint32_t seeds[256]={0};
    for (uint32_t seed=1,missing=256;missing;seed++) {
        assert(seed<1000000);
        b.rng=seed;
        int roll=byte_roll(&b);
        if (!seeds[roll]) {seeds[roll]=seed;missing--;}
    }
    int d=s^1;
    for (unsigned i=0;i<sizeof cases/sizeof *cases;i++) {
        int flags=cases[i].flags;
        pair(s,cases[i].attacker?cases[i].attacker:BD_ILLUMINATE);
        if (cases[i].defender) b.mon[d].ability=cases[i].defender;
        const BdMove *m=bd_move(cases[i].move);
        b.move=m->id;
        b.mon[s].item=cases[i].user_item;
        b.mon[d].item=cases[i].target_item;
        b.weather=cases[i].weather;
        b.gravity=!!(flags&GRAV);
        b.effect[d].acted=!!(flags&DONE);
        b.choice[d].action=flags&OTHER?BATTLE_ITEM:BATTLE_MOVE;
        b.effect[d].confused=!!(flags&CONFUSED);
        b.effect[d].identified=!!(flags&IDENTIFIED);
        b.effect[d].miracle=!!(flags&MIRACLE);
        b.effect[s].embargo=!!(flags&NO_LENS);
        b.effect[d].embargo=!!(flags&NO_POWDER);
        for (int a=-6;a<=6;a++) for (int e=-6;e<=6;e++) {
            b.effect[s].stage[ACC]=a;
            b.effect[d].stage[EVA]=e;
            int hits=0,draws=0;
            for (int k=0;k<256;k++) {
                b.rng=seeds[k];
                if (hit(&b,m)) {assert(k==hits);hits++;}
                draws+=b.rng!=seeds[k];
            }
            assert((hits==256 && draws==0) || (hits>0 && hits<255 && draws==256));
            printf("accuracy %d %d %d %d %d %d %d %d %d %d %d %d | %d\n",
                   s,b.mon[s].ability,b.mon[d].ability,b.mon[s].item,b.mon[d].item,b.weather,
                   flags,m->id,m->type|m->category,m->accuracy*255/100,a+7,e+7,min_i(hits,255));
        }
    }
}

#include "battle_held.inc"
#include "battle_attack.inc"

int main(void) {
    for (int side=0;side<2;side++) {
        brackets(side);
        grounding(side);
        hiding(side);
        sleep_checks(side);
        speed_cases(side);
        accuracy_cases(side);
        held_cases(side);
        attack_cases(side);
    }
}
