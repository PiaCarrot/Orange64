// The dialogue buffer belongs to Story. IslandLine is only a handle into
// a bank of text on the cartridge. Keep the script continuation separate
// from a line continuation (a paragraph break or a change of speaker).
enum IslandAction {
    END_ISLE, GIVE_MON, LAPRAS_SURF, HEAL_OFFER, HEAL_START, HEAL_DONE, HEAL_BYE,
    TRACEY_INSIDE, TRACEY_EXITS, START_DUEL, ROCKET_MEET, ROCKET_GRUNT, ROCKET_FLEE,
    ROCKET_ESCAPE, ROCKET_CENTER, TRACEY_FIGHT, TRACEY_AFTER, CROSS_TURN, CROSS_LOST,
    CROSS_LEAVES, JENNY_ARRIVES, JENNY_GOODBYE, BADGE, TM_SCALD, CISSY_DONE,
    SENTA_LEAVE, SENTA_GAME, SENTA_PLAY, SENTA_RULES, MARILL_LEAD, ROCK_ASK, ROCK_BREAK,
    STASH_ELDER, STASH_GIRL, STASH_GIVE, ASK_PINK, TAKE_PINK, SELL_SILK, SELL_MILK,
    GIVE_BAMBOO, TAKE_BAMBOO, GIVE_SILK, MAKE_ROD, GIVE_SCAN, SCAN_CHECK,
    TALK_ARIA, TELL_ARIA, ARIA_MORE, ARIA_DONE, BUY_BALL, ASK_TRADE, PICK_TRADE,
    BLOCK_MENU, BLOCK_ACTION, BLOCK_COLOR, BLOCK_BERRY, BLOCK_CONFIRM, BLOCK_MAKE,
    BLOCK_GIVE, FEED_REMOVE, FEED_PICK, FEED_CONFIRM, SIMON_REPLY, BLOCK_RETRY,
    SCAN_GIVE, SCAN_INSTRUCTIONS, GIVE_BERRY_LOG, OPEN_MART, MATCH_RESULT, ROCKET_DONE, TRACEY_DONE, JENNY_HEAL, ABANDON_DUEL, SENTA_ASK, SENTA_INSTRUCTIONS,
    BALL_REPEAT, BERRY_LOG_EXPLAIN, BLOCK_COLORS, BLOCK_COLOR_AGAIN, BLOCK_START, LUNA_REWARD, ARIA_REPLY, PAT_DONE, GIVE_SURF, MARILL_ARRIVES, RUN_CLEAR, RESCUE_STEP, BUG_RETREAT, JENNY_STEP,
    TRACEY_WALK, BUG_CRY, BUG_SHOVE, BUG_CALL, CROSS_NOTICE, CROSS_EXIT, JENNY_EXIT,
    CLIMB_ASK, CLIMB_START, USE_DIG, DIG_IN, DIG_REVEAL,
    HEAL_NOTICE, TRACEY_TURN, TRACEY_GONE, SENTA_GONE, CISSY_AFTER, SIMON_TURN, SIMON_END,
    LINK_OFFLINE, HOME_APPLIANCE, HOME_ROTOM, WAVE_RULES, WAVE_START,
    POWER_ASK, POWER_ACTIVE, FALL_ASK, FALL_START, TREE_ASK, TREE_CLEAR,
    TREE_HIT, SMASH_HIT, SMASH_DONE, WHIRL_ASK, WHIRL_CLEAR, GIFT_NAME
};
static void island_answer(Adventure *a,Game *g,int choice);
// Freeze input while field actors move. No empty dialogue panel and no
// extra press needed before the next script step.
static void island_motion(Story *s,Game *g,int action,int next,float duration) {
    s->line=LINE_COUNT;s->ask=ASK_NONE;s->talk_line=0;
    s->wait=duration;s->script=next;
    g->direction=action;g->shot_time=g->wave_time=g->title_time=0;
}
static void island_wait(Adventure *a,Game *g,float dt);
static void island_talk(Adventure *a,Game *g,int place,int object,bool bg);
static void island_challenge(Adventure *a,Game *g,int code);

