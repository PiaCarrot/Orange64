#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "air_layout.h"

// IWF8 and IWF9. A Fly cell stores clearance (0..63), a resident slot (64..127)
// or a page's rank within its map row (128+). rank[] restores a cell
// on eviction. The last eight scratch bytes track transparent ground.
enum { AIR_SLOTS=64, AIR_UNIT=16, AIR_GROUP=8,
       AIR_MAGIC=AIR_WIDE?0x49574639:0x49574638,
       AIR_IWF7=0x49574637, AIR_IWF6=0x49574636,
       AIR_HIT=64, AIR_PAGE=128, AIR_CLEAR=64, AIR_TRAILING=128,
       AIR_SPARSE=AIR_CLEAR|AIR_TRAILING };
typedef struct {
    uint8_t x,z,y,style,w,d;
} AirProp;
typedef struct {
    uint8_t image[1024],height[25],shade[25],n,peak;
    uint16_t profile;
    uint8_t marks,pad;
    AirProp decor[12];
} AirTile;
typedef struct {
    uint8_t height[56],shade[56];
    AirProp mark[24];
} AirRelief;
typedef struct {
    uint32_t magic;
    uint16_t columns,rows;
    uint32_t pages,bytes;
    uint16_t ink[256],row[AIR_ROWS+2],line[AIR_CAPACITY];
    uint8_t flags[AIR_CAPACITY],page[AIR_ROWS][AIR_COLUMNS];
    uint16_t base[AIR_CAPACITY/AIR_GROUP];
    uint8_t rank[AIR_SLOTS];
#if AIR_WIDE
    uint32_t reserved;
#endif
    uint64_t transparent;
} AirDirectory;
_Static_assert(sizeof(AirTile)==1152 && sizeof(AirDirectory)==(AIR_WIDE?24864:8544) &&
               sizeof(AirRelief)==256 && !(sizeof(AirDirectory)%16),
               "tools/air_routes.py layout");
_Static_assert(AIR_SLOTS==64 && AIR_CAPACITY%AIR_GROUP==0 &&
               AIR_COLUMNS<=128 && AIR_COLUMNS*AIR_ROWS<=65535 &&
               AIR_BASE_BYTES%AIR_UNIT==0 &&
               AIR_CAPACITY*(1152+256)<65536*AIR_BASE_BYTES &&
               AIR_GROUP*(1152+256)+AIR_BASE_BYTES<=1024*AIR_UNIT,"Fly directory limits");

// IWF8 rounds group bases down to 32 bytes. IWF9 rounds to 128, giving
// 8 MiB of reach. The upper ten bits recover exact 16-byte offsets even
// if a group starts on the final cache line within the coarser unit.
static inline unsigned air_offset(const AirDirectory *dir,unsigned page) {
    return AIR_BASE_BYTES*dir->base[page/AIR_GROUP]+AIR_UNIT*(dir->line[page]>>6);
}
static inline bool air_format(uint32_t magic) {
#if AIR_WIDE
    return magic==AIR_MAGIC;
#else
    return magic==AIR_MAGIC || magic==AIR_IWF7 || magic==AIR_IWF6;
#endif
}
static inline bool air_directory_valid(const AirDirectory *dir,unsigned size) {
    return air_format(dir->magic) && dir->columns==AIR_COLUMNS && dir->rows==AIR_ROWS &&
           dir->pages<AIR_CAPACITY && dir->row[AIR_ROWS]==dir->pages &&
           !air_offset(dir,0) && air_offset(dir,dir->pages)==dir->bytes &&
           size>=sizeof(*dir) && dir->bytes==size-sizeof(*dir);
}

typedef struct {
    unsigned offset,image,body,detail;
    bool trailing,sparse,lz;
} AirPacket;

static inline bool air_expands(const AirPacket *p) {
    return p->sparse || p->lz;
}

static inline bool air_packet(const AirDirectory *dir,unsigned page,AirPacket *packet) {
    if(page>=dir->pages)return false;
    unsigned start=air_offset(dir,page),end=air_offset(dir,page+1);
    // Five descriptor lengths (64..128 bytes) and eleven relief lengths
    // (absent, or 112..256 bytes) fit in the remaining six bits.
    unsigned code=dir->line[page]&63,flags=dir->flags[page];
    unsigned body=(4+code%5)*AIR_UNIT;
    unsigned detail=code>=5?(6+code/5)*AIR_UNIT:0;
    if(end<=start || end>dir->bytes || detail>sizeof(AirRelief))return false;
    unsigned image=end-start-body-detail;
    unsigned mode=flags&AIR_SPARSE;
    bool trailing=mode==AIR_TRAILING,sparse=mode==AIR_SPARSE;
    // IWF8 reuses CLEAR with a nonzero length for compact images.
    // Empty images still draw according to the alpha of palette entry 0.
    bool lz=mode==AIR_CLEAR && image;
    if(image>1024 || (!image && mode!=AIR_CLEAR) || (image==1024 && mode))return false;
    if(sparse && (image<32 || (dir->magic!=AIR_MAGIC && dir->magic!=AIR_IWF7)))return false;
    if(lz && (image<32 || dir->magic!=AIR_MAGIC))return false;
    *packet=(AirPacket){start,image,body,detail,trailing,sparse,lz};
    return true;
}

