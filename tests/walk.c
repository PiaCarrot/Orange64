#include "world.h"
#include "rustle.h"
#include "skate_audio.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

static void travel(Game *g,int x,int z, float right,float up,int steps) {
    g->x=FIELD_X(x)+.5f;g->z=FIELD_UNIT(z)+.5f;g->yaw=0;
    for (int n=0;n<steps;n++)
        update(g,(Controls){.right=right,.up=up},1.f/30);
}

// Pressing A repeatedly during the reach cannot credit the pickup early,
// dismiss its message, or trigger the reward twice.
static void finish_pickup(Game *g,float dt) {
    int i=g->dialog,before=g->found,sounds=0;
    assert(i>=0 && g->gathering && !collected(g,i));
    int ticks=0;
    while(g->gathering) {
        assert(++ticks*dt<1.4f);
        update(g,(Controls){.action=true,.right=1,.start=true},dt);
        assert(g->dialog==i && !g->map && !g->hop);
        assert(collected(g,i)==(g->reach>=GRASP_TIME));
        assert(g->found==before+collected(g,i));
        sounds+=g->sound==GOT;
        assert(!solid(tile(g->x,g->z)));
    }
    assert(sounds==1 && g->found==before+1);
}

// Walk the connected movement grid. Verify the interaction command can select
// every event, including the buried item at the base of the Route 49 ledge.
static void check_map(void) {
    static bool seen[HEIGHT][WIDTH];
    static int queue[WIDTH*HEIGHT];
    Game g;
    start_game(&g);
    int head=0,tail=0;
    queue[tail++]=(int)g.z*WIDTH+(int)g.x;
    seen[(int)g.z][(int)g.x]=true;
    uint64_t accessible=0;
    int vantage[64]={0};
    while (head<tail) {
        int p=queue[head++],x=p%WIDTH,z=p/WIDTH;
        g.x=x+.5f; g.z=z+.5f;
        update(&g,(Controls){0},1.f/30);
        if (g.nearby>=0) {
            accessible|=UINT64_C(1)<<g.nearby;
            if(!vantage[g.nearby] && !solid(tile(x,z))) vantage[g.nearby]=p;
            if(g.nearby==V_BOX) {
                g.taken|=UINT64_C(1)<<V_BOX;
                update(&g,(Controls){0},1.f/30);
                assert(g.nearby==V_SEASHELL && dig_required(&g,V_SEASHELL));
                accessible|=UINT64_C(1)<<g.nearby;
                if(!vantage[g.nearby])vantage[g.nearby]=p;
                g.taken=0;
            }
        }
        for (int i=0;i<4;i++) {
            int dx=(int[]){0,0,1,-1}[i], dz=(int[]){1,-1,0,0}[i];
            int u=x+dx,v=z+dz;
            if (crosses_bluff(x,z,u,v)) continue;
            char t=tile(u,v);
            if ((t=='v' && dz>0) || (t=='>' && dx>0)) {u+=dx*BANK_WIDTH;v+=dz*BANK_WIDTH;}
            if ((unsigned)u<WIDTH && (unsigned)v<HEIGHT && (tile(u,v)=='c' || tile(u,v)=='w' || !solid(tile(u,v))) && !seen[v][u]) {
                queue[tail++]=v*WIDTH+u;
                seen[v][u]=true;
            }
        }
    }
    for (int i=0;i<spot_count;i++)
        if (!(accessible&(UINT64_C(1)<<i))) {
            fprintf(stderr,"Inaccessible %s at %d,%d\n", spots[i].label,spots[i].x,spots[i].z);
            assert(0);
        }
    int wood=0,trees=0;
    for(int z=0;z<HEIGHT;z++) for(int x=0;x<WIDTH;x++) {
        if(!forest(tile(x,z))) continue;
        assert(!seen[z][x] && solid(tile(x,z)));
        wood++;
        trees+=tile(x,z)=='K' || tile(x,z)=='P';
    }
    assert(tail>=17000 && wood>=4500 && trees>=300);
    printf("%d solid woodland cells, %d tree crowns in the woods\n",wood,trees);
    for(int i=0;i<spot_count;i++) {
        assert(vantage[i]>0);
        g.x=vantage[i]%WIDTH+.5f;
        g.z=vantage[i]/WIDTH+.5f;
        int found=g.found;
        update(&g,(Controls){.action=1},1.f/30);
        if(dig_required(&g,i)) {
            assert(g.dialog<0 && !g.gathering && g.nearby==i && !collected(&g,i));
            // The full script and adjacent shell spawn run in tests/shells.c.
            field_pickup(&g,i);
        }
        assert(g.dialog==i);
        int kind=spots[i].type;
        if(kind==LOCAL) {
            assert(g.wave_time>1.8f);
            float angle=g.yaw;
            for(int j=0;j<15;j++)update(&g,(Controls){0},1.f/30);
            assert(g.conversation==1 && g.yaw==angle);
            // The line between the speaker and the explorer is almost
            // perpendicular to the camera. Both must fit beside each other.
            float side=g.yaw+g.talk_turn;
            float distance=hypotf(g.talk_x,g.talk_z);
            float visible=fabsf(g.talk_x*cosf(side)-g.talk_z*sinf(side));
            assert(visible>distance*.94f);
        }
        if(kind>=SHELL && kind<=WHIRLPOOL) {
            if(g.gathering)finish_pickup(&g,1.f/30);
            else assert(g.pickup_time>1);
            assert(collected(&g,i));
            assert(g.found==found+(kind<=DIG));
        } else assert(!collected(&g,i));
        update(&g,(Controls){.cancel=1},1.f/30);
        if(kind==LOCAL) {
            for(int j=0;j<12;j++)update(&g,(Controls){0},1.f/30);
            assert(g.conversation==0 && g.dialog<0);
        }
    }
    assert(g.found==19);
    printf("%d connected tiles, all %d interactions within reach\n",tail,spot_count);
}

