#pragma once
#include "world.h"

// ValenciaRoofWingullDeparture, in seconds. Time in the flight clip is
// independent of the little walk and the look up to the roof.
#define GULL_CRY .84f
#define GULL_LAUNCH 2.59f
#define GULL_SPAN 1.80f
#define GULL_HOME (GULL_LAUNCH+GULL_SPAN+1.58f)
#define GULL_HEIGHT .96f
// The toes are aft of the body pivot. Place them on the tied roll.
#define GULL_TOES_Z .102f
#define GULL_PERCH (GULL_HEIGHT*.151f)
void departure_start(Game *g);
void departure_update(Game *g,float dt);
// The opening movie ends on the very same perch that starts departure.
#define GULL_ARRIVAL 10.8f
void arrival_start(Game *g);
bool arrival_update(Game *g,float dt);
