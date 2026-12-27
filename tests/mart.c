// Navigate the same Buy/Sell/Cancel flow as PLAY_ROOM, including the
// independent battle-item clerk at the second Mikan counter.
#include "adventure.h"
#include "mart.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Adventure a;
static Game g;
static Mart *const m=&a.mart;
static const MenuInput ok={.ok=true},back={.back=true},up={.y=-1},down={.y=1},
                       left={.x=-1},right={.x=1};

static void tap(MenuInput k) {
    g.sfx=SFX_NONE;
    assert(mart_update(&a,&g,(Controls){0},k,1.f/30.f));
    if (m->screen==MART_LIST) {
        int n=mart_count(&a);
        assert(mart_row(m)<(n?n:1));
    }
}

static void begin_shop(int room,int object) {
    memset(&a,0,sizeof(a));
    a.mode=PLAY_ROOM;
    bag_init(&a.bag);
    rewards_init(&a.rewards);
    if (object) mart_stall(&a,&g,object);
    else if (room==ROOM_OUTSIDE) mart_open_x(&a,&g);
    else mart_open(&a,&g,room);
    assert(m->active && m->screen==(object==6?MART_LIST:MART_GREETING) && m->command==MART_BUY);
    assert(g.sfx==SFX_MENU && !mart_item(&a,-1) && !mart_item(&a,mart_count(&a)));
}

static void begin(int room) {begin_shop(room,0);}

static void stock(void) {
    // Independent source order and prices from data/items/marts.asm
    // and the matching item_attribute entries.
    static const struct { int room,object,n; uint16_t id[11],price[11]; } shops[]={
        {ROOM_TANGELO_MART,0,9,
         {BAG_POKE_BALL,BAG_HEAL_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_REPEL,
          BAG_ANTIDOTE,BAG_PARLYZ_HEAL,BAG_NET_BALL,BAG_SURF_MAIL},
         {200,300,300,300,350,100,200,1000,50}},
        {ROOM_MIKAN_MART,0,10,
         {BAG_POKE_BALL,BAG_HEAL_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_REPEL,
          BAG_ANTIDOTE,BAG_BURN_HEAL,BAG_PARLYZ_HEAL,BAG_QUICK_BALL,BAG_FLOWER_MAIL},
         {200,300,300,300,350,100,250,200,1000,50}},
        {ROOM_OUTSIDE,0,8,
         {BAG_X_ATTACK,BAG_X_DEFEND,BAG_X_SPEED,BAG_X_SP_ATK,
          BAG_X_SP_DEF,BAG_X_ACCURACY,BAG_DIRE_HIT,BAG_GUARD_SPEC},
         {500,550,350,350,350,950,650,700}},
        {ROOM_MANDARIN_MART,0,11,
         {BAG_POKE_BALL,BAG_GREAT_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_SUPER_POTION,
          BAG_REPEL,BAG_ANTIDOTE,BAG_BURN_HEAL,BAG_PARLYZ_HEAL,BAG_NEST_BALL,BAG_PORTRAITMAIL},
         {200,600,300,300,700,350,100,250,200,1000,50}},
        {ROOM_OUTSIDE,2,7,
         {BAG_PROTEIN,BAG_IRON,BAG_CARBOS,BAG_ZINC,BAG_CALCIUM,BAG_HP_UP,BAG_PP_UP},
         {9800,9800,9800,9800,9800,9800,9800}},
        {ROOM_OUTSIDE,3,4,
         {BAG_FIRE_STONE,BAG_WATER_STONE,BAG_LEAF_STONE,BAG_THUNDERSTONE},
         {2100,2100,2100,2100}},
        {ROOM_OUTSIDE,4,6,
         {BAG_LURE,BAG_ESCAPE_ROPE,BAG_REPEL,BAG_SUPER_REPEL,BAG_POKE_DOLL,BAG_FRESH_WATER},
         {1500,550,350,500,1000,200}},
        {ROOM_OUTSIDE,5,9,
         {BAG_SEA_INCENSE,BAG_LAX_INCENSE,BAG_ROSE_INCENSE,BAG_PURE_INCENSE,BAG_ROCK_INCENSE,
          BAG_ODD_INCENSE,BAG_LUCK_INCENSE,BAG_FULL_INCENSE,BAG_WAVE_INCENSE},
         {6000,6000,6000,6000,6000,6000,6000,6000,6000}},
        {ROOM_OUTSIDE,6,8,
         {BAG_ENERGYPOWDER,BAG_ENERGY_ROOT,BAG_HEAL_POWDER,BAG_REVIVAL_HERB,
          BAG_MIRROR_HERB,BAG_MENTAL_HERB,BAG_POWER_HERB,BAG_WHITE_HERB},
         {500,800,450,2800,2000,500,500,500}}
    };
    for (unsigned i=0;i<sizeof(shops)/sizeof(*shops);i++) {
        begin_shop(shops[i].room,shops[i].object);
        a.rewards.money=REWARD_MAX_MONEY;
        if(m->screen==MART_GREETING)tap(ok);
        assert(mart_count(&a)==shops[i].n);
        for (int j=0;j<shops[i].n;j++) {
            unsigned id=shops[i].id[j],then=a.rewards.money;
            assert(mart_row(m)==j && mart_item(&a,j)==id);
            tap(ok);
            assert(m->screen==MART_QUANTITY && m->selected==id && m->quantity==1);
            assert(mart_cost(m)==shops[i].price[j]);
            tap(ok);
            assert(m->screen==MART_CONFIRM && !m->decline && then==a.rewards.money);
            tap(ok);
            assert(m->screen==MART_RECEIPT && m->result==REWARD_TRADED && !m->bonus);
            assert(a.rewards.money==then-shops[i].price[j] && bag_quantity(&a.bag,id)==1);
            assert(g.sfx==SFX_TRANSACTION);
            tap(ok);tap(down);
        }
        assert(mart_row(m)==0);
        tap(back);
        if(shops[i].object!=6) {tap(up);tap(ok);}
        assert(m->screen==MART_GOODBYE);
        tap(ok);
        assert(!m->active && !mart_update(&a,&g,(Controls){0},ok,0));
    }
}

