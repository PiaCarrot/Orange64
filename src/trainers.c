#include "trainers.h"
#include "battle.h"
#include <stddef.h>
#include <string.h>

#include "trainers_data.inc"

// constants/trainer_data_constants.asm. The optional two-item trainer bag
// has already been pulled out into the metadata. Everything else follows
// ReadTrainerPartyMon, including little-endian species, item and move IDs.
enum {
    TR_MOVES = 1, TR_ITEM = 2, TR_ABILITY = 4, TR_EVS = 8,
    TR_FORM = 16, TR_HAPPINESS = 64
};

unsigned trainer_count(void) {
    return sizeof(trainers) / sizeof(trainers[0]);
}

const Trainer *trainer_at(unsigned i) {
    return i < trainer_count() ? &trainers[i] : NULL;
}

static uint16_t read16(const uint8_t *p) {
    return (uint16_t)(p[0] | ((unsigned)p[1] << 8));
}

static const uint8_t *team(const Trainer *t, unsigned owner) {
    const uint8_t *p = party_records + t->offset;
    return t->split ? party_records + read16(p + 2*owner) : p;
}

static unsigned stride(unsigned flags) {
    return 3u + ((flags & TR_MOVES) ? 8u : 0u) + ((flags & TR_ITEM) ? 2u : 0u)
         + ((flags & TR_EVS) ? 6u : 0u) + !!(flags & TR_ABILITY)
         + !!(flags & TR_FORM) + !!(flags & TR_HAPPINESS);
}

static unsigned owner_reward(const Trainer *t, unsigned owner) {
    const uint8_t *p = team(t, owner);
    unsigned n = owner ? t->count-t->split : t->split ? t->split : t->count;
    unsigned cls = owner ? t->partner_class : t->class_id;
    return class_rewards[cls-1] * p[1 + (n-1)*stride(*p)];
}

unsigned trainer_reward(unsigned i) {
    const Trainer *t = trainer_at(i);
    return t && !t->tournament ? owner_reward(t, 0) : 0;
}

unsigned trainer_base_reward(unsigned i) {
    // ReadMapTrainerPair adds a second product. ReadTournamentOpponents
    // instead calls ComputeTrainerReward once after the last level 100.
    const Trainer *t = trainer_at(i);
    if (!t) return 0;
    if (t->tournament) return t->doubles ? 100u * class_rewards[t->class_id-1] : 0;
    return owner_reward(t, 0) + (t->split ? owner_reward(t, 1) : 0);
}

static uint32_t draw(uint32_t *seed) {
    uint32_t x = *seed;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *seed = x;
}

// The tournament doubles picker draws three distinct entries per owner.
// Roll 0..11 and collapse 5..11 onto the ace. Reject used slots, preserving
// the remaining relative weights. Singles always take the six in order.
static unsigned pick(uint32_t *seed, unsigned *used) {
    unsigned i;
    do {
        i = draw(seed) % 12;
        if (i > 5) i = 5;
    } while (*used & (1u << i));
    *used |= 1u << i;
    return i;
}

static uint16_t original_item(uint16_t species, uint16_t item) {
    // engine/battle/mega_evolution.asm, OriginalTimelineTrainerItem.
    if (!bd_mega(species, item)) return item;
    switch (item) {
    case BD_BLASTOISINITE: return BD_RINDO_BERRY;
    case BD_DRAGALGITE: return BD_SHUCA_BERRY;
    case BD_GENGARITE: return BD_AIR_BALLOON;
    case BD_CHARIZARDITE_X: case BD_CHARIZARDITE_Y: return BD_CHARCOAL;
    default: return BD_LEFTOVERS;
    }
}

