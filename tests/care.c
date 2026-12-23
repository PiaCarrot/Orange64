#include "care.h"
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static const CareContext orange = {
    .name="Orange", .trainer=0x3210, .period=2, .landmark=1, .female=true
};

static PartyMon *add(Party *p, uint16_t species) {
    PartyMon m;
    assert(party_generate(&m, species, CARE_EGG_LEVEL, 42));
    party_set_item(&m, 0);
    assert(party_add(p, &m));
    return &p->slot[p->count-1];
}

static void ball(PartyMon *m, unsigned id) {
    m->bytes[PM_CAUGHT_BALL] = (m->bytes[PM_CAUGHT_BALL] & 0xc0) | ((id+1) & 63);
    assert(party_ball(m) == id);
}

static unsigned item(const PartyMon *m) {
    BattleMon b;
    party_read(m, &b);
    return b.item;
}

static void round_trip(const Party *p) {
    Party out;
    uint8_t raw[PARTY_DATA_SIZE], index[PARTY_INDEX_SIZE];
    assert(party_export(p, raw, sizeof raw, index, sizeof index));
    assert(party_import(&out, raw, sizeof raw, index, sizeof index));
    assert(!memcmp(p, &out, sizeof out));
}

static void happiness(void) {
    Party p;
    party_init(&p);
    PartyMon *m = add(&p, BD_BULBASAUR);
    uint8_t *n = m->bytes+PM_HAPPINESS;
    *n = 99;
    assert(care_level_up(m, 2) == 5 && care_level_up(m, 1) == 6);
    assert(care_faint(m, 34) == -1 && care_faint(m, 35) == -5);
    *n = 199;
    assert(care_item(m, BAG_X_SP_DEF) == 1 && care_item(m, BAG_X_ATTACK) == 0);
    assert(care_item(m, BAG_HM_ROCK_CLIMB) == 0 && care_item(m, BAG_HP_UP) == 2);
    assert(care_item(m, BAG_ENERGY_ROOT) == -15 && care_item(m, BAG_REVIVAL_HERB) == -15);
    assert(care_item(m, BAG_HEAL_POWDER) == -5 && care_item(m, BAG_ENERGYPOWDER) == -5);
    *n = 0;
    assert(care_item(m, BAG_ORAN_BERRY) == 0 && care_item(m, BAG_POTION) == 0);
    assert(care_item(m, BAG_POMEG_BERRY) == 10 && care_item(m, BAG_TAMATO_BERRY) == 10);
    assert(care_item(m, BAG_RAZZ_BERRY) == 20 && care_item(m, BAG_PINAP_BERRY) == 20);
    assert(care_item(m, BAG_CORNN_BERRY) == 10 && care_item(m, BAG_BELUE_BERRY) == 10);
    assert(care_item(m, BAG_TM_FOCUS_PUNCH) == 1);
    party_set_item(m, BAG_SOOTHE_BELL);
    assert(care_item(m, BAG_ZINC) == 7 && care_adjust(m, 1) == 1);
    ball(m, BAG_LUXURY_BALL);
    assert(care_adjust(m, 1) == 3 && care_level_up(m, 1) == 30);
    assert(care_change(m, CARE_BERRY_MINUS30) == -30);
    *n = 250;
    assert(care_change(m, CARE_BERRY_PLUS30) == 5 && !care_adjust(m, 2));
    assert(care_faint(m, 35) == -10 && care_item(m, BAG_REVIVAL_HERB) == -20);
    care_trade(m);
    assert(*n == BD_BASE_HAPPINESS);
    ball(m, BAG_ROCKET_BALL);
    assert(care_adjust(m, 5) == -BD_BASE_HAPPINESS && *n == 0);
    assert(!care_item(m, BAG_PINAP_BERRY));
    *n = 40;
    care_trade(m);
    assert(!*n);
    ball(m, BAG_POKE_BALL);
    assert(!care_adjust(m, -1000) && !care_change(m, 0) && !care_change(m, 24));
    PartyMon *egg = add(&p, BD_CHARMANDER);
    assert(care_make_egg(egg, false));
    unsigned cycles = egg->bytes[PM_HAPPINESS];
    assert(!care_item(egg, BAG_RAZZ_BERRY));
    care_trade(egg);
    assert(egg->bytes[PM_HAPPINESS] == cycles);
    PartyMon *down = add(&p, BD_SQUIRTLE);
    down->bytes[PM_HP] = down->bytes[PM_HP+1] = 0;
    assert(care_gym(&p) == 1 && *n == 4);
    assert(!care_change(NULL, CARE_GROOMING) && !care_gym(NULL));
}

