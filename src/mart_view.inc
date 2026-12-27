// Same 320x240 text, cursors, item pages and pocket marks as the Bag.
static void dialogue_panel(const char *speaker,const char *line,const char *extra);

static const char *merchant(int shop) {
    switch(shop) {
    case SHOP_SKATE:return "Board Shop";
    case SHOP_MAIL:return "Mail Clerk";
    case SHOP_ENERGY:return "Energy Guru";
    case SHOP_STONES:return "Stone Merchant";
    case SHOP_SURVIVAL:return "Survival Shop";
    case SHOP_INCENSE:return "Incense Seller";
    case SHOP_HERBS:return "Herbalist";
    case SHOP_GEM:return "Gem Maniac";
    case SHOP_RUIN:return "Ruin Maniac";
    case SHOP_GOURMET:return "Gourmet";
    default:return "Clerk";
    }
}

// PlaceMoneyTopRight during an offer and the corresponding receipt.
static void mart_overlay(const Adventure *a,surface_t *surface) {
    const Story *s=&a->story;
    if(a->mode!=PLAY_ROOM || s->line!=LINE_COUNT)return;
    if(s->room==ROOM_CURIO_SHOP && (s->script==CURIO_FADE_OUT || s->script==CURIO_FADE_IN)) {
        float t=s->wait/CURIO_FADE_SECONDS;
        wash(surface,255,253,245,(int)(255*smooth_unit(s->script==CURIO_FADE_OUT?1-t:t)));
        return;
    }
    if(!s->talk_line && !s->ask)return;
    bool curio=s->room==ROOM_CURIO_SHOP && s->offer>=2 && s->offer<=9;
    bool quote=s->room==ROOM_ROUTE_55_MANIACS_HOUSE && s->object<=3 && s->offer;
    if(!curio && !quote)return;
    char money[16];
    snprintf(money,sizeof(money),"$%u",(unsigned)a->rewards.money);
    round_rect(210,12,98,26,DEEP);
    ui_right(300,19,money,DEEP,PAGE,true);
}

static void mart_header(const Adventure *a) {
    const Mart *m=&a->mart;
    char money[28];
    snprintf(money,sizeof(money),"$%u",(unsigned)a->rewards.money);
    bool sale=m->command==MART_SELL;
    const char *title=mart_collector(m)?merchant(m->shop):
                      m->shop==SHOP_SKATE?"Kinnow Skate":
                      m->shop==SHOP_MAIL?(sale?"Mail Store   /   Sell":"Mail Store   /   Buy"):
                      m->shop>=SHOP_ENERGY?(sale?"Sunburst Bazaar   /   Sell":"Sunburst Bazaar   /   Buy"):
                      sale?"Poké Mart   /   Sell":"Poké Mart   /   Buy";
    menu_frame(title,"",a->female);
    uint16_t trim=a->female?TANGERINE:VIOLET;
    // Little striped shopfront in place of the standard Bag symbol.
    fill(9,7,21,20,trim);
    fill(13,14,13,9,PAGE);
    fill(15,17,5,4,trim);
    fill(21,17,3,6,trim);
    for (int i=0;i<5;i++) {
        uint16_t c=i&1?GILT:PAGE;
        fill(12+i*3,10,3,4,c);
        fill(12+i*3,14,3,1,i&1?trim:PALE);
    }
    ui_right(305,12,money,trim,PAGE,true);
    fill(14,35,3,12,GILT);
    if (sale && m->screen==MART_LIST) {
        int k=m->pocket;
        ui_left(22,36,k==BAG_BALLS?"Poké Balls":bag_pocket_name(k),DEEP,PAGE,true);
        ui_button(106,35,'L',DEEP,PALE);
        ui_button(297,35,'R',DEEP,PALE);
        for (int i=0;i<BAG_POCKETS;i++) {
            int x=120+21*i;
            bag_pocket_icon_color(i,fb,x,33,2,i==k?GILT:bag_count(&a->bag,i)?PALE:RGB(0x667a95));
            if (i==k) fill(x,51,16,2,GILT);
            else if (bag_count(&a->bag,i)) fill(x+14,33,2,2,MINT);
        }
    } else {
        const char *desk=merchant(m->shop);
        switch(m->shop) {
        case SHOP_TANGELO:desk="Tangelo Island";break;
        case SHOP_MIKAN:desk="Mikan Island";break;
        case SHOP_MANDARIN:desk="Mandarin North";break;
        case SHOP_KINNOW:case SHOP_MAIL:desk="Kinnow Island";break;
        case SHOP_SKATE:
            desk=m->screen==MART_LIST?"Choose a deck":
                 m->screen==MART_CONFIRM?"Confirm your choice":"Board Shop";
            break;
        case SHOP_NAVEL:desk="Navel Island";break;
        case SHOP_X:desk=a->story.room==ROOM_NAVEL_MART?"Navel Island   /   X Items":
                         a->story.room==ROOM_MANDARIN_MART?
            "Mandarin North   /   X Items":"Mikan Island   /   X Items";break;
        case SHOP_FRUIT:case SHOP_PINKAN:desk="Tangelo   /   Berries";break;
        }
        ui_left(22,36,desk,DEEP,PAGE,true);
        if (m->screen==MART_LIST) {
            snprintf(money,sizeof(money),"%d / %d",mart_row(m)+1,mart_count(a));
            ui_right(305,37,money,DEEP,PALE,false);
        }
    }
}

