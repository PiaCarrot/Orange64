#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "bag.h"

// Cast IDs are also the script's object handles. The two owners and
// their Nidoran move between indoor and outdoor copies of the same town.
enum { YA_ORANGE, YA_MARIA, YA_TONY, YA_EMILY, YA_RALPH,
       YA_ARTICUNO, YA_ZAPDOS, YA_MOLTRES, YA_NONE };
enum { YS_FREE, YS_ENTRANCE, YS_CHASE, YS_REUNION, YS_BIRDS, YS_CHAT };
enum { YD_DOWN, YD_UP, YD_LEFT, YD_RIGHT };
enum { YAM_FIRST_LOCAL=17, YAM_RESIDENTS=6 };
typedef struct {
    float dx,dz,wait,walk;
    int8_t tx,tz;
    uint8_t dir,seed;
} YamWalker;
typedef struct {
    float x,z,dir,jump,walk;
    bool visible;
} YamFigure;
typedef struct {
    const char *first,*second,*speaker;
    uint8_t voice,more;
} YamPage;
typedef struct {
    YamFigure cast[YA_NONE];
    uint32_t flags;
    uint16_t pc,back,path;
    uint8_t scene,subject,mover,heart,pose,dir,col,value,voice;
    bool active,moving,quiet,fading,align;
    float elapsed,wait,sound,t,span,start_x,start_z,end_x,end_z,fade,mix;
} YamEvent;

// Everything including the temporary Bag belongs to the title visit.
// It never aliases the story's inventory, script flags, party or save.
typedef struct {
    float x,z,yaw,tilt,distance,facing,age,fly,pan,focus,shake;
    float arm,pitch,paddle;
    float x0,z0,x1,z1,step;
    float return_yaw,return_tilt,return_distance;
    int16_t return_cue;
    uint8_t room,house,look,view,speaker,trip,cleared;
    bool talking,sailing,found;
    uint8_t page,shakes,hidden;
    float contact,tree_hold;
    YamWalker locals[YAM_RESIDENTS];
    Bag bag;
    YamEvent event;
} Yambera;

enum { YAM_TOWN, YAM_DOWNSTAIRS, YAM_UPSTAIRS };
enum { YAM_HOUSE, YAM_CLINIC, YAM_MART, YAM_CHURCH, YAM_SIGN, YAM_TREE,
       YAM_LOCAL, YAM_CAVE, YAM_OWNER, YAM_PET, YAM_BOOKS, YAM_TV, YAM_BERRY,
       YAM_STAIRS, YAM_EXIT, YAM_TUTOR, YAM_SAPLING, YAM_TM };
enum { YAM_EMILY=1, YAM_RALPH, YAM_DYNA=16, YAM_WEST=28, YAM_EAST, YAM_DISC, YAM_SLOWPOKE, YAM_LANDMARKS };
enum { YAM_STEPS_UP=YAM_LANDMARKS,YAM_STEPS_DOWN,YAM_HOME_EXIT,YAM_BOOKCASE,YAM_SCREEN,
       YAM_BOARD,YAM_DOCK,YAM_DROP,YAM_CLIMB,YAM_RIDGE,
       YAM_ACTOR, YAM_HIDDEN=YAM_ACTOR+YA_NONE };
enum { YAM_OVERLOOKS=6, YAM_RIDGE_VIEW };
typedef struct {
    uint8_t kind,x,z,room;
    int role;
    const char *name;
} YamSpot;
extern const YamSpot yam_spots[YAM_LANDMARKS];
// The renderer, prompts and collision all use the same moving centre.
static inline const YamWalker *yam_location(const Yambera *y,int id,float *x,float *z) {
    const YamSpot *s=yam_spots+id;
    *x=s->x;*z=s->z;
    if(s->kind!=YAM_LOCAL)return NULL;
    const YamWalker *w=&y->locals[id-YAM_FIRST_LOCAL];
    *x+=w->dx;*z+=w->dz;
    return w;
}
typedef struct { uint8_t x,z,narrow; } YamPlant;
extern const YamPlant yam_plantings[];
extern const int yam_tree_count;
const YamPage *yam_page(const Yambera *y);
bool yam_at_home(const Yambera *y);
bool yam_here(const Yambera *y,int i);
bool yam_chasing(const Yambera *y);
bool yam_birds_released(const Yambera *y);
uint16_t yam_companion(const Yambera *y);
int yam_block(int col,int row);
char yam_tile(int room,int x,int z);
bool yam_trail(int x,int z);
float yam_height(float x,float z);
const char *yam_prompt(const Yambera *y);
static inline bool yam_rock(int i,int j) {
    i=i<0?0:i>29?29:i;
    j=j<0?0:j>29?29:j;
    int b=yam_block(i,j);
    return (b>=0x40 && b<=0x4f && b!=0x4b) || b==0x2a;
}
void yam_camera_clear(const Yambera *town,float x,float y,float z,float yaw,float *pitch,float *distance);
