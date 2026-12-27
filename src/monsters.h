#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <t3d/t3d.h>

// Use raw IslandWalker IDs, including forms, and actor slots 0..3.
// The four battle actors share the two existing terrain staging areas.
// Load or release them between completed frames.
bool monster_load(int side, uint16_t species, bool shiny);
void monster_swim(unsigned side,float pull);
bool monster_load_form(int side,uint16_t species,bool shiny,uint8_t form);
bool monster_load_helper(int side,uint16_t species,bool shiny,uint8_t form);
bool monster_load_ride(uint16_t species,bool shiny,uint8_t form);
bool monster_load_gender(int side,uint16_t species,bool shiny,bool female);
// Wingull and the beach encounter must coexist with every terrain slot.
bool monster_load_field(int side, uint16_t species, bool shiny);
// Dive only. Slot 1 lives in the unused portion of the battle pose loan.
bool monster_load_school(uint16_t species);
void monsters_enter_field(void);
void monsters_keep_field(unsigned mask);
void monsters_bank_rider(float roll,float pitch,float height,float forward);
// Select the flying rig for the field mount in slot 2, until monsters_begin.
// Call after monsters_bank_rider. The pivot is a saddle or a pair of claws.
void monsters_flight(float speed);
void monsters_coin_wind(float speed);
// After drawing a flying Doduo or Dodrio, get both sole positions in
// world units relative to the draw origin, with bank and yaw applied.
// Foot i's power stroke bottoms out at seconds*15 + i*pi near pi.
bool monsters_kicks(float feet[2][3]);
void monsters_unload(void);

typedef enum {
    MONSTER_IDLE, MONSTER_ATTACK, MONSTER_CRITICAL, MONSTER_HIT, MONSTER_FAINT,
    MONSTER_EXTRA, MONSTER_RETURN
} MonsterMotion;
// Call once on the relevant battle event, with the same seconds clock as
// monster_draw. Returns duration in seconds, or zero for idle/unavailable.
// A new call can interrupt any previous motion. Faint holds its last frame.
// MONSTER_RETURN is a centered 0.42 s gait where a source stride exists.
// The caller supplies stage displacement and can use its own fallback when
// this call returns zero. An unavailable return leaves the current pose alone.
float monster_play(int side, MonsterMotion motion, float seconds);

// The caller owns the transient T3D vertex buffer and camera. Capacity is
// measured in single vertices (two per T3DVertPacked). Complete the frame
// before reusing either the buffer or a character's current expression.
void monsters_begin(T3DVertPacked *vertices, int capacity);
void monsters_eye(float x, float y, float z);
// Curl a long resting tail towards the near side, clear of a teammate.
void monsters_formation(float curl);
// Apply the grounded Charizard call over the resting skeleton for this draw.
void monsters_reveal(float bow,float call,float spread);
// Center at (x,y,z), with feet on y. World units, +Z forward, yaw in radians.
// Field Wingull 254 uses its body center. Full wingspan is 3*height. Hold seconds=0
// for the perch (feet at y-.15*height), then 0..1.8 for the one-shot takeoff.
void monster_draw(int side, float x, float y, float z, float yaw, float height, float seconds);
// Offset the child skeleton of Mega Kangaskhan after posing the pair.
void monster_draw_pair(int side,float x,float y,float z,float yaw,float height,float seconds,
                       const float offset[3]);

// The current pose supplies its launch point in stage coordinates after
// monster_draw. Stand-ins use central anchors supplied by the caller.
bool monster_launch_point(unsigned side,float xyz[3]);
float monster_center_height(unsigned side);

// Draw a native or compact 3DS-style stamp within this rectangular cell.
// Use a steady zero pulse for fainted members. No model slots are needed.
void monster_stamp(uint16_t *fb,uint16_t species,bool shiny,int x,int y,int width,int height,int pulse);

// Requires filesystem/monster.icons in the cartridge manifest.
// Draw either of the two 16x16 IslandWalker party icon frames, top left at
// (x,y). The UI owns the 320x240 RGBA5551 framebuffer and cache management.
void monster_icon(uint16_t *fb, uint16_t species, bool shiny, int x, int y, int scale, int frame);
