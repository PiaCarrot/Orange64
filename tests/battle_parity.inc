// Differential fixtures for source behavior. Run through public choices
// and effects, changing one input at a time with a fixed battle stream.
static int dealt(int s) {
    int total=0;
    for (unsigned i=0;i<logged;i++) if (logbook[i].kind==BE_DAMAGE && logbook[i].side==s)
        total+=logbook[i].amount;
    return total;
}
static void gear_fixture(int species,int target,int attack,int gear,int shield,bool embargo) {
    reset();
    load(&party,species,42,attack,gear);
    load(&enemy,target,70,BD_SPLASH,shield);
    // Avoid a hidden Imposter changing the expected defense before test setup.
    enemy.slot[0].bytes[PM_PERSONALITY]&=~0x60;
    start(true,false);
    b.mon[0].ability=BD_NO_GUARD;
    b.mon[1].ability=BD_BATTLE_ARMOR;
    b.mon[0].atk=b.mon[0].spa=87;
    b.mon[1].def=b.mon[1].spd=71;
    b.mon[0].spe=200;
    b.mon[1].spe=50;
    b.effect[0].embargo=b.effect[1].embargo=embargo?2:0;
    b.rng=0x12345678;
}
static int gear_hit(int species,int target,int attack,int gear,int shield,bool embargo) {
    gear_fixture(species,target,attack,gear,shield,embargo);
    move(0);
    CHECK(dealt(1)>0);
    return dealt(1);
}
static void parity_gear(void) {
    sample=26;
    const int attacks[]={BD_STRENGTH,BD_SWIFT};
    for (subject=0;subject<2;subject++) {
        int attack=attacks[subject];
        int base=gear_hit(BD_LAPRAS_PARTNER,BD_SNORLAX,attack,0,0,false);
        int bow=gear_hit(BD_LAPRAS_PARTNER,BD_SNORLAX,attack,BAG_POLKADOT_BOW,0,false);
        int pink=gear_hit(BD_LAPRAS_PARTNER,BD_SNORLAX,attack,BAG_PINK_BOW,0,false);
        CHECK(base<bow && bow<pink);
        CHECK(gear_hit(BD_LAPRAS_PARTNER,BD_SNORLAX,attack,BAG_CHARCOAL,0,false)==base);
        CHECK(gear_hit(BD_LAPRAS_PARTNER,BD_SNORLAX,attack,BAG_AURORA_ORB,0,false)>base*3/2);
        CHECK(gear_hit(BD_LAPRAS_PARTNER,BD_SNORLAX,attack,BAG_AURORA_ORB,0,true)==base);
        CHECK(gear_hit(BD_LAPRAS,BD_SNORLAX,attack,BAG_AURORA_ORB,0,false)==base);
        base=gear_hit(BD_CHARMANDER,BD_DITTO,attack,0,0,false);
        int gear=subject?BAG_MAGIC_POWDER:BAG_METAL_POWDER;
        CHECK(gear_hit(BD_CHARMANDER,BD_DITTO,attack,0,gear,false)<base*3/4);
        CHECK(gear_hit(BD_CHARMANDER,BD_DITTO,attack,0,gear,true)==base);
        CHECK(gear_hit(BD_CHARMANDER,BD_DITTO,attack,0,
                       subject?BAG_METAL_POWDER:BAG_MAGIC_POWDER,false)==base);
        const int carriers[]={BD_EEVEE,BD_EEVEE_PARTNER,BD_VAPOREON,BD_DITTO};
        for (int i=0;i<4;i++) {
            int species=carriers[i];
            base=gear_hit(BD_CHARMANDER,species,attack,0,0,false);
            int equipped=gear_hit(BD_CHARMANDER,species,attack,0,BAG_EEVIUM,false);
            CHECK(i<2?equipped<base:equipped==base);
            CHECK(gear_hit(BD_CHARMANDER,species,attack,0,BAG_EEVIUM,true)==base);
        }
    }
    subject=2;
    int base=gear_hit(BD_CHARMANDER,BD_DITTO,BD_PSYSHOCK,0,0,false);
    CHECK(gear_hit(BD_CHARMANDER,BD_DITTO,BD_PSYSHOCK,0,BAG_MAGIC_POWDER,false)==base);
    CHECK(gear_hit(BD_CHARMANDER,BD_DITTO,BD_PSYSHOCK,0,BAG_METAL_POWDER,false)<base);
    for (subject=3;subject<=5;subject++) {
        setup(BD_TACKLE,BD_TACKLE);
        party_set_item(&party.slot[0],BAG_FULL_INCENSE);
        start(true,false);
        b.mon[0].spe=999;
        b.mon[1].spe=1;
        if (subject==4) b.effect[0].embargo=2;
        if (subject==5) b.trick_room=2;
        move(0);
        CHECK(logbook[0].kind==BE_USED && logbook[0].side==(subject==4?0:1));
    }
}
static void parity_focus(void) {
    sample=27;
    for (subject=0;subject<3;subject++) {
        reset();
        load(&party,subject==1?BD_DRATINI:BD_CHARMANDER,30,
             subject<2?BD_DRAGON_CHEER:BD_FOCUS_ENERGY,0);
        load(&enemy,BD_SNORLAX,45,BD_SPLASH,0);
        start(true,false);
        move(0);
        CHECK(b.effect[0].focus==(subject==0?1:2));
        move(0);
        CHECK(events(BE_FAILED,0));
    }
    subject=3;
    setup(BD_PSYCH_UP,BD_FOCUS_ENERGY);
    b.rng=2;
    start(true,false);
    b.mon[1].spe=999;
    b.effect[1].substitute=12;
    b.effect[1].stage[2]=1;
    move(0);
    CHECK(b.effect[0].focus==2 && b.effect[0].stage[2]==1 && b.effect[1].substitute==12);
    subject=4;
    setup(BD_SWIFT,BD_SPLASH);
    hp(&party,0,1);
    party_set_item(&party.slot[0],BAG_LANSAT_BERRY);
    CHECK(bag_add(&bag,BAG_DIRE_HIT,1));
    start(true,false);
    act(BATTLE_ITEM,0,-1,BAG_DIRE_HIT,false);
    CHECK(!b.mon[0].item && b.effect[0].focus==1 && b.effect[0].focus_bonus==2);
    move(0);
    CHECK(events(BE_CRITICAL,1)==1 && b.critical_hits[0]==1);
}
static void parity_restrictions(void) {
    sample=28;subject=1;
    setup(BD_DARK_VOID,BD_SPLASH);
    start(true,false);
    b.mon[0].ability=BD_NO_GUARD;
    move(0);
    CHECK(events(BE_FAILED,0)==1 && !b.mon[1].status);
    subject=2;
    setup(BD_ABSORB,BD_SPLASH);
    extra_move(&party,0,1,BD_HEALING_WISH);
    extra_move(&party,0,2,BD_INGRAIN);
    extra_move(&party,0,3,BD_AQUA_RING);
    hp(&party,0,10);
    start(true,false);
    b.effect[0].heal_block=5;
    CHECK(!battle_can_choose(&b,BATTLE_MOVE,1));
    CHECK(battle_can_choose(&b,BATTLE_MOVE,0) && battle_can_choose(&b,BATTLE_MOVE,2));
    CHECK(battle_can_choose(&b,BATTLE_MOVE,3));
    move(0);
    CHECK(dealt(1)>0 && b.mon[0].hp==10);
    move(2);move(3);
    CHECK(b.effect[0].aqua_ring && b.effect[0].ingrain && b.mon[0].hp==10);
    subject=3;
    setup(BD_SPLASH,BD_GRAVITY);
    extra_move(&party,0,1,BD_TACKLE);
    start(true,false);
    b.mon[1].spe=999;
    move(0);
    CHECK(!saw_move(0,BD_SPLASH) && !battle_can_choose(&b,BATTLE_MOVE,0));
    CHECK(battle_can_choose(&b,BATTLE_MOVE,1));
    subject=4;
    setup(BD_IMPRISON,BD_TACKLE);
    extra_move(&party,0,1,BD_TACKLE);
    start(true,false);
    b.mon[0].spe=999;
    move(0);
    CHECK(!saw_move(1,BD_TACKLE) && !dealt(0));
    move(1);
    CHECK(saw_move(1,BD_STRUGGLE));
    subject=5;
    setup(BD_ACUPRESSURE,BD_SPLASH);
    start(true,false);
    b.mon[0].ability=BD_CONTRARY;
    for (int i=0;i<7;i++) b.effect[0].stage[i]=-6;
    b.effect[0].stage[4]=6;
    move(0);
    CHECK(b.effect[0].stage[4]==4);
    subject=6;
    setup(BD_NO_RETREAT,BD_SPLASH);
    start(true,false);
    b.effect[0].trapped=true;
    b.effect[0].trapper=1;
    move(0);move(0);
    CHECK(!b.effect[0].no_retreat && b.effect[0].stage[0]==2);
}
static void parity_pressure(void) {
    sample=29;
    const int ids[]={BD_IMPRISON,BD_SNATCH,BD_HAZE,BD_SPIKES,BD_SURF,BD_SWIFT,
                     BD_TACKLE,BD_TACKLE,BD_ACUPRESSURE,BD_FOCUS_ENERGY,BD_HELPING_HAND};
    const int targets[]={-1,-1,-1,-1,-1,-1,1,2,2,-1,2};
    const int costs[]={3,3,3,3,3,3,2,1,1,1,1};
    for (unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++) {
        subject=ids[i];
        setup(ids[i],BD_SPLASH);
        load(&party,BD_SNORLAX,60,BD_SPLASH,0);
        load(&enemy,BD_SNORLAX,60,BD_SPLASH,0);
        start(true,true);
        for (int k=1;k<4;k++) b.mon[k].ability=BD_PRESSURE;
        int pp=b.mon[0].pp[0];
        act(BATTLE_MOVE,0,targets[i],0,false);
        move(0);
        CHECK(pp-b.mon[0].pp[0]==costs[i]);
    }
    for (subject=0;subject<3;subject++) {
        setup(BD_POLLEN_PUFF,BD_SPLASH);
        load(&party,BD_SNORLAX,60,BD_SPLASH,0);
        load(&enemy,BD_SNORLAX,60,BD_SPLASH,0);
        hp(&party,1,1);
        start(true,true);
        if (subject==0) b.effect[2].heal_block=3;
        if (subject==1) b.effect[2].substitute=30;
        act(BATTLE_MOVE,0,2,0,false);
        move(0);
        CHECK((b.mon[2].hp>1)==(subject==2));
    }
}
static void parity_calling(void) {
    sample=30;subject=1;
    setup(BD_MIMIC,BD_SPLASH);
    start(true,false);
    b.mon[1].spe=999;
    move(0);
    CHECK(b.mon[0].move[0]==BD_SPLASH && b.mon[0].pp[0]==bd_move(BD_SPLASH)->pp);
    BattleMon raw=snapshot(&party.slot[0]);
    CHECK(raw.move[0]==BD_MIMIC && raw.pp[0]==bd_move(BD_MIMIC)->pp-1);
    subject=2;
    setup(BD_SLEEP_TALK,BD_SPLASH);
    party.slot[0].bytes[PM_STATUS]=4;
    extra_move(&party,0,1,BD_SWIFT);
    start(true,false);
    b.effect[0].disabled_move=BD_SWIFT;
    b.effect[0].disable=2;
    move(0);
    CHECK(!saw_move(0,BD_SWIFT) && events(BE_FAILED,0));
    for (subject=3;subject<7;subject++) {
        setup(subject%2?BD_MIMIC:BD_ENCORE,BD_SPLASH);
        start(true,false);
        b.mon[0].spe=999;
        b.effect[1].last_move=subject==3?BD_CHATTER:subject==4?BD_METRONOME:
            subject==5?BD_COPYCAT:BD_NATURE_POWER;
        b.effect[1].last_slot=0;
        move(0);
        CHECK(events(BE_FAILED,0) && !b.effect[1].encore && !b.effect[0].mimicked);
    }
    subject=7;
    setup(BD_ENCORE,BD_SPLASH);
    start(true,false);
    b.mon[1].spe=999;
    b.effect[1].substitute=30;
    move(0);
    CHECK(b.effect[1].encore==3);
    subject=8;
    setup(BD_SPECTRAL_THIEF,BD_SPLASH);
    start(true,false);
    b.effect[1].type[0]=b.effect[1].type[1]=BD_FIRE;
    b.effect[1].stage[0]=2;
    b.effect[1].substitute=30;
    move(0);
    CHECK(b.effect[0].stage[0]==2 && !b.effect[1].stage[0]);
    CHECK(dealt(1)>0 && b.effect[1].substitute==30);
}
static void parity_abilities(void) {
    sample=31;
    subject=1;
    setup(BD_TAILWIND,BD_SPLASH);
    extra_move(&party,0,1,BD_NUZZLE);
    start(true,false);
    b.mon[0].ability=BD_WIND_POWER;
    move(0);
    CHECK(b.effect[0].charged);
    move(1);
    CHECK(dealt(1)>0 && !b.effect[0].charged);
    for (subject=2;subject<5;subject++) {
        setup(subject==2?BD_SPIKES:subject==3?BD_NATURE_POWER:BD_PERISH_SONG,BD_SPLASH);
        start(true,false);
        b.mon[0].ability=BD_PRANKSTER;
        b.effect[1].type[0]=b.effect[1].type[1]=BD_DARK;
        if (subject==2) { b.mon[1].ability=BD_ARMOR_TAIL; b.terrain=BT_PSYCHIC; }
        move(0);
        if (subject==2) CHECK(b.team[1].spikes==1);
        if (subject==3) CHECK(events(BE_IMMUNE,1) && !dealt(1));
        if (subject==4) CHECK(b.effect[0].perish && !b.effect[1].perish);
    }
    subject=5;
    reset();
    for (int i=0;i<2;i++) {
        load(&party,BD_DIPPLIN,35,BD_SPLASH,0);
        party.slot[i].bytes[PM_PERSONALITY]&=~0x60;
    }
    load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    start(true,false);
    CHECK(b.effect[1].stage[6]==-1 && b.team[0].syrup_used==1);
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(b.effect[1].stage[6]==-2 && b.team[0].syrup_used==3);
    act(BATTLE_SWITCH,0,-1,0,false);
    CHECK(b.effect[1].stage[6]==-2);
    subject=6;
    reset();
    load(&party,BD_DROWZEE,35,BD_SPLASH,0);
    party.slot[0].bytes[PM_PERSONALITY]=(party.slot[0].bytes[PM_PERSONALITY]&~0x60)|0x20;
    load(&enemy,BD_SNORLAX,48,BD_EARTHQUAKE,0);
    extra_move(&enemy,0,1,BD_COUNTER);
    start(true,false);
    bool warned=false;
    for (unsigned i=0;i<logged;i++)
        if (logbook[i].kind==BE_EFFECT && logbook[i].amount==BD_COUNTER) warned=true;
    CHECK(warned);
    subject=7;
    reset();
    load(&party,BD_DROWZEE,35,BD_SPLASH,BAG_ADRENALINE_ORB);
    party.slot[0].bytes[PM_PERSONALITY]=(party.slot[0].bytes[PM_PERSONALITY]&~0x60)|0x40;
    load(&enemy,BD_WYRDEER,35,BD_SPLASH,0);
    enemy.slot[0].bytes[PM_PERSONALITY]&=~0x60;
    start(true,false);
    CHECK(!b.effect[0].stage[0] && b.effect[0].stage[2]==1 && !b.mon[0].item);
    subject=8;
    setup(BD_SPLASH,BD_SPLASH);
    load(&party,BD_KINGAMBIT,50,BD_SPLASH,0);
    party.slot[1].bytes[PM_PERSONALITY]=(party.slot[1].bytes[PM_PERSONALITY]&~0x60)|0x20;
    start(true,false);
    b.team[0].faint_count=2;
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(b.mon[0].ability==BD_SUPREME_OVERLORD && b.effect[0].faint_on_entry==2);
    b.team[0].faint_count=3;
    move(0);
    CHECK(b.effect[0].faint_on_entry==2);
    act(BATTLE_SWITCH,0,-1,0,false);
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(b.effect[0].faint_on_entry==3);
    subject=9;
    setup(BD_SWIFT,BD_SPLASH);
    load(&enemy,BD_SNORLAX,10,BD_SPLASH,0);
    hp(&enemy,0,1); hp(&enemy,1,1);
    start(true,false);
    b.mon[0].ability=BD_BATTLE_BOND;
    move(0);
    CHECK(b.team[0].bond_used && b.effect[0].stage[0]==1 && b.effect[0].stage[2]==1);
    move(0);
    CHECK(b.effect[0].stage[0]==1 && b.effect[0].stage[3]==1);
    subject=10;
    reset();
    load(&party,BD_SNORLAX,60,BD_SHELL_TRAP,0);
    load(&party,BD_CHARMANDER,35,BD_SPLASH,0);
    load(&enemy,BD_PIDGEY,30,BD_EARTHQUAKE,0);
    load(&enemy,BD_PIDGEY,30,BD_SWIFT,0);
    start(true,true);
    b.mon[1].spe=500;
    move(0);move(0);
    CHECK(b.effect[0].turn_hits==(BD_PHYSICAL|BD_SPECIAL));
    CHECK(dealt(1)>0 && dealt(3)>0);
}

