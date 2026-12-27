// Compare every native atlas packet with the original CI4 and RGBA16 data.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t pi_addr_t;
enum { BASE=0x10000000, GUARD=32 };
static uint8_t data[65536+16],raw[65536];
static unsigned length;

static void read_motion(void *dst,pi_addr_t at,unsigned size) {
    assert(size && !(((uintptr_t)dst|at|size)&15));
    assert(at>=BASE && size<=length && at-BASE<=length-size);
    memcpy(dst,data+at-BASE,size);
}
#include "atlas_stream.h"

static unsigned load(const char *path,uint8_t *dst,unsigned capacity) {
    FILE *f=fopen(path,"rb");
    assert(f);
    unsigned n=fread(dst,1,capacity,f);
    assert(n && fgetc(f)==EOF && !ferror(f) && !fclose(f));
    return n;
}

static void check(unsigned n,unsigned stride,unsigned together) {
    static _Alignas(16) uint8_t scratch[sizeof raw+ATLAS_TAIL+2*GUARD];
    unsigned size=together*stride, capacity=size+ATLAS_TAIL;
    for(unsigned i=0;i<n;i+=together) {
        memset(scratch,0x5a,sizeof scratch);
        uint8_t *page=scratch+GUARD;
        assert(!atlas_fetch(page,capacity-1,BASE,length,i,together,stride));
        assert(atlas_fetch(page,capacity,BASE,length,i,together,stride));
        assert(!memcmp(page,raw+i*stride,size));
        for(unsigned j=0;j<GUARD;j++)
            assert(scratch[j]==0x5a && page[capacity+j]==0x5a);
    }
    assert(!atlas_fetch(scratch,capacity,BASE,length,n,1,stride));
    assert(!atlas_fetch(scratch,capacity,BASE,length-16,n-1,1,stride));
    data[8]=data[9]=0xff;
    assert(!atlas_fetch(scratch,capacity,BASE,length,0,together,stride));
}

int main(void) {
    length=load("build/indoors.atl",data,sizeof data);
    assert(load("filesystem/indoors.ci4",raw,sizeof raw)==3*14784);
    check(3,14784,1);
    length=load("build/yambera.atl",data,sizeof data);
    assert(load("filesystem/yambera.bin",raw,sizeof raw)==65536);
    check(2,32768,2);
    puts("Three room banks and both Yambera halves verified in-place with guard bytes");
    return 0;
}
