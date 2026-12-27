// Four stable battlefield positions share one clock. Selection is
// speculative until both player commands have been supplied. It may be
// undone without changing PP, items or the random stream.
void battle_init(Battle *b,Party *party,Bag *bag,uint32_t seed) {
    if (!b) return;
    memset(b,0,sizeof(*b));
    b->party=party;
    b->bag=bag;
    b->rng=seed?seed:0x49573634u;
    b->period=IW_DAY;
    memset(b->index,ABSENT,sizeof(b->index));
    memset(b->mega_slot,ABSENT,sizeof(b->mega_slot));
    for (int i=0;i<POS;i++) b->redirect_rank[i]=i;
    b->mega_mask[0]=b->mega_mask[1]=0x3f;
}
static int lead_slot(const Party *p,int start,int end) {
    for (int i=start;i<min_i(end,party_count(p));i++) if (valid_member(party_peek(p,i))) return i;
    return -1;
}
static bool open_battle(Battle *b,Party *enemy,bool doubles,const PartyMon *wild,
                        const PartyMon *extra,uint8_t guest_class) {
    if (!b || !b->party || (b->phase!=BATTLE_IDLE && b->phase!=BATTLE_DONE)) return false;
    int split=enemy && doubles?b->trainer_split:0;
    int player=lead_slot(b->party,0,PARTY_CAPACITY);
    int opponent=enemy?lead_slot(enemy,0,split?split:PARTY_CAPACITY):0;
    if (player<0 || opponent<0 || enemy==b->party ||
        (!enemy && (!valid_member(wild) || (doubles && !valid_member(extra))))) return false;
    PartyMon a={0},d={0};
    if (guest_class) {
        if (!enemy || !doubles || !valid_member(extra)) return false;
        d=*extra;
    } else if (!enemy) {
        a=*wild;
        if (doubles) d=*extra;
    }
    battle_init(b,b->party,b->bag,b->rng);
    b->trainer=enemy!=NULL;
    b->enemy=enemy;
    b->trainer_split=split;
    b->doubles=doubles;
    b->wild=a;
    b->wild_partner=d;
    b->guest_class=guest_class;
    send_out(b,WILD,opponent);
    if (doubles) {
        int next=enemy?replacement_slot(b,3):1;
        if (next>=0) send_out(b,3,next);
    }
    send_out(b,PLAYER,player);
    if (doubles) {
        int next=guest_class?BATTLE_GUEST_SLOT:replacement_slot(b,2);
        if (next>=0) send_out(b,2,next);
    }
    b->phase=BATTLE_EVENT;
    b->step=SEND;
    b->target=WILD;
    b->entered=living(b,PLAYER)|living(b,WILD);
    // Establish all suppressing abilities before publishing a disguised lead.
    for (int i=0;i<POS;i++) if (alive(b,i)) illusion(b,i);
    emit(b,BE_APPEARED,WILD,0,0);
    if (!enemy && alive(b,3)) emit(b,BE_APPEARED,3,0,0);
    return battle_advance(b);
}
bool battle_begin(Battle *b,const PartyMon *wild) {
    return open_battle(b,NULL,false,wild,NULL,0);
}
bool battle_begin_double(Battle *b,const PartyMon *first,const PartyMon *second) {
    return open_battle(b,NULL,true,first,second,0);
}
bool battle_begin_trainer(Battle *b,Party *enemy,bool doubles) {
    return enemy && open_battle(b,enemy,doubles,NULL,NULL,0);
}
bool battle_begin_guest(Battle *b,Party *enemy,const PartyMon *ally,uint8_t guest_class) {
    return guest_class && open_battle(b,enemy,true,NULL,ally,guest_class);
}
static bool reserved(const Battle *b,int slot) {
    for (int s=0;s<POS;s+=2)
        if ((b->ready&bit(s)) && b->choice[s].action==BATTLE_SWITCH && b->choice[s].slot==slot)
            return true;
    return false;
}
static bool can_target(const Battle *b,BattleAction action,int slot,int target,uint16_t item,bool mega,bool from_bag) {
    if (!b || !b->party || (mega && action!=BATTLE_MOVE)) return false;
    if (b->phase==BATTLE_LEARN_REQUIRED) {
        if (action!=BATTLE_LEARN || slot< -1 || slot>=FOUR) return false;
        if (slot<0) return true;
        const PartyMon *raw=party_peek(b->party,b->recipient);
        if (!raw) return false;
        BattleMon m;
        party_read(raw,&m);
        return !bd_hm_move(m.move[slot]);
    }
    if (b->phase==BATTLE_SHIFT_OFFER)
        return action==BATTLE_SWITCH && !item && (slot==-1 || available(b,PLAYER,slot));
    if (b->phase==BATTLE_SWITCH_REQUIRED) {
        if (action==BATTLE_RUN) return b->step==ASK_NEXT && !item;
        return action==BATTLE_SWITCH && available(b,PLAYER,slot);
    }
    if(b->safari.active) {
        if(b->phase!=BATTLE_CHOICE || mega || target < -1 || target>WILD)return false;
        if(action==BATTLE_BALL)return b->safari.balls && (!item || item==BAG_SAFARI_BALL);
        return !item && (action==BATTLE_BAIT || action==BATTLE_ROCK || action==BATTLE_RUN);
    }
    int s=b->chooser;
    if (b->phase!=BATTLE_CHOICE || !alive(b,s) || team(s)) return false;
    if (b->boss_weakened)
        return action==BATTLE_RUN || (action==BATTLE_BALL && can_throw(b,item?item:BAG_POKE_BALL));
    const BattleEffects *e=b->effect+s;
    if ((forced_move(e) || e->recharging) && action!=BATTLE_MOVE) return false;
    if (mega && (!battle_can_mega(b,s) || e->recharging || forced_move(e))) return false;
    int other=partner(s);
    bool pending=b->ready&bit(other);
    const BattleChoice *first=b->choice+other;
    switch (action) {
    case BATTLE_MOVE: {
        uint8_t slots[FOUR];
        if ((unsigned)slot>=FOUR || target< -1 || target>=POS) return false;
        if (!available_moves(b,s,slots)) slot=NO_SLOT;
        else if (!legal_move(b,s,slot)) return false;
        const BdMove *m=action_move(b,s,slot);
        return target<0 || (targets(b,s,m)&bit(target));
    }
    case BATTLE_SWITCH:
        return can_switch(b,s) && available(b,PLAYER,slot) && !reserved(b,slot);
    case BATTLE_RUN:return !b->trainer;
    case BATTLE_BALL:
        return (!b->trainer || from_bag) && !b->tournament && !(pending && first->action==BATTLE_BALL) &&
               can_throw(b,item?item:BAG_POKE_BALL);
    case BATTLE_POTION:
        item=BAG_POTION; slot=b->index[s]; target=-1;
        // fall through
    case BATTLE_ITEM:
        if (b->tournament || target< -1 || target>=FOUR) return false;
        if (pending && (first->action==BATTLE_ITEM || first->action==BATTLE_POTION) &&
            first->item==item && (first->slot==slot || bag_quantity(b->bag,item)<2)) return false;
        return usable(b,s,slot,target,item);
    default:return false;
    }
}
bool battle_can_target(const Battle *b,BattleAction action,int slot,int target,uint16_t item,bool mega) {
    return can_target(b,action,slot,target,item,mega,false);
}
bool battle_can_choose(const Battle *b,BattleAction action,int slot) {
    return battle_can_target(b,action,slot,-1,0,false);
}

