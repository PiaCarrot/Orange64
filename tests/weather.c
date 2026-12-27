// Exercise the real field, clock and music selectors without a renderer.
#include "world.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void step(Game *g,Controls input) {
    update(g,input,1.f/30);
}

static void editor(Game *g) {
    if(!g->map)step(g,(Controls){.start=true});
    step(g,(Controls){.edit_time=true});
    assert(g->clock.editing && !g->map);
}

static void overrides(Game *g) {
    assert(field_starfall(g) && island_music(g)==MUSIC_FALLING_STARS);
    // Riding leaves the local weather choice intact. Battles and Music
    // Room previews still win, even if the mount has not been cleared yet.
    g->mount.kind=RIDE_SURF;
    assert(island_music(g)==MUSIC_FALLING_STARS);
    g->mount.kind=RIDE_DIVE;
    assert(island_music(g)==MUSIC_DIVE);
    g->cue=MUSIC_BATTLE;
    assert(island_music(g)==MUSIC_BATTLE);
    g->cue=0;
    assert(island_music(g)==MUSIC_DIVE);
    g->mount.kind=RIDE_SURF;
    assert(island_music(g)==MUSIC_FALLING_STARS);
    g->mount.kind=RIDE_FLY;
    assert(island_music(g)==MUSIC_SOARING);
    g->cue=MUSIC_LAB;
    assert(island_music(g)==MUSIC_LAB);
    g->audition=1+MUSIC_VALENCIA;
    assert(island_music(g)==MUSIC_VALENCIA);
    g->audition=g->cue=0;
    assert(island_music(g)==MUSIC_SOARING);
    g->mount.kind=RIDE_NONE;
    assert(island_music(g)==MUSIC_FALLING_STARS);
}

static void region(Game *g) {
    // The first draw from 17 always starts a shower on an eligible route.
    static const uint8_t sky[AREAS]={
        [ROUTE]=SKY_STARFALL,[NORTH]=SKY_STARFALL,[ROUTE50]=SKY_STARFALL,
        [ROUTE51]=SKY_STARFALL,[JUNGLE]=SKY_STARFALL,[ROUTE52]=SKY_STARFALL,
        [ROUTE53]=SKY_STARFALL,[ROUTE54]=SKY_STARFALL,[ROUTE68_SOUTH]=SKY_STARFALL,
        [MILLSWEET]=SKY_STARFALL,[ROUTE55]=SKY_STARFALL,[ROUTE55_COVE]=SKY_STARFALL,
        [PINKAN]=SKY_STARFALL,[ALTERING_CAVE]=SKY_FOG,
        [ROUTE56_WEST]=SKY_STARFALL,[FUKUHARA]=SKY_STARFALL,[ROUTE56_EAST]=SKY_STARFALL,
        [ROUTE57]=SKY_STARFALL,[OVALE]=SKY_STARFALL,[GRAPEFRUITS]=SKY_STARFALL,
        [ROUTE58]=SKY_STARFALL,[ROUTE59]=SKY_STARFALL,[FUKUHARA_PAST]=SKY_STORM,
        [ROUTE58_EAST]=SKY_SNOW,[NAVEL]=SKY_SNOW
    };
    for(int area=0;area<AREAS;area++) {
        g->clock.source=19*3600+3599;
        g->weather.random=17;
        field_arrive(g,area);
        unsigned daytime=sky[area]==SKY_STARFALL?SKY_AUTO:sky[area];
        assert(field_weather(g)==daytime && g->weather.random==17);
        g->clock.source++;
        step(g,(Controls){0});
        assert(field_weather(g)==sky[area]);
        assert((g->weather.random!=17)==(sky[area]==SKY_STARFALL));
        g->weather.random=17;
        field_arrive(g,area);
        assert(field_weather(g)==sky[area]);
        if(sky[area]==SKY_STARFALL)overrides(g);
        g->clock.source=4*3600;
        step(g,(Controls){0});
        assert(field_weather(g)==daytime);
    }
    // Test the clear-night replay's entire entry window on every weekday.
    for(int day=0;day<7;day++) {
        g->clock.weekday=day;
        for(int i=0;i<12;i++) {
            g->clock.source=22*3600+28*60+i;
            g->weather.random=0;
            field_arrive(g,NORTH);
            assert(field_weather(g)==SKY_AUTO);
        }
    }
}

