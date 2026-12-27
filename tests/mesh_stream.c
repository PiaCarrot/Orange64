// Check the exact bytes the RSP consumes. This fixture uses a 3-vertex
// joint followed by a singleton and a 2-vertex joint, with an odd strip.
#include "mesh_stream.h"
#include <assert.h>
#include <stdio.h>

enum { N=6, PAIRED=4, INDICES=7, VERTS=N*16, LIVE=(2*N-PAIRED)*16,
       FROM=VERTS+2*INDICES, TO=LIVE+2*INDICES };
static const uint8_t order[INDICES]={3,1,4,0x85,0,1,2};

static void fixture(uint8_t *in) {
    memset(in,0,FROM);
    for(unsigned j=0;j<N;j++) {
        for(unsigned k=0;k<8;k++)in[j*8+k]=1+8*j+k;
        for(unsigned k=0;k<2;k++) {
            in[8*N+2*j+k]=0x40+4*j+2*k;
            in[10*N+2*j+k]=0x41+4*j+2*k;
        }
    }
    const uint8_t tags[]={161,163,160,161,162,162};
    memcpy(in+12*N,tags,sizeof(tags));
    unsigned last=0;
    for(unsigned j=0;j<INDICES;j++) {
        in[VERTS+INDICES+j]=((order[j]-last)&63)|(order[j]&128);
        last=order[j]&63;
    }
}

static void reflect_row(uint8_t *p,unsigned axis) {
    // Independent halfword arithmetic for the 64-bit packed operation.
    unsigned a=axis==MESH_MIRROR_X?0:4;
    unsigned shift=axis==MESH_MIRROR_X?11:0;
    uint16_t value=-(p[a]*256+p[a+1]);
    uint16_t normal=p[6]*256+p[7];
    unsigned f=(normal>>shift)&31;
    normal^=(f^(-f&31))<<shift;
    p[a]=value>>8; p[a+1]=(uint8_t)value;
    p[6]=normal>>8; p[7]=(uint8_t)normal;
}

static void compare(unsigned gap,unsigned axis) {
    uint8_t room[TO+FROM+64] __attribute__((aligned(16)));
    memset(room,0xa5,sizeof(room));
    uint8_t *out=room+16,*in=out+gap;
    fixture(in);
    if(axis) {
        // Exercise both members of a pair and both singleton paths.
        memmove(in+12*N+1,in+12*N,6);
        in[12*N]=0xb4;
        for(unsigned j=0;j<N;j++)if(0xb4&(128>>j))reflect_row(in+8*j,axis);
        // Two pairs: (-2,+3) and (+1,+1), with a restart between them.
        const uint8_t codes[]={3,0x44,0x81,0x3b,0x40};
        memset(in+VERTS,0,2*INDICES);
        in[VERTS]=2;
        memcpy(in+FROM-sizeof(codes),codes,sizeof(codes));
    }
    assert(mesh_unpack(out,in,N,PAIRED|axis,INDICES,3));
    const unsigned index[]={0,1,2,4,6,7};
    for (unsigned i=0;i<N;i++) {
        unsigned v=index[i], k=v/2*32;
        for(unsigned b=0;b<8;b++)assert(out[k+(v%2)*8+b]==1+8*i+b);
        for(unsigned b=0;b<4;b++)assert(out[k+24+(v%2)*4+b]==0x40+4*i+b);
    }
    assert(out[19]==161 && out[23]==163);
    assert(out[32+19]==255 && out[32+23]==0);
    assert(out[64+19]==160 && out[64+23]==161);
    assert(out[96+19]==162 && out[96+23]==162);
    for(unsigned i=0;i<INDICES;i++) {
        assert(out[LIVE+2*i]==(order[i]&128));
        assert(out[LIVE+2*i+1]==(order[i]&63));
    }
    for(unsigned i=0;i<16;i++)assert(room[i]==0xa5 && in[FROM+i]==0xa5);
}

static void reject(unsigned pos,unsigned value) {
    uint8_t in[FROM] __attribute__((aligned(8)));
    uint8_t out[TO+16] __attribute__((aligned(8)));
    fixture(in);
    in[pos]=value;
    memset(out,0xac,sizeof(out));
    assert(!mesh_unpack(out,in,N,PAIRED,INDICES,3));
    for(unsigned i=TO;i<sizeof(out);i++)assert(out[i]==0xac);
}

static void reflected_limits(unsigned axis) {
    static const uint16_t values[]={0,1,0x7fff,0x8000,0x8001,0xffff};
    uint8_t in[FROM] __attribute__((aligned(8)));
    uint8_t out[TO] __attribute__((aligned(8)));
    fixture(in);
    memmove(in+12*N+1,in+12*N,6);
    in[12*N]=128;
    for(unsigned i=0;i<sizeof(values)/sizeof(values[0]);i++)for(unsigned j=0;j<32;j++) {
        in[0]=in[4]=values[i]>>8;
        in[1]=in[5]=(uint8_t)values[i];
        in[6]=(j<<3)|5;
        in[7]=0x60|j;
        uint8_t expected[8];
        memcpy(expected,in,8);
        reflect_row(expected,axis);
        assert(mesh_unpack(out,in,N,PAIRED|axis,INDICES,3));
        assert(!memcmp(out,expected,8));
    }
}

static void full_strip(void) {
    // No input/output gap, maximum length, all paired. Alternating
    // (+1,+1) and (-1,-1) exercises the very last overlapping read.
    uint8_t block[64+2*288] __attribute__((aligned(8)))={[48]=160,164,[64]=144};
    for(unsigned i=0;i<144;i++)block[64+288+144+i]=(i&1)?0x50:0x40;
    assert(mesh_unpack(block,block,4,4,288,1));
    const uint8_t expected[]={1,2,1,0};
    for(unsigned i=0;i<288;i++) {
        assert(!block[64+2*i]);
        assert(block[65+2*i]==expected[i&3]);
    }
}

int main(void) {
    const unsigned axes[]={0,MESH_MIRROR_X,MESH_MIRROR_Z};
    for(unsigned i=0;i<3;i++) {
        compare(TO-FROM,axes[i]);
        compare(TO-FROM+8,axes[i]);
        compare(TO+2,axes[i]);
    }
    reflected_limits(MESH_MIRROR_X);
    reflected_limits(MESH_MIRROR_Z);
    full_strip();
    reject(12*N,159);
    reject(12*N,163);
    reject(12*N+1,160);
    reject(12*N+1,167);
    reject(12*N+1,166);
    reject(12*N+5,161);
    reject(VERTS,1); // pair count does not match the literal stream
    reject(VERTS,4); // seven indices cannot hold four pairs
    reject(VERTS+INDICES,64);
    reject(VERTS+INDICES,6);
    reject(FROM-1,62);
    uint8_t a[TO] __attribute__((aligned(8)));
    uint8_t b[TO] __attribute__((aligned(8)));
    fixture(b);
    assert(!mesh_unpack(a,b+1,6,4,7,3));
    assert(!mesh_unpack(a+1,b,6,4,7,3));
    assert(!mesh_unpack(a,b,55,4,7,3));
    assert(!mesh_unpack(a,b,6,5,7,3));
    assert(!mesh_unpack(a,b,6,8,7,3));
    assert(!mesh_unpack(a,b,6,4,289,3));
    assert(!mesh_unpack(a,b,6,4|MESH_MIRROR,7,3));
    assert(!mesh_unpack(a,b,1,MESH_MIRROR_X,7,3));
    puts("Filtered mesh, singleton, strip restart, overlap and invalid packets verified");
}