static void mart_list_view(const Adventure *a) {
    const Mart *m=&a->mart;
    bool sale=m->command==MART_SELL;
    char line[72];
    int n=mart_count(a),sel=mart_row(m);
    int top=sel-2;
    if (top>n-MART_ROWS) top=n-MART_ROWS;
    if (top<0) top=0;
    fill(193,53,127,160,SKY_INK);
    menu_footer(a->female,sale?"L / R   Pockets":"",n?"Select":"",true);
    if (!n) {
        ui_center(96,125,"No items",SEA,PALE,true);
        ui_paragraph(204,112,103,4,"This pocket is empty.",SKY_INK,PALE,true);
        return;
    }
    if (n>MART_ROWS) {
        int h=148*MART_ROWS/n;
        if (h<7) h=7;
        fill(189,59,2,148,RGB(0x526889));
        fill(189,59+(148-h)*top/(n-MART_ROWS),2,h,PAGE);
    }
    for (int i=top;i<n && i<top+MART_ROWS;i++) {
        int y=55+26*(i-top);
        uint16_t id=mart_item(a,i);
        const BagItem *it=bag_item(id);
        uint16_t bg=i==sel?GILT:SEA,fg=i==sel?TYPE:PAGE;
        if (i==sel) {
            round_rect(13,y,172,25,bg);
            choice_cursor(7,y+12);
        }
        if (it) bag_icon(id,fb,17,y,1);
        const char *name=it?bag_display_name(id):"Unknown";
        if (sale) snprintf(line,sizeof(line),"x%d",bag_stack(&a->bag,m->pocket,i));
        else snprintf(line,sizeof(line),"$%u",it?(unsigned)it->price:0);
        int room=179-43-4-text_width(line,false);
        bool large=text_width(name,true)<=room;
        bool stacked=!large && text_width(name,false)>room;
        ui_left(43,y+(stacked?1:7),name,bg,fg,large);
        ui_right(179,y+(stacked?13:8),line,bg,i==sel?TYPE:PALE,false);
    }

    uint16_t id=mart_item(a,sel);
    const BagItem *it=bag_item(id);
    if (!it) return;
    bag_icon(id,fb,200,56,2);
    ui_left(253,58,"In Bag",SKY_INK,PALE,false);
    snprintf(line,sizeof(line),"%d",bag_quantity(&a->bag,id));
    ui_left(253,70,line,SKY_INK,PAGE,true);
    ui_left(253,85,sale?"Offer":"Price",SKY_INK,PALE,false);
    unsigned offer=mart_collector(m)?mart_bid(m,id):sale?it->price/2:it->price;
    if (sale && (!it->can_hold || !offer)) strcpy(line,"--");
    else snprintf(line,sizeof(line),"$%u",offer);
    ui_left(253,97,line,SKY_INK,GILT,text_width(line,true)<=58);
    fill(203,113,104,1,RGB(0x617596));
    // Paginate with the actual glyph advances, even for long TM names
    // and English item notes. Only the selected note is read from ROM.
    const char *desc=bag_description(id),*rest=desc;
    unsigned pages=0;
    do {
        for (int i=0;i<5 && *rest;i++) rest=text_wrap(rest,line,sizeof(line),107,false);
        pages++;
    } while (*rest);
    unsigned page=m->page%pages;
    for (unsigned i=0;i<page*5;i++) desc=text_wrap(desc,line,sizeof(line),107,false);
    ui_paragraph(203,121,107,5,desc,SKY_INK,PAGE,false);
    if (pages>1) {
        snprintf(line,sizeof(line),"C >   %u / %u",page+1,pages);
        ui_right(305,196,line,SKY_INK,GILT,false);
    }
}

