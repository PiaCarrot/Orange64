#pragma once
#include "pack.h"
#include "world.h"

struct Adventure;
enum { MART_GREETING, MART_LIST, MART_QUANTITY, MART_CONFIRM, MART_RECEIPT, MART_GOODBYE };
enum { MART_BUY, MART_SELL, MART_QUIT };
enum { MART_ROWS=6 };
enum {
    SHOP_TANGELO, SHOP_MIKAN, SHOP_X, SHOP_FRUIT, SHOP_PINKAN, SHOP_MANDARIN, SHOP_NAVEL,
    SHOP_KINNOW, SHOP_MAIL, SHOP_SKATE,
    SHOP_ENERGY, SHOP_STONES, SHOP_SURVIVAL, SHOP_INCENSE, SHOP_HERBS,
    SHOP_GEM, SHOP_RUIN, SHOP_GOURMET
};
// Two script states shared with the Curio Shop delivery overlay.
enum { CURIO_FADE_OUT=420, CURIO_FADE_IN };
#define CURIO_FADE_SECONDS .17f

// The buy list has its own saved position. Selling uses one cursor for
// each pocket and reads the live Bag, including stacks over 99 items.
typedef struct {
    bool active,decline,returning;
    uint8_t shop,screen,command,pocket;
    uint8_t row[BAG_POCKETS+1],quantity,page;
    uint8_t result,bonus;
    uint16_t selected;
    uint32_t credited; // cash actually received on a sale, after the wallet cap
} Mart;

enum { DECK_ORIGINAL, DECK_TEAL, DECK_SUNSET, DECK_LEMON, DECK_VIOLET, DECK_COUNT };
unsigned deck_price(const struct Adventure *a,const Game *g,unsigned style);
void mart_open(struct Adventure *a,Game *g,int room);
void mart_berries(struct Adventure *a,Game *g,bool pinkan);
void mart_open_x(struct Adventure *a,Game *g); // Mikan and Mandarin North
void mart_stall(struct Adventure *a,Game *g,int object);
void mart_appraise(struct Adventure *a,Game *g,int object);
uint16_t mart_bid(const Mart *m,uint16_t id);
static inline bool mart_collector(const Mart *m) {
    return m->shop>=SHOP_GEM && m->shop<=SHOP_GOURMET;
}
bool mart_update(struct Adventure *a,Game *g,Controls c,MenuInput key,float dt);
int mart_count(const struct Adventure *a);
uint16_t mart_item(const struct Adventure *a,int row);
int mart_row(const Mart *m);
uint32_t mart_cost(const Mart *m);
unsigned mart_maximum(const struct Adventure *a);
uint32_t mart_credit(const struct Adventure *a);
