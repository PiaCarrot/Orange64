#pragma once
#include <libdragon.h>
#include <stddef.h>
#include <string.h>
#include "pose_dma.h"

// IWK3 uses the ten spare bits of each IWK2 mask to select independent
// rest poses. Literals are still aligned for VR4300 64-bit loads/stores.
enum { CAST_JOINTS=22, CAST_FRAMES=1024, IWK2=0x49574b32, IWK3=0x49574b33 };
typedef struct {int16_t q[4],p[3],pad;} Key;
typedef struct __attribute__((aligned(16))) {
    uint32_t magic;
    uint16_t bones,count;
    uint32_t base,bytes;
    uint64_t body[8][8],arms[8][8],legs[16][6];
    uint64_t spine[32][3],shoulders[32][3];
    uint16_t offsets[CAST_FRAMES+1];
} ActorIndex;

static bool actor_index(ActorIndex *dir,pi_addr_t rom,unsigned length,unsigned frames) {
    if(!rom || !frames || frames>CAST_FRAMES) return false;
    unsigned tail=(2*(frames+1)+15)&~15u;
    unsigned size=offsetof(ActorIndex,offsets)+tail,legacy=16+8*CAST_JOINTS+tail;
    if(length<legacy) return false;
    read_motion(dir,rom,length>=size?size:legacy);
    if(dir->magic==IWK2) {
        // The original table holds one rotation per joint and zero offsets
        // from the bind pose. Move its directory first, then populate row 0.
        size=legacy;
        memmove(dir->offsets,(const uint8_t *)dir+16+8*CAST_JOINTS,2*(frames+1));
        memcpy(dir->arms[0],dir->body[1],sizeof(dir->arms[0]));
        memcpy(dir->legs[0],dir->body[2],sizeof(dir->legs[0]));
        memset(dir->spine[0],0,sizeof(dir->spine[0]));
        memset(dir->shoulders[0],0,sizeof(dir->shoulders[0]));
    } else if(dir->magic!=IWK3 || length<size) return false;
    if(dir->bones!=CAST_JOINTS || dir->count!=frames || dir->base!=size
       || dir->bytes!=length || dir->offsets[0]
       || size+8u*dir->offsets[frames]!=length) return false;
    for(unsigned i=0;i<frames;i++) {
        unsigned span=dir->offsets[i+1]-dir->offsets[i];
        if(!span || span>2*CAST_JOINTS) return false;
    }
    return true;
}

// Count bits per byte of a 22-bit joint mask. Folding the bytes of both
// masks together avoids two libgcc popcount calls per sample on VR4300.
static inline unsigned actor_byte_counts(unsigned bits) {
    bits-=(bits>>1)&0x555555u;
    bits=(bits&0x333333u)+((bits>>2)&0x333333u);
    return (bits+(bits>>4))&0x0f0f0fu;
}

// The masks are the last word in a frame. Expanding from the end ensures
// unread data survives even if both frames are in one transfer.
typedef uint64_t ActorWord __attribute__((may_alias));
static inline bool actor_decode(const ActorIndex *dir,ActorWord *out,
                                const ActorWord *start,const ActorWord *p) {
    if(p-start==2*CAST_JOINTS) {
        memmove(out,start,CAST_JOINTS*sizeof(Key));
        return true;
    }
    uint64_t flags=*--p;
    uint32_t rot=flags>>32,pos=flags;
    const unsigned valid=(1u<<CAST_JOINTS)-1;
    unsigned sums=actor_byte_counts(rot&valid)+actor_byte_counts(pos&valid);
    if((dir->magic==IWK2 && ((rot|pos)&~valid)) ||
       p-start!=(uint8_t)(sums+(sums>>8)+(sums>>16)))
        return false;
    const uint64_t *body=dir->body[rot>>22&7],*arms=dir->arms[rot>>25&7];
    const uint64_t *legs=dir->legs[rot>>28];
    const uint64_t *spine=dir->spine[pos>>22&31],*shoulders=dir->shoulders[pos>>27];
    #pragma GCC unroll 22
    for(int j=CAST_JOINTS-1;j>=0;j--) {
        unsigned mask=1u<<j;
        out[j*2+1]=pos&mask ? *--p :
            j>=2 && j<5 ? spine[j-2] : j>=7 && j<10 ? shoulders[j-7] : 0;
        out[j*2]=rot&mask ? *--p :
            j<8 ? body[j] : j<16 ? arms[j-8] : legs[j-16];
    }
    return true;
}

static bool actor_read(const ActorIndex *dir,pi_addr_t rom,unsigned frame,unsigned count,Key *dst) {
    if(!count || count>2 || frame>=dir->count || frame+count>dir->count) return false;
    unsigned base=dir->offsets[frame];
    read_motion(dst,rom+dir->base+8*base,8*(dir->offsets[frame+count]-base));
    ActorWord *src=(ActorWord *)dst;
    while(count) {
        unsigned i=frame+--count;
        const ActorWord *start=src+(dir->offsets[i]-base);
        const ActorWord *end=src+(dir->offsets[i+1]-base);
        if(!actor_decode(dir,src+CAST_JOINTS*2*count,start,end)) return false;
    }
    return true;
}
