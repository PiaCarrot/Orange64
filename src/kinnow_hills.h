#pragma once
#include "kinnow.h"

// Distant towers beyond the surveyed streets. Coordinates share Kinnow's
// field origin. The lower storeys sit inside the wooded bank.
static const CityLot city_hills[]={
    {95,73,7,6,18,2},
    {91,53,8,6,26,0},
    {99,32,6,7,22,1},
    {121,15,8,6,27,3},
    {146,12,7,7,23,2},
    {169,18,6,6,17,0},
};

// Trees on the slopes to either side of the crest. X and Z are whole
// field units, ground height is in sixteenths. The flight atlas reads
// the same anchors and finds the root height on its own terrain.
enum { CITY_BEACH_PALMS=10 };
static const uint8_t city_grove[][3]={
    {106,85,40},{109,91,18},{107,80,37},{105,76,47},{109,73,18},
    {106,69,39},{108,64,25},{103,60,52},{108,58,29},{104,55,54},
    {107,50,35},{102,49,67},{108,44,27},{103,43,57},{109,39,19},
    {108,34,24},{104,29,54},{109,28,33},{115,26,42},{120,25,46},
    {126,27,37},{131,24,57},{137,26,37},{144,23,53},{149,26,39},
    {155,24,50},{161,26,41},{166,25,49},{171,28,30},{177,27,33},
    {182,29,21},{94,85,35},{98,89,35},{89,74,34},{93,70,50},
    {95,65,53},{85,60,23},{88,50,48},{83,46,25},{93,46,72},
    {93,39,41},{95,34,53},{94,25,44},{91,21,23},{97,20,40},
    {102,17,44},{107,14,35},{115,15,58},{123,10,48},{132,14,53},
    {139,12,41},{142,16,67},{153,6,35},{159,10,33},{163,14,38},
    // Low coconut palms on the sheltered part of the sandy coast.
    {91,80,32},{88,64,24},{81,53,18},{87,42,25},{88,29,27},
    {117,9,33},{128,7,25},{143,7,34},{168,12,28},{178,16,32},
};

static inline int city_grove_palm(unsigned i) {
    return i>=sizeof(city_grove)/sizeof(*city_grove)-CITY_BEACH_PALMS;
}
static inline unsigned city_grove_seed(unsigned i) {
    return (city_grove[i][0]*37 ^ city_grove[i][1]*51)&255;
}
// Match air_grove and air_palm. The palm's height gives the point where
// the fronds meet the trunk. The broadleaf height reaches the crown.
static inline float city_grove_height(unsigned i) {
    unsigned seed=city_grove_seed(i);
    return city_grove_palm(i)?3.11f+(seed&15)*.109f:3.41f+((seed>>3)&7)*.27f;
}
static inline float city_grove_radius(unsigned i) {
    return city_grove_palm(i)?2.76f:2.38f+(city_grove_seed(i)&7)*.133f;
}
