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

// A short contracting halo marks the form change. At speed the only
// effect is a few tapered streaks of air along each wing.
static void boost_wake(const Mount *m,Pt a) {
    ax=a.x;ay=a.y;az=a.z;ac=cosf(m->heading);as=sinf(m->heading);
    BoardTilt t=board_tilt(game);
    float u=m->blend;
    if(u<1) {
        static const Color tones[8]={0x5af6eb,0x69e5ff,0xa089ff,0xf497ed,
                                    0xff876f,0xffdd61,0xaffd40,0x59ffae};
        float charge=1-fabsf(u-.55f)*2.f;
        if(charge>0) {
            float r=2.55f-1.42f*charge,size=.19f*charge;
            float sa=sinf(3.6f*u),ca=cosf(3.6f*u);
            for(int i=0;i<8;i++) {
                float x=r*(ca*dx[i]+sa*dz[i]),y=r*(ca*dz[i]-sa*dx[i]);
                float z=1.57f-3.36f*u;
                Pt top=deck(t,x,y+size,z);
                Pt bottom=deck(t,x,y-size,z);
                Pt middle=deck(t,x,y,z-.77f*charge);
                tri(top,middle,deck(t,x-size*.61f,y,z),0xffffea);
                tri(top,middle,deck(t,x+size*.61f,y,z),tones[i]);
                tri(bottom,middle,deck(t,x-size*.61f,y,z),tones[i]);
                tri(bottom,middle,deck(t,x+size*.61f,y,z),0xe3faff);
            }
        }
    }
    float surge=ride_ease((m->velocity-41)/39.f);
    if(surge>0)for(int side=-1;side<=1;side+=2)for(int i=0;i<3;i++) {
        float v=m->clock*2.41f+.31f*i+side*.085f;
        v-=floorf(v);
        float r=side*(1.37f+.37f*i+.24f*v);
        float y=-.66f+i*.46f-.19f*v;
        float w=.135f*surge*v*(1-v);
        float nose=.63f-3*v;
        float tail=nose-1.91f*surge;
        gradient(deck(t,r+w,y+w*.5f,nose),deck(t,r-w,y-w*.5f,nose),
                 deck(t,r*1.17f,y+.18f,tail),deck(t,r*1.17f+w*.21f,y+.18f,tail),
                 0xf6fffd,i==1?0xffadf5:0x6fddee);
    }
    submit();
}

static void sky_frame(const Game *g,surface_t *surface,Pt *feet,Pt *rider,Saddle s) {
    const Mount *m=&g->mount;
    bool under=m->rig==MOUNT_GLIDER || m->rig==MOUNT_CARRY;
    bool balloon=m->rig==MOUNT_BALLOON;
    float follow=1.f-fminf(1,fabsf(m->look));
    float a=m->heading-3.14159265f+m->look+follow*(.205f-g->ride*.135f)+m->portrait*2.89f;
    AirView *atlas=air_prepare();
    float h=m->y+air_rise(&atlas->index,m)+.104f*wave_sin(3.84f*m->clock);
    bool long_tail=m->species==BD_CHARIZARD;
    float offset=under?-.89f:balloon?1.66f:long_tail?-.43f:.076f;
    *feet=P(origin_x,h-s.seat,origin_z);
    float distance=(balloon?8.58f:under?7.25f:long_tail?10.88f:8.22f)+g->ride*.66f;
    // Leave headroom for the top of the recovery stroke.
    if(m->species==BD_HONCHKROW) {distance+=.88f;offset=-.36f;}
    if(m->species==BD_ARTICUNO_GALAR)distance+=1.76f;
    if(m->species==BD_MOLTRES_GALAR)distance+=.85f;
    distance+=1.28f*ride_ease((m->velocity-38)/44.f);
    float pitch=.435f-.174f*fabsf(m->look)+m->pitch*.53f+m->tilt-.13f*m->portrait;
    begin_stage(g,surface,P(0,h+offset,0),a,pitch,distance,54,true);
    air_land(m,atlas);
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
    bool loaded=monster_load_ride(m->powered?m->mega:m->species,m->shiny,m->form);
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
    if(school)deep_school(m);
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
    if(air && m->blend>.045f) {
        travel_solid();
        boost_wake(m,rider);
    }
    if(m->kind==RIDE_DIVE)dive_glow(m,lips);
    finish_display();
    resident_ride=m->kind;
    light=dry;full_daylight=noon;sky_weather=NULL;
}
