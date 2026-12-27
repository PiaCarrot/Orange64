#pragma once
#include <stdbool.h>
#include "block_lz4.h"
#ifdef __mips__
#include <libdragon.h>
#else
#include <stdio.h>
#endif

// IWP2. Each four adjacent entries share one PI cache line. The table
// stays on the cartridge, including repeated references to the same image.
typedef struct {
    uint8_t entry[16] __attribute__((aligned(16)));
#ifdef __mips__
    pi_addr_t source;
#else
    const char *source;
#endif
    unsigned length,group;
} MenuPages;

static inline unsigned menu_half(const uint8_t *p) {
    return p[0]*256u+p[1];
}

static inline bool menu_read(const MenuPages *bank,void *dst,unsigned offset,unsigned bytes) {
    if(offset>bank->length || bytes>bank->length-offset) return false;
#ifdef __mips__
    data_cache_hit_invalidate(dst,bytes);
    dma_wait_finished(dma_read_raw_async(dst,bank->source+offset,bytes));
    return true;
#else
    FILE *in=fopen(bank->source,"rb");
    if(!in)return false;
    bool ok=!fseek(in,offset,SEEK_SET) && fread(dst,1,bytes,in)==bytes;
    fclose(in);
    return ok;
#endif
}

// out and scratch each own one full stride of aligned storage. They may
// reside in the same allocation, but must have no overlapping cache lines.
static inline bool menu_page(MenuPages *bank,const char *file,unsigned count,unsigned stride,
                             unsigned i,void *out,void *scratch) {
    if(i>=count || !stride || (stride&15)) return false;
    if(!bank->length) {
#ifdef __mips__
        bank->source=dfs_rom_addr(file);
        int length=dfs_rom_size(file);
        if(!bank->source || length<16) return false;
        bank->length=length;
#else
        FILE *in=fopen(file,"rb");
        if(!in)return false;
        long length=fseek(in,0,SEEK_END)?-1:ftell(in);
        fclose(in);
        if(length<16)return false;
        bank->source=file;
        bank->length=(unsigned)length;
#endif
        const uint8_t *h=bank->entry;
        if(!menu_read(bank,bank->entry,0,16) || memcmp(h,"IWP2",4) ||
           menu_half(h+4)!=count || menu_half(h+6)!=stride ||
           (menu_half(h+8)<<16 | menu_half(h+10))!=bank->length) {
            bank->length=0;
            return false;
        }
        bank->group=0;
    }
    unsigned group=1+i/4;
    if(bank->group!=group) {
        bank->group=0;
        if(!menu_read(bank,bank->entry,group*16,16))return false;
        bank->group=group;
    }
    const uint8_t *entry=bank->entry+(i%4)*4;
    unsigned offset=menu_half(entry)*16,code=menu_half(entry+2),span=code&0x7fff;
    if(offset<16*(1+(count+3)/4) || span>stride || !span)return false;
    if(span==stride)return code==span && menu_read(bank,out,offset,stride);
    if(!menu_read(bank,scratch,offset,(span+15u)&~15u))return false;
    // Keep even the last speculative eight-byte store inside this image.
    // A clear trailing edge is implicit for most Bag icons.
    unsigned tail=code&0x8000?0:8;
    if(span<=tail || span>stride-16 ||
       decompress_lz4_full_inplace(scratch,span-tail,out,stride-8)!=(int)stride-8)return false;
    uint8_t *last=(uint8_t *)out+stride-8;
    if(tail)memcpy(last,(uint8_t *)scratch+span-tail,8);
    else memset(last,0,8);
    return true;
}
