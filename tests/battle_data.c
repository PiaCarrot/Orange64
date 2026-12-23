#include "battle_data.h"
#include "world.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Numeric checks are intentionally independent of the generated enum values.
// The original game allocates entire pages to bag pockets.
_Static_assert(BD_BULBASAUR == 1 && BD_CHARMANDER == 4 && BD_SQUIRTLE == 7, "starter IDs");
_Static_assert(BD_PIDGEY == 16 && BD_RATTATA == 19, "wild IDs");
_Static_assert(BD_NIDORAN_F == 29 && BD_NIDORAN_M == 32, "Nidoran IDs");
_Static_assert(BD_DRATINI_PARTNER == 484 && BD_EEVEE_PARTNER == 485 && BD_PIKACHU_PARTNER == 486, "partner IDs");
_Static_assert(BD_TACKLE == 33 && BD_SCRATCH == 10 && BD_METAL_CLAW == 232, "move IDs");
_Static_assert(BD_POKE_BALL == 0x203 && BD_ORAN_BERRY == 0x310 && BD_DRASH_BERRY == 0x343, "item IDs");
_Static_assert(BD_SHINY_MASK == 128 && BD_SHINY_NUMERATOR == 16 && !BD_PLAIN_FORM, "personality IDs");
_Static_assert(BD_NUM_POKEMON == 552 && BD_FORM_POKEMON == 419, "species count");
_Static_assert(BD_NUM_ATTACKS == 569 && BD_NUM_MOVE_EFFECTS == 256, "moves and effects");
_Static_assert(BD_NUM_ABILITIES == 208 && BD_NUM_TMS == 92 && BD_NUM_HMS == 9, "abilities and machines");
_Static_assert(BD_TM_FALSE_SWIPE == 0x635 && BD_HM_SURF == 0x65e, "machine page");

static void check_moves(uint16_t mon, int level, int a, int b, int c, int d) {
    uint16_t moves[4] = {255, 255, 255, 255};
    unsigned count = bd_level_moves(mon, level, moves);
    assert(count == (unsigned)((a != 0) + (b != 0) + (c != 0) + (d != 0)));
    assert(moves[0] == a && moves[1] == b && moves[2] == c && moves[3] == d);
}