static unsigned chance(Adventure *a,unsigned n) {
    a->seed=a->seed*1664525u+1013904223u;
    return ((uint64_t)a->seed*n)>>32;
}
static void island_show(Story *s,IslandLine line,int action,bool ask) {
    s->talk_line=line;
    s->script=action;
    s->line=LINE_COUNT;
    s->elapsed=s->wait=s->offset=s->choice=0;
    s->ask=ask && !island_next(line)?ASK_YES:ASK_NONE;
    s->stage=ask;
    story_page(s);
}
static void caption(Adventure *a,const char *speaker,const char *text,int action,bool ask) {
    Story *s=&a->story;
    snprintf(s->text,sizeof(s->text),"%s",text);
    snprintf(s->speaker,sizeof(s->speaker),"%s",speaker?speaker:"");
    island_show(s,ISLE_NONE,action,ask);
}
static void passage(Adventure *a,IslandLine line,const char *extra,int action,bool ask) {
    Story *s=&a->story;
    if(extra!=s->extra)snprintf(s->extra,sizeof(s->extra),"%s",extra?extra:"");
    if(!line || !island_read(line,s->text,sizeof(s->text),s->speaker,a->name,s->extra)) {
        caption(a,NULL,"There's nothing else here.",END_ISLE,false);
        return;
    }
    island_show(s,line,action,ask);
}
static void tell(Adventure *a,IslandLine line,int action) {
    passage(a,line,NULL,action,false);
}
static void ask(Adventure *a,IslandLine line,int action) {
    passage(a,line,NULL,action,true);
}
static void option(Story *s,const char *name,uint16_t id) {
    assert(s->options<IS_COUNT(s->labels));
    int n=s->options++;
    s->values[n]=id;
    snprintf(s->labels[n],sizeof(s->labels[n]),"%s",name);
    s->ask=ASK_ISLAND;
}
static void gift_text(Adventure *a,Game *g,uint16_t item,int then) {
    g->sound=GOT;
    passage(a,ISLE_ReceivedItemText,bag_display_name(item),then,false);
}
static void gift_taken(Adventure *a,Game *g,uint16_t item,uint32_t flag,int then) {
    if(!bag_add(&a->bag,item,1)) {
        caption(a,NULL,"There's no room in that pocket.",END_ISLE,false);
        return;
    }
    a->islands.flags|=flag;
    gift_text(a,g,item,then);
}
typedef struct {
    int room;
    uint16_t mon;
    uint32_t flag;
    IslandLine offer,after,inspect,first,full,receive;
} IslandGift;
static const IslandGift gifts[]={
    {ROOM_TANGELO_SOUTH_HOUSE,BD_CYNDAQUIL,IS_CYND,ISLE_CyndaquilGiftText1,ISLE_CyndaquilGiftText2,
        ISLE_CyndaquilPokeballTangeloText,ISLE_TangeloGentlemanText2,ISLE_CyndaquilPartyFullText,ISLE_ReceivedCyndaquilText},
    {ROOM_JUNGLE_HOUSE,BD_TOTODILE,IS_TOTO,ISLE_TotodileGiftText1,ISLE_TotodileGiftText2,
        ISLE_TotodileTangeloText,ISLE_TotodileTangeloText2,ISLE_TotodilePartyFullText,ISLE_ReceivedTotodileText},
    {ROOM_THICKET_HOUSE,BD_CHIKORITA,IS_CHIK,ISLE_ChikoritaGiftText1,ISLE_ChikoritaGiftText2,
        ISLE_ChikoritaMikanText,ISLE_ChikoritaMikanText2,ISLE_ChikoritaPartyFullText,ISLE_ReceivedChikoritaText},
    {ROOM_OUTSIDE,BD_LAPRAS_PARTNER,0,0,0,ISLE_LaprasText,0,ISLE_LaprasPartyFullText,ISLE_ReceivedLaprasText}
};
static void island_receive(Adventure *a,Game *g,const char *nickname) {
    Story *s=&a->story;
    int index=s->offer;
    assert((unsigned)index<IS_COUNT(gifts));
    const IslandGift *p=&gifts[index];
    if(index==3 && (a->islands.flags&IS_LAPRAS))return;
    if(index!=3 && (a->island_gifts&(1u<<index)))return;
    // GivePoke checks room before asking. Commit the gift only once, with
    // its final nickname, even when it goes straight to the PC.
    if(s->script!=GIFT_NAME && !a->menu.skip_nicknames) {
        if(party_count(&a->party)>=PARTY_CAPACITY && !boxes_prepare(&a->boxes)) {
            tell(a,p->full,END_ISLE);
            return;
        }
        s->script=GIFT_NAME;
        say_for(a,LINE_NICKNAME,p->mon);
        return;
    }
    s->naming=false;
    int result=adventure_named_gift(a,g,p->mon,nickname);
    if(result==2) {tell(a,p->full,END_ISLE);return;}
    if(index==3) {
        a->islands.flags|=IS_LAPRAS;
        island_flags(a,g);
    } else {
        a->island_gifts|=1u<<index;
        s->props&=~(1u<<2);
    }
    tell(a,p->receive,index==3?LAPRAS_SURF:END_ISLE);
    if(result==1 && strlen(s->text)+44<sizeof(s->text)) {
        strcat(s->text,"\n\nYour new Pokémon was sent to the PC.");
        s->offset=0;story_page(s);
    }
    g->sound=GOT;g->cry=p->mon;
}
static void island_inspect(Adventure *a,Game *g,int x,int z) {
    Story *s=&a->story;
    int n=s->focus?s->source[s->focus-1]:island_prop(s,x,z);
    int bg=!n?island_bg(a,x,z):0;
    if(s->room==ROOM_HANGAR) {
        const char *who=NULL,*line;
        if(n==1) {
            who="Ticket agent";
            line=field_starfall(g)?
                "Oh, look up! Those aren't our lights. The whole sky is full of shooting stars!":
                "Welcome to the Blimp Hangar! Our blimp's in for a tune-up. You're welcome to look around.";
        } else if(n==2) {
            who="Mechanic";
            line="Hear that little whirr? That's just the fan. I haven't even started the engine yet!";
        } else if(n==3) {
            who="Youngster";
            line="I asked for a window seat. Then I counted the windows. They're ALL window seats!";
        } else if(bg==1)line="The last line in the logbook reads, \"Landed safely on Valencia Island.\"";
        else if(bg==2)line="A little brass plate reads, \"Valencia.\" Even the paint smells new!";
        else if(bg==3)line="It's a suitcase covered in stickers. Tangelo Island... Mikan Island... Wow!";
        else if(x==13 && z==3)line="Wind from the east. All test flights on hold.";
        else line="Parcels for Ivy's Lab. There's a big paw print on one of them!";
        caption(a,who,line,END_ISLE,false);
        return;
    }
    if(!n && !bg) {
        switch(indoor_collision(s->room,x,z)) {
            case IN_PC:records_open(a,g);return;
            case IN_TV:tell(a,ISLE_TVText,END_ISLE);return;
            case IN_TOWN_MAP:tell(a,ISLE_LookTownMapText,END_ISLE);return;
            case IN_MART_SHELF:tell(a,ISLE_MerchandiseShelfText,END_ISLE);return;
            case IN_PC_2F_SIGN:tell(a,ISLE_Pokecenter2FSignText,END_ISLE);return;
            default:tell(a,ISLE_PictureBookshelfText,END_ISLE);return;
        }
    }
    island_talk(a,g,s->room,bg?bg:n,bg!=0);
}

