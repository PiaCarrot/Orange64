// data/trainers/attributes.asm. All 106 classes use CONTEXT_USE.
// SWITCH_SOMETIMES is the default. The first entry is an unclassified
// external trainer (custom or test parties), with no discretionary swaps.
enum {
    T_BASIC=1, T_SETUP=2, T_TYPES=4, T_SMART=8, T_OFFENSIVE=16,
    T_OPPORTUNIST=32, T_AGGRESSIVE=64, T_CAUTIOUS=128, T_STATUS=256,
    T_RISKY=512, T_STALL=1024, T_OFTEN=2048, T_FIXED=4096, T_GYM=8192
};
static const uint16_t trainer_flags[]={
    T_BASIC|T_TYPES|T_SMART|T_STATUS|T_FIXED,
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_FIXED|T_GYM, // 1 CISSY
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 2 RUDY
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_FIXED|T_GYM, // 3 DANNY
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 4 LUANA
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 5 DRAKE
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 6 JASMINE
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 7 CHUCK
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 8 CLAIR
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 9 RIVAL1
    T_BASIC|T_AGGRESSIVE|T_STATUS, // 10 POKEMON_PROF
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 11 WILL
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 12 CAL
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 13 BRUNO
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 14 KAREN
    T_BASIC|T_TYPES|T_SMART|T_STATUS|T_RISKY|T_STALL|T_GYM, // 15 KOGA
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 16 CHAMPION
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 17 BROCK
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 18 MISTY
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 19 LT_SURGE
    T_BASIC|T_SETUP|T_TYPES|T_STATUS|T_RISKY, // 20 SCIENTIST
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 21 ERIKA
    T_BASIC|T_STATUS, // 22 YOUNGSTER
    T_BASIC|T_SETUP|T_TYPES|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_OFTEN, // 23 SCHOOLBOY
    T_BASIC|T_TYPES|T_OFFENSIVE|T_OPPORTUNIST|T_STATUS, // 24 BIRD_KEEPER
    T_BASIC|T_CAUTIOUS|T_STATUS|T_OFTEN, // 25 LASS
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 26 JANINE
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 27 COOLTRAINERM
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 28 COOLTRAINERF
    T_BASIC|T_TYPES|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS, // 29 BEAUTY
    T_BASIC|T_SETUP|T_OFFENSIVE|T_AGGRESSIVE|T_STATUS, // 30 POKEMANIAC
    T_BASIC|T_SETUP|T_TYPES|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 31 GRUNTM
    T_BASIC|T_SETUP|T_AGGRESSIVE|T_STATUS, // 32 GENTLEMAN
    T_BASIC|T_SETUP|T_TYPES|T_STATUS|T_RISKY, // 33 SKIER
    T_BASIC|T_OPPORTUNIST|T_AGGRESSIVE|T_STATUS, // 34 TEACHER
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 35 SABRINA
    T_BASIC|T_SETUP|T_STATUS, // 36 BUG_CATCHER
    T_BASIC|T_TYPES|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_OFTEN, // 37 FISHER
    T_BASIC|T_SETUP|T_TYPES|T_OFFENSIVE|T_STATUS, // 38 SWIMMERM
    T_BASIC|T_SETUP|T_TYPES|T_CAUTIOUS|T_STATUS, // 39 SWIMMERF
    T_BASIC|T_OFFENSIVE|T_OPPORTUNIST|T_STATUS, // 40 SAILOR
    T_BASIC|T_TYPES|T_SMART|T_STATUS, // 41 SUPER_NERD
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 42 RIVAL2
    T_BASIC|T_SETUP|T_TYPES|T_CAUTIOUS|T_STATUS, // 43 GUITARIST
    T_BASIC|T_OFFENSIVE|T_STATUS, // 44 HIKER
    T_BASIC|T_TYPES|T_STATUS|T_RISKY, // 45 BIKER
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 46 BLAINE
    T_BASIC|T_OFFENSIVE|T_CAUTIOUS|T_STATUS, // 47 BURGLAR
    T_BASIC|T_SETUP|T_OFFENSIVE|T_OPPORTUNIST|T_STATUS, // 48 FIREBREATHER
    T_BASIC|T_TYPES|T_SMART|T_STATUS, // 49 JUGGLER
    T_BASIC|T_OFFENSIVE|T_STATUS|T_RISKY, // 50 BLACKBELT_T
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 51 EXECUTIVEM
    T_BASIC|T_TYPES|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS, // 52 PSYCHIC_T
    T_BASIC|T_CAUTIOUS|T_STATUS, // 53 PICNICKER
    T_BASIC|T_CAUTIOUS|T_STATUS, // 54 CAMPER
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 55 EXECUTIVEF
    T_BASIC|T_SETUP|T_TYPES|T_CAUTIOUS|T_STATUS|T_RISKY, // 56 SAGE
    T_BASIC|T_SETUP|T_TYPES|T_CAUTIOUS|T_STATUS|T_RISKY, // 57 MEDIUM
    T_BASIC|T_TYPES|T_OPPORTUNIST|T_STATUS, // 58 BOARDER
    T_BASIC|T_TYPES|T_SMART|T_STATUS, // 59 POKEFANM
    T_BASIC|T_TYPES|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS, // 60 KIMONO_GIRL
    0|T_OFTEN, // 61 TWINS
    T_BASIC|T_TYPES|T_SMART|T_STATUS, // 62 POKEFANF
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 63 RED
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 64 BLUE
    T_BASIC|T_TYPES|T_OPPORTUNIST|T_STATUS, // 65 OFFICER
    T_BASIC|T_TYPES|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 66 GRUNTF
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 67 LORELEI1
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 68 LORELEI2
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 69 LORELEI3
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 70 TRACEY1
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 71 CROSS1
    T_BASIC|T_SETUP|T_STATUS, // 72 BUG_CATCHER_F
    T_BASIC|T_SETUP|T_STATUS, // 73 ATHLETE
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 74 BUTCH
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 75 CASSIDY
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 76 BUTCHCASSIDY
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 77 LOOKER
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 78 JESSIE
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY|T_FIXED, // 79 JAMES
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 80 JESSIEJAMES
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 81 MAYOR
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 82 YELLOW
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 83 FLINT
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 84 CYAN_M
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 85 CYAN_F
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 86 LACKEY
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 87 CROOK
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 88 RAYMOND
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 89 MAIZIE
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 90 LAWRENCE
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 91 IMAKUNI
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_OPPORTUNIST|T_CAUTIOUS|T_STATUS|T_RISKY, // 92 IMAKUNINEO
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 93 IMAKUNI_SLOW
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 94 GREEN
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 95 MYSTICALMAN
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY, // 96 LINK_KRIS
    T_BASIC|T_SETUP|T_TYPES|T_STATUS|T_RISKY, // 97 SIGHTSEERM
    T_BASIC|T_SETUP|T_TYPES|T_STATUS|T_RISKY, // 98 SIGHTSEERF
    T_BASIC|T_SETUP|T_TYPES|T_OFFENSIVE|T_STATUS, // 99 DIVER_MALE
    T_BASIC|T_SETUP|T_TYPES|T_CAUTIOUS|T_STATUS, // 100 DIVER_FEMALE
    T_BASIC|T_SETUP|T_TYPES|T_STATUS, // 101 NASTINA
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_CAUTIOUS|T_STATUS, // 102 GEETA
    T_BASIC|T_SETUP|T_TYPES|T_SMART|T_CAUTIOUS|T_STATUS, // 103 KUKUI
    T_BASIC|T_SETUP|T_TYPES|T_STATUS, // 104 MODEL
    T_BASIC|T_CAUTIOUS|T_STATUS|T_OFTEN, // 105 LASS_NAVEL
    T_BASIC|T_SETUP|T_SMART|T_AGGRESSIVE|T_CAUTIOUS|T_STATUS|T_RISKY|T_GYM, // 106 AGATHA
};

