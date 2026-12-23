// Party step counters and side effects from IslandWalker. A counted step is
// a map tile, independent of speed, rendering rate, or real elapsed time.
#include "care.h"
#include "battle.h"

static bool egg(const PartyMon *m) {
    return m && (m->bytes[PM_FORM] & PARTY_EGG);
}

static unsigned held(const PartyMon *m) {
    return m ? m->index[2*PM_ITEM] | (m->index[2*PM_ITEM+1] << 8) : 0;
}

static unsigned ability(const PartyMon *m) {
    const BdSpecies *s = bd_species(party_species(m));
    if (!s || egg(m)) return 0;
    unsigned a = (m->bytes[PM_PERSONALITY] >> 5) & 3;
    return a < 3 && s->ability[a] ? s->ability[a] : s->ability[0];
}

static unsigned hp(const PartyMon *m) {
    return m->bytes[PM_HP]*256u + m->bytes[PM_HP+1];
}

bool care_share_hp(Party *p, unsigned giver, unsigned recipient) {
    // MonMenu_Softboiled_MilkDrink and Softboiled_MilkDrinkFunction.
    unsigned n = (unsigned)party_count(p);
    if (giver >= n || recipient >= n || giver == recipient) return false;
    PartyMon *src = p->slot + giver, *dst = p->slot + recipient;
    if (egg(src) || egg(dst) || !bd_species(party_species(src)) ||
        !bd_species(party_species(dst))) return false;
    BattleMon user;
    party_read(src, &user);
    bool knows = false;
    for (int k = 0; k < BD_MOVE_SLOTS; ++k) {
        if (user.move[k] == BD_SOFTBOILED || user.move[k] == BD_MILK_DRINK) knows = true;
    }
    unsigned cost = user.max_hp/5;
    unsigned max = dst->bytes[PM_MAX_HP]*256u + dst->bytes[PM_MAX_HP+1];
    unsigned current = hp(dst);
    if (!knows || !cost || user.hp <= cost || user.hp > user.max_hp ||
        !current || current >= max) return false;
    user.hp -= cost;
    current += cost;
    if (current > max) current = max;
    src->bytes[PM_HP] = user.hp >> 8;
    src->bytes[PM_HP+1] = user.hp;
    dst->bytes[PM_HP] = current >> 8;
    dst->bytes[PM_HP+1] = current;
    return true;
}

// engine/items/caught_ball_effects.asm, CalculateBallHappiness.
int care_adjust(PartyMon *m, int delta) {
    if (!party_species(m) || egg(m)) return 0;
    int old = m->bytes[PM_HAPPINESS];
    unsigned ball = party_ball(m);
    if (delta > 255) delta = 255;
    if (delta < -255) delta = -255;
    if (delta > 0) {
        if (ball == BAG_LUXURY_BALL) delta *= 2;
        if (held(m) == BAG_SOOTHE_BELL) delta += delta/2;
    }
    int next = old + delta;
    if (next < 0 || ball == BAG_ROCKET_BALL) next = 0;
    if (next > 255) next = 255;
    m->bytes[PM_HAPPINESS] = next;
    return next-old;
}

int care_change(PartyMon *m, CareEvent event) {
    // data/events/happiness_changes.asm indexed by the original action ID.
    static const int8_t change[][3] = {
        {0,0,0}, {5,3,2}, {5,3,2}, {1,1,0}, {3,2,1}, {1,1,0},
        {-1,-1,-1}, {-5,-5,-10}, {-5,-5,-10},
        {1,1,1}, {3,3,1}, {5,5,2}, {1,1,1}, {3,3,1}, {10,10,4},
        {-5,-5,-10}, {-10,-10,-15}, {-15,-15,-20}, {3,3,1},
        {10,6,4}, {10,10,10}, {20,20,20}, {30,30,30}, {-30,-30,-30}
    };
    _Static_assert(sizeof change / sizeof *change == CARE_BERRY_MINUS30+1,
                   "happiness action count");
    if (!m || event < CARE_GAINLEVEL || event > CARE_BERRY_MINUS30) return 0;
    unsigned n = m->bytes[PM_HAPPINESS];
    return care_adjust(m, change[event][n < 100 ? 0 : n < 200 ? 1 : 2]);
}

