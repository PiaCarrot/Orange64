// Alpha is only for the panels. The command cache remains RGBA16 with
// binary cutouts, so the RDP never has to filter the letters or the bars.
// Positions can reach column 319, even when the plate is only 15 px wide.
typedef struct { uint16_t x; uint8_t y,w,h; } HudPlate;
static HudPlate plates[12]; // four vitals, two team rails, four commands
static unsigned plate_count;
static bool caching_hud,show_prompt;

static void glass_plate(int x,int y,int w,int h) {
    if(caching_hud && plate_count<sizeof plates/sizeof *plates) {
        plates[plate_count++]=(HudPlate){x,y,w,h};
        return;
    }
    // A moving target arrow or a live damage meter bypasses the cache.
    // Use the same 3:1 tint in place, without a second framebuffer.
    const unsigned rb=(SLATE&0xf83e)*3,g=(SLATE&0x07c0)*3;
    for(int j=0;j<h;j++) {
        int edge=j==0 || j==h-1?2:j==1 || j==h-2?1:0;
        uint16_t *p=fb+(y+j)*320+x;
        for(int i=edge;i<w-edge;i++) {
            unsigned pixel=p[i];
            p[i]=(uint16_t)((((pixel&0xf83e)+rb)>>2&0xf83e) |
                            (((pixel&0x07c0)+g)>>2&0x07c0) | 1);
        }
    }
}
static void plate_edge(int x,int y,int w,int h,uint16_t ink) {
    fill(x+2,y-1,w-4,1,ink);
    fill(x+2,y+h,w-4,1,ink);
    fill(x-1,y+2,1,h-4,ink);
    fill(x+w,y+2,1,h-4,ink);
    for(int i=0;i<2;i++) {
        int v=i?y+h-1:y;
        fill(x,v,2,1,ink);fill(x+w-2,v,2,1,ink);
    }
}
#include "mega_prompt.inc"
static void prompt_location(const Duel *d,int *x,int *y) {
    *x=d->choosing?143:163;
    *y=d->battle.doubles?131:165;
}
static void prompt_ink(const Duel *d) {
    int x,y;
    prompt_location(d,&x,&y);
    show_prompt=true;
    for(int j=0;j<24;j++) {
        uint16_t *out=fb+(y-12+j)*320+x-12;
        for(int i=0;i<24;i++)if(mega_prompt[j][i]&1)out[i]=mega_prompt[j][i];
    }
    // Keep the command in the same position when the stone is primed.
    int v=y+17;
    uint16_t ink=d->mega?GOLDEN:PAGE;
    round_rect(x-24,v-1,16,15,MARINE);
    round_rect(x-23,v,14,13,ink);
    ui_center(x-16,v+2,"Z",ink,MARINE,false);
    outlined_label(x-6,v+2,"Mega",false,ink);
}
static void prompt_light(const Duel *d) {
    int x,y;
    prompt_location(d,&x,&y);
    unsigned phase=badge_phase(d);
    int pulse=phase<16?phase:32-phase;
    // With the stone ready, change the cool light to pink and accelerate
    // the orbit. The four-bit mask supplies both brightness and opacity.
    rdpq_mode_combiner(RDPQ_COMBINER1((PRIM,ENV,TEX0,ENV),(TEX0,0,PRIM,0)));
    rdpq_set_env_color(d->mega?RGBA32(134,7,174,255):RGBA32(37,26,154,255));
    rdpq_set_prim_color(d->mega?RGBA32(255,179,237,209+2*pulse):
                                  RGBA32(107,234,255,168+3*pulse));
    surface_t fog=surface_make_linear((void *)mega_aura,FMT_I4,48,48);
    rdpq_tex_blit(&fog,x-24,y-24,NULL);
    static const int8_t circle[32]={0,4,7,11,14,16,18,19,20,19,18,16,14,11,7,4,
                                    0,-4,-7,-11,-14,-16,-18,-19,-20,-19,-18,-16,-14,-11,-7,-4};
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    for(int j=0;j<6;j++) {
        int n=(phase*(d->mega?2:1)+j*5)&31;
        int u=x+circle[n],v=y+circle[(n+8)&31];
        int t=(phase+5*j)&15;
        rdpq_set_prim_color(RGBA32(255,d->mega?204:243,255,92+10*t));
        if(t>=12) {
            rdpq_fill_rectangle(u-2,v,u+3,v+1);
            rdpq_fill_rectangle(u,v-2,u+1,v+3);
        } else rdpq_fill_rectangle(u,v,u+1+(t>=7),v+1+(t>=7));
    }
}
static void glass_backing(const Duel *d) {
    if(!plate_count && !show_prompt)return;
    rdpq_set_mode_standard();
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
    rdpq_set_prim_color(RGBA32(35,46,70,192));
    for(unsigned i=0;i<plate_count;i++) {
        HudPlate r=plates[i];
        int l=r.x,t=r.y,b=t+r.h,e=l+r.w;
        rdpq_fill_rectangle(l+2,t,e-2,b);
        rdpq_fill_rectangle(l,t+2,l+2,b-2);
        rdpq_fill_rectangle(e-2,t+2,e,b-2);
    }
    if(show_prompt)prompt_light(d);
}
