#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

// The packer writes the lookup table in this byte order. No pointers or
// native multi-byte fields, so the host exercises the cartridge decoder.
enum { GROUND_BITS=10, GROUND_HOME=15, GROUND_SHORE=12,
       GROUND_PLANE=(GROUND_HOME*8+4)*(GROUND_HOME*8+2),
       GROUND_SECTOR=8*2048 };
typedef struct { uint8_t bits,kind; int8_t a,b; } GroundCode;
typedef struct {
    uint8_t control[1<<GROUND_BITS], columns[1<<GROUND_BITS];
    uint8_t next[128][16];
} GroundPredict;
typedef struct {
    union {
        GroundCode code[1<<GROUND_BITS];
        GroundPredict predict;
    };
    uint8_t ink[256];
} GroundBook;
_Static_assert(sizeof(GroundBook)==4352,"IWG2 table layout");

static inline bool ground_book_valid(const GroundBook *book) {
    if(book->ink[0])return false;
    if(book->predict.control[0]&128) {
        const GroundPredict *p=&book->predict;
        // Check eight controls at once while opening the district.
        // Lengths are 1..10 in the low nibble. Biasing a lane by
        // 127-10 sets its high bit for values above ten. Marked control
        // bytes also allow up to five escape kinds (5 << 4 = 64+16).
        const uint64_t one=0x0101010101010101ull,sign=128*one,bias=(127-GROUND_BITS)*one;
        uint64_t bad=0;
        for(unsigned i=0;i<sizeof(p->control);i+=8) {
            uint64_t codes;
            __builtin_memcpy(&codes,p->control+i,8);
            uint64_t lengths=codes&(15*one);
            bad|=(lengths-one)|(lengths+bias);
            bad|=((codes&(127*one))+bias)-((codes&sign)>>1)-((codes&sign)>>3);
        }
        // A validated row always leads to another valid row.
        const uint8_t *rows=(const uint8_t *)p->next;
        for(unsigned i=0;i<sizeof(p->next);i+=8) {
            uint64_t word;
            __builtin_memcpy(&word,rows+i,8);
            bad|=word;
        }
        return !(bad&sign);
    }
    for(unsigned i=0;i<(1u<<GROUND_BITS);i++) {
        GroundCode c=book->code[i];
        if(!c.bits || c.bits>GROUND_BITS || c.kind>4)return false;
    }
    return true;
}

static inline unsigned ground_word(const uint8_t *src) {
    return ((unsigned)src[0]<<8)|src[1];
}

// Far images from an island without an open window use the directory
// indexed backwards from its end. One 8-byte-aligned read covers the
// seventeen offsets needed for sixteen consecutive page numbers.
enum {
    GROUND_INDEX_PAGES=16, GROUND_INDEX_SLOTS=4,
    GROUND_INDEX_READ=(2*(GROUND_INDEX_PAGES+1)+7)&~7,
    GROUND_INDEX_STRIDE=(GROUND_INDEX_READ+15)&~15,
    GROUND_INDEX_BYTES=GROUND_INDEX_STRIDE*GROUND_INDEX_SLOTS,
    GROUND_INDEX_BASE=(GROUND_PLANE-GROUND_INDEX_BYTES)&~15
};
_Static_assert(GROUND_INDEX_BASE>=(8*GROUND_SHORE+4)*(8*GROUND_SHORE+2) &&
               GROUND_INDEX_BASE>=1024 && GROUND_INDEX_BASE+GROUND_INDEX_BYTES<=GROUND_PLANE,
               "Far directory samples must fit outside the shore plane and far DMA");

typedef struct {uint32_t address[GROUND_INDEX_SLOTS];} GroundIndex;
static inline void ground_index_clear(GroundIndex *cache) {
    memset(cache,0,sizeof(*cache));
}
static inline const uint8_t *ground_offset_pair(GroundIndex *cache,uint8_t *plane,
        uint32_t end,unsigned available,unsigned page,
        void (*fetch)(uint8_t *dst,uint32_t address,unsigned size)) {
    if(!page || page>=available/2 || (available&15) || end<=available)return NULL;
    unsigned group=(page-1)/GROUND_INDEX_PAGES;
    unsigned slot=group%GROUND_INDEX_SLOTS;
    unsigned skip=2*GROUND_INDEX_PAGES*group;
    // A short last group may start right at the home file's directory.
    unsigned size=available-skip;
    if(size>GROUND_INDEX_READ)size=GROUND_INDEX_READ;
    unsigned back=skip+size;
    uint32_t address=end-back;
    uint8_t *line=plane+GROUND_INDEX_BASE+slot*GROUND_INDEX_STRIDE;
    if(cache->address[slot]!=address) {
        fetch(line,address,size);
        cache->address[slot]=address;
    }
    return line+(back-2*page);
}

