// Indexed exactly as data/moves/natural_gift.asm. This table also
// includes IslandWalker's regional berries with their source defaults.
static const uint8_t gifts[][2]={
    {BD_ELECTRIC,80},{BD_FIRE,80},{BD_ICE,80},{BD_GRASS,80},
    {BD_GROUND,80},{BD_WATER,80},{BD_FLYING,80},{BD_FIGHTING,80},
    {BD_POISON,80},{BD_PSYCHIC_TYPE,80},{BD_BUG,80},{BD_ROCK,80},
    {BD_GHOST,80},{BD_DRAGON,80},{BD_DARK,80},{BD_ICE,90},
    {BD_FIGHTING,90},{BD_POISON,90},{BD_GROUND,90},{BD_FLYING,90},
    {BD_PSYCHIC_TYPE,90},{BD_FIRE,80},{BD_WATER,80},{BD_ELECTRIC,80},
    {BD_GRASS,80},{BD_ICE,80},{BD_FIGHTING,80},{BD_POISON,80},
    {BD_GROUND,80},{BD_FLYING,80},{BD_PSYCHIC_TYPE,80},{BD_BUG,80},
    {BD_ROCK,80},{BD_GHOST,80},{BD_DRAGON,80},{BD_DARK,80},
    {BD_STEEL,80},{BD_NORMAL,80},{BD_FAIRY,80},{BD_GRASS,100},
    {BD_ICE,100},{BD_FIGHTING,100},{BD_POISON,100},{BD_GROUND,100},
    {BD_FLYING,100},{BD_PSYCHIC_TYPE,100},{BD_FAIRY,100},{BD_DARK,100},
    {BD_BUG,100},{BD_ROCK,100},{BD_GHOST,100},{BD_DRAGON,100},
    {BD_DARK,100},{BD_NORMAL,80},{BD_NORMAL,80},{BD_NORMAL,80},
    {BD_NORMAL,80},{BD_NORMAL,80},{BD_NORMAL,80},{BD_NORMAL,80},
    {BD_STEEL,80},{BD_FIRE,90},{BD_WATER,90},{BD_ELECTRIC,90},
    {BD_GRASS,90},{BD_BUG,90},{BD_ROCK,90},{BD_GHOST,90},
    {BD_DRAGON,90},{BD_DARK,90},{BD_STEEL,90},{BD_FIRE,100},
    {BD_WATER,100},{BD_ELECTRIC,100},{BD_NORMAL,80},{BD_NORMAL,80},
    {BD_NORMAL,80},{BD_NORMAL,80},{BD_NORMAL,80},{BD_NORMAL,80},
    {BD_NORMAL,80},
};
_Static_assert(sizeof(gifts)/sizeof(*gifts)==BAG_PINKAN_BERRY-BAG_PECHA_BERRY+1,"Natural Gift order");
static int gift_type(int id) {
    return id>=BAG_PECHA_BERRY && id<=BAG_PINKAN_BERRY?gifts[id-BAG_PECHA_BERRY][0]:BD_NORMAL;
}
static int gift_power(int id) {
    return id>=BAG_PECHA_BERRY && id<=BAG_PINKAN_BERRY?gifts[id-BAG_PECHA_BERRY][1]:0;
}
static void clear_metronome(BattleEffects *e) {
    e->metronome_move=e->metronome=0;
}
static void set_held(Battle *b,int s,int id) {
    if (!present(b,s)) return;
    BattleEffects *e=b->effect+s;
    e->unburden=!id && b->mon[s].item && ability(b,s)==BD_UNBURDEN;
    e->choice_move=0;
    clear_metronome(e);
    b->mon[s].item=id;
    if (id==BAG_EEVIUM && b->mon[s].species==BD_EEVEE_PARTNER) {
        BattleMon *m=b->mon+s;
        eevium_moves(m);
        e->disabled_move=eevium_move(m,e->disabled_move);
        e->last_move=eevium_move(m,e->last_move);
        e->locked_move=eevium_move(m,e->locked_move);
        b->choice[s].move=eevium_move(m,b->choice[s].move);
    }
}
// restore_held_items.asm packs the borrower in the low nibble and the
// trainer Trick lender in the high nibble. A single slot can consume
// multiple items. Only the latest loss is eligible for Recycle.
enum { GUEST_ITEM_OWNER=2*PARTY_CAPACITY+1 };
static int owner_id(const Battle *b,int s) {
    if (guest_lane(b,s)) return GUEST_ITEM_OWNER;
    return 1+PARTY_CAPACITY*team(s)+b->index[s];
}
static bool suspended(const Battle *b,int s) {
    return present(b,s) && b->knocked_off[team(s)][b->index[s]];
}
// A Fling target can chew a Berry it never held. Keep that delayed
// effect separate from the party slot used for Harvest and Recycle.
static void record_cud_chew(Battle *b,int s,int id) {
    if (gift_power(id) && ability(b,s)==BD_CUD_CHEW) {
        b->effect[s].cud=2;
        b->effect[s].consumed_item=id;
    }
}
static void lose_held(Battle *b,int s,bool recyclable) {
    if (!present(b,s)) return;
    int slot=b->index[s],t=team(s),id=b->mon[s].item;
    if (!id || slot>BATTLE_GUEST_SLOT) return;
    int loan=b->trick_owner[t][slot];
    if (recyclable) {
        b->lost_item[t][slot]=id;
        b->recycle_owner[t][slot]=loan;
    }
    b->trick_owner[t][slot]=0;
    // RecordHeldItemLoss excludes the entire Berry pocket, including
    // Apricorns thrown by Fling. They can still be Recycled in battle.
    bool expendable=id>=BAG_RED_APRICORN && id<=BAG_PINKAN_BERRY;
    if (!expendable) for (int i=0;i<GUEST_ITEM_OWNER;i++) if (!b->recovery_owner[i]) {
        b->recovery_owner[i]=(loan<<4)|owner_id(b,s);
        b->recovery_id[i]=id;
        break;
    }
    set_held(b,s,0);
}
static void consume(Battle *b,int s) {
    if (present(b,s)) record_cud_chew(b,s,b->mon[s].item);
    lose_held(b,s,true);
}
static void check_field_item(Battle *b,int s);
static bool recycle(Battle *b,int s) {
    if (!present(b,s)) return false;
    int slot=b->index[s],t=team(s),id=b->lost_item[t][slot];
    if (!id || b->mon[s].item || suspended(b,s)) return false;
    set_held(b,s,id);
    int loan=b->recycle_owner[t][slot];
    b->trick_owner[t][slot]=loan;
    b->recycle_owner[t][slot]=0;
    int code=(loan<<4)|owner_id(b,s);
    for (int i=0;i<GUEST_ITEM_OWNER;i++)
        if (b->recovery_owner[i]==code && b->recovery_id[i]==id) {
            b->recovery_owner[i]=0;
            break;
        }
    b->lost_item[t][slot]=0;
    item_note(b,s,id,"was recovered!");
    check_field_item(b,s);
    return true;
}
static int held_param(const Battle *b,int s) {
    const BagItem *item=bag_item(b->mon[s].item);
    return item?item->param:0;
}
static bool nervous(const Battle *b,int s) {
    return team_has(b,team(s)^1,BD_UNNERVE);
}
// DoNaturalGift reads the berry ID even when Unnerve blocks its passive
// effect. CanUserFling makes a separate, explicit Unnerve check.
static bool can_gift(const Battle *b,int s) {
    return !b->effect[s].embargo && !suspended(b,s) && gift_power(b->mon[s].item);
}
static bool pinch_item(const Battle *b,int s) {
    // GluttonyBerryThreshold uses HalveBC, which floors at one HP.
    int divisor=ability(b,s)==BD_GLUTTONY?2:4;
    return b->mon[s].hp<=max_i(1,b->mon[s].max_hp/divisor);
}
static bool lower_present(const BattleEffects *e) {
    for (int i=0;i<7;i++) if (e->stage[i]<0) return true;
    return false;
}
static bool restore_pp(Battle *b,int s,int id,int n,bool external) {
    BattleMon *m=b->mon+s;
    BattleEffects *e=b->effect+s;
    // RestoreEatenBerryPP checks empty moves first. A Fling or stolen
    // Berry can also top up the first partially depleted move.
    for (int pass=0;pass<=external;pass++) {
        for (int i=0;i<FOUR;i++) {
            if (!m->move[i] || (!pass && m->pp[i])) continue;
            int ups=e->transformed || e->mimicked==i+1?0:read_record(b,s)->bytes[PM_PP+i]>>6;
            int max_pp=party_boosted_pp(bd_move(m->move[i])->pp,ups);
            if (m->pp[i]>=max_pp) continue;
            m->pp[i]=min_i(m->pp[i]+n,max_pp);
            return item_note(b,s,id,"restored PP!");
        }
    }
    return false;
}
static bool cure_held(Battle *b,int s,int h,int item) {
    BattleEffects *e=b->effect+s;
    int status=b->mon[s].status;
    bool major=(h==BAG_HELD_HEAL_STATUS && status) ||
        (h==BAG_HELD_HEAL_POISON && (status&BS_POISON)) ||
        (h==BAG_HELD_HEAL_FREEZE && (status&BS_FREEZE)) ||
        (h==BAG_HELD_HEAL_SLEEP && (status&BS_SLEEP)) ||
        (h==BAG_HELD_HEAL_PARALYZE && (status&BS_PARALYSIS)) ||
        (h==BAG_HELD_HEAL_BURN && (status&BS_BURN));
    bool confusion=(h==BAG_HELD_HEAL_STATUS || h==BAG_HELD_HEAL_CONFUSION) && e->confused;
    bool love=h==BAG_HELD_HEAL_INFATUATION && e->infatuated;
    if (major) clear_status(b,s);
    if (confusion) reset_confusion(e);
    if (love) e->infatuated=false;
    if (major || confusion || love)
        return queue(b,BE_CURED,s,CURE_POISON,item,item,NULL);
    return false;
}
static bool berry_effect(Battle *b,int s,int item,bool forced) {
    const BagItem *data=bag_item(item);
    if (!data || !alive(b,s)) return false;
    BattleMon *m=b->mon+s;
    BattleEffects *e=b->effect+s;
    int h=data->held,n=ability(b,s)==BD_RIPEN?2:1;
    if (cure_held(b,s,h,item)) return true;
    if (h==BAG_HELD_RESTORE_PP) return restore_pp(b,s,item,10*n,forced);
    if (forced) {
        if (h==BAG_HELD_HIT_PHYSICAL_UP) return boost(b,s,DEF,n);
        if (h==BAG_HELD_HIT_SPECIAL_UP) return boost(b,s,SPD,n);
        if (item==BAG_ENIGMA_BERRY)
            return !e->heal_block && heal(b,s,HEAL_DRAIN,n*max_i(1,m->max_hp/4));
        if (h==BAG_HELD_CUSTAP) {
            e->eaten_custap=true;
            return true;
        }
    }
    if (h==BAG_HELD_BERRY) {
        // DoHPHealingBerry checks HP thresholds even under Heal Block.
        // ApplyExternalBerry.restore checks Heal Block instead of HP.
        if (forced && e->heal_block) return false;
        if (!forced) {
            if (data->param?m->hp>max_i(1,m->max_hp/2):!pinch_item(b,s)) return false;
            // Shedinja consumes the item at 1/1 HP without gaining HP.
            if (m->hp==m->max_hp) return item_note(b,s,item,"activated!");
        }
        int gain=data->param?data->param:max_i(1,m->max_hp/2);
        int cause=item==BAG_ORAN_BERRY?HEAL_ORAN:item==BAG_SITRUS_BERRY?HEAL_SITRUS:HEAL_DRAIN;
        return heal(b,s,cause,n*gain);
    }
    if (h==BAG_HELD_NIONIO) {
        // FindNionioLoweredStat sets bit 4 for a two-stage increase.
        for (int i=0;i<7;i++) if (e->stage[i]<0) return boost(b,s,i,2*n);
        return false;
    }
    if (!forced && !pinch_item(b,s)) return false;
    if (h>=BAG_HELD_ATTACK_UP && h<=BAG_HELD_EVASION_UP)
        return boost(b,s,h-BAG_HELD_ATTACK_UP,n);
    if (h==BAG_HELD_38) {
        // UseHeldStatBoostItem rolls across all five stats. A capped
        // roll leaves Starf in place. ApplyExternalBerry instead
        // chooses from the stats that can rise.
        if (!forced) {
            int which;
            do which=byte_roll(b)&7; while (which>SPD);
            return boost(b,s,which,2*n);
        }
        int possible[5],count=0;
        for (int i=0;i<5;i++) if (can_raise(b,s,i)) possible[count++]=i;
        return count && boost(b,s,possible[pick(b,count)],2*n);
    }
    if (h==BAG_HELD_LANSAT && !e->focus_bonus) {
        e->focus_bonus=2;
        return emit(b,BE_STATUS,s,GOT_FOCUS,0);
    }
    return false;
}
static bool use_herb(Battle *b,int s,int item) {
    BattleEffects *e=b->effect+s;
    if (item==BAG_WHITE_HERB && lower_present(e)) {
        for (int i=0;i<7;i++) if (e->stage[i]<0) e->stage[i]=0;
        return item_note(b,s,item,"restored its lowered stats!");
    }
    if (item==BAG_MENTAL_HERB && (e->infatuated || e->disable || e->encore ||
        e->taunt || e->tormented || e->heal_block)) {
        e->infatuated=e->tormented=false;
        e->disable=e->encore=e->taunt=e->heal_block=0;
        return item_note(b,s,item,"restored its focus!");
    }
    return false;
}
static void eat(Battle *b,int s) {
    int item=b->mon[s].item;
    if (!item || !alive(b,s) || b->effect[s].embargo || (berry(item) && nervous(b,s))) return;
    if (use_herb(b,s,item) || berry_effect(b,s,item,false)) consume(b,s);
}
static void consume_boost(Battle *b,int s,int which,int n) {
    int item=b->mon[s].item;
    if (boost(b,s,which,n)) {
        consume(b,s);
        item_note(b,s,item,"activated!");
    }
}
static void seed_item(Battle *b,int s) {
    if (!alive(b,s)) return;
    int h=held(b,s);
    if ((b->terrain==BT_ELECTRIC && h==BAG_HELD_ELECTRIC_SEED) ||
        (b->terrain==BT_GRASSY && h==BAG_HELD_GRASSY_SEED)) consume_boost(b,s,DEF,1);
    if ((b->terrain==BT_MISTY && h==BAG_HELD_MISTY_SEED) ||
        (b->terrain==BT_PSYCHIC && h==BAG_HELD_PSYCHIC_SEED)) consume_boost(b,s,SPD,1);
}
// CheckRoomService also tests terrain seeds after an item changes
// hands, is recovered with Recycle, or becomes usable after Embargo.
static void check_field_item(Battle *b,int s) {
    if (!alive(b,s)) return;
    seed_item(b,s);
    if (b->trick_room && has_item(b,s,BAG_ROOM_SERVICE)) consume_boost(b,s,SPE,-1);
}
static int resist_berry(Battle *b,int s,int n,int factor,const BdMove *m) {
    // ApplyTypeResistBerry checks the same Substitute bypass as the hit.
    // An empty hit or a strike into the decoy leaves the item untouched.
    if (!n || held(b,s)!=BAG_HELD_2 || b->mon[s].item==BAG_ENIGMA_BERRY ||
        (b->effect[s].substitute && !bypass_sub(b,b->acting,m)) || nervous(b,s)) return n;
    int type=m->id==BD_STRUGGLE?BD_NORMAL:b->attack_type;
    if (held_param(b,s)!=type || (type!=BD_NORMAL && factor<20)) return n;
    item_note(b,s,b->mon[s].item,"weakened the attack!");
    consume(b,s);
    return max_i(1,n/(ability(b,s)==BD_RIPEN?4:2));
}
// TryActivateReactiveBerries checks the attacker's HP for Jaboca and
// Rowap. A lethal hit can still trigger them. TryActivateRoughSkin exits
// early on a lethal contact hit before calling the Berry handler.
static void retaliation_berry(Battle *b,int a,int d,const BdMove *m) {
    int h=held(b,d);
    if (h!=(b->attack_category==BD_PHYSICAL?BAG_HELD_HIT_PHYSICAL_DMG:BAG_HELD_HIT_SPECIAL_DMG) ||
        !b->damage || nervous(b,d)) return;
    if (!alive(b,d) && ability(b,d)==BD_ROUGH_SKIN && guarded_contact(b,a,m)) return;
    int n=ability(b,d)==BD_RIPEN?2:1;
    if (residual_damage(b,a,n*max_i(1,b->mon[a].max_hp/8),"was hurt by a Berry!")) consume(b,d);
}
static void hit_items(Battle *b,int d,int factor,bool fixed) {
    int type=b->attack_type,h=held(b,d),item=b->mon[d].item;
    if (!item || b->effect[d].embargo || !b->damage) return;
    if (!alive(b,d)) return;
    if (h==BAG_HELD_WEAKNESS_POLICY && !fixed && factor>=20) {
        if (stat_group(b,d,bit(ATK)|bit(SPA),2)) consume(b,d);
    } else if (h==BAG_HELD_LUMINOUS_MOSS && type==BD_WATER) consume_boost(b,d,SPD,1);
    else if (h==BAG_HELD_ABSORB_BULB && type==BD_WATER) consume_boost(b,d,SPA,1);
    else if (h==BAG_HELD_CELL_BATTERY && type==BD_ELECTRIC) consume_boost(b,d,ATK,1);
    else if (h==BAG_HELD_SNOWBALL && type==BD_ICE) consume_boost(b,d,ATK,1);
    else if (berry(item) && !nervous(b,d)) {
        int n=ability(b,d)==BD_RIPEN?2:1;
        bool physical=b->attack_category==BD_PHYSICAL;
        if (h==BAG_HELD_HIT_PHYSICAL_UP && physical) consume_boost(b,d,DEF,n);
        if (h==BAG_HELD_HIT_SPECIAL_UP && !physical) consume_boost(b,d,SPD,n);
        if (item==BAG_ENIGMA_BERRY && factor>=20 && !b->effect[d].heal_block &&
            heal(b,d,HEAL_DRAIN,n*max_i(1,b->mon[d].max_hp/4))) consume(b,d);
    }
}

