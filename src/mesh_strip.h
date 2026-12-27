#ifndef IW_MESH_STRIP_H
#define IW_MESH_STRIP_H

#include <stdbool.h>
#include <stdint.h>

// Both spans cover 2*count bytes. Destination may overlap at or below
// input. Each token emits one or two indices.
static inline bool mesh_strip(uint8_t *d,const uint8_t *input,unsigned count,unsigned n) {
    // Codes are right-aligned, so every read precedes any overlapping
    // store. Old packets have zero pairs and contain only literals.
    static const uint16_t pairs[128]={
#include "mesh_pairs.inc"
    };
    unsigned remaining=input[0];
    if (remaining>count/2) return false;
    const uint8_t *strip=input+count+remaining;
    unsigned prev=0;
    for (unsigned left=count-remaining;left;left--) {
        unsigned code=*strip++;
        // Keep the pair lookup off the common literal path.
        if (__builtin_expect(code&64,0)) {
            if (!remaining) return false;
            remaining--;
            unsigned pair=pairs[(code&63)|((code&128)>>1)];
            prev=(prev+(pair>>8))&63;
            if (prev>=n) return false;
            *d++=(pair>>8)&128;
            *d++=prev;
            code=pair&255;
        }
        prev=(prev+code)&63;
        if (prev>=n) return false;
        *d++=code&128;
        *d++=prev;
    }
    return !remaining;
}

#endif
