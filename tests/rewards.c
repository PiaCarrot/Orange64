#include "rewards.h"
#include "trainers.h"
#include "world.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void payouts(void) {
    Rewards r;
    Bag bag;
    bag_init(&bag);
    Battle b = {.phase=BATTLE_DONE, .result=BATTLE_WON, .trainer=true, .bag=&bag};
    rewards_init(&r);
    assert(r.money == 3000 && !r.mom && !r.saving && !r.coins && !r.fruit);
    for (unsigned i=0; i<trainer_count(); i++) {
        const Trainer *t = trainer_at(i);
        b.tournament = t->tournament;
        b.doubles = t->doubles;
        b.money = 75;
        b.coins = 38;
        rewards_init(&r);
        RewardPayout pay = rewards_win(&r, &b, i);
        unsigned base = trainer_reward(i);
        if (t->tournament) base = t->doubles ? 25*100 : 0;
        else if (t->split) {
            assert(!strcmp(t->name, "Jessie & James") || !strcmp(t->name, "Butch & Cassidy"));
            base = !strcmp(t->name, "Jessie & James") ? 2*18*18 : 2*18*20;
        }
        assert(trainer_base_reward(i) == base && pay.trainer == 4*base);
        assert(pay.wallet == 4*base+(t->tournament ? 0 : b.money));
        assert(pay.coins == (t->tournament ? 0 : b.coins));
        assert(!pay.mom && !r.mom && r.money == 3000+pay.wallet && r.coins == pay.coins);
    }
    assert(!trainer_base_reward(~0u));
    rewards_init(&r);
    b.tournament = false;
    b.doubles = false;
    b.amulet_coin = true;
    assert(bag_add(&bag, BAG_GOLD_STATUE, 1));
    const unsigned cissy = TRAINER_STORY_FIRST;
    assert(!strcmp(trainer_at(cissy)->name, "Cissy"));
    assert(trainer_base_reward(cissy) == 25*16);
    b.money = 200;
    b.coins = 17;
    r.saving = 0x80 | REWARD_SAVE_SOME;
    RewardPayout pay = rewards_win(&r, &b, cissy);
    assert(pay.trainer == 6400 && pay.wallet == 4800+200 && pay.mom == 1600);
    assert(r.money == 8000 && r.mom == 1600 && r.coins == 17);
    r.saving = REWARD_SAVE_HALF;
    pay = rewards_win(&r, &b, cissy);
    assert(pay.wallet == 3400 && pay.mom == 3200);
    r.saving = REWARD_SAVE_ALL;
    r.mom = REWARD_MAX_MONEY-58;
    r.coins = 997;
    pay = rewards_win(&r, &b, cissy);
    assert(pay.mom == 58 && pay.wallet == 200 && pay.coins == 2);
    assert(r.mom == REWARD_MAX_MONEY && r.coins == 999);
    pay = rewards_win(&r, &b, cissy);
    assert(!pay.mom && pay.wallet == 6600 && !pay.coins);
    r.money = REWARD_MAX_MONEY-13;
    pay = rewards_win(&r, &b, cissy);
    assert(pay.trainer == 6400 && pay.wallet == 13 && r.money == REWARD_MAX_MONEY);
    rewards_init(&r);
    assert(!rewards_win(&r, &b, ~0u).wallet && r.money == 3000);
    b.trainer = false;
    b.result = BATTLE_CAUGHT;
    pay = rewards_win(&r, &b, ~0u);
    assert(pay.wallet == 200 && pay.coins == 17 && !pay.trainer && !pay.mom);
    b.result = BATTLE_FLED;
    assert(!rewards_win(&r, &b, cissy).wallet);
    b.result = BATTLE_LOST;
    assert(!rewards_win(&r, &b, cissy).coins);
    b.result = BATTLE_WON;
    b.phase = BATTLE_EVENT;
    assert(!rewards_win(&r, &b, cissy).wallet && r.money == 3200 && r.coins == 17);
}