// held_switch_items.asm records the hit, then checks the item, HP and
// replacements again after the move. A KO or Knock Off can cancel it.
static bool switch_item_ready(const Battle *b,int s) {
    return alive(b,s) && !ordered_trainer(b,s) && replacement_slot(b,s)>=0 &&
        battle_remaining(b,team(s)==PLAYER);
}
static void finish_pickpocket(Battle *b,int s);
static bool finish_red_card(Battle *b,int s) {
    for (int d=0;d<POS;d++) {
        BattleEffects *f=b->effect+d;
        if (!f->hit_switch || held(b,d)!=BAG_HELD_RED_CARD) continue;
        f->hit_switch=false;
        if (!alive(b,d) || !switch_item_ready(b,s)) continue;
        consume(b,d);
        finish_pickpocket(b,s);
        // Ingrain and Suction Cups prevent expulsion after consumption.
        if (b->fixed_trap || b->effect[s].ingrain || ability(b,s)==BD_SUCTION_CUPS) {
            item_note(b,d,BAG_RED_CARD,"had no effect!");
            continue;
        }
        item_note(b,d,BAG_RED_CARD,"forced the attacker out!");
        if (!b->trainer) {
            b->result=BATTLE_FLED;
            b->step=DONE;
            emit(b,BE_FLED,s,0,0);
        } else b->forced|=bit(s);
        return true;
    }
    return false;
}
static bool finish_eject_items(Battle *b) {
    // A chosen switch discards the other pending switch items. The
    // faster eligible holder goes first, with player priority on ties.
    int first=-1,speed=0;
    for (int s=0;s<POS;s++) {
        BattleEffects *e=b->effect+s;
        if (!e->hit_switch && !e->eject_pack) continue;
        bool eject=(e->hit_switch && held(b,s)==BAG_HELD_EJECT_BUTTON) ||
                   (e->eject_pack && held(b,s)==BAG_HELD_EJECT_PACK);
        e->hit_switch=e->eject_pack=false;
        if (!eject || b->forced || b->pending_switch || !switch_item_ready(b,s)) continue;
        int current=stat(b,s,SPE,false);
        if (first<0 || current>speed || (current==speed && team(s)<team(first))) {
            first=s; speed=current;
        }
    }
    if (first<0) return false;
    b->pending_switch|=bit(first);
    item_note(b,first,b->mon[first].item,"sent it back!");
    consume(b,first);
    return true;
}
static bool sticky_hold(const Battle *b,int s,int d) {
    return alive(b,d) && b->mon[d].item!=BAG_STICKY_BARB &&
           defense_ability(b,s,d)==BD_STICKY_HOLD;
}
static bool can_take_item(const Battle *b,int s,int d,bool swap) {
    int ours=b->mon[s].item,theirs=b->mon[d].item;
    if (swap) {
        if ((!ours && !theirs) || (team(s) && !b->trainer)) return false;
    } else if (ours || !theirs) return false;
    return !suspended(b,s) && !suspended(b,d) && !bound_item(b,d) &&
           !bound_item(b,s) && !sticky_hold(b,s,d);
}
static bool transfer_item(Battle *b,int s,int d,bool swap,bool silent) {
    if (!can_take_item(b,s,d,swap)) return false;
    int ours=b->mon[s].item,theirs=b->mon[d].item;
    if (b->trainer) {
        uint8_t *left=&b->trick_owner[team(s)][b->index[s]];
        uint8_t *right=&b->trick_owner[team(d)][b->index[d]];
        if (swap || guest_lane(b,d) || guest_lane(b,s)) {
            if (ours && !*left) *left=owner_id(b,s);
            if (theirs && !*right) *right=owner_id(b,d);
        }
        uint8_t t=*left; *left=*right; *right=t;
    }
    set_held(b,s,theirs);
    set_held(b,d,ours);
    if (swap) note(b,s,"switched held items!");
    else if (!silent) emit(b,BE_STATUS,s,GOT_ITEM,theirs);
    check_field_item(b,s);
    if (swap) check_field_item(b,d);
    return true;
}
static bool take_item(Battle *b,int s,int d,bool swap) {
    return transfer_item(b,s,d,swap,false);
}
static void finish_pickpocket(Battle *b,int s) {
    for (int d=0;d<POS;d++) if (b->effect[d].pickpocket) {
        b->effect[d].pickpocket=false;
        if (!b->forced && !b->pending_switch && alive(b,s) && alive(b,d) &&
            ability(b,d)==BD_PICKPOCKET) take_item(b,d,s,false);
    }
}
static void recover_into(Battle *b,PartyMon *raw,int item,bool player) {
    if (!raw || !item) return;
    BattleMon mon;
    party_read(raw,&mon);
    if (!mon.item) { party_set_item(raw,item); return; }
    if (!player) return;
    if (b->bag && (bag_add(b->bag,item,1) || bag_pc_add(b->bag,item,1))) return;
    // The field can ask which item to keep without corrupting either store.
    if (b->overflow_count<2*PARTY_CAPACITY) b->overflow_item[b->overflow_count++]=item;
}
static void restore_caught(Battle *b,int d) {
    PartyMon *raw=record(b,d);
    int slot=b->index[d];
    recover_into(b,raw,b->knocked_off[WILD][slot],true);
    b->knocked_off[WILD][slot]=0;
    for (int i=0;i<GUEST_ITEM_OWNER;i++) if (b->recovery_owner[i]==owner_id(b,d)) {
        recover_into(b,raw,b->recovery_id[i],true);
        b->recovery_owner[i]=0;
    }
    BattleMon m;
    party_read(raw,&m);
    b->mon[d].item=m.item;
}
// ExitBattle bypasses all regular item recovery in both tournament
// modes. Preserve every initial item, including single-use Berries.
static void tournament_items(Battle *b,bool restore) {
    for (int t=0;t<2;t++) {
        Party *p=side_party(b,t);
        for (int i=0;i<party_count(p);i++) {
            PartyMon *raw=party_at(p,i);
            BattleMon m;
            party_read(raw,&m);
            if (!restore) b->tournament_item[t][i]=m.item;
            else if (b->tournament_item[t][i]!=m.item) party_set_item(raw,b->tournament_item[t][i]);
        }
    }
}
static PartyMon *item_owner(Battle *b,int owner) {
    if (owner==GUEST_ITEM_OWNER) return b->guest_class?&b->wild_partner:NULL;
    if (owner<1 || owner>2*PARTY_CAPACITY) return NULL;
    --owner;
    return party_at(side_party(b,owner/PARTY_CAPACITY),owner%PARTY_CAPACITY);
}
static void restore_items(Battle *b) {
    // ExitBattle returns Knock Off items before sorting out Trick. Collect
    // all outstanding loans before equipping any, so crossed swaps work.
    // Several items can be owed to one owner after theft and a second loan.
    struct { uint16_t item; uint8_t owner; } loans[GUEST_ITEM_OWNER];
    int count=0;
    for (int holder=1;holder<=GUEST_ITEM_OWNER;holder++) {
        PartyMon *raw=item_owner(b,holder);
        if (!raw) continue;
        bool guest=holder==GUEST_ITEM_OWNER;
        int t=!guest && holder>PARTY_CAPACITY;
        int slot=guest?BATTLE_GUEST_SLOT:(holder-1)%PARTY_CAPACITY;
        recover_into(b,raw,b->knocked_off[t][slot],holder<=PARTY_CAPACITY);
        b->knocked_off[t][slot]=0;
        int owner=b->trick_owner[t][slot];
        b->trick_owner[t][slot]=0;
        if (!owner || owner==holder) continue;
        loans[count].item=party_item(raw);
        loans[count++].owner=owner;
        party_set_item(raw,0);
    }
    for (int i=0;i<count;i++) {
        int owner=loans[i].owner;
        recover_into(b,item_owner(b,owner),loans[i].item,owner<=PARTY_CAPACITY);
    }
    // Only then process each consumed item in order. The first return can
    // equip an empty slot. Further returns go to the player's Bag or PC.
    for (int i=0;i<GUEST_ITEM_OWNER;i++) {
        int code=b->recovery_owner[i];
        if (!code) continue;
        int owner=code>=16?code>>4:code;
        if (owner!=GUEST_ITEM_OWNER)
            recover_into(b,item_owner(b,owner),b->recovery_id[i],owner<=PARTY_CAPACITY);
        b->recovery_owner[i]=0;
    }
}
static int x_stat(int id) {
    switch (id) {
    case BAG_X_ATTACK: return ATK;
    case BAG_X_DEFEND: return DEF;
    case BAG_X_SPEED: return SPE;
    case BAG_X_SP_ATK: return SPA;
    case BAG_X_SP_DEF: return SPD;
    case BAG_X_ACCURACY: return ACC;
    case BAG_X_EVADE: return EVA;
    default:return -1;
    }
}
static bool cures_confusion(int id) {
    const BagItem *item=bag_item(id);
    if (!item) return false;
    switch (item->effect) {
    case BAG_FX_BITTER_BERRY:return true;
    case BAG_FX_FULL_RESTORE:case BAG_FX_HEAL_POWDER:case BAG_FX_STATUS_HEALING:
        return item->manual==255;
    default:return false;
    }
}
static bool volatile_cure(const Battle *b,int s,int item) {
    return alive(b,s) && b->effect[s].confused && cures_confusion(item);
}
static bool usable(const Battle *b,int actor,int slot,int pp,int item) {
    const BagItem *data=bag_item(item);
    if (!b->bag || !data || !data->battle_menu || !bag_quantity(b->bag,item) ||
        data->pocket==BAG_BALLS) return false;
    // PokeDollEffect checks wild vs trainer only. A battle-type trap
    // blocks Run, Teleport and phazing, but does not block this item.
    if (item==BAG_POKE_DOLL) return !b->trainer;
    int which=x_stat(item);
    if (which>=0 || item==BAG_DIRE_HIT || item==BAG_GUARD_SPEC) {
        if (b->effect[actor].embargo) return false;
        if (which>=0) return can_raise(b,actor,which);
        if (item==BAG_GUARD_SPEC) return !b->team[0].mist;
        return !b->effect[actor].focus;
    }
    const PartyMon *raw=party_peek(b->party,slot);
    if (!raw || (raw->bytes[PM_FORM]&PARTY_EGG)) return false;
    int s=position(b,PLAYER,slot);
    // BitterBerryEffect cures the active confusion flag directly, skipping
    // the party medicine Embargo check. Held berries still check it in eat().
    if (data->effect==BAG_FX_BITTER_BERRY) return volatile_cure(b,s,item);
    if (s>=0 && b->effect[s].embargo) return false;
    return volatile_cure(b,s,item) || bag_can_use(b->bag,item,raw,pp);
}
static void use_item(Battle *b,int s,const BattleChoice *c) {
    int id=c->item,slot=c->slot,pp=c->target,row=c->bag_row;
    if (!usable(b,s,slot,pp,id)) { failed(b,s); return; }
    int which=x_stat(id);
    bool direct=id==BAG_POKE_DOLL || which>=0 || id==BAG_DIRE_HIT || id==BAG_GUARD_SPEC;
    int d=direct?-1:position(b,PLAYER,slot);
    int before=d<0?0:b->mon[d].hp;
    bool cured=volatile_cure(b,d,id);
    PartyMon *raw=direct?NULL:party_at(b->party,slot);
    int pocket=bag_item(id)->pocket;
    int count=bag_count(b->bag,pocket);
    if (direct || !bag_use_selected(b->bag,id,raw,pp,1,BD_LEVEL_CAP,row)) {
        // IsItemUsedOnConfusedMon allows a full-status cure even when
        // confusion is the only condition. That flag lives on the field.
        if ((!direct && !cured) || !bag_remove_selected(b->bag,id,row,1)) { failed(b,s); return; }
        if (!direct) care_item(raw,id);
    }
    // A spent stack closes the gap in its pocket. Follow the second
    // selection even if the row that slides into its place has the same ID.
    int other=partner(s);
    BattleChoice *next=b->choice+other;
    if ((b->ready&bit(other)) && !b->effect[other].acted && next->action==BATTLE_ITEM &&
        next->bag_row>row && row>=0 && bag_count(b->bag,pocket)<count &&
        bag_item(next->item)->pocket==pocket) next->bag_row--;
    if (id==BAG_POKE_DOLL) {
        b->result=BATTLE_FLED;
        b->step=DONE;
        emit(b,BE_FLED,s,0,0);
        return;
    }
    if (which>=0 || id==BAG_DIRE_HIT || id==BAG_GUARD_SPEC) {
        item_note(b,s,id,"was used!");
        if (which>=0) {
            boost(b,s,which,2);
            care_item(record(b,s),id);
        }
        if (id==BAG_GUARD_SPEC) b->team[0].mist=5;
        if (id==BAG_DIRE_HIT) {
            b->effect[s].focus=true;
            emit(b,BE_STATUS,s,GOT_FOCUS,0);
        }
        return;
    }
    if (d>=0) {
        bool major=b->mon[d].status!=0;
        refresh(b,d);
        if (major && !b->mon[d].status) clear_status(b,d);
        if (cured) reset_confusion(&b->effect[d]);
        if (b->mon[d].hp>before) {
            queue(b,BE_HEAL,d,id==BAG_POTION?HEAL_POTION:HEAL_DRAIN,b->mon[d].hp-before,id,NULL);
            return;
        }
    }
    item_note(b,s,id,"was used!");
}

