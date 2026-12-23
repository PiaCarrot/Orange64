// D-down steps through extremes of each formation. These are presentation
// comparisons, built from the same lookup and render path as the cartridge.
static void size_replay(void) {
    static const uint16_t lineup[][4]={
        {BD_CHARIZARD,BD_RATTATA},
        {BD_CHARMANDER,BD_RATTATA},
        {BD_CHARMELEON,BD_RATTATA},
        {BD_CHARIZARD,BD_CHARMANDER},
        {BD_CHARMANDER,BD_CHARIZARD},
        {BD_CHARIZARD,BD_BLASTOISE},
        {BD_CHARIZARD,BD_BLASTOISE,BD_CHARMANDER,BD_SQUIRTLE},
        {BD_CHARIZARD,BD_BLASTOISE,BD_BLASTOISE,BD_LAPRAS},
        {BD_CHARIZARD_MEGA_X,BD_BLASTOISE,BD_BLASTOISE,BD_LAPRAS},
        {BD_CHARIZARD_MEGA_Y,BD_VENUSAUR_MEGA},
        {BD_PIKACHU,BD_SNORLAX},
        {BD_RATTATA,BD_PIDGEY},
        {BD_WINGULL,BD_BUTTERFREE_VALENCIA},
        {BD_GYARADOS,BD_WINGULL},
        {BD_CHARIZARD,BD_GYARADOS},
        {BD_STEELIX_MEGA,BD_ONIX},
        {BD_LUGIA,BD_HO_OH},
        {BD_WAILORD,BD_PIKACHU},
        {BD_PIKACHU,BD_WAILORD},
        {BD_WAILORD,BD_STEELIX,BD_STEELIX_MEGA,BD_WAILORD},
        {BD_RATTATA,BD_STEELIX,BD_ONIX,BD_PIDGEY},
        {BD_LUGIA,BD_MILOTIC,BD_ARTICUNO,BD_DRAGONITE_MEGA},
        {BD_CHARIZARD,BD_MEWTWO,BD_BLASTOISE,BD_DRAGONITE},
        {BD_PIDGEY,BD_CHARIZARD,BD_RATTATA,BD_CHARMANDER},
        {BD_PIKACHU,BD_MACHAMP,BD_PIDGEY,BD_RATTATA},
        {BD_CHARIZARD,BD_CHARIZARD},
        {BD_CHARIZARD,BD_RHYPERIOR,BD_BLASTOISE,BD_CHARIZARD},
        {BD_LUCARIO,BD_LUXRAY,BD_RIOLU,BD_SHINX},
        {BD_MAMOSWINE,BD_ELECTIVIRE,BD_TANGROWTH,BD_GALLADE},
        {BD_GIMMIGHOUL,BD_GIMMIGHOUL_ROAMING},
        {BD_GIMMIGHOUL_ROAMING,BD_GIMMIGHOUL},
        {BD_GIMMIGHOUL,BD_PIKACHU},
        {BD_GIMMIGHOUL_ROAMING,BD_PIKACHU},
        {BD_ARTICUNO,BD_PIKACHU},
        {BD_ARTICUNO,BD_ARTICUNO,BD_ARTICUNO,BD_ARTICUNO},
        {BD_GIMMIGHOUL_ROAMING,BD_ARTICUNO},
        {BD_AERODACTYL,BD_PIKACHU},
        {BD_AERODACTYL_MEGA,BD_PIKACHU},
        {BD_LATIOS,BD_PIKACHU},
        {BD_LATIOS_MEGA,BD_PIKACHU},
        {BD_KANGASKHAN,BD_PIKACHU},
        {BD_KANGASKHAN_MEGA,BD_PIKACHU},
        {BD_VICTREEBEL_VALENCIA,BD_PIKACHU},
        {BD_VICTREEBEL_VALENCIA_MEGA,BD_PIKACHU},
        {BD_EXEGGUTOR_ALOLA,BD_PIDGEOT},
        {BD_LUCARIO,BD_VENUSAUR},
        {BD_KINGAMBIT,BD_KANGASKHAN_MEGA,BD_TURTONATOR,BD_RIBOMBEE},
        {BD_CLODSIRE,BD_PANGORO},
        {BD_PANGORO,BD_CLODSIRE},
        {BD_CHARIZARD_MEGA_X,BD_RATTATA},
        {BD_CHARIZARD_MEGA_Y,BD_RATTATA},
        {BD_CHARIZARD_MEGA_Y,BD_ARTICUNO,BD_GYARADOS,BD_KANGASKHAN_MEGA},
        {BD_RAICHU,BD_PIKACHU},
        {BD_RAICHU_MEGA_X,BD_PIKACHU},
        {BD_RAICHU_MEGA_Y,BD_PIKACHU},
        {BD_FALINKS,BD_PIKACHU},
        {BD_FALINKS_MEGA,BD_PIKACHU},
        {BD_VENUSAUR,BD_PIKACHU},
        {BD_VENUSAUR_MEGA,BD_PIKACHU},
        {BD_PIKACHU,BD_RAICHU},
        {BD_PIKACHU,BD_RAICHU_MEGA_X},
        {BD_PIKACHU,BD_RAICHU_MEGA_Y},
        {BD_PIKACHU,BD_FALINKS},
        {BD_PIKACHU,BD_FALINKS_MEGA},
        {BD_PIKACHU,BD_VENUSAUR},
        {BD_PIKACHU,BD_VENUSAUR_MEGA},
        {BD_RAICHU,BD_VENUSAUR,BD_FALINKS,BD_PIKACHU},
        {BD_RAICHU_MEGA_X,BD_VENUSAUR_MEGA,BD_FALINKS_MEGA,BD_PIKACHU},
        {BD_FALINKS,BD_RAICHU,BD_FALINKS_MEGA,BD_RAICHU_MEGA_X},
        {BD_VENUSAUR,BD_FALINKS,BD_VENUSAUR_MEGA,BD_FALINKS_MEGA},
        {BD_RAICHU,BD_RAICHU,BD_RAICHU_MEGA_X,BD_RAICHU_MEGA_Y},
        {BD_BLASTOISE,BD_VENUSAUR,BD_BLASTOISE_MEGA,BD_VENUSAUR_MEGA},
        {BD_SKARMORY,BD_PIKACHU,BD_ARTICUNO,BD_CHARMANDER},
        {BD_SKARMORY_MEGA,BD_PIKACHU,BD_ARTICUNO,BD_CHARMANDER},
        {BD_BLASTOISE,BD_PIKACHU},
        {BD_BLASTOISE_MEGA,BD_PIKACHU},
        {BD_PIKACHU,BD_BLASTOISE},
        {BD_PIKACHU,BD_BLASTOISE_MEGA},
    };
    static unsigned at;
    const uint16_t *row=lineup[at++%(sizeof lineup/sizeof *lineup)];
    bool pair=row[2]!=0;
    page=pair?DUO:SINGLE;
    selection=sweep=-1;fx_index=elapsed=0;
    a.party=a.practice.roster;
    pack_init(&a.pack,&a.party,&a.bag);
    battle(pair,row[1]==BD_GYARADOS || row[0]==BD_GYARADOS,false);
    Duel *d=&a.duel;
    for(int i=0;i<(pair?4:2);i++) {
        PartyMon *p=(i&1)?i==1?&d->battle.wild:&d->battle.wild_partner:&a.party.slot[d->battle.index[i]];
        assert(party_generate(p,bd_base_species(row[i]),50,66));
        party_read(p,&d->battle.mon[i]);
        d->battle.mon[i].species=row[i];
    }
    d->mega=false;
    duel_arrange(d);
    d->camera=d->home;
}