// The road west of home is clear for both one-second strides. Verify
// the footstep and the pose phase against the intended landing frames.
// The patch west of the Route 49 path has several cells of tall grass.
// One brush per heel strike, including the slower walking speed here.
static void test_rustle(void) {
    for(int hz=20;hz<=60;hz+=10)for(int run=0;run<2;run++) {
        Game g;
        start_game(&g);
        g.x=117.5f;g.z=145.5f;g.yaw=0;g.sailing=false;
        g.area=area_at(g.x,g.z);
        float dt=1.f/hz,speed=.89f*(run?RUN_SPEED:WALK_SPEED);
        float blend=fmaxf(0,(speed-WALK_SPEED)/(RUN_SPEED-WALK_SPEED));
        float step=WALK_STEP+blend*(RUN_STEP-WALK_STEP);
        float strike=.5f+blend/3;
        int contacts=0;
        for(int i=1;i<=3*hz/2;i++) {
            update(&g,(Controls){.reset=true,.right=run?-1:-.5f},dt);
            assert(ground_at(g.x,g.z)=='g' && !g.sailing && !g.print_count);
            assert(g.sound==SILENT || g.sound==RUSTLE);
            if(g.sound==RUSTLE) {
                float expected=(contacts+strike)*step/speed;
                assert((i-1)*dt<=expected+.001f && expected<=i*dt+.001f);
                contacts++;
            }
        }
        assert(contacts==(int)floorf(1+1.5f*speed/step-strike));
        for(int i=0;i<hz;i++) {
            update(&g,(Controls){0},dt);
            assert(g.sound!=RUSTLE);
        }
        update(&g,(Controls){.start=true},dt);
        assert(g.map);
        for(int i=0;i<hz;i++) {
            update(&g,(Controls){.right=-.5f},dt);
            assert(g.map && g.sound!=RUSTLE);
        }
    }
    // Exercise the actual N64 synthesis with the same noise as the mixer.
    uint32_t seed=1;
    for(int fast=0;fast<=1;fast++) {
        int min_time=22050,max_time=0;
        for(int n=0;n<48;n++) {
            Rustle brush;
            rustle_start(&brush,seed,fast);
            int time=brush.delay+brush.tail;
            if(time<min_time)min_time=time;
            if(time>max_time)max_time=time;
            assert(time>2205 && time<5700 && time>brush.body);
            int peak=0;
            for(int i=0;i<=time;i++) {
                seed=seed*1664525u+1013904223u;
                int v=rustle_next(&brush,i,(int)(seed>>16)-32768);
                if(v<0)v=-v;
                if(i==0 || i==time)assert(v==0);
                if(v>peak)peak=v;
            }
            assert(peak>=400 && peak<12000);
        }
        assert(max_time-min_time>250);
    }
    puts("Passed Route 49 leaf contacts, rest, chart and procedural audio at 20-60 Hz");
}

