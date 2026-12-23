#include "move_fx.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef __mips__
#include "overworld.h"
#include <libdragon.h>
#endif
#include "move_times.inc"

#define N(a) (sizeof(a)/sizeof((a)[0]))
enum { FX_RECORD_LIMIT=4096, FX_FORMAT=0x0300|FX_FRAME_BYTES };
_Static_assert(N(lengths)==BD_NUM_ATTACKS+1+N(first_turn),"Update the move bank");

static unsigned u16(const uint8_t *p) {return (p[0]<<8)|p[1];}
static unsigned u32(const uint8_t *p) {return (u16(p)<<16)|u16(p+2);}
static unsigned clamp_index(unsigned n,unsigned count) {return n<count?n:count-1;}

// Three bits per pair, padded at 42 entries so one cache line always
// contains the complete selector. No per-species list in main memory.
int move_action(uint16_t species,uint16_t move) {
    unsigned id=bd_base_species(species);
    if(!id || !move || move>BD_BEAT_UP)return FX_AUTO;
    if(id==BD_MEW)id=151;
    else if(id==BD_UNOWN)id=201;
    else if(id>BD_CELEBI)return FX_AUTO;
    else if(id>=200)id+=2;
    else if(id>=151)id++;
    unsigned row=move-1;
    unsigned offset=16+(id-1)*96+(row/42)*16;
#ifdef __mips__
    static pi_addr_t base;
    if(!base) {
        if(dfs_rom_size("actions.bin")!=16+251*96)return FX_AUTO;
        base=dfs_rom_addr("actions.bin");
        if(!base)return FX_AUTO;
    }
    uint8_t p[16] __attribute__((aligned(16)));
    data_cache_hit_invalidate(p,sizeof(p));
    dma_wait_finished(dma_read_async(p,base+offset,sizeof(p)));
#else
    static uint8_t table[16+251*96];
    static bool ready;
    if(!ready) {
        FILE *fp=fopen("filesystem/actions.bin","rb");
        if(!fp)return FX_AUTO;
        ready=fread(table,1,sizeof(table),fp)==sizeof(table) && !memcmp(table,"IWAC",4);
        fclose(fp);
        if(!ready)return FX_AUTO;
    }
    const uint8_t *p=table+offset;
#endif
    unsigned shift=(row%42)*3,byte=shift/8,bit=shift%8;
    unsigned code=((p[byte]|(bit>=6?p[byte+1]<<8:0))>>bit)&7;
    return code<=FX_EXTRA?(int)code:FX_AUTO;
}

static bool read_fx(unsigned start,void *dest,unsigned size) {
#ifdef __mips__
    static pi_addr_t base;
    static unsigned length;
    if(!base) {
        base=dfs_rom_addr("moves.bin");
        length=dfs_rom_size("moves.bin");
    }
    if(!base || start>length || size>length-start || ((size|start)&15))return false;
    data_cache_hit_invalidate(dest,size);
    dma_wait_finished(dma_read_async(dest,base+start,size));
    return true;
#else
    FILE *fp=fopen("filesystem/moves.bin","rb");
    if(!fp)return false;
    bool ok=!fseek(fp,(long)start,SEEK_SET) && fread(dest,1,size,fp)==size;
    fclose(fp);
    return ok;
#endif
}

// DMA lands at the back of the field loan. Allow libdragon's in-place
// margin and PI rounding in addition to the expanded frame bank.
// No decompression or storage allocation takes place during playback.
#ifdef __mips__
extern int decompress_lz4_full_inplace(const uint8_t *,size_t,uint8_t *,size_t);
#else
// Also used for the original art in tests/move_fx.c. The runtime uses libdragon.
int decompress_lz4_full_inplace(const uint8_t *src,size_t length,uint8_t *out,size_t raw) {
    size_t i=0,j=0;
    while(i<length) {
        unsigned flags=src[i++];
        size_t size=flags>>4;
        if(size==15) {
            unsigned x;
            do {
                if(i==length)return -1;
                x=src[i++];size+=x;
            } while(x==255);
        }
        if(size>length-i || size>raw-j)return -1;
        memmove(out+j,src+i,size);
        i+=size;j+=size;
        if(i==length)return (int)j;
        if(length-i<2)return -1;
        unsigned dist=src[i]|(src[i+1]<<8);
        i+=2;
        if(!dist || dist>j)return -1;
        size=(flags&15)+4;
        if(size==19) {
            unsigned x;
            do {
                if(i==length)return -1;
                x=src[i++];size+=x;
            } while(x==255);
        }
        if(size>raw-j)return -1;
        while(size--) { out[j]=out[j-dist]; j++; }
    }
    return -1;
}
#endif

