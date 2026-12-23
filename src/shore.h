#pragma once

// The edge of a movement tile is two field units. Warp numbers and map
// objects are one-based, as in the source. The upper byte is the map group.
typedef struct {
    uint16_t to;
    uint8_t x,z,index,side;
} ShoreWarp;
typedef struct {
    uint16_t map;
    uint8_t district,x,z,w,d,exits;
    const uint8_t *blocks;
    const char (*quadrants)[4];
    const ShoreWarp *warps;
} ShoreArea;
typedef struct {
    uint16_t value; // permanent item, species or actor role as appropriate
    uint8_t area,index;
} ShoreEvent;
extern const ShoreArea shores[AREAS];
extern const ShoreEvent *shore_events;

int shore_area(unsigned district,int x,int z);
int shore_by_id(uint16_t id);
const ShoreWarp *shore_exit(unsigned area,int index);
const ShoreWarp *shore_gate(int area,int x,int z);
int shore_find(int area,int type,int object);
void shore_switch(Game *g,unsigned district);
void shore_bind(const Game *g);
void shore_reset(Game *g);
void shore_day(Game *g);
int shore_total(void);
int shore_count(int district);
uint64_t shore_allowed(int district);
uint64_t shore_berries(int district);
uint64_t shore_objects(const Game *g,int district);
// Project a step past the edge without changing districts or testing
// collision. The texture streamer can ask about a longer step ahead.
int shore_landing(const Game *g,float dx,float dz,float *to_x,float *to_z);
bool shore_edge(Game *g,float dx,float dz);
static inline float shore_x(unsigned area,int x) {return shores[area].x+FIELD_UNIT(x);}
static inline float shore_z(unsigned area,int z) {return shores[area].z+FIELD_UNIT(z);}
static inline bool shore_hidden(const Game *g,unsigned i) {
    return ((g->hidden>>i)&1)!=0;
}
