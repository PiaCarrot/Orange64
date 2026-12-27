// Drive the normal doors, counters, conversation and save paths. The
// in-memory FlashRAM device never opens a player's cartridge.
#define main whole_journey
#include "journey.c"
#undef main
#include "fixture_cart.h"

static const float north=3.14159265f,east=1.57079633f;
static const SaveDevice ram={read_at,write_at};

static void restore_room(int room) {
    SaveInfo info=save_probe(&ram);
    REQUIRE(save_allowed(&a,&g));
    float x=s->hero.x,z=s->hero.z;
    int center=a.islands.last_heal;
    REQUIRE(save_store(&ram,&info,&a,&g,-1)==SAVE_VALID);
    reset(true);
    info=save_probe(&ram);
    REQUIRE(save_resume(&ram,&info,&a,&g,-1)==SAVE_VALID);
    REQUIRE(a.mode==PLAY_ROOM && g.area==KINNOW && s->room==room);
    REQUIRE(s->hero.x==x && s->hero.z==z && a.islands.last_heal==center);
    REQUIRE(s->visitors==1 && s->source[0]==1 && s->source[1]==2 && s->source[2]==3);
    g.crossing=false;
    idle();
}

static void locals(int x,int z,float facing,int target) {
    face(x,z,facing);
    REQUIRE(story_target(&a)!=LINE_NONE);
    ok();
    REQUIRE(s->line==LINE_COUNT && s->object==abs(target));
    REQUIRE((target<0)==s->background && s->focus==(target<0?0:target));
    REQUIRE(s->text[0] && !strstr(s->text,"nothing else"));
    dismiss();
    REQUIRE(!s->focus && a.mode==PLAY_ROOM);
}

static void seated(int x,int z,int dx,int dz,int target) {
    face(x-dx,z-dz,atan2f(dx,dz));
    for(int i=0;i<45;i++)frame((Controls){.right=dx,.up=-dz});
    REQUIRE(s->chair.state==SEAT_REST && s->hero.x==x && s->hero.z==z);
    ok();
    REQUIRE(s->line==LINE_COUNT && s->focus==target && s->object==target);
    dismiss();
    cancel();
    for(int i=0;i<30;i++)idle();
    REQUIRE(s->chair.state==SEAT_FREE && !s->hero.sit);
    REQUIRE((x-s->hero.x)*dx+(z-s->hero.z)*dz>.5f);
}

static void heal(void) {
    REQUIRE(a.islands.center==ROOM_KINNOW_CENTER);
    PartyMon *m=party_at(&a.party,0);
    m->bytes[PM_STATUS]=8;
    m->bytes[PM_PP]=0;
    face(3,3,north);
    ok();
    for(int i=0;s->ask!=ASK_YES || s->text[s->offset];i++) {REQUIRE(i<16 && s->line);ok();}
    ok();
    REQUIRE(s->talk_line==ISLE_NurseTakePokemonText && s->wait);
    dismiss();
    REQUIRE(!m->bytes[PM_STATUS] && m->bytes[PM_PP]==party_pp_max(m,0));
    REQUIRE(a.islands.last_heal==ROOM_KINNOW_CENTER);
    face(6,2,north);
    ok();
    REQUIRE(a.mode==PLAY_RECORDS && a.records.screen==RECORD_HOME);
    cancel();
    REQUIRE(a.mode==PLAY_ROOM && s->room==ROOM_KINNOW_CENTER);
    warp(ROOM_KINNOW_CENTER,indoor_at(ROOM_KINNOW_CENTER,3));
    warp(ROOM_POKECENTER_2F,indoor_at(ROOM_POKECENTER_2F,1));
    REQUIRE(s->room==ROOM_KINNOW_CENTER && s->hero.x==9 && s->hero.z==0);
    locals(1,6,-east,2);
    locals(8,4,0,3);
    seated(0,7,-1,0,2);
    seated(9,5,0,1,3);
    seated(7,6,1,0,3);
    seated(7,7,1,0,3);
    island_blackout(&a,&g,0);
    REQUIRE(a.mode==PLAY_ROOM && s->room==ROOM_KINNOW_CENTER && g.area==KINNOW);
    dismiss();
}

