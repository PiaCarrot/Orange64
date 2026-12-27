#include "info.h"

static void desk_icon(const Adventure *a) {
    const uint16_t trim=a->female?TANGERINE:VIOLET;
    fill(9,7,21,20,trim);
    round_rect(12,10,16,11,PAGE);
    fill(14,12,12,7,trim);
    fill(18,21,4,2,PAGE);
    fill(14,23,12,1,PAGE);
}

static void desk_frame(const Adventure *a,const char *title,const char *value) {
    menu_frame(title,value,a->female);
    desk_icon(a);
}

static void desk_rules(void) {
    ui_left(207,66,"Trainer battles",SEA,GILT,true);
    ui_left(207,89,"Opposing Pokémon",SEA,PAGE,false);
    ui_left(207,104,"have perfect IVs.",SEA,PAGE,false);
    ui_left(207,132,"Cross and Cissy",SEA,PAGE,false);
    ui_left(207,147,"use tougher teams.",SEA,PAGE,false);
}

#include "records_north_view.inc"

static void desk_rating(const Adventure *a) {
    DexCount n=a->records.rating;
    char info[40];
    desk_frame(a,"Prof. Oak's PC","Pokédex rating");
    ui_left(14,36,"Numbered entries",DEEP,PAGE,true);
    snprintf(info,sizeof(info),"%u / %u",n.caught,n.total);
    ui_right(304,36,info,DEEP,GILT,true);
    for(int i=0;i<2;i++) {
        int y=63+i*22;
        uint16_t ink=i?GILT:MINT;
        unsigned value=i?n.caught:n.seen;
        ui_left(18,y,i?"Caught":"Seen",SEA,PAGE,true);
        snprintf(info,sizeof(info),"%u",value);
        ui_right(301,y,info,SEA,ink,true);
        round_rect(76,y+2,186,9,DEEP);
        if(value && n.total) {
            unsigned pixels=(182*value+n.total-1)/n.total;
            fill(78,y+4,pixels,5,ink);
        }
    }
    ui_center(160,106,"Regional forms and star entries count separately.",SEA,PALE,false);
    round_rect(13,132,294,71,PAGE);
    round_rect(19,124,86,18,DEEP);
    ui_center(62,128,"Prof. Oak",DEEP,GILT,false);
    ui_paragraph(25,149,270,3,dex_rating(n.caught),PAGE,TYPE,true);
    menu_footer(a->female,"","OK",true);
}