// data/items/fling.asm lists canonical IDs rather than pocket offsets.
// Mail, key items, Balls, Eevium and TMs have no throwing power.
static int fling_power(int id) {
    if ((id>>8)==(BAG_PECHA_BERRY>>8) && bag_item(id)) return 10;
    switch (id) {
    case BAG_BRIGHTPOWDER: case BAG_METAL_POWDER: case BAG_SOFT_SAND:
    case BAG_SILVERPOWDER: case BAG_FOCUS_BAND: case BAG_LEFTOVERS:
    case BAG_BERSERK_GENE: case BAG_REAPER_CLOTH: case BAG_FAIRYFEATHER:
    case BAG_QUICK_POWDER: case BAG_SOOTHE_BELL: case BAG_MENTAL_HERB:
    case BAG_POWER_HERB: case BAG_WHITE_HERB: case BAG_FULL_INCENSE:
    case BAG_LAX_INCENSE: case BAG_LUCK_INCENSE: case BAG_ODD_INCENSE:
    case BAG_PURE_INCENSE: case BAG_ROCK_INCENSE: case BAG_ROSE_INCENSE:
    case BAG_SEA_INCENSE: case BAG_WAVE_INCENSE: case BAG_DESTINY_KNOT:
    case BAG_AIR_BALLOON: case BAG_BIG_ROOT: case BAG_CHOICE_BAND:
    case BAG_CHOICE_SCARF: case BAG_CHOICE_SPECS: case BAG_EXPERT_BELT:
    case BAG_FOCUS_SASH: case BAG_LAGGING_TAIL: case BAG_MUSCLE_BAND:
    case BAG_RED_CARD: case BAG_RING_TARGET: case BAG_SHED_SHELL:
    case BAG_SMOOTH_ROCK: case BAG_WIDE_LENS: case BAG_WISE_GLASSES:
    case BAG_ZOOM_LENS: case BAG_LONELY_MINT: case BAG_ADAMANT_MINT:
    case BAG_NAUGHTY_MINT: case BAG_BRAVE_MINT: case BAG_BOLD_MINT:
    case BAG_IMPISH_MINT: case BAG_LAX_MINT: case BAG_RELAXED_MINT:
    case BAG_MODEST_MINT: case BAG_MILD_MINT: case BAG_RASH_MINT:
    case BAG_QUIET_MINT: case BAG_CALM_MINT: case BAG_GENTLE_MINT:
    case BAG_CAREFUL_MINT: case BAG_SASSY_MINT: case BAG_TIMID_MINT:
    case BAG_HASTY_MINT: case BAG_JOLLY_MINT: case BAG_NAIVE_MINT:
    case BAG_SERIOUS_MINT: case BAG_ELECTRIC_SEED: case BAG_GRASSY_SEED:
    case BAG_MISTY_SEED: case BAG_PSYCHIC_SEED: case BAG_MAGIC_POWDER:
        return 10;
    case BAG_MOON_STONE: case BAG_ESCAPE_ROPE: case BAG_REPEL:
    case BAG_FIRE_STONE: case BAG_THUNDERSTONE: case BAG_WATER_STONE:
    case BAG_X_ACCURACY: case BAG_LEAF_STONE: case BAG_POKE_DOLL:
    case BAG_GUARD_SPEC: case BAG_SUPER_REPEL: case BAG_MAX_REPEL:
    case BAG_DIRE_HIT: case BAG_X_ATTACK: case BAG_X_DEFEND:
    case BAG_X_SPEED: case BAG_X_SP_ATK: case BAG_KINGS_ROCK:
    case BAG_AMULET_COIN: case BAG_CLEANSE_TAG: case BAG_MYSTIC_WATER:
    case BAG_TWISTEDSPOON: case BAG_BLACK_BELT_I: case BAG_BLACKGLASSES:
    case BAG_PINK_BOW: case BAG_SMOKE_BALL: case BAG_NEVERMELTICE:
    case BAG_MAGNET: case BAG_EVERSTONE: case BAG_SPELL_TAG:
    case BAG_MIRACLE_SEED: case BAG_LUCKY_EGG: case BAG_CHARCOAL:
    case BAG_SCOPE_LENS: case BAG_METAL_COAT: case BAG_DRAGON_SCALE:
    case BAG_LIGHT_BALL: case BAG_NORMAL_BOX: case BAG_GORGEOUS_BOX:
    case BAG_SUN_STONE: case BAG_POLKADOT_BOW: case BAG_UP_GRADE:
    case BAG_SHINY_STONE: case BAG_ICE_STONE: case BAG_BLK_AUGURITE:
    case BAG_PEAT_BLOCK: case BAG_SWEET_APPLE: case BAG_TART_APPLE:
    case BAG_SYRUPY_APPLE: case BAG_GALAR_CUFF: case BAG_GALAR_WREATH:
    case BAG_HOLY_ARMOR: case BAG_CURSED_ARMOR: case BAG_PRISM_SCALE:
    case BAG_RAZOR_FANG: case BAG_LINKING_CORD: case BAG_SOUL_DEW:
    case BAG_MIRROR_HERB: case BAG_X_SP_DEF: case BAG_LEADER_CREST:
    case BAG_GRASSY_BLOCK: case BAG_FIERY_BLOCK: case BAG_CHILLY_BLOCK:
    case BAG_ZAPPY_BLOCK: case BAG_LOVELY_BLOCK: case BAG_CRUNCHYBLOCK:
    case BAG_AURORA_ORB: case BAG_X_EVADE: case BAG_LURE:
    case BAG_SUPER_LURE: case BAG_MAX_LURE: case BAG_MELTAN_CANDY:
    case BAG_ABILITY_SHIELD: case BAG_BINDING_BAND: case BAG_CLEAR_AMULET:
    case BAG_COVERT_CLOAK: case BAG_EJECT_BUTTON: case BAG_FLAME_ORB:
    case BAG_FLOAT_STONE: case BAG_LIFE_ORB: case BAG_LIGHT_CLAY:
    case BAG_LOADED_DICE: case BAG_METRONOME_I: case BAG_PROTECTIVE_PADS:
    case BAG_PUNCHING_GLOVE: case BAG_THROAT_SPRAY: case BAG_TOXIC_ORB:
    case BAG_ANTIDOTE: case BAG_BURN_HEAL: case BAG_ICE_HEAL:
    case BAG_AWAKENING: case BAG_PARLYZ_HEAL: case BAG_FULL_RESTORE:
    case BAG_MAX_POTION: case BAG_HYPER_POTION: case BAG_SUPER_POTION:
    case BAG_POTION: case BAG_MAX_ELIXIR: case BAG_HP_UP:
    case BAG_PROTEIN: case BAG_IRON: case BAG_CARBOS:
    case BAG_CALCIUM: case BAG_RARE_CANDY: case BAG_FULL_HEAL:
    case BAG_REVIVE: case BAG_MAX_REVIVE: case BAG_FRESH_WATER:
    case BAG_SODA_POP: case BAG_LEMONADE: case BAG_PP_UP:
    case BAG_ETHER: case BAG_MAX_ETHER: case BAG_ELIXIR:
    case BAG_MOOMOO_MILK: case BAG_RAGECANDYBAR: case BAG_ENERGYPOWDER:
    case BAG_ENERGY_ROOT: case BAG_HEAL_POWDER: case BAG_REVIVAL_HERB:
    case BAG_ZINC: case BAG_BERRY_JUICE: case BAG_SACRED_ASH:
    case BAG_PP_MAX: case BAG_PEWTER_ARARE: case BAG_SEVENTH_HEAVEN:
    case BAG_HARDY_MINT: case BAG_DOCILE_MINT: case BAG_BASHFUL_MINT:
    case BAG_QUIRKY_MINT: case BAG_ABILITY_UP: case BAG_PINK_CURE:
    case BAG_EXP_CANDY_XS: case BAG_EXP_CANDY_S: case BAG_EXP_CANDY_M:
    case BAG_EXP_CANDY_L: case BAG_EXP_CANDY_XL: case BAG_ABILITY_PLUS:
    case BAG_NUGGET: case BAG_SILVER_LEAF: case BAG_GOLD_LEAF:
    case BAG_TINYMUSHROOM: case BAG_BIG_MUSHROOM: case BAG_SLOWPOKETAIL:
    case BAG_PEARL: case BAG_BIG_PEARL: case BAG_STARDUST:
    case BAG_STAR_PIECE: case BAG_BRICK_PIECE: case BAG_HEART_SCALE:
    case BAG_BLUE_SHARD: case BAG_GREEN_SHARD: case BAG_RED_SHARD:
    case BAG_YELLOW_SHARD: case BAG_BALMMUSHROOM: case BAG_COMET_SHARD:
    case BAG_PEARL_STRING: case BAG_BEACH_GLASS: case BAG_PRETTY_SHELL:
    case BAG_TINY_BAMBOO: case BAG_BIG_BAMBOO: case BAG_SPIDER_SILK:
    case BAG_ANCIENT_VASE: case BAG_ANCIENT_CUP: case BAG_ANCIENT_JAR:
    case BAG_CLAY_SHARD: case BAG_HUGE_CRYSTAL: case BAG_LARGE_JADE:
    case BAG_BIG_EMERALD: case BAG_GIANT_RUBY: case BAG_BIG_SAPPHIRE:
    case BAG_BIG_AMETHYST: case BAG_HUGE_TOPAZ: case BAG_LARGE_GARNET:
    case BAG_GIANT_ONYX: case BAG_HUGE_DIAMOND: case BAG_SILVER_CAP:
    case BAG_GOLD_CAP: case BAG_GOLD_DUST: case BAG_LEGACY_GOLD_STATUE:
    case BAG_HONEY: case BAG_SWEET_HONEY: case BAG_CANDYTRUFFLE:
    case BAG_LUMINOUS_MOSS: case BAG_ABSORB_BULB: case BAG_CELL_BATTERY:
    case BAG_SNOWBALL: case BAG_ADRENALINE_ORB: case BAG_BLACK_SLUDGE:
    case BAG_SHELL_BELL:
        return 30;
    case BAG_LUCKY_PUNCH: case BAG_EVIOLITE: case BAG_ICY_ROCK:
        return 40;
    case BAG_SHARP_BEAK: case BAG_DUBIOUS_DISC: case BAG_EJECT_PACK:
        return 50;
    case BAG_LEEK: case BAG_MACHO_BRACE: case BAG_DAMP_ROCK:
    case BAG_HEAT_ROCK: case BAG_ROCKY_HELMET: case BAG_TERRAIN_EXTENDER:
    case BAG_UTILITY_UMBRELLA:
        return 60;
    case BAG_POISON_BARB: case BAG_DRAGON_FANG: case BAG_POWER_ANKLET:
    case BAG_POWER_BAND: case BAG_POWER_BELT: case BAG_POWER_BRACER:
    case BAG_POWER_LENS: case BAG_POWER_WEIGHT:
        return 70;
    case BAG_QUICK_CLAW: case BAG_DUSK_STONE: case BAG_DAWN_STONE:
    case BAG_ELECTIRIZER: case BAG_MAGMARIZER: case BAG_PROTECTOR:
    case BAG_OVAL_STONE: case BAG_RAZOR_CLAW: case BAG_ASSAULT_VEST:
    case BAG_BLUNDER_POLICY: case BAG_HEAVY_DUTY_BOOTS: case BAG_SAFETY_GOGGLES:
    case BAG_STICKY_BARB: case BAG_WEAKNESS_POLICY:
        return 80;
    case BAG_THICK_CLUB: case BAG_GRIP_CLAW:
        return 90;
    case BAG_HARD_STONE: case BAG_ROOM_SERVICE: case BAG_RARE_BONE:
        return 100;
    case BAG_IRON_BALL: case BAG_BIG_NUGGET:
        return 130;
    default:return 0;
    }
}
static bool can_fling(const Battle *b,int s) {
    int id=b->mon[s].item;
    return !b->effect[s].embargo && !suspended(b,s) && fling_power(id) && !bound_item(b,s) &&
           !(berry(id) && nervous(b,s));
}
static void fling_effect(Battle *b,int s,int d) {
    int id=b->item;
    if (berry(id)) {
        record_cud_chew(b,d,id);
        berry_effect(b,d,id,true);
        return;
    }
    if (use_herb(b,d,id)) return;
    if (defense_ability(b,s,d)==BD_SHIELD_DUST || has_item(b,d,BAG_COVERT_CLOAK)) return;
    switch (id) {
    case BAG_MAGIC_POWDER:
        b->effect[d].type[0]=b->effect[d].type[1]=BD_PSYCHIC_TYPE;
        note(b,d,"became Psychic type!");
        break;
    case BAG_KINGS_ROCK: case BAG_RAZOR_FANG: flinch(b,s,d); break;
    case BAG_AURORA_ORB: inflict(b,s,d,BS_FREEZE,false); break;
    case BAG_FLAME_ORB: inflict(b,s,d,BS_BURN,false); break;
    case BAG_TOXIC_ORB: inflict(b,s,d,BS_POISON|BS_TOXIC,false); break;
    case BAG_POISON_BARB: inflict(b,s,d,BS_POISON,false); break;
    case BAG_LIGHT_BALL: inflict(b,s,d,BS_PARALYSIS,false); break;
    }
}

