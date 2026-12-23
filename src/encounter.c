// Field encounters. The tables are generated from IslandWalker and shared
// with the Pokédex. This file follows TryWildEncounter, Fish and the
// wild-only initialisation in engine/battle/core.asm.
#include "encounter.h"
#include "battle.h"
#include "world.h"
#include "trainers.h"
#include <stddef.h>

typedef struct { uint16_t day,night; uint8_t level,limit; } FishSlot;
typedef struct { uint16_t species; uint8_t level,limit; } FieldSlot;
typedef struct { uint16_t species; uint8_t periods; } TreeSleep;
typedef struct { uint8_t landmark,fish,tree,rock,sky,depths; } FieldArea;
typedef struct { uint8_t first,count; } FieldRange;
#include "encounter_tables.inc"

const EncounterTrainer *encounter_trainers(int area,unsigned *count) {
    const FieldRange *r=area==ENCOUNTER_MIKAN_GYM?field_ranges+AREAS:
        (unsigned)area<AREAS?field_ranges+area:NULL;
    if (count) *count=r?r->count:0;
    return r && r->count?field_trainers+r->first:NULL;
}

unsigned encounter_story(int story,bool challenge) {
    return (unsigned)story<ENCOUNTER_STORIES?story_trainers[story][challenge]:UINT8_MAX;
}

uint8_t encounter_landmark(int area) {
    // The 64's Hangar is an extension to Route 49.
    if (area==HANGAR) area=ROUTE;
    if (area==ENCOUNTER_MIKAN_GYM) area=MIKAN;
    return (unsigned)area<AREAS?field_areas[area].landmark:0;
}

static int table_area(const EncounterContext *c) {
    return c->area==ALTERING_CAVE?bd_cave_table(c->swarm_block):c->area;
}

static uint32_t next_value(uint32_t *seed) {
    // This stream is distinct from party_generate's IV/personality stream.
    // Seed zero is valid. Callers own the state across failed steps.
    *seed=*seed*1664525u+1013904223u;
    return *seed;
}
static unsigned pick(uint32_t *seed,unsigned count) {
    unsigned bound=65536u-65536u%count,v;
    do v=next_value(seed)>>16; while (v>=bound);
    return v%count;
}
static unsigned byte(uint32_t *seed) {
    return next_value(seed)>>24;
}
static unsigned twice(unsigned rate) {
    return rate<128?rate*2:255;
}

typedef struct {
    int ability,level;
    bool reduce;
    const PartyMon *lead;
} Field;
static Field field_traits(const Party *p) {
    Field f={0};
    for (int i=0;i<party_count(p);i++) {
        const PartyMon *raw=party_peek(p,i);
        BattleMon m;
        party_read(raw,&m);
        if (m.item==BAG_CLEANSE_TAG || m.item==BAG_PURE_INCENSE) f.reduce=true;
        if ((raw->bytes[PM_FORM]&PARTY_EGG) || !bd_species(m.species)) continue;
        // GetLeadAbility uses slot zero, even when fainted. Repel and
        // Intimidate use SetBattlerLevel, the first conscious member.
        if (!i) { f.lead=raw; f.ability=m.ability; }
        if (!f.level && m.hp) f.level=m.level;
    }
    return f;
}

static unsigned rate_for(const EncounterContext *c,const Field *f,int level) {
    unsigned pct=c->water?bd_water_rate(c->area,c->period):bd_rate(table_area(c),c->period);
    unsigned rate=pct*255/100; // macros/data.asm, "percent"
    if (c->music==ENCOUNTER_MARCH) rate*=2;
    if (c->music==ENCOUNTER_LULLABY) rate/=2;
    if (f->reduce) rate/=2;
    if (c->lure) rate=twice(rate);
    bool halve=false;
    switch (f->ability) {
    case BD_ARENA_TRAP: case BD_ILLUMINATE: rate=twice(rate); break;
    case BD_STENCH: case BD_WHITE_SMOKE: halve=true; break;
    case BD_SAND_VEIL: halve=c->sandstorm; break;
    case BD_INTIMIDATE: case BD_KEEN_EYE: halve=f->level>=level+5; break;
    }
    return halve && rate>1?rate/2:rate;
}

