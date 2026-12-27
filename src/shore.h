#pragma once
#include "islands.h"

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

// Project the connected sea routes into the same field units as Pinkan.
// Each origin is the displacement from bank coordinates to world space.
// Gatehouse connections are deliberately absent from the free edges.
static inline bool eastern_shore(unsigned d) {
    return d>=DIST_PINKAN && d<=DIST_MORO;
}
static inline int sea_origin_x(unsigned d) {
    static const int16_t x[]={-124,68,248,352,456,464,412};
    return eastern_shore(d)?x[d-DIST_PINKAN]:0;
}
static inline int sea_origin_z(unsigned d) {
    static const int16_t z[]={-100,-68,-104,-252,-212,-304,-104};
    return eastern_shore(d)?z[d-DIST_PINKAN]:0;
}
static inline bool coast_join(int a,int b) {
    if(a>b) {int tmp=a;a=b;b=tmp;}
    switch(a) {
        case PINKAN:return b==ROUTE56_WEST;
        case FUKUHARA:return b==ROUTE56_EAST;
        case ROUTE57:return b==GRAPEFRUITS;
        case OVALE:return b==ROUTE58;
        case GRAPEFRUITS:return b==ROUTE58 || b==ROUTE58_EAST || b==ROUTE59;
        default:return false;
    }
}

static inline bool in_area(const ShoreArea *a,int x,int z) {
    return (unsigned)x-a->x<a->w && (unsigned)z-a->z<a->d;
}
// New districts use half-open source rectangles until they need their own
// boundary rules. Never pick a map by import order when two claim a tile.
static inline int shore_match(const ShoreArea *maps,int count,unsigned district,int x,int z) {
    int found=-1;
    for(int i=0;i<count;i++) {
        if(maps[i].district!=district || !in_area(maps+i,x,z))continue;
        if(found>=0)return -1;
        found=i;
    }
    return found;
}
// Returns -1 for unknown districts or an unassigned or ambiguous new tile.
int shore_area(unsigned district,int x,int z);
int shore_by_id(uint16_t id);
char dive_cell(int area,int col,int row);
bool dive_patch(int area,float x,float z);
const ShoreWarp *shore_exit(unsigned area,int index);
const ShoreWarp *shore_dig_exit(unsigned area,uint16_t warp);
uint16_t shore_dig_entry(const Game *g,unsigned area,unsigned index);
const ShoreWarp *shore_gate(int area,int x,int z);
int shore_find(int area,int type,int object);
void shore_switch(Game *g,unsigned district);
void shore_bind(const Game *g);
void shore_reset(Game *g);
void shore_day(Game *g);
int shore_total(void);
int shore_count(int district);
const Building *shore_building(unsigned district,unsigned index);
const Spot *shore_object(unsigned district,unsigned index,const ShoreEvent **event);
char shore_base(unsigned area,int x,int z);
// The source collision controls who can grind and where a transfer is due.
static inline bool skate_map(int area) {
    return area==PINKAN || area==GRAPEFRUITS;
}
static inline bool rail_bank(void) {
    return field_district==DIST_PINKAN || field_district==DIST_GRAPEFRUITS;
}
static inline char skate_rail(int x,int z) {
    char t=shore_base(field_district==DIST_GRAPEFRUITS?GRAPEFRUITS:PINKAN,x,z);
    return t=='t' || t=='T' || t=='V'?t:0;
}
// The two tips at the south end are separated by a single hop quadrant.
// The middle V is air. Only the V's at the ends have steel beneath them.
static inline bool rail_gap(int x,int z) {
    return skate_rail(x,z)=='V' && skate_rail(x-2,z)=='V' && skate_rail(x+2,z)=='V';
}
// One sample per world unit, in sixteenths. The renderer and the board
// interpolate the same bends and heights within the original rail cells.
typedef struct { int8_t bend,lift; } RailPoint;
typedef struct {
    uint8_t x,z,length;
    bool horizontal,gap;
    RailPoint point[21];
} SkateRail;
// A rail's deck is level with its two cliff landings. The lift samples
// describe only the bow in the beam, independent of sea level below it.
enum { PINKAN_RAILS=4, GROVE_RAILS=4, RAIL_LIP=17, RAIL_COAST=44, RAIL_SADDLE=88 };
static inline float rail_deck(float x) {
    if(field_district==DIST_GRAPEFRUITS)return x<130?3.625f:5.25f;
    return (x>=178?RAIL_COAST:RAIL_SADDLE)/16.f;
}
extern const SkateRail skate_tracks[PINKAN_RAILS],grove_tracks[GROVE_RAILS];
float skate_lift(float x,float z);
enum { RAIL_LEFT, RAIL_RIGHT, RAIL_UP, RAIL_DOWN };
int rail_jump_control(const Game *g);
typedef struct {float x,y,z,at;} RailNode;
typedef struct {const RailNode *nodes; int count,lip[2];} RailCircuit;
const RailCircuit *pinkan_circuit(void);
float next_rail_jump(float at);
static inline bool riding_circuit(const Game *g) {
    return g->mount.kind==RIDE_BOARD && g->mount.circuit>0 && g->area==PINKAN;
}
#define RAIL_GRAB_SECONDS 1.65f
static inline bool rail_orange_ahead(const Game *g) {
    if(!riding_circuit(g) || (g->mount.fruit&FRUIT_RAIL))return false;
    const RailCircuit *c=pinkan_circuit();
    float at=g->mount.circuit;
    return at>=c->nodes[c->lip[0]+1].at && at<c->nodes[c->lip[1]+1].at;
}
static inline bool rail_orange_in_reach(const Game *g) {
    // hop runs from 1 to 0 over .60 seconds, independent of entry speed.
    return g->hop<=.80f && g->hop>=.22f && rail_orange_ahead(g);
}
static inline bool circuit_entry(const Game *g) {
    return g->area==PINKAN && g->mount.kind==RIDE_BOARD && !g->mount.circuit &&
           !g->hop && g->x>184 && g->x<186 && g->z>=164.65f && g->z<166;
}
static inline char on_rail(const Game *g) {
    if(riding_circuit(g))return 'L';
    return skate_map(g->area)?skate_rail(g->x,g->z):0;
}
static inline bool rail_transfer(const Game *g) {
    if(g->hop && riding_circuit(g))return true;
    return g->hop && g->mount.kind==RIDE_BOARD && on_rail(g)=='V' &&
           (g->hop_x>3.5f || g->hop_x< -3.5f);
}