static void desk_home(const Adventure *a) {
    if(a->records.action==RECORD_RATING) {desk_rating(a);return;}
    char text[44];
    snprintf(text,sizeof(text),"%s    ID %05d",a->name,a->trainer);
    desk_frame(a,"PC",text);
    ui_left(14,36,names[a->records.area<AREAS?a->records.area:VALENCIA],DEEP,PAGE,true);
    snprintf(text,sizeof(text),"$%u",(unsigned)a->rewards.money);
    ui_right(304,36,text,DEEP,GILT,true);
    const Records *r=&a->records;
    bool trial=a->practice.field_test;
    bool active=(a->islands.flags&IS_CHALLENGE_MODE)!=0;
    uint8_t tabs[RECORD_ROWS];
    int n=records_tabs(a,tabs),step=156/n;
    for(int row=0;row<n;row++) {
        int i=tabs[row];
        int y=55+row*step,mid=y+step/2;
        bool on=r->section==i;
        uint16_t bg=on?GILT:SKY_INK;
        round_rect(19,y,174,step-2,bg);
        if(on)choice_cursor(12,mid);
        static const uint16_t symbol[]={0,BAG_SEA_MAP,BAG_POKE_BALL,BAG_POTION,
                                        BAG_AMULET_COIN,BAG_HEART_SCALE,BAG_POWER_BRACER};
        if(i==RECORD_GEAR)gear_icon(35,mid-1);
        else if(i==RECORD_JUMP)jump_icon(35,mid-1);
        else if(i==RECORD_MONEY) {
            round_rect(28,mid-7,15,15,on?DEEP:GILT);
            ui_center(35,mid-6,"$",on?DEEP:GILT,on?GILT:DEEP,true);
        } else bag_icon(symbol[i],fb,24,mid-12,1);
        ui_left(54,mid-6,records_tab(i),bg,on?TYPE:PAGE,true);
        if(i==RECORD_CHALLENGE) {
            uint16_t badge=active?MINT:DEEP;
            round_rect(161,mid-9,26,17,badge);
            ui_center(174,mid-6,active?"On":"Off",badge,active?TYPE:PAGE,false);
        }
    }
    fill(199,65,1,137,RGB(0x607995));
    bool rules=r->section==RECORD_CHALLENGE;
    if(rules)desk_rules();
    else if(r->section==RECORD_JUMP || r->section==RECORD_GEAR)desk_north_info(a);
    else {
        ui_left(207,67,"Pokédex",SEA,PAGE,true);
        const char *rows[]={"Seen","Caught","Boxes","Coins"};
        int total=0;
        for(int i=0;i<BOX_COUNT;i++)total+=boxes_count(&a->boxes,i);
        int n[]={a->book.dex_seen,a->book.dex_caught,total,a->rewards.coins};
        for(int i=0;i<4;i++) {
            int y=87+18*i+(i>=2?6:0);
            ui_left(207,y,rows[i],SEA,PALE,false);
            snprintf(text,sizeof(text),"%d",n[i]);
            ui_right(302,y,text,SEA,GILT,false);
        }
    }
    for(int i=0;i<a->party.count;i++)
        mon_icon(&a->party.slot[i],206+i*16,179,1,((int)(a->seconds*3))&1);
    if(r->action==RECORD_ASK_OAK) {
        round_rect(30,76,260,87,DEEP);
        round_rect(32,78,256,83,PAGE);
        ui_left(47,89,"Prof. Oak's PC",PAGE,TYPE,true);
        ui_left(47,108,"Want to get your Pokédex rated?",PAGE,TYPE,true);
        bag_yes_no(130,r->selection);
        menu_footer(a->female,"","OK",true);
        return;
    }
    bool oak=r->section==RECORD_DEX && a->dex;
    menu_footer(a->female,trial?(oak?"C-Up  Rate   C-Down  End trial":"C-Down   End field trial"):
                oak?"C-Up Oak   L Save   R Link":"L Save     R Transfer Pak",
                rules?(active?"Turn off":"Turn on"):"Select",true);
    if(r->action==RECORD_CONFIRM) {
        round_rect(14,88,292,63,DEEP);
        round_rect(16,90,288,59,PAGE);
        ui_center(160,98,"End this field trial?",PAGE,TYPE,true);
        ui_center(160,115,"Trial catches and item changes will be lost.",PAGE,TYPE,false);
        ui_center(160,132,"A   End trial         B   Keep playing",PAGE,TYPE,false);
    }
}

#include "dex_view.inc"

// The collection and the new-catch screen read the same form-specific
// category, two sets of measurements and full English entry from DFS.
static void dex_profile(unsigned id,bool imperial) {
    const InfoDex *entry=info_dex(id);
    if(!entry)return;
    char detail[48];
    ui_left(161,63,entry->category,SKY_INK,GILT,true);
    if(imperial) {
        snprintf(detail,sizeof(detail),"%d ft %d in     %d.%d lb",entry->height_us/100,
                 entry->height_us%100,entry->weight_us/10,entry->weight_us%10);
    } else {
        snprintf(detail,sizeof(detail),"%d.%d m      %d.%d kg",entry->height/10,
                 entry->height%10,entry->weight/10,entry->weight%10);
    }
    ui_left(161,82,detail,SKY_INK,PALE,false);
    fill(161,99,139,1,RGB(0x6a839e));
    ui_paragraph(161,108,144,7,entry->text,SKY_INK,PAGE,false);
}

