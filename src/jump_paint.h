#pragma once
#include "markings.h"
#include "../build/jump_masks.inc"

// Material colors also cover the closed eye. Keep the same pattern on
// both pages, omitting eyes, highlights and transparent fin edges.
static inline void jump_paint(uint16_t *pixels,int mat,int w,int h,unsigned form,bool shiny) {
    if(!form || form>31 || !jump_patch(mat))return;
    if(w!=jump_width[mat] || h!=jump_height[mat]) {
        for(int y=0;y<h;y++)for(int x=0;x<w;x++)
            pixels[y*w+x]=jump_texel(pixels[y*w+x],mat,x,y,form,shiny);
        return;
    }
    // Reuse the ramp between pages, including a blink later in the turn.
    static uint16_t colors[4][32];
    static unsigned last;
    unsigned key=form+(shiny?32:0);
    if(last!=key) {
        last=key;
        for(int band=0;band<4;band++)for(int r=0;r<32;r++)
            colors[band][r]=jump_dye(r,band,form,shiny);
    }
    const uint8_t *run=jump_runs+jump_offsets[form][mat];
    for(int start=0,end;start<w*h;start=end) {
        unsigned spans=*run++;
        end=start+1+(spans>>2);
        const uint16_t *table=colors[spans&3];
        if(!table[0])continue;
        for(int k=start;k<end;k++) {
            uint16_t c=pixels[k];
            if(jump_eligible(c,shiny))pixels[k]=table[c>>11];
        }
    }
}
