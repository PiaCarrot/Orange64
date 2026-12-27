// Targets and legal moves are resolved at selection, then checked again
// when the action executes. Slot indices stay stable when a trainer switches.
static bool forced_move(const BattleEffects *e) {
    return e->charging || e->rampage || e->rollout || e->uproar || e->bide;
}
static bool healing_move(int effect) {
    return effect==BD_EFFECT_HEAL || effect==BD_EFFECT_WEATHER_HEAL ||
        effect==BD_EFFECT_SWALLOW || effect==BD_EFFECT_WISH ||
        effect==BD_EFFECT_LUNAR_DANCE;
}
static bool choice_locked(const Battle *b,int s) {
    int h=held(b,s);
    return h==BAG_HELD_CHOICE_BAND || h==BAG_HELD_CHOICE_SPECS || h==BAG_HELD_CHOICE_SCARF;
}
static bool knows(const BattleMon *m,int move) {
    for (int i=0;i<FOUR;i++) if (m->move[i]==move) return true;
    return false;
}
// UsedMoveText keeps two per-battler records. ClearLastMove leaves the
// selected ID and slot available for animation, PP and held items only.
static uint16_t previous_move(const BattleEffects *e,bool counter) {
    return (counter?e->clear_counter:e->clear_last)?0:e->last_move;
}
static void clear_history(Battle *b,int s) {
    b->effect[s].clear_last=b->effect[s].clear_counter=true;
    if (!team(s)) b->counter_move[s/2]=0;
}
// Disable, Encore and ReduceLastMovePP search the current moveset by ID.
// The old slot may have been replaced since the move was used.
static int previous_slot(const Battle *b,int s,bool counter) {
    int id=previous_move(b->effect+s,counter);
    const BattleMon *m=b->mon+s;
    if (id && id!=BD_STRUGGLE) for (int i=0;i<FOUR;i++)
        if (m->move[i]==id) return m->pp[i]?i:FOUR;
    return FOUR;
}
// These restrictions can change between command entry and execution.
// Drain attacks and lingering effects remain selectable under Heal Block.
static bool gravity_blocks(const Battle *b,int id) {
    return b->gravity && (id==BD_FLY || id==BD_BOUNCE || id==BD_HI_JUMP_KICK ||
                          id==BD_JUMP_KICK || id==BD_SPLASH || id==BD_MAGNET_RISE);
}
static bool restricted(const Battle *b,int s,const BdMove *move) {
    const BattleEffects *e=b->effect+s;
    int id=move->id;
    if ((e->disable && e->disabled_move==id) ||
        (move->category==BD_STATUS && (e->taunt || has_item(b,s,BAG_ASSAULT_VEST))) ||
        (e->heal_block && healing_move(move->effect)) || gravity_blocks(b,id)) return true;
    for (int d=1-team(s);d<POS;d+=2)
        if (alive(b,d) && b->effect[d].imprisoned && knows(b->mon+d,id)) return true;
    return false;
}
static bool legal_move(const Battle *b,int s,int slot) {
    if ((unsigned)slot>=FOUR) return false;
    const BattleMon *m=b->mon+s;
    const BattleEffects *e=b->effect+s;
    int id=m->move[slot];
    const BdMove *move=bd_move(id);
    if (!move) return false;
    if (forced_move(e)) return slot==e->charge_slot;
    if (e->recharging) return true;
    return m->pp[slot] && (!e->encore || e->encore_move==id) &&
        !(e->tormented && previous_move(e,false)==id && id!=BD_STRUGGLE) &&
        !(e->blood_moon && id==BD_BLOOD_MOON) &&
        !(e->choice_move && e->choice_move!=id && choice_locked(b,s)) && !restricted(b,s,move);
}
static int available_moves(const Battle *b,int s,uint8_t slots[4]) {
    int n=0;
    for (int i=0;i<FOUR;i++) if (legal_move(b,s,i)) slots[n++]=i;
    return n;
}
bool battle_must_struggle(const Battle *b) {
    if (!b || b->phase!=BATTLE_CHOICE || b->safari.active || b->boss_weakened ||
        !alive(b,b->chooser) || team(b->chooser)) return false;
    for (int i=0;i<FOUR;i++) if (legal_move(b,b->chooser,i)) return false;
    return true;
}
static const BdMove *action_move(const Battle *b,int s,int slot) {
    return bd_move((unsigned)slot<FOUR?b->mon[s].move[slot]:BD_STRUGGLE);
}
static bool selectable_target(const Battle *b,int s,const BdMove *m) {
    return m->target==BD_MOVE_TARGET_SELECTED || m->target==BD_MOVE_TARGET_ALLY_OR_SELF ||
           (m->target==BD_MOVE_TARGET_CURSE && typed(b,s,BD_GHOST));
}
static unsigned targets(const Battle *b,int s,const BdMove *m) {
    unsigned own=living(b,team(s)),other=living(b,team(s)^1),ally=own&~bit(s);
    switch (m->target) {
    case BD_MOVE_TARGET_SELECTED:
        if (m->id==BD_POLLEN_PUFF && b->effect[s].heal_block) return other;
        return other|ally;
    case BD_MOVE_TARGET_CURSE:return typed(b,s,BD_GHOST)?other:bit(s);
    case BD_MOVE_TARGET_ALLY:return ally;
    case BD_MOVE_TARGET_ALLY_OR_SELF:return own;
    case BD_MOVE_TARGET_BOTH_FOES: case BD_MOVE_TARGET_RANDOM_FOE:
    case BD_MOVE_TARGET_COUNTER: case BD_MOVE_TARGET_FOE_SIDE:return other;
    case BD_MOVE_TARGET_ALL_OTHERS:return other|ally;
    case BD_MOVE_TARGET_ALL:return other|own;
    default:return bit(s);
    }
}
uint8_t battle_target_mask(const Battle *b,int slot) {
    if (!b || b->phase!=BATTLE_CHOICE || !alive(b,b->chooser) || (unsigned)slot>=FOUR) return 0;
    int s=b->chooser;
    uint8_t slots[4];
    if (!available_moves(b,s,slots)) return targets(b,s,bd_move(BD_STRUGGLE));
    const BdMove *m=action_move(b,s,slot);
    return m && legal_move(b,s,slot)?targets(b,s,m):0;
}
static int default_target(const Battle *b,int s,const BdMove *m) {
    unsigned mask=targets(b,s,m);
    if (mask&bit(s)) return s;
    if (mask&bit(foe(b,s))) return foe(b,s);
    return mask?first_in(mask):s;
}
// IsLuanaGymDouble / LuanaPowderHasTarget run during planning and again
// as the move starts. A faster action can remove Marowak or change its type.
static bool luana_double(const Battle *b) {
    return b->trainer && b->doubles && !b->trainer_split && !b->tournament &&
           b->trainer_class[0]==4;
}
static bool powder_target(const Battle *b,int s) {
    int d=partner(s);
    return b->turn==1 && b->mon[s].item==BAG_MAGIC_POWDER && alive(b,d) &&
           b->mon[d].species==BD_MAROWAK && !typed(b,d,BD_PSYCHIC_TYPE);
}
static unsigned resolve_targets(Battle *b,int s,const BdMove *m,int chosen) {
    unsigned mask=targets(b,s,m);
    if (m->target==BD_MOVE_TARGET_ALL_OTHERS || m->target==BD_MOVE_TARGET_BOTH_FOES)
        return mask;
    if (m->target==BD_MOVE_TARGET_USER_SIDE || m->target==BD_MOVE_TARGET_ALL ||
        m->target==BD_MOVE_TARGET_FIELD) return bit(s);
    if (m->target==BD_MOVE_TARGET_RANDOM_FOE && population(mask)>1)
        return bit((team(s)^1)+pick(b,2)*2);
    if (m->target==BD_MOVE_TARGET_COUNTER || m->id==BD_BIDE) {
        int attacker=b->effect[s].last_hit_by;
        if (alive(b,attacker) && team(attacker)!=team(s)) return bit(attacker);
        return bit(foe(b,s));
    }
    if (m->target==BD_MOVE_TARGET_ALLY && !mask) return bit(s);
    if (!mask) return 0;
    // DoublesLoadTarget retargets a vacant foe, but keeps a chosen ally's
    // slot through ability redirection. A missing ally then fails the move.
    bool ally=chosen==partner(s) && (m->target==BD_MOVE_TARGET_SELECTED ||
                                     m->target==BD_MOVE_TARGET_ALLY_OR_SELF);
    int d=ally || ((unsigned)chosen<POS && (mask&bit(chosen)))?chosen:default_target(b,s,m);
    if (ally && m->id==BD_FLING && team(s) && luana_double(b) &&
        b->mon[s].species==BD_ALAKAZAM && !powder_target(b,s)) return 0;
    if (b->doubles && m->target==BD_MOVE_TARGET_SELECTED) {
        int user=ability(b,s),type=b->attack_type;
        if (user==BD_STALWART || user==BD_NORMALIZE || (m->id==BD_NATURAL_GIFT && !can_gift(b,s)))
            return mask&bit(d);
        // Doubles ability redirection runs before damage type conversion.
        if (user==BD_GALVANIZE && type==BD_NORMAL) type=BD_ELECTRIC;
        int ab=type==BD_WATER?BD_STORM_DRAIN:type==BD_ELECTRIC?BD_LIGHTNINGROD:0;
        int best=-1,key=0;
        for (int i=0;ab && i<POS;i++) if ((mask&bit(i)) && defense_ability(b,s,i)==ab) {
            int speed=stat(b,i,SPE,false);
            if (b->trick_room) speed=-speed;
            if (best<0 || speed>key || (speed==key && b->redirect_rank[i]<b->redirect_rank[best])) {
                best=i;
                key=speed;
            }
        }
        if (best>=0 && best!=d) {
            d=best;
            ability_note(b,d,"drew the move in!");
        }
    }
    return mask&bit(d);
}

