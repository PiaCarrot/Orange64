// StandardMart, BuyMenuLoop and SellMenu from engine/items/mart.asm.
// Inventory changes and the Premier Ball bonus use the ordinary field
// economy. No temporary Bag or second wallet is needed.
#include "mart.h"
#include "adventure.h"
#include "indoors.h"

// data/items/marts.asm. Keep the clerks separate and preserve shelf order.
// Prices and permissions are shared with the generated inventory data.
static const uint16_t stock[][16]={
    [SHOP_TANGELO]={BAG_POKE_BALL,BAG_HEAL_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_REPEL,
                   BAG_ANTIDOTE,BAG_PARLYZ_HEAL,BAG_NET_BALL,BAG_SURF_MAIL},
    [SHOP_MIKAN]={BAG_POKE_BALL,BAG_HEAL_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_REPEL,
                 BAG_ANTIDOTE,BAG_BURN_HEAL,BAG_PARLYZ_HEAL,BAG_QUICK_BALL,BAG_FLOWER_MAIL},
    [SHOP_FRUIT]={BAG_ORAN_BERRY,BAG_DRASH_BERRY,BAG_CHERI_BERRY},
    [SHOP_PINKAN]={BAG_ORAN_BERRY,BAG_DRASH_BERRY,BAG_CHERI_BERRY,BAG_PINKAN_BERRY},
    [SHOP_X]={BAG_X_ATTACK,BAG_X_DEFEND,BAG_X_SPEED,BAG_X_SP_ATK,
             BAG_X_SP_DEF,BAG_X_ACCURACY,BAG_DIRE_HIT,BAG_GUARD_SPEC},
    [SHOP_MANDARIN]={BAG_POKE_BALL,BAG_GREAT_BALL,BAG_DUSK_BALL,BAG_POTION,
                     BAG_SUPER_POTION,BAG_REPEL,BAG_ANTIDOTE,BAG_BURN_HEAL,
                     BAG_PARLYZ_HEAL,BAG_NEST_BALL,BAG_PORTRAITMAIL},
    [SHOP_NAVEL]={BAG_POKE_BALL,BAG_GREAT_BALL,BAG_DUSK_BALL,BAG_POTION,BAG_SUPER_POTION,
                  BAG_ANTIDOTE,BAG_BURN_HEAL,BAG_PARLYZ_HEAL,BAG_ICE_HEAL,BAG_ESCAPE_ROPE,
                  BAG_REPEL,BAG_SUPER_REPEL},
    [SHOP_KINNOW]={BAG_POKE_BALL,BAG_GREAT_BALL,BAG_DUSK_BALL,BAG_NET_BALL,
                   BAG_POTION,BAG_SUPER_POTION,BAG_ANTIDOTE,BAG_PARLYZ_HEAL,
                   BAG_BURN_HEAL,BAG_ESCAPE_ROPE,BAG_REPEL,BAG_SUPER_REPEL},
    [SHOP_MAIL]={BAG_FLOWER_MAIL,BAG_SURF_MAIL,BAG_LITEBLUEMAIL,BAG_PORTRAITMAIL,
                 BAG_LOVELY_MAIL,BAG_EON_MAIL,BAG_MORPH_MAIL,BAG_BLUESKY_MAIL,
                 BAG_MUSIC_MAIL,BAG_MIRAGE_MAIL,BAG_GLITTER_MAIL,BAG_TROPIC_MAIL,
                 BAG_BREEZE_MAIL,BAG_ROCKET_MAIL,BAG_GOLD_MAIL,BAG_ZIGZAG_MAIL},
    [SHOP_ENERGY]={BAG_PROTEIN,BAG_IRON,BAG_CARBOS,BAG_ZINC,BAG_CALCIUM,BAG_HP_UP,BAG_PP_UP},
    [SHOP_STONES]={BAG_FIRE_STONE,BAG_WATER_STONE,BAG_LEAF_STONE,BAG_THUNDERSTONE},
    [SHOP_SURVIVAL]={BAG_LURE,BAG_ESCAPE_ROPE,BAG_REPEL,BAG_SUPER_REPEL,BAG_POKE_DOLL,BAG_FRESH_WATER},
    [SHOP_INCENSE]={BAG_SEA_INCENSE,BAG_LAX_INCENSE,BAG_ROSE_INCENSE,BAG_PURE_INCENSE,
                    BAG_ROCK_INCENSE,BAG_ODD_INCENSE,BAG_LUCK_INCENSE,BAG_FULL_INCENSE,BAG_WAVE_INCENSE},
    [SHOP_HERBS]={BAG_ENERGYPOWDER,BAG_ENERGY_ROOT,BAG_HEAL_POWDER,BAG_REVIVAL_HERB,
                  BAG_MIRROR_HERB,BAG_MENTAL_HERB,BAG_POWER_HERB,BAG_WHITE_HERB},
};

