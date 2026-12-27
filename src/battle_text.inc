// SendOutMonText and WithdrawMonText in engine/battle/core.asm use the
// opponent's remaining HP and the HP it lost during this member's stay.
static void send_text(const Battle *b,const char *name,char *line0,char *line1) {
    const BattleMon *foe=b->mon+(alive(b,b->event.side^1)?b->event.side^1:b->event.side^3);
    int hp=100*foe->hp/max_i(1,foe->max_hp);
    if (!foe->hp || hp>=70) snprintf(line0,36,"Go! %s!",name);
    else if (hp>=40) snprintf(line0,36,"Do it! %s!",name);
    else if (hp>=10) snprintf(line0,36,"Go for it, %s!",name);
    else {
        strcpy(line0,"Your foe's weak!");
        snprintf(line1,36,"Get'm, %s!",name);
    }
}

static void recall_text(const Battle *b,const char *name,char *line0,char *line1) {
    const BattleMon *foe=b->mon+(alive(b,b->event.side^1)?b->event.side^1:b->event.side^3);
    int initial=b->event.side==RIGHT?b->right_entry_hp:b->entry_hp;
    int lost=100*max_i(0,initial-foe->hp)/max_i(1,foe->max_hp);
    if (!lost) {
        snprintf(line0,36,"%s, that's enough!",name);
        strcpy(line1,"Come back!");
    } else if (lost<30) snprintf(line0,36,"%s, come back!",name);
    else {
        snprintf(line0,36,"%s, %s!",name,lost<70?"OK":"good");
        strcpy(line1,"Come back!");
    }
}

