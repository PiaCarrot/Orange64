#include "airways.h"

static int riding_style(int kind,unsigned id) {
    bool partner=id==BD_PIKACHU || id==BD_PIKACHU_PARTNER || id==BD_EEVEE_PARTNER;
    if(kind==RIDE_SURF) {
        if(partner)return MOUNT_TANDEM;
        if(id==BD_GHOLDENGO)return MOUNT_COINS;
    } else if(kind==RIDE_FLY) {
        if(partner)return MOUNT_BALLOON;
        switch(id) {
        case BD_PIDGEY:case BD_SPEAROW:case BD_HOOTHOOT:case BD_CHATOT:case BD_PIKIPEK:
        case BD_SWABLU:case BD_TOGETIC:case BD_MURKROW:case BD_MEW:case BD_FLAPPLE:
        case BD_ZUBAT:return MOUNT_CARRY;
        case BD_WINGULL:case BD_TRUMBEAK:case BD_TOUCANNON:case BD_DELIBIRD:
        case BD_VIBRAVA:case BD_XATU:case BD_NOCTOWL:case BD_HONCHKROW:
        case BD_PELIPPER:case BD_CROBAT:case BD_GOLBAT:return MOUNT_GLIDER;
        }
    }
    return MOUNT_BACK;
}

// Field move commands keep only a party slot while their message is up.
// The render state is rebuilt from that slot, never from the lead sprite.
static Mount rider(const Adventure *a,int slot,int kind) {
    const PartyMon *m=party_peek(&a->party,slot);
    unsigned id=party_species(m);
    // Long necks and tails can dominate a Pokédex entry. A narrow
    // serpent still gives Orange a tow, even at four metres long.
    bool narrow=id==BD_DRATINI || id==BD_DRATINI_PARTNER || id==BD_DRAGONAIR ||
                id==BD_DRAGONAIR_PARTNER || id==BD_FURRET || id==BD_KINGDRA ||
                id==BD_SEAKING || id==BD_DHELMISE || id==BD_KABUTOPS || id==BD_DRAGALGE;
    float pace=fminf(1.48f,1.f+bd_species(id)->spe*.0037f);
    int rig=riding_style(kind,id);
    bool tow=rig==MOUNT_BACK && kind!=RIDE_FLY && (narrow || duel_stature(id)<=12);
    return (Mount){.kind=kind,.slot=slot,.species=id,.shiny=party_shiny(m),
                   .tow=tow,.rig=rig,.pace=pace};
}

static bool ride_ready(const Adventure *a,int slot,int move) {
    return bag_ride_user(&a->bag,party_peek(&a->party,slot),move);
}
static int diver(const Adventure *a,const Game *g) {
    if(!a->quick || !bag_quantity(&a->bag,BAG_HM_DIVE))return -1;
    if(g->mount.kind==RIDE_SURF && ride_ready(a,g->mount.slot,BD_DIVE))return g->mount.slot;
    return bag_field_user(&a->bag,&a->party,BD_DIVE);
}
static void ride_request(Adventure *a,Game *g,int action,int slot) {
    Pack *p=&a->pack;
    int move=action==PACK_FLY?BD_FLY:action==PACK_DIVE?BD_DIVE:BD_SURF;
    const char *why=NULL;
    float u,v;
    if(a->mode!=PLAY_FIELD || g->area==ALTERING_CAVE || g->hop || g->climb || g->dialog>=0 ||
       !ride_ready(a,slot,move) || (move!=BD_SURF && !a->quick))why="Can't use that here.";
    else if(a->partner_event && move!=BD_SURF)why="Stay with your partner.";
    else if(move==BD_SURF && !surf_destination(g,&u,&v))why="Face the water at the shore.";
    else if(move==BD_DIVE && (!g->sailing || !field_open_water(g,g->x,g->z)))
        why="Use Dive out on deep water.";
    if(why) {
        if(p->screen)p->notice=why;
        else a->notice=why;
        p->field_action=PACK_NO_FIELD;
        return;
    }
    p->mon=slot;p->screen=PACK_CLOSED;p->field_action=action;
    g->map=false;g->title_time=g->speed=g->stride=0;g->mount.hint=0;
    g->spin=(Spin){0};g->nearby=-1;g->sfx=SFX_READ_TEXT_2;
    char name[PARTY_NAME_SIZE];
    party_name(party_peek(&a->party,slot),name);
    snprintf(a->report,sizeof(a->report),"%s used %s!",name,bd_move(move)->name);
    a->notice=a->report;
}
static void start_surf(Adventure *a,Game *g,int slot,bool jump) {
    float x=g->x,z=g->z;
    if(jump && !surf_destination(g,&x,&z))return;
    Mount m=rider(a,slot,RIDE_SURF);
    m.dx=x-g->x;m.dz=z-g->z;m.launch=jump;
    if(jump) {
        g->dir=g->facing;
        g->sfx=SFX_SURF_JUMP;
    } else g->sfx=SFX_SURF_LAND;
    g->sailing=true;g->mount=m;
}
static void start_dive(Game *g,Mount *m) {
    // One opening always leads back to the exact point of entry. The
    // alternatives exist only above reachable water in the same district.
    m->y=-4.25f;m->pitch=-.28f;
    m->openings=1;
    for(int i=0;i<16 && m->openings<OPENINGS;i++) {
        float a=g->facing+(i%2?-1:1)*((i+1)/2)*.39269908f;
        float x=sinf(a)*21,z=cosf(a)*21;
        if(m->openings==2 && reef_dist2(x,z,m->opening[1])<21*21)continue;
        bool clear=true;
        for(int j=1;j<=21;j++)
            if(!field_open_water(g,g->x+x*(j/21.f),g->z+z*(j/21.f))) {clear=false;break;}
        if(clear)m->opening[m->openings++]=(Opening){x,z};
    }
    g->sfx=SFX_BUBBLEBEAM;
}
static void launch_command(Adventure *a,Game *g,int action) {
    int slot=a->pack.mon;
    a->pack.field_action=PACK_NO_FIELD;
    if(action==PACK_SURF) {start_surf(a,g,slot,true);return;}
    bool air=action==PACK_FLY;
    Mount m=rider(a,slot,air?RIDE_FLY:RIDE_DIVE);
    m.heading=g->facing;m.place=g->area;
    if(air) {
        Opening fix=sky_offset(g->area);
        m.x=g->x+fix.x;m.z=g->z+fix.z;m.y=SKY_FLOOR+2;
        m.heading=3.14159265f; // First view looks north along the islands.
        m.fruit=(uint8_t)(a->islands.flags>>30);
        g->sfx=SFX_RAZOR_WIND;
    } else start_dive(g,&m);
    g->mount=m;g->roaming=false;g->cry=m.species;
}
// Keep the final position chosen by collision. The partner sinks back
// towards the water while Orange hops onto the same spot she can stand on.
static void dock_surf(Game *g) {
    Mount *m=&g->mount;
    m->landing=m->launch=true;
    m->hint=0;
    m->dx=-.55f*sinf(g->facing);
    m->dz=-.55f*cosf(g->facing);
    g->speed=g->stride=0;
    g->sfx=SFX_SURF_JUMP;
}
static bool surf_launch(Game *g,float dt) {
    Mount *m=&g->mount;
    if(!m->launch)return false;
    g->time+=dt;m->clock+=dt;
    if(m->landing) {
        m->blend=fmaxf(0,m->blend-dt/.34f);
        g->ride*=fmaxf(0,1-9*dt);
        g->bank*=fmaxf(0,1-12*dt);
        if(m->blend==0) {
            *m=(Mount){0};
            bool water=tile(g->x,g->z)==',';
            g->sound=water?SPLASH:STEP;
            if(water)g->wake[g->wake_count++%WAKE_COUNT]=(Wake){g->x,g->z,g->time,g->dir,false};
        }
        return true;
    }
    float u=ride_ease(m->clock/.47f);
    g->x+=m->dx*(u-m->blend);g->z+=m->dz*(u-m->blend);
    m->blend=u;
    if(u>=1) {
        m->launch=false;
        g->sound=SPLASH;g->sfx=SFX_SURF_LAND;
        g->wake[g->wake_count++%WAKE_COUNT]=(Wake){g->x,g->z,g->time,g->dir,false};
    }
    return true;
}