static void mart_offer(const Adventure *a) {
    const Mart *m=&a->mart;
    bool sale=m->command==MART_SELL;
    bool confirm=m->screen==MART_CONFIRM;
    bool result=m->screen==MART_RECEIPT;
    bool paid=result && (m->result==REWARD_TRADED || m->result==REWARD_BONUS_FULL);
    char line[72];
    uint16_t id=m->selected;
    unsigned total=mart_cost(m);
    unsigned credit=mart_credit(a);
    bool clipped=sale && credit<total && (!result || paid);
    unsigned money=a->rewards.money;
    bool shortfall=!sale && !paid && total>money;
    bool full=!sale && !result && (int)m->quantity>bag_space(&a->bag,id);
    unsigned bonus=sale || result || shortfall || full?0:rewards_premier_bonus(id,m->quantity);
    const char *name=bag_item(id)?bag_display_name(id):"Unknown";
    round_rect(19,65,282,78,DEEP);
    round_rect(19,63,282,78,PAGE);
    bag_icon(id,fb,31,78,2);
    ui_left(89,75,name,PAGE,TYPE,text_width(name,true)<=197);
    fill(89,93,198,1,RGB(0xced6e0));
    ui_left(89,104,"Quantity",PAGE,SKY_INK,false);
    snprintf(line,sizeof(line),"%u",(unsigned)m->quantity);
    uint16_t bg=m->screen==MART_QUANTITY?GILT:PAGE;
    round_rect(139,99,36,20,bg);
    ui_center(157,104,line,bg,TYPE,true);
    if (m->result!=REWARD_INVALID || !result) {
        ui_left(190,104,clipped?"Offer":"Total",PAGE,SKY_INK,false);
        snprintf(line,sizeof(line),"$%u",total);
        ui_right(286,104,line,PAGE,shortfall || clipped?TANGERINE:TYPE,text_width(line,true)<=68);
    }
    if (bonus) {
        bool fits=bag_space_after(&a->bag,id,m->quantity,BAG_PREMIER_BALL)>=(int)bonus;
        if (fits) snprintf(line,sizeof(line),"Bonus   +%u Premier Ball%s",bonus,bonus>1?"s":"");
        else strcpy(line,"No room for the Premier Ball bonus");
        ui_left(89,123,line,PAGE,fits?SKY_INK:TANGERINE,false);
    }
    if (result) {
        const char *response=m->result==REWARD_NO_FUNDS?"You don't have enough money.":
            m->result==REWARD_NO_SPACE?"You can't carry any more items.":
            !paid?"Sorry, I can't buy that from you.":
            sale?"Thank you!":"Here you are. Thank you!";
        if(m->shop==SHOP_HERBS)response=paid?"Thank you, dear. Hehehehe...":
            m->result==REWARD_NO_FUNDS?"Hehehe... You don't have the money.":
            "Oh? Your Bag is full, dear.";
        ui_center(160,160,response,SEA,PAGE,true);
        if (paid) {
            if (m->result==REWARD_BONUS_FULL) strcpy(line,"No room for the Premier Ball bonus.");
            else if (m->bonus) snprintf(line,sizeof(line),"Bonus!  %u Premier Ball%s",
                                       (unsigned)m->bonus,m->bonus>1?"s":"");
            else if (sale) snprintf(line,sizeof(line),"You received $%u.",credit);
            else snprintf(line,sizeof(line),"In Bag   %d",bag_quantity(&a->bag,id));
            ui_center(160,182,line,SEA,MINT,false);
        }
    } else if (confirm) {
        const char *question=clipped?"Sell anyway?":sale?"Is that price OK?":"Buy this many?";
        ui_left(28,158,question,SEA,clipped || full || shortfall?GILT:PAGE,true);
        if (clipped) snprintf(line,sizeof(line),"You will receive $%u.",credit);
        else if (shortfall) snprintf(line,sizeof(line),"Short by $%u",total-money);
        else if (full) snprintf(line,sizeof(line),"Bag full. Space for %d.",bag_space(&a->bag,id));
        else snprintf(line,sizeof(line),"Wallet after   $%u",sale?money+credit:money-total);
        ui_left(28,180,line,SEA,clipped || shortfall || full?GILT:MINT,false);
        const char *const yesno[]={"Yes","No"};
        command_list(219,155,77,yesno,2,m->decline);
    } else {
        ui_center(160,152,"How many?",SEA,PAGE,true);
        round_rect(20,175,280,28,DEEP);
        snprintf(line,sizeof(line),"In Bag   %d",bag_quantity(&a->bag,id));
        ui_left(30,184,line,DEEP,PALE,false);
        if (clipped) snprintf(line,sizeof(line),"Wallet limit! Only $%u",credit);
        else if (shortfall) snprintf(line,sizeof(line),"Short by $%u",total-money);
        else if (full) strcpy(line,"Bag full");
        else snprintf(line,sizeof(line),"Wallet after   $%u",sale?money+credit:money-total);
        ui_right(290,184,line,DEEP,clipped || shortfall || full?GILT:MINT,false);
    }
    menu_footer(a->female,result || confirm?"":"Up / Down  1    L / R  10    Z  Max",
                result?"OK":confirm?"Confirm":"Next",!result);
}