static void desk_dex(const Adventure *a,surface_t *surface) {
    const Records *r=&a->records;
    const DexBrowse *v=&r->dex;
    if(v->panel==DEX_QUERY) {desk_search(a);return;}
    if(v->panel==DEX_AREA) {desk_habitat(a,surface);return;}
    char label[FORM_LABEL_SIZE],detail[52];
    uint16_t id=records_species(a,r->row);
    bool seen=dex_known(&a->book,id,false),own=dex_registered(&a->book,id,true);
    if(seen) {
        PartyMon raw={.index={id&255,id>>8}};
        scene_preview(&raw,a->seconds,r->yaw,surface);
    } else fill(0,53,149,110,SEA);
    if(v->filtered)snprintf(detail,sizeof(detail),"Results    %d / %d",r->row+1,v->count);
    else snprintf(detail,sizeof(detail),"Seen  %u    Caught  %u / 400",a->book.dex_seen,a->book.dex_caught);
    menu_bars("Pokédex",detail,a->female);
    dex_icon(a);
    if(!id) {
        fill(0,53,320,160,SEA);
        ui_center(160,120,"No Pokémon registered yet.",SEA,PAGE,true);
        menu_footer(a->female,"Z   All entries","",true);
        return;
    }
    ui_left(14,36,seen?form_label(id,label):"Unknown",DEEP,PAGE,true);
    unsigned mark=bd_dex_mark(bd_base_species(id));
    if(mark && seen)ui_right(306,37,mark==1?"Black Star":"White Star",DEEP,GILT,false);
    else ui_right(306,37,seen?"C-Down   Area":"All entries",DEEP,MINT,false);
    fill(0,163,149,50,SEA);
    fill(149,53,171,160,SKY_INK);
    if(seen) {
        const BdSpecies *sp=bd_species(id);
        show_types(75-type_width(sp)/2,170,sp);
        int forms=v->filtered?1:records_forms(&a->book,id);
        if(forms>1) {
            snprintf(detail,sizeof(detail),"L / R    Form %u / %d",r->dex_form+1,forms);
            ui_center(74,198,detail,SEA,PAGE,false);
        }
        if(mark && forms<=1)ui_center(75,198,"C-Down   Area",SEA,PAGE,false);
        ui_center(75,forms>1 || mark?185:192,own?"Caught":"Seen",SEA,own?MINT:PALE,false);
    } else ui_center(75,120,"?",SEA,PALE,true);
    if(r->alternate && seen) {
        if(own)dex_profile(id,v->imperial);
        else ui_paragraph(161,106,134,5,"Catch this Pokémon to unlock its entry.",SKY_INK,PALE,true);
    } else {
        int n=records_count(a);
        for(int i=0;i<8 && r->first+i<n;i++) {
            int row=r->first+i,y=56+19*i;
            uint16_t k=records_species(a,row);
            bool on=row==r->row,known=dex_known(&a->book,k,false);
            unsigned family=bd_base_species(k);
            unsigned number=bd_dex_number(family);
            uint16_t bg=on?GILT:SKY_INK;
            if(on) {round_rect(155,y,155,18,bg);choice_cursor(151,y+9);}
            if(number) {
                snprintf(detail,sizeof(detail),"%03u",number);
                ui_left(161,y+4,detail,bg,on?TYPE:PALE,false);
            } else dex_star(164,y+3,bd_dex_mark(family),on?TYPE:GILT,bg);
            if(dex_registered(&a->book,k,true))small_ball(186,y+8,true);
            // The full name stays visible above the model in the wide heading.
            const char *name=k==BD_VICTREEBEL_VALENCIA_MEGA?"Mega Val. Victreebel":form_label(k,label);
            ui_left(193,y+4,known?name:"----",bg,on?TYPE:known?PAGE:PALE,false);
        }
    }
    const char *hint=v->filtered?"C-Up Info   Z Clear   Start Search":
                     r->all?"C-Up Info   Z Seen   Start Search":"C-Up Info   Z All   Start Search";
    if(r->alternate)hint=seen && own?"C-Up List   Z Units   C Rotate":"C-Up List    C Rotate";
    menu_footer(a->female,hint,"Cry",true);
}