// A vertical copy ends with a CI8 pixel, not a rank. The predictor needs
// that pixel's successor row. Cache this inverse once per resident book.
static inline void ground_rows(const GroundBook *book,uint8_t rows[256]) {
    memset(rows,0,256);
    for(unsigned i=0;i<256;i++)rows[book->ink[i]]=i&127;
    rows[0]=0; // Unused ink slots are also zero.
}

static inline bool ground_span(const uint8_t **literals,const uint8_t *stop,
                               uint8_t **write,const uint8_t *end,unsigned pairs) {
    const uint8_t *p=*literals;
    if(!pairs) {
        if(p==stop)return false;
        pairs=*p++;
        if(pairs==255) {
            if(stop-p<2)return false;
            pairs=p[0]|((unsigned)p[1]<<8);
            p+=2;
        }
        ++pairs;
    }
    unsigned n=pairs*2;
    if(n>(unsigned)(end-*write))return false;
    memset(*write,0,n);
    *write+=n;
    *literals=p;
    return true;
}

// The bitstream and the literal bytes share a DMA. Refill by halfwords,
// consuming one prefix for a pair of texels, or an entire empty span.
// Each row contains the sixteen likeliest neighbors of a common color.
// The packer keeps a rare color's literal rank in the upper half. Its
// low seven bits select a row with similar transitions for the next pair.
static __attribute__((noinline)) bool ground_predict(const GroundBook *book,const uint8_t *src,
                                 const uint8_t *codes_end,const uint8_t *stop,
                                 uint8_t *plane,uint8_t *end,unsigned width,const uint8_t *rows) {
    const uint8_t *first=plane;
    const uint8_t *lit=codes_end;
    const GroundPredict *p=&book->predict;
    unsigned bits=0,prev=0;
    int shift=-GROUND_BITS;
    while(plane!=end) {
        if(shift<0) {
            if(src==codes_end)return false;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
            typedef uint16_t Pair __attribute__((may_alias));
            bits=(bits<<16)|*(const Pair *)src;
#else
            bits=(bits<<16)|ground_word(src);
#endif
            src+=2;
            shift+=16;
        }
        unsigned key=(bits>>shift)&((1<<GROUND_BITS)-1);
        int ctrl=(int8_t)p->control[key];
        unsigned pair=p->columns[key];
        if(__builtin_expect(ctrl>=0,1)) {
            unsigned a=p->next[prev][pair>>4];
            prev=p->next[a][pair&15];
            shift-=ctrl;
            plane[0]=book->ink[a];
            plane[1]=book->ink[prev];
            plane+=2;
            continue;
        }
        unsigned kind=(ctrl>>4)&7;
        shift-=ctrl&15;
        if(kind==4) {
            if(!ground_span(&lit,stop,&plane,end,pair))return false;
            prev=0;
            continue;
        }
        if(kind==5) {
            if(!pair) {
                if(lit==stop || !*lit)return false;
                pair=*lit++;
            }
            unsigned bytes=pair*2;
            if((unsigned)(plane-first)<width || bytes>width || (unsigned)(end-plane)<bytes)
                return false;
            // Both rows start at an even address. Most matches span one
            // or two halfwords, so keep them out of the libc copy path.
            typedef uint16_t PixelPair __attribute__((may_alias));
            const PixelPair *from=(const PixelPair *)(plane-width);
            PixelPair *to=(PixelPair *)plane;
            do { *to++=*from++; } while(--pair);
            plane+=bytes;
            prev=rows[plane[-1]];
            continue;
        }
        if((kind&1) && lit==stop)return false;
        unsigned a=kind&1 ? *lit++ : p->next[prev][pair>>4];
        if((kind&2) && lit==stop)return false;
        unsigned b=kind&2 ? *lit++ : p->next[a&127][pair&15];
        plane[0]=book->ink[a];
        plane[1]=book->ink[b];
        plane+=2;
        prev=b&127;
    }
    unsigned unused=shift+GROUND_BITS+8*(unsigned)(codes_end-src);
    return lit==stop && unused>=16 && unused<32;
}

