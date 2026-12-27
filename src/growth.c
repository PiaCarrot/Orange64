#include "growth.h"
#include "battle.h"
#include "teach.h"
#include <string.h>

// engine/pokemon/evolve.asm. Preserve the original table order, including
// Pikachu's special Thunderstone route and Own Tempo Rockruff's dusk branch.
static bool knows(const BattleMon *m, uint16_t move) {
    for (int i = 0; i < BD_MOVE_SLOTS; ++i)
        if (m->move[i] == move) return true;
    return false;
}

static bool knows_type(const BattleMon *m, uint16_t type) {
    for (int i = 0; i < BD_MOVE_SLOTS; ++i) {
        const BdMove *move = bd_move(m->move[i]);
        if (move && move->type == type) return true;
    }
    return false;
}

static bool ally(const Party *p, unsigned slot, uint16_t species, bool dark) {
    for (unsigned i = 0; i < (unsigned)party_count(p); ++i) {
        const PartyMon *m = &p->slot[i];
        if (i == slot || (m->bytes[PM_FORM] & PARTY_EGG)) continue;
        const BdSpecies *s = bd_species(party_species(m));
        if (!s) continue;
        if (dark ? (s->type[0] == BD_DARK || s->type[1] == BD_DARK) : s->id == species) return true;
    }
    return false;
}

static bool matches(const Party *p, unsigned slot, const BattleMon *m,
                    const BdEvolution *e, const GrowthContext *ctx) {
    const PartyMon *src = &p->slot[slot];
    unsigned value = e->param;
    bool gendered = bd_species(m->species)->gender != BD_GENDER_UNKNOWN;
    bool female = (src->bytes[PM_FORM] & PARTY_FEMALE) != 0;
    bool happy = src->bytes[PM_HAPPINESS] >= BD_HAPPINESS_TO_EVOLVE;
    unsigned time = ctx->period < 4 ? 1u << ctx->period : 0;
    bool local = e->extra != 0xff && e->extra == ctx->landmark;

    if (ctx->trade)
        return e->method == BD_EVOLVE_TRADE && (value == UINT16_MAX || m->item == value);

    if (ctx->item) {
        if (ctx->item != value) return false;
        switch (e->method) {
        case BD_EVOLVE_ITEM: return true;
        case BD_EVOLVE_ITEM_MALE: return gendered && !female;
        case BD_EVOLVE_ITEM_FEMALE: return gendered && female;
        case BD_EVOLVE_ITEM_TIME: return (time & e->extra) != 0;
        case BD_EVOLVE_ITEM_LANDMARK: return local;
        case BD_EVOLVE_ITEM_MOVE_TYPE: return knows(m, e->extra) && knows_type(m, e->other);
        default: return false;
        }
    }
    switch (e->method) {
    case BD_EVOLVE_LEVEL: return m->level >= value;
    case BD_EVOLVE_LEVEL_MALE: return gendered && !female && m->level >= value;
    case BD_EVOLVE_LEVEL_FEMALE: return gendered && female && m->level >= value;
    case BD_EVOLVE_LEVEL_TIME: return m->level >= value && (time & e->extra);
    case BD_EVOLVE_LEVEL_LANDMARK: return m->level >= value && local;
    case BD_EVOLVE_LEVEL_RAIN: return m->level >= value && ctx->rain;
    case BD_EVOLVE_STAT: {
        unsigned comparison = m->atk < m->def ? BD_ATK_LT_DEF :
                              m->atk > m->def ? BD_ATK_GT_DEF : BD_ATK_EQ_DEF;
        return m->level >= e->extra && comparison == value;
    }
    case BD_EVOLVE_HAPPINESS: return happy;
    case BD_EVOLVE_HAPPINESS_TIME:
        return happy && time && value == ((time & (BD_MORN | BD_DAY)) ? BD_TR_MORNDAY : BD_TR_EVENITE);
    case BD_EVOLVE_HAPPINESS_MOVE_TYPE: return happy && knows_type(m, e->param);
    case BD_EVOLVE_MOVE: return knows(m, e->param);
    case BD_EVOLVE_HOLD: return m->item == value && (time & e->extra);
    case BD_EVOLVE_PARTY: return ally(p, slot, e->param, false);
    case BD_EVOLVE_PANCHAM: return m->level >= value && ally(p, slot, 0, true);
    case BD_EVOLVE_INKAY: return m->level >= value && ctx->inverse;
    case BD_EVOLVE_COINS: return ctx->coins >= value;
    case BD_EVOLVE_CRITICAL_HITS: return m->hp && ctx->critical_hits >= value;
    // EVOLVE_NEVER is ancestry only. No supplied species uses EVOLVE_PV.
    default: return false;
    }
}

