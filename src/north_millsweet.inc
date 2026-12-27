#include "north_tank.inc"

// InterfaceText1648..1679. Keep the index on the stored form byte, not
// the species slot, so trading, depositing and renaming do not reorder it.
const char *jump_name(unsigned form) {
    static const char *const names[]={
        "Plain","Skelly","Calico Or/White","Calico Or/Wh/Bl","Calico White/Or","Calico Or/Gold",
        "Orange Two-Tone","Orange Orca","Orange Dapple","Pink Two-Tone","Pink Orca","Pink Dapple",
        "Grey Diamond","Grey Bubble","Grey Patches","Purple Bubbles","Purple Diamonds","Purple Patches",
        "Apricot Tiger","Apricot Zebra","Apricot Stripes","Brown Tiger","Brown Zebra","Brown Stripes",
        "Orange Forehead","Orange Mask","Black Forehead","Black Mask","Saucy Blue","Blue Raindrops",
        "Saucy Violet","Violet Raindrops"
    };
    _Static_assert(IS_COUNT(names)==PARTY_FORM_MASK+1,"Jump Dex patterns");
    return names[form&PARTY_FORM_MASK];
}
static void jump_research(Adventure *a) {
    NorthStory *n=&a->north;
    north_record(a);
    if(!(n->jobs&N_DEX)) {ask(a,ISLE_MillsweetLabQuackenpokerText1,N_DEX_GIVE);return;}
    int caught=north_patterns(n->caught);
    for(int i=0;i<4;i++)if(caught>=8*(i+1) && !(n->awards&(1<<i))) {
        a->story.offer=i;
        tell(a,ISLE_MillsweetLabQuackenpokerText25+i,N_REWARD);
        return;
    }
    tell(a,caught<32?ISLE_MillsweetLabQuackenpokerText2:ISLE_MillsweetLabQuackenpokerText3,END_ISLE);
}
static void millsweet_reward(Adventure *a,Game *g,int index) {
    static const uint16_t items[]={BAG_MAX_LURE,BAG_PEARL_STRING,BAG_EXP_CANDY_XL,BAG_TM_HYPER_BEAM,
                                   BAG_RARE_CANDY,BAG_PP_MAX,BAG_TM_FACADE};
    if((unsigned)index>=IS_COUNT(items) || (a->north.awards&(1<<index)))return;
    if(!bag_add(&a->bag,items[index],1)) {
        tell(a,ISLE_MillsweetLabNoRoomText,END_ISLE);return;
    }
    a->north.awards|=1<<index;
    gift_text(a,g,items[index],index==3?N_MORE:index>=4?N_ANGLER_THANKS:END_ISLE);
    if(index==3 || index==6)g->sfx=SFX_GET_TM;
}
static void tank_menu(Adventure *a) {
    Story *s=&a->story;
    PartyMon raw;
    BattleMon m;
    if(!tank_read(&a->north,&raw,&m)) {tell(a,ISLE_IncubatorCorruptText,END_ISLE);return;}
    char label[76];
    snprintf(label,sizeof(label),"Magikarp     Lv. %u\n%s",m.level,jump_name(raw.bytes[PM_FORM]));
    caption(a,NULL,label,N_MANAGE,false);s->options=0;
    option(s,"Withdraw",1);option(s,"Check",2);option(s,"Feed",3);option(s,"Exit",0);
}
static void tank_berries(Adventure *a,int first) {
    Story *s=&a->story;
    caption(a,NULL,"Choose a Berry for Magikarp.",N_FEED,false);s->options=0;
    int n=bag_count(&a->bag,BAG_BERRIES);
    for(int i=first;i<n;i++) {
        uint16_t id=bag_id(&a->bag,BAG_BERRIES,i);
        if(id<BAG_PECHA_BERRY || id>BAG_PINKAN_BERRY)continue;
        // A large supply can span several 99-count stacks. Display its
        // total once, matching bag_remove()'s choice of the first stack.
        int k=0;
        while(k<i && bag_id(&a->bag,BAG_BERRIES,k)!=id)k++;
        if(k<i)continue;
        if(s->options==5) {option(s,"Next page",NORTH_MORE|i);break;}
        char label[28];
        snprintf(label,sizeof(label),"%.17s  x%u",bag_display_name(id),(unsigned)(uint16_t)bag_quantity(&a->bag,id));
        option(s,label,id);
    }
    if(first && s->options<6)option(s,"First page",NORTH_MORE);
    if(!s->options) {caption(a,NULL,"You don't have any Berries.",N_TANK_MENU,false);return;}
    option(s,"Cancel",0);
}
static void tank_action(Adventure *a,Game *g,unsigned id) {
    NorthStory *n=&a->north;
    if(id==1) {
        IslandLine line=tank_withdraw(a);
        if(line==ISLE_IncubatorWithdrawnText) {
            island_cast(a,g);g->cry=BD_MAGIKARP;
        }
        tell(a,line,line==ISLE_IncubatorPartyFullText?N_TANK_MENU:END_ISLE);
    } else if(id==2) {
        PartyMon raw;
        BattleMon m;
        if(!tank_read(n,&raw,&m)) {tell(a,ISLE_IncubatorCorruptText,END_ISLE);return;}
        char info[96];
        int inches=north_inches(&m);
        snprintf(info,sizeof(info),"%s nature     Lv. %u\nSize  %d ft %d in",party_nature_name(m.nature),m.level,inches/12,inches%12);
        caption(a,NULL,info,N_TANK_MENU,false);
    } else if(id==3)tank_berries(a,0);
}
static void angler_offer(Adventure *a) {
    NorthStory *n=&a->north;
    if(n->jobs&N_ANGLER)for(int i=0;i<party_count(&a->party);i++)if(north_fish(party_peek(&a->party,i))) {
        tell(a,ISLE_MagikarpLengthRaterText_YouHaveAMagikarp,N_APPRAISE);return;
    }
    n->jobs|=N_ANGLER;
    tell(a,ISLE_MagikarpLengthRaterText_WorldsLargestMagikarp,END_ISLE);
}
static void angler_measure(Adventure *a,int slot) {
    const PartyMon *raw=party_peek(&a->party,slot);
    if(!raw) {tell(a,ISLE_MagikarpLengthRaterText_Refused,END_ISLE);return;}
    if(!north_fish(raw)) {tell(a,ISLE_MagikarpLengthRaterText_NotMagikarp,END_ISLE);return;}
    BattleMon m;
    party_read(raw,&m);
    NorthStory *n=&a->north;
    int size=north_inches(&m);
    bool record=size>n->best;
    if(record) {n->best=size;memcpy(n->ot,raw->ot,sizeof(n->ot));}
    a->story.offer=size;
    char line[90];
    snprintf(line,sizeof(line),"Let me measure that Magikarp.\nHm, it measures %d ft %d in.%s",size/12,size%12,record?" A new record!":"");
    caption(a,"Angler",line,N_COMPARE,false);
}
static bool millsweet_talk(Adventure *a,Game *g,int room,int obj,bool bg) {
    Story *s=&a->story;
    NorthStory *n=&a->north;
    if(room==ROOM_MAGIKARP_HOUSE) {
        if(bg)tell(a,ISLE_PictureBookshelfText,END_ISLE);
        else if(obj==1)angler_offer(a);
        else return false;
    } else if(!bg && obj==1)jump_research(a);
    else if(!bg && (obj==2 || obj==3)) {
        g->cry=BD_MAGIKARP;
        tell(a,ISLE_MillsweetLabMagikarpText,END_ISLE);
    } else if((bg && (obj==1 || obj==2)) || obj==4) {
        north_record(a);
        if(north_patterns(n->caught)<32)tell(a,ISLE_MillsweetLabTankText,END_ISLE);
        else if(!(n->jobs&N_INCUBATOR))north_pause(s,g,N_INCUBATE,s->hero.x>10.5f?1.06f:.8f);
        else if(!north_occupied(n))ask(a,ISLE_IncubatorDepositText,N_FISH);
        else tank_menu(a);
    } else return false;
    return true;
}
static void millsweet_answer(Adventure *a,Game *g,int action,int choice) {
    Story *s=&a->story;
    NorthStory *n=&a->north;
    unsigned id=(unsigned)choice<s->options?s->values[choice]:0;
    switch(action) {
    case N_POND_TOGGLE:
        if(!choice) {
            n->jobs^=N_NORMAL_FISHING;
            tell(a,n->jobs&N_NORMAL_FISHING?ISLE_MillsweetNormalFishingText:ISLE_MillsweetPondFishingText,END_ISLE);
        }
        break;
    case N_DEX_GIVE:
        if(!choice) {
            n->jobs|=N_DEX;g->sound=GOT;
            tell(a,ISLE_PlayerReceivedJumpDexText,N_DEX_REGISTER);
        }
        break;
    case N_DEX_REGISTER:tell(a,ISLE_MillsweetLabQuackenpokerText2,END_ISLE);break;
    case N_REWARD:case N_PRIZE:millsweet_reward(a,g,s->offer);break;
    case N_MORE:tell(a,ISLE_MillsweetLabQuackenpokerText3,END_ISLE);break;
    case N_INCUBATE:
        north_face(s,1);tell(a,ISLE_MillsweetLabIncubatorIntroText,N_TANK);break;
    case N_TANK:
        n->jobs|=N_INCUBATOR;
        north_pause(s,g,N_EXIT,s->hero.x>10.5f?1.06f:.8f);break;
    case N_EXIT:island_cast(a,g);s->hero.dir=UP;break;
    case N_FISH:
        if(!choice) {
            if(party_count(&a->party)<2)tell(a,ISLE_IncubatorLastMonText,END_ISLE);
            else {
                tell(a,ISLE_IncubatorChooseMonText,N_DEPOSIT);
                north_choose(a,NULL,NULL,N_DEPOSIT);
            }
        }
        break;
    case N_DEPOSIT: {
        IslandLine line=tank_deposit(a,id);
        if(line==ISLE_IncubatorDepositedText) {island_cast(a,g);g->cry=BD_MAGIKARP;}
        tell(a,line,END_ISLE);break;
    }
    case N_MANAGE:tank_action(a,g,id);break;
    case N_TANK_MENU:tank_menu(a);break;
    case N_FEED:
        if(!id)tank_menu(a);
        else if(id&NORTH_MORE)tank_berries(a,id&~NORTH_MORE);
        else {
            IslandLine line=tank_feed(a,id);
            if(line==ISLE_IncubatorGrewText || line==ISLE_IncubatorLovedText)g->sfx=SFX_STAT_UP;
            tell(a,line,N_TANK_MENU);
        }
        break;
    case N_APPRAISE:north_choose(a,"Angler","Which Magikarp should I measure?",N_MEASURE);break;
    case N_MEASURE:angler_measure(a,id);break;
    case N_COMPARE:
        for(int i=0;i<3;i++)if(s->offer>=48+24*i && !(n->awards&(16<<i))) {
            s->offer=4+i;
            tell(a,i==2?ISLE_MagikarpLengthRaterText_Huge:ISLE_MagikarpLengthRaterText_Memento,N_PRIZE);
            return;
        }
        tell(a,ISLE_MagikarpLengthRaterText_Tiers,END_ISLE);break;
    case N_ANGLER_THANKS:tell(a,ISLE_MagikarpLengthRaterText_Bonus,END_ISLE);break;
    }
}