static inline bool ground_decode_rows(const GroundBook *book,const uint8_t *src,
                                 unsigned size,uint8_t *plane,unsigned rate,const uint8_t *rows) {
    if((rate!=GROUND_HOME && rate!=GROUND_SHORE) || size<2)return false;
    unsigned split=ground_word(src);
    unsigned total=(rate*8+4)*(rate*8+2);
    if(!split) {
        if(size!=total+2)return false;
        memcpy(plane,src+2,total);
        return true;
    }
    if(split<6 || split>size || (split&1) || ground_word(src+split-2))return false;
    const uint8_t *const stop=src+size,*const codes_end=src+split;
    const uint8_t *lit=codes_end;
    uint8_t *const end=plane+total;
    src+=2;
    if(book->predict.control[0]&128)
        return ground_predict(book,src,codes_end,stop,plane,end,rate*8+4,rows);
    // Existing signed-delta books stay readable while replacing one district.
    unsigned bits=0,available=0;
    int prev=0;
    while(plane<end) {
        if(available<GROUND_BITS) {
            if(src==codes_end)return false;
            bits=(bits<<16)|ground_word(src);
            src+=2;
            available+=16;
        }
        GroundCode code=book->code[(bits>>(available-GROUND_BITS))&((1<<GROUND_BITS)-1)];
        available-=code.bits;
        int a=prev+code.a;
        if(code.kind) {
            if(lit==stop)return false;
            if(code.kind==4) {
                if(!ground_span(&lit,stop,&plane,end,0))return false;
                prev=0;
                continue;
            }
            if(code.kind&1)a=*lit++;
        }
        int b=a+code.b;
        if(code.kind&2) {
            if(lit==stop)return false;
            b=*lit++;
        }
        if((unsigned)(a|b)>255)return false;
        plane[0]=book->ink[a];
        plane[1]=book->ink[b];
        plane+=2;
        prev=b;
    }
    // Exactly one 16-bit guard word follows the last padded code.
    unsigned unused=available+8*(unsigned)(codes_end-src);
    return lit==stop && unused>=16 && unused<32;
}

// The field always uses the resident inverse. Keep the single-page entry
// point for benchmark cartridges and independent host checks.
static inline bool ground_decode(const GroundBook *book,const uint8_t *src,
                                 unsigned size,uint8_t *plane,unsigned rate) {
    uint8_t rows[256];
    ground_rows(book,rows);
    return ground_decode_rows(book,src,size,plane,rate,rows);
}

// Older distant pages interleaved each pair of consecutive nibbles.
static inline __attribute__((always_inline)) uint32_t far_expand(uint16_t half,uint32_t base) {
    uint32_t v=half;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    v=((v>>4)&0x0f0f)|((v<<4)&0xf0f0);
#endif
    v=(v|(v<<8))&0x00ff00ff;
    return ((v|(v<<4))&0x0f0f0f0f)+base;
}

// A 32x32 page has 64 material tags followed by 4x4 swatches. The planar
// layout packs rows 0/2 and 1/3 together so the CPU can unpack four CI8
// pixels at once. Each lane stays inside the exact source palette.
static inline __attribute__((always_inline)) bool ground_swatches(const uint8_t *src,
                                   unsigned bytes,uint8_t *dst,bool planar) {
    // DMA input is aligned to eight bytes. The CI8 cache slot is aligned
    // to sixteen and each 4-pixel span is naturally word-aligned.
    typedef uint32_t Row __attribute__((may_alias));
    typedef uint16_t Pair __attribute__((may_alias));
    const uint8_t *tags=src,*end=src+bytes;
    src+=64;
    for(int y=0;y<8;y++,dst+=96)for(int x=0;x<8;x++,dst+=4) {
        unsigned tag=*tags++;
        uint32_t a,b,c,d;
        if(tag==(planar?2:0)) {
            a=b=c=d=0;
        } else if(tag==(planar?3:1)) {
            if(end-src<16)return false;
            const Row *r=(const Row *)src;
            a=r[0];b=r[1];c=r[2];d=r[3];
            src+=16;
        } else if(planar) {
            uint32_t ink=0,wide=0;
            if(tag>=15)ink=(tag-15)*0x01010101u;
            else {
                if(tag<4 || end-src<12)return false;
                // Tag 4 stores a per-column base. Tags 5..14 append
                // two more high bits per pixel for a wider ramp.
                if(tag==4)ink=*(const Row *)src;
                else {
                    wide=*(const Row *)src;
                    ink=(tag-5)*0x10101010u;
                }
                src+=4;
            }
            if(end-src<8)return false;
            const Row *r=(const Row *)src;
            uint32_t u=r[0],v=r[1];
            a=((u>>4)&0x0f0f0f0fu)+ink;
            b=((v>>4)&0x0f0f0f0fu)+ink;
            c=(u&0x0f0f0f0fu)+ink;
            d=(v&0x0f0f0f0fu)+ink;
            if(wide) {
                a+=(wide>>2)&0x30303030u;
                b+=wide&0x30303030u;
                c+=(wide<<2)&0x30303030u;
                d+=(wide<<4)&0x30303030u;
            }
            src+=8;
        } else {
            if(tag<15 || src==end)return false;
            const Pair *p=(const Pair *)src;
            uint32_t ink=(tag-15)*0x01010101u;
            a=far_expand(p[0],ink);b=far_expand(p[1],ink);
            c=far_expand(p[2],ink);d=far_expand(p[3],ink);
            src+=8;
        }
        Row *q=(Row *)dst;
        q[0]=a;q[8]=b;q[16]=c;q[24]=d;
    }
    return src==end || (planar && end-src==4 && *(const Row *)src==0);
}

