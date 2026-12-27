// The 16-bit thresholds in data/battle/wobble_probabilities.asm are
// floor(65536 * (x / 255) ^ (3/16)). The final rate 255 bypasses the roll.
static const uint16_t wobble[]={
    0,23187,26405,28491,30070,31355,32445,33397,34243,35008,35707,36350,
    36948,37507,38032,38527,38996,39442,39867,40273,40662,41036,41395,41742,
    42076,42400,42713,43016,43310,43596,43874,44145,44408,44665,44916,45161,
    45400,45634,45863,46086,46306,46521,46731,46938,47141,47340,47535,47727,
    47916,48102,48284,48464,48641,48815,48986,49155,49321,49485,49647,49806,
    49963,50119,50272,50423,50572,50719,50864,51008,51150,51290,51429,51566,
    51701,51835,51967,52098,52228,52356,52483,52608,52733,52856,52977,53098,
    53217,53335,53453,53568,53683,53797,53910,54022,54133,54243,54351,54459,
    54566,54673,54778,54882,54986,55088,55190,55291,55392,55491,55590,55688,
    55785,55881,55977,56072,56167,56260,56353,56446,56537,56628,56719,56809,
    56898,56987,57075,57162,57249,57335,57421,57506,57591,57675,57758,57841,
    57924,58006,58087,58168,58249,58329,58409,58488,58566,58645,58722,58800,
    58877,58953,59029,59105,59180,59255,59329,59403,59477,59550,59622,59695,
    59767,59839,59910,59981,60051,60122,60191,60261,60330,60399,60467,60535,
    60603,60671,60738,60805,60871,60937,61003,61069,61134,61199,61264,61328,
    61392,61456,61520,61583,61646,61708,61771,61833,61895,61956,62018,62079,
    62140,62200,62261,62321,62380,62440,62499,62558,62617,62676,62734,62792,
    62850,62908,62965,63022,63079,63136,63193,63249,63305,63361,63417,63472,
    63527,63582,63637,63692,63746,63800,63854,63908,63962,64015,64069,64122,
    64175,64227,64280,64332,64384,64436,64488,64539,64591,64642,64693,64744,
    64795,64845,64896,64946,64996,65046,65095,65145,65194,65244,65293,65342,
    65390,65439,65487,
};
_Static_assert(sizeof(wobble)/sizeof(*wobble)==255,"shake thresholds");

