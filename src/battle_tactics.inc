// Direct memberships from data/battle/ai/{encore,rain_dance,residual,
// stall,sunny_day,useful}_moves.asm, combined into one lookup.
enum { TA_ENCORE=1, TA_RAIN=2, TA_RESIDUAL=4, TA_STALL=8, TA_SUN=16, TA_USEFUL=32 };
static const uint8_t tactic[BD_NUM_ATTACKS+1]={
    [BD_SWORDS_DANCE]=TA_ENCORE|TA_STALL,
    [BD_WHIRLWIND]=TA_ENCORE,
    [BD_LEER]=TA_ENCORE|TA_STALL,
    [BD_ROAR]=TA_ENCORE,
    [BD_DISABLE]=TA_ENCORE|TA_STALL,
    [BD_MIST]=TA_RESIDUAL|TA_ENCORE|TA_STALL,
    [BD_LEECH_SEED]=TA_ENCORE|TA_RESIDUAL|TA_STALL,
    [BD_GROWTH]=TA_ENCORE|TA_STALL,
    [BD_POISONPOWDER]=TA_ENCORE|TA_RESIDUAL,
    [BD_STRING_SHOT]=TA_ENCORE|TA_STALL,
    [BD_MEDITATE]=TA_ENCORE|TA_STALL,
    [BD_AGILITY]=TA_ENCORE|TA_STALL,
    [BD_TELEPORT]=TA_ENCORE,
    [BD_SCREECH]=TA_ENCORE|TA_STALL,
    [BD_HAZE]=TA_ENCORE|TA_STALL,
    [BD_FOCUS_ENERGY]=TA_ENCORE|TA_RESIDUAL|TA_STALL,
    [BD_DREAM_EATER]=TA_ENCORE,
    [BD_POISON_GAS]=TA_ENCORE|TA_RESIDUAL,
    [BD_SPLASH]=TA_ENCORE|TA_STALL,
    [BD_SHARPEN]=TA_ENCORE|TA_STALL,
    [BD_CONVERSION]=TA_ENCORE|TA_RESIDUAL|TA_STALL,
    [BD_SUPER_FANG]=TA_ENCORE|TA_USEFUL,
    [BD_SUBSTITUTE]=TA_ENCORE|TA_RESIDUAL|TA_STALL,
    [BD_TRIPLE_KICK]=TA_ENCORE,
    [BD_SPIDER_WEB]=TA_ENCORE,
    [BD_MIND_READER]=TA_ENCORE,
    [BD_FLAME_WHEEL]=TA_ENCORE|TA_STALL|TA_SUN,
    [BD_AEROBLAST]=TA_ENCORE,
    [BD_COTTON_SPORE]=TA_ENCORE,
    [BD_POWDER_SNOW]=TA_ENCORE,
    [BD_WATER_GUN]=TA_RAIN,
    [BD_HYDRO_PUMP]=TA_RAIN|TA_USEFUL,
    [BD_SURF]=TA_RAIN|TA_USEFUL,
    [BD_BUBBLEBEAM]=TA_RAIN,
    [BD_THUNDER]=TA_RAIN|TA_USEFUL,
    [BD_WATERFALL]=TA_RAIN,
    [BD_CLAMP]=TA_RAIN,
    [BD_BUBBLE]=TA_RAIN,
    [BD_CRABHAMMER]=TA_RAIN,
    [BD_OCTAZOOKA]=TA_RAIN,
    [BD_WHIRLPOOL]=TA_RAIN,
    [BD_DIVE]=TA_RAIN,
    [BD_HYDRO_CANNON]=TA_RAIN,
    [BD_WEATHER_BALL]=TA_RAIN|TA_SUN,
    [BD_WATER_SPOUT]=TA_RAIN,
    [BD_MUDDY_WATER]=TA_RAIN,
    [BD_WATER_PULSE]=TA_RAIN,
    [BD_BRINE]=TA_RAIN,
    [BD_AQUA_TAIL]=TA_RAIN,
    [BD_AQUA_JET]=TA_RAIN,
    [BD_SCALD]=TA_RAIN,
    [BD_STUN_SPORE]=TA_RESIDUAL,
    [BD_THUNDER_WAVE]=TA_RESIDUAL,
    [BD_BIDE]=TA_RESIDUAL|TA_STALL,
    [BD_TRANSFORM]=TA_RESIDUAL|TA_STALL,
    [BD_SPIKES]=TA_RESIDUAL,
    [BD_TAIL_WHIP]=TA_STALL,
    [BD_GROWL]=TA_STALL,
    [BD_COUNTER]=TA_STALL,
    [BD_RAGE]=TA_STALL,
    [BD_MIMIC]=TA_STALL,
    [BD_HARDEN]=TA_STALL,
    [BD_WITHDRAW]=TA_STALL,
    [BD_DEFENSE_CURL]=TA_STALL,
    [BD_BARRIER]=TA_STALL,
    [BD_LIGHT_SCREEN]=TA_STALL,
    [BD_REFLECT]=TA_STALL,
    [BD_AMNESIA]=TA_STALL,
    [BD_ACID_ARMOR]=TA_STALL,
    [BD_FIRE_PUNCH]=TA_SUN,
    [BD_EMBER]=TA_SUN,
    [BD_FLAMETHROWER]=TA_SUN|TA_USEFUL,
    [BD_SOLARBEAM]=TA_SUN,
    [BD_FIRE_SPIN]=TA_SUN,
    [BD_FIRE_BLAST]=TA_SUN|TA_USEFUL,
    [BD_SACRED_FIRE]=TA_SUN,
    [BD_MORNING_SUN]=TA_SUN,
    [BD_SYNTHESIS]=TA_SUN,
    [BD_MOONLIGHT]=TA_SUN,
    [BD_HEAT_WAVE]=TA_SUN,
    [BD_ERUPTION]=TA_SUN,
    [BD_BLAZE_KICK]=TA_SUN,
    [BD_BLAST_BURN]=TA_SUN,
    [BD_OVERHEAT]=TA_SUN,
    [BD_FLARE_BLITZ]=TA_SUN,
    [BD_FIRE_FANG]=TA_SUN,
    [BD_LAVA_PLUME]=TA_SUN,
    [BD_MAGMA_STORM]=TA_SUN,
    [BD_DOUBLE_EDGE]=TA_USEFUL,
    [BD_SING]=TA_USEFUL,
    [BD_ICE_BEAM]=TA_USEFUL,
    [BD_BLIZZARD]=TA_USEFUL,
    [BD_HYPER_BEAM]=TA_USEFUL,
    [BD_SLEEP_POWDER]=TA_USEFUL,
    [BD_THUNDERBOLT]=TA_USEFUL,
    [BD_EARTHQUAKE]=TA_USEFUL,
    [BD_TOXIC]=TA_USEFUL,
    [BD_PSYCHIC_M]=TA_USEFUL,
    [BD_HYPNOSIS]=TA_USEFUL,
    [BD_RECOVER]=TA_USEFUL,
    [BD_SOFTBOILED]=TA_USEFUL,
};

