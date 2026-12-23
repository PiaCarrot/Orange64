// Core integer arithmetic mirrors the staged ratios in data/battle.
static int half_up(int n) { return n+n/2; }
// wTempBattleMonSpecies is updated for Mega Evolution. Transform keeps
// the user's identity for species-restricted held equipment.
static uint16_t gear_species(const Battle *b,int s) {
    return b->effect[s].transformed?b->effect[s].original_species:b->mon[s].species;
}
static int clamp_i(int n,int low,int high) { return min_i(high,max_i(low,n)); }
static int stages(const Battle *b,int s) {
    int total=0;
    for (int i=0;i<7;i++) total+=max_i(0,b->effect[s].stage[i]);
    return total;
}
static int adjusted_stat_from(const Battle *b,int user,int s,int source,int which,bool critical,
                              bool neutral,int ab,bool confusion,bool screen) {
    const BattleMon *m=b->mon+s;
    const BattleMon *stats=b->mon+source;
    const BattleEffects *e=b->effect+s,*stages=b->effect+source;
    int other=partner(s),w=local_weather(b,s);
    int base[]={stats->atk,stats->def,stats->spe,stats->spa,stats->spd};
    static const uint16_t percent[]={25,28,33,40,50,66,100,150,200,250,300,350,400};
    int stage=neutral?0:stages->stage[which];
    if (critical) stage=(which==ATK || which==SPA)?max_i(0,stage):min_i(0,stage);
    int raw=base[stages->power_trick && which<=DEF?1-which:which];
    int n=clamp_i(raw*percent[6+stage]/100,1,999);
    int item=e->embargo?0:m->item;
    bool flower=w==BW_SUN && (ab==BD_FLOWER_GIFT ||
        (alive(b,other) && (team(s)==team(user)?ability(b,other):defense_ability(b,user,other))
            ==BD_FLOWER_GIFT));
    int species=gear_species(b,s);
    bool double_attack=(item==BAG_LIGHT_BALL &&
                        (species==BD_PIKACHU || species==BD_PIKACHU_PARTNER)) ||
                       (item==BAG_AURORA_ORB && species==BD_LAPRAS_PARTNER);
    switch (which) {
    case ATK:
        if (m->status && ab==BD_GUTS) n=half_up(n);
        else if (m->status&BS_BURN) n=max_i(1,n/2);
        if (ab==BD_HUGE_POWER) n*=2;
        if (ab==BD_HUSTLE || (ab==BD_TOXIC_BOOST && (m->status&BS_POISON))) n=half_up(n);
        n=min_i(n,999);
        if (confusion) break;
        if (double_attack) n=min_i(n*2,999);
        if (item==BAG_THICK_CLUB && (species==BD_CUBONE || species==BD_MAROWAK)) {
            // DoubleStatIfSpeciesHoldingItem compares the high and low
            // bytes separately. For example 249*2 = 0x01f2 hits its cap.
            n*=2;
            if (n>999 || (n&255)>(999&255)) n=999;
        }
        if (item==BAG_CHOICE_BAND) n=half_up(n);
        if (flower) n=half_up(n);
        break;
    case DEF:
        if (ab==BD_FUR_COAT) n*=2;
        if (m->status && ab==BD_MARVEL_SCALE) n=half_up(n);
        // CalcBattleStats and persistent ability boosts cap at 999.
        // The temporary defense in BC can exceed it. Reflect is applied
        // before the weather and item bonuses in BoostHeldDefendingStat.
        n=min_i(n,999);
        if (screen) n*=2;
        if (item==BAG_METAL_POWDER && m->species==BD_DITTO && !e->transformed) n*=2;
        if (w==BW_SNOW && typed(b,s,BD_ICE)) n=half_up(n);
        break;
    case SPE:
        if (ab==BD_QUICK_FEET && m->status && !(m->status&BS_FREEZE)) n=half_up(n);
        else if (m->status&BS_PARALYSIS) n=max_i(1,n/2);
        if ((ab==BD_CHLOROPHYLL && w==BW_SUN) || (ab==BD_SWIFT_SWIM && w==BW_RAIN) ||
            (ab==BD_SLUSH_RUSH && (w==BW_HAIL || w==BW_SNOW)) ||
            (ab==BD_SAND_RUSH && w==BW_SAND) || (ab==BD_SURGE_SURFER && b->terrain==BT_ELECTRIC) ||
            (ab==BD_UNBURDEN && !m->item && e->unburden)) n*=2;
        if (item==BAG_QUICK_POWDER && m->species==BD_DITTO && !e->transformed) n*=2;
        if (item==BAG_CHOICE_SCARF) n=half_up(n);
        if (item==BAG_IRON_BALL || item==BAG_MACHO_BRACE ||
            (item>=BAG_POWER_ANKLET && item<=BAG_POWER_WEIGHT)) n/=2;
        if (b->team[team(s)].tailwind) n*=2;
        break;
    case SPA:
        if (ab==BD_FLARE_BOOST && (m->status&BS_BURN)) n=min_i(999,half_up(n));
        if (double_attack) n=min_i(999,n*2);
        if (item==BAG_CHOICE_SPECS) n=half_up(n);
        if ((ab==BD_PLUS || ab==BD_MINUS) && alive(b,other) &&
            (ability(b,other)==BD_PLUS || ability(b,other)==BD_MINUS)) n=half_up(n);
        if (ab==BD_SOLAR_POWER && w==BW_SUN) n=half_up(n);
        break;
    case SPD:
        if (screen) n*=2;
        if (item==BAG_ASSAULT_VEST) n=half_up(n);
        if (item==BAG_MAGIC_POWDER && m->species==BD_DITTO && !e->transformed) n*=2;
        if (flower) n=half_up(n);
        break;
    }
    if ((which==DEF || which==SPD) &&
        ((item==BAG_EVIOLITE && bd_eviolite(species)) ||
         (item==BAG_EEVIUM && (species==BD_EEVEE || species==BD_EEVEE_PARTNER))))
        n=half_up(n);
    return which==SPE?clamp_i(n,1,999):max_i(n,1);
}
static int adjusted_stat(const Battle *b,int s,int source,int which,bool critical,bool neutral,
                         int ab,bool confusion,bool screen) {
    return adjusted_stat_from(b,s,s,source,which,critical,neutral,ab,confusion,screen);
}
static int stat(const Battle *b,int s,int which,bool critical) {
    return adjusted_stat(b,s,s,which,critical,false,ability(b,s),false,false);
}
// TruncateHL_BC keeps the ratio in the engine's 8-bit registers.
static int scaled_damage(int power,int attack,int defense) {
    while (attack>255 || defense>255) {
        attack=max_i(1,attack/4);
        defense=max_i(1,defense/4);
    }
    return (int)((int64_t)power*attack/max_i(1,defense)/50);
}