// The story shoreline uses A. Practice can ride straight out as well.
// Older field saves without a compatible partner can still reach land.
static void ride_field(Adventure *a,Game *g,float dt) {
    Mount *m=&g->mount;
    m->hint=0;
    if(!g->sailing) {
        if(m->kind==RIDE_SURF)*m=(Mount){0};
        if(g->nearby<0 && !g->hop && g->dialog<0 && !g->map && bag_quantity(&a->bag,BAG_HM_SURF)) {
            float u,v;
            if(surf_destination(g,&u,&v) && bag_field_user(&a->bag,&a->party,BD_SURF)>=0)
                m->hint=PACK_SURF;
        }
        return;
    }
    if(m->kind==RIDE_BOARD)*m=(Mount){0};
    if(m->kind==RIDE_SURF) {
        const PartyMon *p=party_peek(&a->party,m->slot);
        if(!p || party_is_egg(p) || party_species(p)!=m->species || party_shiny(p)!=m->shiny)
            *m=(Mount){0};
    }
    if(!m->kind && bag_quantity(&a->bag,BAG_HM_SURF)) {
        int slot=bag_field_user(&a->bag,&a->party,BD_SURF);
        if(slot>=0)start_surf(a,g,slot,false);
    }
    if(m->kind==RIDE_SURF) {
        m->clock+=dt;m->blend=fminf(1,m->blend+dt*3.5f);
    }
    if(g->nearby<0 && g->dialog<0 && !g->map && diver(a,g)>=0 && field_open_water(g,g->x,g->z))
        m->hint=PACK_DIVE;
}
static bool ride_input(Adventure *a,Game *g,Controls c) {
    if(g->map || g->hop || g->dialog>=0 || g->clock.editing)return false;
    if(g->mount.kind==RIDE_BOARD && c.cancel && !c.up && !c.right) {
        g->mount=(Mount){0};g->sfx=SFX_JUMP_OVER_LEDGE;return true;
    }
    if(!c.action || g->nearby>=0 || !g->mount.hint)return false;
    int slot=g->mount.hint==PACK_DIVE?diver(a,g):bag_field_user(&a->bag,&a->party,BD_SURF);
    if(slot<0)return false;
    ride_request(a,g,g->mount.hint,slot);
    return true;
}
static void use_skateboard(Adventure *a,Game *g) {
    if(a->mode!=PLAY_FIELD || g->sailing || g->area==ALTERING_CAVE || g->hop || g->grove>.03f) {
        a->pack.notice="Find a dry path outdoors.";return;
    }
    a->pack.screen=PACK_CLOSED;g->map=false;
    bool on=g->mount.kind!=RIDE_BOARD;
    g->mount=(Mount){.kind=on?RIDE_BOARD:RIDE_NONE};
    g->speed=g->stride=g->long_idle_mix=0;g->spin=(Spin){0};
    g->sfx=SFX_JUMP_OVER_LEDGE;
}

#include "expeditions.inc"