static bool member(Party *out, const Trainer *t, const uint8_t *p, unsigned flags,
                   unsigned owner, uint32_t *seed, unsigned options) {
    uint8_t level = p[0];
    uint16_t species = read16(p+1);
    p += 3;
    PartyMon mon;
    if (!party_generate(&mon, species, level, draw(seed))) return false;
    // move_mon.asm rolls an ordinary ability, nature and gender for trainers.
    // Wild-only shiny rolls and wild held-item odds do not apply.
    mon.bytes[PM_PERSONALITY] &= (uint8_t)~PARTY_SHINY;
    BattleMon m;
    party_read(&mon, &m);
    m.item = 0;
    if (flags & TR_ITEM) {
        m.item = read16(p);
        if (options & TRAINER_ORIGINAL_TIMELINE) m.item = original_item(species, m.item);
        p += 2;
    }
    if (flags & TR_MOVES) {
        for (unsigned k = 0; k < BD_MOVE_SLOTS; ++k, p += 2) {
            m.move[k] = read16(p);
            const BdMove *move = bd_move(m.move[k]);
            m.pp[k] = move ? move->pp : 0;
        }
    }
    if (flags & TR_ABILITY) {
        unsigned slot = *p++;
        uint8_t bits = slot == 3 ? BD_ABILITY_HIDDEN : slot == 2 ? BD_ABILITY_SLOT_2 : BD_ABILITY_SLOT_1;
        mon.bytes[PM_PERSONALITY] = (uint8_t)((mon.bytes[PM_PERSONALITY] & ~BD_ABILITY_MASK) | bits);
        m.ability = bd_species(species)->ability[bits >> 5];
        if (!m.ability) m.ability = bd_species(species)->ability[0];
    }
    if (flags & TR_EVS) {
        memcpy(m.ev, p, 6);
        p += 6;
    }
    if ((flags & TR_FORM) || species == BD_MAGIKARP) {
        unsigned form = (flags & TR_FORM) ? *p++ : draw(seed);
        mon.bytes[PM_FORM] = (uint8_t)((mon.bytes[PM_FORM] & ~PARTY_FORM_MASK) | (form & PARTY_FORM_MASK));
    }
    if (flags & TR_HAPPINESS) mon.bytes[PM_HAPPINESS] = *p;

    // GetTrainerIVs uses wOtherTrainerClass (the left class for a pair)
    // while the individual moves, abilities, EVs and held items stay local.
    if (t->challenge || (options & TRAINER_MAX_IVS)) memset(m.iv, 31, 6);
    else memcpy(m.iv, trainer_ivs[class_traits[t->class_id-1] & 127], 6);
    battle_recalc(&m);
    m.hp = m.max_hp;
    party_write(&mon, &m);

    unsigned cls = owner ? t->partner_class : t->class_id;
    const char *name = t->name;
    char first[PARTY_NAME_SIZE];
    if (t->split) {
        const char *sep = strstr(name, " & ");
        if (!sep) return false;
        if (owner) name = sep+3;
        else {
            size_t size = (size_t)(sep-name);
            if (size >= sizeof(first)) size = sizeof(first)-1;
            memcpy(first, name, size);
            first[size] = 0;
            name = first;
        }
    }
    party_owner(&mon, name, 0, (class_traits[cls-1] & 128) != 0, 0, 0);
    mon.bytes[PM_CAUGHT_BALL] = mon.bytes[PM_CAUGHT_LEVEL] = mon.bytes[PM_LOCATION] = 0;
    return party_add(out, &mon);
}

bool trainer_party_mode(unsigned i, Party *out, uint32_t seed, unsigned options) {
    const Trainer *t = trainer_at(i);
    if (!t || !out) return false;
    party_init(out);
    if (!seed) seed = 0x49574e36u;
    for (unsigned owner = 0; owner < (t->split ? 2u : 1u); ++owner) {
        const uint8_t *p = team(t, owner);
        unsigned flags = *p++, used = 0;
        unsigned n = owner ? t->count-t->split : (t->split ? t->split : t->count);
        for (unsigned slot = 0; slot < n; ++slot) {
            unsigned idx = t->tournament && t->split ? pick(&seed, &used) : slot;
            if (!member(out, t, p + stride(flags)*idx, flags, owner, &seed, options)) {
                party_init(out);
                return false;
            }
        }
    }
    return true;
}

bool trainer_party(unsigned i, Party *out, uint32_t seed) {
    return trainer_party_mode(i, out, seed, 0);
}
