/* SunburstIsland, CurioShop and Route55ManiacsHouse. Object numbers in
 * this file are the source map IDs, even after a display has been sold. */
enum StallAction {
    STALL_HERBS=400, STALL_CURIO, STALL_SHIP, STALL_PAID,
    STALL_PICK, STALL_QUOTE, STALL_SELL, STALL_PAUSE, STALL_DIG, STALL_TM, STALL_SEND, STALL_LIMIT
};

typedef struct {
    IslandLine pitch,received;
    uint16_t price;
} Curio;
static const Curio curios[]={
    [2]={ISLE_CurioShopOwnerRotomOvenText,ISLE_CurioShopGotRotomOvenText,20000},
    [3]={ISLE_CurioShopOwnerRotomWashText,ISLE_CurioShopGotRotomWasherText,20000},
    [4]={ISLE_CurioShopOwnerRotomFrostText,ISLE_CurioShopGotRotomFrostText,20000},
    [5]={ISLE_CurioShopOwnerRotomFanText,ISLE_CurioShopGotRotomFanText,20000},
    [6]={ISLE_CurioShopOwnerRotomMowText,ISLE_CurioShopGotRotomMowText,20000},
    [7]={ISLE_CurioShopOwnerTentacoolDollText,ISLE_CurioShopGotTentacoolDollText,5000},
    [8]={ISLE_CurioShopOwnerEvoItemText,ISLE_NONE,3000},
    [9]={ISLE_CurioShopOwnerPikachuBedText,ISLE_CurioShopGotPikachuBedText,8000}
};

typedef struct {
    IslandLine hello,offer,thanks,wrong,bye;
} Collector;
static const Collector collectors[]={
    {ISLE_Route55GemManiacGreetingText,ISLE_Route55GemManiacOfferText,
     ISLE_Route55GemManiacThankYouText,ISLE_Route55GemManiacWrongItemText,
     ISLE_Route55GemManiacNoItemText},
    {ISLE_Route55RuinManiacGreetingText,ISLE_Route55RuinManiacOfferText,
     ISLE_Route55RuinManiacThankYouText,ISLE_Route55RuinManiacWrongItemText,
     ISLE_Route55RuinManiacNoItemText},
    {ISLE_Route55GourmetManiacGreetingText,ISLE_Route55GourmetManiacOfferText,
     ISLE_Route55GourmetManiacThankYouText,ISLE_Route55GourmetManiacWrongItemText,
     ISLE_Route55GourmetManiacNoItemText}
};

static bool stall_job(Adventure *a,Game *g,int area,int room,int obj,bool bg) {
    if(!bg && (room==ROOM_MANDARIN_MART || room==ROOM_NAVEL_MART) && (obj==1 || obj==2)) {
        if(obj==1)mart_open(a,g,room);
        else mart_open_x(a,g);
        return true;
    }
    if(!bg && room==ROOM_OUTSIDE && area==SUNBURST && obj>=2 && obj<=6) {
        // MARTTYPE_BITTER goes straight from the introduction to BuyMenu.
        if(obj==6) {
            // Look along the aisle. A full side view of the herbalist
            // puts Orange and the vendor behind the canopy's front post.
            float offset=fminf(.68f,4.f/fmaxf(g->distance,1.f));
            float turn=(cosf(g->yaw)<0?3.14159265f-offset:offset)-g->yaw;
            g->talk_turn=atan2f(sinf(turn),cosf(turn));
            caption(a,"Herbalist",
                "Hello, dear. I sell inexpensive herbal medicine.\n\n"
                "They're good, but a trifle bitter. Your Pokémon may not like them.\n\n"
                "Hehehehe...",STALL_HERBS,false);
        } else mart_stall(a,g,obj);
        return true;
    }
    if(room==ROOM_CURIO_SHOP) {
        if(bg && (obj==1 || obj==2))obj=9; // both halves of the bed
        else if(bg || obj<2 || obj>8)return false; // owner uses default greeting
        if(curio_purchased(a,obj)) {
            if(obj==9)tell(a,ISLE_CurioShopOwnerPikachuBedGoneText,END_ISLE);
            else caption(a,NULL,"The display is empty.",END_ISLE,false);
        } else {
            a->story.host.dir=(obj==2 || obj==6 || obj==8)?LEFT:RIGHT;
            a->story.offer=obj;
            ask(a,curios[obj].pitch,STALL_CURIO);
        }
        return true;
    }
    if(!bg && room==ROOM_ROUTE_55_MANIACS_HOUSE && obj>=1 && obj<=4) {
        if(obj==4)tell(a,ISLE_Route55ManiacHouseOwnerText,
                       (a->islands.east&EAST_DIG)?END_ISLE:STALL_PAUSE);
        else tell(a,collectors[obj-1].hello,STALL_PICK);
        return true;
    }
    return false;
}

