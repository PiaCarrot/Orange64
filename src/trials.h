#pragma once
#include "pack.h"
#include "world.h"

struct Adventure;
enum { TRIAL_GUIDE, TRIAL_COUNT, TRIAL_PLAY, TRIAL_DRAIN, TRIAL_PAUSE, TRIAL_RESULTS };
enum { TRIAL_PERFECT=45, TRIAL_FLASH=30, TRIAL_EVOLVE=74 };
typedef struct { uint8_t x,y; } TrialPoint;
typedef struct {
    bool active:1,show_case:1,fire:1,finish:1;
    uint8_t top,rank;
    uint8_t phase,round,wave,frame,tick;
    uint16_t timer;
    uint8_t shots,hits,best,cooldown,hit;
    uint8_t lock,grip,move_ticks,dirs,return_cue;
    TrialPoint aim,shot,target[3];  // y==0 means an absent target
    float fraction;
} Trials;

// Start after Senta's invitation. Keep PLAY_ROOM and consume input until
// active clears. best retains the visit's best score, even across retries.
void trials_open(struct Adventure *a,Game *g);
void trials_case(struct Adventure *a,unsigned medal);
bool trials_update(struct Adventure *a,Game *g,Controls c,MenuInput key,float dt);
int trials_medal(unsigned hits); // 0 none, 1 bronze, 2 silver, 3 gold, 4 platinum
