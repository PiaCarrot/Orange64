#include "airways.h"

typedef struct {
    float height,seat,forward,draft;
} Saddle;

// Keep Orange on the moving back of a swimmer. The oscillation is
// measured at the saddle in the cartridge's 30 Hz rig. Let a quarter
// of the stroke lift Orange instead of letting a low stroke submerge her.
static Saddle swimming_back(const Mount *m,Saddle s,float period,float amplitude,float phase) {
    float lift=amplitude*wave_sin(m->clock*(188.495559f/period)+phase);
    s.seat+=lift;
    s.draft+=.75f*lift;
    return s;
}

// The height includes the head, ears and wings. The contact point is
// measured from the feet, not a fraction of the species' Pokédex height.
static Saddle saddle(const Mount *m) {
    if(m->kind==RIDE_FLY) {
        if(m->rig==MOUNT_BALLOON)return (Saddle){m->species==BD_EEVEE_PARTNER?.96f:1.08f,0,0,0};
        if(m->rig==MOUNT_GLIDER) {
            if(m->species==BD_WINGULL)return (Saddle){1.46f,-.146f,-.30f,0};
            float h=fminf(2.6f,1.42f+.064f*duel_stature(m->species));
            return (Saddle){h,.16f*h,-.04f*h,0};
        }
        if(m->rig==MOUNT_CARRY) {
            float h=fminf(1.5f,1.08f+.066f*duel_stature(m->species));
            return (Saddle){h,.26f*h,-.04f*h,0};
        }
        switch(m->species) {
        case BD_ARTICUNO_GALAR:return (Saddle){5.98f,1.59f,-.26f,0};
        case BD_MOLTRES_GALAR:return (Saddle){5.78f,1.59f,-.26f,0};
        case BD_CHARIZARD:return (Saddle){3.61f,1.76f,-.24f,0};
        case BD_DRAGONITE:case BD_DRAGONITE_PARTNER:return (Saddle){3.47f,2.08f,-.42f,0};
        case BD_PIDGEOT:return (Saddle){4.10f,1.78f,-.25f,0};
        case BD_PIDGEOTTO:return (Saddle){3.65f,1.59f,-.25f,0};
        case BD_FEAROW:return (Saddle){3.42f,1.80f,-.18f,0};
        case BD_DODUO:return (Saddle){2.95f,1.77f,-.26f,0};
        case BD_DODRIO:return (Saddle){3.50f,1.52f,-.26f,0};
        case BD_LUGIA:case BD_HO_OH:return (Saddle){4.57f,2.08f,-.43f,0};
        default:return (Saddle){3.32f,1.59f,-.26f,0};
        }
    }
    if(m->rig==MOUNT_TANDEM)return (Saddle){m->species==BD_EEVEE_PARTNER?.87f:.99f,0,0,-.13f};
    if(m->rig==MOUNT_COINS)return (Saddle){2.06f,0,0,-.14f};
    if(m->tow) {
        // Height is normalized over the whole animation. A long antenna
        // or a raised tail can leave most of the swimmer below a generic
        // waterline. Use the body for buoyancy and keep the wrists near
        // the surface as the body rises.
        float h=fminf(1.89f,.85f+.084f*duel_stature(m->species));
        float deck=.35f,reach=.25f;
        switch(m->species) {
        case BD_STUNFISK:deck=.081f;reach=.46f;break;
        case BD_STUNFISK_GALAR:deck=.135f;reach=.46f;break;
        case BD_SLOWPOKE_GALAR:deck=.142f;reach=.39f;break;
        case BD_RAICHU:h=1.77f;deck=.154f;reach=.12f;break;
        case BD_PICHU:case BD_MUNCHLAX:case BD_PELIPPER:deck=.18f;reach=.12f;break;
        case BD_SEEL:h=1.45f;deck=.25f;reach=.47f;break;
        case BD_SLOWPOKE:h=1.38f;deck=.235f;reach=.56f;break;
        // A raised tail or a broad fin must clear Orange's face even
        // when the animation turns toward her. Keep the submerged grip.
        case BD_FURRET:h=1.33f;deck=.30f;reach=.512f;break;
        case BD_MANTYKE:
            deck=.34f;reach=.57f;
            if(m->kind==RIDE_SURF){h=1.48f;reach=.65f;}
            break;
        case BD_MEW:
            if(m->kind==RIDE_SURF){h=1.15f;deck=.19f;reach=.21f;}
            break;
        case BD_GOLDEEN:case BD_HORSEA:case BD_SEADRA:deck=.28f;reach=.20f;break;
        case BD_SQUIRTLE:reach=.31f;break;
        case BD_STARMIE:reach=.14f;break;
        case BD_VAPOREON:deck=.20f;reach=.016f;break;
        case BD_KRABBY:case BD_LICKITUNG:case BD_OMANYTE:case BD_OMASTAR:
        case BD_TOXAPEX:case BD_PINCURCHIN:case BD_WEAVILE:case BD_SNEASEL:
        case BD_MARILL:case BD_AZUMARILL:case BD_CLAUNCHER:
            deck=.236f;break;
        }
        return (Saddle){h,h*deck,-h*reach-.403f,h*deck};
    }
    switch(m->species) {
    case BD_LAPRAS:case BD_LAPRAS_PARTNER:return (Saddle){4.30f,2.502f,-.017f,1.10f};
    case BD_LATIAS:case BD_LATIOS:return (Saddle){2.81f,1.58f,-.28f,.73f};
    case BD_GYARADOS:return (Saddle){4.18f,2.96f,-.28f,.96f};
    case BD_BLASTOISE:return (Saddle){2.84f,2.177f,-.098f,1.075f};
    case BD_SLOWPOKE:return (Saddle){1.59f,1.04f,-0.1f,0.399f};
    case BD_SLOWPOKE_GALAR:return (Saddle){2.19f,0.965f,-0.145f,0.324f};
    case BD_WAILORD:return swimming_back(m,(Saddle){3.7f,2.68f,.31f,1.91f},99,-.28f,.04f);
    // The back of each low swimmer sits well below the top of the
    // posed mesh. Match the seat to the torso, clear of the tail fin.
    case BD_MILOTIC:return (Saddle){3.4f,1.08f,-.75f,.53f};
    case BD_DEWGONG:return swimming_back(m,(Saddle){2.75f,1.26f,.0f,.86f},60,.41f,-1.32f);
    case BD_CLAWITZER:return (Saddle){2.63f,1.13f,-.23f,.76f};
    case BD_TAUROS_BLAZE:case BD_TAUROS_AQUA:return (Saddle){2.88f,1.17f,-.36f,.69f};
    case BD_WALREIN:return (Saddle){2.95f,1.56f,-.25f,.93f};
    case BD_CLODSIRE:return (Saddle){2.65f,1.55f,-.32f,.76f};
    case BD_LUGIA:return (Saddle){3.86f,1.72f,-.07f,.91f};
    case BD_WAILMER:return swimming_back(m,(Saddle){2.31f,2.03f,0,1.14f},59,.25f,.13f);
    case BD_MANTINE:return swimming_back(m,(Saddle){3.23f,2.19f,0,1.56f},79,.38f,-1.53f);
    case BD_SHARPEDO:return (Saddle){2.64f,1.58f,-.33f,.97f};
    case BD_SLOWBRO_GALAR:return (Saddle){2.74f,1.92f,-.25f,1.04f};
    case BD_SLOWBRO:case BD_SNORLAX:case BD_RHYDON:
        return (Saddle){2.86f,2.08f,-.53f,1.20f};
    case BD_PIDGEOT:case BD_PIDGEOTTO:case BD_FEAROW:return (Saddle){3.19f,1.45f,-.26f,0};
    case BD_CHARIZARD:return (Saddle){3.61f,2.05f,-.57f,1.06f};
    case BD_DRAGONITE:case BD_DRAGONITE_PARTNER:return (Saddle){3.47f,2.54f,-.68f,1.3f};
    case BD_PELIPPER:return (Saddle){2.42f,1.7f,-.41f,0};
    case BD_WINGULL:return (Saddle){1.46f,.19f,0,.04f};
    default:return (Saddle){2.21f,1.52f,-.37f,.92f};
    }
}
static Pt ride_seat(Pt feet,Saddle s,float dir) {
    return P(feet.x+sinf(dir)*s.forward,feet.y+s.seat,feet.z+cosf(dir)*s.forward);
}
static void render_partner(const Mount *m,Pt feet,Saddle s,float dir,float speed) {
    // Speed controls the flight pose. Adding it to the time would
    // scrub the underwater stroke backwards every time the player brakes.
    float seconds=m->species==BD_WINGULL?.89f+.45f*wave_sin(clock_s*2.81f):m->clock;
    float roll=(m->kind==RIDE_FLY?-.43f:-.2f)*game->bank;
    float pitch=m->kind==RIDE_SURF?surf_pitch(game):m->pitch;
    if(m->species==BD_MILOTIC) {
        // The center of the coil is empty. Bring the rising part of the
        // back under the rider, rotating the offset with the same bank.
        float across=.93f*cosf(roll),rise=.93f*sinf(roll);
        feet.x+=across*cosf(dir)+rise*sinf(pitch)*sinf(dir);
        feet.z+=-across*sinf(dir)+rise*sinf(pitch)*cosf(dir);
        feet.y+=rise*cosf(pitch);
    }
    monsters_bank_rider(roll,pitch,s.seat,s.forward);
    if(m->kind==RIDE_FLY) {
        monsters_flight(speed);
        seconds=m->clock;
    } else if(m->rig==MOUNT_COINS) {
        monsters_coin_wind(game->ride);
        seconds=m->clock;
    }
    if((m->species==BD_BLASTOISE && !m->tow && (m->kind==RIDE_SURF || m->kind==RIDE_DIVE)) ||
       ((m->species==BD_SLOWPOKE || m->species==BD_SLOWPOKE_GALAR) && m->kind==RIDE_SURF))
        monster_swim(2,1);
    monster_draw(2,feet.x-origin_x,feet.y,feet.z-origin_z,dir,s.height,seconds);
}

