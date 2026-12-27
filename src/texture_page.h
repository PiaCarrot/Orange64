#pragma once
#include "texture_delta.h"
// Shared by the model reader and the per-page DMA benchmark.
// libdragon's block decoder is also used by the SDK's asset loader.
// It can copy eight bytes past its output. Mesh blocks have that margin
// inside their texture allocation. Each page stores its final eight bytes
// literally, so a face change never writes to a neighboring image.
extern int decompress_lz4_full_inplace(const uint8_t *,size_t,uint8_t *,size_t);
static __attribute__((noinline)) bool load_page(uint16_t *pixels,pi_addr_t source,pi_addr_t limit,
                                                unsigned size,unsigned mode) {
    // Paired images share only the compressed indices. The second
    // directory entry starts at the indices and ends after its own palette.
    bool indexed=(mode&0xc000)==0xc000;
    bool delta=(mode&0xf000)==0x6000;
    unsigned length=mode?(mode&(indexed || delta?0xfff:0x3fff)):size;
    unsigned bytes=(length+15u)&~15u;
    if (source>limit || bytes>limit-source || !length) return false;
    if (!mode) {
        read_rom(pixels,source,size);
        return true;
    }
    uint16_t workspace[1088] __attribute__((aligned(16)));
    if (bytes>sizeof(workspace)) return false;
    read_rom(workspace,source,bytes);
    if (delta) {
        if(bytes>=size || !texture_delta(pixels,size,(const uint8_t *)workspace,length))return false;
    } else if (indexed) {
        // Reconstruct matching pixels directly. The LZ4 distances count
        // palette indices, so they are also valid offsets in the RGBA array.
        if(size<64 || (size&15) || length<13 || bytes>=size)return false;
        const uint8_t *block=(const uint8_t *)workspace;
        const uint8_t *p,*end;
        const uint16_t *palette;
        if(mode&0x2000) {
            if(length&1)return false;
            unsigned stream=workspace[length/2-1], split=(stream+1)&~1u;
            // Leave room in the workspace for every possible byte index.
            if(stream<=8 || split>sizeof(workspace)-512 || split+4>length || length>split+514)
                return false;
            p=block;
            end=block+stream-8;
            palette=workspace+split/2;
        } else {
            unsigned split=workspace[0];
            if(split<4 || split>514 || (split&1) || split+8>=length)return false;
            p=block+split;
            end=block+length-8;
            palette=workspace+1;
        }
        uint16_t *out=pixels, *finish=pixels+size/2-8;
        while(p<end) {
            unsigned token=*p++, n=token>>4;
            if(n==15) {
                do {
                    if(p>=end)return false;
                    n+=*p;
                } while(*p++==255);
            }
            if(n>(unsigned)(end-p) || n>(unsigned)(finish-out))return false;
            while(n>=4) {
                out[0]=palette[p[0]];
                out[1]=palette[p[1]];
                out[2]=palette[p[2]];
                out[3]=palette[p[3]];
                p+=4;
                out+=4;
                n-=4;
            }
            if(n&2) {
                out[0]=palette[p[0]];
                out[1]=palette[p[1]];
                p+=2;
                out+=2;
            }
            if(n&1)*out++=palette[*p++];
            if(p==end)break;
            // An indexed page has at most 2,048 pixels. Eight prefixes
            // cover the long distances and leave 1..247 in one byte.
            unsigned d=*p++;
            if(mode&0x1000) {
                if(d>=248) {
                    if(p>=end)return false;
                    d=((d&7)<<8)|*p++;
                }
            } else {
                if(p>=end)return false;
                d|=*p++<<8;
            }
            if(!d || d>(unsigned)(out-pixels))return false;
            n=4+(token&15);
            if(n==19) {
                do {
                    if(p>=end)return false;
                    n+=*p;
                } while(*p++==255);
            }
            if(n>(unsigned)(finish-out))return false;
            // Each stream is followed by eight literal indices. A last
            // grouped store can overlap up to three pixels of the next run.
            // Halfword addresses are not necessarily 64-bit aligned.
            typedef uint64_t Group __attribute__((aligned(1),may_alias));
            uint16_t *next=out+n;
            if(d>=4) {
                const uint16_t *from=out-d;
                do {
                    *(Group *)out=*(const Group *)from;
                    from+=4;
                    out+=4;
                } while(out<next);
            } else if(d==1) {
                uint64_t ink=out[-1];
                ink|=ink<<16;
                ink|=ink<<32;
                do {
                    *(Group *)out=ink;
                    out+=4;
                } while(out<next);
            } else {
                const uint16_t *from=out-d;
                do {*out++=*from++;} while(out<next);
            }
            out=next;
        }
        if(out!=finish)return false;
        for(int k=0;k<8;k++)out[k]=palette[p[k]];
    } else if (mode&0x4000) {
        const uint8_t *block=(uint8_t *)workspace;
        if (length<=8 || bytes>=size ||
            decompress_lz4_full_inplace(block,length-8,(uint8_t*)pixels,size-8)!=(int)size-8) return false;
        memcpy((uint8_t*)pixels+size-8,block+length-8,8);
    } else {
        unsigned packed=mode&32768?size/4:size/2;
        if (length!=bytes || length<=packed) return false;
        uint8_t *indices=(uint8_t*)workspace+length-packed;
        if (mode&32768) {
            for (unsigned k=0;k<packed;k++) {
                unsigned idx=indices[k];
                pixels[2*k]=workspace[idx>>4];
                pixels[2*k+1]=workspace[idx&15];
            }
        } else {
            for (unsigned k=0;k<packed;k++) pixels[k]=workspace[indices[k]];
        }
    }
    data_cache_hit_writeback(pixels,size);
    return true;
}
