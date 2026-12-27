#include "word_archive.h"
#include <stdbool.h>
#include <string.h>
#ifdef __mips__
#include "pose_dma.h"
#endif

// IWL1. One shared dictionary for the story, Bag and Dex. Only the selected
// row is brought over PI. Even two references to one row retain separate IDs.
enum { DICTIONARY=4096, MAX_ROW=736, DIRECT=252, RAW=1024 };
typedef struct {
    _Alignas(16) uint8_t words[DICTIONARY];
    uint32_t base,length,lookup,first;
    uint16_t count[WORD_BANKS],terms,span;
} WordArchive;

static unsigned half(const uint8_t *s) {return s[0]*256u+s[1];}
static uint32_t word(const uint8_t *s) {return (half(s)<<16)|half(s+2);}
static unsigned align16(unsigned n) {return (n+15)&~15u;}

static bool open_words(WordArchive *a,uint32_t base,unsigned length) {
    a->base=0;
    if(!base || length<48 || length>(1u<<21) || length%16)return false;
    uint8_t *h=a->words;
    read_motion(h,base,16);
    if(memcmp(h,"IWL1",4) || word(h+4)!=length)return false;
    unsigned total=0;
    for(unsigned i=0;i<WORD_BANKS;i++) {
        a->count[i]=half(h+8+2*i);
        if(!a->count[i])return false;
        total+=a->count[i];
    }
    unsigned span=half(h+14);
    if(span<5 || span>DICTIONARY)return false;
    a->lookup=16+align16(span);
    a->first=a->lookup+align16(4*total);
    if(a->first>=length)return false;
    read_motion(h,base+16,align16(span));
    unsigned start=half(h);
    if(start<4 || start%2 || start>=span || start>2*(DIRECT+3*256+1) ||
       half(h+start-2)!=span)return false;
    a->terms=start/2-1;
    a->span=span;
    a->length=length;
    a->base=base;
    return true;
}

static unsigned read_words(WordArchive *a,unsigned bank,unsigned expected,unsigned row,
                           uint8_t *out,unsigned room) {
    if(!a->base || bank>=WORD_BANKS || expected!=a->count[bank] ||
       row>=expected || !out || !room)return 0;
    for(unsigned i=0;i<bank;i++)row+=a->count[i];
    _Alignas(16) uint8_t input[MAX_ROW+16];
    read_motion(input,a->base+a->lookup+16*(row/4),16);
    uint32_t entry=word(input+4*(row&3));
    unsigned at=entry>>11,size=entry&(RAW-1);
    if(!size || size>MAX_ROW || at<a->first || at+size>a->length)return 0;
    read_motion(input,a->base+(at&~15u),align16((at&15)+size));
    const uint8_t *p=input+(at&15), *end=p+size;
    if(entry&RAW) {
        if(size>room)return 0;
        memcpy(out,p,size);
        return size;
    }
    unsigned used=0;
    while(p<end) {
        unsigned id=*p++;
        if(id>=DIRECT) {
            if(p==end)return 0;
            if(id==255) {
                if(used==room)return 0;
                out[used++]=*p++;
                continue;
            }
            id=DIRECT+256*(id-DIRECT)+*p++;
        }
        if(id>=a->terms)return 0;
        const uint8_t *term=a->words+2*id;
        unsigned lo=half(term),hi=half(term+2);
        if(lo<2u*(a->terms+1) || hi>a->span || hi<=lo || hi-lo>room-used)return 0;
        // Most phrases are only one or two bytes. Avoid a library call
        // for each character while advancing the checked output cursor.
        do out[used++]=a->words[lo++]; while(lo<hi);
    }
    return used;
}

unsigned word_record(unsigned bank,unsigned expected,unsigned row,void *dest,unsigned capacity) {
    static WordArchive text;
    if(!text.base && !open_words(&text,dfs_rom_addr("words.bin"),dfs_rom_size("words.bin")))return 0;
    return read_words(&text,bank,expected,row,dest,capacity);
}
