// IslandWalker data/pc/theme_names.asm, in the save's theme order. The
// middle 18 colors share the move/summary art, including sparse type IDs.
static const uint8_t box_types[]={
    BD_NORMAL,BD_FIGHTING,BD_FLYING,BD_POISON,BD_GROUND,BD_ROCK,BD_BUG,
    BD_GHOST,BD_STEEL,BD_FIRE,BD_WATER,BD_GRASS,BD_ELECTRIC,BD_PSYCHIC_TYPE,
    BD_ICE,BD_DRAGON,BD_DARK,BD_FAIRY
};
static const char *box_theme(unsigned id) {
    static const char *const names[]={
        "Pokédex","Gear Blue","Gear Pink","Pack Blue","Pack Pink","Card Blue","Card Pink",
        "Crystal","Gold","Silver","Orange"
    };
    if(id>=7 && id<25)return bd_type_name(box_types[id-7]);
    return names[id<7?id:id<BOX_THEME_COUNT?id-18:0];
}
static uint16_t box_accent(unsigned id) {
    static const uint16_t pens[]={
        RGB(0xf55b68),RGB(0x4b9ed4),RGB(0xf58bc8),RGB(0x236ccb),
        RGB(0xd84576),RGB(0x75d6dd),RGB(0xffb2ae),RGB(0x5ae3ee),
        RGB(0xffcb39),RGB(0xc0d2e1),RGB(0xff8437)
    };
    if(id>=7 && id<25)return type_emblem(box_types[id-7])->pen[0];
    return pens[id<7?id:id<BOX_THEME_COUNT?id-18:0];
}
static uint16_t box_wash(uint16_t color,int shade) {
    // Darken in five-bit channels. Keep the icon silhouette clear at night.
    return (uint16_t)((((color>>11)*shade+23)>>3)<<11 |
           ((((color>>6&31)*shade+38)>>3)<<6) |
           ((((color>>1&31)*shade+65)>>3)<<1) | 1);
}

static void desk_rename(const Adventure *a) {
    const PcBrowse *v=&a->records.pc;
    char name[BOX_NAME_SIZE];
    boxes_name(&a->boxes,a->boxes.active,name);
    desk_frame(a,"Rename Box",name);
    ui_left(14,36,"New name",DEEP,PALE,true);
    int n=(int)strlen(v->name);
    for(int i=0;i<BOX_NAME_SIZE-1;i++) {
        int x=112+21*i;
        fill(x,48,16,2,n==i?GILT:SEA);
        if(i<n) {
            char slot[]={v->name[i],0};
            ui_center(x+8,34,slot,DEEP,PAGE,true);
        }
    }
    for(int i=0;i<STORY_COLUMNS*STORY_ROWS;i++) {
        int x=14+(i%STORY_COLUMNS)*33,y=57+(i/STORY_COLUMNS)*19;
        char ch=story_letter(i),label[]={ch,0};
        bool on=v->cursor==i;
        uint16_t bg=on?GILT:i<26?SKY_INK:DEEP;
        round_rect(x,y,29,17,bg);
        if(ch==' ')fill(x+9,y+12,11,1,on?TYPE:PALE);
        else ui_center(x+14,y+3,label,bg,on?TYPE:i>=52?MINT:PAGE,true);
    }
    menu_footer(a->female,n?"Start  Save    Z  Cancel    B  Delete":"Choose a letter    Z  Cancel","Type",!n);
}

static void desk_jump_box(const Adventure *a) {
    const Boxes *pc=&a->boxes;
    int at=a->records.pc.cursor;
    char name[BOX_NAME_SIZE],detail[40];
    boxes_name(pc,at,name);
    desk_frame(a,"Jump to Box",box_theme(pc->theme[at]));
    ui_left(14,36,name,DEEP,PAGE,true);
    snprintf(detail,sizeof(detail),"%u / %d   stored",boxes_count(pc,at),BOX_CAPACITY);
    ui_right(306,37,detail,DEEP,MINT,false);
    for(int i=0;i<BOX_COUNT;i++) {
        int x=12+(i%6)*50,y=56+(i/6)*31;
        uint16_t color=box_accent(pc->theme[i]),bg=i==at?GILT:box_wash(color,3);
        round_rect(x,y,46,28,bg);
        fill(x+3,y+1,40,3,color);
        snprintf(detail,sizeof(detail),"%02d",i+1);
        ui_center(x+23,y+6,detail,bg,i==at?TYPE:PAGE,true);
        fill(x+3,y+21,40,3,DEEP);
        fill(x+3,y+21,2*boxes_count(pc,i),3,i==at?MINT:color);
        if(i==at)choice_cursor(x-2,y+13);
        if(i==pc->active)diamond(x+39,y+10,3,i==at?TYPE:GILT);
    }
    menu_footer(a->female,"Bars show box capacity","Jump",true);
}

// The PC holds a snapshot until the farewell is acknowledged. This keeps
// the portrait and nickname correct even after the party has shifted.
static void desk_research(const Adventure *a,surface_t *surface) {
    const PcBrowse *v=&a->records.pc;
    const PartyMon *mon=&v->ivy.mon;
    bool done=v->panel==PC_FAREWELL;
    uint16_t id=party_species(mon);
    char nick[PARTY_NAME_SIZE],title[40],label[FORM_LABEL_SIZE],line[44];
    party_name(mon,nick);
    scene_preview(mon,a->seconds,0,surface);
    menu_bars("Professor Ivy","Research",a->female);
    desk_icon(a);
    snprintf(title,sizeof(title),"Lv. %d    %s",mon->bytes[PM_LEVEL],nick);
    int w=ui_left(15,36,title,DEEP,PAGE,true);
    if(party_shiny(mon))diamond(21+w,41,3,GILT);
    const char *species=form_label(id,label);
    if(strcmp(nick,species))ui_right(304,37,species,DEEP,MINT,false);
    else {
        const BdSpecies *s=bd_species(id);
        if(s)show_types(305-type_width(s),34,s);
    }
    fill(0,163,149,50,SEA);
    fill(149,53,171,160,SKY_INK);
    if(v->ivy.reward) {
        ui_left(14,167,done?"Ivy sent you":"Research gift",SEA,PALE,false);
        bag_icon(v->ivy.reward,fb,11,181,1);
        ui_paragraph(40,185,105,2,bag_display_name(v->ivy.reward),SEA,PAGE,false);
    } else ui_center(74,183,"No gift",SEA,PALE,false);
    if(done) {
        ui_left(162,80,"Sent to Professor Ivy",SKY_INK,MINT,true);
        ui_left(162,98,"for research.",SKY_INK,PAGE,true);
        snprintf(line,sizeof(line),"Goodbye, %s!",nick);
        member_name(162,142,145,line,SKY_INK,PAGE);
        menu_footer(a->female,"","OK",false);
        return;
    }
    ui_left(162,71,"Really send",SKY_INK,PAGE,true);
    snprintf(line,sizeof(line),"%s to Ivy?",nick);
    member_name(162,89,145,line,SKY_INK,PAGE);
    ui_left(162,118,"This is permanent.",SKY_INK,GILT,false);
    for(int i=0;i<2;i++) {
        int x=162+74*i;
        bool pick=v->cursor==i;
        uint16_t color=pick?GILT:SEA;
        round_rect(x,164,67,25,color);
        ui_center(x+33,171,i?"Yes":"No",color,pick?INK:PAGE,true);
    }
    menu_footer(a->female,"Left / Right   Choose",v->cursor?"Send":"Cancel",true);
}
