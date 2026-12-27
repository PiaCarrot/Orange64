// Mechanics checks for held items and ability triggers. Assign abilities
// after constructing the two active battlers but before the entry pass,
// so the real move and end-of-turn code runs in a controlled matchup.
static void handler_round(int attack,int reply,int ability,int defense,int item,int other) {
    reset();
    load(&party,BD_EEVEE,35,attack,item);
    load(&enemy,BD_SNORLAX,60,reply,other);
    CHECK(battle_begin(&b,&enemy.slot[0]));
    b.level_cap=35; // a KO must not change the damage baseline through growth
    b.mon[0].ability=ability;
    b.mon[1].ability=defense;
    b.mon[0].spe=140;
    b.mon[1].spe=60;
    drain();
    b.rng=0x12345678;
}

static void handler_triggers(void) {
    sample=61;
    // ReactToOpponentStatDrop goes through the ordinary stat handler, so
    // both Defiant and Competitive should feed the opposing Mirror Herb.
    for(int i=0;i<4;i++) {
        subject=i&1?BD_COMPETITIVE:BD_DEFIANT;
        int stat=i&1?3:0;
        handler_round(BD_TAIL_WHIP,BD_SPLASH,0,subject,BAG_MIRROR_HERB,0);
        b.effect[1].stage[stat]=i<2?0:5;
        move(0);
        CHECK(b.effect[1].stage[1]==-1 && b.effect[1].stage[stat]==(i<2?2:6));
        CHECK(b.effect[0].stage[stat]==(i<2?2:1) && !b.mon[0].item);
    }

    // A successful status sound counts just like a damaging sound.
    // An immunity, unsuccessful effect or capped stat does not.
    static const struct { int move,defense; bool used; } sounds[]={
        {BD_HOWL,0,true},{BD_GROWL,0,true},{BD_METAL_SOUND,0,true},
        {BD_SING,0,true},{BD_PARTING_SHOT,0,true},{BD_HYPER_VOICE,0,true},
        {BD_GROWL,BD_SOUNDPROOF,false},{BD_GROWL,BD_CLEAR_BODY,false},
        {BD_HYPER_VOICE,BD_CACOPHONY,false},{BD_SING,BD_INSOMNIA,false},
        {BD_HEAL_BELL,0,false},{BD_SUPERSONIC,BD_OWN_TEMPO,false},
        {BD_TAIL_WHIP,0,false},{BD_GROWL,0,false}
    };
    for(unsigned i=0;i<sizeof(sounds)/sizeof(*sounds);i++) {
        subject=sounds[i].move;
        handler_round(subject,BD_SPLASH,BD_NO_GUARD,sounds[i].defense,BAG_THROAT_SPRAY,0);
        if(subject==BD_GROWL && !sounds[i].defense && !sounds[i].used)b.effect[1].stage[0]=-6;
        move(0);
        CHECK(!b.mon[0].item==sounds[i].used && b.effect[0].stage[3]==sounds[i].used);
    }
    // Shell Bell uses actual damage once, unless Sheer Force applies.
    for(subject=0;subject<3;subject++) {
        handler_round(subject==2?BD_SWIFT:BD_FLAMETHROWER,BD_SPLASH,
                      subject?BD_SHEER_FORCE:0,BD_BATTLE_ARMOR,BAG_SHELL_BELL,0);
        b.mon[0].hp=5;
        move(0);
        int damage=dealt(1);
        CHECK(damage>=8 && b.mon[0].hp==5+(subject==1?0:damage/8));
    }

    // RecordBlunderPolicyMiss runs on the accuracy roll only.
    for(subject=0;subject<3;subject++) {
        handler_round(BD_SING,subject==1?BD_DIG:subject==2?BD_PROTECT:BD_SPLASH,
                      0,0,BAG_BLUNDER_POLICY,0);
        b.mon[1].spe=200;
        b.effect[0].stage[5]=-6;
        b.effect[1].stage[6]=6;
        move(0);
        CHECK(subject==2 || events(BE_MISS,0));
        CHECK(!b.mon[0].item==(subject==0) && b.effect[0].stage[2]==(subject?0:2));
    }
}