static bool moon_family(int species) {
    switch (bd_parent_species(species)) {
    case BD_NIDORAN_F:case BD_NIDORINA:case BD_NIDOQUEEN:
    case BD_NIDORAN_M:case BD_NIDORINO:case BD_NIDOKING:
    case BD_CLEFFA:case BD_CLEFAIRY:case BD_CLEFABLE:
    case BD_IGGLYBUFF:case BD_JIGGLYPUFF:case BD_WIGGLYTUFF:return true;
    default:return false;
    }
}
static int capture_rate(const Battle *b,int s,int d,int ball) {
    const BattleMon *m=b->mon+d,*p=b->mon+s;
    int species=b->effect[d].original_species;
    const BdSpecies *base=bd_species(species);
    int n=3*m->max_hp-2*m->hp;
    int rate=base->catch_rate;
    // GetModifiedCaptureRate applies the Ball multiplier to the HP
    // expression before multiplying by the (possibly adjusted) catch rate.
    switch (ball) {
    case BAG_MASTER_BALL:case BAG_PARK_BALL:case BAG_ORIGIN_BALL:
    case BAG_ROCKET_BALL:case BAG_GS_BALL:return 255;
    case BAG_ULTRA_BALL:case BAG_LEADEN_BALL:n*=2;break;
    case BAG_GREAT_BALL:case BAG_GREAT_BALL_H:case BAG_SAFARI_BALL:
    case BAG_SPORT_BALL:n=n*3/2;break;
    case BAG_NET_BALL:if (typed(b,d,BD_WATER) || typed(b,d,BD_BUG)) n=n*7/2;break;
    case BAG_DIVE_BALL:
        if (b->surfing || b->fishing || b->environment==BENV_UNDERWATER) n=n*7/2;
        break;
    case BAG_NEST_BALL:if (m->level<30) n=n*(41-m->level)/10;break;
    case BAG_REPEAT_BALL:if (b->caught_species) n=n*7/2;break;
    case BAG_TIMER_BALL:n=n*(10+3*min_i(10,b->turn?(int)b->turn-1:0))/10;break;
    case BAG_FAST_BALL:if (base->spe>=100) n*=4;break;
    case BAG_LEVEL_BALL:n*=p->level>=4*m->level?8:p->level>=2*m->level?4:p->level>m->level?2:1;break;
    case BAG_LURE_BALL:if (b->fishing) n*=4;break;
    case BAG_HEAVY_BALL: {
        int weight=base->battle_weight;
        rate=clamp_i(rate+(weight<2205?-20:weight<4409?0:weight<6614?20:30),1,255);
        break;
    }
    case BAG_LOVE_BALL:
        if (bd_parent_species(species)==bd_parent_species(b->effect[s].original_species) && opposite(b,s,d)) n*=8;
        break;
    case BAG_MOON_BALL:if (moon_family(species)) n*=4;break;
    case BAG_DUSK_BALL:
        // DuskBallMultiplier checks the map itself, even when a terrain
        // effect changes the environment used by Nature Power.
        if (b->night || b->cave || b->environment==BENV_CAVE) n*=3;
        break;
    case BAG_QUICK_BALL:if (b->turn==1) n*=5;break;
    case BAG_DREAM_BALL:if (m->status&BS_SLEEP) n*=4;break;
    case BAG_BEAST_BALL:n/=10;break;
    case BAG_ULTRA_BALL_H:n=n*9/4;break;
    case BAG_HEAVY_BALL_H:n=n*5/4;break;
    case BAG_GIGATON_BALL:n=n*11/4;break;
    case BAG_FEATHER_BALL:if (typed(b,d,BD_FLYING)) n=n*5/4;break;
    case BAG_WING_BALL:n=typed(b,d,BD_FLYING)?n*7/4:n*3/2;break;
    case BAG_JET_BALL:n=typed(b,d,BD_FLYING)?n*11/4:n*2;break;
    }
    if (b->fishing && (ability(b,s)==BD_SUCTION_CUPS || ability(b,s)==BD_STICKY_HOLD)) n=n*3/2;
    n*=rate;
    if (m->status&(BS_SLEEP|BS_FREEZE)) n=n*5/2;
    else if (m->status&(BS_PARALYSIS|BS_POISON|BS_BURN)) n=n*3/2;
    n/=3;
    int hp=m->max_hp;
    while (hp>255) { n/=2; hp/=2; }
    n/=max_i(1,hp);
    if (held(b,s)==BAG_HELD_CATCH_CHANCE) n+=bag_item(p->item)->param;
    return clamp_i(n,1,255);
}

static bool is_ball(int item) {
    return item>=BAG_MASTER_BALL && item<=BAG_GS_BALL;
}
static bool can_throw(const Battle *b,int item) {
    if (!b->bag || !is_ball(item) || !bag_quantity(b->bag,item)) return false;
    // PokeBallEffect checks the Trainer block before PartnerWildBallTarget,
    // then the wild Mega block before looking for a free party or PC slot.
    unsigned foes=living(b,WILD);
    if (b->trainer) return foes!=0;
    return population(foes)==1 && ((b->wild_mega && !b->boss_weakened) ||
           party_count(b->party)<PARTY_CAPACITY || b->allow_box);
}
static int critical_capture_limit(unsigned n,int rate,bool charm) {
    int tier=n>=601?5:n>=451?4:n>=301?3:n>=151?2:n>=31?1:0;
    if (charm) tier*=2;
    return rate*tier/12;
}
static void start_throw(Battle *b,int s,int item,int row) {
    if (!can_throw(b,item) || !bag_remove_selected(b->bag,item,row,1)) { failed(b,s); return; }
    int d=first_in(living(b,WILD));
    b->target=d;
    b->item=item;
    b->shakes=0;
    b->critical_capture=false;
    if (b->trainer || (b->wild_mega && !b->boss_weakened)) {
        emit(b,BE_THROW,s,0,0);
        if (b->trainer) {
            field_note(b,"The Trainer blocked the Ball!");
            field_note(b,"Don't be a thief!");
        } else note(b,d,"knocked the Ball away!");
        return;
    }
    b->move_power=b->boss_weakened?255:capture_rate(b,s,d,item);
    int limit=critical_capture_limit(b->caught_count,b->move_power,bag_quantity(b->bag,BAG_CATCHING_CHARM));
    b->critical_capture=b->caught_count>=31 && byte_roll(b)<limit;
    b->step=SHAKE;
    emit(b,BE_THROW,s,b->critical_capture,0);
}
static void start_rewards(Battle *b,int d,int next) {
    b->payee=d;
    b->reward_next=next;
    b->sharing=b->shared_member=false;
    b->recipient=0;
    b->step=b->tournament?next:XP;
}

