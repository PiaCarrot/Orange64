#include "reef.h"

// Heading and altitude are independent. Positive pitch lifts the nose.
// The pilot can hover, reverse and turn almost in place above a landing.
static float stick_travel(float v,bool digital) {
    float a=digital?fabsf(v)*2:(fabsf(v)-.14f)/.81f;
    return copysignf(fminf(1,fmaxf(0,a)),v);
}
static void excursion_end(Adventure *a,Game *g,int landing_id) {
    Mount m=g->mount;
    g->mount=(Mount){0};
    g->speed=g->gait=g->bank=g->ride=g->stride=g->still_time=0;
    g->nearby=g->dialog=-1;
    g->wake_count=g->print_count=0;
    if(landing_id>=0 && landing_id<ALTERING_CAVE) {
        field_arrive(g,landing_id);
        island_flags(a,g);
        g->sfx=SFX_SURF_LAND;
    } else if(m.kind==RIDE_DIVE) {
        // The entry point and each exit were collision checked in the
        // original district. Use that exact projection to rejoin the sea.
        if(landing_id>=AREAS && landing_id<AREAS+m.openings) {
            Opening o=m.opening[landing_id-AREAS];
            g->x+=o.x;g->z+=o.z;
        }
        g->dir=g->facing=m.heading;
        g->yaw=m.heading-3.14159265f;
        g->sailing=true;
        if(ride_ready(a,m.slot,BD_SURF))start_surf(a,g,m.slot,false);
        else ride_field(a,g,0);
        g->sfx=SFX_SURF_LAND;g->sound=SPLASH;
        g->wake[g->wake_count++%WAKE_COUNT]=(Wake){g->x,g->z,g->time,g->dir,false};
    } else {
        g->sfx=SFX_WARP_FROM;
        if(g->sailing)ride_field(a,g,0);
    }
    g->roaming=true;
}
static void walk_hideaway(Adventure *a,Game *g,Controls c,float dt) {
    Mount *m=&g->mount;
    bool cove=m->kind==RIDE_COVE;
    if(m->alert>1.84f) {
        if(m->alert<=2.24f && m->alert+dt>2.24f)g->sound=GOT;
        return;
    }
    float x=stick_travel(c.right,c.digital),z=-stick_travel(c.up,c.digital);
    float n=hypotf(x,z);
    if(n>.02f) {
        float turn=atan2f(x,z)-g->dir;
        g->dir+=atan2f(sinf(turn),cosf(turn))*fminf(1,dt*14);
        float step=(c.fast?6.f:3.65f)*dt/fmaxf(1,n);
        float u=m->dx+x*step,v=m->dz+z*step;
        float radius=hypotf(u,v);
        float scale=radius>5.7f?5.7f/radius:1;
        u*=scale;v*=scale;
        g->phase+=hypotf(u-m->dx,v-m->dz)*3.12f;
        m->dx=u;m->dz=v;
    }
    g->stride+=(fminf(1,n)-g->stride)*fminf(1,dt*11);
    g->gait+=((c.fast?1:0)-g->gait)*fminf(1,dt*8);
    bool fruit=!(m->fruit&(cove?1:2)) && hypotf(m->dx-2,m->dz+2)<1.6f;
    bool bird=hypotf(m->dx+2,m->dz-2.5f)<2.8f;
    m->hint=fruit?1:bird?2:0;
    if(!c.action || m->clock<.45f)return;
    if(fruit) {
        g->dir=atan2f(2-m->dx,-2-m->dz);
        g->stride=g->gait=0;
        a->islands.flags|=cove?IS_ORANGE_COVE:IS_ORANGE_GROVE;
        m->fruit=a->islands.flags>>30;
        m->hint=0;m->alert=2.8f;g->sfx=SFX_READ_TEXT_2;
    } else if(bird) {
        m->kind=RIDE_FLY;m->clock=0;m->dx=m->dz=m->alert=0;
        m->hint=0;g->stride=g->gait=0;g->sfx=SFX_RAZOR_WIND;
    }
}
static void airborne(Adventure *a,Game *g,Controls c,float dt) {
    Mount *m=&g->mount;
    m->x=fminf(SKY_X1,fmaxf(SKY_X0,m->x+dt*sinf(m->heading)*m->velocity));
    m->z=fminf(SKY_Z1,fmaxf(SKY_Z0,m->z+dt*cosf(m->heading)*m->velocity));
    m->y=fminf(SKY_TOP,fmaxf(SKY_FLOOR,m->y+m->vertical*dt));
    float closest=1e7f;
    int place=SKY_SEA;
    for(int k=0;k<SKY_PLACES;k++) {
        if(k==ALTERING_CAVE)continue;
        float d2=reef_dist2(m->x,m->z,fly_landing(k));
        if(d2<closest) {closest=d2;place=k;}
    }
    m->place=closest<67.f*67.f?place:SKY_SEA;
    m->hint=closest<18*18;
    if(!c.action)return;
    if(!m->hint) {m->alert=1.8f;g->sfx=SFX_WRONG;return;}
    if(place<AREAS) {excursion_end(a,g,place);return;}
    m->kind=place==SKY_ORCHARD?RIDE_COVE:RIDE_GLADE;
    g->ride=g->bank=g->gait=g->stride=0;
    m->portrait=m->tilt=0;
    m->hint=0;m->dx=0;m->dz=2.4f;m->clock=m->look=m->alert=m->bank=m->velocity=m->vertical=0;
    m->y=SKY_FLOOR+1;m->pitch=0;
    g->dir=3.14159265f;
    g->sfx=SFX_SURF_LAND;
}
static void swim_reef(Adventure *a,Game *g,Controls c,float dt) {
    Mount *m=&g->mount;
    float r=dt*m->velocity;
    m->x+=r*sinf(m->heading);m->z+=r*cosf(m->heading);
    float dist=hypotf(m->x,m->z);
    if(dist>REEF_RADIUS) {
        m->x*=REEF_RADIUS/dist;m->z*=REEF_RADIUS/dist;
        m->velocity*=.77f;
    }
    float best=1e7f;int index=0;
    for(int i=0;i<m->openings;i++) {
        float d=reef_dist2(m->x,m->z,m->opening[i]);
        if(d<best) {best=d;index=i;}
    }
    float gap=sqrtf(best)-REEF_WINDOW;
    float roof=-.38f-2.64f*ride_ease(gap*.40f);
    // Keep flippers above the rolling seabed even when pitched down.
    float clearance=m->tow?1.40f:m->species==BD_GYARADOS || m->species==BD_WAILORD?3.41f:
                    m->species==BD_LAPRAS || m->species==BD_LAPRAS_PARTNER?2.90f:2.46f;
    float floor=reef_clearance(g->area,m->x,m->z)+clearance;
    m->y+=m->vertical*dt;
    if(m->y<floor) {m->y=floor;m->vertical=fmaxf(0,m->vertical);}
    if(m->y>roof) {m->y=roof;m->vertical=fminf(0,m->vertical);}
    m->hint=gap<0;
    if(!m->hint && c.rise && m->y>-3.24f)m->alert=.7f;
    if(m->hint && m->y>-.82f && m->clock>.75f)excursion_end(a,g,AREAS+index);
}
static void excursion_update(Adventure *a,Game *g,Controls c,float dt) {
    Mount *m=&g->mount;
    g->time+=dt;
    m->clock+=dt;m->alert=fmaxf(0,m->alert-dt);
    if(m->returning) {
        if(c.action)excursion_end(a,g,-1);
        else if(c.cancel || c.start) {m->returning=false;g->sfx=SFX_READ_TEXT_2;}
        return;
    }
    if(c.start) {m->returning=true;g->sfx=SFX_MENU;return;}
    if(m->kind==RIDE_COVE || m->kind==RIDE_GLADE) {walk_hideaway(a,g,c,dt);return;}
    bool air=m->kind==RIDE_FLY;
    float turn=stick_travel(c.right,c.digital);
    float push=stick_travel(c.up,c.digital);
    float climb=(int)c.rise-(int)c.descend;
    float forward=air?(c.fast?43.f:24.f):(c.fast?9.f:5.2f)*m->pace;
    float speed=push*forward*(push<0?.49f:1);
    float v=air?climb*10:climb*5.4f;
    float smooth=fminf(1,dt*(air?4:3.15f));
    m->velocity+=(speed-m->velocity)*smooth;
    m->vertical+=(v-m->vertical)*smooth;
    m->pitch+=(-climb*(air?.27f:.52f)-m->pitch)*smooth;
    m->bank+=(turn-m->bank)*fminf(1,dt*5.1f);
    m->heading-=dt*turn*(air?1.92f:2.32f);
    m->heading=remainderf(m->heading,6.2831853f);
    m->look+=(c.orbit*1.31f-m->look)*fminf(1,dt*4.3f);
    m->portrait+=((c.camera_hold?1.f:0.f)-m->portrait)*fminf(1,dt*4.86f);
    m->tilt+=(c.tilt*.39f-m->tilt)*fminf(1,dt*4.3f);
    g->bank=m->bank;g->ride=fminf(1,fabsf(m->velocity)/forward);
    if(air)airborne(a,g,c,dt);
    else swim_reef(a,g,c,dt);
}