static void handler_accuracy(void) {
    // After the wild opponent chooses Splash, the next bytes from these
    // seeds are 126, 127, 128, 140 and 141. Sunny Thunder and Hurricane
    // use 128, or 141 with Wide Lens. Ordinary 50% uses 127 instead.
    static const struct { int move,ability,item,threshold; } cases[]={
        {BD_THUNDER,0,BAG_BLUNDER_POLICY,128},
        {BD_HURRICANE,0,0,128},
        {BD_THUNDER,0,BAG_WIDE_LENS,141},
        {BD_HURRICANE,0,BAG_WIDE_LENS,141},
        {BD_ZAP_CANNON,0,0,127},
        {BD_SING,BD_WONDER_SKIN,0,127},
    };
    static const struct { unsigned seed; int byte; } rolls[]={
        {4032,126},{4223,127},{4096,128},{4099,140},{4028,141},
    };
    sample=61;
    for (unsigned i=0;i<sizeof cases/sizeof *cases;i++) {
        subject=cases[i].move;
        for (unsigned k=0;k<sizeof rolls/sizeof *rolls;k++) {
            handler_round(subject,BD_SPLASH,0,cases[i].ability,cases[i].item,0);
            b.weather=BW_SUN;
            b.weather_turns=4;
            b.rng=rolls[k].seed;
            move(0);
            bool miss=rolls[k].byte>=cases[i].threshold;
            CHECK(events(BE_MISS,0)==miss);
            if (subject==BD_SING) CHECK(!!(b.mon[1].status&BS_SLEEP)!=miss);
            else CHECK((dealt(1)>0)!=miss);
            bool spent=miss && cases[i].item==BAG_BLUNDER_POLICY;
            CHECK(b.mon[0].item==(spent?0:cases[i].item));
            CHECK(b.effect[0].stage[2]==(spent?2:0));
        }
    }
}

static void handler_status(void) {
    sample=62;
    // Safeguard affects incoming moves. Synchronize bypasses it, but
    // respects the receiving battler's typing, field, ability and Berry.
    for(subject=0;subject<5;subject++) {
        handler_round(BD_TOXIC,BD_SPLASH,subject==2?BD_IMMUNITY:BD_NO_GUARD,
                      BD_SYNCHRONIZE,subject==4?BAG_PECHA_BERRY:0,0);
        b.team[0].safeguard=2;
        if(subject==1)b.effect[0].type[0]=BD_STEEL;
        if(subject==3) {
            b.terrain=BT_MISTY;
            b.terrain_turns=2;
            b.effect[1].type[0]=BD_FLYING;
        }
        move(0);
        CHECK(b.mon[1].status==(BS_POISON|BS_TOXIC));
        CHECK(b.mon[0].status==(subject?0:(BS_POISON|BS_TOXIC)) && !b.mon[0].item);
    }
    // Poison Touch works through Protective Pads and Safeguard. The
    // defender's contact abilities still check both protections.
    int poisoned=0;
    for(subject=1;subject<=32;subject++) {
        handler_round(BD_TACKLE,BD_SPLASH,BD_POISON_TOUCH,BD_STATIC,BAG_PROTECTIVE_PADS,0);
        b.team[0].safeguard=b.team[1].safeguard=2;
        b.rng=0x12345000+subject;
        move(0);
        CHECK(!b.mon[0].status);
        poisoned+=b.mon[1].status==BS_POISON;
    }
    CHECK(poisoned>0 && poisoned<32);
}

static void handler_berries(void) {
    sample=63;
    // TryActivateReactiveBerries tests the attacker's HP. A fainted
    // holder can retaliate, including with Ripen. Neither Magic Guard
    // nor Unnerve should waste the target's Berry.
    for(subject=0;subject<16;subject++) {
        bool physical=!(subject&1),lethal=subject&2;
        int kind=subject/4,id=physical?BAG_JABOCA_BERRY:BAG_ROWAP_BERRY;
        handler_round(physical?BD_TACKLE:BD_SWIFT,BD_SPLASH,
                      kind==2?BD_MAGIC_GUARD:kind==3?BD_UNNERVE:0,
                      kind==1?BD_RIPEN:0,0,id);
        if(lethal)b.mon[1].hp=1;
        int before=b.mon[0].hp;
        move(0);
        CHECK(!!b.mon[1].hp==!lethal);
        CHECK(b.mon[0].hp==before-(kind<2?(kind+1)*(before/8):0));
        CHECK(b.mon[1].item==(kind<2?0:id));
    }
}

