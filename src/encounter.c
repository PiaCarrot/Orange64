// Field encounters. The tables are generated from IslandWalker and shared
// with the Pokédex. This file follows TryWildEncounter, Fish and the
// wild-only initialisation in engine/battle/core.asm.
#include "encounter.h"
#include "battle.h"
#include "world.h"
#include "deep.h"
#include "trainers.h"
#include "challengers.h"
#include <stddef.h>

typedef struct { uint16_t day,night; uint8_t level,limit; } FishSlot;
typedef struct { uint16_t species; uint8_t level,limit; } FieldSlot;
typedef struct { uint16_t species; uint8_t periods; } TreeSleep;
typedef struct { uint8_t landmark,fish,tree,rock,sky,depths; } FieldArea;
typedef struct { uint16_t first,count; } FieldRange;
#include "encounter_tables.inc"
_Static_assert(sizeof(met_names)/sizeof(*met_names)<=0xfe,
               "Caught-location IDs 254 and 255 are reserved for gifts and events");
_Static_assert(sizeof(field_trainers)/sizeof(*field_trainers)==CH_ORDINARY,
               "Register new field trainer groups in challengers.c and CH_EXTRA_ORDINARY");

const EncounterTrainer *encounter_trainers(int area,unsigned *count) {
    const FieldRange *r=area==ENCOUNTER_MIKAN_GYM?field_ranges+AREAS:
        (unsigned)area<AREAS?field_ranges+area:NULL;
    if (count) *count=r?r->count:0;
    return r && r->count?field_trainers+r->first:NULL;
}

unsigned encounter_story(int story,bool challenge) {
    return (unsigned)story<ENCOUNTER_STORIES?story_trainers[story][challenge]:UINT16_MAX;
}

uint8_t encounter_landmark(int area) {
    // The 64's Hangar is an extension to Route 49.
    if (area==HANGAR) area=ROUTE;
    if (area==ENCOUNTER_MIKAN_GYM) area=MIKAN;
    return (unsigned)area<AREAS?field_areas[area].landmark:0;
}
uint8_t encounter_dive_landmark(void) {return DIVE_LANDMARK;}
const char *encounter_met_name(unsigned location) {
    if(location==0xfe)return "Gift";
    if(location==0xff)return "Event";
    return met_names[location < sizeof(met_names)/sizeof(*met_names)?location:0];
}

// FindNest compares the exact species index, including regional forms. The
// Area page also covers the permanent non-step tables, unlike temporary
// weather or ability bonuses that can replace a roll on many unrelated maps.
static bool habitat_slots(uint16_t species,int table,int period,bool surf) {
    unsigned count;
    const BdEncounter *slots=bd_wild_slots(table,period,surf,&count);
    for(unsigned i=0;i<count;i++)if(slots[i].species==species)return true;
    return false;
}
static bool habitat_land(uint16_t species,int area,int period) {
    if(habitat_slots(species,area,period,false))return true;
    // List possible feeder swarms without changing either feeder's state.
    if(area==PINKAN || area==ALTERING_CAVE)
        for(int block=BAG_GRASSY_BLOCK;block<=BAG_CRUNCHYBLOCK;block++) {
            int table=area==PINKAN?bd_pinkan_table(block):bd_cave_table(block);
            if(habitat_slots(species,table,period,false))return true;
        }
    return false;
}
static bool habitat_object(uint16_t species,unsigned group) {
    if(!group)return false;
    const FieldSlot *slots=field_slots[group-1];
    for(int i=0;i<5;i++)if(slots[i].species==species)return true;
    return false;
}
static bool habitat_fish(uint16_t species,int area,int period) {
    unsigned group=field_areas[area].fish;
    // A rod only needs a bank to cast from. A zero Surf rate still allows
    // fishing, but these three dry rooms inherit an unused fish group.
    if(!group || area==ALTERING_CAVE || area==CRYSTAL_GATE || area==CRYSTAL_TREASURE)return false;
    for(int rod=0;rod<3;rod++) {
        const FishSlot *slots=fish_slots[group-1][rod];
        for(int i=0;i<4;i++) {
            if((period!=IW_NITE && slots[i].day==species) ||
               ((period<0 || period==IW_NITE) && slots[i].night==species))return true;
            if(slots[i].limit==255)break;
        }
    }
    return false;
}
unsigned encounter_habitats(uint16_t species,int period,const FieldVisits *visited,
                            EncounterHabitat *out,unsigned capacity) {
    if(!out || !visited || !species || species>BD_NUM_POKEMON || period < -1 || period>IW_EVE)return 0;
    if(period==IW_EVE)period=IW_NITE;
    int first=period<0?IW_MORN:period,last=period<0?IW_NITE:period;
    unsigned count=0;
    for(int area=0;area<AREAS && count<capacity;area++) {
        if(!field_visited(visited,area) || area==HANGAR)continue;
        const FieldArea *map=field_areas+area;
        unsigned methods=0;
        int dive=bd_dive_table(area);
        for(int t=first;t<=last;t++) {
            if(habitat_land(species,area,t))methods|=HABITAT_GRASS;
            // 1F has a water table but no Surf tiles in this campaign.
            if(area!=FUKUHARA_1F && habitat_slots(species,area,t,true))methods|=HABITAT_SURF;
            if(dive>=0 && habitat_slots(species,dive,t,false))methods|=HABITAT_DIVE;
        }
        if(habitat_fish(species,area,period))methods|=HABITAT_FISH;
        if(area==MILLSWEET && (species==BD_MAGIKARP || species==BD_FEEBAS))methods|=HABITAT_POND;
        // Only island_field_input offers Headbutt and Rock Smash. The home
        // district still has its own moving shadow encounters on Route 49.
        if(area!=VALENCIA && area!=ROUTE && area!=NORTH) {
            if(habitat_object(species,map->tree))methods|=HABITAT_TREE;
            if(habitat_object(species,map->rock))methods|=HABITAT_ROCK;
        }
        if(habitat_object(species,map->sky))methods|=HABITAT_SKY;
        if(habitat_object(species,map->depths))methods|=HABITAT_DEPTHS;
        if(habitat_object(species,submerged_rocks[area]))methods|=HABITAT_DIVE_ROCK;
        if(methods)out[count++]=(EncounterHabitat){area,methods};
    }
    return count;
}