static bool speed_first(Battle *b,int a,int d) {
    int diff=stat(b,a,SPE,false)-stat(b,d,SPE,false);
    if (!diff) return pick(b,2)==0;
    return b->trick_room?diff<0:diff>0;
}
static int priority(const Battle *b,int s,const BdMove *m) {
    return m->priority+(m->category==BD_STATUS && ability(b,s)==BD_PRANKSTER);
}
static bool weather_proof(const Battle *b,int s) {
    return ability(b,s)==BD_OVERCOAT || has_item(b,s,BAG_SAFETY_GOGGLES);
}
static int terrain_type(int terrain) {
    static const uint8_t type[]={BD_NORMAL,BD_ELECTRIC,BD_GRASS,BD_FAIRY,BD_PSYCHIC_TYPE};
    return type[terrain];
}
static int hidden_type(const BattleMon *m) {
    static const uint8_t type[]={BD_FIGHTING,BD_FLYING,BD_POISON,BD_GROUND,BD_ROCK,BD_BUG,
        BD_GHOST,BD_STEEL,BD_FIRE,BD_WATER,BD_GRASS,BD_ELECTRIC,BD_PSYCHIC_TYPE,BD_ICE,
        BD_DRAGON,BD_DARK};
    unsigned bits=0;
    for (int i=0;i<6;i++) bits|=(m->iv[i]&1)<<i;
    return type[bits*15/63];
}
static int gift_type(int item);
static int move_type(const Battle *b,int s,const BdMove *m) {
    int id=m->id,type=m->type,ab=ability(b,s);
    if (id==BD_STRUGGLE) return BD_CURSE_TYPE;
    if (id==BD_HIDDEN_POWER) type=hidden_type(b->mon+s);
    // ApplyTypeConversionAbility and GetSportMoveType both leave these
    // two dynamic types alone, including Normal in clear weather or fog.
    if (id==BD_NATURAL_GIFT) return gift_type(b->mon[s].item);
    if (id==BD_WEATHER_BALL) {
        static const uint8_t map[]={BD_NORMAL,BD_WATER,BD_FIRE,BD_ROCK,BD_ICE,BD_ICE,BD_NORMAL};
        return map[move_weather(b,s,s)];
    }
    if (id==BD_RAGING_BULL) {
        if (b->mon[s].species==BD_TAUROS_BLAZE) type=BD_FIRE;
        if (b->mon[s].species==BD_TAUROS_AQUA) type=BD_WATER;
        if (b->mon[s].species==BD_TAUROS_COMBAT) type=BD_FIGHTING;
    }
    if (ab==BD_NORMALIZE) type=BD_NORMAL;
    else if (type==BD_NORMAL) {
        if (ab==BD_PIXILATE) type=BD_FAIRY;
        if (ab==BD_GALVANIZE) type=BD_ELECTRIC;
        if (ab==BD_AERILATE) type=BD_FLYING;
        if (ab==BD_REFRIGERATE) type=BD_ICE;
        if (ab==BD_DRAGONIZE) type=BD_DRAGON;
    }
    return type;
}
int battle_move_type(const Battle *b,int side,uint16_t move) {
    const BdMove *m=bd_move(move);
    return b && alive(b,side) && m?move_type(b,side,m):-1;
}
static int matchup(const Battle *b,int a,int d,const BdMove *m,int type,bool menu) {
    if (m->id==BD_STRUGGLE || type==BD_CURSE_TYPE) return 10;
    const BattleEffects *e=b->effect+d;
    // The menu may inspect the attacker's resolved move, visible field
    // effects and the displayed types. Never ask the defender for its
    // ability, Ring Target or Iron Ball when describing the type chart.
    const uint8_t *types=e->type;
    if (menu && e->illusion) {
        const BdSpecies *mask=bd_species(e->illusion);
        if (!mask) return -1;
        types=mask->type;
    }
    int factor=10,ab=ability(b,a),shield=menu?BD_NO_ABILITY:defense_ability(b,a,d);
    if (shield==BD_CRYSTAL_BODY || shield==BD_CRYSTAL_MEMORY) {
        if (type==BD_WATER) return 5;
        if (type==BD_FIRE) return 20;
    }
    for (int i=0;i<2;i++) {
        int t=types[i];
        if (i && t==types[0]) continue;
        if (t==BD_FLYING && e->roost) {
            // RoostDefendingTypes uses Normal when no second type is left.
            if (types[0]!=types[1]) continue;
            t=BD_NORMAL;
        }
        int n=bd_matchup(type,t);
        if (!n && ((!menu && has_item(b,d,BAG_RING_TARGET)) ||
            (t==BD_FLYING && type==BD_GROUND && (menu?b->gravity || e->ingrain:grounded(b,d))) ||
            (t==BD_GHOST && (e->identified || ab==BD_SCRAPPY || ab==BD_MINDS_EYE)) ||
            (t==BD_DARK && type==BD_PSYCHIC_TYPE && e->miracle))) n=10;
        if (t==BD_WATER && m->id==BD_FREEZE_DRY) n=20;
        factor=factor*n/10;
    }
    return factor;
}
static int type_factor(const Battle *b,int a,int d,const BdMove *m,int type) {
    return matchup(b,a,d,m,type,false);
}
int battle_matchup(const Battle *b,int side,int target,uint16_t move) {
    const BdMove *m=bd_move(move);
    if (!b || !m || m->category==BD_STATUS || !alive(b,side) || !alive(b,target) ||
        team(side)==team(target)) return -1;
    return matchup(b,side,target,m,move_type(b,side,m),true);
}
static bool hidden_miss(const Battle *b,int d,const BdMove *m) {
    const BattleEffects *e=b->effect+d;
    if (!e->charging) return false;
    switch (e->locked_move) {
    case BD_FLY: case BD_BOUNCE:
        return m->id!=BD_THUNDER && m->id!=BD_HURRICANE && m->id!=BD_GUST &&
               m->id!=BD_TWISTER && m->id!=BD_SKY_UPPERCUT && m->id!=BD_WHIRLWIND;
    case BD_DIG: return m->id!=BD_EARTHQUAKE && m->id!=BD_MAGNITUDE && m->id!=BD_FISSURE;
    case BD_DIVE:return m->id!=BD_SURF && m->id!=BD_WHIRLPOOL;
    case BD_SHADOW_FORCE: case BD_PHANTOM_FORCE:return true;
    default:return false;
    }
}
// ModernOHKOAccuracy checks level and Ice immunity before CheckHit.
// Lock-On and No Guard can bypass the roll only for an eligible target.
static int ohko_accuracy(const Battle *b,int s,int d,const BdMove *m) {
    int diff=b->mon[s].level-b->mon[d].level;
    if (diff<0) return 0;
    if (m->id==BD_SHEER_COLD) {
        if (typed(b,d,BD_ICE)) return 0;
        if (!typed(b,s,BD_ICE)) return 20+diff;
    }
    return 30+diff;
}
// ScaleHeldFixedPoint uses 12 fractional bits and rounds ties down.
static int scale(int n,int factor) { return (n*factor+2047)/4096; }
// Move scripts choose their own defenses. Some never call CheckHit or
// CheckSubstituteOpp. Keep those distinct from the latter's .BypassMoves.
enum { CHECK_HIDING_ONLY=1, SKIP_HIT_TEST=2, THROUGH_PROTECT=4, THROUGH_SUBSTITUTE=8 };
static unsigned direct_checks(const BdMove *m) {
    if (m->category!=BD_STATUS) return 0;
    switch (m->effect) {
    case BD_EFFECT_SKETCH:case BD_EFFECT_ACUPRESSURE:case BD_EFFECT_PSYCH_UP:
        return SKIP_HIT_TEST|THROUGH_PROTECT;
    case BD_EFFECT_TRANSFORM:case BD_EFFECT_MEAN_LOOK:
        return CHECK_HIDING_ONLY|THROUGH_PROTECT|THROUGH_SUBSTITUTE;
    case BD_EFFECT_ROLE_PLAY:case BD_EFFECT_SKILL_SWAP:case BD_EFFECT_CURSE:
        return CHECK_HIDING_ONLY|THROUGH_PROTECT;
    case BD_EFFECT_MIMIC:case BD_EFFECT_HEART_SWAP:
        return CHECK_HIDING_ONLY|THROUGH_SUBSTITUTE;
    case BD_EFFECT_NIGHTMARE:case BD_EFFECT_PAIN_SPLIT:case BD_EFFECT_MEMENTO:
    case BD_EFFECT_STAT_SWAP:
        return CHECK_HIDING_ONLY;
    case BD_EFFECT_HEAL_BLOCK:return THROUGH_SUBSTITUTE;
    default:return 0;
    }
}
static bool hit(Battle *b,const BdMove *m) {
    int s=b->acting,d=b->target,id=m->id;
    // Counter and Mirror Coat validate the incoming hit in their own
    // command. Neither script asks CheckHit to roll accuracy.
    if (id==BD_COUNTER || id==BD_MIRROR_COAT) return true;
    int ab=ability(b,s),target=defense_ability(b,s,d);
    const BattleEffects *user=b->effect+s,*foe_eff=b->effect+d;
    unsigned checks=direct_checks(m);
    if (s==d || (checks&SKIP_HIT_TEST) || (user->lock_on && user->lock_target==d)) return true;
    if (checks&CHECK_HIDING_ONLY) return !hidden_miss(b,d,m);
    if (ab==BD_NO_GUARD || target==BD_NO_GUARD || (id==BD_TOXIC && typed(b,s,BD_POISON))) return true;
    if (hidden_miss(b,d,m)) return false;
    if (m->effect==BD_EFFECT_OHKO) return chance(b,ohko_accuracy(b,s,d,m));
    int w=move_weather(b,s,d);
    int acc=m->accuracy;
    if (id==BD_THUNDER || id==BD_HURRICANE) {
        if (w==BW_RAIN) return true;
        if (w==BW_SUN) acc=50;
    }
    if (!acc || move_flag(m,BD_MOVE_ALWAYS_HIT) || m->effect==BD_EFFECT_ALWAYS_HIT ||
        m->effect==BD_EFFECT_SPLASH || id==BD_STRUGGLE ||
        (id==BD_BLIZZARD && (w==BW_HAIL || w==BW_SNOW)) ||
        (id==BD_PURSUIT && b->choice[d].action==BATTLE_SWITCH) ||
        (foe_eff->minimized && (id==BD_STOMP || id==BD_BODY_SLAM || id==BD_DRAGON_RUSH)))
        return true;
    if (m->category==BD_STATUS && target==BD_WONDER_SKIN) acc=min_i(acc,50);
    static const uint16_t percent[]={33,36,43,50,60,75,100,133,166,200,233,266,300};
    int own=target==BD_UNAWARE?0:user->stage[ACC];
    int ev=ab==BD_UNAWARE || ab==BD_MINDS_EYE || id==BD_SACRED_SWORD?0:foe_eff->stage[EVA];
    // Miracle Eye erases positive evasion only. Foresight can additionally
    // disregard an attacker's reduced accuracy when comparing both stages.
    if (foe_eff->miracle && ev>0) ev=0;
    int a=acc*255/100;
    if (!(foe_eff->identified && ev>=own)) {
        a=max_i(1,a*percent[6+own]/100);
        a=max_i(1,a*percent[6-ev]/100);
    }
    int mod=4096;
    if (ab==BD_COMPOUNDEYES) mod=scale(mod,5325);
    if (ab==BD_HUSTLE && m->category==BD_PHYSICAL) mod=scale(mod,3277);
    if (target==BD_TANGLED_FEET && foe_eff->confused) mod=scale(mod,2048);
    int field=weather(b);
    if ((target==BD_SAND_VEIL && field==BW_SAND) ||
        (target==BD_SNOW_CLOAK && (field==BW_HAIL || field==BW_SNOW))) mod=scale(mod,3277);
    if (field==BW_FOG) mod=scale(mod,2458);
    if (b->gravity) mod=scale(mod,6830);
    if (has_item(b,s,BAG_WIDE_LENS)) mod=scale(mod,4505);
    if (has_item(b,s,BAG_ZOOM_LENS) && foe_eff->acted && b->choice[d].action==BATTLE_MOVE)
        mod=scale(mod,4915);
    if (held(b,d)==BAG_HELD_BRIGHTPOWDER) mod=scale(mod,3686);
    a=scale(a,mod);
    return a>=255 || byte_roll(b)<max_i(a,1);
}
static bool critical(Battle *b,const BdMove *m) {
    int s=b->acting,d=b->target,ab=ability(b,s),target=defense_ability(b,s,d);
    if (target==BD_SHELL_ARMOR || target==BD_BATTLE_ARMOR || b->team[team(d)].lucky_chant)
        return false;
    if (ab==BD_MERCILESS && (b->mon[d].status&BS_POISON)) return true;
    int stage=b->effect[s].focus+b->effect[s].focus_bonus+
        move_flag(m,BD_MOVE_HIGH_CRIT)+(ab==BD_SUPER_LUCK)+(held(b,s)==BAG_HELD_CRITICAL_UP);
    int species=gear_species(b,s);
    if ((species==BD_CHANSEY && has_item(b,s,BAG_LUCKY_PUNCH)) ||
        ((species==BD_FARFETCH_D || species==BD_FARFETCH_D_GALAR || species==BD_SIRFETCHD) &&
         has_item(b,s,BAG_LEEK))) stage+=2;
    static const int cutoff[]={256/24,256/8,256/2,256};
    return byte_roll(b)<cutoff[min_i(3,stage)];
}
