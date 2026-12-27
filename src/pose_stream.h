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
    if(__builtin_expect(x<65536,0)) {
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
    if(__builtin_expect(!entry.bits,1)) {
        r->x=x;
        return entry.value;
    }
    unsigned n=entry.bits;
    unsigned v=(x|(1u<<n))&((2u<<n)-1);
    r->x=motion_refill(r,x>>n);
    return (int)(v>>1)^-(int)(v&1);
}

static inline int motion_signed(unsigned x) {
    return (int32_t)(x<<25)>>25;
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
// Shorter streams use finer offsets without growing the 16-bit table.
// The first key follows the entire aligned table. That offset tells us
// how many bytes each step represents, even for legacy 16-byte streams.
static unsigned motion_unit(const uint16_t *index,unsigned n) {
    if(!n || n>=512 || !(index[0]&MOTION_ANCHOR))return 0;
    unsigned bytes=(2*n+17)&~15u;
    for(unsigned step=2;step<=16;step*=2)
        if(step*(index[0]&MOTION_OFFSET)==bytes)return step;
    return 0;
}

static bool motion_index_valid(const uint16_t *index,unsigned n,unsigned stride,unsigned available) {
    unsigned unit=motion_unit(index,n);
    if(!unit || index[n]>=MOTION_ANCHOR || ((index[n]*unit+15)&~15u)>available)return false;
    unsigned depth=0;
    for(unsigned i=0;i<n;i++) {
        unsigned start=index[i]&MOTION_OFFSET;
        unsigned end=index[i+1]&MOTION_OFFSET;
        unsigned size=(end-start)*unit;
        bool checkpoint=index[i]&MOTION_ANCHOR;
        depth=checkpoint?1:depth+1;
        if(end<=start || size<6 || size>stride || (size==stride && !checkpoint) ||
           depth>MOTION_MAX_DEPTH)return false;
    }
    return true;
}

// In v7 each joint can follow the motion of an earlier joint. Add
// (parent now - parent before) to the previous transform. Alternate
// fields leave guard bits for carries. The scale bits stay independent.
static inline uint32_t motion_predict(uint32_t old,uint32_t now,uint32_t before) {
    const uint32_t xz=0xfe03f800u,yt=0x01fc07feu;
    uint32_t a=(old&xz)+(now&xz)+(1u<<18)-(before&xz);
    // The addend and subtrahend are even, so the Y/translation lane
    // also carries the old scale bit through both operations unchanged.
    uint32_t b=(old&~xz)+(now&yt)+(1u<<11)-(before&yt);
    return (a&xz)|(b&~xz);
}

static inline uint32_t motion_shift(MotionReader *r,const MotionCode *book,uint32_t ref) {
    unsigned shift=motion_symbol(r,book);
    return (ref&~2046u)|((ref+(shift<<1))&2046u);
}

// Unrolling the symbol loop at -O3 generated over 24 KiB of code.
// Keep the VR4300 decoder within one aligned page. This also avoids
// a lost fall-through branch in ParaLLEl on certain linker layouts.
#if defined(__mips__) && defined(__GNUC__) && !defined(__clang__)
__attribute__((noinline,aligned(4096),optimize("O2")))
#endif
static bool motion_decode(uint32_t *out,const uint32_t *last,const uint8_t *src,
                          unsigned bytes,unsigned bones,unsigned unit,const uint8_t *links) {
    if(unit<2 || unit>16 || (unit&(unit-1)) || bytes<6 ||
       (bytes&(unit-1)) || bones==0 || bones>90)return false;
    unsigned flags,head;
    uint32_t eyes=0,brow=0;
    if(unit==16) {
        flags=motion_half(src+6);
        eyes=((uint32_t)motion_half(src)<<16)|motion_half(src+2);
        brow=(uint32_t)motion_half(src+4)<<16;
        head=8;
    } else {
        unsigned key=motion_half(src);
        flags=key&63;
        unsigned tag=key>>6;
        head=2;
        if(tag==1023) {
            if(bytes<12)return false;
            eyes=((uint32_t)motion_half(src+2)<<16)|motion_half(src+4);
            brow=(uint32_t)motion_half(src+6)<<16;
            head=8;
        } else if(tag) {
            // Three small selectors, including the atlas bit of each.
            eyes=((tag&7)<<16)|((tag&8u)<<28)|((tag>>4)&3)|((tag&64)<<9);
            brow=((tag&384u)<<9)|((tag&512u)<<22);
        }
    }
    uint32_t state=((uint32_t)motion_half(src+head)<<16)|motion_half(src+head+2);
    // Compact keys have six flag bits. Only linked streams can select
    // the extra profiles, which include the joint skip alphabet.
    if((flags>=48 && (!links || unit==16)) || state<65536)return false;
    MotionReader r={src+head+4,src+bytes,state};
    const uint8_t *profile=motion_profiles[flags];
    const MotionCode *rot=motion_book[profile[0]];
    const MotionCode *trans=motion_book[profile[1]];
    const MotionCode *z=profile[2]?motion_book[profile[2]]:NULL;
    const MotionCode *scale_book=motion_book[links?profile[3]:10];
    uint32_t u=0,v=0,w=0;
    for(unsigned i=0;i<bones;i++) {
        if(last) {
            u=last[3*i];
            v=last[3*i+1];
            w=last[3*i+2];
        }
        if(links && links[i]!=i) {
            unsigned j=3*links[i];
            if(last) {
                u=motion_predict(u,out[j],last[j]);
                v=motion_predict(v,out[j+1],last[j+1]);
                w=motion_predict(w,out[j+2],last[j+2]);
            } else {
                u=out[j];v=out[j+1];w=out[j+2];
            }
        } else if(links && !last)u=v=w=0; // No parent, including the first key's root.
        const MotionCode sc=scale_book[r.x&255];
        r.x=motion_refill(&r,(r.x>>8)*sc.count+sc.rank);
        unsigned code=sc.value;
        if(__builtin_expect(code>=8,0)) {
            if(code==8) {
                u=motion_shift(&r,trans,u);
                v=motion_shift(&r,trans,v);
                w=motion_shift(&r,trans,w);
            }
            out[3*i]=u;out[3*i+1]=v;out[3*i+2]=w;
            continue;
        }
        unsigned k=((u&1)|((v&1)<<1)|((w&1)<<2))^code;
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
    if(r.x!=65536 || r.end-r.at>=(int)unit)return false;
    while(r.at<r.end)if(*r.at++)return false;
    out[3*bones]=eyes;
    out[3*bones+1]=brow;
    return true;
}

enum { POSE_BYTES=1088, POSE_WORDS=POSE_BYTES/4, MOTION_INDEX_BYTES=1024 };
typedef struct {
    // Linked rigs may use the unused end of the directory to keep the
    // first pose's matrix words. Directory and seed never overlap.
    union {
        uint16_t index[MOTION_INDEX_BYTES/2];
        uint32_t directory_words[MOTION_INDEX_BYTES/4];
    };
    uint32_t words[2][POSE_WORDS];
    uint32_t outgoing[POSE_WORDS];
    int key[2],previous;
    uint32_t start;
    unsigned poses,bones,stride;
    uint16_t unit,prefix;
} __attribute__((aligned(16))) MotionCache;
_Static_assert(sizeof(MotionCache)==4320,"Keep the original actor cache budget");
typedef void (*MotionRead)(void *dst,uint32_t pos,unsigned size);

static const uint32_t *motion_seek(MotionCache *cache,unsigned key,uint8_t *scratch,MotionRead fetch);

static inline uint32_t *motion_seed(MotionCache *cache) {
    return cache->directory_words+(MOTION_INDEX_BYTES/4-3*cache->bones);
}

static unsigned motion_open(MotionCache *cache,uint32_t start,unsigned available,
                            unsigned poses,unsigned bones,bool linked,MotionRead fetch) {
    unsigned bytes=(2*poses+17)&~15u;
    // The map and index share one cache-line-aligned read. Store the
    // short map in spare directory space, leaving the pose slots intact.
    unsigned prefix=linked?(bones+17)&~15u:0;
    if(!poses || poses>=512 || !bones || bones>90 || available<bytes+prefix ||
       bytes+prefix>sizeof(cache->index))return 0;
    fetch(cache->index,start,bytes+prefix);
    bool seeded=false;
    if(linked) {
        const uint8_t *p=(const uint8_t *)cache->index;
        seeded=p[1]=='S';
        if(p[0]!=7 || (p[1]!='L' && !seeded) || p[2])return 0;
        if(seeded && bytes+prefix+12*bones>sizeof(cache->index))return 0;
        // A seeded joint may use itself as a sentinel for just the
        // temporal predictor. Never let a link read a future joint.
        for(unsigned i=1;i<bones;i++)if(p[2+i]>i || (!seeded && p[2+i]==i))return 0;
        for(unsigned i=2+bones;i<prefix;i++)if(p[i])return 0;
    }
    uint16_t *index=cache->index+prefix/2;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    for(unsigned i=0;i<=poses;i++)index[i]=__builtin_bswap16(index[i]);
#endif
    unsigned stride=(bones*12+23)&~15u;
    if(!motion_index_valid(index,poses,stride,available-prefix))return 0;
    cache->start=start+prefix;
    cache->prefix=prefix;
    cache->poses=poses;
    cache->bones=bones;
    cache->stride=stride;
    cache->key[0]=cache->key[1]=cache->previous=-1;
    cache->unit=motion_unit(index,poses);
    if(linked && cache->unit==16)return 0;
    if(seeded) {
        // There is no outgoing blend on open. Borrow its aligned line for
        // DMA and leave the decoded first key warm in the playback cache.
        const uint32_t *first=motion_seek(cache,0,(uint8_t *)cache->outgoing,fetch);
        if(!first)return 0;
        memcpy(motion_seed(cache),first,12*bones);
    }
    return prefix+((cache->unit*index[poses]+15)&~15u);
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
    const uint16_t *index=cache->index+cache->prefix/2;
    const uint8_t *links=cache->prefix?(const uint8_t *)cache->index+2:NULL;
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
    unsigned pos=cache->unit*(index[from]&MOTION_OFFSET),until=0;
    const uint8_t *payload=scratch;
    for(int i=from;i<=(int)key;i++) {
        unsigned next=cache->unit*(index[i+1]&MOTION_OFFSET);
        unsigned n=next-pos;
        uint32_t *dst=cache->words[i&1];
        cache->key[i&1]=-1;
        if(n==cache->stride) {
            fetch(dst,cache->start+pos,n);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
            for(unsigned j=0;j<n/4;j++)dst[j]=__builtin_bswap32(dst[j]);
#endif
        } else {
            // Only the first key can be a literal (always an anchor).
            // Batch as many remaining packets as fit in the aligned DMA
            // buffer. Give the decoder only the current packet's bytes.
            if(pos>=until) {
                until=next;
                for(int j=(int)key;j>i;j--) {
                    unsigned end=cache->unit*(index[j+1]&MOTION_OFFSET);
                    if(end-pos<=POSE_BYTES) {
                        until=end;
                        break;
                    }
                }
                fetch(scratch,cache->start+pos,until-pos);
                payload=scratch;
            }
            const uint32_t *base=cache->words[1-(i&1)];
            if(index[i]&MOTION_ANCHOR) {
                // Key zero always decodes independently. Later S anchors
                // use its cached matrices, with no extra seek dependency.
                base=i && links && ((const uint8_t *)cache->index)[1]=='S'
                    ? motion_seed(cache) : NULL;
            }
            if(!motion_decode(dst,base,payload,n,cache->bones,cache->unit,links))return NULL;
            payload+=n;
        }
        cache->key[i&1]=i;
        pos=next;
    }
    return cache->words[key&1];
}
