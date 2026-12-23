// Native 3DS-style menu art. The large and compact CI4 cuts share a
// pair of palettes. Only the requested icon crosses the PI bus.
enum { STAMP_COUNT=552, STAMP_LIMIT=992, STAMP_TABLE=16+4*556 };
typedef struct {
    uint8_t w,h,small_w,small_h;
    uint16_t ink[2][15];
    uint8_t data[STAMP_LIMIT-64];
} PartyStamp;
_Static_assert(sizeof(PartyStamp)==STAMP_LIMIT && (int)BD_NUM_POKEMON==STAMP_COUNT,"IWP1 ABI");

static bool read_stamp(PartyStamp *out,unsigned id) {
    static pi_addr_t base;
    static unsigned length;
    if(id==0 || id>STAMP_COUNT)return false;
    if(!base) {
        pi_addr_t addr=dfs_rom_addr("party.ci4");
        int size=dfs_rom_size("party.ci4");
        struct {
            char tag[4];
            uint16_t count,peak;
            uint32_t bytes,unique;
        } hd __attribute__((aligned(16)));
        if(!addr || size<STAMP_TABLE)return false;
        read_rom(&hd,addr,sizeof(hd));
        if(memcmp(hd.tag,"IWP1",4) || hd.count!=STAMP_COUNT || hd.peak>STAMP_LIMIT ||
           hd.bytes!=(unsigned)size || hd.unique>STAMP_COUNT)return false;
        length=hd.bytes;
        base=addr;
    }
    struct {uint16_t at,units;} slots[4] __attribute__((aligned(16)));
    read_rom(slots,base+16+4*(id&~3u),16);
    unsigned start=slots[id&3].at*16u, size=slots[id&3].units*16u;
    if(start<STAMP_TABLE || size<80 || size>STAMP_LIMIT || start+size>length)return false;
    read_rom(out,base+start,size);
    unsigned w=out->w,h=out->h,cw=out->small_w,ch=out->small_h;
    if(w>40 || h>32 || !cw || !ch || cw>26 || ch>21 || cw>w || ch>h)return false;
    unsigned bytes=64+(w*h+1)/2;
    if(cw!=w || ch!=h)bytes+=(cw*ch+1)/2;
    return size==((bytes+15)&~15u);
}

void monster_stamp(uint16_t *fb,uint16_t id,bool shiny,int x,int y,int width,int height,int pulse) {
    if(!fb || width<1 || width>320 || height<2 || height>240 ||
       x<=-width || x>=320 || y<=-height || y>=240)return;
    PartyStamp art __attribute__((aligned(16)));
    if(!read_stamp(&art,id)) {
        int scale=(width<height?width:height)/16;
        if(scale)monster_icon(fb,id,shiny,x+(width-16*scale)/2,y+(height-16*scale)/2,scale,pulse);
        return;
    }
    const uint16_t *colors=art.ink[shiny];
    const uint8_t *src=art.data;
    int w=art.w,h=art.h;
    // Bound the one-pixel bounce inside the assigned row. Fainted
    // members have a fixed pulse of zero. Do not stretch the artwork.
    int room=height-1;
    if((w>width || h>room) && (width<=26 || room<=21)) {
        if(w!=art.small_w || h!=art.small_h)src+=(w*h+1)/2;
        w=art.small_w;
        h=art.small_h;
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