#include "indoor_events.inc"
#include "island_tasks.inc"
#include "southern.inc"
#include "southern_shops.inc"
#include "kinnow_service.inc"
#include "navel_gym.inc"
// A direct interaction prefers a member that has learned the move. The
// Field menu instead keeps its explicit choice through the last animation.
static int field_slot(const Adventure *a,int move) {
    return a->story.field_pick?a->story.field_pick-1:bag_field_user(&a->bag,&a->party,move);
}
#include "eastern.inc"
#include "island_journey.inc"

static void island_talk(Adventure *a,Game *g,int place,int object,bool bg) {
    Story *s=&a->story;
    bool inside=a->mode==PLAY_ROOM;
    int room=inside?place:ROOM_OUTSIDE,area=inside?g->area:place;
    s->object=object;
    s->offer=0;
    s->background=bg;
    s->interact_area=area;
    s->options=0;
    s->elapsed=s->wait=0;
    g->sfx=SFX_READ_TEXT_2;
    if(bg && room==ROOM_POKECENTER_2F && object==1) {
        // DisplayLinkRecord has no opponents or results before a link battle.
        char record[80];
        snprintf(record,sizeof(record),"%s's link record\n0 wins, 0 losses, 0 draws.",a->name);
        caption(a,NULL,record,END_ISLE,false);
        return;
    }
    if(!bg) {
        if(clinic(room) && object==1) {
            static const IslandLine hello[]={ISLE_NurseMornText,ISLE_NurseDayText,ISLE_NurseNiteText,ISLE_NurseEveText};
            tell(a,hello[island_period(&g->clock)],HEAL_OFFER);
            return;
        }
        if((room==ROOM_TANGELO_MART || room==ROOM_MIKAN_MART) && object==1) {
            mart_open(a,g,room);return;
        }
        if(room==ROOM_MIKAN_MART && object==2) {mart_open_x(a,g);return;}
        if(room==ROOM_POKECENTER_2F && (object==1 || object==2)) {
            bool trade=object==1;
            if(!a->starter)
                tell(a,trade?ISLE_Text_TradeRoomClosed:ISLE_Text_BattleRoomClosed,END_ISLE);
            else ask(a,trade?ISLE_Text_TradeReceptionistIntro:ISLE_Text_BattleReceptionistIntro,LINK_OFFLINE);
            return;
        }
        for(int i=0;i<3;i++)if(gifts[i].room==room) {
            const IslandGift *p=&gifts[i];
            if(object==1) {
                tell(a,(a->island_gifts>>i)&1?p->after:p->offer,END_ISLE);
                a->islands.flags|=p->flag;
            } else if(!(a->islands.flags&p->flag))tell(a,p->first,END_ISLE);
            else {
                g->cry=p->mon;
                s->offer=i;
                ask(a,p->inspect,GIVE_MON);
            }
            return;
        }
    }
    if(kinnow_service(a,g,room,object,bg))return;
    if(navel_gym_talk(a,g,area,room,object,bg))return;
    if(eastern_talk(a,g,area,room,object,bg))return;
    if(stall_job(a,g,area,room,object,bg))return;
    if(east_talk(a,g,area,room,object,bg))return;
    if(island_plot(a,g,area,room,object,bg))return;
    if(island_job(a,g,area,room,object,bg))return;
    IslandLine code=island_default(area,room,bg,object);
    if(code)tell(a,code,END_ISLE);
    else caption(a,NULL,"There's nothing else here.",END_ISLE,false);
}

