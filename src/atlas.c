#include "atlas.h"
#include <string.h>

__asm__(".pushsection .rodata\n.balign 16\nfield_atlas:\n.incbin \"build/field-atlas.bin\"\n.popsection");
typedef struct {
    uint16_t image, palette, colors;
    uint8_t bits, reserved;
} Entry;
_Static_assert(sizeof(Entry)==8,"field_atlas.py directory format");
extern Entry field_atlas[];

// Only used when the player changes expression in a close-up. Leave the
// ordinary field and battle drawing path on the original indexed atlas.
void atlas_read_rgba16(unsigned page,uint16_t *dest) {
    assert(page<ATLAS_COUNT);
    const Entry *e=field_atlas+page;
    const uint8_t *base=(const uint8_t *)field_atlas;
    const uint8_t *p=base+16*e->image;
    const uint16_t *lut=(const uint16_t *)(base+16*e->palette);
    if(e->bits==16)memcpy(dest,p,64*32*2);
    else if(e->bits==8) {
        for(int i=0;i<64*32;i++)dest[i]=lut[p[i]];
    } else {
        assert(e->bits==4);
        for(int i=0;i<64*32/2;i++) {
            dest[2*i]=lut[p[i]>>4];
            dest[2*i+1]=lut[p[i]&15];
        }
    }
}

void atlas_upload(unsigned page,const rdpq_texparms_t *parms) {
    assert(page<ATLAS_COUNT);
    const Entry *e=field_atlas+page;
    uint8_t *base=(uint8_t *)field_atlas;
    tex_format_t format=FMT_RGBA16;
    if(e->colors) {
        format=e->bits==4?FMT_CI4:FMT_CI8;
        rdpq_mode_tlut(TLUT_RGBA16);
        rdpq_tex_upload_tlut((uint16_t *)(base+16*e->palette),0,e->colors);
    } else atlas_end();
    surface_t img=surface_make_linear(base+16*e->image,format,64,32);
    rdpq_tex_upload(TILE0,&img,parms);
}
