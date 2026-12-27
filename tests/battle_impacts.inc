// Full-turn counterparts of held_reactive_stat_items.asm, held_stat_items.asm
// and type_resist_berries.asm. Keep the successful hit distinct from changes
// to the HP, stage and inventory of the target and the opposing herb holder.
static int impact_stage(int old,int change) {
    int n=old+change;
    return n<-6?-6:n>6?6:n;
}

static void impact_slot(int side,int original,bool activated) {
    CHECK(b.mon[side].item==(activated?0:original));
    CHECK(party_item(side?&b.wild:party.slot)==b.mon[side].item);
    CHECK(b.lost_item[side][0]==(activated?original:0));
}

static void impact_survival(void) {
    sample=94;
    // Focus Band may save the doll with the same HP cap as Endure and
    // False Swipe. Its random boundary is exercised by the direct ROM test.
    for (subject=0;subject<4;subject++) {
        int holder=subject==3?BAG_FOCUS_BAND:BAG_FOCUS_SASH;
        int attack=subject==1?BD_FALSE_SWIPE:BD_SEISMIC_TOSS;
        handler_round(attack,subject>=2?BD_ENDURE:BD_SPLASH,0,0,0,holder);
        b.mon[0].atk=200;
        b.mon[1].hp=10;
        b.mon[1].def=40;
        b.effect[1].substitute=25;
        move(0);
        CHECK(b.mon[1].hp==10 && b.effect[1].substitute==(subject?16:0));
        impact_slot(1,holder,false);
    }
    for (subject=0;subject<3;subject++) {
        int attacker=subject==2?BD_INFILTRATOR:BD_NO_ABILITY;
        handler_round(BD_BRICK_BREAK,BD_SPLASH,attacker,BD_STURDY,0,BAG_FOCUS_SASH);
        b.mon[0].atk=440;
        b.mon[1].def=30;
        if (subject) b.effect[1].substitute=25;
        move(0);
        CHECK(b.mon[1].hp==(subject==1?b.mon[1].max_hp:1));
        CHECK(b.effect[1].substitute==(subject==2?25:0));
        impact_slot(1,BAG_FOCUS_SASH,subject==2);
    }
}

static void impact_turns(void) {
    uint32_t saved=stream;
    static const int traits[]={BD_NO_ABILITY,BD_SIMPLE,BD_CONTRARY,BD_RIPEN};
    static const struct {int item,attack,stat;bool fruit;} cases[]={
        {BAG_LUMINOUS_MOSS,BD_WATER_GUN,4,false},
        {BAG_ABSORB_BULB,BD_WATER_GUN,3,false},
        {BAG_CELL_BATTERY,BD_SHOCK_WAVE,0,false},
        {BAG_SNOWBALL,BD_ICE_SHARD,0,false},
        {BAG_KEE_BERRY,BD_TACKLE,1,true},
        {BAG_MARANGABERRY,BD_SWIFT,4,true}
    };
    enum { PLAIN, MOLD, NERVE, DOLL, INFILTRATE, EMBARGO };
    unsigned count=0;
    for (unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++)
    for (unsigned a=0;a<sizeof(traits)/sizeof(*traits);a++)
    for (int stage=-6;stage<=6;stage++)
    for (int mode=PLAIN;mode<=EMBARGO;mode++) {
        int trait=traits[a],stat=cases[i].stat;
        int attacker=mode==MOLD?BD_MOLD_BREAKER:mode==NERVE?BD_UNNERVE:
                     mode==INFILTRATE?BD_INFILTRATOR:BD_NO_ABILITY;
        sample=80+mode;
        subject=cases[i].item;
        handler_round(cases[i].attack,BD_SPLASH,attacker,trait,BAG_MIRROR_HERB,subject);
        b.mon[0].atk=b.mon[0].spa=18;
        b.mon[1].spd=b.mon[1].def=165;
        b.effect[1].stage[stat]=stage;
        if (mode==EMBARGO) b.effect[1].embargo=3;
        if (mode==DOLL || mode==INFILTRATE) b.effect[1].substitute=1;
        move(0);
        CHECK(!!dealt(1)==(mode!=DOLL));
        CHECK(b.effect[1].substitute==(mode==INFILTRATE));
        int delta=trait==BD_CONTRARY?-1:
            (trait==BD_SIMPLE || (trait==BD_RIPEN && cases[i].fruit))?2:1;
        if (mode==DOLL || mode==EMBARGO || (mode==NERVE && cases[i].fruit)) delta=0;
        int after=impact_stage(stage,delta);
        CHECK(b.effect[1].stage[stat]==after);
        CHECK(b.effect[0].stage[stat]==(after>stage?after-stage:0));
        impact_slot(1,subject,stage!=after);
        impact_slot(0,BAG_MIRROR_HERB,after>stage);
        count++;
    }

    // A single Weakness Policy can change either or both offensive stats.
    // Mirror Herb copies both actual increases before it leaves the party.
    static const int starts[]={-6,-5,0,5,6};
    for (unsigned a=0;a<3;a++) for (int x=0;x<5;x++) for (int y=0;y<5;y++)
    for (int kind=0;kind<4;kind++) {
        sample=90+kind;
        subject=traits[a];
        int attack=kind==1?BD_SEISMIC_TOSS:kind==2?BD_TACKLE:BD_MACH_PUNCH;
        handler_round(attack,BD_SPLASH,BD_MOLD_BREAKER,subject,BAG_MIRROR_HERB,BAG_WEAKNESS_POLICY);
        if (kind==3) b.effect[1].substitute=1;
        b.effect[1].stage[0]=starts[x];
        b.effect[1].stage[3]=starts[y];
        move(0);
        CHECK((dealt(1)>0)==(kind!=3));
        int delta=kind?0:subject==BD_CONTRARY?-2:subject==BD_SIMPLE?4:2;
        int atk=impact_stage(starts[x],delta),spa=impact_stage(starts[y],delta);
        CHECK(b.effect[1].stage[0]==atk && b.effect[1].stage[3]==spa);
        CHECK(b.effect[0].stage[0]==(atk>starts[x]?atk-starts[x]:0));
        CHECK(b.effect[0].stage[3]==(spa>starts[y]?spa-starts[y]:0));
        impact_slot(1,BAG_WEAKNESS_POLICY,atk!=starts[x] || spa!=starts[y]);
        impact_slot(0,BAG_MIRROR_HERB,atk>starts[x] || spa>starts[y]);
        count++;
    }
    printf("Checked %u reactive item turns, stat limits, Substitute, Unnerve and Mirror Herb\n",count);
    impact_survival();
    stream=saved;
}