bool move_fx_has_charge(uint16_t move) {
    for(unsigned i=0;i<N(first_turn);i++)if(first_turn[i]==move)return true;
    return false;
}
bool move_fx_start(MoveFx *f,uint16_t move,int actor,int target,bool charge) {
    *f=(MoveFx){0};
    if(!move || move>BD_NUM_ATTACKS || (unsigned)actor>=4 || (unsigned)target>=4)return false;
    unsigned key=move;
    if(charge)for(unsigned i=0;i<N(first_turn);i++)
        if(first_turn[i]==move)key=BD_NUM_ATTACKS+1+i;
    uint8_t entry[16] __attribute__((aligned(16)));
    if(!read_fx(key*16,entry,16))return false;
    unsigned off=u32(entry),bytes=u16(entry+4),frames=u16(entry+6);
    unsigned pairs=(frames+1)/2,tag=u16(entry+14);
    unsigned packed=tag&32767,transfer=packed?(packed+15)&~15u:bytes;
    unsigned margin=packed?32+(packed>>8)+transfer-packed:0;
    unsigned loan=bytes+((margin+15)&~15u);
    if(!(tag&0x8000) || (packed && transfer>=bytes) || loan>FX_RECORD_LIMIT ||
       (off|bytes)&15 || off<16*N(lengths) || !frames || lengths[key]!=frames ||
       u16(entry+8)!=FX_FORMAT || u16(entry+10)!=move || u16(entry+12)!=(key!=move) ||
       bytes!=((pairs*FX_FRAME_BYTES+15)&~15u))return false;
#ifdef __mips__
    uint8_t *data=overworld_borrow(3,loan);
#else
    static uint8_t store[FX_RECORD_LIMIT];
    uint8_t *data=store;
#endif
    if(!data)return false;
    uint8_t *source=data+loan-transfer;
    if(!read_fx(off,source,transfer))return false;
    if(packed && decompress_lz4_full_inplace(source,packed,data,bytes)!=(int)bytes)return false;
    // The GBC produces 59.7275 frames/s. Preserve the short windups and
    // cap long looping attacks to avoid pauses in four-move turns.
    float t=frames*(70224.f/4194304.f);
    if(t>1.75f)t=1.75f+(t-1.75f)*.43f;
    if(t>3.25f)t=3.25f;
    *f=(MoveFx){.data=data,.seconds=t,.move=move,.actor=actor,.target=target,
                .bytes=bytes,.frames=pairs,.charge=charge};
    f->strike=move_fx_impact(f);
    return true;
}

