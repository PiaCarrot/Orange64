// Island side quests. A transaction always checks the receiving pocket
// before taking an item, money or an unrepeatable event from the player.
static bool shop_one(Adventure *a,Game *g,bool yes,bool farm) {
    uint16_t item=farm?BAG_MOOMOO_MILK:BAG_SPIDER_SILK;
    unsigned price=farm?800:500;
    if(!yes)tell(a,farm?ISLE_MikanRanchMooMooSellerRefusedText:ISLE_MikanGrannyRefusedText,END_ISLE);
    else if(a->rewards.money<price)
        tell(a,farm?ISLE_MikanRanchMooMooSellerNotEnoughMoneyText:ISLE_MikanGrannyNotEnoughMoneyText,END_ISLE);
    else if(!bag_add(&a->bag,item,1))
        tell(a,farm?ISLE_MikanRanchMooMooSellerNoRoomText:ISLE_MikanGrannyNoRoomText,END_ISLE);
    else {
        a->rewards.money-=price;
        g->sfx=SFX_TRANSACTION;
        tell(a,farm?ISLE_MikanRanchMooMooSellerThankYouText:ISLE_MikanGrannyThankYouText,END_ISLE);
    }
    return true;
}
static void counter_trade(Adventure *a,Game *g,unsigned slot) {
    if(!slot) {tell(a,ISLE_CharlieTradeCancelText,END_ISLE);return;}
    PartyMon *from=party_at(&a->party,slot-1);
    if(!from || party_is_egg(from) || party_species(from)!=BD_NINCADA) {
        tell(a,ISLE_CharlieTradeWrongText,END_ISLE);return;
    }
    BattleMon old;
    party_read(from,&old);
    // Mail stays attached to its original owner. Return ordinary held
    // items before replacing the offered Pokémon, only if they fit.
    if(bag_is_mail(old.item)) {tell(a,ISLE_CharlieTradeWrongText,END_ISLE);return;}
    PartyMon trade;
    if(!party_generate(&trade,BD_VOLTORB,old.level,chance(a,0x7fffffff)+1))return;
    // npc_trade.asm uses LANDMARK_GIFT, the actual received level, and
    // an untimed Great Ball. Only the Shiny Charm affects this roll.
    party_owner(&trade,"CHARLIE",42464,false,0,0xfe);
    trade.bytes[PM_CAUGHT_BALL]=(BAG_GREAT_BALL+1)&63;
    trade.bytes[PM_HAPPINESS]=BD_BASE_HAPPINESS;
    trade.bytes[PM_PERSONALITY]&=~PARTY_SHINY;
    unsigned odds=BD_SHINY_NUMERATOR*(bag_quantity(&a->bag,BAG_SHINY_CHARM)?3:1);
    if(chance(a,65536)<odds)trade.bytes[PM_PERSONALITY]|=PARTY_SHINY;
    BattleMon mon;
    party_read(&trade,&mon);
    static const uint16_t moves[]={BD_TACKLE,BD_CHARGE,BD_THUNDERSHOCK,BD_SCREECH};
    mon.item=BAG_MAGNET;
    for(int i=0;i<4;i++) {
        mon.move[i]=moves[i];
        mon.pp[i]=bd_move(moves[i])->pp;
    }
    party_write(&trade,&mon);
    if(old.item && !bag_add(&a->bag,old.item,1)) {
        tell(a,ISLE_CantCarryItemText,END_ISLE);return;
    }
    *from=trade;
    party_reconcile(&a->party);
    dex_see(&a->book,BD_VOLTORB,true);
    a->islands.flags|=IS_CHARLIE;
    g->cry=BD_VOLTORB;
    tell(a,ISLE_CharlieTradeCompleteText,END_ISLE);
}

static void block_menu(Adventure *a) {
    Story *s=&a->story;
    tell(a,ISLE_MikanBerryGDMenuText,BLOCK_ACTION);
    s->options=0;
    for(int i=0;i<4;i++) {
        char label[28],speaker[24];
        if(!island_read(ISLE_BerryGDMenu_1+i,label,sizeof(label),speaker,a->name,NULL))
            strcpy(label,((const char *[]){"Make a Block","Explain","Talk","Cancel"})[i]);
        option(s,label,i);
    }
}