// Reuse the preview on the quote so the Yes/No panel never covers
// the design being fitted. All deck coordinates are relative to its centre.
static void deck_preview(int cx,int cy,uint16_t dye) {
    round_rect(cx-47,cy-12,94,31,DEEP);
    round_rect(cx-47,cy-15,94,31,dye);
    round_rect(cx-38,cy-9,76,19,TYPE);
    for(int side=-1;side<=1;side+=2) {
        int x=cx+side*27-2;
        fill(x,cy-15,5,31,PALE);
        round_rect(x-3,cy-21,11,9,PAGE);
        round_rect(x-3,cy+13,11,9,PAGE);
    }
    for(int i=0;i<12;i++)fill(cx-9+i,cy-i/2-1,18,8,dye);
}
static void deck_view(const Adventure *a,const Game *g) {
    static const char *const style[DECK_COUNT]={"Original","Teal","Sunset","Lemon","Violet"};
    const uint16_t tint[]={RGB(0xff7427),RGB(0x13c1c4),RGB(0xed5b62),RGB(0xfdd323),RGB(0x9166ee)};
    const Mart *m=&a->mart;
    int pick=mart_row(m);
    char price[24];
    bool board=bag_quantity(&a->bag,BAG_SKATEBOARD)>0;
    int cost=deck_price(a,g,pick);
    mart_header(a);
    if(m->screen!=MART_LIST) {
        bool offer=m->screen==MART_CONFIRM;
        int cx=offer?103:160;
        ui_center(cx,66,style[pick],SEA,PAGE,true);
        deck_preview(cx,112,tint[pick]);
        if(offer) {
            char quote[80];
            if(cost)snprintf(quote,sizeof(quote),"%s %s for $%d?",style[pick],
                             board?"deck":"skateboard",cost);
            else snprintf(quote,sizeof(quote),"Fit the %s deck for free?",style[pick]);
            const char *const choices[]={"Yes","No"};
            command_list(200,83,86,choices,2,m->decline);
            dialogue_panel("Board Shop",quote,NULL);
        } else {
            const char *msg=m->result==REWARD_NO_FUNDS?"You're a little short.":
                m->result==REWARD_NO_SPACE?"Make room in your Key Items first.":
                "All set! Take it for a spin.";
            dialogue_panel("Board Shop",msg,NULL);
        }
        return;
    }
    fill(193,53,127,160,SKY_INK);
    for(int i=0;i<DECK_COUNT;i++) {
        int y=62+29*i;
        uint16_t bg=i==pick?GILT:SEA;
        if(i==pick) {
            round_rect(12,y-4,174,25,bg);
            choice_cursor(7,y+8);
        }
        round_rect(20,y+3,21,9,TYPE);
        round_rect(21,y+3,19,7,tint[i]);
        fill(24,y+10,3,2,PALE);
        fill(34,y+10,3,2,PALE);
        ui_left(48,y+2,style[i],bg,i==pick?TYPE:PAGE,true);
        unsigned due=deck_price(a,g,i);
        if(due)snprintf(price,sizeof(price),"$%u",due);
        ui_right(179,y+3,due?price:i==g->deck_style?"On":"Owned",bg,i==pick?DEEP:PALE,false);
    }
    ui_center(256,62,board?"Deck fitting":"Complete board",SKY_INK,PAGE,true);
    deck_preview(256,112,tint[pick]);
    ui_paragraph(205,147,106,4,board?
        "Keep every deck. Switch them here for free.":
        "Includes trucks, wheels and your chosen deck.",SKY_INK,PALE,true);
    menu_footer(a->female,"",cost?"Buy":"Fit",true);
}

static void mart_view(const Adventure *a,const Game *g) {
    const Mart *m=&a->mart;
    if (!m->active) return;
    if (m->screen==MART_GOODBYE) {
        dialogue_panel(merchant(m->shop),m->shop==SHOP_HERBS?
                       "Come again, dear. Hehehehe...":"Please come again!",NULL);
    } else if (m->shop==SHOP_SKATE) {
        deck_view(a,g);
    } else if (m->screen==MART_GREETING) {
        const char *const menu[]={"Buy","Sell","Quit"};
        command_list(207,98,86,menu,3,m->command);
        dialogue_panel(merchant(m->shop),m->returning?"Can I do anything else for you?":"Welcome! How may I help you?",NULL);
    } else {
        mart_header(a);
        if (m->screen==MART_LIST) mart_list_view(a);
        else mart_offer(a);
    }
}
