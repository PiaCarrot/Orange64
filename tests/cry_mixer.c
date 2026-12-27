// Feed the actual cartridge mixer variable-sized buffers. Emit native
// mono samples so cry_audio.py can compare against the preview decoder.
#include "../src/cries.c"
#include <stdio.h>

static uint8_t *rom;
static unsigned size, start, end;
static pi_addr_t dfs_rom_addr(const char *name) {
    assert(!strcmp(name,"cries.iwc"));
    return (pi_addr_t)rom;
}
static unsigned dfs_rom_size(const char *name) {
    assert(!strcmp(name,"cries.iwc"));
    return size;
}
static int dma_read_async(void *dst, pi_addr_t source, unsigned n) {
    uintptr_t pos=source-(pi_addr_t)rom;
    assert(!(pos&15) && pos<size && n<=size-pos && n<=256);
    if (pos<16*(1+BD_NUM_DEX_POKEMON)) assert(n==16);
    else assert(!end || (pos>=start && pos+n<=end));
    memcpy(dst,rom+pos,n);
    return 0;
}
int decompress_lz4_full_inplace(const uint8_t *src,size_t len,uint8_t *dst,size_t max) {
    (void)src; (void)len; (void)dst; (void)max;
    abort();
}

static short stereo[2*BLOCK];
static void render(int count) {
    assert(count>0 && count<=BLOCK);
    memset(stereo,0,sizeof(stereo));
    cry_mix(stereo,count);
    for(int i=0;i<count;i++) assert(stereo[2*i]==stereo[2*i+1]);
}
static void interrupt(int first,int second,int boundary) {
    start=end=0;
    cry_start(first);
    // A custom call can be just 512 frames. Leave a full fade to test.
    int latest=queued.frames-INTERRUPT-1;
    if (boundary>latest) boundary=latest;
    render(boundary);
    assert(voice.frames>INTERRUPT);
    cry_start(second);
    assert(queued.frames && fade==INTERRUPT);
    int length=queued.frames;
    unsigned rate=queued.rate;
    cry_start(0);
    cry_start(65535);
    render(INTERRUPT-1);
    assert(fade==1 && queued.frames==length);
    render(10);
    assert(!queued.frames && !fade && voice.rate==rate && voice.frames==length-9);
    while(voice.frames) render(256);
    while(duck) render(256);
}

int main(void) {
    FILE *f=fopen("build/cries.iwc","rb");
    assert(f && fseek(f,0,SEEK_END)==0);
    size=ftell(f);
    rom=malloc(size);
    rewind(f);
    assert(rom && fread(rom,1,size,f)==size);
    fclose(f);
    for(unsigned i=1;i<=BD_NUM_POKEMON;i++) {
        cry_start(i);
        assert(queued.frames && queued.source==(pi_addr_t)rom+be32(rom+16*bd_base_species(i)+4));
    }
    int ima=0, packed=0, wrapped=0;
    for(unsigned i=1;i<=BD_NUM_DEX_POKEMON;i++) {
        const uint8_t *entry=rom+16*i;
        start=be32(entry+4);
        end=i==BD_NUM_DEX_POKEMON?size:be32(entry+20);
        int frames=be32(entry+8);
        cry_start(i);
        if (queued.rate) packed=i;
        else ima=i;
        if(queued.length)wrapped=i;
        assert(queued.frames==frames);
        static const int lengths[]={1,255,17,512,7,505,257,128};
        for(unsigned k=0;frames;k++) {
            int n=lengths[k%8];
            if(n>frames)n=frames;
            render(n);
            assert(!voice.rate || !ded.failed);
            for(int j=0;j<n;j++) stereo[j]=stereo[j*2];
            assert(fwrite(stereo,sizeof(short),n,stdout)==(size_t)n);
            frames-=n;
            assert(voice.frames==frames && !queued.frames);
        }
        assert(duck==DUCK);
        for(int j=0;j<4;j++) render(480);
        assert(!duck);
    }
    if(packed)interrupt(packed,packed,53);
    if(ima)interrupt(ima,ima,503);
    if(packed && ima) {
        interrupt(packed,ima,487);
        interrupt(ima,packed,501);
    }
    if(packed) {
        uint8_t *entry=rom+16*packed;
        unsigned pos=be32(entry+4);
        uint8_t saved=rom[pos];
        rom[pos]=255;
        cry_start(packed);
        render(BLOCK);
        assert(!voice.frames && !queued.frames && !duck);
        rom[pos]=saved;
        // A short directory entry may not read into the following cry.
        start=pos; end=pos+16;
        unsigned tag=be16(entry+14);
        entry[14]&=0xf0; entry[15]=1;
        cry_start(packed);
        render(BLOCK);
        assert(!voice.frames && !queued.frames && !duck);
        entry[14]=tag>>8;entry[15]=tag;
    }
    if(wrapped) {
        // A broken packet must silence this call without crossing its PI range.
        uint8_t *entry=rom+16*wrapped;
        start=be32(entry+4);
        unsigned tag=be16(entry+14);
        end=start+16*(tag&0x7fff);
        uint8_t saved=rom[start+3];
        rom[start+3]=255;
        cry_start(wrapped);
        render(BLOCK);
        assert(!voice.frames && !queued.frames && !duck);
        rom[start+3]=saved;
        entry[14]=0x80;entry[15]=1;
        end=start+16;
        cry_start(wrapped);
        render(BLOCK);
        assert(!voice.frames && !queued.frames && !duck);
        entry[14]=tag>>8;entry[15]=tag;
        if(packed)interrupt(wrapped,packed,504);
    }
    free(rom);
    return 0;
}