static void color_menu(Adventure *a) {
    Story *s=&a->story;
    tell(a,ISLE_MikanBerryGDColorsText,BLOCK_COLOR);
    s->options=0;
    for(int i=0;i<6;i++) {
        char label[28],speaker[24];
        if(!island_read(ISLE_BerryGDColors_1+i,label,sizeof(label),speaker,a->name,NULL))
            strcpy(label,((const char *[]){"Green","Red","Blue","Yellow","Pink","Cancel"})[i]);
        option(s,label,i);
    }
}

// ShowPokeblockBerryColor lists every recipe for this color, including
// berries the player doesn't have. Only MakePokeblockFromBerry uses the Bag.
static void color_list(Adventure *a,unsigned first) {
    Story *s=&a->story;
    caption(a,"Berry Master's Grandkid",bag_display_name(s->offer),BLOCK_COLOR_AGAIN,false);
    s->options=0;
    bool page=false;
    for(unsigned i=first;i<IS_COUNT(berry_colors);i++) {
        if(berry_colors[i].block!=s->offer)continue;
        if(s->options==5) {option(s,"Next page",0x8000+i);page=true;break;}
        option(s,bag_display_name(berry_colors[i].item),berry_colors[i].item);
    }
    if(first && !page)option(s,"First page",0x8000);
    option(s,"Cancel",0);
}

static int recipe(unsigned berry) {
    for(unsigned i=0;i<IS_COUNT(berry_colors);i++)
        if(berry_colors[i].item==berry)return berry_colors[i].block;
    return 0;
}

static void block_list(Adventure *a,int first) {
    Story *s=&a->story;
    s->options=0;
    tell(a,ISLE_MikanBerryGDWhatKindShouldIMakeText,BLOCK_CONFIRM);
    // Visit only berries the player actually holds, keeping the Bag's
    // order. A full inventory can take several pages.
    int n=bag_count(&a->bag,BAG_BERRIES);
    bool page=false;
    for(int i=first;i<n;i++) {
        uint16_t item=bag_id(&a->bag,BAG_BERRIES,i);
        if(!recipe(item))continue;
        if(s->options==5) {option(s,"Next page",0x8000+i);page=true;break;}
        option(s,bag_display_name(item),item);
    }
    if(first && !page)option(s,"First page",0x8000);
    if(!s->options) {tell(a,ISLE_MakePokeblockFromBerry_NotBerryText,BLOCK_MENU);return;}
    option(s,"Cancel",0);
}
static void block_ready(Adventure *a,Game *g) {
    if(!a->islands.held_block)return;
    if(!bag_add(&a->bag,a->islands.held_block,1)) {
        tell(a,ISLE_MikanBerryGDNoRoomText,END_ISLE);return;
    }
    gift_text(a,g,a->islands.held_block,BLOCK_RETRY);
    a->islands.held_block=0;
}
static bool has_block(const Bag *bag) {
    for(int i=BAG_GRASSY_BLOCK;i<=BAG_CRUNCHYBLOCK;i++)
        if(bag_quantity(bag,i))return true;
    return false;
}
static void feeder_list(Adventure *a) {
    Story *s=&a->story;
    tell(a,s->interact_area==PINKAN?ISLE_PinkanIslandFeederWhatKindText:
        ISLE_AlteringCaveFeederWhatKindText,FEED_CONFIRM);
    s->options=0;
    for(int i=BAG_GRASSY_BLOCK;i<=BAG_CRUNCHYBLOCK;i++)
        if(bag_quantity(&a->bag,i))option(s,bag_display_name(i),i);
    if(s->options)option(s,"Cancel",0);
    else tell(a,s->interact_area==PINKAN?ISLE_PinkanIslandDontHaveBlockText:ISLE_AlteringCaveDontHaveBlockText,END_ISLE);
}