// Even base colors get one word per ramp. Both the three- and four-bit
// paths use this single 512-byte expansion table.
static inline uint32_t ground_double_base(unsigned x) {
#define RUN4(n) (n)*0x02020202u,((n)+1)*0x02020202u,((n)+2)*0x02020202u,((n)+3)*0x02020202u
#define RUN16(n) RUN4(n),RUN4((n)+4),RUN4((n)+8),RUN4((n)+12)
    static const uint32_t base[]={
        RUN16(0),RUN16(16),RUN16(32),RUN16(48),
        RUN16(64),RUN16(80),RUN16(96),RUN16(112)
    };
#undef RUN4
#undef RUN16
    return base[x];
}

// Compact pages put word-aligned swatches first and halfwords in reverse
// order at the end of the same DMA. A zero second tag was never legal in
// the previous planar format. L3 has 64 tags, while a high bit instead
// of L indicates packed [x0,x1) and [y0,y1) bounds in swatches. Each
// tag addresses four rows of four pixels. Match tools/far_ground.py.
static __attribute__((noinline)) bool ground_lanes(const uint8_t *__restrict src,
                                          unsigned bytes,uint8_t *__restrict dst) {
    typedef uint32_t Row __attribute__((may_alias));
    typedef uint16_t Pair __attribute__((may_alias));
    const uint8_t *tags=src+4,*end=src+bytes;
    unsigned cols=8,rows=8;
    if(src[2]&128) {
        // The omitted border consists entirely of zero swatches. Keep
        // the first body word aligned even on a one-tile island.
        unsigned x0=(src[2]>>4)&7,x1=src[2]&15,y0=src[3]>>4,y1=src[3]&15;
        if(x0>=x1 || x1>8 || y0>=y1 || y1>8)return false;
        cols=x1-x0;rows=y1-y0;
        unsigned n=cols*rows,rounded=(n+7)&~7u;
        if(bytes<4+rounded)return false;
        for(unsigned i=n;i<rounded;i++)if(tags[i])return false;
        src+=4+rounded;
        // A destination is one aligned CI8 tile. Avoid keeping the unpack
        // state live across a library call by issuing full doubleword stores.
        typedef uint64_t ClearWord __attribute__((may_alias));
        volatile ClearWord *p=(volatile ClearWord *)dst;
        for(unsigned k=0;k<128;k+=8) {
            p[k]=0;p[k+1]=0;p[k+2]=0;p[k+3]=0;
            p[k+4]=0;p[k+5]=0;p[k+6]=0;p[k+7]=0;
        }
        dst+=4*x0+128*y0;
    } else {
        if(bytes<72 || src[2]!='L' || src[3]!='3')return false;
        src+=68;
    }
    const uint32_t one=0x01010101u;
    for(unsigned y=0;y<rows;y++)for(unsigned x=0;x<cols;x++) {
        unsigned tag=*tags++;
        Row *q=(Row *)(dst+128*y+4*x);
        if(!tag) {
            q[0]=q[8]=q[16]=q[24]=0;
        } else if(tag>=135) {
            // Four bits per pixel. A pair of words holds rows 0/2 and 1/3.
            if(end-src<8)return false;
            uint32_t ink=ground_double_base(tag-135);
            const Row *r=(const Row *)src;
            uint32_t u=r[0],v=r[1];
            q[0]=((u>>4)&(15*one))+ink;
            q[8]=((v>>4)&(15*one))+ink;
            q[16]=(u&(15*one))+ink;
            q[24]=(v&(15*one))+ink;
            src+=8;
        } else if(tag>=10) {
            // Three bits per pixel. Row 2 straddles the forward word and
            // the reverse halfword, which also contains all of row 3.
            if(end-src<6)return false;
            end-=2;
            uint32_t ink=ground_double_base(tag-10);
            uint32_t u=*(const Row *)src;
            uint32_t v=far_expand(*(const Pair *)end,0);
            src+=4;
            q[0]=(u&(7*one))+ink;
            q[8]=((u>>3)&(7*one))+ink;
            q[16]=(((u>>6)&(3*one))|((v&one)<<2))+ink;
            q[24]=((v>>1)&(7*one))+ink;
        } else if(tag==1) {
            if(end-src<16)return false;
            const Row *r=(const Row *)src;
            q[0]=r[0];q[8]=r[1];q[16]=r[2];q[24]=r[3];src+=16;
        } else {
            // Four explicit column bases (2) or two bases separated by a
            // horizontal (3..5) or vertical (6..8) cut within the swatch.
            if(tag==9)return false;
            uint32_t lo,hi;
            if(tag==2) {
                if(end-src<12)return false;
                lo=hi=*(const Row *)src;
                src+=4;
            } else {
                if(end-src<10)return false;
                end-=2;
                lo=end[0]*one;
                hi=end[1]*one;
                if(tag>=6) {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
                    uint32_t cut=0xffffffffu<<((tag-5)*8);
#else
                    uint32_t cut=0xffffffffu>>((tag-5)*8);
#endif
                    lo=hi=lo^((lo^hi)&cut);
                }
            }
            uint32_t u=*(const Row *)src,v=*(const Row *)(src+4);
            src+=8;
            q[0]=((u>>4)&(15*one))+lo;
            q[8]=((v>>4)&(15*one))+(tag<4?hi:lo);
            q[16]=(u&(15*one))+(tag<5?hi:lo);
            q[24]=(v&(15*one))+hi;
        }
    }
    if(end-src>=8)return false;
    while(src!=end)if(*src++)return false;
    return true;
}