int care_level_up(PartyMon *m, uint8_t landmark) {
    return care_change(m, m && m->bytes[PM_LOCATION] == landmark
                         ? CARE_GAINLEVELATHOME : CARE_GAINLEVEL);
}

int care_faint(PartyMon *m, unsigned foe_level) {
    return care_change(m, m && foe_level >= m->bytes[PM_LEVEL]+30u
                         ? CARE_BEATENBYSTRONGFOE : CARE_FAINTED);
}

uint8_t care_gym(Party *p) {
    uint8_t changed = 0;
    for (int i=0; i<party_count(p); i++) {
        PartyMon *m = &p->slot[i];
        if (hp(m) && care_change(m, CARE_GYMBATTLE)) changed |= 1u << i;
    }
    return changed;
}

void care_trade(PartyMon *m) {
    if (party_species(m) && !egg(m))
        m->bytes[PM_HAPPINESS] = party_ball(m) == BAG_ROCKET_BALL ? 0 : BD_BASE_HAPPINESS;
}

// engine/items/item_effects.asm, tmhm.asm and data/items/x_stats.asm.
int care_item(PartyMon *m, uint16_t item) {
    // TeachTMHM returns after the HM check. Only TMs and tutors award
    // HAPPINESS_LEARNMOVE, even though both kinds of disc are reusable.
    if (item >= BAG_TM_FOCUS_PUNCH && item < BAG_HM_CUT)
        return care_change(m, CARE_LEARNMOVE);
    if (item >= BAG_RAZZ_BERRY && item <= BAG_PINAP_BERRY)
        return care_change(m, CARE_BERRY_PLUS20);
    if ((item >= BAG_CORNN_BERRY && item <= BAG_BELUE_BERRY)
        || (item >= BAG_POMEG_BERRY && item <= BAG_TAMATO_BERRY))
        return care_change(m, CARE_BERRY_PLUS10);
    switch (item) {
    case BAG_HP_UP: case BAG_PROTEIN: case BAG_IRON: case BAG_CARBOS:
    case BAG_CALCIUM: case BAG_ZINC:
        return care_change(m, CARE_USEDITEM);
    case BAG_X_ATTACK: case BAG_X_DEFEND: case BAG_X_SPEED: case BAG_X_SP_ATK:
    case BAG_X_SP_DEF: case BAG_X_EVADE: case BAG_X_ACCURACY:
        return care_change(m, CARE_USEDXITEM);
    case BAG_HEAL_POWDER: case BAG_ENERGYPOWDER:
        return care_change(m, CARE_BITTERPOWDER);
    case BAG_ENERGY_ROOT: return care_change(m, CARE_ENERGYROOT);
    case BAG_REVIVAL_HERB: return care_change(m, CARE_REVIVALHERB);
    default: return 0;
    }
}

// engine/abilities/field_abilities.asm, GetEggStepAmount. Neither fainting
// nor a second party member with a warming ability changes the multiplier.
unsigned care_egg_rate(const Party *p) {
    for (int i=0; i<party_count(p); i++) {
        unsigned id = ability(&p->slot[i]);
        if (id == BD_FLAME_BODY || id == BD_MAGMA_ARMOR) return 2;
    }
    return 1;
}

unsigned care_egg_odds(unsigned compatibility, bool oval_charm) {
    static const uint8_t percent[2][4] = {{0,20,50,70}, {0,40,80,88}};
    return compatibility <= 3 ? percent[oval_charm][compatibility] : 0;
}

// engine/pokemon/breeding_species.asm, BreedingValenciaForms.
static uint16_t valencia(uint16_t id, bool local) {
    static const uint16_t regional[][2] = {
        {BD_CATERPIE, BD_CATERPIE_VALENCIA},
        {BD_ODDISH, BD_ODDISH_VALENCIA},
        {BD_BELLSPROUT, BD_BELLSPROUT_VALENCIA},
        {BD_PARAS, BD_PARAS_VALENCIA}
    };
    for (unsigned i=0; i<sizeof regional/sizeof *regional; i++)
        if (id == regional[i][0] || id == regional[i][1])
            return regional[i][local];
    return 0;
}