static void stash_give(Adventure *a,Game *g,bool granddaughter) {
    if(!bag_quantity(&a->bag,BAG_SECRET_STASH) || (a->islands.flags&(IS_GRANDDAUGHTER|IS_ELDER)))return;
    if(!bag_add(&a->bag,BAG_NUGGET,1)) {tell(a,ISLE_TangeloWestHouseNoRoom,END_ISLE);return;}
    bag_remove(&a->bag,BAG_SECRET_STASH,1);
    a->islands.flags|=granddaughter?IS_GRANDDAUGHTER:IS_ELDER;
    gift_text(a,g,BAG_NUGGET,END_ISLE);
}
static void stash(Adventure *a,int object) {
    uint32_t flags=a->islands.flags;
    bool holding=bag_quantity(&a->bag,BAG_SECRET_STASH)>0;
    if(object==3)tell(a,ISLE_TangeloWestHouseLedgerText,END_ISLE);
    else if(object==1) {
        if(flags&IS_GRANDDAUGHTER)tell(a,ISLE_TangeloWestHouseSidequestText10,END_ISLE);
        else if(flags&IS_ELDER)tell(a,ISLE_TangeloWestHouseSidequestText5,END_ISLE);
        else if(a->story.period!=IW_DAY) {
            if(flags&IS_STASH_BEGUN)tell(a,ISLE_TangeloWestHouseSidequestText6,END_ISLE);
            else if(sinf(a->story.hero.dir)>.7f)tell(a,ISLE_TangeloWestHouseOldmanText4,END_ISLE);
            else tell(a,ISLE_TangeloWestHouseOldmanText,STASH_ELDER);
        } else if(!(flags&IS_STASH_BEGUN)) {
            a->islands.flags|=IS_STASH_BEGUN;
            tell(a,ISLE_TangeloWestHouseSidequestText,END_ISLE);
        } else if(holding)tell(a,ISLE_TangeloWestHouseSidequestText3,STASH_GIVE);
        else tell(a,ISLE_TangeloWestHouseSidequestText2,END_ISLE);
    } else if(flags&IS_GRANDDAUGHTER)tell(a,ISLE_TangeloWestHouseSidequestText9,END_ISLE);
    else if(flags&IS_ELDER)tell(a,ISLE_TangeloWestHouseSidequestText11,END_ISLE);
    else if(holding && (flags&IS_STASH_BEGUN))ask(a,ISLE_TangeloWestHouseSidequestText7,STASH_GIRL);
    else tell(a,ISLE_TangeloWestHouseCooltrainerFText,END_ISLE);
}
static void fishing_pole(Adventure *a) {
    uint32_t flags=a->islands.flags;
    if((flags&IS_ROD) || bag_quantity(&a->bag,BAG_BAMBOO_ROD))tell(a,ISLE_MikanFishingPoleCrafterText2,END_ISLE);
    else if(!(flags&IS_PAT)) {
        a->islands.flags|=IS_PAT;
        tell(a,ISLE_MikanFishingPoleCrafterText1,END_ISLE);
    } else if(!(flags&IS_BAMBOO)) {
        if(bag_quantity(&a->bag,BAG_TINY_BAMBOO))ask(a,ISLE_MikanFishingPoleCrafterText4,GIVE_BAMBOO);
        else tell(a,ISLE_MikanFishingPoleCrafterText3,END_ISLE);
    } else {
        if(bag_quantity(&a->bag,BAG_SPIDER_SILK))ask(a,ISLE_MikanFishingPoleCrafterText8,GIVE_SILK);
        else tell(a,ISLE_MikanFishingPoleCrafterText7,END_ISLE);
    }
}
static void luna_reward(Adventure *a,Game *g) {
    // AriasHouseLunaScript rolls twelve outcomes. Slots 10 and 11 also
    // fall through to .Nothing. The chance is spent even on a full pocket.
    a->islands.flags&=~IS_LUNA;
    int roll=chance(a,12);
    if(roll<4 || roll>=10)return;
    int item=roll<6?BAG_STARDUST:roll<8?BAG_STAR_PIECE:roll==8?BAG_GLITTER_MAIL:BAG_MOON_STONE;
    if(bag_add(&a->bag,item,1))gift_text(a,g,item,END_ISLE);
    else tell(a,ISLE_LunaNoRoomText,END_ISLE);
}
#include "north_story.inc"

