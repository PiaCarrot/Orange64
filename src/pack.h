#pragma once
#include "battle.h"

// The field and battle screens pass the same bag and original-format
// members to the menus. All cursors are indices, never copies of items.
typedef struct {
    int x,y;
    bool ok,back,start,z,more;
} MenuInput;
typedef struct {
    int x,y;
    float remaining;
} MenuRepeat;
MenuInput menu_keys(MenuRepeat *last,float horizontal,float up,int shoulder,
                    bool action,bool cancel,bool start,bool z,float dt);

typedef enum {
    PACK_CLOSED, PACK_LIST, PACK_ACTION, PACK_USE, PACK_GIVE, PACK_PP, PACK_QUANTITY,
    PACK_PARTY, PACK_MEMBER, PACK_SWAP, PACK_SUMMARY, PACK_SHARE
} PackScreen;
enum { PACK_NO_FIELD, PACK_DIG, PACK_TELEPORT, PACK_SCENT, PACK_ROPE, PACK_SURF, PACK_FLY, PACK_DIVE };
typedef struct {
    Party *party;
    Bag *bag;
    Battle *battle;
    PackScreen screen;
    unsigned page;
    float yaw;
    bool stats,detail;
    uint8_t topic; // 0 ability, 1..4 moves
    int pocket, row[BAG_POCKETS], first[BAG_POCKETS];
    int mon, origin, choice, move;
    bool open_map;
    uint8_t field_action; // retained while the field-use message is visible
    uint16_t pending; // field effects are committed by adventure_update
    uint8_t from_level,quantity;
    const char *notice;
} Pack;

enum { PACK_ROWS=6, PACK_CHOICES=11 };
void pack_init(Pack *p,Party *party,Bag *bag);
void pack_open(Pack *p,Battle *battle,bool show_bag);
int pack_choices(const Pack *p,const char *labels[PACK_CHOICES]);
void pack_update(Pack *p,MenuInput key);
int pack_candy_limit(const Pack *p);
unsigned pack_candy_level(const Pack *p);
uint16_t pack_item(const Pack *p);
const char *pack_status(const BattleMon *m);