static bool field_mount;
static Pt field_feet;
static Saddle field_saddle;

#include "tandem.inc"

static void water_rider(float *x,float *y,float *z,float dir) {
    const Mount *m=&game->mount;
    Saddle s=saddle(m);
    float k=ride_ease(m->blend),swell=wave_sin(clock_s*2.13f);
    float rise=.061f*swell+.032f*wave_sin(clock_s*4.43f);
    float water=crystal_level(*x,*z);
    if(game->climb)water+=cascade_lift();
    Pt feet=P(*x,water-s.draft+rise-(1-k)*(s.height-s.draft),*z);
    if(game->climb)feet.z+=cascade_offset();
    if(m->launch) {
        feet.x+=m->dx*(1-m->blend);
        feet.z+=m->dz*(1-m->blend);
    }
    Pt seat=ride_seat(feet,s,dir);
    if(game->climb && m->tow) {
        // A swimmer grips the partner's tail. Use the stream under
        // that grip point so a small partner never pulls her under.
        float delta=game->area==MILLSWEET?-sinf(surf_pitch(game))*s.forward:
                    crystal_level(seat.x,seat.z)-crystal_level(feet.x,feet.z);
        feet.y+=delta;seat.y+=delta;
    }
    if(m->rig==MOUNT_TANDEM || m->rig==MOUNT_COINS) {
        feet.y=water+.112f+.45f*rise-.52f*(1-k);
        seat=tandem_board(&feet,dir,m->rig==MOUNT_COINS);
        feet.y-=s.height*(1-k)*(1-k);
    }
    field_feet=feet;
    field_saddle=s;
    float arc=4*k*(1-k);
    *x+=k*(seat.x-*x);*z+=k*(seat.z-*z);
    *y+=(seat.y-*y)*k+arc*.93f;
    if(m->rig==MOUNT_TANDEM || m->rig==MOUNT_COINS)return;
    float rim=(m->tow?.39f:.82f)+.054f*swell;
    if(game->climb) {
        ax=feet.x;az=feet.z;ac=cosf(dir);as=sinf(dir);
        cascade_spray(rim);
        return;
    }
    if(m->tow) {
        float t=clock_s*(4.7f+game->ride*6.1f);
        float side=.145f*wave_sin(t);
        ripple(*x-1.05f*sinf(dir)+side*cosf(dir),*z-1.05f*cosf(dir)-side*sinf(dir),
               .19f+.12f*game->ride,.038f,0xe1faff,0x61);
    }
    ripple(feet.x,feet.z,rim,.102f,0xc4f7ff,0x55);
    ripple(feet.x,feet.z,rim+.21f,.047f,0xe4f9ff,0x7a);
    if(game->speed>1) {
        ax=feet.x;az=feet.z;ay=water+.058f;ac=cosf(dir);as=sinf(dir);
        for(int i=-1;i<=1;i+=2) {
            float edge=rim+game->ride*.27f;
            float foam=.17f+.07f*wave_sin(13*clock_s+i);
            gradient(local(i*.49f,0,.72f),local(i*.65f,foam,.38f),
                local(i*edge,0,-.79f),local(i*.53f,0,-.11f),0xf4ffff,0x63bbd7);
        }
    }
}