// PickupAbilityItemTables contains seven distinct post-battle tables.
typedef struct { uint8_t weight; uint16_t item; } Prize;
static int lottery(Battle *b,const Prize *list) {
    if (!chance(b,10)) return 0;
    int n=pick(b,100);
    while (n>=list->weight) n-=(list++)->weight;
    return list->item;
}
static int pickup(Battle *b,int id) {
    switch (id) {
    case BD_PICKUP: {
        static const Prize list[]={
            {30,BAG_SUPER_POTION},{10,BAG_ULTRA_BALL},{10,BAG_FULL_HEAL},
            {10,BAG_FULL_RESTORE},{10,BAG_NUGGET},{10,BAG_REVIVE},
            {10,BAG_RARE_CANDY},{5,BAG_PROTEIN},{4,BAG_PP_UP},
            {1,BAG_KINGS_ROCK},
        };
        return lottery(b,list);
    }
    case BD_HONEY_GATHER: {
        static const Prize list[]={
            {70,BAG_HONEY},{25,BAG_SWEET_HONEY},{5,BAG_CANDYTRUFFLE},
        };
        return lottery(b,list);
    }
    case BD_HARVEST: {
        static const Prize list[]={
            {20,BAG_ORAN_BERRY},{20,BAG_SITRUS_BERRY},{10,BAG_CHERI_BERRY},
            {10,BAG_CHESTO_BERRY},{10,BAG_PECHA_BERRY},{10,BAG_RAWST_BERRY},
            {10,BAG_ASPEAR_BERRY},{5,BAG_PERSIM_BERRY},{4,BAG_LEPPA_BERRY},
            {1,BAG_LUM_BERRY},
        };
        return lottery(b,list);
    }
    case BD_GOOD_AS_GOLD: {
        static const Prize list[]={
            {40,BAG_GOLD_LEAF},{30,BAG_GOLD_DUST},{20,BAG_NUGGET},
            {7,BAG_GOLD_CAP},{3,BAG_BIG_NUGGET},
        };
        return lottery(b,list);
    }
    case BD_FLOWER_GIFT: {
        static const Prize list[]={
            {4,BAG_LONELY_MINT},{4,BAG_ADAMANT_MINT},{4,BAG_NAUGHTY_MINT},
            {4,BAG_BRAVE_MINT},{4,BAG_BOLD_MINT},{4,BAG_IMPISH_MINT},
            {4,BAG_LAX_MINT},{4,BAG_RELAXED_MINT},{4,BAG_MODEST_MINT},
            {4,BAG_MILD_MINT},{4,BAG_RASH_MINT},{4,BAG_QUIET_MINT},
            {4,BAG_CALM_MINT},{4,BAG_GENTLE_MINT},{4,BAG_CAREFUL_MINT},
            {4,BAG_SASSY_MINT},{4,BAG_TIMID_MINT},{4,BAG_HASTY_MINT},
            {4,BAG_JOLLY_MINT},{4,BAG_NAIVE_MINT},{4,BAG_SERIOUS_MINT},
            {4,BAG_HARDY_MINT},{4,BAG_DOCILE_MINT},{4,BAG_BASHFUL_MINT},
            {4,BAG_QUIRKY_MINT},
        };
        return lottery(b,list);
    }
    case BD_POWER_OF_ALCHEMY: {
        static const Prize list[]={
            {40,BAG_SILVER_LEAF},{30,BAG_GOLD_LEAF},{4,BAG_CALCIUM},
            {4,BAG_CARBOS},{4,BAG_IRON},{4,BAG_HP_UP},
            {4,BAG_ZINC},{4,BAG_PROTEIN},{2,BAG_NUGGET},
            {2,BAG_PP_UP},{1,BAG_PP_MAX},{1,BAG_ABILITY_UP},
        };
        return lottery(b,list);
    }
    case BD_CURIOUS_MEDICINE: {
        static const Prize list[]={
            {25,BAG_POTION},{15,BAG_SUPER_POTION},{15,BAG_ETHER},
            {10,BAG_HYPER_POTION},{10,BAG_FULL_HEAL},{5,BAG_MAX_POTION},
            {5,BAG_MAX_ETHER},{5,BAG_FULL_RESTORE},{5,BAG_ELIXIR},
            {4,BAG_MAX_ELIXIR},{1,BAG_ABILITY_UP},
        };
        return lottery(b,list);
    }
    default:return 0;
    }
}
static void prizes(Battle *b) {
    if (b->tournament || (b->result!=BATTLE_WON && b->result!=BATTLE_CAUGHT)) {
        b->money=0;
        return;
    }
    // CheckWildDropItem rolls independently for both original species in
    // partner encounters. A full pocket skips this optional drop.
    if (!b->trainer && b->bag) for (int s=1;s<POS;s+=2) {
        int id=party_species(s==WILD?&b->wild:&b->wild_partner);
        const BdSpecies *base=bd_species(id);
        if (!base || !base->drop || !chance(b,id==BD_MELTAN?1:10)) continue;
        if (bag_add(b->bag,base->drop,1))
            queue(b,BE_FIELD,PLAYER,DROP,0,base->drop,"found an item!");
    }
    for (int i=0;i<party_count(b->party);i++) {
        PartyMon *p=party_at(b->party,i);
        if (p->bytes[PM_FORM]&PARTY_EGG) continue;
        BattleMon m;
        party_read(p,&m);
        if (m.ability==BD_COIN_COLLECTOR) {
            b->coins=min_i(999,b->coins+1+pick(b,50));
            queue(b,BE_FIELD,PLAYER,0,i,0,"Found Gimmighoul Coins!");
        }
        int id=m.item?0:pickup(b,m.ability);
        if (!id) continue;
        party_set_item(p,id);
        int s=position(b,PLAYER,i);
        if (s>=0) b->mon[s].item=id;
        queue(b,BE_FIELD,PLAYER,ITEM,i,id,"found an item!");
    }
}