#include "pc_view.inc"
static void desk_boxes(const Adventure *a) {
    const Boxes *pc=&a->boxes;
    const PcBrowse *v=&a->records.pc;
    if(v->panel==PC_NAME) {desk_rename(a);return;}
    if(v->panel==PC_JUMP) {desk_jump_box(a);return;}
    bool preview=v->panel==PC_THEME;
    int theme=preview?v->cursor:pc->theme[pc->active];
    uint16_t accent=box_accent(theme),wash=box_wash(accent,2);
    static const char *const options[BOX_OPTIONS]={"Rename","Theme","Jump to Box","Send to Ivy","Back"};
    const Records *r=&a->records;
    bool item=r->action==RECORD_HELD_ITEM;
    bool moving=item || r->action==RECORD_CARRY;
    int box=pc->active,pulse=((int)(a->seconds*3))&1;
    char name[BOX_NAME_SIZE],detail[58];
    boxes_name(pc,box,name);
    snprintf(detail,sizeof(detail),"L     %s    %u / 20     R",name,boxes_count(pc,box));
    desk_frame(a,item?"Move held item":"Pokémon Boxes",detail);
    if(item) {
        fill(9,7,21,20,a->female?TANGERINE:VIOLET);
        bag_icon(v->viewer.held,fb,8,5,1);
    }
    PartyMon stored;
    const PartyMon *focus=NULL;
    if(r->team)focus=party_peek(&a->party,r->selection);
    else if(boxes_get(pc,box,r->row,&stored))focus=&stored;
    if(preview) {
        snprintf(detail,sizeof(detail),"Theme   %02d / %d",theme+1,BOX_THEME_COUNT);
        ui_left(14,36,detail,DEEP,PALE,true);
        if(theme>=7 && theme<25)type_badge(234,34,box_types[theme-7]);
        else ui_right(305,36,box_theme(theme),DEEP,PAGE,true);
    } else if(v->panel==PC_SETTINGS && v->choice!=BOX_IVY) {
        ui_left(14,36,"Box options",DEEP,PAGE,true);
        ui_right(305,37,box_theme(theme),DEEP,MINT,false);
    } else if(focus) {
        char nick[PARTY_NAME_SIZE];
        party_name(focus,nick);
        bool egg=focus->bytes[PM_FORM]&PARTY_EGG;
        BattleMon m;
        party_read(focus,&m);
        char label[FORM_LABEL_SIZE];
        const char *tag=egg?"":m.item?bag_display_name(m.item):
                        item?"No held item":bd_ability_name(m.ability);
        if(egg)strcpy(detail,"Egg");
        else snprintf(detail,sizeof(detail),"%s    Lv. %d",
                      member_label(bd_species(m.species),m.species,nick,label),m.level);
        member_name(13,36,284-text_width(tag,false),detail,DEEP,PAGE);
        ui_right(305,37,tag,DEEP,MINT,false);
    } else ui_left(13,36,"Empty",DEEP,PALE,true);
    fill(0,53,104,160,SKY_INK);
    fill(104,53,216,160,wash);
    fill(104,53,2,160,accent);
    uint16_t tile=box_wash(accent,4);
    for(int k=0;k<BOX_CAPACITY+PARTY_CAPACITY;k++) {
        bool team=k>=BOX_CAPACITY;
        int i=team?k-BOX_CAPACITY:k;
        bool grid=!v->panel || v->panel==PC_ITEM || (v->panel==PC_SETTINGS && v->choice==BOX_IVY);
        bool on=grid && team==r->team && i==(team?r->selection:r->row);
        bool held=moving && team==r->from_team &&
                  (team || r->from==box) && i==r->source;
        uint16_t bg=on?GILT:held?MINT:team?DEEP:tile;
        if(team) {
            int y=56+26*i;
            round_rect(9,y,88,23,bg);
            const PartyMon *raw=party_peek(&a->party,i);
            if(raw) {
                char nick[PARTY_NAME_SIZE];
                party_name(raw,nick);
                party_stamp(raw,10,y,22,22,on?pulse:0);
                if(party_item(raw)) {
                    round_rect(25,y+15,7,7,DEEP);
                    fill(27,y+17,3,3,GILT);
                }
                member_name(34,y+6,60,raw->bytes[PM_FORM]&PARTY_EGG?"Egg":nick,bg,held||on?TYPE:PAGE);
            } else ui_center(53,y+6,"-",bg,on?TYPE:PALE,false);
        } else {
            int x=111+i%5*41,y=55+i/5*35;
            round_rect(x,y,38,33,bg);
            BoxIcon icon;
            if(boxes_icon(pc,box,i,&icon)) {
                if(icon.egg)egg_icon(x+11,y+8,1,on?pulse:0);
                else monster_stamp(fb,icon.species,icon.shiny,x+3,y+1,32,31,on?pulse:0);
                if(icon.item) {
                    round_rect(x+28,y+23,8,8,DEEP);
                    fill(x+30,y+25,4,4,GILT);
                }
                if(!icon.egg && icon.shiny)diamond(x+32,y+5,2,on?INK:GILT);
            } else if(on)diamond(x+19,y+18,2,INK);
        }
    }
    if(v->panel==PC_ITEM) {
        pack_overlay(&v->viewer);
        menu_footer(a->female,v->viewer.notice?"":"Held item",v->viewer.notice?"OK":"Select",true);
    } else if(v->panel==PC_SETTINGS) {
        command_list(r->team?192:16,91,106,options,BOX_OPTIONS,v->choice);
        menu_footer(a->female,"Up / Down   Choose","Open",true);
    } else if(preview) {
        for(int i=-2;i<=2;i++) {
            int id=(theme+i+BOX_THEME_COUNT)%BOX_THEME_COUNT;
            int x=135+(i+2)*32;
            if(!i)round_rect(x-2,195,31,16,PAGE);
            round_rect(x,197,27,12,box_accent(id));
        }
        menu_footer(a->female,"Left / Right   Preview","Apply",true);
    } else if(item) {
        bool same=r->team==r->from_team && (r->team || r->from==box) &&
                  r->source==(r->team?r->selection:r->row);
        const char *verb=same?"Cancel":focus && party_item(focus)?"Swap":"Give";
        ui_center(212,198,bag_display_name(v->viewer.held),wash,PAGE,false);
        menu_footer(a->female,"Z Side    L / R Box",verb,true);
    } else {
        if(moving)ui_center(212,198,"L / R   Move between boxes",wash,PAGE,false);
        else ui_center(212,198,"C-Up  Summary      C-Down  Item",wash,PAGE,false);
        menu_footer(a->female,moving?"Z   Change side":"Z Side   C-L Box   C-R Transfer",moving?"Place":"Move",true);
    }
}

