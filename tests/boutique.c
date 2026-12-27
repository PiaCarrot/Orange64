// Standalone shop tests. This executable never opens a cartridge or a save.
#include "boutique.h"
#include "world.h"
#include <assert.h>
#include <stdio.h>

static void ownership(void) {
    Wardrobe w;
    wardrobe_init(&w);
    assert(wardrobe_valid(&w) && wardrobe_owns(&w,OUTFIT_BASE));
    uint32_t money=10000;
    assert(wardrobe_buy(&w,&money,OUTFIT_BASE)==OUTFIT_OWNED);
    assert(wardrobe_buy(&w,&money,OUTFIT_COUNT)==OUTFIT_INVALID);
    assert(!wardrobe_equip(&w,999) && !wardrobe_owns(&w,999) && money==10000);
    for(unsigned i=1;i<OUTFIT_COUNT;i++) {
        unsigned price=outfit_tags[i].price;
        assert(price && outfit_tags[i].name && *outfit_tags[i].name);
        assert(!wardrobe_equip(&w,i));
        money=price-1;
        assert(wardrobe_buy(&w,&money,i)==OUTFIT_SHORT);
        assert(!wardrobe_owns(&w,i) && money==price-1);
        money=price;
        assert(wardrobe_buy(&w,&money,i)==OUTFIT_BOUGHT);
        assert(wardrobe_owns(&w,i) && !money && w.equipped!=i);
        money=price+50;
        assert(wardrobe_buy(&w,&money,i)==OUTFIT_OWNED && money==price+50);
        assert(wardrobe_equip(&w,i) && w.equipped==i && wardrobe_valid(&w));
    }
}

static void records(void) {
    Wardrobe w;
    wardrobe_init(&w);
    uint8_t data[WARDROBE_BYTES]={0,0,1,0};
    assert(!wardrobe_decode(&w,data));
    data[0]=1;
    data[3]=255;
    assert(!wardrobe_decode(&w,data));
    for(unsigned mask=0;mask<65536;mask++)for(unsigned i=0;i<=OUTFIT_COUNT;i++) {
        Wardrobe old=w;
        data[1]=mask>>8;data[2]=mask;data[3]=i;
        bool valid=(mask&1) && mask<(1u<<OUTFIT_COUNT) && (mask&(1u<<i));
        assert(wardrobe_decode(&w,data)==valid);
        if(valid)assert(w.owned==mask && w.equipped==i);
        else assert(w.owned==old.owned && w.equipped==old.equipped);
        Wardrobe test={.owned=mask,.equipped=i};
        uint8_t packed[WARDROBE_BYTES];
        assert(wardrobe_encode(&test,packed)==valid);
        if(valid)for(int k=0;k<WARDROBE_BYTES;k++)assert(data[k]==packed[k]);
    }
}

static void fitting(void) {
    Wardrobe w;
    wardrobe_init(&w);
    Boutique b;
    boutique_open(&b);
    uint8_t ids[OUTFIT_COUNT];
    assert(boutique_items(&b,&w,ids)==OUTFIT_COUNT);
    unsigned first=b.selected,price=outfit_tags[first].price;
    uint32_t money=price;
#define KEY(...) boutique_input(&b,&w,&money,(MenuInput){__VA_ARGS__})
    KEY(.y=-1);
    assert(b.selected==OUTFIT_BASE);
    KEY(.y=1);
    KEY(.start=true);
    assert(b.screen==BOUTIQUE_LOOK && b.selected==first && w.equipped==OUTFIT_BASE);
    for(int k=0;k<11;k++)KEY(.x=1);
    assert(b.turn==11);
    KEY(.x=1);
    KEY(.back=true);
    assert(!b.turn && b.screen==BOUTIQUE_RACK);
    KEY(.ok=true);
    assert(b.screen==BOUTIQUE_BUY);
    KEY(.y=1,.x=-1,.z=true);
    KEY(.back=true,.ok=true);
    assert(b.screen==BOUTIQUE_RACK && b.selected==first && money==price && !b.closet);
    KEY(.ok=true);
    money--;
    assert(KEY(.ok=true)==SFX_WRONG && b.screen==BOUTIQUE_SHORT);
    assert(money==price-1 && !wardrobe_owns(&w,first));
    KEY(.ok=true);
    KEY(.ok=true);
    assert(b.screen==BOUTIQUE_SHORT);
    KEY(.back=true);
    money++;
    KEY(.ok=true);
    assert(KEY(.ok=true)==SFX_TRANSACTION);
    assert(!money && b.screen==BOUTIQUE_WEAR && wardrobe_owns(&w,first));
    KEY(.back=true);
    assert(w.equipped==OUTFIT_BASE && b.screen==BOUTIQUE_RACK);
    KEY(.y=1);
    KEY(.z=true);
    assert(b.closet && b.selected==OUTFIT_BASE && boutique_items(&b,&w,ids)==2);
    KEY(.y=1);
    assert(b.selected==first && KEY(.ok=true)==SFX_SHINE);
    assert(!money && w.equipped==first);
    KEY(.ok=true);
    assert(b.relaxed && w.equipped==first && !money);
    KEY(.z=true);
    assert(!b.relaxed);
    KEY(.y=1);
    unsigned second=b.selected;
    money=10000;
    KEY(.ok=true);
    assert(b.screen==BOUTIQUE_BUY);
    assert(wardrobe_buy(&w,&money,second)==OUTFIT_BOUGHT);
    KEY(.ok=true);
    assert(b.screen==BOUTIQUE_RACK && money==10000u-outfit_tags[second].price);
    KEY(.y=1);
    unsigned third=b.selected;
    KEY(.ok=true);
    KEY(.ok=true);
    KEY(.ok=true);
    assert(w.equipped==third && b.screen==BOUTIQUE_RACK);
    KEY(.y=1);
    KEY(.back=true);
    assert(b.screen==BOUTIQUE_LEAVE && b.selected==third);
    KEY(.ok=true);
    assert(b.screen==BOUTIQUE_RACK && w.equipped==third);
    assert(money==10000u-outfit_tags[second].price-outfit_tags[third].price);
#undef KEY
}
int main(void) {
    ownership();
    records();
    fitting();
    printf("Verified %d outfits, wardrobe masks, purchase and cancellation, equipment and fitting controls.\n",OUTFIT_COUNT);
    return 0;
}
