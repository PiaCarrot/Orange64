#pragma once
#include "pack.h"
#include "world.h"

struct Adventure;
enum { MART_GREETING, MART_LIST, MART_QUANTITY, MART_CONFIRM, MART_RECEIPT, MART_GOODBYE };
enum { MART_BUY, MART_SELL, MART_QUIT };
enum { MART_ROWS=6 };

// The buy list has its own saved position. Selling uses one cursor for
// each pocket and reads the live Bag, including stacks over 99 items.
typedef struct {
    bool active,decline,returning;
    uint8_t shop,screen,command,pocket;
    uint8_t row[BAG_POCKETS+1],quantity,page;
    uint8_t result,bonus;
    uint16_t selected;
} Mart;

void mart_open(struct Adventure *a,Game *g,int room);
void mart_berries(struct Adventure *a,Game *g,bool pinkan);
void mart_open_x(struct Adventure *a,Game *g); // Mikan's second clerk
bool mart_update(struct Adventure *a,Game *g,Controls c,MenuInput key,float dt);
int mart_count(const struct Adventure *a);
uint16_t mart_item(const struct Adventure *a,int row);
int mart_row(const Mart *m);
uint32_t mart_cost(const Mart *m);
