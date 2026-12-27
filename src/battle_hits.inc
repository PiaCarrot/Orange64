// Keep flag-dependent effects on the actual move, even when Nature Power,
// Metronome, Copycat or Sleep Talk supplied it.
static bool sheer_force(const Battle *b,int a,const BdMove *m) {
    if (ability(b,a)!=BD_SHEER_FORCE) return false;
    switch (m->effect) {
    case BD_EFFECT_POISON_HIT: case BD_EFFECT_BURN_HIT:
    case BD_EFFECT_FREEZE_HIT: case BD_EFFECT_PARALYZE_HIT:
    case BD_EFFECT_FLINCH_HIT: case BD_EFFECT_TRI_ATTACK:
    case BD_EFFECT_ATTACK_DOWN_HIT: case BD_EFFECT_DEFENSE_DOWN_HIT:
    case BD_EFFECT_SPEED_DOWN_HIT: case BD_EFFECT_SP_ATK_DOWN_HIT:
    case BD_EFFECT_SP_DEF_DOWN_HIT: case BD_EFFECT_ACCURACY_DOWN_HIT:
    case BD_EFFECT_EVASION_DOWN_HIT: case BD_EFFECT_SKY_ATTACK:
    case BD_EFFECT_CONFUSE_HIT: case BD_EFFECT_POISON_MULTI_HIT:
    case BD_EFFECT_SNORE: case BD_EFFECT_FLAME_WHEEL:
    case BD_EFFECT_DIRE_CLAW: case BD_EFFECT_SACRED_FIRE:
    case BD_EFFECT_DOUBLE_HIT_FLINCH: case BD_EFFECT_DEFENSE_UP_HIT:
    case BD_EFFECT_ATTACK_UP_HIT: case BD_EFFECT_ALL_UP_HIT:
    case BD_EFFECT_FAKE_OUT: case BD_EFFECT_TWISTER:
    case BD_EFFECT_STOMP: case BD_EFFECT_THUNDER:
    case BD_EFFECT_BLIZZARD: case BD_EFFECT_SP_ATK_UP_HIT:
    case BD_EFFECT_SP_DEF_DOWN_2_HIT: case BD_EFFECT_TOXIC_HIT:
    case BD_EFFECT_VOLT_TACKLE: case BD_EFFECT_ELEMENTAL_FANG:
    case BD_EFFECT_FLARE_BLITZ: case BD_EFFECT_STONE_AXE:
    case BD_EFFECT_RAPID_SPIN:
        return true;
    default:return false;
    }
}
static bool fixed_damage(int effect) {
    switch (effect) {
    case BD_EFFECT_STATIC_DAMAGE:case BD_EFFECT_LEVEL_DAMAGE:case BD_EFFECT_OHKO:
    case BD_EFFECT_SUPER_FANG:case BD_EFFECT_ENDEAVOR:case BD_EFFECT_PSYWAVE:
    case BD_EFFECT_COUNTER:case BD_EFFECT_MIRROR_COAT:case BD_EFFECT_METAL_BURST:
    case BD_EFFECT_BIDE:return true;
    default:return false;
    }
}
static int fixed_amount(Battle *b,const BdMove *m) {
    BattleMon *a=b->mon+b->acting,*d=b->mon+b->target;
    BattleEffects *e=b->effect+b->acting;
    switch (m->effect) {
    case BD_EFFECT_STATIC_DAMAGE:return m->id==BD_DRAGON_RAGE?40:20;
    case BD_EFFECT_LEVEL_DAMAGE:return a->level;
    case BD_EFFECT_OHKO:return d->hp;
    case BD_EFFECT_SUPER_FANG:return max_i(1,d->hp/2);
    case BD_EFFECT_ENDEAVOR:return max_i(0,d->hp-a->hp);
    case BD_EFFECT_PSYWAVE:return max_i(1,a->level*(50+pick(b,101))/100);
    case BD_EFFECT_BIDE:return e->bide_damage*2;
    case BD_EFFECT_COUNTER:case BD_EFFECT_MIRROR_COAT:
        if (e->last_hit_by!=b->target) return 0;
        if (e->last_hit_category!=(m->id==BD_COUNTER?BD_PHYSICAL:BD_SPECIAL)) return 0;
        return e->last_received*2;
    case BD_EFFECT_METAL_BURST:return half_up(e->last_received);
    default:return 0;
    }
}
static int beat_up(const Battle *b,int s,int strike) {
    int n=0;
    Party *p=side_party(b,s);
    if (!p) return strike?5+bd_species(b->mon[s].species)->atk/10:1;
    for (int i=0;i<party_count(p);i++) {
        const PartyMon *raw=party_peek(p,i);
        if (raw->bytes[PM_STATUS] || !valid_member(raw)) continue;
        if (++n==strike) return 5+bd_species(party_species(raw))->atk/10;
    }
    return n;
}
static int strikes(Battle *b,const BdMove *m) {
    int s=b->acting;
    b->parental=false;
    switch (m->effect) {
    case BD_EFFECT_BEAT_UP:return beat_up(b,s,0);
    case BD_EFFECT_DOUBLE_HIT:case BD_EFFECT_POISON_MULTI_HIT:case BD_EFFECT_DOUBLE_HIT_FLINCH:return 2;
    case BD_EFFECT_TRIPLE_KICK:return 3;
    case BD_EFFECT_MULTI_HIT: {
        if (ability(b,s)==BD_SKILL_LINK) return 5;
        if (has_item(b,s,BAG_LOADED_DICE)) return 4+pick(b,2);
        int r;
        do r=byte_roll(b); while (r>=200);
        return r<70?2:r<140?3:r<170?4:5;
    }
    }
    // PrepareParentalBond runs on each DoublesSpreadPass. Only scripts
    // with critical or constantdamage can restart at a second hit.
    if (ability(b,s)==BD_PARENTAL_BOND && m->id!=BD_STRUGGLE &&
        m->id!=BD_FLING && m->effect!=BD_EFFECT_SELFDESTRUCT &&
        m->effect!=BD_EFFECT_OHKO && m->effect!=BD_EFFECT_ENDEAVOR &&
        m->effect!=BD_EFFECT_FUTURE_SIGHT && m->id!=BD_COUNTER && m->id!=BD_MIRROR_COAT &&
        m->id!=BD_METAL_BURST && m->id!=BD_BIDE && !two_turn(m->effect)) {
        b->parental=true;
        return 2;
    }
    return 1;
}
// One calculation for a real strike and a trainer's prospective strike.
// The preview is read-only, with no scratch copy of the full Battle.
typedef struct {
    uint16_t item,rolled;
    uint8_t actor,target,type,category,factor,hit;
    bool crit,spread,preview;
} Strike;
static int variable_power(const Battle *b,const BdMove *m,const Strike *x) {
    int s=x->actor,d=x->target,id=m->id;
    const BattleMon *a=b->mon+s,*v=b->mon+d;
    const BattleEffects *e=b->effect+s,*f=b->effect+d;
    int w=move_weather(b,s,s),power=m->power;
    switch (m->effect) {
    case BD_EFFECT_RETURN:power=read_record(b,s)->bytes[PM_HAPPINESS]*2/5;break;
    case BD_EFFECT_FRUSTRATION:power=(255-read_record(b,s)->bytes[PM_HAPPINESS])*2/5;break;
    case BD_EFFECT_LEVEL_POWER:power=min_i(90,40+a->level/10*10);break;
    case BD_EFFECT_ERUPTION:power=150*a->hp/a->max_hp;break;
    case BD_EFFECT_WRING_OUT:power=1+120*v->hp/v->max_hp;break;
    case BD_EFFECT_LOW_KICK: {
        int weight=bd_species(v->species)->battle_weight,ab=defense_ability(b,s,d);
        if (ab==BD_HEAVY_METAL) weight*=2;
        if (ab==BD_LIGHT_METAL) weight=max_i(1,weight/2);
        if (has_item(b,d,BAG_FLOAT_STONE)) weight=max_i(1,weight/2);
        // LowKickPowerByWeight advances to the next entry on equality.
        power=weight>4407?120:weight>2202?100:weight>1100?80:weight>550?60:weight>218?40:20;
        break;
    }
    case BD_EFFECT_REVERSAL: {
        // ConstantDamage uses an 8-bit divisor. For 256+ HP the
        // original first shifts both numerator and divisor by two.
        int hp=a->max_hp>=256?12*a->hp/(a->max_hp/4):48*a->hp/a->max_hp;
        power=hp<=1?200:hp<=4?150:hp<=9?100:hp<=16?80:hp<=32?40:20;
        break;
    }
    case BD_EFFECT_GYRO_BALL:power=min_i(150,1+25*stat(b,d,SPE,false)/stat(b,s,SPE,false));break;
    case BD_EFFECT_MAGNITUDE:case BD_EFFECT_PRESENT:case BD_EFFECT_FICKLE_BEAM:
        power=x->rolled;break;
    case BD_EFFECT_TRIPLE_KICK:power*=x->hit;break;
    case BD_EFFECT_FURY_CUTTER:power=40<<min_i(2,e->fury);break;
    case BD_EFFECT_PUNISHMENT:power=min_i(200,60+20*stages(b,d));break;
    case BD_EFFECT_PAYBACK:if (!x->preview && f->acted) power*=2;break;
    case BD_EFFECT_ASSURANCE:if (f->turn_hits) power*=2;break;
    case BD_EFFECT_REVENGE:if (e->turn_hits&DIRECT_HIT) power*=2;break;
    case BD_EFFECT_BRINE:if (2*v->hp<=v->max_hp) power*=2;break;
    case BD_EFFECT_BEAT_UP:power=beat_up(b,s,x->hit);break;
    case BD_EFFECT_SPIT_UP:power=e->stockpile*100;break;
    case BD_EFFECT_HIDDEN_POWER:power=60;break;
    case BD_EFFECT_NATURAL_GIFT:power=gift_power(x->item);break;
    case BD_EFFECT_WEATHER_BALL:if (w) power=100;break;
    case BD_EFFECT_FACADE:if (a->status&(BS_POISON|BS_BURN|BS_PARALYSIS)) power*=2;break;
    case BD_EFFECT_WAKE_UP_SLAP:case BD_EFFECT_SMELLINGSALT:
        if ((v->status&(m->effect==BD_EFFECT_WAKE_UP_SLAP?BS_SLEEP:BS_PARALYSIS)) &&
            (!b->effect[d].substitute || bypass_sub(b,s,m))) power*=2;
        break;
    case BD_EFFECT_TRUMP_CARD: {
        static const uint8_t bp[]={200,80,60,50,40};
        int pp=e->last_slot<FOUR?a->pp[e->last_slot]:4;
        power=bp[min_i(pp,4)];
        break;
    }
    }
    switch (id) {
    case BD_FLING:power=fling_power(x->item);break;
    }
    return max_i(1,power);
}
static bool held_type(int h,int type) {
    static const uint8_t types[]={BD_NORMAL,BD_FIGHTING,BD_FLYING,BD_POISON,BD_GROUND,BD_ROCK,
        BD_BUG,BD_GHOST,BD_FIRE,BD_WATER,BD_GRASS,BD_ELECTRIC,BD_PSYCHIC_TYPE,BD_ICE,BD_DRAGON,
        BD_DARK,BD_STEEL,BD_FAIRY};
    return h>=BAG_HELD_NORMAL_BOOST && h<=BAG_HELD_FAIRY_BOOST &&
           types[h-BAG_HELD_NORMAL_BOOST]==type;
}
static int attack_power(const Battle *b,const BdMove *m,const Strike *x) {
    int a=x->actor,d=x->target,power=variable_power(b,m,x);
    int type=x->type,ab=ability(b,a),w=local_weather(b,a),h=held(b,a);
    int level=b->mon[a].level*2/5+2,n=level*power;
    // MovePowerMultiplier operates on the level-adjusted intermediate.
    // In particular, Knock Off must retain the half point of its 65 BP.
    switch (m->id) {
    case BD_RAGE_FIST:n*=1+min_i(6,b->effect[a].rage_hits);break;
    case BD_ECHOED_VOICE:n*=max_i(1,b->echoed_voice);break;
    case BD_ACROBATICS:if (!b->mon[a].item) n*=2;break;
    case BD_HEX:case BD_INFERNAL_PARADE:if (b->mon[d].status) n*=2;break;
    case BD_VENOSHOCK:case BD_BARB_BARRAGE:if (b->mon[d].status&BS_POISON) n*=2;break;
    case BD_KNOCK_OFF:if (b->mon[d].item && !bound_item(b,d)) n=half_up(n);break;
    case BD_GRAV_APPLE:if (b->gravity) n=half_up(n);break;
    case BD_MISTY_EXPLOSION:if (b->terrain==BT_MISTY && terrain_grounded(b,a)) n=half_up(n);break;
    }
    if ((ab==BD_TECHNICIAN && n<=60*level) ||
        (ab==BD_STRONG_JAW && move_flag(m,BD_MOVE_BITE)) ||
        (ab==BD_MEGA_LAUNCHER && move_flag(m,BD_MOVE_PULSE)) ||
        (ab==BD_SHARPNESS && move_flag(m,BD_MOVE_SLICE))) n=half_up(n);
    // ConversionAbilityPower applies only to these four abilities and
    // checks the original type. Normalize and Galvanize only change type.
    if ((ab==BD_IRON_FIST && move_flag(m,BD_MOVE_PUNCH)) ||
        (ab==BD_RECKLESS && move_flag(m,BD_MOVE_RECKLESS)) ||
        (m->type==BD_NORMAL && m->id!=BD_NATURAL_GIFT && m->id!=BD_WEATHER_BALL &&
         (ab==BD_REFRIGERATE || ab==BD_PIXILATE || ab==BD_DRAGONIZE || ab==BD_AERILATE))) n=n*6/5;
    if ((ab==BD_ANALYTIC && !x->preview && b->effect[d].acted) || (ab==BD_TOUGH_CLAWS && contact(b,a,m)) ||
        (ab==BD_SAND_FORCE && w==BW_SAND && (type==BD_STEEL || type==BD_GROUND || type==BD_ROCK)) ||
        sheer_force(b,a,m)) n=n*13/10;
    if (ab==BD_SUPREME_OVERLORD) n=n*(10+b->effect[a].faint_on_entry)/10;
    if (defense_ability(b,a,d)==BD_DRY_SKIN && type==BD_FIRE) n=n*5/4;
    if ((h==BAG_HELD_MUSCLE_BAND && x->category==BD_PHYSICAL) ||
        (h==BAG_HELD_WISE_GLASSES && x->category==BD_SPECIAL) ||
        (h==BAG_HELD_PUNCHING_GLOVE && move_flag(m,BD_MOVE_PUNCH))) n=n*11/10;
    if (has_item(b,a,BAG_SOUL_DEW) && (type==BD_DRAGON || type==BD_PSYCHIC_TYPE) &&
        (gear_species(b,a)==BD_LATIOS || gear_species(b,a)==BD_LATIAS))
        n=n*6/5;
    if (b->effect[a].helping) n=half_up(n);
    if (b->effect[a].charged && type==BD_ELECTRIC) n*=2;
    if ((b->mud_sport && type==BD_ELECTRIC) || (b->water_sport && type==BD_FIRE)) n/=3;
    return max_i(1,n);
}
static bool pinch_boost(int ab,int type) {
    return (ab==BD_OVERGROW && type==BD_GRASS) || (ab==BD_BLAZE && type==BD_FIRE) ||
           (ab==BD_TORRENT && type==BD_WATER) || (ab==BD_SWARM && type==BD_BUG) ||
           (ab==BD_DRAGOON && type==BD_DRAGON) || (ab==BD_PERSISTANCE && type==BD_NORMAL) ||
           (ab==BD_OVERCHARGED && type==BD_ELECTRIC);
}
// Thick Fat changes wTypeMatchup after Expert Belt, before Tinted Lens,
// Berries, Weakness Policy and the effectiveness message. Immunity and
// the attacker's earlier multipliers still use the raw type matchup.
static int hit_factor(int target,int type,int factor) {
    return factor && target==BD_THICK_FAT && (type==BD_ICE || type==BD_FIRE)?
        max_i(1,factor/2):factor;
}
static int modify_damage(const Battle *b,const BdMove *m,const Strike *x,int n) {
    int s=x->actor,d=x->target,factor=x->factor;
    int ab=ability(b,s),target=defense_ability(b,s,d),type=x->type;
    const BattleMon *a=b->mon+s,*v=b->mon+d;
    // DoWeatherModifiers uses the target's Utility Umbrella for type
    // modifiers, and the user's for the separate SolarBeam effect.
    int w=move_weather(b,s,d);
    int user_weather=move_weather(b,s,s);
    if ((w==BW_SUN && type==BD_FIRE) || (w==BW_RAIN && type==BD_WATER)) n=half_up(n);
    else if ((w==BW_SUN && type==BD_WATER) || (w==BW_RAIN && type==BD_FIRE)) n=max_i(1,n/2);
    else if (m->effect==BD_EFFECT_SOLARBEAM && (user_weather==BW_RAIN || user_weather==BW_HAIL ||
             user_weather==BW_SNOW || user_weather==BW_FOG)) n=max_i(1,n/2);
    if (terrain_grounded(b,s) && b->terrain && type==terrain_type(b->terrain) && b->terrain!=BT_MISTY)
        n=n*13/10;
    if (terrain_grounded(b,d)) {
        if (b->terrain==BT_MISTY && type==BD_DRAGON) n=max_i(1,n/2);
        if (b->terrain==BT_GRASSY && (m->id==BD_EARTHQUAKE || m->id==BD_MAGNITUDE ||
            m->id==BD_BULLDOZE)) n=max_i(1,n/2);
    }
    if (3*a->hp<=a->max_hp && pinch_boost(ab,type)) n=half_up(n);
    if (ab==BD_FLASH_FIRE && type==BD_FIRE && b->effect[s].flash_fire) n=half_up(n);
    if (type==BD_STEEL) {
        if (ab==BD_STEELWORKER || ab==BD_STEELY_SPIRIT) n=half_up(n);
        if (alive(b,partner(s)) && ability(b,partner(s))==BD_STEELY_SPIRIT) n=half_up(n);
    }
    if (ab==BD_RIVALRY && gender(b,s)>=0 && gender(b,d)>=0)
        n+=gender(b,s)==gender(b,d)?n/4:-(n/4);
    if (typed(b,s,type)) n=ab==BD_ADAPTABILITY?n*2:half_up(n);
    // BattleCommand_Stab walks the original type table in order. With
    // a resistance followed by a weakness, each step rounds separately.
    const uint8_t *types=b->effect[d].type;
    if (b->inverse) {
        uint8_t steps[2];
        matchup_steps(b,s,d,m,type,CHART_DAMAGE,steps);
        for (int i=0;i<2;i++) n=max_i(1,n*steps[i]/10);
    } else if (factor==10 && bd_resistance_first(type,types[0],types[1],m->id==BD_FREEZE_DRY))
        n=max_i(1,n/2)*2;
    else n=max_i(1,factor==2?n/4:n*factor/10);
    if (factor>10 && has_item(b,s,BAG_EXPERT_BELT)) n=n*6/5;
    if (has_item(b,s,BAG_LIFE_ORB)) n=scale(n,5324);
    if (held(b,s)==BAG_HELD_METRONOME && b->effect[s].metronome_move==m->id) {
        static const uint16_t ratios[]={4096,4915,5734,6553,7372,8192};
        int streak=x->preview?metronome_next(b->effect+s,m->id):b->effect[s].metronome;
        n=scale(n,ratios[min_i(streak,5)]);
    }
    if (target==BD_THICK_FAT && (type==BD_ICE || type==BD_FIRE)) {
        n=max_i(1,n/2);
        factor=hit_factor(target,type,factor);
    }
    if (factor<10 && ab==BD_TINTED_LENS) n*=2;
    if (factor>10 && (target==BD_SOLID_ROCK || target==BD_FILTER)) n=n*3/4;
    if ((target==BD_AURA_GUARD && contact(b,s,m)) || (target==BD_MULTISCALE && v->hp==v->max_hp))
        n/=2;
    return max_i(1,n);
}
static int calculated_damage(const Battle *b,const BdMove *m,const Strike *x) {
    int s=x->actor,d=x->target;
    int ab=ability(b,s),other=defense_ability(b,s,d);
    bool special=x->category==BD_SPECIAL;
    bool psy=m->id==BD_PSYSHOCK || m->id==BD_PSYSTRIKE;
    int atk=special?SPA:ATK,def=special && !psy?SPD:DEF;
    int source=m->id==BD_FOUL_PLAY?d:s;
    // BeginFoulPlay borrows the target's base Attack and stage. Burn,
    // abilities and held equipment still belong to the user. FacadePower
    // doubles move power without reversing ApplyBrnEffectOnAttack.
    bool neutral=(source==s?other:ab)==BD_UNAWARE;
    const BattleTeam *t=b->team+team(d);
    bool screen=!x->crit && ab!=BD_INFILTRATOR && m->effect!=BD_EFFECT_BRICK_BREAK &&
                (special?t->light_screen:t->reflect);
    int attack=adjusted_stat(b,s,source,atk,x->crit,neutral,ab,false,false);
    int defense=adjusted_stat_from(b,s,d,d,def,x->crit || ab==BD_STALWART,
        ab==BD_UNAWARE || m->id==BD_SACRED_SWORD,other,false,screen && !b->doubles);
    int n=scaled_damage(attack_power(b,m,x),attack,defense);
    // BattleCommand_DamageCalc floors the quotient before TypeBoostItems.
    // Polkadot Bow adds 10 percent, while Pink Bow adds 20.
    if (held_type(held(b,s),x->type))
        n=n*(100+bag_item(b->mon[s].item)->param)/100;
    n=min_i(997,n)+2;
    if (x->crit) {
        n=half_up(n);
        if (ab==BD_SNIPER) n=half_up(n);
    }
    if (x->spread) n=max_i(1,n*75/100);
    if (screen && b->doubles) n=max_i(1,scale(n,2732));
    if (alive(b,partner(d)) && defense_ability(b,s,partner(d))==BD_FRIEND_GUARD)
        n=max_i(1,n-(n+2)/4);
    return n;
}
static int base_damage(const Battle *b,const BdMove *m,const Strike *x) {
    int s=x->actor;
    int n=calculated_damage(b,m,x);
    if (m->id!=BD_STRUGGLE) n=modify_damage(b,m,x,n);
    // BattleCommand_RageDamage adds the STAB-adjusted damage once per
    // hit taken during the chain, before ordinary damage variation.
    if (m->effect==BD_EFFECT_RAGE) n=min_i(65535,n*(1+b->effect[s].rage_count));
    return n;
}
// ModernMinimizeDamage and DoubleDivingDamage run before the roll.
// The Flying and Underground commands double the already varied result.
// They double damage, including its additive constant, not base power.
static int before_variation(const BattleEffects *f,int move,int n) {
    if (f->minimized && (move==BD_STOMP || move==BD_BODY_SLAM || move==BD_DRAGON_RUSH))
        n=min_i(n*2,65535);
    if (f->charging && f->locked_move==BD_DIVE && (move==BD_SURF || move==BD_WHIRLPOOL))
        n=min_i(n*2,65535);
    return n;
}
static int after_variation(const BattleEffects *f,int move,int n) {
    if (!f->charging) return n;
    if ((f->locked_move==BD_DIG && (move==BD_MAGNITUDE || move==BD_EARTHQUAKE)) ||
        ((f->locked_move==BD_FLY || f->locked_move==BD_BOUNCE) && (move==BD_GUST || move==BD_TWISTER)))
        return min_i(n*2,65535);
    return n;
}
// RolloutPower doubles damage after the type and item commands. Even the
// additive two points scale. Sleep Talk neither starts a lock nor boosts it.
static int rollout_damage(const Battle *b,int s,const BdMove *m,int n) {
    if (m->effect!=BD_EFFECT_ROLLOUT || (b->mon[s].status&BS_SLEEP)) return n;
    const BattleEffects *e=b->effect+s;
    return min_i(65535,n<<min_i(5,e->rollout+e->curled));
}
static int varied_damage(int n,int multiplier) {
    return n>1?n*multiplier/255:n;
}
static int damage(Battle *b,const BdMove *m,int factor) {
    int d=b->target;
    if (fixed_damage(m->effect)) return fixed_amount(b,m);
    if (m->effect==BD_EFFECT_MAGNITUDE && !b->move_power) {
        int r=byte_roll(b);
        b->move_power=r<13?10:r<38?30:r<89?50:r<166?70:r<217?90:r<242?110:150;
    }
    Strike x={.actor=b->acting,.target=d,.type=b->attack_type,.category=b->attack_category,
        .item=b->item,.rolled=b->move_power,.hit=b->hit_num,.factor=factor,
        .crit=b->crit,.spread=b->spread};
    if (m->effect==BD_EFFECT_FICKLE_BEAM) x.rolled=m->power*(1+(pick(b,10)<3));
    int n=base_damage(b,m,&x);
    n=resist_berry(b,d,n,hit_factor(defense_ability(b,b->acting,d),x.type,factor),m);
    // Flail and Reversal compute normal offensive stats inside
    // ConstantDamage. Their scripts omit Critical and DamageVariation.
    if (m->effect==BD_EFFECT_REVERSAL) return n;
    n=rollout_damage(b,b->acting,m,n);
    n=before_variation(b->effect+d,m->id,n);
    if (n>1) n=varied_damage(n,217+pick(b,39));
    // BattleCommand_Pursuit doubles the rolled damage, including the
    // additive constant. A replacement has already cleared its ready bit.
    if (m->id==BD_PURSUIT && (b->ready&bit(d)) &&
        (b->choice[d].action==BATTLE_SWITCH || (b->pending_switch&bit(d))))
        n=min_i(65535,n*2);
    if (b->parental && b->hit_num==2) n=max_i(1,n/4);
    return after_variation(b->effect+d,m->id,n);
}

