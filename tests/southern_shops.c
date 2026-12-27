// Run real shopkeepers, fixtures and offers through the same story reader,
// inventory, cursor and save paths as a controller. No external save file.
#define main island_task_checks
#include "island_tasks.c"
#undef main
#include "fixture_cart.h"

static const MenuInput buy={.ok=true},leave={.back=true};
static void shop_key(MenuInput k) {
    REQUIRE(a.mart.active && mart_update(&a,&g,(Controls){0},k,1.f/30));
    presses++;
}
static void settle(void) {
    int frames=0;
    while(s->wait>0) {
        REQUIRE(!a.mart.active && ++frames<24);
        key((MenuInput){0});
    }
}

static void purchase(int shop,int first,int count) {
    REQUIRE(a.mart.active && a.mart.shop==shop);
    if(shop!=SHOP_HERBS) {
        REQUIRE(a.mart.screen==MART_GREETING);
        shop_key(buy);
    }
    REQUIRE(a.mart.screen==MART_LIST && mart_count(&a)==count && mart_item(&a,0)==first);
    unsigned money=a.rewards.money;
    int before=Q(first);
    shop_key(buy);shop_key(buy);shop_key(buy);
    REQUIRE(g.sfx==SFX_TRANSACTION && Q(first)==before+1);
    REQUIRE(a.rewards.money==money-bag_item(first)->price);
    shop_key(buy);shop_key(leave);
    if(shop!=SHOP_HERBS)shop_key(leave);
    REQUIRE(a.mart.screen==MART_GOODBYE);
    shop_key(buy);
    REQUIRE(!a.mart.active && !s->line && !s->focus && g.dialog<0);
}

static void markets(void) {
    fresh();field_arrive(&g,MANDARIN);a.rewards.money=50000;
    talk(ROOM_MANDARIN_MART,1);purchase(SHOP_MANDARIN,BAG_POKE_BALL,11);
    talk(ROOM_MANDARIN_MART,2);purchase(SHOP_X,BAG_X_ATTACK,8);
    outdoor(SUNBURST,LOCAL,2);purchase(SHOP_ENERGY,BAG_PROTEIN,7);
    outdoor(SUNBURST,LOCAL,3);purchase(SHOP_STONES,BAG_FIRE_STONE,4);
    outdoor(SUNBURST,LOCAL,4);purchase(SHOP_SURVIVAL,BAG_LURE,6);
    outdoor(SUNBURST,LOCAL,5);purchase(SHOP_INCENSE,BAG_SEA_INCENSE,9);
    outdoor(SUNBURST,LOCAL,6);REQUIRE(!a.mart.active && strstr(s->text,"bitter"));
    finish();purchase(SHOP_HERBS,BAG_ENERGYPOWDER,8);
}

static void save_and_reload(void) {
    const SaveDevice device={read_at,write_at};
    memset(cartridge,255,sizeof(cartridge));
    SaveInfo info=save_probe(&device);
    unsigned money=a.rewards.money;
    REQUIRE(save_allowed(&a,&g));
    REQUIRE(save_store(&device,&info,&a,&g,-1)==SAVE_VALID);
    fresh();
    REQUIRE(save_resume(&device,&info,&a,&g,-1)==SAVE_VALID);
    REQUIRE(a.rewards.money==money);
}

