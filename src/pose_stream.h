#pragma once
// Lossless rANS stream shared by the N64 and host verifier. The decoded
// words have exactly the v4 layout consumed by the skinning code.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { MOTION_MAX_DEPTH=4, MOTION_ANCHOR=0x8000, MOTION_OFFSET=0x7fff };
typedef struct {
    uint8_t count, rank;
    int8_t value;
    uint8_t bits;
} MotionCode;
#include "motion_tables.inc"

typedef struct {
    const uint8_t *at,*end;
    uint32_t x;
} MotionReader;

static inline uint16_t motion_half(const uint8_t *p) {
    uint16_t n;
    memcpy(&n,p,2);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    n=__builtin_bswap16(n);
#endif
    return n;
}

static inline uint32_t motion_refill(MotionReader *r,uint32_t x) {
    if(x<65536) {
        if(__builtin_expect(r->at>=r->end,0))return 0;
        x=(x<<16)|motion_half(r->at);
        r->at+=2;
    }
    return x;
}

static inline int motion_symbol(MotionReader *r,const MotionCode *book) {
    uint32_t x=r->x;
    const MotionCode entry=book[x&255];
    x=motion_refill(r,(x>>8)*entry.count+entry.rank);
    if(!entry.bits) {
        r->x=x;
        return entry.value;
    }
    unsigned n=entry.bits;
    unsigned v=(1u<<n)|(x&((1u<<n)-1));
    r->x=motion_refill(r,x>>n);
    return (int)(v>>1)^-(int)(v&1);
}

static inline int motion_signed(int x) {
    return ((x+64)&127)-64;
}

static inline uint32_t motion_row(MotionReader *reader,const MotionCode *r,const MotionCode *t,
                                  uint32_t ref,unsigned index) {
    unsigned a=(ref>>25)+motion_symbol(reader,r);
    unsigned b=(ref>>18)+motion_symbol(reader,r);
    unsigned c=(ref>>11)+motion_symbol(reader,r);
    unsigned pos=(ref>>1)+motion_symbol(reader,t);
    return (a<<25)|((b&127)<<18)|((c&127)<<11)|((pos&1023)<<1)|(index&1);
}

// Descriptors and motion start on a PI boundary. An independent sample
// uses the preceding bone. A dependent one uses the corresponding bone in
// the previous key. Never follow more than three links from a random seek.
static bool motion_index_valid(const uint16_t *index,unsigned n,unsigned stride,unsigned available) {
    if(!n || n>=512 || index[0]!=(MOTION_ANCHOR|((2*n+17)>>4)) ||
       index[n]>=MOTION_ANCHOR || index[n]*16u>available)return false;
    unsigned depth=0;
    for(unsigned i=0;i<n;i++) {
        unsigned start=index[i]&MOTION_OFFSET;
        unsigned end=index[i+1]&MOTION_OFFSET;
        unsigned size=(end-start)*16;
        bool checkpoint=index[i]&MOTION_ANCHOR;
        depth=checkpoint?1:depth+1;
        if(end<=start || size>stride || (size==stride && !checkpoint) || depth>MOTION_MAX_DEPTH)return false;
    }
    return true;
}

static bool motion_decode(uint32_t *out,const uint32_t *last,const uint8_t *src,
                          unsigned bytes,unsigned bones) {
    if(bytes<16 || (bytes&15) || bones==0 || bones>90)return false;
    unsigned flags=motion_half(src+6);
    uint32_t state=((uint32_t)motion_half(src+8)<<16)|motion_half(src+10);
    if(flags>=48 || state<65536)return false;
    MotionReader r={src+12,src+bytes,state};
    const MotionCode *rot=motion_book[flags&3];
    const MotionCode *trans=motion_book[6+(flags>>2&3)];
    const MotionCode *z=flags<16?NULL:motion_book[3+(flags>>4)];
    uint32_t u=0,v=0,w=0;
    for(unsigned i=0;i<bones;i++) {
        if(last) {
            u=last[3*i];
            v=last[3*i+1];
            w=last[3*i+2];
        }
        unsigned k=((u&1)|((v&1)<<1)|((w&1)<<2))^motion_symbol(&r,motion_book[10]);
        u=motion_row(&r,rot,trans,u,k);
        v=motion_row(&r,rot,trans,v,k>>1);
        if(z) {
            // Restore the third basis vector with the *stored* signed
            // error. The predictor never rounds an authored value away.
            static const int16_t factor[]={65,88,117,155,205,282,390,521};
            int a=motion_signed(u>>25),b=motion_signed(u>>18),c=motion_signed(u>>11);
            int d=motion_signed(v>>25),e=motion_signed(v>>18),f=motion_signed(v>>11);
            int scale=factor[k];
            unsigned x0=(((b*f-c*e)*scale+2048)>>12)+motion_symbol(&r,z);
            unsigned x1=(((c*d-a*f)*scale+2048)>>12)+motion_symbol(&r,z);
            unsigned x2=(((a*e-b*d)*scale+2048)>>12)+motion_symbol(&r,z);
            unsigned pos=(w>>1)+motion_symbol(&r,trans);
            w=(x0<<25)|((x1&127)<<18)|((x2&127)<<11)|((pos&1023)<<1)|(k>>2);
        } else w=motion_row(&r,rot,trans,w,k>>2);
        out[3*i]=u;
        out[3*i+1]=v;
        out[3*i+2]=w;
    }
    if(r.x!=65536 || r.end-r.at>=16)return false;
    while(r.at<r.end)if(*r.at++)return false;
    out[3*bones]=((uint32_t)motion_half(src)<<16)|motion_half(src+2);
    out[3*bones+1]=(uint32_t)motion_half(src+4)<<16;
    return true;
}

