// Run the cartridge decoder against every sector, independently of the
// Python packer's self-test. Optional output is useful for comparing CI8
// pages with the original survey. No game save or ROM is opened.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "ground_codec.h"
#include "world.h"
#include "shore_archive.h"

enum { HEADER=16+sizeof(GroundBook), ENTRY=8 };
static uint32_t be32(const uint8_t *s) {
    return (uint32_t)ground_word(s)<<16 | ground_word(s+2);
}

static uint32_t crc(uint32_t state,const uint8_t *p,unsigned len) {
    static uint32_t table[256];
    if(!table[1])for(unsigned k=0;k<256;k++) {
        uint32_t v=k;
        for(int j=0;j<8;j++)v=(v>>1)^((v&1)?0xedb88320u:0);
        table[k]=v;
    }
    while(len--)state=table[(state^*p++)&255]^(state>>8);
    return state;
}

static void read_at(FILE *f,long offset,void *p,unsigned size) {
    assert(offset>=0 && !fseek(f,offset,SEEK_SET));
    assert(fread(p,1,size,f)==size);
}

static unsigned verify(FILE *f,unsigned base,unsigned limit,unsigned rate,FILE *dump) {
    uint8_t header[16],entry[8];
    GroundBook book;
    read_at(f,base,header,sizeof(header));
    assert(!memcmp(header,"IWG2",4) && be32(header+12)==rate);
    unsigned count=be32(header+4);
    assert(count && count<=29*27);
    read_at(f,base+16,&book,sizeof(book));
    assert(ground_book_valid(&book));
    uint32_t sum=0xffffffffu;
    unsigned end=HEADER+ENTRY*count;
    for(unsigned i=0;i<count;i++) {
        _Alignas(16) uint8_t src[GROUND_SECTOR],plane[GROUND_PLANE+1],out[GROUND_SECTOR+1];
        read_at(f,base+HEADER+i*ENTRY,entry,sizeof(entry));
        unsigned at=be32(entry),size=be32(entry+4);
        assert(at==((end+7)&~7u) && size>2 && size<=sizeof(src));
        assert(at<limit && size<=limit-at);
        end=at+size;
        read_at(f,base+at,src,size);
        unsigned pixels=(rate*8+4)*(rate*8+2);
        plane[pixels]=out[GROUND_SECTOR]=0xa5;
        assert(ground_decode(&book,src,size,plane,rate));
        ground_retile(plane,out,rate);
        assert(plane[pixels]==0xa5 && out[GROUND_SECTOR]==0xa5);
        sum=crc(sum,out,GROUND_SECTOR);
        if(dump)assert(fwrite(out,1,GROUND_SECTOR,dump)==GROUND_SECTOR);
        // A short DMA must fail, including a truncated span or guard.
        assert(!ground_decode(&book,src,size-1,plane,rate));
    }
    assert((sum^0xffffffffu)==be32(header+8));
    assert(rate==GROUND_HOME ? end==limit : limit-end<16);
    return count;
}

static const uint8_t *index_bytes;
static unsigned index_base,index_end,index_reads;
static void index_fetch(uint8_t *dst,uint32_t address,unsigned size) {
    assert(!((uintptr_t)dst&15) && !(address&7) && !(size&7));
    assert(address>=index_base && address+size<=index_end && size<=GROUND_INDEX_READ);
    memcpy(dst,index_bytes+(address-index_base),size);
    index_reads++;
}

