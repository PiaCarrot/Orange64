// Host-side exercise of the same cache, integer predictors and rANS decoder
// used by monsters.c. The optional reference is the unmodified v4 bank.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pose_stream.h"

static MotionCache cache;
static uint8_t *bank,*reference,scratch[POSE_BYTES] __attribute__((aligned(16)));
static size_t bank_bytes,ref_bytes;
static unsigned transfers,peak;
static uint32_t sum=0xffffffffu;

static uint8_t *load(const char *name,size_t *size) {
    FILE *f=fopen(name,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    assert(n>0 && !fseek(f,0,SEEK_SET));
    *size=(size_t)n;
    uint8_t *b=malloc(*size);
    assert(b && fread(b,1,*size,f)==*size);
    assert(!fclose(f));
    return b;
}

static void fetch(void *dst,uint32_t offset,unsigned n) {
    assert(!(((uintptr_t)dst|offset|n)&15));
    assert(offset<=bank_bytes && n && n<=bank_bytes-offset);
    transfers++;
    memcpy(dst,bank+offset,n);
}

static void checksum(uint8_t x) {
    sum^=x;
    for(int i=0;i<8;i++)sum=(sum>>1)^((sum&1)?0xedb88320u:0);
}

static void malformed(void) {
    uint16_t index[]={MOTION_ANCHOR|1,2,3,4,5,6};
    assert(!motion_index_valid(index,5,32,96));
    index[4]|=MOTION_ANCHOR;
    assert(motion_index_valid(index,5,32,96));
    assert(!motion_index_valid(index,5,32,95));
    assert(!motion_index_valid(index,5,16,96));
    index[0]=1;
    assert(!motion_index_valid(index,5,32,96));
    index[0]|=MOTION_ANCHOR;
    index[1]=1;
    assert(!motion_index_valid(index,5,32,96));
    uint8_t b[32]={0};
    assert(!motion_decode(cache.words[0],NULL,b,15,1));
    assert(!motion_decode(cache.words[0],NULL,b,16,1));
    b[8]=1;b[7]=48;
    assert(!motion_decode(cache.words[0],NULL,b,16,1));
    b[7]=0;
    assert(!motion_decode(cache.words[0],NULL,b,16,90));
}

int main(int argc,char **argv) {
    assert(argc==2 || argc==3);
    malformed();
    bank=load(argv[1],&bank_bytes);
    if(argc==3)reference=load(argv[2],&ref_bytes);
    unsigned start,n,bones,length,ref,models=0,poses=0;
    while(scanf("%u%u%u%u%u",&start,&length,&n,&bones,&ref)==5) {
        assert(length==motion_open(&cache,start,length,n,bones,fetch));
        assert(!motion_seek(&cache,n,scratch,fetch));
        unsigned stride=cache.stride;
        uint32_t *expanded=calloc(n,stride);
        assert(expanded);
        for(int pass=0;pass<3;pass++)for(unsigned k=0;k<n;k++) {
            unsigned key=pass==0?k:pass==1?n-1-k:((k*37+13)%n);
            if(pass==1)cache.key[0]=cache.key[1]=-1;
            transfers=0;
            const uint32_t *words=motion_seek(&cache,key,scratch,fetch);
            assert(words && transfers<=MOTION_MAX_DEPTH);
            if(pass==0)assert(transfers==1);
            if(transfers>peak)peak=transfers;
            transfers=0;
            assert(words==motion_seek(&cache,key,scratch,fetch) && transfers==0);
            unsigned count=bones*3+2;
            uint32_t *line=expanded+key*(stride/4);
            if(!pass) {
                memcpy(line,words,count*4);
                if(reference)assert(ref+key*stride+stride<=ref_bytes);
                for(unsigned j=0;j<stride;j++) {
                    uint8_t v=line[j/4]>>(24-8*(j&3));
                    checksum(v);
                    if(reference)assert(v==reference[ref+key*stride+j]);
                }
            } else assert(!memcmp(line,words,count*4));
        }
        // The idle-to-action blend must not evict the new pair or read
        // the old frame again after seeking across a checkpoint.
        assert(motion_seek(&cache,0,scratch,fetch));
        motion_keep(&cache,0);
        assert(cache.previous==0);
        assert(motion_seek(&cache,n-1,scratch,fetch));
        transfers=0;
        assert(!memcmp(cache.outgoing,expanded,(3*bones+2)*4));
        assert(motion_seek(&cache,n-1,scratch,fetch) && transfers==0);
        free(expanded);
        models++;
        poses+=n;
    }
    assert(feof(stdin) && models && poses);
    printf("%u %u %08x %u\n",models,poses,~sum,peak);
    free(bank);
    free(reference);
}
