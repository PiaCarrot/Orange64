// Check the same page boundaries and in-place restoration used by Fly.
// Optional raw outputs let the host compare with another atlas revision.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "air_routes.h"

// Check every address, including marks beyond 2 and 4 MiB in IWF9,
// without writing a synthetic multi-megabyte file. The first page is
// one cache line short so every later group starts at maximum bias.
static void directory_edges(void) {
    AirDirectory d={.magic=AIR_MAGIC,.columns=AIR_COLUMNS,.rows=AIR_ROWS,
                    .pages=AIR_CAPACITY-1};
    const unsigned full=sizeof(AirTile)+sizeof(AirRelief);
    unsigned bytes=0;
    for(unsigned i=0;i<=d.pages;i++) {
        if(!(i%AIR_GROUP))d.base[i/AIR_GROUP]=bytes/AIR_BASE_BYTES;
        unsigned delta=bytes-d.base[i/AIR_GROUP]*AIR_BASE_BYTES;
        assert(!(delta%AIR_UNIT) && delta/AIR_UNIT<1024);
        d.line[i]=(delta/AIR_UNIT<<6)|54; // full descriptor and relief
        if(i<d.pages)bytes+=full-(i?0:AIR_UNIT);
    }
    d.bytes=bytes;
    unsigned used=0;
    for(unsigned y=0;y<AIR_ROWS;y++) {
        d.row[y]=used;
        for(unsigned x=0;x<AIR_COLUMNS && used<d.pages;x++,used++)
            d.page[y][x]=AIR_PAGE+x;
    }
    d.row[AIR_ROWS]=used;
    assert(used==d.pages && air_directory_valid(&d,sizeof(d)+bytes));
    assert(!air_format(AIR_WIDE?0x49574638:0x49574639));
    assert(bytes==d.pages*full-AIR_UNIT);
    if(AIR_WIDE)assert(bytes>4*1024*1024);
    for(unsigned i=0;i<d.pages;i++) {
        AirPacket p;
        unsigned y=i/AIR_COLUMNS,x=i%AIR_COLUMNS;
        assert((unsigned)d.row[y]+d.page[y][x]-AIR_PAGE==i);
        assert(air_packet(&d,i,&p));
        assert(p.offset==(i?full*i-AIR_UNIT:0));
        assert(p.image==(i?1024:1024-AIR_UNIT) && p.body==128 && p.detail==256);
    }
    d.pages=AIR_CAPACITY;
    assert(!air_directory_valid(&d,sizeof(d)+bytes));
}

static uint16_t word(const void *ptr) {
    const uint8_t *p=ptr;
    return (uint16_t)((unsigned)p[0]<<8 | p[1]);
}
static uint32_t dword(const void *ptr) {
    const uint8_t *p=ptr;
    return (uint32_t)word(p)<<16 | word(p+2);
}
static void header(AirDirectory *d) {
    d->magic=dword(&d->magic);
    d->columns=word(&d->columns);d->rows=word(&d->rows);
    d->pages=dword(&d->pages);d->bytes=dword(&d->bytes);
    for(unsigned i=0;i<256;i++)d->ink[i]=word(d->ink+i);
    for(unsigned i=0;i<AIR_ROWS+2;i++)d->row[i]=word(d->row+i);
    for(unsigned i=0;i<AIR_CAPACITY;i++)d->line[i]=word(d->line+i);
    for(unsigned i=0;i<AIR_CAPACITY/AIR_GROUP;i++)d->base[i]=word(d->base+i);
}

static void zeros(const uint8_t *p,unsigned n) {
    while(n--)assert(*p++==0);
}

// Read each bit by byte in wire order, independently of the runtime's
// native word loads, population count and forward expansion.
static void check_sparse(const uint8_t *src,unsigned bytes,const uint8_t *raw) {
    unsigned pos=16;
    for(unsigned i=0;i<128;i++) {
        if(src[(i/8)^7]&(1u<<(i%8))) {
            assert(pos+8<=bytes && !memcmp(raw+i*8,src+pos,8));
            pos+=8;
        } else zeros(raw+i*8,8);
    }
    assert(pos==bytes);
}