static bool force_out(Battle *b,int s,int d) {
    if (b->effect[d].ingrain || defense_ability(b,s,d)==BD_SUCTION_CUPS) return false;
    if (b->trainer) {
        if (ordered_trainer(b,d) || replacement_slot(b,d)<0) return false;
        // BattleCommand_ForceSwitch requires the opponent to have gone
        // first, except for Dragon Tail. A prior switch clears ready.
        if (b->move!=BD_DRAGON_TAIL && !b->effect[d].acted && (b->ready&bit(d))) return false;
        b->forced|=bit(d);
        return true;
    }
    if (b->fixed_trap) return false;
    int lv=b->mon[d].level,user=b->mon[s].level;
    if (lv>user && pick(b,lv+user+1)<lv/4) return false;
    b->result=BATTLE_FLED;
    b->step=DONE;
    return emit(b,BE_FLED,d,0,0);
}
static bool pivot(Battle *b,int s) {
    if (ordered_trainer(b,s) || replacement_slot(b,s)<0 || (b->pending_switch&bit(s))) return false;
    b->pending_switch|=bit(s);
    return true;
}
// UndoStockpileStatChange subtracts the actual signed changes, including
// stage caps. Simple and Contrary apply only when storing, never on release.
static void consume_stockpile(Battle *b,int s) {
    BattleEffects *e=b->effect+s;
    if (!e->stockpile) return;
    e->stage[DEF]=clamp_i(e->stage[DEF]-e->stock_def,-6,6);
    e->stage[SPD]=clamp_i(e->stage[SPD]-e->stock_spd,-6,6);
    e->stock_def=0;
    e->stock_spd=0;
    e->stockpile=0;
    note(b,s,"lost its stored energy!");
}
static unsigned special_stats(int id) {
    switch (id) {
    case BD_GROWTH:return bit(ATK)|bit(SPA);
    case BD_HONE_CLAWS:return bit(ATK)|bit(ACC);
    case BD_COIL:return bit(ATK)|bit(DEF)|bit(ACC);
    case BD_COTTON_GUARD:return bit(DEF);
    case BD_QUIVER_DANCE:return bit(SPA)|bit(SPD)|bit(SPE);
    case BD_SHELL_SMASH:return bit(ATK)|bit(SPA)|bit(SPE);
    default:return 0;
    }
}
static bool special_boost(Battle *b,int s,int id) {
    bool lowered=id==BD_SHELL_SMASH && stat_group(b,s,bit(DEF)|bit(SPD),-1);
    int delta=id==BD_COTTON_GUARD?3:1;
    if (id==BD_SHELL_SMASH || (id==BD_GROWTH && move_weather(b,s,s)==BW_SUN)) delta=2;
    return stat_group(b,s,special_stats(id),delta) || lowered;
}
static bool protect(Battle *b,int s,int id) {
    BattleEffects *e=b->effect+s;
    if (e->protect_chain && pick(b,e->protect_chain)) {
        e->protect_chain=0;
        return false;
    }
    e->protect_chain=min_i(243,max_i(1,e->protect_chain)*3);
    e->protection=id;
    e->endured=id==BD_ENDURE;
    e->protected=!e->endured;
    return note(b,s,e->endured?"braced itself!":"protected itself!");
}
static bool team_cure(Battle *b,int s,int id) {
    bool changed=false;
    Party *p=side_party(b,s);
    for (int i=0;i<party_count(p);i++) {
        PartyMon *raw=party_at(p,i);
        if (raw->bytes[PM_FORM]&PARTY_EGG) continue;
        int d=position(b,team(s),i);
        BattleMon m;
        party_read(raw,&m);
        // DoHealBell always cures the singer. For everyone else, including
        // an active partner, it checks the ability in that party record.
        if (d!=s && (m.ability==BD_GOOD_AS_GOLD || (id==BD_HEAL_BELL?
            m.ability==BD_SOUNDPROOF || m.ability==BD_CACOPHONY:m.ability==BD_SAP_SIPPER)))
            continue;
        if (m.status || (d>=0 && b->mon[d].status)) {
            raw->bytes[PM_STATUS]=0;
            if (d>=0) clear_status(b,d);
            changed=true;
        }
    }
    if (!p && b->mon[s].status) { clear_status(b,s); changed=true; }
    return changed && field_note(b,"The team recovered its health!");
}
// Encore and Mimic have separate short exclusion lists. Sketch has
// its own stricter user checks but permits several of these targets.
static bool cannot_repeat(int id,bool mimic) {
    switch (id) {
    case BD_NO_MOVE:case BD_MIMIC:case BD_METRONOME:case BD_MIRROR_MOVE:
    case BD_TRANSFORM:case BD_STRUGGLE:case BD_SKETCH:case BD_SLEEP_TALK:
    case BD_NATURE_POWER:case BD_ASSIST:case BD_COPYCAT:case BD_EVO_BOOST:
    case BD_VEE_CREATE:return true;
    case BD_ENCORE:return !mimic;
    case BD_CHATTER:return mimic;
    default:return false;
    }
}
static bool copy_move(Battle *b,int s,int d,bool sketch) {
    BattleEffects *e=b->effect+s;
    int slot=e->last_slot,id=previous_move(b->effect+d,sketch);
    const BdMove *move=bd_move(id);
    if (slot>=FOUR || !move || id==BD_STRUGGLE || id==BD_SKETCH ||
        knows(b->mon+s,id) || e->transformed || (!sketch && cannot_repeat(id,true))) return false;
    if (sketch) {
        BattleMon raw;
        party_read(record(b,s),&raw);
        raw.move[slot]=id;
        raw.pp[slot]=move->pp;
        party_write(record(b,s),&raw);
    } else e->mimicked=slot+1;
    b->mon[s].move[slot]=id;
    b->mon[s].pp[slot]=move->pp;
    return queue(b,BE_EFFECT,s,CHANGE,id,0,sketch?"sketched":"learned");
}
static bool set_screen(Battle *b,uint8_t *timer,int turns,const char *line) {
    if (*timer) return false;
    *timer=turns;
    return field_note(b,line);
}
// environment.asm: temporary terrain overrides the collision/map setting.
BattleEnvironment battle_environment(const Battle *b) {
    switch (b->terrain) {
    case BT_GRASSY:return BENV_GRASS;
    case BT_ELECTRIC:return BENV_ELECTRIC;
    case BT_MISTY:return BENV_MISTY;
    case BT_PSYCHIC:return BENV_PSYCHIC;
    default:break;
    }
    if (b->environment>BENV_PLAIN && b->environment<=BENV_ROCK) return b->environment;
    if (b->fishing || b->surfing) return BENV_WATER;
    return b->cave?BENV_CAVE:BENV_PLAIN;
}
static int camouflage_type(const Battle *b) {
    static const uint8_t type[]={
        BD_NORMAL,BD_ROCK,BD_GROUND,BD_WATER,BD_ICE,BD_FIRE,BD_GRASS,BD_GRASS,
        BD_WATER,BD_WATER,BD_FAIRY,BD_ELECTRIC,BD_PSYCHIC_TYPE,BD_DARK,BD_WATER,
        BD_GROUND,BD_GROUND
    };
    return type[battle_environment(b)];
}
static int nature_power(const Battle *b) {
    static const uint16_t id[]={
        BD_TRI_ATTACK,BD_POWER_GEM,BD_EARTH_POWER,BD_SURF,BD_ICE_BEAM,BD_LAVA_PLUME,
        BD_ENERGY_BALL,BD_STUN_SPORE,BD_BUBBLEBEAM,BD_HYDRO_PUMP,BD_MOONBLAST,
        BD_THUNDERBOLT,BD_PSYCHIC_M,BD_DARK_PULSE,BD_SCALD,BD_EARTHQUAKE,BD_ROCK_SLIDE
    };
    return id[battle_environment(b)];
}
static void secret_power(Battle *b,int s,int d) {
    switch (battle_environment(b)) {
    case BENV_CAVE:flinch(b,s,d);break;
    case BENV_SAND:case BENV_DIRT:case BENV_ROCK:change(b,s,d,ACC,-1,false);break;
    case BENV_WATER:case BENV_HOT_WATER:case BENV_POND:case BENV_UNDERWATER:
        change(b,s,d,ATK,-1,false);break;
    case BENV_SNOW:inflict(b,s,d,BS_FREEZE,false);break;
    case BENV_VOLCANO:inflict(b,s,d,BS_BURN,false);break;
    case BENV_GRASS:case BENV_TALL_GRASS:inflict(b,s,d,BS_SLEEP,false);break;
    case BENV_MISTY:change(b,s,d,SPA,-1,false);break;
    case BENV_DARK:change(b,s,d,SPD,-1,false);break;
    case BENV_PSYCHIC:change(b,s,d,SPE,-1,false);break;
    default:inflict(b,s,d,BS_PARALYSIS,false);break;
    }
}
static bool flash_fire(Battle *b,int d) {
    b->effect[d].flash_fire=true;
    return ability_note(b,d,"powered up Fire moves!");
}
static bool status_move(Battle *b,int s,int d,const BdMove *move) {
    int id=move->id,ef=move->effect,t=team(s),w=move_weather(b,s,s);
    BattleMon *a=b->mon+s,*v=b->mon+d;
    BattleEffects *e=b->effect+s,*f=b->effect+d;
    BattleTeam *team_a=b->team+t,*team_d=b->team+team(d);
    int screen=has_item(b,s,BAG_LIGHT_CLAY)?8:5;
    bool ok=false;
    if (id==BD_DEFOG) {
        // DoDefog tests the stat drop before clearing Mist. ClearBattleFog
        // reads raw weather even while Cloud Nine suppresses its effects.
        bool clear=b->terrain || has_hazards(team_a) || has_hazards(team_d) ||
            team_d->reflect || team_d->light_screen || team_d->safeguard || team_d->mist;
        bool fog=b->weather==BW_FOG;
        ok=change(b,s,d,EVA,-1,!clear && !fog);
        if (clear) {
            clear_hazards(team_a);
            clear_hazards(team_d);
            team_d->reflect=team_d->light_screen=team_d->safeguard=team_d->mist=0;
            if (!start_terrain(b,s,BT_NONE)) field_note(b,"The field was cleared!");
        }
        if (fog) start_weather(b,s,BW_CLEAR);
        return ok || clear || fog;
    }
    if (id==BD_HOWL && alive(b,partner(s))) {
        ok=boost(b,partner(s),ATK,1);
        return change(b,s,s,ATK,1,!ok) || ok;
    }
    if (ef>=BD_EFFECT_ATTACK_UP && ef<=BD_EFFECT_EVASION_UP)
        return change(b,s,s,ef-BD_EFFECT_ATTACK_UP,1,true);
    if (ef>=BD_EFFECT_ATTACK_UP_2 && ef<=BD_EFFECT_EVASION_UP_2) {
        if (id==BD_MINIMIZE) e->minimized=true;
        return change(b,s,s,ef-BD_EFFECT_ATTACK_UP_2,2,true);
    }
    if (ef>=BD_EFFECT_ATTACK_DOWN && ef<=BD_EFFECT_EVASION_DOWN)
        return change(b,s,d,ef-BD_EFFECT_ATTACK_DOWN,-1,true);
    if (ef>=BD_EFFECT_ATTACK_DOWN_2 && ef<=BD_EFFECT_EVASION_DOWN_2)
        return change(b,s,d,ef-BD_EFFECT_ATTACK_DOWN_2,-2,true);
    switch (ef) {
    case BD_EFFECT_SLEEP:return inflict(b,s,d,BS_SLEEP,true);
    case BD_EFFECT_BURN:
        // TryStatusBurn checks Flash Fire before the Fire-type immunity
        // but after accuracy, an existing status and Substitute.
        if (!v->status && defense_ability(b,s,d)==BD_FLASH_FIRE) return flash_fire(b,d);
        return inflict(b,s,d,BS_BURN,true);
    case BD_EFFECT_POISON:return inflict(b,s,d,BS_POISON,true);
    case BD_EFFECT_TOXIC:return inflict(b,s,d,BS_TOXIC|BS_POISON,true);
    case BD_EFFECT_PARALYZE:
        if (id==BD_THUNDER_WAVE && !type_factor(b,s,d,move,BD_ELECTRIC)) return immune(b,d);
        return inflict(b,s,d,BS_PARALYSIS,true);
    case BD_EFFECT_CONFUSE:return confuse(b,s,d,true);
    case BD_EFFECT_ATTRACT:return attract(b,s,d,true);
    case BD_EFFECT_TOXIC_THREAD:
        ok=inflict(b,s,d,BS_POISON,false);
        return change(b,s,d,SPE,-1,false) || ok;
    case BD_EFFECT_DISABLE:
        if (f->disable || previous_slot(b,d,true)>=FOUR) return false;
        f->disabled_move=f->last_move;
        f->disable=4+f->acted;
        return note(b,d,"had its move disabled!");
    case BD_EFFECT_ENCORE:
        if (f->encore || previous_slot(b,d,false)>=FOUR || cannot_repeat(f->last_move,false)) return false;
        f->encore_move=f->last_move;
        f->encore=3+f->acted;
        return note(b,d,"received an encore!");
    case BD_EFFECT_SPITE: {
        int slot=previous_slot(b,d,false);
        if (slot>=FOUR) return false;
        v->pp[slot]=max_i(0,v->pp[slot]-4);
        return note(b,d,"lost PP!");
    }
    case BD_EFFECT_TAUNT:
        if (f->taunt || defense_ability(b,s,d)==BD_OBLIVIOUS) return false;
        f->taunt=3+f->acted;
        return note(b,d,"fell for the taunt!");
    case BD_EFFECT_TORMENT:
        if (f->tormented) return false;
        f->tormented=true;
        return note(b,d,"was subjected to torment!");
    case BD_EFFECT_EMBARGO:
        if (f->embargo) return false;
        f->embargo=5;
        return note(b,d,"can't use items!");
    case BD_EFFECT_HEAL_BLOCK:
        if (f->heal_block) return false;
        f->heal_block=5;
        return note(b,d,"was prevented from healing!");
    case BD_EFFECT_YAWN:
        if (f->yawn || v->status || immune_status(b,s,d,BS_SLEEP)) return false;
        f->yawn=2;
        return note(b,d,"grew drowsy!");
    case BD_EFFECT_LEECH_SEED:
        if (typed(b,d,BD_GRASS)) return immune(b,d);
        if (f->seeded) return false;
        f->seeded=true; f->seeder=s;
        return emit(b,BE_STATUS,d,GOT_SEEDED,0);
    case BD_EFFECT_NIGHTMARE:
        if (!(v->status&BS_SLEEP) || f->nightmare) return false;
        f->nightmare=true;
        return note(b,d,"began having a nightmare!");
    case BD_EFFECT_PSYCHO_SHIFT: {
        // DoPsychoShift fails without curing the user on an occupied
        // or immune target. Transferred sleep gets a new sleep count.
        int status=a->status&BS_SLEEP?BS_SLEEP:a->status;
        if (!status || !inflict(b,s,d,status,false)) return false;
        clear_status(b,s);
        return true;
    }
    case BD_EFFECT_PAIN_SPLIT: {
        int hp=(a->hp+v->hp)/2;
        a->hp=min_i(a->max_hp,hp); v->hp=min_i(v->max_hp,hp);
        return field_note(b,"The battlers shared their pain!");
    }
    case BD_EFFECT_MIMIC:case BD_EFFECT_SKETCH:return copy_move(b,s,d,id==BD_SKETCH);
    case BD_EFFECT_TRANSFORM:return transform(b,s,d);
    case BD_EFFECT_FORCE_SWITCH:return force_out(b,s,d);
    case BD_EFFECT_MEAN_LOOK:
        if (f->trapped || typed(b,d,BD_GHOST)) return false;
        f->trapped=true; f->trapper=s;
        return note(b,d,"can no longer escape!");
    case BD_EFFECT_LOCK_ON:
        // The target link survives until checked, used or broken by a switch.
        e->lock_on=1; e->lock_target=d;
        return note(b,s,"took aim!");
    case BD_EFFECT_MIRACLE_EYE:case BD_EFFECT_FORESIGHT:
        if (id==BD_MIRACLE_EYE) f->miracle=true;
        else if (f->identified) return false;
        else f->identified=true;
        return note(b,d,"was identified!");
    case BD_EFFECT_CURSE:
        if (typed(b,s,BD_GHOST)) {
            if (f->cursed || s==d) return false;
            f->cursed=true;
            indirect_loss(b,s,max_i(1,a->max_hp/2));
            return note(b,d,"was cursed!");
        }
        if (!can_raise(b,s,ATK) && !can_raise(b,s,DEF)) return false;
        ok=boost(b,s,SPE,-1);
        return stat_group(b,s,bit(ATK)|bit(DEF),1) || ok;
    case BD_EFFECT_PROTECT:case BD_EFFECT_ENDURE:return protect(b,s,id);
    case BD_EFFECT_DEFENSE_CURL:e->curled=true; return change(b,s,s,DEF,1,true);
    case BD_EFFECT_FOCUS_ENERGY:
        if (e->focus) return false;
        // BattleCommand_FocusEnergy tests the user's own types for Dragon
        // Cheer, which is a user-side move in this revision of IslandWalker.
        e->focus=1+(id!=BD_DRAGON_CHEER || typed(b,s,BD_DRAGON));
        return emit(b,BE_STATUS,s,GOT_FOCUS,0);
    case BD_EFFECT_SPLASH:
        if (id!=BD_HELPING_HAND || d==s || !alive(b,d) || f->acted) return false;
        f->helping=true;
        return note(b,s,"is ready to help its ally!");
    case BD_EFFECT_MULTI_STAT_UP:return special_boost(b,s,id);
    case BD_EFFECT_BULK_UP:return stat_group(b,s,bit(ATK)|bit(DEF),1);
    case BD_EFFECT_DRAGON_DANCE:return stat_group(b,s,bit(ATK)|bit(SPE),1);
    case BD_EFFECT_CALM_MIND:
        if (id==BD_TAKE_HEART && a->status) {
            clear_status(b,s); ok=note(b,s,"was cured of its status!");
        }
        return stat_group(b,s,bit(SPA)|bit(SPD),1) || ok;
    case BD_EFFECT_DEF_SP_DEF_UP:return stat_group(b,s,bit(DEF)|bit(SPD),1);
    case BD_EFFECT_SP_ATK_AND_ATK_UP:return stat_group(b,s,bit(ATK)|bit(SPA),1);
    case BD_EFFECT_SP_ATK_UP_3:return change(b,s,s,SPA,3,true);
    case BD_EFFECT_EVO_BOOST:return stat_group(b,s,31,2);
    case BD_EFFECT_NO_RETREAT:
        if (e->no_retreat) return false;
        if (e->trapped) return stat_group(b,s,31,1);
        e->no_retreat=true;
        return stat_group(b,s,31,1) || note(b,s,"can no longer escape!");
    case BD_EFFECT_BELLY_DRUM:
        if (a->hp<=a->max_hp/2 || !can_raise(b,s,ATK)) return false;
        indirect_loss(b,s,max_i(1,a->max_hp/2));
        return boost(b,s,ATK,12);
    case BD_EFFECT_ACUPRESSURE: {
        int possible[7],n=0;
        for (int i=0;i<7;i++) if (can_raise(b,d,i)) possible[n++]=i;
        return n && boost(b,d,possible[pick(b,n)],2);
    }
    case BD_EFFECT_CHARGE:
        e->charged=true; boost(b,s,SPD,1); return note(b,s,"began charging power!");
    case BD_EFFECT_SWAGGER: case BD_EFFECT_FLATTER:
        ok=change(b,s,d,id==BD_SWAGGER?ATK:SPA,id==BD_SWAGGER?2:1,false);
        return confuse(b,s,d,false) || ok;
    case BD_EFFECT_TICKLE:
        ok=change(b,s,d,ATK,-1,false);
        return change(b,s,d,DEF,-1,false) || ok;
    case BD_EFFECT_CAPTIVATE:return opposite(b,s,d) && defense_ability(b,s,d)!=BD_OBLIVIOUS &&
        change(b,s,d,SPA,-2,true);
    case BD_EFFECT_MEMENTO:
        ok=change(b,s,d,ATK,-2,false);
        ok|=change(b,s,d,SPA,-2,false);
        if (ok) a->hp=0;
        return ok;
    case BD_EFFECT_PARTING_SHOT:
        ok=change(b,s,d,ATK,-1,false);
        ok|=change(b,s,d,SPA,-1,false);
        if (ok) pivot(b,s);
        return ok;
    case BD_EFFECT_RESET_STATS:
        for (int i=0;i<POS;i++) memset(b->effect[i].stage,0,sizeof(e->stage));
        return field_note(b,"All stat changes were reset!");
    case BD_EFFECT_PSYCH_UP:
        memcpy(e->stage,f->stage,sizeof(e->stage));
        e->focus=f->focus;
        return note(b,s,"copied the stat changes!");
    case BD_EFFECT_STAT_SWAP: case BD_EFFECT_HEART_SWAP:
        for (int i=0;i<7;i++) {
            if (id==BD_POWER_SWAP && i!=ATK && i!=SPA) continue;
            if (id==BD_GUARD_SWAP && i!=DEF && i!=SPD) continue;
            int tmp=f->stage[i]; f->stage[i]=e->stage[i]; e->stage[i]=tmp;
        }
        return field_note(b,"The stat changes were swapped!");
    case BD_EFFECT_POWER_TRICK:
        e->power_trick=!e->power_trick;
        return note(b,s,"swapped Attack and Defense!");
    case BD_EFFECT_TOPSY_TURVY:
        for (int i=0;i<7;i++) f->stage[i]=-f->stage[i];
        return note(b,d,"had its stat changes reversed!");

    case BD_EFFECT_HEAL: case BD_EFFECT_WEATHER_HEAL: {
        if (a->hp>=a->max_hp || e->heal_block) return false;
        int n=max_i(1,a->max_hp/2);
        if (id==BD_REST) {
            if ((a->status&BS_SLEEP) || immune_status(b,s,s,BS_SLEEP)) return false;
            a->status=3;
            e->toxic_turn=0;
            n=a->max_hp;
        } else if (id==BD_ROOST) e->roost=true;
        else if (id==BD_SHORE_UP && weather(b)==BW_SAND) n=2*a->max_hp/3;
        else if (ef==BD_EFFECT_WEATHER_HEAL) {
            // BattleCommand_TimeBasedHealContinue selects one of four
            // divisors. Fog overrides both the clock and ordinary weather.
            int best=id==BD_MORNING_SUN?IW_MORN:id==BD_SYNTHESIS?IW_DAY:IW_NITE;
            int shift=b->period==best?1:2;
            if (w==BW_FOG) shift=2;
            else if (w==BW_SUN) shift--;
            else if (w) shift++;
            n=a->max_hp>>shift;
        }
        return heal(b,s,HEAL_DRAIN,max_i(1,n));
    }
    case BD_EFFECT_WISH:
        if (b->wish[s]) return false;
        b->wish[s]=2; b->wish_hp[s]=max_i(1,a->max_hp/2);
        return note(b,s,"made a wish!");
    case BD_EFFECT_LUNAR_DANCE:
        if (replacement_slot(b,s)<0) return false;
        b->healing_wish[s]|=id==BD_LUNAR_DANCE?2:1;
        a->hp=0;
        return note(b,s,"gave its energy to its team!");
    case BD_EFFECT_STOCKPILE: {
        if (e->stockpile>=3) return false;
        int def=e->stage[DEF],spd=e->stage[SPD];
        e->stockpile++;
        stat_group(b,s,bit(DEF)|bit(SPD),1);
        e->stock_def+=e->stage[DEF]-def;
        e->stock_spd+=e->stage[SPD]-spd;
        return note(b,s,"stockpiled energy!");
    }
    case BD_EFFECT_SWALLOW:
        if (!e->stockpile || a->hp==a->max_hp) return false;
        heal(b,s,HEAL_DRAIN,max_i(1,a->max_hp>>(3-e->stockpile)));
        consume_stockpile(b,s);
        return true;
    case BD_EFFECT_AQUA_RING:
        if (e->aqua_ring) return false;
        e->aqua_ring=true;
        return note(b,s,"surrounded itself with water!");
    case BD_EFFECT_INGRAIN:
        if (e->ingrain) return false;
        e->ingrain=true;
        return note(b,s,"planted its roots!");
    case BD_EFFECT_REFRESH:
        if (!(a->status&(BS_POISON|BS_BURN|BS_PARALYSIS))) return false;
        clear_status(b,s);
        return note(b,s,"was cured of its status!");
    case BD_EFFECT_HEAL_BELL:return team_cure(b,s,id);
    case BD_EFFECT_LIGHT_SCREEN:return set_screen(b,&team_a->light_screen,screen,"Light Screen raised Sp. Def!");
    case BD_EFFECT_REFLECT:return set_screen(b,&team_a->reflect,screen,"Reflect raised Defense!");
    case BD_EFFECT_SAFEGUARD:return set_screen(b,&team_a->safeguard,5,"The team is cloaked in light!");
    case BD_EFFECT_MIST:return set_screen(b,&team_a->mist,5,"Mist shrouded the team!");
    case BD_EFFECT_TAILWIND:
        if (!set_screen(b,&team_a->tailwind,4,"A tailwind blew from behind!")) return false;
        if (ability(b,s)==BD_WIND_POWER && !e->charged) {
            e->charged=true;
            ability_note(b,s,"charged its next Electric move!");
        }
        return true;
    case BD_EFFECT_LUCKY_CHANT:return set_screen(b,&team_a->lucky_chant,5,"The team is safe from crits!");
    case BD_EFFECT_ENTRY_HAZARD:return place_hazard(b,team(d),id);
    case BD_EFFECT_RAIN_DANCE:return start_weather(b,s,BW_RAIN);
    case BD_EFFECT_SUNNY_DAY:return start_weather(b,s,BW_SUN);
    case BD_EFFECT_SANDSTORM:return start_weather(b,s,BW_SAND);
    case BD_EFFECT_HAIL:
        ok=start_weather(b,s,id==BD_HAIL?BW_HAIL:BW_SNOW);
        return (id==BD_CHILLY_RECEPTION && pivot(b,s)) || ok;
    case BD_EFFECT_TERRAIN:
        return start_terrain(b,s,id==BD_GRASSY_TERRAIN?BT_GRASSY:id==BD_ELECTRIC_TERRAIN?
            BT_ELECTRIC:id==BD_MISTY_TERRAIN?BT_MISTY:BT_PSYCHIC);
    case BD_EFFECT_SPORT:
        return id==BD_MUD_SPORT?set_screen(b,&b->mud_sport,5,"Electric moves were weakened!"):
            set_screen(b,&b->water_sport,5,"Fire moves were weakened!");
    case BD_EFFECT_GRAVITY:
        if (b->gravity) return false;
        b->gravity=5;
        for (int i=0;i<POS;i++) {
            BattleEffects *x=b->effect+i;
            x->magnet=0;
            if (x->locked_move==BD_FLY || x->locked_move==BD_BOUNCE) x->charging=false;
        }
        return field_note(b,"Gravity intensified!");
    case BD_EFFECT_TRICK_ROOM:
        b->trick_room=b->trick_room?0:5;
        field_note(b,b->trick_room?"The dimensions were twisted!":"The dimensions returned!");
        if (b->trick_room) for (int i=0;i<POS;i++) check_field_item(b,i);
        return true;
    case BD_EFFECT_MAGNET_RISE:
        if (e->magnet || b->gravity || e->ingrain || ability(b,s)==BD_LEVITATE) return false;
        e->magnet=5;
        return note(b,s,"levitated with electromagnetism!");
    case BD_EFFECT_PERISH_SONG:
        // Good as Gold protects every other recipient, including an ally.
        // Soundproof and Cacophony also protect the singer.
        for (int i=0;i<POS;i++) if (alive(b,i) && !b->effect[i].perish) {
            if (team(i)!=t && ability(b,s)==BD_PRANKSTER && typed(b,i,BD_DARK)) continue;
            int ab=defense_ability(b,s,i);
            if (ab==BD_SOUNDPROOF || ab==BD_CACOPHONY || (i!=s && ab==BD_GOOD_AS_GOLD)) continue;
            b->effect[i].perish=4; ok=true;
        }
        return ok && field_note(b,"A perish count has started!");
    case BD_EFFECT_DESTINY_BOND:
        if (e->destiny) { e->destiny=false; return false; }
        e->destiny=true;
        return note(b,s,"is trying to take its foe down!");
    case BD_EFFECT_GRUDGE:
        e->grudge=true;
        return note(b,s,"wants its foe to bear a grudge!");
    case BD_EFFECT_MAGIC_COAT:
        if (b->effect[foe(b,s)].acted) return false;
        e->magic_coat=true;
        return note(b,s,"shrouded itself in Magic Coat!");
    case BD_EFFECT_SNATCH:
        e->snatch=true;
        return note(b,s,"waits for a move to steal!");
    case BD_EFFECT_IMPRISON:
        if (e->imprisoned) return false;
        e->imprisoned=true;
        return note(b,s,"sealed the foe's shared moves!");
    case BD_EFFECT_SUBSTITUTE: {
        int cost=max_i(1,a->max_hp/4);
        if (e->substitute || a->hp<=cost) return false;
        e->substitute=cost;
        indirect_loss(b,s,cost);
        return doll_note(b,s,DOLL_CREATE);
    }
    case BD_EFFECT_TRICK:return take_item(b,s,d,true);
    case BD_EFFECT_RECYCLE:return recycle(b,s);
    case BD_EFFECT_TELEPORT:
        if (self_trap(b,s)) return false;
        if (b->trainer) return pivot(b,s);
        if (b->fixed_trap) return false;
        b->result=BATTLE_FLED; b->step=DONE;
        return emit(b,BE_FLED,s,0,0);
    case BD_EFFECT_BATON_PASS:
        if (!pivot(b,s)) return false;
        b->passed=true;
        return true;
    case BD_EFFECT_CONVERSION: {
        int type=camouflage_type(b);
        if (id==BD_CONVERSION) {
            const BdMove *first=bd_move(a->move[0]);
            if (!first) return false;
            type=first->type;
        }
        if (e->type[0]==type && e->type[1]==type) return false;
        types(b,s,type,type);
        return note(b,s,"changed its type!");
    }
    case BD_EFFECT_CONVERSION2: {
        const BdMove *previous=bd_move(previous_move(f,true));
        if (!previous) return false;
        int list[18],n=0;
        for (int i=BD_NORMAL;i<=BD_FAIRY;i++) {
            if (i==BD_BIRD || (i>BD_STEEL && i<BD_FIRE)) continue;
            int f=bd_matchup(previous->type,i);
            if (!typed(b,s,i) && (b->inverse?inverted(f):f)<10) list[n++]=i;
        }
        if (!n) return false;
        int type=list[pick(b,n)];
        types(b,s,type,type);
        return note(b,s,"changed its type!");
    }
    case BD_EFFECT_ROLE_PLAY:
        if (!swappable(v->ability) || v->ability==BD_IMPOSTER || form_ability(a->ability) ||
            has_item(b,s,BAG_ABILITY_SHIELD))
            return false;
        note(b,s,"copied the target's ability!");
        if (a->ability!=v->ability) {
            a->ability=v->ability;
            e->illusion=0;
            e->flash_fire=false;
            entrance_ability(b,s);
        }
        return true;
    case BD_EFFECT_SKILL_SWAP: {
        if (!swappable(v->ability) || !swappable(a->ability) || a->ability==v->ability ||
            has_item(b,s,BAG_ABILITY_SHIELD) || has_item(b,d,BAG_ABILITY_SHIELD)) return false;
        uint8_t ab=a->ability;
        a->ability=v->ability; v->ability=ab;
        e->flash_fire=f->flash_fire=false;
        field_note(b,"The abilities were swapped!");
        entrance_ability(b,s); entrance_ability(b,d);
        return true;
    }
    case BD_EFFECT_WORRY_SEED: case BD_EFFECT_GASTRO_ACID:
        if (form_ability(v->ability) || has_item(b,d,BAG_ABILITY_SHIELD)) return false;
        if (id==BD_WORRY_SEED) {
            if (v->ability==BD_INSOMNIA) return false;
            f->illusion=0;
            f->flash_fire=false;
            v->ability=BD_INSOMNIA;
            restore_ability_status(b,d);
            update_forms(b);
            return note(b,d,"acquired Insomnia!");
        }
        if (f->suppressed) return false;
        f->illusion=0;
        f->flash_fire=false;
        f->suppressed=true;
        f->unburden=false;
        f->cud=0;
        update_forms(b);
        return note(b,d,"had its ability suppressed!");
    default:return false;
    }
}