static void far_pages(FILE *f,unsigned near,unsigned far,unsigned count,unsigned limit) {
    uint8_t table[2*(29*27+1)],expected[4];
    unsigned bytes=2*(count+1);
    read_at(f,near-bytes,table,bytes);
    read_at(f,near-((bytes+4+15)&~15u),expected,4);
    assert(!ground_word(table+bytes-2));
    _Alignas(16) uint8_t plane[GROUND_PLANE+1];
    uint8_t raw[sizeof(table)+16];
    GroundIndex cache;
    unsigned available=(bytes+4+15)&~15u;
    index_bytes=raw;
    index_base=near-available;
    index_end=near;
    read_at(f,index_base,raw,available);
    memset(plane,0xa5,sizeof(plane));
    ground_index_clear(&cache);
    assert(!ground_offset_pair(&cache,plane,near,available,0,index_fetch));
    assert(!ground_offset_pair(&cache,plane,near,available,available/2,index_fetch));
    uint32_t sum=0xffffffffu;
    for(unsigned page=1;page<=count;page++) {
        const uint8_t *entry=table+bytes-2*page;
        unsigned a=ground_word(entry)*8,b=ground_word(entry-2)*8;
        assert(b>a && b-a<=1024 && b<=limit-far);
        // A view across a channel may only have this pair of offsets.
        uint8_t peek[16];
        unsigned back=(2*(page+1)+7)&~7u;
        read_at(f,near-back,peek,16);
        assert(!memcmp(peek+(back-2*page-2),entry-2,4));
        // Force one miss for every page, including the last partial
        // group. A repeat must not request another PI transfer.
        ground_index_clear(&cache);
        memset(plane+GROUND_INDEX_BASE,0xcc,GROUND_INDEX_BYTES);
        unsigned before=index_reads;
        for(int j=0;j<2;j++) {
            const uint8_t *p=ground_offset_pair(&cache,plane,near,available,page,index_fetch);
            assert(p && !memcmp(p-2,entry-2,4) && index_reads==before+1);
        }
        _Alignas(16) uint8_t src[1024],dst[1025];
        read_at(f,far+a,src,b-a);
        dst[1024]=0xa5;
        if(b-a==1024)memcpy(dst,src,1024);
        else {
            assert(!ground_far_decode(src,b-a-8,dst));
            assert(ground_far_decode(src,b-a,dst));
        }
        assert(dst[1024]==0xa5);
        sum=crc(sum,dst,1024);
    }
    assert((sum^0xffffffffu)==be32(expected));
    assert(limit-far-8*ground_word(table)<16);
    // Alternate scan direction through the same four slots. Simulate
    // every overlapping full-size load by clearing the tags first.
    for(int pass=0;pass<4;pass++) {
        ground_index_clear(&cache);
        memset(plane+GROUND_INDEX_BASE,0xcc,GROUND_INDEX_BYTES);
        unsigned before=index_reads;
        for(unsigned i=0;i<count;i++) {
            unsigned page=(pass&1)?count-i:i+1;
            const uint8_t *p=ground_offset_pair(&cache,plane,near,available,page,index_fetch);
            assert(p && !memcmp(p-2,table+bytes-2*page-2,4));
        }
        assert(index_reads-before==(count+GROUND_INDEX_PAGES-1)/GROUND_INDEX_PAGES);
    }
    for(unsigned i=0;i<GROUND_INDEX_BASE;i++)assert(plane[i]==0xa5);
    assert(plane[GROUND_PLANE]==0xa5);
}

static void transitions(void) {
    GroundBook book={0};
    GroundPredict *p=&book.predict;
    for(unsigned i=0;i<(1u<<GROUND_BITS);i++) {
        // Four two-bit symbols. Direct pair, two literals, fixed run
        // of three empty pairs, then a run with its length in the DMA.
        unsigned prefix=i>>(GROUND_BITS-2);
        p->control[i]=prefix==0?2:prefix==1?0xb2:0xc2;
        p->columns[i]=prefix==0?1:prefix==2?3:0;
    }
    p->control[0]|=128;
    p->next[0][0]=1;
    p->next[1][1]=2;
    book.ink[1]=15;book.ink[2]=8;book.ink[130]=34;book.ink[131]=213;
    assert(ground_book_valid(&book));
    enum { PIXELS=(GROUND_SHORE*8+4)*(GROUND_SHORE*8+2), TAIL=PIXELS/2-6 };
    _Alignas(16) uint8_t src[]={0,6,0x1b,0,0,0,130,131,255,TAIL&255,TAIL>>8};
    _Alignas(16) uint8_t plane[PIXELS+1];
    memset(plane,0xa5,sizeof(plane));
    assert(ground_decode(&book,src,sizeof(src),plane,GROUND_SHORE));
    assert(plane[0]==15 && plane[1]==8 && plane[2]==34 && plane[3]==213);
    for(int i=4;i<PIXELS;i++)assert(plane[i]==0);
    assert(plane[PIXELS]==0xa5);
    assert(!ground_decode(&book,src,sizeof(src)-1,plane,GROUND_SHORE));
    src[9]++;
    assert(!ground_decode(&book,src,sizeof(src),plane,GROUND_SHORE));
    p->next[127][15]=128;
    assert(!ground_book_valid(&book));
    p->next[127][15]=0;
    // Exhaustively check the eight-lane validator against the format.
    for(int i=8;i<16;i++) {
        for(unsigned c=0;c<256;c++) {
            p->control[i]=c;
            unsigned bits=c&15;
            bool valid=bits && bits<=GROUND_BITS && (c<16 || (c>=128 && c<224));
            assert(ground_book_valid(&book)==valid);
        }
        p->control[i]=2;
    }
}