static void throw_ball(Battle *b) {
    int d=b->target,rate=b->move_power,ball=b->item;
    // GetPokeBallWobble always shows one shake first on a critical
    // capture. Its only threshold test comes on the following visit.
    if (b->critical_capture && !b->shakes) {
        b->shakes=1;
        emit(b,BE_SHAKE,d,0,1);
        return;
    }
    if (rate<255 && roll(b)>=(b->safari.active?safari_thresholds[rate]:wobble[rate])) {
        b->critical_capture=false;
        b->step=b->safari.active?SAFARI_REPLY:END_ACTION;
        emit(b,BE_BREAK_FREE,d,0,b->shakes);
        return;
    }
    if (!b->critical_capture && ++b->shakes<4) {
        emit(b,BE_SHAKE,d,0,b->shakes);
        return;
    }
    b->shakes=4;
    sync_member(b,d);
    PartyMon *caught=record(b,d);
    caught->bytes[PM_CAUGHT_BALL]=(caught->bytes[PM_CAUGHT_BALL]&0xc0)|((ball+1)&0x3f);
    restore_caught(b,d);
    if (ball==BAG_FRIEND_BALL) caught->bytes[PM_HAPPINESS]=200;
    if (ball==BAG_ROCKET_BALL) caught->bytes[PM_HAPPINESS]=0;
    if (ball==BAG_HEAL_BALL) {
        BattleMon m;
        party_read(caught,&m);
        m.hp=m.max_hp;
        m.status=0;
        caught->bytes[PM_UNUSED]=0;
        for (int i=0;i<FOUR;i++) if (m.move[i])
            m.pp[i]=party_pp_max(caught,i);
        party_write(caught,&m);
        b->mon[d]=m;
    }
    if (!party_add(b->party,caught)) {
        if (!b->allow_box) {
            if (b->safari.active) {
                b->safari.balls++;
                b->step=SAFARI_MENU;
            } else {
                bag_add(b->bag,ball,1);
                b->step=END_ACTION;
            }
            failed(b,b->acting);
            return;
        }
        b->boxed=true;
    }
    b->victim=d;
    b->result=BATTLE_CAUGHT;
    emit(b,BE_CAUGHT,d,0,0);
    if (b->safari.active) b->step=FINISHED; // no active party member or XP
    else if (b->boss_weakened) b->step=DONE; // already credited on defeat
    else start_rewards(b,d,DONE);
}

static unsigned isqrt_u(unsigned x) {
    unsigned n=0;
    while ((n+1)*(n+1)<=x) n++;
    return n;
}

// experience.asm sets the boosted-text flag from the same OT ID comparison
// that grants the bonus. OT names, Lucky Eggs and Exp. Charms don't set it.
static bool traded_for_xp(const Battle *b,const PartyMon *raw) {
    if (!raw || (!b->trainer_id && !b->trainer_id_known)) return false;
    return ((raw->bytes[PM_ID]<<8)|raw->bytes[PM_ID+1])!=b->trainer_id;
}

