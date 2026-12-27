#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "world.h"

struct Adventure;
enum { START_CLOSED, START_LIST, START_STATUS, START_BADGES, START_OPTIONS, START_MAP };
enum { START_DEX, START_PARTY, START_PACK, START_CALL, START_SEA, START_TRAINER,
       START_SAVE, START_SETTINGS, START_EXIT, START_ROWS };
enum { OPT_REPEL, OPT_RUN, OPT_SCENE, OPT_STYLE, OPT_NAMES,
       OPT_MUSIC, OPT_BEEP, OPT_SKATE, OPT_BATTLE, OPT_TEXTBOX, OPT_CAMERA,
       OPT_TEXT, OPT_FRAME,
       OPT_OAK, OPT_CHALLENGE, OPT_LIMITS, OPT_INVERSE, OPT_COUNT };
enum { OPTIONS_GAME, OPTIONS_SOUND, OPTIONS_TEXT, OPTIONS_RULES, OPTIONS_TABS };
static inline unsigned option_tab(unsigned option) {
    return option<OPT_MUSIC?OPTIONS_GAME:option<OPT_TEXT?OPTIONS_SOUND:
           option<OPT_OAK?OPTIONS_TEXT:OPTIONS_RULES;
}
static inline unsigned option_first(unsigned tab) {
    static const uint8_t first[]={OPT_REPEL,OPT_MUSIC,OPT_TEXT,OPT_OAK,OPT_COUNT};
    return first[tab];
}
enum { FRAME_CLASSIC, FRAME_LAGOON, FRAME_ORANGE, FRAME_FOREST, FRAME_DUSK, TEXT_FRAMES };
enum { TEXT_INSTANT, TEXT_FAST, TEXT_MEDIUM, TEXT_SLOW, TEXT_RATES };
static inline unsigned text_per_second(unsigned rate) {
    static const uint8_t speed[TEXT_RATES]={0,68,43,26};
    return speed[rate];
}

typedef struct {
    uint8_t page, cursor, option, badge;
    uint8_t text_rate, frame;
    bool set_style, quiet_camera, oak, dex_totals;
    bool auto_run, auto_repel, skip_nicknames, level_limits, inverse;
    bool skip_scene, quiet_battle, quiet_text, low_hp_alert;
    float since;
} StartMenu;

int start_entries(const struct Adventure *a,uint8_t rows[START_ROWS]);
bool start_auto_run(const struct Adventure *a,const Game *g);
void start_open(struct Adventure *a,Game *g);
void start_close(struct Adventure *a,Game *g);
void registered_use(struct Adventure *a,Game *g);
