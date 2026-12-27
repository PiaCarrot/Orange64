#pragma once
#include "world.h"

// The two trails share a four-unit opening. Each map also draws a short
// continuation of its neighbour, so the lens can see through the join.
enum {
    CANE_NORTH_X=162, CANE_NORTH_Z=8,
    CANE_SOUTH_X=114, CANE_SOUTH_Z=136,
    CANE_SHIFT_X=CANE_SOUTH_X-CANE_NORTH_X,
    CANE_SHIFT_Z=CANE_SOUTH_Z-CANE_NORTH_Z,
};
static inline bool thicket_bend(int x,int z) {
    return field_district==DIST_THICKET && (unsigned)(x-100)<28 && (unsigned)(z-128)<16;
}
static inline bool bamboo_link(unsigned area) {
    return area==MIKAN || area==THICKET;
}

// The northern bamboo walk uses special floor blocks. Mikan Thicket
// itself is a separate map and should retain free camera movement.
static inline bool bamboo_walk(int x,int z) {
    if(field_district!=DIST_MIKAN || x<104 || x>=168 || z<8 || z>=36) return false;
    int b=block_at(x,z);
    return b==0xcb || b==0xcf || b==0xf7;
}

// Each original four-unit bridge block is part of one continuous span.
// World-space limits also drive collision, landings and the camera floor.
typedef struct { int x, north, length; } SpringBridge;
static inline SpringBridge spring_bridge(void) {
    return field_district==DIST_MIKAN?(SpringBridge){126,28,16}:(SpringBridge){130,100,12};
}
static inline bool has_spring_bridge(void) {
    return field_district==DIST_MIKAN || field_district==DIST_THICKET;
}
static inline bool spring_rail(float x,float z) {
    if(!has_spring_bridge())return false;
    SpringBridge b=spring_bridge();
    float u=x-b.x;
    if(u<0)u=-u;
    return z>b.north-.18f && z<b.north+b.length+.18f && u>1.65f && u<2.37f;
}
