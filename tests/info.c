#include "info.h"
#include "battle_data.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static size_t check_text(const char *s, size_t capacity) {
    assert(s && *s && *s != ' ' && memchr(s, 0, capacity));
    size_t n = strlen(s);
    assert(n < capacity && s[n-1] != ' ');
    assert(!strstr(s, "  ") && !strstr(s, "- ") && !strchr(s, '#') && !strchr(s, '@'));
    for (size_t i=0; i<n; i++) {
        unsigned char c = s[i];
        if (c == 0xc3) {
            assert(i+1 < n && (unsigned char)s[i+1] == 0xa9);
            i++;
        } else assert(c >= 32 && c <= 126);
    }
    return n;
}

static void coverage(void) {
    size_t move=0, ability=0, category=0, text=0;
    for (unsigned id=1; id<=BD_NUM_ATTACKS; id++) {
        const char *s = info_move(id);
        size_t n = check_text(s, INFO_DESCRIPTION_BYTES);
        assert(bd_move(id) && info_move(id) == s && strcmp(s, "?"));
        if (n > move) move = n;
    }
    for (unsigned id=0; id<=BD_NUM_ABILITIES; id++) {
        const char *s = info_ability(id);
        size_t n = check_text(s, INFO_DESCRIPTION_BYTES);
        assert(info_ability(id) == s);
        if (n > ability) ability = n;
    }
    for (unsigned id=1; id<=BD_NUM_POKEMON; id++) {
        const InfoDex *d = info_dex(id);
        const BdSpecies *base = bd_species(id);
        assert(d && base && info_dex(id) == d);
        size_t n = check_text(d->category, INFO_CATEGORY_BYTES);
        if (n > category) category = n;
        n = check_text(d->text, INFO_DEX_BYTES);
        if (n > text) text = n;
        assert(base->height == d->height && base->weight == d->weight);
        assert(d->height && d->weight && d->height_us && d->weight_us && d->height_us % 100 < 12);
    }
    assert(move == 39 && ability == 38 && category == 11 && text == 108);
    assert(!info_move(0) && !info_move(BD_NUM_ATTACKS+1) && !info_move(UINT16_MAX));
    assert(!info_ability(BD_NUM_ABILITIES+1) && !info_ability(UINT16_MAX));
    assert(!info_dex(0) && !info_dex(BD_NUM_POKEMON+1) && !info_dex(UINT16_MAX));
}

static void descriptions(void) {
    assert(!strcmp(info_move(BD_POUND), "Pounds with forelegs or tail."));
    const char *surf=info_move(BD_SURF),*tomb=info_move(BD_ROCK_TOMB);
    assert(strstr(surf,"allies") && strstr(tomb,"Speed"));
    assert(info_move(BD_SURF)==surf && info_move(BD_ROCK_TOMB)==tomb);
    assert(strstr(info_move(BD_WHIRLPOOL),"4-5 turns"));
    assert(!strcmp(info_move(BD_HYDRO_PUMP), "A powerful water-type attack."));
    assert(!strcmp(info_move(BD_FALSE_SWIPE), "Leaves the foe with at least 1HP."));
    assert(!strcmp(info_move(BD_METRONOME), "Randomly uses any Pokémon move."));
    assert(!strcmp(info_move(BD_WAVE_CRASH), "A strong hit that also hurts the user."));
    assert(!strcmp(info_move(BD_HELPING_HAND), "Boosts an ally's move this turn."));
    assert(!strcmp(info_ability(BD_NO_ABILITY), "No special ability."));
    assert(!strcmp(info_ability(BD_MAGNET_PULL), "Prevents Steel Pokémon's escape."));
    assert(!strcmp(info_ability(BD_INSOMNIA), "Prevents sleep."));
    assert(!strcmp(info_ability(BD_VITAL_SPIRIT), "Prevents sleep."));
    // Preserve the late IDs despite the source's commented InnardsOut pointer.
    assert(!strcmp(info_ability(BD_WONDER_SKIN), "Foe's status moves have 50% accuracy."));
    assert(!strcmp(info_ability(BD_INNARDS_OUT), "Fainting hurts the attacker equally."));
    assert(!strcmp(info_ability(BD_PARENTAL_BOND), "Strikes twice with a weaker follow-up."));
    assert(!strcmp(info_ability(BD_TELEPATHY), "Avoids its ally's damaging attacks."));
}

static void dex(void) {
    const InfoDex *d = info_dex(BD_BULBASAUR);
    const char *move = info_move(BD_KARATE_CHOP);
    const char *ability = info_ability(BD_ARENA_TRAP);
    assert(!strcmp(d->category, "Seed"));
    assert(d->height == 7 && d->weight == 68 && d->height_us == 204 && d->weight_us == 150);
    assert(!strcmp(d->text, "It naps in bright sunlight. It is believed to store energy in the bulb on its back."));
    d = info_dex(BD_BELLSPROUT_VALENCIA);
    assert(!strcmp(d->category, "Flower") && strstr(d->text, "vacuum-like mouth."));
    d = info_dex(BD_PIKACHU_PARTNER);
    assert(!strcmp(d->category, "Mouse") && strstr(d->text, "immediately discharges"));
    d = info_dex(BD_CHARIZARD_MEGA_X);
    assert(!strcmp(d->category, "Flame") && d->weight == 1105 && d->weight_us == 2436);
    assert(!strcmp(d->text, "Its vast power turns its body black and makes its flames burn an intense blue."));
    d = info_dex(BD_STEELIX_CRYSTAL_MEGA);
    assert(!strcmp(d->category, "Iron Snake") && strstr(d->text, "Crystal Cave"));
    d = info_dex(BD_MARSHADOW_ZENITH);
    assert(!strcmp(d->category, "Gloomdwell") && strstr(d->text, "pinnacle of its power."));
    assert(!strcmp(move, "Has a high critical hit ratio."));
    assert(!strcmp(ability, "Prevents foes from escaping."));
}

int main(void) {
    coverage();
    descriptions();
    dex();
    printf("Verified streamed IslandWalker text: %u moves, %u abilities plus none, %u species and forms with metric and US measurements\n",
           BD_NUM_ATTACKS, BD_NUM_ABILITIES, BD_NUM_POKEMON);
    return 0;
}