// The original English prompts live in data/text/languages/interface.asm.
// <USER> and <TARGET> use the "Enemy " prefix in home/text.asm, unlike
// the bare nickname on arrival and capture. Fit one event to two lines.
static void display_nickname(const Battle *b,int s,char *out) {
    if (!present(b,s)) { *out=0; return; }
    const PartyMon *shown=b->effect[s].illusion?
        party_peek(side_party(b,s),b->effect[s].illusion_slot):read_record(b,s);
    party_name(shown,out);
}
static void property_label(char *out,const char *name,const char *nickname,const char *label) {
    // Drop the optional Enemy prefix first to preserve long item names.
    if (strlen(name)+3+strlen(label)>35) name=nickname;
    if (strlen(name)+3+strlen(label)>35) snprintf(out,36,"%.35s",label);
    else snprintf(out,36,"%.16s's %.*s",name,32-(int)strlen(name),label);
}
void battle_text(const Battle *b,char line0[36],char line1[36]) {
    const BattleEvent *e=&b->event;
    static const char *const stats[]={"Attack","Defense","Speed","Sp. Atk","Sp. Def","accuracy","evasion"};
    char nickname[PARTY_NAME_SIZE],name[PARTY_NAME_SIZE+6];
    const char *player=b->player_name && *b->player_name?b->player_name:"Orange";
    line0[0]=line1[0]=0;
    if (b->phase==BATTLE_LEARN_REQUIRED || e->kind==BE_XP || e->kind==BE_LEVEL ||
        e->kind==BE_LEARNED || e->kind==BE_DECLINED)
        party_name(party_peek(b->party,b->recipient),nickname);
    else display_nickname(b,e->side,nickname);
    snprintf(name,sizeof(name),"%s%s",team(e->side)?"Enemy ":"",nickname);
    if (b->phase==BATTLE_LEARN_REQUIRED) {
        snprintf(line0,36,"%s wants to learn",name);
        snprintf(line1,36,"%.17s. Forget a move?",bd_move(b->learn_move)->name);
        return;
    }
    if (b->phase==BATTLE_SWITCH_REQUIRED) {
        strcpy(line0,battle_can_choose(b,BATTLE_RUN,0)?"Use next Pokémon?":"Choose the next Pokémon.");
        return;
    }
    if (b->phase==BATTLE_SHIFT_OFFER) {
        display_nickname(b,WILD,nickname);
        snprintf(line0,36,"%s is up next.",nickname);
        strcpy(line1,"Change Pokémon?");
        return;
    }
    switch (e->kind) {
    case BE_APPEARED:
        if (b->trainer) strcpy(line0,"The Trainer wants to battle!");
        else if(b->mon[1].species==BD_ONIX_CRYSTAL)
            strcpy(line0,"The Crystal Onix appeared!");
        else snprintf(line0,36,"Wild %s appeared!",nickname);
        break;
    case BE_SEND:
        if (team(e->side)) snprintf(line0,36,"Trainer sent out %s!",nickname);
        else send_text(b,nickname,line0,line1);
        break;
    case BE_RECALL:
        if (team(e->side)) snprintf(line0,36,"Trainer withdrew %s!",nickname);
        else recall_text(b,nickname,line0,line1);
        break;
    case BE_USED:
        snprintf(line0,36,"%s used",name);
        snprintf(line1,36,"%.30s!",bd_move(e->move)->name);
        break;
    case BE_MISS:
        snprintf(line0,36,"%s's",name);
        strcpy(line1,"attack missed!");
        break;
    case BE_DAMAGE:
        // Impact is conveyed by the hit animation and moving HP gauge.
        break;
    case BE_CRITICAL: strcpy(line0,"A critical hit!"); break;
    case BE_EFFECTIVE: strcpy(line0,"It's super effective!"); break;
    case BE_RESISTED: strcpy(line0,"It's not very effective..."); break;
    case BE_IMMUNE:
        if (b->mon[e->side].ability==BD_KEEN_EYE &&
            (e->move==BD_SAND_ATTACK || e->move==BD_SMOKESCREEN)) {
            snprintf(line0,36,"%s's",name);
            strcpy(line1,"Keen Eye prevents accuracy loss!");
        } else {
            strcpy(line0,"It doesn't affect");
            snprintf(line1,36,"%s!",name);
        }
        break;
    case BE_FAILED:
        if (e->detail==SAME_STATUS) {
            int status=b->mon[e->side].status;
            snprintf(line0,36,"%s's",name);
            strcpy(line1,status&BS_SLEEP?"already asleep!":
                         status&BS_POISON?"already poisoned!":"already paralyzed!");
        } else if (e->detail>0 && e->detail<=EVA+1) {
            int which=e->detail-1;
            snprintf(line0,36,"%s's %s",name,stats[which]);
            strcpy(line1,b->effect[e->side].stage[which]>0?"won't rise anymore!":"won't drop anymore!");
        } else strcpy(line0,e->move==BD_HELPING_HAND?"But nothing happened.":"But it failed!");
        break;
    case BE_STAT: {
        snprintf(line0,36,"%s's %s",name,stats[e->detail]);
        strcpy(line1,e->amount>1?"rose sharply!":e->amount>0?"went up!":
                     e->amount< -1?"sharply fell!":"fell!");
        break;
    }
    case BE_STATUS: {
        static const char *const state[]={"getting pumped!","was seeded!","was poisoned!",
                                          "was burned!","paralyzed!","fell asleep!"};
        if (e->detail==GOT_ITEM) {
            const char *item=bag_display_name(e->amount);
            snprintf(line0,36,"%s stole",name);
            snprintf(line1,36,"%.18s from its foe!",*item?item:"an item");
        } else if (e->detail==GOT_POISON && e->side==b->acting &&
                   b->target!=e->side && ability(b,b->target)==BD_POISON_POINT) {
            // The contact ability belongs to the defender. The event and
            // HP/status indicators still refer to the poisoned attacker.
            display_nickname(b,b->target,nickname);
            snprintf(line0,36,"%s%s's Poison Point",team(b->target)?"Enemy ":"",nickname);
            snprintf(line1,36,"poisoned %s!",name);
        } else if (e->detail==GOT_PARALYSIS) {
            snprintf(line0,36,"%s's paralyzed!",name);
            strcpy(line1,"Maybe it can't attack!");
        } else {
            snprintf(line0,36,"%s%s",name,e->detail==GOT_FOCUS?"'s":"");
            strcpy(line1,state[e->detail-GOT_FOCUS]);
        }
        break;
    }
    case BE_BLOCKED: {
        static const char *const why[]={"flinched!","is fast asleep!","is frozen solid!","fully paralyzed!"};
        snprintf(line0,36,"%s%s",name,e->detail==BLOCK_PARALYSIS?"'s":"");
        strcpy(line1,why[e->detail-BLOCK_FLINCH]);
        break;
    }
    case BE_CURED:
        if (e->detail==CURE_POISON) {
            snprintf(line0,36,"%s recovered",name);
            snprintf(line1,36,"with %.24s.",bag_display_name(e->amount));
        } else snprintf(line0,36,"%s %s!",name,e->detail==CURE_SLEEP?"woke up":"was defrosted");
        break;
    case BE_RESIDUAL: {
        if (e->message) {
            snprintf(line0,36,"%s",name);
            snprintf(line1,36,"%.35s",e->message);
        } else if (e->detail==HURT_SEED) {
            strcpy(line0,"Leech Seed saps");
            snprintf(line1,36,"%s!",name);
        } else if (e->detail==HURT_RECOIL || e->detail==HURT_BURN) {
            snprintf(line0,36,"%s's",name);
            strcpy(line1,e->detail==HURT_RECOIL?"hit with recoil!":"hurt by its burn!");
        } else {
            strcpy(line0,name);
            strcpy(line1,"is hurt by poison!");
        }
        break;
    }
    case BE_HEAL:
        if (e->detail==HEAL_POTION) snprintf(line0,36,"%.10s used a Potion.",player);
        else if (e->detail==HEAL_ORAN || e->detail==HEAL_SITRUS) {
            snprintf(line0,36,"%s recovered",name);
            strcpy(line1,e->detail==HEAL_ORAN?"with Oran Berry.":"with Sitrus Berry.");
        } else {
            snprintf(line0,36,"%s regained",name);
            strcpy(line1,"health!");
        }
        break;
    case BE_FAINT: snprintf(line0,36,"%s fainted!",name); break;
    case BE_SAFARI_TOSS:
        snprintf(line0,36,e->detail==BATTLE_BAIT?"%.10s tossed some bait!":"%.10s threw a rock!",player);
        break;
    case BE_THROW: {
        const char *ball=bag_display_name(e->item);
        const char *article=strchr("AEIOU",ball[0])?"an":"a";
        int n=snprintf(line0,36,"%.10s threw %s",player,article);
        size_t len=strlen(ball);
        if (n>=0 && n+len+2<=35) {
            line0[n++]=' ';
            memcpy(line0+n,ball,len);
            line0[n+len]='!';
            line0[n+len+1]=0;
        } else snprintf(line1,36,"%.34s!",ball);
        break;
    }
    case BE_SHAKE: strcpy(line0,e->amount==1?"...":e->amount==2?"... ...":"... ... ..."); break;
    case BE_BREAK_FREE: {
        static const char *const miss[][2]={
            {"Oh no! The Pokémon","broke free!"}, {"Aww! It appeared","to be caught!"},
            {"Aargh!","Almost had it!"}, {"Shoot! It was so","close too!"}
        };
        strcpy(line0,miss[e->amount][0]);
        strcpy(line1,miss[e->amount][1]);
        break;
    }
    case BE_CAUGHT:
        if (b->critical_capture) {
            snprintf(line0,36,"Woah! %s",nickname);
            strcpy(line1,"was caught!");
        } else snprintf(line0,36,"Gotcha! %s was caught!",nickname);
        break;
    case BE_FLED:
        if (e->item==BAG_POKE_DOLL) {
            snprintf(line0,36,"%.10s used a %.16s!",player,bag_display_name(e->item));
            strcpy(line1,"Got away safely!");
        } else if (e->move==BD_TELEPORT) snprintf(line0,36,"%s fled from battle!",nickname);
        else if (e->move) snprintf(line0,36,"%s was blown away!",name);
        else if (team(e->side)) snprintf(line0,36,"Wild %s fled!",nickname);
        else if (ability(b,e->side)==BD_RUN_AWAY) {
            strcpy(line0,name);
            strcpy(line1,"fled using Run Away!");
        } else strcpy(line0,"Got away safely!");
        break;
    case BE_NO_ESCAPE:
        if (b->trainer) {
            strcpy(line0,"No! There's no running");
            strcpy(line1,"from a trainer battle!");
        } else strcpy(line0,"Can't escape!");
        break;
    case BE_PARTY_XP:
        // IslandWalker, InterfaceText1392_english.
        strcpy(line0,"The rest of the");
        strcpy(line1,"party gained EXP.!");
        break;
    case BE_XP:
        snprintf(line0,36,"%s gained",nickname);
        snprintf(line1,36,"%s%d EXP.!",traded_for_xp(b,party_peek(b->party,b->recipient))?
                 "a boosted ":"",e->amount);
        break;
    case BE_LEVEL:
        snprintf(line0,36,"%s grew to",nickname);
        snprintf(line1,36,"level %d!",e->amount);
        break;
    case BE_LEARNED:
        snprintf(line0,36,"%s learned",name);
        snprintf(line1,36,"%.30s!",bd_move(e->move)->name);
        break;
    case BE_DECLINED:
        snprintf(line0,36,"%s did not learn",nickname);
        snprintf(line1,36,"%.30s.",bd_move(e->move)->name);
        break;
    case BE_LOST:
        strcpy(line0,"No one can battle!");
        strcpy(line1,"Time to rest up.");
        break;
    case BE_MEGA:
        snprintf(line0,36,"%s Mega Evolved",name);
        snprintf(line1,36,"into %.28s!",bd_species(e->amount)->name);
        break;
    case BE_EFFECT:
        if(b->safari.active && e->detail==NOTE) {
            snprintf(line0,36,"%s %.24s",nickname,e->message);
            break;
        }
        if(e->doll==DOLL_HIT) {
            strcpy(line0,"The substitute took");
            snprintf(line1,36,"damage for %s!",name);
            break;
        }
        if(e->doll==DOLL_BREAK) {
            snprintf(line0,36,"%s's",name);
            strcpy(line1,"substitute faded!");
            break;
        }
        if (e->detail==ABILITY)
            property_label(line0,name,nickname,bd_ability_name(e->amount));
        else if (e->detail==ITEM)
            property_label(line0,name,nickname,bag_display_name(e->item));
        else if (e->detail==CHANGE) {
            snprintf(line0,36,"%s %.17s",name,e->message);
            snprintf(line1,36,"%.30s!",bd_move(e->amount)->name);
            break;
        } else snprintf(line0,36,"%s",name);
        snprintf(line1,36,"%.35s",e->message);
        break;
    case BE_FIELD:
        if (e->detail==DROP) {
            snprintf(line0,36,"%.10s found",player);
            snprintf(line1,36,"%.34s!",bag_display_name(e->item));
        } else if (e->detail==ITEM) {
            party_name(party_peek(b->party,e->amount),nickname);
            snprintf(line0,36,"%s found",nickname);
            snprintf(line1,36,"%.30s!",bag_display_name(e->item));
        } else snprintf(line0,36,"%.35s",e->message);
        break;
    case BE_NONE: break;
    }
}
