// StandardMart, BuyMenuLoop and SellMenu from engine/items/mart.asm.
// Inventory changes and the Premier Ball bonus use the ordinary field
// economy. No temporary Bag or second wallet is needed.
#include "mart.h"
#include "adventure.h"
#include "indoors.h"

enum { SHOP_TANGELO, SHOP_MIKAN, SHOP_X, SHOP_FRUIT, SHOP_PINKAN };

// data/items/marts.asm. Keep the clerks separate and preserve shelf order.
// Prices and permissions are shared with the generated inventory data.
static const uint16_t stock[][10]={
    [SHOP_TANGELO]={BAG_POKE_BALL,BAG_HEAL_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_REPEL,
                   BAG_ANTIDOTE,BAG_PARLYZ_HEAL,BAG_NET_BALL,BAG_SURF_MAIL},
    [SHOP_MIKAN]={BAG_POKE_BALL,BAG_HEAL_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_REPEL,
                 BAG_ANTIDOTE,BAG_BURN_HEAL,BAG_PARLYZ_HEAL,BAG_QUICK_BALL,BAG_FLOWER_MAIL},
    [SHOP_FRUIT]={BAG_ORAN_BERRY,BAG_DRASH_BERRY,BAG_CHERI_BERRY},
    [SHOP_PINKAN]={BAG_ORAN_BERRY,BAG_DRASH_BERRY,BAG_CHERI_BERRY,BAG_PINKAN_BERRY},
    [SHOP_X]={BAG_X_ATTACK,BAG_X_DEFEND,BAG_X_SPEED,BAG_X_SP_ATK,
             BAG_X_SP_DEF,BAG_X_ACCURACY,BAG_DIRE_HIT,BAG_GUARD_SPEC},
};
static const uint8_t lengths[]={9,10,8,3,4};

static void open_shop(Adventure *a,Game *g,int shop) {
    a->mart=(Mart){.active=true,.shop=shop};
    g->sfx=SFX_MENU;
}
void mart_open(Adventure *a,Game *g,int room) {
    if (room==ROOM_TANGELO_MART) open_shop(a,g,SHOP_TANGELO);
    if (room==ROOM_MIKAN_MART) open_shop(a,g,SHOP_MIKAN);
}
void mart_berries(Adventure *a,Game *g,bool pinkan) {
    open_shop(a,g,pinkan?SHOP_PINKAN:SHOP_FRUIT);
}
void mart_open_x(Adventure *a,Game *g) {
    open_shop(a,g,SHOP_X);
}

static int cursor(const Mart *m) {
    return m->command==MART_SELL?m->pocket:BAG_POCKETS;
}
int mart_row(const Mart *m) {
    return m->row[cursor(m)];
}
int mart_count(const Adventure *a) {
    const Mart *m=&a->mart;
    return m->command==MART_SELL?bag_count(&a->bag,m->pocket):lengths[m->shop];
}
uint16_t mart_item(const Adventure *a,int row) {
    const Mart *m=&a->mart;
    if (row<0 || row>=mart_count(a)) return BAG_NONE;
    return m->command==MART_SELL?bag_id(&a->bag,m->pocket,row):stock[m->shop][row];
}
uint32_t mart_cost(const Mart *m) {
    const BagItem *it=bag_item(m->selected);
    unsigned total=it?it->price*m->quantity:0;
    return m->command==MART_SELL?total/2:total;
}

static int wrap_row(int n,int length) {
    if (!length || n>=length) return 0;
    return n<0?length-1:n;
}
static int limit(const Adventure *a) {
    const Mart *m=&a->mart;
    if (m->command==MART_BUY) return BAG_STACK_MAX;
    return bag_stack(&a->bag,m->pocket,mart_row(m));
}
static void refresh(Adventure *a) {
    Mart *m=&a->mart;
    uint8_t *row=&m->row[cursor(m)];
    int n=mart_count(a);
    if (*row>=n) *row=n?n-1:0;
    m->screen=MART_LIST;
    m->selected=0;
    m->page=0;
}
static void transact(Adventure *a,Game *g) {
    Mart *m=&a->mart;
    RewardTrade t={0};
    // Confirm the exact row that was quoted. A stale cursor can never
    // charge the player for another item or sell the next stack.
    if (m->selected==mart_item(a,mart_row(m)) && m->quantity<=limit(a))
        t=m->command==MART_BUY?rewards_buy(&a->rewards,&a->bag,m->selected,m->quantity):
                               rewards_sell_stack(&a->rewards,&a->bag,m->pocket,mart_row(m),m->quantity);
    m->result=t.status;
    m->bonus=t.bonus;
    m->screen=MART_RECEIPT;
    if (t.status==REWARD_TRADED || t.status==REWARD_BONUS_FULL) g->sfx=SFX_TRANSACTION;
}

bool mart_update(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    (void)c;
    (void)dt;
    Mart *m=&a->mart;
    if (!m->active) return false;
    bool cancel=k.back || k.start;
    if (cancel || k.ok) g->sfx=SFX_READ_TEXT_2;
    else if (k.x || k.y || k.more) g->sfx=SFX_MENU;
    switch (m->screen) {
    case MART_GREETING:
        if (cancel || (k.ok && m->command==MART_QUIT)) m->screen=MART_GOODBYE;
        else if (k.ok) refresh(a);
        else if (k.y) m->command=wrap_row(m->command+k.y,3);
        break;
    case MART_LIST:
        if (cancel) {
            m->screen=MART_GREETING;
            m->returning=true;
        } else if (k.ok && mart_count(a)) {
            m->selected=mart_item(a,mart_row(m));
            const BagItem *it=bag_item(m->selected);
            m->result=REWARD_INVALID;
            m->quantity=1;
            m->bonus=0;
            if (!it || (m->command==MART_SELL && !it->can_hold)) m->screen=MART_RECEIPT;
            else m->screen=MART_QUANTITY;
        } else if (k.x && m->command==MART_SELL) {
            m->pocket=wrap_row(m->pocket+k.x,BAG_POCKETS);
            refresh(a);
            g->sfx=SFX_SWITCH_POCKETS;
        } else if (k.y) {
            m->row[cursor(m)]=wrap_row(mart_row(m)+k.y,mart_count(a));
            m->page=0;
        } else if (k.more) m->page++;
        break;
    case MART_QUANTITY:
        if (cancel) refresh(a);
        else if (k.ok) {
            m->screen=MART_CONFIRM;
            m->decline=false;
        } else if (k.x || k.y) {
            // SelectQuantityToBuy/Sell wraps single steps but clamps tens.
            int top=limit(a);
            int n=m->quantity+(k.y?-k.y:10*k.x);
            if (top<1) refresh(a);
            else m->quantity=n>top?(k.y?1:top):n<1?(k.y?top:1):n;
        }
        break;
    case MART_CONFIRM:
        if (cancel || (k.ok && m->decline)) refresh(a);
        else if (k.ok) transact(a,g);
        else if (k.y || k.x) m->decline=!m->decline;
        break;
    case MART_RECEIPT:
        if (cancel || k.ok) refresh(a);
        break;
    case MART_GOODBYE:
        if (cancel || k.ok) m->active=false;
        break;
    }
    return true; // the closing press belongs to the clerk as well
}
