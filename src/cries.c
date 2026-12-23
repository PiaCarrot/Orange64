#include "cries.h"
#include "battle_data.h"
#include "world.h"
#include <libdragon.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// The cry directory is indexed by IslandWalker species. Read only the
// header, requested entry and one cache-line-aligned mono IMA packet.
enum { FX_SAMPLES=1024, FX_MARGIN=64, BLOCK=512, DUCK=9600, INTERRUPT=128,
       IMA_BYTES=256, IMA_FRAMES=1+2*(IMA_BYTES-4) };
typedef struct {
    pi_addr_t source;
    int frames, scale;
    unsigned length, bytes; // PCM only, unused by the IMA cry decoder
} Sample;

static uint8_t samples[IMA_BYTES] __attribute__((aligned(16)));
static Sample voice, queued;
static int offset, available, fade, duck, predictor, step_index;

static inline unsigned be16(const uint8_t *p) {
    return ((unsigned)p[0]<<8)|p[1];
}

static inline unsigned be32(const uint8_t *p) {
    return (be16(p)<<16)|be16(p+2);
}

static void read_block(void *dst,pi_addr_t source,unsigned bytes) {
    data_cache_hit_invalidate(dst,bytes);
    dma_wait_finished(dma_read_async(dst,source,bytes));
}

// All three banks have one aligned line per ID. The scale and sample
// count stay independent of the number of cartridge bytes.
static Sample indexed_sample(const char *file,const char *magic,unsigned species,bool ima) {
    pi_addr_t base=dfs_rom_addr(file);
    unsigned size=dfs_rom_size(file);
    if (!base || size<32 || (size&15) || !species) return (Sample){0};
    uint8_t entry[16] __attribute__((aligned(16)));
    read_block(entry,base,16);
    unsigned end=(be16(entry+4)+1)*16;
    if (memcmp(entry,magic,4) || be16(entry+6)!=22050 ||
        be32(entry+8)!=size || end>size || species>=end/16) return (Sample){0};
    read_block(entry,base+16*species,16);
    unsigned scale=be16(entry+2),start=be32(entry+4),frames=be32(entry+8);
    if (be16(entry)!=species || !scale || scale>124 || !frames || (start&15) ||
        start<end || start>size || frames>0x7fffffff) return (Sample){0};
    Sample sample={.source=base+start,.frames=(int)frames,.scale=(int)scale};
    if(ima) {
        if(frames>((size-start)/IMA_BYTES)*IMA_FRAMES)return (Sample){0};
    } else {
        sample.length=be16(entry+12);
        sample.bytes=be16(entry+14)*16;
        if(!sample.length || sample.length>FX_SAMPLES || sample.length>frames ||
           sample.bytes>size-start || sample.length+2>sample.bytes)return (Sample){0};
    }
    return sample;
}
void cry_start(uint16_t species) {
    Sample next=indexed_sample("cries.bin","IWC3",bd_base_species(species),true);
    if(!next.frames)return;
    queued=next;
    if (voice.frames && !fade) fade=INTERRUPT;
}

// The throw can still be ringing when a Ball opens, as can a prompt
// when the player escapes. Give each pair two independent dry channels.
// The PI destination has its own cache lines even on short final reads.
typedef struct {
    int8_t pcm[FX_SAMPLES+FX_MARGIN] __attribute__((aligned(16)));
    Sample now,next;
    int cursor,left,fade,value;
    uint16_t attenuation;
} Effect;
static Effect fx[3];
static int16_t dry[BLOCK];
static int attenuate;

void sfx_start(unsigned id) {
    if (!id || id>255) return;
    Sample next;
    // Look up a move directly without reading the field directory first.
    switch(id) {
#define EFFECT(name,key,gain) case key:
#include "effects.def"
#undef EFFECT
        next=indexed_sample("effects.bin","IWF3",id,false);
        break;
    default:
        next=indexed_sample("move.sfx","IWS3",id,false);
    }
    if (!next.frames) return;
    bool prompt=id==SFX_READ_TEXT_2 || id==SFX_MENU || id==SFX_SWITCH_POCKETS;
    // A thud can start during the final part of an attack, without
    // interrupting the original effect or a menu prompt.
    bool hit=id==SFX_DAMAGE || id==SFX_NOT_VERY_EFFECTIVE || id==SFX_SUPER_EFFECTIVE;
    Effect *f=&fx[prompt?0:hit?2:1];
    bool jingle=id==SFX_GET_BADGE || id==SFX_GET_TM || id==SFX_SAVE || id==SFX_ITEM || id==SFX_BERRY_FANFARE || id==SFX_CAUGHT_MON ||
                id==SFX_LEVEL_UP || id==SFX_EVOLVED;
    // Mega's 13 cues have long rests between them. Keep the backing
    // audible through those gaps instead of muting almost the entire bar.
    f->attenuation=jingle?27400:id==SFX_MEGA_TRANSFORMATION?13200:0;
    f->next=next;
    if (f->now.frames && !f->fade) f->fade=INTERRUPT;
}

