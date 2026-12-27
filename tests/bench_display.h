#pragma once
#include <libdragon.h>
#include <string.h>

static void result(unsigned pass,unsigned tested,unsigned old,unsigned packed,unsigned total,unsigned error) {
    surface_t *f=display_get();
    uint16_t *px=f->buffer;
    memset(px,0,320*240*2);
    unsigned words[]={0xb521,pass,tested,old,packed,total,error};
    for(unsigned j=0;j<sizeof(words)/sizeof(*words);j++)
        for(unsigned i=0;i<32;i++) {
            uint16_t color=words[j]&(1u<<i)?0xffff:1;
            for(int y=0;y<6;y++)for(int x=0;x<7;x++)
                px[(10+j*10+y)*320+24+i*8+x]=color;
        }
    display_show(f);
}
