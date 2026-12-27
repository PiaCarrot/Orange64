// Build IWF4 / IWS4 from the editable IWF3 / IWS3 sound banks. Keep
// plain and LZ4 packets unless prediction saves at least four PI lines.
// Selection uses integers only and doesn't alter how a sound is mixed.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "block_lz4.h"
#include "effect_codes.h"

enum { HEADER=4096, CAPACITY=FX_SAMPLES+FX_MARGIN };
#define WIDTHS(a,b,c,d,e) {a,b,c,d,e},
static const int widths[FX_BOOK_COUNT][5]={ FX_BOOKS(WIDTHS) };
#undef WIDTHS
static int prices[FX_BOOK_COUNT][256];
static unsigned codes[FX_BOOK_COUNT][256];
static unsigned used, blocks;

static void require(int ok,const char *why) {
    if(!ok) {
        fprintf(stderr,"Effect packet: %s\n",why);
        exit(EXIT_FAILURE);
    }
}

static unsigned get16(const uint8_t *p) { return ((unsigned)p[0]<<8)|p[1]; }
static unsigned get32(const uint8_t *p) { return (get16(p)<<16)|get16(p+2); }
static void put16(uint8_t *p,unsigned v) { p[0]=v>>8; p[1]=v; }
static void put32(uint8_t *p,unsigned v) { put16(p,v>>16); put16(p+2,v); }
static unsigned span(unsigned len) { return (len+2+15)&~15u; }

// Use the residual byte directly to index each table, including negative
// residuals folded into the odd slots of a signed-magnitude interleave.
static void initialize(void) {
    static const unsigned prefix[5]={0,2,6,14,15};
    for(int k=0;k<FX_BOOK_COUNT;k++) {
        int z=0;
        for(int t=0;t<5;t++) {
            int w=widths[k][t];
            for(int i=0;i<(1<<w) && z<256;i++,z++) {
                unsigned r=(uint8_t)((z>>1)^-(z&1));
                prices[k][r]=(t==4?4:t+1)+w;
                codes[k][r]=(prefix[t]<<w)+i;
            }
        }
        require(z==256,"incomplete book");
    }
}

// In-place decode never overwrites a byte before it's read (even if
// refilling one byte at a time). Encoder and console use the same scratch.
static unsigned packet(const uint8_t *src,unsigned len,unsigned n,uint8_t *dest) {
    uint8_t d[FX_SAMPLES], decoded[CAPACITY];
    if(len==n)memcpy(d,src,n);
    else require(decompress_lz4_full_inplace(src,len,d,n)==(int)n,"invalid source LZ4");
    blocks++;
    unsigned best=span(len), lag=0, chosen=0, packed=0;
    for(unsigned l=0;l<=255 && l<=n/2;l++) {
        int hist[256]={0};
        unsigned skip=l?l:n;
        for(unsigned i=0;i<skip;i++)hist[d[i]]++;
        for(unsigned i=skip;i<n;i++)hist[(uint8_t)(d[i]-d[i-skip])]++;
        for(int k=0;k<FX_BOOK_COUNT;k++) {
            unsigned bits=0;
            for(int i=0;i<256;i++)bits+=hist[i]*prices[k][i];
            unsigned size=(bits+7)/8+1;
            if(span(size)<best) {
                best=span(size);
                chosen=k;
                lag=l;
                packed=size;
            }
        }
    }
    // Avoid the predictor cost for marginal byte savings.
    if(!packed || best+64>span(len))goto original;
    unsigned pos=0, count=0, bits=0;
    for(unsigned i=0;i<n;i++) {
        uint8_t r=d[i]-(lag && i>=lag?d[i-lag]:0);
        int price=prices[chosen][r];
        bits=(bits<<price)|codes[chosen][r];
        count+=price;
        while(count>=8) {
            count-=8;
            dest[pos++]=bits>>count;
        }
        if(i+1>CAPACITY-best+pos)goto original;
    }
    if(count)dest[pos++]=bits<<(8-count);
    dest[pos++]=lag;
    require(pos==packed,"incorrect packet size");
    unsigned code=((chosen+1)<<11)|packed;
    uint8_t *tail=decoded+CAPACITY-best;
    memcpy(tail,dest,packed);
    require(fx_unpack(code,tail,decoded,n) && !memcmp(d,decoded,n),"in-place round trip");
    used++;
    return code;

original:
    memcpy(dest,src,len);
    return len;
}

int main(int argc,char **argv) {
    require(argc==3,"expected source and destination");
    FILE *input=fopen(argv[1],"rb");
    require(input && !fseek(input,0,SEEK_END),"source not readable");
    long total=ftell(input);
    require(total>=HEADER && total<=255L*65535*16+HEADER && !(total&15),"file size");
    rewind(input);
    uint8_t *src=malloc(total), *out=calloc(total,1);
    require(src && out && fread(src,1,total,input)==(size_t)total,"cannot load bank");
    fclose(input);
    require((!memcmp(src,"IWF3",4) || !memcmp(src,"IWS3",4)) &&
            get16(src+4)==255 && get16(src+6)==22050 && get32(src+8)==total,"header");
    memcpy(out,src,HEADER);
    out[3]='4';
    initialize();
    unsigned pos=HEADER,cursor=HEADER,count=0;
    for(unsigned i=1;i<=255;i++) {
        const uint8_t *entry=src+i*16;
        if(!get16(entry)) {
            static const uint8_t empty[16]={0};
            require(!memcmp(entry,empty,16),"dirty empty slot");
            continue;
        }
        unsigned gain=get16(entry+2), frames=get32(entry+8), len=get16(entry+12);
        unsigned end=pos+get16(entry+14)*16;
        require(get16(entry)==i && gain && gain<=124 && frames &&
                get32(entry+4)==pos && end<=total,"directory");
        count++;
        unsigned start=cursor;
        uint8_t *next=out+i*16+12;
        put32(out+i*16+4,start);
        while(frames) {
            unsigned n=frames>FX_SAMPLES?FX_SAMPLES:frames;
            require(len && len<=n && pos+span(len)<=end,"source length");
            unsigned code;
            if(fx_voice(i)!=1) {
                memcpy(out+cursor,src+pos,len);code=len;blocks++;
            } else code=packet(src+pos,len,n,out+cursor);
            put16(next,code);
            next=out+cursor+(code&FX_MASK);
            cursor+=span(code&FX_MASK);
            unsigned following=get16(src+pos+len);
            for(unsigned k=len+2;k<span(len);k++)require(!src[pos+k],"padding");
            pos+=span(len);
            len=following;
            frames-=n;
        }
        require(pos==end && !len,"terminator");
        put16(next,0);
        put16(out+i*16+14,(cursor-start)/16);
    }
    require(pos==total && get32(src+12)==count,"sound count or trailing data");
    put32(out+8,cursor);
    FILE *output=fopen(argv[2],"wb");
    require(output && fwrite(out,1,cursor,output)==cursor && !fclose(output),"cannot write bank");
    printf("%s: %u sounds, %u/%u predicted packets, %ld -> %u bytes\n",
           argv[1],count,used,blocks,total,cursor);
    free(src);
    free(out);
    return 0;
}