// One PI transfer supplies both the payload and the next block's size.
// Compressed data lands at the back of the output buffer. Leave the LZ4
// overlap margin, trailer and PI alignment even on a short final read.
extern int decompress_lz4_full_inplace(const uint8_t *,size_t,uint8_t *,size_t);
_Static_assert(FX_MARGIN>=32+(FX_SAMPLES>>8)+2+15,"FX block overlap");
static bool refill(Effect *f) {
    Sample *s=&f->now;
    unsigned n=s->frames<FX_SAMPLES?s->frames:FX_SAMPLES;
    unsigned length=s->length, bytes=(length+2+15)&~15u;
    if(!length || length>n || bytes>s->bytes)return false;
    uint8_t *pcm=(uint8_t *)f->pcm;
    uint8_t *src=length==n?pcm:pcm+sizeof(f->pcm)-bytes;
    read_block(src,s->source,bytes);
    unsigned next=be16(src+length);
    if((unsigned)s->frames==n) {
        if(next || bytes!=s->bytes)return false;
    } else if(!next || next>FX_SAMPLES || next+2>s->bytes-bytes)return false;
    if(length<n && decompress_lz4_full_inplace(src,length,pcm,n)!=(int)n)return false;
    f->value=0;
    s->source+=bytes;
    s->bytes-=bytes;
    s->length=next;
    f->cursor=0;
    f->left=n;
    return true;
}

const int16_t *sfx_block(short *music,int frames) {
    // Give the short original item and partner jingles the foreground,
    // without losing the current beat or restarting the island score.
    int goal=(fx[1].now.frames || fx[1].next.frames)?fx[1].attenuation:0;
    if(attenuate || goal) {
        for(int i=0;i<frames;i++) {
            if(attenuate<goal) {
                attenuate+=48;
                if(attenuate>goal)attenuate=goal;
            } else if(attenuate>goal) {
                attenuate-=8;
                if(attenuate<goal)attenuate=goal;
            }
            if(!attenuate)break;
            int k=32768-attenuate;
            music[2*i]=music[2*i]*k>>15;
            music[2*i+1]=music[2*i+1]*k>>15;
        }
    }
    if (!fx[0].now.frames && !fx[0].next.frames && !fx[1].now.frames && !fx[1].next.frames &&
        !fx[2].now.frames && !fx[2].next.frames)return NULL;
    assert(frames>0 && frames<=BLOCK);
    memset(dry,0,frames*sizeof(*dry));
    for (int j=0;j<3;j++) {
        Effect *f=&fx[j];
        int pos=0;
        while (pos<frames && (f->now.frames || f->next.frames)) {
            if (!f->now.frames) {
                f->now=f->next;
                f->next.frames=0;
                f->cursor=f->left=f->fade=0;
            }
            if (!f->left && !refill(f)) {
                f->now.frames=0;
                continue;
            }
            int n=frames-pos;
            if (n>f->left) n=f->left;
            if (f->fade && n>f->fade) n=f->fade;
            bool interrupted=f->fade>0;
            // Integrate first differences as the sound is heard, so an
            // interrupted cue never spends a frame decoding its unused tail.
            int value=f->value;
            for (int k=0;k<n;k++) {
                value+=f->pcm[f->cursor++];
                int v=(int8_t)value*f->now.scale;
                if (interrupted) v=v*(--f->fade)>>7;
                int mixed=dry[pos]+v;
                dry[pos++]=mixed>32767?32767:mixed< -32768?-32768:mixed;
            }
            f->value=value;
            f->now.frames-=n;
            f->left-=n;
            if (interrupted && !f->fade) f->now.frames=0;
        }
    }
    return dry;
}

static inline int compress_peak(int x,int knee) {
    // Compress only peaks at risk of overflowing the signed 16-bit output.
    // The knee moves inward by half the cry's magnitude. A 4:1 slope above
    // it leaves room even if the input music reaches full scale.
    if (x>knee) x=knee+((x-knee)>>2);
    else if (x< -1-knee) x= -1-knee-((-1-knee-x)>>2);
    return x;
}

static inline void overlay(short *music,int value) {
    int gain=32768-duck;
    int l=((music[0]*gain+16384)>>15)+value;
    int r=((music[1]*gain+16384)>>15)+value;
    // Both channels in [-16384,16383] are well below any possible knee.
    // A single range test avoids both limiters on ordinary samples.
    if (((unsigned)(l+16384)|(unsigned)(r+16384))>=32768u) {
        int knee=32767-((abs(value)+1)>>1);
        l=compress_peak(l,knee);
        r=compress_peak(r,knee);
    }
    music[0]=l;
    music[1]=r;
}