static void roster(void) {
    unsigned species = 0, moves = 0;
    unsigned hidden = 0, genderless = 0, lessons = 0, rules = 0;
    bool seen[BD_NUM_POKEMON+1] = {0};
    for (unsigned id = 0; id <= UINT16_MAX; ++id) {
        const BdMove *m = bd_move(id);
        if (m) {
            ++moves;
            assert(id && id == m->id && m->name[0]);
            assert(m->pp > 0 && m->pp <= 40 && m->accuracy <= 100 && m->chance <= 100);
            if (id != BD_GUILLOTINE && id != BD_BIDE)
                assert((m->power == 0) == (m->category == BD_STATUS));
            assert(m->category == BD_STATUS || m->category == BD_PHYSICAL || m->category == BD_SPECIAL);
            assert(m->type == BD_CURSE_TYPE || bd_type_name(m->type)[0] != '?');
            assert(m->target <= BD_MOVE_TARGET_CURSE && m->priority >= -7 && m->priority <= 5);
        }
        const BdSpecies *s = bd_species(id);
        if (!s) continue;
        ++species;
        assert(id && s->id == id && s->name[0] && s->base_exp && s->catch_rate);
        assert(s->hp && s->atk && s->def && s->spe && s->spa && s->spd);
        assert(s->ability[0] && s->ability[1]);
        assert(s->weight && s->height && s->battle_weight && s->happiness == 70);
        hidden += s->ability[2] != 0;
        genderless += s->gender == BD_GENDER_UNKNOWN;
        for (unsigned j = 0; j < 3; ++j) assert(s->ability[j] <= BD_NUM_ABILITIES);
        assert(bd_base_species(id) && bd_base_species(id) <= BD_NUM_DEX_POKEMON);
        assert(bd_base_species(bd_parent_species(id)) == bd_base_species(id));
        assert((bd_dex_number(id) != 0) != (bd_dex_mark(id) != 0));
        uint16_t dex = bd_dex_species(id);
        assert(dex && dex <= BD_NUM_POKEMON && !seen[dex]);
        seen[dex] = true;
        assert(bd_type_name(s->type[0])[0] != '?' && bd_type_name(s->type[1])[0] != '?');
        int yields = 0;
        for (unsigned j = 0; j < 6; ++j) yields += s->yield[j];
        assert(yields >= 1 && yields <= 3);
        assert(bd_xp(id, 1) == 0);
        assert(bd_xp(id, 101) == bd_xp(id, 100));
        for (int level = 2; level <= 100; ++level)
            assert(bd_xp(id, level) > bd_xp(id, level - 1));
        for (int level = 1; level <= BD_LEVEL_CAP; ++level) {
            uint16_t list[4];
            unsigned n = bd_level_moves(id, level, list);
            assert(n && n <= 4);
            for (unsigned j = 0; j < 4; ++j) {
                assert(j < n ? bd_move(list[j]) != NULL : !list[j]);
                for (unsigned k = 0; j < n && k < j; ++k) assert(list[k] != list[j]);
            }
            uint16_t full[64];
            unsigned exact = bd_moves_at_level(id, level, full, 64);
            assert(exact <= 64 && (level == 1 || exact <= 4));
            lessons += exact;
            assert(exact == bd_moves_at_level(id, level, NULL, 0));
            assert(bd_learn_moves(id, level, list) == (exact > 4 ? 4 : exact));
            for (unsigned j = 0; j < exact; ++j) assert(bd_move(full[j]));
            for (unsigned j = 0; j < 4; ++j) assert(list[j] == (j < exact ? full[j] : 0));
        }
        unsigned n;
        const BdEvolution *e = bd_evolutions(id, &n);
        rules += n;
        assert((e != NULL) == bd_eviolite(id));
        for (unsigned j = 0; j < n; ++j) {
            assert(bd_species(e[j].species));
            assert(e[j].method && e[j].method <= BD_EVOLVE_NEVER);
        }
        uint16_t ev[4];
        n = bd_evolution_moves(id, ev);
        assert(bd_evolution_move(id) == ev[0]);
        for (unsigned j = 0; j < 4; ++j) assert(j < n ? bd_move(ev[j]) != NULL : !ev[j]);
    }
    assert(species == 552 && moves == 569 && hidden == 438 && genderless == 50);
    assert(lessons == 8228 && rules == 275);
    for (unsigned id = 1; id <= BD_NUM_ABILITIES; ++id) assert(*bd_ability_name(id));
    assert(!bd_base_species(UINT16_MAX) && !bd_dex_species(0) && !bd_dex_species(553));
    assert(!bd_dex_number(0) && !bd_dex_mark(0) && !bd_eviolite(0) && !bd_can_evolve(UINT16_MAX));
    assert(bd_dex_mark(BD_UNOWN) == 2 && bd_dex_mark(BD_URSALUNA) == 1);
    assert(bd_dex_number(BD_URSALUNA_BLOODMOON) == 409 && bd_dex_number(BD_WINGULL) == 27);
    assert(bd_species(BD_BULBASAUR)->battle_weight == 150);
    assert(bd_species(BD_CLEFABLE)->battle_weight == 880);
    assert(bd_species(BD_BULBASAUR)->weight == 68 && bd_species(BD_BULBASAUR)->height == 7);
    assert(bd_species(BD_BULBASAUR)->ability[2] == BD_CHLOROPHYLL);
    assert(!strcmp(bd_ability_name(BD_PERSISTANCE), "Persistence"));
    const BdMove *tm54 = bd_move(BD_FALSE_SWIPE);
    assert(BD_FALSE_SWIPE == 206 && tm54 && !strcmp(tm54->name, "False Swipe"));
    assert(tm54->effect == BD_EFFECT_FALSE_SWIPE && tm54->power == 40 && tm54->pp == 40);
    assert(tm54->type == BD_NORMAL && tm54->category == BD_PHYSICAL && tm54->accuracy == 100);
    const BdSpecies *r = bd_species(19);
    assert(r->item[0] == BD_DRASH_BERRY && r->item[1] == BD_SITRUS_BERRY);
    assert(r->base_exp == 51 && r->ability[1] == BD_GUTS);
    assert(bd_species(4)->base_exp == 62 && bd_species(7)->base_exp == 63);
    assert(bd_species(29)->gender == 254 && bd_species(32)->gender == 0);
    assert(bd_base_species(484) == 147 && bd_base_species(485) == 133 && bd_base_species(486) == 25);
    assert(bd_base_species(4) == 4 && bd_base_species(0) == 0);
    assert(bd_species(484)->ability[0] == BD_DRAGOON && bd_species(484)->type[0] == BD_DRAGON);
    assert(bd_species(485)->ability[0] == BD_PERSISTANCE && bd_species(485)->hp == 65);
    assert(bd_species(486)->ability[0] == BD_OVERCHARGED && bd_species(486)->spe == 120);
    assert(bd_xp(1, 5) == 135 && bd_xp(4, 100) == 1059860);
    assert(bd_xp(19, 5) == 125 && bd_xp(19, 100) == 1000000);
    assert(bd_xp(BD_ALTARIA_MEGA, 100) == 600000 && bd_xp(BD_ALTARIA_MEGA, 10) == 1800);
    assert(bd_xp(BD_APPLETUN, 100) == 1640000 && bd_xp(BD_HYDRAPPLE, 100) == 949930);
    assert(bd_xp(BD_CHIMECHO_MEGA, 100) == 800000 && bd_xp(BD_MARSHADOW_ZENITH, 100) == 1250000);
    assert(!bd_xp(0, 5) && !bd_xp(19, -1));
    check_moves(0, 9, 0, 0, 0, 0);
    check_moves(1, 5, 33, 45, 0, 0);
    check_moves(4, 5, 10, 45, 0, 0);
    check_moves(7, 5, 33, 39, 0, 0);
    check_moves(484, 5, 33, 43, 0, 0);
    check_moves(485, 5, 33, 39, 45, 569);
    check_moves(486, 5, 1, 45, 563, 39);
    check_moves(484, 15, 86, 239, 225, 556);
    check_moves(485, 15, 532, 44, 341, 204);
    check_moves(486, 16, 86, 98, 9, 44);
    check_moves(16, 3, 33, 0, 0, 0);
    check_moves(19, 5, 33, 39, 98, 0);
    check_moves(29, 3, 45, 10, 0, 0);
    check_moves(32, 2, 43, 64, 0, 0);
    check_moves(1, 13, 73, 22, 77, 79);   // Two moves learned at the same level
    check_moves(19, 17, 116, 44, 228, 158);
    check_moves(29, 14, 10, 39, 24, 40);
    assert(bd_move(98)->priority == 1 && bd_move(18)->priority == -6);
    assert(bd_move(556)->priority == -6 && bd_move(569)->priority == 5);
    assert(bd_move(52)->chance == 10 && bd_move(52)->effect == BD_EFFECT_BURN_HIT);
    assert(bd_move(24)->effect == BD_EFFECT_DOUBLE_HIT && bd_move(24)->power == 30);
    assert(bd_move(192)->accuracy == 50 && bd_move(192)->chance == 100);
    assert(bd_move(BD_HELPING_HAND)->target == BD_MOVE_TARGET_ALLY);
    assert(bd_move(BD_EARTHQUAKE)->target == BD_MOVE_TARGET_ALL_OTHERS);
    assert(bd_move(BD_GROWL)->target == BD_MOVE_TARGET_BOTH_FOES);
    assert(bd_move(BD_GROWL)->flags == BD_MOVE_SOUND);
    assert(bd_move(BD_SLEEP_POWDER)->flags & BD_MOVE_POWDER);
    assert(bd_move(BD_AEROBLAST)->flags == (BD_MOVE_HIGH_CRIT | BD_MOVE_WIND));
    assert(bd_move(BD_AURA_SPHERE)->flags == (BD_MOVE_BULLET | BD_MOVE_PULSE | BD_MOVE_ALWAYS_HIT));
    assert(bd_move(BD_SACRED_SWORD)->flags & BD_MOVE_SLICE);
    assert(bd_move(BD_BULLET_PUNCH)->flags & BD_MOVE_PUNCH);
    assert(!(bd_move(BD_SUCKER_PUNCH)->flags & BD_MOVE_PUNCH));
    assert(bd_move(BD_CRUNCH)->flags & BD_MOVE_BITE);
    assert(bd_move(BD_VOLT_TACKLE)->flags == (BD_MOVE_RECKLESS | BD_MOVE_RECOIL | BD_MOVE_CONTACT));
    assert(!(bd_move(BD_STRUGGLE)->flags & BD_MOVE_RECKLESS));
    assert(bd_move(BD_STRUGGLE)->flags & BD_MOVE_NO_METRONOME);
    assert(bd_move(BD_WHIRLWIND)->flags & BD_MOVE_ALWAYS_HIT);
    assert(bd_move(BD_ROAR)->flags & BD_MOVE_ALWAYS_HIT);
    assert(bd_move(BD_CLEAR_SMOG)->flags & BD_MOVE_ALWAYS_HIT);
    assert(!(bd_move(BD_TOXIC)->flags & BD_MOVE_ALWAYS_HIT)); // only unconditional flags here
}