static void furniture(void) {
    static const struct { int id,cost,receipt; } lots[]={
        {2,20000,ISLE_CurioShopGotRotomOvenText},
        {3,20000,ISLE_CurioShopGotRotomWasherText},
        {4,20000,ISLE_CurioShopGotRotomFrostText},
        {5,20000,ISLE_CurioShopGotRotomFanText},
        {6,20000,ISLE_CurioShopGotRotomMowText},
        {7,5000,ISLE_CurioShopGotTentacoolDollText},
        {9,8000,ISLE_CurioShopGotPikachuBedText}
    };
    fresh();field_arrive(&g,SUNBURST);g.crossing=false;
    talk(ROOM_CURIO_SHOP,1);EXPECT(CurioShopOwnerText);finish();
    talk(ROOM_CURIO_SHOP,2);back();EXPECT(CurioShopOwnerRefusedText);finish();
    a.rewards.money=19999;
    talk(ROOM_CURIO_SHOP,2);choose(0);EXPECT(CurioShopOwnerNotEnoughMoneyText);finish();
    REQUIRE(!a.islands.curio && a.rewards.money==19999);
    indoors(ROOM_CURIO_SHOP,1,true,2);
    EXPECT(CurioShopOwnerPikachuBedText);
    choose(1);EXPECT(CurioShopOwnerRefusedText);finish();
    unsigned money=113000;
    a.rewards.money=money;
    for(unsigned i=0;i<COUNT(lots);i++) {
        int id=lots[i].id;
        if(id==9)indoors(ROOM_CURIO_SHOP,2,true,2);
        else talk(ROOM_CURIO_SHOP,id);
        REQUIRE(!curio_purchased(&a,id) && s->offer==id);
        REQUIRE(id==9 || (s->props&(1u<<id)));
        choose(0);
        REQUIRE(s->talk_line==lots[i].receipt && a.rewards.money==money);
        answer_line();EXPECT(CursioShopSetItUpAtHome);
        answer_line();EXPECT(CurioShopOwnerThankYouText);REQUIRE(g.sfx==SFX_TRANSACTION);
        money-=lots[i].cost;
        REQUIRE(a.rewards.money==money && !curio_purchased(&a,id));
        answer_line();REQUIRE(s->wait>0 && !save_allowed(&a,&g));
        settle();
        REQUIRE(curio_purchased(&a,id) && !(s->props&(1u<<id)) && !s->line);
    }
    REQUIRE(!a.rewards.money && a.islands.curio==0x2fc && !curio_purchased(&a,8));
    save_and_reload();
    REQUIRE(a.islands.curio==0x2fc && s->room==ROOM_CURIO_SHOP);
    REQUIRE(s->props==(1u<<8));
    for(int i=2;i<=7;i++)REQUIRE(!room_target(ROOM_CURIO_SHOP,i,false,-1));
    // The furniture leaves a clean patch. Both original inspection
    // squares now have the same one-line response and no sale prompt.
    for(int tile=1;tile<=2;tile++) {
        indoors(ROOM_CURIO_SHOP,tile,true,2);
        EXPECT(CurioShopOwnerPikachuBedGoneText);
        REQUIRE(!s->ask && !s->offer && !a.rewards.money);
        finish();
    }
}

// A purchase must survive FlashRAM and remain usable in the downstairs
// scene. Walk up from the clear tile south of each appliance.
static void home_use(int i) {
    s->hero.x=home_appliances[i].x;
    s->hero.z=home_appliances[i].z+1;
    s->hero.dir=3.14159265f;
    REQUIRE(indoor_walkable(s->room,s->hero.x,s->hero.z));
    advance();
    REQUIRE(s->object==i+2 && s->ask==ASK_ISLAND && s->options==3);
}
static void home_rotom(void) {
    static const uint16_t moves[]={BD_OVERHEAT,BD_HYDRO_PUMP,BD_BLIZZARD,BD_AIR_SLASH,BD_LEAF_STORM};
    field_arrive(&g,VALENCIA);g.crossing=false;
    *s=(Story){.room=ROOM_HOME_1F,.downstairs=true};
    PartyMon partner;
    REQUIRE(party_generate(&partner,BD_ROTOM,27,4723) && party_add(&a.party,&partner));
    PartyMon *rotom=party_at(&a.party,1);
    home_use(0);back();REQUIRE(!s->line && party_species(rotom)==BD_ROTOM);
    home_use(0);choose(0);EXPECT(RotomFormChangeFailedText);finish();
    for(int i=0;i<5;i++) {
        home_use(i);choose(1);
        REQUIRE(strstr(s->text,bd_move(moves[i])->name));
        choose(0);EXPECT(RotomFormChangeSucceededText);
        REQUIRE(party_species(rotom)==BD_ROTOM_HEAT+i);
        BattleMon mon;party_read(rotom,&mon);
        int k=0;
        while(k<BD_MOVE_SLOTS && mon.move[k]!=moves[i])k++;
        REQUIRE(k<BD_MOVE_SLOTS && mon.pp[k]==bd_move(moves[i])->pp);
        finish();
    }
    home_use(4);choose(1);choose(0);finish();
    REQUIRE(party_species(rotom)==BD_ROTOM);
}

