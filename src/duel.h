#pragma once
#include "world.h"
#include "forms.h"
#include "pack.h"
#include "move_fx.h"
#include "trainers.h"
#include "rewards.h"

enum { DUEL_WILD, DUEL_PARTNER, DUEL_PRIMA };
enum { CMD_FIGHT, CMD_TEAM, CMD_BAG, CMD_RUN, CMD_COUNT };
enum { AN_REST, AN_ATTACK, AN_CRIT, AN_HURT, AN_FAINT, AN_EXTRA, AN_SWAY, AN_HOP };
// The class selects the transition. Characters always come from the 3D cast.
enum { DUEL_BALL, DUEL_ROCKET, DUEL_VS };
enum { DUEL_PLAY, DUEL_DEFEATED, DUEL_REPLY, DUEL_MONEY, DUEL_COINS, DUEL_FADE };
#define DUEL_VS_CUT .52f
#define DUEL_VS_END 3.04f
#define DUEL_ROCKET_CUT .40f
#define DUEL_ROCKET_END 1.58f
#define DUEL_STAMP .45f
#define DUEL_FADE_TIME .27f
// The entrance and the rig have independent clocks. At 30 fps the
// trainer slides for 25 frames, holds for 10, then reaches for the Ball.
// The catch and throw still use the original sound driver's refresh.
#define MEGA_FRAME (70224.f/4194304.f)
// The 35 poses of the reference span 105 displayed battle frames.
// Exchange rigs under the closed shell. Leave the result readable at rest.
#define MEGA_REVEAL 2.0f
#define MEGA_CRY 2.38f
#define MEGA_HOLD 3.50f
#define MEGA_SECONDS (MEGA_HOLD+1.21f)
#define DUEL_SLIDE (25.f/30.f)
#define DUEL_SETTLE (10.f/30.f)
#define DUEL_COCK 1.84f
#define DUEL_ENTRANCE (DUEL_SLIDE+DUEL_SETTLE+DUEL_COCK)
#define DUEL_RELEASE .525f
#define DUEL_FIRST_ARC .502f
#define DUEL_TEAM_THROW .70f
#define DUEL_CAST_READY .81f
#define DUEL_TEAM_LAND (DUEL_TEAM_THROW+.48f)
#define DUEL_TEAM_END (DUEL_TEAM_LAND+.87f)
#define DUEL_ORDER .46f
// The original bounce sound contains four diminishing notes, 32
// Game Boy refreshes apart, starting when the ball touches down.
#define DUEL_BOUNCE_STEP (32.f*70224.f/4194304.f)
#define DUEL_BALL_REST (.90f+DUEL_BOUNCE_STEP*3+.31f)
#define DUEL_RECALL_END .78f
#define DUEL_SWAP_WINDUP 1.65f
#define DUEL_SWAP_THROW (DUEL_SWAP_WINDUP+DUEL_RELEASE)
#define DUEL_SWAP_ARC .74f
#define DUEL_SWAP_LAND (DUEL_SWAP_THROW+DUEL_SWAP_ARC)
#define DUEL_SWAP_END (DUEL_SWAP_LAND+1.69f)
#define DUEL_STAND_X (-1.42f)
#define DUEL_STAND_Z 4.31f
static inline float duel_throw_time(bool entrance,float seconds) {
    if (!entrance) return DUEL_COCK+seconds;
    float pose=seconds-(DUEL_SLIDE+DUEL_SETTLE);
    return pose>0?pose:0;
}
typedef struct {float x,y,z,yaw,pitch,distance;} Lens;
enum { LOOK_FIELD=0, LOOK_TRAINER=5 }; // 1..4 are field positions plus one
typedef struct {
    Lens goal;
    float base;
    uint8_t focus;
    bool held, returning, neutral;
} BattleCamera;
typedef struct {float height,top,lift,center,shadow,reach;} DuelSize;
// World-space offset of the child's joint group for the confirmed
// Parental Bond hit. The mother stays on her original stage mark.
typedef struct {
    float shift[3],yaw;
    float x,z,radius;
    float contact[3];
} ChildLeap;
typedef struct {
    Battle battle;
    Lens camera,home;
    BattleCamera look;
    float mark[4],back,order_time;
    Pack *pack;
    float clock, elapsed, duration, victory_until;
    RewardPayout prize;
    uint8_t ending;
    uint16_t challenger;
    MoveFx fx;
    float low_hp_timer;
    float fx_offset; // negative through the windup, positive during the hit
    uint8_t overlay_sfx;
    FxPoint anchor[4];
    float start[4], fallen_x[4], fallen_z[4];
    int old_hp[4];
    uint32_t old_xp[4];
    const Trainer *trainer;
    struct Story *reply; // Defeated trainer's script, presented before the prize.
    struct Story *last_mon; // Map-script lastmonmsg, consumed on the final replacement.
    uint16_t previous[4], ball;
    uint8_t target, targets, attacker, slide, incoming;
    bool mega, aiming, forfeit, practice, showcase, details, skip_scene;
    unsigned serial;
    uint8_t motion[4], command, move, demo, song, sfx, ambush;
    bool choosing, declining, sent, visible[4], finished,ordering,wide,layered;
    char line[2][58];
    const char *player;
    uint16_t guest, cry;
    bool guest_shiny;
} Duel;

