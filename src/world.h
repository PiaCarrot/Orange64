#pragma once
#include "island_time.h"
#include "visits.h"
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
       EW_GATE_STYLE, NS_GATE_STYLE, BARN_STYLE, CAVE_STYLE, CISSY_STYLE,
       ABANDONED_STYLE, RADIO_STYLE, FISH_LAB_STYLE, LODGE_STYLE, GLASS_STYLE, CURIO_STYLE,
       RANGER_STYLE, MANDARIN_HOME_STYLE, CLOSED_STYLE };
enum { BUILDING_COUNT=5, BUILDING_MAX=16 };
typedef struct {int x,z,w,d,entry,style;} Building;
extern const Building *buildings;
extern int building_count;

enum { VALENCIA, ROUTE, NORTH, HANGAR, TANGELO, ROUTE50, ROUTE51, JUNGLE,
       ROUTE52, MIKAN, RANCH, THICKET, ALTERING_CAVE,
       ROUTE53, ROUTE54, MANDARIN, ROUTE68_SOUTH, MILLSWEET, SUNBURST,
       CRYSTAL_1F, CRYSTAL_B1F, CRYSTAL_GATE, CRYSTAL_B2F, CRYSTAL_TREASURE,
       ROUTE55, ROUTE55_COVE, PINKAN,
       ROUTE56_WEST, FUKUHARA, ROUTE56_EAST, KINNOW, ROUTE57, OVALE,
       GRAPEFRUITS, ROUTE58, ROUTE58_EAST, NAVEL, ROUTE59, MORO,
       FUKUHARA_1F, FUKUHARA_TUNNEL, FUKUHARA_2F, FUKUHARA_B1F, FUKUHARA_B2F,
       FUKUHARA_B3F, FUKUHARA_PAST, FUKUHARA_2F_PAST,
       NAVEL_1F, NAVEL_2F, NAVEL_B1F, NAVEL_GYM, AREAS };
_Static_assert((int)AREAS<=FIELD_AREA_LIMIT,"No free field IDs");
// Legacy masks are used only by the first 64 maps and v1–v7 saves.
static inline uint64_t area_bit(unsigned area) {
    return area<AREAS && area<64?visit_bit(area):0;
}
enum { DIST_VALENCIA, DIST_TANGELO, DIST_JUNGLE, DIST_MIKAN, DIST_THICKET,
       DIST_CAVE, DIST_SUNBURST, DIST_MANDARIN, DIST_CRYSTAL, DIST_PINKAN,
       DIST_FUKUHARA, DIST_KINNOW, DIST_ROUTE57, DIST_GRAPEFRUITS, DIST_NAVEL,
       DIST_MORO, DIST_FUKUHARA_CAVE, DIST_FUKUHARA_PAST, DIST_MT_NAVEL, DIST_NAVEL_GYM,
       DISTRICTS };
_Static_assert((int)DISTRICTS<=FIELD_DISTRICT_LIMIT,"No free district snapshots");
static inline bool mandarin_link(unsigned d) {
    return d==DIST_SUNBURST || d==DIST_MANDARIN;
}
static inline bool paired_shore(unsigned d) {
    return d<=DIST_TANGELO || mandarin_link(d);
}
_Static_assert((DIST_SUNBURST^1)==DIST_MANDARIN && (DIST_VALENCIA^1)==DIST_TANGELO,
               "Each pair shares two terrain windows");
static inline bool cavern_district(unsigned d) {
    return d==DIST_CAVE || d==DIST_CRYSTAL || d==DIST_FUKUHARA_CAVE ||
           d==DIST_MT_NAVEL || d==DIST_NAVEL_GYM;
}
static inline bool cave_area(int area) {
    return area==ALTERING_CAVE || (area>=CRYSTAL_1F && area<=CRYSTAL_TREASURE) ||
           (area>=FUKUHARA_1F && area<=FUKUHARA_B3F) ||
           (area>=FUKUHARA_2F_PAST && area<=NAVEL_GYM);
}
static inline bool fukuhara_cave(int area) {
    return area>=FUKUHARA_1F && area<=FUKUHARA_B3F;
}
static inline bool flight_area(int area) {
    return (unsigned)area<AREAS && !cave_area(area) && area!=FUKUHARA_PAST;
}
extern unsigned field_district;
enum { ACT_ORANGE, ACT_YOUNGSTER, ACT_FISHER, ACT_LASS, ACT_TRAVELER, ACT_NORTH,
       ACT_IVY, ACT_MOM, ACT_CROSS, ACT_PRIMA, ACT_AIDE, ACT_COUNT };