bool care_make_egg(PartyMon *m, bool lock_form) {
    uint16_t id = party_species(m);
    const BdSpecies *s = bd_species(id);
    if (!s || egg(m) || m->bytes[PM_LEVEL] != CARE_EGG_LEVEL) return false;
    if (lock_form && !valencia(id, false)) return false;
    uint8_t *r = m->bytes;
    unsigned pattern = id == BD_MAGIKARP ? r[PM_FORM] & PARTY_FORM_MASK : 0;
    r[PM_FORM] = (r[PM_FORM] & PARTY_FEMALE) | PARTY_EGG |
                 (lock_form ? PARTY_FORM_MASK : pattern);
    r[PM_HAPPINESS] = s->hatch_cycles;
    r[PM_HP] = r[PM_HP+1] = r[PM_STATUS] = r[PM_UNUSED] = 0;
    party_set_item(m, 0);
    party_set_nickname(m, "EGG");
    return true;
}

bool care_hatch(Party *p, unsigned slot, const CareContext *ctx) {
    if (!ctx || !ctx->name || slot >= (unsigned)party_count(p)) return false;
    PartyMon *m = &p->slot[slot];
    uint8_t *r = m->bytes;
    if (!egg(m) || r[PM_HAPPINESS]) return false;
    BattleMon b;
    party_read(m, &b);
    uint16_t form = valencia(b.species, ctx->landmark == 1 || ctx->landmark == 2);
    bool locked = form && (r[PM_FORM] & PARTY_FORM_MASK) == PARTY_FORM_MASK;
    if (form && !locked) b.species = form;
    const BdSpecies *s = bd_species(b.species);
    if (!s) return false;

    // HatchEggs and SetEggMonCaughtData. The inherited moves, PP, IVs, EVs,
    // experience, Ball, nature, ability slot and any Magikarp pattern survive.
    b.level = CARE_EGG_LEVEL;
    b.status = 0;
    battle_recalc(&b);
    b.hp = b.max_hp;
    party_write(m, &b);
    r[PM_FORM] &= ~(PARTY_EGG | (locked ? PARTY_FORM_MASK : 0));
    r[PM_UNUSED] = 0;
    r[PM_HAPPINESS] = CARE_HATCH_HAPPINESS;
    uint8_t inherited = r[PM_CAUGHT_BALL] & 0x3f;
    party_owner(m, ctx->name, ctx->trainer, ctx->female, ctx->period, ctx->landmark);
    r[PM_CAUGHT_BALL] = (r[PM_CAUGHT_BALL] & 0xc0) | inherited;
    r[PM_CAUGHT_LEVEL] = (ctx->female ? 0x80 : 0) | CARE_CAUGHT_EGG_LEVEL;
    party_set_nickname(m, s->name);
    if (b.species == BD_NIDORAN_M || b.species == BD_NIDORAN_F) {
        m->nickname[7] = b.species == BD_NIDORAN_M ? 0xef : 0xf5;
        m->nickname[8] = 0x50;
    }
    party_reconcile(p);
    return true;
}

CareStep care_step(CareState *state, Party *p, const CareContext *ctx) {
    CareStep result = {0};
    if (!state || !p || p->count > PARTY_CAPACITY) return result;
    // engine/overworld/events.asm, CountStep, followed by StepHappiness.
    state->poison++;
    if (++state->steps == 0) {
        state->happiness = (state->happiness+1) & 1;
        if (!state->happiness) {
            for (int i=0; i<p->count; i++)
                if (care_adjust(&p->slot[i], 1)) result.friendship |= 1u << i;
        }
    }
    bool instant = ctx && ctx->instant_hatch;
    if (state->steps == 128 || instant) {
        unsigned heat = care_egg_rate(p);
        for (int i=0; i<p->count; i++) {
            PartyMon *m = &p->slot[i];
            if (!egg(m)) continue;
            uint8_t *cycles = &m->bytes[PM_HAPPINESS];
            *cycles = !instant && *cycles > heat ? *cycles-heat : 0;
            if (!*cycles) result.ready |= 1u << i;
        }
        // DoEggStep updates every counter before the hatch script runs.
        if (result.ready) {
            for (int i=0; i<p->count; i++)
                if ((result.ready & (1u << i)) && care_hatch(p, i, ctx))
                    result.hatched |= 1u << i;
            return result;
        }
    }
    if (state->poison >= 4) {
        state->poison = 0;
        for (int i=0; i<p->count; i++) {
            PartyMon *m = &p->slot[i];
            uint8_t *r = m->bytes;
            unsigned health = hp(m);
            if (!(r[PM_STATUS] & BS_POISON) || !health || egg(m)) continue;
            result.poison |= 1u << i;
            // engine/events/poisonstep.asm. Bad poison keeps PSN set.
            if (health > 1) health--;
            r[PM_HP] = health >> 8;
            r[PM_HP+1] = health;
            if (health == 1) {
                r[PM_STATUS] = 0;
                result.cured |= 1u << i;
            }
        }
    }
    return result;
}

