#include "info.h"

static void desk_frame(const Adventure *a,const char *title,const char *value) {
    const uint16_t trim=a->female?TANGERINE:VIOLET;
    menu_frame(title,value,a->female);
    fill(9,7,21,20,trim);
    round_rect(12,10,16,11,PAGE);
    fill(14,12,12,7,trim);
    fill(18,21,4,2,PAGE);
    fill(14,23,12,1,PAGE);
}

static void desk_rules(void) {
    ui_left(207,66,"Trainer battles",SEA,GILT,true);
    ui_left(207,89,"Opposing Pokémon",SEA,PAGE,false);
    ui_left(207,104,"have perfect IVs.",SEA,PAGE,false);
    ui_left(207,132,"Cross and Cissy",SEA,PAGE,false);
    ui_left(207,147,"use tougher teams.",SEA,PAGE,false);
}

static void desk_home(const Adventure *a) {
    char text[44];
    snprintf(text,sizeof(text),"%s    ID %05d",a->name,a->trainer);
    desk_frame(a,"PC",text);
    ui_left(14,36,names[a->records.area<AREAS?a->records.area:VALENCIA],DEEP,PAGE,true);
    snprintf(text,sizeof(text),"%u", (unsigned)a->rewards.money);
    bag_icon(BAG_AMULET_COIN,fb,211,29,1);
    ui_right(304,36,text,DEEP,GILT,true);
    const Records *r=&a->records;
    bool trial=a->practice.field_test;
    bool active=(a->islands.flags&IS_CHALLENGE_MODE)!=0;
    for(int row=1;row<=RECORD_ROWS;row++) {
        int i=records_entry(row,trial);
        int y=55+(row-1)*31;
        bool on=r->section==i;
        uint16_t bg=on?GILT:SKY_INK;
        round_rect(19,y,174,29,bg);
        if(on)choice_cursor(12,y+15);
        static const uint16_t symbol[]={0,BAG_SEA_MAP,BAG_POKE_BALL,BAG_POTION,
                                        BAG_AMULET_COIN,BAG_HEART_SCALE,BAG_POWER_BRACER};
        bag_icon(symbol[i],fb,24,y+3,1);
        ui_left(54,y+9,records_tab(i),bg,on?TYPE:PAGE,true);
        if(i==RECORD_CHALLENGE) {
            uint16_t badge=active?MINT:DEEP;
            round_rect(161,y+6,26,17,badge);
            ui_center(174,y+9,active?"On":"Off",badge,active?TYPE:PAGE,false);
        }
    }
    fill(199,65,1,137,RGB(0x607995));
    bool rules=r->section==RECORD_CHALLENGE;
    if(rules)desk_rules();
    else {
        ui_left(207,67,"Pokédex",SEA,PAGE,true);
        const char *rows[]={"Seen","Caught","Boxes","Coins"};
        int total=0;
        for(int i=0;i<BOX_COUNT;i++)total+=boxes_count(&a->boxes,i);
        int n[]={a->book.seen_count,a->book.caught_count,total,a->rewards.coins};
        for(int i=0;i<4;i++) {
            int y=87+18*i+(i>=2?6:0);
            ui_left(207,y,rows[i],SEA,PALE,false);
            snprintf(text,sizeof(text),"%d",n[i]);
            ui_right(302,y,text,SEA,GILT,false);
        }
    }
    for(int i=0;i<a->party.count;i++)
        mon_icon(&a->party.slot[i],206+i*16,179,1,((int)(a->seconds*3))&1);
    menu_footer(a->female,trial?"C-Down   End field trial":"L   Save game",
                rules?(active?"Turn off":"Turn on"):"Select",true);
    if(r->action==RECORD_CONFIRM) {
        round_rect(14,88,292,63,DEEP);
        round_rect(16,90,288,59,PAGE);
        ui_center(160,98,"End this field trial?",PAGE,TYPE,true);
        ui_center(160,115,"Trial catches and item changes will be lost.",PAGE,TYPE,false);
        ui_center(160,132,"A   End trial         B   Keep playing",PAGE,TYPE,false);
    }
}