enum { SHADOW_NONE, SHADOW_SKY, SHADOW_DEPTHS };
typedef struct {float x,z,dir;} RouteShadow;
// ShoreEvent.value gives each contact a medium, a per-map disappearance
// bit and the free horizontal/vertical ranges in source movement tiles.
#define SHADOW_PATH(kind,slot,x,z) ((kind)|(4u<<(slot))|((x)<<4)|((z)<<8))
static inline unsigned shadow_bit(unsigned path) {return (path>>2)&3;}

enum { SIGN, LOCAL, SHELL, ITEM, BERRY, BURIED, DIG, TREE, WHIRLPOOL, DOOR, CREATURE, SMASH, DEPTH, BOULDER, MONUMENT };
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
static inline float spot_x(const Spot *s) {return s->x+((s->type==WHIRLPOOL || s->type==BOULDER || s->type==SMASH)?0:.5f);}
static inline float spot_z(const Spot *s) {return s->z+((s->type==WHIRLPOOL || s->type==BOULDER || s->type==SMASH)?0:.5f);}

typedef struct {
    float right, up, orbit, tilt, zoom;
    int phase_step, hour_step, minute_step;
    bool edit_time, team, bag, fast, reel;
    bool digital, reset, action, start, cancel, next, prev, toggle_music;
    bool rise,descend;
    bool shortcut; // L + R pressed together on a free field frame
    bool camera_hold, camera_next; // Independent L and R in battle
} Controls;

enum { WAKE_COUNT=3, PRINT_COUNT=16 };
#define PRINT_SECONDS 4.f
#define SNOW_PRINT_SECONDS 4.8f
// Same line as east_surface and Fly, including the eastern half of the
// Route 58 approach and the trees outside the collision rectangle.
static inline bool snow_belt(unsigned district,int x,int z) {
    return district==DIST_NAVEL && (x>=128 || (x>=89 && z<141));
}
enum { FIX_HAIR, HANDS_ON_HIPS, WRISTBAND, IDLE_VARIANTS, COLD_IDLE=IDLE_VARIANTS };
static inline bool navel_cold(int area) {
    return area==NAVEL || (area>=NAVEL_1F && area<=NAVEL_B1F);
}
#define COLD_SECONDS 2.72f
typedef struct {
    float x,z,time,dir;
    bool board;
} Wake;
typedef struct {
    float x,z,time,dx,dz;
    bool left,snow;
} Footprint;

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
    uint16_t species,mega;
    uint8_t kind,slot,hint,openings,place,fruit,rig,form;
    bool shiny,launch,returning,tow,landing,powered;
    bool loan,grinding,skating; // A reserve loan ends as soon as the wheels touch ground.
    float circuit; // Distance along the optional Pinkan loop. Zero on the original paths.
    float jump_buffer,slide; // Grind to boardslide. Steering stays tangent to the rail.
    float pace,shallows;
    uint16_t dive_taken; // the five saved finds followed by this dive's broken rocks
    uint8_t dive_target,dive_action;
    float dive_time;
} Mount;

// Use a snapshot of the actual move user. Animations never own a pointer
// into the party and are not part of the save record.
typedef struct { uint16_t species; uint8_t form; bool shiny; } FieldPartner;
enum { ASSIST_NONE, ASSIST_CUT, ASSIST_SMASH, ASSIST_PUSH, ASSIST_CLIMB };
#define ASSIST_STRIKE .79f
#define ASSIST_ASCENT 1.76f
typedef struct {
    FieldPartner user;
    float start,contact,bearing,z0,yaw;
    uint8_t kind,area,object;
} FieldAssist;

// Offsets in field units. Leaving a puzzle room restores its GBC layout.
enum { CAVE_STONES=7 };
typedef struct { int8_t x,z; } StoneShift;
typedef struct { int8_t dx,dz; uint8_t x,z; } IceMotion;
typedef struct {
    StoneShift offset[CAVE_STONES];
    float left,brace;
    uint8_t moving;
    int8_t dx,dz;
    bool ready;
    FieldPartner user;
} Strength;

