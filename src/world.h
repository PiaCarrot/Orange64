#pragma once
#include "island_time.h"
#include <stdint.h>
#include <stdbool.h>

// Leave the imported blocks in their original coordinate system. Six
// additional streaming columns put the new headland west of those maps.
enum { SPAN=2, WEST=48, WIDTH=WEST+90*SPAN, HEIGHT=108*SPAN, ROUTE_X=WEST+2*SPAN,
       ROUTE_Z=56*SPAN, TOWN_X=WEST+42*SPAN, TOWN_Z=60*SPAN };
_Static_assert(WIDTH<=255 && HEIGHT<=255,"Field and event coordinates use bytes");
#define FIELD_UNIT(n) (SPAN*(n)+1)
#define FIELD_X(n) (WEST+FIELD_UNIT(n))
#define DEFAULT_DISTANCE 7.55f
#define CLOSE_DISTANCE 4.33f
#define HIGH_DISTANCE 17.9f
// Distances are in field units. A full stride covers two steps.
// Approximately 11 frames per step at a walk, 9-10 at a run at 30 fps.
#define WALK_SPEED 2.40f
#define RUN_SPEED 7.50f
#define WALK_STEP .900f
#define RUN_STEP 2.34375f
#define HOP_SECONDS .455f
#define SPIN_WINDUP_SECONDS 2.0f
#define SPIN_POSE_SECONDS 1.68f
#define PICKUP_RANGE 1.82f
#define STEP_TO_PICKUP .226f
#define GRASP_TIME .465f
#define STICK_CENTER .16f
enum { BANK_WIDTH=SPAN };
#define DEFAULT_PITCH .238f
#define LOCATION_SECONDS 3.0f
enum { HOME_STYLE, LOW_STYLE, HALL_STYLE, FLAT_STYLE, LAB_STYLE, HANGAR_STYLE,
       BEACH_STYLE, TRAD_STYLE, BERRY_STYLE, CENTER_STYLE, MART_STYLE, GYM_STYLE,
       EW_GATE_STYLE, NS_GATE_STYLE, BARN_STYLE, CAVE_STYLE, CISSY_STYLE };
enum { BUILDING_COUNT=5, BUILDING_MAX=16 };
typedef struct {int x,z,w,d,entry,style;} Building;
extern const Building *buildings;
extern int building_count;

enum { VALENCIA, ROUTE, NORTH, HANGAR, TANGELO, ROUTE50, ROUTE51, JUNGLE,
       ROUTE52, MIKAN, RANCH, THICKET, ALTERING_CAVE, AREAS };
enum { DIST_VALENCIA, DIST_TANGELO, DIST_JUNGLE, DIST_MIKAN, DIST_THICKET,
       DIST_CAVE, DISTRICTS };
extern unsigned field_district;
enum { ACT_ORANGE, ACT_YOUNGSTER, ACT_FISHER, ACT_LASS, ACT_TRAVELER, ACT_NORTH,
       ACT_IVY, ACT_MOM, ACT_CROSS, ACT_PRIMA, ACT_AIDE, ACT_COUNT };

enum { SHADOW_NONE, SHADOW_SKY, SHADOW_DEPTHS };
typedef struct {float x,z,dir;} RouteShadow;