static void row_copies(void) {
    GroundBook book={0};
    GroundPredict *p=&book.predict;
    // Literal pair, 49 water pairs, copy from row zero, direct prediction,
    // then a long water span. The copied rare color must resume at row 3.
    for(unsigned i=0;i<(1u<<GROUND_BITS);i++) {
        unsigned s=i>>(GROUND_BITS-3);
        p->control[i]=s==0?0xb3:s==2?0xd3:s==3?3:0xc3;
        p->columns[i]=s==1?49:s==2?1:0;
    }
    book.ink[1]=15;book.ink[2]=8;book.ink[130]=34;book.ink[131]=213;
    p->next[3][0]=1;p->next[1][0]=2;
    assert(ground_book_valid(&book));
    enum { PIXELS=100*98, TAIL=PIXELS/2-52-1 };
    _Alignas(16) uint8_t fixed[]={0,6,5,0x38,0,0,130,131,255,TAIL&255,TAIL>>8};
    _Alignas(16) uint8_t dynamic[]={0,6,5,0x38,0,0,130,131,1,255,TAIL&255,TAIL>>8};
    _Alignas(16) uint8_t plane[PIXELS+1];
    uint8_t rows[256];
    ground_rows(&book,rows);
    plane[PIXELS]=0xa5;
    assert(ground_decode_rows(&book,fixed,sizeof(fixed),plane,GROUND_SHORE,rows));
    assert(plane[0]==34 && plane[1]==213 && plane[100]==34 && plane[101]==213);
    assert(plane[102]==15 && plane[103]==8 && plane[PIXELS]==0xa5);
    fixed[2]=0x40; // The first scanline has no predecessor.
    assert(!ground_decode(&book,fixed,sizeof(fixed),plane,GROUND_SHORE));
    memset(p->columns+256,0,128);
    assert(ground_decode(&book,dynamic,sizeof(dynamic),plane,GROUND_SHORE));
    assert(!ground_decode(&book,dynamic,8,plane,GROUND_SHORE));
    dynamic[8]=0;
    assert(!ground_decode(&book,dynamic,sizeof(dynamic),plane,GROUND_SHORE));
    dynamic[8]=51;
    assert(!ground_decode(&book,dynamic,sizeof(dynamic),plane,GROUND_SHORE));
    assert(plane[PIXELS]==0xa5);
}

