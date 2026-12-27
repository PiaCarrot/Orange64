#include "cries.h"
#include "cry_ded.h"
#include "effect_codes.h"
#include "battle_data.h"
#include "world.h"
#include <libdragon.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// The cry directory is indexed by IslandWalker species. Read only the
// header, requested entry and one cache-line-aligned packet at a time.
enum { BLOCK=512, DUCK=9600, INTERRUPT=128,
       IMA_BYTES=256, IMA_FRAMES=1+2*(IMA_BYTES-4) };
typedef struct {
    pi_addr_t source;
    int frames, scale;
    unsigned length, bytes; // PCM length + coding, and remaining stream bytes
    unsigned rate;          // DED input rate, zero for IMA and sound effects
} Sample;

static uint8_t samples[IMA_BYTES] __attribute__((aligned(16)));
static Sample voice, queued;
static CryDed ded;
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

static bool ded_refill(CryDed *d) {
    if (!voice.bytes) return false;
    unsigned n=voice.bytes<sizeof(samples)?voice.bytes:sizeof(samples);
    read_block(samples,voice.source,n);
    voice.source+=n;
    voice.bytes-=n;
    d->p=samples;
    d->end=samples+n;
    return true;
}

// IWC5 keeps DED and standard IMA payloads intact. A smaller IMA stream
// shares the DED input cursor and refill function. It expands only the
// current 505-frame block, with no second queue or whole-call allocation.
#include "../build/ima_lookup.inc"
static _Alignas(16) uint8_t ima[IMA_BYTES];

static bool ima_copy(uint8_t *dest,unsigned count) {
    while(count) {
        if(ded.p==ded.end && !ded_refill(&ded))return false;
        unsigned n=ded.end-ded.p;
        if(n>count)n=count;
        memcpy(dest,ded.p,n);
        ded.p+=n;
        dest+=n;
        count-=n;
    }
    return true;
}

static bool ima_decode(void) {
    if(!voice.length) {
        read_block(ima,voice.source,IMA_BYTES);
        voice.source+=IMA_BYTES;
        return true;
    }
    if(!ima_copy(ima,4) || ima[2]>88)return false;
    unsigned profile=ima[3];
    if(!profile)return ima_copy(ima+4,IMA_BYTES-4);
    if(profile>sizeof(ima_lookup)/sizeof(*ima_lookup) || !ima_copy(ima+4,2))return false;
    const uint16_t *table=ima_lookup[profile-1];
    const uint8_t *p=ded.p,*end=ded.end;
    unsigned state=be16(ima+4),ctx=0,prev=0;
    if(state<256)return false;
    for(unsigned i=4;i<IMA_BYTES;i++) {
        unsigned pair=0;
        for(unsigned shift=0;shift<8;shift+=4) {
            unsigned code=table[ctx|(state&63)];
            state=(state>>6)*((code>>6)&63)+(code&63);
            if(state<256) {
                if(p==end) {
                    if(!ded_refill(&ded))return false;
                    p=ded.p;
                    end=ded.end;
                }
                state=state*256+*p++;
            }
            unsigned sym=code>>12;
            ctx=((sym&4)<<5)|((sym&8)<<3);
            prev=sym^(prev&8);
            pair|=prev<<shift;
        }
        ima[i]=pair;
    }
    ded.p=p;
    return state==256;
}