enum { SIGN, LOCAL, SHELL, ITEM, BERRY, BURIED, DIG, TREE, WHIRLPOOL, DOOR, CREATURE, SMASH, DEPTH };
enum { SILENT, PING, GOT, OPEN, SPLASH, STEP, RUSTLE };
// tools/effects.py stores these sample IDs apart from procedural sounds.
enum {
    SFX_NONE,
    SFX_TACKLE=0x41, // Safari rock impact, already in move.sfx
    SFX_RAZOR_WIND=0x37, // shared with Razor Wind in move.sfx
    SFX_WARP_TO=0x13,
    SFX_WARP_FROM=0x14,
    SFX_GRASS_RUSTLE=0x17,
    SFX_WRONG=0x19,
    SFX_SQUEAK=0x1a,
    SFX_STRENGTH=0x1b,
    SFX_PLACE_PUZZLE_PIECE_DOWN=0x1e,
    SFX_PECK=0x2e,
    SFX_BIND=0x3b,
    SFX_DOUBLESLAP=0x44,
    SFX_WATER_GUN=0x4b,
    SFX_BUBBLEBEAM=0x51,
    SFX_SURF=0x53,
    SFX_FLASH=0xa9,
    SFX_STOP_SLOT=0xba,
#define EFFECT(name, id, gain) SFX_##name=id,
#include "effects.def"
#undef EFFECT
};
typedef struct {
    uint8_t x, z, type;
    const char *label, *line1, *line2;
} Spot;
static inline float spot_x(const Spot *s) {return s->x+(s->type==WHIRLPOOL?0:.5f);}
static inline float spot_z(const Spot *s) {return s->z+(s->type==WHIRLPOOL?0:.5f);}

typedef struct {
    float right, up, orbit, tilt, zoom;
    int phase_step, hour_step, minute_step;
    bool edit_time, team, bag, fast;
    bool digital, reset, action, start, cancel, next, prev, toggle_music;
    bool rise,descend;
    bool camera_hold, camera_next; // Independent L and R in battle
} Controls;

enum { WAKE_COUNT=3, PRINT_COUNT=16 };
#define PRINT_SECONDS 4.f
enum { FIX_HAIR, HANDS_ON_HIPS, WRISTBAND, IDLE_VARIANTS };
typedef struct {
    float x,z,time,dir;
    bool board;
} Wake;
typedef struct {
    float x,z,time,dx,dz;
    bool left;
} SandPrint;

typedef struct {
    float stick, arc, window, pause, direction, time, stop, end_angle, brake;
    bool tracking;
} Spin;

typedef struct {
    float time,seconds,x,y,z,yaw,look,turn;
    bool active,landing;
} RoofFlight;

// The party and stored field coordinates remain authoritative. Air and
// underwater excursions use their own local position until touchdown.
enum { RIDE_NONE, RIDE_BOARD, RIDE_SURF, RIDE_FLY, RIDE_DIVE, RIDE_COVE, RIDE_GLADE };
enum { MOUNT_BACK, MOUNT_TANDEM, MOUNT_COINS, MOUNT_BALLOON, MOUNT_GLIDER, MOUNT_CARRY };
enum { OPENINGS=3 };
typedef struct {
    float x,z;
} Opening;
typedef struct {
    float x,y,z,heading,pitch,bank,velocity,vertical,clock;
    float dx,dz,blend,look,alert,portrait,tilt;
    Opening opening[OPENINGS];
    uint16_t species;
    uint8_t kind,slot,hint,openings,place,fruit,rig;
    bool shiny,launch,returning,tow,landing;
    float pace,shallows;
} Mount;

// The clock panel can audition a local effect without changing the map
// roll or music. A zeroed weather state is a clear sky on Auto.
enum { SKY_AUTO, SKY_STARFALL, SKY_RAIN, SKY_STORM, SKY_SNOW, SKY_SAND,
       SKY_HAIL, SKY_FOG, SKY_SUN, SKY_WEATHERS };
typedef struct {
    uint32_t random;
    float strength, age;
    uint8_t area, automatic, choice, preview, visible;
    bool night;
} FieldWeather;

typedef struct {
    uint32_t rng;
    float time;
    uint16_t item;
    uint8_t x,z,seconds;
} FieldDrop;