static void island_wait(Adventure *a,Game *g,float dt) {
    eastern_motion(a,g,dt);
    north_motion(a,g,dt);
    east_walk(a,g,dt);
    Story *s=&a->story;
    if(a->mode==PLAY_ROOM && indoor_wait(a,g,dt))return;
    s->wait=fmaxf(0,s->wait-dt);
    if(!s->wait) {
        s->line=LINE_NONE;
        island_answer(a,g,0);
        if(!s->line) {
            s->focus=0;
            if(a->mode==PLAY_FIELD && !g->gathering)g->dialog=-1;
        }
    }
}
static void island_answer(Adventure *a,Game *g,int choice) {
    Story *s=&a->story;
    if(s->talk_line && island_next(s->talk_line)) {
        if(s->script==E_HOME)crystal_speaker(g,1);
        passage(a,island_next(s->talk_line),s->extra,s->script,s->stage);
        return;
    }
    int action=s->script;
    s->script=END_ISLE;
    s->talk_line=0;
    bool yes=choice==0;
    if(navel_gym_answer(a,g,action))return;
    if(action>=FUKU_MEET && action<EASTERN_END) {eastern_answer(a,g,action,yes);return;}
    if(stall_answer(a,g,action,choice))return;
    if(action>=E_WORKSHOP && action<=E_SAFE) {east_answer(a,g,action,yes);return;}
    switch(action) {
    case END_ISLE:break;
    case HOME_APPLIANCE: {
        if(!s->values[choice])break;
        int index=s->values[choice]-1,slot;
        PartyMon *raw=party_at(&a->party,index);
        uint16_t move=growth_appliance(raw,s->object-1,&slot);
        if(!move) {tell(a,ISLE_RotomFormChangeFailedText,END_ISLE);break;}
        // Re-using the same appliance returns Rotom to its ordinary form.
        // Show the exact move replacement before changing the party record.
        BattleMon mon;
        party_read(raw,&mon);
        const BdMove *old=bd_move(mon.move[slot]);
        char note[96];
        if(old)snprintf(note,sizeof(note),"Replace %s with %s?",old->name,bd_move(move)->name);
        else snprintf(note,sizeof(note),"Teach Rotom %s?",bd_move(move)->name);
        s->offer=index;
        caption(a,NULL,note,HOME_ROTOM,true);
        break;
    }
    case HOME_ROTOM:
        if(yes && curio_purchased(a,s->object)) {
            uint16_t id=growth_rotom(&a->party,s->offer,s->object-1);
            if(id) {dex_see(&a->book,id,true);g->cry=id;}
            tell(a,id?ISLE_RotomFormChangeSucceededText:ISLE_RotomFormChangeFailedText,END_ISLE);
        }
        break;
    case GIVE_MON:if(yes)island_receive(a,g,NULL);break;
    case LAPRAS_SURF:tell(a,ISLE_GetSurfHMText,GIVE_SURF);break;
    case GIVE_SURF:
        if(!bag_quantity(&a->bag,BAG_HM_SURF)) {
            gift_taken(a,g,BAG_HM_SURF,0,END_ISLE);
            g->sfx=SFX_GET_TM;
        }
        break;
    case HEAL_OFFER:
        if(party_count(&a->party))ask(a,ISLE_NurseAskHealText,HEAL_START);
        else clinic_goodbye(a,g);
        break;
    case HEAL_START:
        if(!yes) {clinic_goodbye(a,g);break;}
        tell(a,ISLE_NurseTakePokemonText,HEAL_DONE);
        g->wave_time=0;
        s->clinic_frame=0;
        s->wait=clinic_end(party_count(&a->party))/60.f;
        break;
    case HEAL_DONE:clinic_return(a);break;
    case HEAL_NOTICE:a->islands.flags|=IS_POKERUS_NOTICE;break;
    case HEAL_BYE:clinic_goodbye(a,g);break;
    case TRACEY_TURN:
        s->startled=false;
        tell(a,ISLE_TraceyTangeloCenterText2,TRACEY_EXITS);
        break;
    case SIMON_TURN:
        s->startled=false;
        tell(a,ISLE_BugCatcherSimonText2,SIMON_END);
        break;
    case SIMON_END:resident_actor(s,s->focus)->dir=LEFT;break;
    case TRACEY_GONE:case SENTA_GONE:
        a->islands.flags|=action==TRACEY_GONE?IS_TRACEY_CENTER:IS_SENTA_LEFT;
        g->sfx=SFX_EXIT_BUILDING;
        if(action==TRACEY_GONE)island_flags(a,g);
        island_cast(a,g);
        break;
    case CISSY_AFTER:tell(a,ISLE_CissyAfterBattleText,END_ISLE);break;
    case LINK_OFFLINE:
        // Never simulate a handshake or ask for a save without a live peer.
        if(yes)caption(a,"Receptionist","Link play isn't available yet.",END_ISLE,false);
        break;
    default:
        if(!island_job_answer(a,g,action,choice))island_plot_answer(a,g,action,yes);
        break;
    }
}
