// Shared between the Fight list, party, Pokédex and rental screens.
// IslandWalker's type IDs are sparse. The N64 masks use 18 dense slots.
typedef struct {
    uint16_t panel,pen[16];
    uint8_t mask[98];
} TypeArt;
#include "type_symbols.inc"
enum { TYPE_W=70, TYPE_H=14, TYPE_GAP=3 };
static const TypeArt *type_emblem(unsigned id) {
    return id<=BD_FAIRY && symbol_id[id]?&type_art[symbol_id[id]-1]:NULL;
}

static void type_mark(const TypeArt *art,int x,int y,const uint16_t pen[16]) {
    const uint8_t *p=art->mask;
    for(int j=0;j<TYPE_H;j++) {
        uint16_t *row=fb+(y+j)*320+x;
        for(int k=0;k<7;k++) {
            int bits=*p++;
            row[2*k]=pen[bits>>4];
            row[2*k+1]=pen[bits&15];
        }
    }
}

static void type_badge(int x,int y,unsigned type) {
    const TypeArt *art=type_emblem(type);
    const char *name=bd_type_name(type);
    if(!art) {
        fill(x,y,TYPE_W,TYPE_H,DEEP);
        ui_center(x+TYPE_W/2,y+3,name,DEEP,PAGE,false);
        return;
    }
    fill(x,y,TYPE_W,TYPE_H,art->panel);
    for(int j=0;j<TYPE_H;j++)fill(x,y+j,20-(j>>1),1,art->pen[0]);
    type_mark(art,x+1,y,art->pen);
    char title[12];
    int n=0;
    for(;*name && n<11;name++) {
        char ch=*name;
        title[n++]=ch>='a' && ch<='z'?ch-32:ch;
    }
    title[n]=0;
    int w=text_width(title,false);
    if(w<=49)ui_center(x+44,y+3,title,art->panel,PAGE,false);
    else {
        // Fighting and Electric need tighter bearings on this 70px tab.
        int pos=x+19;
        for(int j=0;j<n;j++) {
            char c[2]={title[j],0};
            pos+=ui_left(pos,y+3,c,art->panel,PAGE,false);
            pos-=((j+1)*(w-49))/(n-1)-(j*(w-49))/(n-1);
        }
    }
}

static int type_width(const BdSpecies *sp) {
    return sp->type[0]==sp->type[1]?TYPE_W:2*TYPE_W+TYPE_GAP;
}

static void show_types(int x,int y,const BdSpecies *sp) {
    type_badge(x,y,sp->type[0]);
    if(sp->type[0]!=sp->type[1])type_badge(x+TYPE_W+TYPE_GAP,y,sp->type[1]);
}