static void steps(void) {
    CareState state = {0};
    Party p;
    party_init(&p);
    PartyMon *m = add(&p, BD_PIKACHU);
    ball(m, BAG_LUXURY_BALL);
    party_set_item(m, BAG_SOOTHE_BELL);
    PartyMon *fainted = add(&p, BD_SQUIRTLE);
    fainted->bytes[PM_HP] = fainted->bytes[PM_HP+1] = 0;
    PartyMon *egg = add(&p, BD_TOGEPI);
    assert(care_make_egg(egg, false));
    unsigned cycles = egg->bytes[PM_HAPPINESS];
    m->bytes[PM_HAPPINESS] = fainted->bytes[PM_HAPPINESS] = 50;
    for (unsigned i=1; i<=1024; i++) {
        CareStep result = care_step(&state, &p, &orange);
        assert(!result.ready && !result.poison && !result.hatched);
        assert(result.friendship == (i%512 ? 0 : 3));
        assert(m->bytes[PM_HAPPINESS] == 50+3*(i/512));
        assert(fainted->bytes[PM_HAPPINESS] == 50+i/512);
        assert(egg->bytes[PM_HAPPINESS] == cycles-(i+128)/256);
        assert(state.steps == i%256 && state.happiness == (i/256)%2 && state.poison == i%4);
    }
    assert(!care_step(NULL, &p, NULL).poison && !care_step(&state, NULL, NULL).poison);
}

static void poison(void) {
    Party p;
    party_init(&p);
    static const unsigned initial[] = {256, 2, 1, 0, 8, 4};
    static const uint8_t status[] = {BS_POISON|BS_TOXIC, BS_POISON, BS_POISON,
                                     BS_POISON, BS_BURN, BS_PARALYSIS};
    for (int i=0; i<PARTY_CAPACITY; i++) {
        uint8_t *r = add(&p, BD_CHANSEY)->bytes;
        r[PM_HP] = initial[i]>>8;
        r[PM_HP+1] = initial[i];
        r[PM_STATUS] = status[i];
    }
    CareState state = {0};
    for (int i=1; i<4; i++) assert(!care_step(&state, &p, &orange).poison);
    CareStep result = care_step(&state, &p, &orange);
    assert(result.poison == 7 && result.cured == 6);
    for (int i=0; i<PARTY_CAPACITY; i++) {
        BattleMon b;
        party_read(&p.slot[i], &b);
        assert(b.hp == initial[i]-(i<2));
        assert(b.status == (i==1 || i==2 ? 0 : status[i]));
    }
    for (int i=0; i<4; i++) result = care_step(&state, &p, &orange);
    assert(result.poison == 1 && !result.cured && p.slot[0].bytes[PM_HP+1] == 254);
}

static void hatching(void) {
    Party p;
    party_init(&p);
    PartyMon *first = add(&p, BD_MAGMAR);
    assert(care_make_egg(first, false) && care_egg_rate(&p) == 1);
    PartyMon *second = add(&p, BD_SLUGMA);
    second->bytes[PM_PERSONALITY] = 0;
    second->bytes[PM_HP] = second->bytes[PM_HP+1] = 0;
    assert(care_egg_rate(&p) == 2);
    second->bytes[PM_PERSONALITY] = 0x40;
    assert(care_egg_rate(&p) == 1);
    PartyMon *hot = add(&p, BD_MAGMAR);
    assert(care_egg_rate(&p) == 2);
    second->bytes[PM_PERSONALITY] = 0;
    assert(care_egg_rate(&p) == 2);
    hot->bytes[PM_STATUS] = BS_POISON;
    PartyMon *other = add(&p, BD_EEVEE);
    PartyMon *last = add(&p, BD_WINGULL);
    assert(care_make_egg(other, false) && care_make_egg(last, false));
    first->bytes[PM_HAPPINESS] = 1;
    other->bytes[PM_HAPPINESS] = 2;
    last->bytes[PM_HAPPINESS] = 3;
    CareState state = {.steps=127, .poison=3};
    CareStep result = care_step(&state, &p, &orange);
    assert(!result.poison && result.ready == 9 && result.hatched == 9 && state.poison == 4);
    assert(last->bytes[PM_HAPPINESS] == 1 && p.species[4] == PARTY_EGG_ID);
    assert(!care_hatch(&p, 0, &orange) && !care_hatch(&p, 4, &orange));
    assert(care_step(&state, &p, &orange).poison == 4 && state.poison == 0);
    state.steps = 127;
    result = care_step(&state, &p, NULL);
    assert(result.ready == 16 && !result.hatched);
    assert(!care_hatch(&p, 4, NULL) && !care_hatch(&p, 5, &orange));
    assert(care_hatch(&p, 4, &orange) && last->bytes[PM_HAPPINESS] == 120);
    round_trip(&p);
    assert(!care_make_egg(NULL, false) && !care_make_egg(last, true));
    last->bytes[PM_LEVEL] = 6;
    assert(!care_make_egg(last, false));
    static const unsigned odds[2][4] = {{0,20,50,70}, {0,40,80,88}};
    for (int i=0; i<4; i++) for (int j=0; j<2; j++) assert(care_egg_odds(i, j) == odds[j][i]);
    assert(!care_egg_odds(4, false));
}