static void desk_dex(const Adventure *a,surface_t *surface) {
    const Records *r=&a->records;
    char label[FORM_LABEL_SIZE],detail[52];
    uint16_t id=records_species(a,r->row);
    bool seen=dex_known(&a->book,id,false),own=dex_known(&a->book,id,true);
    if(seen) {
        PartyMon raw={.index={id&255,id>>8}};
        scene_preview(&raw,a->seconds,r->yaw,surface);
    } else fill(0,53,149,110,SEA);
    snprintf(detail,sizeof(detail),"Seen  %d    Caught  %d",a->book.seen_count,a->book.caught_count);
    desk_frame(a,"Pokédex",detail);
    if(!id) {
        fill(0,53,320,160,SEA);
        ui_center(160,120,"No Pokémon registered yet.",SEA,PAGE,true);
        menu_footer(a->female,"Z   All entries","",true);
        return;
    }
    ui_left(14,36,seen?form_label(id,label):"Unknown",DEEP,PAGE,true);
    ui_right(306,37,r->all?"All entries":"Sightings",DEEP,MINT,false);
    fill(0,163,149,50,SEA);
    fill(149,53,171,160,SKY_INK);
    if(seen) {
        const BdSpecies *sp=bd_species(id);
        show_types(75-type_width(sp)/2,170,sp);
        ui_center(75,192,own?"Caught":"Seen",SEA,own?MINT:PALE,false);
    } else ui_center(75,120,"?",SEA,PALE,true);
    if(r->alternate && seen) {
        const InfoDex *entry=own?info_dex(id):NULL;
        if(entry) {
            ui_left(161,63,entry->category,SKY_INK,GILT,true);
            snprintf(detail,sizeof(detail),"%d.%d m      %d.%d kg",entry->height/10,
                      entry->height%10,entry->weight/10,entry->weight%10);
            ui_left(161,82,detail,SKY_INK,PALE,false);
            fill(161,99,139,1,RGB(0x6a839e));
            ui_paragraph(161,108,144,7,entry->text,SKY_INK,PAGE,false);
        } else ui_paragraph(161,106,134,5,"Catch this Pokémon to unlock its entry.",SKY_INK,PALE,true);
    } else {
        int n=records_count(a);
        for(int i=0;i<8 && r->first+i<n;i++) {
            int row=r->first+i,y=56+19*i;
            uint16_t k=records_species(a,row);
            bool on=row==r->row,known=dex_known(&a->book,k,false);
            unsigned number=bd_dex_number(k);
            if(!number)number=bd_dex_number(bd_base_species(k));
            if(number)snprintf(detail,sizeof(detail),"%03u",number);
            else strcpy(detail," --");
            uint16_t bg=on?GILT:SKY_INK;
            if(on) {round_rect(155,y,155,18,bg);choice_cursor(151,y+9);}
            ui_left(161,y+4,detail,bg,on?TYPE:PALE,false);
            if(dex_known(&a->book,k,true))diamond(186,y+8,3,on?INK:MINT);
            ui_left(193,y+4,known?form_label(k,label):"----",bg,on?TYPE:known?PAGE:PALE,false);
        }
    }
    menu_footer(a->female,r->alternate?"C-Up   List    C   Rotate":"C-Up   Details    Z   Filter","Cry",true);
}

static void desk_boxes(const Adventure *a) {
    const Boxes *pc=&a->boxes;
    const Records *r=&a->records;
    int box=pc->active,pulse=((int)(a->seconds*3))&1;
    char name[BOX_NAME_SIZE],detail[58];
    boxes_name(pc,box,name);
    snprintf(detail,sizeof(detail),"L     %s    %u / 20     R",name,boxes_count(pc,box));
    desk_frame(a,"Pokémon Boxes",detail);
    PartyMon stored;
    const PartyMon *focus=NULL;
    if(r->team)focus=party_peek(&a->party,r->selection);
    else if(boxes_get(pc,box,r->row,&stored))focus=&stored;
    if(focus) {
        char nick[PARTY_NAME_SIZE];
        party_name(focus,nick);
        bool egg=focus->bytes[PM_FORM]&PARTY_EGG;
        if(egg)strcpy(detail,"Egg");
        else snprintf(detail,sizeof(detail),"%s     Lv. %d",nick,focus->bytes[PM_LEVEL]);
        ui_left(13,36,detail,DEEP,PAGE,true);
        BattleMon m;
        party_read(focus,&m);
        ui_right(305,37,egg?"":m.item?bag_display_name(m.item):bd_ability_name(m.ability),DEEP,MINT,false);
    } else ui_left(13,36,"Empty",DEEP,PALE,true);
    fill(0,53,104,160,SKY_INK);
    for(int k=0;k<BOX_CAPACITY+PARTY_CAPACITY;k++) {
        bool team=k>=BOX_CAPACITY;
        int i=team?k-BOX_CAPACITY:k;
        bool on=team==r->team && i==(team?r->selection:r->row);
        bool held=r->action==RECORD_CARRY && team==r->from_team &&
                  (team || r->from==box) && i==r->source;
        uint16_t bg=on?GILT:held?MINT:team?DEEP:SKY_INK;
        if(team) {
            int y=56+26*i;
            round_rect(9,y,88,23,bg);
            const PartyMon *raw=party_peek(&a->party,i);
            if(raw) {
                char nick[PARTY_NAME_SIZE];
                party_name(raw,nick);
                party_stamp(raw,10,y,22,22,on?pulse:0);
                ui_left(34,y+6,raw->bytes[PM_FORM]&PARTY_EGG?"Egg":nick,bg,held||on?TYPE:PAGE,false);
            } else ui_center(53,y+6,"-",bg,on?TYPE:PALE,false);
        } else {
            int x=110+i%5*41,y=56+i/5*39;
            round_rect(x,y,38,36,bg);
            PartyMon raw;
            if(boxes_get(pc,box,i,&raw)) {
                party_stamp(&raw,x+1,y+1,36,34,on?pulse:0);
                if(!party_is_egg(&raw) && party_shiny(&raw))diamond(x+32,y+5,2,on?INK:GILT);
            } else if(on)diamond(x+19,y+18,2,INK);
        }
    }
    bool moving=r->action==RECORD_CARRY;
    menu_footer(a->female,moving?"Z   Change side":"Z   Side    C-R   Transfer",moving?"Place":"Move",true);
}

