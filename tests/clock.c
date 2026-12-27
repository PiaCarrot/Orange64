#include "world.h"
#include <assert.h>
#include <stdio.h>

static void step(Game *g, Controls input) {
    update(g,input,1.f/30);
}

static void editor(Game *g) {
    if (!g->map) step(g,(Controls){.start=true});
    assert(g->map);
    step(g,(Controls){.edit_time=true});
    assert(g->clock.editing && !g->map && g->sound!=OPEN);
}

static void counter_test(void) {
    // The signed CP0 boundary is reached about 46 seconds after zero.
    // Exercise signed and unsigned boundaries, midnight and 24h of jitter.
    const uint32_t hz=46875000;
    for (int hardware=0;hardware<=1;hardware++) {
        IslandClock c={.hardware=hardware};
        island_sync(&c,DAY_SECONDS-50,DAY_SECONDS-50);
        uint32_t stamp=0x7f004432u;
        uint64_t ticks=0;
        int start=island_seconds(&c),day=c.weekday;
        for (unsigned i=0;ticks<(uint64_t)DAY_SECONDS*hz;i++) {
            uint32_t now=stamp+hz/30+(i%8)*21123;
            if (i%8191==271) now=stamp+hz*2+15;
            ticks+=(uint32_t)(now-stamp);
            island_tick(&c,now-stamp,hz);
            stamp=now;
            assert(c.fraction==ticks%hz);
            assert(c.weekday==(int)((day+(start+ticks/hz)/DAY_SECONDS)%7));
            assert(island_seconds(&c)==(int)((start+ticks/hz)%DAY_SECONDS));
        }
    }
    puts("Verified both clock sources over 24 hours of counter wraps and uneven frame intervals");
}