// The clock panel can audition a local effect without changing the map
// roll or music. A zeroed weather state is a clear sky on Auto.
enum { SKY_AUTO, SKY_STARFALL, SKY_RAIN, SKY_STORM, SKY_SNOW, SKY_SAND,
       SKY_HAIL, SKY_FOG, SKY_SUN, SKY_WEATHERS };
typedef struct {
    uint32_t random;
    float strength, age;
    uint8_t area, automatic, choice, preview, visible;
    bool night,defogged;
} FieldWeather;

typedef struct {
    uint32_t rng;
    float time;
    uint16_t item;
    uint8_t x,z,seconds;
} FieldDrop;

// The line is anchored to the shore and to the posed hands. This
// temporary state is discarded before entering battle or opening a menu.
typedef struct {
    float time,stop,x,z,tension;
    uint16_t rod;
    bool bite,retract,pond,landing;
} CastLine;

typedef struct {
    IslandClock clock;
    CastLine fishing;
    RoofFlight flight;
    Mount mount;
    Strength strength;
    FieldAssist assist;
    Spin spin;
    float bank, ride;
    float hop, hop_x, hop_z, climb;
    IceMotion ice;
    float ice_view; // eased puzzle camera, independent of the normal zoom
    float ice_balance; // one weight for the gliding pose and its reflection
    float still_time, gait, long_idle, long_idle_mix, pickup_time, wave_time;
    float reach, step_x, step_z;
    float conversation, framing, talk_turn, talk_x, talk_z;
    // Only active during a guided field shot. Never written into save data.
    enum { CUT_FREE, CUT_MARILL, CUT_MARILL_RUN, CUT_ROCKET, CUT_SHOVE,
           CUT_SCRAM, CUT_RESCUE, CUT_POOL, CUT_POOL_LEAVE, CUT_RIVAL, CUT_SCARE, CUT_RETREAT, CUT_GLANCE,
           CUT_REPLY, CUT_EXIT, CUT_GATE, CUT_OFFICER,
           CUT_BRIDGE, CUT_BRIDGE_WALK, CUT_BRIDGE_LEAVE, CUT_DESCEND, CUT_LAKE,
           CUT_TREMOR, CUT_CRYSTAL, CUT_HOMECOMING, CUT_PRIMA, CUT_GOODBYE,
           CUT_CALLOUT, CUT_RESERVE, CUT_RESUME, CUT_OUTCROP, CUT_ONIX, CUT_EAST } direction;
    float shot_time;
    uint8_t subject;
    float x,z, yaw, tilt, dir, facing, stride, distance, phase, time, speed, title_time, step_timer;
    float grove; // tracking camera to overhead walk, 0..1
    float trainer_time; // local movement clock, independent of cutscenes and battle turns
    uint16_t cry;
    uint8_t sfx,overlay_sfx;
    uint8_t feeder; // 0 when empty, otherwise Grassy through Crunchy in bag order
    uint8_t audition; // one-based, so track zero can override the automatic field cue
    int cue, area, selection, nearby, dialog, found, sound, costume, effect;
    uint8_t deck_style,owned_decks; // base deck is always available once the board is owned
    bool map, sailing, shore_lock, mute_music, area_on_board, replay_music, gathering, challenge, versus;
    float throw_ball;
    bool other_mom;
    bool at_desk,professor,shut,sleepy,underwater;
    float desk_pose,gesture,gaze,open_palm,pocket,seat;
    float npc_stride,npc_phase,cross_turn;
    int guest;
    float guest_x,guest_z,guest_dir;
    bool guest_speaking,dratini;
    // Transient map scenes. Only the corresponding island flags persist.
    bool celebi_declined,blood_moon;
    float cable,tremor,portal,summit_pan;
    bool roaming;
    uint8_t shadows_taken;
    uint8_t idle_variant, next_idle;
    uint64_t taken; // Active district, including the original 41-bit field.
    uint64_t stored[DISTRICTS],hidden,peer_hidden;
    FieldVisits visited;
    uint8_t gym_colors,gym_pair;
    uint16_t dig_warp;
    float gym_time,gym_badge;
    uint8_t district;
    bool crossing;
    Wake wake[WAKE_COUNT];
    unsigned wake_count;
    Footprint prints[PRINT_COUNT];
    unsigned print_count;
    FieldWeather weather;
    FieldDrop drop;
    // A dig can move a shell onto dry land without changing the map.
    // Only the permanent pickup bit goes into the save.
    Spot unearthed;
    float shell_time;
} Game;

