#pragma once
#include "pose_dma.h"
#include <string.h>

// The existing sector offsets give the high five bits of both coordinates.
// Keep the low three bits in place. Each token selects a kind/radius pair
// and usually a height. Code 31 is followed by the original signed sample.
static inline bool fetch_props(void *dst,unsigned room,pi_addr_t at,unsigned stored,
                               const uint16_t *index) {
    enum { NX=29, NZ=27, CELLS=NX*NZ };
    unsigned count=index[CELLS],size=(count*6+15u)&~15u;
    if(size>room || stored>size)return false;
    if(size==stored) {
        if(stored)read_motion(dst,at,size);
        return true;
    }
    struct {uint16_t kind[8],height[32];} table;
    // With the header copied out, there are at most four input bytes
    // per six output bytes. The final line covers up to 15 padding bytes.
    if(room<size+16 || stored<sizeof(table)+2*count || stored>sizeof(table)+4*count ||
       (stored&1))return false;
    unsigned span=(stored+15u)&~15u;
    uint8_t *raw=dst;
    const uint16_t *block=(const uint16_t *)(raw+room-span);
    read_motion((void *)block,at,span);
    memcpy(&table,block,sizeof(table));
    const uint16_t *in=block+sizeof(table)/2,*end=block+stored/2;
    unsigned j=0;
    for(unsigned row=0;row<NZ;row++)for(unsigned col=0;col<NX;col++) {
        unsigned stop=index[row*NX+col+1]&4095;
        if(j==stop)continue;
        if(stop>count || stop<j)return false;
        unsigned base=(col<<11)|(row<<3);
        do {
            if(in==end)return false;
            unsigned token=*in++,id=token>>11;
            uint16_t fields[3]={base|(token&0x707),table.kind[(token>>3)&7],table.height[id]};
            if(id==31) {
                if(in==end)return false;
                fields[2]=*in++;
            }
            memcpy(raw+6*j,fields,6);
        } while(++j<stop);
    }
    if(j!=count || in!=end)return false;
    memset(raw+6*count,0,size-6*count);
    return true;
}