static uint64_t skate_energy(SkateVoice *v,int samples,bool quiet) {
    static uint32_t n=1;
    uint64_t power=0;
    for(int i=0;i<samples;i++) {
        n=n*1664525u+1013904223u;
        int x=skate_next(v,(int)(n>>16)-32768);
        assert(x>=-12000 && x<=12000);
        if(quiet && i>=256)assert(!x);
        power+=x*x;
    }
    return power;
}

static float board_grade;
static float test_slope(float x,float z) {
    (void)z;
    return board_grade*x;
}

static void test_skate_riding(void) {
    board_set_surface(test_slope);
    for(int hz=20;hz<=60;hz+=10) {
        float dt=1.f/hz,run[3];
        for(int j=0;j<3;j++) {
            Game g;
            start_game(&g);
            int local=island_music(&g);
            g.mount=(Mount){.kind=RIDE_BOARD,.skating=true};
            assert(island_music(&g)==MUSIC_SKATEBOARD);
            update(&g,(Controls){.start=1},dt);
            update(&g,(Controls){.toggle_music=1},dt);
            assert(g.area_on_board && !g.mute_music && island_music(&g)==local);
            update(&g,(Controls){.toggle_music=1},dt);
            assert(g.mute_music);
            update(&g,(Controls){.toggle_music=1},dt);
            assert(!g.area_on_board && !g.mute_music && island_music(&g)==MUSIC_SKATEBOARD);
            update(&g,(Controls){.cancel=1},dt);
            board_grade=(j-1)*.45f;
            float x=g.x;
            for(int f=0;f<hz/4;f++)update(&g,(Controls){.right=-1},dt);
            run[j]=x-g.x;
            assert(g.mount.velocity>=-.078f && g.mount.velocity<=.31f);
            update(&g,(Controls){0},dt);
            assert(!g.mount.velocity);
        }
        assert(run[0]<run[1] && run[1]<run[2]);
    }
    board_set_surface(NULL);
    puts("Board uphill, level, downhill, stop and three music choices passed at 20-60 Hz");
}

static void test_skate_sound(void) {
    Game g={.area=PINKAN,.mount={.kind=RIDE_BOARD,.skating=true}};
    SkateVoice s={0};
    skate_frame(&s,&g);
    assert(!skate_energy(&s,735,true));
    g.speed=2;
    skate_frame(&s,&g);
    assert(s.contact==SKATE_WHEELS);
    uint64_t slow=skate_energy(&s,22050,false);
    g.speed=11;
    skate_frame(&s,&g);
    assert(slow && skate_energy(&s,22050,false)>slow*2);
    g.mount.circuit=14;
    skate_frame(&s,&g);
    assert(s.contact==SKATE_TRUCKS && s.impact);
    assert(skate_energy(&s,22050,false));
    skate_frame(&s,&g);
    assert(!s.impact);
    g.hop=.5f;
    skate_frame(&s,&g);
    assert(s.contact==SKATE_AIR);
    skate_energy(&s,735,true);
    g.hop=0;
    skate_frame(&s,&g);
    assert(s.contact==SKATE_TRUCKS && s.impact);
    skate_energy(&s,735,false);
    g.mount.slide=.5f;
    skate_frame(&s,&g);
    assert(s.contact==SKATE_AIR);
    skate_energy(&s,2205,true);
    g.mount.slide=1;
    skate_frame(&s,&g);
    assert(s.contact==SKATE_DECK && s.impact);
    assert(skate_energy(&s,22050,false));
    g.map=true;
    skate_frame(&s,&g);
    skate_energy(&s,735,true);
    g.map=false;g.mount.skating=false;
    skate_frame(&s,&g);
    assert(!skate_energy(&s,735,true));
    puts("Passed speed-sensitive wheels, rail contacts, boardslide, landing, airborne and menu silence");
}