// A compressed page arrives via aligned DMA and expands to one distinct
// 16-byte-aligned CI8 cache slot. Raw 1024-byte pages bypass this decoder.
static inline bool ground_far_decode(const uint8_t *src,unsigned bytes,uint8_t *dst) {
    if(bytes<8 || bytes>=1024 || (bytes&7))return false;
    if(src[0]==2 && !src[1])return ground_lanes(src,bytes,dst);
    if(bytes<64)return false;
    // The leading tag occupies a reserved code in the older format.
    if(src[0]>=2 && src[0]<15)return ground_swatches(src,bytes,dst,true);
    return ground_swatches(src,bytes,dst,false);
}

// CI8 columns and rows overlap by four and two texels respectively.
// Spell out the two upload widths so GCC can inline both copies. The
// RDP tile and scratch plane are sixteen-byte aligned. Each row begins
// at a word boundary even on the odd rows of the 100-byte shore plane.
static inline __attribute__((always_inline)) void ground_copy(const uint8_t *plane,
                                            uint8_t *dst,unsigned rate) {
    unsigned half=rate*4,rows=rate*2+2,width=half*2+4;
    for(unsigned strip=0;strip<4;strip++) {
        const uint8_t *row=plane+width*(rows-2)*strip;
        uint8_t *out=dst+4096*strip;
        for(unsigned j=0;j<rows;j++,row+=width,out+=64) {
            uint8_t *upload=__builtin_assume_aligned(out,16);
            const uint8_t *pixels=__builtin_assume_aligned(row,4);
            __builtin_memcpy(upload,pixels,half+4);
            __builtin_memcpy(upload+2048,pixels+half,half+4);
            if(rate==GROUND_SHORE) {
                __builtin_memset(upload+52,0,12);
                __builtin_memset(upload+2048+52,0,12);
            }
        }
        if(rate==GROUND_SHORE) {
            memset(out,0,6*64);
            memset(out+2048,0,6*64);
        }
    }
}
static inline void ground_retile(const uint8_t *plane,uint8_t *dst,unsigned rate) {
    if(rate==GROUND_SHORE)ground_copy(plane,dst,GROUND_SHORE);
    else ground_copy(plane,dst,GROUND_HOME);
}