static unsigned frame_at(const MoveFx *f,float elapsed) {
    return elapsed<=0?0:elapsed>=f->seconds?f->frames-1:
           (int)clamp_index((unsigned)(elapsed*f->frames/f->seconds),f->frames);
}
static const uint8_t *record(const MoveFx *f,unsigned i) {
    unsigned offset=i*FX_FRAME_BYTES;
    return offset+FX_FRAME_BYTES<=f->bytes?f->data+offset:NULL;
}
// A few shared paths cover the roster. Body animation still comes from
// the species' native action table. Only the root crosses the arena.
FxPath move_fx_path(uint16_t move) {
    switch(move) {
    case BD_FIRE_PUNCH:case BD_ICE_PUNCH:case BD_THUNDERPUNCH:case BD_DRAIN_PUNCH:
    case BD_COMET_PUNCH:case BD_MEGA_PUNCH:case BD_DIZZY_PUNCH:case BD_DYNAMICPUNCH:
    case BD_FOCUS_PUNCH:case BD_METEOR_MASH:case BD_DOUBLE_KICK:case BD_MEGA_KICK:
    case BD_LOW_KICK:case BD_TRIPLE_KICK:case BD_BLAZE_KICK:
    case BD_SCRATCH:case BD_FURY_SWIPES:case BD_CRUSH_CLAW:case BD_METAL_CLAW:
    case BD_DRAGON_CLAW:case BD_SHADOW_CLAW:case BD_CUT:case BD_SLASH:
    case BD_FALSE_SWIPE:case BD_FURY_CUTTER:case BD_LEAF_BLADE:case BD_NIGHT_SLASH:
    case BD_SACRED_SWORD:case BD_X_SCISSOR:case BD_CROSS_POISON:return PATH_SWING;
    case BD_BITE:case BD_CRUNCH:case BD_HYPER_FANG:case BD_SUPER_FANG:case BD_BUG_BITE:
    case BD_POISON_FANG:case BD_FIRE_FANG:case BD_THUNDER_FANG:case BD_ICE_FANG:
    case BD_PSYCHIC_FANGS:return PATH_SNAP;
    case BD_SHADOW_PUNCH:return PATH_DASH;
    case BD_THUNDEROUS_KICK:return PATH_LEAP;
    case BD_FLY:case BD_BOUNCE:return PATH_FLY;
    case BD_DIG:case BD_DIVE:return PATH_DIG;
    case BD_SEISMIC_TOSS:return PATH_TOSS;
    case BD_QUICK_ATTACK:case BD_EXTREMESPEED:case BD_AQUA_JET:case BD_MACH_PUNCH:
    case BD_ACCELEROCK:case BD_BULLET_PUNCH:case BD_FAKE_OUT:case BD_U_TURN:
    case BD_SUCKER_PUNCH:case BD_SHADOW_SNEAK:return PATH_DASH;
    case BD_JUMP_KICK:case BD_HI_JUMP_KICK:case BD_BODY_SLAM:case BD_STOMP:
    case BD_ROLLING_KICK:case BD_ACROBATICS:case BD_SKY_UPPERCUT:return PATH_LEAP;
    case BD_BRAVE_BIRD:case BD_AERIAL_ACE:case BD_SKY_ATTACK:case BD_STEEL_WING:
    case BD_DRILL_PECK:case BD_DRAGON_RUSH:case BD_WING_ATTACK:return PATH_SOAR;
    case BD_TACKLE:case BD_HEADBUTT:case BD_TAKE_DOWN:case BD_DOUBLE_EDGE:
    case BD_MEGAHORN:case BD_HEAD_SMASH:case BD_IRON_HEAD:case BD_ZEN_HEADBUTT:
    case BD_GIGA_IMPACT:case BD_HEADLONG_RUSH:case BD_RAGING_BULL:case BD_SKULL_BASH:
    case BD_VOLT_TACKLE:case BD_WILD_CHARGE:case BD_WAVE_CRASH:case BD_FLARE_BLITZ:
    case BD_FLAME_CHARGE:case BD_DRILL_RUN:case BD_HYPER_DRILL:return PATH_RAM;
    default:return PATH_FIXED;
    }
}
FxMesh move_fx_mesh(const MoveFx *f) {
    FxPath path=move_fx_path(f->move);
    if(path==PATH_FLY || path==PATH_DIG)return FX_TRAVEL;
    if(f->charge)return FX_PARTICLES;
    if(path!=PATH_FIXED)return FX_TRAVEL;
    switch(f->move) {
        case BD_RAIN_DANCE:case BD_SUNNY_DAY:case BD_SANDSTORM:
        case BD_HAIL:case BD_SNOWSCAPE:return FX_WEATHER;
        case BD_GUST:case BD_WHIRLWIND:case BD_HURRICANE:case BD_TWISTER:
        case BD_RAZOR_WIND:case BD_AEROBLAST:case BD_ICY_WIND:case BD_BLIZZARD:
        case BD_HEAT_WAVE:case BD_AIR_CUTTER:case BD_SILVER_WIND:case BD_TAILWIND:
        case BD_AIR_SLASH:case BD_OMINOUS_WIND:return FX_WIND;
        case BD_SURF:case BD_MUDDY_WATER:return FX_BREAKER;
        case BD_WHIRLPOOL:return FX_WHIRL;
        case BD_ROCK_SLIDE:case BD_ROCK_TOMB:return FX_FALL;
        case BD_ROCK_THROW:case BD_ROCK_BLAST:case BD_ROCK_WRECKER:case BD_ANCIENTPOWER:return FX_STONE;
        case BD_STONE_EDGE:case BD_EARTH_POWER:return FX_SPIRES;
        case BD_EARTHQUAKE:case BD_MAGNITUDE:case BD_BULLDOZE:case BD_FISSURE:return FX_QUAKE;
        case BD_FLAMETHROWER:case BD_EMBER:case BD_DRAGONBREATH:
        case BD_FIRE_BLAST:case BD_FIRE_SPIN:return FX_FLAME;
        case BD_WATER_GUN:case BD_HYDRO_PUMP:case BD_HYDRO_CANNON:case BD_SCALD:
        case BD_BUBBLE:case BD_BUBBLEBEAM:return FX_SPRAY;
        case BD_HYPER_BEAM:case BD_ICE_BEAM:case BD_SOLARBEAM:case BD_PSYBEAM:
        case BD_AURORA_BEAM:case BD_SIGNAL_BEAM:case BD_FLASH_CANNON:case BD_WATER_PULSE:
        case BD_DRAGON_PULSE:case BD_DARK_PULSE:case BD_POWER_GEM:case BD_TWIN_BEAM:return FX_BEAM;
        case BD_VINE_WHIP:case BD_POWER_WHIP:return FX_VINE;
        case BD_AURA_SPHERE:case BD_ENERGY_BALL:case BD_SHADOW_BALL:case BD_SLUDGE_BOMB:
        case BD_MOONBLAST:case BD_MIST_BALL:case BD_SEED_BOMB:return FX_ORB;
        case BD_RAZOR_LEAF:case BD_MAGICAL_LEAF:case BD_LEAF_STORM:return FX_LEAVES;
        default:return FX_PARTICLES;
    }
}

