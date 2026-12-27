// Both field viewers use the same native-resolution type and controls as
// the Pack. Item and monster artwork comes from the resident game banks.
static void log_preview(const Adventure *a,int x,int y) {
    const KeyViews *v=&a->views;
    uint16_t id=BAG_PECHA_BERRY+v->cursor;
    bool known=berry_log_seen(v,v->cursor);
    char count[24];
    round_rect(x-42,y-42,84,84,DEEP);
    round_rect(x-40,y-40,80,80,SKY_INK);
    if(known) {
        bag_icon(id,fb,x-24,y-31,2);
        snprintf(count,sizeof(count),"Bag  x %d",bag_quantity(&a->bag,id));
        ui_center(x,y+21,count,SKY_INK,MINT,false);
    } else {
        ui_center(x,y-13,"?",SKY_INK,PALE,true);
        ui_center(x,y+9,"Not found",SKY_INK,PALE,false);
    }
}

static void log_screen(const Adventure *a) {
    const KeyViews *v=&a->views;
    char line[32];
    snprintf(line,sizeof(line),"%u / %d found",v->count,BAG_LOG_ENTRIES);
    menu_frame("Berry Log",line,a->female);
    if(v->count==BAG_LOG_ENTRIES) {
        static const uint16_t star[]={0x010,0x038,0x038,0x1ff,0x0fe,0x07c,0x07c,0x0ee,0x082};
        int x=293-text_width(line,false);
        for(int j=0;j<9;j++)for(int i=0;i<9;i++)if(star[j]&(1<<i))fb[(13+j)*320+x+i]=GILT;
    }
    if(v->detail) {
        uint16_t id=BAG_PECHA_BERRY+v->cursor;
        snprintf(line,sizeof(line),"No. %02u",v->cursor+1);
        ui_left(16,36,bag_display_name(id),DEEP,PAGE,true);
        ui_right(303,37,line,DEEP,MINT,false);
        log_preview(a,63,133);
        ui_left(120,78,"Effect",SEA,GILT,true);
        fill(120,96,182,1,SKY_INK);
        ui_paragraph(120,105,182,6,bag_description(id),SEA,PAGE,true);
        menu_footer(a->female,"Berry details","",true);
        return;
    }
    ui_left(16,36,"Berry index",DEEP,PAGE,true);
    fill(193,40,110,4,SKY_INK);
    fill(193,40,110*v->count/BAG_LOG_ENTRIES,4,MINT);
    fill(0,53,186,160,SKY_INK);
    for(int j=0;j<BAG_LOG_ROWS;j++) {
        int row=v->scroll+j,y=59+j*25;
        bool selected=v->cursor==row,known=berry_log_seen(v,row);
        uint16_t bg=selected?GILT:SKY_INK,ink=selected?TYPE:known?PAGE:PALE;
        if(selected) {round_rect(14,y,159,23,bg);choice_cursor(10,y+11);}
        snprintf(line,sizeof(line),"%02d",row+1);
        ui_left(23,y+6,line,bg,selected?INK:PALE,false);
        member_name(47,y+5,119,known?bag_display_name(BAG_PECHA_BERRY+row):"-----",bg,ink);
    }
    fill(178,60,2,146,DEEP);
    fill(178,60+132*v->scroll/(BAG_LOG_ENTRIES-BAG_LOG_ROWS),2,14,MINT);
    log_preview(a,250,126);
    snprintf(line,sizeof(line),"No. %02u",v->cursor+1);
    ui_center(250,181,line,SEA,PALE,false);
    menu_footer(a->female,"Left/right   Page",berry_log_seen(v,v->cursor)?"Info":"",true);
}

static void scan_time(unsigned period) {
    static const char *const names[]={"Morning","Day","Night"};
    int x=295,y=41;
    ui_right(x-13,y-4,names[period],DEEP,PAGE,false);
    if(period==IW_NITE) {
        round_rect(x-5,y-6,11,12,PALE);
        round_rect(x-1,y-8,10,12,DEEP);
        diamond(x+5,y-4,1,GILT);
    } else {
        bool dawn=period==IW_MORN;
        round_rect(x-4,y-4,9,dawn?6:9,dawn?RGB(0xff9e39):GILT);
        for(int j=-1;j<=1;j++)for(int k=-1;k<=(dawn?0:1);k++) {
            if(!j && !k)continue;
            int d=j && k?5:7;
            fill(x+j*d,y+k*d,1,1,GILT);
        }
        if(dawn) {fill(x-7,y+3,15,1,GILT);fill(x-4,y+5,9,1,PALE);}
    }
}