static void lanes(void) {
    // Two narrow swatches and a split after row one. The last two bytes
    // belong to the first swatch. Storage between the streams is zero.
    _Alignas(16) uint8_t src[96]={2,0,'L','3',10,134,3};
    _Alignas(16) uint8_t dst[1025];
    memset(src+68,0xff,8);
    memset(src+76,0x1f,8);
    src[90]=16;src[91]=69;
    memset(src+92,0xff,4);
    dst[1024]=0xa5;
    assert(ground_far_decode(src,sizeof(src),dst));
    for(int i=0;i<1024;i++) {
        int x=i%32,y=i/32;
        int expected=y>=4?0:x<4?7:x<8?255:x<12?(y==0?17:y==1?70:84):0;
        assert(dst[i]==expected);
    }
    assert(dst[1024]==0xa5);
    assert(!ground_far_decode(src,sizeof(src)-8,dst));
    src[84]=1;
    assert(!ground_far_decode(src,sizeof(src),dst));
    src[84]=0;src[5]=9;
    assert(!ground_far_decode(src,sizeof(src),dst));
    src[5]=134;src[3]='X';
    assert(!ground_far_decode(src,sizeof(src),dst));

    // Just the bottom-right swatch. Its seven tag padding bytes must
    // stay zero and every previously occupied pixel outside it must clear.
    _Alignas(16) uint8_t crop[24]={2,0,0xf8,0x78,10};
    memset(crop+12,0xff,4);
    crop[22]=crop[23]=0xff;
    memset(dst,0xa5,sizeof(dst));
    assert(ground_far_decode(crop,sizeof(crop),dst));
    for(int i=0;i<1024;i++)assert(dst[i]==(i/32>=28 && i%32>=28?7:0));
    assert(dst[1024]==0xa5);
    assert(!ground_far_decode(crop,sizeof(crop)-8,dst));
    assert(!ground_far_decode(crop,8,dst));
    crop[11]=1;
    assert(!ground_far_decode(crop,sizeof(crop),dst));
    crop[11]=0;crop[2]=0xf7;
    assert(!ground_far_decode(crop,sizeof(crop),dst));
    crop[2]=0xf8;crop[3]=0x79;
    assert(!ground_far_decode(crop,sizeof(crop),dst));
    crop[1]=2;
    assert(!ground_far_decode(crop,sizeof(crop),dst));
}

static void malformed(void) {
    GroundBook book={0};
    _Alignas(16) uint8_t plane[GROUND_PLANE],raw[GROUND_PLANE+2]={0};
    assert(!ground_book_valid(&book));
    for(int i=0;i<(1<<GROUND_BITS);i++)book.code[i]=(GroundCode){1,4,0,0};
    assert(ground_book_valid(&book));
    for(unsigned i=2;i<sizeof(raw);i++)raw[i]=(uint8_t)i;
    assert(ground_decode(&book,raw,sizeof(raw),plane,GROUND_HOME));
    assert(!memcmp(plane,raw+2,sizeof(plane)));
    assert(!ground_decode(&book,raw,sizeof(raw)-1,plane,GROUND_HOME));
    assert(!ground_decode(&book,raw,1,plane,GROUND_HOME));
    assert(!ground_decode(&book,raw,sizeof(raw),plane,0));
    _Alignas(16) uint8_t span[]={0,6,0,0,0,0,255,0xff,0xff};
    assert(!ground_decode(&book,span,sizeof(span),plane,GROUND_SHORE));
    assert(!ground_decode(&book,span,sizeof(span)-1,plane,GROUND_SHORE));
    unsigned n=(GROUND_SHORE*8+4)*(GROUND_SHORE*8+2)/2-1;
    span[7]=n&255;span[8]=n>>8;
    assert(ground_decode(&book,span,sizeof(span),plane,GROUND_SHORE));
    span[5]=1;
    assert(!ground_decode(&book,span,sizeof(span),plane,GROUND_SHORE));
    span[5]=0;span[1]=5;
    assert(!ground_decode(&book,span,sizeof(span),plane,GROUND_SHORE));
    book.code[1].bits=11;
    assert(!ground_book_valid(&book));
    _Alignas(16) uint8_t material[1024]={0},dst[1024];
    assert(!ground_far_decode(material,63,dst));
    assert(!ground_far_decode(material,1024,dst));
    assert(ground_far_decode(material,64,dst));
    memset(material,255,576);
    assert(ground_far_decode(material,576,dst));
    for(int i=0;i<1024;i++)assert(dst[i]==255);
    material[0]=2;
    assert(!ground_far_decode(material,576,dst));
    // Two planar swatches. Column bases for the first, four high-bit
    // pairs packed into each byte of the second. All other tiles are sea.
    memset(material,2,64);
    material[0]=4;material[1]=6;
    for(int j=0;j<4;j++) {
        material[64+j]=32*j;
        material[76+j]=0x1b;
    }
    memset(material+68,0x12,4);
    memset(material+72,0x34,4);
    memset(material+80,0x56,4);
    memset(material+84,0x78,4);
    assert(ground_far_decode(material,88,dst));
    const uint8_t row[]={1,3,2,4};
    const uint8_t high[]={21,39,54,72};
    for(int y=0;y<4;y++)for(int x=0;x<4;x++) {
        assert(dst[32*y+x]==32*x+row[y]);
        assert(dst[32*y+4+x]==high[y]);
    }
    assert(!ground_far_decode(material,80,dst));
    material[1]=2;
    memset(material+76,0,4);
    assert(ground_far_decode(material,80,dst));
    material[79]=1;
    assert(!ground_far_decode(material,80,dst));
}

