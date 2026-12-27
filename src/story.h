#pragma once
#include "duel.h"
#include "indoors.h"
#include "story_text.h"

typedef struct Adventure Adventure;

// Walk routes are expressed in original tile centres indoors and field
// coordinates outdoors. Applying the same path to a follower keeps the
// tail of the line on the footpath when the leader turns a corner.
typedef struct {
    float x,z,dir,stride,phase,sit;
    int role;
} StoryActor;

enum { SEAT_FREE, SEAT_ENTER, SEAT_REST, SEAT_LEAVE };
typedef struct {
    int state,target;
    bool released,blocked;
    float x,z,from_x,from_z,dx,dz,facing,press,time;
} Chair;
typedef struct {
    float x,z;
} Waypoint;
enum {
    STORY_COLUMNS=9, STORY_ROWS=8, STORY_WIDTH=242, STORY_ROW_BYTES=100,
    STORY_STOPS=20
};
typedef enum { ASK_NONE,ASK_YES,ASK_NAME,ASK_DOLL,ASK_HOPE,ASK_KEYBOARD,ASK_ISLAND } Question;
enum {
    WAKE_DOZE, WAKE_LOOK, WAKE_HOUR, WAKE_CONFIRM_HOUR, WAKE_MINUTE, WAKE_CONFIRM_MINUTE,
    WAKE_RESPONSE, WAKE_DAY, WAKE_CONFIRM_DAY, WAKE_NAP, WAKE_CALL, WAKE_BLINK
};
#define WAKE_DURATION 2.72f
#define IVY_TOSS_DURATION 1.36f
#define IVY_SCOOP .25f
#define IVY_RELEASE (IVY_SCOOP+.27f*IVY_TOSS_DURATION)
#define IVY_OPEN (IVY_RELEASE+.61f)
#define IVY_REVEAL (IVY_OPEN+.66f)
static inline bool ivy_example(int line) {
    return line>=LINE_IVY_SPEECH_4 && line<=LINE_IVY_SPEECH_7;
}
typedef struct Story {
    int room;
    int setup,hour,minute,weekday;
    bool time_changed;
    float lesson_time,desk,ball_time,display_time;
    float room_reveal;
    Lens shot;
    StoryActor hero,host,helper;
    StoryActor visitor[11];
    uint8_t visitors,source[13],period;
    uint32_t props; // Occupied items and creatures by map object number
    // Persistent state lives in Adventure. These are only used while an
    // interaction or a single, uninterruptible gym hop is on screen.
    char speaker[24];
    uint16_t script,stage,talk_line,clinic_frame;
    uint8_t object,interact_area;
    float wait;
    float jump,jump_x,jump_z,jump_from_x,jump_from_z;
    int16_t panel_x,panel_z;
    uint16_t offer;
    uint8_t options,field_pick; // selected party slot + 1 during a field script, 0 for automatic
    char labels[7][28],extra[56];
    uint16_t values[7];
    bool background,startled;
    float hop_height;
    Chair chair;
    LineId line;
    int offset,choice,log,focus,page_number;
    Question ask;
    float elapsed,repeat,badge,look,fade,yaw;
    float reveal;
    uint8_t shown[2];
    uint16_t preview;
    char page[2][STORY_ROW_BYTES];
    char text[STORY_TEXT_CAPACITY+80];
    char name[PARTY_NAME_SIZE];
    bool naming,downstairs,wingull,door_lock,selecting,leading,dragon;
    Waypoint path[STORY_STOPS];
    int next,length,arrive;
    float speed;
} Story;

// Number of rows the shutter covers from each edge of the 240-line frame.
static inline int story_cover(const Story *s) {
    float t=s->fade/.35f;
    return t>=1?120:t>0?(int)(120*t*t):0;
}

bool story_indoor_gift(const Adventure *a,int room);
bool story_itemfinder(const Adventure *a);
void story_open(Adventure *a,Game *g);
void island_restore(Adventure *a,Game *g);
void island_flags(Adventure *a,Game *g);
void island_defeat_text(Adventure *a,int code);
bool island_defeat_next(Story *s,const char *player);
void island_after_duel(Adventure *a,Game *g,int code);
void island_blackout(Adventure *a,Game *g,unsigned lost);
void island_return(Adventure *a,Game *g,bool teleport);
void island_ancient_return(Adventure *a,Game *g);
int island_interior_music(int room,const Game *g);
void story_update(Adventure *a,Game *g,Controls c,MenuInput key,float dt);
const char *story_field_move(Adventure *a,Game *g,int slot,uint16_t move);
bool story_field(Adventure *a,Game *g,Controls c,MenuInput key,float dt);
bool story_crossing(Adventure *a,Game *g,float old_x,float old_z);
void story_resume(Adventure *a,Game *g);
const char *story_choice(Question ask,int index);
int story_options(Question ask);
char story_letter(int index);
int story_target(const Adventure *a);
int story_lookout(const Story *s);
void story_page(Story *s);
bool story_printing(const Story *s);
int story_width(const char *s);