typedef struct {
    IslandClock clock;
    RoofFlight flight;
    Mount mount;
    Spin spin;
    float bank, ride;
    float hop, hop_x, hop_z, climb;
    float still_time, gait, long_idle, long_idle_mix, pickup_time, wave_time;
    float reach, step_x, step_z;
    float conversation, framing, talk_turn, talk_x, talk_z;
    // Only active during a guided field shot. Never written into save data.
    enum { CUT_FREE, CUT_MARILL, CUT_MARILL_RUN, CUT_ROCKET, CUT_SHOVE,
           CUT_SCRAM, CUT_RESCUE, CUT_POOL, CUT_POOL_LEAVE, CUT_RIVAL, CUT_SCARE, CUT_RETREAT, CUT_GLANCE,
           CUT_REPLY, CUT_EXIT, CUT_GATE, CUT_OFFICER } direction;
    float shot_time;
    uint8_t subject;
    float x,z, yaw, tilt, dir, facing, stride, distance, phase, time, speed, title_time, step_timer;
    float grove; // tracking camera to overhead walk, 0..1
    float trainer_time; // local movement clock, independent of cutscenes and battle turns
    uint16_t cry;
    uint8_t sfx,overlay_sfx;
    uint8_t audition; // one-based, so track zero can override the automatic field cue
    int cue, area, selection, nearby, dialog, found, sound, costume, effect;
    bool map, sailing, shore_lock, mute_music, replay_music, gathering, challenge, versus;
    float throw_ball;
    bool other_mom;
    bool at_desk,professor,shut,sleepy;
    float desk_pose,gesture,gaze,open_palm,pocket,seat;
    float npc_stride,npc_phase,cross_turn;
    int guest;
    float guest_x,guest_z,guest_dir;
    bool guest_speaking,dratini;
    bool roaming;
    uint8_t shadows_taken;
    uint8_t idle_variant, next_idle;
    uint64_t taken; // Active district, including the original 41-bit field.
    uint64_t stored[DISTRICTS],hidden;
    uint16_t visited;
    uint8_t district;
    bool crossing;
    Wake wake[WAKE_COUNT];
    unsigned wake_count;
    SandPrint prints[PRINT_COUNT];
    unsigned print_count;
    FieldWeather weather;
    FieldDrop drop;
    // A dig can move a shell onto dry land without changing the map.
    // Only the permanent pickup bit goes into the save.
    Spot unearthed;
    float shell_time;
} Game;

static inline bool on_excursion(const Game *g) {
    return g->mount.kind>=RIDE_FLY;
}
bool surf_destination(const Game *g,float *x,float *z);
bool field_open_water(const Game *g,float x,float z);
const char *field_weather_name(const Game *g);
static inline unsigned field_weather(const Game *g) {
    const FieldWeather *w=&g->weather;
    unsigned key=w->choice?w->choice:w->automatic;
    if(key>=SKY_WEATHERS || (key==SKY_STARFALL && island_period(&g->clock)!=IW_NITE))
        return SKY_AUTO;
    return key;
}
static inline bool field_starfall(const Game *g) {
    return field_weather(g)==SKY_STARFALL;
}

// GetMapMusic and home/audionighttable.asm use wTimeOfDay. Lighting
// previews have no effect on the score until a time is applied.
enum {
    MUSIC_NONE=-1, // Scripted rest. The first cartridge cue stays at zero.
#define CUE(tag,title,source) MUSIC_##tag,
#include "scores.def"
#undef CUE
    MUSIC_COUNT
};
static inline int island_music(const Game *g) {
    if(g->audition && g->audition<=MUSIC_COUNT)return g->audition-1;
    if(g->cue>0 && g->cue<MUSIC_COUNT) return g->cue;
    if(g->mount.kind==RIDE_FLY)return MUSIC_SOARING;
    if(g->mount.kind==RIDE_DIVE)return MUSIC_DIVE;
    // GetMapMusic handles this event before the ordinary map themes.
    // Only a committed sky change affects the score during clock edits.
    if(field_starfall(g))return MUSIC_FALLING_STARS;
    bool night=island_period(&g->clock)==IW_NITE;
    switch(g->area) {
        case VALENCIA:return MUSIC_VALENCIA;
        case TANGELO:return MUSIC_SMALL_TOWN_ORANGE;
        case ALTERING_CAVE:return MUSIC_MT_MOON;
        case ROUTE50:case ROUTE51:case ROUTE52:
            return night?MUSIC_EARLY_ORANGE_ROUTE_NIGHT:MUSIC_EARLY_ORANGE_ROUTE;
        case JUNGLE:return MUSIC_TANGELO_JUNGLE;
        case MIKAN:return MUSIC_MIKAN_ISLAND;
        case RANCH:return MUSIC_RANCH_THEME;
        case THICKET:return MUSIC_NATIONAL_PARK;
        default:return night?MUSIC_ROUTE_NIGHT:MUSIC_ROUTE;
    }
}