static void desk_storage(const Adventure *a) {
    const Records *r=&a->records;
    int pocket=r->pocket,n=bag_count(&a->bag,pocket);
    bool take=pocket==BAG_PC,carry=r->action==RECORD_CARRY;
    bool toss=r->action==RECORD_TOSS || r->action==RECORD_CONFIRM;
    uint16_t id=bag_id(&a->bag,pocket,carry?r->source:r->row);
    const char *verb=take?"Withdraw":"Deposit";
    char info[64];
    snprintf(info,sizeof(info),"%d / 100 slots",bag_count(&a->bag,BAG_PC));
    desk_frame(a,"Item Storage",info);
    ui_left(16,36,bag_pocket_name(pocket),DEEP,PAGE,true);
    ui_right(304,37,carry?"Move item":toss?"Toss item":take?"PC to Bag":"Bag to PC",DEEP,MINT,false);
    fill(195,53,125,137,SKY_INK);
    for(int i=0;i<7 && i+r->first<n;i++) {
        int y=56+i*19,row=i+r->first;
        uint16_t k=bag_id(&a->bag,pocket,row);
        bool on=row==r->row,origin=carry && row==r->source;
        uint16_t bg=on?GILT:origin?MINT:SEA;
        if(on || origin)round_rect(13,y,177,18,bg);
        if(on)choice_cursor(9,y+9);
        ui_left(22,y+4,bag_display_name(k),bg,on||origin?TYPE:PAGE,false);
        snprintf(info,sizeof(info),"x %d",bag_stack(&a->bag,pocket,row));
        ui_right(182,y+4,info,bg,on||origin?TYPE:PALE,false);
    }
    if(n>0 && id) {
        bag_icon(id,fb,233,61,2);
        if(r->action==RECORD_AMOUNT || toss) {
            ui_center(257,119,toss?"Toss how many?":take?"Withdraw how many?":"Deposit how many?",SKY_INK,PAGE,false);
            round_rect(212,141,90,28,GILT);
            snprintf(info,sizeof(info),"x %u / %d",(unsigned)r->number,bag_stack(&a->bag,pocket,r->row));
            ui_center(257,149,info,GILT,TYPE,true);
        } else if(carry) {
            ui_center(257,119,"Moving",SKY_INK,MINT,false);
            ui_center(257,139,bag_display_name(id),SKY_INK,PAGE,false);
            snprintf(info,sizeof(info),"x %d",bag_stack(&a->bag,pocket,r->source));
            ui_center(257,156,info,SKY_INK,PAGE,true);
        } else {
            for(int j=0;j<2;j++) {
                int y=122+24*j;
                ui_left(207,y,j?"In PC":"In Bag",SKY_INK,PALE,false);
                snprintf(info,sizeof(info),"%d",j?bag_pc_quantity(&a->bag,id):bag_quantity(&a->bag,id));
                ui_right(302,y-1,info,SKY_INK,PAGE,true);
            }
        }
    } else ui_center(98,116,"No items here.",SEA,PALE,true);
    fill(0,190,320,23,DEEP);
    const char *hint="L/R   Pocket    Z   Storage";
    const char *action=n?verb:"";
    if(r->action==RECORD_READ) {
        round_rect(14,62,292,121,DEEP);
        round_rect(16,64,288,117,PAGE);
        bag_icon(id,fb,28,71,1);
        ui_left(62,77,bag_display_name(id),PAGE,TYPE,true);
        ui_paragraph(28,101,264,5,bag_description(id),PAGE,TYPE,false);
        action="OK";
        hint="";
    } else if(r->action==RECORD_CONFIRM) {
        round_rect(32,78,256,80,DEEP);
        round_rect(34,80,252,76,PAGE);
        bag_icon(id,fb,45,88,1);
        snprintf(info,sizeof(info),"Toss %s x %u?",bag_display_name(id),(unsigned)r->number);
        ui_left(76,93,info,PAGE,TYPE,true);
        bag_yes_no(123,r->selection);
        hint="";
        action="OK";
    } else if(r->action==RECORD_AMOUNT || toss) {
        ui_center(160,196,"Up / Down    1         Left / Right    10",DEEP,PALE,false);
        hint="Z   All";
        action=toss?"Next":verb;
    } else if(carry) {
        ui_center(160,196,"Choose a position for this stack.",DEEP,PALE,false);
        hint="B   Cancel move";
        action="Place";
    } else if(n) {
        ui_center(160,196,take?"C-Up  Move     C-Left  Sort     C-Right  Info     C-Down  Toss":
                  "C-Up  Move        C-Left  Sort        C-Right  Info",DEEP,PALE,false);
    }
    menu_footer(a->female,hint,action,true);
}

