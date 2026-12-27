#include "boutique.h"
// The tower faces south onto a public sidewalk. Keep its scripted door
// separate from the numbered room warps and saved event bitsets.
bool boutique_door(const Game *g) {
    return g->area==KINNOW && !g->sailing && !g->hop && !g->map &&
           !g->clock.editing && g->dialog<0 &&
           g->x>KINNOW_BOUTIQUE_X-1.35f && g->x<KINNOW_BOUTIQUE_X+1.35f &&
           g->z>=KINNOW_BOUTIQUE_Z-1 && g->z<KINNOW_BOUTIQUE_Z+1.48f;
}

const OutfitTag outfit_tags[OUTFIT_COUNT]={
    [OUTFIT_BASE]={"Classic",0},
    [OUTFIT_SEIFUKU]={"Seifuku",2400},
    [OUTFIT_SANTA]={"Santa Suit",3800},
    [OUTFIT_INDIGO]={"Indigo",2900},
    [OUTFIT_ROCKET]={"Rocket Black",5600},
    [OUTFIT_ROCKET_WHITE]={"Rocket White",5600},
    [OUTFIT_LAGOON]={"Lagoon",1800},
    [OUTFIT_BLOSSOM]={"Blossom",1800},
    [OUTFIT_CITRUS]={"Citrus",1800},
    [OUTFIT_MIDNIGHT]={"Midnight",2100}
};

_Static_assert(OUTFIT_COUNT<=16 && OUTFIT_BASE==0,"Two-byte wardrobe ownership mask");
void wardrobe_init(Wardrobe *w) {
    *w=(Wardrobe){.owned=1,.equipped=OUTFIT_BASE};
}
bool wardrobe_owns(const Wardrobe *w,unsigned id) {
    return id<OUTFIT_COUNT && (w->owned&(1u<<id));
}
bool wardrobe_valid(const Wardrobe *w) {
    return !(w->owned>>OUTFIT_COUNT) && wardrobe_owns(w,OUTFIT_BASE) && wardrobe_owns(w,w->equipped);
}
bool wardrobe_encode(const Wardrobe *w,uint8_t out[WARDROBE_BYTES]) {
    if(!wardrobe_valid(w))return false;
    out[0]=1; // format version
    out[1]=w->owned>>8;
    out[2]=w->owned;
    out[3]=w->equipped;
    return true;
}
bool wardrobe_decode(Wardrobe *w,const uint8_t data[WARDROBE_BYTES]) {
    Wardrobe copy={.owned=(data[1]<<8)|data[2],.equipped=data[3]};
    if(data[0]!=1 || !wardrobe_valid(&copy))return false;
    *w=copy;
    return true;
}
bool wardrobe_equip(Wardrobe *w,unsigned id) {
    if(!wardrobe_valid(w) || !wardrobe_owns(w,id))return false;
    w->equipped=id;
    return true;
}
int wardrobe_buy(Wardrobe *w,uint32_t *money,unsigned id) {
    if(id>=OUTFIT_COUNT || !wardrobe_valid(w))return OUTFIT_INVALID;
    if(wardrobe_owns(w,id))return OUTFIT_OWNED;
    unsigned price=outfit_tags[id].price;
    if(!price)return OUTFIT_INVALID;
    if(*money<price)return OUTFIT_SHORT;
    *money-=price;
    w->owned|=1u<<id;
    return OUTFIT_BOUGHT;
}

void boutique_open(Boutique *b) {
    *b=(Boutique){.selected=OUTFIT_SEIFUKU};
}
unsigned boutique_items(const Boutique *b,const Wardrobe *w,uint8_t ids[OUTFIT_COUNT]) {
    unsigned n=0;
    // Hang the player's original outfit at the end of the shop rack.
    for(unsigned i=1;i<=OUTFIT_COUNT;i++) {
        unsigned id=i%OUTFIT_COUNT;
        if(!b->closet || wardrobe_owns(w,id))ids[n++]=id;
    }
    return n;
}
unsigned boutique_input(Boutique *b,Wardrobe *w,uint32_t *money,MenuInput key) {
    unsigned id=b->selected;
    if(b->screen==BOUTIQUE_LEAVE) {
        if(!key.ok && !key.start)return SFX_NONE;
        boutique_open(b);
        return SFX_ENTER_DOOR;
    }
    if(key.back) {
        if(b->screen==BOUTIQUE_RACK) {
            *b=(Boutique){.screen=BOUTIQUE_LEAVE,.selected=w->equipped};
            return SFX_EXIT_BUILDING;
        }
        b->screen=BOUTIQUE_RACK;
        return SFX_READ_TEXT_2;
    }
    if(b->screen==BOUTIQUE_BUY) {
        if(!key.ok)return SFX_NONE;
        // Check again at the counter in case another transaction has
        // changed either balance or ownership since the offer opened.
        int result=wardrobe_buy(w,money,id);
        if(result==OUTFIT_BOUGHT) {
            b->screen=BOUTIQUE_WEAR;
            return SFX_TRANSACTION;
        }
        b->screen=result==OUTFIT_SHORT?BOUTIQUE_SHORT:BOUTIQUE_RACK;
        return SFX_WRONG;
    }
    if(b->screen==BOUTIQUE_WEAR || b->screen==BOUTIQUE_SHORT) {
        if(!key.ok)return SFX_NONE;
        bool wear=b->screen==BOUTIQUE_WEAR;
        b->screen=BOUTIQUE_RACK;
        return wear && wardrobe_equip(w,id)?SFX_SHINE:SFX_READ_TEXT_2;
    }
    if(key.z) {
        b->closet=!b->closet;
        b->relaxed=false;
        if(b->closet && !wardrobe_owns(w,id))b->selected=w->equipped;
        return SFX_SWITCH_POCKETS;
    }
    if(key.start) {
        b->screen=b->screen==BOUTIQUE_RACK?BOUTIQUE_LOOK:BOUTIQUE_RACK;
        return SFX_MENU;
    }
    if(key.ok) {
        if(id==w->equipped) {
            b->relaxed=!b->relaxed;
            return SFX_MENU;
        }
        if(wardrobe_owns(w,id)) {
            wardrobe_equip(w,id);
            return SFX_SHINE;
        }
        if(*money<outfit_tags[id].price) {
            b->screen=BOUTIQUE_SHORT;
            return SFX_WRONG;
        }
        b->screen=BOUTIQUE_BUY;
        return SFX_MENU;
    }
    if(key.y) {
        uint8_t ids[OUTFIT_COUNT];
        unsigned n=boutique_items(b,w,ids);
        if(n<2)return SFX_NONE;
        unsigned row=0;
        while(row<n && ids[row]!=id)row++;
        b->selected=ids[(row+n+key.y)%n];
        b->relaxed=false;
        return SFX_READ_TEXT_2;
    }
    if(key.x)b->turn=(b->turn+12+key.x)%12;
    return SFX_NONE;
}