static void evolution(void) {
    unsigned n;
    const BdEvolution *e = bd_evolutions(BD_PIKACHU, &n);
    assert(n == 2 && e[0].method == BD_EVOLVE_ITEM_MOVE_TYPE && e[0].param == BD_THUNDERSTONE);
    assert(e[0].extra == BD_SURF && e[0].other == BD_PSYCHIC_TYPE && e[0].species == BD_RAICHU_ALOLA);
    assert(e[1].species == BD_RAICHU && e[1].method == BD_EVOLVE_ITEM);
    e = bd_evolutions(BD_KADABRA, &n);
    assert(n && e[0].method == BD_EVOLVE_TRADE && e[0].param == UINT16_MAX);
    assert(!bd_can_evolve(BD_PIKACHU_PARTNER) && bd_eviolite(BD_PIKACHU_PARTNER));
    assert(!bd_eviolite(BD_CHARIZARD) && bd_can_evolve(BD_CHARMANDER));
    uint16_t list[4];
    assert(bd_evolution_moves(BD_WOBBUFFET, list) == 4);
    assert(list[0] == BD_COUNTER && list[1] == BD_DESTINY_BOND && list[2] == BD_MIRROR_COAT && list[3] == BD_SAFEGUARD);
    assert(bd_evolution_move(BD_CHARIZARD) == BD_AIR_SLASH);
    assert(bd_learn_moves(BD_RALTS, 15, list) && list[0] == BD_DRAINING_KISS);
    assert(bd_parent_species(BD_STEELIX_CRYSTAL_MEGA) == BD_STEELIX_CRYSTAL);
    assert(bd_base_species(BD_STEELIX_CRYSTAL_MEGA) == BD_STEELIX);
    assert(bd_mega(BD_DRAGONITE_PARTNER, BD_DRAGONINITE) == BD_DRAGONITE_MEGA);
    assert(bd_mega(BD_MARSHADOW, BD_ZENITH_ORB) == BD_MARSHADOW_ZENITH);
    assert(bd_mega(BD_STEELIX_CRYSTAL, BD_STEELIXITE) == BD_STEELIX_CRYSTAL_MEGA);
    assert(bd_mega(BD_CHARIZARD, BD_CHARIZARDITE_X) == BD_CHARIZARD_MEGA_X);
    assert(bd_mega(BD_CHARIZARD, BD_CHARIZARDITE_Y) == BD_CHARIZARD_MEGA_Y);
    assert(!bd_mega(BD_CHARMANDER, BD_CHARIZARDITE_X) && !bd_mega(0, 0));
    assert(bd_tm_move(BD_TM_FALSE_SWIPE) == BD_FALSE_SWIPE && bd_tm_move(BD_HM_SURF) == BD_SURF);
    assert(bd_can_learn_tm(BD_SCYTHER, BD_FALSE_SWIPE) && !bd_can_learn_tm(BD_RATTATA, BD_FALSE_SWIPE));
    assert(!bd_can_learn_tm(0, BD_SURF) && !bd_tm_move(0) && !bd_tm_move(UINT16_MAX));
    for (int i = 0; i < BD_NUM_TMS+BD_NUM_HMS; ++i) assert(bd_move(bd_tm_move(BD_FIRST_TMHM_ITEM+i)));
}

