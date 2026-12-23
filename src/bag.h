#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "bag_data_ids.inc"

// UI pocket order from constants/item_data_constants.asm. PC storage
// shares the inventory data block but is not a ninth page of the Bag.
enum {
    BAG_ITEMS, BAG_BALLS, BAG_KEY, BAG_TMS, BAG_BERRIES, BAG_MEDICINE,
    BAG_VALUABLES, BAG_HELD, BAG_POCKETS, BAG_PC=BAG_POCKETS
};
enum {
    BAG_DATA_SIZE=1756, BAG_TM_SIZE=101, BAG_SHELL_SIZE=4,
    BAG_STACK_MAX=99, BAG_SHELL_MAX=9999, BAG_ICON_SIZE=24, BAG_POCKET_ICON_SIZE=8
};
typedef struct Bag {
    uint8_t data[BAG_DATA_SIZE];    // sInventoryActive, bank 5 $a200..$a8db
    uint8_t tmhm[BAG_TM_SIZE];      // wTMsHMs, one quantity per disc
    uint8_t shells[BAG_SHELL_SIZE]; // wMysteriousShellTag and wMysteriousShells
} Bag;

typedef struct {
    const char *name;
#ifndef __mips__
    const char *description;
#endif
    uint16_t id, price;
    uint8_t pocket, param;
    bool can_hold;
    uint8_t held, field_menu, battle_menu, effect; // IslandWalker effect and original action menus
    uint16_t manual; // amount, status mask, stat or nature used by item routines
} BagItem;

void bag_init(Bag *bag); // empty pockets, no implicit starting supplies
unsigned bag_num_items(void);
const BagItem *bag_at(unsigned index);
const BagItem *bag_item(uint16_t id); // NULL for unknown IDs
bool bag_is_mail(uint16_t id);
// Cached until another item is selected on console.
const char *bag_description(uint16_t id);
const char *bag_display_name(uint16_t id); // full English UI name, UTF-8
const char *bag_pocket_name(int pocket);
uint16_t bag_find(const char *field_label); // BAG_NONE for non-items
int bag_count(const Bag *bag,int pocket); // occupied slots, including split stacks
uint16_t bag_id(const Bag *bag,int pocket,int slot);
int bag_stack(const Bag *bag,int pocket,int slot);
int bag_quantity(const Bag *bag,uint16_t id); // sum all stacks, excluding PC
bool bag_add(Bag *bag,uint16_t id,int quantity);
bool bag_remove(Bag *bag,uint16_t id,int quantity);
// Remove only from the selected Bag row. Never span stacks or access the PC.
bool bag_remove_stack(Bag *bag,int pocket,int slot,int quantity);
int bag_pc_quantity(const Bag *bag,uint16_t id);
bool bag_pc_add(Bag *bag,uint16_t id,int quantity);
bool bag_deposit(Bag *bag,uint16_t id,int quantity);
bool bag_withdraw(Bag *bag,uint16_t id,int quantity);
bool bag_collect(Bag *bag,const char *field_label); // includes shell-box checks
int bag_shells(const Bag *bag);

struct PartyMon;
struct Party;
// Field effects. Ether requires a move slot (0..3). The reusable TM fills
// an empty slot, or replaces the selected move if all four are occupied.
bool bag_can_teach(const Bag *bag,uint16_t id,const struct PartyMon *target);
// Tutor moves come from bd_tutor_move(0..BD_TUTOR_COUNT-1). No TM or fee.
// As for TMs, pass -1 to fill a vacancy or choose a non-HM slot to forget.
bool bag_can_tutor(const struct PartyMon *target,uint16_t move);
bool bag_tutor(struct PartyMon *target,uint16_t move,int slot);
// CheckPartyFieldMove. Returns a party slot or -1. Callers still check
// map, partner, badges and event restrictions for the requested action.
bool bag_ride_user(const Bag *bag,const struct PartyMon *p,uint16_t move);
int bag_field_user(const Bag *bag,const struct Party *party,uint16_t move);
// LEVEL_LIMITS is an optional rule. Pass a badge count, not the badge mask.
unsigned bag_level_cap(bool limits,unsigned badges);
// Returns copies used (0 on failure). Pass the cap above. After a level gain
// trigger progression once with the level before the entire candy action.
unsigned bag_candy(Bag *bag,uint16_t id,struct PartyMon *target,
                   unsigned quantity,unsigned level_cap);
// BottleCapTrainMon. Gold uses 0 for all IVs. Silver uses source menu
// positions 1..6 for HP, Attack, Defense, Sp. Atk, Sp. Def and Speed.
enum { BAG_TRAINED=1, BAG_TRAIN_MAX, BAG_TRAIN_MISSING, BAG_TRAIN_INVALID };
int bag_train(Bag *bag,struct PartyMon *target,unsigned choice);
bool bag_can_use(const Bag *bag,uint16_t id,const struct PartyMon *target,int move_slot);
bool bag_use(Bag *bag,uint16_t id,struct PartyMon *target,int move_slot);
bool bag_use_team(Bag *bag,uint16_t id,struct Party *team);
bool bag_pp_target(uint16_t id);
bool bag_give(Bag *bag,uint16_t id,struct PartyMon *target); // swaps a held item
bool bag_take(Bag *bag,struct PartyMon *target);

// Draw the selected 24x24 source icon in a 320x240 RGBA5551 framebuffer.
// Scale is 1 or 2. Transparent pixels preserve the destination.
bool bag_icon(uint16_t id,uint16_t *fb,int x,int y,int scale);
// Original monochrome pocket silhouettes, white by default. Scale is 1 or 2.
bool bag_pocket_icon(int pocket,uint16_t *fb,int x,int y,int scale);
bool bag_pocket_icon_color(int pocket,uint16_t *fb,int x,int y,int scale,uint16_t color);

// Separate source blocks to avoid assuming a contiguous cartridge save.
bool bag_import(Bag *bag,const uint8_t *data,size_t len,const uint8_t *tmhm,
                size_t tm_len,const uint8_t *shells,size_t shell_len);
bool bag_export(const Bag *bag,uint8_t *data,size_t len,uint8_t *tmhm,
                size_t tm_len,uint8_t *shells,size_t shell_len);