static void mail_desk(void) {
    locals(2,2,-east,2);
    locals(5,5,east,3);
    locals(3,2,north,-1);
    locals(2,5,north,-2);
    locals(8,5,east,-3);
    locals(7,7,north,-4);
    seated(7,5,-1,0,3);
}

static void city_room(int room,int door_id) {
    door(KINNOW,door_id);
    REQUIRE(s->room==room && s->visitors==1);
    if(room==ROOM_KINNOW_CENTER)heal();
    if(room==ROOM_KINNOW_MART) {
        REQUIRE(indoor_width(room)==12);
        locals(8,2,east,2);
        locals(5,3,east,3);
    }
    if(room==ROOM_KINNOW_SKATE) {
        locals(7,3,east,2);
        locals(2,5,-east,3);
        locals(5,2,north,-1);
        locals(6,5,north,-2);
    }
    if(room==ROOM_KINNOW_MAIL)mail_desk();
    face(4,6,north);
    restore_room(room);
    for(int side=1;side<=2;side++) {
        const IndoorWarp *w=indoor_at(room,side);
        REQUIRE(w && w->index==door_id && w->map==0x0801);
        warp(room,w);
        REQUIRE(g.area==KINNOW && !solid(tile(g.x,g.z)));
        if(side==1)door(KINNOW,door_id);
    }
}

static Mart *const market=&a.mart;

static void counter(int room,int index,int x,float facing) {
    door(KINNOW,index);
    REQUIRE(s->room==room);
    face(x,3,facing);
    ok();
    REQUIRE(market->active && s->focus==1 && !save_allowed(&a,&g));
    if(room==ROOM_KINNOW_SKATE) {
        REQUIRE(market->shop==SHOP_SKATE && market->screen==MART_LIST);
        REQUIRE(mart_row(market)==g.deck_style);
        REQUIRE(mart_count(&a)==DECK_COUNT && mart_item(&a,0)==BAG_SKATEBOARD);
    } else {
        REQUIRE(market->screen==MART_GREETING);
        REQUIRE(market->shop==(room==ROOM_KINNOW_MART?SHOP_KINNOW:SHOP_MAIL));
        ok();
        REQUIRE(market->screen==MART_LIST && market->command==MART_BUY);
    }
    for(int i=0;i<18;i++)idle();
    REQUIRE(s->look>.9f);
}

static void leave_shop(void) {
    REQUIRE(market->screen==MART_LIST);
    cancel();
    if(market->screen==MART_GREETING)cancel();
    REQUIRE(market->screen==MART_GOODBYE);
    ok();
    REQUIRE(!market->active && !s->focus && a.mode==PLAY_ROOM);
}

static void next_row(void) {
    frame((Controls){.up=-1});
    idle();
}

static void failed_order(int id,int result) {
    Bag before=a.bag;
    unsigned wallet=a.rewards.money;
    ok();
    REQUIRE(market->screen==MART_QUANTITY && market->selected==id && !mart_maximum(&a));
    ok();ok();
    REQUIRE(market->screen==MART_RECEIPT && market->result==result && !market->bonus);
    REQUIRE(a.rewards.money==wallet && !memcmp(&a.bag,&before,sizeof(before)));
    ok();
    REQUIRE(market->screen==MART_LIST && !mart_row(market));
}

