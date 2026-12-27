#ifndef IW_COACH_STREAM_H
#define IW_COACH_STREAM_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "mesh_strip.h"

static inline unsigned coach_half(const uint8_t *p) {
    return ((unsigned)p[0]<<8)|p[1];
}

// IWTC v5. Undo the vertex byte planes one batch at a time. Only the
// mesh span is supplied here. A shared 4 KiB shirt may follow it.
static __attribute__((noinline)) bool coach_restore(uint8_t *data,unsigned bytes) {
    if(bytes<16 || (bytes&15))return false;
#if defined(__GNUC__) && __GNUC__ >= 12
    uint8_t tmp[54*16] __attribute__((aligned(8),uninitialized));
#else
    uint8_t tmp[54*16] __attribute__((aligned(8)));
#endif
    unsigned left=bytes;
    while(left>=8) {
        unsigned rigid=data[0],n=data[1];
        if(!n) {
            if(left==bytes || left>16)return false;
            for(unsigned i=0;i<left;i++)if(data[i])return false;
            return true;
        }
        unsigned faces=coach_half(data+2),count=coach_half(data+6);
        unsigned span=8+16*n+((2*count+7)&~7u);
        if(rigid>22 || (rigid && (n&1)) || n<3 || n>54 || count<3 || count>288 || !faces || faces>count-2 ||
           coach_half(data+4)>2 || span+8>left)return false;
        // The high byte holds the joint plus one, or zero for skinning.
        // A and B positions are eight bytes apart, colors and UVs four.
        data[0]=0;
        data[2]=rigid?0:255;
        data[3]=(uint8_t)(rigid-1);
        uint8_t *row=data+8;
        unsigned paired=n&~1u;
        memcpy(tmp,row,paired*16);
        const uint8_t *column=tmp;
        static const uint8_t offsets[16]={0,1,2,3,4,5,6,7,16,17,18,19,24,25,26,27};
        for(unsigned j=0;j<16;j++,column+=paired) {
            unsigned other=j<8?8:4;
            uint8_t *dst=row+offsets[j];
#if defined(__GNUC__) && __GNUC__ >= 8
#pragma GCC unroll 8
#endif
            for(unsigned i=0;i<paired;i+=2) {
                dst[16*i]=column[i];
                dst[16*i+other]=column[i+1];
            }
        }
        // Any final odd vertex is already in the single-point layout.
        row+=16*n;
        if(!mesh_strip(row,row,count,n))return false;
        data+=span;
        left-=span;
    }
    return false;
}

#endif
