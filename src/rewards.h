#pragma once
#include "battle.h"

enum {
    REWARD_START_MONEY=3000, REWARD_MAX_MONEY=9999999, REWARD_MAX_COINS=999,
    REWARD_SAVE_NONE=0, REWARD_SAVE_SOME=1, REWARD_SAVE_HALF=2, REWARD_SAVE_ALL=4
};
typedef struct {
    uint32_t money, mom; // wMoney, wMomsMoney (three bytes each in IslandWalker)
    uint16_t coins;      // wGimmighoulCoins, separate from Game Corner coins
    uint8_t saving, fruit; // wMomSavingMoney, first byte of wFruitTreeFlags
} Rewards;
typedef struct {
    uint32_t trainer; // announced trainer prize before wallet caps and saving
    uint32_t wallet, mom; // actual deposits. wallet includes Pay Day/Make It Rain
    uint16_t coins; // actual Coin Collector deposit
} RewardPayout;

void rewards_init(Rewards *r);
// Once at BATTLE_DONE. trainer_index is the trainer_at index, ignored for
// wild fights. Skip exhibition/practice and scripted tutorial battles.
// Give GrowthContext the resulting coins balance before checking evolutions.
RewardPayout rewards_win(Rewards *r, const Battle *b, unsigned trainer_index);
uint32_t rewards_whiteout(Rewards *r, const Party *party, unsigned badge_count);
uint32_t rewards_bank_limit(const Rewards *r, bool deposit);
bool rewards_bank(Rewards *r, bool deposit, uint32_t amount);

// Standard priced inventory transactions. The caller selects the store's
// actual stock. Premier Ball bonuses are separate from the paid inventory.
enum {
    REWARD_INVALID, REWARD_TRADED, REWARD_NO_FUNDS, REWARD_NO_SPACE, REWARD_BONUS_FULL
};
typedef struct {
    uint32_t price; // displayed subtotal, before wallet saturation on sale
    uint8_t status, bonus; // BONUS_FULL still completes the paid purchase
} RewardTrade;
static inline unsigned rewards_premier_bonus(uint16_t item,unsigned quantity) {
    return item==BAG_POKE_BALL?quantity/10:0;
}
RewardTrade rewards_buy(Rewards *r, Bag *bag, uint16_t item, unsigned quantity);
RewardTrade rewards_sell(Rewards *r, Bag *bag, uint16_t item, unsigned quantity);
RewardTrade rewards_sell_stack(Rewards *r, Bag *bag, int pocket, int slot, unsigned quantity);

enum {
    REWARD_NONE, REWARD_FOUND, REWARD_FULL, REWARD_SNAPPED, REWARD_PICKED
};
typedef struct {
    uint16_t item; // permanent item index. REWARD_FOUND already added it
    uint8_t status;
} RewardFind;

// Fish only after a valid cast turns up no mon, including Repel, or use
// BAG_ITEMFINDER directly when facing fishable water. Rock Smash/Headbutt
// also roll for an item only when their own encounter checks fail.
RewardFind rewards_fish(Bag *bag, const Party *party, uint16_t rod, uint32_t *seed);
RewardFind rewards_rock(Bag *bag, const Party *party, uint32_t *seed);
RewardFind rewards_tree(Bag *bag, const Party *party, uint32_t *seed);
RewardFind rewards_obstacle(Bag *bag,const Party *party,int area,bool headbutt,uint32_t *seed);

// Original one-based tree IDs. Reset these berries when an RTC day passes.
enum {
    REWARD_ROUTE_49_1=4, REWARD_ROUTE_49_2, REWARD_ROUTE_49_NORTH_1, REWARD_ROUTE_49_NORTH_2
};
RewardFind rewards_fruit(Rewards *r, Bag *bag, unsigned tree);
void rewards_day(Rewards *r);