// Drive the controller through the whole list, including items below
// the first six visible rows and the expensive Gold Mail.
static void merchandise(bool mail) {
    static const uint16_t goods[]={
        BAG_POKE_BALL,BAG_GREAT_BALL,BAG_DUSK_BALL,BAG_NET_BALL,BAG_POTION,
        BAG_SUPER_POTION,BAG_ANTIDOTE,BAG_PARLYZ_HEAL,BAG_BURN_HEAL,BAG_ESCAPE_ROPE,
        BAG_REPEL,BAG_SUPER_REPEL};
    static const uint16_t prices[]={200,600,300,1000,300,700,100,200,250,550,350,500};
    static const uint16_t letters[]={
        BAG_FLOWER_MAIL,BAG_SURF_MAIL,BAG_LITEBLUEMAIL,BAG_PORTRAITMAIL,BAG_LOVELY_MAIL,
        BAG_EON_MAIL,BAG_MORPH_MAIL,BAG_BLUESKY_MAIL,BAG_MUSIC_MAIL,BAG_MIRAGE_MAIL,
        BAG_GLITTER_MAIL,BAG_TROPIC_MAIL,BAG_BREEZE_MAIL,BAG_ROCKET_MAIL,BAG_GOLD_MAIL,
        BAG_ZIGZAG_MAIL};
    int room=mail?ROOM_KINNOW_MAIL:ROOM_KINNOW_MART,n=mail?16:12;
    const uint16_t *stock=mail?letters:goods;
    counter(room,mail?6:4,mail?7:3,mail?north:-east);
    REQUIRE(mart_count(&a)==n && !mart_item(&a,-1) && !mart_item(&a,n));
    bag_init(&a.bag);
    a.rewards.money=bag_item(stock[0])->price-1;
    failed_order(stock[0],REWARD_NO_FUNDS);
    a.rewards.money=100000;
    REQUIRE(bag_add(&a.bag,stock[0],bag_space(&a.bag,stock[0])));
    failed_order(stock[0],REWARD_NO_SPACE);
    bag_init(&a.bag);
    ok();cancel();
    REQUIRE(market->screen==MART_LIST && !bag_quantity(&a.bag,stock[0]));
    for(int i=0;i<n;i++) {
        unsigned before=a.rewards.money,price=mail?(stock[i]==BAG_GOLD_MAIL?65000:50):prices[i];
        REQUIRE(mart_row(market)==i && mart_item(&a,i)==stock[i] && bag_is_mail(stock[i])==mail);
        ok();
        REQUIRE(market->screen==MART_QUANTITY && market->selected==stock[i]);
        REQUIRE(market->quantity==1 && mart_cost(market)==price);
        bool bonus=stock[i]==BAG_POKE_BALL;
        if(bonus) {frame((Controls){.right=1});next_row();}
        int amount=bonus?10:1;
        ok();
        REQUIRE(market->screen==MART_CONFIRM && mart_cost(market)==price*amount);
        REQUIRE(a.rewards.money==before && !bag_quantity(&a.bag,stock[i]));
        ok();
        REQUIRE(market->screen==MART_RECEIPT && market->result==REWARD_TRADED);
        REQUIRE(g.sfx==SFX_TRANSACTION && market->bonus==bonus);
        REQUIRE(a.rewards.money==before-price*amount && bag_quantity(&a.bag,stock[i])==amount);
        ok();next_row();
    }
    REQUIRE(!mart_row(market) && bag_quantity(&a.bag,BAG_PREMIER_BALL)==!mail);
    leave_shop();
    unsigned wallet=a.rewards.money;
    restore_room(room);
    REQUIRE(a.rewards.money==wallet);
    for(int i=0;i<n;i++)REQUIRE(bag_quantity(&a.bag,stock[i])==(stock[i]==BAG_POKE_BALL?10:1));
}

static void deck_quote(int row,unsigned price) {
    REQUIRE(market->screen==MART_LIST && mart_row(market)==row);
    REQUIRE(deck_price(&a,&g,row)==price);
    ok();
    REQUIRE(market->screen==MART_CONFIRM && !market->decline && market->quantity==1);
    REQUIRE(market->selected==BAG_SKATEBOARD && market->bonus==row && mart_cost(market)==price);
}

static void purchase_board(int row,unsigned price,int result) {
    unsigned before=a.rewards.money,owned=g.owned_decks,equipped=g.deck_style;
    Bag old=a.bag;
    deck_quote(row,price);
    ok();
    REQUIRE(market->screen==MART_RECEIPT && market->result==result);
    if(result==REWARD_TRADED) {
        if(row)owned|=1u<<(row-1);
        REQUIRE(a.rewards.money==before-price && g.deck_style==row && g.owned_decks==owned);
        REQUIRE(bag_quantity(&a.bag,BAG_SKATEBOARD)==1 && g.sfx==(price?SFX_TRANSACTION:SFX_MENU));
    } else {
        REQUIRE(a.rewards.money==before && !memcmp(&a.bag,&old,sizeof(old)));
        REQUIRE(g.deck_style==equipped && g.owned_decks==owned);
    }
    ok();
    REQUIRE(market->screen==MART_LIST && mart_row(market)==row);
}

