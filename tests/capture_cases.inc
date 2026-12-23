// In each group the Ball stays fixed while the encounter, Pokédex, time,
// HP, gender, status, party ability and critical-capture roll vary.
static void emit_capture(unsigned serial,unsigned i,int ball) {
    static const int counts[]={0,1,30,31,32,150,151,152,300,301,302,399,400};
    static const int states[]={0,0,0,0,0,2,BS_FREEZE,BS_PARALYSIS,BS_POISON,BS_BURN};
    static const int targets[]={BD_BULBASAUR,BD_PIKACHU,BD_ZUBAT,BD_GEODUDE,BD_CHANSEY,
        BD_STEELIX,BD_DRAGONITE,BD_CLEFABLE,BD_IGGLYBUFF,BD_MEW,BD_MEWTWO,BD_WAILORD,
        BD_SNORLAX,BD_EEVEE_PARTNER,BD_LAPRAS_PARTNER,BD_SQUIRTLE,BD_BUTTERFREE_VALENCIA};
    static const int abilities[]={BD_ILLUMINATE,BD_SUCTION_CUPS,BD_STICKY_HOLD};
    Battle b={0};
    Party p={.count=1};
    b.party=&p;
    b.index[2]=b.index[3]=ABSENT;
    int id=i%2?TAKE(targets):1+(int)(sample()%BD_NUM_POKEMON);
    int base=bd_base_species(id);
    // Keep the flag independent of the Ball lookup. Some Mega forms
    // resolve first to their regional parent, which has a separate bit.
    int flag=i%5==0?bd_parent_species(id):base;
    int user=sample()%2?id:base;
    if (i%3==0) user=BD_CHARMANDER;
    const BdSpecies *def=bd_species(id);
    b.mon[0].species=b.effect[0].original_species=user;
    b.mon[0].level=1+sample()%100;
    b.mon[0].ability=TAKE(abilities);
    b.mon[0].hp=b.mon[0].max_hp=100;
    p.slot[0].bytes[PM_FORM]=sample()%2?PARTY_FEMALE:0;
    b.wild.bytes[PM_FORM]=sample()%2?PARTY_FEMALE:0;
    b.mon[1].species=b.effect[1].original_species=id;
    b.mon[1].level=1+sample()%100;
    b.mon[1].status=TAKE(states);
    b.mon[1].max_hp=10+sample()%704;
    b.mon[1].hp=1+sample()%b.mon[1].max_hp;
    if (i%5==0) b.mon[1].hp=b.mon[1].max_hp;
    if (i%7==0) b.mon[1].hp=1;
    b.effect[1].type[0]=def->type[0];
    b.effect[1].type[1]=def->type[1];
    b.fishing=sample()%3==0;
    b.surfing=sample()%3==0;
    b.cave=sample()%4==0;
    b.night=sample()%2;
    b.turn=i%4?1+sample()%20:1;
    b.caught_count=counts[i%LENGTH(counts)];
    bool known=sample()%2;
    if (flag<=BD_CERULEDGE && (b.caught_count==400 || !b.caught_count)) known=b.caught_count!=0;
    b.caught_species=flag==bd_parent_species(id)?known:bd_parent_species(id)<=b.caught_count;
    bool charm=sample()%2;
    int rate=capture_rate(&b,0,1,ball);
    int limit=critical_capture_limit(b.caught_count,rate,charm);
    int roll=i%3==0?max_i(0,limit-1):i%3==1?limit:(int)(sample()%256);
    int input[]={serial,ball,user,b.mon[0].level,b.mon[0].ability,p.slot[0].bytes[PM_FORM],id,flag,
        b.mon[1].level,b.mon[1].status,b.mon[1].max_hp,b.mon[1].hp,b.wild.bytes[PM_FORM],
        def->type[0],def->type[1],def->catch_rate,b.fishing,b.surfing,b.cave,b.night,b.turn,
        b.caught_count,known,charm,BAG_CATCHING_CHARM,roll};
    for (unsigned j=0;j<LENGTH(input);j++) printf("%d ",input[j]);
    printf("| %d %d %d ball-%02d %s\n",rate,rate==255?0:wobble[rate],roll<limit,
        ball-BAG_MASTER_BALL+1,bag_item(ball)->name);
}

static void capture_cases(unsigned per_ball) {
    unsigned serial=0;
    for (int ball=BAG_MASTER_BALL;ball<=BAG_GS_BALL;ball++) {
        seed=774919+ball;
        for(unsigned i=0;i<per_ball;i++)emit_capture(serial++,i,ball);
    }
}