static inline int ima_sample(int n) {
    // Precompute the standard (2*code+1)*step/8 increments. On VR4300
    // this saves a dependent multiply for every sample in the call.
#define IMA_ROW(v) {v/8,3*v/8,5*v/8,7*v/8,9*v/8,11*v/8,13*v/8,15*v/8}
    static const uint16_t delta[89][8]={
        IMA_ROW(7),IMA_ROW(8),IMA_ROW(9),IMA_ROW(10),IMA_ROW(11),IMA_ROW(12),IMA_ROW(13),IMA_ROW(14),IMA_ROW(16),IMA_ROW(17),IMA_ROW(19),IMA_ROW(21),IMA_ROW(23),IMA_ROW(25),IMA_ROW(28),
        IMA_ROW(31),IMA_ROW(34),IMA_ROW(37),IMA_ROW(41),IMA_ROW(45),IMA_ROW(50),IMA_ROW(55),IMA_ROW(60),IMA_ROW(66),IMA_ROW(73),IMA_ROW(80),IMA_ROW(88),IMA_ROW(97),IMA_ROW(107),IMA_ROW(118),
        IMA_ROW(130),IMA_ROW(143),IMA_ROW(157),IMA_ROW(173),IMA_ROW(190),IMA_ROW(209),IMA_ROW(230),IMA_ROW(253),IMA_ROW(279),IMA_ROW(307),IMA_ROW(337),IMA_ROW(371),IMA_ROW(408),IMA_ROW(449),IMA_ROW(494),
        IMA_ROW(544),IMA_ROW(598),IMA_ROW(658),IMA_ROW(724),IMA_ROW(796),IMA_ROW(876),IMA_ROW(963),IMA_ROW(1060),IMA_ROW(1166),IMA_ROW(1282),IMA_ROW(1411),IMA_ROW(1552),IMA_ROW(1707),IMA_ROW(1878),IMA_ROW(2066),
        IMA_ROW(2272),IMA_ROW(2499),IMA_ROW(2749),IMA_ROW(3024),IMA_ROW(3327),IMA_ROW(3660),IMA_ROW(4026),IMA_ROW(4428),IMA_ROW(4871),IMA_ROW(5358),IMA_ROW(5894),IMA_ROW(6484),IMA_ROW(7132),IMA_ROW(7845),IMA_ROW(8630),
        IMA_ROW(9493),IMA_ROW(10442),IMA_ROW(11487),IMA_ROW(12635),IMA_ROW(13899),IMA_ROW(15289),IMA_ROW(16818),IMA_ROW(18500),IMA_ROW(20350),IMA_ROW(22385),IMA_ROW(24623),IMA_ROW(27086),IMA_ROW(29794),IMA_ROW(32767)
    };
#undef IMA_ROW
    static const int8_t change[]={-1,-1,-1,-1,2,4,6,8};
    if (!n) return predictor;
    --n;
    unsigned code=(samples[4+(n>>1)]>>(4*(n&1)))&15;
    int diff=delta[step_index][code&7];
    predictor+=(code&8)?-diff:diff;
    if ((unsigned)(predictor+32768)>=65536u) predictor=predictor<0?-32768:32767;
    step_index+=change[code&7];
    if ((unsigned)step_index>88u) step_index=step_index<0?0:88;
    return predictor;
}

void cry_mix(short *music,int frames) {
    if (!music || frames<=0 || (!voice.frames && !queued.frames && !duck)) return;
    while (frames>0 && (voice.frames || queued.frames)) {
        if (!voice.frames) {
            voice=queued;
            queued.frames=0;
            offset=available=fade=0;
        }
        if (!available) {
            offset=0;
            available=voice.frames<IMA_FRAMES?voice.frames:IMA_FRAMES;
            read_block(samples,voice.source,IMA_BYTES);
            voice.source+=IMA_BYTES;
            predictor=(int16_t)(samples[0]|(samples[1]<<8));
            step_index=samples[2]>88?88:samples[2];
        }
        int count=available<frames?available:frames;
        bool interrupted=fade>0;
        if (interrupted && count>fade) count=fade;
        for (int i=0;i<count;i++) {
            // Roughly 3 dB down over 96 frames. A replacement inherits the
            // current level without pumping the music up between the cries.
            if (duck<DUCK) {
                duck+=100;
                if (duck>DUCK) duck=DUCK;
            }
            int value=(ima_sample(offset+i)*voice.scale)>>8;
            if (interrupted) value=(value*(--fade))>>7;
            overlay(music,value);
            music+=2;
        }
        frames-=count;
        voice.frames-=count;
        offset+=count;
        available-=count;
        if (interrupted && !fade) voice.frames=0;
    }
    // Release over 87 ms, returning to exact unity even mid-buffer.
    while (frames-- > 0 && duck) {
        duck-=5;
        int gain=32768-duck;
        music[0]=(music[0]*gain+16384)>>15;
        music[1]=(music[1]*gain+16384)>>15;
        music+=2;
    }
}
