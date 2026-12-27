#pragma once
#include <stdbool.h>
#include <stdint.h>

// A complete RGBA5551 page in one PI transfer. The step table is shared
// by all model banks. Additions wrap at 16 bits, including the alpha bit.
static const int16_t texture_steps[256] __attribute__((aligned(16)))={
#include "texture_steps.inc"
};

static inline bool texture_delta(uint16_t *pixels,unsigned size,const uint8_t *p,unsigned length) {
    if(size<64 || size>4096 || (size&15) || length<2 || length>2176)return false;
    const uint8_t *end=p+length;
    unsigned width=*p++;
    if(!width || width>64 || (size/2)%width)return false;
    uint16_t *out=pixels,*finish=pixels+size/2;
    unsigned prev=0;
    while(p<end && out<finish) {
        unsigned op=*p++;
        if(op<96) {
            // Smooth gradients often use a string of these. Skip the
            // dispatch for the second pixel when both codes are left steps.
            prev+=texture_steps[op];
            *out++=prev;
            if(p<end && out<finish && *p<96) {
                prev+=texture_steps[*p++];
                *out++=prev;
            }
            continue;
        }
        if(op<128) {
            if((unsigned)(out-pixels)<width)return false;
            prev=out[-(int)width]+texture_steps[op];
            *out++=prev;
            continue;
        }
        if(op<192) {
            if(finish-out<2)return false;
            // Both deltas use the same left neighbor.
            const int16_t *pair=texture_steps+(2*op-128);
            out[0]=prev+pair[0];
            prev+=pair[1];
            out[1]=prev;
            out+=2;
            continue;
        }
        unsigned n,d;
        typedef uint64_t Group __attribute__((aligned(1),may_alias));
        if(op<208) {
            n=op-191;
            if((unsigned)(finish-out)<n || (unsigned)(end-p)<2*n)return false;
            while(n--) {
                prev=(p[0]<<8)|p[1];
                *out++=prev;
                p+=2;
            }
            continue;
        }
        if(op<240) {
            if(p==end)return false;
            d=1u+*p++;
            n=op-206;
            if(op==239) {
                if(p==end)return false;
                n+=*p++;
            }
        } else if(op<248) {
            d=1;
            n=op-238;
        } else if(op<255) {
            d=width;
            n=op-246;
        } else {
            if(end-p<2)return false;
            unsigned key=(p[0]<<8)|p[1];
            p+=2;
            d=1+(key&2047);
            n=2+(key>>11);
        }
        if(d>(unsigned)(out-pixels) || n>(unsigned)(finish-out))return false;
        const uint16_t *from=out-d;
        // A run can overlap its own input. No speculative stores at the
        // end of a page, since another material may begin immediately.
        uint16_t *next=out+n;
        if(d>=4 && finish-next>=3) {
            // The next token will replace any extra pixels. An overlapping
            // match may read only the pixels already stored by this loop.
            do {
                *(Group *)out=*(const Group *)from;
                from+=4;
                out+=4;
            } while(out<next);
            out=next;
            prev=out[-1];
            continue;
        } else if(d==1 && n>=4) {
            uint64_t ink=out[-1];
            ink|=ink<<16;
            ink|=ink<<32;
            do {
                *(Group *)out=ink;
                out+=4;
                n-=4;
            } while(n>=4);
            from=out-1;
        } else if(d>=4) {
            while(n>=4) {
                *(Group *)out=*(const Group *)from;
                out+=4;
                from+=4;
                n-=4;
            }
        }
        while(n--)*out++=*from++;
        prev=out[-1];
    }
    return p==end && out==finish;
}