static BdEncounter map_roll(const EncounterContext *c,uint32_t *seed) {
    return bd_wild_roll(table_area(c),c->period,c->water,c->lure,pick(seed,100));
}
static BdEncounter steps(const EncounterContext *c,const Field *f,uint32_t *seed,bool *star) {
    BdEncounter m=map_roll(c,seed);
    if (!m.species) return m;
    unsigned rate=rate_for(c,f,m.level);
    int type=-1;
    switch (f->ability) {
    case BD_PRESSURE: case BD_HUSTLE: case BD_VITAL_SPIRIT:
        if (!(byte(seed)&1) && m.level<BD_LEVEL_CAP) m.level++;
        break;
    case BD_STATIC:type=BD_ELECTRIC;break;
    case BD_FLASH_FIRE:type=BD_FIRE;break;
    case BD_MAGNET_PULL:type=BD_STEEL;break;
    }
    if (type>=0 && byte(seed)<128) {
        int area=table_area(c);
        unsigned n=bd_wild_weight(area,c->period,c->water,c->lure,type);
        if (n) m=bd_wild_select(area,c->period,c->water,c->lure,type,pick(seed,n));
    }
    if (!c->forced && byte(seed)>=rate) return (BdEncounter){0};
    // Starfall takes precedence over Lightningrod. Replacements retain
    // the selected level. A thunderstorm and Lightningrod share one roll.
    unsigned rare=c->lure?95:99;
    if (c->shooting_stars && c->period==IW_NITE && pick(seed,100)<20) {
        unsigned r=pick(seed,100);
        *star=true;
        if (c->water) m.species=r<rare?BD_STARYU:BD_STARMIE;
        else m.species=r<(c->lure?47u:49u)?BD_CLEFFA:r<rare?BD_CLEFAIRY:BD_CLEFABLE;
    } else if ((f->ability==BD_LIGHTNINGROD || c->thunderstorm) && pick(seed,100)<20) {
        unsigned r=pick(seed,100),cut=c->lure?35:40;
        if (c->water) m.species=r<2*cut?BD_CHINCHOU:r<rare?BD_STUNFISK:BD_RAICHU_ALOLA;
        else m.species=r<cut?BD_PICHU:r<2*cut?BD_ELEKID:r<rare?BD_PIKACHU:BD_RAICHU;
    }
    if (c->repel && m.level<f->level) return (BdEncounter){0};
    return m;
}

// FishGroups uses inclusive cumulative byte thresholds, unlike encounter
// rate checks. The map metadata selects Shore, Ocean, Jungle or Pond.
static BdEncounter fish(const EncounterContext *c,uint32_t *seed) {
    if (c->repel || (c->rod!=BAG_BAMBOO_ROD && c->rod!=BAG_GOOD_ROD &&
        c->rod!=BAG_SUPER_ROD)) return (BdEncounter){0};
    if (!c->forced && !c->lure && byte(seed)>=128) return (BdEncounter){0};
    unsigned r=c->lure && !pick(seed,10)?205+pick(seed,51):byte(seed);
    int rod=c->rod==BAG_BAMBOO_ROD?0:c->rod==BAG_GOOD_ROD?1:2;
    int group=field_areas[c->area].fish;
    if (!group) return (BdEncounter){0};
    const FishSlot *slots=fish_slots[group-1][rod];
    for (int i=0;i<4;i++) if (r<=slots[i].limit)
        return (BdEncounter){c->period>=IW_NITE?slots[i].night:slots[i].day,slots[i].level};
    return (BdEncounter){0};
}

static bool shiny(const EncounterContext *c,uint32_t *seed) {
    // The fishing script increments the chain before GenerateShininess.
    unsigned chain=c->rod?1u+c->fishing_chain:0;
    if (chain>=100) return true;
    unsigned n=BD_SHINY_NUMERATOR;
    if (c->swarm_bonus || table_area(c)!=c->area) n*=4;
    if (bag_quantity(c->bag,BAG_SHINY_CHARM)) n*=3;
    unsigned tries=1+2*(chain>20?20:chain);
    for (unsigned i=0;i<tries;i++) if ((next_value(seed)>>16)<n) return true;
    return false;
}
static bool generate(PartyMon *out,const EncounterContext *c,const Field *f,
                     BdEncounter m,uint32_t *seed) {
    const BdSpecies *s=bd_species(m.species);
    if (!s || !party_generate(out,m.species,m.level,next_value(seed))) return false;
    uint8_t *r=out->bytes;
    r[PM_HAPPINESS]=BD_BASE_HAPPINESS;
    r[PM_PERSONALITY]&=~PARTY_SHINY;
    if (shiny(c,seed)) r[PM_PERSONALITY]|=PARTY_SHINY;
    if (c->tree)
        for (unsigned i=0;i<sizeof(tree_sleep)/sizeof(*tree_sleep);i++)
            if (m.species==tree_sleep[i].species && (tree_sleep[i].periods&(1u<<c->period)))
                r[PM_STATUS]=TREE_SLEEP_TURNS;
    bool bonus=f->ability==BD_COMPOUNDEYES || f->ability==BD_SUPER_LUCK;
    unsigned item=pick(seed,100);
    party_set_item(out,item<(bonus?60u:50u)?s->item[0]:item<(bonus?80u:55u)?s->item[1]:0);
    if (f->ability==BD_SYNCHRONIZE && !(byte(seed)&1)) {
        BattleMon mon;
        party_read(out,&mon);
        mon.nature=f->lead->bytes[PM_PERSONALITY]&31;
        battle_recalc(&mon);
        party_write(out,&mon);
    } else if (f->ability==BD_CUTE_CHARM && s->gender && s->gender<BD_GENDER_F100) {
        const BdSpecies *lead=bd_species(party_species(f->lead));
        if (lead->gender!=255 && pick(seed,3)) {
            bool female=lead->gender==BD_GENDER_F100 ||
                (lead->gender && (f->lead->bytes[PM_FORM]&PARTY_FEMALE));
            if (female) r[PM_FORM]&=~PARTY_FEMALE;
            else r[PM_FORM]|=PARTY_FEMALE;
        }
    }
    return true;
}

