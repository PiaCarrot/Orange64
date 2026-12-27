#ifndef IW_MESH_STREAM_H
#define IW_MESH_STREAM_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "mesh_strip.h"

// IWM1 v8. Live rows are in final joint order. Each run with an odd
// count needs one padding vertex. Its spare slot is never sent to the RSP.
enum { MESH_FILTERED=0x8000, MESH_MIRROR_X=0x4000, MESH_MIRROR_Z=0x2000,
       MESH_MIRROR=MESH_MIRROR_X|MESH_MIRROR_Z, MESH_TAG=160 };

// A packed spatial row is XYZ (three signed halfwords) and a 5/6/5
// normal. A guard between the two fields keeps negation independent,
// including the signed minimum of either field.
static inline void mesh_spatial(uint8_t *dst,const uint8_t *src,bool flip,uint64_t mask,uint64_t guard) {
    uint64_t row;
    memcpy(&row,src,8);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    row=__builtin_bswap64(row);
#endif
    if (flip) row=(row&~mask)|((guard-(row&mask))&mask);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    row=__builtin_bswap64(row);
#endif
    memcpy(dst,&row,8);
}

static inline void mesh_uv(uint8_t *d,const uint8_t *hi,const uint8_t *lo) {
    d[0]=hi[0]; d[1]=lo[0];
    d[2]=hi[1]; d[3]=lo[1];
}

// The caller verifies both batch spans. Finish the vertex section before
// expanding the strip. The expanded batch ends at or before the input end,
// or is entirely in the prefix buffer. Never scratch the following batch.
static __attribute__((noinline)) bool mesh_unpack(uint8_t *out,const uint8_t *input,
                     unsigned n,unsigned tagged,unsigned count,unsigned bones) {
    // Both batch headers and the vertex stride preserve doubleword alignment.
    if (((uintptr_t)out|(uintptr_t)input)&7) return false;
    out=__builtin_assume_aligned(out,8);
    input=__builtin_assume_aligned(input,8);
    unsigned axis=tagged&MESH_MIRROR, paired=tagged&~MESH_MIRROR;
    if (!n || n>54 || paired>n || (paired&1) || !count || count>288) return false;
    // The overlap copy initializes the entire readable span. Avoid an
    // unconditional second 864-byte fill for every batch in the N64 SDK.
#if defined(__GNUC__) && __GNUC__ >= 12
    uint8_t tmp[54*16] __attribute__((aligned(8),uninitialized));
#else
    uint8_t tmp[54*16] __attribute__((aligned(8)));
#endif
    const uint8_t *v=input;
    unsigned physical=2*n-paired;
    uintptr_t a=(uintptr_t)out,b=(uintptr_t)input;
    if (a+physical*16>b && a<b+16*n) v=memcpy(tmp,input,16*n);
    const uint8_t *hi=v+8*n, *lo=hi+2*n, *tags=lo+2*n;
    uint64_t flips=0;
    uint64_t mask=axis==MESH_MIRROR_X?0xffff00000000f800ull:0xffff001full;
    uint64_t guard=axis==MESH_MIRROR_X?0x10000:0x20;
    if (axis) {
        // Only the first n bits are consumed. At least eight bytes
        // remain in the original vertex span for any flagged batch.
        if (axis==MESH_MIRROR || n<2) return false;
        memcpy(&flips,tags,8);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        flips=__builtin_bswap64(flips);
#endif
        tags+=(n+7)/8;
    }
    uint8_t *d=out;
    unsigned left=n, odd=n-paired;
    while (left) {
        unsigned joint=*tags++, length=*tags++;
        unsigned run=length-MESH_TAG;
        if (joint-MESH_TAG>=bones || !run || run>left) return false;
        left-=run;
        if (run&1) {
            if (!odd) return false;
            odd--;
        }
        unsigned extra=run&1;
        for (unsigned j=1;j<run;j+=2) {
            mesh_spatial(d,v,flips>>63,mask,guard);
            mesh_spatial(d+8,v+8,(flips>>62)&1,mask,guard);
            flips<<=2;
            uint64_t tag=0xffffff00ffffff00ull|((uint64_t)joint<<32)|(j==1?length:length-extra);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
            tag=__builtin_bswap64(tag);
#endif
            memcpy(d+16,&tag,8);
            mesh_uv(d+24,hi,lo);
            mesh_uv(d+28,hi+2,lo+2);
            hi+=4; lo+=4; v+=16; d+=32;
        }
        if (extra) {
            mesh_spatial(d,v,flips>>63,mask,guard);
            flips<<=1;
            memset(d+8,0,24);
            memset(d+16,255,4);
            if (run==1) {
                d[19]=joint;
                d[23]=length;
            }
            mesh_uv(d+24,hi,lo);
            hi+=2; lo+=2; v+=8; d+=32;
        }
    }
    if (odd) return false;
    return mesh_strip(d,input+16*n,count,n);
}

#endif