static int table_area(const EncounterContext *c) {
    if(c->submerged)return bd_dive_table(c->area);
    if(c->area==PINKAN)return bd_pinkan_table(c->swarm_block);
    return c->area==ALTERING_CAVE?bd_cave_table(c->swarm_block):c->area;
}

typedef struct {
    int ability,level;
    bool reduce;
    const PartyMon *lead;
} Field;
static Field field_traits(const Party *p);

static unsigned scan_add(uint16_t *out,unsigned n,uint16_t mon) {
    if(!mon || n>=POKESCAN_MAX_MONS)return n;
    for(unsigned i=0;i<n;i++)if(out[i]==mon)return n;
    out[n]=mon;
    return n+1;
}

// engine/items/pokescan.asm reads the slots in source order, independent
// of encounter chance, Repel, Lure, party level or the battle RNG.
unsigned encounter_scan(const EncounterContext *c,unsigned method,bool blocked,bool pond,
                        uint16_t out[POKESCAN_MAX_MONS]) {
    if(!out || !c || (unsigned)c->area>=AREAS || (unsigned)c->period>IW_NITE)return 0;
    const FieldArea *map=field_areas+c->area;
    unsigned n=0;
    if(method>=POKESCAN_BAMBOO && method<=POKESCAN_SUPER) {
        // Millsweet has a water table with zero step rate. PokeScan_Fish
        // checks the presence of the table, then MillsweetFishingCheck.
        if(c->submerged || !map->fish ||
           (c->area!=MILLSWEET && !bd_water_rate(c->area,c->period)))return 0;
        if(c->area==MILLSWEET && pond) {
            out[0]=BD_MAGIKARP;out[1]=BD_FEEBAS;
            return 2;
        }
        const FishSlot *slots=fish_slots[map->fish-1][method-POKESCAN_BAMBOO];
        for(int i=0;i<4;i++) {
            n=scan_add(out,n,c->period==IW_NITE?slots[i].night:slots[i].day);
            if(slots[i].limit==255)break;
        }
        return n;
    }
    if(method==POKESCAN_TREES || method==POKESCAN_ROCKS ||
       method==POKESCAN_SKY || method==POKESCAN_DEPTHS) {
        unsigned group=c->submerged?(method==POKESCAN_ROCKS?submerged_rocks[c->area]:0):
            method==POKESCAN_TREES?map->tree:method==POKESCAN_ROCKS?map->rock:
            method==POKESCAN_SKY?map->sky:map->depths;
        if(!group)return 0;
        const FieldSlot *slots=field_slots[group-1];
        for(int i=0;i<5;i++)n=scan_add(out,n,slots[i].species);
        return n;
    }
    if(blocked)return 0;
    int grass=table_area(c);
    if(method==POKESCAN_GRASS || method==POKESCAN_SURF) {
        bool surf=method==POKESCAN_SURF;
        if(surf && c->submerged)return 0;
        unsigned count;
        const BdEncounter *slots=bd_wild_slots(surf?c->area:grass,c->period,surf,&count);
        for(unsigned i=0;i<count;i++)n=scan_add(out,n,slots[i].species);
        return n;
    }
    // These are the non-Lure slot orders in starfall.asm and lightningrod.asm.
    static const uint16_t special[][7]={
        {BD_CLEFFA,BD_CLEFAIRY,BD_CLEFABLE,0,BD_STARYU,BD_STARMIE,0},
        {BD_PICHU,BD_ELEKID,BD_PIKACHU,BD_RAICHU,BD_CHINCHOU,BD_STUNFISK,BD_RAICHU_ALOLA}
    };
    if(method==POKESCAN_STARS) {
        if(!c->shooting_stars || c->period!=IW_NITE)return 0;
    } else if(method!=POKESCAN_ELECTRIC ||
              (!c->thunderstorm && field_traits(c->party).ability!=BD_LIGHTNINGROD))return 0;
    const uint16_t *pool=special[method==POKESCAN_ELECTRIC];
    if(bd_rate(grass,c->period))for(int i=0;i<4;i++)n=scan_add(out,n,pool[i]);
    if(!c->submerged && bd_water_rate(c->area,c->period))
        for(int i=4;i<7;i++)n=scan_add(out,n,pool[i]);
    return n;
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
    if (c->swarm_bonus || (!c->submerged && table_area(c)!=c->area)) n*=4;
    if (bag_quantity(c->bag,BAG_SHINY_CHARM)) n*=3;
    unsigned tries=1+2*(chain>20?20:chain);
    for (unsigned i=0;i<tries;i++) if ((next_value(seed)>>16)<n) return true;
    return false;
}
static void wild_traits(PartyMon *out,const Field *f,const BdSpecies *s,uint32_t *seed) {
    uint8_t *r=out->bytes;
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
}

