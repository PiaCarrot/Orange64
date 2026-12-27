#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "coach_stream.h"

typedef uintptr_t pi_addr_t;
static void read_motion(void *ptr,pi_addr_t src,unsigned size) {
    assert(!(((uintptr_t)ptr|src|size)&15));
    memcpy(ptr,(const void *)src,size);
}
#include "packet_dma.h"

static unsigned be32(const uint8_t *p) {
    return (coach_half(p)<<16) | coach_half(p+2);
}

static void reject_bad_batches(void) {
    // One triangle and an 8-byte sentinel, then 8 bytes of alignment.
    uint8_t mesh[80]={0,3,0,1,0,2,0,3};
    mesh[60]=mesh[61]=1;
    const uint8_t bad[][2]={
        {0,1},{0,23},{1,0},{1,55},{3,0},{3,2},{5,3},{7,2},{6,2},
        {56,2},{59,3},{59,64},{64,1},{79,1}
    };
    uint8_t copy[sizeof(mesh)];
    for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++) {
        memcpy(copy,mesh,sizeof(mesh));
        copy[bad[i][0]]=bad[i][1];
        assert(!coach_restore(copy,sizeof(copy)));
    }
    for(unsigned i=0;i<sizeof(mesh);i++) {
        memcpy(copy,mesh,sizeof(mesh));
        assert(!coach_restore(copy,i));
    }
    assert(coach_restore(mesh,sizeof(mesh)));
    assert(mesh[59]==1 && mesh[61]==2);
}

int main(void) {
    reject_bad_batches();
    _Alignas(16) static uint8_t block[32768],raw[32768],room[32768+32];
    uint8_t row[12];
    unsigned total=0,read;
    while((read=fread(row,1,sizeof(row),stdin))) {
        assert(read==sizeof(row));
        unsigned mesh=be32(row),n=be32(row+4),size=be32(row+8);
        assert(n && n<=sizeof(block) && size<=sizeof(raw));
        assert(size==mesh || size==mesh+4096);
        assert(fread(block,1,n,stdin)==n && fread(raw,1,size,stdin)==size);
        unsigned cap=packet_room(size,n);
        assert(cap<=sizeof(room)-32);
        memset(room,0x5a,cap+32);
        uint8_t *data=room+16;
        assert(packet_fetch(data,cap,(uintptr_t)block,size,n));
        assert(coach_restore(data,mesh));
        assert(!memcmp(data,raw,size));
        for(int i=0;i<16;i++)assert(room[i]==0x5a && data[cap+i]==0x5a);
        total++;
    }
    assert(total && feof(stdin) && !ferror(stdin));
    printf("%u trainer packets and bounds checks passed\n",total);
    return 0;
}