static inline bool ice_moving(const Game *g) {return g->ice.dx || g->ice.dz;}

static inline bool on_excursion(const Game *g) {
    return g->mount.kind>=RIDE_FLY;
}
static inline bool in_hideaway(const Mount *m) {
    return m->kind==RIDE_COVE || m->kind==RIDE_GLADE;
}
bool surf_destination(const Game *g,float *x,float *z);
bool surf_approach(const Game *g,float *x,float *z);
bool field_open_water(const Game *g,float x,float z);
// The Millsweet HM trigger spans two pools and a very short, steep drop.
// The mesh has a vertex row at each end of the drop (shore_surface.py).
#define CAMP_RISE 10.5f
#define CAMP_CREST 40.f
#define CAMP_FOOT 42.f
static inline float camp_level(float z) {
    return z<=CAMP_CREST?CAMP_RISE:z>=CAMP_FOOT?0:
           (CAMP_FOOT-z)*(CAMP_RISE/(CAMP_FOOT-CAMP_CREST));
}

// The two four-unit-wide channels of Crystal B1F share the same lip.
// Each channel is two map squares across and four squares long. Align a
// rider in the selected channel, never on the rocks beside a waterfall.
static inline int cascade_lip(int area) {
    return area==MILLSWEET?36:28;
}
static inline int cascade_column(const Game *g) {
    if(!g->sailing || g->mount.launch || g->climb)return 0;
    if(g->area==MILLSWEET)
        return g->x>104 && g->x<112?(g->x<108?106:110):0;
    if(g->area!=CRYSTAL_B1F)return 0;
    return g->x>172 && g->x<176?174:g->x>188 && g->x<192?190:0;
}
static inline int facing_waterfall(const Game *g) {
    float foot=cascade_lip(g->area)+8;
    return g->z>=foot && g->z<foot+2.16f && (g->dir>2.28f || g->dir< -2.28f)?cascade_column(g):0;
}
// The past has permanent Blood Moon light. Only present-day exterior
// tiles depend on the clock. This predicate never changes encounter flags.
static inline bool fukuhara_moon(const Game *g) {
    if(g->area==FUKUHARA_PAST || g->area==FUKUHARA_2F_PAST)return true;
    return g->blood_moon && (fukuhara_cave(g->area) ||
          (g->area==FUKUHARA && island_period(&g->clock)==IW_NITE));
}
const char *field_weather_name(const Game *g);
static inline unsigned field_weather(const Game *g) {
    if(g->district==DIST_CRYSTAL)return SKY_AUTO;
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
    if(g->mount.kind==RIDE_BOARD && !g->area_on_board)return MUSIC_SKATEBOARD;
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
        case ROUTE53:case ROUTE54:
            return night?MUSIC_SOME_ROUTE_ORANGE_NIGHT:MUSIC_SOME_ROUTE_ORANGE;
        case MANDARIN:return MUSIC_CIANWOOD_CITY;
        case ROUTE68_SOUTH:return MUSIC_ROUTE_69;
        case MILLSWEET:return MUSIC_RANCH_THEME;
        case SUNBURST:case CRYSTAL_GATE:return MUSIC_MORO_ISLAND;
        case CRYSTAL_1F:case CRYSTAL_B1F:case CRYSTAL_B2F:case CRYSTAL_TREASURE:
            return MUSIC_CRYSTAL_CAVE;
        case ROUTE55:case ROUTE55_COVE:return night?MUSIC_SQUISHY_NIGHT:MUSIC_SQUISHY;
        case ROUTE56_WEST:case FUKUHARA:case ROUTE56_EAST:case KINNOW:
        case ROUTE57:case OVALE:case GRAPEFRUITS:case ROUTE58:
        case ROUTE58_EAST:case NAVEL:case ROUTE59:
            return night?MUSIC_SQUISHY_NIGHT:MUSIC_SQUISHY;
        case MORO:return MUSIC_MORO_ISLAND;
        case FUKUHARA_1F:case FUKUHARA_TUNNEL:case FUKUHARA_2F:
        case FUKUHARA_B1F:case FUKUHARA_B2F:case FUKUHARA_B3F:
            return g->blood_moon?MUSIC_BLOOD_MOON:MUSIC_UNION_CAVE;
        case NAVEL_1F:case NAVEL_2F:case NAVEL_B1F:return MUSIC_MT_NAVEL;
        case FUKUHARA_PAST:case FUKUHARA_2F_PAST:return MUSIC_NONE;
        case NAVEL_GYM:return MUSIC_GYM;
        case PINKAN:return night?MUSIC_PINKAN_ISLAND_NIGHT:MUSIC_PINKAN_ISLAND;
        default:return night?MUSIC_ROUTE_NIGHT:MUSIC_ROUTE;
    }
}