static bool usable_effect(const Battle *b,int s,int effect) {
    for (int i=0;i<FOUR;i++) {
        const BdMove *m=bd_move(b->mon[s].move[i]);
        if (m && m->effect==effect && legal_move(b,s,i)) return true;
    }
    return false;
}
static bool useful_weather(const Battle *b,int s,int flag) {
    for (int i=0;i<FOUR;i++) {
        int id=b->mon[s].move[i];
        if (id<=BD_NUM_ATTACKS && (tactic[id]&flag) && legal_move(b,s,i)) return true;
    }
    return false;
}
static int bench_count(const Battle *b,int s) {
    int n=0;
    for (int i=0;i<party_count(side_party(b,s));i++) {
        if (team(s) && b->trainer_split && (i>=b->trainer_split)!=(s==3)) continue;
        if (available(b,team(s),i)) n++;
    }
    return n;
}
static bool statused_party(const Battle *b,int s) {
    Party *p=side_party(b,s);
    for (int i=0;i<party_count(p);i++) {
        const PartyMon *raw=party_peek(p,i);
        if (valid_member(raw) && raw->bytes[PM_STATUS]) return true;
    }
    return false;
}
static bool residual_threat(const Battle *b,int d) {
    int ab=ability(b,d);
    return ab!=BD_MAGIC_GUARD && (b->effect[d].seeded || b->effect[d].cursed ||
        (b->mon[d].status&BS_BURN) || (ab!=BD_POISON_HEAL && (b->mon[d].status&BS_POISON)));
}
static int stage_sum(const BattleEffects *e) {
    int total=0;
    for (int i=0;i<7;i++) total+=e->stage[i];
    return total;
}
static bool capped(const BattleEffects *e,int stat) { return e->stage[stat]>=6; }
static int setup_stat(int ef) {
    if (ef>=BD_EFFECT_ATTACK_UP && ef<=BD_EFFECT_EVASION_UP) return ef-BD_EFFECT_ATTACK_UP;
    if (ef>=BD_EFFECT_ATTACK_UP_2 && ef<=BD_EFFECT_EVASION_UP_2) return ef-BD_EFFECT_ATTACK_UP_2;
    if (ef>=BD_EFFECT_ATTACK_DOWN && ef<=BD_EFFECT_EVASION_DOWN) return ef-BD_EFFECT_ATTACK_DOWN;
    if (ef>=BD_EFFECT_ATTACK_DOWN_2 && ef<=BD_EFFECT_EVASION_DOWN_2) return ef-BD_EFFECT_ATTACK_DOWN_2;
    return -1;
}
static bool redundant(const Battle *b,int s,int d,const BdMove *m) {
    const BattleEffects *e=b->effect+s,*f=b->effect+d;
    const BattleMon *a=b->mon+s,*v=b->mon+d;
    int ef=m->effect,which=setup_stat(ef);
    int ab=defense_ability(b,s,d);
    bool target=m->target==BD_MOVE_TARGET_SELECTED || m->target==BD_MOVE_TARGET_BOTH_FOES;
    if (target && (ab==BD_GOOD_AS_GOLD || (ab==BD_MAGIC_BOUNCE && reflectable(ef)) ||
         (f->substitute && !(direct_checks(m)&THROUGH_SUBSTITUTE) &&
          !bypass_sub(b,s,m) && ef!=BD_EFFECT_FORCE_SWITCH))) return true;
    if (move_flag(m,BD_MOVE_POWDER) && (ab==BD_OVERCOAT || typed(b,d,BD_GRASS) ||
        has_item(b,d,BAG_SAFETY_GOGGLES))) return true;
    if (which>=0) {
        bool up=setup_move(ef)>0;
        int who=up?s:d;
        int dir=up?1:-1;
        if (ability(b,who)==BD_CONTRARY) dir=-dir;
        if (b->effect[who].stage[which]*dir>=6) return true;
    }
    switch (ef) {
    case BD_EFFECT_SWAGGER:case BD_EFFECT_FLATTER:return f->confused;
    case BD_EFFECT_MEAN_LOOK:return f->trapped || typed(b,d,BD_GHOST);
    case BD_EFFECT_MIST:return b->team[team(s)].mist;
    case BD_EFFECT_NIGHTMARE:return f->nightmare || !(v->status&BS_SLEEP);
    case BD_EFFECT_SLEEP_TALK:return (a->status&BS_SLEEP)<2;
    case BD_EFFECT_FORESIGHT:return f->identified;
    case BD_EFFECT_MIRACLE_EYE:return f->miracle;
    case BD_EFFECT_NO_RETREAT:case BD_EFFECT_MULTI_STAT_UP: {
        // A first No Retreat can still apply its own trap at +6. A target
        // held by Mean Look can repeat it while a stat can still change.
        bool retreat=ef==BD_EFFECT_NO_RETREAT;
        if (retreat && (e->no_retreat || !e->trapped)) return e->no_retreat;
        unsigned mask=retreat?31:special_stats(m->id);
        for (int i=0;i<7;i++) if ((mask&bit(i)) && can_raise(b,s,i)) return false;
        if (m->id!=BD_SHELL_SMASH) return true;
        int cap=ability(b,s)==BD_CONTRARY?6:-6;
        return e->stage[DEF]==cap && e->stage[SPD]==cap;
    }
    case BD_EFFECT_CALM_MIND:return capped(e,SPA) && capped(e,SPD);
    case BD_EFFECT_DRAGON_DANCE:return capped(e,ATK) && capped(e,SPE);
    case BD_EFFECT_DEF_SP_DEF_UP:return capped(e,DEF) && capped(e,SPD);
    case BD_EFFECT_SP_ATK_AND_ATK_UP:return capped(e,ATK) && capped(e,SPA);
    case BD_EFFECT_SP_ATK_UP_3:return capped(e,SPA);
    case BD_EFFECT_INGRAIN:return e->ingrain;
    case BD_EFFECT_AQUA_RING:return e->aqua_ring;
    case BD_EFFECT_MAGNET_RISE:return e->magnet || e->ingrain || b->gravity || ability(b,s)==BD_LEVITATE;
    case BD_EFFECT_LUCKY_CHANT:return b->team[team(s)].lucky_chant;
    case BD_EFFECT_WISH:return b->wish[s];
    case BD_EFFECT_HAIL:
        return m->id!=BD_CHILLY_RECEPTION && b->weather==(m->id==BD_HAIL?BW_HAIL:BW_SNOW);
    case BD_EFFECT_GASTRO_ACID:return f->suppressed || form_ability(v->ability) ||
        has_item(b,d,BAG_ABILITY_SHIELD);
    case BD_EFFECT_WORRY_SEED:return v->ability==BD_INSOMNIA || form_ability(v->ability) ||
        has_item(b,d,BAG_ABILITY_SHIELD);
    case BD_EFFECT_HEAL_BLOCK:return f->heal_block;
    case BD_EFFECT_EMBARGO:return f->embargo;
    case BD_EFFECT_RECYCLE:return a->item || !b->lost_item[team(s)][b->index[s]] || suspended(b,s);
    case BD_EFFECT_TRICK:return !can_take_item(b,s,d,true);
    case BD_EFFECT_TAUNT:return ab==BD_OBLIVIOUS;
    case BD_EFFECT_MEMENTO:return f->stage[ATK]==-6 && f->stage[SPA]==-6;
    case BD_EFFECT_TRANSFORM:return e->transformed || f->transformed || e->illusion ||
        f->illusion || ab==BD_DISGUISE;
    case BD_EFFECT_REFRESH:return !(a->status&(BS_BURN|BS_PARALYSIS|BS_POISON));
    case BD_EFFECT_PSYCHO_SHIFT:return !a->status || v->status || immune_status(b,s,d,a->status);
    case BD_EFFECT_HEAL_BELL:return !statused_party(b,s);
    case BD_EFFECT_PERISH_SONG:return f->perish || ab==BD_SOUNDPROOF;
    case BD_EFFECT_YAWN:return f->yawn;
    case BD_EFFECT_SKETCH:return !previous_move(f,true);
    case BD_EFFECT_MIRROR_MOVE:return previous_move(f,false) &&
        move_flag(bd_move(f->last_move),BD_MOVE_NO_MIRROR_MOVE);
    case BD_EFFECT_BELLY_DRUM:return capped(e,ATK) || a->hp*2<=a->max_hp;
    case BD_EFFECT_HEAL:return m->id==BD_REST && immune_status(b,s,s,BS_SLEEP);
    default:return false;
    }
}
// AI_Stall and AI_Smart_Stockpile use additional layers distinct from
// the ordinary stat-setup and HP policies.
static int stall_bias(const Battle *b,int s,int d,const BdMove *m) {
    const BattleMon *a=b->mon+s;
    const BattleEffects *e=b->effect+s;
    bool low=2*a->hp<=a->max_hp;
    bool residual=residual_threat(b,d);
    int ab=ability(b,d);
    if ((a->status&BS_SLEEP)>=2) {
        if (m->id==BD_SLEEP_TALK) return -8;
        return m->id==BD_SNORE?-6:0;
    }
    switch (m->effect) {
    case BD_EFFECT_SLEEP_TALK:return 10;
    case BD_EFFECT_HEAL:case BD_EFFECT_WEATHER_HEAL:
        if (m->id==BD_REST && usable_effect(b,s,BD_EFFECT_SLEEP_TALK) && (low || a->status))
            return -8;
        return low?-6:0;
    case BD_EFFECT_PROTECT:return e->protect_chain || b->effect[d].lock_on?2:residual?-4:0;
    case BD_EFFECT_TOXIC:case BD_EFFECT_POISON:
        return residual || ab==BD_MAGIC_GUARD || ab==BD_POISON_HEAL?0:-4;
    case BD_EFFECT_LEECH_SEED:return residual || ab==BD_MAGIC_GUARD || ab==BD_SAP_SIPPER?0:-4;
    case BD_EFFECT_SUBSTITUTE:return !low && residual?-3:0;
    case BD_EFFECT_ENTRY_HAZARD:return !bench_count(b,d)?2:low?0:-3;
    default:return 0;
    }
}
static int stockpile_bias(const Battle *b,int s,int d,const BdMove *m,int damage) {
    const BattleMon *a=b->mon+s;
    const BattleEffects *e=b->effect+s;
    int stacks=e->stockpile;
    bool low=a->hp*2<=a->max_hp;
    switch (m->effect) {
    case BD_EFFECT_STOCKPILE:
        if (stacks>=3) return 10;
        if (low || (capped(e,DEF) && capped(e,SPD) && !usable_effect(b,s,BD_EFFECT_SPIT_UP)))
            return 1;
        if (stacks && !usable_effect(b,s,BD_EFFECT_SPIT_UP)) return 1;
        return stacks?-2:-3;
    case BD_EFFECT_SWALLOW:
        if (!stacks || a->hp==a->max_hp) return 10;
        if (a->hp*4<=a->max_hp) return -6;
        if (low) return -4;
        return a->max_hp-a->hp>=a->max_hp/(stacks==1?4:stacks==2?2:1)?-2:1;
    default:
        if (!stacks) return 10;
        if (damage>=b->mon[d].hp) return -6;
        if (low && usable_effect(b,s,BD_EFFECT_SWALLOW)) return 2;
        return stacks<3 && usable_effect(b,s,BD_EFFECT_STOCKPILE)?1:-1;
    }
}

