#pragma once
float home_ridge(void);
#include "scene.h"

typedef struct {
    Building lot;
    float ground;
} NeighborHouse;
// Append visible-only houses beyond the water crossing. The returned count
// excludes the live district, whose entrances and collision stay unchanged.
int houses_refresh(NeighborHouse *neighbors,int count);
int neighbor_style(unsigned district,const Building *lot);
void houses_prepare(const Game *game,float eye_x,float eye_y,float eye_z,float floor_y,unsigned visible,float coast_z);
void houses_draw(bool fading);
void houses_upload_cliff(bool foliage);
void houses_upload_limestone(void);

// Optional textured Fly view. Use Building style IDs and shifted centers
// in field units. False requests the regular long-distance fallback.
void houses_air_begin(float eye_x,float eye_z);
bool houses_air_add(int style,float x,float ground,float z);
void houses_air_draw(void);
