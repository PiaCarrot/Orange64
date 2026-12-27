// Four short assembly lists describe the active look. Each piece is one
// batch copied from the original Orange at this distance or from the rack.
// Stream only the chosen materials at a change of clothes, never per draw.
#include <malloc.h>
#include "packet_dma.h"
typedef struct {uint32_t recipe[4],page[8],end;} Outfit;
#include "outfit_bank.inc"
_Static_assert(sizeof(Outfit)==52 && OUTFIT_LIST>=64,"Outfit packet directory");
static const uint8_t *dressed_model[4],*dressed_page[8];
static uint8_t *dressed;
static const Outfit *outfit;
static bool fitting;

static const uint8_t *outfit_page(unsigned page) {
    return outfit && page<8?dressed_page[page]:NULL;
}

static bool assemble_outfit(const Outfit *look) {
    const uint8_t *const classic[]={hero_close,hero_mesh,hero_far,hero_wide};
    static pi_addr_t rack;
    static unsigned length;
    if(!dressed) {
        rack=dfs_rom_addr("outfits.bin");
        length=dfs_rom_size("outfits.bin");
        if(!rack || !length)return false;
        dressed=memalign(16,OUTFIT_BYTES+OUTFIT_PAGES*4096+OUTFIT_LIST);
        if(!dressed)return false;
    }
    uint8_t *cloth=dressed+OUTFIT_BYTES;
    uint8_t *list=cloth+OUTFIT_PAGES*4096;
    unsigned limit=length;
    Outfit relocated;
    if(length!=OUTFIT_BANK_BYTES) {
        // The original rack and its assembly instructions stay untouched.
        // Read the selected row once using the assembly list scratch area.
        unsigned id=look-outfits,table=64*(OUTFIT_COUNT-1);
        if(length<=table || (length&15))return false;
        limit-=table;
        read_motion(list,rack+limit+64*(id-1),64);
        const uint32_t *row=(const uint32_t *)list;
        if(row[13]!=0x4957434c || row[14]!=id || row[15]!=OUTFIT_BANK_BYTES)return false;
        memcpy(&relocated,list,sizeof(relocated));
        look=&relocated;
    }
    unsigned used=0;
    for(unsigned lod=0;lod<4;lod++) {
        dressed_model[lod]=dressed+used;
        unsigned pos=look->recipe[lod],end=lod<3?look->recipe[lod+1]:look->end;
        if(pos>=end || end>limit || end-pos>OUTFIT_LIST)return false;
        read_motion(list,rack+pos,end-pos);
        const uint32_t *piece=(const uint32_t *)list;
        while(piece[1]) {
            unsigned from=*piece++,info=*piece++;
            unsigned bytes=info>>16,colors=info&0xffff;
            assert(bytes && !(bytes&7) && used+bytes+8<=OUTFIT_BYTES);
            Batch *b=(Batch *)(dressed+used);
            if(from>>31) {
                // The source was already converted by actors_init.
                memcpy(b,classic[lod]+(from&0x7fffffff),bytes);
            } else {
                // The PI needs exclusive cache lines. Read just beyond
                // an unaligned join and slide back at most eight bytes.
                uint8_t *aligned=dressed+((used+15)&~15u);
                if(from+bytes>limit)return false;
                read_motion(aligned,rack+from,bytes);
                if(aligned!=(uint8_t *)b)memmove(b,aligned,bytes);
                memset(dressed+used+bytes,0,8);
                prepare((uint8_t *)b);
            }
            assert(next_batch(b)==(Batch *)(dressed+used+bytes));
            used+=bytes;
            // Pairs are packed for Tiny3D. The odd tail is a raw Point.
            for(unsigned i=0;i<colors;i++) {
                unsigned change=*piece++,v=change>>24;
                assert(v<b->vertices);
                if(v>=(b->vertices&~1u))b->v[v].rgb=change&0xffffff;
                else *t3d_vertbuffer_get_color((T3DVertPacked *)b->v,v)=(change<<8)|255;
            }
        }
        memset(dressed+used,0,8);
        used=(used+8+15)&~15u;
    }
    assert(used<=OUTFIT_BYTES);
    data_cache_hit_writeback(dressed,used);
    for(unsigned i=0;i<8;i++) {
        unsigned pos=look->page[i],packed=pos>>20;
        dressed_page[i]=NULL;
        if(!pos)continue;
        pos&=0xfffff;
        // The in-place safety margin borrows the next unused fabric
        // buffer, then the already consumed assembly list.
        if(pos+(packed?packed:4096)>limit || cloth>=list ||
           !packet_fetch(cloth,4096+64,rack+pos,4096,packed))return false;
        if(packed)data_cache_hit_writeback(cloth,4096);
        dressed_page[i]=cloth;
        cloth+=4096;
    }
    return true;
}

void actor_outfit(unsigned id,bool preview) {
    static const Outfit *resident;
    fitting=preview;
    outfit=id && id<OUTFIT_COUNT?&outfits[id]:NULL;
    if(!outfit || outfit==resident)return;
    // finish_display has completed the preceding frame. The studio
    // chooses one look before drawing Orange. Classic bypasses this
    // buffer entirely, including on the first frame after changing back.
    if(!assemble_outfit(outfit)) {
        assertf(false,"Invalid outfit %u",id);
        outfit=NULL;
    }
    resident=outfit;
}