static bool island_job(Adventure *a,Game *g,int area,int room,int obj,bool bg) {
    if(north_job(a,g,area,room,obj,bg))return true;
    Story *s=&a->story;
    unsigned f=a->islands.flags;
    int period=island_period(&g->clock);
    if(bg) {
        if(room==ROOM_TANGELO_MART && obj==1 && !(f&IS_PREMIER))
            gift_taken(a,g,BAG_PREMIER_BALL,IS_PREMIER,END_ISLE);
        else if(room==ROOM_RANCH_BARN && obj==1 && !(f&IS_REVIVE))
            gift_taken(a,g,BAG_REVIVE,IS_REVIVE,END_ISLE);
        else if(room==ROOM_ROUTE_51_GATE && obj==3 && !(f&IS_NET))
            gift_taken(a,g,BAG_NET_BALL,IS_NET,END_ISLE);
        else if(room==ROOM_OUTSIDE && area==PINKAN && obj==1) {
            if(!(f&IS_FEEDERS))tell(a,ISLE_PinkanIslandStrangeDeviceText,END_ISLE);
            else if(a->islands.pinkan_block)ask(a,ISLE_WantToRemoveBlockPinkanFeederText,FEED_REMOVE);
            else if(!has_block(&a->bag))tell(a,ISLE_PinkanIslandDontHaveBlockText,END_ISLE);
            else ask(a,ISLE_PinkanIslandFeederWantToPutInABlock,FEED_PICK);
        } else if(room==ROOM_OUTSIDE && area==ALTERING_CAVE) {
            if(!(f&IS_FEEDERS))tell(a,ISLE_AlteringCaveStrangeDeviceText,END_ISLE);
            else if(a->islands.cave_block)ask(a,ISLE_WantToRemoveBlockAlteringCaveFeederText,FEED_REMOVE);
            else if(!has_block(&a->bag))tell(a,ISLE_AlteringCaveDontHaveBlockText,END_ISLE);
            else ask(a,ISLE_AlteringCaveFeederWantToPutInABlock,FEED_PICK);
        } else if(room==ROOM_ROUTE_51_GATE_2F || room==ROOM_ROUTE_52_GATE_2F || room==ROOM_ROUTE_53_GATE_2F) {
            IslandLine base=room==ROOM_ROUTE_51_GATE_2F?ISLE_TangeloJungleRoute51Gate2FBinocularsDayText:
                            room==ROOM_ROUTE_52_GATE_2F?ISLE_TangeloJungleRoute52Gate2FBinocularsDayText:
                            ISLE_MikanIslandRoute53Gate2FBinocularsDayText;
            tell(a,base+(cosf(s->hero.dir)>-.5f?3:period==IW_EVE?1:period==IW_NITE?2:0),END_ISLE);
        } else return false;
        return true;
    }
    switch(room) {
    case ROOM_TANGELO_NORTH_HOUSE:
        tell(a,chance(a,2)?ISLE_TangeloNorthHouseOfficerJennyText2:ISLE_TangeloNorthHouseOfficerJennyText1,END_ISLE);
        break;
    case ROOM_TANGELO_WEST_HOUSE:stash(a,obj);break;
    case ROOM_ROUTE_52_CENTER:
        if(obj==2) {
            resident_actor(s,s->focus)->dir=LEFT;
            g->wave_time=0;
            tell(a,ISLE_BugCatcherSimonText1,SIMON_REPLY);
        }
        else if(obj==3) {g->cry=BD_CATERPIE;tell(a,ISLE_Route52PCCaterpieText,END_ISLE);}
        else return false;
        break;
    case ROOM_MIKAN_HOUSE:fishing_pole(a);break;
    case ROOM_RANCH_BARN:
        if(obj==4)ask(a,ISLE_MikanRanchMooMooSellerText,SELL_MILK);
        else {g->cry=obj==3?BD_TAUROS:BD_MILTANK;return false;}
        break;
    case ROOM_ARIAS_HOUSE:
        if(obj==2) {
            g->cry=BD_CLEFAIRY;
            tell(a,ISLE_LunaText,f&IS_LUNA?LUNA_REWARD:END_ISLE);
        }
        else if(f&IS_CISSY)ask(a,ISLE_AriaWantsToGossipText,TALK_ARIA);
        else tell(a,ISLE_AriaTooBusyText,END_ISLE);
        break;
    case ROOM_ROUTE_53_GATE:
        if(obj==4 && (f&IS_SCAN))tell(a,ISLE_PokeScanTextInstructions,END_ISLE);
        else if(obj==4)tell(a,ISLE_PokeScanTextIntroduction,SCAN_CHECK);
        else if(obj==3)tell(a,f&IS_CISSY?ISLE_MikanIslandRoute53GateSightseerText2:
                                        ISLE_MikanIslandRoute53GateSightseerText,END_ISLE);
        else return false;
        break;
    case ROOM_ROUTE_53_GATE_2F:
        if(f&IS_CHARLIE)tell(a,ISLE_CharlieTradeAfterText,END_ISLE);
        else ask(a,ISLE_CharlieTradeIntroText,ASK_TRADE);
        break;
    case ROOM_BERRY_MASTER_HOUSE:
        if(obj==1) {
            if(!bag_quantity(&a->bag,BAG_BERRY_LOG))tell(a,ISLE_MikanBerryMasterText,GIVE_BERRY_LOG);
            else tell(a,ISLE_MikanBerryMasterText2,END_ISLE);
        } else if(obj==2)tell(a,ISLE_MikanBerryMasterWifeText,END_ISLE);
        else if(a->islands.held_block)tell(a,ISLE_MikanBerryGDBlockIsDoneText,BLOCK_START);
        else if(!(f&IS_FEEDERS)) {
            a->islands.flags|=IS_FEEDERS;
            tell(a,ISLE_MikanBerryGDIntroductionText,BLOCK_MENU);
        } else block_menu(a);
        break;
    case ROOM_OUTSIDE:
        if(area==TANGELO && obj==11) {
            if(!(f&IS_PINKAN) && bag_quantity(&a->bag,BAG_PINKAN_BERRY))
                ask(a,ISLE_BerrySellerGotPinkText,ASK_PINK);
            else {g->dialog=-1;mart_berries(a,g,f&IS_PINKAN);}
        } else if(area==TANGELO && obj==12) {
            if(f&IS_BALL_GUY)tell(a,ISLE_TangeloBallGuyAlreadyGotText,END_ISLE);
            else {
                bool day=period==IW_MORN || period==IW_DAY;
                s->offer=day?BAG_HEAL_BALL:BAG_DUSK_BALL;
                tell(a,day?ISLE_TangeloBallGuyDayText:ISLE_TangeloBallGuyNightText,BUY_BALL);
            }
        } else if(area==MIKAN && obj==8) {
            if(f&IS_ROD)tell(a,ISLE_MikanGrannyText2,END_ISLE);
            else if(f&IS_BAMBOO)ask(a,ISLE_MikanGrannyText3,SELL_SILK);
            else tell(a,ISLE_MikanGrannyText,END_ISLE);
        } else return false;
        break;
    default:return false;
    }
    return true;
}

