#pragma once
#include "world.h"
#include "ground_codec.h"

static inline int ground_rate(unsigned district) {
    return district==DIST_VALENCIA?GROUND_HOME:GROUND_SHORE;
}

// 8x8 field units per visual sector and four-by-four active slots. Sectors
// share their elevation samples regardless of texture level.
enum { SECTOR=8, COLS=(WIDTH+7)/8, ROWS=(HEIGHT+7)/8,
       FIELD_COLS=4*COLS+1, FIELD_ROWS=4*ROWS+1, WINDOW=4 };
typedef struct {
    uint8_t x,z;
    uint16_t page;
    bool detail;
} Sector;

typedef struct {float x,y;} Vec2;
typedef struct {
    Vec2 loop[4];
    int left, right;
    float current_y, min_x, max_x;
} OverworldStep;
typedef struct {
    int min_x, max_x, y;
    bool has_more;
} OverworldSlice;

void overworld_start(OverworldStep *s, float x,float z,float sn,float cs,
                     float range, float width);
OverworldSlice overworld_step(OverworldStep *s);
// One 32-bit sample per shared vertex. The high nibble of detail narrows
// the bank surface in X/Z. The low nibble holds cool ambient shade.
typedef struct {int16_t elevation; uint8_t brightness,detail;} GroundSample;
// Each entry addresses a shared 4x4 block of unchanged vertex samples.
enum { GROUND_COLS=(FIELD_COLS+3)/4, GROUND_ROWS=(FIELD_ROWS+3)/4,
       GROUND_WORDS=(GROUND_COLS*GROUND_ROWS+1)&~1 };
typedef struct {
    uint16_t base[GROUND_WORDS];
    GroundSample samples[];
} GroundMap;
// Only movement squares on opposite sides of a drop need private corners.
// NW, NE, SW, SE in the same 1/128 units and triangle order as the base grid.
typedef struct { uint8_t x,z; int16_t y[4]; } GroundCut;
void ground_init(const GroundMap *data,unsigned district);
const GroundCut *ground_cut(int x,int z);
uint16_t ground_splits(int x,int z);
float ground_corner(int x,int z,int corner);
float ground_y(float x,float z);
uint32_t ground_vertex(int x,int z,int16_t *pos);


void overworld_init(void);
// start_game installs the first collision map before the scene is created.
void overworld_collision(unsigned district,uint8_t grid[HEIGHT][WIDTH],
                         FieldCell *cells,unsigned *used);
void overworld_set_district(unsigned district);
// Geometry generation is single-threaded. A peer pass samples the other
// window's height map, then restores the active field before drawing.
bool overworld_ground(bool peer);
bool overworld_focus(unsigned district);
const uint16_t *overworld_pages(bool peer);
void indoor_set_atlas(unsigned bank);
uint16_t *indoor_pages(void);
// Each battle side needs two full rig slots. Keep the stage at the end
// of the window and let the effects bank use the gap after the atlas.
enum { STAGE_MODEL_BYTES=37152, STAGE_SIDE_BYTES=2*STAGE_MODEL_BYTES,
       STAGE_FX_BYTES=32768, STAGE_RING_BYTES=32768,
       STAGE_LAYER_OFFSET=51200, STAGE_LIMIT=65536 };
// Slot 3 holds one battle effect, outside the atlas and all four actors.
void *overworld_borrow(int side,unsigned size);
void overworld_yambera_art(void *target,unsigned capacity);
uint64_t overworld_read_far(unsigned page,void *dst);
// A single far transfer may be active while building that page's mesh.
// Complete either read with overworld_finish_distant before the next one.
uint64_t overworld_read_distant(unsigned district,unsigned page,void *dst);
void overworld_finish_distant(uint64_t ticket,void *dst);
int overworld_prepare(float x,float z,float focus_x,float focus_z,float sn,float cs,
                      float range,float half_width,int budget);
const Sector *overworld_sector(int i);
// After prepare, at most one unloaded page may replace an unused slot.
void overworld_approach(const uint16_t *pages,int left,int top);
uint8_t *overworld_image(const Sector *s);
// Optional second window. Return NULL while its upload budget is spent.
uint8_t *overworld_peer_image(int u,int v,int id,int *budget);
unsigned overworld_district(void);
uint16_t *overworld_palette(void);
float vertex_y(int x,int z);