static int trainer_profile(const Battle *b,int s) {
    unsigned id=b->trainer_class[b->trainer_split && s==3];
    return trainer_flags[id<sizeof(trainer_flags)/sizeof(*trainer_flags)?id:0];
}
// Trainers use their own two item entries. Never borrow, debit, or
// temporarily insert a trainer's item in the player's physical Bag.
static int trainer_healing(int item) {
    const BagItem *data=bag_item(item);
    if (!data || !data->battle_menu) return 0;
    if (item==BAG_FULL_RESTORE || item==BAG_MAX_POTION) return 999;
    // EnemyUsedSuperPotion and EnemyUsedHyperPotion still use 50/200,
    // whereas the player's Bag has separate 60/120 manual use values.
    return data->effect==BAG_FX_RESTORE_HP?data->param:0;
}
static bool policy_item(Battle *b,int s,int id) {
    const BattleMon *m=b->mon+s;
    const BattleEffects *e=b->effect+s;
    if (trainer_healing(id) && m->hp*2<=m->max_hp &&
        (m->hp*4<=m->max_hp || byte_roll(b)<50)) return true;
    if (id==BAG_FULL_HEAL || id==BAG_FULL_RESTORE) {
        if ((m->status&BS_TOXIC) && e->toxic_turn>=4 && byte_roll(b)<128) return true;
        return (m->status&(BS_FREEZE|BS_SLEEP))!=0;
    }
    int stat_index=x_stat(id);
    return !e->turns && ((stat_index>=0 && can_raise(b,s,stat_index)) ||
        id==BAG_DIRE_HIT || id==BAG_GUARD_SPEC) && pick(b,2);
}

