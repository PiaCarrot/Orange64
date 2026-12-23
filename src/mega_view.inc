// The HUD prism uses the original 32 phase palette.
// Motion, projection and lighting stay in the battle stage.
__asm__(".pushsection .rodata\n.balign 16\nmega_shell:\n.incbin \"art/mega.fx\"\n.popsection");
typedef struct {
    uint16_t colors[32][4];
    uint8_t span[56][2], image[4][56][14];
} MegaShell;
_Static_assert(sizeof(MegaShell)==3504,"Mega tile pack");
extern const MegaShell mega_shell[2];

#include "mega_badge.inc"

typedef struct {uint16_t x; uint8_t y,scale;} MegaBadge;
static MegaBadge marks[2];
static unsigned badge_phase(const Duel *d) {
    // IslandWalker advances the HUD prism every fourth VBlank.
    return (unsigned)(d->clock*15.f)&31u;
}
static void paint_badge(MegaBadge mark,unsigned phase,bool flush) {
    const uint16_t (*ramp)[4]=mega_shell[0].colors;
    uint16_t colors[4]={0,ramp[phase][2],ramp[(phase+4)&31][2],ramp[(phase+8)&31][2]};
    int s=mark.scale;
    for(int row=0;row<8;row++) {
        uint16_t *dst=fb+(mark.y+s*row)*320+mark.x;
        for(int x=0;x<7;x++) {
            unsigned k=(mega_badge_rows[row]>>(14-2*x))&3;
            if(!k)continue;
            dst[x*s]=colors[k];
            if(s==2)dst[x*2+1]=dst[320+x*2]=dst[321+x*2]=colors[k];
        }
        if(flush)for(int i=0;i<s;i++)data_cache_hit_writeback(dst+i*320,s*14);
    }
}
static void mega_badge(const Duel *d,int side,int x,int y,int scale) {
    MegaBadge m={x,y,scale};
    marks[side&1]=m;
    round_rect(x-2,y-2,scale*7+4,scale*8+4,DEEP);
    paint_badge(m,badge_phase(d),false);
}

static void wash(surface_t *frame,uint8_t r,uint8_t g,uint8_t b,int opacity) {
    if(opacity<=0)return;
    if(opacity>255)opacity=255;
    rdpq_attach(frame,NULL);
    rdpq_set_mode_standard();
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    rdpq_set_prim_color(RGBA32(r,g,b,opacity));
    rdpq_fill_rectangle(0,0,320,240);
    rdpq_detach_wait();
}
