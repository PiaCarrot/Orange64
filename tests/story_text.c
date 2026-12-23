// cc -std=c11 -Wall -Wextra -Werror -Isrc tests/story_text.c src/story_text.c
#include "story_text.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static void expect(int id, const char *speaker, const char *text) {
    const char *name = story_speaker(id);
    if (speaker) assert(name && !strcmp(name, speaker));
    else assert(!name);
    assert(!strcmp(story_text(id), text));
}

static int paragraphs(int id) {
    int count = 1;
    for (const char *p = story_text(id); *p; p++) count += *p == '\n';
    return count;
}

static void check_lines(void) {
    size_t bytes = 0, max = 0;
    for (int id = 1; id < LINE_COUNT; id++) {
        const char *t = story_text(id);
        assert(t && *t);
        size_t size = strlen(t) + 1;
        if (size > max) max = size;
        bytes += size;
        assert(!strchr(" \n", *t) && !strchr(" \n", t[size-2]));
        assert(!strstr(t, "  ") && !strstr(t, "\n\n"));
        assert(!strstr(t, "\n ") && !strstr(t, " \n"));
        assert(!strstr(t, "IVY:") && !strstr(t, "MOM:"));
        for (const char *p = t; *p;) {
            if (!strncmp(p, "{PLAYER}", 8)) p += 8;
            else if (!strncmp(p, "{MON}", 5)) p += 5;
            else if (!strncmp(p, "\xc3\xa9", 2)) p += 2;
            else {
                assert(*p == '\n' || (*p >= 32 && *p <= 126));
                assert(!strchr("#@<>{}", *p));
                p++;
            }
        }
    }
    assert(max == STORY_TEXT_CAPACITY);
    assert(bytes + 8 * LINE_COUNT < 20 * 1024);
    printf("Verified %d story passages, %zu text bytes, %zu bytes max with NUL\n",
           LINE_COUNT - 1, bytes, max);
}

int main(void) {
    expect(INT_MIN, NULL, "");
    expect(-1, NULL, "");
    expect(LINE_NONE, NULL, "");
    expect(LINE_COUNT, NULL, "");
    expect(INT_MAX, NULL, "");
    assert(LINE_IVY_SPEECH_7 == LINE_IVY_SPEECH_1 + 6);
    assert(LINE_TOUR_13 == LINE_TOUR_1 + 12);
    assert(LINE_PRIMA_6 == LINE_PRIMA_1 + 5);
    check_lines();
    for (int i = LINE_IVY_SPEECH_1; i <= LINE_IVY_SPEECH_7; i++)
        assert(!strcmp(story_speaker(i), "Professor Ivy"));
    for (int i = LINE_TOUR_1; i <= LINE_TOUR_13; i++)
        assert(!strcmp(story_speaker(i), "Professor Ivy"));
    assert(paragraphs(LINE_IVY_SPEECH_1) == 6);
    expect(LINE_IVY_SPEECH_2, "Professor Ivy", "Just to make sure that you're okay...\nTell me your name.");
    expect(LINE_NAME_ORANGE, NULL, "Orange");
    assert(paragraphs(LINE_MOM_HELLO) == 3);
    assert(strstr(story_text(LINE_MOM_HELLO), "\n... ... ...\nHey, kiddo!"));
    expect(LINE_MOM_DOLL, "Mom", "Which do you like more? Pikachu or Eevee?");
    expect(LINE_DOLL_PIKACHU, NULL, "Pikachu Doll");
    expect(LINE_DOLL_EEVEE, NULL, "Eevee Doll");
    expect(LINE_CROSS_2, "???", "Huh? You got a problem?\nGet out of my way.");
    expect(LINE_TAKE_CHARMANDER, "Professor Ivy", "You'll take Charmander, the fire Pokémon?");
    expect(LINE_TAKE_SQUIRTLE, "Professor Ivy", "Do you want Squirtle, the water Pokémon?");
    expect(LINE_TAKE_BULBASAUR, "Professor Ivy", "So, you like Bulbasaur, the grass Pokémon?");
    expect(LINE_RECEIVED_STARTER, NULL, "{PLAYER} received {MON}!");
    expect(LINE_RECEIVED_ALT, NULL, story_text(LINE_RECEIVED_STARTER));
    expect(LINE_NICKNAME, NULL, "Give a nickname to the {MON} you received?");
    assert(strstr(story_text(LINE_TOUR_6), "an Eevee!"));
    assert(strstr(story_text(LINE_TOUR_8), "a Pikachu!"));
    assert(strstr(story_text(LINE_TOUR_13), "a Dratini!"));
    expect(LINE_NICKNAME_DRATINI, NULL, "Would you like to name your Dratini?");
    expect(LINE_GOT_DEX, NULL, "{PLAYER} received Pokédex!");
    assert(strstr(story_text(LINE_IVY_ERRAND), "Follow me downstairs."));
    assert(paragraphs(LINE_IVY_GS_BALL) == 7);
    assert(strstr(story_text(LINE_IVY_GS_BALL), "Samson Oak."));
    expect(LINE_GOT_GS, NULL, "{PLAYER} received GS Ball.");
    expect(LINE_STORED_GS, NULL, "{PLAYER} put the GS Ball in the Key Pocket.");
    expect(LINE_IVY_AFTER_GS, "Professor Ivy", "Keep me up to date on that GS Ball!");
    expect(LINE_SIGN_HOME, NULL, "{PLAYER}'s House");
    expect(LINE_SIGN_IVY, NULL, "Philena Ivy Residence\nNo. 1 Bayview");
    assert(!story_speaker(LINE_SIGN_TIPS));
    assert(strstr(story_text(LINE_GATE_BLOCKED), "Prof. Ivy"));
    expect(LINE_PRIMA_3, "Prima", "So, do you need a brush up on how to catch Pokémon?");
    expect(LINE_GOT_BALLS, NULL, "{PLAYER} received Poké Ball.");
    expect(LINE_STORED_BALLS, NULL, "{PLAYER} put the Poké Ball in the Ball Pocket.");
    assert(strstr(story_text(LINE_NORTH_LASS), "shadows!"));
    assert(strstr(story_text(LINE_BASEMENT_EMAIL), "Please send someone to Hamlin Island"));
    assert(strstr(story_text(LINE_HOPE_ABILITIES), "better. Abilities"));
    return 0;
}