// The field closes on Orange, then the battle opens on the first wild
// opponent. A second opponent joins the shot without repeating the flash.
static inline bool duel_wild_intro(const Duel *d) {
    const Battle *b=&d->battle;
    return !d->demo && !d->trainer && !b->trainer && !b->safari.active &&
           b->phase==BATTLE_EVENT && b->event.kind==BE_APPEARED && b->event.side==1;
}
static inline float duel_field_seconds(bool stronger) {
    return (stronger?18:22)/30.f;
}

// Only a wild entrance already showed Orange drawing the Ball.
static inline bool duel_full_draw(const Duel *d) {
    return d->sent || d->trainer;
}

// The critical throw has its own Razor Wind cue before the toss. Keep
// the motion, path, recall flash and other sounds on the same time base.
static inline float duel_cast_delay(const Duel *d) {
    return d->demo?DUEL_RELEASE:DUEL_CAST_READY+(d->battle.critical_capture?20*MEGA_FRAME:0);
}
static inline float duel_safari_flight(const Duel *d) {
    return d->battle.event.detail==BATTLE_ROCK?16*MEGA_FRAME:30*MEGA_FRAME;
}
static inline bool duel_deflect(const Duel *d) {
    return !d->demo && (d->battle.trainer || (d->battle.wild_mega && !d->battle.boss_weakened));
}
static inline float duel_fx_time(const Duel *d) {
    return d->elapsed+d->fx_offset;
}

unsigned duel_card(const Trainer *tr);
unsigned duel_ball_row(unsigned row);
float duel_transition_seconds(const Duel *d,bool scatter);
bool duel_page(const Duel *d);
bool duel_prompt(const Duel *d);
bool duel_close(Duel *d,MenuInput input,float dt);
unsigned duel_trainer_music(const Trainer *tr,bool victory);
unsigned duel_special_music(uint16_t species,unsigned fallback);
bool duel_start(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *wild,uint32_t seed);
bool duel_trainer(Duel *d,Pack *p,const Game *g,const char *name,const Trainer *tr,Party *enemy,uint32_t seed);
bool duel_paired(Duel *d,Pack *p,const Game *g,const char *name,const Trainer *tr,Party *enemy,
                 uint32_t seed,const PartyMon *ally,uint8_t guest_class);
bool duel_safari(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *wild,uint32_t seed);
bool duel_wild_pair(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *wild,const PartyMon *ally,uint32_t seed);
const PartyMon *duel_member(const Duel *d,int side);
// Visual height in decimetres, without touching the registry or save.
unsigned duel_stature(uint16_t id);
DuelSize duel_size(uint16_t id);
typedef enum { DUEL_REEF, DUEL_SWIM, DUEL_HOVER } DuelFooting;
DuelFooting duel_footing(uint16_t id);
void duel_arrange(Duel *d);
void duel_position(const Duel *d,int side,float *x,float *z);
int duel_owner(const Duel *d,int slot);
void duel_stand(const Duel *d,int owner,float *x,float *z);
bool duel_substitute(const Duel *d,int side);
void duel_attack(const Duel *d,float x[4],float y[4],float z[4],float yaw[4],const float h[4]);
void duel_knockback(const Duel *d,int side,float *x,float *y,float *z);
bool duel_child(const Duel *d,ChildLeap *leap);
float duel_launch(const Duel *d);
void duel_lesson(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *partner);
bool duel_frame_input(Duel *d,Controls c,MenuInput *input,float dt);
void duel_update(Duel *d,MenuInput in,float dt);
void duel_show_move(Duel *d,uint16_t move);
void duel_show_move_from(Duel *d,uint16_t move,unsigned actor,unsigned target);
void duel_replay_move(Duel *d,float dt);
bool duel_mega_badge(const Duel *d,int side);
void duel_health(const Duel *d,int side,BattleMon *m);
uint16_t duel_species(const Duel *d,int side);
const PartyMon *duel_appearance(const Duel *d,int side);
bool duel_shiny(const Duel *d,int side);