static void mystery(void) {
    static const uint16_t daily[]={
        BAG_CURSED_ARMOR,BAG_GALAR_CUFF,BAG_DRAGON_SCALE,BAG_KINGS_ROCK,
        BAG_HOLY_ARMOR,BAG_GALAR_WREATH,BAG_PRISM_SCALE
    };
    fresh();field_arrive(&g,SUNBURST);g.crossing=false;
    a.rewards.money=27000;
    for(unsigned i=0;i<COUNT(daily);i++) {
        g.clock.weekday=i;
        talk(ROOM_CURIO_SHOP,8);EXPECT(CurioShopOwnerEvoItemText);
        choose(0);EXPECT(ReceivedItemText);
        REQUIRE(Q(daily[i])==1 && strstr(s->text,bag_display_name(daily[i])));
        REQUIRE(a.rewards.money==27000-3000*(i+1) && !a.islands.curio);
        answer_line();EXPECT(CurioShopOwnerThankYouText);finish();
    }
    talk(ROOM_CURIO_SHOP,8);choose(0);finish();
    REQUIRE(Q(BAG_PRISM_SCALE)==2 && a.rewards.money==3000);
    fill(BAG_PRISM_SCALE);
    talk(ROOM_CURIO_SHOP,8);choose(0);EXPECT(CurioShopNoRoomText);finish();
    REQUIRE(a.rewards.money==3000 && bag_remove(&a.bag,BAG_PRISM_SCALE,1));
    talk(ROOM_CURIO_SHOP,8);choose(0);finish();
    REQUIRE(!a.rewards.money && !a.islands.curio);
}

static void open_bag(int collector) {
    talk(ROOM_ROUTE_55_MANIACS_HOUSE,collector);
    answer_line();
    REQUIRE(a.mart.active && a.mart.screen==MART_LIST && s->wait>0);
    REQUIRE(!save_allowed(&a,&g) && mart_collector(&a.mart));
}
static void show_item(int buyer,uint16_t item) {
    open_bag(buyer);
    REQUIRE(mart_item(&a,mart_row(&a.mart))==item);
    shop_key(buy);settle();
    REQUIRE(!a.mart.active && a.mart.selected==item);
}
static void appraisals(void) {
    // GetItemManiacPrice, engine/events/specials.asm. A shared item
    // can have a higher appraisal in the next collector's hands.
    static const struct {int buyer,item,value;} offers[]={
        {1,BAG_PEARL,2000},{1,BAG_BIG_PEARL,8000},{1,BAG_PEARL_STRING,16000},
        {1,BAG_STARDUST,3000},{1,BAG_STAR_PIECE,12000},{1,BAG_NUGGET,10000},
        {1,BAG_BIG_NUGGET,20000},{1,BAG_RARE_BONE,7500},{1,BAG_COMET_SHARD,20000},
        {1,BAG_HUGE_CRYSTAL,25000},{1,BAG_LARGE_JADE,14000},{1,BAG_BIG_EMERALD,15000},
        {1,BAG_GIANT_RUBY,16000},{1,BAG_BIG_SAPPHIRE,16000},{1,BAG_BIG_AMETHYST,15000},
        {1,BAG_HUGE_TOPAZ,15000},{1,BAG_LARGE_GARNET,14000},{1,BAG_GIANT_ONYX,14000},
        {1,BAG_HUGE_DIAMOND,30000},
        {2,BAG_RARE_BONE,12000},{2,BAG_ANCIENT_VASE,20000},{2,BAG_ANCIENT_CUP,18000},
        {2,BAG_ANCIENT_JAR,16000},{2,BAG_BLUE_SHARD,5000},{2,BAG_GREEN_SHARD,5000},
        {2,BAG_RED_SHARD,5000},{2,BAG_YELLOW_SHARD,5000},{2,BAG_CLAY_SHARD,6000},
        {2,BAG_STARDUST,5000},{2,BAG_STAR_PIECE,15000},{2,BAG_COMET_SHARD,20000},
        {3,BAG_TINYMUSHROOM,500},{3,BAG_BIG_MUSHROOM,2500},{3,BAG_BALMMUSHROOM,8000},
        {3,BAG_CANDYTRUFFLE,12000},{3,BAG_HONEY,800},{3,BAG_SWEET_HONEY,7500},
        {3,BAG_TINY_BAMBOO,1000},{3,BAG_BIG_BAMBOO,3000},
        {3,BAG_SILVER_LEAF,1000},{3,BAG_GOLD_LEAF,5000}
    };
    fresh();field_arrive(&g,ROUTE55);g.crossing=false;
    unsigned money=a.rewards.money;
    for(unsigned i=0;i<COUNT(offers);i++) {
        int item=offers[i].item;
        char price[16];snprintf(price,sizeof(price),"%d",offers[i].value);
        bag_init(&a.bag);REQUIRE(bag_add(&a.bag,item,2));
        show_item(offers[i].buyer,item);
        REQUIRE(s->offer==offers[i].value && strstr(s->text,price));
        REQUIRE(a.rewards.money==money && Q(item)==2);
        choose(0);money+=offers[i].value;
        REQUIRE(a.rewards.money==money && Q(item)==1 && g.sfx==SFX_TRANSACTION);
        finish();
    }
    bag_init(&a.bag);
    open_bag(2);shop_key(leave);settle();EXPECT(Route55RuinManiacNoItemText);finish();
    REQUIRE(bag_add(&a.bag,BAG_POTION,1));
    show_item(3,BAG_POTION);EXPECT(Route55GourmetManiacWrongItemText);finish();
    REQUIRE(Q(BAG_POTION)==1 && bag_add(&a.bag,BAG_PEARL,102));
    show_item(1,BAG_PEARL);back();EXPECT(Route55GemManiacNoItemText);finish();
    REQUIRE(a.rewards.money==money && Q(BAG_PEARL)==102);
    open_bag(1);shop_key((MenuInput){.x=1});shop_key((MenuInput){.x=-1});
    shop_key((MenuInput){.y=1});shop_key(buy);settle();choose(0);finish();
    REQUIRE(bag_stack(&a.bag,BAG_VALUABLES,0)==99 && bag_stack(&a.bag,BAG_VALUABLES,1)==2);
    REQUIRE(a.rewards.money==money+2000);
    show_item(1,BAG_PEARL);
    REQUIRE(bag_remove(&a.bag,BAG_PEARL,101) && bag_add(&a.bag,BAG_STARDUST,1));
    choose(0);EXPECT(Route55GemManiacWrongItemText);finish();
    REQUIRE(a.rewards.money==money+2000 && Q(BAG_STARDUST)==1);
    a.rewards.money=REWARD_MAX_MONEY-1;
    show_item(2,BAG_STARDUST);choose(0);
    REQUIRE(s->ask==ASK_YES && s->choice==1 && strstr(s->text,"$1 "));
    advance();EXPECT(Route55RuinManiacNoItemText);finish();
    REQUIRE(a.rewards.money==REWARD_MAX_MONEY-1 && Q(BAG_STARDUST)==1);
    show_item(2,BAG_STARDUST);choose(0);
    REQUIRE(s->ask==ASK_YES && s->choice==1);
    key((MenuInput){.y=-1});advance();finish();
    REQUIRE(a.rewards.money==REWARD_MAX_MONEY && !Q(BAG_STARDUST));
}