static void desk_balance(int y,const Rewards *w) {
    char text[16];
    ui_left(16,y,"Wallet",DEEP,PALE,false);
    snprintf(text,sizeof(text),"$%u",(unsigned)w->money);
    ui_right(146,y,text,DEEP,PAGE,true);
    ui_left(166,y,"Saved",DEEP,PALE,false);
    snprintf(text,sizeof(text),"$%u",(unsigned)w->mom);
    ui_right(302,y,text,DEEP,GILT,true);
}

static void desk_savings(const Adventure *a) {
    const Records *r=&a->records;
    const Rewards *w=&a->rewards;
    char text[44];
    desk_frame(a,"Savings","Bank of Mom");
    desk_balance(36,w);
    if(r->action==RECORD_AMOUNT) {
        bool deposit=!r->row;
        Rewards after=*w;
        if(r->number)rewards_bank(&after,deposit,r->number);
        ui_left(36,67,deposit?"Deposit":"Withdraw",SEA,PAGE,true);
        snprintf(text,sizeof(text),"Max  $%u",(unsigned)rewards_bank_limit(w,deposit));
        ui_right(284,68,text,SEA,PALE,false);
        ui_left(51,103,"$",SEA,GILT,true);
        snprintf(text,sizeof(text),"%07u",(unsigned)r->number);
        for(int i=0;i<7;i++) {
            int x=80+i*27;
            bool on=i==6-r->selection;
            uint16_t bg=on?GILT:DEEP;
            round_rect(x-12,94,24,29,bg);
            ui_center(x,103,(char[]){text[i],0},bg,on?TYPE:PAGE,true);
            if(on)for(int d=0;d<4;d++) {
                fill(x-d,87+d,d*2+1,1,GILT);
                fill(x-d,129-d,d*2+1,1,GILT);
            }
        }
        ui_center(160,150,deposit?"After deposit":"After withdrawal",SEA,PALE,false);
        round_rect(8,168,304,28,DEEP);
        desk_balance(177,&after);
        menu_footer(a->female,"Left / Right   Digit    Z   Max","Confirm",true);
        return;
    }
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
    ui_paragraph(40,163,240,2,"Mom can save a share of the prize money you earn in Trainer battles.",SEA,PALE,false);
    menu_footer(a->female,r->row==2?"Left / Right   Rate":NULL,"OK",true);
}

