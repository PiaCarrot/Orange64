#include "air_land.inc"
#include "sky_harness.inc"

// Draw late to sample the fully posed foot, including the flight bank.
// The paired bursts alternate on the downbeat of the two kicking legs.
static void kick_bursts(const Mount *m,Pt feet) {
    float toe[2][3];
    if(!monsters_kicks(toe))return;
    float t=fmodf(m->clock*15.f,6.2831853f);
    for(int i=0;i<2;i++) {
        float f=fmodf(t+i*3.14159265f+3.67f,6.2831853f)/2.15f;
        if(f>1)continue;
        float x=feet.x+toe[i][0]-.33f*f*sinf(m->heading);
        float y=feet.y+toe[i][1]-.035f-f*.42f;
        float z=feet.z+toe[i][2]-.33f*f*cosf(m->heading);
        float r=.118f+f*.65f,w=.141f*(1-f);
        for(int j=0;j<8;j++) {
            int k=(j+1)&7;
            Pt tip=P(x+dx[j]*(r+w*2),y+w*(1+(j%3)),z+dz[j]*(r+w*2));
            tri(P(x+dx[j]*(r-w),y,z+dz[j]*(r-w)),
                P(x+dx[k]*r,y,z+dz[k]*r),tip,j&1?0xcffaff:0xffffff);
        }
    }
    submit();
}

static void sky_frame(const Game *g,surface_t *surface,Pt *feet,Pt *rider,Saddle s) {
    const Mount *m=&g->mount;
    bool under=m->rig==MOUNT_GLIDER || m->rig==MOUNT_CARRY;
    bool balloon=m->rig==MOUNT_BALLOON;
    float follow=1.f-fminf(1,fabsf(m->look));
    float a=m->heading-3.14159265f+m->look+follow*(.205f-g->ride*.135f)+m->portrait*2.89f;
    float h=m->y+.104f*wave_sin(3.84f*m->clock);
    bool long_tail=m->species==BD_CHARIZARD;
    float offset=under?-.89f:balloon?1.66f:long_tail?-.43f:.076f;
    *feet=P(origin_x,h-s.seat,origin_z);
    float distance=(balloon?8.58f:under?7.25f:long_tail?10.88f:8.22f)+g->ride*.66f;
    float pitch=.435f-.174f*fabsf(m->look)+m->pitch*.53f+m->tilt-.13f*m->portrait;
    begin_stage(g,surface,P(0,h+offset,0),a,pitch,distance,54,true);
    air_land(m);
    *rider=harness(m,feet,s);
}
#include "hideaways.inc"
#include "dive_reef.inc"
void scene_excursion(const Game *g,surface_t *surface) {
    const Mount *m=&g->mount;
    light_update(g);
    LightSet dry=light;
    bool noon=full_daylight;
    // At flight altitude the shower stays on the sky sphere. Keep its
    // clock running even when the surface simulation is paused.
    FieldWeather stars={.visible=SKY_STARFALL,.strength=1,.age=g->weather.age+m->clock};
    sky_weather=m->kind==RIDE_FLY && field_starfall(g)?&stars:NULL;
    if(sky_weather) {
        weather_light();
        if(light.stars<196)light.stars=196;
        full_daylight=false;
    }
    monsters_enter_field();
    monsters_keep_field(m->kind==RIDE_DIVE?6:4);
    bool loaded=monster_load_field(2,m->species,m->shiny);
    assert(loaded);
    bool school=m->kind==RIDE_DIVE && monster_load_school(light.stars>110?BD_FINNEON:BD_LUVDISC);
    assert(m->kind!=RIDE_DIVE || school);
    Pt feet,rider;
    float lips[3];
    Saddle s=saddle(m);
    bool air=m->kind==RIDE_FLY,stop=!air && m->kind!=RIDE_DIVE;
    if(air)sky_frame(g,surface,&feet,&rider,s);
    else if(stop)secret_frame(g,surface,&feet,&rider);
    else reef_frame(g,surface,&feet,&rider,s,lips);
    begin_models();
    if(air)houses_air_draw();
    if(school)reef_school(m);
    rdpq_mode_fog(0);t3d_fog_set_enabled(false);
    rdpq_mode_alphacompare(0);
    if(stop)monster_draw(2,-2,feet.y,2.5f,2.04f,fminf(2.86f,s.height),m->clock);
    else render_partner(m,feet,s,m->heading,g->ride);
    actors_begin();
    actor_draw(g,ACT_ORANGE,rider.x-origin_x,rider.y,rider.z-origin_z,stop?g->dir:m->heading,false,false);
    if(air && (m->species==BD_DODUO || m->species==BD_DODRIO)) {
        travel_solid();
        kick_bursts(m,feet);
    }
    if(m->kind==RIDE_DIVE)dive_glow(m,lips);
    finish_display();
    resident_ride=m->kind;
    light=dry;full_daylight=noon;sky_weather=NULL;
}