static void encounters(void) {
    for (int area = VALENCIA; area <= NORTH; ++area) {
        for (int time = IW_MORN; time <= IW_EVE; ++time) {
            bool night = time == IW_NITE || time == IW_EVE;
            assert(bd_rate(area, time) == 15 && bd_water_rate(area, time) == 1);
            unsigned seen = 0;
            for (unsigned i = 0; i < 100; ++i) {
                BdEncounter e = bd_roll(area, time, i);
                BdEncounter ref = bd_roll(area == NORTH ? ROUTE : area, time == IW_EVE ? IW_NITE : time, i);
                assert(e.species == ref.species && e.level == ref.level);
                assert(bd_species(e.species));
                if (area == VALENCIA) assert(e.level >= 14 && e.level <= 17);
                else assert(e.level >= 2 && e.level <= 5);
                if (i < 20) assert(e.species == (night ? BD_ODDISH_VALENCIA : BD_BELLSPROUT_VALENCIA));
                if (i >= 20 && i < 40) assert(e.species == BD_NIDORAN_F);
                if (night && i == 99) assert(e.species == BD_RATTATA && e.level == (area == VALENCIA ? 17 : 5));
                if (e.species == BD_NIDORAN_F) ++seen;
                BdEncounter water = bd_water_roll(area, time, i);
                bool hoppip = area != VALENCIA || !night;
                assert(water.species == (i < 60 ? BD_TENTACOOL : i < 90 ? BD_WINGULL :
                                        i < 95 && hoppip ? BD_HOPPIP : BD_LUVDISC));
                assert(water.level == (i < 95 ? 4 : 5));
                BdEncounter wl = bd_wild_roll(area, time, true, true, i);
                assert(wl.species == (i < 50 ? BD_WINGULL : i < 75 && hoppip ? BD_HOPPIP : BD_LUVDISC));
                BdEncounter gl = bd_wild_roll(area, time, false, true, i);
                assert(bd_species(gl.species) && gl.species != BD_NIDORAN_F);
                assert(gl.level >= (area == VALENCIA ? 16 : 3));
            }
            assert(seen == 20);
        }
    }
    assert(bd_wild_weight(VALENCIA, IW_NITE, true, false, BD_WATER) == 100);
    assert(bd_wild_weight(VALENCIA, IW_DAY, true, false, BD_WATER) == 95);
    assert(bd_wild_weight(ROUTE, IW_DAY, true, true, BD_WATER) == 75);
    assert(bd_wild_select(ROUTE, IW_DAY, true, true, BD_WATER, 50).species == BD_LUVDISC);
    assert(!bd_wild_select(ROUTE, IW_DAY, true, true, BD_GHOST, 0).species);
    assert(!bd_water_rate(HANGAR, IW_DAY) && !bd_water_roll(HANGAR, IW_EVE, 8).species);
    assert(!bd_rate(HANGAR, IW_DAY) && !bd_roll(HANGAR, IW_NITE, 12).species);
    assert(!bd_rate(-1, IW_DAY) && !bd_roll(ROUTE, 99, 0).level);
}

int main(void) {
    roster();
    evolution();
    encounters();
    assert(bd_matchup(BD_GRASS, BD_WATER) == 20);
    assert(bd_matchup(BD_FLYING, BD_GRASS) == 20);
    assert(bd_matchup(BD_GRASS, BD_POISON) == 5);
    assert(bd_matchup(BD_FIRE, BD_NORMAL) == 10);
    assert(bd_matchup(BD_NORMAL, BD_GHOST) == 0);
    assert(bd_matchup(BD_ELECTRIC, BD_GROUND) == 0);
    assert(bd_matchup(255, 255) == 10);
    assert(!strcmp(bd_type_name(255), "???"));
    puts("Verified 552 species and forms, 569 moves, 208 abilities, 8228 lessons, 275 evolution rules and 4800 wild rolls");
    return 0;
}
