#pragma once
#include "overworld.h"

// tools/world/east_views.py, IWX2/IWX3 in sight.bin. Positions are local to each
// source bank so the ordinary prop seeds work on either side of the seam.
enum { EAST_PATCHES=192, EAST_ROOTS=1120, EAST_NEIGHBORS=3,
       EAST_TREE=1, EAST_PALM=5, EAST_BUILDING=6, EAST_CLOSE=128,
       EAST_PAGE_BITS=9, PEER_RAW=25*sizeof(GroundSample), PEER_SHADES=256 };

// IWV3 and IWX3 share one table after the 16-byte North header. The
// signed high twelve bits of each word are the original elevation in
// 1/128 field units. Each byte in pair[] completes two shade indices.
typedef struct {
    int16_t word[25];
    uint8_t pair[13],pad;
} PeerPacket;
_Static_assert(sizeof(PeerPacket)==64,"Connected coast vertex packet");

static inline unsigned peer_key(const PeerPacket *packet,unsigned n) {
    unsigned hi=(packet->pair[n>>1]<<((1-(n&1))*4))&240;
    return hi|(packet->word[n]&15);
}
static inline int peer_elevation(const PeerPacket *packet,unsigned n) {
    return packet->word[n]>>4;
}
static inline uint32_t peer_color(GroundSample pt) {
    return ((pt.brightness*0x010101u+(pt.detail&15))<<8)|pt.detail;
}

typedef struct {uint8_t x,z,kind,y;} PeerRoot;
typedef struct {
    uint32_t vertices;
    uint16_t first,past,pages_before;
    uint8_t district,palette,x0,z0,x1,z1;
} EastShore;
typedef struct {
    uint8_t cell,roots;
    uint16_t first,page[4];
} EastPatch;
typedef struct {
    EastShore shore[EAST_NEIGHBORS];
    uint8_t lookup[256];
    EastPatch patch[EAST_PATCHES];
} EastView;
_Static_assert(sizeof(EastShore)==16 && sizeof(EastPatch)==12 && sizeof(EastView)==2608,
               "Connected eastern shore index layout");
static inline int east_dx(unsigned local,const EastShore *s) {
    return sea_origin_x(s->district)-sea_origin_x(local);
}
static inline int east_dz(unsigned local,const EastShore *s) {
    return sea_origin_z(s->district)-sea_origin_z(local);
}
// An unchanged CI8 page number and a backward distance to its shared
// 5x5 vertex record. Only the image number enters the cache tag.
static inline unsigned east_image(unsigned code) {
    return code&((1u<<EAST_PAGE_BITS)-1);
}
static inline unsigned east_vertex(unsigned code) {
    return east_image(code)-1-(code>>EAST_PAGE_BITS);
}
static inline unsigned east_page(const EastShore *s,unsigned page) {
    return COLS*ROWS+s->pages_before+page;
}