static void whiteout(void) {
    Rewards r;
    Party p;
    party_init(&p);
    PartyMon m;
    assert(party_generate(&m, BD_RATTATA, 30, 1) && party_add(&p, &m));
    assert(party_generate(&m, BD_BULBASAUR, 55, 2) && party_add(&p, &m));
    assert(party_generate(&m, BD_PIDGEY, 40, 3) && party_add(&p, &m));
    for (int i=0; i<party_count(&p); i++)
        p.slot[i].bytes[PM_HP] = p.slot[i].bytes[PM_HP+1] = 0;
    const unsigned factor[] = {8,16,24,36,48,60,80,100,120,120};
    for (unsigned i=0; i<10; i++) {
        r = (Rewards){.money=7000, .mom=600};
        assert(rewards_whiteout(&r, &p, i) == 55*factor[i]);
        assert(r.money == 7000-55*factor[i] && r.mom == 600);
    }
    assert(rewards_whiteout(&r, &p, 16) == 400 && !r.money);
    assert(!rewards_whiteout(&r, &p, 0));
    rewards_init(&r);
    assert(!rewards_bank(&r, true, 0) && !rewards_bank(&r, true, 3001));
    assert(rewards_bank(&r, true, 500) && r.mom == 500 && r.money == 2500);
    assert(!rewards_bank(&r, false, 501) && rewards_bank(&r, false, 350));
    assert(r.money == 2850 && r.mom == 150);
    r.money = REWARD_MAX_MONEY;
    assert(!rewards_bank(&r, false, 1) && r.mom == 150);
    assert(!rewards_bank(&r, true, UINT32_MAX) && r.money == REWARD_MAX_MONEY);
    assert(!rewards_bank_limit(NULL, false) && !rewards_bank(NULL, true, 1));
    assert(!rewards_bank_limit(&r, false) && rewards_bank_limit(&r, true)==REWARD_MAX_MONEY-150);
    r.money-=17;
    assert(rewards_bank_limit(&r, false)==17 && !rewards_bank(&r, false, 18));
    assert(rewards_bank(&r, false, 17) && r.mom==133 && r.money==REWARD_MAX_MONEY);
}

static void transactions(void) {
    Bag bag;
    bag_init(&bag);
    Rewards r;
    rewards_init(&r);
    assert(rewards_buy(&r, &bag, BAG_POKE_BALL, 16).status == REWARD_NO_FUNDS);
    assert(r.money == 3000 && !bag_quantity(&bag, BAG_POKE_BALL));
    RewardTrade t = rewards_buy(&r, &bag, BAG_POKE_BALL, 15);
    assert(t.status == REWARD_TRADED && t.price == 3000 && t.bonus == 1 && !r.money);
    assert(bag_quantity(&bag, BAG_POKE_BALL) == 15 && bag_quantity(&bag, BAG_PREMIER_BALL) == 1);
    assert(rewards_sell(&r, &bag, BAG_POKE_BALL, 16).status == REWARD_INVALID);
    assert(rewards_sell(&r, &bag, BAG_POKE_BALL, 3).price == 300 && r.money == 300);
    assert(bag_add(&bag, BAG_TM_FALSE_SWIPE, 1));
    assert(rewards_sell(&r, &bag, BAG_TM_FALSE_SWIPE, 1).status == REWARD_INVALID);
    assert(bag_quantity(&bag, BAG_TM_FALSE_SWIPE) == 1);
    assert(rewards_buy(&r, &bag, BAG_GOLD_STATUE, 1).status == REWARD_INVALID);
    assert(rewards_buy(&r, &bag, BAG_POTION, 100).status == REWARD_INVALID);
    r.money = REWARD_MAX_MONEY;
    assert(rewards_buy(&r, &bag, BAG_POKE_BALL, 29).bonus == 2);
    assert(!rewards_buy(&r, &bag, BAG_GREAT_BALL, 10).bonus);
    assert(bag_quantity(&bag, BAG_PREMIER_BALL) == 3);
    bag_init(&bag);
    assert(bag_add(&bag, BAG_GREAT_BALL, 39*99));
    t = rewards_buy(&r, &bag, BAG_POKE_BALL, 10);
    assert(t.status == REWARD_BONUS_FULL && !t.bonus && bag_quantity(&bag, BAG_POKE_BALL) == 10);
    unsigned money = r.money;
    assert(rewards_buy(&r, &bag, BAG_ULTRA_BALL, 1).status == REWARD_NO_SPACE && r.money == money);
    r.money = REWARD_MAX_MONEY-1;
    assert(rewards_sell(&r, &bag, BAG_POKE_BALL, 3).price == 300 && r.money == REWARD_MAX_MONEY);
}

// Traverse actual care_field_roll outputs with ordinary leads. Check every
// possible raw byte against each local table using independent cutoffs.
static uint32_t advance(uint32_t seed) {
    return seed*1664525u + 1013904223u;
}