static bool trainer_item(Battle *b,int s) {
    // ai/items.asm walks AI_Items first and checks both slots for each
    // entry. Two identical potions therefore get only one roll each turn.
    static const uint16_t order[]={
        BAG_FULL_RESTORE,BAG_MAX_POTION,BAG_HYPER_POTION,BAG_SUPER_POTION,
        BAG_POTION,BAG_X_ACCURACY,BAG_FULL_HEAL,BAG_GUARD_SPEC,BAG_DIRE_HIT,
        BAG_X_ATTACK,BAG_X_DEFEND,BAG_X_SPEED,BAG_X_SP_ATK,BAG_X_SP_DEF
    };
    const BattleEffects *e=b->effect+s;
    int other=partner(s);
    if ((b->ready&bit(other)) && b->choice[other].action==BATTLE_ITEM) return false;
    if (e->embargo || e->recharging || forced_move(e)) return false;
    if (!b->trainer_items[0] && !b->trainer_items[1]) return false;
    for (unsigned i=0;i<sizeof(order)/sizeof(*order);i++) {
        int id=order[i],slot=b->trainer_items[0]==id?0:1;
        if (b->trainer_items[slot]!=id || !policy_item(b,s,id)) continue;
        b->choice[s]=(BattleChoice){.action=BATTLE_ITEM,.item=id,.slot=slot,.target=s,.priority=9};
        return true;
    }
    return false;
}
static void apply_trainer_item(Battle *b,int s) {
    BattleChoice *c=b->choice+s;
    int id=c->item;
    b->trainer_items[c->slot]=0;
    BattleEffects *e=b->effect+s;
    e->fury=e->protect_chain=e->bide=0;
    e->rage=false;
    item_note(b,s,id,"was used!");
    if (id==BAG_FULL_HEAL || id==BAG_FULL_RESTORE) {
        clear_status(b,s);
        reset_confusion(b->effect+s);
    }
    int n=trainer_healing(id),which=x_stat(id);
    if (n) heal(b,s,HEAL_DRAIN,n);
    if (which>=0) boost(b,s,which,2);
    if (id==BAG_DIRE_HIT) b->effect[s].focus=true;
    if (id==BAG_GUARD_SPEC) b->team[1].mist=5;
}

