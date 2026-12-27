// Temporary species changes keep current and maximum HP. In particular,
// ApplyMegaEvolution copies the five calculated non-HP stats only.
static void types(Battle *b,int s,int a,int d) {
    b->effect[s].type[0]=a;
    b->effect[s].type[1]=d;
}
static void set_form(Battle *b,int s,int species) {
    const BdSpecies *base=bd_species(species);
    BattleMon *m=b->mon+s;
    if (!base || species==m->species) return;
    uint16_t hp=m->hp,max=m->max_hp;
    m->species=species;
    // SetActiveBattleFormSpecies only updates the species and sprite
    // for these forms. Preserve live stats, abilities and changed types.
    if (species==BD_MIMIKYU_BUSTED || species==BD_CHERRIM ||
        species==BD_CHERRIM_SUNSHINE) return;
    battle_recalc(m);
    m->hp=hp; m->max_hp=max;
    m->ability=base->ability[0];
    b->effect[s].mimicry=false;
    types(b,s,base->type[0],base->type[1]);
}
static void update_forms(Battle *b) {
    for (int s=0;s<POS;s++) {
        if (!alive(b,s)) continue;
        int ab=ability(b,s),species=b->mon[s].species;
        // Ability_UpdateMimicry tracks whether Mimicry actually changed
        // the type. Suppression must revert it immediately, while an
        // unrelated type change made without terrain must survive.
        if (ab==BD_MIMICRY && b->terrain) {
            int t=terrain_type(b->terrain);
            types(b,s,t,t);
            b->effect[s].mimicry=true;
        } else if (b->effect[s].mimicry) {
            const BdSpecies *base=bd_species(gear_species(b,s));
            types(b,s,base->type[0],base->type[1]);
            b->effect[s].mimicry=false;
        }
        if (ab==BD_FORECAST) {
            int w=weather(b);
            int t=w==BW_SUN?BD_FIRE:w==BW_RAIN?BD_WATER:
                w==BW_HAIL || w==BW_SNOW?BD_ICE:BD_NORMAL;
            types(b,s,t,t);
        }
        if (!b->effect[s].transformed && (species==BD_CHERRIM || species==BD_CHERRIM_SUNSHINE)) {
            bool sunny=team_has(b,team(s),BD_FLOWER_GIFT) && local_weather(b,s)==BW_SUN;
            set_form(b,s,sunny?BD_CHERRIM_SUNSHINE:BD_CHERRIM);
        }
    }
}
static bool start_weather(Battle *b,int s,BattleWeather w) {
    if (b->weather==w) return false;
    static const uint16_t extender[]={0,BAG_DAMP_ROCK,BAG_HEAT_ROCK,BAG_SMOOTH_ROCK,
                                     BAG_ICY_ROCK,BAG_ICY_ROCK,0};
    static const char *const text[]={"The sky cleared.","It started to rain!",
        "The sunlight turned harsh!","A sandstorm brewed!",
        "It started to hail!","It started to snow!","Fog settled in!"};
    b->weather=w;
    b->weather_turns=w?(extender[w] && has_item(b,s,extender[w])?8:5):0;
    update_forms(b);
    return field_note(b,text[w]);
}
static bool start_terrain(Battle *b,int s,BattleTerrain terrain) {
    if (b->terrain==terrain) return false;
    static const char *const text[]={"The terrain returned to normal.",
        "Electricity filled the field!","Grass grew over the field!",
        "Mist covered the field!","The field got weird!"};
    b->terrain=terrain;
    b->terrain_turns=terrain?(has_item(b,s,BAG_TERRAIN_EXTENDER)?8:5):0;
    field_note(b,text[terrain]);
    update_forms(b);
    for (int i=0;i<POS;i++) seed_item(b,i);
    return true;
}
static bool copyable(int ab) {
    return ab && !fixed_ability(ab) && ab!=BD_TRACE && ab!=BD_ILLUSION && ab!=BD_IMPOSTER &&
           ab!=BD_POWER_OF_ALCHEMY && ab!=BD_FORECAST && ab!=BD_FLOWER_GIFT;
}
static bool swappable(int ab) {
    return ab && !fixed_ability(ab) && ab!=BD_ILLUSION && ab!=BD_WONDER_GUARD;
}
// NoteDoublesRedirectAbility gives a newly activated redirector the
// newest relative rank. This remains stable during later Speed ties.
static void note_redirector(Battle *b,int s) {
    int ab=ability(b,s);
    if (!b->doubles || (ab!=BD_LIGHTNINGROD && ab!=BD_STORM_DRAIN)) return;
    int old=b->redirect_rank[s];
    for (int i=0;i<POS;i++) if (b->redirect_rank[i]>old) b->redirect_rank[i]--;
    b->redirect_rank[s]=POS-1;
}
static void illusion(Battle *b,int s) {
    BattleEffects *e=b->effect+s;
    e->illusion=0;
    if (guest_lane(b,s) || ability(b,s)!=BD_ILLUSION) return;
    const Party *p=side_party(b,s);
    for (int i=party_count(p)-1;i>=0;i--) if (valid_member(party_peek(p,i))) {
        if (i!=b->index[s]) {
            e->illusion_slot=i;
            e->illusion=party_species(party_peek(p,i));
        }
        break;
    }
}
static void entrance_ability(Battle *b,int s);
static bool transform(Battle *b,int s,int d) {
    BattleEffects *e=b->effect+s,*other=b->effect+d;
    if (!alive(b,d) || e->transformed || other->transformed ||
        e->illusion || other->illusion || defense_ability(b,s,d)==BD_DISGUISE ||
        (hidden_miss(b,d,bd_move(BD_TRANSFORM)) && !(e->lock_on && e->lock_target==d)))
        return false;
    BattleMon *m=b->mon+s,*copy=b->mon+d;
    m->species=copy->species;
    m->atk=copy->atk; m->def=copy->def; m->spa=copy->spa; m->spd=copy->spd; m->spe=copy->spe;
    bool changed=m->ability!=copy->ability;
    m->ability=copy->ability;
    memcpy(m->iv,copy->iv,sizeof(m->iv));
    for (int i=0;i<FOUR;i++) {
        m->move[i]=copy->move[i];
        m->pp[i]=m->move[i]==BD_SKETCH?1:m->move[i]?5:0;
    }
    memcpy(e->stage,other->stage,sizeof(e->stage));
    types(b,s,other->type[0],other->type[1]);
    e->transformed=true;
    e->disable=e->used_slots=0;
    e->illusion=0;
    e->choice_move=0;
    clear_metronome(e);
    if (changed) {
        e->flash_fire=false;
        entrance_ability(b,s);
    }
    return note(b,s,"transformed!");
}
static bool has_hazards(const BattleTeam *t) {
    return t->spikes || t->toxic_spikes || t->stealth_rock;
}
static void clear_hazards(BattleTeam *t) {
    t->spikes=t->toxic_spikes=0;
    t->stealth_rock=false;
}
static bool place_hazard(Battle *b,int t,int id) {
    BattleTeam *side=b->team+t;
    // PlaceEntryHazard has a single SCREENS_SPIKES bit.
    if (id==BD_SPIKES && !side->spikes) {
        side->spikes=1;
        return field_note(b,"Spikes were scattered!");
    }
    if (id==BD_TOXIC_SPIKES && side->toxic_spikes<2) {
        side->toxic_spikes++;
        return field_note(b,"Poison spikes were scattered!");
    }
    if ((id==BD_STEALTH_ROCK || id==BD_STONE_AXE) && !side->stealth_rock) {
        side->stealth_rock=true;
        return field_note(b,"Pointed stones floated up!");
    }
    return false;
}
static void hazards(Battle *b,int s) {
    BattleTeam *t=b->team+team(s);
    BattleMon *m=b->mon+s;
    bool boots=has_item(b,s,BAG_HEAVY_DUTY_BOOTS);
    if (t->stealth_rock && !boots) {
        int factor=type_factor(b,foe(b,s),s,bd_move(BD_STEALTH_ROCK),BD_ROCK);
        int n=factor==2?m->max_hp/32:m->max_hp*factor/80;
        residual_damage(b,s,n,"was hurt by pointed stones!");
    }
    if (!alive(b,s) || !grounded(b,s)) return;
    if (t->spikes && !boots) residual_damage(b,s,m->max_hp/8,"was hurt by Spikes!");
    if (!m->hp || !t->toxic_spikes) return;
    // ApplyToxicSpikes absorbs both layers before checking Heavy-Duty
    // Boots, and resolves a status-curing item before entrance abilities.
    if (typed(b,s,BD_POISON)) {
        t->toxic_spikes=0;
        note(b,s,"absorbed the poison spikes!");
    } else if (!boots && !typed(b,s,BD_STEEL) &&
               inflict(b,s,s,t->toxic_spikes>1?BS_POISON|BS_TOXIC:BS_POISON,false)) {
        int h=held(b,s);
        if (h==BAG_HELD_HEAL_POISON || h==BAG_HELD_HEAL_STATUS) eat(b,s);
    }
}
static bool prevents_intimidate(int ab) {
    return ab==BD_SCRAPPY || ab==BD_WHITE_SMOKE || ab==BD_HYPER_CUTTER || ab==BD_CLEAR_BODY ||
           ab==BD_OBLIVIOUS || ab==BD_OWN_TEMPO || ab==BD_INNER_FOCUS;
}
static int forewarn_power(const BdMove *move) {
    switch (move->effect) {
    case BD_EFFECT_OHKO:return 150;
    case BD_EFFECT_COUNTER:case BD_EFFECT_MIRROR_COAT:case BD_EFFECT_METAL_BURST:return 120;
    default:return move->power<2?80:move->power;
    }
}
// CuriousMedicineEntry is also the path taken by ApplyHydration in
// IslandWalker. PartnerCuriousMedicine does not cure the user's status.
static void curious_medicine(Battle *b,int s) {
    if (!b->doubles) {
        if (b->mon[s].status) {
            clear_status(b,s);
            ability_note(b,s,"cured its status!");
        }
        return;
    }
    int other=partner(s);
    if (!alive(b,other)) return;
    BattleEffects *e=b->effect+other;
    for (int i=0;i<7;i++) if (e->stage[i]) {
        memset(e->stage,0,sizeof(e->stage));
        ability_note(b,s,"reset its ally's stats!");
        return;
    }
}
static void entrance_ability(Battle *b,int s) {
    if (!alive(b,s)) return;
    int t=team(s),ab=ability(b,s);
    BattleMon *m=b->mon+s;
    if (ab==BD_TRACE && !has_item(b,s,BAG_ABILITY_SHIELD)) {
        int choices[2],n=0;
        for (int i=1-t;i<POS;i+=2)
            if (alive(b,i) && copyable(b->mon[i].ability)) choices[n++]=i;
        if (n) {
            ability_note(b,s,"copied the foe's ability!");
            m->ability=b->mon[choices[n==1?0:pick(b,2)]].ability;
            ab=ability(b,s);
        }
    }
    note_redirector(b,s);
    restore_ability_status(b,s);
    switch (ab) {
    case BD_DRIZZLE: start_weather(b,s,BW_RAIN); break;
    case BD_DROUGHT: start_weather(b,s,BW_SUN); break;
    case BD_SAND_STREAM: start_weather(b,s,BW_SAND); break;
    case BD_SNOW_WARNING: start_weather(b,s,BW_HAIL); break;
    case BD_ELECTRIC_SURGE: start_terrain(b,s,BT_ELECTRIC); break;
    case BD_GRASSY_SURGE: start_terrain(b,s,BT_GRASSY); break;
    case BD_PSYCHIC_SURGE: start_terrain(b,s,BT_PSYCHIC); break;
    case BD_MISTY_SURGE: start_terrain(b,s,BT_MISTY); break;
    case BD_CLOUD_NINE:
        if (b->weather) ability_note(b,s,"negated the weather!");
        break;
    case BD_PRESSURE: ability_note(b,s,"is exerting pressure!"); break;
    case BD_SUPREME_OVERLORD:
        if (b->effect[s].faint_on_entry) ability_note(b,s,"gained strength from its allies!");
        break;
    case BD_MOLD_BREAKER: ability_note(b,s,"breaks the mold!"); break;
    case BD_UNNERVE: ability_note(b,s,"makes the foe too nervous to eat!"); break;
    case BD_NEUTRALIZING_GAS: ability_note(b,s,"filled the area!"); break;
    case BD_DOWNLOAD: {
        // DownloadAbilityEntry and DoublesDownloadStat read the stored
        // stats before the temporary weather, screen and held bonuses.
        int total=0;
        for (int i=1-t;i<POS;i+=2) if (alive(b,i)) {
            const BattleMon *opp=b->mon+i;
            const BattleEffects *e=b->effect+i;
            int def=staged_stat(e->power_trick?opp->atk:opp->def,e->stage[DEF]);
            total+=stored_defense(def,opp,ability(b,i))-staged_stat(opp->spd,e->stage[SPD]);
        }
        if (b->doubles || alive(b,s^1)) boost(b,s,total<0?ATK:SPA,1);
        break;
    }
    case BD_IMPOSTER:
        // DoublesImposter checks only the slot directly opposite the entrant.
        // Unlike the move, this entry ability cannot see past a Substitute.
        if (!b->effect[s^1].substitute) transform(b,s,s^1);
        break;
    case BD_INTIMIDATE:
        ability_note(b,s,"is intimidating its foes!");
        for (int i=1-t;i<POS;i+=2) if (alive(b,i)) {
            int target=ability(b,i);
            bool orb=has_item(b,i,BAG_ADRENALINE_ORB) && b->effect[i].stage[SPE]<6 &&
                b->effect[i].stage[ATK]!=(target==BD_CONTRARY?6:-6);
            if (target!=BD_CONTRARY && has_item(b,i,BAG_CLEAR_AMULET))
                item_note(b,i,BAG_CLEAR_AMULET,"blocked Intimidate!");
            else if (prevents_intimidate(target)) ability_note(b,i,"blocked Intimidate!");
            else {
                if (!b->effect[i].substitute) change(b,s,i,ATK,-1,false);
                if (target==BD_RATTLED) boost(b,i,SPE,1);
            }
            if (orb) consume_boost(b,i,SPE,1);
        }
        break;
    case BD_SUPERSWEET_SYRUP:
        if (!(b->team[t].syrup_used&bit(b->index[s]))) {
            b->team[t].syrup_used|=bit(b->index[s]);
            int i=foe(b,s);
            if (alive(b,i) && !b->effect[i].substitute) change(b,s,i,EVA,-1,false);
        }
        break;
    case BD_ILLUSION: illusion(b,s); break;
    case BD_PASTEL_VEIL:
        for (int i=t;i<POS;i+=2) if (alive(b,i) && (b->mon[i].status&BS_POISON)) {
            clear_status(b,i);
            note(b,i,"was cured of poison!");
        }
        break;
    case BD_CURIOUS_MEDICINE:curious_medicine(b,s);break;
    case BD_SCREEN_CLEANER:
        if (!b->team[0].reflect && !b->team[0].light_screen &&
            !b->team[1].reflect && !b->team[1].light_screen) break;
        for (int i=0;i<2;i++) b->team[i].reflect=b->team[i].light_screen=0;
        ability_note(b,s,"removed the screens!");
        break;
    case BD_FRISK:
        for (int i=1-t;i<POS;i+=2) if (alive(b,i) && b->mon[i].item)
            item_note(b,i,b->mon[i].item,"was revealed by Frisk!");
        break;
    case BD_ANTICIPATION: case BD_FOREWARN: {
        const BdMove *best=NULL;
        int peak=0,ties=0;
        bool danger=false;
        // DoublesLoadFoeFor loads the opposite lane for awareness checks.
        int i=foe(b,s);
        if (!alive(b,i)) break;
        for (int j=0;j<FOUR;j++) {
            const BdMove *move=bd_move(b->mon[i].move[j]);
            if (!move || move->category==BD_STATUS) continue;
            if (ab==BD_FOREWARN) {
                int power=forewarn_power(move);
                if (power>peak) { peak=power; ties=1; best=move; }
                else if (power==peak && !pick(b,++ties)) best=move;
            } else {
                int type=move->id==BD_HIDDEN_POWER?hidden_type(b->mon+i):move->type;
                // AwarenessTypeMatchup reads the raw chart, without held
                // items, ability exceptions or move-specific modifiers.
                int factor=chart_matchup(b,b->effect[s].type,type);
                if (move->effect==BD_EFFECT_OHKO || factor>10) danger=true;
            }
        }
        if (ab==BD_ANTICIPATION && danger) note(b,s,"shuddered!");
        if (ab==BD_FOREWARN && best) queue(b,BE_EFFECT,s,CHANGE,best->id,0,"foresaw a move!");
        break;
    }
    }
    update_forms(b);
    seed_item(b,s);
    // Check_Entrance_Ability resolves the herbs before the next entrant.
    apply_mirror_herbs(b);
    for (int i=0;i<POS;i++) if (b->mon[i].item==BAG_WHITE_HERB) eat(b,i);
}
// Track effective suppression independently for each position. Even a
// stored doubles partner regains its entry ability after the final source
// leaves. Imposter and Unnerve do not repeat their send-out effects.
static void sync_gas(Battle *b) {
    unsigned mask=0;
    if (any_has(b,BD_NEUTRALIZING_GAS))
        for (int s=0;s<POS;s++) if (alive(b,s) && !fixed_ability(b->mon[s].ability) &&
            !has_item(b,s,BAG_ABILITY_SHIELD)) mask|=bit(s);
    unsigned change=mask^b->gas_mask;
    if (!change) return;
    b->gas_mask=mask;
    for (int s=0;s<POS;s++) if ((change&bit(s)) && alive(b,s)) {
        if (mask&bit(s)) {
            b->effect[s].flash_fire=false;
            b->effect[s].illusion=0;
            b->effect[s].unburden=false;
            b->effect[s].cud=0;
        } else if (!(b->entered&bit(s))) {
            int ab=ability(b,s);
            if (ab && !fixed_ability(ab) && ab!=BD_IMPOSTER && ab!=BD_UNNERVE)
                entrance_ability(b,s);
        }
    }
    update_forms(b);
}
// ApplyEntryHazards tries Lunar Dance first. A healthy entrant leaves
// the wish at this position, even if the hazards then deal damage.
static void apply_wishes(Battle *b,int s) {
    BattleMon *m=b->mon+s;
    bool needs=m->hp<m->max_hp || m->status;
    if (b->healing_wish[s]&2) {
        const PartyMon *raw=read_record(b,s);
        for (int i=0;i<FOUR;i++) if (m->move[i]) {
            int pp=party_pp_max(raw,i);
            if (m->pp[i]<pp) { m->pp[i]=pp; needs=true; }
        }
        if (!needs) return;
        b->healing_wish[s]&=~2;
    } else {
        if (!needs) return;
        b->healing_wish[s]&=~1;
    }
    clear_status(b,s);
    heal(b,s,HEAL_DRAIN,m->max_hp);
}
static void entrance(Battle *b,int s) {
    if (!alive(b,s)) return;
    if (b->healing_wish[s]) apply_wishes(b,s);
    hazards(b,s);
    if (!alive(b,s)) return;
    if (b->trick_room && has_item(b,s,BAG_ROOM_SERVICE)) consume_boost(b,s,SPE,-1);
    if (has_item(b,s,BAG_AIR_BALLOON)) item_note(b,s,BAG_AIR_BALLOON,"made it float!");
    if (has_item(b,s,BAG_BERSERK_GENE)) {
        consume(b,s);
        boost(b,s,ATK,2);
        confuse(b,s,s,false);
    }
    entrance_ability(b,s);
}
bool battle_can_mega(const Battle *b,int s) {
    if (!b || !alive(b,s) || b->boss_weakened || !b->mega_key[team(s)] || b->mega_used[team(s)] ||
        b->effect[s].transformed || (team(s) && !b->trainer)) return false;
    const BattleEffects *e=b->effect+s;
    if (e->charging || e->recharging || e->rollout || e->rampage || e->bide || e->uproar)
        return false;
    if (!(b->mega_mask[team(s)]&bit(b->index[s]))) return false;
    int other=partner(s);
    if ((b->ready&bit(other)) && b->choice[other].mega) return false;
    return bd_mega(b->mon[s].species,b->mon[s].item)!=0;
}
static void mega_evolve(Battle *b,int s) {
    if (!battle_can_mega(b,s)) return;
    int t=team(s);
    b->mega_used[t]=true;
    b->mega_slot[t]=b->index[s];
    set_form(b,s,bd_mega(b->mon[s].species,b->mon[s].item));
    b->effect[s].flash_fire=false;
    b->effect[s].illusion=0;
    b->effect[s].suppressed=false;
    queue(b,BE_MEGA,s,0,b->mon[s].species,b->mon[s].item,NULL);
}
static void start_wild_mega(Battle *b) {
    if (!b->wild_mega) return;
    const BattleMon *m=b->mon+WILD;
    int species=m->species==BD_MARSHADOW?BD_MARSHADOW_ZENITH:bd_mega(m->species,m->item);
    if (!species || b->trainer || b->doubles) { b->wild_mega=false; return; }
    b->mega_used[1]=true;
    b->mega_slot[1]=b->index[WILD];
    b->boss_phase=species==BD_MARSHADOW_ZENITH;
    set_form(b,WILD,species);
    queue(b,BE_MEGA,WILD,0,species,m->item,NULL);
}
static void leave_position(Battle *b,int s) {
    if (!present(b,s)) return;
    BattleMon *m=b->mon+s;
    if (m->hp) {
        if (ability(b,s)==BD_NATURAL_CURE) clear_status(b,s);
        if (ability(b,s)==BD_REGENERATOR) m->hp=min_i(m->max_hp,m->hp+max_i(1,m->max_hp/3));
    }
    if (ability(b,s)==BD_NEUTRALIZING_GAS) {
        b->effect[s].suppressed=true;
        sync_gas(b);
    }
    b->gas_mask&=~bit(s);
    break_links(b,s);
    sync_member(b,s);
    b->index[s]=ABSENT;
    b->mon[s]=(BattleMon){0};
    b->effect[s]=(BattleEffects){0};
    b->ready&=~bit(s);
}
static void send_out(Battle *b,int s,int slot) {
    b->index[s]=slot;
    // NewBattleMonStatus and NewEnemyMonStatus forget the opposing
    // counter move on entry. Encore and Spite still see the last move.
    int opposing=foe(b,s);
    if (b->effect[opposing].last_move) b->effect[opposing].clear_counter=true;
    if (team(s)) b->counter_move[opposing/2]=0;
    else {
        b->counter_move[s/2]=0;
        memset(b->revealed[s/2],0,sizeof(b->revealed[0]));
    }
    party_read(record(b,s),b->mon+s);
    BattleMon *m=b->mon+s;
    eevium_moves(m);
    const BdSpecies *base=bd_species(m->species);
    b->effect[s]=(BattleEffects){.original_species=m->species,.last_hit_by=ABSENT,.last_slot=ABSENT,
        .faint_on_entry=min_i(5,b->team[team(s)].faint_count)};
    types(b,s,base->type[0],base->type[1]);
    b->fainted&=~bit(s);
    b->rewarded&=~bit(s);
    if (s==PLAYER) b->entry_hp=b->mon[foe(b,s)].hp;
    if (s==RIGHT) b->right_entry_hp=b->mon[foe(b,s)].hp;
    if (!team(s)) {
        if (held(b,s)==BAG_HELD_AMULET_COIN) b->amulet_coin=true;
        if (guest_lane(b,s)) return;
        b->participants|=bit(slot);
        for (int i=1;i<POS;i+=2) if (alive(b,i)) b->reward_mask[i]|=bit(slot);
    } else {
        b->reward_mask[s]=0;
        for (int i=0;i<POS;i+=2) if (alive(b,i) && !guest_lane(b,i)) b->reward_mask[s]|=bit(b->index[i]);
    }
    if (m->species==BD_MIMIKYU && b->disguise_broken[team(s)][slot])
        set_form(b,s,BD_MIMIKYU_BUSTED);
    if (is_mega(b,s)) set_form(b,s,bd_mega(m->species,m->item));
    if (ability(b,s)==BD_STANCE_CHANGE && bd_base_species(m->species)==BD_AEGISLASH)
        set_form(b,s,BD_AEGISLASH_SHIELD);
    illusion(b,s);
}
static void load_replacement(Battle *b,int s,int slot,bool baton) {
    BattleEffects before=b->effect[s];
    if (s==PLAYER) b->switched=true;
    leave_position(b,s);
    send_out(b,s,slot);
    if (baton) {
        BattleEffects *e=b->effect+s;
        memcpy(e->stage,before.stage,sizeof(e->stage));
        e->confused=before.confused; e->confusing=before.confusing;
        e->seeded=before.seeded; e->seeder=before.seeder;
        // BatonPassLeavesField keeps the recipient's Mean Look and
        // Lock-On links. ResetBatonPassStatus drops Wrap and Anchor Shot.
        if (before.trapped && !before.anchor) {
            e->trapped=true;
            e->trapper=before.trapper;
        }
        e->lock_on=before.lock_on; e->lock_target=before.lock_target;
        e->substitute=before.substitute; e->ingrain=before.ingrain; e->focus=before.focus;
        e->focus_bonus=before.focus_bonus;
        e->aqua_ring=before.aqua_ring; e->magnet=before.magnet; e->perish=before.perish;
        e->cursed=before.cursed; e->power_trick=before.power_trick;
        // PassedBattleMonEntrance skips NewBattleMonStatus. Preserve these
        // effects before the recipient's hazards and entrance ability run.
        e->embargo=before.embargo; e->heal_block=before.heal_block;
        e->no_retreat=before.no_retreat; e->identified=before.identified;
        e->nightmare=before.nightmare && (b->mon[s].status&BS_SLEEP);
        e->minimized=before.minimized; e->curled=before.curled; e->charged=before.charged;
        // ValidateGastroAcidOnEntry exempts form-defining abilities.
        e->suppressed=before.suppressed && !form_ability(b->mon[s].ability);
        if (e->suppressed || e->embargo) illusion(b,s);
    }
    b->move=0;
    b->item=0;
    b->entered|=bit(s);
}
static void replace(Battle *b,int s,int slot,bool baton) {
    load_replacement(b,s,slot,baton);
    emit(b,BE_SEND,s,0,0);
}
