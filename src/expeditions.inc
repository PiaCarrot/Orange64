#include "reef.h"

// Heading and altitude are independent. Positive pitch lifts the nose.
// The pilot can hover, reverse and turn almost in place above a landing.
static float stick_travel(float v,bool digital) {
    float a=digital?fabsf(v)*2:(fabsf(v)-.14f)/.81f;
    return copysignf(fminf(1,fmaxf(0,a)),v);
}
static void excursion_end(Adventure *a,Game *g,int landing_id) {
    Mount m=g->mount;
    if(m.kind==RIDE_DIVE && landing_id>=AREAS && !deep_surface(a,g,&m)) {
        g->mount.alert=1.2f;g->mount.y=-3.14f;g->mount.vertical=0;
        g->sfx=SFX_WRONG;return;
    }
    g->mount=(Mount){0};
    g->speed=g->gait=g->bank=g->ride=g->stride=g->still_time=0;
    g->nearby=g->dialog=-1;
    g->wake_count=g->print_count=0;
    if(m.kind==RIDE_FLY && (unsigned)landing_id<AREAS && sky_landable(&g->visited,landing_id)) {
        field_arrive(g,landing_id);
        island_flags(a,g);
        g->sfx=SFX_FLY;
    } else if(m.kind==RIDE_DIVE) {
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
    unsigned bit=clearings[m->place-AREAS].fruit;
    if(m->alert>1.84f) {
        if(m->alert<=2.24f && m->alert+dt>2.24f)g->sound=GOT;
        return;
    }
    float x=c.right,z=-c.up;
    float n=hypotf(x,z);
    float travel=0;
    if(n>STICK_CENTER) {
        float turn=atan2f(x,z)-g->dir;
        g->dir+=atan2f(sinf(turn),cosf(turn))*fminf(1,dt*16);
        float step=stick_speed(n)*dt/n;
        float u=m->dx+x*step,v=m->dz+z*step;
        float radius=hypotf(u,v);
        float scale=radius>5.7f?5.7f/radius:1;
        u*=scale;v*=scale;
        // Slide around the waiting partner rather than walking through it.
        float bx=u+2,bz=v-2.5f,d=hypotf(bx,bz);
        if(d<1.16f && d>.001f) {
            u=-2+1.16f*bx/d;v=2.5f+1.16f*bz/d;
        }
        travel=hypotf(u-m->dx,v-m->dz);
        m->dx=u;m->dz=v;
    }
    Footfall foot=advance_stride(g,travel,dt);
    if(foot.hit>=0)g->sound=STEP;
    g->stride+=(fminf(1,g->speed/1.24f)-g->stride)*fminf(1,dt*12);
    g->gait+=(foot.run-g->gait)*fminf(1,dt*9);
    bool fruit=!(m->fruit&bit) && hypotf(m->dx-2,m->dz+2)<1.6f;
    bool bird=hypotf(m->dx+2,m->dz-2.5f)<2.8f;
    m->hint=fruit?1:bird?2:0;
    if(!c.action || m->clock<.45f)return;
    if(fruit) {
        g->dir=atan2f(2-m->dx,-2-m->dz);
        g->speed=g->stride=g->gait=0;
        switch(bit) {
        case FRUIT_COVE:a->islands.flags|=IS_ORANGE_COVE;break;
        case FRUIT_GROVE:a->islands.flags|=IS_ORANGE_GROVE;break;
        case FRUIT_SUNBURST:a->islands.east|=EAST_ORANGE_SUNBURST;break;
        case FRUIT_PINKAN:a->islands.east|=EAST_ORANGE_PINKAN;break;
        }
        m->fruit=sky_oranges(&a->islands);
        m->hint=0;m->alert=2.8f;g->sfx=SFX_READ_TEXT_2;
    } else if(bird) {
        m->kind=RIDE_FLY;m->clock=0;m->dx=m->dz=m->alert=0;
        m->hint=0;g->speed=g->stride=g->gait=0;g->sfx=SFX_RAZOR_WIND;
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
        if(!sky_waypoint(k))continue;
        float d2=reef_dist2(m->x,m->z,fly_landing(k));
        if(d2<closest) {closest=d2;place=k;}
    }
    int next=closest<67.f*67.f?place:SKY_SEA;
    bool near=closest<18*18;
    if(next!=m->place || (near && !m->hint))m->alert=0;
    m->place=next;
    m->hint=near?(sky_landable(&g->visited,place)?1:2):0;
    if(!c.action)return;
    if(m->hint!=1) {m->alert=1.8f;g->sfx=SFX_WRONG;return;}
    if(place<AREAS) {excursion_end(a,g,place);return;}
    m->powered=false;m->blend=0;
    m->kind=place==SKY_ORCHARD?RIDE_COVE:RIDE_GLADE;
    g->ride=g->bank=g->gait=g->stride=g->phase=g->speed=0;
    g->still_time=g->long_idle_mix=0;
    g->spin=(Spin){0};
    m->portrait=m->tilt=0;
    m->hint=0;m->dx=0;m->dz=2.4f;m->clock=m->look=m->alert=m->bank=m->velocity=m->vertical=0;
    m->y=SKY_FLOOR+1;m->pitch=0;
    g->dir=3.14159265f;
    g->sfx=SFX_SURF_LAND;
}
static void swim_reef(Adventure *a,Game *g,Controls c,float dt) {
    Mount *m=&g->mount;
    float r=dt*m->velocity;
    float old_x=m->x,old_z=m->z;
    if(deep_step(g,m,r))return;
    float gap=deep_edge(m->place,m->x,m->z)+.79f;
    float roof=-.38f-2.64f*ride_ease(gap*.40f);
    // Keep flippers above the rolling seabed even when pitched down.
    float clearance=m->tow?1.40f:m->species==BD_GYARADOS || m->species==BD_WAILORD?3.41f:
                    m->species==BD_LAPRAS || m->species==BD_LAPRAS_PARTNER?2.90f:2.46f;
    float floor=reef_clearance(m->place,m->x,m->z)+clearance;
    m->y+=m->vertical*dt;
    if(m->y<floor) {m->y=floor;m->vertical=fmaxf(0,m->vertical);}
    if(m->y>roof) {m->y=roof;m->vertical=fminf(0,m->vertical);}
    m->hint=gap<0;
    if(!m->hint && c.rise && m->y>-3.24f)m->alert=.7f;
    if(m->hint && m->y>(m->tow?-.88f:-1.63f) && m->clock>.75f) {
        excursion_end(a,g,AREAS);return;
    }
    if(deep_interact(a,g,c.action))return;
    // Swimming a whole cell counts as a step. Kelp is the submerged
    // encounter zone. Cruise above the fronds to avoid a battle.
    m->shallows+=hypotf(m->x-old_x,m->z-old_z);
    if(m->shallows>=4) {
        m->shallows-=4;
        if(!counted_step(a,g))return;
        if(m->y<-7 && deep_at(m->place,m->x,m->z)=='g')
            adventure_wild(a,g);
    }
}
static void excursion_update(Adventure *a,Game *g,Controls c,float dt) {
    Mount *m=&g->mount;
    g->time+=dt;
    if(m->kind==RIDE_DIVE && m->dive_action) {
        m->clock+=dt;
        deep_strike(a,g,c,dt);
        return;
    }
    if(m->returning) {
        if(c.action)excursion_end(a,g,-1);
        else if(c.cancel || c.start) {m->returning=false;g->sfx=SFX_READ_TEXT_2;}
        return;
    }
    if(c.start) {m->returning=true;g->sfx=SFX_MENU;return;}
    m->clock+=dt;m->alert=fmaxf(0,m->alert-dt);
    if(in_hideaway(m)) {walk_hideaway(a,g,c,dt);return;}
    bool air=m->kind==RIDE_FLY;
    float turn=stick_travel(c.right,c.digital);
    float push=stick_travel(c.up,c.digital);
    float climb=(int)c.rise-(int)c.descend;
    float forward=air?(c.fast?43.f:24.f):(c.fast?9.f:5.2f)*m->pace;
    if(air && m->mega) {
        // Charge on a deliberate forward boost. A short feather of B or a
        // hovering turn should not thrash the model cache or play the cue.
        bool accelerate=c.fast && push>.42f;
        m->blend=accelerate?fminf(1,m->blend+dt*2.6f):fmaxf(0,m->blend-dt*2.15f);
        if(!m->powered && m->blend>=.55f) {
            m->powered=true;
            g->sfx=SFX_MEGA_TRANSFORMATION;
        } else if(m->powered && m->blend<.20f)m->powered=false;
        if(accelerate && m->powered)forward+=39.f*ride_ease((m->blend-.55f)/.45f);
    }
    float speed=push*forward*(push<0?.49f:1);
    float v=air?climb*10:climb*5.4f;
    // Prompt braking keeps small landing circles approachable at full speed.
    float smooth=fminf(1,dt*(air?(m->velocity>speed && m->velocity>43.f?8:4):3.15f));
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