static void field(void) {
    Party p;
    party_init(&p);
    Bag bag;
    static const uint16_t rocks[] = {
        BAG_MAX_REVIVE,BAG_RARE_BONE,BAG_MAX_ETHER,BAG_HARD_STONE,BAG_SOFT_SAND,
        BAG_HEART_SCALE,BAG_ETHER,BAG_STARDUST,BAG_BRICK_PIECE,BAG_REVIVE,0
    };
    static const uint8_t rock_end[] = {7,21,42,63,84,112,140,175,210,252};
    static const uint16_t cave[] = {
        BAG_HUGE_DIAMOND,BAG_MOON_STONE,BAG_STAR_PIECE,BAG_ETHER,BAG_RED_SHARD,
        BAG_GREEN_SHARD,BAG_BLUE_SHARD,BAG_YELLOW_SHARD,BAG_REVIVE,BAG_STARDUST,0
    };
    static const uint8_t cave_end[] = {1,3,17,37,62,87,112,137,188,252};
    static const uint16_t trees[] = {
        BAG_SPIDER_SILK,BAG_MIRACLE_SEED,BAG_GOLD_LEAF,BAG_SILVER_LEAF,BAG_BLK_APRICORN,
        BAG_RED_APRICORN,BAG_BLU_APRICORN,BAG_YLW_APRICORN,BAG_GRN_APRICORN,
        BAG_WHT_APRICORN,BAG_PNK_APRICORN,0
    };
    static const uint8_t tree_end[] = {3,6,12,24,48,72,96,120,144,168,192};
    static const uint16_t bamboo[] = {
        BAG_SPIDER_SILK,BAG_MIRACLE_SEED,BAG_GOLD_LEAF,BAG_SILVER_LEAF,BAG_BIG_BAMBOO,
        BAG_TINY_BAMBOO,BAG_BIG_BAMBOO,BAG_TINY_BAMBOO,BAG_TINY_BAMBOO,
        BAG_BIG_BAMBOO,BAG_TINY_BAMBOO,0
    };
    static const uint16_t rods[] = {BAG_BAMBOO_ROD,BAG_GOOD_ROD,BAG_SUPER_ROD,BAG_ITEMFINDER};
    static const uint8_t fish_end[] = {1,2,4,8,14,22,34,46,70,118};
    static const uint16_t fish[][10] = {
        {BAG_PEARL,BAG_POTION,BAG_POKE_BALL,BAG_POTION,BAG_STARDUST,BAG_POKE_BALL,
         BAG_EVERSTONE,BAG_POTION,BAG_PEARL,BAG_POKE_BALL},
        {BAG_STAR_PIECE,BAG_SUPER_POTION,BAG_GREAT_BALL,BAG_SUPER_POTION,BAG_STARDUST,
         BAG_GREAT_BALL,BAG_SUPER_POTION,BAG_STARDUST,BAG_PEARL,BAG_POKE_BALL},
        {BAG_RARE_CANDY,BAG_NUGGET,BAG_ULTRA_BALL,BAG_STAR_PIECE,BAG_BIG_PEARL,BAG_GREAT_BALL,
         BAG_DRAGON_SCALE,BAG_MYSTIC_WATER,BAG_PEARL,BAG_POKE_BALL},
        {BAG_NUGGET,BAG_STAR_PIECE,BAG_PP_UP,BAG_KINGS_ROCK,BAG_BIG_PEARL,BAG_ULTRA_BALL,
         BAG_HYPER_POTION,BAG_STARDUST,BAG_PEARL,BAG_BRICK_PIECE}
    };
    bool seen[256]={0}, hooked[256]={0};
    unsigned checked=0, landed=0;
    for (uint32_t i=0; i<20000 && (checked<256 || landed<256); i++) {
        uint32_t one = advance(i), two = advance(one), seed;
        unsigned x = one>>24, y = two>>24;
        if (!seen[x]) {
            seen[x] = true;
            checked++;
            unsigned a=0, b=0;
            while (a<10 && x>=rock_end[a]) a++;
            while (b<11 && x>=tree_end[b]) b++;
            bag_init(&bag);
            seed=i;
            RewardFind item = rewards_rock(&bag, &p, &seed);
            assert(seed == one && item.item == rocks[a]);
            assert(item.status == (rocks[a] ? REWARD_FOUND : REWARD_NONE));
            bag_init(&bag);
            seed=i;
            item = rewards_tree(&bag, &p, &seed);
            assert(seed == one && item.item == trees[b]);
            assert(item.status == (trees[b] ? REWARD_FOUND : REWARD_NONE));
            unsigned c=0;
            while (c<10 && x>=cave_end[c]) c++;
            static const int areas[]={FUKUHARA_1F,ALTERING_CAVE,NAVEL,MIKAN,THICKET,GRAPEFRUITS};
            uint16_t expected[]={rocks[a],cave[c],trees[b],bamboo[b],bamboo[b],
                                 b==10?BAG_GREPA_BERRY:trees[b]};
            for (int j=0;j<6;j++) {
                bag_init(&bag);
                seed=i;
                item=rewards_obstacle(&bag,&p,areas[j],j>=2,&seed);
                assert(seed==one && item.item==expected[j]);
                assert(item.status==(item.item?REWARD_FOUND:REWARD_NONE));
                if (item.item)assert(bag_quantity(&bag,item.item)==1);
            }
            if (b==10) {
                assert(bag_add(&bag,BAG_GREPA_BERRY,BAG_STACK_MAX-1));
                while (bag_add(&bag,BAG_GREPA_BERRY,BAG_STACK_MAX)) {}
                int total=bag_quantity(&bag,BAG_GREPA_BERRY);
                seed=i;
                item=rewards_obstacle(&bag,&p,GRAPEFRUITS,true,&seed);
                assert(item.status==REWARD_FULL && item.item==BAG_GREPA_BERRY);
                assert(bag_quantity(&bag,BAG_GREPA_BERRY)==total);
            }
            if (x>=118) {
                seed=i;
                item = rewards_fish(&bag, &p, BAG_BAMBOO_ROD, &seed);
                assert(seed == one && !item.item && item.status == REWARD_NONE);
            }
        }
        if (x<118 && !hooked[y]) {
            hooked[y] = true;
            landed++;
            unsigned s=0;
            while (s<10 && y>=fish_end[s]) s++;
            for (unsigned k=0; k<4; k++) {
                seed=i;
                bag_init(&bag);
                RewardFind item = rewards_fish(&bag, &p, rods[k], &seed);
                assert(seed == two);
                if (s<10) {
                    assert(item.item == fish[k][s] && item.status == REWARD_FOUND);
                    assert(bag_quantity(&bag, item.item) == 1);
                } else assert(!item.item && item.status == REWARD_SNAPPED);
            }
        }
    }
    assert(checked == 256 && landed == 256);
    uint32_t seed = 8;
    bag_init(&bag);
    assert(!rewards_fish(&bag, &p, BAG_POTION, &seed).item && seed == 8);
    assert(!rewards_tree(&bag, &p, NULL).item);
    PartyMon m;
    assert(party_generate(&m, BD_MURKROW, 10, 42));
    m.bytes[PM_PERSONALITY] = 0x20;
    assert(party_add(&p, &m));
    // 61, 1, 76, 246. Super Luck takes two separate minima.
    RewardFind f = rewards_fish(&bag, &p, BAG_SUPER_ROD, &seed);
    assert(f.item == BAG_POKE_BALL && seed == advance(advance(advance(advance(8)))));
    bag_init(&bag);
    assert(bag_add(&bag, BAG_POKE_BALL, 99*40));
    seed = 2;
    assert(rewards_fish(&bag, NULL, BAG_SUPER_ROD, &seed).status == REWARD_FULL);
}