static void test_cadence(void) {
    for(int hz=20;hz<=60;hz+=10) for(int run=0;run<=1;run++) {
        Game g;
        start_game(&g);
        float dt=1.f/hz, start=g.x;
        float speed=run?7.5f:2.4f;
        float step=run?2.34375f:.90f;
        float strike=run?10.f/12:6.f/12;
        int contacts=0;
        for(int tick=1;tick<=hz;tick++) {
            update(&g,(Controls){.reset=true,.right=run?-1:-.5f},dt);
            if(g.sound==STEP) {
                float expected=(contacts+strike)*step/speed;
                assert((tick-1)*dt<=expected+.0004f && expected<=tick*dt+.0004f);
                contacts++;
            }
        }
        assert(contacts==3 && fabsf(start-g.x-speed)<.002f && !g.print_count);
        float phase=fmodf(speed/step,2.f)*3.14159265f;
        assert(fabsf(g.phase-phase)<.004f);
        float stopped=g.phase;
        for(int i=0;i<hz;i++) {
            update(&g,(Controls){0},dt);
            assert(g.sound!=STEP && g.phase==stopped);
        }
    }
    puts("Passed walking and running cadence, foot contacts and stop at 20-60 Hz");
}

static void test_reach(void) {
    for(int hz=20;hz<=60;hz+=5) {
        for(int k=0;k<=4;k++) {
            Game g;
            start_game(&g);
            g.area=ROUTE;
            g.x=103.5f+k*.42f;
            g.z=161.5f;
            g.yaw=g.facing=0;
            update(&g,(Controls){.action=true},1.f/hz);
            assert(g.gathering && spots[g.dialog].type==ITEM);
            finish_pickup(&g,1.f/hz);
            assert(fabsf(hypotf(g.x-103.5f,g.z-161.5f)-.63f)<.002f);
            update(&g,(Controls){.cancel=true},1.f/hz);
            assert(!g.gathering && g.dialog==-1 && g.found==1);
        }
    }
    puts("Passed step, squat, timed grasp, reward and recovery at 20-60 Hz");
}

