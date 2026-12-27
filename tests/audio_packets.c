// Reproduce the cartridge's in-place reads with varying mix boundaries.
// No emulator, external soundbank, or waveform tolerance is required.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "current.h"
#include "effect_codes.h"
#include "block_lz4.h"

typedef struct { uint8_t *bytes; size_t size; } Bank;
static Bank read_bank(const char *name) {
    FILE *f=fopen(name,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    assert(n>0 && !(n&15));
    uint8_t *bytes=malloc(n);
    rewind(f);
    assert(bytes && fread(bytes,1,n,f)==(size_t)n);
    fclose(f);
    return (Bank){bytes,(size_t)n};
}
static unsigned be16(const uint8_t *p) { return ((unsigned)p[0]<<8)+p[1]; }
static unsigned be32(const uint8_t *p) { return (be16(p)<<16)+be16(p+2); }

static const uint8_t *data;
static size_t available,chunk;
static bool current_refill(CurrentStream *s) {
    if(!available)return false;
    size_t n=available<chunk?available:chunk;
    s->p=data;
    s->end=data+=n;
    available-=n;
    return true;
}
static void studio_credit(void) {
    Bank pcm=read_bank("filesystem/current.pcm"), packed=read_bank("build/current.dpc");
    assert(pcm.size==2*CURRENT_FRAMES);
    const size_t chunks[]={1,13,256,2048};
    for(size_t i=0;i<sizeof(chunks)/sizeof(*chunks);i++) {
        chunk=chunks[i];
        available=packed.size;
        data=packed.bytes;
        CurrentStream s={.left=CURRENT_FRAMES};
        for(unsigned j=0;j<CURRENT_FRAMES;j++)
            assert(current_next(&s)==(int16_t)be16(pcm.bytes+2*j));
        assert(!s.left && !current_next(&s));
        const uint8_t *last=packed.bytes+packed.size;
        assert(last-s.p<16);
        while(s.p<last)assert(!*s.p++);
    }
    // Both signed halfword extremes, zero extension, byte escapes, and
    // truncation at every possible byte of an escape.
    const uint8_t sample[]={0xff,128,0x7f,0xff,128,0x80,0,0xff,0,129};
    for(size_t i=0;i<=sizeof(sample);i++) {
        chunk=1;
        data=sample;
        available=i;
        CurrentStream s={.left=4};
        int first=current_next(&s);
        assert(first==(i<4?0:32767));
        int second=current_next(&s);
        assert(second==(i<7?0:-3));
        int third=current_next(&s);
        assert(third==(i<9?0:32762));
        int fourth=current_next(&s);
        assert(fourth==(i<10?0:-137));
        assert(!s.left);
    }
    printf("Studio current: %u samples, %zu -> %zu bytes\n",CURRENT_FRAMES,pcm.size,packed.size);
    free(pcm.bytes);
    free(packed.bytes);
}

static unsigned sounds,frames,packets,predicted;
static void effects(const char *source,const char *packed) {
    Bank ref=read_bank(source),rom=read_bank(packed);
    assert(ref.size>=4096 && rom.size>=4096 && !memcmp(ref.bytes,rom.bytes,3));
    assert(ref.bytes[3]=='3' && rom.bytes[3]=='4');
    for(unsigned id=1;id<=255;id++) {
        const uint8_t *a=ref.bytes+16*id,*b=rom.bytes+16*id;
        unsigned bytes=be16(b+14)*16, left=be32(b+8);
        assert(be32(a)==be32(b) && be32(a+8)==left);
        if(!left)continue;
        sounds++;
        frames+=left;
        unsigned prev=be16(a+12),code=be16(b+12);
        size_t src=be32(a+4),pos=be32(b+4);
        assert(pos+bytes<=rom.size);
        while(left) {
            unsigned n=left>FX_SAMPLES?FX_SAMPLES:left;
            unsigned len=code&FX_MASK,span=(len+17)&~15u;
            uint8_t original[FX_SAMPLES];
            struct { uint8_t before[16],pcm[FX_SAMPLES+FX_MARGIN],after[16]; } slot;
            assert(prev && prev<=n && src+prev+2<=ref.size);
            if(prev==n)memcpy(original,ref.bytes+src,n);
            else assert(decompress_lz4_full_inplace(ref.bytes+src,prev,original,n)==(int)n);
            assert(fx_packet_valid(code,n,bytes) && span<=bytes && span<=sizeof(slot.pcm));
            memset(&slot,0xa5,sizeof(slot));
            uint8_t *p=slot.pcm+sizeof(slot.pcm)-span;
            memcpy(p,rom.bytes+pos,span);
            unsigned next=be16(p+len);
            if(code!=len) {
                FxReader r;
                assert(fx_voice(id)==1 && fx_begin(&r,code,p,n));
                unsigned done=0;
                const unsigned amounts[]={1,65,127,12,256,511,43};
                for(unsigned i=0;done<n;i++) {
                    unsigned take=amounts[i%7];
                    if(take>n-done)take=n-done;
                    assert(fx_read(&r,slot.pcm,done,take));
                    done+=take;
                }
                predicted++;
            } else if(n==len)memmove(slot.pcm,p,n);
            else assert(decompress_lz4_full_inplace(p,len,slot.pcm,n)==(int)n);
            assert(!memcmp(original,slot.pcm,n));
            for(unsigned j=0;j<16;j++)assert(slot.before[j]==0xa5 && slot.after[j]==0xa5);
            unsigned current=prev;
            prev=be16(ref.bytes+src+current);
            src+=(current+17)&~15u;
            left-=n;
            bytes-=span;
            pos+=span;
            code=next;
            packets++;
        }
        assert(!code && !prev && !bytes);
    }
    free(ref.bytes);
    free(rom.bytes);
}
int main(void) {
    studio_credit();
    effects("filesystem/effects.bin","build/effects.bin");
    effects("filesystem/move.sfx","build/move.sfx");
    uint8_t junk[64]={0},out[64];
    unsigned mode=1<<11;
    assert(!fx_packet_valid(0,64,64) && !fx_packet_valid(0xffff,64,64));
    assert(!fx_packet_valid(mode+1,64,64) && !fx_packet_valid(mode+10,64,11));
    assert(!fx_unpack(mode+2,junk,out,64));
    junk[2]=255;
    assert(!fx_unpack(mode+3,junk,out,64));
    assert(predicted && predicted<packets);
    printf("Checked %u sounds, %u samples, %u/%u predictive packets\n",sounds,frames,predicted,packets);
    return 0;
}