static void heritage(void) {
    const uint16_t forms[][2] = {
        {BD_CATERPIE, BD_CATERPIE_VALENCIA}, {BD_ODDISH, BD_ODDISH_VALENCIA},
        {BD_PARAS, BD_PARAS_VALENCIA}, {BD_BELLSPROUT, BD_BELLSPROUT_VALENCIA}
    };
    for (unsigned k=0; k<4; k++) for (unsigned variant=0; variant<2; variant++)
    for (unsigned locked=0; locked<2; locked++) for (unsigned area=1; area<=3; area++) {
        Party p;
        party_init(&p);
        PartyMon *m = add(&p, forms[k][variant]);
        m->bytes[PM_FORM] = PARTY_FEMALE | PARTY_PINK;
        m->bytes[PM_PERSONALITY] |= PARTY_SHINY;
        m->bytes[PM_PP] |= 0xc0;
        m->bytes[PM_EVS] = 5;
        ball(m, BAG_LUXURY_BALL);
        party_set_item(m, BAG_RARE_CANDY);
        PartyMon before = *m;
        assert(care_make_egg(m, locked) && !item(m) && !care_make_egg(m, false));
        party_reconcile(&p);
        assert(p.species[0] == PARTY_EGG_ID && !m->bytes[PM_HP] && !m->bytes[PM_HP+1]);
        CareContext ctx = orange;
        ctx.landmark = area;
        ctx.instant_hatch = true;
        CareState state = {0};
        assert(care_step(&state, &p, &ctx).hatched == 1);
        assert(party_species(m) == forms[k][locked ? variant : area<3]);
        assert(p.species[0] == m->bytes[PM_SPECIES] && m->bytes[PM_FORM] == PARTY_FEMALE);
        assert(m->bytes[PM_CAUGHT_LEVEL] == 0x81 && m->bytes[PM_LOCATION] == area);
        assert(m->bytes[PM_ID] == 0x32 && m->bytes[PM_ID+1] == 0x10);
        assert(!memcmp(m->ot, before.ot, PARTY_NAME_SIZE) && party_ball(m) == BAG_LUXURY_BALL);
        assert(m->bytes[PM_CAUGHT_BALL] >> 6 == 3 && party_shiny(m));
        assert(!memcmp(m->index+4, before.index+4, 8));
        assert(!memcmp(m->bytes+PM_PP, before.bytes+PM_PP, 4));
        assert(!memcmp(m->bytes+PM_EXP, before.bytes+PM_EXP, PM_FORM-PM_EXP));
        BattleMon b;
        party_read(m, &b);
        assert(!b.status && b.level == 5 && b.hp && b.hp == b.max_hp);
        round_trip(&p);
    }
    // Stress the party encoding with every ID. Regional forms are selected
    // above. This checks preservation, not which parents can breed in-game.
    for (unsigned id=1; id<=BD_NUM_POKEMON; id++) {
        Party p;
        party_init(&p);
        PartyMon *m = add(&p, id);
        if (id == BD_MAGIKARP) m->bytes[PM_FORM] = PARTY_PINK | 11;
        assert(care_make_egg(m, false));
        assert(m->bytes[PM_HAPPINESS] == bd_species(id)->hatch_cycles);
        m->bytes[PM_HAPPINESS] = 0;
        assert(care_hatch(&p, 0, &orange));
        if (id == BD_MAGIKARP) assert(m->bytes[PM_FORM] == 11);
        if (id == BD_NIDORAN_M) assert(m->nickname[7] == 0xef && m->nickname[8] == 0x50);
        if (id == BD_NIDORAN_F) assert(m->nickname[7] == 0xf5 && m->nickname[8] == 0x50);
        round_trip(&p);
    }
}