float move_fx_impact(const MoveFx *f) {
    if(!f->data || f->frames<2)return 0;
    // Target overlap was counted at export from the OAM stream. A punch has a
    // few contact frames, a beam often has a sustained plume. Prefer the
    // strongest contact near the end. Leave at most 0.53 s of follow-through
    // so the effect finishes before the victim plants its returning foot.
    int last=-1;
    unsigned best=0;
    bool wave=move_fx_mesh(f)==FX_BREAKER || move_fx_mesh(f)==FX_WHIRL;
    for(unsigned i=0;i<f->frames;i++) {
        const uint8_t *p=record(f,i);
        if(!p)continue;
        unsigned n=p[FX_CONTACT];
        if(n && n*2>=best)last=i;
        if(n>best)best=n;
    }
    float peak=(last+1)*f->seconds/f->frames;
    float strike=wave?.78f*f->seconds:last<0?.73f*f->seconds:
        peak-fminf(.24f,peak*.23f);
    return fmaxf(f->seconds-.53f,fminf(f->seconds,fmaxf(.12f,strike)));
}

const uint8_t *move_fx_frame(const MoveFx *f,float elapsed) {
    return f->data && elapsed>=0 && elapsed<f->seconds?record(f,frame_at(f,elapsed)):NULL;
}
uint8_t move_fx_sound(MoveFx *f,float elapsed) {
    if(!f->data || elapsed<0)return 0;
    unsigned last=frame_at(f,elapsed);
    uint8_t sound=0;
    while(f->cursor<=last) {
        const uint8_t *p=record(f,f->cursor++);
        // Only one effect channel is active at once. A late frame can
        // retire several retriggers, but a separate cry takes precedence.
        if(p && p[FX_SOUND] && sound!=255)sound=p[FX_SOUND];
    }
    return sound;
}
bool move_fx_bg(const uint8_t *frame,int effect) {
    if(frame && effect)for(int j=3;j<FX_SOUND;j++)if(frame[j]==effect)return true;
    return false;
}

FxPoint move_fx_shake(const MoveFx *f,float elapsed) {
    const uint8_t *p=move_fx_frame(f,elapsed);
    FxPoint result={0};
    if(!p)return result;
    int u=(int8_t)p[0],v=(int8_t)p[1];
    if(move_fx_bg(p,32) || move_fx_bg(p,33) || move_fx_bg(p,54) || move_fx_bg(p,55)) {
        // Do not translate a full playfield scroll (Surf etc.) as shake.
        if(u>=-8 && u<=8)result.x=u;
        if(v>=-8 && v<=8)result.y=v;
        if(!result.x && !result.y) {
            int beat=(int)(elapsed*23);
            result.x=(beat&1)?3:-3;
            result.y=(beat&2)?1:-1;
        }
    }
    return result;
}