// Immunities, reflection and protection precede the ordinary hit roll.
static bool absorb(Battle *b,int s,int d,int ab) {
    int type=b->attack_type;
    if ((type==BD_WATER && (ab==BD_WATER_ABSORB || ab==BD_DRY_SKIN)) ||
        (type==BD_ELECTRIC && ab==BD_VOLT_ABSORB)) {
        ability_note(b,d,"absorbed the attack!");
        heal(b,d,HEAL_DRAIN,max_i(1,b->mon[d].max_hp/4));
    } else if (type==BD_FIRE && ab==BD_FLASH_FIRE) {
        flash_fire(b,d);
    } else if ((type==BD_ELECTRIC && (ab==BD_LIGHTNINGROD || ab==BD_MOTOR_DRIVE)) ||
               (type==BD_WATER && ab==BD_STORM_DRAIN) || (type==BD_GRASS && ab==BD_SAP_SIPPER)) {
        ability_note(b,d,"absorbed the attack!");
        boost(b,d,ab==BD_MOTOR_DRIVE?SPE:ab==BD_SAP_SIPPER?ATK:SPA,1);
    } else return false;
    (void)s;
    return true;
}
// Reflectable effects from MagicCoatWillReflect.Effects, shared by Magic
// Coat and Magic Bounce. Moves such as Trick and Nightmare are excluded.
static bool reflectable(int effect) {
    switch (effect) {
    case BD_EFFECT_TOXIC_THREAD: case BD_EFFECT_PARTING_SHOT: case BD_EFFECT_TOPSY_TURVY:
    case BD_EFFECT_MIRACLE_EYE: case BD_EFFECT_EMBARGO: case BD_EFFECT_HEAL_BLOCK:
    case BD_EFFECT_GASTRO_ACID: case BD_EFFECT_WORRY_SEED: case BD_EFFECT_CAPTIVATE:
    case BD_EFFECT_TICKLE: case BD_EFFECT_YAWN: case BD_EFFECT_SLEEP:
    case BD_EFFECT_POISON: case BD_EFFECT_TOXIC: case BD_EFFECT_PARALYZE:
    case BD_EFFECT_BURN: case BD_EFFECT_CONFUSE: case BD_EFFECT_LEECH_SEED:
    case BD_EFFECT_ATTRACT: case BD_EFFECT_SWAGGER: case BD_EFFECT_FLATTER:
    case BD_EFFECT_ATTACK_DOWN: case BD_EFFECT_DEFENSE_DOWN: case BD_EFFECT_SPEED_DOWN:
    case BD_EFFECT_SP_ATK_DOWN: case BD_EFFECT_SP_DEF_DOWN: case BD_EFFECT_ACCURACY_DOWN:
    case BD_EFFECT_EVASION_DOWN: case BD_EFFECT_ATTACK_DOWN_2: case BD_EFFECT_DEFENSE_DOWN_2:
    case BD_EFFECT_SPEED_DOWN_2: case BD_EFFECT_SP_ATK_DOWN_2: case BD_EFFECT_SP_DEF_DOWN_2:
    case BD_EFFECT_ACCURACY_DOWN_2: case BD_EFFECT_EVASION_DOWN_2: case BD_EFFECT_DISABLE:
    case BD_EFFECT_ENCORE: case BD_EFFECT_SPITE: case BD_EFFECT_MEAN_LOOK:
    case BD_EFFECT_FORESIGHT: case BD_EFFECT_ENTRY_HAZARD: case BD_EFFECT_TAUNT:
    case BD_EFFECT_TORMENT: case BD_EFFECT_FORCE_SWITCH:
        return true;
    default:return false;
    }
}
static bool blocked(Battle *b,int s,int d,const BdMove *m) {
    if (s==d) return false;
    BattleEffects *def=b->effect+d;
    int ab=defense_ability(b,s,d),id=m->id;
    bool status=m->category==BD_STATUS,enemy=team(s)!=team(d);
    bool direct=m->target!=BD_MOVE_TARGET_FOE_SIDE;
    const BdMove *source=b->called?bd_move(b->choice[s].move):m;
    bool prankster=source && source->category==BD_STATUS && ability(b,s)==BD_PRANKSTER;
    if (direct && enemy && priority(b,s,prankster?source:m)>0 &&
        (defended_by(b,s,d,BD_ARMOR_TAIL) || (terrain_grounded(b,d) && b->terrain==BT_PSYCHIC)))
        return immune(b,d);
    if (direct && enemy && prankster && typed(b,d,BD_DARK)) return immune(b,d);
    unsigned checks=direct_checks(m);
    if (direct && def->protected && !(checks&THROUGH_PROTECT)) {
        if (id==BD_FEINT || id==BD_HYPER_DRILL || id==BD_PHANTOM_FORCE || id==BD_SHADOW_FORCE)
            def->protected=false;
        else if (!status || (def->protection!=BD_KINGS_SHIELD && def->protection!=BD_OBSTRUCT)) {
            note(b,d,"protected itself!");
            if (guarded_contact(b,s,m)) {
                if (def->protection==BD_KINGS_SHIELD) change(b,d,s,ATK,-1,false);
                if (def->protection==BD_OBSTRUCT) change(b,d,s,DEF,-2,false);
                if (def->protection==BD_BANEFUL_BUNKER) inflict(b,d,s,BS_POISON,false);
            }
            return true;
        }
    }
    if (status && (ab==BD_MAGIC_BOUNCE || def->magic_coat) && enemy && reflectable(m->effect)) {
        note(b,d,"reflected the move!");
        int target=defense_ability(b,d,s);
        b->target=s;
        b->acting=d;
        if (direct && (target==BD_GOOD_AS_GOLD ||
            (move_flag(m,BD_MOVE_SOUND) && (target==BD_SOUNDPROOF || target==BD_CACOPHONY)) ||
            (id==BD_TAUNT && target==BD_OBLIVIOUS))) immune(b,s);
        else if (!hit(b,m)) emit(b,BE_MISS,d,0,0);
        else try_status_move(b,d,s,m);
        b->acting=s;
        b->target=d;
        return true;
    }
    if (status && direct && def->substitute && !(checks&THROUGH_SUBSTITUTE) && !bypass_sub(b,s,m) &&
        id!=BD_WHIRLWIND && id!=BD_ROAR && id!=BD_HELPING_HAND) return failed(b,s);
    if ((status && direct && ab==BD_GOOD_AS_GOLD && id!=BD_HELPING_HAND) ||
        (move_flag(m,BD_MOVE_BULLET) && ab==BD_BULLETPROOF) ||
        (move_flag(m,BD_MOVE_SOUND) && (ab==BD_SOUNDPROOF || ab==BD_CACOPHONY)) ||
        (move_flag(m,BD_MOVE_POWDER) && (typed(b,d,BD_GRASS) || ab==BD_OVERCOAT ||
           has_item(b,d,BAG_SAFETY_GOGGLES))) || (!enemy && !status && ab==BD_TELEPATHY))
        return immune(b,d);
    if (direct && (id==BD_THUNDER_WAVE || !status || id==BD_LEECH_SEED || id==BD_SPORE) &&
        absorb(b,s,d,ab)) return true;
    if (!status && b->attack_type==BD_GROUND && !grounded(b,d) &&
        (ab==BD_LEVITATE || has_item(b,d,BAG_AIR_BALLOON) || def->magnet)) return immune(b,d);
    if (m->effect==BD_EFFECT_OHKO && (ab==BD_STURDY || !ohko_accuracy(b,s,d,m) ||
        !type_factor(b,s,d,m,b->attack_type))) return immune(b,d);
    return false;
}
static void miss(Battle *b,int s,const BdMove *m) {
    emit(b,BE_MISS,s,0,0);
    if (m->effect==BD_EFFECT_JUMP_KICK) residual_damage(b,s,b->mon[s].max_hp/2,"kept going and crashed!");
    // Only an ordinary accuracy roll can set RecordBlunderPolicyMiss.
    // Avoiding an attack while underground or airborne is a separate path.
    if (has_item(b,s,BAG_BLUNDER_POLICY) && m->effect!=BD_EFFECT_OHKO &&
        !hidden_miss(b,b->target,m) && (m->category==BD_STATUS ||
        type_factor(b,s,b->target,m,b->attack_type)))
        consume_boost(b,s,SPE,2);
}
static void resolve_target(Battle *b) {
    int s=b->acting;
    const BdMove *m=bd_move(b->move);
    if (!b->target_mask || !alive(b,s)) { b->step=END_MOVE; return; }
    int d=first_in(b->target_mask);
    b->target=d;
    b->target_mask&=~bit(d);
    b->hits=0;
    b->hit_num=0;
    b->damage=0;
    b->crit=false;
    if (!alive(b,d)) return;
    // QueueDelayedAttack records a target position even if its current
    // occupant would resist, avoid or be immune to the eventual attack.
    if (m->effect==BD_EFFECT_FUTURE_SIGHT) {
        int k=future_slot(s);
        if (b->future[k]) { failed(b,s); return; }
        b->move_succeeded=true;
        b->future[k]=3;
        b->future_move[k]=m->id;
        b->future_user[k]=b->index[s];
        b->future_target[k]=d;
        note(b,s,m->id==BD_DOOM_DESIRE?"chose Doom Desire!":"foresaw an attack!");
        return;
    }
    if (m->id==BD_DREAM_EATER && !(b->mon[d].status&BS_SLEEP)) { failed(b,s); return; }
    if (m->id==BD_SUCKER_PUNCH && (b->effect[d].acted || b->effect[d].recharging ||
        b->choice[d].action!=BATTLE_MOVE ||
        !b->choice[d].move || bd_move(b->choice[d].move)->category==BD_STATUS)) {
        failed(b,s); return;
    }
    if (blocked(b,s,d,m)) return;
    if (!hit(b,m)) { miss(b,s,m); return; }
    // AllyPollenPuff still runs checkhit before HealAllyWithPollenPuff.
    if (m->id==BD_POLLEN_PUFF && team(s)==team(d)) {
        if (b->effect[s].heal_block || b->effect[d].heal_block ||
            (b->effect[d].substitute && !bypass_sub(b,s,m)) ||
            !heal(b,d,HEAL_DRAIN,max_i(1,b->mon[d].max_hp/2))) failed(b,s);
        else b->move_succeeded=true;
        return;
    }
    if (m->category==BD_STATUS) {
        if (try_status_move(b,s,d,m)) b->move_succeeded=true;
        return;
    }
    int factor=type_factor(b,s,d,m,b->attack_type);
    if (!factor || (factor<=10 && defense_ability(b,s,d)==BD_WONDER_GUARD && m->id!=BD_STRUGGLE)) {
        immune(b,d); return;
    }
    if (m->effect==BD_EFFECT_BRICK_BREAK) {
        BattleTeam *t=b->team+team(d);
        if (t->light_screen || t->reflect) field_note(b,"The screens shattered!");
        t->light_screen=t->reflect=0;
    }
    if (m->id==BD_SPECTRAL_THIEF) {
        for (int i=0;i<7;i++) if (b->effect[d].stage[i]>0) {
            boost(b,s,i,b->effect[d].stage[i]);
            b->effect[d].stage[i]=0;
        }
    }
    if (m->id==BD_PRESENT) {
        int r=byte_roll(b);
        if (r>=204) {
            if (b->effect[d].heal_block ||
                !heal(b,d,HEAL_DRAIN,max_i(1,b->mon[d].max_hp/4))) failed(b,s);
            else b->move_succeeded=true;
            return;
        }
        b->move_power=r<102?40:r<179?80:120;
    }
    if (m->id==BD_SHELL_SIDE_ARM) {
        int p=stat(b,s,ATK,false)*stat(b,d,SPD,false);
        int sp=stat(b,s,SPA,false)*stat(b,d,DEF,false);
        b->attack_category=(p>sp || (p==sp && pick(b,2)))?BD_PHYSICAL:BD_SPECIAL;
    }
    b->hits=strikes(b,m);
    if (!b->hits) { failed(b,s); return; }
    b->step=HIT;
}
static void record_hit(Battle *b,int s,int d,int damage,const BdMove *m) {
    BattleEffects *f=b->effect+d;
    f->last_received=damage;
    f->last_hit_by=s;
    // Counter and Mirror Coat consult the move record's power/category,
    // and cannot answer another move of the same effect. Metal Burst
    // independently stores the actual damage of the last direct hit.
    f->last_hit_category=previous_move(b->effect+s,true) && m->power && m->effect!=BD_EFFECT_COUNTER &&
        m->effect!=BD_EFFECT_MIRROR_COAT?m->category:0;
    if (f->bide) f->bide_damage=min_i(65535,f->bide_damage+damage);
    f->turn_hits|=b->attack_category;
    if (f->rage_hits<6) f->rage_hits++;
    if (b->crit && team(s)==PLAYER && !guest_lane(b,s) && damage>0 && b->critical_hits[b->index[s]]<255)
        b->critical_hits[b->index[s]]++;
}
// HandleEarlyHitItems preserves contact through a broken Disguise.
// On ordinary hits the ability and reactive berries resolve first.
static void contact_item(Battle *b,int s,int d,const BdMove *m,bool disguise) {
    if (!alive(b,s) || !guarded_contact(b,s,m)) return;
    if (has_item(b,d,BAG_STICKY_BARB) && !b->effect[s].substitute && !b->mon[s].item)
        transfer_item(b,s,d,false,true);
    if (has_item(b,d,BAG_ROCKY_HELMET) && (disguise ||
        (m->effect!=BD_EFFECT_LEECH_HIT && m->effect!=BD_EFFECT_DREAM_EATER)))
        residual_damage(b,s,b->mon[s].max_hp/6,"was hurt by the Rocky Helmet!");
}
static void apply_hit(Battle *b,const BdMove *m,int factor,int n) {
    int s=b->acting,d=b->target,target=defense_ability(b,s,d);
    BattleMon *v=b->mon+d;
    BattleEffects *f=b->effect+d;
    bool delayed=m->effect==BD_EFFECT_FUTURE_SIGHT;
    if (!fixed_damage(m->effect)) factor=hit_factor(target,b->attack_type,factor);
    b->blocked=false;
    if (n>0 && has_item(b,d,BAG_AIR_BALLOON)) {
        f->burst_airborne=!terrain_grounded(b,d);
        // RecordBurstAirBalloon restores after battle without replacing
        // any previous item the holder could still Recycle.
        lose_held(b,d,false);
        item_note(b,d,BAG_AIR_BALLOON,"popped!");
    }
    bool decoy=f->substitute && !bypass_sub(b,s,m);
    if (!decoy && target==BD_DISGUISE && v->species==BD_MIMIKYU && !f->transformed &&
        !guest_lane(b,d) && !b->disguise_broken[team(d)][b->index[d]]) {
        b->blocked=true;
        b->damage=0;
        b->disguise_broken[team(d)][b->index[d]]=1;
        set_form(b,d,BD_MIMIKYU_BUSTED);
        note(b,d,"had its disguise busted!");
        residual_damage(b,d,v->max_hp/8,"lost its disguise!");
        contact_item(b,s,d,m,true);
        return;
    }
    // ApplyDamage clamps against the holder's HP before subtracting
    // Substitute HP. Sturdy checks the raw flag, whereas TryFocusSash
    // lets sound and Infiltrator hits pass through to the holder.
    const char *survived=NULL;
    if (m->id==BD_FALSE_SWIPE) n=min_i(n,v->hp-1);
    if (!delayed && f->endured) {
        if (n>=v->hp) survived="endured the hit!";
    } else if (!f->substitute && n>=v->hp && v->hp==v->max_hp && target==BD_STURDY) {
        survived="held on with Sturdy!";
    } else if (!decoy && n>=v->hp && v->hp==v->max_hp && has_item(b,d,BAG_FOCUS_SASH)) {
        consume(b,d);
        survived="held on with its Focus Sash!";
    } else if (held(b,d)==BAG_HELD_FOCUS_BAND && byte_roll(b)<held_param(b,d) && n>=v->hp) {
        survived="held on with its Focus Band!";
    }
    if (survived) n=v->hp-1;
    if (decoy) {
        b->blocked=true;
        b->damage=min_i(n,f->substitute);
        f->substitute-=b->damage;
        b->total_damage+=b->damage;
        doll_note(b,d,f->substitute?DOLL_HIT:DOLL_BREAK);
        return;
    }
    b->damage=min_i(v->hp,n);
    b->total_damage+=b->damage;
    v->hp-=b->damage;
    if (b->damage) record_hit(b,s,d,b->damage,m);
    if (delayed) {
        queue(b,BE_RESIDUAL,d,0,b->damage,0,m->id==BD_DOOM_DESIRE?
              "was hit by Doom Desire!":"was hit by Future Sight!");
        if (b->crit) field_note(b,"A critical hit!");
    } else {
        emit(b,BE_DAMAGE,d,factor,b->damage);
        if (b->crit) emit(b,BE_CRITICAL,d,0,0);
    }
    if (factor!=10 && (!b->hits || !v->hp) && !fixed_damage(m->effect))
        emit(b,factor>10?BE_EFFECTIVE:BE_RESISTED,d,0,0);
    if (survived) note(b,d,survived);
    if (f->illusion && b->damage) {
        f->illusion=0;
        note(b,d,"had its illusion broken!");
    }
}
// EndUproar wakes sleeping allies and opponents before applying damage.
// On a miss the lock ends immediately. The last successful attack also
// releases it here so a slower battler can Rest on the very same turn.
static void end_uproar(Battle *b,int s,bool landed) {
    if (!landed) { b->effect[s].uproar=0; return; }
    for (int i=0;i<POS;i++) if (alive(b,i) && (b->mon[i].status&BS_SLEEP) &&
        uproar_blocks_sleep(b,defense_ability(b,s,i))) {
        clear_status(b,i);
        emit(b,BE_CURED,i,CURE_SLEEP,0);
    }
    if (b->effect[s].uproar) b->effect[s].uproar--;
}
static void strike(Battle *b) {
    const BdMove *m=bd_move(b->move);
    int s=b->acting,d=b->target;
    b->step=RESOLVE;
    if (!alive(b,s) || !alive(b,d)) return;
    if (b->hit_num && m->id==BD_TRIPLE_KICK && ability(b,s)!=BD_SKILL_LINK &&
        !has_item(b,s,BAG_LOADED_DICE) && !hit(b,m)) return;
    b->hit_num++;
    b->hits--;
    b->crit=m->effect!=BD_EFFECT_REVERSAL && !fixed_damage(m->effect) && critical(b,m);
    int factor=type_factor(b,s,d,m,b->attack_type);
    // Type checks repeat inside the multi-hit loop. Never turn a new
    // immunity between hits into one point of minimum damage.
    if (!factor || (b->hit_num>1 && factor<=10 && defense_ability(b,s,d)==BD_WONDER_GUARD)) {
        immune(b,d);
        return;
    }
    int n=damage(b,m,factor);
    if (!n && fixed_damage(m->effect)) { failed(b,s); return; }
    b->step=AFTER_HIT;
    b->move_succeeded=true;
    if (m->id==BD_UPROAR) end_uproar(b,s,true);
    apply_hit(b,m,factor,n);
}
static void contact_response(Battle *b,int s,int d,const BdMove *m) {
    if (!b->damage || !contact(b,s,m)) return;
    BattleMon *a=b->mon+s,*v=b->mon+d;
    int ab=ability(b,s),def=ability(b,d);
    if (ab==BD_POISON_TOUCH && v->hp && chance(b,30)) apply_status(b,s,d,BS_POISON,false,true);
    if (has_item(b,s,BAG_PROTECTIVE_PADS)) return;
    switch (def) {
    case BD_POISON_POINT:case BD_STATIC:case BD_FLAME_BODY:case BD_EFFECT_SPORE:
        // TryActivateEffectSpore rolls before it tests the holder's HP.
        if (chance(b,30) && v->hp && a->hp && !a->status) {
            int status=def==BD_POISON_POINT?BS_POISON:def==BD_STATIC?BS_PARALYSIS:BS_BURN;
            if (def==BD_EFFECT_SPORE) {
                if (typed(b,s,BD_GRASS) || weather_proof(b,s)) break;
                int roll=byte_roll(b);
                status=roll<85?BS_SLEEP:roll<169?BS_POISON:BS_PARALYSIS;
            }
            inflict(b,d,s,status,false);
        }
        break;
    case BD_CUTE_CHARM:if (v->hp && chance(b,30)) attract(b,d,s,false);break;
    case BD_ROUGH_SKIN:
        // TryActivateRoughSkin uses GetSixteenthMaxHP on a surviving
        // holder. Iron Barbs snapshots before damage, including a KO.
        if (v->hp) residual_damage(b,s,a->max_hp/16,"was hurt by Rough Skin!");
        break;
    case BD_IRON_BARBS:
        residual_damage(b,s,a->max_hp/8,"was hurt by Iron Barbs!");
        break;
    case BD_GOOEY:case BD_TANGLING_HAIR:change(b,d,s,SPE,-1,false);break;
    case BD_PERISH_BODY:
        if (a->hp && !b->effect[s].perish) {
            b->effect[s].perish=4;
            if (!b->effect[d].perish) b->effect[d].perish=4;
            field_note(b,"A perish count has started!");
        }
        break;
    case BD_AFTERMATH:
        if (!v->hp && !damp_blocks(b,s)) residual_damage(b,s,a->max_hp/4,"was hurt by Aftermath!");
        break;
    case BD_PICKPOCKET:
        if (v->hp && !b->effect[s].substitute && !sheer_force(b,s,m))
            b->effect[d].pickpocket=true;
        break;
    }
}
static void ko_reactions(Battle *b,int s,int d) {
    BattleEffects *f=b->effect+d;
    // BattleCommand_CheckFaint also runs on a projected doubles ally.
    if (f->destiny) {
        b->mon[s].hp=0;
        note(b,s,"was taken down by Destiny Bond!");
    }
    if (f->grudge && b->effect[s].last_slot<FOUR) {
        b->mon[s].pp[b->effect[s].last_slot]=0;
        note(b,s,"lost all PP for that move!");
    }
    if (!alive(b,s)) return;
    int ab=ability(b,s);
    if (ab==BD_MOXIE) boost(b,s,ATK,1);
    if (ab==BD_BATTLE_BOND && !b->team[team(s)].bond_used &&
        stat_group(b,s,bit(ATK)|bit(SPA)|bit(SPE),1)) b->team[team(s)].bond_used=true;
}
static void held_flinch(Battle *b,int s,int d,const BdMove *m) {
    if (held(b,s)!=BAG_HELD_FLINCH || !alive(b,d) || b->effect[d].acted ||
        sheer_force(b,s,m) || has_item(b,d,BAG_COVERT_CLOAK) ||
        defense_ability(b,s,d)==BD_SHIELD_DUST || defense_ability(b,s,d)==BD_INNER_FOCUS)
        return;
    switch (m->effect) {
    case BD_EFFECT_FLINCH_HIT:case BD_EFFECT_SKY_ATTACK:case BD_EFFECT_SNORE:
    case BD_EFFECT_FAKE_OUT:case BD_EFFECT_TWISTER:case BD_EFFECT_STOMP:
    case BD_EFFECT_DOUBLE_HIT_FLINCH:return;
    }
    if (chance(b,ability(b,s)==BD_SERENE_GRACE?20:10)) flinch(b,s,d);
}
static void build_rage(Battle *b,int d) {
    BattleEffects *e=b->effect+d;
    if (!alive(b,d) || !e->rage || e->rage_count==255) return;
    e->rage_count++;
    note(b,d,"is building rage!");
}
static void hit_response(Battle *b,int s,int d,const BdMove *m) {
    BattleMon *v=b->mon+d;
    BattleEffects *f=b->effect+d;
    int type=b->attack_type,def=defense_ability(b,s,d);
    int factor=type_factor(b,s,d,m,type);
    if (!fixed_damage(m->effect)) factor=hit_factor(defense_ability(b,s,d),type,factor);
    bool delayed=m->effect==BD_EFFECT_FUTURE_SIGHT;
    bool source_active=!delayed || b->index[s]==b->future_user[future_slot(s)];
    if (!delayed) {
        // CaptureBerserkHit and QueueBerserkReaction snapshot a crossing.
        // Check the living holder again after all hits and reactive items.
        if (def==BD_BERSERK && v->hp && v->hp<=v->max_hp/2 &&
            v->hp+b->damage>v->max_hp/2 && !sheer_force(b,s,m)) f->berserk=true;
        int h=held(b,d);
        if ((h==BAG_HELD_RED_CARD || h==BAG_HELD_EJECT_BUTTON) && !sheer_force(b,s,m))
            f->hit_switch=true;
        held_flinch(b,s,d,m);
        if (!v->hp && ability(b,d)==BD_INNARDS_OUT)
            residual_damage(b,s,b->damage,"was hurt by Innards Out!");
    } else {
        // HeldSwitchDelayedSourceActive never ejects the defender. A
        // Red Card or retaliating Berry cannot hit a replacement user.
        if (source_active && held(b,d)==BAG_HELD_RED_CARD) f->hit_switch=true;
    }
    if (v->hp) {
        if ((v->status&BS_FREEZE) && (type==BD_FIRE || m->id==BD_SCALD)) {
            clear_status(b,d); emit(b,BE_CURED,d,CURE_FREEZE,0);
        }
        build_rage(b,d);
        if (def==BD_ANGER_POINT && b->crit) boost(b,d,ATK,12);
        if (def==BD_CRYSTAL_MEMORY && factor>10) boost(b,d,SPD,2);
        if (def==BD_JUSTIFIED && type==BD_DARK) boost(b,d,ATK,1);
        if (def==BD_WATER_COMPACTION && type==BD_WATER) boost(b,d,DEF,2);
        if (def==BD_WEAK_ARMOR && b->attack_category==BD_PHYSICAL) {
            boost(b,d,DEF,-1); boost(b,d,SPE,2);
        }
        if (def==BD_WIND_POWER && move_flag(m,BD_MOVE_WIND) && !f->charged) {
            f->charged=true;
            ability_note(b,d,"charged its next Electric move!");
        }
        // TriggerHitStatAbility precedes reactive items. In particular,
        // Weak Armor can make room for Kee Berry at +6 Defense.
        hit_items(b,d,factor,fixed_damage(m->effect));
        if (def==BD_COLOR_CHANGE && !typed(b,d,type) && m->id!=BD_STRUGGLE) {
            types(b,d,type,type);
            ability_note(b,d,"changed its type!");
        }
        if (b->choice[d].move==BD_BEAK_BLAST && !f->acted && guarded_contact(b,s,m))
            inflict(b,d,s,BS_BURN,false);
        if (def==BD_RATTLED && (type==BD_BUG || type==BD_DARK || type==BD_GHOST)) boost(b,d,SPE,1);
    }
    // Delayed hits cannot invoke Moxie, Grudge or Destiny Bond.
    if (delayed) {
        if (source_active) retaliation_berry(b,s,d,m);
        return;
    }
    contact_response(b,s,d,m);
    retaliation_berry(b,s,d,m);
    if (def==BD_CURSED_BODY && v->hp && chance(b,30) && !b->effect[s].disable &&
        m->id!=BD_STRUGGLE && b->effect[s].last_slot<FOUR) {
        b->effect[s].disable=4;
        b->effect[s].disabled_move=m->id;
        note(b,s,"had its move disabled!");
    }
    contact_item(b,s,d,m,false);
    if (!v->hp) ko_reactions(b,s,d);
}