static int switch_matchup(const uint8_t types[2],int attack) {
    int f=bd_matchup(attack,types[0]);
    return types[0]==types[1]?f:f*bd_matchup(attack,types[1])/10;
}
// FindMonInOTPartyToSwitchIntoBattle ranks the reserve's move types
// against the player's two active types. PP is immaterial to this pass.
// Keep party order for ties unless every eligible reserve is vulnerable.
static int trainer_replacement(Battle *b,int s,int first) {
    int d=foe(b,s);
    if (first<0 || (trainer_profile(b,s)&T_FIXED) || !alive(b,d)) return first;
    int neutral=-1,n=0;
    uint8_t weak[PARTY_CAPACITY];
    const BattleEffects *target=b->effect+d;
    for (int i=first;i<party_count(b->enemy);i++) {
        if (b->trainer_split && (i>=b->trainer_split)!=(s==3)) continue;
        if (!available(b,1,i)) continue;
        BattleMon m;
        party_read(party_peek(b->enemy,i),&m);
        const BdSpecies *sp=bd_species(m.species);
        bool exposed=switch_matchup(sp->type,target->type[0])>10 ||
                     switch_matchup(sp->type,target->type[1])>10;
        bool hits=false;
        for (int j=0;j<FOUR && m.move[j];j++) {
            const BdMove *move=bd_move(m.move[j]);
            if (move && type_factor(b,s,d,move,move->type)>10) { hits=true; break; }
        }
        if (hits && !exposed) return i;
        if (hits==exposed && neutral<0) neutral=i;
        weak[n++]=i;
    }
    return neutral>=0?neutral:n?weak[pick(b,n)]:first;
}
// CheckPlayerMoveTypeMatchups uses only revealed move IDs. In particular
// it cannot inspect a player's incoming command or the PP behind it.
static int switch_coverage(const uint16_t moves[FOUR],const uint8_t types[2]) {
    int best=0;
    for (int i=0;i<FOUR && moves[i];i++) {
        const BdMove *m=bd_move(moves[i]);
        // GetMoveTypeIfDamaging checks the base power byte. A fixed-damage
        // move with power 1 participates, one with power 0 does not.
        if (m && m->power) best=max_i(best,switch_matchup(types,m->type));
        if (best>10) break;
    }
    return best>10?1:best==10?0:best?-1:-2;
}
static int switch_score(const Battle *b,int s,int d) {
    const uint8_t *player=b->effect[d].type,*enemy=b->effect[s].type;
    const uint16_t *observed=b->revealed[d/2];
    int score=10+switch_coverage(b->mon[s].move,player);
    if (observed[0]) return score-switch_coverage(observed,enemy);
    if (switch_matchup(enemy,player[0])>10) score--;
    if (player[0]!=player[1] && switch_matchup(enemy,player[1])>10) score--;
    return score;
}
// CheckAbleToSwitch returns a party slot with a light, medium or emergency
// preference. Keep the source party order for equal candidates. Both
// trainers choose against the player facing them in a double battle.
static int switch_candidate(const Battle *b,int s,int *preference) {
    int d=foe(b,s),ally=partner(s);
    bool dying=b->effect[s].perish==1;
    int score=dying?0:switch_score(b,s,d);
    if (score>=11) return -1;
    const BdMove *last=bd_move(b->counter_move[d/2]);
    const uint8_t *player=b->effect[d].type;
    bool known=last && last->power;
    int first=-1,safe=-1,neutral=-1;
    bool saw_immunity=false;
    for (int i=0;i<party_count(b->enemy);i++) {
        if (b->trainer_split && (i>=b->trainer_split)!=(s==3)) continue;
        if ((b->ready&bit(ally)) && b->choice[ally].action==BATTLE_SWITCH &&
            b->choice[ally].slot==i) continue;
        if (!available(b,1,i)) continue;
        if (first<0) first=i;
        BattleMon m;
        party_read(party_peek(b->enemy,i),&m);
        const uint8_t *types=bd_species(m.species)->type;
        int danger=known?switch_matchup(types,last->type):
            max_i(switch_matchup(types,player[0]),switch_matchup(types,player[1]));
        int reply=switch_coverage(m.move,player);
        // An immune replacement only needs one HP. A neutral reply is
        // enough when the current matchup is losing. This path has
        // precedence over ordinary replacements, even when it rejects.
        if (!dying && known && !danger) {
            saw_immunity=true;
            if (reply>0) { *preference=score<10?2:1; return i; }
            if (!reply && neutral<0) neutral=i;
        }
        if (safe<0 && m.hp*4>=m.max_hp && danger<=10 && reply>0) safe=i;
    }
    if (dying) { *preference=3; return safe>=0?safe:first; }
    if (score>=10) return -1;
    *preference=1;
    return saw_immunity?neutral:safe;
}
static bool trainer_switch(Battle *b,int s,int policy) {
    const BattleEffects *e=b->effect+s;
    if ((policy&T_FIXED) || forced_move(e) || e->recharging || !can_switch(b,s)) return false;
    int preference=0,slot=switch_candidate(b,s,&preference);
    if (slot<0) return false;
    // SwitchOften and SwitchSometimes use the high end of the byte roll
    // for Perish Song and the low end for the two ordinary preferences.
    static const uint8_t limit[][4]={{0,50,128,50},{0,128,200,10}};
    bool below=byte_roll(b)<limit[!!(policy&T_OFTEN)][preference];
    if (below==(preference==3)) return false;
    b->choice[s]=(BattleChoice){.action=BATTLE_SWITCH,.slot=slot,.target=s,.priority=8};
    return true;
}
static bool trainer_immunity(const Battle *b,int s,int d,const BdMove *m,int type,int factor) {
    int ab=defense_ability(b,s,d);
    return !factor || (type==BD_GROUND && !grounded(b,d) &&
        (ab==BD_LEVITATE || has_item(b,d,BAG_AIR_BALLOON) || b->effect[d].magnet)) ||
        (priority(b,s,m)>0 && team(s)!=team(d) && (defended_by(b,s,d,BD_ARMOR_TAIL) ||
        (terrain_grounded(b,d) && b->terrain==BT_PSYCHIC))) ||
        (ab==BD_WONDER_GUARD && factor<=10 && m->id!=BD_STRUGGLE) ||
        ((ab==BD_VOLT_ABSORB || ab==BD_MOTOR_DRIVE || ab==BD_LIGHTNINGROD) && type==BD_ELECTRIC) ||
        ((ab==BD_WATER_ABSORB || ab==BD_STORM_DRAIN || ab==BD_DRY_SKIN) && type==BD_WATER) ||
        (ab==BD_FLASH_FIRE && type==BD_FIRE) || (ab==BD_SAP_SIPPER && type==BD_GRASS) ||
        (ab==BD_BULLETPROOF && move_flag(m,BD_MOVE_BULLET)) ||
        ((ab==BD_SOUNDPROOF || ab==BD_CACOPHONY) && move_flag(m,BD_MOVE_SOUND)) ||
        (ab==BD_TELEPATHY && team(s)==team(d));
}
// EstimateAIMoveDamage uses battle damage without activating the defender's
// item. No critical, random damage roll or live command is exposed to the AI.
static int estimate(const Battle *b,int s,int d,const BdMove *m) {
    if (!alive(b,d) || m->category==BD_STATUS) return 0;
    const BattleMon *a=b->mon+s;
    int type=move_type(b,s,m),factor=type_factor(b,s,d,m,type);
    if (trainer_immunity(b,s,d,m,type,factor)) return 0;
    if ((m->id==BD_FAKE_OUT && b->effect[s].turns) ||
        (m->id==BD_SNORE && !(a->status&BS_SLEEP)) ||
        (m->id==BD_SPIT_UP && !b->effect[s].stockpile) ||
        (m->effect==BD_EFFECT_FUTURE_SIGHT && b->future[future_slot(s)]) ||
        (m->effect==BD_EFFECT_SELFDESTRUCT && damp_blocks(b,s)) ||
        (m->id==BD_DREAM_EATER && !(b->mon[d].status&BS_SLEEP)) ||
        (m->id==BD_FLING && !can_fling(b,s)) ||
        (m->id==BD_NATURAL_GIFT && !can_gift(b,s)))
        return 0;
    const BattleMon *v=b->mon+d;
    switch (m->effect) {
    case BD_EFFECT_STATIC_DAMAGE:return m->id==BD_DRAGON_RAGE?40:20;
    case BD_EFFECT_LEVEL_DAMAGE:case BD_EFFECT_PSYWAVE:return a->level;
    case BD_EFFECT_SUPER_FANG:return max_i(1,v->hp/2);
    case BD_EFFECT_ENDEAVOR:return max_i(0,v->hp-a->hp);
    case BD_EFFECT_OHKO:return ohko_accuracy(b,s,d,m) && defense_ability(b,s,d)!=BD_STURDY?
        v->hp:0;
    }
    Strike x={.actor=s,.target=d,.type=type,.category=m->category,.factor=factor,
        .rolled=m->id==BD_MAGNITUDE?70:m->id==BD_PRESENT?60:m->power,.item=a->item,
        .preview=true,.hit=1,.spread=(m->target==BD_MOVE_TARGET_ALL_OTHERS ||
        m->target==BD_MOVE_TARGET_BOTH_FOES) && population(targets(b,s,m))>1};
    if (m->id==BD_SHELL_SIDE_ARM && stat(b,s,ATK,false)*stat(b,d,SPD,false)>
        stat(b,s,SPA,false)*stat(b,d,DEF,false)) x.category=BD_PHYSICAL;
    int n=rollout_damage(b,s,m,base_damage(b,m,&x));
    n=after_variation(b->effect+d,m->id,before_variation(b->effect+d,m->id,n));
    switch (m->effect) {
    case BD_EFFECT_DOUBLE_HIT:case BD_EFFECT_DOUBLE_HIT_FLINCH:case BD_EFFECT_POISON_MULTI_HIT:
        n*=2;break;
    case BD_EFFECT_MULTI_HIT:
        n*=ability(b,s)==BD_SKILL_LINK?5:has_item(b,s,BAG_LOADED_DICE)?4:3;break;
    case BD_EFFECT_TRIPLE_KICK:case BD_EFFECT_BEAT_UP: {
        int count=m->id==BD_BEAT_UP?beat_up(b,s,0):3;
        if (!count) return 0;
        for (x.hit=2;x.hit<=count;x.hit++) n+=base_damage(b,m,&x);
        break;
    }
    }
    if (m->id==BD_FALSE_SWIPE) n=min_i(n,b->mon[d].hp-1);
    return n;
}
static bool wasted_status(const Battle *b,int s,int d,const BdMove *m) {
    const BattleEffects *e=b->effect+s,*f=b->effect+d;
    const BattleMon *own=b->mon+s,*target=b->mon+d;
    const BattleTeam *ours=b->team+team(s),*theirs=b->team+team(d);
    int status=0;
    switch (m->effect) {
    case BD_EFFECT_SLEEP:case BD_EFFECT_YAWN:status=BS_SLEEP;break;
    case BD_EFFECT_BURN:status=BS_BURN;break;
    case BD_EFFECT_POISON:case BD_EFFECT_TOXIC:status=BS_POISON;break;
    case BD_EFFECT_PARALYZE:
        if (m->id==BD_THUNDER_WAVE && !type_factor(b,s,d,m,BD_ELECTRIC)) return true;
        status=BS_PARALYSIS;break;
    case BD_EFFECT_SPLASH:return m->id!=BD_HELPING_HAND || !alive(b,partner(s));
    case BD_EFFECT_HEAL:case BD_EFFECT_WEATHER_HEAL:return own->hp==own->max_hp;
    case BD_EFFECT_LEECH_SEED:return f->seeded || typed(b,d,BD_GRASS);
    case BD_EFFECT_CONFUSE:return f->confused || safeguard(b,s,d) || defense_ability(b,s,d)==BD_OWN_TEMPO;
    case BD_EFFECT_ATTRACT:return f->infatuated || !opposite(b,s,d);
    case BD_EFFECT_TAUNT:return f->taunt;
    case BD_EFFECT_TORMENT:return f->tormented;
    case BD_EFFECT_DISABLE:return f->disable;
    case BD_EFFECT_ENCORE:return f->encore;
    case BD_EFFECT_FOCUS_ENERGY:return e->focus;
    case BD_EFFECT_REFLECT:return ours->reflect;
    case BD_EFFECT_LIGHT_SCREEN:return ours->light_screen;
    case BD_EFFECT_SAFEGUARD:return ours->safeguard;
    case BD_EFFECT_TAILWIND:return ours->tailwind;
    case BD_EFFECT_SUBSTITUTE:return e->substitute || own->hp*4<=own->max_hp;
    case BD_EFFECT_ENTRY_HAZARD:
        return m->id==BD_SPIKES?theirs->spikes>=3:m->id==BD_TOXIC_SPIKES?
            theirs->toxic_spikes>=2:theirs->stealth_rock;
    case BD_EFFECT_RAIN_DANCE:return b->weather==BW_RAIN;
    case BD_EFFECT_SUNNY_DAY:return b->weather==BW_SUN;
    case BD_EFFECT_SANDSTORM:return b->weather==BW_SAND;
    case BD_EFFECT_STOCKPILE:return e->stockpile==3;
    case BD_EFFECT_SWALLOW:return !e->stockpile || own->hp==own->max_hp;
    case BD_EFFECT_BATON_PASS:return replacement_slot(b,s)<0;
    case BD_EFFECT_TELEPORT:return true; // AI_Redundant always discourages this pivot.
    }
    return status && (target->status || immune_status(b,s,d,status));
}
static int setup_move(int ef) {
    if ((ef>=BD_EFFECT_ATTACK_DOWN && ef<=BD_EFFECT_EVASION_DOWN) ||
        (ef>=BD_EFFECT_ATTACK_DOWN_2 && ef<=BD_EFFECT_EVASION_DOWN_2)) return -1;
    if ((ef>=BD_EFFECT_ATTACK_UP && ef<=BD_EFFECT_EVASION_UP) ||
        (ef>=BD_EFFECT_ATTACK_UP_2 && ef<=BD_EFFECT_EVASION_UP_2)) return 1;
    switch (ef) {
    case BD_EFFECT_MULTI_STAT_UP:case BD_EFFECT_EVO_BOOST:case BD_EFFECT_NO_RETREAT:
    case BD_EFFECT_CALM_MIND:case BD_EFFECT_DRAGON_DANCE:case BD_EFFECT_SP_ATK_UP_3:
    case BD_EFFECT_DEF_SP_DEF_UP:case BD_EFFECT_SP_ATK_AND_ATK_UP:return 1;
    }
    return 0;
}
#include "battle_tactics.inc"