static void buy_curio(Adventure *a,Game *g,bool yes) {
    Story *s=&a->story;
    int id=s->offer;
    if(s->room!=ROOM_CURIO_SHOP || id<2 || id>9 || curio_purchased(a,id))return;
    const Curio *item=&curios[id];
    if(!yes) {tell(a,ISLE_CurioShopOwnerRefusedText,END_ISLE);return;}
    if(a->rewards.money<item->price) {
        tell(a,ISLE_CurioShopOwnerNotEnoughMoneyText,END_ISLE);
        return;
    }
    // The mystery ball is a repeatable shop. The weekday is read at the
    // point of sale and a failed insertion must never debit the wallet.
    if(id==8) {
        static const uint16_t daily[]={
            BAG_CURSED_ARMOR,BAG_GALAR_CUFF,BAG_DRAGON_SCALE,BAG_KINGS_ROCK,
            BAG_HOLY_ARMOR,BAG_GALAR_WREATH,BAG_PRISM_SCALE
        };
        uint16_t gift=daily[(unsigned)g->clock.weekday%7];
        if(!bag_add(&a->bag,gift,1)) {
            tell(a,ISLE_CurioShopNoRoomText,END_ISLE);
            return;
        }
        a->rewards.money-=item->price;
        gift_text(a,g,gift,STALL_PAID);
    } else {
        // Keep the original display in sight through the shipping notice.
        g->sfx=SFX_ITEM;
        tell(a,item->received,STALL_SHIP);
    }
}

static void collector_trade(Adventure *a,Game *g,int action,bool yes) {
    Story *s=&a->story;
    Mart *m=&a->mart;
    int obj=s->object;
    if(s->room!=ROOM_ROUTE_55_MANIACS_HOUSE || obj<1 || obj>3)return;
    const Collector *person=&collectors[obj-1];
    if(action==STALL_PICK) {
        // Reuse the live, paged Bag picker. While it owns input, the
        // story is suspended. Resume one tick after A or B closes it.
        mart_appraise(a,g,obj);
        s->line=LINE_COUNT;s->script=STALL_QUOTE;s->wait=1.f/60;
        return;
    }
    if(!yes || !m->selected) {tell(a,person->bye,END_ISLE);return;}
    unsigned price=mart_bid(m,m->selected);
    if(!price || m->shop!=SHOP_GEM+obj-1 ||
       m->selected!=mart_item(a,mart_row(m))) {
        tell(a,person->wrong,END_ISLE);
    } else if(action==STALL_QUOTE) {
        char amount[12];
        snprintf(amount,sizeof(amount),"%u",price);
        s->offer=price;
        passage(a,person->offer,amount,STALL_SELL,true);
    } else if(action==STALL_SELL && price==s->offer && price>REWARD_MAX_MONEY-a->rewards.money) {
        char warning[96];
        snprintf(warning,sizeof(warning),"Only $%u fits in your wallet. Sell anyway?",
                 (unsigned)(REWARD_MAX_MONEY-a->rewards.money));
        caption(a,NULL,warning,STALL_LIMIT,true);
        s->choice=1;
    } else if(price==s->offer && bag_remove_stack(&a->bag,m->pocket,mart_row(m),1)) {
        // Give_hMoneyTemp saturates at the same cap as a normal sale.
        unsigned space=REWARD_MAX_MONEY-a->rewards.money;
        a->rewards.money+=price<space?price:space;
        g->sfx=SFX_TRANSACTION;
        tell(a,person->thanks,END_ISLE);
    } else tell(a,person->wrong,END_ISLE);
}

static bool stall_answer(Adventure *a,Game *g,int action,int choice) {
    Story *s=&a->story;
    switch(action) {
    case STALL_HERBS:mart_stall(a,g,6);break;
    case STALL_CURIO:buy_curio(a,g,choice==0);break;
    case STALL_SHIP:tell(a,ISLE_CursioShopSetItUpAtHome,STALL_PAID);break;
    case STALL_PAID: {
        int id=s->offer;
        if(s->room!=ROOM_CURIO_SHOP || id<2 || id>9 || curio_purchased(a,id))break;
        if(id!=8)a->rewards.money-=curios[id].price;
        g->sfx=SFX_TRANSACTION;
        tell(a,ISLE_CurioShopOwnerThankYouText,id==8?END_ISLE:STALL_SEND);
        break;
    }
    // Fade over the removal just like CurioShop.asm. Input and saving
    // stay locked until both ownership and the floor display agree.
    case STALL_SEND:
        s->line=LINE_COUNT;s->script=CURIO_FADE_OUT;s->wait=CURIO_FADE_SECONDS;
        break;
    case CURIO_FADE_OUT:
        a->islands.curio|=1u<<s->offer;
        s->props&=~(1u<<s->offer);
        s->line=LINE_COUNT;s->script=CURIO_FADE_IN;s->wait=CURIO_FADE_SECONDS;
        break;
    case CURIO_FADE_IN:break;
    case STALL_PICK:case STALL_QUOTE:case STALL_SELL:case STALL_LIMIT:
        collector_trade(a,g,action,choice==0);
        break;
    case STALL_PAUSE:
        a->story.line=LINE_COUNT;a->story.script=STALL_DIG;a->story.wait=15.f/60;
        break;
    case STALL_DIG:tell(a,ISLE_Route55ManiacHouseOwnerText2,STALL_TM);break;
    case STALL_TM:
        if(a->islands.east&EAST_DIG)break;
        if(!bag_add(&a->bag,BAG_TM_DIG,1)) {
            caption(a,NULL,"There's no room in that pocket.",END_ISLE,false);
            break;
        }
        a->islands.east|=EAST_DIG;
        g->sfx=SFX_GET_TM;
        passage(a,ISLE_ReceivedItemText,bag_display_name(BAG_TM_DIG),END_ISLE,false);
        break;
    default:return false;
    }
    return true;
}