FxPose move_fx_pose(const MoveFx *f,int side,float elapsed) {
    FxPose pose={.scale=1};
    if(!f->data)return pose;
    // Hold an airborne or submerged user between the last charge frame
    // and the release, even when the move caption adds a short delay.
    if(elapsed<0 || elapsed>=f->seconds) {
        if(side==f->actor && ((f->charge && elapsed>=f->seconds) || (!f->charge && elapsed<0))) {
            if(f->move==BD_FLY || f->move==BD_BOUNCE)pose.y=4.9f;
            if(f->move==BD_DIG || f->move==BD_DIVE)pose.y=-2.5f;
        }
        return pose;
    }
    float progress=elapsed/f->seconds;
    float arc=sinf(progress*3.14159265f),wave=sinf(progress*12.56637f)*arc;
    float sidewise=side&1?-1:1;
    if(side==f->actor) {
        switch(f->move) {
            case BD_SURF:
                if(progress<.45f)pose.y=.61f*sinf(progress*6.981317f);
                break;
            case BD_AGILITY: {
                // Five legs, each followed by its half-length rest.
                static const float x[]={0,0,-.69f,0,.69f,0};
                static const float z[]={0,-.56f,0,.56f,0,0};
                float v=5.f*fminf(1,fmaxf(0,(progress-.08f)/.84f));
                int leg=v>=5?4:(int)v;
                float k=fminf(1,(v-leg)/.52f);
                k=k*k*(3-2*k);
                pose.x=sidewise*(x[leg]+(x[leg+1]-x[leg])*k);
                pose.z=sidewise*(z[leg]+(z[leg+1]-z[leg])*k);
                pose.y=.08f*sinf(3.141593f*k);
                break;
            }
            case BD_SPLASH: {
                float v=3.f*fminf(1,fmaxf(0,(progress-.055f)/.895f));
                float hop=v-(int)v;
                pose.y=2.94f*hop*(1-hop);pose.angle=.29f*wave;
                break;
            }
            case BD_TAIL_WHIP:pose.angle=wave*1.04f;pose.x=.23f*wave;break;
            case BD_DOUBLE_TEAM:pose.x=.096f*wave;pose.angle=.18f*wave;break;
            case BD_MINIMIZE:pose.scale=1-.66f*arc;break;
            case BD_ACID_ARMOR:pose.scale=1-.50f*arc;pose.y=.08f*arc;break;
            case BD_TRANSFORM:case BD_CAMOUFLAGE:case BD_ROLE_PLAY:
                pose.scale=1-.24f*arc;pose.angle=6.2831853f*progress;break;
            case BD_MEDITATE:pose.y=.32f*arc;break;
            case BD_FLY:case BD_BOUNCE:
            case BD_DIG:case BD_DIVE: {
                bool down=f->move==BD_DIG || f->move==BD_DIVE;
                float k=f->charge?progress:1-fminf(1,elapsed/fmaxf(.001f,f->strike));
                // Finish the descent or emerge just as the health meter
                // starts moving, even if the sound has a long tail.
                pose.y=down?-2.5f*k*k:4.9f*k*(.54f+.46f*k);
                break;
            }
            case BD_EARTHQUAKE:case BD_BULLDOZE:
                pose.y=progress<.3f?.35f*sinf(progress*10.472f):0;break;
            default: {
                if(move_fx_mesh(f)==FX_TRAVEL)break;
                const uint8_t *p=move_fx_frame(f,elapsed);
                if(move_fx_bg(p,35))pose.y=.38f*fabsf(wave);
                if(move_fx_bg(p,37) || move_fx_bg(p,38))pose.x=.23f*arc*sidewise;
                if(move_fx_bg(p,39) || move_fx_bg(p,45))pose.angle=.59f*wave;
                break;
            }
        }
    } else if(side==f->target && f->move==BD_WHIRLWIND) {
        float u=fminf(1.f,fmaxf(0,(progress-.32f)/.68f));
        float k=sinf(u*3.141593f);
        pose.x=-sidewise*.29f*k;
        pose.z=sidewise*.47f*k;
        pose.y=.106f*k*k;
        pose.angle=.17f*k*sinf(18*u);
    } else if(side==f->target && (f->move==BD_CONFUSION || f->move==BD_PSYCHIC_M ||
                                 f->move==BD_NIGHT_SHADE || f->move==BD_FISSURE)) {
        pose.y=.38f*arc;
        pose.x=.19f*wave;
        pose.angle=.23f*wave;
    }
    return pose;
}
