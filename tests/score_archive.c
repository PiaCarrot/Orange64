// Run the production seek code with a bounds-checked ROM and the host LZ4
// reader. Odd tails, two simultaneous players and backward loops are legal.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t pi_addr_t;
enum { START = 0x10000000 };
static uint8_t *bank;
static unsigned length;

static void read_motion(void *dst,uint32_t source,unsigned bytes) {
    assert(!(((uintptr_t)dst|source|bytes)&15));
    assert(source>=START && bytes<=length && source-START<=length-bytes);
    memcpy(dst,bank+source-START,bytes);
}
#include "score_archive.h"

static const char *const names[]={
#define CUE(tag,title,source) "filesystem/" title ".mid",
#include "scores.def"
#undef CUE
};
enum { COUNT=sizeof(names)/sizeof(*names) };
static uint8_t *read_file(const char *path,unsigned *size) {
    FILE *f=fopen(path,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    assert(n>0 && !fseek(f,0,SEEK_SET));
    uint8_t *data=malloc(n);
    assert(data && fread(data,n,1,f)==1 && !fclose(f));
    *size=n;
    return data;
}

static void invalid(void) {
    ScoreFile f;
    assert(!score_file_open(&f,0,length,0,COUNT));
    assert(!score_file_open(&f,START,length,COUNT,COUNT));
    assert(!score_file_open(&f,START,length-1,0,COUNT));
    for(unsigned offset=0;offset<16;offset+=4) {
        uint8_t keep[4];
        memcpy(keep,bank+offset,4);
        memset(bank+offset,0xff,4);
        assert(!score_file_open(&f,START,length,0,COUNT));
        memcpy(bank+offset,keep,4);
    }
    assert(score_file_open(&f,START,length,0,COUNT));
    unsigned n=f.size<SCORE_PAGE?f.size:SCORE_PAGE;
    assert(!score_file_page(&f,1,n) && !score_file_page(&f,f.size,n));
    assert(!score_file_page(&f,0,0) && !score_file_page(&f,0,n-1));
    for(unsigned i=f.table;i<f.table+8;i+=4) {
        uint8_t keep[4];
        memcpy(keep,bank+i,4);
        memset(bank+i,0xff,4);
        assert(!score_file_page(&f,0,n));
        memcpy(bank+i,keep,4);
    }
}

int main(int argc,char **argv) {
    assert(argc==2);
    bank=read_file(argv[1],&length);
    invalid();
    unsigned total=0,pages=0;
    ScoreFile tracks[2]={0},previous={0};
    for(unsigned i=0;i<COUNT;i++) {
        unsigned bytes;
        uint8_t *source=read_file(names[i],&bytes);
        ScoreFile *f=&tracks[i&1];
        assert(score_file_open(f,START,length,i,COUNT) && f->size==bytes);
        unsigned count=1+(bytes-1)/SCORE_PAGE;
        uint32_t start=f->table,end=f->end;
        for(unsigned j=0;j<2*count;j++) {
            unsigned pos=(j<count?j:(2*count-1-j))*SCORE_PAGE;
            unsigned n=bytes-pos<SCORE_PAGE?bytes-pos:SCORE_PAGE;
            const uint8_t *p=score_file_page(f,pos,n);
            assert(p && !memcmp(p,source+pos,n));
            assert(f->start==START && f->table==start && f->end==end && f->size==bytes);
            if(i)assert(!memcmp(&tracks[1-(i&1)],&previous,sizeof(previous)));
        }
        memcpy(&previous,f,sizeof(previous));
        pages+=count;
        total+=bytes;
        free(source);
    }
    printf("%u scores, %u pages, %u identical bytes forward and backward\n",COUNT,pages,total);
    free(bank);
    return 0;
}
