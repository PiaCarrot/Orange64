#pragma once
#include "sequence.h"
#include "packet_dma.h"
#include <stdbool.h>

// IWQ1 positions are absolute within scores.bin. Hold just one seekable
// page per mixer player. The final cache lines provide in-place LZ4 room.
enum { SCORE_WINDOW = SCORE_PAGE + 64 };
typedef struct {
    _Alignas(16) uint8_t data[SCORE_WINDOW];
    uint32_t start, size, table, end;
} ScoreFile;

static inline uint32_t score_word(const uint8_t *p) {
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}

static inline bool score_file_open(ScoreFile *f,uint32_t base,unsigned length,
                                   unsigned cue,unsigned count) {
    if(!base || cue>=count || count>length/16 || (length&15))return false;
    read_motion(f->data,base+16*cue,16);
    f->start=base;
    f->size=score_word(f->data+4);
    f->table=score_word(f->data+8);
    f->end=score_word(f->data+12);
    if(score_word(f->data)!=0x49575131 || !f->size || ((f->table|f->end)&15) ||
       f->table<16*count || f->end>length || f->table>=f->end)return false;
    unsigned pages=1+(f->size-1)/SCORE_PAGE;
    return (pages+1)/2 < (f->end-f->table)/16;
}

static inline const uint8_t *score_file_page(ScoreFile *f,size_t offset,size_t bytes) {
    if(offset>=f->size || offset%SCORE_PAGE || !bytes || bytes>SCORE_PAGE ||
       bytes>f->size-offset || (bytes<SCORE_PAGE && offset+bytes!=f->size))return NULL;
    unsigned i=offset/SCORE_PAGE;
    // A single cache line holds two descriptors. Reading it into the retired
    // page keeps the crossfade partner and the stack clear of PI traffic.
    read_motion(f->data,f->start+f->table+(i/2)*16,16);
    const uint8_t *row=f->data+8*(i&1);
    unsigned at=score_word(row), used=score_word(row+4);
    unsigned rows=1+(f->size-1)/(2*SCORE_PAGE);
    if((at&15) || at<f->table+rows*16 || at>=f->end ||
       !used || used>bytes || used>f->end-at)return NULL;
    // Literal tails may have odd lengths. DMA the complete padded line.
    unsigned raw=used==bytes?(bytes+15)&~15u:bytes;
    if(!packet_fetch(f->data,sizeof(f->data),f->start+at,raw,used==bytes?0:used))return NULL;
    return f->data;
}