// AI_Smart_EffectHandlers. Negative adjustments favor an option. Use
// observed moves and conditions, never the player's not-yet-played command.
static int smart_bias(Battle *b,int s,int d,const BdMove *m,int n) {
    const BattleMon *a=b->mon+s,*v=b->mon+d;
    const BattleEffects *e=b->effect+s,*f=b->effect+d;
    const BattleTeam *t=b->team+team(s);
    bool full=a->hp==a->max_hp,low=2*a->hp<=a->max_hp,critical=4*a->hp<=a->max_hp;
    bool weak=2*v->hp<=v->max_hp,dying=4*v->hp<=v->max_hp;
    bool hurt=residual_threat(b,d);
    int previous=b->counter_move[d/2];
    const uint16_t *observed=b->revealed[d/2];
    const BdMove *last=bd_move(previous_move(f,false)),*counter=bd_move(previous);
    int flag=previous<=BD_NUM_ATTACKS?tactic[previous]:0;
    int our_speed=stat(b,s,SPE,false),their_speed=stat(b,d,SPE,false);
    bool faster=b->trick_room?our_speed<their_speed:our_speed>their_speed;
    switch (m->effect) {
    case BD_EFFECT_STOCKPILE:case BD_EFFECT_SPIT_UP:case BD_EFFECT_SWALLOW:
        return stockpile_bias(b,s,d,m,n);
    case BD_EFFECT_ENTRY_HAZARD: {
        int count=bench_count(b,d);
        return count?-2*min_i(count,3):2;
    }
    case BD_EFFECT_SLEEP:
        return (knows(a,BD_DREAM_EATER) || knows(a,BD_NIGHTMARE)) && pick(b,2)?-2:0;
    case BD_EFFECT_LEECH_HIT:
        if (type_factor(b,s,d,m,move_type(b,s,m))<10) return chance(b,60);
        return !full && chance(b,80)?-1:0;
    case BD_EFFECT_SELFDESTRUCT:
        if (!bench_count(b,s) && bench_count(b,d)) return 3;
        return !low || (!critical && chance(b,92))?2:0;
    case BD_EFFECT_MEMENTO:return bench_count(b,s)?0:10;
    case BD_EFFECT_DREAM_EATER:return chance(b,90)?-2:0;
    case BD_EFFECT_FOCUS_PUNCH:return e->substitute || (v->status&BS_SLEEP)?-2:1;
    case BD_EFFECT_MIRROR_MOVE:
        if (!counter) return faster?10:0;
        if (!(flag&TA_USEFUL) || !pick(b,2)) return 0;
        return faster && byte_roll(b)>=25?-2:-1;
    case BD_EFFECT_MIMIC: {
        if (!counter) return faster?10:1;
        int factor=type_factor(b,s,d,counter,counter->type);
        if (low || factor<10) return 1;
        int bonus=factor>10 && pick(b,2);
        return -bonus-((flag&TA_USEFUL) && pick(b,2));
    }
    case BD_EFFECT_DISABLE:
        if (faster && (flag&TA_USEFUL)) return byte_roll(b)>=100?-1:0;
        return byte_roll(b)>=20;
    case BD_EFFECT_EVASION_UP:case BD_EFFECT_ACCURACY_DOWN:
        if (critical || dying) return 2;
        if (full && ((v->status&BS_TOXIC) || chance(b,70))) return -2;
        if (f->fury>=2 || f->rollout>=2) return -2;
        return e->stage[EVA]>f->stage[ACC];
    case BD_EFFECT_RAZOR_WIND:
        if (e->perish && e->perish<3) return 1;
        for (int i=0;i<FOUR && observed[i];i++) {
            const BdMove *seen=bd_move(observed[i]);
            if (seen && seen->effect==BD_EFFECT_PROTECT) return 6;
        }
        return (low || e->confused) && byte_roll(b)>=200;
    case BD_EFFECT_CONVERSION2: {
        int factor=last?type_factor(b,d,s,last,move_type(b,d,last)):0;
        return factor<10?byte_roll(b)>=25:factor>10?-(int)pick(b,2):0;
    }
    case BD_EFFECT_LOCK_ON:
        if (e->lock_on || critical) return 2;
        if (f->stage[EVA]>=3 || e->stage[ACC]<=-2) return -2;
        for (int i=0;i<FOUR;i++) {
            const BdMove *hit_move=bd_move(a->move[i]);
            if (hit_move && a->pp[i] && hit_move->category!=BD_STATUS &&
                hit_move->accuracy<=70 && type_factor(b,s,d,hit_move,hit_move->type)>=10) return -1;
        }
        return 1;
    case BD_EFFECT_FLY:
        return faster && f->charging && (f->locked_move==BD_FLY || f->locked_move==BD_DIG)?-3:0;
    case BD_EFFECT_ALWAYS_HIT:
        return (e->stage[ACC]<=-2 || f->stage[EVA]>=2) && chance(b,80)?-2:0;
    case BD_EFFECT_RESET_STATS:
        for (int i=0;i<7;i++)
            if (e->stage[i]<-2 || f->stage[i]>2) return chance(b,85)?-1:0;
        return 1;
    case BD_EFFECT_BIDE:return !full && chance(b,90);
    case BD_EFFECT_FORCE_SWITCH:case BD_EFFECT_BATON_PASS:
        return switch_score(b,s,d)>=10;
    case BD_EFFECT_HEAL:case BD_EFFECT_WEATHER_HEAL:
        return critical && chance(b,90)?-2:!low;
    case BD_EFFECT_TOXIC:case BD_EFFECT_LEECH_SEED:return weak;
    case BD_EFFECT_LIGHT_SCREEN:case BD_EFFECT_REFLECT:return !full && chance(b,92);
    case BD_EFFECT_OHKO:return v->level>a->level?10:weak;
    case BD_EFFECT_SUPER_FANG:return dying;
    case BD_EFFECT_TRAP_TARGET:
        if (!pick(b,2)) return 0;
        return f->binding?1:hurt || !f->turns?-2:1;
    case BD_EFFECT_CONFUSE:return weak && chance(b,90)?(dying?2:1):0;
    case BD_EFFECT_SP_DEF_UP_2:
        if (low || e->stage[SPD]>3) return 1;
        return e->stage[SPD]<2 && byte_roll(b)>=50?-2:0;
    case BD_EFFECT_PARALYZE:
        if (dying) return pick(b,2);
        return !faster && chance(b,80)?-2:0;
    case BD_EFFECT_SPEED_DOWN_HIT:
        return !faster && !weak && !low && !f->turns && chance(b,88)?-2:0;
    case BD_EFFECT_SUBSTITUTE:return low?10:0;
    case BD_EFFECT_HYPER_BEAM:return critical?-(int)pick(b,2):low?0:(int)pick(b,3);
    case BD_EFFECT_RAGE:return e->rage?-1:low?1:chance(b,20)?-1:0;
    case BD_EFFECT_COUNTER:case BD_EFFECT_MIRROR_COAT: {
        int count=0,category=m->effect==BD_EFFECT_COUNTER?BD_PHYSICAL:BD_SPECIAL;
        for (int i=0;i<FOUR && observed[i];i++) {
            const BdMove *seen=bd_move(observed[i]);
            if (seen && seen->power && seen->category==category) count++;
        }
        if (!count) return 1;
        if (count<3 && !(counter && counter->power && counter->category==category)) return 0;
        return byte_roll(b)>=100?-1:0;
    }
    case BD_EFFECT_ENCORE: {
        if (!faster) return 3;
        if (!last) return 10;
        int factor=last->power?chart_matchup(b,e->type,last->type):10;
        if (factor && factor<10) return 0;
        if (factor && !(flag&TA_ENCORE)) return 3;
        return byte_roll(b)>=70?-2:0;
    }
    case BD_EFFECT_PAIN_SPLIT:return a->hp*2>v->hp;
    case BD_EFFECT_SNORE:case BD_EFFECT_SLEEP_TALK:return (a->status&BS_SLEEP)>=2?-2:2;
    case BD_EFFECT_FLAME_WHEEL:case BD_EFFECT_DEFROST_OPPONENT:return (a->status&BS_FREEZE)?-2:0;
    case BD_EFFECT_SPITE:
        if (!counter) return faster?10:pick(b,2);
        for (int i=0;i<FOUR;i++) if (v->move[i]==previous) {
            if (v->pp[i]<6) return byte_roll(b)>=100?-2:0;
            return v->pp[i]>=15 || byte_roll(b)<100;
        }
        return 0;
    case BD_EFFECT_DESTINY_BOND:case BD_EFFECT_REVERSAL:case BD_EFFECT_SKULL_BASH:return !critical;
    case BD_EFFECT_HEAL_BELL:
        return !statused_party(b,s)?10:(a->status&(BS_FREEZE|BS_SLEEP)) && pick(b,2)?-2:
            a->status?-1:0;
    case BD_EFFECT_PRIORITY_HIT:
        if (faster) return 0;
        if (hidden_miss(b,d,m)) return 10;
        return n>v->hp?-3:0;
    // AI_Smart_Thief discourages both moves since a solo opponent
    // cannot take the player's held item.
    case BD_EFFECT_THIEF:return 30;
    case BD_EFFECT_MEAN_LOOK:
        if (low) return 1;
        if (!bench_count(b,d)) return 10;
        if ((v->status&BS_TOXIC) || f->infatuated || f->rollout || f->identified || f->nightmare)
            return byte_roll(b)>=50?-3:0;
        return switch_score(b,s,d)<11;
    case BD_EFFECT_NIGHTMARE:return -(int)pick(b,2);
    case BD_EFFECT_CURSE:
        if (typed(b,s,BD_GHOST)) return low?2:-1;
        return e->stage[ATK]>=3?1:faster?0:-1;
    case BD_EFFECT_PROTECT:
        if (e->protect_chain) return 2;
        if (f->lock_on) return 1;
        if (f->fury>=2 || f->charging || hurt) return -1;
        return f->rollout<2?1:chance(b,80)?-1:0;
    case BD_EFFECT_FORESIGHT:
        if (e->stage[ACC]<=-2 || f->stage[EVA]>=2 || typed(b,d,BD_GHOST))
            return chance(b,60)?-1:0;
        return chance(b,92);
    case BD_EFFECT_PERISH_SONG:
        if (!bench_count(b,s)) return 5;
        if (f->trapped) return -(int)pick(b,2);
        return switch_score(b,s,d)>=10 && pick(b,2);
    case BD_EFFECT_SANDSTORM:
        if (typed(b,d,BD_ROCK) || typed(b,d,BD_GROUND) || typed(b,d,BD_STEEL)) return 2;
        return weak?1:-(int)pick(b,2);
    case BD_EFFECT_HAIL:
        if (typed(b,d,BD_ICE)) return 2;
        return weak?1:knows(a,BD_BLIZZARD)?-2:-(int)pick(b,2);
    case BD_EFFECT_ENDURE:
        if (full || e->protect_chain) return 2;
        if (!critical) return 1;
        return chance(b,knows(a,BD_REVERSAL) || knows(a,BD_FLAIL)?80:50)?-2:0;
    case BD_EFFECT_FURY_CUTTER:return -e->fury;
    case BD_EFFECT_ROLLOUT:
        if (e->infatuated || e->confused || (a->status&BS_PARALYSIS) || critical)
            return chance(b,80);
        return chance(b,80)?-2:0;
    case BD_EFFECT_SWAGGER:case BD_EFFECT_FLATTER:case BD_EFFECT_ATTRACT:
        return chance(b,80)?(f->turns?1:-1):0;
    case BD_EFFECT_SAFEGUARD:return weak && chance(b,80);
    case BD_EFFECT_PURSUIT:return dying?(pick(b,2)?-2:0):chance(b,80);
    case BD_EFFECT_RAPID_SPIN:
        return (e->binding || e->seeded || has_hazards(t)) &&
            chance(b,80)?-2:0;
    case BD_EFFECT_HIDDEN_POWER: {
        int factor=type_factor(b,s,d,m,move_type(b,s,m));
        return factor<10?1:factor>10?-1:0;
    }
    case BD_EFFECT_RAIN_DANCE:case BD_EFFECT_SUNNY_DAY: {
        bool rain=m->effect==BD_EFFECT_RAIN_DANCE;
        if (typed(b,d,rain?BD_WATER:BD_FIRE) || !useful_weather(b,s,rain?TA_RAIN:TA_SUN)) return 2;
        if (weak) return 2;
        return typed(b,d,rain?BD_FIRE:BD_WATER)?-2:-(int)pick(b,2);
    }
    case BD_EFFECT_BELLY_DRUM:return e->stage[ATK]>2 || low?10:!full;
    case BD_EFFECT_PSYCH_UP:return stage_sum(e)>=stage_sum(f)?2:chance(b,80)?-1:0;
    case BD_EFFECT_MAGNITUDE:case BD_EFFECT_EARTHQUAKE:
    case BD_EFFECT_TWISTER:case BD_EFFECT_GUST:
        if (previous!=(m->effect==BD_EFFECT_TWISTER || m->effect==BD_EFFECT_GUST?BD_FLY:BD_DIG))
            return 0;
        if (f->charging && f->locked_move==previous) return faster?-2:0;
        return !faster && pick(b,2)?-1:0;
    case BD_EFFECT_FUTURE_SIGHT:return hurt || f->trapped?-2:0;
    case BD_EFFECT_STOMP:return f->minimized && chance(b,80)?-1:0;
    case BD_EFFECT_SOLARBEAM:
        return local_weather(b,s)==BW_SUN && chance(b,80)?-1:
            local_weather(b,s)==BW_RAIN && chance(b,90);
    case BD_EFFECT_THUNDER:return local_weather(b,s)==BW_SUN && chance(b,90);
    case BD_EFFECT_FAKE_OUT:return e->turns?10:-2;
    default:return 0;
    }
}