// Same caller-owned field stream as encounter.c, including a valid zero seed.
static uint32_t next_value(uint32_t *seed) {
    *seed = *seed*1664525u+1013904223u;
    return *seed;
}
static unsigned byte(uint32_t *seed) {
    return next_value(seed) >> 24;
}

uint8_t care_field_roll(const Party *p, uint32_t *seed) {
    if (!seed) return 0;
    unsigned a = byte(seed);
    if (ability(party_peek(p, 0)) == BD_SUPER_LUCK) {
        unsigned b = byte(seed);
        if (b < a) a = b;
    }
    return a;
}

uint32_t care_lucky_egg_xp(const PartyMon *m, uint32_t xp) {
    // engine/battle/experience.asm BoostExp, prior to ScaleExpByLevel.
    return !egg(m) && held(m) == BAG_LUCKY_EGG ? xp + xp/2 : xp;
}

static uint8_t replace_held(Party *p, unsigned id, unsigned from, unsigned to) {
    for (int i=0; i<party_count(p); i++) {
        PartyMon *m = &p->slot[i];
        if (party_species(m) == id && held(m) == from) {
            party_set_item(m, to);
            return 1u << i;
        }
    }
    return 0;
}

// engine/events/pokerus/pokerus.asm. Only one infection can be transmitted
// after a victory. The source checks all occupied party records here.
static uint8_t infection(Party *p, uint32_t *seed) {
    int i = 0;
    while (i < p->count && !(p->slot[i].bytes[PM_POKERUS] & 15)) i++;
    unsigned strain;
    if (i == p->count) {
        if ((next_value(seed) >> 16) >= 3) return 0;
        do i = byte(seed) & 7; while (i >= p->count);
        if (p->slot[i].bytes[PM_POKERUS] & 0xf0) return 0;
        do strain = byte(seed); while (!strain);
        if (strain & 0xf0) strain = (strain & 7)+1;
    } else {
        // 33 percent + 1 and 50 percent + 1 in the source's 255-based macro.
        if (byte(seed) >= 85 || p->count == 1) return 0;
        int step = i == p->count-1 || byte(seed) < 128 ? -1 : 1;
        strain = p->slot[i].bytes[PM_POKERUS] >> 4;
        for (;;) {
            i += step;
            if (i < 0 || i >= p->count) return 0;
            uint8_t other = p->slot[i].bytes[PM_POKERUS];
            if (!other) break;
            // The traversal in both directions tests the low two bits.
            if (!(other & 3)) return 0;
            strain = other >> 4;
        }
    }
    p->slot[i].bytes[PM_POKERUS] = (strain << 4) | ((strain & 3)+1);
    return 1u << i;
}

CareAfter care_after_win(Party *p, uint32_t *seed) {
    CareAfter result = {0};
    if (!party_count(p) || !seed) return result;
    if (byte(seed) < 16) result.juice = replace_held(p, BD_SHUCKLE, BAG_ORAN_BERRY, BAG_BERRY_JUICE);
    // ConvertRocketMailToGoldMail checks LATIOS in the executable source.
    if (byte(seed) < 64) result.mail = replace_held(p, BD_LATIOS, BAG_ROCKET_MAIL, BAG_GOLD_MAIL);
    if (result.juice || result.mail) party_reconcile(p);
    result.pokerus = infection(p, seed);
    return result;
}

uint8_t care_days(Party *p, unsigned days) {
    uint8_t cured = 0;
    for (int i=0; i<party_count(p); i++) {
        uint8_t *r = &p->slot[i].bytes[PM_POKERUS];
        unsigned remaining = *r & 15;
        if (!remaining) continue;
        if (days >= remaining) cured |= 1u << i;
        *r = (*r & 0xf0) | (days < remaining ? remaining-days : 0);
    }
    return cured;
}
