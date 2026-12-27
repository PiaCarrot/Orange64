#include "stamp_cache.h"

void monster_stamp(uint16_t *fb,uint16_t id,bool shiny,int x,int y,int width,int height,int pulse) {
    if(!fb || width<1 || width>320 || height<2 || height>240 ||
       x<=-width || x>=320 || y<=-height || y>=240)return;
    const PartyStamp *art=cached_stamp(id);
    // All gameplay IDs are validated at pack time. The classic, two-frame
    // icon bank is optional for custom builds and the model audit.
    if(!art) {
#ifdef IW_CLASSIC_ICONS
        int scale=(width<height?width:height)/16;
        if(scale)monster_icon(fb,id,shiny,x+(width-16*scale)/2,y+(height-16*scale)/2,scale,pulse);
#endif
        return;
    }
    const uint16_t *colors=art->ink[shiny];
    const uint8_t *src=art->data;
    int w=art->w,h=art->h;
    // Bound the one-pixel bounce inside the assigned row. Fainted
    // members have a fixed pulse of zero. Do not stretch the artwork.
    int room=height-1;
    if((w>width || h>room) && (width<=26 || room<=21)) {
        if(w!=art->small_w || h!=art->small_h)src+=(w*h+1)/2;
        w=art->small_w;
        h=art->small_h;
    }
    int dw=w,dh=h;
    if(dw>width || dh>room) {
        if(w*room>h*width) {dw=width;dh=(h*width+w/2)/w;}
        else {dh=room;dw=(w*room+h/2)/h;}
    } else if(width>=40 && height>=40) {
        // Integer enlargement for the single wild opponent and Chatot.
        int scale=width/w<room/h?width/w:room/h;
        if(scale>5)scale=5;
        dw*=scale;
        dh*=scale;
    }
    if(!dw || !dh)return;
    x+=(width-dw)/2;
    y+=(room-dh)/2+1-(pulse&1);
    const int du=(w<<16)/dw,dv=(h<<16)/dh;
    for(int j=0,v=dv/2;j<dh;j++,v+=dv) {
        if((unsigned)(j+y)>=240)continue;
        uint16_t *line=fb+320*(y+j);
        int row=(v>>16)*w;
        for(int i=0,u=du/2;i<dw;i++,u+=du) {
            if((unsigned)(i+x)>=320)continue;
            unsigned at=row+(u>>16);
            unsigned k=(src[at>>1]>>((1-(at&1))*4))&15;
            if(k)line[x+i]=colors[k-1];
        }
    }
}
