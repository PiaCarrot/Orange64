// Same 320x240 text, cursors, item pages and pocket marks as the Bag.
static void dialogue_panel(const char *speaker,const char *line,const char *extra);

static void mart_header(const Adventure *a) {
    const Mart *m=&a->mart;
    char money[28];
    snprintf(money,sizeof(money),"%u",(unsigned)a->rewards.money);
    bool sale=m->command==MART_SELL;
    menu_frame(sale?"Poké Mart   /   Sell":"Poké Mart   /   Buy","",a->female);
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
    bag_icon(BAG_AMULET_COIN,fb,278-text_width(money,true),6,1);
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
        const char *const desk[]={"Tangelo Island","Mikan Island","Mikan Island   /   X Items","Tangelo   /   Berries","Tangelo   /   Berries"};
        ui_left(22,36,desk[m->shop],DEEP,PAGE,true);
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
        ui_left(43,y+7,name,bg,fg,text_width(name,true)<=109);
        if (sale) snprintf(line,sizeof(line),"x%d",bag_stack(&a->bag,m->pocket,i));
        else snprintf(line,sizeof(line),"%u",it?(unsigned)it->price:0);
        ui_right(179,y+8,line,bg,i==sel?TYPE:PALE,false);
    }

    uint16_t id=mart_item(a,sel);
    const BagItem *it=bag_item(id);
    if (!it) return;
    bag_icon(id,fb,200,56,2);
    ui_left(253,58,"In Bag",SKY_INK,PALE,false);
    snprintf(line,sizeof(line),"%d",bag_quantity(&a->bag,id));
    ui_left(253,70,line,SKY_INK,PAGE,true);
    ui_left(253,85,sale?"Offer":"Price",SKY_INK,PALE,false);
    if (sale && !it->can_hold) strcpy(line,"--");
    else snprintf(line,sizeof(line),"%u",(unsigned)(sale?it->price/2:it->price));
    ui_left(253,97,line,SKY_INK,GILT,true);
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
        ui_left(194,104,"Total",PAGE,SKY_INK,false);
        snprintf(line,sizeof(line),"%u",total);
        ui_right(286,104,line,PAGE,!sale && !paid && total>a->rewards.money?TANGERINE:TYPE,true);
    }
    if (result) {
        const char *response=m->result==REWARD_NO_FUNDS?"You don't have enough money.":
            m->result==REWARD_NO_SPACE?"You can't carry any more items.":
            !paid?"Sorry, I can't buy that from you.":
            sale?"Thank you!":"Here you are. Thank you!";
        ui_center(160,160,response,SEA,PAGE,true);
        if (paid) {
            if (m->result==REWARD_BONUS_FULL) strcpy(line,"No room for the Premier Ball bonus.");
            else if (m->bonus) snprintf(line,sizeof(line),"Bonus!  %u Premier Ball%s",
                                       (unsigned)m->bonus,m->bonus>1?"s":"");
            else if (sale) snprintf(line,sizeof(line),"You received %u.",total);
            else snprintf(line,sizeof(line),"In Bag   %d",bag_quantity(&a->bag,id));
            ui_center(160,182,line,SEA,MINT,false);
        }
    } else if (confirm) {
        ui_left(33,169,sale?"Is that price OK?":"Is that right?",SEA,PAGE,true);
        const char *const yesno[]={"Yes","No"};
        command_list(219,155,77,yesno,2,m->decline);
    } else {
        ui_center(160,165,"How many?",SEA,PAGE,true);
        snprintf(line,sizeof(line),"In Bag   %d",bag_quantity(&a->bag,id));
        ui_center(160,186,line,SEA,PALE,false);
    }
    menu_footer(a->female,result || confirm?"":"Up / Down   1     L / R   10",
                result?"OK":confirm?"Confirm":"Next",!result);
}

static void mart_view(const Adventure *a,const Game *g) {
    (void)g;
    const Mart *m=&a->mart;
    if (!m->active) return;
    if (m->screen==MART_GOODBYE) {
        dialogue_panel("Clerk","Please come again!",NULL);
    } else if (m->screen==MART_GREETING) {
        const char *const menu[]={"Buy","Sell","Quit"};
        command_list(207,98,86,menu,3,m->command);
        dialogue_panel("Clerk",m->returning?"Can I do anything else for you?":"Welcome! How may I help you?",NULL);
    } else {
        mart_header(a);
        if (m->screen==MART_LIST) mart_list_view(a);
        else mart_offer(a);
    }
}