static void handler_entry(void) {
    sample=64;
    static const struct { int ab,rock,weather; } skies[]={
        {BD_DRIZZLE,BAG_DAMP_ROCK,BW_RAIN},{BD_DROUGHT,BAG_HEAT_ROCK,BW_SUN},
        {BD_SAND_STREAM,BAG_SMOOTH_ROCK,BW_SAND},{BD_SNOW_WARNING,BAG_ICY_ROCK,BW_HAIL}
    };
    for(int i=0;i<4;i++) for(int ext=0;ext<2;ext++) {
        subject=skies[i].ab;
        handler_round(BD_SPLASH,BD_SPLASH,subject,0,ext?skies[i].rock:0,0);
        CHECK((int)b.weather==skies[i].weather && b.weather_turns==(ext?8:5));
    }
    static const struct { int ab,seed,terrain,type,stat; } fields[]={
        {BD_ELECTRIC_SURGE,BAG_ELECTRIC_SEED,BT_ELECTRIC,BD_ELECTRIC,1},
        {BD_GRASSY_SURGE,BAG_GRASSY_SEED,BT_GRASSY,BD_GRASS,1},
        {BD_MISTY_SURGE,BAG_MISTY_SEED,BT_MISTY,BD_FAIRY,4},
        {BD_PSYCHIC_SURGE,BAG_PSYCHIC_SEED,BT_PSYCHIC,BD_PSYCHIC_TYPE,4}
    };
    for(int i=0;i<4;i++) for(int ext=0;ext<2;ext++) {
        subject=fields[i].ab;
        handler_round(BD_SPLASH,BD_SPLASH,subject,BD_MIMICRY,ext?BAG_TERRAIN_EXTENDER:0,fields[i].seed);
        CHECK((int)b.terrain==fields[i].terrain && b.terrain_turns==(ext?8:5));
        CHECK(b.effect[1].type[0]==fields[i].type && b.effect[1].type[1]==fields[i].type);
        CHECK(!b.mon[1].item && b.effect[1].stage[fields[i].stat]==1);
        b.terrain_turns=1;
        move(0);
        CHECK(!b.terrain && !b.effect[1].mimicry);
        CHECK(b.effect[1].type[0]==BD_NORMAL && b.effect[1].type[1]==BD_NORMAL);
    }

    // Anticipation uses the chart and OHKO effect, not the effective
    // battle damage matchup. Freeze-Dry is not a special case here.
    handler_round(BD_SPLASH,BD_TACKLE,BD_ANTICIPATION,0,0,0);
    CHECK(!events(BE_EFFECT,0));
    handler_round(BD_SPLASH,BD_MACH_PUNCH,BD_ANTICIPATION,0,0,0);
    CHECK(events(BE_EFFECT,0)==1);
    handler_round(BD_SPLASH,BD_FISSURE,BD_ANTICIPATION,0,0,0);
    CHECK(events(BE_EFFECT,0)==1);
    reset();
    load(&party,BD_SQUIRTLE,35,BD_SPLASH,0);
    load(&enemy,BD_SNORLAX,60,BD_FREEZE_DRY,0);
    CHECK(battle_begin(&b,&enemy.slot[0]));
    b.mon[0].ability=BD_ANTICIPATION;
    drain();
    CHECK(!events(BE_EFFECT,0));

    handler_round(BD_SPLASH,BD_SPLASH,BD_CLOUD_NINE,BD_SCREEN_CLEANER,0,0);
    CHECK(!events(BE_EFFECT,-1));
    handler_round(BD_SKILL_SWAP,BD_SPLASH,BD_SCREEN_CLEANER,BD_STURDY,0,0);
    b.team[0].reflect=b.team[1].light_screen=4;
    move(0);
    CHECK(!b.team[0].reflect && !b.team[1].light_screen && events(BE_EFFECT,1));
}