// D-down + C-up shows each command and each selected/unselected palette.
// The four banks use real encounters so the cache and prompt branches
// are touched in singles, practice, Safari and doubles.
static void command_replay(void) {
    static unsigned at;
    unsigned n=at++%41,kind=n/4;
    bool pair=kind==3 || n==17 || n==32 || n==33 || n==34 || n==36 || n==37 || n==40;
    g.clock.source=(n==28 || n==33?22:13)*3600;
    page=pair?DUO:SINGLE;
    selection=sweep=-1;fx_index=elapsed=0;
    a.party=a.practice.roster;
    pack_init(&a.pack,&a.party,&a.bag);
    Duel *d=&a.duel;
    g.sailing=false;
    if(kind==1 || kind==2 || n>=36) {
        static Party opponent;
        if(kind==1 || n>=36) {
            unsigned trainer=pair?TRAINER_BLUE_RED:TRAINER_BLUE;
            assert(trainer_party(trainer,&opponent,491));
            assert(duel_trainer(d,&a.pack,&g,a.name,trainer_at(trainer),&opponent,496));
            d->practice=true;
        } else {
            PartyMon wild;
            assert(party_generate(&wild,BD_CHANSEY,36,77));
            assert(duel_safari(d,&a.pack,&g,a.name,&wild,17));
        }
        g.cue=d->song;
        for(int i=0;i<260 && d->battle.phase!=BATTLE_CHOICE;i++)
            duel_update(d,(MenuInput){.ok=duel_prompt(d)},.12f);
        assert(d->battle.phase==BATTLE_CHOICE);
    } else battle(pair,n==27 || n==28 || n==32,false);
    d->command=n%4;
    d->choosing=n>=16 && n!=27 && n!=28 && n!=33 && n<36;
    if(n>=16) {
        d->battle.mega_key[0]=true;
        d->battle.mega_mask[0]=63;
        d->mega=n==17;
        if(n==17)d->battle.mon[1].status=BS_PARALYSIS;
    }
    if(n>=18 && n<=26) {
        // Deliberate QA-only move sets cover every type and the two
        // pairs of like-coloured rows in the supplied UI reference.
        static const uint16_t moves[][4]={
            {BD_POUND,BD_KARATE_CHOP,BD_WING_ATTACK,BD_SLUDGE_BOMB},
            {BD_EARTHQUAKE,BD_ROCK_SLIDE,BD_MEGAHORN,BD_SHADOW_SNEAK},
            {BD_IRON_TAIL,BD_FLAMETHROWER,BD_WATER_GUN,BD_RAZOR_LEAF},
            {BD_THUNDERBOLT,BD_PSYCHIC_M,BD_ICE_BEAM,BD_DRAGON_CLAW},
            {BD_CRUNCH,BD_MOONBLAST,BD_WOOD_HAMMER,BD_BABY_DOLL_EYES},
            {BD_SHADOW_SNEAK,BD_CONFUSE_RAY,BD_RAZOR_LEAF,BD_BULLET_SEED}
        };
        BattleMon *m=&d->battle.mon[0];
        PartyMon *raw=party_at(&a.party,d->battle.index[0]);
        for(int j=0;j<4;j++) {
            m->move[j]=moves[n>=23?5:n-18][j];
            m->pp[j]=bd_move(m->move[j])->pp;
        }
        party_write(raw,m);
        d->move=n>=23?n-23:(n-18)%4;
        d->battle.mon[1].status=BS_PARALYSIS;
        d->battle.mega_key[0]=n==26;
    } else if(n>=27) {
        Battle *b=&d->battle;
        BattleMon *m=b->mon;
        PartyMon *raw=party_at(&a.party,b->index[0]);
        b->mega_key[0]=n!=29 && n!=35;
        d->mega=n==30 || n==33;
        if(n==27 || n==28) {
            d->command=1; // matching noon and night menus over open water
            m->hp=1;
            m->status=BS_BURN;
        }
        if(n==29) {
            m->move[0]=BD_WOOD_HAMMER;
            m->move[1]=BD_BABY_DOLL_EYES;
            m->move[2]=BD_DRAGON_HAMMER;
            m->move[3]=BD_GROWL;
            for(int j=0;j<4;j++)m->pp[j]=bd_move(m->move[j])->pp;
            m->pp[1]=0;
            m->pp[3]=64;
            d->move=2;
            m->hp=m->max_hp*2/5;
            party_write(raw,m);
            raw->bytes[PM_PP+3]|=3<<6;
        }
        if(n==31 || n==32) {
            b->weather=BW_RAIN;b->terrain=BT_GRASSY;b->trick_room=3;
            b->weather_turns=4;b->terrain_turns=5;
            m->move[0]=BD_WEATHER_BALL;m->pp[0]=10;
            party_write(raw,m);
            d->details=true;
        }
        if(n==32 || n==33) {
            party_set_nickname(raw,"WWWWWWWWWW");
            party_set_nickname(&b->wild_partner,"WONDERMON!");
        }
        if(n==34) {
            d->aiming=true;
            d->target=1;d->targets=(1<<1)|(1<<3);
        }
        if(n==35)memset(m->pp,0,sizeof(m->pp));
        if(n==39 || n==40) {
            int side=pair?3:1;
            b->mega_used[1]=true;
            b->mega_slot[1]=b->index[side];
            b->mon[side].species=pair?BD_RAICHU_MEGA_X:BD_PIDGEOT_MEGA;
        }
        if(n==37 || n==38) {
            // The last foe's partner and reserves have fainted. The
            // surviving card must retain all six roster indicators.
            for(int i=0;i<b->enemy->count;i++)if(i!=b->index[1]) {
                PartyMon *p=party_at(b->enemy,i);
                p->bytes[PM_HP]=p->bytes[PM_HP+1]=0;
            }
            if(pair) {
                d->visible[3]=false;
                b->mon[3].hp=0;
            }
        }
    }
    duel_arrange(d);
    d->camera=d->home;
}
