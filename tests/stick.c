#include "world.h"
#include <math.h>
#include <assert.h>
#include <stdio.h>

static Controls stick(int x,int y) {
    Controls c={0};
    movement_input(&c,x,y,0,0,false);
    return c;
}

static void movement(int hz) {
    Game base;
    start_game(&base);
    base.yaw=0;
    float prev=0,dt=1.f/hz;
    for(int k=0;k<=90;k++) {
        Game g=base;
        Controls c=stick(-k,0);
        update(&g,c,dt);
        assert(g.speed>=prev-.002f && g.speed<=RUN_SPEED+.002f);
        if(k<=12) assert(g.speed==0 && g.x==base.x);
        if(k>=36 && k<=42) assert(fabsf(g.speed-WALK_SPEED)<.002f);
        if(k>=69) assert(fabsf(g.speed-RUN_SPEED)<.002f);
        prev=g.speed;
        Game b=base;
        movement_input(&c,-k,0,0,0,true);
        update(&b,c,dt);
        assert(b.x==g.x && b.speed==g.speed);
    }
    for (int fast=0;fast<2;fast++) {
        Controls c={0};Game g=base;
        movement_input(&c,0,0,-1,-1,fast);
        update(&g,c,dt);
        assert(c.digital && fabsf(g.speed-(fast?RUN_SPEED:WALK_SPEED))<.002f);
    }
    Game g=base;
    update(&g,stick(-51,-51),dt);
    assert(fabsf(g.speed-RUN_SPEED)<.002f);
}

static void circular_input(int hz,int sign) {
    Game g;
    start_game(&g);
    float dt=1.f/hz;
    for(int i=0;i<=2*hz;i++) {
        assert(!g.spin.direction);
        float a=sign*i*dt*13.5f;
        update(&g,stick(lroundf(70*sinf(a)),lroundf(-70*cosf(a))),dt);
    }
    assert(sign==g.spin.direction && !g.spin.stop);
    float start_x=g.x,start_z=g.z;
    float turn=0;
    unsigned prints=g.print_count;
    // A stationary tilt after the windup must sustain the spin.
    for (int i=0;i<hz*15;i++) {
        float prev=g.facing;
        update(&g,stick(46,23),dt);
        float d=g.facing-prev;
        turn+=atan2f(sinf(d),cosf(d));
        assert(g.spin.direction==sign && !g.spin.stop && g.speed==0);
        assert(g.x==start_x && g.z==start_z && g.sound==SILENT);
        assert(g.print_count==prints && !g.long_idle_mix);
    }
    assert(fabsf(turn*sign/(2*3.14159265f)-50)<.002f);
    Game held=g;
    for(int i=0;i<hz;i++) update(&g,(Controls){.orbit=sign},dt);
    assert(g.spin.stop>g.spin.brake && fabsf(g.facing-g.yaw)<.001f);
    assert(g.spin.stop-g.spin.brake<SPIN_POSE_SECONDS);
    Game pose=g;
    update(&pose,stick(75,0),dt);
    assert(!pose.spin.direction && pose.speed>1);
    for(int i=0;i<2*hz;i++) update(&g,(Controls){0},dt);
    assert(!g.spin.direction && fabsf(g.facing-g.yaw)<.001f);
    update(&held,(Controls){.start=true},dt);
    assert(held.map && !held.spin.direction);
}

static void interrupted_circles(int hz) {
    // A few very fast circles, repeated turns with breaks, reversals,
    // center crossings and a held direction cannot start the animation.
    for(int mode=0;mode<5;mode++) {
        Game g;
        start_game(&g);
        float dt=1.f/hz,angle=0;
        for(int i=0;i<hz*7;i++) {
            int part=i%(2*hz);
            bool gap=part>=hz*7/4;
            if(mode==3)angle+=dt*(i/hz%2?-13:13);
            else if(!gap && (mode!=4 || i<hz))angle+=dt*20;
            Controls c=stick(lroundf(70*sinf(angle)),lroundf(-70*cosf(angle)));
            if(gap && mode==0)c=(Controls){0};
            if(gap && mode==1)c.digital=true;
            update(&g,c,dt);
            assert(!g.spin.direction);
        }
    }
}

