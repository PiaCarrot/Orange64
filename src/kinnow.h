#pragma once
#include <stdint.h>

enum { CITY_CENTER=4, CITY_MART, CITY_SKATE, CITY_MAIL };
typedef struct { uint8_t x,z,w,d,h,style; } CityLot;
#include "kinnow_lots.inc"

static const uint32_t city_trim[]={
    0x277fb3,0xd47850,0x26968e,0x6267b6,
    0xe54641,0x2299d1,0x187e79,0xd64340
};