static BattleChoice move_choice(const Battle *b,int s,int slot,int target,bool mega) {
    const BattleEffects *e=b->effect+s;
    const BdMove *m=action_move(b,s,slot);
    if (forced_move(e) && bd_move(e->locked_move)) {
        m=bd_move(e->locked_move);
        target=e->charge_target;
        slot=e->charge_slot;
    }
    if (target<0 || !selectable_target(b,s,m)) target=default_target(b,s,m);
    return (BattleChoice){.action=BATTLE_MOVE,.slot=slot,.target=target,.mega=mega,
                          .move=m->id,.priority=priority(b,s,m)};
}

#include "battle_ai.inc"

// ChoosePartnerBattleMove scores every legal attack against both enemies.
// Yellow's four attacks all select one target. Use the same damage preview
// as ordinary trainers and draw once amongst exact ties.
static BattleChoice guest_move(Battle *b) {
    uint8_t slots[FOUR],options[2*FOUR];
    int n=available_moves(b,RIGHT,slots),best=-1,count=0;
    for (int d=WILD;d<POS;d+=2) if (alive(b,d)) for (int i=0;i<n;i++) {
        int damage=min_i(254,estimate(b,RIGHT,d,action_move(b,RIGHT,slots[i])));
        if (damage<best) continue;
        if (damage>best) {best=damage; count=0;}
        options[count++]=d*FOUR+slots[i];
    }
    if (!count) return move_choice(b,RIGHT,NO_SLOT,-1,false);
    int choice=options[pick(b,count)];
    return move_choice(b,RIGHT,choice%FOUR,choice/FOUR,false);
}