static const BdEvolution *rule(const Party *p, unsigned slot, const GrowthContext *ctx) {
    if (!ctx || (ctx->trade && ctx->item) || slot >= (unsigned)party_count(p)) return NULL;
    const PartyMon *src = p->slot + slot;
    if (src->bytes[PM_FORM] & PARTY_EGG) return NULL;
    BattleMon mon;
    party_read(src, &mon);
    // EvoStoneEffect in engine/items/item_effects.asm also checks Everstone.
    if (mon.item == BD_EVERSTONE || !mon.level || mon.level > BD_LEVEL_CAP) return NULL;
    unsigned count;
    const BdEvolution *rows = bd_evolutions(mon.species, &count);
    for (unsigned i = 0; i < count; ++i)
        if (matches(p, slot, &mon, rows+i, ctx)) return rows+i;
    return NULL;
}

uint16_t growth_evolution(const Party *p, unsigned slot, const GrowthContext *ctx) {
    const BdEvolution *e = rule(p, slot, ctx);
    return e ? e->species : BD_NO_SPECIES;
}

static bool default_name(const PartyMon *src) {
    char actual[PARTY_NAME_SIZE], expected[PARTY_NAME_SIZE];
    party_name(src, actual);
    const char *name = bd_species(party_species(src))->name;
    unsigned n = 0;
    // The original gender signs are single characters in the party font.
    bool nidoran = party_species(src) == BD_NIDORAN_M || party_species(src) == BD_NIDORAN_F;
    for (; *name && n < PARTY_NAME_SIZE-1; ++name)
        if (!nidoran || *name != ' ') expected[n++] = *name;
    expected[n] = 0;
    if (!strcmp(actual, expected)) return true;
    // Imported GBC records may retain the original all-caps spelling.
    for (unsigned i = 0; i < n; ++i)
        if (expected[i] >= 'a' && expected[i] <= 'z') expected[i] -= 'a'-'A';
    return !strcmp(actual, expected);
}

static bool give_shedinja(Party *p, unsigned slot) {
    // GiveShedinja requires a free party slot. This source has no Ball cost.
    // Copy OT, moves, IVs, EVs, personality, experience and the inherited Ball.
    if (p->count >= PARTY_CAPACITY) return false;
    PartyMon shell = p->slot[slot];
    BattleMon m;
    party_read(&shell, &m);
    m.species = BD_SHEDINJA;
    m.item = 0;
    m.status = 0;
    battle_recalc(&m);
    m.hp = m.max_hp;
    party_write(&shell, &m);
    party_set_nickname(&shell, bd_species(BD_SHEDINJA)->name);
    shell.bytes[PM_CAUGHT_LEVEL] &= 0x80;
    shell.bytes[PM_LOCATION] = 0xfe; // LANDMARK_GIFT
    return party_add(p, &shell);
}

bool growth_apply(Party *p, unsigned slot, uint16_t target, GrowthContext *ctx) {
    const BdEvolution *e = rule(p, slot, ctx);
    if (!e || e->species != target) return false;
    if (ctx->item && !bag_remove_selected(ctx->bag, ctx->item, ctx->item_row-1, 1)) return false;

    PartyMon *dst = p->slot + slot;
    BattleMon m;
    party_read(dst, &m);
    if (default_name(dst)) party_set_nickname(dst, bd_species(target)->name);
    if (e->method == BD_EVOLVE_HOLD || (e->method == BD_EVOLVE_TRADE && e->param != UINT16_MAX))
        m.item = 0;
    if (e->method == BD_EVOLVE_COINS) ctx->coins = 0;
    int delta = m.hp - m.max_hp;
    m.species = target;
    battle_recalc(&m);
    // EvolveAfterBattle adds the change in maximum HP to the old HP.
    int hp = m.max_hp + delta;
    m.hp = (uint16_t)(hp < 0 ? 0 : hp > m.max_hp ? m.max_hp : hp);
    party_write(dst, &m);
    party_reconcile(p);
    ctx->shedinja_added = target == BD_NINJASK && give_shedinja(p, slot);
    return true;
}

