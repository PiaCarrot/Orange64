#include "trainers.h"
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned story(const char *name, int id) {
    for (unsigned i = TRAINER_STORY_FIRST; i < trainer_count(); ++i) {
        const Trainer *t = trainer_at(i);
        if (!strcmp(t->name, name) && (!id || t->id == id)) return i;
    }
    assert(!"missing story trainer");
    return 0;
}

static void validate(const Trainer *t, const Party *p) {
    assert(p->count == t->count && p->species[p->count] == 0xff);
    assert(t->level > 0 && t->level <= 100 && t->count && t->count <= PARTY_CAPACITY);
    assert((t->mega_mask != 0) == (t->mega != 0));
    assert((t->split != 0) == (t->partner_class != 0));
    assert(!t->split || (t->doubles && t->split < t->count));
    unsigned highest = 0;
    for (unsigned k = 0; k < p->count; ++k) {
        const PartyMon *m = &p->slot[k];
        BattleMon b;
        party_read(m, &b);
        assert(bd_species(b.species) && b.level && b.level <= 100 && b.ability);
        if (t->tournament) assert(b.level == 100);
        if (b.level > highest) highest = b.level;
        assert(b.exp == bd_xp(b.species, b.level) && b.hp == b.max_hp && b.hp > 0 && b.nature < 25);
        assert(!party_shiny(m) && !b.status && b.move[0]);
        unsigned evs = 0;
        for (unsigned j = 0; j < 6; ++j) {
            evs += b.ev[j];
            assert(b.iv[j] <= 31 && b.ev[j] <= 252);
            if (t->challenge) assert(b.iv[j] == 31);
        }
        assert(evs <= 510);
        for (unsigned j = 0; j < 4; ++j) {
            const BdMove *mv = bd_move(b.move[j]);
            assert(mv ? mv->pp == b.pp[j] : (!b.move[j] && !b.pp[j]));
        }
        if (bd_mega(b.species, b.item)) assert(t->mega_mask & (1u << k));
    }
    assert(highest == t->level);
}

static void all_trainers(void) {
    assert(trainer_count() == 193 && !trainer_at(193) && !trainer_at(~0u));
    Party a, b;
    assert(!trainer_party(193, &a, 0) && !trainer_party(0, NULL, 1));
    unsigned tournament = 0, members = 0, double_count = 0, challenge = 0;
    for (unsigned i = 0; i < trainer_count(); ++i) {
        const Trainer *t = trainer_at(i);
        assert(t && *t->name && strlen(t->name) <= 24 && strlen(t->title) <= 24);
        assert(t->class_id && t->id);
        assert(trainer_party(i, &a, 0) && trainer_party(i, &b, 0));
        assert(!memcmp(&a, &b, sizeof(a)));
        validate(t, &a);
        tournament += t->tournament;
        double_count += t->doubles;
        challenge += t->challenge;
        if (!t->tournament) {
            assert(trainer_reward(i) > 0);
            members += t->count;
        } else assert(!trainer_reward(i));
        assert(trainer_party_mode(i, &b, i+1, true));
        validate(t, &b);
        for (unsigned j = 0; j < b.count; ++j) {
            BattleMon mon;
            party_read(&b.slot[j], &mon);
            for (unsigned k = 0; k < 6; ++k) assert(mon.iv[k] == 31);
            // Challenge IVs must not replace any of the listed held items.
            if (!t->tournament) assert(mon.item == party_item(&a.slot[j]));
        }
    }
    assert(tournament == 6 && members == 531 + 6 && double_count == 7 && challenge == 14);
}