// Roll and pitch about the center of the deck, shared by rider and board.
typedef struct {float cr,sr,cp,sp;} BoardTilt;
BoardTilt board_tilt(const Game *g);

extern const Spot *spots;
extern int spot_count;
extern const char *const names[];
#include "shore.h"
extern const int landing[][2];


// A field cell encodes both the walkable surface and its overlaid object.
// Plain terrain keeps its ASCII code. The remaining codes are local to a map.
typedef struct { char tile,ground; } FieldCell;
extern FieldCell field_cells[256];
extern uint8_t tiles[HEIGHT][WIDTH];
static inline char ground_at(int x,int z) {
    return (unsigned)x < WIDTH && (unsigned)z < HEIGHT ? field_cells[tiles[z][x]].ground : ' ';
}

static inline char tile(int x, int z) {
    return (unsigned)x < WIDTH && (unsigned)z < HEIGHT ? field_cells[tiles[z][x]].tile : ' ';
}
// Solid undergrowth, broadleaf crown or palm inside a continuous wood.
// An isolated palm ('T') still has its own circular trunk collision.
static inline bool forest(char t) {return t=='W' || t=='K' || t=='P';}
// The cove on the north side slopes down to the water. On the other
// sides a real cliff separates the two traversable surfaces.
static inline bool on_bluff(int x,int z) {
    return !field_district && x<WEST+4 && z>=132 && z<=184;
}
static inline bool crosses_bluff(int x,int z,int u,int v) {
    if (!on_bluff(x,z) && !on_bluff(u,v)) return false;
    char a=ground_at(x,z),b=ground_at(u,v);
    return (a=='~' || a==',')!=(b=='~' || b==',');
}
static inline bool collected(const Game *g, int i) {
    return (g->taken >> i) & 1;
}
enum { V_BOX=13, V_SEASHELL=41 };
static inline bool dig_shell(int i) {
    return field_district==DIST_VALENCIA && i==V_SEASHELL;
}
static inline bool dig_required(const Game *g,int i) {
    return spots[i].type==BURIED || (dig_shell(i) && !g->unearthed.type);
}
static inline const Spot *field_spot(const Game *g,int i) {
    return dig_shell(i) && g->unearthed.type?&g->unearthed:spots+i;
}
void field_pickup(Game *g,int i);
static inline int area_at(int x, int z) {
    if(field_district)return shore_area(field_district,x,z);
    if (x<WEST && z>=ROUTE_Z) return HANGAR;
    return z < ROUTE_Z ? NORTH : x < TOWN_X ? ROUTE : VALENCIA;
}
int block_at(int x, int z);
bool solid(char t);
void start_game(Game *g);
void field_reset(Game *g);
void field_restore_obstacles(const Game *g);
float field_sidestep(const Game *g,float amount);
void field_arrive(Game *g,int area);
bool route_shadow(const Game *g,int kind,RouteShadow *out);
void field_open_pass(Game *g,bool open);
void movement_input(Controls *c,int stick_x,int stick_y,int pad_x,int pad_y,bool fast_pad);
void update(Game *g, Controls input, float dt);