static void automatic(Game *g) {
    g->clock.source=20*3600;
    g->weather.random=17; // First draw 4,596,240, divisible by twenty.
    field_arrive(g,VALENCIA);
    assert(!field_starfall(g) && g->weather.random==17);
    field_arrive(g,HANGAR);
    assert(!field_starfall(g) && g->weather.random==17);
    field_arrive(g,ROUTE);
    overrides(g);
    for(int i=0;i<360;i++)step(g,(Controls){0});
    assert(g->weather.random==4596240 && g->weather.strength==1);
    assert(g->weather.visible==SKY_STARFALL);
    g->clock.source=0;
    step(g,(Controls){0});
    overrides(g);
    assert(g->weather.random==4596240);
    editor(g);
    step(g,(Controls){.phase_step=1});
    assert(island_phase(island_display(&g->clock))==LIGHT_DAWN);
    overrides(g);
    step(g,(Controls){.cancel=true});
    assert(g->map && g->weather.random==4596240);
    step(g,(Controls){.start=true});
    overrides(g);
    g->clock.source=4*3600;
    step(g,(Controls){0});
    assert(!field_starfall(g) && island_music(g)==MUSIC_ROUTE);
    g->mount.kind=RIDE_FLY;
    assert(island_music(g)==MUSIC_SOARING);
    g->mount.kind=RIDE_NONE;
    assert(island_music(g)==MUSIC_ROUTE);
    g->mount.kind=RIDE_DIVE;
    assert(island_music(g)==MUSIC_DIVE);
    g->mount.kind=RIDE_SURF;
    assert(island_music(g)==MUSIC_ROUTE);
    g->mount.kind=RIDE_NONE;
    for(int i=0;i<32;i++)step(g,(Controls){0});
    assert(!g->weather.visible && g->weather.random==4596240);
    g->weather.random=17;
    field_arrive(g,NORTH);
    g->clock.source=20*3600-1;
    step(g,(Controls){0});
    assert(g->weather.random==17 && !field_starfall(g));
    g->clock.source++;
    step(g,(Controls){0});
    overrides(g);
    assert(g->weather.random==4596240);
    field_arrive(g,ROUTE);
    assert(g->weather.random!=4596240);
    int events=0;
    for(int i=0;i<20000;i++) {
        field_arrive(g,i&1?ROUTE:NORTH);
        events+=field_starfall(g);
    }
    assert(events>870 && events<1130);
    printf("Route entry and dusk verified, %d showers in 20000 trial entries\n",events);
}

static void preview(Game *g) {
    g->clock.source=19*3600;
    field_arrive(g,VALENCIA);
    editor(g);
    step(g,(Controls){.team=true});
    assert(g->weather.preview==SKY_RAIN); // Stars unavailable at dusk.
    step(g,(Controls){.bag=true});
    assert(!g->weather.preview);
    step(g,(Controls){.phase_step=1});
    step(g,(Controls){.team=true});
    assert(!strcmp(field_weather_name(g),"FALLING STARS"));
    assert(!field_starfall(g) && island_music(g)==MUSIC_VALENCIA);
    for(int i=0;i<18;i++)step(g,(Controls){0});
    assert(g->weather.visible==SKY_STARFALL && g->weather.strength==1);
    step(g,(Controls){.cancel=true});
    assert(!field_starfall(g) && g->map && !g->weather.choice);
    editor(g);
    step(g,(Controls){.phase_step=1});
    for(int i=1;i<=SKY_WEATHERS;i++) {
        step(g,(Controls){.team=true});
        assert(g->weather.preview==i%SKY_WEATHERS);
        assert(strlen(field_weather_name(g))<=13);
        for(int j=0;j<20;j++)step(g,(Controls){0});
        assert(g->weather.visible==g->weather.preview && !field_starfall(g));
    }
    step(g,(Controls){.team=true});
    step(g,(Controls){.action=true});
    overrides(g);
    editor(g);
    step(g,(Controls){.team=true});
    assert(g->weather.preview==SKY_RAIN);
    overrides(g);
    step(g,(Controls){.action=true});
    assert(!field_starfall(g) && g->weather.choice==SKY_RAIN);
    g->clock.source=3*3600;
    step(g,(Controls){0});
    assert(g->weather.choice==SKY_RAIN);
    field_arrive(g,HANGAR);
    assert(!g->weather.choice && !g->weather.visible);
    g->clock.offset=0;
    g->clock.source=4*3600-1;
    editor(g);
    step(g,(Controls){.team=true});
    assert(g->weather.preview==SKY_STARFALL);
    g->clock.source++;
    step(g,(Controls){.action=true});
    assert(!g->weather.choice && !field_starfall(g));
}

int main(void) {
    Game g;
    for(int rtc=0;rtc<2;rtc++) {
        start_game(&g);
        g.clock.hardware=rtc;
        region(&g);
        automatic(&g);
        preview(&g);
    }
    printf("All %d areas, weather preview, clock boundaries and music priority verified.\n",AREAS);
}