static void desk_storage(const Adventure *a) {
    const Records *r=&a->records;
    int pocket=r->pocket,n=bag_count(&a->bag,pocket);
    bool take=pocket==BAG_PC;
    uint16_t id=bag_id(&a->bag,pocket,r->row);
    char info[48];
    snprintf(info,sizeof(info),"%d   /   100 in storage",bag_count(&a->bag,BAG_PC));
    desk_frame(a,"ITEM STORAGE",info);
    ui_left(16,36,bag_pocket_name(pocket),DEEP,PAGE,true);
    ui_right(304,37,take?"Withdraw":"Deposit",DEEP,MINT,false);
    fill(195,53,125,160,SKY_INK);
    for(int i=0;i<8 && i+r->first<n;i++) {
        int y=56+i*19,row=i+r->first;
        uint16_t k=bag_id(&a->bag,pocket,row);
        bool on=row==r->row;
        uint16_t bg=on?GILT:SEA;
        if(on) {round_rect(13,y,177,18,bg);choice_cursor(9,y+9);}
        ui_left(22,y+4,bag_display_name(k),bg,on?TYPE:PAGE,false);
        snprintf(info,sizeof(info),"x %d",bag_stack(&a->bag,pocket,row));
        ui_right(183,y+4,info,bg,on?TYPE:PALE,false);
    }
    if(n>0 && id) {
        bag_icon(id,fb,232,74,2);
        ui_center(257,140,"In Bag",SKY_INK,PALE,false);
        snprintf(info,sizeof(info),"%d",bag_quantity(&a->bag,id));
        ui_center(257,157,info,SKY_INK,PAGE,true);
        if(r->action==RECORD_AMOUNT) {
            round_rect(201,172,111,32,GILT);
            snprintf(info,sizeof(info),"x %u",(unsigned)r->number);
            ui_center(256,182,info,GILT,TYPE,true);
        }
    } else ui_center(98,124,"No items here.",SEA,PALE,true);
    menu_footer(a->female,r->action==RECORD_AMOUNT?"Z   All":"L/R   Pocket    Z   Storage",take?"Withdraw":"Deposit",true);
}

static void desk_savings(const Adventure *a) {
    const Records *r=&a->records;
    const Rewards *w=&a->rewards;
    char text[44];
    desk_frame(a,"SAVINGS","Bank of Mom");
    ui_left(16,36,"Your money",DEEP,PALE,false);
    snprintf(text,sizeof(text),"%u",(unsigned)w->money);
    ui_right(139,36,text,DEEP,PAGE,true);
    ui_left(165,36,"Saved",DEEP,PALE,false);
    snprintf(text,sizeof(text),"%u",(unsigned)w->mom);
    ui_right(302,36,text,DEEP,GILT,true);
    for(int i=0;i<3;i++) {
        int y=65+i*29;
        uint16_t bg=r->row==i?GILT:SKY_INK;
        round_rect(38,y,244,24,bg);
        if(i==r->row)choice_cursor(30,y+12);
        ui_left(50,y+6,records_option(i),bg,r->row==i?TYPE:PAGE,true);
        if(i==2) {
            snprintf(text,sizeof(text),"%u%%",(w->saving&7)*25u);
            ui_right(269,y+6,text,bg,r->row==i?TYPE:PALE,true);
        }
    }
    if(r->action==RECORD_AMOUNT) {
        snprintf(text,sizeof(text),"%07u",(unsigned)r->number);
        for(int i=0;i<7;i++) {
            int x=94+i*22;
            bool on=i==6-r->selection;
            uint16_t bg=on?GILT:DEEP;
            round_rect(x-10,163,20,29,bg);
            ui_center(x,172,(char[]){text[i],0},bg,on?TYPE:PAGE,true);
        }
    } else ui_paragraph(40,163,240,2,"Mom can save a share of the prize money you earn in Trainer battles.",SEA,PALE,false);
    menu_footer(a->female,r->action==RECORD_AMOUNT?"Left / Right   Digit    Z   All":"Left / Right   Rate","OK",true);
}

#include "training_view.inc"

void hud_records(const Adventure *a,surface_t *surface) {
    fb=CachedAddr(surface->buffer);
    chart=NULL;
    switch(a->records.screen) {
    case RECORD_HOME:desk_home(a);break;
    case RECORD_DEX:desk_dex(a,surface);break;
    case RECORD_BOX:desk_boxes(a);break;
    case RECORD_ITEMS:desk_storage(a);break;
    case RECORD_MONEY:desk_savings(a);break;
    case RECORD_TRAINING:desk_training(a);break;
    }
    data_cache_writeback_invalidate_all();
    fb=surface->buffer;
}
