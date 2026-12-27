#pragma once
#include <stdbool.h>
#include "packet_dma.h"

// IWA1. A room requests one CI4 atlas. Yambera requests two consecutive
// RGBA16 halves before calculating its terrain. Only the final packet needs
// scratch space beyond the resident atlas. No extra texture buffer is live.
enum { ATLAS_TAIL=176 };

static inline unsigned atlas_half(const uint8_t *p) {return p[0]*256u+p[1];}
static inline bool atlas_fetch(void *dest,unsigned capacity,pi_addr_t base,unsigned bytes,
                               unsigned first,unsigned count,unsigned stride) {
    _Alignas(16) uint8_t head[16];
    if(!base || bytes<16 || (bytes&15) || !stride || stride>32768 || (stride&15))return false;
    read_motion(head,base,16);
    unsigned n=atlas_half(head+4);
    if(memcmp(head,"IWA1",4) || n>4 || !count || first>=n || count>n-first ||
       atlas_half(head+6)!=stride || capacity<count*stride+ATLAS_TAIL)return false;
    unsigned at=16;
    for(unsigned i=0;i<n;i++) {
        unsigned size=atlas_half(head+8+2*i);
        if(!size || size>stride || size>bytes-at)return false;
        if(i>=first && i-first<count) {
            uint8_t *slot=(uint8_t *)dest+(i-first)*stride;
            if(!packet_fetch(slot,stride+ATLAS_TAIL,base+at,stride,size==stride?0:size))return false;
        }
        at+=(size+15u)&~15u;
    }
    return at==bytes;
}