// A strip of uninterrupted beach at the Route 49 North landing. Test the
// exact same steps across different frame rates and in both directions.
static void test_sand(void) {
    for(int hz=20;hz<=60;hz+=10) for(int run=0;run<=1;run++) {
        Game g;
        start_game(&g);
        float dt=1.f/hz,step=run?RUN_STEP:WALK_STEP;
        g.area=NORTH;
        g.x=WEST+23.5f;g.z=89;g.yaw=0;
        g.dir=g.facing=1.5707963f;
        for(int i=0;i<hz;i++) {
            unsigned last=g.print_count;
            update(&g,(Controls){.right=run?1:.5f},dt);
            assert(g.print_count==last+(g.sound==STEP));
        }
        assert(g.print_count==3 && !g.wake_count);
        for(int i=0;i<3;i++) {
            const Footprint *p=&g.prints[i];
            assert(p->left==(i%2==0) && (p->z<89)==p->left);
            assert(fabsf(p->dx-1)<.001f && fabsf(p->dz)<.001f);
            assert(!p->snow && tile(p->x,p->z)==':');
            if(i)assert(fabsf(p->x-g.prints[i-1].x-step)<.002f);
        }
        Footprint first=g.prints[0];
        for(int i=0;i<hz;i++)update(&g,(Controls){.orbit=1},dt);
        assert(g.print_count==3 && g.prints[0].time==first.time);
        assert(g.prints[0].x==first.x && g.prints[0].z==first.z);
        for(int k=0;k<6;k++) for(int i=0;i<hz;i++)
            update(&g,(Controls){.reset=true,.right=(k%2?1:-1)*(run?1:.5f)},dt);
        assert(g.print_count>PRINT_COUNT && g.prints[0].time>first.time);
        update(&g,(Controls){.start=true},dt);
        update(&g,(Controls){.action=true},dt);
        assert(!g.print_count && !g.wake_count && g.title_time==LOCATION_SECONDS);
        for(int i=0;i<hz/2;i++)update(&g,(Controls){.reset=true,.up=-.5f},dt);
        assert(g.wake_count && !g.print_count);
    }
    Game g;
    start_game(&g);
    g.x=WEST+146.5f;g.z=146.2f;g.yaw=g.dir=g.facing=0;
    assert(tile(WEST+146,146)=='=');
    for(int i=0;i<10;i++)update(&g,(Controls){.up=-.5f},1.f/30);
    assert(!g.print_count && g.z>146.9f);
    puts("Passed alternating sand prints, stride spacing, turns, travel, paving and shallows");
}

static void test_hangar(void) {
    for(int hz=20;hz<=60;hz+=10) {
        Game g;
        start_game(&g);
        float dt=1.f/hz;
        update(&g,(Controls){.start=1},dt);
        for(int j=0;j<AREAS-HANGAR;j++)update(&g,(Controls){.prev=1},dt);
        update(&g,(Controls){.action=1},dt);
        assert(g.area==HANGAR && !g.map && !g.sailing && g.title_time==LOCATION_SECONDS);
        assert(tile((int)g.x,(int)g.z)=='l');
        // Walk down through the retired house site. The old obstruction
        // is gone, while the guardrail still stops a run into the cove.
        g.x=56.5f;g.z=162.5f;g.area=ROUTE;
        for(int i=0;i<hz;i++)update(&g,(Controls){.reset=1,.up=-1},dt);
        assert(!g.sailing && g.z>169.9f && g.z<170.1f);
        g.x=56.5f;g.z=163.5f;
        for(int i=0;i<hz;i++)update(&g,(Controls){.right=-1},dt);
        assert(!g.sailing && g.x>52.9f && g.x<53.2f);
        g.x=62;g.z=169.75f;g.area=ROUTE;
        for(int pass=0;pass<2;pass++) {
            int crossings=0;
            for(int i=0;i<hz*4;i++) {
                int area=g.area;
                update(&g,(Controls){.reset=1,.right=pass?1:-1},dt);
                assert(!g.map && !g.sailing && !g.hop && g.dialog<0);
                if(g.area!=area) {
                    crossings++;
                    assert(g.title_time==LOCATION_SECONDS);
                }
            }
            assert(crossings==1 && g.area==(pass?ROUTE:HANGAR));
            assert(fabsf(g.x-(pass?62.f:32.f))<.003f);
        }
        // The southern cliff blocks movement in both directions.
        g.x=25.5f;g.z=181;
        for(int i=0;i<hz;i++) update(&g,(Controls){.up=-1},dt);
        assert(!g.sailing && g.z>183.5f && g.z<184);
        g.z=189;g.sailing=true;
        for(int i=0;i<hz;i++) update(&g,(Controls){.up=1},dt);
        assert(g.sailing && g.z>184.8f && g.z<185.1f);
        // Walking north on the beach still lets Orange board and return.
        g.x=21.5f;g.z=126;g.sailing=false;
        for(int i=0;i<hz;i++) update(&g,(Controls){.up=1},dt);
        assert(g.sailing && g.z<120);
        for(int i=0;i<hz;i++) update(&g,(Controls){.up=-1},dt);
        assert(!g.sailing && tile(g.x,g.z)==':');
    }
    puts("Passed Blimp Hangar travel, uphill and downhill runs, cliff barriers and cove access");
}

