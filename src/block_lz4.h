#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __mips__
extern int decompress_lz4_full_inplace(const uint8_t *,size_t,uint8_t *,size_t);
#else
// Host tests exercise the same LZ4 blocks as the console.
static inline int decompress_lz4_full_inplace(const uint8_t *src,size_t length,uint8_t *out,size_t raw) {
    size_t i=0,j=0;
    while(i<length) {
        unsigned flags=src[i++];
        size_t size=flags>>4;
        if(size==15) {
            unsigned x;
            do {
                if(i==length)return -1;
                x=src[i++];size+=x;
            } while(x==255);
        }
        if(size>length-i || size>raw-j)return -1;
        memmove(out+j,src+i,size);
        i+=size;j+=size;
        if(i==length)return (int)j;
        if(length-i<2)return -1;
        unsigned dist=src[i]|(src[i+1]<<8);
        i+=2;
        if(!dist || dist>j)return -1;
        size=(flags&15)+4;
        if(size==19) {
            unsigned x;
            do {
                if(i==length)return -1;
                x=src[i++];size+=x;
            } while(x==255);
        }
        if(size>raw-j)return -1;
        while(size--) { out[j]=out[j-dist]; j++; }
    }
    return -1;
}
#endif
