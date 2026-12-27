#include "rewards.h"
#include "care.h"
#include "trainers.h"
#include "world.h"

void rewards_init(Rewards *r) {
    if (r) *r = (Rewards){.money=REWARD_START_MONEY};
}

static uint32_t credit(uint32_t *account, uint32_t amount, uint32_t limit) {
    if (*account >= limit) return 0;
    if (amount > limit-*account) amount = limit-*account;
    *account += amount;
    return amount;
}

// engine/battle/core.asm, WinTrainerBattle.give_money, CheckPayDay, ExitBattle.
// The game awards four installments of the raw prize. Mom's saving preference
// diverts whole installments only. If her account starts full, keep all four.
RewardPayout rewards_win(Rewards *r, const Battle *b, unsigned index) {
    RewardPayout pay = {0};
    if (!r || !b || b->phase != BATTLE_DONE ||
        (b->result != BATTLE_WON && b->result != BATTLE_CAUGHT)) return pay;
    if (b->trainer) {
        const Trainer *t = trainer_at(index);
        if (!t || b->result != BATTLE_WON || t->tournament != b->tournament) return pay;
        unsigned installment = trainer_base_reward(index);
        if (b->amulet_coin) installment *= 2;
        if (bag_quantity(b->bag, BAG_GOLD_STATUE)) installment *= 2;
        unsigned save = r->mom < REWARD_MAX_MONEY ? r->saving & 7 : 0;
        if (save >= 3) save = 4;
        pay.trainer = 4 * installment;
        pay.mom = credit(&r->mom, save*installment, REWARD_MAX_MONEY);
        pay.wallet = credit(&r->money, (4-save)*installment, REWARD_MAX_MONEY);
    }
    // Both tournament formats skip the post-battle party and item handlers.
    // The core has already doubled Pay Day for Amulet Coin or Luck Incense.
    if (!b->tournament) {
        pay.wallet += credit(&r->money, b->money, REWARD_MAX_MONEY);
        uint32_t coins = r->coins;
        pay.coins = credit(&coins, b->coins, REWARD_MAX_COINS);
        r->coins = coins;
    }
    return pay;
}

// engine/events/whiteout.asm, LoseWhiteOutMoney scans every occupied level.
uint32_t rewards_whiteout(Rewards *r, const Party *p, unsigned badges) {
    static const uint8_t factor[] = {8,16,24,36,48,60,80,100,120};
    if (!r || !r->money) return 0;
    unsigned level = 0;
    for (int i=0; i<party_count(p); i++)
        if (p->slot[i].bytes[PM_LEVEL] > level) level = p->slot[i].bytes[PM_LEVEL];
    unsigned amount = factor[badges > 8 ? 8 : badges] * level;
    if (amount > r->money) amount = r->money;
    r->money -= amount;
    return amount;
}

uint32_t rewards_bank_limit(const Rewards *r, bool deposit) {
    if (!r) return 0;
    uint32_t from = deposit ? r->money : r->mom;
    uint32_t to = deposit ? r->mom : r->money;
    if (to >= REWARD_MAX_MONEY) return 0;
    uint32_t room = REWARD_MAX_MONEY - to;
    return room < from ? room : from;
}

bool rewards_bank(Rewards *r, bool deposit, uint32_t amount) {
    if (!amount || amount > rewards_bank_limit(r, deposit)) return false;
    uint32_t *from = deposit ? &r->money : &r->mom;
    uint32_t *to = deposit ? &r->mom : &r->money;
    *from -= amount;
    *to += amount;
    return true;
}

// engine/items/mart.asm, BuyMenuLoop and GivePremierBallBonus.
RewardTrade rewards_buy(Rewards *r, Bag *bag, uint16_t item, unsigned n) {
    const BagItem *data = bag_item(item);
    if (!r || !bag || !data || !data->price || !n || n > BAG_STACK_MAX)
        return (RewardTrade){0};
    RewardTrade sale = {.price=data->price*n};
    if (r->money < sale.price) sale.status = REWARD_NO_FUNDS;
    else if (!bag_add(bag, item, n)) sale.status = REWARD_NO_SPACE;
    else {
        r->money -= sale.price;
        sale.status = REWARD_TRADED;
        unsigned bonus = rewards_premier_bonus(item, n);
        if (bonus) {
            if (bag_add(bag, BAG_PREMIER_BALL, bonus)) sale.bonus = bonus;
            else sale.status = REWARD_BONUS_FULL;
        }
    }
    return sale;
}