// All three banks have one aligned line per ID. The scale and sample
// count stay independent of the number of cartridge bytes.
static Sample indexed_sample(const char *file,const char *magic,unsigned species,bool cry) {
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
    if(cry) {
        unsigned tag=be16(entry+14);
        if (frames<512 || frames>30*22050) return (Sample){0};
        if (tag&0x8000) {
            sample.bytes=(tag&0x7fff)*16;
            sample.length=1;
            if(!sample.bytes || sample.bytes>size-start)return (Sample){0};
        } else if (tag) {
            sample.rate=ded_rate(tag);
            sample.bytes=(tag&4095)*16;
            if (!sample.rate || !sample.bytes || sample.bytes>size-start) return (Sample){0};
        } else if ((frames+IMA_FRAMES-1)/IMA_FRAMES>(size-start)/IMA_BYTES) return (Sample){0};
    } else {
        sample.length=be16(entry+12);
        sample.bytes=be16(entry+14)*16;
        if(!fx_packet_valid(sample.length,frames,sample.bytes))return (Sample){0};
    }
    return sample;
}
void cry_start(uint16_t species) {
    Sample next=indexed_sample("cries.iwc","IWC5",bd_base_species(species),true);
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
    FxReader reader;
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
        next=indexed_sample("effects.bin","IWF4",id,false);
        break;
    default:
        next=indexed_sample("move.sfx","IWS4",id,false);
    }
    if (!next.frames) return;
    Effect *f=&fx[fx_voice(id)];
    bool jingle=id==SFX_REGISTER_PHONE_NUMBER || id==SFX_GET_BADGE || id==SFX_GET_TM || id==SFX_SAVE || id==SFX_ITEM || id==SFX_BERRY_FANFARE || id==SFX_CAUGHT_MON ||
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
    unsigned length=s->length&FX_MASK, bytes=(length+2+15)&~15u;
    if(!fx_packet_valid(s->length,n,s->bytes))return false;
    uint8_t *pcm=(uint8_t *)f->pcm;
    uint8_t *src=length==n && s->length==length?pcm:pcm+sizeof(f->pcm)-bytes;
    read_block(src,s->source,bytes);
    unsigned next=be16(src+length);
    if((unsigned)s->frames==n) {
        if(next || bytes!=s->bytes)return false;
    } else if(!fx_packet_valid(next,s->frames-n,s->bytes-bytes))return false;
    f->reader.book=NULL;
    if(s->length!=length) {
        if(!fx_begin(&f->reader,s->length,src,n))return false;
    } else if(length<n && decompress_lz4_full_inplace(src,length,pcm,n)!=(int)n)return false;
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
    int ready=0;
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
            if(f->reader.book && !fx_read(&f->reader,(uint8_t *)f->pcm,f->cursor,n)) {
                f->now.frames=0;
                continue;
            }
            bool interrupted=f->fade>0;
            // Integrate first differences as the sound is heard, so an
            // interrupted cue never spends a frame decoding its unused tail.
            int value=f->value, scale=f->now.scale;
            const int8_t *d=f->pcm+f->cursor;
            int16_t *out=dry+pos;
            if(!interrupted && pos>=ready) {
                // No earlier channel has written this span.
                int k=0;
                for(;k+3<n;k+=4) {
                    value+=d[k];out[k]=(int8_t)value*scale;
                    value+=d[k+1];out[k+1]=(int8_t)value*scale;
                    value+=d[k+2];out[k+2]=(int8_t)value*scale;
                    value+=d[k+3];out[k+3]=(int8_t)value*scale;
                }
                for(;k<n;k++) {
                    value+=d[k];
                    out[k]=(int8_t)value*scale;
                }
            } else {
                // The sum of two signed-byte voices at max gain 124 fits
                // in 16 bits. Only a third voice can need saturation.
                if(pos+n>ready)memset(dry+ready,0,(pos+n-ready)*sizeof(*dry));
                if(!interrupted && j<2) {
                    for(int k=0;k<n;k++) {
                        value+=d[k];
                        out[k]+=(int8_t)value*scale;
                    }
                } else {
                    for(int k=0;k<n;k++) {
                        value+=d[k];
                        int v=(int8_t)value*scale;
                        if(interrupted)v=v*(--f->fade)>>7;
                        int mixed=out[k]+v;
                        out[k]=mixed>32767?32767:mixed< -32768?-32768:mixed;
                    }
                }
            }
            f->cursor+=n;
            pos+=n;
            if(pos>ready)ready=pos;
            f->value=value;
            f->now.frames-=n;
            f->left-=n;
            if (interrupted && !f->fade) f->now.frames=0;
        }
    }
    if(ready<frames)memset(dry+ready,0,(frames-ready)*sizeof(*dry));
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
    unsigned code=(ima[4+(n>>1)]>>(4*(n&1)))&15;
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
            // Wait for the outgoing cry to finish its fade before reusing
            // its packet or replacing its Huffman table.
            if (voice.rate) {
                if (!ded_open(&ded,voice.rate,voice.frames)) {
                    voice.frames=0;
                    continue;
                }
                available=voice.frames;
            } else if(voice.length)ded.p=ded.end=samples;
        }
        if (!available) {
            offset=0;
            available=voice.frames<IMA_FRAMES?voice.frames:IMA_FRAMES;
            if(!ima_decode()) {
                voice.frames=available=0;
                continue;
            }
            predictor=(int16_t)(ima[0]|(ima[1]<<8));
            step_index=ima[2]>88?88:ima[2];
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
            int pcm=voice.rate?ded_sample(&ded):ima_sample(offset+i);
            int value=(pcm*voice.scale)>>8;
            if (interrupted) value=(value*(--fade))>>7;
            overlay(music,value);
            music+=2;
        }
        frames-=count;
        voice.frames-=count;
        offset+=count;
        available-=count;
        if ((interrupted && !fade) || (voice.rate && ded.failed)) voice.frames=0;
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