static void open_shop(Adventure *a,Game *g,int shop) {
    a->mart=(Mart){.active=true,.shop=shop};
    g->sfx=SFX_MENU;
}
void mart_open(Adventure *a,Game *g,int room) {
    if (room==ROOM_TANGELO_MART) open_shop(a,g,SHOP_TANGELO);
    if (room==ROOM_MIKAN_MART) open_shop(a,g,SHOP_MIKAN);
    if (room==ROOM_MANDARIN_MART) open_shop(a,g,SHOP_MANDARIN);
    if (room==ROOM_KINNOW_MART) open_shop(a,g,SHOP_KINNOW);
    if (room==ROOM_KINNOW_MAIL) open_shop(a,g,SHOP_MAIL);
    if (room==ROOM_KINNOW_SKATE) {
        open_shop(a,g,SHOP_SKATE);
        a->mart.screen=MART_LIST;
        a->mart.row[BAG_POCKETS]=g->deck_style;
    }
    if (room==ROOM_NAVEL_MART) open_shop(a,g,SHOP_NAVEL);
}
void mart_berries(Adventure *a,Game *g,bool pinkan) {
    open_shop(a,g,pinkan?SHOP_PINKAN:SHOP_FRUIT);
}
void mart_open_x(Adventure *a,Game *g) {
    open_shop(a,g,SHOP_X);
}

// Prices from GetItemManiacPrice. Several collectors bid on the same
// item at different prices. Each offer is for exactly one, never a stack.
typedef struct { uint16_t item,price; } Appraisal;
static const Appraisal gem_prices[]={
    {BAG_PEARL,2000},{BAG_BIG_PEARL,8000},{BAG_PEARL_STRING,16000},
    {BAG_STARDUST,3000},{BAG_STAR_PIECE,12000},{BAG_NUGGET,10000},
    {BAG_BIG_NUGGET,20000},{BAG_RARE_BONE,7500},{BAG_COMET_SHARD,20000},
    {BAG_HUGE_CRYSTAL,25000},{BAG_LARGE_JADE,14000},{BAG_BIG_EMERALD,15000},
    {BAG_GIANT_RUBY,16000},{BAG_BIG_SAPPHIRE,16000},{BAG_BIG_AMETHYST,15000},
    {BAG_HUGE_TOPAZ,15000},{BAG_LARGE_GARNET,14000},{BAG_GIANT_ONYX,14000},
    {BAG_HUGE_DIAMOND,30000},{0,0}
};
static const Appraisal ruin_prices[]={
    {BAG_RARE_BONE,12000},{BAG_ANCIENT_VASE,20000},{BAG_ANCIENT_CUP,18000},
    {BAG_ANCIENT_JAR,16000},{BAG_BLUE_SHARD,5000},{BAG_GREEN_SHARD,5000},
    {BAG_RED_SHARD,5000},{BAG_YELLOW_SHARD,5000},{BAG_CLAY_SHARD,6000},
    {BAG_STARDUST,5000},{BAG_STAR_PIECE,15000},{BAG_COMET_SHARD,20000},{0,0}
};
static const Appraisal gourmet_prices[]={
    {BAG_TINYMUSHROOM,500},{BAG_BIG_MUSHROOM,2500},{BAG_BALMMUSHROOM,8000},
    {BAG_CANDYTRUFFLE,12000},{BAG_HONEY,800},{BAG_SWEET_HONEY,7500},
    {BAG_TINY_BAMBOO,1000},{BAG_BIG_BAMBOO,3000},{BAG_SILVER_LEAF,1000},
    {BAG_GOLD_LEAF,5000},{0,0}
};