static void handler_mimicry(void) {
    sample=65;
    static const int drop[]={BD_GASTRO_ACID,BD_WORRY_SEED,BD_SKILL_SWAP};
    for(int i=0;i<3;i++) for(int shield=0;shield<2;shield++) {
        subject=drop[i];
        handler_round(subject,BD_SPLASH,BD_ELECTRIC_SURGE,BD_MIMICRY,0,shield?BAG_ABILITY_SHIELD:0);
        CHECK(b.effect[1].mimicry && b.effect[1].type[0]==BD_ELECTRIC);
        move(0);
        CHECK(b.terrain==BT_ELECTRIC && b.effect[1].mimicry==shield);
        CHECK(b.effect[1].type[0]==(shield?BD_ELECTRIC:BD_NORMAL));
        CHECK(b.effect[0].mimicry==(subject==BD_SKILL_SWAP && !shield));
    }
    // Mimicry must not undo another type change made without terrain.
    handler_round(BD_GASTRO_ACID,BD_SPLASH,0,BD_MIMICRY,0,0);
    b.effect[1].type[0]=b.effect[1].type[1]=BD_FIRE;
    move(0);
    CHECK(b.effect[1].type[0]==BD_FIRE && b.effect[1].type[1]==BD_FIRE);

    // Neutralizing Gas restores the original pair until its user leaves.
    reset();
    load(&party,BD_EEVEE,35,BD_SPLASH,0);
    load(&party,BD_WEEZING,35,BD_SPLASH,0);
    party.slot[1].bytes[PM_PERSONALITY]=(party.slot[1].bytes[PM_PERSONALITY]&0x9f)|0x20;
    load(&enemy,BD_STUNFISK_GALAR,60,BD_SPLASH,0);
    CHECK(battle_begin(&b,&enemy.slot[0]));
    b.mon[0].ability=BD_GRASSY_SURGE;
    b.mon[1].ability=BD_MIMICRY;
    drain();
    CHECK(b.effect[1].mimicry && b.effect[1].type[0]==BD_GRASS);
    act(BATTLE_SWITCH,1,-1,0,false);
    CHECK(!b.effect[1].mimicry && b.effect[1].type[0]==BD_GROUND && b.effect[1].type[1]==BD_STEEL);
    act(BATTLE_SWITCH,0,-1,0,false);
    CHECK(b.effect[1].mimicry && b.effect[1].type[0]==BD_GRASS);
}

// Keep the same roll and defenses for every branch. These go through
// actual HP damage, the Substitute HP pool, and the party copy of the
// held item, including a decoy that breaks on this strike.
static void berry_decoy(int attack,int target,int berry,bool sound,int plain) {
    for (int mode=0;mode<6;mode++) {
        gear_fixture(BD_CHARMANDER,target,attack,0,berry,false);
        int doll=mode?1:160;
        b.effect[1].substitute=doll;
        if (mode==2 || mode==3) b.mon[0].ability=BD_INFILTRATOR;
        if (mode==3) b.mon[1].ability=BD_RIPEN;
        if (mode==4) b.mon[0].ability=BD_UNNERVE;
        if (mode==5) b.effect[1].embargo=3;
        // Keep the hit and critical rolls out of the comparison.
        b.effect[0].stage[5]=6;
        bool through=sound || mode==2 || mode==3;
        bool used=through && mode<4;
        move(0);
        CHECK(b.mon[1].item==(used?0:berry));
        CHECK(party_item(&enemy.slot[0])==b.mon[1].item);
        CHECK(b.lost_item[1][0]==(used?berry:0));
        if (!through) {
            CHECK(!dealt(1) && b.effect[1].substitute==(mode?0:160-plain));
        } else {
            CHECK(b.effect[1].substitute==doll && dealt(1)>0);
            int divisor=!used?1:mode==3?4:2;
            CHECK(abs(dealt(1)-plain/divisor)<=1);
        }
    }
}