static bool island_job_answer(Adventure *a,Game *g,int action,int choice) {
    if(north_answer(a,g,action,choice))return true;
    Story *s=&a->story;
    bool yes=!choice;
    uint16_t value=(unsigned)choice<s->options?s->values[choice]:0;
    char note[90];
    switch(action) {
    case BUY_BALL:
        if(bag_add(&a->bag,s->offer,1)) {
            a->islands.flags|=IS_BALL_GUY;
            gift_text(a,g,s->offer,BALL_REPEAT);
        } else tell(a,ISLE_TangeloPokeballGuyNoRoom,END_ISLE);
        break;
    case BALL_REPEAT:tell(a,ISLE_TangeloBallGuyAlreadyGotText,END_ISLE);break;
    case ASK_PINK:
        if(yes && bag_remove(&a->bag,BAG_PINKAN_BERRY,1)) {
            a->islands.flags|=IS_PINKAN;
            tell(a,ISLE_BerrySellerGavePinkText,END_ISLE);
        } else mart_berries(a,g,false);
        break;
    case SELL_SILK:case SELL_MILK:return shop_one(a,g,yes,action==SELL_MILK);
    case SIMON_REPLY:indoor_surprise(s,g,SIMON_TURN);break;
    case GIVE_BAMBOO:if(yes)tell(a,ISLE_MikanFishingPoleCrafterText5,TAKE_BAMBOO);break;
    case TAKE_BAMBOO:
        if(bag_remove(&a->bag,BAG_TINY_BAMBOO,1)) {
            a->islands.flags|=IS_BAMBOO;
            tell(a,ISLE_MikanFishingPoleCrafterText6,END_ISLE);
        }
        break;
    case GIVE_SILK:if(yes)tell(a,ISLE_MikanFishingPoleCrafterText9,MAKE_ROD);break;
    case MAKE_ROD:
        if(!bag_quantity(&a->bag,BAG_SPIDER_SILK))break;
        if(!bag_add(&a->bag,BAG_BAMBOO_ROD,1)) {
            caption(a,NULL,"There's no room in the Key Items pocket.",END_ISLE,false);break;
        }
        bag_remove(&a->bag,BAG_SPIDER_SILK,1);
        a->islands.flags|=IS_ROD;
        gift_text(a,g,BAG_BAMBOO_ROD,PAT_DONE);
        break;
    case PAT_DONE:tell(a,ISLE_MikanFishingPoleCrafterText10,END_ISLE);break;
    case STASH_ELDER:
        if(s->offer==1) {s->offer=0;tell(a,ISLE_TangeloWestHouseOldmanText3,END_ISLE);}
        else {s->offer=1;tell(a,ISLE_TangeloWestHouseOldmanText2,STASH_ELDER);}
        break;
    case STASH_GIRL:
        if(yes) {s->offer=2;tell(a,ISLE_TangeloWestHouseSidequestText8,STASH_GIVE);}
        break;
    case STASH_GIVE:
        if(s->offer==2)stash_give(a,g,true);
        else if(s->offer==1)stash_give(a,g,false);
        else {s->offer=1;g->sfx=SFX_POISON;tell(a,ISLE_TangeloWestHouseSidequestText4,STASH_GIVE);}
        break;
    case TALK_ARIA:tell(a,yes?ISLE_AriaLetsGossipText:ISLE_AriaGossipRefusedText,yes?TELL_ARIA:END_ISLE);break;
    case TELL_ARIA: {
        // The script's random 10 excludes its two branches for story 6.
        const IslandLine stories[]={ISLE_Gossip1Text,ISLE_Gossip1Text,ISLE_Gossip2Text,ISLE_Gossip2Text,
            ISLE_Gossip3Text,ISLE_Gossip3Text,ISLE_Gossip4Text,ISLE_Gossip4Text,ISLE_Gossip5Text,ISLE_Gossip2Text};
        s->offer=stories[chance(a,10)];
        tell(a,s->offer,ARIA_MORE);
        break;
    }
    case ARIA_MORE:
        switch(s->offer) {
        case ISLE_Gossip2Text:g->cry=BD_CLEFAIRY;tell(a,ISLE_LunaText,ARIA_REPLY);break;
        case ISLE_Gossip1Text:case ISLE_Gossip1Text2:
        case ISLE_Gossip4Text:case ISLE_Gossip5Text:
            g->cry=BD_CLEFAIRY;tell(a,++s->offer,ARIA_MORE);break;
        default:tell(a,ISLE_GossipEndText,ARIA_DONE);break;
        }
        break;
    case ARIA_REPLY:
        s->offer=ISLE_Gossip2Text2;
        tell(a,s->offer,ARIA_MORE);
        break;
    case ARIA_DONE:a->islands.flags|=IS_LUNA;break;
    case LUNA_REWARD:luna_reward(a,g);break;
    case SCAN_CHECK: {
        // PokeScan_CheckReward uses the whole collection. The shorter
        // critical capture count omits the last eighteen base species.
        int remaining=20-(int)dex_registered_count(&a->book);
        if(remaining<=0)tell(a,ISLE_PokeScanTextReward,SCAN_GIVE);
        else {
            snprintf(note,sizeof(note),"%d",remaining);
            passage(a,ISLE_PokeScanTextNeedMore,note,END_ISLE,false);
        }
        break;
    }
    case SCAN_GIVE:gift_taken(a,g,BAG_POKESCAN,IS_SCAN,SCAN_INSTRUCTIONS);break;
    case SCAN_INSTRUCTIONS:tell(a,ISLE_PokeScanTextInstructions,END_ISLE);break;
    case ASK_TRADE:
        if(!yes) {tell(a,ISLE_CharlieTradeCancelText,END_ISLE);break;}
        caption(a,"Charlie","Which Pokémon would you like to trade?",PICK_TRADE,false);
        s->options=0;
        for(int i=0;i<party_count(&a->party);i++) {
            char name[PARTY_NAME_SIZE];
            party_name(party_at(&a->party,i),name);
            option(s,name,i+1);
        }
        option(s,"Cancel",0);
        break;
    case PICK_TRADE:counter_trade(a,g,value);break;
    case GIVE_BERRY_LOG:gift_taken(a,g,BAG_BERRY_LOG,0,BERRY_LOG_EXPLAIN);break;
    case BERRY_LOG_EXPLAIN:tell(a,ISLE_MikanBerryMasterText2,END_ISLE);break;
    case BLOCK_MENU:block_menu(a);break;
    case BLOCK_ACTION:
        if(choice==0)block_list(a,0);
        if(choice==1)tell(a,ISLE_MikanBerryGDExplainText,BLOCK_COLORS);
        if(choice==2)tell(a,ISLE_MikanBerryGDTalkText,BLOCK_MENU);
        break;
    case BLOCK_COLORS:color_menu(a);break;
    case BLOCK_COLOR:
        if((unsigned)choice<5) {s->offer=BAG_GRASSY_BLOCK+choice;color_list(a,0);}
        else block_menu(a);
        break;
    case BLOCK_COLOR_AGAIN:
        if(value&0x8000)color_list(a,value&0x7fff);
        else color_menu(a);
        break;
    case BLOCK_CONFIRM:
        if(!value) {block_menu(a);break;}
        if(value&0x8000) {block_list(a,value&0x7fff);break;}
        s->offer=value;
        passage(a,ISLE_MakePokeblockFromBerry_ConfirmText,bag_display_name(value),BLOCK_MAKE,true);
        break;
    case BLOCK_MAKE: {
        if(!yes) {block_menu(a);break;}
        int block=recipe(s->offer);
        if(!block || !bag_remove(&a->bag,s->offer,1))break;
        if(s->offer==BAG_ENIGMA_BERRY || !chance(a,5))block=BAG_CRUNCHYBLOCK;
        a->islands.held_block=block;
        tell(a,ISLE_MikanBerryGDBlockIsDoneText,BLOCK_START);
        g->sfx=SFX_BERRY_FANFARE;
        break;
    }
    case BLOCK_START:
        if(a->islands.held_block==BAG_CRUNCHYBLOCK)tell(a,ISLE_MikanBerryGDBurnedItText,BLOCK_GIVE);
        else block_ready(a,g);
        break;
    case BLOCK_GIVE:block_ready(a,g);break;
    case BLOCK_RETRY:tell(a,ISLE_MikanBerryGDComeAgainText,END_ISLE);break;
    case FEED_REMOVE:
        if(yes) {
            bool pink=s->interact_area==PINKAN;
            if(pink)a->islands.pinkan_block=0;
            else a->islands.cave_block=0;
            sync_feeder(&a->islands,g);
            tell(a,pink?ISLE_RemovedBlockPinkanFeederText:ISLE_RemovedBlockAlteringCaveFeederText,END_ISLE);
        }
        break;
    case FEED_PICK:if(yes)feeder_list(a);break;
    case FEED_CONFIRM:
        if(value>=BAG_GRASSY_BLOCK && value<=BAG_CRUNCHYBLOCK && bag_remove(&a->bag,value,1)) {
            bool pink=s->interact_area==PINKAN;
            a->islands.cave_block=pink?0:value;
            a->islands.pinkan_block=pink?value:0;
            sync_feeder(&a->islands,g);
            tell(a,pink?ISLE_PinkanFeederPlacedBlockText:ISLE_AlteringCaveFeederPlacedBlockText,END_ISLE);
        }
        break;
    default:return false;
    }
    return true;
}