static bool ordered_trainer(const Battle *b,int s) {
    // TrainerForcesPartyOrder ignores class zero and tournament battles.
    return team(s) && b->trainer && !b->tournament &&
        b->trainer_class[b->trainer_split && s==3] && (trainer_profile(b,s)&T_FIXED);
}

static bool lagging_item(const Battle *b,int s) {
    return held(b,s)==BAG_HELD_LAGGING_TAIL || has_item(b,s,BAG_FULL_INCENSE);
}
static int acceleration(Battle *b,int s) {
    if (b->effect[s].eaten_custap) {
        b->effect[s].eaten_custap=false;
        return 1;
    }
    if (held(b,s)==BAG_HELD_CUSTAP && !nervous(b,s) && pinch_item(b,s)) {
        item_note(b,s,b->mon[s].item,"let it move first!");
        consume(b,s);
        return 1;
    }
    if (ability(b,s)==BD_QUICK_DRAW && bd_move(b->choice[s].move)->category!=BD_STATUS && chance(b,30)) {
        ability_note(b,s,"let it move first!");
        return 1;
    }
    if (held(b,s)==BAG_HELD_QUICK_CLAW && byte_roll(b)<held_param(b,s)) {
        item_note(b,s,b->mon[s].item,"let it move first!");
        return 1;
    }
    return 0;
}
static int speed_modifier(Battle *b,int s) {
    const BattleChoice *c=b->choice+s;
    if (c->action!=BATTLE_MOVE) return 0;
    if (c->move==BD_PURSUIT && b->choice[(int)c->target].action==BATTLE_SWITCH)
        return 32;
    bool last=lagging_item(b,s);
    if (!b->doubles) {
        // DetermineMoveOrder enters CompareQuickMoveOrder only to break
        // a priority tie. Unequal incense ranks settle it before Custap.
        const BattleChoice *other=b->choice+(s^1);
        if (other->action!=BATTLE_MOVE || other->priority!=c->priority) return 0;
        if (last!=lagging_item(b,s^1)) return last?-1:0;
        return acceleration(b,s);
    }
    // DoublesTurnKeys builds every speed key, even without a tie.
    int quick=acceleration(b,s);
    return last?-1:quick;
}
static void turn_order(Battle *b,uint8_t *result,bool moves) {
    int rank[POS]={0},speed[POS],n=0;
    // SnapshotResidualOrder uses effective Speed in singles. In doubles,
    // DoublesSpeedKey reverses even the residual order under Trick Room.
    bool reverse=b->trick_room && (moves || b->doubles);
    memset(result,ABSENT,POS);
    for (int s=0;s<POS;s++) if (alive(b,s) && (!moves || (b->ready&bit(s)))) {
        if (moves) rank[s]=b->choice[s].priority*3+speed_modifier(b,s);
        speed[s]=battle_speed(b,s,true);
        int j=n++;
        while (j) {
            int prior=result[j-1];
            if (rank[prior]>rank[s] || (rank[prior]==rank[s] &&
                speed_first(b,speed[prior],speed[s],reverse))) break;
            result[j--]=prior;
        }
        result[j]=s;
    }
    if (moves) b->count=n;
}
static void start_turn(Battle *b) {
    b->turn++;
    b->switched=false;
    b->move=b->item=0;
    b->cursor=b->pending=0;
    if (b->guest_class && alive(b,RIGHT)) {
        b->choice[RIGHT]=guest_move(b);
        b->ready|=bit(RIGHT);
    }
    // DoublesTurnStart clears every slot before either trainer can
    // preview Assurance or another move that reads turn damage history.
    for (int s=0;s<POS;s++) if (alive(b,s)) {
        BattleEffects *e=b->effect+s;
        e->acted=e->flinch=e->endured=e->protected=e->helping=e->snatch=e->magic_coat=false;
        e->turn_hits=e->last_received=0;
        e->last_hit_by=ABSENT;
    }
    for (int s=0;s<POS;s++) if (alive(b,s)) {
        if (team(s)) {
            opposing_choice(b,s);
            b->ready|=bit(s);
        } else if (b->choice[s].action==BATTLE_MOVE && (b->ready&bit(s)) &&
                   !(s==PLAYER && b->choice[RIGHT].action==BATTLE_RUN)) b->escapes=0;
        b->slot[s]=b->choice[s].slot;
        // ParsePlayerAction / ParseEnemyAction end Rage when a different
        // command is selected, before a faster opponent can build it.
        if (b->choice[s].action!=BATTLE_MOVE || b->choice[s].move!=BD_RAGE) {
            b->effect[s].rage=false;
            b->effect[s].rage_count=0;
        }
    }
    // Resolve both Mega choices using pre-transformation speed. Determine
    // the actual moves' order only after the new stats and abilities exist.
    b->count=0;
    for (int s=0;s<POS;s++)
        if ((b->ready&bit(s)) && b->choice[s].mega) b->order[b->count++]=s;
    if (b->count==2 && !speed_first(b,battle_speed(b,b->order[0],true),
        battle_speed(b,b->order[1],true),b->doubles && b->trick_room)) {
        int tmp=b->order[0];
        b->order[0]=b->order[1];
        b->order[1]=tmp;
    }
    b->step=MEGA;
    b->phase=BATTLE_EVENT;
}
// DoublesChooseAction commits a Bag use or switch before the next menu.
// The queued port still permits undo up to confirmation of the second
// command, then resolves the committed action before Run or Poke Doll.
static bool after_partner(const Battle *b,int s) {
    if (s!=RIGHT) return false;
    int action=b->choice[PLAYER].action;
    return action==BATTLE_SWITCH || action==BATTLE_ITEM || action==BATTLE_POTION || action==BATTLE_BALL;
}
static bool escape_blocked(const Battle *b,int s) {
    return b->fixed_trap || self_trap(b,s) || held_by_foe(b,s);
}
// The battle menu shows why Run is unavailable and returns to the same
// chooser, keeping the partner's pending choice and all turn timers.
static bool deny_run(Battle *b,int s) {
    b->acting=b->target=s;
    b->move=b->item=0;
    b->phase=BATTLE_EVENT;
    b->step=RETURN_TO_MENU;
    emit(b,BE_NO_ESCAPE,s,0,0);
    return battle_advance(b);
}
bool battle_menu_run(Battle *b) {
    if (!b || b->phase!=BATTLE_CHOICE) return false;
    return b->trainer?deny_run(b,b->chooser):battle_choose(b,BATTLE_RUN,0);
}
static void try_escape(Battle *b,int s);
static bool choose_target(Battle *b,BattleAction action,int slot,int target,uint16_t item,bool mega,int row) {
    if (!can_target(b,action,slot,target,item,mega,row>=0)) return false;
    int s=b->chooser;
    if (b->safari.active) safari_choose(b,action);
    else if (action==BATTLE_LEARN) {
        b->phase=BATTLE_EVENT;
        finish_learn(b,slot);
    } else if (b->boss_weakened && b->phase==BATTLE_CHOICE) {
        b->phase=BATTLE_EVENT;
        b->acting=s;
        b->move=0;
        if (action==BATTLE_BALL) start_throw(b,s,item?item:BAG_POKE_BALL,row);
        else { b->result=BATTLE_WON; b->step=DONE; }
    } else if (b->phase==BATTLE_SHIFT_OFFER) {
        // EnemySwitch has already selected and loaded the opponent. Show
        // its send-out before the optional recall, including last-mon text.
        b->phase=BATTLE_EVENT;
        b->step=slot<0?REPLACE:SHIFT_RECALL;
        if (slot>=0) b->replacement=slot;
        emit(b,BE_SEND,WILD,0,0);
        sync_gas(b);
    } else if (b->phase==BATTLE_SWITCH_REQUIRED) {
        b->phase=BATTLE_EVENT;
        if (action==BATTLE_RUN) try_escape(b,s);
        else {
            replace(b,s,slot,b->passed);
            b->passed=false;
            b->step=REPLACE;
        }
    } else if (action==BATTLE_RUN && escape_blocked(b,s)) {
        return deny_run(b,s);
    } else {
        // DoublesChooseAction resolves Run in the menu, before either
        // Mega Evolution. A failed Speed roll spends only this command.
        if (b->doubles && action==BATTLE_RUN && !after_partner(b,s)) {
            if (b->ready && b->choice[PLAYER].action==BATTLE_MOVE) b->escapes=0;
            b->acting=b->target=s;
            b->phase=BATTLE_EVENT;
            try_escape(b,s);
            if (b->result==BATTLE_FLED) return battle_advance(b);
        }
        if (action==BATTLE_MOVE) {
            uint8_t slots[FOUR];
            if (!available_moves(b,s,slots)) slot=NO_SLOT;
            b->choice[s]=move_choice(b,s,slot,target,mega);
        } else {
            if (action==BATTLE_POTION) { item=BAG_POTION; slot=b->index[s]; target=-1; }
            if (action==BATTLE_BALL && !item) item=BAG_POKE_BALL;
            b->choice[s]=(BattleChoice){.action=action,.slot=slot,.item=item,.target=target,.bag_row=row,
                .priority=action==BATTLE_SWITCH?8:9};
            if (action==BATTLE_RUN || item==BAG_POKE_DOLL) {
                // Priority 7 follows switches (8) and Bag actions (9).
                if (after_partner(b,s)) b->choice[s].priority=7;
                else if (action==BATTLE_RUN) b->choice[s].priority=12;
                else if (b->doubles) {
                    b->acting=b->target=s;
                    b->move=0;
                    b->item=item;
                    b->action=action;
                    b->phase=BATTLE_EVENT;
                    b->step=RETURN_TO_MENU;
                    use_item(b,s,b->choice+s);
                    return battle_advance(b);
                }
            }
        }
        b->ready|=bit(s);
        int next=first_in(living(b,PLAYER)&~b->ready);
        if (next>=0 && !guest_lane(b,next) && item!=BAG_POKE_DOLL) {
            b->chooser=next;
            if (action==BATTLE_RUN) {
                b->step=RETURN_TO_MENU;
                return battle_advance(b);
            }
            return true;
        }
        start_turn(b);
    }
    return battle_advance(b);
}
bool battle_choose_target(Battle *b,BattleAction action,int slot,int target,uint16_t item,bool mega) {
    return choose_target(b,action,slot,target,item,mega,-1);
}
bool battle_choose_item(Battle *b,uint16_t item,int row,int slot,int move) {
    const BagItem *data=bag_item(item);
    if (!data || !b || b->safari.active || b->phase!=BATTLE_CHOICE || b->chooser>=POS ||
        !b->bag || bag_id(b->bag,data->pocket,row)!=item) return false;
    int other=partner(b->chooser);
    const BattleChoice *first=b->choice+other;
    // Two matching stacks in a pocket don't let both partners reserve
    // the last unit of the same stack. The other row is still selectable.
    if ((b->ready&bit(other)) && first->action==BATTLE_ITEM && first->item==item &&
        first->bag_row==row && bag_stack(b->bag,data->pocket,row)<2) return false;
    BattleAction action=data->pocket==BAG_BALLS?BATTLE_BALL:BATTLE_ITEM;
    return choose_target(b,action,slot,move,item,false,row);
}
bool battle_choose(Battle *b,BattleAction action,int slot) {
    return battle_choose_target(b,action,slot,-1,0,false);
}
bool battle_undo(Battle *b) {
    if (!b || b->phase!=BATTLE_CHOICE || !b->ready) return false;
    int s=first_in(b->ready&living(b,PLAYER));
    if (s<0 || b->choice[s].action==BATTLE_RUN) return false;
    b->choice[s]=(BattleChoice){0};
    b->ready&=~bit(s);
    b->chooser=s;
    return true;
}
static bool escape(Battle *b,int s) {
    if (escape_blocked(b,s)) return false;
    if (ability(b,s)==BD_RUN_AWAY || typed(b,s,BD_GHOST)) return true;
    if (held(b,s)==BAG_HELD_ESCAPE) {
        item_note(b,s,b->mon[s].item,"helped it escape!");
        return true;
    }
    int ours=battle_speed(b,s,false),theirs=battle_speed(b,foe(b,s),false);
    // TryToRunAwayFromBattle passes only the low byte to hDivisor.
    int divisor=(theirs/4)&255,attempts=b->escapes++;
    if (ours>=theirs || !divisor) return true;
    int limit=ours*32/divisor+30*attempts;
    return limit>255 || byte_roll(b)<=limit;
}
static void try_escape(Battle *b,int s) {
    b->action=BATTLE_RUN;
    b->move=b->item=0;
    if (escape(b,s)) {
        b->step=DONE;
        b->result=BATTLE_FLED;
        emit(b,BE_FLED,s,0,0);
    } else emit(b,BE_NO_ESCAPE,s,0,0);
}
// TryEnemyFlee runs at the start of the wild monster's own action.
// A faster sleep or trapping move can still prevent that same escape.
static bool wild_flee(Battle *b,int s) {
    if (b->trainer || b->doubles || b->wild_mega || b->fixed_trap || !team(s) ||
        (b->mon[s].status&(BS_FREEZE|BS_SLEEP)) || self_trap(b,s) || held_by_foe(b,s))
        return false;
    if (b->roaming) return true;
    switch (b->mon[s].species) {
    case BD_ARTICUNO_GALAR: case BD_ZAPDOS_GALAR: case BD_MOLTRES_GALAR:
    case BD_RAIKOU: case BD_ENTEI:
        return true;
    case BD_CUBONE: case BD_ARTICUNO: case BD_ZAPDOS: case BD_MOLTRES:
    case BD_QUAGSIRE: case BD_DELIBIRD: case BD_PHANPY: case BD_TEDDIURSA:
        return byte_roll(b)>=128;
    case BD_MAGNEMITE: case BD_GRIMER: case BD_TANGELA: case BD_MR__MIME:
    case BD_EEVEE: case BD_PORYGON: case BD_DRATINI: case BD_DRAGONAIR:
    case BD_TOGETIC: case BD_UMBREON: case BD_UNOWN: case BD_SNUBBULL:
    case BD_HERACROSS: {
        unsigned n=byte_roll(b);
        return n>=128 && 2*(n-128)<51;
    }
    default:return false;
    }
}
static void next_action(Battle *b) {
    while (b->cursor<b->count) {
        int s=b->order[b->cursor++];
        if (!alive(b,s) || !(b->ready&bit(s)) || !living(b,1-team(s))) continue;
        const BattleChoice *c=b->choice+s;
        b->acting=s;
        b->action=c->action;
        b->target=c->action==BATTLE_MOVE?c->target:s;
        b->item=c->item;
        b->move=0;
        b->effect[s].acted=true;
        b->step=END_ACTION;
        switch (c->action) {
        case BATTLE_SWITCH:
            if (!available(b,team(s),c->slot)) { failed(b,s); return; }
            b->replacement=c->slot;
            b->step=RECALL;
            emit(b,BE_RECALL,s,0,0);
            break;
        case BATTLE_MOVE:
            if (wild_flee(b,s)) {
                b->step=DONE;
                b->result=BATTLE_FLED;
                emit(b,BE_FLED,s,0,0);
            } else begin_move(b,s);
            break;
        case BATTLE_RUN:
            // In doubles the menu already resolved this failed attempt.
            if (!b->doubles || after_partner(b,s)) try_escape(b,s);
            break;
        case BATTLE_BALL:start_throw(b,s,c->item,c->bag_row);break;
        case BATTLE_POTION: case BATTLE_ITEM:
            if (team(s)) apply_trainer_item(b,s);
            else use_item(b,s,c);
            break;
        default:break;
        }
        return;
    }
    b->move=b->item=0;
    b->pending=0;
    turn_order(b,b->turn_order,false);
    b->step=RESIDUAL;
}

