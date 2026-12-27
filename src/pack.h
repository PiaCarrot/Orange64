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
    PACK_MOVE, PACK_TOSS, PACK_DISCARD, PACK_OFFER, PACK_EXCHANGE,
    PACK_TEACH, PACK_COMPARE, PACK_FORGET,
    PACK_PARTY, PACK_MEMBER, PACK_SWAP, PACK_SUMMARY, PACK_SHARE, PACK_ITEM, PACK_MOVES, PACK_MOVE_ITEM, PACK_FIELD_MENU
} PackScreen;
enum { SUMMARY_MOVES, SUMMARY_STATS, SUMMARY_MEMO, SUMMARY_PAGES };
enum { PACK_NO_FIELD, PACK_DIG, PACK_TELEPORT, PACK_SCENT, PACK_ROPE, PACK_SURF, PACK_FLY, PACK_DIVE, PACK_BOARD, PACK_LOAN, PACK_ASSIST };
typedef struct {
    Party *party;
    Bag *bag;
    Battle *battle;
    PackScreen screen;
    // Non-null only on a stored member's Item screen.
    struct Boxes *storage;
    uint8_t box,slot;
    unsigned page;
    float yaw;
    uint8_t summary_page;
    bool detail;
    uint8_t topic; // 0 ability, 1..4 moves
    int pocket, row[BAG_POCKETS], first[BAG_POCKETS];
    int mon, origin, choice, move;
    bool open_map;
    uint8_t field_action; // retained while the field-use message is visible
    uint16_t field_move; // selected permanent move ID for a field interaction
    uint16_t registered; // Full IslandWalker item index, independent of inventory order.
    uint16_t pending; // field effects are committed by adventure_update
    uint8_t from_level,quantity,level_cap; // zero means unrestricted
    PackScreen give_screen; // PACK_OFFER fixes the member, PACK_GIVE fixes the item
    uint16_t machine,forget; // disc and move named by the teaching prompt
    uint16_t offered,held; // the exact items shown in the exchange prompt
    char item_notice[64];
    const char *notice;
} Pack;

// Summary, Switch, Moves, Item, four known field moves, three rides and Back.
enum { PACK_ROWS=6, PACK_CHOICES=BAG_FIELD_MOVES+1 };
void pack_init(Pack *p,Party *party,Bag *bag);
void pack_open(Pack *p,Battle *battle,bool show_bag);
int pack_choices(const Pack *p,const char *labels[PACK_CHOICES]);
// Pass the menu state by address. Some N64 dynarecs lose horizontal
// input when x and y travel together in one 64-bit o64 argument.
void pack_update(Pack *p,const MenuInput *input);
bool pack_arrange(Pack *p,bool sort);
uint16_t pack_registered(const Pack *p);
int pack_candy_limit(const Pack *p);
unsigned pack_candy_level(const Pack *p);
uint16_t pack_item(const Pack *p);
const char *pack_status(const BattleMon *m);