static void buying(void) {
    begin(ROOM_TANGELO_MART);
    tap(ok);tap(up);tap((MenuInput){.more=true});
    assert(m->page==1 && mart_row(m)==8);
    tap(down);tap(ok);
    assert(!m->page);
    tap(down);
    assert(m->quantity==99 && mart_cost(m)==19800);
    tap(right);assert(m->quantity==99);
    tap(up);assert(m->quantity==1);
    tap(left);assert(m->quantity==1);
    tap(back);tap(ok);tap(right);tap(down);
    assert(m->quantity==10 && mart_cost(m)==2000);
    tap(ok);tap(down);tap(ok);
    assert(m->screen==MART_LIST && !bag_count(&a.bag,BAG_BALLS) && a.rewards.money==3000);
    tap(ok);tap(down);tap(ok);tap(ok);
    assert(m->result==REWARD_NO_FUNDS && a.rewards.money==3000 && !bag_count(&a.bag,BAG_BALLS));
    tap(back);tap(ok);tap(right);tap(down);tap(ok);tap(ok);
    assert(m->result==REWARD_TRADED && m->bonus==1 && a.rewards.money==1000);
    assert(bag_quantity(&a.bag,BAG_POKE_BALL)==10 && bag_quantity(&a.bag,BAG_PREMIER_BALL)==1);

    begin(ROOM_MIKAN_MART);
    assert(bag_add(&a.bag,BAG_GREAT_BALL,39*99));
    tap(ok);tap(ok);tap(right);tap(down);tap(ok);tap(ok);
    assert(m->result==REWARD_BONUS_FULL && !m->bonus && a.rewards.money==1000);
    assert(bag_quantity(&a.bag,BAG_POKE_BALL)==10 && !bag_quantity(&a.bag,BAG_PREMIER_BALL));
    tap(ok);tap(down);tap(ok);tap(ok);tap(ok);
    assert(m->result==REWARD_NO_SPACE && a.rewards.money==1000 && !bag_quantity(&a.bag,BAG_HEAL_BALL));
}