static void dig(void) {
    fresh();field_arrive(&g,ROUTE55);g.crossing=false;
    fill(BAG_TM_DIG);
    for(int i=0;i<2;i++) {
        talk(ROOM_ROUTE_55_MANIACS_HOUSE,4);EXPECT(Route55ManiacHouseOwnerText);
        answer_line();REQUIRE(s->wait>0);settle();EXPECT(Route55ManiacHouseOwnerText2);
        answer_line();
        if(!i) {
            REQUIRE(!(a.islands.east&EAST_DIG) && Q(BAG_TM_DIG)==BAG_STACK_MAX);
            REQUIRE(bag_remove(&a.bag,BAG_TM_DIG,BAG_STACK_MAX));
        } else {
            EXPECT(ReceivedItemText);
            REQUIRE((a.islands.east&EAST_DIG) && g.sfx==SFX_GET_TM && Q(BAG_TM_DIG)==1);
        }
        finish();
    }
    save_and_reload();
    REQUIRE(a.islands.east&EAST_DIG);
    talk(ROOM_ROUTE_55_MANIACS_HOUSE,4);answer_line();
    REQUIRE(!s->line && !s->wait && Q(BAG_TM_DIG)==1);
}
int main(void) {
    markets();furniture();home_rotom();mystery();appraisals();dig();
    printf("Southern shops: %u conversations, %u inputs, 41 appraisals, 7 daily prizes and 7 furnishings\n",
           encounters,presses);
    adventure_free(&a);
    return 0;
}
