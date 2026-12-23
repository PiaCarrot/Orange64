#pragma once
#include "battle_data.h"

// One effect is live at a time. Its timeline fits in a single retired
// terrain slot, independently of the four battler meshes and indoor atlas.
typedef struct {
    const uint8_t *data;
    float seconds, strike; // seconds to first contact, shared by pose and mesh
    uint16_t move, bytes, frames, cursor;
    uint8_t actor, target;
    bool charge;
} MoveFx;
typedef struct { int x,y; } FxPoint;
typedef struct { float x,y,angle,scale,z; } FxPose;
enum { FX_AUTO, FX_FIRST, FX_SECOND, FX_STILL, FX_EXTRA };

// World-space effects share an event timeline for sound, camera and movement.
typedef enum { FX_PARTICLES, FX_BREAKER, FX_WHIRL, FX_FALL, FX_STONE, FX_SPIRES, FX_QUAKE, FX_WEATHER, FX_TRAVEL,
               FX_FLAME, FX_SPRAY, FX_BEAM, FX_VINE, FX_ORB, FX_LEAVES, FX_WIND } FxMesh;
FxMesh move_fx_mesh(const MoveFx *f);
typedef enum { PATH_FIXED, PATH_RAM, PATH_DASH, PATH_LEAP, PATH_SOAR,
               PATH_FLY, PATH_DIG, PATH_TOSS, PATH_SWING, PATH_SNAP } FxPath;
FxPath move_fx_path(uint16_t move);

// Action selection is separate from the arena effect. Neither function
// reads the battle RNG or changes the result of an attack.
int move_action(uint16_t species,uint16_t move);
bool move_fx_has_charge(uint16_t move);
bool move_fx_start(MoveFx *f,uint16_t move,int actor,int target,bool charge);
// Seconds into the animation at which a successful attack connects.
float move_fx_impact(const MoveFx *f);
uint8_t move_fx_sound(MoveFx *f,float elapsed); // 255 means the actor's cry
// Scroll X/Y, brightness, BG effect IDs 3..7, sound, visible objects,
// palette-2 objects and objects covering the target, in source order.
enum { FX_SOUND=8, FX_OBJECTS, FX_BOLT_CORE, FX_CONTACT, FX_FRAME_BYTES };
const uint8_t *move_fx_frame(const MoveFx *f,float elapsed);
bool move_fx_bg(const uint8_t *frame,int effect);
FxPose move_fx_pose(const MoveFx *f,int side,float elapsed);
FxPoint move_fx_shake(const MoveFx *f,float elapsed);