static void handler_types(void) {
    sample=66;
    // Independent of the held code numbers and stat/type lookup tables.
    // The 18 type items boost the matching move. Its resist Berry halves
    // damage at the end of the calculation, with Chilan also at neutral.
    static const struct { uint16_t attack,target,gear,berry; } hits[]={
        {BD_SWIFT,BD_SNORLAX,BAG_PINK_BOW,BAG_CHILAN_BERRY},
        {BD_BRICK_BREAK,BD_SNORLAX,BAG_BLACK_BELT_I,BAG_CHOPLE_BERRY},
        {BD_WING_ATTACK,BD_BULBASAUR,BAG_SHARP_BEAK,BAG_COBA_BERRY},
        {BD_POISON_JAB,BD_CHIKORITA,BAG_POISON_BARB,BAG_KEBIA_BERRY},
        {BD_EARTH_POWER,BD_CHARMANDER,BAG_SOFT_SAND,BAG_SHUCA_BERRY},
        {BD_ROCK_SLIDE,BD_CHARMANDER,BAG_HARD_STONE,BAG_CHARTI_BERRY},
        {BD_BUG_BUZZ,BD_ABRA,BAG_SILVERPOWDER,BAG_TANGA_BERRY},
        {BD_SHADOW_BALL,BD_ABRA,BAG_SPELL_TAG,BAG_KASIB_BERRY},
        {BD_FLAMETHROWER,BD_BULBASAUR,BAG_CHARCOAL,BAG_OCCA_BERRY},
        {BD_WATER_GUN,BD_CHARMANDER,BAG_MYSTIC_WATER,BAG_PASSHO_BERRY},
        {BD_VINE_WHIP,BD_SQUIRTLE,BAG_MIRACLE_SEED,BAG_RINDO_BERRY},
        {BD_THUNDERBOLT,BD_SQUIRTLE,BAG_MAGNET,BAG_WACAN_BERRY},
        {BD_PSYBEAM,BD_NIDORAN_F,BAG_TWISTEDSPOON,BAG_PAYAPA_BERRY},
        {BD_ICE_BEAM,BD_DRATINI,BAG_NEVERMELTICE,BAG_YACHE_BERRY},
        {BD_DRAGON_CLAW,BD_DRATINI,BAG_DRAGON_FANG,BAG_HABAN_BERRY},
        {BD_BITE,BD_ABRA,BAG_BLACKGLASSES,BAG_COLBUR_BERRY},
        {BD_METAL_CLAW,BD_CLEFAIRY,BAG_METAL_COAT,BAG_BABIRI_BERRY},
        {BD_DISARMING_VOICE,BD_DRATINI,BAG_FAIRYFEATHER,BAG_ROSELI_BERRY},
        {BD_PSYBEAM,BD_NIDORAN_F,BAG_ODD_INCENSE,BAG_PAYAPA_BERRY},
        {BD_ROCK_SLIDE,BD_CHARMANDER,BAG_ROCK_INCENSE,BAG_CHARTI_BERRY},
        {BD_VINE_WHIP,BD_SQUIRTLE,BAG_ROSE_INCENSE,BAG_RINDO_BERRY},
        {BD_WATER_GUN,BD_CHARMANDER,BAG_SEA_INCENSE,BAG_PASSHO_BERRY},
        {BD_WATER_GUN,BD_CHARMANDER,BAG_WAVE_INCENSE,BAG_PASSHO_BERRY}
    };
    for(unsigned i=0;i<sizeof(hits)/sizeof(*hits);i++) {
        subject=hits[i].attack;
        int d=hits[i].target,gear=hits[i].gear,berry=hits[i].berry;
        int plain=gear_hit(BD_CHARMANDER,d,subject,0,0,false);
        int boost=gear_hit(BD_CHARMANDER,d,subject,gear,0,false);
        CHECK(boost>plain && abs(5*boost-6*plain)<=15);
        CHECK(gear_hit(BD_CHARMANDER,d,subject,gear,berry,true)==plain && b.mon[1].item==berry);
        CHECK(gear_hit(BD_CHARMANDER,d,subject,0,berry,false)==plain/2 && !b.mon[1].item);
        if (i<18) berry_decoy(subject,d,berry,subject==BD_BUG_BUZZ || subject==BD_DISARMING_VOICE,plain);
    }
    int plain=gear_hit(BD_CHARMANDER,BD_SNORLAX,BD_VINE_WHIP,0,0,false);
    CHECK(gear_hit(BD_CHARMANDER,BD_SNORLAX,BD_VINE_WHIP,0,BAG_RINDO_BERRY,false)==plain);
    CHECK(b.mon[1].item==BAG_RINDO_BERRY);
}

