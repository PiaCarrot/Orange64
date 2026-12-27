#pragma once
#include "pack.h"
#include "world.h"

struct Adventure;
enum { TRIAL_GUIDE, TRIAL_COUNT, TRIAL_PLAY, TRIAL_DRAIN, TRIAL_PAUSE, TRIAL_RESULTS };
enum { TRIAL_PERFECT=45, TRIAL_FLASH=30, TRIAL_EVOLVE=74 };
typedef struct { uint8_t x,y; } TrialPoint;

enum { WAVE_PAGES=32, WAVE_FINISH=256*WAVE_PAGES, WAVE_JUMP=40,
       WAVE_WINDOW=20, WAVE_CHARGE=8, WAVE_BEACH=64, WAVE_HOLD=44 };
typedef struct {
    uint32_t distance,opponent; // eighths of a source pixel
    uint16_t frame,best;        // GBC refreshes, best winning hundredths
    uint8_t pp,momentum,boost,drag,motivation,response,jet;
    uint8_t jump,launch,lift,dive,flash,dirs,pressed;
    bool stunt:1,trick:1,won:1,landed:1,ice:1;
} WaveRace;
typedef struct {
    bool active:1,show_case:1,fire:1,finish:1,racing:1;
    uint8_t top,rank;
    uint8_t phase,round,wave,frame,tick;
    uint16_t timer;
    uint8_t shots,hits,best,cooldown,hit;
    uint8_t lock,grip,move_ticks,dirs;
    int16_t return_cue;
    TrialPoint aim,shot,target[3];  // y==0 means an absent target
    float fraction;
    WaveRace race;
} Trials;

// Start after Senta's invitation. Keep PLAY_ROOM and consume input until
// active clears. best retains the visit's best score, even across retries.
void trials_open(struct Adventure *a,Game *g);
void trials_wave_open(struct Adventure *a,Game *g,uint16_t best);
int trials_wave_medal(unsigned hundredths);
unsigned trials_wave_time(const WaveRace *race);
int trials_wave_crest(unsigned x);
int trials_wave_height(unsigned x);
void trials_case(struct Adventure *a,unsigned medal);
bool trials_update(struct Adventure *a,Game *g,Controls c,MenuInput key,float dt);
int trials_medal(unsigned hits); // 0 none, 1 bronze, 2 silver, 3 gold, 4 platinum