// experience.asm halves the base experience for Exp. Share recipients,
// applies the bonuses, then rounds down at each scaling step.
static unsigned xp_yield(const Battle *b,const BattleMon *m,const PartyMon *raw,bool shared) {
    const BattleMon *foe_mon=b->mon+b->payee;
    unsigned mul=2*foe_mon->level+10,div=foe_mon->level+m->level+10;
    int species=b->effect[b->payee].original_species;
    unsigned xp=(bd_species(species)->base_exp>>shared)*foe_mon->level/5;
    if (traded_for_xp(b,raw)) xp=half_up(xp);
    if (b->trainer) xp=half_up(xp);
    xp=care_lucky_egg_xp(raw,xp);
    if (b->bag && bag_quantity(b->bag,BAG_EXP_CHARM)) xp=half_up(xp);
    xp=xp*mul/div;
    xp=xp*mul/div;
    xp=xp*isqrt_u(mul)/isqrt_u(div);
    return xp+1;
}
static void train(BattleMon *m,const BdSpecies *foe_species,const PartyMon *raw) {
    static const uint16_t power[]={BAG_POWER_WEIGHT,BAG_POWER_BRACER,BAG_POWER_BELT,
        BAG_POWER_ANKLET,BAG_POWER_LENS,BAG_POWER_BAND};
    int available_ev=510;
    for (int i=0;i<6;i++) available_ev-=m->ev[i];
    for (int i=0;i<6 && available_ev>0;i++) {
        int gain=foe_species->yield[i];
        if (m->item==BAG_MACHO_BRACE) gain*=2;
        if (m->item==power[i]) gain+=8;
        if (raw->bytes[PM_POKERUS]) gain*=2;
        gain=min_i(gain,min_i(available_ev,252-m->ev[i]));
        if (gain<=0) continue;
        m->ev[i]+=gain;
        available_ev-=gain;
    }
}
static int reward_side(const Battle *b) {
    int s=position(b,PLAYER,b->recipient);
    return s<0?PLAYER:s;
}
static void save_reward(Battle *b,const BattleMon *m) {
    party_write(party_at(b->party,b->recipient),m);
    int s=position(b,PLAYER,b->recipient);
    if (s>=0) refresh(b,s);
}
static int limit_level(const Battle *b) {
    return b->level_cap?min_i(b->level_cap,BD_LEVEL_CAP):BD_LEVEL_CAP;
}
static void reward(Battle *b) {
    b->move=b->item=0;
    while (b->recipient<party_count(b->party)) {
        int slot=b->recipient;
        PartyMon *raw=party_at(b->party,slot);
        bool shared=!(b->reward_mask[b->payee]&bit(slot));
        if (shared==b->sharing && valid_member(raw) &&
            !(b->result==BATTLE_CAUGHT && !b->boxed && slot==party_count(b->party)-1)) {
            BattleMon m;
            party_read(raw,&m);
            // IsAnyMonHoldingExpShare checks eligibility before the level
            // cap. A capped reserve can still receive training here.
            if (shared) b->shared_member=true;
            train(&m,bd_species(b->effect[b->payee].original_species),raw);
            unsigned gain=0;
            int cap=limit_level(b);
            uint32_t maximum=bd_xp(m.species,cap);
            if (m.level<cap && m.exp<maximum) {
                gain=xp_yield(b,&m,raw,shared);
                if (gain>maximum-m.exp) gain=maximum-m.exp;
                m.exp+=gain;
                if (gain && m.exp>=bd_xp(m.species,m.level+1)) {
                    uint8_t here=b->location;
                    if (!here && !b->trainer) here=read_record(b,b->payee)->bytes[PM_LOCATION];
                    if (here || !b->trainer) care_level_up(raw,here);
                    else care_change(raw,CARE_GAINLEVEL);
                }
            }
            save_reward(b,&m);
            if (gain) {
                b->step=LEVEL;
                emit(b,BE_XP,reward_side(b),shared,gain);
                return;
            }
        }
        b->recipient++;
    }
    // Finish participants first, even when a reserve comes earlier in
    // party order. The shared pass may pause for levels and move prompts.
    if (!b->sharing && b->exp_share) {
        b->sharing=true;
        b->recipient=0;
        return;
    }
    b->step=b->reward_next;
    if (b->shared_member) emit(b,BE_PARTY_XP,PLAYER,0,0);
}
static void grow(Battle *b) {
    BattleMon m;
    party_read(party_at(b->party,b->recipient),&m);
    if (m.level<limit_level(b) && m.exp>=bd_xp(m.species,m.level+1)) {
        m.level++;
        battle_recalc(&m);
        save_reward(b,&m);
        b->step=LEARN;
        b->learn=0;
        b->move=0;
        emit(b,BE_LEVEL,reward_side(b),0,m.level);
        return;
    }
    b->step=XP;
    b->recipient++;
}
static void finish_learn(Battle *b,int slot) {
    if (slot>=0) {
        BattleMon learner;
        party_read(party_at(b->party,b->recipient),&learner);
        learner.move[slot]=b->learn_move;
        learner.pp[slot]=bd_move(b->learn_move)->pp;
        save_reward(b,&learner);
    }
    b->move=b->learn_move;
    emit(b,slot<0?BE_DECLINED:BE_LEARNED,reward_side(b),0,0);
}
static void learn(Battle *b) {
    BattleMon m;
    uint16_t now[4];
    party_read(party_at(b->party,b->recipient),&m);
    int count=min_i(FOUR,bd_learn_moves(m.species,m.level,now));
    while (b->learn<count) {
        uint16_t id=now[b->learn++];
        if (!id || !bd_move(id) || knows(&m,id)) continue;
        b->learn_move=id;
        for (int i=0;i<FOUR;i++) if (!m.move[i]) { finish_learn(b,i); return; }
        b->phase=BATTLE_LEARN_REQUIRED;
        b->event=(BattleEvent){0};
        return;
    }
    b->step=LEVEL;
}
static void fainted(Battle *b,int s) {
    b->fainted|=bit(s);
    b->ready&=~bit(s);
    b->pending_switch&=~bit(s);
    b->forced&=~bit(s);
    int t=team(s),ally=partner(s);
    b->team[t].faint_count=min_i(6,b->team[t].faint_count+1);
    if (is_mega(b,s)) b->mega_slot[t]=ABSENT;
    break_links(b,s);
    if (t==PLAYER) {
        care_faint(record(b,s),b->mon[foe(b,s)].level);
        clear_status(b,s);
        // Keep participation through a Revive. The payout checks current
        // HP separately, just like the two participant masks in core.asm.
    }
    emit(b,BE_FAINT,s,0,0);
    // GetPowerOfAlchemyInheritance has one more exclusion than Trace.
    if (alive(b,ally) && ability(b,ally)==BD_POWER_OF_ALCHEMY &&
        b->mon[s].ability!=BD_WONDER_GUARD && copyable(b->mon[s].ability)) {
        b->mon[ally].ability=b->mon[s].ability;
        note(b,ally,"took over its ally's ability!");
        entrance_ability(b,ally);
    }
}
// engine/battle/wild_mega.asm. Zenith Marshadow refills two extra bars
// with an all-stat boost. Defeating the final bar awards experience once,
// restores the original form and offers a guaranteed capture at one HP.
static void wild_mega_ko(Battle *b) {
    BattleMon *m=b->mon+WILD;
    if (b->boss_phase && b->boss_phase<3) {
        b->boss_phase++;
        m->hp=m->max_hp;
        note(b,WILD,"had a surge of power!");
        stat_group(b,WILD,31,1);
        return;
    }
    b->boss_weakened=true;
    b->boss_phase=0;
    b->mega_slot[1]=ABSENT;
    b->ready=b->pending_switch=b->forced=0;
    set_form(b,WILD,b->effect[WILD].original_species);
    BattleMon base;
    party_read(&b->wild,&base);
    m->ability=base.ability;
    m->hp=1;
    b->effect[WILD].suppressed=false;
    b->effect[WILD].transformed=false;
    start_rewards(b,WILD,BOSS_CHOICE);
}
static void check_faint(Battle *b) {
    if (b->wild_mega && !b->boss_weakened && !alive(b,WILD) &&
        (living(b,PLAYER) || reserve(b,PLAYER)>=0)) {
        wild_mega_ko(b);
        return;
    }
    // DoublesCheckFaints visits both opposing positions first and
    // retains the first terminal result, even when all four fall.
    bool enemy_first=b->doubles && team(b->acting)==PLAYER;
    for (int i=0;i<POS;i++) {
        int s=b->doubles?2*(i&1)+((i>>1)^enemy_first):i;
        if (!present(b,s) || alive(b,s) || (b->fainted&bit(s))) continue;
        fainted(b,s);
        return;
    }
    if (!battle_remaining(b,false) && (!enemy_first || battle_remaining(b,true))) {
        b->result=BATTLE_LOST;
        b->step=DONE;
        emit(b,BE_LOST,PLAYER,0,0);
        return;
    }
    for (int d=1;d<POS;d+=2) if ((b->fainted&bit(d)) && !(b->rewarded&bit(d))) {
        b->rewarded|=bit(d);
        start_rewards(b,d,CHECK_FAINT);
        return;
    }
    if (!living(b,WILD) && reserve(b,WILD)<0) {
        b->result=BATTLE_WON;
        b->step=DONE;
        return;
    }
    b->step=b->resume;
}