static RewardTrade sell(Rewards *r, Bag *bag, uint16_t item, unsigned n, int pocket, int slot) {
    const BagItem *data = bag_item(item);
    // bag_data.py derives can_hold from the same CANT_TOSS permission
    // checked by SellMenu. DisplaySellingPrice halves the entire subtotal.
    if (!r || !bag || !data || !data->can_hold || !n || n > BAG_STACK_MAX ||
        !(pocket<0?bag_remove(bag,item,n):bag_remove_stack(bag,pocket,slot,n)))
        return (RewardTrade){0};
    uint32_t price = (data->price*n)/2;
    credit(&r->money, price, REWARD_MAX_MONEY);
    return (RewardTrade){.price=price, .status=REWARD_TRADED};
}

RewardTrade rewards_sell(Rewards *r, Bag *bag, uint16_t item, unsigned n) {
    return sell(r,bag,item,n,-1,-1);
}

RewardTrade rewards_sell_stack(Rewards *r, Bag *bag, int pocket, int slot, unsigned n) {
    if ((unsigned)pocket>=BAG_POCKETS) return (RewardTrade){0};
    return sell(r,bag,bag_id(bag,pocket,slot),n,pocket,slot);
}

// engine/events/checkforhiddenitems.asm. These are widths in a 256-entry
// roll, not percentages. Unassigned values reach the no-item terminator.
typedef struct {
    uint16_t item;
    uint8_t width;
} Slot;
static const Slot fish[4][10] = {
    {
        {BAG_PEARL,1}, {BAG_POTION,1}, {BAG_POKE_BALL,2}, {BAG_POTION,4},
        {BAG_STARDUST,6}, {BAG_POKE_BALL,8}, {BAG_EVERSTONE,12},
        {BAG_POTION,12}, {BAG_PEARL,24}, {BAG_POKE_BALL,48}
    }, {
        {BAG_STAR_PIECE,1}, {BAG_SUPER_POTION,1}, {BAG_GREAT_BALL,2}, {BAG_SUPER_POTION,4},
        {BAG_STARDUST,6}, {BAG_GREAT_BALL,8}, {BAG_SUPER_POTION,12},
        {BAG_STARDUST,12}, {BAG_PEARL,24}, {BAG_POKE_BALL,48}
    }, {
        {BAG_RARE_CANDY,1}, {BAG_NUGGET,1}, {BAG_ULTRA_BALL,2}, {BAG_STAR_PIECE,4},
        {BAG_BIG_PEARL,6}, {BAG_GREAT_BALL,8}, {BAG_DRAGON_SCALE,12},
        {BAG_MYSTIC_WATER,12}, {BAG_PEARL,24}, {BAG_POKE_BALL,48}
    }, {
        {BAG_NUGGET,1}, {BAG_STAR_PIECE,1}, {BAG_PP_UP,2}, {BAG_KINGS_ROCK,4},
        {BAG_BIG_PEARL,6}, {BAG_ULTRA_BALL,8}, {BAG_HYPER_POTION,12},
        {BAG_STARDUST,12}, {BAG_PEARL,24}, {BAG_BRICK_PIECE,48}
    }
};
static const Slot rock[] = {
    {BAG_MAX_REVIVE,7}, {BAG_RARE_BONE,14}, {BAG_MAX_ETHER,21}, {BAG_HARD_STONE,21},
    {BAG_SOFT_SAND,21}, {BAG_HEART_SCALE,28}, {BAG_ETHER,28}, {BAG_STARDUST,35},
    {BAG_BRICK_PIECE,35}, {BAG_REVIVE,42}
};
static const Slot tree[] = {
    {BAG_SPIDER_SILK,3}, {BAG_MIRACLE_SEED,3}, {BAG_GOLD_LEAF,6}, {BAG_SILVER_LEAF,12},
    {BAG_BLK_APRICORN,24}, {BAG_RED_APRICORN,24}, {BAG_BLU_APRICORN,24},
    {BAG_YLW_APRICORN,24}, {BAG_GRN_APRICORN,24}, {BAG_WHT_APRICORN,24}, {BAG_PNK_APRICORN,24}
};
// engine/events/checkforhiddenitems.asm, .LoadAlteringCaveRockItems and
// .BambooTreeItems. Keep the order for Super Luck's lower-of-two roll.
static const Slot cave_rock[] = {
    {BAG_HUGE_DIAMOND,1}, {BAG_MOON_STONE,2}, {BAG_STAR_PIECE,14}, {BAG_ETHER,20},
    {BAG_RED_SHARD,25}, {BAG_GREEN_SHARD,25}, {BAG_BLUE_SHARD,25}, {BAG_YELLOW_SHARD,25},
    {BAG_REVIVE,51}, {BAG_STARDUST,64}
};
static const Slot bamboo[] = {
    {BAG_SPIDER_SILK,3}, {BAG_MIRACLE_SEED,3}, {BAG_GOLD_LEAF,6}, {BAG_SILVER_LEAF,12},
    {BAG_BIG_BAMBOO,24}, {BAG_TINY_BAMBOO,24}, {BAG_BIG_BAMBOO,24},
    {BAG_TINY_BAMBOO,48}, {BAG_BIG_BAMBOO,24}, {BAG_TINY_BAMBOO,24}
};

