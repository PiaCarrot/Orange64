// Native photo fixture. Use the field move dispatch and rendering paths.
// No save chip, HUD, battle stand-ins or changes to the shipping cartridge.
#include "../src/scene.h"
#include "../src/adventure.c"
#include "ride_roster.h"

extern float ride_lens;
static Game g;
static Adventure a;
enum { VIEWS=3 };

static void location(int trip) {
    int area=trip==0?VALENCIA:trip==1?ROUTE52:ROUTE55;
    field_arrive(&g,area);
    island_flags(&a,&g);
    g.sailing=trip!=0;
    if(trip==1) {
        g.x=123.5f;g.z=144.5f;
        g.hidden=g.peer_hidden=UINT64_MAX;
        assert(field_open_water(&g,g.x,g.z));
    } else if(trip==2) {
        g.x=shore_x(area,20);g.z=shore_z(area,27);
        assert(dive_water(&g));
    }
    g.dir=g.facing=3.14159265f;
    g.nearby=-1;g.dialog=-1;g.title_time=0;
    g.clock.source=13*3600;
    g.ride=.82f;
    g.roaming=false;
    g.yaw=2.12f;g.distance=6;g.tilt=.16f;
    if(trip==1)while(!scene_prime(&g)){}
}

static unsigned prepare(int trip,int species) {
    PartyMon *p=party_at(&a.party,0);
    assert(p);
    unsigned flags=catalog[species].via;
    if(!flags)return 0;
    ride_member(&a.bag,p,species,moves[trip]);
    // Flight boosts preserve the points of contact on the base species.
    bool powered=trip==0 && species>=BD_FIRST_MEGA_POKEMON;
    if(powered) {
        bool loaded=party_generate(p,bd_parent_species(species),55,368223);
        assert(loaded);
    }
    a.pack.mon=0;
    if(trip==1)start_surf(&a,&g,0,false);
    else launch_command(&a,&g,trip?PACK_DIVE:PACK_FLY);
    Mount *m=&g.mount;
    assert(m->kind==(trip==0?RIDE_FLY:trip==1?RIDE_SURF:RIDE_DIVE));
    if(powered) {
        m->mega=species;m->powered=true;m->blend=1;
    }
    return flags;
}