static void ordinary_turns(int hz) {
    Game g;
    start_game(&g);
    float dt=1.f/hz;
    for(int i=0;i<hz*4;i++) {
        float a=1.78f*sinf(i*dt*7.f);
        update(&g,stick(lroundf(72*sinf(a)),lroundf(72*cosf(a))),dt);
        assert(!g.spin.direction);
    }
    for(int i=0;i<hz*4;i++) {
        float a=i*dt*4.7f;
        update(&g,stick(lroundf(72*sinf(a)),lroundf(72*cosf(a))),dt);
        assert(!g.spin.direction);
        update(&g,stick(i%2?75:-75,0),dt);
        assert(!g.spin.direction);
    }
    start_game(&g);
    for(int i=0;i<hz*3;i++) {
        float a=i*dt*5.2f;
        update(&g,stick(lroundf(72*sinf(a)),lroundf(72*cosf(a))),dt);
        assert(!g.spin.direction);
    }
    g.x=76.5f;g.z=22.5f;g.sailing=true;
    for(int i=0;i<hz*2;i++) {
        float a=i*dt*17.f;
        update(&g,stick(lroundf(72*sinf(a)),lroundf(72*cosf(a))),dt);
        assert(g.sailing && !g.spin.direction);
    }
}

static void mikan_walk(int hz) {
    // Enter the eastern branch, try all camera controls, follow the
    // connecting passage and verify that the lens is free in the Thicket.
    Game g;
    start_game(&g);
    field_arrive(&g,MIKAN);
    g.x=143;g.z=29;g.sailing=false;g.yaw=0;g.tilt=.4f;
    float dt=1.f/hz;
    for(int i=0;i<hz;i++)update(&g,stick(80,0),dt);
    assert(g.grove==1 && g.x>149 && g.x<151);
    for(int i=0;i<hz;i++)update(&g,(Controls){.orbit=1,.tilt=1,.zoom=1,.reset=true},dt);
    assert(g.grove==1 && g.yaw==0 && g.tilt==.4f);
    for(int i=0;i<hz;i++)update(&g,stick(-80,0),dt);
    assert(g.x>142 && g.x<144);
    for(int i=0;i<hz;i++)update(&g,(Controls){.orbit=1,.tilt=.25f},dt);
    assert(g.grove==0 && g.yaw>1.7f && g.tilt>.6f);

    g.x=161;g.z=10.5f;g.yaw=.9f;
    for(int i=0;i<hz;i++)update(&g,(Controls){.orbit=-1},dt);
    assert(g.grove==1 && g.yaw==0);
    field_arrive(&g,THICKET);
    g.x=114;g.z=131;g.sailing=false;
    float yaw=g.yaw;
    for(int i=0;i<hz;i++)update(&g,(Controls){.orbit=1},dt);
    assert(g.grove==0 && g.yaw>yaw+1.7f);

    // Enter while looking back up the slope. Even the maximum frame
    // interval after the sector load should only begin the turn.
    g.x=114;g.z=135.98f;g.yaw=3.f;g.crossing=false;
    update(&g,stick(0,80),dt);
    assert(g.area==MIKAN && g.crossing);
    g.crossing=false;
    update(&g,(Controls){0},.125f);
    assert(g.yaw>2.8f && g.yaw<3 && g.grove>0);
    for(int i=0;i<hz;i++) {
        float prior=g.yaw;
        update(&g,(Controls){0},dt);
        assert(g.yaw>=0 && g.yaw<=prior);
    }
    assert(g.yaw==0 && g.grove==1);

    // Both spans can be crossed end to end. A sideways run meets the
    // guardrail rather than dropping onto water through the handrail.
    for(int i=0;i<2;i++) {
        field_arrive(&g,i?THICKET:MIKAN);
        int x=i?130:126,z=i?106:36;
        g.x=x;g.z=z;g.yaw=0;g.sailing=false;
        for(int j=0;j<hz;j++)update(&g,stick(80,0),dt);
        assert(!g.sailing && g.x>x+1.4f && g.x<x+1.7f);
        g.x=x;
        for(int j=0;j<hz*5/4;j++)update(&g,stick(0,80),dt);
        assert(!g.sailing && g.z<z-8 && g.grove==0);
    }
}

int main(void) {
    for(int hz=20;hz<=60;hz+=5) {
        movement(hz);
        circular_input(hz,-1);
        circular_input(hz,1);
        ordinary_turns(hz);
        interrupted_circles(hz);
        mikan_walk(hz);
    }
    puts("Stick range, walking band, diagonal cap, interrupted circles, two-second windup, both sustained spins and camera-facing finish passed");
    puts("Mikan bridge rails, bamboo lock and free Thicket camera passed");
}