// South of Mandarin the two source maps are offset by four GBC blocks.
static inline int mandarin_dx(void) {
    return shores[ROUTE54].x-shores[MANDARIN].x-16;
}
static inline int mandarin_dz(void) {
    return shores[MANDARIN].z+shores[MANDARIN].d-shores[ROUTE54].z;
}
uint64_t shore_allowed(int district);
uint64_t shore_berries(int district);
uint64_t shore_objects(const Game *g,int district);
// Project a step past the edge without changing districts or testing
// collision. The texture streamer can ask about a longer step ahead.
int shore_landing(const Game *g,float dx,float dz,float *to_x,float *to_z);
bool shore_edge(Game *g,float dx,float dz);
static inline float shore_x(unsigned area,int x) {return shores[area].x+FIELD_UNIT(x);}
static inline float shore_z(unsigned area,int z) {return shores[area].z+FIELD_UNIT(z);}

// Route 55 has a four-tile walk on either side of the conversation. The
// shot, footfalls and script must agree on when she stops at the player.
#define PRIMA_TURN .34f
#define PRIMA_WALK 3.35f
#define PRIMA_PAUSE .26f
#define PRIMA_ARRIVAL (PRIMA_WALK+PRIMA_PAUSE)
// One extra tile from the southern approach to the reserve.
static inline float reserve_detour(float z) {return z>=shore_z(PINKAN,11)-1?.57f:0;}
static inline bool shore_hidden(const Game *g,unsigned i) {
    return ((g->hidden>>i)&1)!=0;
}

// A single approaching shore can share the screen with two others.
// Event slot numbers repeat between them. Use actor-specific bits for
// eastern residents who change places or leave after a story event.
enum { COAST_DANNY_CAVE=1, COAST_DANNY_GYM=2, COAST_STAGED=4 };
static inline bool coast_person_hidden(const Game *g,int area,int object) {
    if(area==ROUTE55 && object==12)return true;
    unsigned mask=area==NAVEL && object==4?COAST_DANNY_CAVE:
                  area==NAVEL && object==3?COAST_DANNY_GYM:0;
    // On the first frame of a crossing wait for island_flags to stage
    // the scripted positions before exposing either copy of an actor.
    return mask && (!(g->peer_hidden&COAST_STAGED) || (g->peer_hidden&mask));
}