static void archive_formats(void) {
    assert(shore_archive_header(SHORE_IWS1,32,SHORE_FAR_TAG,0));
    assert(shore_packed(32,31,SHORE_FAR_TAG,0));
    assert(!shore_archive_header(SHORE_IWS1,31,SHORE_FAR_TAG,0));
    assert(!shore_archive_header(SHORE_IWS1,33,0,0));
    assert(!shore_archive_header(SHORE_IWS2,32,0,0));
    assert(!shore_archive_header(SHORE_IWS2,33,2,0));
    assert(!shore_archive_header(SHORE_IWS2,129,0,0));
    assert(!shore_archive_header(SHORE_IWS2,128,0,1));
    for(unsigned n=33;n<=128;n++) {
        assert(shore_archive_header(SHORE_IWS2,n,0,0));
        for(unsigned id=1;id<n;id++) {
            unsigned tagged=SHORE_FAR_TAG|0x12000;
            assert(shore_packed(n,id,0,tagged) && !shore_packed(n,id,0,0x12000));
            assert(shore_far_offset(n,tagged)==0x12000);
            assert(shore_archive_entry(n,id,0x10000,0x1000,0x11000,tagged,0x13000));
            assert(!shore_archive_entry(32,1,0x10000,0x1000,0x11000,tagged,0x13000));
        }
    }
}

int main(int argc,char **argv) {
    archive_formats();
    malformed();
    transitions();
    row_copies();
    lanes();
    FILE *home=fopen("filesystem/field.bin","rb");
    FILE *coast=fopen("filesystem/shores.bin","rb");
    FILE *dump=argc==2?fopen(argv[1],"wb"):NULL;
    assert(home && coast && (argc==1 || dump));
    assert(!fseek(home,0,SEEK_END));
    long len=ftell(home);
    assert(len>0);
    unsigned first=verify(home,0,(unsigned)len,GROUND_HOME,dump),total=first;
    FILE *horizon=fopen("filesystem/horizon.ci8","rb");
    assert(horizon && !fseek(horizon,0,SEEK_END));
    long length=ftell(horizon);
    uint8_t h[16];
    read_at(horizon,0,h,sizeof(h));
    assert(!memcmp(h,"IWFH",4) && be32(h+4)==first && be32(h+12)==length);
    unsigned toc=be32(h+8);
    if(toc) {
        assert(toc==((4+2*(first+1)+15)&~15u));
        far_pages(horizon,16+toc,16+toc,first,(unsigned)length);
    } else assert(length==16+1024*first);
    fclose(horizon);
    uint8_t head[16+16*DISTRICTS];
    read_at(coast,0,head,sizeof(head));
    assert(be32(head+4)==DISTRICTS &&
           shore_archive_header(be32(head),DISTRICTS,be32(head+8),be32(head+12)));
    assert(!fseek(coast,0,SEEK_END));
    unsigned size=ftell(coast),flags=be32(head+8);
    for(unsigned d=0;d<DISTRICTS;d++) {
        const uint8_t *entry=head+16+16*d;
        unsigned near=be32(entry+8),tagged=be32(entry+12);
        unsigned limit=d+1<DISTRICTS?be32(entry+16):size;
        assert(shore_archive_entry(DISTRICTS,d,be32(entry),be32(entry+4),near,tagged,limit));
        if(!d)continue;
        unsigned far=shore_far_offset(DISTRICTS,tagged);
        unsigned n=verify(coast,near,far-near,GROUND_SHORE,dump);
        if(shore_packed(DISTRICTS,d,flags,tagged))far_pages(coast,near,far,n,limit);
        else assert(limit==far+n*1024);
        total+=n;
    }
    if(dump)assert(!fclose(dump));
    fclose(home);fclose(coast);
    printf("CI8 verified %u full-density and %u shore sectors across %u banks\n",
           first,total-first,DISTRICTS);
    return 0;
}