// Check literal contents and each match against the finished image,
// independently of grouped stores, shared input/output and cache alignment.
static unsigned run(const uint8_t **r,const uint8_t *end,unsigned n) {
    if(n==15) {
        unsigned b;
        do {
            assert(*r<end);
            b=*(*r)++;
            n+=b;
        } while(b==255);
    }
    return n;
}
static void check_lz(const uint8_t *src,unsigned bytes,const uint8_t *raw) {
    unsigned n=word(src+16),pos=0;
    assert(n && n+18<=bytes && bytes-n<34);
    assert(!memcmp(src,raw+1008,16));
    zeros(src+18,bytes-n-18);
    const uint8_t *end=src+bytes,*p=end-n;
    while(p<end) {
        unsigned token=*p++;
        n=run(&p,end,token>>4);
        assert(n<=(unsigned)(end-p) && pos+n<=1008 && !memcmp(raw+pos,p,n));
        p+=n;pos+=n;
        if(p==end)break;
        unsigned distance=*p++;
        if(distance>=248) {
            assert(p<end);
            distance=((distance&7)<<8)|*p++;
        }
        n=run(&p,end,token&15)+4;
        assert(distance && distance<=pos && pos+n<=1008);
        for(unsigned i=0;i<n;i++,pos++)assert(raw[pos]==raw[pos-distance]);
    }
    assert(pos==1008);
}

static void lz_edges(void) {
    AirDirectory d={.pages=1,.flags={AIR_CLEAR}};
    for(unsigned n=0;n<=1024;n+=16) {
        AirPacket p={0};
        d.bytes=n+64;
        d.line[1]=(d.bytes/16)<<6;
        d.magic=AIR_IWF7;
        assert(air_packet(&d,0,&p)==!n);
        d.magic=AIR_MAGIC;
        assert(air_packet(&d,0,&p)==(!n || (n>=32 && n<1024)));
        if(n>=32 && n<1024)assert(p.lz && !p.sparse && !p.trailing && p.image==n);
    }
    // One literal, a 1002-byte overlapping match and five literals.
    const uint8_t block[]={0x1f,0x55,1,255,255,255,218,0x50,1,2,3,4,5};
    _Alignas(16) AirTile tile;
    for(unsigned bad=0;bad<=7;bad++) {
        memset(&tile,0xa5,sizeof(tile));
        unsigned size=bad==7?48:32;
        uint8_t *wire=tile.image+1024-size;
        for(unsigned i=0;i<16;i++)wire[i]=i;
        wire[16]=0;wire[17]=sizeof(block);wire[18]=0;
        memcpy(wire+19,block,sizeof(block));
        switch(bad) {
            case 1:wire[17]=0;break;        // missing stream
            case 2:wire[17]=15;break;       // collides with the header
            case 3:wire[21]=0;break;        // zero distance
            case 4:wire[21]=2;break;        // no earlier source
            case 5:wire[25]=240;break;      // output overflow
            case 6:wire[26]=0xf0;break;     // truncated literals
            case 7:wire[17]+=16;break;      // match would overwrite unread bytes
        }
        assert(air_expand_lz(tile.image,size)==!bad);
        for(unsigned i=1024;i<sizeof(tile);i++)assert(((uint8_t *)&tile)[i]==0xa5);
        if(bad)continue;
        for(unsigned i=0;i<1003;i++)assert(tile.image[i]==0x55);
        assert(!memcmp(tile.image+1003,block+8,5));
        for(unsigned i=0;i<16;i++)assert(tile.image[1008+i]==i);
    }
}