// The DMA destinations start and end on cache lines. Clear only bytes
// outside the active transfers while the PI fills the rest of the page.
static inline unsigned air_prefix(const AirPacket *p) {
    return p->trailing?0:1024-p->image;
}

// AirTile and AirRelief slots are 16-byte aligned and every stored length
// is a whole cache line. Use doubleword stores even for the short tails,
// without calling the bulk fill or move routines while PI work is queued.
typedef uint64_t AirWord __attribute__((may_alias));
static inline void air_zero(void *region,unsigned n) {
    volatile AirWord *p=(volatile AirWord *)region;
    for(;n>=64;n-=64,p+=8) {
        p[0]=0;p[1]=0;p[2]=0;p[3]=0;
        p[4]=0;p[5]=0;p[6]=0;p[7]=0;
    }
    if(n&32){p[0]=0;p[1]=0;p[2]=0;p[3]=0;p+=4;}
    if(n&16){p[0]=0;p[1]=0;}
}
// The destination is always above the source, even for a one-line trim.
// Copy from the end because the descriptor ranges can overlap.
static inline void air_backward(uint8_t *dst,const uint8_t *src,unsigned n) {
    const AirWord *s=(const AirWord *)src;
    volatile AirWord *d=(volatile AirWord *)dst;
    for(unsigned i=n/8;i;) {
        i-=2;
        d[i+1]=s[i+1];d[i]=s[i];
    }
}
static inline void air_clear_padding(const AirPacket *p,AirTile *tile,AirRelief *extra) {
    unsigned lead=air_prefix(p);
    if(lead && !air_expands(p))air_zero(tile->image,lead);
    air_zero((uint8_t *)tile+1024+p->body,128-p->body);
    if(p->detail)air_zero((uint8_t *)extra+p->detail,sizeof(*extra)-p->detail);
}

// Count both occupancy masks in parallel before touching the output.
// Each nibble holds 0..4 hits per mask, so the pair fits in that same
// nibble. Each byte then accumulates at most 128. No lookup table.
static inline unsigned air_word_count(uint64_t a,uint64_t b) {
    const uint64_t pairs=UINT64_C(0x5555555555555555);
    const uint64_t fours=UINT64_C(0x3333333333333333);
    const uint64_t bytes=UINT64_C(0x0f0f0f0f0f0f0f0f);
    a-=(a>>1)&pairs;b-=(b>>1)&pairs;
    a=(a&fours)+((a>>2)&fours);
    b=(b&fours)+((b>>2)&fours);
    uint64_t sum=a+b;
    sum=(sum&bytes)+((sum>>4)&bytes);
    sum+=sum>>8;
    sum+=sum>>16;
    sum+=sum>>32;
    return sum&255;
}
// Two big-endian masks, low bit first in each, precede the live words.
// Read both masks before expanding. The final input word ends exactly
// at the end of the image, so the next unread word can never be below
// the next output word. Once the pointers meet, the suffix is in place.
static __attribute__((noinline)) bool air_expand_words(uint8_t *image,unsigned size) {
    AirWord *q=(AirWord *)image;
    const AirWord *r=(const AirWord *)(image+1024-size);
    uint64_t a=r[0],b=r[1];
#if __BYTE_ORDER__==__ORDER_LITTLE_ENDIAN__
    a=__builtin_bswap64(a);b=__builtin_bswap64(b);
#endif
    if(air_word_count(a,b)*8+16!=size)return false;
    r+=2;
    for(int h=0;h<2;h++) {
        uint64_t bits=h?b:a;
        for(int k=0;k<8;k++,q+=8,bits>>=8) {
            if(q==r)return true;
            if(!(bits&255)){air_zero(q,64);continue;}
            q[0]=bits&1?*r++:0;
            q[1]=bits&2?*r++:0;
            q[2]=bits&4?*r++:0;
            q[3]=bits&8?*r++:0;
            q[4]=bits&16?*r++:0;
            q[5]=bits&32?*r++:0;
            q[6]=bits&64?*r++:0;
            q[7]=bits&128?*r++:0;
        }
    }
    return true;
}

