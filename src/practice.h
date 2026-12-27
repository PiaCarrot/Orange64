#pragma once
#include "duel.h"
struct Adventure;
enum { TEST_SINGLE,TEST_DOUBLE,TEST_WILD,TEST_PAIR,TEST_BOSS,TEST_SAFARI,TEST_FORMATS };
enum { TEST_LOBBY,TEST_TEAM,TEST_MEMBER,TEST_LIST,TEST_RESULTS,TEST_FILM,TEST_MODELS,TEST_MUSIC,TEST_GAMES };
enum { GAME_WAVE,GAME_POND,GAME_SHOOT,ISLAND_GAMES };
enum { GALLERY_IDLE,GALLERY_ATTACK,GALLERY_SECOND,GALLERY_HIT,GALLERY_FAINT,GALLERY_EXTRA,GALLERY_ACTIONS };
enum { PICK_TRAINER, PICK_WILD, PICK_PARTNER, PICK_SPECIES, PICK_ITEM, PICK_MOVE };
enum { FIELD_SPECIES,FIELD_ITEM,FIELD_ABILITY,FIELD_SHINY,FIELD_MOVE1,FIELD_MOVE4=7,FIELD_COUNT };

// Only the title screen can start a practice session. Each match is a
// fresh copy of the rental roster, including all original-format indices.
typedef struct {
    Party roster,opponent;
    uint16_t trainer[2], wild[2], reserve_wild, demo_move, row, first;
    uint8_t screen, format, menu, member, field, list, level, actor, target;
    bool active, use_mega, field_test;
    bool gallery_shiny, reverse, prior_mute, gallery_zoom;
    uint8_t gallery, motion, gallery_group;
    float yaw, pose_time;
    BattleResult result;
} Practice;
void practice_enter(struct Adventure *a,Game *g);
void practice_update(struct Adventure *a,Game *g,Controls c,MenuInput key,float dt);
void practice_leave_field(struct Adventure *a,Game *g);
void practice_finish(struct Adventure *a,Game *g);
int practice_count(const Practice *p);
unsigned practice_key(const Practice *p,int row);
const Trainer *practice_trainer(const Practice *p);
const char *practice_format(unsigned format);
const char *practice_option(const Practice *p,int row);
uint16_t practice_stone(uint16_t species);
bool practice_palette_pair(const Practice *p);
bool practice_model_shiny(const Practice *p,bool right);
unsigned practice_model_count(const Practice *p);
const char *practice_gallery_title(const Practice *p);
uint16_t practice_model(const Practice *p,bool evolved);
void practice_preview(struct Adventure *a,Game *g);
