#pragma once
#include <libdragon.h>
#include "world.h"
#include "pack.h"
#include "adventure.h"
#include "save.h"
#include "transfer_menu.h"
#include "opening.h"

#define SCALE 128
// One set of RSP matrices per actor, including the player.
enum { ACTOR_CAPACITY=8 };
void boutique_hud(surface_t *frame,const Boutique *b,const Wardrobe *w,uint32_t wallet);
void boutique_scene(Game *g,surface_t *frame,const Boutique *b,float angle);
void actors_init(void);
void actors_begin(void);
void actors_begin_cast(void *cache,unsigned bytes);
void actors_begin_field(unsigned count);
void actors_begin_reflection(void);
// Set after actors_begin for this pass. Natural blinks and speech continue.
typedef enum {
    FACE_AUTO, FACE_CLOSED, FACE_FOCUSED, FACE_SURPRISED, FACE_SMILE, FACE_GLANCE,
    FACE_JOY, FACE_WARM, FACE_CHILLY, FACE_WINK, FACE_WEARY, FACE_EXHALE
} ActorExpression;
void actor_expression(int role,ActorExpression expression);
// Time since Cissy's second reply. Keep the same pose through the prize.
void actor_cissy_loss(float elapsed);
void actor_badge(float reach);
int actor_trainer(unsigned class_id);
int actor_opponent(const Trainer *trainer,bool partner);
float actor_match_scale(int role);
int actor_costume(unsigned costume_id);
void *scene_actor_vertices(unsigned n);
typedef enum { STANCE_GROUND, STANCE_SWIM, STANCE_ANGLE } FieldStance;
void actor_rod_grip(const Game *g,int role,float dir,float x,float y,float z,float out[3]);
void scene_pond(const Game *g,const Adventure *a,surface_t *surface);
void actor_ivy_grip(const Game *g,float dir,float x,float z,float out[3]);
void actor_dive_lips(const Game *g,float x,float y,float z,float out[3]);
// Four little bubbles trail the start of each pulse of held air.
static inline float dive_pulse(const Mount *m) {
    float f=m->clock*.49f;
    return f-(int)f;
}
void actor_throw_grip(const Game *g,int role,float dir,float x,float z,float out[3]);
void actor_grip(const Game *g,float *x,float *y,float *z);
void actor_draw(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant);
void actor_draw_step(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant,bool across_field,float step,FieldStance stance);
// Optional xyz lip origin and forward vector from the actual posed head.
void actor_draw_field(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant,bool across_field,float step,FieldStance stance,float lips[6]);
void scene_init(void);
void scene_story(const Game *g,const Adventure *a,surface_t *surface);
void hud_story(const Game *g,const Adventure *a,surface_t *surface);
bool scene_prime(const Game *g);
void hud_travel(const Game *g,surface_t *frame);
void scene_draw(const Game *g, surface_t *surface);
void scene_excursion(const Game *g,surface_t *surface);
void scene_yambera_leave(void);
void scene_yambera(const Game *g,const Yambera *y,surface_t *surface);
void hud_init(void);
void hud_frame(unsigned frame);
void hud_title_mark(void);
void hud_release_title(void);
void hud_sea_mark(int offset);
void scene_film(Game *g,surface_t *frame,const TitleFilm *film);
void hud_film(surface_t *frame,const TitleFilm *film,bool saved);
void hud_save(const SaveMenu *m,const Adventure *a,const Game *g,surface_t *frame);
void scene_transition(const Game *g,const Adventure *a,surface_t *frame);
void hud_wipe(surface_t *frame,float left,bool scatter,uint32_t seed);
void hud_versus(surface_t *frame,const Adventure *a,float age);
void hud_poison(surface_t *frame,float time);
void hud_transfer(const TransferMenu *m,const Adventure *a,surface_t *surface);
void hud_records(const Adventure *a,surface_t *surface);
void scene_card(const Game *g,const Adventure *a,surface_t *frame);
void hud_start(const Adventure *a,const Game *g,surface_t *frame);
void hud_key_views(const Adventure *a,const Game *g,surface_t *frame);
void hud_growth(const Adventure *a,surface_t *frame);
void scene_growth(const Game *g,const Adventure *a,surface_t *frame);
void hud_practice(Adventure *a,Game *g,surface_t *frame);
void hud_notice(surface_t *frame,const char *s);
uint16_t *scene_command_pixels(bool *valid);
void scene_duel(const Game *g,Duel *d,surface_t *frame);
void hud_duel(const Duel *d,surface_t *frame);
void scene_gallery(const Game *g,const Practice *p,surface_t *frame);
void scene_preview(const PartyMon *m,float seconds,float yaw,surface_t *surface);
void scene_rental(const Game *g,const Practice *p,float seconds,surface_t *surface);
void hud_pack(const Pack *p,bool female,float now,surface_t *frame);
void hud_location(const Game *g);
#ifdef IW_HARDWARE
void hud_hardware(surface_t *frame,time_t stamp);
#endif
void hud_memory_pak(surface_t *surface);
void hud_pond(const Adventure *a,surface_t *surface);
void hud_draw(const Game *g, surface_t *surface);
void sound_init(void);
void sound_current(bool active);
void sound_service(void);
unsigned audio_starves(void);
void sound_update(const Game *g);
typedef struct {
    unsigned cue,elapsed,loops;
    uint8_t notes[8];
} MusicView;
MusicView sound_track(void);
void sound_title(unsigned cue,char dest[32]);