static BdEncounter field_slot(unsigned group,unsigned roll) {
    if (!group || roll>=100) return (BdEncounter){0};
    const FieldSlot *slots=field_slots[group-1];
    for (int i=0;i<5;i++) if (roll<slots[i].limit)
        return (BdEncounter){slots[i].species,slots[i].level};
    return (BdEncounter){0};
}

BdEncounter encounter_shadow_at(int area,unsigned kind,unsigned roll) {
    if ((unsigned)area>=AREAS) return (BdEncounter){0};
    const FieldArea *p=field_areas+area;
    return field_slot(kind==SHADOW_SKY?p->sky:kind==SHADOW_DEPTHS?p->depths:0,roll);
}
BdEncounter encounter_shadow(unsigned kind,unsigned roll) {
    return encounter_shadow_at(ROUTE,kind,roll);
}

// SelectShadowMon skips RollTreeRockEncounter. Repel does not suppress
// a visible shadow. Lure always selects its upper 20% of slots, but only
// has a one-in-ten chance of doing that for Headbutt and Rock Smash.
static BdEncounter field_roll(const EncounterContext *c,uint32_t *seed) {
    if (c->shadow) {
        if ((c->water?SHADOW_DEPTHS:SHADOW_SKY)!=c->shadow) return (BdEncounter){0};
        return encounter_shadow_at(c->area,c->shadow,c->lure?80+pick(seed,20):pick(seed,100));
    }
    const FieldArea *p=field_areas+c->area;
    unsigned group=c->tree?p->tree:p->rock;
    if (c->repel || !group) return (BdEncounter){0};
    if (!c->lure && !c->forced && pick(seed,10)>=(c->tree?8u:4u)) return (BdEncounter){0};
    bool rare=c->lure && !pick(seed,10);
    return field_slot(group,rare?80+pick(seed,20):pick(seed,100));
}

bool encounter_generate(PartyMon *out,const EncounterContext *ctx,uint32_t *seed) {
    if (!out || !ctx || !seed || out==ctx->partner || (unsigned)ctx->period>IW_EVE ||
        (unsigned)ctx->area>=AREAS || ctx->area==HANGAR) return false;
    unsigned triggers=!!ctx->shadow+ctx->tree+ctx->rock;
    if (triggers>1 || (triggers && ctx->rod)) return false;
    if (ctx->sweet_scent && (triggers || ctx->rod ||
        !(ctx->water?bd_water_rate(ctx->area,ctx->period):bd_rate(table_area(ctx),ctx->period))))return false;
    Field f=field_traits(ctx->party);
    if (!f.level) return false;
    bool star=false;
    // SweetScentEncounter calls ChooseWildEncounter directly. Lure is
    // part of that table lookup. The subsequent step-rate, weather,
    // ability overrides and Repel checks belong to TryWildEncounter.
    BdEncounter mon=triggers?field_roll(ctx,seed):ctx->rod?fish(ctx,seed):
        ctx->sweet_scent?map_roll(ctx,seed):steps(ctx,&f,seed,&star);
    if (!mon.species) return false;
    // PreparePartnerWildEncounter draws a second member from the local
    // table without replaying Repel, the ability overrides or the step roll.
    BdEncounter partner={0};
    if (ctx->partner && !star && !ctx->rod && !triggers) partner=map_roll(ctx,seed);
    PartyMon first,second={0};
    if (!generate(&first,ctx,&f,mon,seed)) return false;
    if (partner.species && !generate(&second,ctx,&f,partner,seed)) return false;
    *out=first;
    if (ctx->partner) *ctx->partner=second;
    if (ctx->starfall) *ctx->starfall=star;
    return true;
}