static bool alternative_type(const Battle *b,int s,int type) {
    for (int i=0;i<FOUR;i++) {
        const BdMove *other=bd_move(b->mon[s].move[i]);
        if (other && other->category!=BD_STATUS && other->type!=type && legal_move(b,s,i))
            return true;
    }
    return false;
}
static int score_move(Battle *b,int s,int d,const BdMove *m,int flags,int n,int highest) {
    int score=20;
    const BattleMon *a=b->mon+s;
    bool damage_move=m->category!=BD_STATUS;
    if (!damage_move) {
        if ((flags&(T_BASIC|T_STATUS)) && (wasted_status(b,s,d,m) || redundant(b,s,d,m)))
            score+=10;
        if (flags&T_OFFENSIVE) score+=2;
        int direction=setup_move(m->effect);
        if ((flags&T_SETUP) && direction) {
            if (!b->effect[direction>0?s:d].turns) { if (pick(b,2)) score-=2; }
            else if (!chance(b,12)) score+=2;
        }
    } else {
        if (!n && m->power && (b->doubles || flags)) score+=10;
        if (flags&T_TYPES) {
            int factor=type_factor(b,s,d,m,move_type(b,s,m));
            if (factor>10) score--;
            if (factor<10 && alternative_type(b,s,m->type)) score++;
        }
        // AI_Aggressive penalises weaker ordinary attacks. RecklessMoves
        // and power-0/1 formulas remain eligible alongside the best hit.
        if ((flags&T_AGGRESSIVE) && highest>n && m->power>=2 &&
            m->effect!=BD_EFFECT_SELFDESTRUCT && m->effect!=BD_EFFECT_RAMPAGE &&
            m->effect!=BD_EFFECT_MULTI_HIT && m->effect!=BD_EFFECT_DOUBLE_HIT) score++;
        bool risky=m->effect==BD_EFFECT_SELFDESTRUCT || m->effect==BD_EFFECT_OHKO;
        if ((flags&T_RISKY) && n>b->mon[d].hp &&
            (!risky || (a->hp<a->max_hp && byte_roll(b)>=200))) score-=5;
    }
    if ((flags&T_SMART) && score<30) score+=smart_bias(b,s,d,m,n);
    if ((flags&T_OPPORTUNIST) && (tactic[m->id]&TA_STALL) && 2*a->hp<=a->max_hp &&
        (4*a->hp<=a->max_hp || pick(b,2))) score++;
    if ((flags&T_CAUTIOUS) && b->effect[s].turns && (tactic[m->id]&TA_RESIDUAL) &&
        byte_roll(b)<230) score++;
    if ((flags&T_STALL) && score<30) score+=stall_bias(b,s,d,m);
    // Final overrides in AIScoreMoves, after all trainer scoring layers.
    if (m->id==BD_HELPING_HAND && !alive(b,partner(s))) return 80;
    if (m->id==BD_FLING) return can_fling(b,s)?1+(b->doubles && !n?10:0):80;
    return max_i(1,score);
}
static int expected_ko(const Battle *b,int s) {
    if (!(b->ready&bit(s))) return -1;
    const BattleChoice *c=b->choice+s;
    const BdMove *m=bd_move(c->move);
    int d=c->target;
    if (!m || !m->power || !alive(b,d)) return -1;
    if (m->target!=BD_MOVE_TARGET_SELECTED &&
        !((m->target==BD_MOVE_TARGET_ALL_OTHERS || m->target==BD_MOVE_TARGET_BOTH_FOES) &&
          !alive(b,partner(d)))) return -1;
    return estimate(b,s,d,m)>=b->mon[d].hp?d:-1;
}
// DoublesAIChooseMove evaluates both possible targets. Average spread
// attacks, account for collateral damage, and avoid spending a second
// single-target move on a foe already covered by the ally's command.
static BattleChoice trainer_move(Battle *b,int s,uint8_t slots[4],int count,int flags) {
    int best=1000,n=0,first=foe(b,s),second=partner(first),ally=partner(s);
    int doomed=expected_ko(b,ally);
    BattleChoice choices[8];
    int prediction[4][2]={{0}},peak[2]={0};
    for (int i=0;i<count;i++) for (int j=0;j<=alive(b,second);j++) {
        int x=estimate(b,s,j?second:first,action_move(b,s,slots[i]));
        prediction[i][j]=x;
        peak[j]=max_i(peak[j],x);
    }
    for (int i=0;i<count;i++) {
        const BdMove *m=action_move(b,s,slots[i]);
        bool spread=m->target==BD_MOVE_TARGET_ALL_OTHERS || m->target==BD_MOVE_TARGET_BOTH_FOES;
        bool single=m->target==BD_MOVE_TARGET_SELECTED;
        int score[2],hit[2],num=alive(b,second) && (spread || single ||
            m->target==BD_MOVE_TARGET_RANDOM_FOE)?2:1;
        for (int j=0;j<num;j++) {
            int d=j?second:first;
            hit[j]=prediction[i][j];
            score[j]=score_move(b,s,d,m,flags,hit[j],peak[j]);
            // DoublesAITargetTypes routes spread moves through the
            // single-foe adjustments when only one opposing slot remains.
            // Overkill also discourages status moves aimed at that slot.
            if (b->doubles && (single || (spread && num==1))) {
                if (m->power && hit[j]>=b->mon[d].hp) score[j]=max_i(0,score[j]-2);
                if (doomed==d) score[j]+=10;
            }
        }
        if (!single && num==2) {
            score[0]=(score[0]+score[1])/2-(spread && hit[0] && hit[1]);
            num=1;
        }
        if (m->target==BD_MOVE_TARGET_ALL_OTHERS && alive(b,ally)) {
            int friendly=estimate(b,s,ally,m);
            if (friendly) score[0]+=friendly>=b->mon[ally].hp?10:2;
        }
        for (int j=0;j<num;j++) {
            if (score[j]>best) continue;
            if (score[j]<best) { best=score[j]; n=0; }
            choices[n++]=move_choice(b,s,slots[i],single?(j?second:first):-1,battle_can_mega(b,s));
        }
    }
    return choices[pick(b,n)];
}
static void opposing_choice(Battle *b,int s) {
    int flags=trainer_profile(b,s);
    // The source roster has one Luana gym double (class 4, LUANA1).
    // On turn one Alakazam targets its own Marowak with Magic Powder.
    bool luana=luana_double(b);
    if (b->trainer && !(luana && b->turn==1) &&
        (trainer_switch(b,s,flags) || trainer_item(b,s))) return;
    uint8_t slots[FOUR];
    int count=available_moves(b,s,slots);
    if (luana && b->mon[s].species==BD_ALAKAZAM) {
        int ally=partner(s);
        for (int i=0;i<count;i++) if (b->mon[s].move[slots[i]]==BD_FLING) {
            if (powder_target(b,s)) {
                b->choice[s]=move_choice(b,s,slots[i],ally,false);
                return;
            }
            for (int j=i+1;j<count;j++) slots[j-1]=slots[j];
            count--;
            break;
        }
    }
    if (b->trainer && count && !forced_move(&b->effect[s]) && !b->effect[s].recharging) {
        b->choice[s]=trainer_move(b,s,slots,count,flags);
        return;
    }
    int slot=count?slots[pick(b,count)]:NO_SLOT;
    int d=foe(b,s);
    if (alive(b,partner(d)) && pick(b,2)) d=partner(d);
    const BdMove *m=action_move(b,s,slot);
    unsigned mask=targets(b,s,m);
    b->choice[s]=move_choice(b,s,slot,(mask&bit(d))?d:-1,false);
}
