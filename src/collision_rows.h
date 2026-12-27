#pragma once
#include "world.h"
#include <string.h>

// IWR1. Entries give the offset in cache lines and the unpadded byte count.
// Frequent (gap, width, value) triples use one byte. A short gap followed by
// a (width, value) index costs two. FF escapes to an explicit triple.
enum {
    ROW_DIRECT=128, ROW_PAIRS=16+3*ROW_DIRECT, ROW_INDEX=ROW_PAIRS+2*256,
    ROW_HEADER=(ROW_INDEX+4*DISTRICTS+15)&~15,
    ROW_GRID=WIDTH*HEIGHT
};
_Static_assert(ROW_GRID%16==0 && WIDTH<=255 && HEIGHT<=255,"collision dimensions");

static inline unsigned row_word(const uint8_t *s) {
    return s[0]*256u+s[1];
}

static inline bool collision_index(const uint8_t *head,unsigned length) {
    if(length<ROW_HEADER || memcmp(head,"IWR1",4) || row_word(head+4)!=DISTRICTS ||
       row_word(head+6)!=WIDTH || row_word(head+8)!=HEIGHT || row_word(head+10) ||
       row_word(head+12)*65536u+row_word(head+14)!=length)return false;
    unsigned offset=ROW_HEADER;
    for(unsigned i=0;i<DISTRICTS;i++) {
        const uint8_t *entry=head+ROW_INDEX+4*i;
        unsigned bytes=row_word(entry+2);
        if(row_word(entry)*16!=offset || !bytes || bytes>ROW_GRID)return false;
        offset+=(bytes+15u)&~15u;
    }
    return offset==length;
}

// The DMA owns the last cache lines of the destination. Finish reading all
// patches for a row into a small working row before copying it out. A final
// repeated row may replace the entire remainder of the input in one step.
static inline bool collision_unpack(const uint8_t *head,unsigned bytes,
                                    uint8_t grid[HEIGHT][WIDTH],FieldCell *cells,
                                    unsigned *used) {
    if(!bytes || bytes>ROW_GRID)return false;
    const uint8_t *end=(const uint8_t *)grid+ROW_GRID;
    const uint8_t *p=end-bytes;
    unsigned count=128+*p++;
    if(count>256 || (unsigned)(end-p)<(count-128)*2)return false;
    for(unsigned i=128;i<count;i++) {
        cells[i].tile=*p++;
        cells[i].ground=*p++;
    }
    _Alignas(16) uint8_t row[WIDTH];
    memset(row,' ',WIDTH);
    unsigned x=0,z=0;
    while(p<end) {
        unsigned c=*p++,gap,n,value;
        if(c<ROW_DIRECT) {
            const uint8_t *t=head+16+c*3;
            gap=t[0];n=t[1];value=t[2];
        } else if(c<255) {
            if(p==end)return false;
            const uint8_t *t=head+ROW_PAIRS+2*(*p++);
            gap=c-ROW_DIRECT;n=t[0];value=t[1];
        } else {
            if(end-p<3)return false;
            gap=p[0];n=p[1];value=p[2];p+=3;
        }
        if(n) {
            x+=gap;
            if(x+n>WIDTH || value>=count || z>=HEIGHT)return false;
            memset(row+x,value,n);
            x+=n;
        } else {
            if(!gap || value || z+gap>HEIGHT ||
               (unsigned)(end-p)>(HEIGHT-z-gap)*WIDTH)return false;
            do {memcpy(grid[z++],row,WIDTH);} while(--gap);
            x=0;
        }
    }
    if(z!=HEIGHT)return false;
    *used=count;
    return true;
}

#ifdef __mips__
#include "pose_dma.h"
static inline bool collision_fetch(const uint8_t *book,pi_addr_t file,unsigned district,
                                   uint8_t grid[HEIGHT][WIDTH],FieldCell *cells,
                                   unsigned *used) {
    if(district>=DISTRICTS || ((uintptr_t)grid&15))return false;
    const uint8_t *entry=book+ROW_INDEX+district*4;
    unsigned bytes=row_word(entry+2),span=(bytes+15u)&~15u;
    read_motion((uint8_t *)grid+ROW_GRID-span,file+row_word(entry)*16,span);
    return collision_unpack(book,bytes,grid,cells,used);
}
#endif