static void luck(void) {
    Party p;
    party_init(&p);
    PartyMon *m = add(&p, BD_MURKROW);
    m->bytes[PM_PERSONALITY] = 0x20;
    uint32_t seed = 8;
    assert(care_field_roll(&p, &seed) == 1 && seed == 0x01130e7a);
    seed = 2;
    assert(care_field_roll(&p, &seed) == 60 && seed == 0x75c0e284);
    assert(care_lucky_egg_xp(m, 111) == 111);
    party_set_item(m, BAG_LUCKY_EGG);
    assert(care_lucky_egg_xp(m, 111) == 166);
    assert(care_make_egg(m, false));
    seed = 8;
    assert(care_field_roll(&p, &seed) == 61 && seed == 0x3d3a23c7);
    assert(!care_field_roll(&p, NULL));
}

static void postbattle(void) {
    Party p;
    party_init(&p);
    party_set_item(add(&p, BD_SHUCKLE), BAG_SITRUS_BERRY);
    party_set_item(add(&p, BD_SHUCKLE), BAG_ORAN_BERRY);
    party_set_item(add(&p, BD_SHUCKLE), BAG_ORAN_BERRY);
    party_set_item(add(&p, BD_PIKACHU), BAG_ROCKET_MAIL);
    party_set_item(add(&p, BD_LATIOS), BAG_ROCKET_MAIL);
    party_set_item(add(&p, BD_LATIOS), BAG_ROCKET_MAIL);
    uint32_t seed = 0;
    CareAfter a = care_after_win(&p, &seed);
    assert(!a.juice && !a.mail && !a.pokerus);
    seed = 1972; // 0, 37, then 0x1072
    a = care_after_win(&p, &seed);
    assert(a.juice == 2 && a.mail == 16 && !a.pokerus);
    assert(item(p.slot+1) == BAG_BERRY_JUICE && item(p.slot+2) == BAG_ORAN_BERRY);
    assert(item(p.slot+4) == BAG_GOLD_MAIL && item(p.slot+5) == BAG_ROCKET_MAIL);
    round_trip(&p);
    seed = 9562; // 0x0002, slot 6 rejected, slot 2, strain (59&7)+1
    assert(care_after_win(&p, &seed).pokerus == 4 && p.slot[2].bytes[PM_POKERUS] == 0x41);
    seed = 2; // forward
    assert(care_after_win(&p, &seed).pokerus == 8 && p.slot[3].bytes[PM_POKERUS] == 0x41);
    seed = 12; // backward
    assert(care_after_win(&p, &seed).pokerus == 2 && p.slot[1].bytes[PM_POKERUS] == 0x41);
    p.slot[2].bytes[PM_POKERUS] = 0x34;
    seed = 2;
    assert(!care_after_win(&p, &seed).pokerus); // original spread loop stops on zero low two bits
    assert(!care_days(&p, 0) && care_days(&p, 2) == 10);
    assert(p.slot[2].bytes[PM_POKERUS] == 0x32 && p.slot[3].bytes[PM_POKERUS] == 0x40);
    seed = 2;
    assert(!care_after_win(&p, &seed).pokerus); // cured neighbor
    assert(care_days(&p, 255) == 4 && !care_days(&p, 1));
    seed = 9562;
    assert(!care_after_win(&p, &seed).pokerus && p.slot[2].bytes[PM_POKERUS] == 0x30);
    assert(!care_after_win(NULL, &seed).pokerus && !care_after_win(&p, NULL).juice);
    round_trip(&p);
}

int main(void) {
    happiness();
    steps();
    poison();
    hatching();
    heritage();
    luck();
    postbattle();
    printf("Verified IslandWalker care, %d hatch records, four Valencia families, walking, friendship, held effects and Pokerus\n", BD_NUM_POKEMON);
    return 0;
}