static bool generate(PartyMon *out,const EncounterContext *c,const Field *f,
                     BdEncounter m,uint32_t *seed) {
    const BdSpecies *s=bd_species(m.species);
    if (!s || !party_generate(out,m.species,m.level,next_value(seed))) return false;
    uint8_t *r=out->bytes;
    // GenerateWildMagikarpForm uses the low five bits. Gender, Pinkan
    // coloration and the egg flag share this byte in the original record.
    if(m.species==BD_MAGIKARP)
        r[PM_FORM]=(r[PM_FORM]&~PARTY_FORM_MASK)|(byte(seed)&PARTY_FORM_MASK);
    if(c->area==PINKAN)r[PM_FORM]|=PARTY_PINK;
    r[PM_HAPPINESS]=BD_BASE_HAPPINESS;
    r[PM_PERSONALITY]&=~PARTY_SHINY;
    if (shiny(c,seed)) r[PM_PERSONALITY]|=PARTY_SHINY;
    if (c->tree)
        for (unsigned i=0;i<sizeof(tree_sleep)/sizeof(*tree_sleep);i++)
            if (m.species==tree_sleep[i].species && (tree_sleep[i].periods&(1u<<c->period)))
                r[PM_STATUS]=TREE_SLEEP_TURNS;
    wild_traits(out,f,s,seed);
    return true;
}

bool encounter_pond(PartyMon *out,const Party *party,BdEncounter fish,uint8_t form,bool shiny,uint32_t *seed) {
    if(!out || !party || !seed || (fish.species!=BD_MAGIKARP && fish.species!=BD_FEEBAS) ||
       form>PARTY_FORM_MASK)return false;
    Field f=field_traits(party);
    if(!f.level || !party_generate(out,fish.species,fish.level,next_value(seed)))return false;
    uint8_t *r=out->bytes;
    if(fish.species==BD_MAGIKARP)r[PM_FORM]=(r[PM_FORM]&~PARTY_FORM_MASK)|form;
    r[PM_HAPPINESS]=BD_BASE_HAPPINESS;
    r[PM_PERSONALITY]=(r[PM_PERSONALITY]&~PARTY_SHINY)|(shiny?PARTY_SHINY:0);
    wild_traits(out,&f,bd_species(fish.species),seed);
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
    unsigned group=c->tree?p->tree:c->submerged?submerged_rocks[c->area]:p->rock;
    if (c->repel || !group) return (BdEncounter){0};
    if (!c->lure && !c->forced && pick(seed,10)>=(c->tree?8u:4u)) return (BdEncounter){0};
    bool rare=c->lure && !pick(seed,10);
    return field_slot(group,rare?80+pick(seed,20):pick(seed,100));
}

bool encounter_generate(PartyMon *out,const EncounterContext *ctx,uint32_t *seed) {
    if (!out || !ctx || !seed || out==ctx->partner || (unsigned)ctx->period>IW_EVE ||
        (unsigned)ctx->area>=AREAS || ctx->area==HANGAR) return false;
    if (ctx->submerged && (ctx->rod || ctx->water || ctx->tree || ctx->shadow)) return false;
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