static void tournament(void) {
    Party p;
    BattleMon b;
    assert(trainer_party(TRAINER_KUKUI, &p, 1));
    const uint16_t kukui[] = {BD_NINETALES_ALOLA, BD_TOUCANNON, BD_MAGNEZONE,
                              BD_EXEGGUTOR_ALOLA, BD_SNORLAX, BD_LYCANROC};
    for (int i = 0; i < 6; ++i) assert(party_species(&p.slot[i]) == kukui[i]);
    party_read(&p.slot[0], &b);
    assert(b.item == BD_LIGHT_CLAY && b.ability == BD_SNOW_WARNING);
    assert(b.move[0] == BD_REFLECT && b.move[1] == BD_LIGHT_SCREEN);
    assert(b.move[2] == BD_BLIZZARD && b.move[3] == BD_MOONBLAST);
    assert(!memcmp(b.ev, (uint8_t[]){252, 0, 0, 252, 0, 4}, 6));
    assert(trainer_party(TRAINER_BLUE, &p, 2));
    assert(trainer_at(TRAINER_BLUE)->mega_mask == 63 && party_species(&p.slot[2]) == BD_RHYPERIOR);
    party_read(&p.slot[5], &b);
    assert(b.item == BD_BLASTOISINITE && bd_mega(b.species, b.item) == BD_BLASTOISE_MEGA);
    assert(!memcmp(b.iv, (uint8_t[]){24, 18, 26, 26, 26, 26}, 6));
    assert(trainer_party(TRAINER_BLUE_CHALLENGE, &p, 3));
    assert(party_species(&p.slot[2]) == BD_TYRANITAR);
    party_read(&p.slot[5], &b);
    assert(b.item == BD_BLASTOISINITE && bd_mega(b.species, b.item) == BD_BLASTOISE_MEGA);
    const uint16_t geeta[] = {BD_CLODSIRE, BD_FARIGIRAF, BD_HYDRAPPLE, BD_TAUROS_BLAZE,
                              BD_ANNIHILAPE, BD_KINGAMBIT};
    const uint16_t blue[] = {BD_PIDGEOT, BD_ARCANINE, BD_RHYPERIOR, BD_ALAKAZAM, BD_EXEGGUTOR, BD_BLASTOISE};
    const uint16_t red[] = {BD_MACHAMP, BD_MEWTWO, BD_LAPRAS, BD_SNORLAX, BD_CHARIZARD, BD_PIKACHU};
    for (unsigned i = TRAINER_KUKUI_GEETA; i <= TRAINER_BLUE_RED_CHALLENGE; ++i) {
        unsigned ace[2] = {0};
        unsigned seen[2] = {0};
        const Trainer *t = trainer_at(i);
        assert(t->mega_mask == (i == TRAINER_KUKUI_GEETA ? 0 : 0x38));
        assert(t->split == 3 && t->doubles && t->count == 6);
        for (unsigned seed = 1; seed <= 1024; ++seed) {
            assert(trainer_party(i, &p, seed));
            for (unsigned owner = 0; owner < 2; ++owner) {
                const uint16_t *pool = i == TRAINER_KUKUI_GEETA ? (owner ? geeta : kukui) :
                                                                   (owner ? red : blue);
                unsigned taken = 0;
                for (unsigned slot = 0; slot < 3; ++slot) {
                    party_read(&p.slot[3*owner+slot], &b);
                    unsigned j;
                    for (j = 0; j < 6; ++j) {
                        unsigned id = pool[j];
                        if (id == BD_RHYPERIOR && t->challenge) id = BD_TYRANITAR;
                        if (b.species == id) break;
                    }
                    assert(j < 6 && !(taken & (1u << j)));
                    taken |= 1u << j;
                    if (slot == 0 && j == 5) ++ace[owner];
                    if (b.species == BD_CHARIZARD) assert(b.item == BD_CHARIZARDITE_X);
                    if (b.species == BD_TYRANITAR) assert(b.item == BD_CHOPLE_BERRY);
                }
                seen[owner] |= taken;
            }
        }
        for (unsigned k = 0; k < 2; ++k)
            assert(seen[k] == 63 && ace[k] > 485 && ace[k] < 700);
    }
}

static void story_teams(void) {
    Party p;
    BattleMon b;
    unsigned i = story("Cissy", 1);
    assert(trainer_reward(i) == 25*16 && trainer_party(i, &p, 1));
    assert(trainer_at(i)->items[0] == BD_SUPER_POTION && trainer_at(i)->items[1] == BD_POTION);
    assert(p.count == 3 && party_species(&p.slot[0]) == BD_HORSEA);
    assert(party_species(&p.slot[1]) == BD_CORSOLA_GALAR && party_species(&p.slot[2]) == BD_WARTORTLE);
    assert((p.slot[1].bytes[PM_PERSONALITY] & BD_ABILITY_MASK) == BD_ABILITY_HIDDEN);
    party_read(&p.slot[2], &b);
    assert(b.item == BD_RINDO_BERRY && b.move[0] == BD_BITE && b.move[3] == BD_SCALD);
    assert(trainer_at(story("Cross", 2))->challenge && trainer_at(story("Cross", 1))->level == 10);
    assert(trainer_at(story("Luana", 1))->doubles && !trainer_at(story("Luana", 1))->split);
    assert(trainer_at(story("Lee", 1))->doubles);
    assert(trainer_party(story("James", 1), &p, 123));
    assert((p.slot[1].bytes[PM_FORM] & PARTY_FORM_MASK) == 1 && party_species(&p.slot[1]) == BD_VICTREEBEL);
    i = story("Jessie & James", 0);
    assert(trainer_at(i)->split == 1 && trainer_party(i, &p, 6));
    assert(p.count == 2 && party_species(&p.slot[0]) == BD_ARBOK && party_species(&p.slot[1]) == BD_WEEZING);
    i = story("Butch & Cassidy", 2);
    assert(trainer_at(i)->split == 3 && trainer_party(i, &p, 5));
    assert(party_species(&p.slot[0]) == BD_ARON && party_species(&p.slot[3]) == BD_RATICATE);
}

int main(void) {
    all_trainers();
    tournament();
    story_teams();
    puts("Verified 193 assigned trainer matchups and 3072 seeded World Tournament draws");
    return 0;
}
