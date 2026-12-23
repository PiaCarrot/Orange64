#include "island_time.h"

// engine/tilesets/outdoor_lighting.asm, GetOutdoorLightingPhaseForHour
const char *const weekday_names[7]={
    "Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"
};
static const uint8_t starts[LIGHT_PHASES] = {4, 6, 10, 15, 17, 19, 20};
const char *const phase_names[LIGHT_PHASES] = {
    "Dawn", "Morning", "Day", "Afternoon", "Sunset", "Dusk", "Night"
};

static int wrap(int64_t t) {
    int seconds = t % DAY_SECONDS;
    return seconds < 0 ? seconds + DAY_SECONDS : seconds;
}

void island_sync(IslandClock *clock, int64_t timestamp, int64_t boot) {
    // libdragon encodes the cartridge's local fields directly in time_t.
    // Do not apply the build machine's timezone or guess at daylight saving.
    clock->fraction = 0;
    int64_t local=clock->hardware?timestamp:LOCAL_NOON+timestamp-boot;
    clock->source=wrap(local);
    // Thursday at the Unix epoch, Sunday on a software clock at noon.
    int64_t days=local/DAY_SECONDS-(local%DAY_SECONDS<0);
    clock->weekday=(int)((days%7+7+(clock->hardware?4:0))%7);
}

// Extend the boot reading with exact counter deltas. Every step is much
// shorter than a counter cycle. Neither the signed boundary nor rollover
// can take a minute back, and long frames still count their full duration.
void island_tick(IslandClock *clock, uint32_t ticks, uint32_t hz) {
    // Consume whole seconds before adding the remainder, so even an
    // almost-full 32-bit gap cannot overflow the fractional accumulator.
    uint32_t elapsed=0;
    if(ticks>=hz) {elapsed=ticks/hz;ticks%=hz;}
    if(ticks>=hz-clock->fraction) {
        clock->fraction=ticks-(hz-clock->fraction);
        elapsed++;
    } else clock->fraction+=ticks;
    if(!elapsed)return;
    // Calendar changes follow Island time, also when a user-selected
    // offset moves midnight away from the cartridge counter's wrap.
    unsigned days=elapsed>=DAY_SECONDS?elapsed/DAY_SECONDS:0;
    int seconds=elapsed-days*DAY_SECONDS;
    if(island_seconds(clock)+seconds>=DAY_SECONDS)days++;
    if(days)clock->weekday=(clock->weekday+days)%7;
    clock->source+=seconds;
    if(clock->source>=DAY_SECONDS)clock->source-=DAY_SECONDS;
}

int island_seconds(const IslandClock *clock) {
    int t = clock->source + clock->offset;
    return t >= DAY_SECONDS ? t - DAY_SECONDS : t;
}

int island_display(const IslandClock *clock) {
    if (!clock->editing || clock->preview == -2) return island_seconds(clock);
    return clock->preview < 0 ? clock->source : clock->preview;
}

int island_phase(int seconds) {
    int hour = seconds / 3600;
    for (int p = LIGHT_PHASES - 1; p >= 0; p--)
        if (hour >= starts[p]) return p;
    return LIGHT_NIGHT;
}

// engine/rtc/rtc.asm, TimesOfDay. A preview must never affect game logic.
int island_period(const IslandClock *clock) {
    static const uint8_t periods[LIGHT_PHASES] = {
        IW_MORN, IW_MORN, IW_DAY, IW_DAY, IW_EVE, IW_EVE, IW_NITE
    };
    return periods[island_phase(island_seconds(clock))];
}

void island_edit(IslandClock *clock) {
    clock->editing = true;
    clock->preview = -2;
    clock->held = 0;
}

void island_adjust(IslandClock *clock, int phase, int hour, int minute, float dt) {
    int t = island_display(clock);
    if (phase) {
        int p = (island_phase(t) + phase + LIGHT_PHASES) % LIGHT_PHASES;
        clock->preview = 3600 * starts[p];
    } else if (hour || minute) {
        if (hour) t += hour * 3600;
        else if (minute != clock->held) {
            clock->repeat = .37f;
            t += minute * 60;
        } else {
            clock->repeat -= dt;
            if (clock->repeat > 0) return;
            clock->repeat += .075f;
            t += minute * 60;
        }
        clock->preview = wrap(t) / 60 * 60;
    }
    clock->held = phase || hour ? 0 : minute;
}

void island_finish(IslandClock *clock, bool apply) {
    if (apply && clock->preview != -2)
        clock->offset = clock->preview < 0 ? 0 : wrap(clock->preview - clock->source);
    clock->editing = false;
}
