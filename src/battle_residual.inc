// engine/battle/turn_boundary.asm snapshots speed once. Visit every
// active slot in each phase before advancing to the next effect. A KO
// suspends this cursor while the party is credited and can learn moves.
enum {
    RT_WEATHER, RT_DELAYED, RT_WISH, RT_EARLY, RT_RING, RT_ROOTS, RT_SEED,
    RT_POISON, RT_BURN, RT_NIGHTMARE, RT_CURSE, RT_WRAP, RT_TAUNT, RT_ENCORE,
    RT_DISABLE, RT_MAGNET, RT_HEAL_BLOCK, RT_EMBARGO, RT_TIMERS, RT_YAWN,
    RT_PERISH, RT_FIELD, RT_LATE, RT_COUNT
};
static void weather_turn(Battle *b,int s) {
    int w=local_weather(b,s),a=ability(b,s),hp=b->mon[s].max_hp;
    const BattleEffects *e=b->effect+s;
    bool hidden=e->charging && (e->locked_move==BD_DIG || e->locked_move==BD_DIVE);
    if (w==BW_SAND && !hidden && !typed(b,s,BD_ROCK) && !typed(b,s,BD_STEEL) && !typed(b,s,BD_GROUND) &&
        a!=BD_SAND_VEIL && a!=BD_SAND_RUSH && a!=BD_SAND_FORCE && !weather_proof(b,s))
        residual_damage(b,s,hp/16,"was buffeted by the sandstorm!");
    if (w==BW_HAIL && !hidden && !typed(b,s,BD_ICE) && a!=BD_SNOW_CLOAK && a!=BD_ICE_BODY &&
        !weather_proof(b,s))
        residual_damage(b,s,hp/16,"was pelted by hail!");
    if (w==BW_SUN && (a==BD_DRY_SKIN || a==BD_SOLAR_POWER))
        residual_damage(b,s,hp/8,"was hurt by the sunlight!");
    if (b->effect[s].heal_block) return;
    if (w==BW_RAIN && (a==BD_DRY_SKIN || a==BD_RAIN_DISH))
        heal(b,s,HEAL_DRAIN,max_i(1,hp/(a==BD_DRY_SKIN?8:16)));
    if ((w==BW_HAIL || w==BW_SNOW) && a==BD_ICE_BODY)
        heal(b,s,HEAL_DRAIN,max_i(1,hp/16));
}
static bool tick(uint8_t *n) { return *n && !--*n; }
static void expire(Battle *b,int s,uint8_t *n,const char *message) {
    if (tick(n)) note(b,s,message);
}
static void expire_field(Battle *b,uint8_t *n,const char *message) {
    if (tick(n)) field_note(b,message);
}
static void field_turn(Battle *b) {
    for (int s=0;s<POS;s++) b->effect[s].roost=false;
    for (int t=0;t<2;t++) {
        BattleTeam *side=b->team+t;
        expire_field(b,&side->reflect,t?"The enemy's Reflect faded.":"Your Reflect faded.");
        expire_field(b,&side->light_screen,t?"The enemy Light Screen faded.":"Your Light Screen faded.");
        expire_field(b,&side->safeguard,t?"The enemy Safeguard faded.":"Your Safeguard faded.");
        expire_field(b,&side->mist,t?"The enemy's mist faded.":"Your mist faded.");
        expire_field(b,&side->tailwind,t?"The enemy's Tailwind petered out!":"Your Tailwind petered out!");
        expire_field(b,&side->lucky_chant,"The Lucky Chant wore off!");
    }
    if (!b->used_echo) b->echoed_voice=0;
    b->used_echo=false;
    expire_field(b,&b->trick_room,"The dimensions returned!");
    expire_field(b,&b->gravity,"Gravity returned to normal!");
    expire_field(b,&b->mud_sport,"Mud Sport wore off!");
    expire_field(b,&b->water_sport,"Water Sport wore off!");
    if (b->terrain_turns!=255 && tick(&b->terrain_turns)) start_terrain(b,PLAYER,BT_NONE);
}
static void early_turn(Battle *b,int s) {
    BattleMon *m=b->mon+s;
    int a=ability(b,s);
    bool healable=!b->effect[s].heal_block;
    int amount=max_i(1,m->max_hp/16);
    if (healable && b->terrain==BT_GRASSY && terrain_grounded(b,s)) heal(b,s,HEAL_DRAIN,amount);
    if (m->status && a==BD_SHED_SKIN && byte_roll(b)<85) {
        clear_status(b,s);
        ability_note(b,s,"cured its status!");
    }
    if (a==BD_HYDRATION && local_weather(b,s)==BW_RAIN) curious_medicine(b,s);
    if (has_item(b,s,BAG_BLACK_SLUDGE)) {
        if (!typed(b,s,BD_POISON)) residual_damage(b,s,m->max_hp/8,"was hurt by Black Sludge!");
        else if (healable) heal(b,s,HEAL_DRAIN,amount);
    } else if (has_item(b,s,BAG_LEFTOVERS) && healable) heal(b,s,HEAL_DRAIN,amount);
}
static void moody(Battle *b,int s) {
    int stats[5],n=0,up=-1;
    for (int j=0;j<5;j++) if (b->effect[s].stage[j]<6) stats[n++]=j;
    if (n) {
        up=stats[pick(b,n)];
        boost(b,s,up,2);
    }
    n=0;
    for (int j=0;j<5;j++) if (j!=up && b->effect[s].stage[j]>-6) stats[n++]=j;
    if (n) boost(b,s,stats[pick(b,n)],-1);
}
static void late_turn(Battle *b,int s) {
    BattleEffects *e=b->effect+s;
    int a=ability(b,s);
    // HandleSpeedBoost also handles Plus and Minus in singles, or
    // PartnerHealer in doubles after major-status damage has resolved.
    if (a==BD_SPEED_BOOST) boost(b,s,SPE,1);
    if (!b->doubles && (a==BD_PLUS || a==BD_MINUS)) boost(b,s,a==BD_PLUS?SPA:SPD,1);
    int other=partner(s);
    if (a==BD_HEALER && alive(b,other) && b->mon[other].status && chance(b,30)) {
        clear_status(b,other);
        ability_note(b,s,"healed its partner!");
    }
    if (a==BD_MOODY) moody(b,s);
    if (a==BD_HARVEST && !b->mon[s].item && !suspended(b,s) &&
        gift_power(b->lost_item[team(s)][b->index[s]]) &&
        (local_weather(b,s)==BW_SUN || byte_roll(b)<128)) recycle(b,s);
    if (tick(&e->cud) && a==BD_CUD_CHEW && e->consumed_item) {
        ability_note(b,s,"chewed its Berry again!");
        if (!e->embargo) berry_effect(b,s,e->consumed_item,true);
        e->consumed_item=0;
    }
    if (has_item(b,s,BAG_FLAME_ORB)) inflict(b,s,s,BS_BURN,false);
    if (has_item(b,s,BAG_TOXIC_ORB)) inflict(b,s,s,BS_POISON|BS_TOXIC,false);
    if (has_item(b,s,BAG_STICKY_BARB))
        residual_damage(b,s,b->mon[s].max_hp/8,"was hurt by its Sticky Barb!");
    if (e->acted && e->turns<255) e->turns++;
    e->helping=false;
}
static void delayed_attack(Battle *b,int s) {
    int k=future_slot(s),d=b->future_target[k];
    if (!tick(&b->future[k]) || !alive(b,d) || d==s) return;
    const BdMove *m=bd_move(b->future_move[k]);
    int current=b->index[s];
    bool active=b->future_user[k]==current;
    BattleMon replacement;
    BattleEffects effects;
    if (!active) {
        // CheckDelayedAttack temporarily borrows the original party
        // member's offense with neutral stages, even after a switch.
        const PartyMon *raw=party_peek(side_party(b,s),b->future_user[k]);
        if (!raw) return;
        replacement=b->mon[s];
        effects=b->effect[s];
        b->index[s]=b->future_user[k]; // personality and critical-hit credit
        party_read(raw,b->mon+s);
        const BdSpecies *sp=bd_species(b->mon[s].species);
        b->effect[s]=(BattleEffects){.type={sp->type[0],sp->type[1]}};
    }
    b->target=d;
    b->move=m->id;
    b->item=b->move_power=b->damage=b->total_damage=b->hits=0;
    b->spread=b->parental=b->blocked=false;
    b->attack_category=m->category;
    b->attack_type=move_type(b,s,m);
    b->hit_num=1;
    b->crit=critical(b,m);
    int factor=type_factor(b,s,d,m,b->attack_type),def=defense_ability(b,s,d);
    // Delayed attacks bypass Protect and Endure. Sturdy, Substitute,
    // Focus Sash and type resistance still use the current target.
    if (!factor || (factor<=10 && def==BD_WONDER_GUARD) ||
        (team(s)==team(d) && def==BD_TELEPATHY)) immune(b,d);
    else if (!hit(b,m)) failed(b,d);
    else apply_hit(b,m,factor,damage(b,m,factor));
    if (!active) {
        b->index[s]=current;
        b->mon[s]=replacement;
        b->effect[s]=effects;
    }
    if (b->damage && !b->blocked) hit_response(b,s,d,m);
    b->effect[d].burst_airborne=false;
    if (active && b->damage && !finish_red_card(b,s) && has_item(b,s,BAG_LIFE_ORB))
        residual_damage(b,s,b->mon[s].max_hp/10,"lost some HP!");
    if (b->step==DONE) return;
    if (alive(b,d)) eat(b,d);
    b->move=0;
}
static void residual_phase(Battle *b,int s,int phase) {
    BattleMon *m=b->mon+s;
    BattleEffects *e=b->effect+s;
    int hp=m->max_hp,a=ability(b,s);
    switch (phase) {
    case RT_WEATHER:weather_turn(b,s);break;
    case RT_DELAYED:delayed_attack(b,s);break;
    case RT_WISH:
        if (tick(&b->wish[s]) && !e->heal_block) heal(b,s,HEAL_DRAIN,b->wish_hp[s]);
        break;
    case RT_EARLY:early_turn(b,s);break;
    case RT_RING: case RT_ROOTS:
        if ((phase==RT_RING?e->aqua_ring:e->ingrain) && !e->heal_block) {
            int n=max_i(1,hp/16);
            heal(b,s,HEAL_DRAIN,has_item(b,s,BAG_BIG_ROOT)?scale(n,5324):n);
        }
        break;
    case RT_SEED:
        if (e->seeded && a!=BD_MAGIC_GUARD) {
            int n=min_i(m->hp,max_i(1,hp/8));
            hurt(b,s,HURT_SEED,n);
            if (alive(b,e->seeder)) drain(b,e->seeder,s,n);
        }
        break;
    case RT_POISON:
        if (m->status&BS_POISON) {
            // AdvanceProtectedToxicCounter runs under both Magic Guard
            // and Poison Heal, even when no HP can change this turn.
            if ((m->status&BS_TOXIC) && e->toxic_turn<15) e->toxic_turn++;
            if (a==BD_MAGIC_GUARD) break;
            if (a==BD_POISON_HEAL) {
                if (!e->heal_block) heal(b,s,HEAL_DRAIN,max_i(1,hp/8));
            } else if (m->status&BS_TOXIC) hurt(b,s,HURT_TOXIC,max_i(1,hp/16)*e->toxic_turn);
            else hurt(b,s,HURT_POISON,hp/8);
        }
        break;
    case RT_BURN:
        if ((m->status&BS_BURN) && a!=BD_MAGIC_GUARD) hurt(b,s,HURT_BURN,hp/16);
        break;
    case RT_NIGHTMARE:
        if (e->nightmare && (m->status&BS_SLEEP)) residual_damage(b,s,hp/4,"had a nightmare!");
        break;
    case RT_CURSE:
        if (e->cursed) residual_damage(b,s,hp/4,"was hurt by the curse!");
        break;
    case RT_WRAP:
        if (e->binding) {
            int divisor=e->binding_band?6:8;
            residual_damage(b,s,hp/divisor,"was hurt by the binding move!");
            expire(b,s,&e->binding,"was freed!");
            if (!e->binding) clear_binding(e);
        }
        break;
    case RT_TAUNT:expire(b,s,&e->taunt,"is no longer taunted!");break;
    case RT_ENCORE:expire(b,s,&e->encore,"ended its encore!");break;
    case RT_DISABLE:expire(b,s,&e->disable,"is no longer disabled!");break;
    case RT_MAGNET:expire(b,s,&e->magnet,"stopped levitating.");break;
    case RT_HEAL_BLOCK:expire(b,s,&e->heal_block,"can heal again!");break;
    case RT_EMBARGO:
        if (tick(&e->embargo)) {
            note(b,s,"can use items again!");
            check_field_item(b,s);
        }
        break;
    case RT_TIMERS:
        if (e->blood_moon) e->blood_moon--;
        if (e->syrup) {
            change(b,foe(b,s),s,SPE,-1,false);
            e->syrup--;
        }
        break;
    case RT_YAWN:
        // YawnCanSleep rechecks terrain, abilities and noise. Safeguard
        // only prevents the original Yawn, not an existing countdown.
        if (tick(&e->yawn)) apply_status(b,foe(b,s),s,BS_SLEEP,false,true);
        break;
    case RT_PERISH:
        if (e->perish) {
            static const char *const countdown[]={"Perish count fell to zero!",
                "Perish count fell to 1!","Perish count fell to 2!","Perish count fell to 3!"};
            if (!--e->perish) m->hp=0;
            note(b,s,countdown[e->perish]);
        }
        break;
    case RT_LATE:late_turn(b,s);break;
    }
}
static bool residual_faint(const Battle *b) {
    for (int s=0;s<POS;s++)
        if (present(b,s) && !alive(b,s) && !(b->fainted&bit(s))) return true;
    return false;
}
static void residual(Battle *b) {
    while (b->pending<RT_COUNT*POS) {
        int slot=b->pending%POS,phase=b->pending++/POS;
        // HandleWeather decrements its own timer before the final chip,
        // recovery or status check. Grassy Terrain expires after healing.
        if (phase==RT_WEATHER && !slot && b->weather_turns!=255 && tick(&b->weather_turns)) {
            b->pending=RT_DELAYED*POS;
            start_weather(b,PLAYER,BW_CLEAR);
            if (b->cue_count) return;
            continue;
        }
        if (phase==RT_FIELD) {
            b->pending=RT_LATE*POS;
            field_turn(b);
            if (b->cue_count) return;
            continue;
        }
        int s=b->turn_order[slot];
        bool together=b->doubles || phase==RT_WEATHER;
        // In singles the delayed attack is resolved in target speed
        // order. In doubles it belongs to the source's field position.
        if (phase==RT_DELAYED && !b->doubles && s<POS) s^=1;
        if (alive(b,s)) {
            b->acting=b->target=s;
            residual_phase(b,s,phase);
            if (b->step==DONE) return;
        } else if (!together) continue;
        if (together) {
            // Individual messages can drain between positions, but the
            // original waits for the whole phase before checking fainted
            // Pokémon. In particular a first KO cannot cancel weather
            // damage to the remaining positions.
            if (slot<POS-1) {
                if (b->cue_count) return;
                continue;
            }
            for (int i=0;i<POS;i++) {
                int d=b->turn_order[i];
                if (!alive(b,d) || !b->mon[d].item) continue;
                b->target=d;
                eat(b,d);
            }
        } else if (b->cue_count || phase==RT_LATE) eat(b,s);
        // ShouldDeferBattleFaint postpones a nonterminal singles KO
        // until all remaining end-of-turn effects have played.
        if (residual_faint(b) && (b->doubles ||
            !battle_remaining(b,false) || !battle_remaining(b,true))) {
            b->resume=RESIDUAL;
            b->step=CHECK_FAINT;
            return;
        }
        if (b->cue_count) return;
    }
    b->resume=REPLACE;
    b->step=residual_faint(b)?CHECK_FAINT:REPLACE;
    b->saved_step=CHOOSE;
}