static void scan_portrait(uint16_t id,bool seen) {
    // Zero marks the transparent pixels during this blit. For an unknown
    // species keep the sprite outline and discard all identifying colors.
    int x=24,y=61,w=94,h=88;
    uint16_t grid=RGB(0x477582),water=RGB(0x396372);
    fill(x,y,w,h,0);
    monster_stamp(fb,id,false,x,y,w,h,0);
    for(int j=0;j<h;j++) {
        uint16_t *row=fb+320*(y+j)+x;
        int left=w,right=-1;
        for(int i=0;i<w;i++) {
            if(!row[i])row[i]=(i%12==11 || j%12==7)?grid:water;
            else if(!seen) {
                row[i]=TYPE;
                if(left==w)left=i;
                right=i;
            }
        }
        // Hide single-pixel holes left by transparent highlights.
        if(!seen)for(int i=left+1;i<right;i++)
            if(row[i-1]==TYPE && row[i+1]==TYPE)row[i]=TYPE;
    }
    for(int i=0;i<2;i++)for(int j=0;j<2;j++) {
        fill(x+i*(w-9),y+j*(h-2),9,2,MINT);
        fill(x+i*(w-2),y+j*(h-9),2,9,MINT);
    }
}

static void scan_items(uint16_t id,bool known) {
    fill(0,155,320,58,DEEP);
    if(!known) {
        ui_center(160,179,"No information.",DEEP,PALE,true);
        return;
    }
    const BdSpecies *species=bd_species(id);
    uint16_t first=species->item[0],second=species->item[1],drop=species->drop;
    if(!first || first==second) {first=second;second=0;}
    ui_left(17,163,"Drop",DEEP,MINT,false);
    ui_left(160,163,"Held",DEEP,MINT,false);
    fill(145,165,1,37,SKY_INK);
    member_name(17,183,123,drop?bag_display_name(drop):"None",DEEP,PAGE);
    member_name(160,second?176:183,146,first?bag_display_name(first):"None",DEEP,PAGE);
    if(second)member_name(160,192,146,bag_display_name(second),DEEP,PAGE);
}

static void scan_screen(const Adventure *a) {
    static const char *const method[POKESCAN_METHODS]={
        "Grass","Surf","Bamboo Rod","Good Rod","Super Rod","Headbutt","Rock Smash",
        "Falling stars","Lightningrod","Sky","Depths"
    };
    const KeyViews *v=&a->views;
    const char *where=v->submerged?"Underwater":v->area<AREAS?names[v->area]:"Indoors";
    menu_frame("Pokéscan",where,a->female);
    scan_time(v->period);
    if(!v->count) {
        ui_center(160,125,"No encounters",SEA,PALE,true);
        menu_footer(a->female,"","Time",true);
        return;
    }
    ui_left(16,36,method[v->method],DEEP,PAGE,true);
    char count[24];
    snprintf(count,sizeof(count),"%u / %u",v->cursor+1,v->count);
    ui_center(167,37,count,DEEP,MINT,false);
    uint16_t active=v->species[v->cursor];
    bool seen=dex_registered(&a->book,active,false);
    scan_portrait(active,seen);
    for(int j=0;j<3 && j+v->scroll<v->count;j++) {
        int row=v->scroll+j,y=63+29*j;
        uint16_t id=v->species[row];
        bool selected=row==v->cursor,known=dex_registered(&a->book,id,false);
        uint16_t bg=selected?GILT:SKY_INK;
        round_rect(136,y,166,25,bg);
        if(selected)choice_cursor(131,y+12);
        char name[FORM_LABEL_SIZE];
        member_name(146,y+6,129,known?form_label(id,name):"???",bg,selected?TYPE:known?PAGE:PALE);
        if(dex_registered(&a->book,id,true)) {
            int x=289,m=y+12;
            round_rect(x-5,m-5,11,11,INK);
            fill(x-3,m-4,7,3,CORAL);fill(x-3,m+2,7,2,PAGE);
            fill(x-1,m-1,3,3,PAGE);
        }
    }
    scan_items(active,seen || dex_registered(&a->book,active,true));
    menu_footer(a->female,"Left/right   Method","Time",true);
}
void hud_key_views(const Adventure *a,const Game *g,surface_t *frame) {
    (void)g;
    fb=frame->buffer;
    if(a->views.item==BAG_BERRY_LOG)log_screen(a);
    else scan_screen(a);
}