uint16_t mart_bid(const Mart *m,uint16_t id) {
    const Appraisal *list;
    switch(m->shop) {
    case SHOP_GEM:list=gem_prices;break;
    case SHOP_RUIN:list=ruin_prices;break;
    case SHOP_GOURMET:list=gourmet_prices;break;
    default:return 0;
    }
    for(;list->item;list++)if(list->item==id)return list->price;
    return 0;
}
void mart_stall(Adventure *a,Game *g,int object) {
    if(object<2 || object>6)return;
    open_shop(a,g,SHOP_ENERGY+object-2);
    if(a->mart.shop==SHOP_HERBS)a->mart.screen=MART_LIST;
}
void mart_appraise(Adventure *a,Game *g,int object) {
    if(object<1 || object>3)return;
    open_shop(a,g,SHOP_GEM+object-1);
    Mart *m=&a->mart;
    m->command=MART_SELL;
    m->screen=MART_LIST;
    // The collectors are interested in valuables first. Still permit
    // choosing any pocket, including one with no eligible offers.
    m->pocket=BAG_VALUABLES;
    for(int n=0;n<BAG_POCKETS && !bag_count(&a->bag,m->pocket);n++)
        m->pocket=(m->pocket+1)%BAG_POCKETS;
}

static int cursor(const Mart *m) {
    return m->command==MART_SELL?m->pocket:BAG_POCKETS;
}
int mart_row(const Mart *m) {
    return m->row[cursor(m)];
}
int mart_count(const Adventure *a) {
    const Mart *m=&a->mart;
    if(m->command==MART_SELL)return bag_count(&a->bag,m->pocket);
    if(m->shop==SHOP_SKATE)return DECK_COUNT;
    if(m->shop>=sizeof(stock)/sizeof(*stock))return 0;
    int n=0;
    while(n<(int)(sizeof(*stock)/sizeof(**stock)) && stock[m->shop][n])n++;
    return n;
}
uint16_t mart_item(const Adventure *a,int row) {
    const Mart *m=&a->mart;
    if (row<0 || row>=mart_count(a)) return BAG_NONE;
    if(m->shop==SHOP_SKATE)return BAG_SKATEBOARD;
    return m->command==MART_SELL?bag_id(&a->bag,m->pocket,row):stock[m->shop][row];
}
uint32_t mart_cost(const Mart *m) {
    if(m->shop==SHOP_SKATE)return m->credited;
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
// Preserve the GBC single-step wrap and ten-step clamp. Z picks the
// largest quantity that fits without losing any proceeds to the cap.
unsigned mart_maximum(const Adventure *a) {
    const Mart *m=&a->mart;
    const BagItem *it=bag_item(m->selected);
    if (!it || !it->price || m->selected!=mart_item(a,mart_row(m))) return 0;
    unsigned top=limit(a);
    if (m->command==MART_SELL) {
        if (!it->can_hold) return 0;
        // The price is halved only after multiplying by the quantity.
        unsigned room=(REWARD_MAX_MONEY-a->rewards.money)*2+1;
        unsigned max_sale=room/it->price;
        if (max_sale<top) top=max_sale;
        return it->price*top>=2?top:0;
    }
    unsigned funds=a->rewards.money/it->price;
    unsigned space=bag_space(&a->bag,m->selected);
    if (funds<top) top=funds;
    return space<top?space:top;
}

uint32_t mart_credit(const Adventure *a) {
    const Mart *m=&a->mart;
    if (m->command!=MART_SELL) return 0;
    if (m->screen==MART_RECEIPT) return m->credited;
    unsigned room=REWARD_MAX_MONEY-a->rewards.money;
    unsigned sum=mart_cost(m);
    return sum<room?sum:room;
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
    uint32_t before=a->rewards.money;
    // Confirm the exact row that was quoted. A stale cursor can never
    // charge the player for another item or sell the next stack.
    if (m->selected==mart_item(a,mart_row(m)) && m->quantity<=limit(a))
        t=m->command==MART_BUY?rewards_buy(&a->rewards,&a->bag,m->selected,m->quantity):
                               rewards_sell_stack(&a->rewards,&a->bag,m->pocket,mart_row(m),m->quantity);
    m->credited=m->command==MART_SELL?a->rewards.money-before:0;
    m->result=t.status;
    m->bonus=t.bonus;
    m->screen=MART_RECEIPT;
    if (t.status==REWARD_TRADED || t.status==REWARD_BONUS_FULL) g->sfx=SFX_TRANSACTION;
}

// A complete board is a single key item. A new deck goes onto the
// existing trucks and the shop will refit any owned design for free.
unsigned deck_price(const Adventure *a,const Game *g,unsigned style) {
    bool own=!style || (style<DECK_COUNT && (g->owned_decks & (1u<<(style-1))));
    return (bag_quantity(&a->bag,BAG_SKATEBOARD)?0:1200)+(own?0:600);
}
static void deck_sale(Adventure *a,Game *g,MenuInput k,bool cancel) {
    Mart *m=&a->mart;
    unsigned row=mart_row(m);
    if(m->screen==MART_LIST) {
        if(cancel)m->screen=MART_GOODBYE;
        else if(k.y)m->row[BAG_POCKETS]=wrap_row((int)row+k.y,DECK_COUNT);
        else if(k.ok && row<DECK_COUNT) {
            m->decline=false;
            m->selected=BAG_SKATEBOARD;
            m->quantity=1;
            m->bonus=row;
            m->credited=deck_price(a,g,row);
            m->screen=MART_CONFIRM;
        }
    } else if(m->screen==MART_CONFIRM) {
        if(cancel || (k.ok && m->decline))refresh(a);
        else if(k.ok) {
            unsigned cost=deck_price(a,g,row);
            if(row>=DECK_COUNT || row!=m->bonus || m->credited!=cost) {
                refresh(a);
                return;
            }
            if(a->rewards.money<cost)m->result=REWARD_NO_FUNDS;
            else if(!bag_quantity(&a->bag,BAG_SKATEBOARD) &&
                    !bag_add(&a->bag,BAG_SKATEBOARD,1))m->result=REWARD_NO_SPACE;
            else {
                a->rewards.money-=cost;
                if(row)g->owned_decks|=1u<<(row-1);
                g->deck_style=row;
                g->sfx=cost?SFX_TRANSACTION:SFX_MENU;
                m->result=REWARD_TRADED;
            }
            m->screen=MART_RECEIPT;
        } else if(k.y || k.x)m->decline=!m->decline;
    } else if(m->screen==MART_RECEIPT && (cancel || k.ok))refresh(a);
}

bool mart_update(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    (void)c;
    Mart *m=&a->mart;
    if (!m->active) return false;
    // The shop captures input before story_update. Keep the camera easing
    // toward the indoor clerk behind the greeting and farewell menus.
    Story *s=&a->story;
    if (a->mode==PLAY_ROOM && s->focus &&
        shop_counter(s->room))
        s->look+=(1-s->look)*(dt<.2f?dt*5:1);
    bool cancel=k.back || k.start;
    if (cancel || k.ok) g->sfx=SFX_READ_TEXT_2;
    else if (k.x || k.y || k.more) g->sfx=SFX_MENU;
    if(m->shop==SHOP_SKATE && m->screen!=MART_GOODBYE) {
        deck_sale(a,g,k,cancel);
        return true;
    }
    switch (m->screen) {
    case MART_GREETING:
        if (cancel || (k.ok && m->command==MART_QUIT)) m->screen=MART_GOODBYE;
        else if (k.ok) refresh(a);
        else if (k.y) m->command=wrap_row(m->command+k.y,3);
        break;
    case MART_LIST:
        if (mart_collector(m) && (cancel || (k.ok && mart_count(a)))) {
            // The paused story resumes with the exact item and row.
            m->selected=cancel?BAG_NONE:mart_item(a,mart_row(m));
            m->active=false;
        } else if (cancel && m->shop==SHOP_HERBS) {
            m->screen=MART_GOODBYE;
        } else if (cancel) {
            m->screen=MART_GREETING;
            m->returning=true;
        } else if (k.ok && mart_count(a)) {
            m->selected=mart_item(a,mart_row(m));
            const BagItem *it=bag_item(m->selected);
            m->result=REWARD_INVALID;
            m->quantity=1;
            m->bonus=0;
            m->credited=0;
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
            m->decline=m->command==MART_SELL && mart_credit(a)<mart_cost(m);
        } else if (k.z) {
            unsigned safe=mart_maximum(a);
            if (safe) m->quantity=safe;
            g->sfx=safe?SFX_READ_TEXT_2:SFX_MENU;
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
        if (cancel || k.ok) {
            m->active=false;
            a->story.focus=0;
            if(a->mode==PLAY_FIELD)g->dialog=-1;
        }
        break;
    }
    return true; // the closing press belongs to the clerk as well
}
