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
    if(p->screen==PACK_MOVE_ITEM) {
        ui_left(22,36,"Move held item",DEEP,PAGE,true);
        ui_right(302,36,bag_display_name(p->held),DEEP,MINT,false);
    } else if(p->screen==PACK_ITEM || (p->screen==PACK_MEMBER && !p->battle &&
       !party_is_egg(party_peek(p->party,p->mon)))) {
        const PartyMon *raw=party_peek(p->party,p->mon);
        uint16_t held=party_item(raw);
        party_name(raw,name);
        ui_left(22,36,name,DEEP,PAGE,true);
        ui_right(302,36,held?bag_display_name(held):"No held item",DEEP,PALE,false);
    } else {
        ui_left(22,36,locked?"Send out a Pokemon":p->screen==PACK_SHARE?"Share HP with whom?":p->screen==PACK_SWAP?"Switch positions with whom?":
            p->battle?"In battle":"Your team",DEEP,PAGE,true);
        if(count)ui_right(302,36,"Held item",DEEP,PALE,false);
    }
    if(!count)ui_center(160,123,"Visit Professor Ivy to meet your first Pokemon.",SEA,PAGE,true);
    for(int i=0;i<count;i++) {
        const PartyMon *raw=party_peek(p->party,i);
        int y=55+26*i;
        bool sel=p->mon==i;
        uint16_t bg=sel?GILT:(p->screen==PACK_SWAP || p->screen==PACK_SHARE || p->screen==PACK_MOVE_ITEM) && p->origin==i?MINT:SEA;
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
    if(p->screen==PACK_MOVE_ITEM) {
        const PartyMon *target=party_peek(p->party,p->mon);
        const char *verb=p->origin==p->mon?"Cancel":party_item(target)?"Swap":"Give";
        menu_footer(female,"Choose a Pokémon",verb,true);
    } else if(p->screen==PACK_SHARE) {
        BattleMon m;
        pack_member_view(p,p->origin,&m);
        snprintf(info,sizeof(info),"Give %d HP",m.max_hp/5);
        menu_footer(female,info,"Share",true);
    } else menu_footer(female,!p->battle && p->screen==PACK_PARTY?"Z   Bag":"",count?"Select":"",!locked || p->screen==PACK_MEMBER);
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
// ManagePokemonMoves shows every slot alongside the selected move's data.
// A marks a source, then exchanges it with the destination. Mint remains
// on the original slot until the second A or a cancellation.
static void party_moves(const Pack *p,bool female,int pulse) {
    const PartyMon *raw=party_peek(p->party,p->mon);
    BattleMon m;
    party_read(raw,&m);
    char info[64],name[PARTY_NAME_SIZE];
    party_name(raw,name);
    snprintf(info,sizeof(info),"Lv. %d",m.level);
    menu_frame("MOVES",info,female);
    monster_stamp(fb,m.species,party_shiny(raw),13,30,26,22,m.hp?pulse:0);
    ui_left(45,36,name,DEEP,PAGE,true);
    bool moving=p->origin>=0;
    ui_right(302,36,moving?"Move where?":m.move[1]?"Choose a move":"Move info",DEEP,moving?GILT:PALE,true);
    for(int i=0;i<BD_MOVE_SLOTS;i++) {
        int y=57+38*i;
        bool selected=p->move==i;
        uint16_t bg=selected?GILT:p->origin==i?MINT:SEA;
        uint16_t ink=bg==SEA?PAGE:TYPE;
        if(bg!=SEA)round_rect(13,y,141,35,bg);
        if(selected)choice_cursor(9,y+17);
        const BdMove *mv=bd_move(m.move[i]);
        if(!mv) {ui_left(22,y+12,"---",bg,PALE,false);continue;}
        member_name(20,y+3,129,mv->name,bg,ink);
        type_badge(20,y+17,mv->type);
        snprintf(info,sizeof(info),"PP %u/%u",m.pp[i],party_pp_max(raw,i));
        ui_right(148,y+20,info,bg,ink,false);
    }
    fill(159,53,161,160,SKY_INK);
    const BdMove *mv=bd_move(m.move[p->move]);
    if(mv) {
        ui_left(169,62,move_class(mv),SKY_INK,MINT,true);
        move_values(mv,info,sizeof(info));
        ui_left(169,82,info,SKY_INK,PAGE,false);
        fill(169,99,137,1,RGB(0x667793));
        const char *text=info_move(mv->id);
        if(text)ui_paragraph(169,107,137,6,text,SKY_INK,PAGE,false);
        snprintf(info,sizeof(info),"PP Ups   %u / 3",raw->bytes[PM_PP+p->move]>>6);
        ui_left(169,195,info,SKY_INK,PALE,false);
    }
    menu_footer(female,moving?"Up / Down   Slot":"L / R   Member",moving?"Place":m.move[1]?"Move":"",true);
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
#include "forms.h"

// Keep custom nicknames prominent, including in the storage preview.
static const char *member_label(const BdSpecies *s,unsigned id,const char *nick,
                                char label[FORM_LABEL_SIZE]) {
    if(!s || strcmp(nick,s->name))return nick;
    return form_label(id,label);
}
static void trainer_memo(const PartyMon *raw,bool female) {
    PartyOrigin o=party_origin(raw);
    char line[32];
    ui_left(161,61,"Original Trainer",SKY_INK,PALE,false);
    int w=ui_left(161,76,o.name[0]?o.name:"Unknown",SKY_INK,PAGE,true);
    if(o.gender_known) {
        round_rect(165+w,75,14,14,PAGE);
        sex_icon(168+w,77,o.female);
    }
    snprintf(line,sizeof(line),"ID %05u",(unsigned)o.trainer);
    ui_right(302,61,line,SKY_INK,MINT,false);
    fill(161,96,141,1,RGB(0x667793));
    ui_left(161,104,o.hatched?"Hatched":"Met",SKY_INK,PALE,false);
    if(o.level)snprintf(line,sizeof(line),"Lv. %u",(unsigned)o.level);
    else strcpy(line,"Lv. ???");
    ui_right(302,104,line,SKY_INK,MINT,false);
    const char *place=encounter_met_name(o.location);
    ui_left(161,120,place,SKY_INK,PAGE,text_width(place,true)<=141);
    fill(161,140,141,1,RGB(0x667793));
    ui_left(161,149,"Poké Ball",SKY_INK,PALE,false);
    round_rect(160,166,143,34,DEEP);
    if(o.ball)bag_icon(o.ball,fb,164,171,1);
    const char *ball=o.ball?bag_display_name(o.ball):"Unknown";
    ui_left(193,177,ball,DEEP,o.ball?GILT:PALE,text_width(ball,true)<=104);
    menu_footer(female,"L/R  Member    Z  Moves   C-Up  Info","Cry",true);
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
        menu_bars("SUMMARY","",female);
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
    menu_bars(!p->detail && p->summary_page==SUMMARY_MEMO?"TRAINER MEMO":"SUMMARY",info,female);
    fill(14,35,3,12,GILT);
    char label[FORM_LABEL_SIZE];
    const char *title=member_label(s,m.species,name,label);
    bool sex=s && s->gender!=255 && m.species!=BD_NIDORAN_F && m.species!=BD_NIDORAN_M;
    int space=305-22-(s?type_width(s):0)-(party_shiny(raw)?14:5)-(sex?13:0);
    int w=ui_left(22,36,title,DEEP,PAGE,text_width(title,true)<=space);
    if(party_shiny(raw)) {diamond(28+w,41,3,GILT);w+=10;}
    if(sex && 22+w+14<=305-type_width(s)) {
        sex_icon(26+w,37,(raw->bytes[PM_FORM]&PARTY_FEMALE)!=0);
        w+=13;
    }
    if(s) {
        int x=305-type_width(s);
        if(strcmp(name,s->name)) {
            const char *species=form_label(m.species,label);
            if(22+w+text_width(species,false)+12<x)ui_right(x-6,37,species,DEEP,PALE,false);
            else if(22+w+text_width(s->name,false)+12<x)ui_right(x-6,37,s->name,DEEP,PALE,false);
        }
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
    if(p->summary_page==SUMMARY_MEMO) {trainer_memo(raw,female);return;}
    if(p->summary_page==SUMMARY_STATS) {
        // LoadBluePageIVsEVs puts Speed last. The record stores it fourth.
        static const char *const fields[]={"HP","Attack","Defense","Sp. Atk","Sp. Def","Speed"};
        static const uint8_t order[]={0,1,2,4,5,3};
        unsigned vals[]={m.max_hp,m.atk,m.def,m.spa,m.spd,m.spe};
        ui_left(160,61,"Nature",SKY_INK,PALE,false);
        ui_right(302,61,party_nature_name(m.nature),SKY_INK,PAGE,true);
        ui_left(160,78,"Exp. points",SKY_INK,PALE,false);
        snprintf(info,sizeof(info),"%u",(unsigned)m.exp);
        ui_right(302,78,info,SKY_INK,PAGE,false);
        fill(160,93,142,1,RGB(0x667793));
        ui_left(160,99,"Stat",SKY_INK,PALE,false);
        ui_right(241,99,"Value",SKY_INK,PALE,false);
        ui_right(274,99,"EV",SKY_INK,PALE,false);
        ui_right(302,99,"IV",SKY_INK,PALE,false);
        for(int k=0;k<6;k++) {
            int y=115+15*k;
            ui_left(160,y,fields[k],SKY_INK,PAGE,false);
            snprintf(info,sizeof(info),"%u",vals[k]);
            ui_right(241,y,info,SKY_INK,GILT,false);
            snprintf(info,sizeof(info),"%u",m.ev[order[k]]);
            ui_right(274,y,info,SKY_INK,PAGE,false);
            snprintf(info,sizeof(info),"%u",m.iv[order[k]]);
            ui_right(302,y,info,SKY_INK,MINT,false);
        }
        menu_footer(female,"L/R  Member    Z  Memo   C-Up  Info","Cry",true);
        return;
    }
    if(text_width(bd_ability_name(m.ability),false)<101)ui_left(161,61,"Ability",SKY_INK,PALE,false);
    ui_right(302,61,bd_ability_name(m.ability),SKY_INK,PAGE,false);
    const BagItem *it=bag_item(m.item);
    if(!it || text_width(bag_display_name(m.item),false)<94)ui_left(161,77,"Holding",SKY_INK,PALE,false);
    ui_right(302,77,it?bag_display_name(m.item):"None",SKY_INK,PAGE,false);
    fill(161,94,141,1,RGB(0x667793));
    for(int k=0;k<4;k++) {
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
    menu_footer(female,"L/R  Member    Z  Stats   C-Up  Info","Cry",true);
}
static const char *field_help(uint16_t move) {
    switch(move) {
        case BD_CUT:return "Cut down a small tree in your way.";
        case BD_FLY:return "Take to the sky from open ground.";
        case BD_SURF:return "Face the water to start surfing.";
        case BD_DIVE:return "Dive from dark water above a reef.";
        case BD_STRENGTH:return "Face a boulder to start pushing it.";
        case BD_FLASH:return "Light up a dark cave.";
        case BD_WATERFALL:return "Surf to the base of a waterfall to climb it.";
        case BD_WHIRLPOOL:return "Clear a whirlpool blocking your way.";
        case BD_DIG:return "Dig your way out of a cave.";
        case BD_TELEPORT:return "Return to the last Pokémon Center or home.";
        case BD_SOFTBOILED:case BD_MILK_DRINK:return "Give a teammate one fifth of your max HP.";
        case BD_HEADBUTT:return "Shake a tree to look for wild Pokémon.";
        case BD_ROCK_SMASH:return "Break a cracked rock in your way.";
        case BD_SWEET_SCENT:return "Attract wild Pokémon to your location.";
        case BD_DEFOG:return "Clear the fog until you leave the area.";
        case BD_ROCK_CLIMB:return "Face a rocky wall to climb up or down.";
        default:return "Return to the party menu.";
    }
}

// The right-hand list is separate from the move summary. A machine
// shortcut doesn't occupy a battle move slot or require teaching the move.
static void party_field(const Pack *p,bool female) {
    const PartyMon *mon=party_peek(p->party,p->mon);
    uint16_t moves[BAG_FIELD_MOVES+1];
    int count=bag_field_moves(p->bag,mon,party_count(p->party)>1,moves);
    moves[count++]=0; // Back
    char info[32],name[PARTY_NAME_SIZE],label[FORM_LABEL_SIZE];
    party_name(mon,name);
    unsigned species=party_species(mon);
    const BdSpecies *s=bd_species(species);
    snprintf(info,sizeof(info),"Lv. %u",mon->bytes[PM_LEVEL]);
    menu_bars("FIELD MOVES",info,female);
    fill(14,35,3,12,GILT);
    member_name(22,36,184,member_label(s,species,name,label),DEEP,PAGE);
    snprintf(info,sizeof(info),"%d / %d",p->choice+1,count);
    ui_right(303,36,info,DEEP,PALE,false);
    fill(0,163,149,50,SEA);
    fill(149,53,171,160,SKY_INK);
    ui_paragraph(14,169,124,3,field_help(moves[p->choice]),SEA,PAGE,false);
    enum { VISIBLE=7,STEP=21 };
    int first=p->choice-VISIBLE/2;
    if(first>count-VISIBLE)first=count-VISIBLE;
    if(first<0)first=0;
    if(count>VISIBLE) {
        int h=STEP*VISIBLE*VISIBLE/count;
        fill(308,60,3,STEP*VISIBLE,DEEP);
        fill(308,60+(STEP*VISIBLE-h)*first/(count-VISIBLE),3,h,MINT);
    }
    for(int i=first;i<count && i<first+VISIBLE;i++) {
        int y=60+(i-first)*STEP;
        bool current=i==p->choice;
        uint16_t bg=current?GILT:SKY_INK;
        if(current) {
            round_rect(155,y,148,20,bg);
            choice_cursor(151,y+10);
        }
        uint16_t id=moves[i];
        if(!id) {ui_left(165,y+5,"Back",bg,current?TYPE:PALE,true);continue;}
        member_name(165,y+5,94,bd_move(id)->name,bg,current?TYPE:PAGE);
        uint16_t disc=bag_field_disc(id);
        for(int j=0;j<BD_MOVE_SLOTS;j++)if(party_move_id(mon,j)==id)disc=0;
        if(!disc)ui_right(296,y+5,"Known",bg,current?TYPE:MINT,false);
        else {
            bool hm=disc>=BAG_HM_CUT;
            snprintf(info,sizeof(info),"%s%02d",hm?"HM":"TM",1+disc-(hm?BAG_HM_CUT:BAG_TM_FOCUS_PUNCH));
            ui_right(296,y+5,info,bg,current?TYPE:PALE,false);
        }
    }
    menu_footer(female,"C Left / Right   Rotate",moves[p->choice]?"Use":"",true);
}

// Both sides use the move data for this cartridge, including changed
// types, power and PP. The Bag description can be much shorter.
static void lesson_card(int x,uint16_t bg,const BdMove *move,const PartyMon *member,int slot) {
    if(!move)return;
    char line[60];
    member_name(x,63,136,move->name,bg,PAGE);
    type_badge(x,82,move->type);
    ui_right(x+136,85,move_class(move),bg,MINT,false);
    move_values(move,line,sizeof(line));
    ui_left(x,105,line,bg,PAGE,false);
    if(member) {
        unsigned pp=member->bytes[PM_PP+slot];
        snprintf(line,sizeof(line),"PP  %u/%u",(pp&63),party_pp_max(member,slot));
        char up[18];
        snprintf(up,sizeof(up),"PP Ups  %u",pp>>6);
        ui_right(x+136,122,up,bg,pp>>6?GILT:PALE,false);
    } else snprintf(line,sizeof(line),"PP  %u",move->pp);
    ui_left(x,122,line,bg,PAGE,false);
    fill(x,138,136,1,RGB(0x53678b));
    const char *text=info_move(move->id);
    if(text)ui_paragraph(x,145,136,5,text,bg,PAGE,false);
}
static void lesson_view(const Pack *p,bool female,int pulse) {
    static const char *const labels[]={
        "Can't learn","Egg","Already knows","HM moves only","Open slot","Can learn"
    };
    const PartyMon *raw=party_peek(p->party,p->mon);
    const BdMove *move=bd_move(bd_tm_move(p->machine));
    if(!move || !raw) {menu_frame("Teach a move","",female);return;}
    char name[PARTY_NAME_SIZE],line[64];
    bool choose=p->screen==PACK_TEACH;
    bool confirm=p->screen==PACK_FORGET;
    bool locked=bd_hm_move(party_move_id(raw,p->move));
    LessonStatus status=bag_lesson(p->bag,p->machine,raw);
    bool replace=status==LESSON_REPLACE;
    party_name(raw,name);
    menu_frame(bag_display_name(p->machine),choose?"Choose a Pokémon":name,female);
    fill(159,53,161,160,SKY_INK);
    fill(14,35,3,12,GILT);
    ui_left(170,36,"New move",DEEP,MINT,true);
    lesson_card(170,SKY_INK,move,NULL,0);
    if(choose) {
        ui_left(22,36,"Party",DEEP,PAGE,true);
        for(int i=0;i<party_count(p->party);i++) {
            const PartyMon *m=party_peek(p->party,i);
            LessonStatus s=i==p->mon?status:bag_lesson(p->bag,p->machine,m);
            int y=55+26*i;
            bool selected=i==p->mon;
            uint16_t bg=selected?GILT:SEA;
            if(selected) {
                round_rect(13,y,141,25,bg);
                choice_cursor(9,y+12);
            }
            party_stamp(m,17,y+1,26,23,pulse);
            party_name(m,name);
            member_name(48,y+1,102,s==LESSON_EGG?"Egg":name,bg,selected?TYPE:PAGE);
            uint16_t ink=s==LESSON_KNOWN?GILT:s==LESSON_REPLACE || s==LESSON_OPEN?MINT:PALE;
            ui_left(48,y+14,labels[s],bg,selected?TYPE:ink,false);
        }
        menu_footer(female,"Up / Down   Member",replace || status==LESSON_OPEN?"Check":"",true);
        return;
    }
    if(replace) {
        snprintf(line,sizeof(line),"Move %d / 4",p->move+1);
        ui_left(22,36,line,DEEP,PAGE,true);
        if(locked)ui_right(148,36,"HM",DEEP,GILT,true);
        lesson_card(14,SEA,bd_move(party_move_id(raw,p->move)),raw,p->move);
    } else {
        ui_left(22,36,"Open slot",DEEP,PAGE,true);
        party_stamp(raw,60,71,42,38,pulse);
        snprintf(line,sizeof(line),"Teach %s to %s?",move->name,name);
        ui_paragraph(18,122,126,5,line,SEA,PAGE,true);
    }
    if(confirm) {
        const BdMove *old=bd_move(p->forget);
        round_rect(24,136,272,68,DEEP);
        round_rect(26,138,268,64,PAGE);
        snprintf(line,sizeof(line),"Forget %s?",old?old->name:"this move");
        ui_left(39,147,line,PAGE,TYPE,text_width(line,true)<=240);
        if(raw->bytes[PM_PP+p->move]>>6)ui_left(39,176,"Lose PP Ups",PAGE,TANGERINE,false);
        bag_yes_no(170,p->choice);
        menu_footer(female,"Left / Right   Choose","OK",true);
    } else menu_footer(female,!replace?"":locked?"HM move   Locked":"Up / Down   Move",
                       !replace?"Teach":locked?"":"Forget",true);
}

static void menu_notice(const char *message) {
    round_rect(29,158,262,38,DEEP);
    round_rect(31,160,258,34,PAGE);
    if(text_width(message,false)>244)ui_paragraph(38,165,244,2,message,PAGE,TYPE,false);
    else ui_center(160,171,message,PAGE,TYPE,text_width(message,true)<=244);
}

static void pack_overlay(const Pack *p) {
    if(p->screen==PACK_ACTION || p->screen==PACK_MEMBER || p->screen==PACK_ITEM) {
        const char *labels[PACK_CHOICES];
        int n=pack_choices(p,labels);
        command_list(p->storage?13:203,203-18*n,97,labels,n,p->choice);
    }
    if(p->notice)menu_notice(p->notice);
}
void hud_pack(const Pack *p,bool female,float now,surface_t *frame) {
    fb=CachedAddr(frame->buffer);
    chart=NULL;
    int pulse=((int)(now*3))&1;
    if(p->screen==PACK_SUMMARY || p->screen==PACK_FIELD_MENU) {
        scene_preview(party_peek(p->party,p->mon),now,p->yaw,frame);
        if(p->screen==PACK_FIELD_MENU)party_field(p,female);
        else party_summary(p,female);
    }
    else if(p->screen==PACK_TEACH || p->screen==PACK_COMPARE || p->screen==PACK_FORGET)
        lesson_view(p,female,pulse);
    else if(p->screen==PACK_MOVES)party_moves(p,female,pulse);
    else if(p->screen>=PACK_PARTY)party_roster(p,female,pulse);
    else display_bag(p,female,pulse);
    pack_overlay(p);
    data_cache_writeback_invalidate_all();
    fb=frame->buffer;
}