static void handler_balloons(void) {
    sample=67;
    for(int i=0;i<3;i++) {
        subject=i;
        handler_round(BD_NUZZLE,BD_GROWL,BD_MISTY_SURGE,BD_UNBURDEN,0,i?BAG_AIR_BALLOON:0);
        CHECK(b.terrain==BT_MISTY);
        if(i==2) b.gravity=4;
        move(0);
        CHECK(!b.mon[1].item && !b.lost_item[1][0] && !b.effect[1].burst_airborne);
        CHECK(b.effect[1].unburden==(i!=0));
        CHECK(b.mon[1].status==(i==1?BS_PARALYSIS:0));
        b.mon[1].status=0;
        move(0);
        CHECK(!b.mon[1].status); // new attack, now on the ground
    }
    handler_round(BD_EARTHQUAKE,BD_SPLASH,0,0,0,BAG_AIR_BALLOON);
    move(0);
    CHECK(b.mon[1].item==BAG_AIR_BALLOON && b.mon[1].hp==b.mon[1].max_hp);
    handler_round(BD_FALSE_SWIPE,BD_SPLASH,0,0,0,BAG_AIR_BALLOON);
    b.mon[1].hp=1;
    move(0);
    CHECK(!b.mon[1].item && b.mon[1].hp==1);

    // A burst item is returned after the battle. Recycle only sees an
    // earlier, actually recyclable loss in the same party slot.
    for(int i=0;i<2;i++) {
        subject=3+i;
        handler_round(BD_RECYCLE,BD_SWIFT,0,0,BAG_AIR_BALLOON,0);
        b.mon[1].spe=200; b.mon[1].spa=20;
        b.lost_item[0][0]=i?BAG_ORAN_BERRY:0;
        move(0);
        CHECK(b.mon[0].item==(i?BAG_ORAN_BERRY:0) && !b.lost_item[0][0]);
        b.mon[1].spe=1;
        act(BATTLE_RUN,0,-1,0,false);
        if(!i) CHECK(snapshot(&party.slot[0]).item==BAG_AIR_BALLOON);
        else CHECK(snapshot(&party.slot[0]).item==BAG_ORAN_BERRY &&
                   bag_quantity(&bag,BAG_AIR_BALLOON)==1);
    }
}

static void handler_contact_items(void) {
    sample=68;
    static const int items[]={BAG_AIR_BALLOON,BAG_ROCKY_HELMET,BAG_STICKY_BARB};
    for(int i=0;i<3;i++) {
        subject=items[i];
        handler_round(BD_TACKLE,BD_SPLASH,0,0,0,subject);
        b.effect[1].substitute=1;
        move(0);
        CHECK(!b.effect[1].substitute && b.mon[0].hp==b.mon[0].max_hp);
        CHECK(b.mon[1].item==(i?subject:0) && !b.mon[0].item);

        for(int pads=0;pads<2;pads++) {
            reset();
            load(&party,BD_EEVEE,35,BD_BITE,pads?BAG_PROTECTIVE_PADS:0);
            load(&enemy,BD_MIMIKYU,50,BD_SPLASH,subject);
            CHECK(battle_begin(&b,&enemy.slot[0]));
            b.mon[1].ability=BD_DISGUISE;
            drain();
            move(0);
            CHECK(!events(BE_DAMAGE,1) && b.mon[1].species==BD_MIMIKYU_BUSTED);
            CHECK(b.mon[1].item==(!i || (i==2 && !pads)?0:subject));
            CHECK(b.mon[0].item==(pads?BAG_PROTECTIVE_PADS:i==2?subject:0));
            int loss=pads || !i?0:b.mon[0].max_hp/(i==1?6:8);
            CHECK(b.mon[0].hp==b.mon[0].max_hp-loss);
        }
    }
    handler_round(BD_TACKLE,BD_SPLASH,0,BD_STICKY_HOLD,0,BAG_STICKY_BARB);
    move(0);
    CHECK(!b.mon[1].item && b.mon[0].item==BAG_STICKY_BARB && !events(BE_STATUS,0));
    handler_round(BD_TACKLE,BD_SPLASH,0,BD_ROUGH_SKIN,0,BAG_STICKY_BARB);
    b.mon[0].hp=1;
    move(0);
    CHECK(!b.mon[0].hp && !b.mon[0].item && b.mon[1].item==BAG_STICKY_BARB);

    // Ability reactions go first. If the user faints, there is no Helmet hit.
    for(int i=0;i<3;i++) {
        subject=i==0?BD_INNARDS_OUT:i==1?BD_IRON_BARBS:BD_AFTERMATH;
        handler_round(BD_TACKLE,BD_SPLASH,0,subject,0,BAG_ROCKY_HELMET);
        b.mon[0].hp=2; b.mon[1].hp=2;
        move(0);
        CHECK(!b.mon[0].hp && !b.mon[1].hp && events(BE_RESIDUAL,0)==1);
        for(unsigned k=0;k<logged;k++) if(logbook[k].kind==BE_RESIDUAL)
            CHECK(logbook[k].message && !strstr(logbook[k].message,"Helmet"));
    }
}

