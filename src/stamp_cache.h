#pragma once
#include "packet_dma.h"
// Native 3DS-style menu art. The large and compact CI4 cuts share a
// pair of palettes. Only the requested icon crosses the PI bus.
enum { STAMP_COUNT=552, STAMP_LIMIT=992, STAMP_TABLE=16+4*556 };
typedef struct {
    uint8_t w,h,small_w,small_h;
    uint16_t ink[2][15];
    uint8_t data[STAMP_LIMIT-64];
} PartyStamp;
_Static_assert(sizeof(PartyStamp)==STAMP_LIMIT && (int)BD_NUM_POKEMON==STAMP_COUNT,"IWP3 ABI");

static bool read_stamp(PartyStamp *out,unsigned id) {
    static pi_addr_t base;
    static unsigned length;
    if(id==0 || id>STAMP_COUNT)return false;
    if(!base) {
        pi_addr_t addr=dfs_rom_addr("party.ci4");
        int size=dfs_rom_size("party.ci4");
        struct {
            char tag[4];
            uint16_t count,peak;
            uint32_t bytes,unique;
        } hd __attribute__((aligned(16)));
        if(!addr || size<STAMP_TABLE)return false;
        read_motion(&hd,addr,sizeof(hd));
        if(memcmp(hd.tag,"IWP3",4) || hd.count!=STAMP_COUNT || hd.peak>STAMP_LIMIT ||
           hd.bytes!=(unsigned)size || hd.unique>STAMP_COUNT)return false;
        length=hd.bytes;
        base=addr;
    }
    struct {uint16_t at,units;} slots[4] __attribute__((aligned(16)));
    read_motion(slots,base+16+4*(id&~3u),16);
    unsigned start=slots[id&3].at*16u, code=slots[id&3].units;
    unsigned size=(code>>10)*16u,packed=code&1023u;
    unsigned span=packed?(packed+15u)&~15u:size;
    if(start<STAMP_TABLE || size<80 || span>size || start+span>length)return false;
    if(!packet_fetch(out,sizeof(*out),base+start,size,packed))return false;
    unsigned w=out->w,h=out->h,cw=out->small_w,ch=out->small_h;
    if(w>40 || h>32 || !cw || !ch || cw>26 || ch>21 || cw>w || ch>h)return false;
    unsigned bytes=64+(w*h+1)/2;
    if(cw!=w || ch!=h)bytes+=(cw*ch+1)/2;
    return size==((bytes+15)&~15u);
}

// A PC page shows 20 boxed members and six on the team. Keep both color
// palettes and both pixel sizes. Changing a selection or letting a Pokémon
// bounce on an open page then needs no PI requests or repeated expansion.
enum { STAMP_SLOTS=26 };
static const PartyStamp *cached_stamp(unsigned id) {
    static PartyStamp cache[STAMP_SLOTS] __attribute__((aligned(16)));
    static uint8_t slot[STAMP_COUNT+1],next;
    static uint16_t owner[STAMP_SLOTS];
    if(!id || id>STAMP_COUNT)return NULL;
    if(slot[id])return &cache[slot[id]-1];
    unsigned i=next;
    slot[owner[i]]=0;
    owner[i]=0;
    if(!read_stamp(cache+i,id))return NULL;
    owner[i]=id;
    slot[id]=i+1;
    next=i+1==STAMP_SLOTS?0:i+1;
    return cache+i;
}