static void pose(int trip,int view) {
    Mount *m=&g.mount;
    const float time[]={1.13f,1.46f,1.71f};
    const float look[]={2.20f,-1.49f,2.73f};
    // Partner records can use the regular mesh. Show a different beat.
    bool partner=m->species>=BD_DRATINI_PARTNER && m->species<=BD_DRAGONITE_PARTNER;
    g.time=m->clock=time[view]+(partner?.23f:0);
    if(m->species==BD_GOLBAT && view==1)g.time=m->clock=1.83f;
    unsigned s=m->species;
    // Photograph wide wings on the downstroke so Orange stays visible.
    bool downstroke=!trip && view==0 && (s==BD_CHARIZARD || s==BD_ZAPDOS || s==BD_TOGEKISS);
    if(downstroke)g.time=m->clock=.76f;
    g.speed=4;g.stride=g.time*4;g.bank=view==1?.16f:0;
    m->look=look[view]+(partner?.137f:0);
    bool long_body=s==BD_GYARADOS || s==BD_WAILORD || s==BD_LAPRAS ||
                   s==BD_LAPRAS_PARTNER || s==BD_DRAGONITE || s==BD_DRAGONITE_PARTNER;
    ride_lens=1;
    if(!trip) {
        // Keep the third view at the ordinary field FOV.
        if(view!=2)ride_lens=s==BD_LUGIA || s==BD_HO_OH || s==BD_GOLBAT ||
                            s==BD_XATU || s==BD_ALTARIA || s==BD_FLYGON ||
                            s==BD_ZAPDOS_GALAR || m->rig==MOUNT_BALLOON?.96f:
                            m->rig==MOUNT_CARRY?.72f:m->rig==MOUNT_GLIDER?.96f:.80f;
        if(s==BD_GOLBAT && view==1)ride_lens=1.26f;
        m->y=SKY_FLOOR+6;
        m->velocity=m->powered?67:20;
        m->pitch=.025f;m->tilt=.11f;
        if(downstroke){m->tilt=.19f;m->look=2.36f;}
        if(s==BD_HONCHKROW) {
            m->look=view==0?-2.68f:view==1?2.30f:.10f;
            g.time=m->clock=view==0?.22f:view==1?.54f:1.15f;
        } else if(s==BD_ARTICUNO_GALAR) {
            // Leave space for the ribbon tail as it curls toward the lens.
            if(view!=2)ride_lens=1.01f;
            m->look=view==0?2.11f:view==1?.17f:-2.50f;
            g.time=m->clock=view==0?.903f:view==1?.215f:1.31f;
        } else if(s==BD_MOLTRES_GALAR) {
            if(view!=2)ride_lens=.90f;
            m->look=view==0?2.39f:view==1?-.75f:-2.94f;
            g.time=m->clock=view==0?1.09f:view==1?.68f:1.408f;
        }
    } else if(trip==1) {
        if(view!=2)ride_lens=m->tow?.51f:long_body || s==BD_LUGIA?.98f:.77f;
        g.yaw=m->look;
        g.distance=m->tow?4.33f:5.42f;
        g.tilt=view==2?.42f:(m->tow?.227f:.153f);
        if((s==BD_SLOWPOKE || s==BD_SLOWPOKE_GALAR) && view!=2) {
            ride_lens=.70f;
            g.yaw=view?-1.40f:2.21f;
            g.tilt=view?.065f:.18f;
        } else if(s==BD_FURRET || s==BD_MANTYKE) {
            g.distance=4.78f;
            g.yaw=view==0?1.88f:view==1?-2.17f:2.73f;
            g.tilt=view==1?.37f:.43f;
        } else if(s==BD_MEW && view!=2) {
            g.yaw=view?-1.57f:1.84f;g.tilt=view?.255f:.405f;
            ride_lens=.425f;
        } else if(s==BD_CLAWITZER && view!=2) {
            // Put the large claw on the far side in the first photo.
            g.yaw=view?2.52f:-2.15f;g.tilt=.25f;
            ride_lens=view?1.06f:1.04f;
        }
    } else {
        m->y=-5.8f;m->pitch=.03f;m->tilt=.12f;
        m->portrait=view==1?.04f:.29f;
        if(view!=2)ride_lens=(m->tow?.69f:long_body || s==BD_MILOTIC || s==BD_WALREIN?.91f:.75f)*(view==1?.93f:1);
        m->heading=3.67f;
        if(s==BD_CLAWITZER && view!=2) {
            m->look=view?2.1f:-2.07f;m->portrait=.01f;ride_lens=.902f;
        } else if(!view && (s==BD_MANTYKE || s==BD_SEAKING || s==BD_DRAGALGE ||
                            s==BD_OMANYTE || s==BD_OMASTAR)) {
            m->look=1.51f;m->portrait=.145f;m->tilt=.18f;
        } else if(s==BD_POLIWHIRL && !view) {
            m->look=-2.24f;m->portrait=.052f;m->tilt=.277f;
        }
    }
}

// Mark a separate video frame. Every saved image is the full, clean VI frame.
static void slate(int trip,int species,int view,unsigned flags) {
    surface_t *f=display_get();
    uint16_t *px=f->buffer;
    unsigned words[]={0x5ad,trip,species,view,flags,g.mount.rig+(g.mount.tow?8:0)};
    for(int k=0;k<6;k++)for(int i=0;i<12;i++)
        for(int j=0;j<4;j++)px[12+48*k+4*i+j]=words[k]&(1u<<i)?0xffff:1;
    display_show(f);
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    start_game(&g);
    adventure_init(&a,&g,8);adventure_quick(&a,&g);
    a.mode=PLAY_FIELD;a.female=true;
    for(int i=0;i<TRIPS;i++) {
        int item=bag_field_disc(moves[i]);
        bool ready=bag_quantity(&a.bag,item) || bag_add(&a.bag,item,1);
        assert(ready);
    }
    scene_init();hud_init();kernel_init();
    for(int trip=0;trip<TRIPS;trip++) {
        ride_roster(&a.bag,moves[trip]);
        location(trip);
        for(int id=1;id<=BD_NUM_POKEMON;id++) {
            unsigned flags=prepare(trip,id);
            if(!flags)continue;
            for(int view=0;view<VIEWS;view++) {
                pose(trip,view);
                slate(trip,id,view,flags);
                surface_t *f=display_get();
                if(trip==1)scene_draw(&g,f);
                else scene_excursion(&g,f);
                display_show(f);
            }
        }
    }
    for(;;)slate(TRIPS,0,0,0);
}