// The compact texture tokens use the same short distances as the model
// packer, but copy byte indices directly. Each packet starts with the last
// line of pixels and a big-endian length. The stream ends at image+1024.
// Keep the saved line in registers until all 1008 other pixels are ready.
// This allows grouped stores without touching the adjacent descriptor.
typedef uint64_t AirChunk __attribute__((aligned(1),may_alias));
static __attribute__((noinline)) bool air_expand_lz(uint8_t *image,unsigned size) {
    if(size<32 || size>=1024 || (size&15))return false;
    const uint8_t *end=image+1024,*wire=end-size;
    unsigned length=((unsigned)wire[16]<<8)|wire[17];
    if(!length || length>size-18 || size-length>=34)return false;
    AirWord a=((const AirWord *)wire)[0],b=((const AirWord *)wire)[1];
    const uint8_t *p=end-length;
    uint8_t *out=image,*finish=image+1008;
    while(p<end) {
        unsigned token=*p++,n=token>>4;
        if(n==15) {
            do {
                if(p==end)return false;
                n+=*p;
            } while(*p++==255);
        }
        if(n>(unsigned)(end-p) || n>(unsigned)(finish-out) || p<out+8)return false;
        if(p+n==end) {
            if(n<5 || out+n!=finish)return false;
            while(p<end)*out++=*p++;
            ((AirWord *)finish)[0]=a;
            ((AirWord *)finish)[1]=b;
            return true;
        }
        // A match offset and the final token with five or more literals
        // always follow a nonterminal run. Do not read into the descriptor.
        if(end-(p+n)<7)return false;
        for(unsigned k=0;k<n;k+=8)*(AirChunk *)(out+k)=*(const AirChunk *)(p+k);
        p+=n;out+=n;
        unsigned d=*p++;
        if(d>=248)d=((d&7)<<8)|*p++;
        if(!d || d>(unsigned)(out-image))return false;
        n=4+(token&15);
        if(n==19) {
            do {
                if(p==end)return false;
                n+=*p;
            } while(*p++==255);
        }
        // Even a malformed match cannot cross the next unread byte.
        if(n>(unsigned)(finish-out) || p<out+n+8)return false;
        uint8_t *next=out+n;
        if(d>=8) {
            const uint8_t *from=out-d;
            do {
                *(AirChunk *)out=*(const AirChunk *)from;
                out+=8;from+=8;
            } while(out<next);
        } else if(d==1) {
            uint64_t fill=out[-1];
            fill|=fill<<8;fill|=fill<<16;fill|=fill<<32;
            do {
                *(AirChunk *)out=fill;
                out+=8;
            } while(out<next);
        } else {
            const uint8_t *from=out-d;
            do {*out++=*from++;} while(out<next);
        }
        out=next;
    }
    return false;
}

// A trailing trim leaves the descriptor just after the final stored texel.
// Only the CPU reads the descriptor. Write back the restored texture lines
// before handing their physical addresses to the RDP.
static inline bool air_restore(const AirPacket *p,AirTile *tile) {
    if(p->lz) {
        if(!air_expand_lz(tile->image,p->image))return false;
    } else if(p->sparse) {
        if(!air_expand_words(tile->image,p->image))return false;
    } else if(p->trailing) {
        uint8_t *dst=(uint8_t *)tile;
        air_backward(dst+1024,dst+p->image,p->body);
        air_zero(dst+p->image,1024-p->image);
    }
    if((tile->profile!=0)!=(p->detail!=0) || tile->n>12 || tile->marks>24)return false;
    unsigned body=(56+sizeof(AirProp)*tile->n+15)&~15u;
    unsigned detail=p->detail?(112+sizeof(AirProp)*tile->marks+15)&~15u:0;
    return body==p->body && detail==p->detail && (p->detail || !tile->marks);
}

// The same condition controls RDP visibility and CPU cache writeback.
// Retain an all-zero tile if a future atlas supplies an opaque zero entry.
static inline bool air_needs_surface(const AirDirectory *dir,const AirPacket *p) {
    return p->image || (dir->ink[0]&1);
}
static inline void air_surface_slot(AirDirectory *dir,unsigned slot,const AirPacket *p) {
    uint64_t mask=UINT64_C(1)<<slot;
    if(!air_needs_surface(dir,p))dir->transparent|=mask;
    else dir->transparent&=~mask;
}
static inline bool air_surface_visible(const AirDirectory *dir,unsigned slot) {
    return !(dir->transparent&(UINT64_C(1)<<slot));
}