static uint16_t sample(const Slot *list, unsigned count, const Party *p, uint32_t *seed) {
    unsigned n = care_field_roll(p, seed);
    for (unsigned i=0; i<count; i++) {
        if (n < list[i].width) return list[i].item;
        n -= list[i].width;
    }
    return BAG_NONE;
}

static RewardFind collect(Bag *bag, uint16_t item) {
    if (!item) return (RewardFind){0};
    return (RewardFind){item, bag_add(bag, item, 1) ? REWARD_FOUND : REWARD_FULL};
}

RewardFind rewards_fish(Bag *bag, const Party *p, uint16_t rod, uint32_t *seed) {
    if (!bag || !seed) return (RewardFind){0};
    unsigned i;
    switch (rod) {
    case BAG_BAMBOO_ROD: i = 0; break;
    case BAG_GOOD_ROD:   i = 1; break;
    case BAG_SUPER_ROD:  i = 2; break;
    case BAG_ITEMFINDER: i = 3; break;
    default: return (RewardFind){0};
    }
    // Script_NotEvenANibble calls FishItemEncounter twice. The first roll
    // controls the bite, the second determines what actually comes up.
    unsigned count = sizeof fish[i]/sizeof *fish[i];
    if (!sample(fish[i], count, p, seed)) return (RewardFind){0};
    uint16_t item = sample(fish[i], count, p, seed);
    return item ? collect(bag, item) : (RewardFind){.status=REWARD_SNAPPED};
}

RewardFind rewards_rock(Bag *bag, const Party *p, uint32_t *seed) {
    if (!bag || !seed) return (RewardFind){0};
    return collect(bag, sample(rock, sizeof rock/sizeof *rock, p, seed));
}

RewardFind rewards_tree(Bag *bag, const Party *p, uint32_t *seed) {
    if (!bag || !seed) return (RewardFind){0};
    return collect(bag, sample(tree, sizeof tree/sizeof *tree, p, seed));
}

RewardFind rewards_obstacle(Bag *bag,const Party *p,int area,bool headbutt,uint32_t *seed) {
    if (!bag || !seed) return (RewardFind){0};
    if (!headbutt) {
        if (area!=ALTERING_CAVE) return rewards_rock(bag,p,seed);
        return collect(bag,sample(cave_rock,sizeof cave_rock/sizeof *cave_rock,p,seed));
    }
    if (area==MIKAN || area==THICKET)
        return collect(bag,sample(bamboo,sizeof bamboo/sizeof *bamboo,p,seed));
    if (area!=GRAPEFRUITS) return rewards_tree(bag,p,seed);
    // The orchard replaces only the final Apricorn slot.
    uint16_t item=sample(tree,sizeof tree/sizeof *tree,p,seed);
    return collect(bag,item==BAG_PNK_APRICORN?BAG_GREPA_BERRY:item);
}

RewardFind rewards_fruit(Rewards *r, Bag *bag, unsigned id) {
    // data/items/fruit_trees.asm and FruitTreeScript. A full Bag leaves
    // the berry in place. The two Oran trees have independent flags.
    static const uint16_t fruit[] = {
        BAG_ORAN_BERRY, BAG_MICLE_BERRY, BAG_ORAN_BERRY, BAG_DRASH_BERRY
    };
    if (!r || !bag || id-REWARD_ROUTE_49_1 >= sizeof fruit/sizeof *fruit) return (RewardFind){0};
    unsigned mask = 1u << (id-1);
    uint16_t item = fruit[id-REWARD_ROUTE_49_1];
    if (r->fruit & mask) return (RewardFind){item, REWARD_PICKED};
    RewardFind find = collect(bag, item);
    if (find.status == REWARD_FOUND) r->fruit |= mask;
    return find;
}

void rewards_day(Rewards *r) {
    if (r) r->fruit = 0;
}