static void parity_reserves(void) {
    sample=32;
    for (subject=1;subject<=3;subject++) {
        setup(BD_SWIFT,BD_SPLASH);
        hp(&enemy,0,1);
        load(&enemy,BD_BULBASAUR,50,BD_VINE_WHIP,0);
        load(&enemy,BD_SQUIRTLE,50,BD_WATER_GUN,0);
        CHECK(battle_begin_trainer(&b,&enemy,false));
        b.trainer_class[0]=subject; // Cissy and Danny force party order.
        drain();
        move(0);
        CHECK(b.index[1]==(subject==2?2:1));
    }
    subject=4;
    setup(BD_SPLASH,BD_SPLASH);
    hp(&enemy,0,1);
    start(true,false);
    b.trainer_items[0]=BAG_FRESH_WATER;
    move(0);
    CHECK(b.mon[1].hp==1 && b.trainer_items[0]==BAG_FRESH_WATER);
}
// Exercise a valid target for every real inventory command. The engine's
// source handler for Eggant Berry is NoEffect despite the party menu bit.
static void parity_catalog(void) {
    sample=33;
    bool effects[256]={0},held[256]={0};
    int moves=0,holds=0,gear=0,manual=0,balls=0,blocked=0;
    for (subject=1;subject<=BD_NUM_ATTACKS;subject++) {
        int ef=bd_move(subject)->effect;
        if (!effects[ef]) { effects[ef]=true; moves++; }
    }
    for (unsigned i=0;i<bag_num_items();i++) {
        const BagItem *item=bag_at(i);
        subject=item->id;
        if (item->can_hold) {
            gear++;
            if (!held[item->held]) { held[item->held]=true; holds++; }
        }
        if (!item->battle_menu) continue;
        if (item->pocket==BAG_BALLS) { balls++; continue; } // See all-Balls sweep.
        setup(BD_SPLASH,BD_SPLASH);
        CHECK(bag_add(&bag,subject,1));
        int slot=0,pp=-1;
        switch (item->effect) {
        case BAG_FX_REVIVE: case BAG_FX_REVIVAL_HERB:
            load(&party,BD_SQUIRTLE,40,BD_SPLASH,0);
            hp(&party,1,0);
            slot=1;
            break;
        case BAG_FX_RESTORE_PP:
            party.slot[0].bytes[PM_PP]=1;
            pp=0;
            break;
        case BAG_FX_HEAL_POWDER: case BAG_FX_STATUS_HEALING:
            party.slot[0].bytes[PM_STATUS]=item->manual&-item->manual;
            break;
        case BAG_FX_FULL_RESTORE: case BAG_FX_RESTORE_HP:
        case BAG_FX_ENERGYPOWDER: case BAG_FX_ENERGY_ROOT:
            hp(&party,0,1);
            break;
        }
        start(false,false);
        if (item->effect==BAG_FX_BITTER_BERRY) b.effect[0].confused=3;
        if (subject==BAG_EGGANT_BERRY) {
            CHECK(!battle_can_target(&b,BATTLE_ITEM,0,-1,subject,false));
            CHECK(bag_quantity(&bag,subject)==1);
            blocked++;
            continue;
        }
        act(BATTLE_ITEM,slot,pp,subject,false);
        CHECK(!bag_quantity(&bag,subject));
        BattleMon m=snapshot(&party.slot[slot]);
        switch (item->effect) {
        case BAG_FX_REVIVE: case BAG_FX_REVIVAL_HERB:
            CHECK(m.hp==(subject==BAG_REVIVE?m.max_hp/2:m.max_hp)); break;
        case BAG_FX_RESTORE_PP:
            CHECK(m.pp[0]==(subject==BAG_MAX_ETHER || subject==BAG_MAX_ELIXIR?40:11));
            CHECK(b.mon[0].pp[0]==m.pp[0]);
            break;
        case BAG_FX_BITTER_BERRY:CHECK(!b.effect[0].confused);break;
        case BAG_FX_HEAL_POWDER: case BAG_FX_STATUS_HEALING:
            CHECK(!m.status && !b.mon[0].status); break;
        case BAG_FX_FULL_RESTORE: CHECK(m.hp==m.max_hp); break;
        case BAG_FX_RESTORE_HP: case BAG_FX_ENERGYPOWDER: case BAG_FX_ENERGY_ROOT: {
            int n=subject==BAG_SITRUS_BERRY?m.max_hp/4:item->manual?item->manual:m.max_hp/2;
            CHECK(m.hp==(n+1>m.max_hp?m.max_hp:n+1) && b.mon[0].hp==m.hp);
            break;
        }
        case BAG_FX_XITEM: {
            static const int items[]={BAG_X_ATTACK,BAG_X_DEFEND,BAG_X_SPEED,BAG_X_SP_ATK,
                                     BAG_X_SP_DEF,BAG_X_ACCURACY,BAG_X_EVADE};
            for (int k=0;k<7;k++) CHECK(b.effect[0].stage[k]==2*(subject==items[k]));
            break;
        }
        case BAG_FX_GUARD_SPEC:CHECK(b.team[0].mist==4);break;
        case BAG_FX_DIRE_HIT:CHECK(b.effect[0].focus==1);break;
        case BAG_FX_POKE_DOLL:CHECK(b.result==BATTLE_FLED);break;
        default:CHECK(false);
        }
        manual++;
    }
    CHECK(moves==243 && holds==117 && gear==494 && manual==59 && balls==40 && blocked==1);
    printf("Verified %d live effects, %d held codes, %d Bag actions + %d Ball IDs + %d NoEffect\n",
           moves,holds,manual,balls,blocked);
}
static void parity_time_heal(void) {
    static const int moves[]={BD_MORNING_SUN,BD_SYNTHESIS,BD_MOONLIGHT};
    static const int weather[]={BW_CLEAR,BW_RAIN,BW_SUN,BW_FOG};
    // Matched time gives 1/2, 1/4, 1 and 1/4. Other times, including
    // evening, give 1/4, 1/8, 1/2 and 1/4.
    static const int divisors[2][4]={{4,8,2,4},{2,4,1,4}};
    sample=34;
    for (int m=0;m<3;m++) for (int t=0;t<4;t++) for (int w=0;w<4;w++) {
        subject=16*m+4*t+w;
        setup(moves[m],BD_SPLASH);
        hp(&party,0,1);
        start(true,false);
        b.period=t;
        b.weather=weather[w]; b.weather_turns=4;
        move(0);
        unsigned n=b.mon[0].max_hp/divisors[m==t][w];
        CHECK(b.mon[0].hp==(n==b.mon[0].max_hp?n:n+1));
    }
}