bool growth_sync_shedinja(Party *p, unsigned slot) {
    unsigned n = (unsigned)party_count(p);
    if (slot >= n || slot+1 >= n) return false;
    const PartyMon *src = &p->slot[slot];
    PartyMon *dst = &p->slot[n-1];
    if (party_species(src) != BD_NINJASK || party_species(dst) != BD_SHEDINJA ||
        dst->bytes[PM_LOCATION] != 0xfe || memcmp(src->ot, dst->ot, PARTY_NAME_SIZE) ||
        memcmp(src->bytes+PM_ID, dst->bytes+PM_ID, PM_PP-PM_ID)) return false;
    memcpy(dst->index+2*PM_MOVES, src->index+2*PM_MOVES, 2*BD_MOVE_SLOTS);
    memcpy(dst->bytes+PM_MOVES, src->bytes+PM_MOVES, BD_MOVE_SLOTS);
    memcpy(dst->bytes+PM_PP, src->bytes+PM_PP, BD_MOVE_SLOTS);
    party_reconcile(p);
    return true;
}

static bool mark(uint8_t *seen, uint16_t move) {
    if (!move || move > BD_NUM_ATTACKS) return false;
    uint8_t bit = (uint8_t)(1u << (move % 8));
    if (seen[move/8] & bit) return false;
    seen[move/8] |= bit;
    return true;
}

unsigned growth_moves(const PartyMon *m, int from_level, bool evolved,
                      uint16_t *out, unsigned capacity) {
    if (!m || (m->bytes[PM_FORM] & PARTY_EGG) || from_level < 0) return 0;
    BattleMon mon;
    party_read(m, &mon);
    if (!bd_species(mon.species) || !mon.level || mon.level > BD_LEVEL_CAP) return 0;
    if (!evolved && from_level >= mon.level) return 0;
    uint8_t seen[(BD_NUM_ATTACKS+8)/8] = {0};
    for (int i = 0; i < BD_MOVE_SLOTS; ++i) mark(seen, mon.move[i]);
    unsigned total = 0;
    uint16_t moves[32]; // largest supplied single-level list is 18 (Mr. Rime)
    unsigned evo_count = bd_evolution_moves(mon.species, moves);
    // LearnLevelMoves excludes evolution-only entries duplicated at level 1.
    if (evolved || from_level == 0) {
        for (unsigned i = 0; i < evo_count; ++i) {
            if (!mark(seen, moves[i]) || !evolved) continue;
            if (out && total < capacity) out[total] = moves[i];
            ++total;
        }
    }
    int first = evolved ? mon.level : from_level+1;
    for (int lvl = first; lvl <= mon.level; ++lvl) {
        unsigned count = bd_moves_at_level(mon.species, lvl, moves, 32);
        for (unsigned i = 0; i < count && i < 32; ++i) {
            if (!mark(seen, moves[i])) continue;
            if (out && total < capacity) out[total] = moves[i];
            ++total;
        }
    }
    return total;
}

unsigned growth_reminder(const PartyMon *m, uint16_t *out, unsigned capacity) {
    // engine/events/move_reminder.asm, GetRemindableMoves. Keep the original
    // list order, even when IDs repeat or levels are not strictly increasing.
    if (!m || party_is_egg(m) || !bd_species(party_species(m))) return 0;
    BattleMon mon;
    party_read(m, &mon);
    if (!mon.level || mon.level > BD_LEVEL_CAP) return 0;
    uint8_t seen[(BD_NUM_ATTACKS+8)/8] = {0};
    for (int i = 0; i < BD_MOVE_SLOTS; ++i) mark(seen, mon.move[i]);
    unsigned n = 0;
    for (unsigned i = 0; n < GROWTH_REMINDER_MAX; ++i) {
        unsigned level;
        uint16_t move = bd_level_entry(mon.species, i, &level);
        if (!move) break;
        if (level > mon.level || !mark(seen, move)) continue;
        if (out && n < capacity) out[n] = move;
        ++n;
    }
    return n;
}