static void handler_stat_items(void) {
    sample=69;
    static const struct {int move,item,ability,stat,amount;} reactions[]={
        {BD_WATER_GUN,BAG_LUMINOUS_MOSS,BD_WATER_COMPACTION,4,1},
        {BD_WATER_GUN,BAG_ABSORB_BULB,BD_WATER_COMPACTION,3,1},
        {BD_NUZZLE,BAG_CELL_BATTERY,0,0,1},
        {BD_ICE_BEAM,BAG_SNOWBALL,0,0,1},
        {BD_BITE,BAG_KEE_BERRY,BD_RATTLED,1,1},
        {BD_BITE,BAG_KEE_BERRY,BD_JUSTIFIED,1,1},
        {BD_TACKLE,BAG_KEE_BERRY,BD_RIPEN,1,2},
        {BD_SWIFT,BAG_MARANGABERRY,BD_RIPEN,4,2},
        {BD_MACH_PUNCH,BAG_WEAKNESS_POLICY,BD_CRYSTAL_MEMORY,0,2},
    };
    for(unsigned i=0;i<sizeof(reactions)/sizeof(*reactions);i++) {
        subject=reactions[i].item;
        int ab=reactions[i].ability;
        handler_round(reactions[i].move,BD_SPLASH,0,ab,0,subject);
        move(0);
        CHECK(!b.mon[1].item && b.effect[1].stage[reactions[i].stat]==reactions[i].amount);
        if(ab==BD_WATER_COMPACTION) CHECK(b.effect[1].stage[1]==2);
        if(ab==BD_JUSTIFIED) CHECK(b.effect[1].stage[0]==1);
        if(ab==BD_RATTLED) CHECK(b.effect[1].stage[2]==1);
        if(ab==BD_CRYSTAL_MEMORY) CHECK(b.effect[1].stage[4]==2 && b.effect[1].stage[3]==2);
    }
    for(int i=0;i<2;i++) {
        subject=i;
        handler_round(BD_TACKLE,BD_SPLASH,i?BD_UNNERVE:0,BD_WEAK_ARMOR,0,BAG_KEE_BERRY);
        b.effect[1].stage[1]=6;
        move(0);
        CHECK(b.effect[1].stage[1]==6-i && b.effect[1].stage[2]==2);
        CHECK(b.mon[1].item==(i?BAG_KEE_BERRY:0));
    }
}

static void handlers(void) {
    uint32_t saved=stream;
    handler_triggers();
    handler_status();
    handler_berries();
    handler_entry();
    handler_mimicry();
    handler_types();
    handler_balloons();
    handler_contact_items();
    handler_stat_items();
    handler_accuracy();
    stream=saved;
    puts("Verified conditional item and ability reactions against IslandWalker handlers");
}