static void parity_parental(void) {
    sample=35;
    subject=1;
    setup(BD_SWIFT,BD_SPLASH);
    load(&party,BD_SQUIRTLE,35,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
    start(true,true);
    b.mon[0].ability=BD_PARENTAL_BOND;
    move(0);move(0);
    CHECK(events(BE_DAMAGE,1)==2 && events(BE_DAMAGE,3)==2);
    subject=2;
    setup(BD_ENDEAVOR,BD_SPLASH);
    hp(&party,0,1);
    start(true,false);
    b.mon[0].ability=BD_PARENTAL_BOND;
    move(0);
    CHECK(events(BE_DAMAGE,1)==1 && !events(BE_FAILED,0) && b.mon[1].hp==1);
    subject=3;
    setup(BD_SEISMIC_TOSS,BD_SPLASH);
    start(true,false);
    b.mon[0].ability=BD_PARENTAL_BOND;
    move(0);
    CHECK(events(BE_DAMAGE,1)==2 && dealt(1)==70);
}
static void parity_fling(void) {
    sample=36;
    subject=1;
    setup(BD_SPLASH,BD_TACKLE);
    extra_move(&enemy,0,1,BD_FLING);
    party_set_item(&enemy.slot[0],BAG_MAGIC_POWDER);
    start(true,false);
    move(0);
    CHECK(saw_move(1,BD_FLING) && !b.mon[1].item && b.effect[0].type[0]==BD_PSYCHIC_TYPE);
    move(0);
    CHECK(saw_move(1,BD_TACKLE));
    for (subject=2;subject<=4;subject++) {
        reset();
        load(&party,BD_SNORLAX,70,BD_SPLASH,0);
        load(&party,BD_SNORLAX,70,BD_SPLASH,0);
        load(&enemy,BD_ALAKAZAM,50,BD_FLING,BAG_MAGIC_POWDER);
        extra_move(&enemy,0,1,BD_SWIFT);
        load(&enemy,subject==3?BD_SNORLAX:BD_MAROWAK,50,BD_SPLASH,0);
        CHECK(battle_begin_trainer(&b,&enemy,true));
        b.trainer_class[0]=4;
        drain();
        if (subject==4) b.effect[3].type[1]=BD_PSYCHIC_TYPE;
        move(0);move(0);
        if (subject==2) {
            CHECK(saw_move(1,BD_FLING) && !b.mon[1].item && dealt(3)>0);
            CHECK(b.effect[3].type[0]==BD_PSYCHIC_TYPE && b.effect[3].type[1]==BD_PSYCHIC_TYPE);
        } else CHECK(saw_move(1,BD_SWIFT) && b.mon[1].item==BAG_MAGIC_POWDER);
        move(0);move(0);
        CHECK(!saw_move(1,BD_FLING) && saw_move(1,BD_SWIFT));
    }
#ifdef BATTLE_TEST_TRAINERS
    subject=5;
    unsigned teams=0;
    for (unsigned i=0;i<trainer_count();i++) {
        const Trainer *t=trainer_at(i);
        if (t->class_id!=4 || !t->doubles) continue;
        CHECK(!t->tournament && !t->split && t->id==1);
        reset();
        load(&party,BD_SNORLAX,100,BD_SPLASH,0);
        load(&party,BD_SNORLAX,100,BD_SPLASH,0);
        CHECK(trainer_party(i,&enemy,next()) && battle_begin_trainer(&b,&enemy,true));
        b.trainer_class[0]=t->class_id;
        drain();
        int s=b.mon[1].species==BD_ALAKAZAM?1:3;
        CHECK(b.mon[s].species==BD_ALAKAZAM && b.mon[s^2].species==BD_MAROWAK);
        move(0);move(0);
        CHECK(saw_move(s,BD_FLING) && b.effect[s^2].type[0]==BD_PSYCHIC_TYPE);
        teams++;
    }
    CHECK(teams==1);
#endif
}
// Give every attack a compatible target. Delayed moves, charge turns,
// counters and item-dependent moves get their actual prerequisites.
static void parity_attacks(void) {
    sample=37;
    unsigned n=0;
    for (subject=1;subject<=BD_NUM_ATTACKS;subject++) {
        const BdMove *m=bd_move(subject);
        if (m->category==BD_STATUS) continue;
        int reply=BD_SPLASH;
        switch (subject) {
        case BD_MIRROR_COAT:reply=BD_SWIFT; break;
        case BD_COUNTER:case BD_METAL_BURST:case BD_SUCKER_PUNCH:
        case BD_SHELL_TRAP:case BD_BIDE:reply=BD_TACKLE; break;
        }
        reset();
        load(&party,BD_BLASTOISE,48,subject,
            subject==BD_NATURAL_GIFT?BAG_ORAN_BERRY:subject==BD_FLING?BAG_IRON_BALL:0);
        load(&enemy,BD_SNORLAX,42,reply,0);
        if (subject==BD_LAST_RESORT || m->effect==BD_EFFECT_FUTURE_SIGHT)
            extra_move(&party,0,1,BD_SPLASH);
        if (subject==BD_SNORE) party.slot[0].bytes[PM_STATUS]=3;
        if (subject==BD_DREAM_EATER) enemy.slot[0].bytes[PM_STATUS]=3;
        if (subject==BD_ENDEAVOR) hp(&party,0,1);
        start(true,false);
        b.mon[0].ability=BD_NO_GUARD;
        b.mon[1].ability=BD_NO_ABILITY;
        b.effect[1].type[0]=b.effect[1].type[1]=BD_PSYCHIC_TYPE;
        if (subject==BD_SPIT_UP) b.effect[0].stockpile=1;
        if (subject==BD_LAST_RESORT) move(1);
        if (subject==BD_METAL_BURST) b.mon[1].spe=500;
        int old=b.mon[1].hp;
        move(0);
        if (b.effect[0].charging) move(0);
        if (subject==BD_BIDE) { move(0); move(0); }
        if (m->effect==BD_EFFECT_FUTURE_SIGHT) {
            CHECK(b.future[1] && b.mon[1].hp==old);
            move(1);move(1);
            CHECK(!b.future[1] && events(BE_RESIDUAL,1));
        } else {
            if (subject==BD_PRESENT)
                for (int r=0;r<5 && !dealt(1);r++) move(0);
            CHECK(dealt(1)>0);
        }
        CHECK(b.mon[1].hp<old);
        n++;
    }
    CHECK(n==376);
    printf("All %u damaging moves reduced a legal target's HP\n",n);
}
// Use the public command loop for every status move. Keep a reserve on
// each side for pivots, healing wishes, party cures and forced switches.
static void parity_status(void) {
    sample=38;
    int n=0;
    for (subject=1;subject<=BD_NUM_ATTACKS;subject++) {
        const BdMove *m=bd_move(subject);
        if (m->category!=BD_STATUS) continue;
        reset();
        int ef=m->effect;
        load(&party,BD_BLASTOISE,48,subject,0);
        load(&enemy,BD_SNORLAX,42,BD_WATER_GUN,ef==BD_EFFECT_TRICK?BAG_HARD_STONE:0);
        load(&party,BD_SQUIRTLE,40,BD_TACKLE,0);
        load(&enemy,BD_BULBASAUR,42,BD_SPLASH,0);
        party.slot[0].bytes[PM_FORM]&=~PARTY_FEMALE;
        enemy.slot[0].bytes[PM_FORM]|=PARTY_FEMALE;
        if (ef==BD_EFFECT_HEAL_BELL || ef==BD_EFFECT_REFRESH || ef==BD_EFFECT_PSYCHO_SHIFT)
            party.slot[0].bytes[PM_STATUS]=BS_POISON;
        if (subject==BD_NIGHTMARE) enemy.slot[0].bytes[PM_STATUS]=4;
        if (subject==BD_SLEEP_TALK) {
            extra_move(&party,0,1,BD_TACKLE);
            party.slot[0].bytes[PM_STATUS]=4;
        }
        if (ef==BD_EFFECT_HEAL || ef==BD_EFFECT_WEATHER_HEAL ||
            subject==BD_SWALLOW || subject==BD_PAIN_SPLIT) hp(&party,0,25);
        start(true,subject==BD_HELPING_HAND);
        BattleEffects *a=b.effect,*d=b.effect+1;
        b.mon[0].ability=BD_NO_GUARD;
        b.mon[0].spe=500;
        b.mon[1].ability=BD_SWIFT_SWIM;
        d->last_slot=0;
        d->last_target=0;
        d->last_move=b.last_move=BD_WATER_GUN;
        if (subject==BD_SWALLOW) a->stockpile=2;
        if (subject==BD_RECYCLE) b.lost_item[0][0]=BAG_HARD_STONE;
        if (subject==BD_HAZE || subject==BD_TOPSY_TURVY || subject==BD_PSYCH_UP ||
            ef==BD_EFFECT_HEART_SWAP || ef==BD_EFFECT_STAT_SWAP) d->stage[0]=d->stage[1]=2;
        move(0);
        if (subject==BD_HELPING_HAND) move(0);
        CHECK(saw_move(0,subject));
        if (subject==BD_SPLASH || subject==BD_DARK_VOID) {
            CHECK(events(BE_FAILED,0));
        } else if (subject==BD_METRONOME || subject==BD_NATURE_POWER || subject==BD_ASSIST ||
                   subject==BD_MIRROR_MOVE || subject==BD_COPYCAT || subject==BD_SLEEP_TALK) {
            CHECK(events(BE_USED,0)==2);
        } else {
            CHECK(!events(BE_FAILED,0) && !events(BE_MISS,1) && !events(BE_IMMUNE,1));
            if (ef>=BD_EFFECT_ATTACK_UP && ef<=BD_EFFECT_EVASION_UP)
                CHECK(a->stage[ef-BD_EFFECT_ATTACK_UP]==1);
            else if (ef>=BD_EFFECT_ATTACK_UP_2 && ef<=BD_EFFECT_EVASION_UP_2)
                CHECK(a->stage[ef-BD_EFFECT_ATTACK_UP_2]==2);
            else if (ef>=BD_EFFECT_ATTACK_DOWN && ef<=BD_EFFECT_EVASION_DOWN)
                CHECK(d->stage[ef-BD_EFFECT_ATTACK_DOWN]==-1);
            else if (ef>=BD_EFFECT_ATTACK_DOWN_2 && ef<=BD_EFFECT_EVASION_DOWN_2)
                CHECK(d->stage[ef-BD_EFFECT_ATTACK_DOWN_2]==-2);
            else switch (ef) {
            case BD_EFFECT_FORCE_SWITCH:CHECK(b.index[1]==1);break;
            case BD_EFFECT_CONFUSE:CHECK(d->confused);break;
            case BD_EFFECT_ATTRACT:CHECK(d->infatuated);break;
            case BD_EFFECT_SLEEP:CHECK(events(BE_STATUS,1));break;
            case BD_EFFECT_POISON:case BD_EFFECT_TOXIC_THREAD:CHECK(b.mon[1].status&BS_POISON);break;
            case BD_EFFECT_TOXIC:CHECK(b.mon[1].status&BS_TOXIC);break;
            case BD_EFFECT_BURN:CHECK(b.mon[1].status&BS_BURN);break;
            case BD_EFFECT_PARALYZE:CHECK(b.mon[1].status&BS_PARALYSIS);break;
            case BD_EFFECT_PSYCHO_SHIFT:CHECK((b.mon[1].status&BS_POISON) && !b.mon[0].status);break;
            case BD_EFFECT_DISABLE:CHECK(d->disable && d->disabled_move==BD_WATER_GUN);break;
            case BD_EFFECT_LEECH_SEED:CHECK(d->seeded && d->seeder==0);break;
            case BD_EFFECT_MIST:CHECK(b.team[0].mist);break;
            case BD_EFFECT_LIGHT_SCREEN:CHECK(b.team[0].light_screen);break;
            case BD_EFFECT_REFLECT:CHECK(b.team[0].reflect);break;
            case BD_EFFECT_SAFEGUARD:CHECK(b.team[0].safeguard);break;
            case BD_EFFECT_TAILWIND:CHECK(b.team[0].tailwind);break;
            case BD_EFFECT_LUCKY_CHANT:CHECK(b.team[0].lucky_chant);break;
            case BD_EFFECT_TELEPORT:case BD_EFFECT_BATON_PASS:case BD_EFFECT_PARTING_SHOT:
                CHECK(b.phase==BATTLE_SWITCH_REQUIRED);break;
            case BD_EFFECT_MIMIC:case BD_EFFECT_SKETCH:CHECK(b.mon[0].move[0]==BD_WATER_GUN);break;
            case BD_EFFECT_HEAL:case BD_EFFECT_WEATHER_HEAL:case BD_EFFECT_SWALLOW:
            case BD_EFFECT_PAIN_SPLIT:CHECK(b.mon[0].hp>25);break;
            case BD_EFFECT_DEFENSE_CURL:CHECK(a->curled && a->stage[1]==1);break;
            case BD_EFFECT_RESET_STATS:CHECK(!d->stage[0] && !d->stage[1]);break;
            case BD_EFFECT_FOCUS_ENERGY:CHECK(a->focus==(subject==BD_DRAGON_CHEER?1:2));break;
            case BD_EFFECT_TRANSFORM:CHECK(a->transformed && b.mon[0].species==BD_SNORLAX);break;
            case BD_EFFECT_SPLASH:CHECK(events(BE_EFFECT,0));break;
            case BD_EFFECT_CONVERSION:case BD_EFFECT_CONVERSION2:CHECK(a->type[0]!=BD_WATER);break;
            case BD_EFFECT_SUBSTITUTE:CHECK(a->substitute>0);break;
            case BD_EFFECT_MEAN_LOOK:CHECK(d->trapped);break;
            case BD_EFFECT_LOCK_ON:CHECK(a->lock_on && a->lock_target==1);break;
            case BD_EFFECT_NIGHTMARE:CHECK(d->nightmare);break;
            case BD_EFFECT_CURSE:CHECK(a->stage[0]==1 && a->stage[2]==-1);break;
            case BD_EFFECT_SPITE:CHECK(b.mon[1].pp[0]+5==bd_move(BD_WATER_GUN)->pp);break;
            case BD_EFFECT_PROTECT:case BD_EFFECT_ENDURE:CHECK(a->protect_chain);break;
            case BD_EFFECT_BELLY_DRUM:CHECK(a->stage[0]==6);break;
            case BD_EFFECT_ENTRY_HAZARD:
                CHECK(b.team[1].spikes || b.team[1].toxic_spikes || b.team[1].stealth_rock);break;
            case BD_EFFECT_FORESIGHT:CHECK(d->identified);break;
            case BD_EFFECT_DESTINY_BOND:CHECK(a->destiny);break;
            case BD_EFFECT_PERISH_SONG:CHECK(a->perish && d->perish);break;
            case BD_EFFECT_SANDSTORM:CHECK(b.weather==BW_SAND);break;
            case BD_EFFECT_SWAGGER:case BD_EFFECT_FLATTER:CHECK(d->confused);break;
            case BD_EFFECT_HEAL_BELL:case BD_EFFECT_REFRESH:CHECK(!b.mon[0].status);break;
            case BD_EFFECT_ENCORE:CHECK(d->encore && d->encore_move==BD_WATER_GUN);break;
            case BD_EFFECT_RAIN_DANCE:CHECK(b.weather==BW_RAIN);break;
            case BD_EFFECT_SUNNY_DAY:CHECK(b.weather==BW_SUN);break;
            case BD_EFFECT_PSYCH_UP:case BD_EFFECT_HEART_SWAP:case BD_EFFECT_STAT_SWAP:
                CHECK(a->stage[0]==2 || a->stage[1]==2);break;
            case BD_EFFECT_STOCKPILE:CHECK(a->stockpile==1);break;
            case BD_EFFECT_HAIL:CHECK(b.weather==(subject==BD_HAIL?BW_HAIL:BW_SNOW));break;
            case BD_EFFECT_TORMENT:CHECK(d->tormented);break;
            case BD_EFFECT_MEMENTO:CHECK(!b.mon[0].hp && d->stage[0]==-2);break;
            case BD_EFFECT_CHARGE:CHECK(a->charged);break;
            case BD_EFFECT_TAUNT:CHECK(d->taunt);break;
            case BD_EFFECT_TRICK:case BD_EFFECT_RECYCLE:CHECK(b.mon[0].item==BAG_HARD_STONE);break;
            case BD_EFFECT_ROLE_PLAY:case BD_EFFECT_SKILL_SWAP:CHECK(b.mon[0].ability==BD_SWIFT_SWIM);break;
            case BD_EFFECT_WISH:CHECK(b.wish[0]);break;
            case BD_EFFECT_INGRAIN:CHECK(a->ingrain);break;
            case BD_EFFECT_MAGIC_COAT:CHECK(a->magic_coat);break;
            case BD_EFFECT_YAWN:CHECK(d->yawn);break;
            case BD_EFFECT_IMPRISON:CHECK(a->imprisoned);break;
            case BD_EFFECT_GRUDGE:CHECK(a->grudge);break;
            case BD_EFFECT_SNATCH:CHECK(a->snatch);break;
            case BD_EFFECT_SP_ATK_UP_3:CHECK(a->stage[3]==3);break;
            case BD_EFFECT_SPORT:CHECK(b.mud_sport || b.water_sport);break;
            case BD_EFFECT_TICKLE:CHECK(d->stage[0]==-1 && d->stage[1]==-1);break;
            case BD_EFFECT_DEF_SP_DEF_UP:CHECK(a->stage[1]==1 && a->stage[4]==1);break;
            case BD_EFFECT_BULK_UP:CHECK(a->stage[0]==1 && a->stage[1]==1);break;
            case BD_EFFECT_CALM_MIND:CHECK(a->stage[3]==1 && a->stage[4]==1);break;
            case BD_EFFECT_DRAGON_DANCE:CHECK(a->stage[0]==1 && a->stage[2]==1);break;
            case BD_EFFECT_GRAVITY:CHECK(b.gravity);break;
            case BD_EFFECT_MIRACLE_EYE:CHECK(d->miracle);break;
            case BD_EFFECT_LUNAR_DANCE:CHECK(!b.mon[0].hp && b.healing_wish[0]);break;
            case BD_EFFECT_MULTI_STAT_UP:case BD_EFFECT_ACUPRESSURE: {
                int raised=0;
                for (int k=0;k<7;k++) raised+=a->stage[k]>0;
                CHECK(raised>0);
                break;
            }
            case BD_EFFECT_EMBARGO:CHECK(d->embargo);break;
            case BD_EFFECT_HEAL_BLOCK:CHECK(d->heal_block);break;
            case BD_EFFECT_POWER_TRICK:CHECK(a->power_trick);break;
            case BD_EFFECT_GASTRO_ACID:CHECK(d->suppressed);break;
            case BD_EFFECT_WORRY_SEED:CHECK(b.mon[1].ability==BD_INSOMNIA);break;
            case BD_EFFECT_AQUA_RING:CHECK(a->aqua_ring);break;
            case BD_EFFECT_MAGNET_RISE:CHECK(a->magnet);break;
            case BD_EFFECT_TRICK_ROOM:CHECK(b.trick_room);break;
            case BD_EFFECT_CAPTIVATE:CHECK(d->stage[3]==-2);break;
            case BD_EFFECT_SP_ATK_AND_ATK_UP:CHECK(a->stage[0]==1 && a->stage[3]==1);break;
            case BD_EFFECT_TERRAIN:CHECK(b.terrain!=BT_NONE);break;
            case BD_EFFECT_TOPSY_TURVY:CHECK(d->stage[0]==-2 && d->stage[1]==-2);break;
            case BD_EFFECT_NO_RETREAT:CHECK(a->no_retreat && a->stage[0]==1);break;
            case BD_EFFECT_EVO_BOOST:CHECK(a->stage[0]==2 && a->stage[4]==2);break;
            default:CHECK(false);
            }
        }
        n++;
    }
    CHECK(n==193);
    printf("All %d status moves met their success or deliberate failure conditions\n",n);
}
static void parity_switches(void) {
    uint32_t saved=stream;
    // Exact byte thresholds in AI SwitchSometimes / SwitchOften. Seeds
    // are the first xorshift values yielding the noted high byte.
    static const struct {
        uint16_t seed;
        uint8_t class_id,scenario;
        bool withdraw;
    } cases[]={
        {3072,2,0,true}, {3264,2,0,false},   // 49/50, ordinary counter
        {7936,23,0,true}, {8448,23,0,false}, // 127/128, frequent switching
        {1,1,0,false},                       // fixed order
        {7936,2,1,true}, {8448,2,1,false},   // 127/128, immune counter
        {12352,23,1,true}, {13184,23,1,false}, // 199/200
        {3072,2,2,false}, {3264,2,2,true},   // 49/50, last perish tick
        {576,23,2,false}, {640,23,2,true}
    };
    sample=39;
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) {
        subject=i;
        reset();
        bool known=cases[i].scenario==1;
        load(&party,known?BD_PIKACHU:BD_CHARMANDER,40,BD_SPLASH,0);
        load(&enemy,known?BD_SQUIRTLE:BD_BULBASAUR,40,BD_TACKLE,0);
        if (cases[i].scenario==2) load(&enemy,BD_BULBASAUR,40,BD_TACKLE,0);
        load(&enemy,known?BD_DIGLETT:BD_SQUIRTLE,40,known?BD_MUD_SLAP:BD_WATER_GUN,0);
        if (known) {
            // Activate the immunity route by actually observing a weak
            // Electric hit. The safest counter is eligible even at 1 HP.
            hp(&enemy,1,1);
            extra_move(&party,0,1,BD_THUNDERSHOCK);
        }
        start(true,false);
        if (known) {
            move(1);
            CHECK(b.revealed[0][0]==BD_THUNDERSHOCK && b.counter_move[0]==BD_THUNDERSHOCK);
        } else if (cases[i].scenario==2) b.effect[1].perish=1;
        b.trainer_class[0]=cases[i].class_id;
        b.rng=cases[i].seed;
        move(0);
        CHECK(events(BE_RECALL,1)==cases[i].withdraw);
        if (cases[i].withdraw) CHECK(b.index[1]==enemy.count-1);
    }

    // A newly revealed status move puts the player in a different
    // category from a player who has not yet revealed any moves.
    for (int i=0;i<6;i++) {
        subject=20+i;
        reset();
        load(&party,BD_CHARMANDER,40,BD_SPLASH,0);
        load(&enemy,BD_BULBASAUR,40,BD_TACKLE,0);
        load(&enemy,BD_SQUIRTLE,40,i==2?BD_TACKLE:BD_WATER_GUN,0);
        int quarter=(snapshot(&enemy.slot[1]).max_hp+3)/4;
        hp(&enemy,1,quarter-(i==1));
        start(true,false);
        if (i==3) move(0);
        if (i==4) b.effect[1].ingrain=true;
        if (i==5) {
            b.revealed[0][0]=BD_EMBER;
            b.revealed[0][1]=b.counter_move[0]=BD_SPLASH;
        }
        b.trainer_class[0]=2;
        b.rng=1;
        move(0);
        CHECK(events(BE_RECALL,1)==(i==0 || i==5));
    }

    // Both sides independently consider the player across from them.
    // No two switch actions can select the same reserve, and split
    // trainers cannot borrow each other's team members.
    for (int i=0;i<4;i++) {
        subject=30+i;
        reset();
        load(&party,BD_CHARMANDER,40,BD_SPLASH,0);
        load(&party,i==1?BD_SQUIRTLE:BD_CHARMANDER,40,BD_SPLASH,0);
        if (i>=2) b.trainer_split=3;
        for (int j=0;j<2;j++) {
            load(&enemy,BD_BULBASAUR,40,BD_TACKLE,0);
            if (i>=2) {
                load(&enemy,BD_SQUIRTLE,40,i==3 && j==0?BD_TACKLE:BD_WATER_GUN,0);
                load(&enemy,BD_SQUIRTLE,40,BD_TACKLE,0);
            }
        }
        if (i<2) for (int j=0;j<2;j++) load(&enemy,BD_SQUIRTLE,40,BD_WATER_GUN,0);
        start(true,true);
        b.trainer_class[0]=b.trainer_class[1]=2;
        b.rng=1;
        move(0); move(0);
        CHECK(b.index[1]==(i<2?2:i==2?1:0));
        CHECK(b.index[3]==(i==0?3:i==1?1:4));
        CHECK(b.revealed[0][0]==BD_SPLASH && b.revealed[1][0]==BD_SPLASH);
    }
    subject=40;
    setup(BD_SPLASH,BD_SPLASH);
    load(&party,BD_SQUIRTLE,35,BD_SPLASH,0);
    extra_move(&party,0,1,BD_GROWL);
    extra_move(&party,0,2,BD_TAIL_WHIP);
    extra_move(&party,0,3,BD_LEER);
    start(true,false);
    move(0); move(0); move(1); move(2); move(3);
    CHECK(b.revealed[0][0]==BD_SPLASH && b.revealed[0][3]==BD_LEER);
    b.mon[0].move[0]=BD_WITHDRAW;
    move(0);
    CHECK(b.revealed[0][0]==BD_GROWL && b.revealed[0][3]==BD_WITHDRAW);
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(!b.revealed[0][0] && !b.counter_move[0]);
    stream=saved;
}
static void parity_forgetting_and_pp(void) {
    uint32_t saved=stream;
    static const uint16_t field[]={
        BD_CUT,BD_FLY,BD_SURF,BD_STRENGTH,BD_WHIRLPOOL,BD_ROCK_SMASH,
        BD_WATERFALL,BD_DIVE,BD_ROCK_CLIMB
    };
    sample=40;
    for (unsigned i=0;i<sizeof(field)/sizeof(*field);i++) {
        subject=field[i];
        setup(BD_SPLASH,BD_SPLASH);
        extra_move(&party,0,1,field[i]);
        extra_move(&party,0,2,BD_TACKLE);
        extra_move(&party,0,3,BD_GROWL);
        start(true,false);
        b.phase=BATTLE_LEARN_REQUIRED;
        b.recipient=0;
        b.learn_move=BD_EMBER;
        CHECK(!battle_can_choose(&b,BATTLE_LEARN,1) && !battle_choose(&b,BATTLE_LEARN,1));
        CHECK(battle_can_choose(&b,BATTLE_LEARN,-1) && battle_can_choose(&b,BATTLE_LEARN,2));
        CHECK(snapshot(&party.slot[0]).move[1]==field[i]);
    }
    // Three boosts on a 40 PP move add seven each. The raw top two
    // bits carry the boost count through both party and catch paths.
    for (int i=0;i<2;i++) {
        subject=i?BD_LUNAR_DANCE:BD_HEALING_WISH;
        setup(subject,BD_SPLASH);
        load(&party,BD_SQUIRTLE,35,BD_SPLASH,0);
        hp(&party,1,2);
        party.slot[1].bytes[PM_PP]=0xc1;
        party.slot[1].bytes[PM_STATUS]=BS_BURN;
        start(true,false);
        move(0);
        CHECK(b.phase==BATTLE_SWITCH_REQUIRED);
        act(BATTLE_SWITCH,1,-1,0,false);
        CHECK(!b.mon[0].status && b.mon[0].hp==b.mon[0].max_hp);
        CHECK(b.mon[0].pp[0]==(i?61:1));
        CHECK(party.slot[1].bytes[PM_PP]==(i?0xfd:0xc1));
    }
    subject=BAG_HEAL_BALL;
    reset();
    load(&party,BD_CHARMANDER,40,BD_SPLASH,0);
    load(&enemy,BD_RATTATA,10,BD_SPLASH,0);
    hp(&enemy,0,1);
    enemy.slot[0].bytes[PM_PP]=0xc1;
    enemy.slot[0].bytes[PM_STATUS]=BS_BURN;
    CHECK(bag_add(&bag,subject,1));
    start(false,false);
    act(BATTLE_BALL,0,-1,subject,false);
    CHECK(b.result==BATTLE_CAUGHT && party.slot[1].bytes[PM_PP]==0xfd);
    stream=saved;
}
static void parity_status_edges(void) {
    uint32_t saved=stream;
    sample=41;
    for (subject=0;subject<6;subject++) {
        reset();
        load(&party,BD_SQUIRTLE,40,BD_PSYCHO_SHIFT,0);
        load(&enemy,subject==1?BD_CHARMANDER:BD_SNORLAX,40,BD_SPLASH,
             subject==4?BAG_LUM_BERRY:0);
        start(true,false);
        b.mon[0].ability=BD_NO_GUARD;
        b.mon[1].ability=subject==2?BD_WATER_VEIL:BD_BATTLE_ARMOR;
        int status=subject==5?BS_TOXIC|BS_POISON:BS_BURN;
        b.mon[0].status=status;
        if (!subject) b.mon[1].status=BS_POISON;
        if (subject==3) { b.terrain=BT_MISTY; b.terrain_turns=4; }
        move(0);
        if (subject<4) {
            CHECK(b.mon[0].status==status && b.mon[1].status==(subject?0:BS_POISON));
            CHECK(events(BE_FAILED,-1));
        } else {
            CHECK(!b.mon[0].status && b.mon[1].status==(subject==4?0:status));
            CHECK(!b.mon[1].item);
        }
    }

    // ModernOHKOAccuracy's level and Ice restrictions precede both No
    // Guard and Lock-On. Valid targets still get a guaranteed hit.
    for (subject=10;subject<16;subject++) {
        reset();
        load(&party,BD_SQUIRTLE,40,subject==10?BD_HORN_DRILL:BD_SHEER_COLD,0);
        load(&enemy,subject==11 || subject==12?BD_LAPRAS:BD_SNORLAX,subject==10?41:40,BD_SPLASH,0);
        start(true,false);
        b.mon[0].ability=subject==12 || subject==15?BD_TORRENT:BD_NO_GUARD;
        b.mon[1].ability=subject==13?BD_STURDY:BD_BATTLE_ARMOR;
        if (subject==12 || subject==15) { b.effect[0].lock_on=1; b.effect[0].lock_target=1; }
        move(0);
        CHECK((b.result==BATTLE_WON)==(subject>=14));
        CHECK(events(BE_IMMUNE,1)==(subject<14));
    }

    // HitSelfInConfusion uses the regular damage ratio and Reflect.
    // It bypasses the user's offensive held gear and ordinary variance.
    for (subject=20;subject<24;subject++) {
        reset();
        load(&party,BD_SQUIRTLE,40,BD_SPLASH,subject==21?BAG_CHOICE_BAND:
             subject==23?BAG_FOCUS_SASH:0);
        load(&enemy,BD_SNORLAX,40,BD_SPLASH,0);
        start(true,false);
        b.effect[0].confused=true;
        b.effect[0].confusing=3;
        b.mon[0].spe=200; b.mon[1].spe=50;
        b.mon[0].atk=subject==23?999:100;
        b.mon[0].def=subject==23?1:100;
        if (subject==22) b.team[0].reflect=5;
        int hp0=b.mon[0].hp;
        b.rng=1;
        move(0);
        CHECK(events(BE_RESIDUAL,0) && !saw_move(0,BD_SPLASH));
        if (subject==23) CHECK(b.mon[0].hp==1 && !b.mon[0].item);
        else CHECK(hp0-b.mon[0].hp==(subject==22?9:16));
    }
    stream=saved;
}