bool growth_remind(Bag *bag, PartyMon *m, uint16_t move, int slot) {
    if (!bag_quantity(bag, BAG_HEART_SCALE)) return false;
    uint16_t list[GROWTH_REMINDER_MAX];
    unsigned n = growth_reminder(m, list, GROWTH_REMINDER_MAX);
    for (unsigned i = 0; i < n; ++i) {
        if (list[i] != move) continue;
        BattleMon mon;
        party_read(m, &mon);
        if (!teach_move(&mon, move, slot, false) || !bag_remove(bag, BAG_HEART_SCALE, 1))
            return false;
        party_write(m, &mon);
        return true; // MoveReminderTeachMove does not grant tutor happiness.
    }
    return false;
}

bool growth_forget(PartyMon *m, int slot) {
    // engine/events/move_deleter.asm. Shift both the runtime handles and
    // stable 16-bit indexes, keeping each move's PP and PP Up bits together.
    if (!bd_species(party_species(m)) || party_is_egg(m) || (unsigned)slot >= BD_MOVE_SLOTS)
        return false;
    BattleMon mon;
    party_read(m, &mon);
    if (!mon.move[slot] || !mon.move[0] || !mon.move[1]) return false;
    unsigned size = BD_MOVE_SLOTS-slot-1;
    uint8_t *moves = m->bytes+PM_MOVES+slot;
    uint8_t *pp = m->bytes+PM_PP+slot;
    uint8_t *ids = m->index+2*(PM_MOVES+slot);
    memmove(moves, moves+1, size);
    memmove(pp, pp+1, size);
    memmove(ids, ids+2, size*2);
    moves[size] = pp[size] = 0;
    ids[2*size] = ids[2*size+1] = 0;
    return true;
}

uint16_t growth_appliance(const PartyMon *m,unsigned appliance,int *slot) {
    // engine/events/rotom_form.asm. Replace the first appliance move
    // (including Thundershock). If missing, the first slot is used.
    static const uint16_t moves[] = {
        BD_THUNDERSHOCK, BD_OVERHEAT, BD_HYDRO_PUMP, BD_BLIZZARD, BD_AIR_SLASH, BD_LEAF_STORM
    };
    if (!m || appliance < 1 || appliance > 5) return 0;
    uint16_t species = party_species(m);
    if (party_is_egg(m) || (species != BD_ROTOM && (species < BD_ROTOM_HEAT || species > BD_ROTOM_MOW)))
        return 0;
    if (species == BD_ROTOM_HEAT + appliance-1) appliance = 0;
    BattleMon mon;
    party_read(m, &mon);
    int k = 0;
    for (; k < BD_MOVE_SLOTS; ++k) {
        unsigned i = 0;
        while (i < 6 && mon.move[k] != moves[i]) ++i;
        if (i < 6) break;
    }
    if (slot) *slot = k == BD_MOVE_SLOTS ? 0 : k;
    return moves[appliance];
}

uint16_t growth_rotom(Party *p, unsigned slot, unsigned appliance) {
    if (!p || slot >= (unsigned)party_count(p)) return 0;
    PartyMon *m = &p->slot[slot];
    int k;
    uint16_t move = growth_appliance(m,appliance,&k);
    if (!move) return 0;
    BattleMon mon;
    party_read(m,&mon);
    mon.species = move == BD_THUNDERSHOCK ? BD_ROTOM : BD_ROTOM_HEAT + appliance-1;
    mon.move[k] = move;
    mon.pp[k] = bd_move(mon.move[k])->pp;
    // SetMoveSlotPP resets boosts even if the target move was already known.
    m->bytes[PM_PP+k] = 0;
    battle_recalc(&mon);
    party_write(m, &mon);
    party_reconcile(p);
    return mon.species;
}