static void drain(Battle *b,int s,int d,int amount) {
    amount=max_i(1,amount);
    if (has_item(b,s,BAG_BIG_ROOT)) amount=scale(amount,5324);
    if (ability(b,d)==BD_LIQUID_OOZE) residual_damage(b,s,amount,"sucked up liquid ooze!");
    else if (!b->effect[s].heal_block) heal(b,s,HEAL_DRAIN,amount);
}
static void secondary_roll(Battle *b,int s,int d,const BdMove *m) {
    int ef=m->effect,id=m->id;
    if (sheer_force(b,s,m) || !alive(b,s)) return;
    bool prevented=!alive(b,d) || defense_ability(b,s,d)==BD_SHIELD_DUST ||
                   has_item(b,d,BAG_COVERT_CLOAK);
    int rate=m->chance*(ability(b,s)==BD_SERENE_GRACE?2:1);
    if (ef==BD_EFFECT_ELEMENTAL_FANG && !prevented && chance(b,rate)) flinch(b,s,d);
    if (!rate || !chance(b,rate)) return;
    switch (ef) {
    case BD_EFFECT_ATTACK_UP_HIT:boost(b,s,ATK,1);return;
    case BD_EFFECT_DEFENSE_UP_HIT:boost(b,s,DEF,1);return;
    case BD_EFFECT_SP_ATK_UP_HIT:boost(b,s,id==BD_FLAME_CHARGE?SPE:SPA,1);return;
    case BD_EFFECT_ALL_UP_HIT:stat_group(b,s,31,1);return;
    case BD_EFFECT_SELF_SPEED_DOWN_HIT:boost(b,s,SPE,-1);return;
    }
    if (prevented) return;
    if (ef>=BD_EFFECT_ATTACK_DOWN_HIT && ef<=BD_EFFECT_EVASION_DOWN_HIT) {
        if (id==BD_SYRUP_BOMB) b->effect[d].syrup=3;
        else change(b,s,d,ef-BD_EFFECT_ATTACK_DOWN_HIT,-1,false);
        return;
    }
    switch (ef) {
    case BD_EFFECT_POISON_HIT:case BD_EFFECT_POISON_MULTI_HIT:inflict(b,s,d,BS_POISON,false);break;
    case BD_EFFECT_TOXIC_HIT:inflict(b,s,d,BS_POISON|BS_TOXIC,false);break;
    case BD_EFFECT_FLARE_BLITZ:case BD_EFFECT_SACRED_FIRE:case BD_EFFECT_BURN_HIT:
    case BD_EFFECT_FLAME_WHEEL:inflict(b,s,d,BS_BURN,false);break;
    case BD_EFFECT_BLIZZARD:case BD_EFFECT_FREEZE_HIT:inflict(b,s,d,BS_FREEZE,false);break;
    case BD_EFFECT_FLY:case BD_EFFECT_THUNDER:case BD_EFFECT_VOLT_TACKLE:
    case BD_EFFECT_PARALYZE_HIT:inflict(b,s,d,BS_PARALYSIS,false);break;
    case BD_EFFECT_CONFUSE_HIT:confuse(b,s,d,false);break;
    case BD_EFFECT_ELEMENTAL_FANG:
        inflict(b,s,d,id==BD_FIRE_FANG?BS_BURN:id==BD_ICE_FANG?BS_FREEZE:BS_PARALYSIS,false);
        break;
    case BD_EFFECT_DIRE_CLAW:case BD_EFFECT_TRI_ATTACK: {
        int status;
        if (id==BD_SECRET_POWER) { secret_power(b,s,d); break; }
        else {
            static const uint8_t tri[]={BS_BURN,BS_PARALYSIS,BS_FREEZE};
            static const uint8_t claw[]={BS_POISON,BS_PARALYSIS,BS_SLEEP};
            status=(id==BD_DIRE_CLAW?claw:tri)[pick(b,3)];
        }
        inflict(b,s,d,status,false);
        break;
    }
    case BD_EFFECT_TWISTER:case BD_EFFECT_FLINCH_HIT:case BD_EFFECT_FAKE_OUT:
    case BD_EFFECT_DOUBLE_HIT_FLINCH:case BD_EFFECT_STOMP:case BD_EFFECT_SKY_ATTACK:
    case BD_EFFECT_SNORE:flinch(b,s,d);break;
    case BD_EFFECT_SP_DEF_DOWN_2_HIT:change(b,s,d,SPD,-2,false);break;
    case BD_EFFECT_EERIE_SPELL: {
        int slot=previous_slot(b,d,false);
        if (slot<FOUR) {
            b->mon[d].pp[slot]=max_i(0,b->mon[d].pp[slot]-3);
            note(b,d,"lost PP!");
        }
        break;
    }
    }
}
static void secondary(Battle *b) {
    int s=b->acting,d=b->target;
    const BdMove *m=bd_move(b->move);
    BattleEffects *f=b->effect+d;
    b->step=ITEMS;
    // DoStoneAxe and BattleCommand_ClearHazards follow a successful
    // strike, including one absorbed by a Substitute or Disguise.
    if (m->effect==BD_EFFECT_STONE_AXE) {
        if (!sheer_force(b,s,m)) place_hazard(b,team(d),m->id);
        return;
    }
    if (m->effect==BD_EFFECT_RAPID_SPIN) {
        if (alive(b,s) && !sheer_force(b,s,m)) {
            BattleEffects *e=b->effect+s;
            e->seeded=false;
            clear_binding(e);
            clear_hazards(&b->team[team(s)]);
            boost(b,s,SPE,1);
        }
        return;
    }
    if (b->blocked || !alive(b,s) || !b->damage) return;
    switch (m->effect) {
    case BD_EFFECT_LEECH_HIT:case BD_EFFECT_DREAM_EATER:
        drain(b,s,d,m->id==BD_DRAINING_KISS?3*b->damage/4:b->damage/2);
        // SapHealth always resolves a deferred contact Helmet after
        // drain, even if Heal Block stopped the healing.
        if (guarded_contact(b,s,m) && has_item(b,d,BAG_ROCKY_HELMET))
            residual_damage(b,s,b->mon[s].max_hp/6,"was hurt by the Rocky Helmet!");
        break;
    case BD_EFFECT_THIEF:
        // BattleCommand_Thief permits theft only from an opposing party
        // slot in solo play. Covet uses the same effectchance check.
        // Pickpocket calls DoThief separately and can still steal back.
        if (team(d)==WILD && defense_ability(b,s,d)!=BD_SHIELD_DUST &&
            !has_item(b,d,BAG_COVERT_CLOAK)) take_item(b,s,d,false);
        break;
    case BD_EFFECT_KNOCK_OFF:
        if (b->mon[d].item && !bound_item(b,d) && !sticky_hold(b,s,d)) {
            item_note(b,d,b->mon[d].item,"was knocked off!");
            // Temporarily suspend it, including Berries. It cannot be
            // recycled, consumed, or replaced until the battle ends.
            b->knocked_off[team(d)][b->index[d]]=b->mon[d].item;
            set_held(b,d,0);
        }
        break;
    case BD_EFFECT_EAT_BERRY:
        if (berry(b->mon[d].item) && !sticky_hold(b,s,d)) {
            int id=b->mon[d].item;
            set_held(b,d,0);
            item_note(b,s,id,"was eaten!");
            if (!b->effect[s].embargo) berry_effect(b,s,id,true);
        }
        break;
    case BD_EFFECT_DRAGON_TAIL:if (alive(b,d)) force_out(b,s,d);break;
    case BD_EFFECT_CLEAR_SMOG:memset(f->stage,0,sizeof(f->stage));break;
    case BD_EFFECT_SMELLINGSALT:if (b->mon[d].status&BS_PARALYSIS) clear_status(b,d);break;
    case BD_EFFECT_WAKE_UP_SLAP:if (b->mon[d].status&BS_SLEEP) clear_status(b,d);break;
    case BD_EFFECT_TRAP_TARGET:
        if (alive(b,d) && !f->binding) {
            f->binding=has_item(b,s,BAG_GRIP_CLAW)?7:4+pick(b,2);
            f->binding_move=m->id;
            f->binder=s;
            // GetTrappingDuration snapshots the band on the target.
            f->binding_band=has_item(b,s,BAG_BINDING_BAND);
            note(b,d,"was trapped!");
        }
        break;
    case BD_EFFECT_TRAP_HIT:
        if (alive(b,d) && !typed(b,d,BD_GHOST) && !f->trapped) {
            f->trapped=f->anchor=true;
            f->trapper=s;
            note(b,d,"can no longer escape!");
        }
        break;
    }
    if (m->id==BD_FLING && alive(b,d)) fling_effect(b,s,d);
    if (b->step!=DONE) secondary_roll(b,s,d,m);
}
static void end_move(Battle *b) {
    int s=b->acting,n=b->total_damage;
    const BdMove *m=bd_move(b->move);
    BattleMon *a=b->mon+s;
    BattleEffects *e=b->effect+s;
    b->step=END_ACTION;
    if (m->effect==BD_EFFECT_SELFDESTRUCT) a->hp=0;
    // SpitUpFailText consumes the stored energy even when no damage lands.
    if (m->effect==BD_EFFECT_SPIT_UP) consume_stockpile(b,s);
    if (b->attack_type==BD_ELECTRIC && m->id!=BD_CHARGE) e->charged=false;
    for (int d=0;d<POS;d++) if (b->effect[d].berserk) {
        b->effect[d].berserk=false;
        if (alive(b,d) && ability(b,d)==BD_BERSERK && b->mon[d].hp<=b->mon[d].max_hp/2)
            boost(b,d,SPA,1);
    }
    if (!a->hp) return;
    // CheckThroatSpray also runs after successful sound status moves and
    // before a Parting Shot pivot. The opposing side must still be in play.
    if (has_item(b,s,BAG_THROAT_SPRAY) && move_flag(m,BD_MOVE_SOUND) &&
        (n || (m->category==BD_STATUS && b->move_succeeded)) && battle_remaining(b,!team(s)))
        consume_boost(b,s,SPA,1);
    if (!n) {
        if (m->id==BD_UPROAR && !b->move_succeeded) end_uproar(b,s,false);
        e->rollout=0; e->fury=0;
        if (m->effect==BD_EFFECT_RAMPAGE) e->rampage=0;
        if (m->effect==BD_EFFECT_RECOIL_HIT && m->id==BD_STRUGGLE)
            hurt(b,s,HURT_RECOIL,max_i(1,a->max_hp/4));
        eat(b,s);
        return;
    }
    switch (m->effect) {
    case BD_EFFECT_RECOIL_HIT:case BD_EFFECT_FLARE_BLITZ:case BD_EFFECT_VOLT_TACKLE: {
        int id=m->id;
        if (id==BD_STRUGGLE) hurt(b,s,HURT_RECOIL,a->max_hp/4);
        else if (ability(b,s)!=BD_MAGIC_GUARD && ability(b,s)!=BD_ROCK_HEAD) {
            int amount=id==BD_CHLOROBLAST?(a->max_hp+1)/2:id==BD_HEAD_SMASH?n/2:
                (id==BD_TAKE_DOWN || id==BD_SUBMISSION || id==BD_WILD_CHARGE)?n/4:n/3;
            hurt(b,s,HURT_RECOIL,amount);
        }
        break;
    }
    case BD_EFFECT_HYPER_BEAM:e->recharging=true;break;
    case BD_EFFECT_SELF_SPATK_DN_2_HIT:boost(b,s,SPA,-2);break;
    case BD_EFFECT_SUPERPOWER:stat_group(b,s,bit(ATK)|bit(DEF),-1);break;
    case BD_EFFECT_CLOSE_COMBAT:stat_group(b,s,bit(DEF)|bit(SPD),-1);break;
    case BD_EFFECT_VEE_CREATE:stat_group(b,s,bit(DEF)|bit(SPD)|bit(SPE),-1);break;
    case BD_EFFECT_MAKE_IT_RAIN:boost(b,s,SPA,-1);break;
    case BD_EFFECT_FURY_CUTTER:e->fury=min_i(2,e->fury+1);break;
    case BD_EFFECT_ROLLOUT:if (!(a->status&BS_SLEEP)) e->rollout=(e->rollout+1)%5;break;
    case BD_EFFECT_RAGE:e->rage=true;break;
    case BD_EFFECT_RAMPAGE:if (e->rampage && !--e->rampage) confuse(b,s,s,false);break;
    }
    if (m->id==BD_PAY_DAY || m->id==BD_MAKE_IT_RAIN) {
        // Both sides contribute to the pot. Pay Day uses two times the
        // user's level in IslandWalker, Make It Rain uses five times.
        b->money=min_i(0xffffff,b->money+a->level*(m->id==BD_PAY_DAY?2:5));
        field_note(b,"Coins scattered everywhere!");
    }
    if (finish_red_card(b,s)) return;
    if (has_item(b,s,BAG_LIFE_ORB) && !sheer_force(b,s,m))
        residual_damage(b,s,a->max_hp/10,"lost some HP!");
    if (has_item(b,s,BAG_SHELL_BELL) && !e->heal_block && !sheer_force(b,s,m))
        heal(b,s,HEAL_DRAIN,max_i(1,n/8));
    eat(b,s);
    if (m->effect==BD_EFFECT_SWITCH_HIT && !finish_eject_items(b) &&
        !b->pending_switch && !b->forced && alive(b,s) && battle_remaining(b,team(s)==PLAYER))
        pivot(b,s);
}
