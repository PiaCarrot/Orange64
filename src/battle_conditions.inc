// The source keeps volatile battle substatuses separate from party status.
static void consume(Battle *b,int s);
static bool can_switch(const Battle *b,int s);
static bool stage_from(Battle *b,int from,int s,int which,int delta,bool required,bool react) {
    if (!alive(b,s)) return false;
    BattleEffects *e=b->effect+s;
    bool enemy=team(s)!=team(from);
    int a=enemy?defense_ability(b,from,s):ability(b,s);
    if (a==BD_CONTRARY) delta=-delta;
    if (a==BD_SIMPLE) delta*=2;
    if (delta<0 && enemy) {
        if ((b->team[team(s)].mist && ability(b,from)!=BD_INFILTRATOR) ||
            has_item(b,s,BAG_CLEAR_AMULET)) {
            if (required) immune(b,s);
            return false;
        }
        if (a==BD_CLEAR_BODY || a==BD_WHITE_SMOKE || (which==ATK && a==BD_HYPER_CUTTER) ||
            (which==ACC && (a==BD_KEEN_EYE || a==BD_MINDS_EYE)) ||
            (which==DEF && a==BD_BIG_PECKS)) {
            if (required) {
                if (a==BD_KEEN_EYE) immune(b,s);
                else ability_note(b,s,"prevented the stat loss!");
            }
            return false;
        }
    }
    int8_t *current=&e->stage[which];
    delta=clamp_i(*current+delta,-6,6)-*current;
    if (!delta) {
        if (required) emit(b,BE_FAILED,s,which+1,0);
        return false;
    }
    *current+=delta;
    emit(b,BE_STAT,s,which,delta);
    if (!react) return true;
    // ReactToOpponentStatDrop goes through RaiseStat. Mirror Herb copies
    // the actual increase, including a capped one-stage increase.
    if (delta<0 && enemy && (a==BD_DEFIANT || a==BD_COMPETITIVE))
        stage_from(b,s,s,a==BD_DEFIANT?ATK:SPA,2,false,true);
    if (delta>0) {
        for (int d=1-team(s);d<POS;d+=2) {
            if (!alive(b,d) || !has_item(b,d,BAG_MIRROR_HERB)) continue;
            uint8_t *pending=&b->effect[d].mirror[which];
            *pending=min_i(12,*pending+delta);
        }
    }
    // RecordEjectPackDrop ignores the two drops between
    // BeginPartingShotDrops and EndPartingShotDrops.
    if (delta<0 && has_item(b,s,BAG_EJECT_PACK) &&
        !(b->step==RESOLVE && b->move==BD_PARTING_SHOT)) e->eject_pack=true;
    return true;
}
// held_mirror_herb.asm collects every positive stage of a grouped change
// before consuming the item. A copy cannot trigger a second Mirror Herb.
static void apply_mirror_herbs(Battle *b) {
    for (int s=0;s<POS;s++) {
        if (!alive(b,s) || !has_item(b,s,BAG_MIRROR_HERB)) continue;
        uint8_t *pending=b->effect[s].mirror;
        bool used=false;
        for (int i=0;i<7;i++) if (pending[i]) {
            if (!used) {
                consume(b,s);
                item_note(b,s,BAG_MIRROR_HERB,"copied the stat boost!");
                used=true;
            }
            stage_from(b,s,s,i,pending[i],false,false);
            pending[i]=0;
        }
    }
}
static bool change(Battle *b,int from,int s,int which,int delta,bool required) {
    return stage_from(b,from,s,which,delta,required,true);
}
static bool boost(Battle *b,int s,int which,int delta) {
    return change(b,s,s,which,delta,false);
}
static bool can_raise(const Battle *b,int s,int which) {
    int n=b->effect[s].stage[which];
    return ability(b,s)==BD_CONTRARY?n>-6:n<6;
}
static bool stat_group(Battle *b,int s,unsigned mask,int delta) {
    bool any=false;
    for (int i=0;i<7;i++) if (mask&bit(i)) any|=boost(b,s,i,delta);
    return any;
}
static bool safeguard(const Battle *b,int from,int s) {
    return team(from)!=team(s) && b->team[team(s)].safeguard && ability(b,from)!=BD_INFILTRATOR;
}
static bool uproar_blocks_sleep(const Battle *b,int recipient_ability) {
    if (recipient_ability==BD_SOUNDPROOF || recipient_ability==BD_CACOPHONY) return false;
    for (int s=0;s<POS;s++) if (alive(b,s) && b->effect[s].uproar) return true;
    return false;
}
// Terrain_CheckStatusTargetGrounded snapshots airborne status before a
// hit bursts an Air Balloon. Later strikes use the live grounding again.
static bool status_grounded(const Battle *b,int s) {
    return !b->effect[s].burst_airborne && terrain_grounded(b,s);
}
static bool confuse(Battle *b,int from,int s,bool required) {
    BattleEffects *e=b->effect+s;
    if (!alive(b,s) || e->confused) return false;
    if (defense_ability(b,from,s)==BD_OWN_TEMPO || safeguard(b,from,s) ||
        held(b,s)==BAG_HELD_PREVENT_CONFUSE || (status_grounded(b,s) && b->terrain==BT_MISTY)) {
        if (required) immune(b,s);
        return false;
    }
    e->confused=true;
    e->confusing=2+pick(b,4);
    return note(b,s,"became confused!");
}
static bool attract(Battle *b,int from,int s,bool required) {
    BattleEffects *e=b->effect+s;
    if (!alive(b,s) || !opposite(b,from,s) || e->infatuated ||
        defense_ability(b,from,s)==BD_OBLIVIOUS) return required && failed(b,s);
    e->infatuated=true;
    e->infatuator=from;
    note(b,s,"fell in love!");
    if (has_item(b,s,BAG_DESTINY_KNOT) && !b->effect[from].infatuated &&
        ability(b,from)!=BD_OBLIVIOUS) {
        b->effect[from].infatuated=true;
        b->effect[from].infatuator=s;
        note(b,from,"fell in love too!");
    }
    return true;
}
static bool status_blocked(const Battle *b,int from,int s,int status,bool bypass_guard) {
    int ab=defense_ability(b,from,s),h=held(b,s);
    if ((!bypass_guard && safeguard(b,from,s)) || (status_grounded(b,s) && b->terrain==BT_MISTY) ||
        (ab==BD_LEAF_GUARD && local_weather(b,s)==BW_SUN)) return true;
    if (status&BS_SLEEP)
        return ab==BD_INSOMNIA || ab==BD_VITAL_SPIRIT || defended_by(b,from,s,BD_SWEET_VEIL) ||
            uproar_blocks_sleep(b,ab) || h==BAG_HELD_PREVENT_SLEEP ||
            (status_grounded(b,s) && b->terrain==BT_ELECTRIC);
    if (status&BS_POISON)
        return ab==BD_IMMUNITY || defended_by(b,from,s,BD_PASTEL_VEIL) || h==BAG_HELD_PREVENT_POISON ||
            ((typed(b,s,BD_POISON) || typed(b,s,BD_STEEL)) && ability(b,from)!=BD_CORROSION);
    if (status==BS_BURN) return typed(b,s,BD_FIRE) || ab==BD_WATER_VEIL || h==BAG_HELD_PREVENT_BURN;
    if (status==BS_PARALYSIS)
        return typed(b,s,BD_ELECTRIC) || ab==BD_LIMBER || h==BAG_HELD_PREVENT_PARALYZE;
    if (status==BS_FREEZE)
        return typed(b,s,BD_ICE) || ab==BD_MAGMA_ARMOR || h==BAG_HELD_PREVENT_FREEZE ||
               move_weather(b,from,s)==BW_SUN;
    return false;
}
static bool immune_status(const Battle *b,int from,int s,int status) {
    return status_blocked(b,from,s,status,false);
}
// TryActivateSynchronize and TryActivatePoisonTouch bypass Safeguard.
// Their type, terrain, ability and item checks still apply. Contact
// reactions such as Effect Spore explicitly call SafeCheckSafeguard.
static bool apply_status(Battle *b,int from,int s,int status,bool required,bool bypass_guard) {
    BattleMon *m=b->mon+s;
    if (!alive(b,s) || m->status) {
        if (required) emit(b,BE_FAILED,s,m->status&status?SAME_STATUS:0,0);
        return false;
    }
    if (status_blocked(b,from,s,status,bypass_guard)) {
        if (required) immune(b,s);
        return false;
    }
    m->status=status==BS_SLEEP?2+pick(b,3):status;
    b->effect[s].toxic_turn=0;
    if (status==BS_FREEZE) note(b,s,"was frozen solid!");
    else if (status&BS_TOXIC) note(b,s,"was badly poisoned!");
    else {
        int detail=status==BS_POISON?GOT_POISON:status==BS_BURN?GOT_BURN:
                   status==BS_PARALYSIS?GOT_PARALYSIS:GOT_SLEEP;
        emit(b,BE_STATUS,s,detail,0);
    }
    if (s!=from && ability(b,s)==BD_SYNCHRONIZE && !b->mon[from].status &&
        (status&(BS_POISON|BS_BURN|BS_PARALYSIS)))
        apply_status(b,s,from,status,false,true);
    return true;
}
static bool inflict(Battle *b,int from,int s,int status,bool required) {
    return apply_status(b,from,s,status,required,false);
}
static void clear_status(Battle *b,int s) {
    b->mon[s].status=0;
    b->effect[s].toxic_turn=0;
    b->effect[s].nightmare=false;
}
static void reset_confusion(BattleEffects *e) {
    e->confused=false;
    e->confusing=0;
}
// RestoreAbilityStatus applies on entry, when a new ability is acquired,
// after Mold Breaker and when Neutralizing Gas is lifted. Leaf Guard
// only prevents new status and deliberately does not appear here.
static void restore_ability_status(Battle *b,int s) {
    if (!alive(b,s)) return;
    int status=b->mon[s].status;
    BattleEffects *e=b->effect+s;
    int ab=ability(b,s);
    if (ab!=BD_UNBURDEN) e->unburden=false;
    if (ab!=BD_CUD_CHEW) e->cud=0;
    switch (ab) {
    case BD_OWN_TEMPO:reset_confusion(e);return;
    case BD_OBLIVIOUS:e->taunt=0;e->infatuated=false;return;
    case BD_INSOMNIA:case BD_VITAL_SPIRIT:status&=BS_SLEEP;break;
    case BD_IMMUNITY:case BD_PASTEL_VEIL:status&=BS_POISON;break;
    case BD_LIMBER:status&=BS_PARALYSIS;break;
    case BD_WATER_VEIL:status&=BS_BURN;break;
    case BD_MAGMA_ARMOR:status&=BS_FREEZE;break;
    default:return;
    }
    if (status) clear_status(b,s);
}
static void flinch(Battle *b,int from,int s) {
    if (b->effect[s].acted || defense_ability(b,from,s)==BD_INNER_FOCUS) return;
    b->effect[s].flinch=true;
}
static bool self_trap(const Battle *b,int s) {
    return (b->effect[s].ingrain || b->effect[s].no_retreat) &&
        !typed(b,s,BD_GHOST) && ability(b,s)!=BD_RUN_AWAY && held(b,s)!=BAG_HELD_ESCAPE;
}
static bool held_by_foe(const Battle *b,int s) {
    const BattleEffects *e=b->effect+s;
    if (typed(b,s,BD_GHOST) || ability(b,s)==BD_RUN_AWAY) return false;
    if (e->binding || e->trapped) return true;
    for (int d=1-team(s);d<POS;d+=2) {
        if (!alive(b,d)) continue;
        int a=ability(b,d);
        if (a==BD_SHADOW_TAG ||
            (a==BD_MAGNET_PULL && typed(b,s,BD_STEEL)) || (a==BD_ARENA_TRAP && terrain_grounded(b,s)))
            return true;
    }
    return false;
}
static bool trapped(const Battle *b,int s) {
    if (typed(b,s,BD_GHOST) || has_item(b,s,BAG_SHED_SHELL)) return false;
    // The party menu checks move traps separately from Check_Trap_Ability.
    // Run Away defeats a trapping ability and permits fleeing a wild fight,
    // but cannot recall a Pokémon caught by Wrap or Mean Look.
    const BattleEffects *e=b->effect+s;
    return e->ingrain || e->no_retreat || e->binding || e->trapped || held_by_foe(b,s);
}
static bool can_switch(const Battle *b,int s) {
    return !trapped(b,s) && replacement_slot(b,s)>=0;
}
static void clear_binding(BattleEffects *e) {
    e->binding=e->binding_move=e->binder=0;
    e->binding_band=false;
}
static void break_links(Battle *b,int s) {
    for (int d=0;d<POS;d++) {
        BattleEffects *e=b->effect+d;
        if (e->trapped && e->trapper==s) {
            e->trapped=e->anchor=false;
            e->trapper=0;
        }
        if (e->binding && e->binder==s) clear_binding(e);
        if (e->infatuator==s) e->infatuated=false;
        if (e->lock_target==s) e->lock_on=0;
        if (e->last_hit_by==s) e->last_hit_by=ABSENT;
    }
}
static bool bypass_sub(const Battle *b,int s,const BdMove *m) {
    if (ability(b,s)==BD_INFILTRATOR || move_flag(m,BD_MOVE_SOUND)) return true;
    // engine/battle/move_effects/substitute_bypass.asm, .BypassMoves
    switch (m->id) {
    case BD_EERIE_SPELL:case BD_PARTING_SHOT:case BD_SPECTRAL_THIEF:
    case BD_DISABLE:case BD_ENCORE:case BD_SPITE:case BD_FORESIGHT:
    case BD_ATTRACT:case BD_PSYCH_UP:case BD_TORMENT:case BD_TAUNT:
    case BD_ROLE_PLAY:case BD_SKILL_SWAP:case BD_ODOR_SLEUTH:
    case BD_MIRACLE_EYE:case BD_POWER_SWAP:case BD_GUARD_SWAP:case BD_DEFOG:
        return true;
    default:return false;
    }
}