int main(void) {
    counter_test();
    IslandClock sunday={.hardware=true};
    island_sync(&sunday,3*DAY_SECONDS,0);
    assert(sunday.weekday==0 && sunday.source==0);
    island_sync(&sunday,-1,0);
    assert(sunday.weekday==3);
    island_tick(&sunday,1,1);
    assert(sunday.weekday==4);
    sunday.weekday=6;sunday.offset=DAY_SECONDS-1;
    island_tick(&sunday,29,30);
    assert(sunday.weekday==6);
    island_tick(&sunday,1,30);
    assert(sunday.weekday==0 && island_seconds(&sunday)==0);
    island_tick(&sunday,9*DAY_SECONDS*30,30);
    assert(sunday.weekday==2 && !island_seconds(&sunday));
    // Independent reference, as stored in wOutdoorLightingPhase and wTimeOfDay.
    static const unsigned char lighting[24]={6,6,6,6,0,0,1,1,1,1,2,2,2,2,2,3,3,4,4,5,6,6,6,6};
    static const unsigned char timebit[24]={2,2,2,2,0,0,0,0,0,0,1,1,1,1,1,1,1,3,3,3,2,2,2,2};
    Game g;
    start_game(&g);
    IslandClock *c=&g.clock;
    assert(island_seconds(c)==LOCAL_NOON);
    const int64_t boot=4102358398LL;
    for (int source=0;source<=1;source++) {
        c->hardware=source;
        for (int t=-1;t<=DAY_SECONDS;t++) {
            island_sync(c,source?4102358400LL+t:boot-LOCAL_NOON+DAY_SECONDS+t,boot);
            int seconds=(t+DAY_SECONDS)%DAY_SECONDS;
            assert(island_display(c)==seconds);
            assert(island_period(c)==timebit[seconds/3600]);
            assert(island_phase(island_display(c))==lighting[seconds/3600]);
            for(int area=0;area<AREAS;area++) {
                g.area=area;
                int night=seconds<4*3600 || seconds>=20*3600;
                const int coast=night?MUSIC_ROUTE_NIGHT:MUSIC_ROUTE;
                const int early=night?MUSIC_EARLY_ORANGE_ROUTE_NIGHT:MUSIC_EARLY_ORANGE_ROUTE;
                const int east=night?MUSIC_SOME_ROUTE_ORANGE_NIGHT:MUSIC_SOME_ROUTE_ORANGE;
                const int cove=night?MUSIC_SQUISHY_NIGHT:MUSIC_SQUISHY;
                const int pinkan=night?MUSIC_PINKAN_ISLAND_NIGHT:MUSIC_PINKAN_ISLAND;
                const int expected[]={MUSIC_VALENCIA,coast,coast,coast,
                    MUSIC_SMALL_TOWN_ORANGE,early,early,MUSIC_TANGELO_JUNGLE,early,
                    MUSIC_MIKAN_ISLAND,MUSIC_RANCH_THEME,MUSIC_NATIONAL_PARK,MUSIC_MT_MOON,
                    east,east,MUSIC_CIANWOOD_CITY,MUSIC_ROUTE_69,MUSIC_RANCH_THEME,MUSIC_MORO_ISLAND,
                    MUSIC_CRYSTAL_CAVE,MUSIC_CRYSTAL_CAVE,MUSIC_MORO_ISLAND,
                    MUSIC_CRYSTAL_CAVE,MUSIC_CRYSTAL_CAVE,cove,cove,pinkan,
                    // Route 56 West through Route 59 share the coast theme.
                    cove,cove,cove,cove,cove,cove,cove,cove,cove,cove,cove,MUSIC_MORO_ISLAND,
                    MUSIC_UNION_CAVE,MUSIC_UNION_CAVE,MUSIC_UNION_CAVE,
                    MUSIC_UNION_CAVE,MUSIC_UNION_CAVE,MUSIC_UNION_CAVE,
                    MUSIC_NONE,MUSIC_NONE,
                    MUSIC_MT_NAVEL,MUSIC_MT_NAVEL,MUSIC_MT_NAVEL,MUSIC_GYM};
                _Static_assert(sizeof(expected)/sizeof(*expected)==AREAS,"Check each new field's music");
                assert(island_music(&g)==expected[area]);
                g.blood_moon=true;
                int after=area>=FUKUHARA_1F && area<=FUKUHARA_B3F?MUSIC_BLOOD_MOON:expected[area];
                assert(island_music(&g)==after);
                g.blood_moon=false;
            }
            g.area=VALENCIA;
        }
    }
    island_sync(c,-1,boot);
    assert(island_display(c)==86399);
    step(&g,(Controls){.start=true});
    float game_time=g.time;
    island_sync(c,4*3600,boot);
    step(&g,(Controls){0});
    assert(g.time==game_time && island_period(c)==IW_MORN);
    float x=g.x,z=g.z;
    editor(&g);
    for (int p=1;p<=7;p++) {
        step(&g,(Controls){.phase_step=1,.next=true,.right=1});
        assert(island_phase(island_display(c))==p%7 && island_period(c)==IW_MORN);
    }
    step(&g,(Controls){.phase_step=-1,.prev=true});
    assert(island_display(c)==20*3600);
    step(&g,(Controls){.cancel=true});
    assert(g.map && g.x==x && g.z==z && island_display(c)==4*3600);
    editor(&g);
    for(int h=0;h<4;h++) step(&g,(Controls){.hour_step=-1});
    step(&g,(Controls){.minute_step=-1});
    assert(island_display(c)==23*3600+59*60);
    step(&g,(Controls){.action=true});
    assert(!c->editing && !g.map && island_period(c)==IW_NITE);
    island_sync(c,4*3600+60,boot);
    assert(island_seconds(c)==0);
    editor(&g);
    island_sync(c,4*3600+63,boot);
    step(&g,(Controls){.action=true});
    assert(island_seconds(c)==3);
    step(&g,(Controls){.start=true});
    step(&g,(Controls){.next=true});
    step(&g,(Controls){.action=true});
    assert(g.area==ROUTE && island_seconds(c)==3);
    assert(island_music(&g)==MUSIC_ROUTE_NIGHT);
    editor(&g);
    step(&g,(Controls){.reset=true});
    assert(island_display(c)==4*3600+63 && island_seconds(c)==3);
    step(&g,(Controls){.start=true});
    assert(!g.map && !c->editing && island_seconds(c)==3);
    editor(&g);
    step(&g,(Controls){.reset=true});
    step(&g,(Controls){.action=true});
    assert(!c->offset && island_seconds(c)==4*3600+63);
    assert(island_music(&g)==MUSIC_ROUTE);
    start_game(&g);
    island_sync(c,boot,boot);
    assert(!c->hardware && island_seconds(c)==LOCAL_NOON);
    island_sync(c,boot+12*3600,boot);
    assert(island_seconds(c)==0);
    puts("Verified every second with RTC and software clocks, 7 phases, 4 time IDs, preview, cancel, travel and midnight");
}
