#include "airways.h"

typedef struct {
    float height,seat,forward,draft;
} Saddle;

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
        float h=fminf(1.89f,.65f+.096f*duel_stature(m->species));
        float deck=m->species==BD_SEEL || m->species==BD_SLOWPOKE?.35f:.46f;
        float reach=m->species==BD_SQUIRTLE?.31f:m->species==BD_STARMIE?.14f:
                    m->species==BD_VAPOREON?.016f:.26f;
        return (Saddle){h,h*deck,-h*reach-.421f,h*deck};
    }
    switch(m->species) {
    case BD_LAPRAS:case BD_LAPRAS_PARTNER:return (Saddle){4.30f,2.502f,-.017f,1.10f};
    case BD_GYARADOS:return (Saddle){4.18f,2.96f,-.28f,.96f};
    case BD_BLASTOISE:return (Saddle){2.68f,2.11f,-.53f,1.09f};
    case BD_WAILORD:return (Saddle){3.7f,2.96f,.31f,2.18f};
    case BD_WAILMER:return (Saddle){2.31f,2.15f,0,1.21f};
    case BD_MANTYKE:case BD_MANTINE:return (Saddle){1.95f,1.52f,-.11f,.63f};
    case BD_SHARPEDO:return (Saddle){2.23f,1.22f,-.18f,.69f};
    case BD_SLOWBRO:case BD_SLOWBRO_GALAR:case BD_SNORLAX:case BD_RHYDON:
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
    float seconds=m->species==BD_WINGULL?.89f+.45f*wave_sin(clock_s*2.81f):m->clock+speed;
    monsters_bank_rider((m->kind==RIDE_FLY?-.43f:-.2f)*game->bank,
                        m->kind==RIDE_SURF?-.03f*game->ride:m->pitch,s.seat,s.forward);
    if(m->kind==RIDE_FLY) {
        monsters_flight(speed);
        seconds=m->clock;
    } else if(m->rig==MOUNT_COINS) {
        monsters_coin_wind(game->ride);
        seconds=m->clock;
    }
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
    Pt feet=P(*x,-s.draft+rise-(1-k)*(s.height-s.draft),*z);
    if(m->launch) {
        feet.x+=m->dx*(1-m->blend);
        feet.z+=m->dz*(1-m->blend);
    }
    Pt seat=ride_seat(feet,s,dir);
    if(m->rig==MOUNT_TANDEM || m->rig==MOUNT_COINS) {
        feet.y=.112f+.45f*rise-.52f*(1-k);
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
    if(m->tow) {
        float t=clock_s*(4.7f+game->ride*6.1f);
        float side=.145f*wave_sin(t);
        ripple(*x-1.05f*sinf(dir)+side*cosf(dir),*z-1.05f*cosf(dir)-side*sinf(dir),
               .19f+.12f*game->ride,.038f,0xe1faff,0x61);
    }
    ripple(feet.x,feet.z,rim,.102f,0xc4f7ff,0x55);
    ripple(feet.x,feet.z,rim+.21f,.047f,0xe4f9ff,0x7a);
    if(game->speed>1) {
        ax=feet.x;az=feet.z;ay=.058f;ac=cosf(dir);as=sinf(dir);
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
    // orange rails, two trucks and four pale wheel hubs.
    BoardTilt t=board_tilt(game);
    ax=x;az=z;ay=y;ac=cosf(dir);as=sinf(dir);
    const float slices[]={-.83f,-.61f,.62f,.84f};
    for(int i=0;i<3;i++) {
        float a=slices[i],b=slices[i+1],l=i?0:.118f,r=i==2?.15f:0;
        float w=i?.249f:.164f,v=i==2?.164f:.249f;
        quad(deck(t,-w,l,a),deck(t,w,l,a),deck(t,v,r,b),deck(t,-v,r,b),0x323341);
        for(int s=-1;s<=1;s+=2)
            gradient(deck(t,s*w,l,a),deck(t,s*v,r,b),deck(t,s*v,r-.067f,b),
                     deck(t,s*w,l-.067f,a),0xffcb45,0xd34921);
    }
    for(int i=-1;i<=1;i+=2) {
        float end=i*.51f;
        quad(deck(t,-.221f,.012f,end-.03f),deck(t,.221f,.012f,end-.03f),
             deck(t,.221f,.012f,end+.03f),deck(t,-.221f,.012f,end+.03f),0xff7427);
        for(int j=-1;j<=1;j+=2) {
            float u=j*.20f;
            for(int k=0;k<8;k+=2) {
                int b=(k+2)&7;
                float h=-.118f+.097f*dz[k],l=-.118f+.097f*dz[b];
                float a=end+.115f*dx[k],v=end+.115f*dx[b];
                quad(deck(t,u-j*.086f,h,a),deck(t,u,h,a),deck(t,u,l,v),
                     deck(t,u-j*.086f,l,v),0x34304a);
                tri(deck(t,u,-.118f,end),deck(t,u,h,a),deck(t,u,l,v),k?0xffdb87:0xff9435);
            }
        }
    }
}
