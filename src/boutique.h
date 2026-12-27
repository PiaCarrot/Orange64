#pragma once
#include "outfits.h"
#include "pack.h"
#include "world.h"

enum { KINNOW_BOUTIQUE_X=181, KINNOW_BOUTIQUE_Z=57 };
bool boutique_door(const Game *g);

// Only these four bytes travel with a player. UI cursors, the
// fitting-room pose and an unconfirmed offer are never part of a save.
enum { WARDROBE_BYTES=4, BOUTIQUE_ROWS=5 };
typedef struct {
    uint16_t owned;
    uint8_t equipped;
} Wardrobe;
typedef struct {
    const char *name;
    uint16_t price;
} OutfitTag;
extern const OutfitTag outfit_tags[OUTFIT_COUNT];

void wardrobe_init(Wardrobe *w);
bool wardrobe_valid(const Wardrobe *w);
bool wardrobe_encode(const Wardrobe *w,uint8_t out[WARDROBE_BYTES]);
bool wardrobe_decode(Wardrobe *w,const uint8_t data[WARDROBE_BYTES]);
bool wardrobe_owns(const Wardrobe *w,unsigned id);
bool wardrobe_equip(Wardrobe *w,unsigned id);
enum { OUTFIT_INVALID, OUTFIT_OWNED, OUTFIT_SHORT, OUTFIT_BOUGHT };
int wardrobe_buy(Wardrobe *w,uint32_t *money,unsigned id);

enum { BOUTIQUE_RACK, BOUTIQUE_LOOK, BOUTIQUE_BUY, BOUTIQUE_WEAR,
       BOUTIQUE_SHORT, BOUTIQUE_LEAVE };
typedef struct {
    uint8_t screen,selected,turn;
    bool closet,relaxed;
    float angle;
} Boutique;
void boutique_open(Boutique *b);
unsigned boutique_items(const Boutique *b,const Wardrobe *w,uint8_t ids[OUTFIT_COUNT]);
// The caller supplies its own wallet and plays the returned sound once.
unsigned boutique_input(Boutique *b,Wardrobe *w,uint32_t *money,MenuInput key);