static void skate_shop(void) {
    reset(true);
    bag_init(&a.bag);
    counter(ROOM_KINNOW_SKATE,5,2,north);
    a.rewards.money=1200;
    deck_quote(DECK_ORIGINAL,1200);cancel();
    deck_quote(DECK_ORIGINAL,1200);next_row();
    REQUIRE(market->decline);
    ok();
    REQUIRE(market->screen==MART_LIST && a.rewards.money==1200 && !g.owned_decks);
    REQUIRE(!bag_quantity(&a.bag,BAG_SKATEBOARD));
    // A quote is valid only for the selected finish and its actual
    // price at confirmation. Invalidate each one independently.
    deck_quote(DECK_ORIGINAL,1200);
    market->row[BAG_POCKETS]=DECK_TEAL;
    ok();
    REQUIRE(market->screen==MART_LIST && !bag_quantity(&a.bag,BAG_SKATEBOARD));
    deck_quote(DECK_TEAL,1800);
    market->credited=1200;
    ok();
    REQUIRE(market->screen==MART_LIST && !bag_quantity(&a.bag,BAG_SKATEBOARD));
    REQUIRE(!g.deck_style && !g.owned_decks && a.rewards.money==1200);
    frame((Controls){.up=1});
    a.rewards.money=1199;
    purchase_board(DECK_ORIGINAL,1200,REWARD_NO_FUNDS);
    a.rewards.money=3600;
    REQUIRE(bag_add(&a.bag,BAG_SEA_MAP,bag_space(&a.bag,BAG_SEA_MAP)));
    REQUIRE(!bag_space(&a.bag,BAG_SKATEBOARD));
    purchase_board(DECK_ORIGINAL,1200,REWARD_NO_SPACE);
    REQUIRE(bag_remove(&a.bag,BAG_SEA_MAP,1));
    purchase_board(DECK_ORIGINAL,1200,REWARD_TRADED);
    // Once the key item exists, new finishes need no additional slots.
    REQUIRE(!bag_space(&a.bag,BAG_SKATEBOARD));
    for(int style=DECK_TEAL;style<DECK_COUNT;style++) {
        next_row();
        purchase_board(style,600,REWARD_TRADED);
    }
    REQUIRE(!a.rewards.money && g.owned_decks==15 && g.deck_style==DECK_VIOLET);
    leave_shop();
    restore_room(ROOM_KINNOW_SKATE);
    REQUIRE(!a.rewards.money && g.owned_decks==15 && g.deck_style==DECK_VIOLET);
    REQUIRE(bag_quantity(&a.bag,BAG_SKATEBOARD)==1);
    counter(ROOM_KINNOW_SKATE,5,2,north);
    for(int style=0;style<DECK_COUNT;style++) {
        next_row();
        purchase_board(style,0,REWARD_TRADED);
    }
    leave_shop();
    // It is also possible to buy a complete custom board in one visit.
    reset(true);
    bag_init(&a.bag);
    counter(ROOM_KINNOW_SKATE,5,2,north);
    next_row();
    a.rewards.money=1799;
    purchase_board(DECK_TEAL,1800,REWARD_NO_FUNDS);
    a.rewards.money=1800;
    purchase_board(DECK_TEAL,1800,REWARD_TRADED);
    next_row();
    purchase_board(DECK_SUNSET,600,REWARD_NO_FUNDS);
    leave_shop();
    restore_room(ROOM_KINNOW_SKATE);
    REQUIRE(!a.rewards.money && g.deck_style==DECK_TEAL && g.owned_decks==1);
}

int main(void) {
    memset(cartridge,0xff,sizeof(cartridge));
    reset(true);
    coast(KINNOW);
    for(int i=1;i<=9;i++)near_spot(shore_find(KINNOW,LOCAL,i));
    for(int i=0;i<4;i++)city_room(ROOM_KINNOW_CENTER+i,3+i);
    merchandise(false);
    merchandise(true);
    skate_shop();
    adventure_free(&a);
    printf("Kinnow doors, returns, residents, displays, healing, PC, seats, 28 goods, five decks and room saves passed.\n");
    return 0;
}
