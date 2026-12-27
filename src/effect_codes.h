#pragma once
#include <stdbool.h>
#include <stdint.h>

// IWF4/IWS4 preserve the 16-byte directory slots, gain, block size and
// single-PI-read chain used by IWF3/IWS3. The top five bits of each length
// select a prefix book. Zero still means literal or LZ4 differences.
enum { FX_SAMPLES = 1024, FX_MARGIN = 64, FX_MASK = 2047 };
#define FX_BOOKS(X) \
    X(3,5,5,5,8) X(0,1,3,4,8) X(5,5,5,5,7) X(2,3,4,5,8) \
    X(4,4,4,5,8) X(6,6,6,6,0) X(2,4,6,6,7) X(4,5,5,5,8) \
    X(5,6,6,6,5) X(0,0,0,4,8) X(2,3,5,6,8) X(3,4,5,5,8)

// The prompt and impact channels can both start on top of a move.
// Reserve predictive decoding for the main voice so that at most one
// such packet is unpacked while mixing any group of three voices.
static inline unsigned fx_voice(unsigned id) {
    enum {
#define EFFECT(name,key,gain) FX_ID_##name=key,
#include "effects.def"
#undef EFFECT
    };
    switch(id) {
    case FX_ID_READ_TEXT_2: case FX_ID_MENU: case FX_ID_SWITCH_POCKETS: case FX_ID_CAMERA_CLOSE:
        return 0;
    case FX_ID_DAMAGE: case FX_ID_SUPER_EFFECTIVE: case FX_ID_NOT_VERY_EFFECTIVE:
        return 2;
    default:
        return 1;
    }
}

// Each group encodes the next 2^width unsigned residuals. The group
// prefixes 0,10,110,1110,1111 can all be identified by the first nibble.
typedef struct { uint8_t bits, mask, base, shift; } FxRange;
#define FX_RANGE(n,w,lo) {n+w,(1u<<w)-1,(uint8_t)(lo),32-(n+w)}
#define FX_TWICE(...) __VA_ARGS__, __VA_ARGS__
#define FX_BOOK(a,b,c,d,e) { \
    FX_TWICE(FX_TWICE(FX_TWICE(FX_RANGE(1,a,0)))), \
    FX_TWICE(FX_TWICE(FX_RANGE(2,b,1<<a))), \
    FX_TWICE(FX_RANGE(3,c,(1<<a)+(1<<b))), \
    FX_RANGE(4,d,(1<<a)+(1<<b)+(1<<c)), \
    FX_RANGE(4,e,(1<<a)+(1<<b)+(1<<c)+(1<<d)) },
static const FxRange fx_book[][16]={ FX_BOOKS(FX_BOOK) };
#undef FX_BOOK
#undef FX_TWICE
#undef FX_RANGE
enum { FX_BOOK_COUNT = sizeof(fx_book)/sizeof(fx_book[0]) };

static inline bool fx_packet_valid(unsigned code,unsigned samples,unsigned left) {
    unsigned len=code&FX_MASK, mode=code>>11;
    return mode<=FX_BOOK_COUNT && len>(mode!=0) && len<=samples &&
           len<=FX_SAMPLES && len+2<=left;
}

// Packed differences are predicted from an earlier difference in this
// block only. The final byte is the lag (zero disables prediction). It
// also provides the safe low byte for the last odd halfword. The packer
// checks the in-place overlap at every output byte.
typedef struct {
    const FxRange *book;
    const uint8_t *src,*end;
    uint32_t bits;
    int have;
    unsigned gap,n;
} FxReader;

static inline bool fx_begin(FxReader *d,unsigned code,const uint8_t *src,unsigned n) {
    unsigned id=code>>11, len=code&FX_MASK;
    if(!id || id>FX_BOOK_COUNT || len<2 || len>n || n>FX_SAMPLES)return false;
    unsigned lag=src[len-1];
    if(lag>n/2)return false;
    *d=(FxReader){.book=fx_book[id-1],.src=src,.end=src+len-1,.gap=lag?lag:n,.n=n};
    return true;
}

// Decode just the part consumed by this mix, even on an interruption.
static inline bool fx_read(FxReader *d,uint8_t *out,unsigned start,unsigned count) {
    const FxRange *book=d->book;
    const uint8_t *src=d->src,*end=d->end;
    uint32_t bits=d->bits;
    int have=d->have;
    unsigned gap=d->gap;
    if(start>d->n || count>d->n-start)return false;
    for(unsigned i=start;i<start+count;i++) {
        if(have<12 && src<end) {
            unsigned word=((unsigned)src[0]<<8)|src[1];
            bits|=(uint32_t)word<<(16-have);
            src+=2;
            have+=16;
        }
        const FxRange *r=book+(bits>>28);
        unsigned z=r->base+((bits>>r->shift)&r->mask);
        bits<<=r->bits;
        have-=r->bits;
        unsigned prediction=i<gap?0:out[i-gap];
        out[i]=(uint8_t)(prediction+((z>>1)^-(z&1)));
    }
    d->have=have;
    d->bits=bits;
    d->src=src;
    if(have<0)return false;
    if(start+count<d->n)return true;
    if(src<end)return false;
    have-=(int)(src-end)*8;
    return (unsigned)have<8 && (!have || !(bits>>(32-have)));
}

static inline bool fx_unpack(unsigned code,const uint8_t *src,uint8_t *out,unsigned n) {
    FxReader d;
    return fx_begin(&d,code,src,n) && fx_read(&d,out,0,n);
}
