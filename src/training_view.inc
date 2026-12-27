static const char *const lessons[]={
    "Training","Move Reminder","Move Tutor","Move Deleter","Bottle Caps","Appliances"
};
static const char *const caps[]={"All stats","HP","Attack","Defense","Sp. Atk","Sp. Def","Speed"};
static const char *const appliance[]={"Microwave","Washer","Refrigerator","Fan","Lawn mower"};
static void lesson_prompt(const Records *r,const BattleMon *m,const TrainingList *list) {
    char line[76],why[76];
    int what=list->id[r->row],slot=r->source;
    const BdMove *mv=r->menu==TRAIN_CAP?NULL:bd_move(what);
    const char *label=mv?mv->name:"";
    if(r->menu==TRAIN_CAP) {
        strcpy(line,r->row?"Use a Silver Cap?":"Use a Gold Cap?");
        snprintf(why,sizeof(why),r->row?"Set the %s IV to 31?":"Set all six IVs to 31?",caps[r->row]);
    } else if(r->menu==TRAIN_DELETE) {
        snprintf(line,sizeof(line),"Forget %s?",label);
        strcpy(why,"This removes the move from this Pokémon.");
    } else if(r->menu==TRAIN_APPLIANCE) {
        strcpy(line,what==BD_THUNDERSHOCK?"Leave the appliance?":"Change Rotom's form?");
        const BdMove *old=slot>=0?bd_move(m->move[slot]):NULL;
        if(old)snprintf(why,sizeof(why),"%s will replace %s.",label,old->name);
        else snprintf(why,sizeof(why),"Rotom will learn %s.",label);
    } else {
        const BdMove *old=slot>=0?bd_move(m->move[slot]):NULL;
        snprintf(line,sizeof(line),"Learn %s?",label);
        if(old)snprintf(why,sizeof(why),"Forget %s%s",old->name,r->menu==TRAIN_REMIND?" and use 1 Heart Scale.":".");
        else strcpy(why,r->menu==TRAIN_REMIND?"This uses 1 Heart Scale.":"There is room for another move.");
    }
    round_rect(12,78,296,84,DEEP);
    round_rect(14,80,292,80,PAGE);
    ui_center(160,90,line,PAGE,TYPE,true);
    if(text_width(why,false)>274)ui_paragraph(25,108,270,2,why,PAGE,TYPE,false);
    else ui_center(160,111,why,PAGE,TYPE,false);
    ui_center(160,137,"A   Confirm             B   Cancel",PAGE,TYPE,true);
}
static void desk_training(const Adventure *a) {
    const Records *r=&a->records;
    const PartyMon *raw=party_peek(&a->party,r->selection);
    TrainingList list=training_options(a);
    char buf[72],name[PARTY_NAME_SIZE];
    snprintf(buf,sizeof(buf),"Team    %d / %d",r->selection+1,a->party.count);
    desk_frame(a,lessons[r->menu],buf);
    if(!raw || !list.count) {
        ui_center(160,110,"An Egg can't train.",SEA,PAGE,true);
        menu_footer(a->female,"L / R   Change member","",true);
        return;
    }
    BattleMon m;
    party_read(raw,&m);
    party_name(raw,name);
    party_stamp(raw,9,30,24,22,((int)(a->seconds*3))&1);
    snprintf(buf,sizeof(buf),"%s    Lv. %d",name,m.level);
    ui_left(35,36,buf,DEEP,PAGE,true);
    bool replace=r->action==RECORD_REPLACE;
    uint16_t price=r->menu==TRAIN_REMIND?BAG_HEART_SCALE:r->menu==TRAIN_CAP?
                   (r->row?BAG_SILVER_CAP:BAG_GOLD_CAP):0;
    if(price) {
        snprintf(buf,sizeof(buf),"%s   x %d",bag_display_name(price),bag_quantity(&a->bag,price));
        ui_right(305,37,buf,DEEP,GILT,false);
    } else ui_right(305,37,replace?"Choose a move to forget":r->menu?"Select an option":"Field trial",DEEP,MINT,false);
    int chosen=r->row<list.count?r->row:0;
    int selected=list.id[chosen];
    fill(151,53,169,160,SKY_INK);
    int n=replace?BD_MOVE_SLOTS:list.count;
    int first=replace?0:r->first;
    int dh=n<6?27:n<8?21:19;
    static const int stat[]={0,0,1,2,4,5,3};
    for(int i=0;i<TRAIN_ROWS && first+i<n;i++) {
        int pos=first+i,y=58+i*dh;
        bool on=pos==(replace?r->source:chosen);
        uint16_t bg=on?GILT:SEA;
        const char *text="";
        unsigned id=replace?m.move[pos]:list.id[pos];
        if(replace || r->menu==TRAIN_REMIND || r->menu==TRAIN_TUTOR || r->menu==TRAIN_DELETE) {
            const BdMove *mv=bd_move(id);
            text=mv?mv->name:"--";
        } else if(!r->menu)text=lessons[id];
        else if(r->menu==TRAIN_APPLIANCE)text=appliance[pos];
        else text=caps[pos];
        if(on) {
            round_rect(14,y,130,dh-2,bg);
            choice_cursor(10,y+(dh-2)/2);
        }
        ui_left(21,y+dh/2-6,text,bg,on?TYPE:PAGE,text_width(text,true)<120);
        if(!replace && r->menu==TRAIN_CAP && pos) {
            snprintf(buf,sizeof(buf),"%d",m.iv[stat[pos]]);
            ui_right(136,y+dh/2-6,buf,bg,on?TYPE:MINT,false);
        }
    }
    if(n>TRAIN_ROWS) {
        int h=147*TRAIN_ROWS/n;
        fill(147,59,2,147,SKY_INK);
        fill(147,59+(147-h)*first/(n-TRAIN_ROWS),2,h,MINT);
    }
    if(!r->menu) {
        ui_left(162,63,"Known moves",SKY_INK,GILT,true);
        for(int i=0;i<4;i++) {
            const BdMove *mv=bd_move(m.move[i]);
            ui_left(162,84+i*18,mv?mv->name:"--",SKY_INK,PAGE,false);
        }
        fill(162,158,143,1,RGB(0x6a839e));
        const char *const help[]={"","Recall a move for one Heart Scale.","Learn a compatible move for free.",
            "Remove a move, including an HM.","Raise one IV or all six to the maximum.","Change Rotom's form and move."};
        ui_paragraph(162,166,143,3,help[selected],SKY_INK,PALE,false);
    } else if(r->menu==TRAIN_CAP) {
        bag_icon(price,fb,161,62,1);
        ui_left(192,70,bag_display_name(price),SKY_INK,GILT,true);
        ui_paragraph(162,95,143,4,chosen?"The selected stat's IV will rise to 31.":"All six IVs will rise to 31.",SKY_INK,PAGE,true);
        unsigned maxed=0;
        for(int i=0;i<6;i++)maxed+=m.iv[i]==31;
        snprintf(buf,sizeof(buf),"At maximum    %u / 6",maxed);
        ui_left(162,172,buf,SKY_INK,MINT,false);
    } else {
        const BdMove *mv=bd_move(selected);
        if(mv) {
            ui_left(162,62,mv->name,SKY_INK,GILT,true);
            type_badge(162,78,mv->type);
            ui_left(240,81,move_class(mv),SKY_INK,MINT,false);
            move_values(mv,buf,sizeof(buf));
            ui_left(162,98,buf,SKY_INK,PAGE,false);
            snprintf(buf,sizeof(buf),"PP  %d",mv->pp);
            ui_left(162,114,buf,SKY_INK,PAGE,false);
            const char *text=info_move(selected);
            if(text)ui_paragraph(162,133,144,6,text,SKY_INK,PALE,false);
        }
    }
    menu_footer(a->female,(!r->menu || r->direct)?"L / R   Change member":replace?"Forget which move?":
                n>TRAIN_ROWS?"L / R   Page":"",!r->menu?"Select":replace?"Replace":"Choose",true);
    if(r->action==RECORD_CONFIRM)lesson_prompt(r,&m,&list);
}