enum { POSE_BYTES=1088, POSE_WORDS=POSE_BYTES/4 };
typedef struct {
    uint16_t index[512];
    uint32_t words[2][POSE_WORDS];
    uint32_t outgoing[POSE_WORDS];
    int key[2],previous;
    uint32_t start;
    unsigned poses,bones,stride;
} __attribute__((aligned(16))) MotionCache;
typedef void (*MotionRead)(void *dst,uint32_t pos,unsigned size);

static unsigned motion_open(MotionCache *cache,uint32_t start,unsigned available,
                            unsigned poses,unsigned bones,MotionRead fetch) {
    unsigned bytes=(2*poses+17)&~15u;
    if(!poses || poses>=512 || !bones || bones>90 || available<bytes)return 0;
    fetch(cache->index,start,bytes);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    for(unsigned i=0;i<=poses;i++)cache->index[i]=__builtin_bswap16(cache->index[i]);
#endif
    unsigned stride=(bones*12+23)&~15u;
    if(!motion_index_valid(cache->index,poses,stride,available))return 0;
    cache->start=start;
    cache->poses=poses;
    cache->bones=bones;
    cache->stride=stride;
    cache->key[0]=cache->key[1]=cache->previous=-1;
    return 16u*cache->index[poses];
}

// Hold the outgoing key across the three blend frames. Otherwise the
// old action can evict two fresh samples and force a cold seek on each
// blend. Keep the two sequential lines dedicated to the new action.
static void motion_keep(MotionCache *cache,unsigned key) {
    if(key>=cache->poses || cache->previous==(int)key ||
       cache->key[key&1]!=(int)key)return;
    memcpy(cache->outgoing,cache->words[key&1],(cache->bones*3+2)*4);
    cache->previous=(int)key;
}

// Sequential animation normally decodes zero or one new key. For a cold
// seek walk back to the nearest checkpoint or the cached previous key.
// Neither cache line can be in use by the RSP. It only sees final matrices.
static const uint32_t *motion_seek(MotionCache *cache,unsigned key,uint8_t *scratch,MotionRead fetch) {
    if(key>=cache->poses)return NULL;
    const uint16_t *index=cache->index;
    int from=(int)key;
    for(;;) {
        if(cache->key[from&1]==from) {
            if((unsigned)from==key)return cache->words[from&1];
            from++;
            break;
        }
        if(index[from]&MOTION_ANCHOR)break;
        from--;
    }
    for(int i=from;i<=(int)key;i++) {
        unsigned pos=16u*(index[i]&MOTION_OFFSET);
        unsigned n=16u*(index[i+1]&MOTION_OFFSET)-pos;
        uint32_t *dst=cache->words[i&1];
        cache->key[i&1]=-1;
        if(n==cache->stride) {
            fetch(dst,cache->start+pos,n);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
            for(unsigned j=0;j<n/4;j++)dst[j]=__builtin_bswap32(dst[j]);
#endif
        } else {
            fetch(scratch,cache->start+pos,n);
            const uint32_t *base=index[i]&MOTION_ANCHOR?NULL:cache->words[1-(i&1)];
            if(!motion_decode(dst,base,scratch,n,cache->bones))return NULL;
        }
        cache->key[i&1]=i;
    }
    return cache->words[key&1];
}