static void test_controls(void) {
    for(int hz=20;hz<=60;hz+=10) {
        Game g;
        start_game(&g);
        float dt=1.f/hz;
        assert(g.title_time==LOCATION_SECONDS);
        update(&g,(Controls){.start=true},dt);
        for(int i=0;i<hz;i++)update(&g,(Controls){0},dt);
        assert(g.map && g.title_time==LOCATION_SECONDS);
        update(&g,(Controls){.cancel=true},dt);
        for(int i=0;i<7*hz;i++) update(&g,(Controls){0},dt);
        assert(g.title_time==0);
        assert(g.nearby==-1);
        assert(g.long_idle_mix==0);
        for(int i=0;i<2*hz;i++) update(&g,(Controls){.zoom=-1},dt);
        assert(g.long_idle_mix>.99f && g.idle_variant==FIX_HAIR && fabsf(g.distance-CLOSE_DISTANCE)<.02f);
        Game idle=g;
        for(int i=0;i<16*hz;i++) update(&idle,(Controls){0},dt);
        assert(idle.long_idle_mix>.99f && idle.idle_variant==HANDS_ON_HIPS && idle.long_idle>.18f);
        update(&idle,(Controls){.reset=true,.right=-1},dt);
        assert(idle.still_time==0 && idle.idle_variant==HANDS_ON_HIPS && idle.long_idle_mix<1);
        for(int i=0;i<8*hz+hz/2;i++) update(&idle,(Controls){0},dt);
        assert(idle.long_idle_mix>.99f && idle.idle_variant==WRISTBAND);
        assert(idle.next_idle==FIX_HAIR);
        update(&idle,(Controls){.right=-1},dt);
        for(int i=0;i<9*hz;i++) update(&idle,(Controls){0},dt);
        assert(idle.idle_variant==FIX_HAIR && idle.next_idle==HANDS_ON_HIPS);
        float before=g.time;
        update(&g,(Controls){.start=1},dt);
        update(&g,(Controls){.toggle_music=1},dt);
        assert(g.map && g.mute_music);
        update(&g,(Controls){.cancel=1},dt);
        assert(!g.map && fabsf(g.time-before-dt)<.001f);
        for(int i=0;i<hz;i++) update(&g,(Controls){.reset=1,.right=-.5f},dt);
        assert(g.stride>.99f && g.gait<.01f && g.long_idle_mix==0);
        assert(g.yaw==0 && g.tilt==DEFAULT_PITCH && fabsf(g.speed-WALK_SPEED)<.01f);
        for(int i=0;i<hz;i++) update(&g,(Controls){.right=-1},dt);
        assert(g.gait>.99f && fabsf(g.speed-RUN_SPEED)<.01f);
        for(int i=0;i<hz;i++) update(&g,(Controls){.zoom=1,.tilt=1},dt);
        assert(g.stride<.01f && g.tilt<=1.19f && fabsf(g.distance-HIGH_DISTANCE)<.03f);
        update(&g,(Controls){.start=1},dt);
        for(int j=0;j<AREAS-HANGAR;j++)update(&g,(Controls){.prev=1},dt);
        assert(g.selection==HANGAR);
        update(&g,(Controls){.prev=1},dt);
        update(&g,(Controls){.action=1},dt);
        assert(g.area==NORTH && g.still_time==0 && g.mute_music);
        for(int i=0;i<hz/2;i++) update(&g,(Controls){.up=-.5f,.reset=1},dt);
        assert(g.wake_count>0 && !g.wake[0].board && !g.sailing);
        for(int i=0;i<hz*2;i++)update(&g,(Controls){.up=-1},dt);
        assert(g.sailing && g.wake[(g.wake_count-1)%WAKE_COUNT].board);
        update(&g,(Controls){.start=1},dt);
        update(&g,(Controls){.action=1},dt);
        assert(g.wake_count==0 && g.wake[0].time<0 && g.dialog<0);
    }
    puts("Passed animation transitions, zoom, map pause and music controls at 20-60 Hz");
}

