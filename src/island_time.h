#pragma once
#include <stdbool.h>
#include <stdint.h>

// Match IslandWalker's wTimeOfDay (bit positions, not chronological order)
// and wOutdoorLightingPhase. Only the former belongs in gameplay rules.
enum { IW_MORN, IW_DAY, IW_NITE, IW_EVE };
enum { LIGHT_DAWN, LIGHT_MORNING, LIGHT_DAY, LIGHT_AFTERNOON, LIGHT_SUNSET,
       LIGHT_DUSK, LIGHT_NIGHT, LIGHT_PHASES };
enum { DAY_SECONDS = 24 * 3600, LOCAL_NOON = DAY_SECONDS / 2 };
typedef struct {
    int source;         // clock face, in seconds since local midnight
    uint32_t fraction;  // elapsed counter ticks since the last whole second
    int weekday;        // Sunday = 0, advances at island midnight
    int offset;         // island time relative to the local source
    int preview;        // -2 current, -1 sync, or a chosen time in seconds
    bool hardware, editing;
    int held;
    float repeat;
} IslandClock;

extern const char *const weekday_names[7];
extern const char *const phase_names[LIGHT_PHASES];
void island_sync(IslandClock *clock, int64_t timestamp, int64_t boot);
void island_tick(IslandClock *clock, uint32_t ticks, uint32_t hz);
int island_seconds(const IslandClock *clock);
int island_display(const IslandClock *clock);
int island_period(const IslandClock *clock);
int island_phase(int seconds);
void island_edit(IslandClock *clock);
void island_adjust(IslandClock *clock, int phase, int hour, int minute, float dt);
void island_finish(IslandClock *clock, bool apply);