#include "training_view.inc"

void hud_records(const Adventure *a,surface_t *surface) {
    const PcBrowse *v=&a->records.pc;
    if(a->records.screen==RECORD_BOX &&
       (v->panel==PC_SUMMARY || (v->panel==PC_ITEM &&
         v->viewer.screen!=PACK_ITEM && v->viewer.screen!=PACK_PARTY))) {
        hud_pack(&v->viewer,a->female,a->seconds,surface);
        if(!a->notice)return;
        fb=CachedAddr(surface->buffer);
    } else {
        fb=CachedAddr(surface->buffer);
        if(a->records.screen!=RECORD_DEX || a->records.dex.panel!=DEX_AREA ||
           !a->records.dex.places)chart=NULL;
        switch(a->records.screen) {
        case RECORD_HOME:desk_home(a);break;
        case RECORD_GEAR:desk_gear(a);break;
        case RECORD_JUMP:desk_jump(a,surface);break;
        case RECORD_DEX:desk_dex(a,surface);break;
        case RECORD_BOX:
            if(v->panel==PC_IVY || v->panel==PC_FAREWELL)desk_research(a,surface);
            else desk_boxes(a);
            break;
        case RECORD_ITEMS:desk_storage(a);break;
        case RECORD_MONEY:desk_savings(a);break;
        case RECORD_TRAINING:desk_training(a);break;
        }
    }
    if(a->notice) {
        menu_notice(a->notice);
        fill(0,213,320,23,a->female?TANGERINE:VIOLET);
        menu_footer(a->female,"","OK",false);
    }
    data_cache_writeback_invalidate_all();
    fb=surface->buffer;
}