static void selling(void) {
    begin(ROOM_MIKAN_MART);
    assert(bag_add(&a.bag,BAG_SEA_MAP,1) && bag_add(&a.bag,BAG_TM_FALSE_SWIPE,1));
    assert(bag_add(&a.bag,BAG_POKE_BALL,102) && bag_add(&a.bag,BAG_NUGGET,2));
    tap(down);tap(ok);tap(ok);
    assert(m->screen==MART_LIST && !mart_count(&a));
    tap(right);tap(down);tap(ok);tap(right);
    assert(m->quantity==3 && mart_cost(m)==300);
    tap(ok);tap(back);
    assert(bag_quantity(&a.bag,BAG_POKE_BALL)==102);
    tap(ok);tap(down);tap(ok);tap(ok);
    assert(a.rewards.money==3300 && bag_quantity(&a.bag,BAG_POKE_BALL)==99);
    assert(bag_count(&a.bag,BAG_BALLS)==1 && bag_stack(&a.bag,BAG_BALLS,0)==99);
    tap(ok);
    for (int i=0;i<2;i++) {
        tap(right);tap(ok);
        assert(m->screen==MART_RECEIPT && m->result==REWARD_INVALID);
        assert(a.rewards.money==3300 && bag_quantity(&a.bag,m->selected)==1);
        tap(ok);
    }
    tap(right);tap(right);tap(right);
    assert(m->pocket==BAG_VALUABLES);
    a.rewards.money=REWARD_MAX_MONEY-30;
    tap(ok);tap(down);
    assert(m->quantity==2 && mart_cost(m)==10000);
    assert(mart_credit(&a)==30 && !mart_maximum(&a));
    tap(ok);
    assert(m->screen==MART_CONFIRM && m->decline);
    tap(ok);
    assert(m->screen==MART_LIST && bag_quantity(&a.bag,BAG_NUGGET)==2);
    tap(ok);tap(down);tap(ok);tap(up);tap(ok);
    assert(m->screen==MART_RECEIPT && mart_credit(&a)==30 && mart_cost(m)==10000);
    tap(ok);
    assert(a.rewards.money==REWARD_MAX_MONEY && !mart_count(&a) && !mart_row(m));
    tap(right);tap(right);
    assert(m->pocket==BAG_ITEMS);
    // Imported unknown records remain intact. Recheck selected rows
    // when confirming instead of charging for a stale preview.
    assert(bag_add(&a.bag,0x7123,2));
    tap(ok);
    assert(m->result==REWARD_INVALID && bag_quantity(&a.bag,0x7123)==2);
    tap(ok);tap(right);tap(ok);tap(ok);
    assert(m->screen==MART_CONFIRM && m->decline && !mart_credit(&a));
    assert(bag_remove(&a.bag,BAG_POKE_BALL,99) && bag_add(&a.bag,BAG_NET_BALL,2));
    tap(up);tap(ok);
    assert(m->result==REWARD_INVALID && bag_quantity(&a.bag,BAG_NET_BALL)==2);
    tap(ok);tap(back);
    assert(m->returning && m->screen==MART_GREETING && m->command==MART_SELL);
    tap(back);tap(back);
    assert(!m->active);
}

static void maximum(void) {
    const MenuInput max_key={.z=true};
    begin(ROOM_TANGELO_MART);
    tap(ok);tap(ok);tap(max_key);
    assert(m->quantity==15 && mart_cost(m)==a.rewards.money);
    tap(ok);tap(ok);
    assert(!a.rewards.money && bag_quantity(&a.bag,BAG_POKE_BALL)==15 && m->bonus==1);
    tap(ok);tap(ok);tap(max_key);
    assert(m->quantity==1 && !mart_maximum(&a));

    begin(ROOM_TANGELO_MART);
    assert(bag_add(&a.bag,BAG_GREAT_BALL,39*99));
    assert(bag_add(&a.bag,BAG_POKE_BALL,95));
    assert(bag_space(&a.bag,BAG_POKE_BALL)==4 && !bag_space(&a.bag,BAG_NET_BALL));
    tap(ok);tap(ok);tap(max_key);
    assert(m->quantity==4 && mart_cost(m)==800);
    tap(ok);tap(ok);
    assert(m->result==REWARD_TRADED && bag_quantity(&a.bag,BAG_POKE_BALL)==99);
    assert(!bag_space(&a.bag,BAG_POKE_BALL) && a.rewards.money==2200);

    begin(ROOM_TANGELO_MART);
    assert(bag_add(&a.bag,BAG_REPEL,111));
    a.rewards.money=REWARD_MAX_MONEY-530;
    tap(down);tap(ok);tap(down);tap(ok);
    assert(mart_row(m)==1 && mart_maximum(&a)==3);
    tap(max_key);tap(ok);tap(ok);
    assert(m->result==REWARD_TRADED && mart_credit(&a)==525 && a.rewards.money==REWARD_MAX_MONEY-5);
    assert(bag_stack(&a.bag,BAG_ITEMS,0)==99 && bag_stack(&a.bag,BAG_ITEMS,1)==9);
}

