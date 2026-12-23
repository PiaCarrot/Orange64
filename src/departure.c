#include "departure.h"
#include "battle_data.h"
#include <math.h>

static float ease(float value,float low,float high) {
    float t=fminf(1,fmaxf(0,(value-low)/(high-low)));
    return t*t*(3-2*t);
}

static void blocking(Game *g) {
    RoofFlight *b=&g->flight;
    float t=b->time;
    float walk=ease(t,0,.64f);
    g->x=163.5f;
    g->z=132.68f+walk*1.83f;
    g->phase=walk*6.2831853f;
    g->stride=ease(t,0,.12f)*(1-ease(t,.50f,.68f));
    g->speed=WALK_SPEED*g->stride;
    g->gait=0;
    b->seconds=fminf(GULL_SPAN,fmaxf(0,t-GULL_LAUNCH));
    // IslandWalker's 108 source frames use consecutive pixel offsets,
    // with sixteen pixels for a movement tile. Keep the two parabolas
    // and lift the first downstroke clear of the three-dimensional roof.
    float f=b->seconds*60.f;
    float dx=f*(f+40.f)/160.f, dip=f*(64.f-f)/72.f;
    float jump=ease(f,0,13)*(1-ease(f,13,34));
    const Building *s=buildings;
    b->x=s->x+s->w*.5f+.86f+dx*(SPAN/16.f);
    b->z=s->z+s->d*.5f+GULL_TOES_Z+f*(.132f-.00072f*f);
    b->y=GULL_PERCH+1.74f*jump-dip*(SPAN/16.f);
    b->yaw=.9f-.44f*ease(f,0,18)+1.36f*ease(f,18,89);
    b->look=ease(t,GULL_CRY,GULL_CRY+.47f)*(1-ease(t,GULL_LAUNCH+1.72f,GULL_HOME-.26f));
    float to=atan2f(b->x-g->x,b->z-g->z);
    float turn=ease(t,.88f,1.49f);
    g->dir=g->facing=turn*(to-.28f*b->look);
    b->turn=b->look*fminf(.65f,fmaxf(0,to-g->facing));
}
void departure_start(Game *g) {
    field_arrive(g,VALENCIA);
    g->cue=0;
    g->yaw=.36f;
    g->title_time=0;
    g->flight=(RoofFlight){.active=true};
    blocking(g);
}
void departure_update(Game *g,float dt) {
    float before=g->flight.time;
    g->time+=dt;
    float t=g->flight.time+=dt;
    blocking(g);
    if(before<GULL_CRY && t>=GULL_CRY)g->cry=BD_WINGULL;
    if((before<.18f && t>=.18f) || (before<.51f && t>=.51f))g->sound=STEP;
    if(t>=GULL_HOME) {
        g->flight=(RoofFlight){0};
        g->title_time=LOCATION_SECONDS;
    }
}

// Travel from the lab terrace to the ridge in one shot. The flight
// and camera share a path, but the gull overtakes the camera partway.
static void approach(Game *g) {
    RoofFlight *b=&g->flight;
    const Building *roof=&buildings[0],*lab=&buildings[3];
    float t=b->time;
    float x0=lab->x+lab->w*.5f,z0=lab->z+lab->d*.5f;
    float x=roof->x+roof->w*.5f+.86f,z=roof->z+roof->d*.5f+GULL_TOES_Z;
    float u=ease(t,-.7f,8.8f);
    float settle=ease(t,7.36f,9.32f);
    float glide=ease(t,.54f,9.17f);
    float arc=glide*(1-glide);
    g->x=x0+(x-x0)*u;
    g->z=z0+(z-z0)*u+14*u*(1-u);
    b->x=x+(x0+7-x)*(1-glide);
    b->z=z+(z0+3.6f-z)*(1-glide)+15*arc;
    b->y=GULL_PERCH+(3.44f+8.93f*arc)*(1-ease(t,3.5f,9.27f));
    b->y+=.32f*ease(t,7.81f,8.55f)*(1-ease(t,8.64f,9.25f));
    b->yaw=-1.53f-.72f*glide+3.15f*settle;
    // Alternate the supplied joint chain's wingbeat with a level glide,
    // then play the leg tuck backwards as the feet reach the thatch.
    float beat=fmodf(t*24.f,8.f);
    b->seconds=(6+beat)/30.f;
    if((t>1.8f && t<3.44f) || (t>5.02f && t<6.76f))b->seconds=.93f;
    if(t>=8.94f)b->seconds=.2f*(1-ease(t,8.94f,9.31f));
}
void arrival_start(Game *g) {
    field_arrive(g,VALENCIA);
    g->cue=MUSIC_VALENCIA;
    g->flight=(RoofFlight){.active=true,.landing=true};
    g->costume=-1;g->title_time=0;
    approach(g);
}
bool arrival_update(Game *g,float dt) {
    g->flight.time+=dt;
    approach(g);
    return g->flight.time>=GULL_ARRIVAL;
}