static void skateboard(float x,float y,float z,float dir) {
    // Reuse the surf deck transform with a concave grip, kicked tail,
    // painted rails, two trucks and four pale wheel hubs.
    static const Color paint[][4]={
        {0x323341,0xff7427,0xffcb45,0xf14622},
        {0x173f4d,0x13c1c4,0x98fbe2,0x027b98},
        {0x532339,0xed5b62,0xffba7a,0xcb2657},
        {0x374132,0xfdd323,0xfff5ae,0xe69117},
        {0x31204e,0x9166ee,0xeda2ff,0x693aba}
    };
    const Color *finish=paint[game->deck_style];
    BoardTilt t=board_tilt(game);
    bool flip=rail_transfer(game);
    bool underside=flip || on_rail(game);
    if(flip) {
        // Pop first, spin around the long axis, then catch the deck
        // before the trucks meet the far rail. Only the board rolls.
        float a=copysignf(6.2831853f,game->hop_x)*ease(1-game->hop,.075f,.91f);
        float c=cosf(a),s=sinf(a),cr=t.cr;
        t.cr=c*cr-s*t.sr;t.sr=s*cr+c*t.sr;
    }
    ax=x;az=z;ay=y;ac=cosf(dir);as=sinf(dir);
    const float slices[]={-.83f,-.61f,.62f,.84f};
    for(int i=0;i<3;i++) {
        float a=slices[i],b=slices[i+1],l=i?0:.118f,r=i==2?.15f:0;
        float w=i?.249f:.164f,v=i==2?.164f:.249f;
        quad(deck(t,-w,l,a),deck(t,w,l,a),deck(t,v,r,b),deck(t,-v,r,b),finish[0]);
        if(underside)quad(deck(t,-w,l-.067f,a),deck(t,-v,r-.067f,b),
                     deck(t,v,r-.067f,b),deck(t,w,l-.067f,a),i==1?finish[3]:finish[1]);
        for(int s=-1;s<=1;s+=2)
            gradient(deck(t,s*w,l,a),deck(t,s*v,r,b),deck(t,s*v,r-.067f,b),
                     deck(t,s*w,l-.067f,a),finish[2],finish[3]);
    }
    for(int i=-1;i<=1;i+=2) {
        float end=i*.51f;
        if(underside) {
            quad(deck(t,-.18f,-.113f,end-.048f),deck(t,-.18f,-.113f,end+.048f),
                 deck(t,.18f,-.113f,end+.048f),deck(t,.18f,-.113f,end-.048f),0xc5e4eb);
            tri(deck(t,-.24f,-.075f,i*.33f),deck(t,.24f,-.075f,i*.33f),
                deck(t,0,-.075f,i*.053f),finish[2]);
        }
        quad(deck(t,-.221f,.012f,end-.03f),deck(t,.221f,.012f,end-.03f),
             deck(t,.221f,.012f,end+.03f),deck(t,-.221f,.012f,end+.03f),finish[1]);
        for(int j=-1;j<=1;j+=2) {
            float u=j*.20f;
            for(int k=0;k<8;k+=2) {
                int b=(k+2)&7;
                float h=-.118f+.097f*dz[k],l=-.118f+.097f*dz[b];
                float a=end+.115f*dx[k],v=end+.115f*dx[b];
                quad(deck(t,u-j*.086f,h,a),deck(t,u,h,a),deck(t,u,l,v),
                     deck(t,u-j*.086f,l,v),0x34304a);
                tri(deck(t,u,-.118f,end),deck(t,u,h,a),deck(t,u,l,v),k?finish[2]:finish[1]);
            }
        }
    }
}