static void parity_remaining(void) {
    uint32_t saved=stream;
    sample=42;
    CHECK(!battle_remaining(NULL,true));
    for (subject=0;subject<4;subject++) {
        reset();
        load(&party,BD_SQUIRTLE,50,BD_SWIFT,0);
        load(&enemy,BD_CHARMANDER,5,BD_SPLASH,0);
        if (subject>=2) load(&enemy,BD_CHARMANDER,5,BD_SPLASH,0);
        if (subject%2) load(&enemy,BD_CHARMANDER,5,BD_SPLASH,0);
        start(subject!=0,subject>=2);
        CHECK(battle_remaining(&b,false) && battle_remaining(&b,true));
        CHECK(battle_choose(&b,BATTLE_MOVE,0));
        int fainted=0;
        while (b.phase==BATTLE_EVENT) {
            inspect();
            if (b.event.kind==BE_FAINT) {
                fainted++;
                CHECK(battle_remaining(&b,false));
                CHECK(battle_remaining(&b,true)==(bool)(subject%2));
                CHECK(b.fainted&(1u<<b.event.side));
            }
            CHECK(battle_advance(&b));
        }
        CHECK(fainted==(subject>=2?2:1));
        CHECK((b.result==BATTLE_WON)==!(subject%2));
    }
    stream=saved;
}
static void parity_field_items(void) {
    uint32_t saved=stream;
    sample=43;
    // All three attachment operations must leave Mail on its original
    // owner. The protected item also gives no Knock Off power bonus.
    const int moves[]={BD_THIEF,BD_TRICK,BD_KNOCK_OFF};
    for (subject=0;subject<3;subject++) {
        setup(moves[subject],BD_SPLASH);
        party_set_item(&enemy.slot[0],BAG_POSTCARD);
        start(true,false);
        move(0);
        CHECK(!b.mon[0].item && b.mon[1].item==BAG_POSTCARD);
    }
    subject=4;
    int plain=gear_hit(BD_SQUIRTLE,BD_SNORLAX,BD_KNOCK_OFF,0,0,false);
    CHECK(gear_hit(BD_SQUIRTLE,BD_SNORLAX,BD_KNOCK_OFF,0,BAG_FLOWER_MAIL,false)==plain);
    CHECK(gear_hit(BD_SQUIRTLE,BD_SNORLAX,BD_KNOCK_OFF,0,BAG_CHARCOAL,false)>plain);
    subject=5;
    setup(BD_SPLASH,BD_TRICK);
    party_set_item(&party.slot[0],BAG_CHARCOAL);
    start(false,false);
    move(0);
    CHECK(b.mon[0].item==BAG_CHARCOAL && !b.mon[1].item);
    subject=6;
    setup(BD_TACKLE,BD_SPLASH);
    party_set_item(&enemy.slot[0],BAG_STICKY_BARB);
    start(true,false);
    b.mon[1].ability=BD_STICKY_HOLD;
    move(0);
    CHECK(b.mon[0].item==BAG_STICKY_BARB && !b.mon[1].item);
    for (subject=7;subject<=8;subject++) {
        setup(BD_THIEF,BD_SPLASH);
        party_set_item(&enemy.slot[0],BAG_CHARCOAL);
        start(true,false);
        b.mon[1].ability=BD_STICKY_HOLD;
        if (subject==8) b.mon[1].hp=1;
        move(0);
        CHECK((b.mon[0].item==BAG_CHARCOAL)==(subject==8));
    }

    // Room Service triggers on entry, after Recycle, or when Embargo
    // expires. A terrain seed acquired through Trick activates at once.
    subject=9;
    setup(BD_TRICK_ROOM,BD_SPLASH);
    load(&party,BD_SQUIRTLE,35,BD_RECYCLE,BAG_ROOM_SERVICE);
    start(true,false);
    move(0);
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(!b.mon[0].item && b.effect[0].stage[2]==-1);
    move(0);
    CHECK(!b.mon[0].item && b.effect[0].stage[2]==-2);
    subject=10;
    setup(BD_SPLASH,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_ROOM_SERVICE);
    start(true,false);
    b.trick_room=4;
    b.effect[0].embargo=1;
    move(0);
    CHECK(!b.mon[0].item && b.effect[0].stage[2]==-1);
    subject=11;
    setup(BD_TRICK,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_PSYCHIC_SEED);
    start(true,false);
    b.terrain=BT_PSYCHIC;
    b.terrain_turns=4;
    move(0);
    CHECK(!b.mon[0].item && !b.mon[1].item && b.effect[1].stage[4]==1);
    stream=saved;
}
static void parity_damage_history(void) {
    uint32_t saved=stream;
    sample=44;
    int plain=0;
    // Rocky Helmet hurts the foe before Assurance. It counts as HP
    // loss for Assurance, without supplying a direct hit for Counter.
    for (subject=0;subject<2;subject++) {
        setup(BD_ASSURANCE,BD_TACKLE);
        if (subject) party_set_item(&party.slot[0],BAG_ROCKY_HELMET);
        start(true,false);
        b.mon[0].ability=BD_NO_GUARD;
        b.mon[1].ability=BD_BATTLE_ARMOR;
        b.mon[0].spe=50; b.mon[1].spe=100;
        b.mon[0].atk=80; b.mon[1].def=80; b.mon[1].atk=10;
        b.rng=0x12345678;
        move(0);
        CHECK(b.effect[1].last_received==dealt(1));
        if (!subject) plain=dealt(1);
        else CHECK(plain>0 && dealt(1)>plain*3/2);
    }
    // Revenge reads the user's direct-hit flag even when it strikes
    // someone else. Counter cannot retaliate against a partner.
    for (subject=2;subject<5;subject++) {
        reset();
        load(&party,BD_SNORLAX,40,subject==4?BD_COUNTER:BD_REVENGE,0);
        load(&party,BD_SQUIRTLE,10,subject==2?BD_SPLASH:BD_TACKLE,0);
        load(&enemy,BD_SNORLAX,80,BD_SPLASH,0);
        load(&enemy,BD_SQUIRTLE,40,BD_SPLASH,0);
        start(true,true);
        b.mon[0].atk=80; b.mon[1].def=80;
        b.mon[0].ability=b.mon[1].ability=BD_BATTLE_ARMOR;
        b.mon[2].ability=BD_NO_GUARD;
        b.rng=0x12345678;
        move(0);
        if (subject==2) move(0);
        else act(BATTLE_MOVE,0,0,0,false);
        if (subject==2) plain=dealt(1);
        if (subject==3) CHECK(plain>0 && dealt(1)>plain*3/2);
        if (subject==4) CHECK(dealt(0) && !dealt(2) && !dealt(1) && events(BE_FAILED,0));
    }
    subject=5;
    reset();
    load(&party,BD_SNORLAX,80,BD_COUNTER,0);
    load(&enemy,BD_SQUIRTLE,25,BD_U_TURN,0);
    load(&enemy,BD_CHARMANDER,25,BD_SPLASH,0);
    start(true,false);
    move(0);
    CHECK(dealt(0)>0 && b.index[1]==1 && !dealt(1) && events(BE_FAILED,0));
    stream=saved;
}
static int first_move_side(void) {
    for (unsigned i=0;i<logged;i++) if (logbook[i].kind==BE_USED) return logbook[i].side;
    return -1;
}
static void parity_late_targets(void) {
    uint32_t saved=stream;
    sample=54;
    // The chosen ally faints before its partner moves. Support may not
    // hit a foe or retarget the user. Ability redirection still runs.
    const int moves[]={BD_POLLEN_PUFF,BD_ACUPRESSURE,BD_FLING,BD_WATER_GUN};
    for (subject=0;subject<4;subject++) {
        reset();
        load(&party,BD_RIBOMBEE,40,moves[subject],subject==2?BAG_MAGIC_POWDER:0);
        load(&party,BD_DUGTRIO,40,BD_MEMENTO,0);
        load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
        load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
        start(true,true);
        b.mon[2].spe=999;
        b.mon[0].ability=BD_PROTEAN;
        if (subject==3) b.mon[1].ability=BD_STORM_DRAIN;
        int pp=b.mon[0].pp[0];
        act(BATTLE_MOVE,0,2,0,false);
        move(0);
        CHECK(events(BE_FAINT,2) && b.mon[0].pp[0]==pp-1 && !events(BE_DAMAGE,-1));
        if (subject==3) CHECK(b.effect[1].stage[3]==1);
        else {
            CHECK(events(BE_FAILED,0) && !b.effect[0].protean);
            for (int i=0;i<7;i++) CHECK(!b.effect[0].stage[i]);
        }
        if (subject==2) CHECK(b.mon[0].item==BAG_MAGIC_POWDER);
    }
    // A selected foe that disappears still redirects to the other foe.
    subject=4;
    setup(BD_TACKLE,BD_SPLASH);
    load(&party,BD_DRATINI,40,BD_DRAGON_RAGE,0);
    load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
    hp(&enemy,0,1);
    start(true,true);
    b.mon[2].spe=999;
    act(BATTLE_MOVE,0,1,0,false);
    act(BATTLE_MOVE,0,1,0,false);
    CHECK(events(BE_FAINT,1) && events(BE_DAMAGE,3));
    // Luana selects Fling on a valid Marowak. A faster Magic Powder
    // makes it Psychic before Alakazam acts, cancelling the second throw.
    subject=5;
    reset();
    load(&party,BD_SNORLAX,40,BD_FLING,BAG_MAGIC_POWDER);
    load(&party,BD_SNORLAX,40,BD_SPLASH,0);
    load(&enemy,BD_ALAKAZAM,50,BD_FLING,BAG_MAGIC_POWDER);
    extra_move(&enemy,0,1,BD_SWIFT);
    load(&enemy,BD_MAROWAK,50,BD_SPLASH,0);
    CHECK(battle_begin_trainer(&b,&enemy,true));
    b.trainer_class[0]=4;
    drain();
    b.mon[0].spe=999;
    act(BATTLE_MOVE,0,3,0,false);
    move(0);
    CHECK(b.effect[3].type[0]==BD_PSYCHIC_TYPE && events(BE_DAMAGE,3)==1);
    CHECK(saw_move(1,BD_FLING) && events(BE_FAILED,1) && b.mon[1].item==BAG_MAGIC_POWDER);
    stream=saved;
}
static void parity_acceleration(void) {
    uint32_t saved=stream;
    sample=55;
    // Singles call RollMoveAcceleration only after priority and incense
    // ties. Doubles roll once per move when building the order keys.
    for (subject=0;subject<4;subject++) {
        setup(subject==1?BD_TACKLE:BD_QUICK_ATTACK,BD_SPLASH);
        extra_move(&party,0,1,BD_SPLASH);
        hp(&party,0,5);
        if (subject!=2) party_set_item(&party.slot[0],BAG_CUSTAP_BERRY);
        if (subject==1) party_set_item(&enemy.slot[0],BAG_LAGGING_TAIL);
        if (subject==3) {
            load(&party,BD_SNORLAX,50,BD_SPLASH,0);
            load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
        }
        start(true,subject==3);
        b.mon[0].spe=12;
        b.mon[1].spe=210;
        if (subject==2) b.effect[0].eaten_custap=true;
        move(0);
        if (subject==3) {
            move(0);
            CHECK(!b.mon[0].item && first_move_side()==0);
            continue;
        }
        CHECK(first_move_side()==0);
        if (subject==2) CHECK(b.effect[0].eaten_custap);
        else CHECK(b.mon[0].item==BAG_CUSTAP_BERRY);
        if (subject==1) b.effect[1].embargo=3;
        move(1);
        CHECK(first_move_side()==0 && !b.mon[0].item && !b.effect[0].eaten_custap);
        move(1);
        CHECK(first_move_side()==1);
    }
    // Skill Swap can give Protean to a dual-type partner. Matching one
    // of the two types still changes it to a single type on first use.
    subject=4;
    reset();
    load(&party,BD_PIDGEY,25,BD_TACKLE,0);
    extra_move(&party,0,1,BD_GUST);
    load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
    start(true,false);
    b.mon[0].ability=BD_PROTEAN;
    move(0);
    CHECK(b.effect[0].protean && b.effect[0].type[0]==BD_NORMAL && b.effect[0].type[1]==BD_NORMAL);
    move(1);
    CHECK(b.effect[0].type[0]==BD_NORMAL);
    stream=saved;
}
static void parity_entry_effects(void) {
    uint32_t saved=stream;
    sample=56;
    // Roar and Whirlwind fail before the target acts. Dragon Tail can
    // still drag it out, except against fixed-order trainer parties.
    for (subject=0;subject<6;subject++) {
        int move_id=subject<2?BD_ROAR:subject<4?BD_WHIRLWIND:BD_DRAGON_TAIL;
        setup(move_id,subject%2?BD_TRICK_ROOM:BD_SPLASH);
        load(&enemy,BD_SQUIRTLE,40,BD_SPLASH,0);
        start(true,false);
        b.trainer_class[0]=subject%2?0:1;
        b.mon[0].ability=b.mon[1].ability=BD_NO_ABILITY;
        b.mon[0].spe=999;
        b.rng=0x87354324;
        move(0);
        CHECK(first_move_side()==(subject%2?0:1));
        CHECK(b.index[1]==(subject==5));
        if (move_id==BD_DRAGON_TAIL) CHECK(events(BE_DAMAGE,1));
        else CHECK(events(BE_FAILED,0));
    }
    // An undamaged replacement leaves the wish on its slot. Lunar Dance
    // alone recognizes an otherwise healthy entrant that needs only PP.
    for (subject=6;subject<10;subject++) {
        bool lunar=subject%2;
        setup(lunar?BD_LUNAR_DANCE:BD_HEALING_WISH,BD_SPLASH);
        load(&party,BD_SQUIRTLE,40,BD_SPLASH,0);
        load(&party,BD_PIDGEY,40,BD_SPLASH,0);
        if (subject>=8) party.slot[1].bytes[PM_PP]=1;
        hp(&party,2,7);
        start(true,false);
        move(0);
        act(BATTLE_SWITCH,1,-1,0,false);
        if (subject==9) CHECK(!b.healing_wish[0] && b.mon[0].pp[0]==40);
        else CHECK(b.healing_wish[0]==(lunar?2:1));
        act(BATTLE_SWITCH,2,-1,0,false);
        CHECK(!b.healing_wish[0] && b.mon[0].hp==(subject==9?7:b.mon[0].max_hp));
    }
    // The source's RoostDefendingTypes treats a pure Flying defender
    // as Normal for the rest of the turn. Mixed types retain the other type.
    for (subject=10;subject<12;subject++) {
        setup(BD_ROOST,BD_SHADOW_BALL);
        hp(&party,0,50);
        start(true,false);
        b.effect[0].type[0]=BD_FLYING;
        b.effect[0].type[1]=subject==10?BD_FLYING:BD_FIRE;
        b.mon[0].spe=999;
        move(0);
        CHECK(events(BE_IMMUNE,0)==(subject==10) && events(BE_DAMAGE,0)==(subject==11));
        CHECK(!b.effect[0].roost && b.effect[0].type[0]==BD_FLYING);
    }
    stream=saved;
}
static void parity_pursuit(void) {
    uint32_t saved=stream;
    sample=57;
    int base=0;
    for (subject=0;subject<2;subject++) {
        stream=saved;
        setup(BD_SPLASH,BD_PURSUIT);
        load(&party,BD_RATTATA,40,BD_SPLASH,0);
        start(true,false);
        b.mon[1].spe=999;
        b.mon[1].atk=40;
        b.rng=0x19353454;
        if (!subject) { move(0); base=dealt(0); CHECK(base); }
        else {
            act(BATTLE_SWITCH,1,-1,0,false);
            CHECK(dealt(0)==2*base && b.index[0]==1 && b.mon[0].hp==b.mon[0].max_hp);
        }
    }
    const int pivots[]={BD_U_TURN,BD_VOLT_SWITCH,BD_PARTING_SHOT,BD_CHILLY_RECEPTION,BD_U_TURN};
    for (subject=2;subject<7;subject++) {
        setup(pivots[subject-2],BD_PURSUIT);
        load(&party,BD_RATTATA,40,BD_SPLASH,0);
        if (subject==6) hp(&party,0,1);
        start(true,false);
        b.mon[0].spe=999;
        b.mon[1].atk=40;
        b.mon[1].ability=BD_NO_ABILITY;
        move(0);
        CHECK(b.phase==BATTLE_SWITCH_REQUIRED && first_move_side()==0);
        CHECK(events(BE_DAMAGE,0)==1 && events(BE_FAINT,0)==(subject==6));
        CHECK(b.mon[1].pp[0]==bd_move(BD_PURSUIT)->pp-1);
        act(BATTLE_SWITCH,1,-1,0,false);
        CHECK(b.mon[0].hp==b.mon[0].max_hp && !saw_move(1,BD_PURSUIT));
    }
    // In doubles a player's Pursuit against the pivoting foe can jump an
    // intervening move, but the other foe must still take its own turn.
    subject=7;
    reset();
    load(&party,BD_SNORLAX,50,BD_PURSUIT,0);
    load(&party,BD_SNORLAX,50,BD_SPLASH,0);
    load(&enemy,BD_SCIZOR,50,BD_U_TURN,0);
    load(&enemy,BD_SNORLAX,50,BD_SPLASH,0);
    load(&enemy,BD_RATTATA,40,BD_SPLASH,0);
    start(true,true);
    b.mon[2].ability=BD_WONDER_GUARD;
    b.mon[1].spe=400; b.mon[3].spe=300; b.mon[2].spe=200; b.mon[0].spe=100;
    act(BATTLE_MOVE,0,1,0,false); move(0);
    int seq=0,order[]={1,0,3,2};
    for (unsigned j=0;j<logged;j++) if (logbook[j].kind==BE_USED) {
        CHECK(seq<4 && logbook[j].side==order[seq]);
        seq++;
    }
    CHECK(seq==4 && dealt(1) && b.index[1]==2 && b.mon[1].hp==b.mon[1].max_hp);
    stream=saved;
}
static void parity_defense_scripts(void) {
    uint32_t saved=stream;
    sample=65;
    // The scripts check Protect, hiding and Substitute independently.
    for (subject=0;subject<6;subject++) {
        static const uint16_t moves[]={BD_MEAN_LOOK,BD_HEART_SWAP,BD_PSYCH_UP,BD_MIMIC,BD_HEART_SWAP,BD_CURSE};
        setup(moves[subject],subject==1 || subject==3?BD_SPLASH:BD_PROTECT);
        start(true,false);
        b.mon[1].spe=999;
        if (subject<5) b.effect[1].substitute=20;
        b.effect[1].stage[0]=2;
        if (subject==5) b.effect[0].type[0]=BD_GHOST;
        move(0);
        if (subject==0) CHECK(b.effect[1].trapped);
        if (subject==1) CHECK(b.effect[0].stage[0]==2 && !b.effect[1].stage[0]);
        if (subject==2) CHECK(b.effect[0].stage[0]==2 && b.effect[1].stage[0]==2);
        if (subject==3) CHECK(b.mon[0].move[0]==BD_SPLASH);
        if (subject==4) CHECK(!b.effect[0].stage[0] && b.effect[1].stage[0]==2);
        if (subject==5) CHECK(b.effect[1].cursed && b.mon[0].hp<b.mon[0].max_hp);
    }
    for (subject=6;subject<8;subject++) {
        setup(BD_CURSE,BD_SPLASH);
        start(true,false);
        b.mon[0].ability=subject==7?BD_CONTRARY:BD_NO_ABILITY;
        b.effect[0].stage[0]=b.effect[0].stage[1]=subject==7?-6:6;
        move(0);
        CHECK(events(BE_FAILED,0) && !b.effect[0].stage[2]);
    }
    for (subject=8;subject<10;subject++) {
        setup(subject==8?BD_FORESIGHT:BD_MIRACLE_EYE,BD_SPLASH);
        start(true,false);
        move(0);
        CHECK(b.effect[1].identified || b.effect[1].miracle);
        move(0);
        CHECK(events(BE_FAILED,0)==(subject==8));
    }
    // Same random byte. Sacred Sword ignores evasion, Miracle Eye ignores
    // positive evasion, and only Foresight can clear an accuracy deficit.
    for (subject=10;subject<15;subject++) {
        setup(subject==10?BD_SACRED_SWORD:BD_TACKLE,BD_SPLASH);
        start(true,false);
        b.mon[0].ability=b.mon[1].ability=BD_NO_ABILITY;
        b.mon[1].spe=999;
        b.effect[1].stage[6]=6;
        b.effect[1].miracle=subject==12 || subject==13;
        b.effect[1].identified=subject==14;
        if (subject>=13) b.effect[0].stage[5]=-6;
        b.rng=100;
        move(0);
        CHECK(events(BE_MISS,0)==(subject==11 || subject==13));
        CHECK((dealt(1)>0)==(subject==10 || subject==12 || subject==14));
    }
    stream=saved;
}
static void parity_matchup(void) {
    uint32_t saved=stream;
    sample=64;subject=0;
    setup(BD_SCRATCH,BD_SPLASH);
    load(&party,BD_PIKACHU,35,BD_THUNDERBOLT,0);
    load(&enemy,BD_GYARADOS,35,BD_SPLASH,0);
    start(true,true);
    b.mon[0].ability=b.mon[2].ability=BD_NO_ABILITY;
    CHECK(battle_matchup(&b,0,1,BD_THUNDERBOLT)==10);
    CHECK(battle_matchup(&b,0,3,BD_THUNDERBOLT)==40);
    CHECK(battle_matchup(&b,2,3,BD_FREEZE_DRY)==40);
    CHECK(battle_matchup(&b,0,3,BD_EMBER)==5);
    CHECK(battle_matchup(&b,0,3,BD_EARTHQUAKE)==0);
    CHECK(battle_matchup(&b,2,1,BD_WILL_O_WISP)==-1);
    CHECK(battle_move_type(&b,2,BD_WILL_O_WISP)==BD_FIRE);
    CHECK(battle_matchup(&b,2,0,BD_POLLEN_PUFF)==-1);
    CHECK(battle_matchup(&b,2,-1,BD_SCRATCH)==-1);
    CHECK(battle_matchup(&b,4,1,BD_SCRATCH)==-1);
    CHECK(battle_matchup(&b,2,3,0)==-1 && battle_matchup(NULL,0,1,BD_EMBER)==-1);
    CHECK(battle_move_type(NULL,2,BD_SPLASH)==-1 && battle_move_type(&b,0,65535)==-1);
    CHECK(battle_move_type(&b,-1,BD_SPLASH)==-1);
    b.mon[3].hp=0;
    CHECK(battle_matchup(&b,0,3,BD_THUNDERBOLT)==-1 && battle_move_type(&b,3,BD_SPLASH)==-1);
    b.mon[3].hp=b.mon[3].max_hp;
    // The label follows the disguise. No detector for a hidden defensive
    // ability, Ring Target, Iron Ball or Air Balloon in either doubles slot.
    subject=1;
    b.effect[1].illusion=BD_GYARADOS;
    b.mon[1].ability=BD_CRYSTAL_BODY;
    b.mon[1].item=BAG_RING_TARGET;
    b.mon[3].item=BAG_IRON_BALL;
    CHECK(battle_matchup(&b,0,1,BD_THUNDERBOLT)==40);
    CHECK(battle_matchup(&b,0,1,BD_EMBER)==5);
    CHECK(battle_matchup(&b,0,1,BD_EARTHQUAKE)==0);
    CHECK(battle_matchup(&b,0,3,BD_EARTHQUAKE)==0);
    b.gravity=3;
    CHECK(battle_matchup(&b,0,3,BD_EARTHQUAKE)==10);
    b.gravity=0;
    b.effect[1].illusion=0;
    b.mon[1].ability=BD_LEVITATE;
    b.mon[1].item=BAG_AIR_BALLOON;
    CHECK(battle_matchup(&b,0,1,BD_EARTHQUAKE)==10);
    b.effect[1].type[0]=BD_DRAGON; b.effect[1].type[1]=BD_WATER;
    CHECK(battle_matchup(&b,0,1,BD_EMBER)==2);
    b.effect[1].type[0]=b.effect[1].type[1]=BD_GHOST;
    CHECK(battle_matchup(&b,0,1,BD_SCRATCH)==0 && battle_matchup(&b,0,1,BD_STRUGGLE)==10);
    b.mon[0].ability=BD_SCRAPPY;
    CHECK(battle_matchup(&b,0,1,BD_SCRATCH)==10);
    subject=2;
    b.mon[0].ability=BD_GALVANIZE;
    CHECK(battle_move_type(&b,0,BD_SCRATCH)==BD_ELECTRIC);
    CHECK(battle_matchup(&b,0,3,BD_SCRATCH)==40);
    b.mon[0].ability=BD_NO_ABILITY;
    b.mon[0].item=BAG_PECHA_BERRY;
    CHECK(battle_move_type(&b,0,BD_NATURAL_GIFT)==BD_ELECTRIC);
    CHECK(battle_matchup(&b,0,3,BD_NATURAL_GIFT)==40);
    memset(b.mon[0].iv,31,sizeof(b.mon[0].iv));
    CHECK(battle_move_type(&b,0,BD_HIDDEN_POWER)==BD_DARK);
    b.mon[0].species=BD_TAUROS_BLAZE;
    CHECK(battle_move_type(&b,0,BD_RAGING_BULL)==BD_FIRE);
    b.weather=BW_RAIN;
    CHECK(battle_move_type(&b,0,BD_WEATHER_BALL)==BD_WATER);
    b.mon[0].item=BAG_UTILITY_UMBRELLA;
    CHECK(battle_move_type(&b,0,BD_WEATHER_BALL)==BD_NORMAL);
    b.mon[0].ability=BD_MEGA_SOL;
    CHECK(battle_move_type(&b,0,BD_WEATHER_BALL)==BD_FIRE);
    CHECK(battle_matchup(&b,0,3,BD_WEATHER_BALL)==5);
    // Opening all move descriptions cannot advance the turn, deplete
    // resources, touch the RNG, or expose an immune defender's ability.
    b.mon[1].ability=BD_WONDER_GUARD;
    Battle before=b;
    for (subject=1;subject<=BD_NUM_ATTACKS;subject++) {
        const BdMove *m=bd_move(subject);
        CHECK(battle_move_type(&b,0,subject)>=0);
        int n=battle_matchup(&b,0,1,subject);
        if (m->category==BD_STATUS) CHECK(n==-1);
        else CHECK(n==0 || n==2 || n==5 || n==10 || n==20 || n==40);
    }
    CHECK(!memcmp(&b,&before,sizeof(b)));
    stream=saved;
}
static void parity_ally_heal(void) {
    uint32_t saved=stream;
    sample=63;
    for (subject=0;subject<7;subject++) {
        setup(BD_POLLEN_PUFF,BD_SPLASH);
        load(&party,BD_SNORLAX,60,subject==0?BD_PROTECT:subject==1?BD_DIG:BD_SPLASH,0);
        load(&enemy,BD_SNORLAX,60,BD_SPLASH,0);
        hp(&party,1,1);
        start(true,true);
        b.mon[0].spe=10;
        b.mon[2].spe=400;
        b.mon[2].ability=subject==2 || subject==6?BD_BULLETPROOF:subject==3?BD_TELEPATHY:BD_NO_ABILITY;
        b.mon[0].ability=subject==4?BD_INFILTRATOR:subject==6?BD_MOLD_BREAKER:BD_NO_ABILITY;
        if (subject==4 || subject==5) b.effect[2].substitute=30;
        act(BATTLE_MOVE,0,2,0,false);
        move(0);
        bool cured=subject==4 || subject==6;
        CHECK(b.mon[2].hp==1+(cured?b.mon[2].max_hp/2:0));
        CHECK(!events(BE_DAMAGE,-1) && events(BE_HEAL,2)==cured);
    }
    stream=saved;
}
static void parity_baton_status(void) {
    uint32_t saved=stream;
    sample=62;
    for (subject=0;subject<2;subject++) {
        setup(subject?BD_EMBARGO:BD_HEAL_BLOCK,BD_SPLASH);
        start(true,false);
        b.effect[1].substitute=20;
        move(0);
        CHECK(b.effect[1].substitute==20 && !b.effect[1].embargo);
        CHECK(b.effect[1].heal_block==(subject?0:4));
    }
    for (subject=2;subject<6;subject++) {
        setup(BD_BATON_PASS,BD_SPLASH);
        int species=subject==4?BD_MIMIKYU:subject==5?BD_ZOROARK:BD_PELIPPER;
        load(&party,species,40,BD_ROOST,BAG_HEAVY_DUTY_BOOTS);
        extra_move(&party,1,1,BD_SPLASH);
        load(&party,BD_DITTO,40,BD_SPLASH,0);
        party.slot[1].bytes[PM_PERSONALITY]=(party.slot[1].bytes[PM_PERSONALITY]&31)|32;
        start(true,false);
        BattleEffects *e=b.effect;
        e->heal_block=4;
        e->embargo=3;
        e->suppressed=true;
        e->no_retreat=subject!=3;
        e->charged=e->curled=e->identified=e->minimized=true;
        e->miracle=true;
        e->stage[1]=e->stockpile=e->stock_def=1;
        if (subject==2) b.team[0].stealth_rock=true;
        if (subject==3) act(BATTLE_SWITCH,1,-1,0,false);
        else {
            move(0);
            CHECK(b.phase==BATTLE_SWITCH_REQUIRED);
            act(BATTLE_SWITCH,1,-1,0,false);
        }
        CHECK(!e->miracle && !e->stockpile && !e->stock_def);
        if (subject==3) {
            CHECK(b.weather==BW_RAIN && !e->embargo && !e->heal_block && !e->suppressed);
            CHECK(!e->no_retreat && !e->charged && !e->curled && !e->identified && !e->minimized);
            continue;
        }
        CHECK(e->heal_block==3 && e->embargo==2 && e->stage[1]==1);
        CHECK(e->suppressed==(subject!=4) && !e->illusion);
        CHECK(e->no_retreat && e->charged && e->curled && e->identified && e->minimized);
        CHECK(!battle_can_choose(&b,BATTLE_MOVE,0) && battle_can_choose(&b,BATTLE_MOVE,1));
        if (subject==2) {
            CHECK(!b.weather && b.mon[0].hp==b.mon[0].max_hp-b.mon[0].max_hp/4);
            CHECK(!battle_can_choose(&b,BATTLE_SWITCH,0));
        }
    }
    stream=saved;
}
static void parity_imposter(void) {
    uint32_t saved=stream;
    sample=61;
    // BattleCommand_Transform checks hiding and Illusion itself. It never
    // runs the attack accuracy, Protect or Substitute tests.
    for (subject=0;subject<5;subject++) {
        setup(BD_TRANSFORM,subject==1?BD_PROTECT:subject>=3?BD_DIG:BD_SPLASH);
        start(true,false);
        b.mon[0].spe=10;
        b.mon[1].spe=200;
        b.mon[1].ability=subject==2?BD_GOOD_AS_GOLD:BD_NO_ABILITY;
        if (!subject) b.effect[1].substitute=20;
        if (subject==4) {
            b.effect[0].lock_on=2;
            b.effect[0].lock_target=1;
        }
        move(0);
        bool copied=subject==0 || subject==1 || subject==4;
        CHECK(b.effect[0].transformed==copied && (b.mon[0].species==BD_SNORLAX)==copied);
        if (!subject) CHECK(b.effect[1].substitute==20);
        if (subject>=3) CHECK(b.effect[1].charging);
        CHECK(snapshot(&party.slot[0]).species==BD_CHARMANDER);
    }
    // A right-side Imposter does not copy the left foe when the slot
    // directly opposite is empty. Its chosen move can still target the left.
    for (subject=5;subject<8;subject++) {
        setup(BD_SPLASH,BD_SPLASH);
        load(&party,BD_DITTO,40,BD_TRANSFORM,0);
        party.slot[1].bytes[PM_PERSONALITY]=(party.slot[1].bytes[PM_PERSONALITY]&31)|64;
        CHECK(snapshot(&party.slot[1]).ability==BD_IMPOSTER);
        if (subject==6) load(&enemy,BD_PIKACHU,40,BD_SPLASH,0);
        start(true,subject!=7);
        if (subject==7) {
            b.effect[1].substitute=20;
            act(BATTLE_SWITCH,1,-1,0,false);
            CHECK(!b.effect[0].transformed && b.mon[0].species==BD_DITTO);
            move(0);
            CHECK(b.effect[0].transformed && b.mon[0].species==BD_SNORLAX);
        } else if (subject==6) {
            CHECK(b.effect[2].transformed && b.mon[2].species==BD_PIKACHU);
        } else {
            CHECK(!b.effect[2].transformed && b.mon[2].species==BD_DITTO);
            move(0);move(0);
            CHECK(b.effect[2].transformed && b.mon[2].species==BD_SNORLAX);
        }
    }
    stream=saved;
}
static void parity_setup_caps(void) {
    static const uint16_t moves[]={BD_GROWTH,BD_HONE_CLAWS,BD_COIL,BD_COTTON_GUARD,
        BD_QUIVER_DANCE,BD_SHELL_SMASH,BD_NO_RETREAT};
    static const uint8_t available[]={3,5,5,1,4,1,2};
    uint32_t saved=stream;
    sample=60;
    for (subject=0;subject<28;subject++) {
        int idx=subject%7,id=moves[idx];
        bool contrary=subject>=14,useful=(subject/7)%2;
        setup(BD_SPLASH,id);
        extra_move(&enemy,0,1,BD_TACKLE);
        start(true,false);
        b.mon[1].ability=contrary?BD_CONTRARY:BD_NO_ABILITY;
        b.mon[1].atk=10;
        BattleEffects *e=&b.effect[1];
        for (int i=0;i<7;i++) {
            bool lower=id==BD_SHELL_SMASH && (i==1 || i==4);
            e->stage[i]=lower!=contrary?-6:6;
        }
        if (id==BD_NO_RETREAT) e->trapped=true;
        if (useful) e->stage[available[idx]]=0;
        b.rng=1; // In a tie, this seed picks the first slot.
        move(0);
        CHECK(saw_move(1,useful?id:BD_TACKLE));
        if (useful) CHECK(e->stage[available[idx]]!=0);
    }
    stream=saved;
}
static void parity_stockpile(void) {
    uint32_t saved=stream;
    sample=59;
    // Stored changes include caps and ability modifiers at the time of use.
    // Check the whole range of each signed field, including mismatched caps.
    for (subject=0;subject<6;subject++) {
        setup(BD_STOCKPILE,BD_SPLASH);
        extra_move(&party,0,1,BD_SPIT_UP);
        extra_move(&party,0,2,BD_SWALLOW);
        if (subject!=5) hp(&party,0,5);
        start(true,false);
        int def=subject==0?6:subject==1?5:0;
        int stacks=subject==2 || subject==3?3:1;
        int delta=subject==3?-3:subject==2?6:subject==1?2:1;
        BattleEffects *e=&b.effect[0];
        e->stage[1]=def;
        b.mon[0].ability=subject==3?BD_CONTRARY:delta>1?BD_SIMPLE:BD_NO_ABILITY;
        for (int n=0;n<stacks;n++) move(0);
        CHECK(e->stockpile==stacks && e->stock_spd==delta && e->stage[4]==delta);
        CHECK(e->stock_def==(subject==0?0:subject==1?1:delta));
        b.mon[0].ability=BD_NO_ABILITY;
        if (subject==5) {
            move(2);
            CHECK(events(BE_FAILED,0) && e->stockpile==1 && e->stage[1]==1);
        }
        if (subject==4) b.effect[1].type[0]=b.effect[1].type[1]=BD_GHOST;
        move(subject>=4?1:2);
        if (subject==4) CHECK(events(BE_IMMUNE,1) && !dealt(1));
        if (subject==5) CHECK(dealt(1)>0);
        CHECK(!e->stockpile && !e->stock_def && !e->stock_spd);
        CHECK(e->stage[1]==def && !e->stage[4]);
    }
    stream=saved;
}
static void parity_ability_recipients(void) {
    uint32_t saved=stream;
    sample=58;
    // The recipient's own natural ability controls the party-wide heal.
    // Aromatherapy and Heal Bell have different immunity lists.
    for (subject=0;subject<2;subject++) {
        setup(subject?BD_AROMATHERAPY:BD_HEAL_BELL,BD_SPLASH);
        load(&party,BD_GHOLDENGO,40,BD_SPLASH,0);
        load(&party,BD_GOODRA,40,BD_SPLASH,0);
        load(&party,BD_ELECTRODE,40,BD_SPLASH,0);
        load(&enemy,BD_SNORLAX,40,BD_SPLASH,0);
        for (int j=0;j<4;j++) {
            party.slot[j].bytes[PM_PERSONALITY]&=31;
            party.slot[j].bytes[PM_STATUS]=BS_PARALYSIS;
        }
        party.slot[0].bytes[PM_STATUS]=BS_POISON;
        start(true,true);
        b.mon[0].ability=BD_GOOD_AS_GOLD;
        b.mon[2].ability=BD_NO_ABILITY;
        move(0);move(0);
        CHECK(!b.mon[0].status && b.mon[2].status==BS_PARALYSIS);
        CHECK(snapshot(&party.slot[2]).status==(subject?BS_PARALYSIS:0));
        CHECK(snapshot(&party.slot[3]).status==(subject?0:BS_PARALYSIS));
    }
    for (subject=2;subject<5;subject++) {
        setup(BD_WILL_O_WISP,BD_SPLASH);
        start(true,false);
        b.mon[0].ability=subject==4?BD_MOLD_BREAKER:BD_NO_GUARD;
        b.mon[1].ability=BD_FLASH_FIRE;
        if (subject==3) b.effect[1].substitute=20;
        b.rng=0x12345678;
        move(0);
        CHECK(b.effect[1].flash_fire==(subject==2));
        CHECK(b.mon[1].status==(subject==4?BS_BURN:0));
    }
    subject=5;
    setup(BD_SPLASH,BD_SPLASH);
    start(true,false);
    b.mon[0].ability=BD_MAGIC_GUARD;
    b.mon[0].status=BS_POISON|BS_TOXIC;
    int hp_before=b.mon[0].hp;
    move(0);move(0);
    CHECK(b.effect[0].toxic_turn==2 && b.mon[0].hp==hp_before);
    b.mon[0].ability=BD_NO_ABILITY;
    move(0);
    CHECK(b.mon[0].hp==hp_before-3*(hp_before/16));
    subject=6;
    setup(BD_MAGNET_RISE,BD_MAGNET_RISE);
    extra_move(&enemy,0,1,BD_TACKLE);
    start(true,false);
    b.mon[0].ability=b.mon[1].ability=BD_LEVITATE;
    b.mon[1].atk=10;
    move(0);
    CHECK(events(BE_FAILED,0) && !b.effect[0].magnet && saw_move(1,BD_TACKLE));
    b.mon[0].ability=BD_NO_ABILITY;
    move(0);
    CHECK(b.effect[0].magnet==4);
    // Hail and snow share an effect ID. Only one is redundant here.
    for (subject=7;subject<9;subject++) {
        setup(BD_SPLASH,BD_HAIL);
        extra_move(&enemy,0,1,BD_SNOWSCAPE);
        start(true,false);
        b.weather=subject==7?BW_HAIL:BW_SNOW;
        b.weather_turns=4;
        move(0);
        CHECK(saw_move(1,subject==7?BD_SNOWSCAPE:BD_HAIL));
    }
    subject=9;
    setup(BD_SPLASH,BD_CONFUSE_RAY);
    extra_move(&enemy,0,1,BD_TACKLE);
    start(true,false);
    b.team[0].safeguard=4;
    b.effect[1].stage[0]=6;
    b.trainer_items[0]=BAG_X_ATTACK;
    move(0);
    CHECK(saw_move(1,BD_TACKLE) && b.trainer_items[0]==BAG_X_ATTACK);
    stream=saved;
}
static void parity_eaten_berries(void) {
    uint32_t saved=stream;
    sample=45;
    // The flung Berry can trigger Cud Chew even on a recipient that
    // never held it. Only the original holder can use Recycle.
    for (subject=0;subject<2;subject++) {
        setup(BD_FLING,BD_SPLASH);
        party_set_item(&party.slot[0],BAG_KEE_BERRY);
        extra_move(&party,0,1,BD_SPLASH);
        start(true,false);
        b.mon[1].ability=BD_CUD_CHEW;
        if (subject) b.effect[1].embargo=4;
        move(0);
        CHECK(b.effect[1].stage[1]==1 && b.effect[1].cud==1);
        CHECK(!b.lost_item[1][0] && b.lost_item[0][0]==BAG_KEE_BERRY);
        move(1);
        CHECK(b.effect[1].stage[1]==(subject?1:2) && !b.effect[1].cud);
    }
    subject=2;
    setup(BD_FLING,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_MARANGABERRY);
    start(true,false);
    b.mon[1].ability=BD_RIPEN;
    move(0);
    CHECK(b.effect[1].stage[4]==2);

    subject=3;
    setup(BD_FLING,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_CUSTAP_BERRY);
    extra_move(&party,0,1,BD_SPLASH);
    start(true,false);
    b.mon[0].spe=200; b.mon[1].spe=25;
    move(0);
    CHECK(first_move_side()==0 && b.effect[1].eaten_custap);
    move(1);
    CHECK(first_move_side()==1 && !b.effect[1].eaten_custap);
    move(1);
    CHECK(first_move_side()==0);

    // RestoreEatenBerryPP fills an exhausted move before a partially
    // used one, including boosted slots with a 61 PP ceiling.
    for (subject=4;subject<7;subject++) {
        setup(BD_FLING,BD_SPLASH);
        party_set_item(&party.slot[0],BAG_LEPPA_BERRY);
        if (subject>4) {
            extra_move(&enemy,0,1,BD_TACKLE);
            enemy.slot[0].bytes[PM_PP+1]=0;
        }
        enemy.slot[0].bytes[PM_PP]=0xc0|55;
        start(true,false);
        b.mon[0].spe=25; b.mon[1].spe=200;
        if (subject==6) b.mon[1].ability=BD_RIPEN;
        move(0);
        CHECK(b.mon[1].pp[0]==(subject==4?61:54));
        CHECK(b.mon[1].pp[1]==(subject==4?0:subject==5?10:20));
    }
    for (subject=7;subject<9;subject++) {
        setup(BD_SPLASH,BD_GROWL);
        party_set_item(&party.slot[0],BAG_NIONIO_BERRY);
        start(true,false);
        if (subject==8) b.mon[0].ability=BD_RIPEN;
        move(0);
        CHECK(!b.mon[0].item && b.effect[0].stage[0]==(subject==7?1:3));
    }
    for (subject=9;subject<11;subject++) {
        setup(BD_BUG_BITE,BD_SPLASH);
        party_set_item(&enemy.slot[0],BAG_ORAN_BERRY);
        start(true,false);
        int before=b.mon[0].hp-=20;
        if (subject==10) b.effect[0].embargo=4;
        move(0);
        CHECK(!b.mon[1].item && b.mon[0].hp==before+(subject==9?10:0));
    }
    for (subject=11;subject<13;subject++) {
        setup(BD_SPLASH,BD_WATER_GUN);
        party_set_item(&party.slot[0],BAG_ENIGMA_BERRY);
        start(true,false);
        b.mon[0].ability=BD_RIPEN;
        b.mon[0].spd=180; b.mon[1].spa=20;
        if (subject==12) b.effect[0].heal_block=3;
        move(0);
        CHECK((!b.mon[0].item)==(subject==11) && events(BE_HEAL,0)==(subject==11));
    }
    subject=13;
    setup(BD_SPLASH,BD_SPLASH);
    party_set_item(&party.slot[0],BAG_ORAN_BERRY);
    start(true,false);
    b.weather=BW_SUN; b.weather_turns=4;
    b.mon[0].ability=BD_HARVEST;
    int before=b.mon[0].hp=b.mon[0].max_hp/2;
    move(0);
    CHECK(b.mon[0].hp==before+10 && b.mon[0].item==BAG_ORAN_BERRY && !b.lost_item[0][0]);
    // Natural Gift and Fling both spend a berry, but just Fling checks
    // for Unnerve and starts the user's Cud Chew. Embargo blocks both.
    for (int i=0;i<6;i++) {
        bool fling=i&1,blocked=i==3 || i>=4;
        subject=fling?BD_FLING:BD_NATURAL_GIFT;
        setup(subject,BD_SPLASH);
        party_set_item(&party.slot[0],BAG_KEE_BERRY);
        extra_move(&party,0,1,BD_RECYCLE);
        start(true,false);
        b.mon[0].ability=BD_CUD_CHEW;
        b.mon[1].ability=i/2==1?BD_UNNERVE:BD_BATTLE_ARMOR;
        if (i>=4) b.effect[0].embargo=4;
        move(0);
        if (blocked) {
            CHECK(events(BE_FAILED,0) && !dealt(1) && b.mon[0].item==BAG_KEE_BERRY);
            CHECK(!b.lost_item[0][0] && !b.effect[0].cud);
        } else {
            CHECK(dealt(1) && !b.mon[0].item && b.lost_item[0][0]==BAG_KEE_BERRY);
            CHECK(b.effect[0].cud==fling);
            move(1);
            CHECK(b.mon[0].item==BAG_KEE_BERRY && !b.lost_item[0][0]);
            CHECK(!b.effect[0].cud && b.effect[0].stage[1]==fling);
        }
    }
    stream=saved;
}
static int conversion_damage(int attack,int ability,int weather,int type) {
    stream=1782346;
    subject=ability;
    setup(attack,BD_SPLASH);
    if (attack==BD_NATURAL_GIFT) party_set_item(&party.slot[0],BAG_PECHA_BERRY);
    start(true,false);
    b.weather=weather; b.weather_turns=4;
    b.mon[0].ability=ability;
    b.mon[1].ability=BD_BATTLE_ARMOR;
    b.effect[0].stage[5]=6;
    b.mon[0].atk=b.mon[0].spa=85;
    b.mon[1].def=b.mon[1].spd=92;
    b.rng=0x12345678;
    CHECK(battle_move_type(&b,0,attack)==type);
    move(0);
    CHECK(dealt(1)>0);
    return dealt(1);
}
static void parity_conversion(void) {
    uint32_t saved=stream;
    sample=75;
    static const uint8_t ab[]={BD_NORMALIZE,BD_GALVANIZE,BD_PIXILATE,BD_AERILATE,BD_REFRIGERATE,BD_DRAGONIZE};
    static const uint8_t types[]={BD_NORMAL,BD_ELECTRIC,BD_FAIRY,BD_FLYING,BD_ICE,BD_DRAGON};
    int plain=conversion_damage(BD_SWIFT,BD_NO_ABILITY,BW_CLEAR,BD_NORMAL);
    int clear=conversion_damage(BD_WEATHER_BALL,BD_NO_ABILITY,BW_CLEAR,BD_NORMAL);
    int rain=conversion_damage(BD_WEATHER_BALL,BD_NO_ABILITY,BW_RAIN,BD_WATER);
    int fog=conversion_damage(BD_WEATHER_BALL,BD_NO_ABILITY,BW_FOG,BD_NORMAL);
    int gift=conversion_damage(BD_NATURAL_GIFT,BD_NO_ABILITY,BW_CLEAR,BD_ELECTRIC);
    CHECK(fog*2>clear*3);
    // Only the final four have the source's 6/5 power multiplier.
    CHECK(conversion_damage(BD_WATER_PULSE,BD_NORMALIZE,BW_CLEAR,BD_NORMAL)==plain);
    for (int i=0;i<6;i++) {
        int damage=conversion_damage(BD_SWIFT,ab[i],BW_CLEAR,types[i]);
        CHECK(i<2?damage==plain:damage>plain);
        CHECK(conversion_damage(BD_WEATHER_BALL,ab[i],BW_CLEAR,BD_NORMAL)==clear);
        CHECK(conversion_damage(BD_WEATHER_BALL,ab[i],BW_RAIN,BD_WATER)==rain);
        CHECK(conversion_damage(BD_WEATHER_BALL,ab[i],BW_FOG,BD_NORMAL)==fog);
        CHECK(conversion_damage(BD_NATURAL_GIFT,ab[i],BW_CLEAR,BD_ELECTRIC)==gift);
    }
    // The original doubles resolver handles Normalize and Galvanize
    // separately from the eventual damage type of Weather Ball.
    for (int i=0;i<3;i++) {
        subject=i;
        setup(BD_WEATHER_BALL,BD_SPLASH);
        load(&party,BD_CHARMANDER,35,BD_SPLASH,0);
        load(&enemy,BD_SNORLAX,48,BD_SPLASH,0);
        start(true,true);
        b.weather=i==2?BW_CLEAR:BW_RAIN; b.weather_turns=4;
        b.mon[0].ability=i==0?BD_NO_ABILITY:i==1?BD_NORMALIZE:BD_GALVANIZE;
        b.mon[3].ability=i==2?BD_LIGHTNINGROD:BD_STORM_DRAIN;
        act(BATTLE_MOVE,0,1,0,false); move(0);
        CHECK(!!dealt(1)==(i==1) && !!dealt(3)==(i==2));
        CHECK(b.effect[3].stage[3]==(i==0));
    }
    stream=saved;
}
static void parity_chained_attacks(void) {
    uint32_t saved=stream;
    sample=46; subject=BD_RAGE;
    setup(BD_RAGE,BD_DOUBLE_KICK);
    extra_move(&party,0,1,BD_SPLASH);
    start(true,false);
    b.mon[0].spe=300; b.mon[0].atk=160;
    b.mon[1].atk=2; b.mon[1].ability=BD_BATTLE_ARMOR;
    b.rng=17;
    move(0);
    int first=dealt(1);
    CHECK(first>0 && b.effect[0].rage_count==2 && !b.effect[0].stage[0]);
    b.rng=17;
    move(0);
    CHECK(dealt(1)>=3*first && dealt(1)<=3*first+2);
    CHECK(b.effect[0].rage_count==4 && !b.effect[0].stage[0]);
    // A faster hit on a non-Rage turn never builds the old chain.
    b.mon[0].spe=1;
    move(1);
    CHECK(!b.effect[0].rage_count && !b.effect[0].rage && !b.effect[0].stage[0]);
    CHECK(b.effect[0].rage_hits==6); // Rage Fist counts hits independently of Rage.
    subject=BD_RAGE_FIST;
    setup(BD_RAGE_FIST,BD_DOUBLE_KICK);
    load(&party,BD_SQUIRTLE,60,BD_SPLASH,0);
    start(true,false);
    b.mon[1].atk=2;
    move(0);
    CHECK(b.effect[0].rage_hits==2);
    act(BATTLE_SWITCH,1,-1,0,false);
    act(BATTLE_SWITCH,0,-1,0,false);
    // ClearEntryRageFistHits forgets the two earlier hits on reentry.
    CHECK(b.index[0]==0 && b.effect[0].rage_hits==2);

    subject=BD_DESTINY_BOND;
    setup(BD_DESTINY_BOND,BD_SPLASH); start(true,false);
    move(0);
    CHECK(b.effect[0].destiny);
    move(0);
    CHECK(!b.effect[0].destiny && events(BE_FAILED,0));
    move(0);
    CHECK(b.effect[0].destiny);
    b.mon[0].status=2;
    move(0);
    CHECK(!b.effect[0].destiny && events(BE_BLOCKED,0));

    subject=BD_SCALD;
    setup(BD_SCALD,BD_FAKE_OUT); start(true,false);
    b.mon[0].status=BS_FREEZE;
    b.mon[1].atk=2;
    move(0);
    CHECK(b.mon[0].status==BS_FREEZE && events(BE_BLOCKED,0));
    move(0);
    CHECK(!b.mon[0].status && events(BE_CURED,0) && dealt(1)>0);

    subject=BD_FURY_CUTTER;
    setup(BD_FURY_CUTTER,BD_FAKE_OUT); start(true,false);
    b.mon[1].atk=2;
    b.effect[0].fury=2;
    move(0);
    CHECK(events(BE_BLOCKED,0) && !b.effect[0].fury);
    stream=saved;
}
static int deferred_doom(bool switch_out,bool lower,bool protected) {
    reset();
    load(&party,BD_ALAKAZAM,45,BD_DOOM_DESIRE,BAG_LIFE_ORB);
    extra_move(&party,0,1,BD_SPLASH);
    load(&party,BD_MAGIKARP,5,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,65,BD_SPLASH,0);
    start(true,false);
    b.mon[0].ability=BD_NO_ABILITY;
    b.mon[1].ability=BD_BATTLE_ARMOR;
    int old=b.mon[1].hp;
    b.effect[0].stage[3]=-6;
    move(0);
    CHECK(b.future[1]==2 && !events(BE_DAMAGE,1) && b.mon[0].hp==b.mon[0].max_hp);
    if (switch_out) act(BATTLE_SWITCH,1,-1,0,false);
    else move(1);
    CHECK(b.future[1]==1 && b.mon[1].hp==old);
    b.effect[0].stage[3]=lower?-6:0;
    if (protected) b.effect[1].substitute=200;
    b.rng=5839;
    move(switch_out?0:1);
    CHECK(!b.future[1] && b.mon[0].species==(switch_out?BD_MAGIKARP:BD_ALAKAZAM));
    CHECK(b.mon[0].max_hp-b.mon[0].hp==(switch_out?0:b.mon[0].max_hp/10));
    if (switch_out) {
        BattleMon original=snapshot(&party.slot[0]);
        CHECK(original.hp==original.max_hp && original.item==BAG_LIFE_ORB);
    }
    if (protected) {
        CHECK(b.mon[1].hp==old && b.effect[1].substitute>0 && b.effect[1].substitute<200);
        return 200-b.effect[1].substitute;
    }
    CHECK(events(BE_RESIDUAL,1) && b.mon[1].hp<old);
    return old-b.mon[1].hp;
}
static void parity_delayed_attacks(void) {
    uint32_t saved=stream;
    sample=47; subject=BD_FUTURE_SIGHT;
    for (int dark=0;dark<2;dark++) {
        reset();
        load(&party,dark?BD_UMBREON:BD_SNORLAX,50,BD_SPLASH,0);
        load(&party,dark?BD_SNORLAX:BD_UMBREON,50,BD_SPLASH,0);
        load(&enemy,BD_ALAKAZAM,35,BD_FUTURE_SIGHT,0);
        start(true,false);
        move(0);
        CHECK(b.future[0]==2 && !events(BE_IMMUNE,0));
        act(BATTLE_SWITCH,1,-1,0,false);
        CHECK(b.future[0]==1 && events(BE_FAILED,1));
        move(0);
        CHECK(!b.future[0]);
        CHECK((b.mon[0].hp<b.mon[0].max_hp)==dark);
        CHECK(dark?events(BE_RESIDUAL,0):events(BE_IMMUNE,0));
    }
    subject=BD_DOOM_DESIRE;
    uint32_t shared=stream;
    int full=deferred_doom(false,false,false);
    stream=shared; CHECK(deferred_doom(false,true,false)<full/2);
    stream=shared; CHECK(deferred_doom(true,true,false)==full);
    stream=shared; CHECK(deferred_doom(false,false,true)==full);

    // A benched Merciless user owns the critical hit. Its replacement
    // keeps the same item, identity and move PP after resolution.
    reset();
    load(&party,BD_TOXAPEX,38,BD_FUTURE_SIGHT,0);
    party.slot[0].bytes[PM_PERSONALITY]&=~0x60;
    load(&party,BD_MAGIKARP,8,BD_SPLASH,BAG_EVERSTONE);
    load(&enemy,BD_SNORLAX,60,BD_SPLASH,0);
    start(true,false);
    CHECK(b.mon[0].ability==BD_MERCILESS);
    move(0);
    act(BATTLE_SWITCH,1,-1,0,false);
    b.mon[1].status=BS_POISON;
    move(0);
    CHECK(b.index[0]==1 && b.critical_hits[0]==1 && b.critical_hits[1]==0);
    BattleMon reserve=snapshot(&party.slot[1]);
    CHECK(reserve.species==BD_MAGIKARP && reserve.item==BAG_EVERSTONE);
    CHECK(reserve.move[0]==BD_SPLASH && reserve.pp[0]==bd_move(BD_SPLASH)->pp-1);
    CHECK(snapshot(&party.slot[0]).pp[0]==bd_move(BD_FUTURE_SIGHT)->pp-1);

    // Both casters can reserve the same field position. Neither can
    // select a new target until their own attack has resolved.
    reset();
    for (int i=0;i<2;i++) {
        load(&party,BD_ABRA,23,BD_FUTURE_SIGHT,0);
        extra_move(&party,i,1,BD_SPLASH);
        load(&enemy,BD_SNORLAX,65,BD_SPLASH,0);
    }
    start(true,true);
    for (int i=0;i<2;i++) act(BATTLE_MOVE,0,3,0,false);
    CHECK(b.future[1]==2 && b.future[3]==2 &&
          b.future_target[1]==3 && b.future_target[3]==3);
    for (int i=0;i<2;i++) act(BATTLE_MOVE,0,1,0,false);
    CHECK(events(BE_FAILED,0) && events(BE_FAILED,2));
    move(1); move(1);
    CHECK(events(BE_RESIDUAL,3)==2 && !events(BE_RESIDUAL,1));
    CHECK(!b.future[1] && !b.future[3] && b.mon[1].hp==b.mon[1].max_hp);
    stream=saved;
}
static int low_hp_damage(int move_id,int max_hp,int hp_now,uint32_t rng) {
    setup(move_id,BD_SPLASH);
    BattleMon attacker=snapshot(&party.slot[0]);
    attacker.max_hp=max_hp;
    attacker.hp=hp_now;
    party_write(&party.slot[0],&attacker);
    start(true,false);
    b.mon[0].atk=140;
    b.mon[0].ability=BD_MERCILESS;
    b.mon[1].ability=BD_NO_ABILITY;
    b.mon[1].status=BS_POISON;
    b.rng=rng;
    move(0);
    // Merciless would guarantee a critical hit if the script asked for it.
    CHECK(dealt(1)>0 && !events(BE_CRITICAL,1) && !b.critical_hits[0]);
    return dealt(1);
}
static void parity_constant_scripts(void) {
    uint32_t saved=stream;
    sample=48;
    for (int i=0;i<2;i++) {
        subject=i?BD_REVERSAL:BD_FLAIL;
        stream=saved; int mid=low_hp_damage(subject,257,91,7);
        stream=saved; CHECK(low_hp_damage(subject,256,91,90210)==mid);
        stream=saved; CHECK(low_hp_damage(subject,257,90,1186)>mid);
        subject=i?BD_COUNTER:BD_MIRROR_COAT;
        setup(subject,i?BD_TACKLE:BD_SWIFT);
        start(true,false);
        b.mon[1].atk=b.mon[1].spa=8;
        b.effect[0].stage[5]=-6;
        b.effect[1].stage[6]=6;
        for (int j=0;j<3;j++) {
            move(0);
            CHECK(dealt(0)>0 && dealt(1)==2*dealt(0));
        }
    }
    stream=saved;
}
static void parity_preserve_forms(void) {
    uint32_t saved=stream;
    sample=49; subject=BD_MIMIKYU;
    // Conversion before Triple Kick. Losing Disguise after the first hit
    // must not reinstate the original Ghost immunity mid-attack.
    reset();
    load(&party,BD_MIMIKYU,80,BD_SWIFT,0);
    extra_move(&party,0,1,BD_CONVERSION);
    load(&enemy,BD_DOUBLADE,34,BD_TRIPLE_KICK,0);
    start(true,false);
    b.mon[0].spe=400;
    b.mon[1].ability=BD_NO_GUARD;
    move(1);
    CHECK(b.mon[0].species==BD_MIMIKYU_BUSTED && b.disguise_broken[0][0]);
    CHECK(b.effect[0].type[0]==BD_NORMAL && b.effect[0].type[1]==BD_NORMAL);
    CHECK(b.mon[0].spe==400 && events(BE_DAMAGE,0)==2 && !events(BE_IMMUNE,0));
    CHECK(b.mon[0].hp==b.mon[0].max_hp-b.mon[0].max_hp/8-dealt(0));
    CHECK(party_species(&party.slot[0])==BD_MIMIKYU);
    subject=BD_CHERRIM;
    reset();
    load(&party,BD_CHERRIM,40,BD_SUNNY_DAY,0);
    extra_move(&party,0,1,BD_CONVERSION);
    load(&enemy,BD_SNORLAX,40,BD_SPLASH,0);
    start(true,false);
    move(1);
    move(0);
    CHECK(b.mon[0].species==BD_CHERRIM_SUNSHINE);
    CHECK(b.effect[0].type[0]==BD_FIRE && b.effect[0].type[1]==BD_FIRE);
    CHECK(party_species(&party.slot[0])==BD_CHERRIM);
    stream=saved;
}
static void streak_setup(int attack,int other) {
    reset();
    load(&party,BD_CHARMANDER,35,attack,BAG_METRONOME_I);
    if (other) extra_move(&party,0,1,other);
    load(&enemy,BD_SNORLAX,100,BD_SPLASH,0);
    if (attack==BD_SLEEP_TALK) party.slot[0].bytes[PM_STATUS]=5;
    start(true,false);
    b.mon[0].ability=BD_NO_GUARD;
    b.mon[1].ability=BD_BATTLE_ARMOR;
    b.mon[0].atk=b.mon[0].spa=72;
    b.mon[1].def=b.mon[1].spd=94;
}
static void parity_streaks(void) {
    sample=50; subject=BD_SWIFT;
    streak_setup(BD_SWIFT,BD_WATER_GUN);
    int prior=0;
    for (int i=0;i<7;i++) {
        b.rng=0x12345678;
        move(0);
        CHECK(b.effect[0].metronome_move==BD_SWIFT && b.effect[0].metronome==(i<5?i:5));
        CHECK(i<6?dealt(1)>prior:dealt(1)==prior);
        prior=dealt(1);
    }
    move(1);
    CHECK(!b.effect[0].metronome && b.effect[0].metronome_move==BD_WATER_GUN);
    move(1);
    CHECK(b.effect[0].metronome==1);
    b.effect[0].recharging=true;
    move(1);
    CHECK(!b.effect[0].metronome_move && !b.effect[0].metronome);
    move(1);
    CHECK(!b.effect[0].metronome && b.effect[0].metronome_move==BD_WATER_GUN);
    b.effect[0].embargo=2;
    move(1);
    CHECK(!b.effect[0].metronome_move);
    subject=BD_SLEEP_TALK;
    streak_setup(BD_SLEEP_TALK,BD_SWIFT);
    move(0);
    CHECK(saw_move(0,BD_SWIFT) && !b.effect[0].metronome && b.effect[0].metronome_move==BD_SWIFT);
    move(0);
    CHECK(b.effect[0].last_move==BD_SLEEP_TALK && b.effect[0].metronome==1);
    b.effect[1].type[0]=b.effect[1].type[1]=BD_GHOST;
    move(0);
    CHECK(events(BE_IMMUNE,1) && !b.effect[0].metronome_move);
    subject=BD_DIG;
    streak_setup(BD_DIG,0);
    move(0);
    CHECK(b.effect[0].charging && b.effect[0].metronome_move==BD_DIG && !b.effect[0].metronome);
    move(0);
    CHECK(dealt(1) && b.effect[0].metronome==1);
    subject=BD_ROLLOUT;
    streak_setup(BD_ROLLOUT,0);
    b.mon[0].atk=15;
    for (int i=0;i<5;i++) {
        b.rng=0x12345678;
        move(0);
        CHECK(b.effect[0].metronome_move==BD_ROLLOUT && !b.effect[0].metronome);
        CHECK(b.effect[0].rollout==(i+1)%5 && dealt(1)>0);
        if (i) CHECK(dealt(1)==2*prior || dealt(1)==2*prior+1);
        prior=dealt(1);
    }
    move(0);
    CHECK(b.effect[0].metronome==1 && b.effect[0].rollout==1);
}
static void parity_history(void) {
    uint32_t saved=stream;
    sample=74; subject=BD_BLOOD_MOON;
    setup(subject,BD_SPLASH);
    extra_move(&party,0,1,BD_SWIFT);
    CHECK(bag_add(&bag,BAG_X_ATTACK,1));
    start(true,false);
    move(0);
    CHECK(dealt(1) && !battle_can_choose(&b,BATTLE_MOVE,0) && b.effect[0].blood_moon==1);
    act(BATTLE_ITEM,0,-1,BAG_X_ATTACK,false);
    CHECK(!b.effect[0].blood_moon && b.effect[0].last_move==subject && battle_can_choose(&b,BATTLE_MOVE,0));

    // Sleep Talk bypasses selection, starts a fresh cooldown and neither
    // spends Blood Moon's PP nor leaves a move for Mirror Coat to answer.
    setup(BD_SLEEP_TALK,BD_MIRROR_COAT);
    extra_move(&party,0,1,BD_BLOOD_MOON);
    party.slot[0].bytes[PM_STATUS]=5;
    start(true,false);
    b.effect[0].tormented=true;
    for (int i=0;i<2;i++) {
        move(0);
        CHECK(saw_move(0,subject) && dealt(1) && !dealt(0) && events(BE_FAILED,1));
        CHECK(b.effect[0].blood_moon==1 && !battle_can_choose(&b,BATTLE_MOVE,1));
        CHECK(battle_can_choose(&b,BATTLE_MOVE,0) && b.mon[0].pp[1]==bd_move(subject)->pp);
        CHECK(!b.counter_move[0] && b.revealed[0][0]==BD_SLEEP_TALK && b.revealed[0][1]==subject);
    }

    reset();
    for (int i=0;i<2;i++) {
        load(&party,BD_CHARMANDER,35,BD_BLOOD_MOON,0);
        extra_move(&party,i,1,BD_SPLASH);
        load(&enemy,BD_SNORLAX,65,BD_SPLASH,0);
    }
    start(true,true);
    move(1); move(0);
    CHECK(!b.effect[0].blood_moon && b.effect[2].blood_moon==1);
    CHECK(battle_can_choose(&b,BATTLE_MOVE,0));
    move(1);
    CHECK(!battle_can_choose(&b,BATTLE_MOVE,0));
    move(1);
    CHECK(!b.effect[2].blood_moon);

    // Copycat reads the last announcement, even if that move failed.
    subject=BD_COPYCAT;
    for (int sleeping=0;sleeping<2;sleeping++) {
        setup(BD_SLEEP_TALK,subject);
        extra_move(&party,0,1,BD_SWIFT);
        if (sleeping) party.slot[0].bytes[PM_STATUS]=4;
        start(true,false);
        b.last_move=BD_TACKLE;
        b.mon[0].spe=999;
        move(0);
        CHECK(saw_move(1,subject) && !saw_move(1,BD_TACKLE));
        CHECK(saw_move(1,BD_SWIFT)==sleeping && (b.last_move==(sleeping?BD_SWIFT:BD_COPYCAT)));
        CHECK(sleeping || (events(BE_FAILED,0) && events(BE_FAILED,1)));
    }
    // Called moves pass the Gravity check after Sleep Talk spends PP.
    subject=BD_HI_JUMP_KICK;
    setup(BD_SLEEP_TALK,BD_GROWL);
    extra_move(&party,0,1,subject);
    party.slot[0].bytes[PM_STATUS]=4;
    start(true,false);
    b.gravity=3;
    b.mon[0].ability=BD_NO_GUARD;
    move(0);
    CHECK(saw_move(0,subject) && events(BE_FAILED,0) && !dealt(1));
    CHECK(b.mon[0].pp[1]==bd_move(subject)->pp && b.mon[0].pp[0]==bd_move(BD_SLEEP_TALK)->pp-1);

    // ChangeAegislashStance sees the called move. The held Choice item
    // continues to lock the selected parent move.
    subject=BD_AEGISLASH;
    reset();
    load(&party,subject,35,BD_SLEEP_TALK,BAG_CHOICE_SPECS);
    extra_move(&party,0,1,BD_SWIFT);
    party.slot[0].bytes[PM_STATUS]=4;
    load(&enemy,BD_SNORLAX,65,BD_SPLASH,0);
    start(true,false);
    CHECK(b.mon[0].species==BD_AEGISLASH_SHIELD);
    move(0);
    CHECK(saw_move(0,BD_SWIFT) && dealt(1) && b.mon[0].species==BD_AEGISLASH);
    CHECK(b.effect[0].choice_move==BD_SLEEP_TALK && !battle_can_choose(&b,BATTLE_MOVE,1));
    setup(BD_TRANSFORM,BD_SPLASH);
    party_init(&enemy);
    load(&enemy,BD_AEGISLASH,35,BD_SWIFT,0);
    start(true,false);
    b.mon[0].spe=999;
    move(0);
    CHECK(b.effect[0].transformed && b.mon[0].species==BD_AEGISLASH_SHIELD);
    move(0);
    CHECK(saw_move(0,BD_SWIFT) && b.mon[0].species==BD_AEGISLASH_SHIELD);

    // Last-move effects resolve the ID in the current moveset. They
    // must never consume PP from a replacement in the selected slot.
    const int ids[]={BD_SPITE,BD_EERIE_SPELL,BD_DISABLE,BD_ENCORE};
    for (unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++) for (int present=0;present<2;present++) {
        subject=ids[i];
        setup(subject,BD_SPLASH);
        if (present) extra_move(&enemy,0,1,BD_WATER_GUN);
        enemy.slot[0].bytes[PM_STATUS]=4;
        start(true,false);
        b.effect[1].last_slot=0;
        b.effect[1].last_move=BD_WATER_GUN;
        b.mon[0].ability=BD_NO_GUARD;
        b.mon[0].spe=999;
        b.mon[1].ability=BD_BATTLE_ARMOR;
        move(0);
        CHECK(b.mon[1].pp[0]==bd_move(BD_SPLASH)->pp);
        int lost=subject==BD_SPITE?4:subject==BD_EERIE_SPELL?3:0;
        CHECK(b.mon[1].pp[1]==(present?bd_move(BD_WATER_GUN)->pp-lost:0));
        CHECK(!!b.effect[1].disable==(present && subject==BD_DISABLE));
        CHECK(!!b.effect[1].encore==(present && subject==BD_ENCORE));
    }
    // A switch severs the opposing counter record only. Disable has no
    // target until the next announcement, but Spite can still reduce PP.
    subject=BD_DISABLE;
    setup(BD_SPLASH,BD_SPLASH);
    load(&party,BD_SQUIRTLE,35,subject,0);
    extra_move(&party,1,1,BD_SPITE);
    start(true,false);
    move(0);
    int pp=b.mon[1].pp[0];
    b.mon[1].status=5;
    act(BATTLE_SWITCH,1,-1,0,false);
    move(0);
    CHECK(!b.effect[1].disable && events(BE_FAILED,0));
    move(1);
    CHECK(b.mon[1].pp[0]+4==pp);
    stream=saved;
}
static void parity_redirection(void) {
    uint32_t saved=stream;
    sample=76;
    // TrySnatch runs before Protean and preserves both PP charges. A
    // reversed Psych Up must copy the original user's stages and focus.
    for (subject=0;subject<2;subject++) {
        setup(subject?BD_PSYCH_UP:BD_SWORDS_DANCE,BD_SNATCH);
        start(true,false);
        b.mon[0].ability=BD_PROTEAN;
        b.effect[0].stage[2]=3;
        b.effect[0].focus=2;
        int pp=b.mon[0].pp[0],snatch=b.mon[1].pp[0];
        move(0);
        CHECK(!b.effect[0].protean && b.effect[0].type[0]==BD_FIRE);
        CHECK(b.mon[0].pp[0]+1==pp && b.mon[1].pp[0]+1==snatch);
        CHECK(!b.effect[1].snatch && !b.effect[0].stage[0]);
        if (subject) CHECK(b.effect[1].stage[2]==3 && b.effect[1].focus==2);
        else CHECK(b.effect[1].stage[0]==2);
    }
    // The other lane's Snatch waits for its own opponent's use. A partner
    // is projected into the opposite slot only when explicitly selected.
    for (subject=2;subject<7;subject++) {
        setup(subject==4?BD_PSYCH_UP:subject>4?BD_ACUPRESSURE:BD_SWORDS_DANCE,BD_SPLASH);
        load(&party,BD_SQUIRTLE,35,subject==3?BD_SWORDS_DANCE:BD_SNATCH,0);
        load(&enemy,BD_SNORLAX,48,subject==3 || subject==4?BD_SNATCH:BD_SPLASH,0);
        start(true,true);
        b.mon[0].spe=999;
        if (subject==4) b.effect[0].stage[1]=4;
        if (subject==6) b.effect[0].substitute=5;
        act(BATTLE_MOVE,0,subject==4?3:subject>=5?2:-1,0,false);
        move(0);
        if (subject<4) {
            CHECK(b.effect[0].stage[0]==2 && !b.effect[2].stage[0]);
            CHECK(b.effect[3].stage[0]==(subject==3?2:0));
        } else if (subject==4) {
            CHECK(b.effect[3].stage[1]==4 && !b.effect[2].stage[1]);
        } else {
            int sum=0;
            for (int i=0;i<7;i++) {
                sum+=b.effect[0].stage[i];
                CHECK(!b.effect[2].stage[i]);
            }
            CHECK(sum==(subject==5?2:0) && !b.effect[2].snatch);
            CHECK(events(BE_FAILED,2)==(subject==6));
        }
    }
    // DoMagicCoat fails after the relevant target has acted. DoSnatch
    // explicitly allows a late attempt.
    for (subject=7;subject<9;subject++) {
        setup(subject==7?BD_MAGIC_COAT:BD_SNATCH,BD_PROTECT);
        start(true,false);
        b.mon[1].spe=999;
        move(0);
        CHECK(first_move_side()==1 && events(BE_FAILED,0)==(subject==7));
        CHECK(!b.effect[0].magic_coat && b.effect[0].snatch==(subject==8));
    }
    // Calling moves defer Protean to the callee. Invalid Natural Gift
    // has no type. Other move-script failures follow PrepareProteanMove.
    static const int ids[]={BD_SLEEP_TALK,BD_NATURAL_GIFT,BD_NATURE_POWER,
                            BD_FLING,BD_SNORE,BD_FAKE_OUT,BD_LAST_RESORT};
    for (unsigned i=0;i<sizeof(ids)/sizeof(*ids);i++) {
        subject=ids[i];
        setup(subject,BD_SPLASH);
        start(true,false);
        b.mon[0].ability=BD_PROTEAN;
        b.environment=BENV_CAVE;
        b.effect[0].turns=1;
        move(0);
        int type=i<2?BD_FIRE:i==2?BD_ROCK:i==3?BD_DARK:BD_NORMAL;
        CHECK(b.effect[0].protean==(i>=2));
        CHECK(b.effect[0].type[0]==type && b.effect[0].type[1]==type);
        CHECK(i==2?saw_move(0,BD_POWER_GEM):events(BE_FAILED,0));
    }
    stream=saved;
}
static void parity_sucker_punch(void) {
    uint32_t saved=stream;
    sample=77;
    // Cross's Challenge Rockruff checks the pending action, including
    // recharge. The target can still have a damaging move in its slot.
    for (subject=0;subject<4;subject++) {
        reset();
        load(&party,BD_SNORLAX,30,subject==1?BD_GROWL:BD_TACKLE,0);
        load(&party,BD_PIDGEY,20,BD_TACKLE,0);
        load(&enemy,BD_ROCKRUFF,12,BD_SUCKER_PUNCH,BAG_SITRUS_BERRY);
        start(true,false);
        if (subject==2) b.effect[0].recharging=true;
        if (subject==3) act(BATTLE_SWITCH,1,-1,0,false);
        else move(0);
        CHECK(saw_move(1,BD_SUCKER_PUNCH));
        CHECK(events(BE_DAMAGE,0)==(subject==0));
        CHECK(events(BE_FAILED,1)==(subject!=0));
        if (subject==2) CHECK(!b.effect[0].recharging && !events(BE_USED,0));
    }
    stream=saved;
}
static void parity_cursed_body(void) {
    uint32_t saved=stream;
    sample=78;
    // Cissy's Corsola disables the triggering attack for four ticks,
    // including the current turn. Unlike the move Disable, Cursed Body
    // never adds a tick when the attacker has already acted.
    bool triggered=false;
    for(subject=0;subject<64 && !triggered;subject++) {
        reset();
        load(&party,BD_SQUIRTLE,12,BD_BITE,0);
        extra_move(&party,0,1,BD_TAIL_WHIP);
        load(&enemy,BD_CORSOLA_GALAR,16,BD_SPLASH,BAG_COLBUR_BERRY);
        start(true,false);
        b.mon[1].ability=BD_CURSED_BODY;
        move(0);
        CHECK(b.mon[1].hp && !b.mon[1].item && events(BE_DAMAGE,1)==1);
        if (!b.effect[0].disable) continue;
        triggered=true;
        CHECK(b.effect[0].disabled_move==BD_BITE);
        for (int remaining=3;remaining;remaining--) {
            CHECK(b.effect[0].disable==remaining && !battle_can_choose(&b,BATTLE_MOVE,0));
            CHECK(!battle_must_struggle(&b));
            move(1);
        }
        CHECK(!b.effect[0].disable && battle_can_choose(&b,BATTLE_MOVE,0));
    }
    CHECK(triggered);
    stream=saved;
}
static void parity(void) {
    uint32_t saved=stream;
    parity_late_targets();
    parity_acceleration();
    parity_entry_effects();
    parity_pursuit();
    parity_ability_recipients();
    parity_stockpile();
    parity_setup_caps();
    parity_imposter();
    parity_baton_status();
    parity_ally_heal();
    parity_matchup();
    parity_defense_scripts();
    parity_streaks();
    parity_history();
    parity_preserve_forms();
    parity_constant_scripts();
    parity_delayed_attacks();
    parity_chained_attacks();
    parity_eaten_berries();
    parity_conversion();
    parity_damage_history();
    parity_field_items();
    parity_status_edges();
    parity_remaining();
    parity_forgetting_and_pp();
    parity_switches();
    parity_status();
    parity_attacks();
    parity_fling();
    parity_time_heal();
    parity_parental();
    parity_catalog();
    parity_abilities();
    parity_reserves();
    parity_gear();
    parity_focus();
    parity_restrictions();
    parity_pressure();
    parity_calling();
    parity_redirection();
    parity_sucker_punch();
    parity_cursed_body();
    stream=saved;
}