// The two exits from Route 49 North change coordinate systems in the
// middle of a step. The follow camera consumes that step on the next tick.
static void strait_trip(Game *g,int dest,float x,float z,float dt,int mode) {
    bool west=dest==TANGELO;
    field_arrive(g,NORTH);
    g->x=x;g->z=z;g->sailing=tile(x,z)=='~';
    g->crossing=false;
    g->yaw=mode==2?.78539816f:mode==3?1.57079633f:0;
    for(int sign=1;sign>=-1;sign-=2) {
        // Approach the same lane using walk, dash, and the stick with
        // the camera rotated 45 or 90 degrees.
        int left=west?sign:0,up=west?0:sign;
        Controls c={0};
        if(mode<2)movement_input(&c,0,0,-left,up,mode==1);
        else if(mode==2)movement_input(&c,55*(up-left),55*(up+left),0,0,false);
        else movement_input(&c,77*up,77*left,0,0,false);
        for(int n=0;n<60 && !g->crossing;n++) {
            float speed=(mode?RUN_SPEED:WALK_SPEED)*(g->sailing?1.22f:1.f);
            update(g,c,dt);
            assert(fabsf(g->speed-speed)<.01f);
        }
        int area=sign>0?dest:NORTH;
        assert(g->crossing && g->area==area && g->district==shores[area].district);
        assert(!solid(tile(g->x,g->z)) && g->step_timer>=0);
        float offset=west?shores[dest].z+4:shores[dest].x-WEST;
        assert(fabsf((west?g->z-z:g->x-x)-(sign>0?offset:0))<.01f);
        g->crossing=false;
        update(g,(Controls){0},dt);
        assert(g->distance>=DEFAULT_DISTANCE && g->distance<=HIGH_DISTANCE);
    }
}

static void test_straits(void) {
    Game g;
    start_game(&g);
    const int rates[]={60,30,20,8};
    int lanes[2]={0};
    for(int edge=0;edge<2;edge++) {
        int dest=edge?ROUTE51:TANGELO;
        const ShoreArea *to=&shores[dest];
        int width=edge?shores[NORTH].w:to->d-4;
        for(int line=0;line<width;line++) {
            float x=WEST+.5f+(edge?line:0),z=.5f+(edge?0:line);
            float tx=to->x+(edge?line+.5f:to->w-.5f);
            float tz=to->z+(edge?to->d-.5f:4+z);
            field_arrive(&g,NORTH);
            if(solid(tile(x,z)))continue;
            field_arrive(&g,dest);
            if(solid(tile(tx,tz)))continue;
            lanes[edge]++;
            for(int i=0;i<4;i++) for(int mode=0;mode<4;mode++)
                strait_trip(&g,dest,x,z,1.f/rates[i],mode);
        }
    }
    assert(lanes[0]==52 && lanes[1]==40);
    puts("Passed Route 49 North crossings to Tangelo and Route 51, 92 open lanes both ways at 8-60 Hz");
}