static void ask_choice(Battle *b) {
    b->phase=BATTLE_CHOICE;
    b->event=(BattleEvent){0};
    memset(b->choice,0,sizeof(b->choice));
    b->ready=0;
    b->chooser=first_in(living(b,PLAYER));
}
static void enter_position(Battle *b,int s) {
    b->entered&=~bit(s);
    b->acting=b->target=s;
    entrance(b,s);
}
static void enter_next(Battle *b) {
    int s=first_in(b->entered);
    if (s<0) return;
    int best=battle_speed(b,s,true);
    for (int i=s+1;i<POS;i++) if (b->entered&bit(i)) {
        int speed=battle_speed(b,i,true);
        if (b->doubles && b->trick_room?speed<best:speed>best) {s=i;best=speed;}
    }
    enter_position(b,s);
}
// PivotPursuit spends an opponent's still-pending action on the departing
// battler. Move it to the front of the remaining queue, keeping the pending
// switch until the hit and its faint check have resolved.
static bool intercept_pivot(Battle *b) {
    int s=b->acting;
    if (!(b->pending_switch&bit(s)) || b->saved_step!=ACTION) return false;
    const BdMove *m=bd_move(b->move);
    if (!m || (m->effect!=BD_EFFECT_SWITCH_HIT && m->id!=BD_PARTING_SHOT &&
               m->id!=BD_CHILLY_RECEPTION && m->id!=BD_TELEPORT)) return false;
    int d=team(b->target)!=team(s)?b->target:foe(b,s);
    const BattleChoice *c=b->choice+d;
    if (!alive(b,d) || !(b->ready&bit(d)) || c->action!=BATTLE_MOVE ||
        c->move!=BD_PURSUIT || c->target!=s) return false;
    for (int i=b->cursor;i<b->count;i++) if (b->order[i]==d) {
        while (i>b->cursor) { b->order[i]=b->order[i-1]; i--; }
        b->order[i]=d;
        b->step=ACTION;
        return true;
    }
    return false;
}
static int random_replacement(Battle *b,int s) {
    if (guest_lane(b,s)) return -1;
    uint8_t slots[PARTY_CAPACITY];
    int n=0;
    for (int i=0;i<party_count(side_party(b,s));i++) {
        if (team(s) && b->trainer_split && (i>=b->trainer_split)!=(s==3)) continue;
        if (available(b,team(s),i)) slots[n++]=i;
    }
    return n?slots[pick(b,n)]:-1;
}
// Forced displacement and Baton Pass interrupt an action. Regular KO
// replacements wait until the end of the turn, including any residuals.
static void replacements(Battle *b) {
    // DoublesReplaceFainted fills every vacant position before Spikes
    // and entrance abilities. Mid-turn pivots still enter immediately.
    bool batch=b->doubles && b->saved_step==CHOOSE;
    if (b->entered && !batch) {
        // In Shift, PlayerSwitch finishes the player's entry before
        // LoadEnemyPartyMonForEntrance applies the opponent's hazards.
        if (!b->doubles && b->entered==(bit(PLAYER)|bit(WILD))) enter_position(b,PLAYER);
        else enter_next(b);
        b->resume=REPLACE;
        b->step=CHECK_FAINT;
        return;
    }
    if (finish_eject_items(b) || intercept_pivot(b)) return;
    for (int s=0;s<POS;s++) {
        bool automatic=b->forced&bit(s),requested=b->pending_switch&bit(s);
        bool defeated=b->saved_step==CHOOSE && present(b,s) && !alive(b,s);
        if (!automatic && !requested && !defeated) continue;
        b->forced&=~bit(s);
        b->pending_switch&=~bit(s);
        int slot=automatic?random_replacement(b,s):replacement_slot(b,s);
        if (team(s) && b->trainer && !automatic) slot=trainer_replacement(b,s,slot);
        if (slot<0) {
            if (defeated && b->doubles) leave_position(b,s);
            continue;
        }
        b->acting=b->target=s;
        b->passed=b->passed && requested && !automatic && b->choice[s].move==BD_BATON_PASS;
        // CheckWhetherToAskSwitch / IngrainCheckWhetherToAskSwitch. The
        // previous foe's traps have ended, so only the user's own effects
        // can prevent this change. A pivot or double KO already chose once.
        if (defeated && s==WILD && b->shift_style && b->trainer && !b->doubles &&
            b->turn && !b->switched && alive(b,PLAYER) && can_switch(b,PLAYER)) {
            load_replacement(b,s,slot,false);
            b->entry_hp=b->mon[s].hp;
            b->chooser=PLAYER;
            b->phase=BATTLE_SHIFT_OFFER;
            b->event=(BattleEvent){0};
        } else if (!team(s) && !automatic) {
            b->chooser=s;
            // core.asm: AskUseNextPokemon. DoublesPlayerSendIn and living
            // pivots always go straight to the noncancelable party picker.
            if (defeated && !b->trainer && !b->doubles && !b->boss_weakened && alive(b,WILD))
                b->step=ASK_NEXT;
            b->phase=BATTLE_SWITCH_REQUIRED;
            b->event=(BattleEvent){0};
        } else {
            replace(b,s,slot,b->passed);
            b->passed=false;
        }
        return;
    }
    // ENTRY applies the complete group in speed order, then checks for
    // hazard KOs before handing the next turn back to the player.
    b->step=b->entered?ENTRY:b->saved_step;
}
static void step_battle(Battle *b) {
    int s=b->acting,d=b->target;
    switch (b->step) {
    case SEND:
        if (b->tournament) tournament_items(b,false);
        if (b->trainer && (trainer_profile(b,WILD)&T_GYM)) care_gym(b->party);
        if (b->trainer) for (int i=1;i<POS;i+=2) if (alive(b,i)) emit(b,BE_SEND,i,0,0);
        for (int i=0;i<POS;i+=2) if (alive(b,i)) emit(b,BE_SEND,i,0,0);
        start_wild_mega(b);
        b->step=ENTRY;
        break;
    case ENTRY:
        if (b->entered) enter_next(b);
        else { b->saved_step=CHOOSE; b->resume=REPLACE; b->step=CHECK_FAINT; }
        break;
    case CHOOSE:ask_choice(b);break;
    case MEGA:
        while (b->pending<b->count) {
            int i=b->order[b->pending++];
            if (!b->choice[i].mega || !battle_can_mega(b,i)) continue;
            b->acting=b->target=i;
            mega_evolve(b,i);
            entrance_ability(b,i);
            return;
        }
        for (int i=0;i<POS;i++)
            if ((b->ready&bit(i)) && b->choice[i].action==BATTLE_MOVE)
                b->choice[i].priority=priority(b,i,bd_move(b->choice[i].move));
        turn_order(b,b->order,true);
        b->first=b->acting=b->order[0];
        b->saved_step=ACTION;
        finish_eject_items(b);
        b->step=b->pending_switch?REPLACE:ACTION;
        break;
    case ACTION:next_action(b);break;
    case USE_MOVE:execute_move(b);break;
    case RESOLVE:
        resolve_target(b);
        if (b->step==RESOLVE && alive(b,b->target)) eat(b,b->target);
        break;
    case HIT:strike(b);break;
    case AFTER_HIT:
        b->step=SECONDARY;
        if (!b->blocked && b->damage) hit_response(b,s,d,bd_move(b->move));
        break;
    case SECONDARY:secondary(b);break;
    case ITEMS:
        b->effect[d].burst_airborne=false;
        eat(b,d);
        eat(b,s);
        b->step=b->hits && alive(b,s) && alive(b,d)?HIT:RESOLVE;
        break;
    case END_MOVE:
        if (ability(b,s)==BD_MOLD_BREAKER)
            for (int i=0;i<POS;i++) restore_ability_status(b,i);
        end_move(b);
        break;
    case END_ACTION:
        finish_pickpocket(b,s);
        // A blocked turn, full miss, failed effect or lost item breaks the
        // streak. A landed hit still counts when its secondary effect fails.
        if (b->action==BATTLE_MOVE && (!b->move_succeeded || held(b,s)!=BAG_HELD_METRONOME))
            clear_metronome(b->effect+s);
        if (alive(b,s)) eat(b,s);
        b->saved_step=ACTION;
        b->resume=REPLACE;
        b->step=CHECK_FAINT;
        break;
    case RESIDUAL:residual(b);break;
    case SHAKE:throw_ball(b);break;
    case SAFARI_MENU:safari_menu(b);break;
    case SAFARI_REPLY:safari_reply(b);break;
    case XP:reward(b);break;
    case LEVEL:grow(b);break;
    case LEARN:learn(b);break;
    case REPLACE:replacements(b);break;
    case ASK_NEXT:
        // Only a failed escape returns here, after the failure message.
        // Force the replacement without taking a turn or offering a retry.
        b->step=REPLACE;
        b->phase=BATTLE_SWITCH_REQUIRED;
        b->event=(BattleEvent){0};
        break;
    case RETURN_TO_MENU:
        b->phase=BATTLE_CHOICE;
        b->event=(BattleEvent){0};
        break;
    case SHIFT_RECALL:
        b->acting=b->target=PLAYER;
        b->step=SHIFT_SEND;
        emit(b,BE_RECALL,PLAYER,0,0);
        break;
    case SHIFT_SEND:
        // EnemySwitch resets participation before sending the chosen
        // member. The recalled lead never fought this new opponent.
        b->reward_mask[WILD]=0;
        replace(b,PLAYER,b->replacement,false);
        b->step=REPLACE;
        break;
    case RECALL:
        replace(b,s,b->replacement,false);
        b->step=REPLACE;
        b->saved_step=ACTION;
        break;
    case CHECK_FAINT:check_faint(b);break;
    case BOSS_CHOICE:
        note(b,WILD,"lost its strength! Catch it now?");
        b->step=REPLACE;
        b->saved_step=CHOOSE;
        break;
    case DONE:
        // EndBattle, WinTrainerBattle and ordinary escapes explicitly
        // trigger Natural Cure. Regenerator only runs on switching out.
        if (b->result==BATTLE_WON || b->result==BATTLE_LOST || b->boss_weakened ||
            (b->result==BATTLE_FLED && !b->move && !b->item))
            for (int i=PLAYER;i<POS;i+=2)
                if (alive(b,i) && ability(b,i)==BD_NATURAL_CURE) clear_status(b,i);
        sync_all(b);
        if (b->tournament) tournament_items(b,true);
        else restore_items(b);
        for (int i=0;i<POS;i++) if (present(b,i) && side_party(b,i))
            party_read(record(b,i),b->mon+i);
        if (b->amulet_coin) b->money=min_i(0xffffff,2*b->money);
        prizes(b);
        b->step=FINISHED;
        break;
    case FINISHED:
        if (b->result==BATTLE_CAUGHT && b->victim==3) b->wild=b->wild_partner;
        b->phase=BATTLE_DONE;
        b->event=(BattleEvent){0};
        break;
    }
}
bool battle_advance(Battle *b) {
    if (!b || b->phase!=BATTLE_EVENT) return false;
    while (b->phase==BATTLE_EVENT) {
        if (b->cue_head<b->cue_count) {
            b->event=b->cue[b->cue_head++];
            if (b->cue_head==b->cue_count) b->cue_count=b->cue_head=0;
            return true;
        }
        int step=b->step;
        step_battle(b);
        if (step==SEND || step==ENTRY || step==MEGA || step==END_MOVE ||
            step==CHECK_FAINT || (step==REPLACE && b->phase!=BATTLE_SHIFT_OFFER) ||
            step==SHIFT_SEND || step==RESIDUAL || step==END_ACTION)
            sync_gas(b);
        if (b->cue_count) apply_mirror_herbs(b);
        if (b->phase!=BATTLE_DONE && b->step!=FINISHED) sync_all(b);
    }
    return true;
}
