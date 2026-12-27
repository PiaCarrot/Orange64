// Feed the production PI reader directly from the generated DragonFS member.
// Compare the bytes before wrapping, changing the speaker or substituting names.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "info.h"
#include "island_text.h"
#include "battle_data.h"
#include "bag.h"

enum { BASE=0x10000000 };
static const uint8_t *rom;
static unsigned size,reads;

static uint32_t dfs_rom_addr(const char *name) {assert(!strcmp(name,"words.bin"));return BASE;}
static unsigned dfs_rom_size(const char *name) {assert(!strcmp(name,"words.bin"));return size;}
static void read_motion(void *dst,uint32_t at,unsigned count) {
    assert(count && !((at|(uintptr_t)dst|count)&15));
    assert(at>=BASE && count<=size && at-BASE<=size-count);
    memcpy(dst,rom+at-BASE,count);
    reads++;
}
#include "../src/word_archive.c"

static uint8_t *load(const char *path,unsigned *length) {
    FILE *f=fopen(path,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    long n=ftell(f);
    assert(n>0 && !fseek(f,0,SEEK_SET));
    uint8_t *p=malloc(n);
    assert(p && fread(p,1,n,f)==(size_t)n && !fclose(f));
    *length=(unsigned)n;
    return p;
}

static void check(unsigned bank,unsigned count,unsigned i,const uint8_t *original,unsigned n) {
    uint8_t output[MAX_ROW+1];
    assert(n>0 && n<=MAX_ROW);
    memset(output,0xa5,sizeof output);
    assert(word_record(bank,count,i,output,n)==n);
    assert(!memcmp(original,output,n) && output[n]==0xa5);
    memset(output,0x5a,sizeof output);
    assert(!word_record(bank,count,i,output,n-1) && output[n-1]==0x5a);
}

static void check_notes(void) {
    unsigned bytes;
    uint8_t *b=load("filesystem/bag.notes",&bytes);
    unsigned count=bag_num_items();
    assert(bytes==count*112);
    for(unsigned i=count;i-->0;) {
        const uint8_t *src=b+112*i;
        assert(src[111]==0);
        check(WORD_NOTES,count,i,src,strlen((const char *)src)+1);
        const BagItem *item=bag_at(i);
        assert(!strcmp(item->description,bag_description(item->id)));
        unsigned before=reads;
        assert(!strcmp((const char *)src,bag_description(item->id)) && reads==before);
    }
    free(b);
}

static void check_story(void) {
    char line[1024],speaker[24];
    unsigned bytes;
    uint8_t *b=load("filesystem/island.bin",&bytes);
    unsigned count=half(b+4);
    assert(count==ISLE_COUNT-1 && word(b+8)==bytes);
    for(unsigned i=0;i<count;i++) {
        unsigned p=16+i*4,at=2*half(b+p),n=half(b+p+2);
        assert(at+n<=bytes);
        check(WORD_STORY,count,i,b+at,n);
        assert(island_read(i+1,line,sizeof line,speaker,"Orange","Pokémon\npocket\n1234"));
        assert(!strcmp((char *)b+at,speaker) && *line);
    }
    free(b);
}

static void check_info(void) {
    unsigned bytes;
    uint8_t *b=load("filesystem/info.bin",&bytes);
    unsigned moves=half(b+4),abilities=half(b+6);
    unsigned count=moves+abilities+half(b+8);
    assert(moves==BD_NUM_ATTACKS && abilities==BD_NUM_ABILITIES+1);
    assert(half(b+8)==BD_NUM_POKEMON && word(b+12)==bytes);
    for(unsigned i=0;i<count;i++) {
        unsigned p=16+i*4,at=16*half(b+p),n=b[p+2],category=b[p+3];
        assert(at+n<=bytes);
        uint8_t row[256];
        memcpy(row,b+at,n);
        row[n]=category;
        check(WORD_INFO,count,i,row,n+1);
        const char *s=(const char *)row;
        if(i<moves)assert(!strcmp(s,info_move(i+1)));
        else if(i<moves+abilities)assert(!strcmp(s,info_ability(i-moves)));
        else {
            const InfoDex *d=info_dex(i-moves-abilities+1);
            assert(d && d->height==half(row) && d->weight==half(row+2));
            assert(d->height_us==half(row+4) && d->weight_us==half(row+6));
            assert(!strcmp(d->category,s+8) && !strcmp(d->text,s+8+category));
        }
    }
    free(b);
}

static void bad_records(uint8_t *image) {
    uint8_t out[MAX_ROW];
    WordArchive a;
    assert(!open_words(&a,0,size) && !open_words(&a,BASE,size-1));
    for(unsigned i=0;i<18;i+=2) {
        uint8_t keep[2];
        memcpy(keep,image+i,2);
        memset(image+i,0,2);
        if(keep[0] || keep[1])assert(!open_words(&a,BASE,size));
        memcpy(image+i,keep,2);
    }
    assert(open_words(&a,BASE,size));
    unsigned count=a.count[0];
    assert(!read_words(&a,WORD_BANKS,count,0,out,sizeof out));
    assert(!read_words(&a,0,count+1,0,out,sizeof out));
    assert(!read_words(&a,0,count,count,out,sizeof out));
    assert(!read_words(&a,0,count,0,NULL,sizeof out));
    uint8_t *ptr=image+a.lookup;
    memset(ptr,0xff,4);
    assert(!read_words(&a,0,count,0,out,sizeof out));
    memset(ptr,0,4);
    assert(!read_words(&a,0,count,0,out,sizeof out));
    uint32_t addr=(a.first<<11)|1;
    for(int j=0;j<4;j++)ptr[j]=(uint8_t)(addr>>(24-8*j));
    image[a.first]=255;
    assert(!read_words(&a,0,count,0,out,sizeof out));
    image[a.first]=0;
    a.words[2]=a.words[3]=0xff;
    assert(!read_words(&a,0,count,0,out,sizeof out));
}

int main(void) {
    uint8_t *image=load("build/words.bin",&size);
    rom=image;
    check_notes();
    check_story();
    check_info();
    unsigned rows=half(rom+8)+half(rom+10)+half(rom+12);
    bad_records(image);
    printf("Verified %u cartridge text rows, substitutions, measurements, note cache and invalid reads\n",rows);
    free(image);
    return 0;
}