// Failure prompts and actual success are distinct. A stat cap, immunity
// or existing status can supply its own message but cannot trigger a
// success-only item such as Throat Spray.
static bool try_status_move(Battle *b,int s,int d,const BdMove *m) {
    int before=b->cue_count;
    if (status_move(b,s,d,m)) return true;
    if (before==b->cue_count) failed(b,s);
    return false;
}
// Source exclusions are flags on the canonical move. Resolve a called
// move without charging PP for it or taking a second turn.
static int called_move(Battle *b,int s,int d,int id,int prior) {
    switch (id) {
    case BD_METRONOME: {
        // ChooseRandomMove resamples exclusions. Advancing to the next
        // legal ID would heavily favor moves following large gaps.
        for (;;) {
            int n=1+pick(b,BD_NUM_ATTACKS);
            const BdMove *m=bd_move(n);
            if (m && !move_flag(m,BD_MOVE_NO_METRONOME) && !gravity_blocks(b,n)) return n;
        }
    }
    case BD_MIRROR_MOVE:case BD_COPYCAT: {
        int n=id==BD_COPYCAT?prior:previous_move(b->effect+d,false);
        const BdMove *m=bd_move(n);
        int mask=id==BD_COPYCAT?BD_MOVE_NO_COPYCAT:BD_MOVE_NO_MIRROR_MOVE;
        return m && !move_flag(m,mask)?n:0;
    }
    case BD_NATURE_POWER:return nature_power(b);
    case BD_ASSIST:case BD_SLEEP_TALK: {
        Party *p=side_party(b,s);
        uint16_t list[4*PARTY_CAPACITY];
        int n=0,limit=id==BD_SLEEP_TALK?1:party_count(p);
        for (int i=0;i<limit;i++) {
            BattleMon mon;
            if (id==BD_SLEEP_TALK) mon=b->mon[s];
            else {
                if (i==b->index[s] || (p->slot[i].bytes[PM_FORM]&PARTY_EGG)) continue;
                party_read(party_at(p,i),&mon);
            }
            int mask=id==BD_ASSIST?BD_MOVE_NO_ASSIST:BD_MOVE_NO_SLEEP_TALK;
            for (int j=0;j<FOUR;j++) {
                const BdMove *m=bd_move(mon.move[j]);
                if (!m || move_flag(m,mask) || m->id==id) continue;
                if (id==BD_SLEEP_TALK && b->effect[s].disable &&
                    b->effect[s].disabled_move==m->id) continue;
                if (id==BD_ASSIST && gravity_blocks(b,m->id)) continue;
                list[n++]=m->id;
            }
        }
        return n?list[pick(b,n)]:0;
    }
    default:return -1;
    }
}
static bool two_turn(int effect) {
    return effect==BD_EFFECT_FLY || effect==BD_EFFECT_SKULL_BASH ||
           effect==BD_EFFECT_SOLARBEAM || effect==BD_EFFECT_SKY_ATTACK ||
           effect==BD_EFFECT_RAZOR_WIND;
}
// UpdateUsedMoves keeps four distinct IDs in order of first display.
// Slot numbers would lose called moves and change when a move is learned.
static void observe_move(Battle *b,int s,int id) {
    uint16_t *list=b->revealed[s/2];
    if (!b->called) b->counter_move[s/2]=id;
    for (int i=0;i<FOUR;i++) {
        if (list[i]==id) return;
        if (!list[i]) { list[i]=id; return; }
    }
    for (int i=1;i<FOUR;i++) list[i-1]=list[i];
    list[FOUR-1]=id;
}
static void announce_move(Battle *b,int s,const BdMove *m) {
    // ChangeAegislashStance also runs on a called move after consuming
    // the parent's PP, unless Gravity prevents that move from executing.
    if (!b->effect[s].transformed && ability(b,s)==BD_STANCE_CHANGE &&
        bd_base_species(b->mon[s].species)==BD_AEGISLASH && !gravity_blocks(b,m->id)) {
        if (m->category!=BD_STATUS) set_form(b,s,BD_AEGISLASH);
        if (m->id==BD_KINGS_SHIELD) set_form(b,s,BD_AEGISLASH_SHIELD);
    }
    if (b->trainer && !team(s)) observe_move(b,s,m->id);
    bool saving=two_turn(m->effect) && !b->effect[s].charging &&
           !(m->id==BD_SOLARBEAM && move_weather(b,s,s)==BW_SUN) &&
        !has_item(b,s,BAG_POWER_HERB);
    if (m->id==BD_BIDE && b->effect[s].bide!=1) saving=true;
    emit(b,BE_USED,s,saving,0);
}
static bool thaws_user(int id) {
    return id==BD_FLAME_WHEEL || id==BD_SACRED_FIRE || id==BD_FLARE_BLITZ || id==BD_SCALD;
}
static bool self_blocked(Battle *b,int s,const BdMove *m) {
    BattleMon *a=b->mon+s;
    BattleEffects *e=b->effect+s;
    int id=m->id;
    if (e->recharging) {
        e->recharging=false;
        return note(b,s,"must recharge!");
    }
    if (a->status&BS_SLEEP) {
        a->status=max_i(0,a->status-1-(ability(b,s)==BD_EARLY_BIRD));
        if (!(a->status&BS_SLEEP)) {
            clear_status(b,s);
            emit(b,BE_CURED,s,CURE_SLEEP,0);
        } else if (id!=BD_SNORE && id!=BD_SLEEP_TALK) return emit(b,BE_BLOCKED,s,BLOCK_SLEEP,0);
    }
    if ((a->status&BS_FREEZE) && !thaws_user(id)) {
        if (!chance(b,20)) return emit(b,BE_BLOCKED,s,BLOCK_FROZEN,0);
        clear_status(b,s);
        emit(b,BE_CURED,s,CURE_FREEZE,0);
    }
    if (e->flinch) {
        emit(b,BE_BLOCKED,s,BLOCK_FLINCH,0);
        if (ability(b,s)==BD_STEADFAST) boost(b,s,SPE,1);
        return true;
    }
    if (e->confused && e->confusing) {
        if (!--e->confusing) {
            reset_confusion(e);
            note(b,s,"snapped out of confusion!");
        } else {
            note(b,s,"is confused!");
            if (byte_roll(b)<85) {
                // HitSelfInConfusion applies defensive gear and Reflect,
                // then Focus Sash. It never rolls ordinary hit variation.
                int attack=adjusted_stat(b,s,s,ATK,false,false,ability(b,s),true,false);
                int defense=stat(b,s,DEF,false);
                if (!b->doubles && b->team[team(s)].reflect) defense*=2;
                int n=scaled_damage((a->level*2/5+2)*40,attack,defense)+2;
                n=min_i(n,min_i(999,a->hp));
                if (n==a->hp && a->hp==a->max_hp && has_item(b,s,BAG_FOCUS_SASH)) {
                    consume(b,s);
                    note(b,s,"held on with its Focus Sash!");
                    n--;
                }
                indirect_loss(b,s,n);
                return queue(b,BE_RESIDUAL,s,0,n,0,"hurt itself in confusion!");
            }
        }
    }
    if (e->infatuated && alive(b,e->infatuator) && pick(b,2)) return note(b,s,"is immobilized by love!");
    if ((a->status&BS_PARALYSIS) && chance(b,25)) return emit(b,BE_BLOCKED,s,BLOCK_PARALYSIS,0);
    if (id!=BD_STRUGGLE && restricted(b,s,m)) return note(b,s,"can't use that move!");
    if (id==BD_FOCUS_PUNCH && (e->turn_hits&DIRECT_HIT)) return note(b,s,"lost its focus!");
    return false;
}
// DeductPressurePP counts all opposing holders for these field effects
// even if the move itself resolves on the user or a single side.
static unsigned pressure_targets(const Battle *b,int s,const BdMove *m) {
    if (m->id==BD_IMPRISON || m->id==BD_SNATCH) return living(b,team(s)^1);
    switch (m->target) {
    case BD_MOVE_TARGET_BOTH_FOES:case BD_MOVE_TARGET_ALL_OTHERS:
    case BD_MOVE_TARGET_ALL:case BD_MOVE_TARGET_FOE_SIDE:return living(b,team(s)^1);
    case BD_MOVE_TARGET_SELECTED:case BD_MOVE_TARGET_RANDOM_FOE:
    case BD_MOVE_TARGET_COUNTER:return b->target_mask;
    default:return 0;
    }
}
static void begin_move(Battle *b,int s) {
    BattleEffects *e=b->effect+s;
    BattleChoice *choice=b->choice+s;
    b->move_succeeded=false;
    b->step=END_ACTION;
    const BdMove *m=bd_move(choice->move);
    if (!m) { failed(b,s); return; }
    int d=choice->target;
    if (!alive(b,d) && d!=partner(s)) d=default_target(b,s,m);
    // GetEncoreMove keeps the original slot for later but uses Struggle
    // while Disable or another restriction prevents the encored move.
    if (e->encore && e->encore_move!=m->id && m->id!=BD_STRUGGLE && !forced_move(e)) {
        for (int i=0;i<FOUR;i++) if (b->mon[s].move[i]==e->encore_move && b->mon[s].pp[i]) {
            m=bd_move(e->encore_move); choice->slot=i; d=default_target(b,s,m);
            break;
        }
    }
    e->grudge=false;
    if (m->id!=BD_DESTINY_BOND) e->destiny=false;
    if (m->effect!=BD_EFFECT_PROTECT && m->effect!=BD_EFFECT_ENDURE) e->protect_chain=0;
    if (m->id!=BD_FURY_CUTTER) e->fury=0;
    if (self_blocked(b,s,m)) {
        e->charging=e->destiny=false;
        e->bide=e->rollout=e->rampage=e->uproar=e->fury=0;
        return;
    }
    b->target=d;
    b->move=m->id;
    b->step=USE_MOVE;
    b->called=0;
    b->total_damage=0;
    b->move_power=0;
    b->attack_type=move_type(b,s,m);
    b->attack_category=m->category;
    b->target_mask=resolve_targets(b,s,m,d);
    if (b->target_mask) b->target=first_in(b->target_mask);
    if (!forced_move(e) && (unsigned)choice->slot<FOUR) {
        int cost=1;
        unsigned pressure=pressure_targets(b,s,m);
        for (int i=1-team(s);i<POS;i+=2) if ((pressure&bit(i)) && ability(b,i)==BD_PRESSURE) cost++;
        uint8_t *pp=&b->mon[s].pp[choice->slot];
        if (!*pp) { b->step=END_ACTION; failed(b,s); return; }
        *pp=max_i(0,*pp-cost);
        e->used_slots|=bit(choice->slot);
    }
    if (!e->choice_move && choice_locked(b,s) && m->id!=BD_STRUGGLE) e->choice_move=m->id;
    // ThawUserMove runs at the start of the actual move. Flinching
    // before a thawing move therefore leaves the user frozen.
    if ((b->mon[s].status&BS_FREEZE) && thaws_user(m->id)) {
        clear_status(b,s);
        emit(b,BE_CURED,s,CURE_FREEZE,0);
    }
    e->last_slot=choice->slot;
    e->last_move=m->id;
    e->clear_last=e->clear_counter=false;
    e->last_target=b->target;
    announce_move(b,s,m);
}
// RecordMetronomeMove counts the resolved attack once per action, regardless
// of how many hits or opponents it reaches. Rollout and rampage continuations
// retain the previous multiplier until a fresh use.
static int metronome_next(const BattleEffects *e,int id) {
    if (e->metronome_move!=id) return 0;
    return min_i(5,e->metronome+!(e->rampage || e->rollout));
}
static void execute_move(Battle *b) {
    int s=b->acting,d=b->target;
    BattleEffects *e=b->effect+s;
    const BdMove *m=bd_move(b->move);
    int id=m->id;
    b->step=END_ACTION;
    // RecordCopycatMove remembers announced failures too. This global
    // record is independent of both per-battler records and survives switches.
    int prior=b->last_move;
    b->last_move=id;
    if (b->called && gravity_blocks(b,id)) { failed(b,s); return; }
    if (id==BD_BLOOD_MOON) e->blood_moon=2;
    // BattleCommand_DoTurn checks DOUBLES_TARGET_MISSING_F after the PP
    // charge, before Protean, Snatch, Fling or a called move can take effect.
    if (!b->target_mask) {
        e->charging=false;
        failed(b,s);
        return;
    }
    if (id==BD_SLEEP_TALK || id==BD_MIMIC || id==BD_SKETCH ||
        (id==BD_TRANSFORM && !e->illusion && !b->effect[d].illusion &&
         defense_ability(b,s,d)!=BD_DISGUISE)) clear_history(b,s);
    if ((id==BD_SLEEP_TALK && !(b->mon[s].status&BS_SLEEP)) ||
        (id==BD_NATURAL_GIFT && !can_gift(b,s))) {
        failed(b,s); return;
    }
    int called=called_move(b,s,d,id,prior);
    if (called>=0) {
        if (called || id!=BD_COPYCAT) clear_history(b,s);
        if (!called || b->called>=2 || called==id) { failed(b,s); return; }
        b->called++;
        b->move=called;
        m=bd_move(called);
        b->attack_type=move_type(b,s,m);
        b->attack_category=m->category;
        b->target_mask=resolve_targets(b,s,m,d==s?-1:d);
        b->target=b->target_mask?first_in(b->target_mask):s;
        b->step=USE_MOVE;
        announce_move(b,s,m);
        return;
    }
    // TrySnatch checks only the battler loaded opposite the user. Self
    // and team moves keep the opposing lane loaded. Explicit targets
    // (including projected allies) replace it. The original user pays PP.
    if (move_flag(m,BD_MOVE_SNATCHABLE)) {
        int i=d==s?foe(b,s):d;
        if (alive(b,i) && b->effect[i].snatch) {
            bool ally=id==BD_ACUPRESSURE && d!=s;
            b->effect[i].snatch=false;
            note(b,i,"snatched the move!");
            b->acting=i;
            b->target=(id==BD_PSYCH_UP || ally)?s:i;
            if (ally && e->substitute) failed(b,i);
            else b->move_succeeded=try_status_move(b,i,b->target,m);
            b->acting=s;
            b->target=d;
            return;
        }
    }
    // PrepareProteanMove runs on the resolved move after redirection
    // and before the move's own failure checks, even for awake Snore.
    if (ability(b,s)==BD_PROTEAN && !e->protean && id!=BD_STRUGGLE && b->attack_type!=BD_BIRD &&
        (e->type[0]!=b->attack_type || e->type[1]!=b->attack_type)) {
        e->protean=true;
        e->roost=false;
        types(b,s,b->attack_type,b->attack_type);
        ability_note(b,s,"changed its type!");
    }
    // BattleCommand_SleepTarget explicitly fails Dark Void in this roster.
    if (id==BD_DARK_VOID || (id==BD_SNORE && !(b->mon[s].status&BS_SLEEP)) ||
        (id==BD_FAKE_OUT && e->turns>0) || (id==BD_SHELL_TRAP && !(e->turn_hits&BD_PHYSICAL)) ||
        (id==BD_SPIT_UP && !e->stockpile) || (id==BD_FLING && !can_fling(b,s)) ||
        (m->effect==BD_EFFECT_SELFDESTRUCT && damp_blocks(b,s))) {
        failed(b,s); return;
    }
    if (id==BD_LAST_RESORT) {
        int other=0;
        for (int i=0;i<FOUR;i++) if (b->mon[s].move[i] && b->mon[s].move[i]!=id) other|=bit(i);
        if (!other || (e->used_slots&other)!=other) { failed(b,s); return; }
    }
    if (held(b,s)==BAG_HELD_METRONOME) {
        e->metronome=metronome_next(e,id);
        e->metronome_move=id;
    } else clear_metronome(e);
    if (id==BD_FLING || id==BD_NATURAL_GIFT) {
        b->item=b->mon[s].item;
        // Only Fling records Cud Chew on the holder. Both allow Recycle.
        if (id==BD_NATURAL_GIFT) lose_held(b,s,true);
        else consume(b,s);
    }
    if (two_turn(m->effect)) {
        if (b->mon[s].status&BS_SLEEP) { failed(b,s); return; }
        if (e->charging) e->charging=false;
        else if (!(id==BD_SOLARBEAM && move_weather(b,s,s)==BW_SUN)) {
            if (id==BD_SKULL_BASH) boost(b,s,DEF,1);
            if (has_item(b,s,BAG_POWER_HERB)) {
                consume(b,s); item_note(b,s,BAG_POWER_HERB,"charged the move instantly!");
            } else {
                b->move_succeeded=true;
                e->charging=true; e->charge_slot=b->choice[s].slot;
                e->locked_move=id; e->charge_target=d;
                note(b,s,id==BD_DIG?"dug underground!":id==BD_FLY?"flew up high!":
                     id==BD_DIVE?"dove underwater!":"is gathering power!");
                return;
            }
        }
    }
    if (id==BD_BIDE) {
        if (!e->bide) { e->bide=3; e->bide_damage=0; }
        if (--e->bide) {
            e->charge_slot=b->choice[s].slot; e->locked_move=id;
            b->move_succeeded=true;
            note(b,s,"is storing energy!"); return;
        }
        if (!e->bide_damage) { failed(b,s); return; }
    }
    if (id==BD_ECHOED_VOICE && !b->used_echo) {
        b->echoed_voice=min_i(5,b->echoed_voice+1);
        b->used_echo=true;
    }
    // StartRampageOrUproar skips the forced sequence during Sleep Talk.
    if (!(b->mon[s].status&BS_SLEEP) &&
        (m->effect==BD_EFFECT_RAMPAGE || m->effect==BD_EFFECT_ROLLOUT || id==BD_UPROAR)) {
        e->charge_slot=b->choice[s].slot; e->locked_move=id; e->charge_target=d;
        if (id==BD_UPROAR && !e->uproar) e->uproar=3;
        if (m->effect==BD_EFFECT_RAMPAGE && !e->rampage) e->rampage=2+pick(b,2);
    }
    b->spread=population(b->target_mask)>1;
    b->step=RESOLVE;
}
