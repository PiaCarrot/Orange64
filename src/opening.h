#pragma once
#include "world.h"

// The two IslandWalker scores are one-shots. The current leads up to
// their time zero. The first score ends exactly on the starter montage.
#define CURRENT_TIME 6.4f
#define FLOCK_END 25.60f
#define PORT_END 29.20f
#define ORANGE_END 32.50f
#define VALENCIA_END 37.59f
#define FRIENDS_END 40.609448f  // Beat 88, the first electric guitar attack
#define WANTED_END 45.19f
#define POSTER_LEAVE (WANTED_END-FRIENDS_END-.47f)
#define BALL_CUE (WANTED_END+4.65f)
#define TITLE_START (WANTED_END+19.20f)
#define TITLE_CHOICES (TITLE_START+.65f)
#define DRAGONITE_END 3.70f

typedef enum {
    CREDIT_REEF, FLIGHT_PORT, CAST_ORANGE, FLIGHT_HOME,
    CAST_FOUR, CAST_WANTED, BALL_REVEAL, TITLE_SEA, FILM_OFF
} FilmShot;
typedef struct {
    float t, launch;
    bool active;
} TitleFilm;

static inline FilmShot film_shot(float t) {
    if(t<FLOCK_END)return CREDIT_REEF;
    if(t<PORT_END)return FLIGHT_PORT;
    if(t<ORANGE_END)return CAST_ORANGE;
    if(t<VALENCIA_END)return FLIGHT_HOME;
    if(t<FRIENDS_END)return CAST_FOUR;
    if(t<WANTED_END)return CAST_WANTED;
    if(t<TITLE_START)return BALL_REVEAL;
    return TITLE_SEA;
}
static inline int film_music(float t) {
    return t<0?MUSIC_NONE:t<BALL_CUE?MUSIC_OPENING:MUSIC_TITLE;
}

// B skips the film to the title. Keep the direct shortcuts usable from
// the first frame, including the traditional one-press Continue. At the
// title a second press can skip the Dragonite flyby. Consume the press
// that started the flyby so it cannot also advance the wake-up dialogue.
static inline bool film_step(TitleFilm *film,Controls *c,float dt) {
    if(!film->active)return false;
    film->t+=dt;
    bool confirm=c->action || c->start;
    if(film->launch>=0) {
        film->launch+=dt;
        if(c->cancel) {
            film->launch=-1;
            *c=(Controls){0};
        } else if(film->launch>=DRAGONITE_END || (confirm && film->launch>.18f)) {
            *c=(Controls){.action=true};
            film->launch=-1;
            return true;
        } else *c=(Controls){0};
    } else if(c->reset || c->team || c->hour_step) {
        // A shortcut can be pressed with a direction or while holding A.
        // Only the chosen mode should reach save_input / adventure_update.
        *c=c->team?(Controls){.team=true}:c->hour_step?(Controls){.hour_step=c->hour_step}:
           (Controls){.reset=true};
        return true;
    } else if(film->t<TITLE_START) {
        if(confirm) {
            *c=(Controls){.action=c->action,.start=c->start};
            return true;
        }
        if(c->cancel)film->t=TITLE_START;
        // Don't alter the hidden save selector with incidental stick input.
        *c=(Controls){0};
    } else if(confirm) {
        film->launch=0;
        *c=(Controls){0};
    } else if(film->t<TITLE_CHOICES)*c=(Controls){0};
    return false;
}