static void sparse_edges(void) {
    AirDirectory d={.magic=AIR_MAGIC,.pages=1,.flags={AIR_SPARSE}};
    for(unsigned n=0;n<=1024;n+=16) {
        AirPacket p={0};
        d.bytes=n+64;
        d.line[1]=(d.bytes/16)<<6;
        d.magic=AIR_IWF6;
        assert(!air_packet(&d,0,&p));
        d.magic=AIR_MAGIC;
        bool valid=n>=32 && n<1024;
        assert(air_packet(&d,0,&p)==valid);
        if(!valid)continue;
        assert(p.sparse && !p.trailing && p.image==n && p.body==64);
        // Exercise both sides of the mask boundary, including streams
        // that catch up with their input and an explicitly stored zero.
        for(unsigned start=0;start<128;start++) {
            uint8_t src[1024]={0};
            unsigned pos=16;
            for(unsigned i=0;i<128;i++)if((i+128-start)%128<(n-16)/8) {
                src[(i/8)^7]|=1u<<(i%8);
                if(pos>16)memset(src+pos,i+1,8);
                pos+=8;
            }
            assert(pos==n);
            _Alignas(16) AirTile tile={0};
            memset(tile.image,0xa5,sizeof(tile.image));
            uint8_t *wire=tile.image+air_prefix(&p);
            memcpy(wire,src,n);
            wire[0]^=1;
            assert(!air_restore(&p,&tile));
            wire[0]^=1;
            assert(!memcmp(wire,src,n));
            assert(air_restore(&p,&tile));
            check_sparse(src,n,tile.image);
        }
    }
}

static void restore(AirDirectory *d,unsigned page,const AirPacket *p,const uint8_t *src,
                    AirTile *tile,AirRelief *extra) {
    uint8_t *raw=(uint8_t *)tile;
    memset(tile,0xa5,sizeof(*tile));
    memset(extra,0xa5,sizeof(*extra));
    unsigned skip=air_prefix(p),bytes=p->image+p->body;
    assert(!((p->offset|bytes|p->detail|skip)&15));
    assert(skip+bytes<=sizeof(*tile) && p->detail<=sizeof(*extra));
    memcpy(raw+skip,src,bytes);
    if(p->detail)memcpy(extra,src+bytes,p->detail);
    air_clear_padding(p,tile,extra);
    // The padding operation must not overlap any active DMA lines.
    assert(!memcmp(raw+skip,src,bytes) && !memcmp(extra,src+bytes,p->detail));
    if(air_expands(p))for(unsigned i=0;i<skip;i++)assert(raw[i]==0xa5);
    assert(air_restore(p,tile));
    if(p->lz)check_lz(src,p->image,raw);
    else if(p->sparse)check_sparse(src,p->image,raw);
    else {
        zeros(raw,skip);
        assert(!memcmp(raw+skip,src,p->image));
        zeros(raw+skip+p->image,1024-skip-p->image);
    }
    assert(!memcmp(raw+1024,src+p->image,p->body));
    zeros(raw+1024+p->body,128-p->body);
    if(p->detail)zeros((uint8_t *)extra+p->detail,sizeof(*extra)-p->detail);
    // Every slot rotates. Change TLUT[0] to opaque once as a regression
    // check: even a page with no stored texels must then draw the surface.
    unsigned slot=page%AIR_SLOTS;
    uint64_t before=d->transparent,mask=UINT64_C(1)<<slot;
    uint16_t first=d->ink[0];
    d->ink[0]=first|1;
    air_surface_slot(d,slot,p);
    assert(air_surface_visible(d,slot));
    d->ink[0]=first;
    air_surface_slot(d,slot,p);
    bool clear=!p->image && !(first&1);
    assert(air_surface_visible(d,slot)!=clear);
    assert(!((d->transparent^before)&~mask));
    if(clear)zeros(tile->image,1024);
    // A restored descriptor cannot reference data beyond its DMA span.
    uint8_t n=tile->n;
    tile->n=13;
    assert(!air_restore(&(AirPacket){.body=p->body,.detail=p->detail},tile));
    tile->n=n;
}