int main(void) {
    test_straits();
    test_hangar();
    test_controls();
    test_cadence();
    test_rustle();
    test_skate_sound();
    test_skate_riding();
    test_sand();
    check_map();
    assert(WIDTH==228 && HEIGHT==216);
    Game g;
    start_game(&g);
    for (int i=0;i<AREAS;i++) {
        field_arrive(&g,i);
        assert(field_district==shores[i].district && !solid(tile(landing[i][0],landing[i][1])));
        g.crossing=false;
        for(int dir=-1;dir<=1;dir+=2) {
            update(&g,(Controls){.start=true},1.f/30);
            assert(g.map && g.selection==i);
            for(int step=1;step<=DISTRICTS;step++) {
                update(&g,(Controls){.phase_step=dir},1.f/30);
                assert(g.map && g.area==i);
                assert(shores[g.selection].district==(shores[i].district+step*dir+DISTRICTS)%DISTRICTS);
            }
            update(&g,(Controls){.cancel=true},1.f/30);
            assert(!g.map && g.area==i);
        }
    }
    start_game(&g);
    assert(tile(FIELD_X(57),FIELD_UNIT(65))=='H' && tile(FIELD_X(71),FIELD_UNIT(73))=='H');
    assert(tile(FIELD_X(52),FIELD_UNIT(78))=='|' && tile(FIELD_X(64),FIELD_UNIT(76))=='|');
    assert(tile(FIELD_X(55),FIELD_UNIT(65))=='s' && tile(FIELD_X(33),FIELD_UNIT(67))=='s');
    travel(&g,57,67,0,1,25);
    assert(g.z>=132 && g.z<132.5f);
    update(&g,(Controls){.action=true},.05f);
    assert(g.dialog>=0 && spots[g.dialog].type==DOOR);
    update(&g,(Controls){.cancel=true},.05f);
    // Approach the recessed door from the water. The first two columns
    // of the patio are walkable. The wall stops the player before the pane.
    g.x=WEST+149.55f;g.z=146.52f;g.yaw=0;
    for(int i=0;i<20;i++) update(&g,(Controls){.right=-1},1.f/30);
    assert(g.x>=WEST+146.2f && g.x<WEST+146.5f);
    update(&g,(Controls){.action=true},.05f);
    assert(g.dialog>=0 && spots[g.dialog].type==DOOR && spots[g.dialog].x==WEST+145);
    update(&g,(Controls){.cancel=true},.05f);
    travel(&g,26,76,0,-1,4);
    update(&g,(Controls){.action=true},.05f);
    assert(g.dialog>=0 && spots[g.dialog].type==TREE && tile(FIELD_X(26),FIELD_UNIT(77))=='.');
    update(&g,(Controls){.cancel=true},.05f);
    travel(&g,23,71,0,-1,27);
    assert(g.hop==0 && g.z>=148.f);
    travel(&g,23,74,0,1,10);
    assert(g.z>=148.f);
    travel(&g,63,76,1,0,42);
    assert(g.x>WEST+136 && !g.sailing);
    travel(&g,45,69,-1,0,55);
    assert(g.area==ROUTE && g.x<WEST+80 && g.title_time>0);
    g.title_time=0;
    travel(&g,39,69,1,0,55);
    assert(g.area==VALENCIA && g.x>WEST+84 && g.title_time>0);
    g.title_time=0;
    travel(&g,10,59,0,1,40);
    assert(g.area==NORTH && g.sailing && g.title_time>0);
    g.title_time=0;
    travel(&g,10,53,0,-1,30);
    assert(g.area==ROUTE && g.sailing && g.title_time>0);
    travel(&g,7,68,0,0,1);
    update(&g,(Controls){.action=true},.05f);
    finish_pickup(&g,.05f);
    assert(g.found==1 && g.dialog>=0 && g.title_time==0);
    update(&g,(Controls){.action=true},.05f);
    update(&g,(Controls){.action=true},.05f);
    assert(g.found==1 && g.dialog<0);
    update(&g,(Controls){.start=true},.05f);
    update(&g,(Controls){.next=true},.05f);
    update(&g,(Controls){.action=true},.05f);
    assert(g.area==NORTH && !g.map && g.found==1);
    travel(&g,20,6,0,0,1);
    update(&g,(Controls){.action=true},.05f);
    finish_pickup(&g,.05f);
    assert(g.found==2 && g.dialog>=0);
    update(&g,(Controls){.cancel=true},.05f);
    travel(&g,0,10,-1,0,20);
    assert(g.x>WEST+.2f);
    test_reach();
    puts("Passed: doors, signs, bridges, route seams both ways, surf, pickup, map travel and bounds");
}
