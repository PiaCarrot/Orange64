// Keep the portrait labels in the same mixed-case type as dialogue.
static void cast_name(int cx,int y,int w,const char *name,int size,uint16_t accent) {
    uint16_t card=RGB(0x1d1830),pen[16];
    int x=cx-text_width(name,true)*size/2;
    int h=13*size+3;
    fill(cx-w/2,y,w,h,card);
    fill(cx-w/2,y,w,1,accent);
    fill(cx-w/2,y+h-1,w,1,accent);
    text_palette(pen,card,PAPER);
    for(;*name;name++) {
        const Glyph *g=glyph(*name,true);
        const uint8_t *mask=(const uint8_t *)dialogue_font+g->offset;
        for(int j=0;j<g->h;j++)for(int i=0;i<g->w;i++) {
            unsigned a=coverage(mask,j*g->w+i);
            if(a)fill(x+size*(g->left+i),y+1+size*(10+g->top+j),size,size,pen[a]);
        }
        x+=size*g->advance;
    }
}

void opening_cast_hud(surface_t *surface,int shot,float t) {
    fb=surface->buffer;
    if(shot==1) {
        static const char *const name[]={"Tracey","Cross","Ivy","Prima"};
        for(int i=0;i<4;i++)
            cast_name(85+149*(i&1),99+115*(i>>1),135,name[i],1,CREAM);
    } else {
        int y=53+(int)(236*smooth_unit((t-POSTER_LEAVE)/.47f));
        label(99,y-30,"WANTED!",RGB(0x8e2725),3);
        label(98,y-32,"WANTED!",SUN,3);
        label(95,y+142,"TEAM ROCKET",PAPER,2);
        label(155,y+142,"R",RGB(0xff294b),2);
    }
}