int main(int argc,char **argv) {
    assert(argc==1 || argc==2 || argc==4);
    directory_edges();
    sparse_edges();
    lz_edges();
    if(argc==2 && !strcmp(argv[1],"--limits")) {
        printf("Fly grid %dx%d, %d pages, %zu directory bytes verified\n",
               AIR_COLUMNS,AIR_ROWS,AIR_CAPACITY-1,sizeof(AirDirectory));
        return 0;
    }
    bool streaming=argc>=2 && !strcmp(argv[1],"-");
#ifdef _WIN32
    if(streaming)_setmode(_fileno(stdin),_O_BINARY);
#endif
    FILE *f=streaming?stdin:fopen(argc>=2?argv[1]:"filesystem/routes.bin","rb");
    FILE *base=argc==4?fopen(argv[2],"wb"):NULL,*detail=argc==4?fopen(argv[3],"wb"):NULL;
    assert(f && (argc!=4 || (base && detail)));
    long size=0;
    if(!streaming) {
        assert(!fseek(f,0,SEEK_END));
        size=ftell(f);
        assert(size>0 && !fseek(f,0,SEEK_SET));
    }
    AirDirectory dir;
    assert(fread(&dir,1,sizeof(dir),f)==sizeof(dir));
    header(&dir);
    if(streaming)size=sizeof(dir)+dir.bytes;
    assert(air_directory_valid(&dir,(unsigned)size) && !dir.transparent);
    assert(!air_directory_valid(&dir,(unsigned)size-16));
    AirPacket p;
    unsigned page=0,offset=0,profiles=0,blank=0,props=0,sparse=0,lz=0;
    for(unsigned y=0;y<AIR_ROWS;y++) {
        assert(dir.row[y]==page);
        for(unsigned x=0;x<AIR_COLUMNS;x++) {
            unsigned key=dir.page[y][x];
            if(key<AIR_HIT)continue;
            assert(key==AIR_PAGE+page-dir.row[y]);
            assert(air_packet(&dir,page,&p) && p.offset==offset);
            uint8_t src[sizeof(AirTile)+sizeof(AirRelief)];
            unsigned span=p.image+p.body+p.detail;
            assert(span<=sizeof(src) && fread(src,1,span,f)==span);
            offset+=span;
            _Alignas(16) AirTile tile;
            _Alignas(16) AirRelief extra;
            restore(&dir,page,&p,src,&tile,&extra);
            sparse+=p.sparse;
            lz+=p.lz;
            if(p.detail) {
                profiles++;
                assert(word(&tile.profile)==profiles);
            }
            if(!air_surface_visible(&dir,page%AIR_SLOTS)) {
                // Transparent ground does not remove the tile, its model
                // list or landmarks from the later object pass.
                blank++;props+=tile.n+tile.marks;
            }
            if(base)assert(fwrite(&tile,1,sizeof(tile),base)==sizeof(tile));
            if(detail && p.detail)assert(fwrite(&extra,1,sizeof(extra),detail)==sizeof(extra));
            uint8_t flags=dir.flags[page];
            uint32_t magic=dir.magic;
            dir.magic=AIR_IWF7;
            dir.flags[page]=(flags&63)|(p.image?AIR_CLEAR:AIR_TRAILING);
            assert(!air_packet(&dir,page,&p));
            dir.magic=magic;
            dir.flags[page]=flags;
            page++;
        }
    }
    assert(page==dir.pages && offset==dir.bytes && fgetc(f)==EOF);
    assert(!air_packet(&dir,page,&p));
    dir.line[0]|=63;
    assert(!air_packet(&dir,0,&p));
    if(base)assert(!fclose(base) && !fclose(detail));
    fclose(f);
    printf("Fly verified %u pages (%u sparse, %u LZ), %u reliefs, %u transparent surfaces with %u objects retained\n",
           page,sparse,lz,profiles,blank,props);
    return 0;
}
