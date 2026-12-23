// IslandWalker's gfx/font/font_battle_extra.png and battle/expbar.png use
// alternating columns at native resolution. Retain its 5-bit palettes.
static void ribbed(int x,int y,int w,int h,int value,int max,bool xp) {
    int n=max>0?(int)((long long)value*(w-2)/max):0;
    if(n<=0 && value>0)n=1;
    if(n>w-2)n=w-2;
    int zone=xp?3:value*5<=max?2:value*2<=max?1:0;
#define IW_TONE(r,g,b) ((r)<<11|(g)<<6|(b)<<1|1)
    static const uint16_t tones[4][2]={
        {IW_TONE(0,19,0), IW_TONE(0,23,0)},
        {IW_TONE(27,21,0), IW_TONE(31,25,0)},
        {IW_TONE(23,0,0), IW_TONE(31,0,0)},
        {IW_TONE(31,16,4), IW_TONE(31,22,10)}
    };
#undef IW_TONE
    fill(x,y,w,h,RGB(0x122036));
    for(int j=1;j<h-1;j++) {
        uint16_t *dst=fb+(y+j)*320+x+1;
        for(int i=0;i<n;i++)dst[i]=tones[zone][i&1];
        for(int i=n;i<w-2;i++)dst[i]=RGB(0xafbfce);
    }
}
static int xp_meter(int x,int y,int w,const BattleMon *m) {
    int lo=bd_xp(m->species,m->level);
    int hi=m->level<100?(int)bd_xp(m->species,m->level+1):lo;
    int left=hi>(int)m->exp?hi-(int)m->exp:0;
    ribbed(x,y,w,4,hi>lo?(int)m->exp-lo:1,hi>lo?hi-lo:1,true);
    return left;
}
static void party_roster(const Pack *p,bool female,int pulse) {
    int count=party_count(p->party);
    bool locked=p->battle && p->battle->phase==BATTLE_SWITCH_REQUIRED;
    char info[64],name[PARTY_NAME_SIZE];
    snprintf(info,sizeof(info),"%d / %d",count,PARTY_CAPACITY);
    menu_frame("PARTY",info,female);
    fill(14,35,3,12,GILT);
    ui_left(22,36,locked?"Send out a Pokemon":p->screen==PACK_SHARE?"Share HP with whom?":p->screen==PACK_SWAP?"Switch positions with whom?":
        p->battle?"In battle":"Your team",DEEP,PAGE,true);
    if (count)ui_right(302,36,"Held item",DEEP,PALE,false);
    else ui_center(160,123,"Visit Professor Ivy to meet your first Pokemon.",SEA,PAGE,true);
    for(int i=0;i<count;i++) {
        const PartyMon *raw=party_peek(p->party,i);
        int y=55+26*i;
        bool sel=p->mon==i;
        uint16_t bg=sel?GILT:(p->screen==PACK_SWAP || p->screen==PACK_SHARE) && p->origin==i?MINT:SEA;
        uint16_t ink=bg==SEA?PAGE:TYPE;
        if(bg!=SEA)round_rect(17,y,288,25,bg);
        if(sel)choice_cursor(11,y+12);
        if(party_is_egg(raw)) {
            party_stamp(raw,20,y+1,26,23,pulse);
            ui_left(49,y+7,"Egg",bg,ink,true);
            continue;
        }
        BattleMon m;
        pack_member_view(p,i,&m);
        party_name(raw,name);
        monster_stamp(fb,m.species,party_shiny(raw),20,y+1,26,23,m.hp?pulse:0);
        member_name(49,y+1,68,name,bg,ink);
        if(party_shiny(raw))diamond(121,y+6,3,CORAL);
        snprintf(info,sizeof(info),"Lv. %d   %s",m.level,pack_status(&m));
        ui_left(49,y+15,info,bg,ink,false);
        snprintf(info,sizeof(info),"%d / %d",m.hp,m.max_hp);
        ui_right(196,y+3,info,bg,ink,false);
        ribbed(126,y+15,70,6,m.hp,m.max_hp,false);
        if(m.item) {
            const BagItem *it=bag_item(m.item);
            bag_icon(m.item,fb,201,y,1);
            const char *label=it?bag_display_name(m.item):"Unknown";
            if(text_width(label,false)>78)ui_paragraph(225,y+1,78,2,label,bg,ink,false);
            else ui_left(225,y+8,label,bg,ink,false);
        } else ui_left(230,y+8,"None",bg,bg==SEA?PALE:TYPE,false);
    }
    if(p->screen==PACK_SHARE) {
        BattleMon m;
        pack_member_view(p,p->origin,&m);
        snprintf(info,sizeof(info),"Give %d HP",m.max_hp/5);
        menu_footer(female,info,"Share",true);
    } else menu_footer(female,p->battle?"":"Z   Bag",count?"Select":"",!locked);
}
// Both the Summary and Fight panels use the same source descriptions.
// Only one string is fetched from the cartridge for each selection.
static const char *move_class(const BdMove *mv) {
    return mv->category==BD_STATUS?"Status":mv->category==BD_PHYSICAL?"Physical":"Special";
}
static void move_values(const BdMove *mv,char *line,size_t n) {
    char power[8]="--",hit[8]="--";
    if(mv->power>1)snprintf(power,sizeof(power),"%d",mv->power);
    if(!(mv->flags&BD_MOVE_ALWAYS_HIT) && mv->accuracy)
        snprintf(hit,sizeof(hit),"%d%%",mv->accuracy);
    snprintf(line,n,"Power  %s     Acc.  %s",power,hit);
}
static void summary_info(const Pack *p,const BattleMon *m,bool female) {
    const BdMove *mv=p->topic?bd_move(m->move[p->topic-1]):NULL;
    const char *text=mv?info_move(mv->id):info_ability(m->ability);
    const char *name=mv?mv->name:bd_ability_name(m->ability);
    ui_left(161,62,mv?"Move":"Ability",SKY_INK,PALE,false);
    for(int i=0;i<5;i++)if(!i || m->move[i-1])
        fill(251+11*i,65,8,3,i==p->topic?GILT:SEA);
    ui_left(161,79,name,SKY_INK,PAGE,text_width(name,true)<143);
    int y=96;
    if(mv) {
        char values[52];
        type_badge(161,y-2,mv->type);
        ui_left(239,y+1,move_class(mv),SKY_INK,MINT,false);
        move_values(mv,values,sizeof(values));
        ui_left(161,y+14,values,SKY_INK,PALE,false);
        y+=30;
    }
    fill(161,y,140,1,RGB(0x667793));
    if(text)ui_paragraph(161,y+7,141,5,text,SKY_INK,PAGE,false);
    menu_footer(female,"Up / Down   Info    L/R  Member","Cry",true);
}
static void party_summary(const Pack *p,bool female) {
    int i=p->mon;
    const PartyMon *raw=party_peek(p->party,i);
    if (!raw)return;
    if(party_is_egg(raw)) {
        // EggStatsScreen in engine/pokemon/stats_screen.asm uses the
        // remaining cycles in the happiness byte, with four messages.
        unsigned cycles=raw->bytes[PM_HAPPINESS];
        const char *status=cycles<6?"It's making sounds inside. It's going to hatch soon!":
            cycles<11?"It moves around inside sometimes. It must be close to hatching.":
            cycles<41?"Wonder what's inside? It needs more time, though.":
            "This Egg needs a lot more time to hatch.";
        menu_frame("SUMMARY","",female);
        fill(14,35,3,12,GILT);
        ui_left(22,36,"Egg",DEEP,PAGE,true);
        fill(0,163,149,50,SEA);
        fill(149,53,171,160,SKY_INK);
        ui_left(163,76,"Egg watch",SKY_INK,GILT,true);
        ui_paragraph(163,98,140,7,status,SKY_INK,PAGE,true);
        menu_footer(female,"L / R   Change member","",true);
        return;
    }
    char info[64],name[PARTY_NAME_SIZE];
    BattleMon m;
    pack_member_view(p,i,&m);
    const BdSpecies *s=bd_species(m.species);
    party_name(raw,name);
    snprintf(info,sizeof(info),"Lv. %d   %s",m.level,pack_status(&m));
    menu_frame("SUMMARY",info,female);
    fill(14,35,3,12,GILT);
    int w=ui_left(22,36,name,DEEP,PAGE,true);
    if(party_shiny(raw)) {diamond(28+w,41,3,GILT);w+=10;}
    if(s) {
        int x=305-type_width(s);
        if(strcmp(name,s->name) && 22+w+text_width(s->name,false)+12<x)
            ui_right(x-6,37,s->name,DEEP,PALE,false);
        show_types(x,34,s);
    }
    fill(0,163,149,50,SEA);
    fill(149,53,171,160,SKY_INK);
    snprintf(info,sizeof(info),"HP   %d / %d",m.hp,m.max_hp);
    ui_left(15,166,info,SEA,PAGE,false);
    ribbed(15,179,120,6,m.hp,m.max_hp,false);
    int need=xp_meter(15,188,120,&m);
    snprintf(info,sizeof(info),"Next level   %d Exp.",need);
    ui_left(15,197,info,SEA,PALE,false);
    if(p->detail) {summary_info(p,&m,female);return;}
    if(text_width(bd_ability_name(m.ability),false)<101)ui_left(161,61,"Ability",SKY_INK,PALE,false);
    ui_right(302,61,bd_ability_name(m.ability),SKY_INK,PAGE,false);
    const BagItem *it=bag_item(m.item);
    if(!it || text_width(bag_display_name(m.item),false)<94)ui_left(161,77,"Holding",SKY_INK,PALE,false);
    ui_right(302,77,it?bag_display_name(m.item):"None",SKY_INK,PAGE,false);
    fill(161,94,141,1,RGB(0x667793));
    if(p->stats) {
        const char *const fields[]={"Attack","Defense","Sp. Atk","Sp. Def","Speed","Exp. points"};
        unsigned vals[]={m.atk,m.def,m.spa,m.spd,m.spe,m.exp};
        for(int k=0;k<6;k++) {
            snprintf(info,sizeof(info),"%u",vals[k]);
            ui_left(161,102+17*k,fields[k],SKY_INK,PAGE,true);
            ui_right(302,102+17*k,info,SKY_INK,GILT,true);
        }
    } else for(int k=0;k<4;k++) {
        const BdMove *mv=bd_move(m.move[k]);
        int y=98+28*k;
        const char *name=mv?mv->name:"-";
        ui_left(161,y,name,SKY_INK,PAGE,true);
        if(mv) {
            type_badge(161,y+12,mv->type);
            snprintf(info,sizeof(info),"PP   %d / %d",m.pp[k],party_pp_max(raw,k));
            ui_right(303,y+15,info,SKY_INK,m.pp[k]?GILT:RGB(0xff8d7d),false);
        }
    }
    menu_footer(female,p->stats?"L/R  Member    Z  Moves   C-Up  Info":"L/R  Member    Z  Stats   C-Up  Info","Cry",true);
}
void hud_pack(const Pack *p,bool female,float now,surface_t *frame) {
    fb=CachedAddr(frame->buffer);
    chart=NULL;
    int pulse=((int)(now*3))&1;
    if(p->screen==PACK_SUMMARY) {
        scene_preview(party_peek(p->party,p->mon),now,p->yaw,frame);
        party_summary(p,female);
    }
    else if(p->screen>=PACK_PARTY)party_roster(p,female,pulse);
    else display_bag(p,female,pulse);
    if(p->screen==PACK_ACTION || p->screen==PACK_MEMBER) {
        const char *labels[PACK_CHOICES];
        int n=pack_choices(p,labels);
        command_list(199,203-18*n,101,labels,n,p->choice);
    }
    if(p->notice) {
        round_rect(29,158,262,38,DEEP);
        round_rect(31,160,258,34,PAGE);
        ui_center(160,171,p->notice,PAGE,TYPE,true);
    }
    data_cache_writeback_invalidate_all();
    fb=frame->buffer;
}