static void trees(void) {
    Rewards r;
    rewards_init(&r);
    Bag bag;
    bag_init(&bag);
    assert(!rewards_fruit(&r, &bag, 0).status && !rewards_fruit(&r, &bag, 8).status);
    assert(bag_add(&bag, BAG_MICLE_BERRY, 96*99));
    assert(rewards_fruit(&r, &bag, REWARD_ROUTE_49_1).status == REWARD_FULL && !r.fruit);
    bag_init(&bag);
    for (unsigned i=4; i<=7; i++) {
        assert(rewards_fruit(&r, &bag, i).status == REWARD_FOUND);
        assert(rewards_fruit(&r, &bag, i).status == REWARD_PICKED);
    }
    assert(r.fruit == 0x78 && bag_quantity(&bag, BAG_ORAN_BERRY) == 2);
    assert(bag_quantity(&bag, BAG_MICLE_BERRY) == 1 && bag_quantity(&bag, BAG_DRASH_BERRY) == 1);
    rewards_day(&r);
    assert(!r.fruit && rewards_fruit(&r, &bag, REWARD_ROUTE_49_NORTH_1).item == BAG_ORAN_BERRY);
    assert(bag_quantity(&bag, BAG_ORAN_BERRY) == 3);
}

int main(void) {
    payouts();
    whiteout();
    transactions();
    field();
    trees();
    printf("Verified %u trainer payouts, wallet and savings, whiteout factors, sales, 3072 field item rolls and daily fruit\n", trainer_count());
    return 0;
}
