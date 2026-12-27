#pragma once
#include "block_lz4.h"
// Native tests supply read_motion with the same cache-line constraints.
#ifdef __mips__
#include "pose_dma.h"
#endif

// Round both the stream and its safety gap up to PI cache-line boundaries.
// The gap accounts for the LZ4 in-place margin (packed/256 + 32) and up
// to fifteen bytes between the actual stream and the end of the DMA.
static inline unsigned packet_room(unsigned raw,unsigned packed) {
    unsigned span=(raw+15u)&~15u;
    if(!packed)return span;
    unsigned n=(packed+15u)&~15u;
    return (n>span?n:span)+(((packed>>8)+32+15+15)&~15u);
}

static inline bool packet_fetch(void *target,unsigned capacity,pi_addr_t start,
                              unsigned bytes,unsigned packed) {
    if(!bytes || capacity<packet_room(bytes,packed))return false;
    if(!packed) {
        read_motion(target,start,bytes);
        return true;
    }
    unsigned n=(packed+15u)&~15u;
    uint8_t *src=(uint8_t *)target+capacity-n;
    read_motion(src,start,n);
    return decompress_lz4_full_inplace(src,packed,target,bytes)==(int)bytes;
}