// Roll and pitch about the center of the deck, shared by rider and board.
typedef struct {float cr,sr,cp,sp;} BoardTilt;
float surf_pitch(const Game *g);
BoardTilt board_tilt(const Game *g);
void board_set_surface(float (*height)(float,float));
static inline float board_slide(const Game *g) {
    float f=g->mount.kind==RIDE_BOARD?g->mount.slide:0;
    return f*f*(3-2*f);
}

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
// The ordinary solid cliff tiles at these positions have their own
// sloped mesh, footholds and Rock Climb prompt.
typedef struct { int area, x, z; } ClimbFace;
static inline const ClimbFace *climb_wall(void) {
    static const ClimbFace hiker={ROUTE51,157,51},tower={MANDARIN,77,135};
    return field_district==DIST_TANGELO?&hiker:field_district==DIST_MANDARIN?&tower:0;
}

// The Navel ledges have four independent faces. The Fukuhara face
// spans three tiles and stays selected for the entire ascent/descent.
static inline const ClimbFace *climb_at(const Game *g) {
    static const ClimbFace long_wall={FUKUHARA,92+FIELD_UNIT(37),68+FIELD_UNIT(14)};
    static const ClimbFace navel[]={
        {NAVEL,128+FIELD_UNIT(14),56+FIELD_UNIT(13)}, {NAVEL,128+FIELD_UNIT(12),56+FIELD_UNIT(15)},
        {NAVEL,128+FIELD_UNIT(6),56+FIELD_UNIT(17)}, {NAVEL,128+FIELD_UNIT(22),56+FIELD_UNIT(17)}
    };
    if(g->area==FUKUHARA)return &long_wall;
    if(g->area==NAVEL) {
        for(unsigned i=0;i<sizeof(navel)/sizeof(*navel);i++)
            if((int)g->x/SPAN==navel[i].x/SPAN)return navel+i;
        return 0;
    }
    return climb_wall();
}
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
enum { SHELL_DIG=1 };
static inline bool dig_shell(int i) {
    return field_district==DIST_VALENCIA ? i==V_SEASHELL :
           spots[i].type==SHELL && shore_events[i].value==SHELL_DIG;
}
static inline bool field_spot_hidden(const Game *g,int i) {
    // Only Valencia uses the local Shell Box event as a prerequisite.
    // Route 58 checks for the box when the player picks up the shell.
    return shore_hidden(g,i) ||
           (field_district==DIST_VALENCIA && i==V_SEASHELL && !collected(g,V_BOX));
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
void field_crystal_pass(bool open);
bool field_stones_valid(int area,const StoneShift *offset,float px,float pz);
bool field_repair_vault(StoneShift *offset,float *px,float *pz);
static inline float field_rock_x(const Game *g,int i) {
    const Strength *s=&g->strength;
    return spot_x(spots+i)-(s->moving==i+1?s->left*s->dx:0);
}
static inline float field_rock_z(const Game *g,int i) {
    const Strength *s=&g->strength;
    return spot_z(spots+i)-(s->moving==i+1?s->left*s->dz:0);
}
float field_sidestep(const Game *g,float amount);
void field_arrive(Game *g,int area);
bool route_shadow(const Game *g,int kind,RouteShadow *out);
int shore_shadow(const Game *g,int i,RouteShadow *out);
void field_clear_tree(Game *g,int i);
void field_open_pass(Game *g,bool open);
void movement_input(Controls *c,int stick_x,int stick_y,int pad_x,int pad_y,bool fast_pad);
float stick_speed(float radius);
typedef struct {float run,hit;bool left;} Footfall;
Footfall advance_stride(Game *g,float distance,float dt);
void guest_snow_step(Game *g,float x,float z,float dir,float phase);
void update(Game *g, Controls input, float dt);
#include "navel_gym.h"