static void bonus_space(void) {
    // Compare read-only predictions with the real Bag for partial stacks,
    // the last free slot, two competing stacks and a full pocket.
    for(int slots=36;slots<=38;slots++)
    for(int balls=0;balls<=99;balls+=11)
    for(int premier=89;premier<=99;premier++) {
        Bag base;
        bag_init(&base);
        assert(bag_add(&base,BAG_GREAT_BALL,slots*BAG_STACK_MAX));
        if(balls) assert(bag_add(&base,BAG_POKE_BALL,balls));
        assert(bag_add(&base,BAG_PREMIER_BALL,premier));
        for(int n=1;n<=99;n++) {
            Bag bag=base;
            Rewards wallet={.money=REWARD_MAX_MONEY};
            int room=bag_space_after(&base,BAG_POKE_BALL,n,BAG_PREMIER_BALL);
            int space=bag_space(&base,BAG_POKE_BALL);
            assert(room>=0);
            RewardTrade t=rewards_buy(&wallet,&bag,BAG_POKE_BALL,n);
            if(space<n) {
                assert(!room && t.status==REWARD_NO_SPACE && !memcmp(&base,&bag,sizeof(bag)));
            } else {
                assert(room==bag_space(&bag,BAG_PREMIER_BALL)+t.bonus);
                assert(t.status==(room<n/10?REWARD_BONUS_FULL:REWARD_TRADED));
                assert(t.bonus==(room<n/10?0:n/10));
            }
        }
    }
}

static void stacks(void) {
    Bag bag,copy;
    Rewards r;
    bag_init(&bag);
    rewards_init(&r);
    assert(bag_add(&bag,BAG_REPEL,112) && bag_add(&bag,BAG_ESCAPE_ROPE,7));
    assert(bag_add(&bag,BAG_TM_FALSE_SWIPE,1) && bag_add(&bag,BAG_SEA_MAP,1));
    assert(bag_pc_add(&bag,BAG_REPEL,9));
    copy=bag;
    assert(!bag_remove_stack(&bag,BAG_PC,0,1) && !bag_remove_stack(NULL,BAG_ITEMS,0,1));
    assert(!bag_remove_stack(&bag,BAG_ITEMS,-1,2) && !bag_remove_stack(&bag,BAG_ITEMS,0,0));
    assert(!bag_remove_stack(&bag,BAG_ITEMS,1,14) && !bag_remove_stack(&bag,BAG_ITEMS,3,1));
    assert(!rewards_sell_stack(&r,&bag,BAG_ITEMS,1,14).status);
    assert(!rewards_sell_stack(&r,&bag,BAG_KEY,0,1).status);
    assert(!rewards_sell_stack(&r,&bag,BAG_TMS,0,1).status);
    assert(!rewards_sell_stack(&r,&bag,BAG_PC,0,1).status);
    assert(!memcmp(&bag,&copy,sizeof(bag)) && r.money==REWARD_START_MONEY);
    assert(rewards_sell_stack(&r,&bag,BAG_ITEMS,1,2).price==350);
    assert(bag_stack(&bag,BAG_ITEMS,0)==99 && bag_stack(&bag,BAG_ITEMS,1)==11);
    assert(rewards_sell_stack(&r,&bag,BAG_ITEMS,1,11).price==1925);
    assert(bag_count(&bag,BAG_ITEMS)==2 && bag_stack(&bag,BAG_ITEMS,0)==99);
    assert(bag_id(&bag,BAG_ITEMS,1)==BAG_ESCAPE_ROPE && bag_stack(&bag,BAG_ITEMS,1)==7);
    assert(bag_remove_stack(&bag,BAG_TMS,0,1) && !bag_count(&bag,BAG_TMS));
    assert(bag_remove_stack(&bag,BAG_KEY,0,1) && !bag_count(&bag,BAG_KEY));
    assert(bag_pc_quantity(&bag,BAG_REPEL)==9 && bag_quantity(&bag,BAG_REPEL)==99);
}

int main(void) {
    mart_open(&a,&g,ROOM_HOME_1F);
    assert(!m->active);
    stock();
    buying();
    selling();
    maximum();
    bonus_space();
    stacks();
    printf("Mart checks passed for 72 purchases, confirmations, bonuses and sales. State %zu bytes\n",sizeof(Mart));
    return 0;
}
