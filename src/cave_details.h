#pragma once
#include <stdint.h>
#include "world.h"

typedef struct {uint8_t area,x,z,cells;} IceBed;
typedef struct {uint8_t area,x,z,width;} IceFall;
typedef struct {uint8_t area,x,z;int8_t side;} BuriedShell;
#include "cave_details.inc"
