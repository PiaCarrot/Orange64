// Host encounter regressions with the actual generated data and party records.
// Link encounter.c, party.c, battle_data.c, battle.c, bag.c and care.c.
#include "encounter.h"
#include "battle.h"
#include "trainers.h"
#include "world.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Party party;
static Bag bag;
static uint32_t seed=0x476123u;
static unsigned attempts,hits;

static PartyMon lead(int ability,int level) {
    PartyMon p;
    for (int id=1;id<=BD_NUM_POKEMON;id++) {
        const BdSpecies *species=bd_species(id);
        for (int slot=0;slot<3;slot++) if (species->ability[slot]==ability &&
           party_generate(&p,id,level,0x501c033u)) {
            p.bytes[PM_PERSONALITY]=19|(slot<<5);
            party_set_item(&p,0);
            BattleMon m;
            party_read(&p,&m);
            assert(m.ability==ability);
            return p;
        }
    }
    assert(!"Requested ability was unavailable");
    return (PartyMon){0};
}
static EncounterContext setup(int ability,int level) {
    PartyMon first=lead(ability,level);
    party_init(&party);
    assert(party_add(&party,&first));
    bag_init(&bag);
    return (EncounterContext){.party=&party,.bag=&bag,.area=ROUTE,.period=IW_DAY};
}
static BattleMon read_mon(const PartyMon *m) {
    BattleMon a;
    party_read(m,&a);
    return a;
}
static void validate(const PartyMon *p) {
    BattleMon m=read_mon(p);
    assert(m.level && m.level<=100 && m.max_hp==m.hp && m.hp);
    assert(m.move[0] && !m.status && m.exp==bd_xp(m.species,m.level));
    uint16_t moves[4]={0};
    int n=bd_level_moves(m.species,m.level,moves);
    for (int i=0;i<4;i++) {
        assert(m.move[i]==moves[i]);
        assert(m.pp[i]==(i<n?bd_move(moves[i])->pp:0));
    }
    assert(!(p->bytes[PM_PERSONALITY]&0x40));
    assert(p->bytes[PM_HAPPINESS]==BD_BASE_HAPPINESS);
    BattleMon calc=m;
    battle_recalc(&calc);
    assert(calc.max_hp==m.max_hp && calc.atk==m.atk && calc.def==m.def);
    assert(calc.spa==m.spa && calc.spd==m.spd && calc.spe==m.spe);
    const BdSpecies *s=bd_species(m.species);
    assert(!m.item || m.item==s->item[0] || m.item==s->item[1]);
}
static bool roll(EncounterContext c,PartyMon *p) {
    attempts++;
    bool found=encounter_generate(p,&c,&seed);
    if (found) hits++;
    return found;
}
static void validation(void) {
    EncounterContext c=setup(BD_BLAZE,5);
    PartyMon p=party.slot[0],old=p;
    unsigned start=seed;
    assert(!encounter_generate(NULL,&c,&seed));
    assert(!encounter_generate(&p,NULL,&seed));
    assert(!encounter_generate(&p,&c,NULL));
    c.partner=&p;
    assert(!roll(c,&p));
    c.partner=NULL;
    c.area=HANGAR;
    assert(!roll(c,&p));
    c.area=VALENCIA;
    c.period=-1;
    assert(!roll(c,&p));
    c.period=IW_DAY;
    c.rod=BAG_MASTER_BALL;
    assert(!roll(c,&p));
    c.rod=0;
    c.forced=true;
    party.slot[0].bytes[PM_FORM]|=PARTY_EGG;
    assert(!roll(c,&p));
    party.slot[0].bytes[PM_FORM]=0;
    party.slot[0].bytes[PM_HP]=party.slot[0].bytes[PM_HP+1]=0;
    assert(!roll(c,&p));
    assert(seed==start && !memcmp(&p,&old,sizeof(p)));
    c=setup(BD_BLAZE,5);
    uint32_t a=0,d=0;
    c.forced=true;
    for (int i=0;i<1024;i++) {
        PartyMon x,y;
        assert(encounter_generate(&x,&c,&a) && encounter_generate(&y,&c,&d));
        assert(a==d && !memcmp(&x,&y,sizeof(x)));
    }
    assert(a);
}
static void native_tables(void) {
    EncounterContext c=setup(BD_BLAZE,5);
    c.forced=true;
    c.partner=&(PartyMon){0};
    for (int area=VALENCIA;area<AREAS;area++) for (int period=0;period<4;period++)
    for (int water=0;water<2;water++) for (int lure=0;lure<2;lure++) {
        c.area=area; c.period=period; c.water=water; c.lure=lure;
        if (!(water?bd_water_rate(area,period):bd_rate(area,period))) {
            PartyMon p;
            assert(!bd_wild_roll(area,period,water,lure,0).species);
            assert(!roll(c,&p));
            continue;
        }
        bool legal[BD_NUM_POKEMON+1][BD_LEVEL_CAP+1]={0};
        for (int j=0;j<100;j++) {
            BdEncounter m=bd_wild_roll(area,period,water,lure,j);
            assert(m.species && m.level>0 && m.level<=BD_LEVEL_CAP && (area>=ROUTE53 || m.level<19));
            legal[m.species][m.level]=true;
        }
        for (int i=0;i<1024;i++) {
            PartyMon p;
            assert(roll(c,&p));
            validate(&p);
            validate(c.partner);
            assert(!!(p.bytes[PM_FORM]&PARTY_PINK)==(area==PINKAN));
            assert(!!(c.partner->bytes[PM_FORM]&PARTY_PINK)==(area==PINKAN));
            assert(legal[party_species(&p)][p.bytes[PM_LEVEL]]);
            assert(legal[party_species(c.partner)][c.partner->bytes[PM_LEVEL]]);
        }
    }
}
static void locations(void) {
    // The comments in the old landmark constants predate Altering Cave.
    // Check the actual index order and prevent crossing into the next map's
    // table when a town has only fishing or only water.
    const struct { unsigned landmark,grass,water,first,last; } source[]={
        [VALENCIA]={1,15,1,BD_BELLSPROUT_VALENCIA,BD_RATTATA},
        [ROUTE]={2,15,1,BD_BELLSPROUT_VALENCIA,BD_RATTATA},
        [NORTH]={2,15,1,BD_BELLSPROUT_VALENCIA,BD_RATTATA},
        [HANGAR]={2,0,0,0,0}, [TANGELO]={3,0,1,0,0},
        [ROUTE50]={5,15,1,BD_SENTRET,BD_RATTATA}, [ROUTE51]={6,15,1,BD_SENTRET,BD_ROCKRUFF_OWN_TEMPO},
        [JUNGLE]={7,15,5,BD_CATERPIE,BD_NINCADA}, [ROUTE52]={8,15,1,BD_MANKEY,BD_MANKEY},
        [MIKAN]={9,0,0,0,0}, [RANCH]={10,20,10,BD_MAREEP,BD_MILTANK},
        [THICKET]={11,20,0,BD_PANCHAM,BD_CHARCADET}, [ALTERING_CAVE]={4,7,0,BD_ZUBAT,BD_ZUBAT},
        [ROUTE53]={12,15,1,BD_SPINDA,BD_RATTATA}, [ROUTE54]={13,15,1,BD_SPINDA,BD_RATTATA},
        [MANDARIN]={14,0,0,0,0}, [ROUTE68_SOUTH]={58,0,5,0,0},
        [MILLSWEET]={57,0,0,0,0}, [SUNBURST]={16,0,1,0,0},
        [CRYSTAL_1F]={17,3,5,BD_CHINGLING,BD_NOIBAT}, [CRYSTAL_B1F]={17,3,5,BD_PSYDUCK,BD_SEEL},
        [CRYSTAL_GATE]={16,0,0,0,0}, [CRYSTAL_B2F]={17,0,0,0,0}, [CRYSTAL_TREASURE]={17,0,0,0,0},
        [ROUTE55]={18,15,1,BD_MAREEP,BD_TANGELA}, [ROUTE55_COVE]={18,15,0,BD_FLAAFFY,BD_TANGELA},
        [PINKAN]={19,15,0,BD_WEEDLE,BD_RHYHORN},
        [ROUTE56_WEST]={20,0,1,0,0}, [FUKUHARA]={21,15,1,BD_FLAAFFY,BD_TANGELA},
        [ROUTE56_EAST]={20,0,1,0,0}, [KINNOW]={22,0,0,0,0},
        [ROUTE57]={24,7,1,BD_PIKIPEK,BD_ROCKRUFF_OWN_TEMPO}, [OVALE]={25,7,0,BD_PIDGEY,BD_PINSIR},
        [GRAPEFRUITS]={28,6,1,BD_HOPPIP,BD_ROCKRUFF_OWN_TEMPO},
        [ROUTE58]={26,0,1,0,0}, [ROUTE58_EAST]={26,7,1,BD_VULPIX_ALOLA,BD_JYNX},
        [NAVEL]={27,7,0,BD_VULPIX_ALOLA,BD_JYNX}, [ROUTE59]={29,0,0,0,0},
        [MORO]={30,0,0,0,0}, [FUKUHARA_1F]={21,6,4,BD_KABUTO,BD_KABUTOPS},
        [FUKUHARA_TUNNEL]={21,0,0,0,0}, [FUKUHARA_2F]={21,0,0,0,0},
        [FUKUHARA_B1F]={21,6,4,BD_KABUTO,BD_KABUTOPS},
        [FUKUHARA_B2F]={21,6,4,BD_KABUTO,BD_KABUTOPS},
        [FUKUHARA_B3F]={21,6,4,BD_KABUTO,BD_KABUTOPS},
        [FUKUHARA_PAST]={21,0,0,0,0}, [FUKUHARA_2F_PAST]={21,0,0,0,0},
        [NAVEL_1F]={0}, [NAVEL_2F]={0}, [NAVEL_B1F]={0},
        [NAVEL_GYM]={27,0,0,0,0}
    };
    for (unsigned i=0;i<sizeof(source)/sizeof(*source);i++) {
        assert(encounter_landmark(i)==source[i].landmark);
        assert(bd_rate(i,IW_DAY)==source[i].grass && bd_water_rate(i,IW_DAY)==source[i].water);
        assert(bd_roll(i,IW_MORN,0).species==source[i].first);
        assert(bd_roll(i,IW_EVE,99).species==source[i].last);
        for (int w=0;w<2;w++) for (int l=0;l<2;l++) for (int k=0;k<100;k++) {
            BdEncounter a=bd_wild_roll(i,IW_EVE,w,l,k),z=bd_wild_roll(i,IW_NITE,w,l,k);
            assert(a.species==z.species && a.level==z.level);
        }
    }
    assert(encounter_landmark(ENCOUNTER_MIKAN_GYM)==9 && !encounter_landmark(-1));
    assert(!strcmp(encounter_met_name(encounter_landmark(ROUTE55)),"Route 55"));
    assert(!strcmp(encounter_met_name(encounter_dive_landmark()),"Underwater"));
    assert(!strcmp(encounter_met_name(39),"Yambera Village"));
    assert(!strcmp(encounter_met_name(57),"Millsweet Camp"));
    assert(!strcmp(encounter_met_name(0xfe),"Gift") && !strcmp(encounter_met_name(0xff),"Event"));
    for(unsigned i=0;i<256;i++) {
        const char *name=encounter_met_name(i);
        assert(name && *name && (!strcmp(name,"Unknown")==(!i || (i>=128 && i<254))));
    }
    assert(bd_roll(ROUTE51,IW_DAY,0).species==BD_ZIGZAGOON);
    assert(bd_roll(ROUTE51,IW_EVE,0).species==BD_RATTATA);
    assert(bd_water_roll(JUNGLE,IW_NITE,0).species==BD_WOOPER);
    assert(bd_water_roll(RANCH,IW_MORN,99).species==BD_CARVANHA);
    for(int k=0;k<4;k++) {
        assert(bd_water_roll(ROUTE56_WEST,k,0).species==BD_WAILMER);
        assert(bd_water_roll(ROUTE56_EAST,k,99).species==BD_MAREANIE);
        assert(bd_water_roll(ROUTE57,k,0).level==24);
        assert(bd_water_roll(GRAPEFRUITS,k,0).species==BD_WAILMER);
        assert(bd_water_roll(ROUTE58,k,0).species==BD_WINGULL);
        assert(bd_water_roll(ROUTE58_EAST,k,99).level==28);
        assert(bd_water_roll(FUKUHARA_B2F,k,99).species==BD_OMANYTE);
    }
    assert(!bd_water_rate(AREAS,IW_MORN) && !bd_rate(AREAS,IW_MORN));
}
static void cave(void) {
    EncounterContext c=setup(BD_BLAZE,6);
    c.area=ALTERING_CAVE;
    c.forced=true;
    PartyMon p,q;
    c.partner=&q;
    static const int pair[][2]={{BD_PINECO,BD_PINECO},{BD_HOUNDOUR,BD_HOUNDOUR},
        {BD_SMEARGLE,BD_SMEARGLE},{BD_MAREEP,BD_MAREEP},{BD_AIPOM,BD_TEDDIURSA},{BD_STANTLER,BD_HOUNDOUR}};
    assert(bd_cave_table(0)==ALTERING_CAVE && bd_cave_table(BAG_POTION)==ALTERING_CAVE);
    for (int i=0;i<6;i++) {
        c.swarm_block=BAG_GRASSY_BLOCK+i;
        int area=bd_cave_table(c.swarm_block);
        for (int t=0;t<4;t++) {
            c.period=t;
            assert(bd_rate(area,t)==8 && !bd_water_rate(area,t));
            BdEncounter first=bd_roll(area,t,0),last=bd_roll(area,t,99);
            assert(first.species==pair[i][0] && first.level==19);
            assert(last.species==pair[i][1] && last.level==29);
            for (int k=0;k<128;k++) {
                c.lure=k>=64;
                assert(roll(c,&p));
                for (int j=0;j<2;j++) {
                    const PartyMon *m=j?&q:&p;
                    assert(party_species(m)==pair[i][0] || party_species(m)==pair[i][1]);
                    assert(m->bytes[PM_LEVEL]>=19 && m->bytes[PM_LEVEL]<=29);
                    validate(m);
                }
            }
        }
    }
    c.area=ROUTE50;c.lure=false;
    assert(roll(c,&p) && p.bytes[PM_LEVEL]<7);
}

static void field_trainers(void) {
    const struct { int area,first,n; const char *names[7]; } rows[]={
        {ROUTE50,1,4,{"Donny","Javier","Rose","Ashton"}},
        {ROUTE51,8,3,{"Alex","Jebadiah","Maribelle"}},
        {JUNGLE,11,5,{"Mica","Hannah","Owen","Eric","Ryan"}},
        {ROUTE52,4,7,{"Dahlia","Maya","Zoey","Chad","Luke","Millie","Sandy"}},
        {ROUTE53,9,2,{"Tommy","Bobby"}},
        {ROUTE54,1,5,{"Kirk","Nora","Celine","Ryker","Marlin"}},
        {ROUTE55,5,4,{"Zack","Joseph","Lara","Minnie"}},
        {ROUTE56_WEST,1,7,{"Barry","Rondell","Stacey","Cindy","Wallace","Brent","Kevin"}},
        {ROUTE57,4,6,{"Marlene","Ivo","Reed","Finn","Nell","Pax"}},
        {OVALE,3,3,{"Amos","Hazel","Orin"}},
        {GRAPEFRUITS,15,1,{"Clementine"}},
        {ROUTE58,2,3,{"Cora","Wade","Hank"}},
        {ROUTE58_EAST,1,3,{"Lyra","Dane","Otis"}},
        {NAVEL_1F,1,1,{"Nils"}}, {NAVEL_2F,2,1,{"Faye"}},
        {NAVEL_B1F,1,2,{"Tess","Bryn"}},
        {NAVEL_GYM,2,5,{"Kit","Mina","Clive","Roan","Eira"}},
        {ENCOUNTER_MIKAN_GYM,5,6,{"Allie","Morgan","Yevon","Brad","Logan","Pike"}}
    };
    EncounterTrainer wide={.facing=3,.spin=6,.index=516,.object=9};
    assert(wide.index==516 && wide.facing==3 && wide.spin==6 && wide.object==9);
    bool seen[trainer_count()];
    memset(seen,0,sizeof(seen));
    unsigned n=999;
    assert(!encounter_trainers(VALENCIA,&n) && !n);
    assert(!encounter_trainers(AREAS,NULL) && !encounter_trainers(-1,NULL));
    for (unsigned i=0;i<sizeof(rows)/sizeof(*rows);i++) {
        const EncounterTrainer *list=encounter_trainers(rows[i].area,&n);
        assert(list && (int)n==rows[i].n);
        for (int j=0;j<(int)n;j++) {
            const EncounterTrainer *p=list+j;
            assert(p->index<trainer_count() && !seen[p->index] && p->object==rows[i].first+j);
            seen[p->index]=true;
            const Trainer *t=trainer_at(p->index);
            assert(t && !t->tournament && !strcmp(t->name,rows[i].names[j]));
            assert(p->facing<4 && p->spin<=6 && p->sight<=5);
            assert(p->periods==(!strcmp(t->name,"Ryan")?12:15));
            assert(!p->sight==(!strcmp(t->name,"Ryan") || !strcmp(t->name,"Ashton")));
            if (!strcmp(t->name,"Chad")) assert(p->spin==3 && p->x==16 && p->y==27);
            Party team;
            assert(trainer_party(p->index,&team,42) && team.count==t->count);
        }
    }
    static const char *const story[]={"Grunt","Tracey","Cross","Cissy","Brock","Prima","Tracey","Cross","Danny"};
    for (int i=0;i<ENCOUNTER_STORIES;i++) for (int hard=0;hard<2;hard++) {
        unsigned index=encounter_story(i,hard);
        const Trainer *t=trainer_at(index);
        assert(t && !seen[index] && !strcmp(t->name,story[i]));
        assert(t->challenge==(hard && (i==ENCOUNTER_CROSS || i==ENCOUNTER_CISSY || i>=ENCOUNTER_PRIMA)));
        Party team;
        assert(trainer_party(index,&team,42) && team.count==t->count);
        if(i==ENCOUNTER_FUKUHARA_TRACEY) {
            assert(t->id==2+hard && t->count==3 && t->level==24+2*hard);
            assert(party_species(&team.slot[2])==BD_FLAAFFY);
        } else if(i==ENCOUNTER_NAVEL_CROSS) {
            assert(t->id==3+hard && t->count==4 && t->level==28);
            assert(party_species(&team.slot[3])==BD_LYCANROC_MIDNIGHT);
        } else if(i==ENCOUNTER_DANNY) {
            assert(t->class_id==3 && t->id==1+hard && t->count==4+hard && t->level==33);
            assert(party_species(&team.slot[3+hard])==BD_NIDOQUEEN);
        }
    }
    assert(encounter_story(-1,false)==UINT16_MAX && encounter_story(ENCOUNTER_STORIES,true)==UINT16_MAX);
    assert(!trainer_at(encounter_story(-1,false)) && !trainer_at(encounter_story(ENCOUNTER_STORIES,true)));
}
static void near(int hits_count,int rolls,int target,int scale,int error) {
    // All percentages are sampled with a fixed seed and wide margins.
    int observed=hits_count*scale/rolls;
    if (observed<target-error || observed>target+error)
        fprintf(stderr,"got %d of %d (%d), expected %d +/- %d per %d\n",
                hits_count,rolls,observed,target,error,scale);
    assert(observed>=target-error && observed<=target+error);
}
static void rate(EncounterContext c,int target) {
    int actual=0;
    PartyMon p;
    for (int i=0;i<65536;i++) actual+=roll(c,&p);
    near(actual,65536,target*10,2560,target>10?18:5);
}
static void rates(void) {
    EncounterContext c=setup(BD_BLAZE,4);
    rate(c,38);
    c.water=true;
    rate(c,2);
    c.water=false;
    c.music=ENCOUNTER_MARCH;
    rate(c,76);
    c.music=ENCOUNTER_LULLABY;
    rate(c,19);
    c=setup(BD_ILLUMINATE,5);
    rate(c,76);
    c.lure=true;
    rate(c,152);
    party.slot[0].bytes[PM_HP]=party.slot[0].bytes[PM_HP+1]=0;
    PartyMon second=lead(BD_BLAZE,5);
    party_set_item(&second,BAG_PURE_INCENSE);
    assert(party_add(&party,&second));
    rate(c,76);
    party_set_item(&party.slot[0],BAG_CLEANSE_TAG);
    rate(c,76); // two party members cannot stack the same reduction
    party.slot[0].bytes[PM_FORM]|=PARTY_EGG;
    rate(c,38);
    // White Smoke shares the Stench branch and has no natural holder.
    c=setup(BD_STENCH,4);
    rate(c,19);
    c=setup(BD_ARENA_TRAP,4);
    rate(c,76);
    c=setup(BD_SAND_VEIL,4);
    rate(c,38);
    c.sandstorm=true;
    rate(c,19);
    c=setup(BD_INTIMIDATE,10);
    rate(c,19);
    c=setup(BD_KEEN_EYE,5);
    rate(c,38);
}
static void repel_and_lead(void) {
    EncounterContext c=setup(BD_BLAZE,5);
    c.forced=c.repel=true;
    PartyMon p;
    for (int i=0;i<500;i++) assert(!roll(c,&p));
    c.period=IW_NITE;
    int equal=0;
    for (int i=0;i<12000;i++) if (roll(c,&p)) {
        assert(p.bytes[PM_LEVEL]==5 && party_species(&p)==BD_RATTATA);
        equal++;
    }
    assert(equal>40);
    const int boost[]={BD_PRESSURE,BD_HUSTLE,BD_VITAL_SPIRIT};
    for (int i=0;i<3;i++) {
        c=setup(boost[i],1);
        party.slot[0].bytes[PM_HP]=party.slot[0].bytes[PM_HP+1]=0;
        PartyMon second=lead(BD_BLAZE,5);
        assert(party_add(&party,&second));
        c.forced=c.repel=true;
        int high=0;
        for (int j=0;j<12000;j++) if (roll(c,&p)) {
            assert(p.bytes[PM_LEVEL]==5);
            high++;
        }
        near(high,12000,50,1000,10);
    }
    const int filter[]={BD_FLASH_FIRE,BD_MAGNET_PULL,BD_STATIC};
    for (int i=0;i<3;i++) {
        c=setup(filter[i],5);
        c.forced=true;
        // No eligible species in the original daytime grass on Route 49.
        for (int j=0;j<512;j++) assert(roll(c,&p));
    }
}
static void traits(void) {
    EncounterContext c=setup(BD_SYNCHRONIZE,4);
    c.forced=true;
    int synced=0;
    PartyMon p;
    for (int i=0;i<16000;i++) {
        assert(roll(c,&p));
        validate(&p);
        synced+=read_mon(&p).nature==19;
    }
    near(synced,16000,520,1000,20);
    c=setup(BD_CUTE_CHARM,5);
    c.forced=true;
    party.slot[0].bytes[PM_FORM]|=PARTY_FEMALE;
    c.period=IW_NITE;
    int male=0,total=0;
    for (int i=0;i<32000;i++) {
        assert(roll(c,&p));
        int gender=bd_species(party_species(&p))->gender;
        bool female=(p.bytes[PM_FORM]&PARTY_FEMALE)!=0;
        if (gender==BD_GENDER_F100) assert(female);
        if (gender==BD_GENDER_F0) assert(!female);
        if (gender==BD_GENDER_F50) { total++; male+=!female; }
    }
    assert(total>15000);
    near(male,total,833,1000,20);
    const int abilities[]={BD_BLAZE,BD_COMPOUNDEYES,BD_SUPER_LUCK};
    for (int i=0;i<3;i++) {
        c=setup(abilities[i],5);
        c.forced=true;
        c.period=IW_NITE;
        int rats=0,common=0,rare=0;
        for (int j=0;j<48000;j++) {
            assert(roll(c,&p));
            if (party_species(&p)!=BD_RATTATA) continue;
            int item=read_mon(&p).item;
            assert(!item || item==BAG_DRASH_BERRY || item==BAG_SITRUS_BERRY);
            common+=item==BAG_DRASH_BERRY;
            rare+=item==BAG_SITRUS_BERRY;
            rats++;
        }
        near(rats,48000,16,100,2);
        near(common,rats,i?60:50,100,3);
        near(rare,rats,i?20:5,100,2);
    }
}
static void weather(void) {
    EncounterContext c=setup(BD_LIGHTNINGROD,4);
    PartyMon p,second;
    c.forced=c.thunderstorm=true;
    c.partner=&second;
    int electric=0,stars=0;
    bool star=false;
    c.starfall=&star;
    for (int i=0;i<20000;i++) {
        assert(roll(c,&p));
        assert(!star && party_species(&second));
        assert(p.bytes[PM_LEVEL]>=2 && p.bytes[PM_LEVEL]<=4);
        electric+=bd_species(party_species(&p))->type[0]==BD_ELECTRIC;
    }
    near(electric,20000,20,100,2);
    c.thunderstorm=false;
    c.shooting_stars=true;
    c.period=IW_NITE;
    c.water=true;
    c.lure=true;
    int rare=0;
    for (int i=0;i<20000;i++) {
        assert(roll(c,&p));
        if (star) {
            assert(!party_species(&second));
            assert(party_species(&p)==BD_STARYU || party_species(&p)==BD_STARMIE);
            rare+=party_species(&p)==BD_STARMIE;
            stars++;
        } else assert(party_species(&second));
    }
    near(stars,20000,20,100,2);
    near(rare,stars,5,100,2);
    c.period=IW_EVE;
    for (int i=0;i<256;i++) assert(roll(c,&p) && !star);
}
static void sweet_scent(void) {
    // A direct draw matches the unmodified map table even in a storm,
    // with Pressure, Repel and a partner. Lure still affects the slots.
    EncounterContext c=setup(BD_PRESSURE,95);
    PartyMon p,q;
    bool star=true;
    c.sweet_scent=c.shooting_stars=c.thunderstorm=true;
    c.period=IW_NITE;c.partner=&q;c.starfall=&star;
    for(int water=0;water<2;water++)for(int lure=0;lure<2;lure++) {
        c.water=water;c.lure=lure;c.repel=!lure;
        bool legal[BD_NUM_POKEMON+1][BD_LEVEL_CAP+1]={0};
        for(int i=0;i<100;i++) {
            BdEncounter e=bd_wild_roll(c.area,c.period,c.water,c.lure,i);
            assert(e.species && e.level<19);
            legal[e.species][e.level]=true;
        }
        for(int i=0;i<1024;i++) {
            assert(roll(c,&p) && !star);
            assert(p.bytes[PM_LEVEL]<19 && legal[party_species(&p)][p.bytes[PM_LEVEL]]);
            assert(q.bytes[PM_LEVEL]<19 && legal[party_species(&q)][q.bytes[PM_LEVEL]]);
        }
    }
    c.rod=BAG_GOOD_ROD;
    assert(!roll(c,&p));
    c.rod=0;c.tree=true;
    assert(!roll(c,&p));
    c.tree=false;c.area=ALTERING_CAVE;
    assert(!roll(c,&p)); // no water in the cave
}

static void rods(void) {
    EncounterContext c=setup(BD_BLAZE,5);
    PartyMon p,second;
    c.rod=BAG_BAMBOO_ROD;
    c.partner=&second;
    rate(c,128);
    c.lure=true;
    for (int i=0;i<2000;i++) assert(roll(c,&p) && !party_species(&second));
    c.repel=true;
    c.forced=true;
    assert(!roll(c,&p));
    c.repel=c.lure=false;
    for (int area=VALENCIA;area<=NORTH;area++) for (int period=0;period<4;period++)
    for (int rod=0;rod<3;rod++) {
        c.area=area;
        c.period=period;
        c.rod=BAG_BAMBOO_ROD+rod;
        int count[BD_NUM_POKEMON+1]={0};
        for (int i=0;i<8000;i++) {
            assert(roll(c,&p) && p.bytes[PM_LEVEL]==(10<<rod));
            validate(&p);
            count[party_species(&p)]++;
        }
        if (rod==0) {
            near(count[BD_TENTACOOL],8000,area==VALENCIA?85:70,100,3);
            near(count[BD_REMORAID],8000,15,100,3);
        } else {
            int timed=area==VALENCIA?BD_SHELLDER:period>=IW_NITE?BD_STARYU:BD_CORSOLA;
            near(count[timed],8000,rod==2?30:10,100,3);
            if (rod==2) near(count[area==VALENCIA?BD_LANTURN:BD_KINGLER],8000,10,100,3);
        }
    }
    c.fishing_chain=99;
    assert(roll(c,&p) && party_shiny(&p));
    c.fishing_chain=20;
    c.swarm_bonus=true;
    assert(bag_add(&bag,BAG_SHINY_CHARM,1));
    int shiny=0;
    for (int i=0;i<16000;i++) { assert(roll(c,&p)); shiny+=party_shiny(&p); }
    near(shiny,16000,113,1000,15);
}
static void shadows(void) {
    assert(!encounter_shadow(0,0).species && !encounter_shadow(SHADOW_SKY,100).species);
    for(unsigned i=0;i<100;i++) {
        BdEncounter air=encounter_shadow(SHADOW_SKY,i);
        BdEncounter sea=encounter_shadow(SHADOW_DEPTHS,i);
        assert(air.species==(i<60?BD_SPEAROW:i<90?BD_WINGULL:i<95?BD_SPEAROW:i<99?BD_WINGULL:BD_CHATOT));
        assert(air.level==(i<60?4:i<90?3:i<95?5:i<99?4:5));
        assert(sea.species==BD_REMORAID && sea.level==(i<60?15:i<90?16:i<95?15:i<99?16:17));
    }
    EncounterContext c=setup(BD_SYNCHRONIZE,60);
    PartyMon a={0},b={0};
    c.partner=&b;
    c.repel=true;c.lure=true;c.shadow=SHADOW_SKY;
    unsigned rare=0;
    for(int i=0;i<4000;i++) {
        assert(roll(c,&a) && !party_species(&b));
        rare+=party_species(&a)==BD_CHATOT;
        assert(party_species(&a)!=BD_SPEAROW || a.bytes[PM_LEVEL]==5);
    }
    assert(rare>125 && rare<275);
    c.shadow=SHADOW_DEPTHS;
    assert(!roll(c,&a));
    c.water=true;
    assert(roll(c,&a) && party_species(&a)==BD_REMORAID);
    c.area=NORTH;
    assert(!roll(c,&a));
    c.area=ROUTE;c.rod=BAG_GOOD_ROD;
    assert(!roll(c,&a));
}
static void field_fishing(void) {
    EncounterContext c=setup(BD_BLAZE,10);
    PartyMon p;
    c.forced=true;
    static const uint16_t rods[]={BAG_BAMBOO_ROD,BAG_GOOD_ROD,BAG_SUPER_ROD};
    const int areas[]={JUNGLE,RANCH,THICKET,MIKAN,TANGELO};
    for (int a=0;a<5;a++) for (int j=0;j<3;j++) {
        c.area=areas[a]; c.rod=rods[j];
        int count[BD_NUM_POKEMON+1]={0};
        for (int i=0;i<4096;i++) {
            c.period=i%4;
            assert(roll(c,&p) && p.bytes[PM_LEVEL]==(10<<j));
            ++count[party_species(&p)];
        }
        if (c.area==JUNGLE) {
            if (j<2) {
                assert(count[BD_CARVANHA]+count[BD_GOLDEEN]==4096);
                near(count[BD_CARVANHA],4096,j?55:85,100,4);
            } else {
                assert(count[BD_GOLDEEN]+count[BD_SHARPEDO]+count[BD_SEAKING]==4096);
                near(count[BD_SHARPEDO],4096,20,100,4);
                near(count[BD_SEAKING],4096,10,100,4);
            }
        } else if (c.area==RANCH || c.area==THICKET) {
            assert(count[BD_GOLDEEN]+count[BD_POLIWAG]==4096);
            near(count[BD_GOLDEEN],4096,!j?85:j==1?35:20,100,4);
        } else near(count[j==2?BD_LANTURN:!j?BD_TENTACOOL:BD_SHELLDER],4096,j?10:85,100,4);
    }
}

static void field_objects(void) {
    EncounterContext c=setup(BD_BLAZE,15);
    PartyMon p,q;
    c.partner=&q;
    c.area=JUNGLE;c.water=true;c.shadow=SHADOW_DEPTHS;
    for (int i=0;i<100;i++) {
        BdEncounter m=encounter_shadow_at(JUNGLE,SHADOW_DEPTHS,i);
        assert(m.species==(i<60 || (i>=90 && i<95)?BD_CARVANHA:BD_FINNEON));
        assert(m.level==(i<60?4:i<90?3:i<95?5:i<99?4:5));
        assert(!encounter_shadow_at(JUNGLE,SHADOW_SKY,i).species);
    }
    c.repel=true;
    assert(roll(c,&p) && !party_species(&q));
    assert(party_species(&p)==BD_CARVANHA || party_species(&p)==BD_FINNEON);
    c.rock=true;
    assert(!roll(c,&p));
    c.shadow=0; c.area=VALENCIA; c.water=false;
    assert(!roll(c,&p));
    c.repel=false;
    int found=0,rare=0;
    for (int i=0;i<4096;i++) if (roll(c,&p)) {
        int id=party_species(&p);
        assert(!party_species(&q) && !p.bytes[PM_STATUS] && p.bytes[PM_LEVEL]==15);
        assert(id==BD_KRABBY || id==BD_GEODUDE || id==BD_SHUCKLE);
        rare+=id==BD_SHUCKLE;
        found++;
    }
    near(found,4096,40,100,4);
    near(rare,found,10,100,4);
    c.lure=true;
    for (int i=0;i<256;i++) assert(roll(c,&p));
    c.area=ROUTE;
    assert(!roll(c,&p)); // Valencia is the only RockMonMaps entry here
    c.tree=true;
    assert(!roll(c,&p));
    c.lure=false;c.rock=false;
    found=0;
    for (int i=0;i<4096;i++) found+=roll(c,&p);
    near(found,4096,80,100,4);
    c.lure=true;c.repel=true;
    assert(!roll(c,&p));
    c.repel=false;
    const int areas[]={ROUTE,VALENCIA,THICKET};
    const int rare_tree[]={BD_EXEGGCUTE,BD_MUNCHLAX,BD_LICKITUNG};
    for (int j=0;j<3;j++) {
        c.area=areas[j];
        rare=0;
        for (int i=0;i<4096;i++) {
            c.period=i%4;
            assert(roll(c,&p));
            int id=party_species(&p);
            assert(!party_species(&q) && p.bytes[PM_LEVEL]==10);
            assert(id==BD_SPINARAK || id==BD_LEDYBA || id==BD_AIPOM || id==rare_tree[j]);
            bool sleep=c.period<IW_NITE?id==BD_SPINARAK:
                id==BD_LEDYBA || id==BD_AIPOM || id==BD_EXEGGCUTE;
            assert(p.bytes[PM_STATUS]==(sleep?7:0));
            rare+=id==rare_tree[j];
        }
        near(rare,4096,7,100,2);
    }
    c.area=ALTERING_CAVE;
    assert(!roll(c,&p));
}

static void eastern_triggers(void) {
    EncounterContext c=setup(BD_BLAZE,12);
    PartyMon p;
    c.forced=true;
    c.rod=BAG_SUPER_ROD;
    for(c.area=ROUTE56_WEST;c.area<AREAS;c.area++)
        assert(roll(c,&p)==(c.area<=ROUTE56_EAST));
    c.rod=0;
    assert(encounter_shadow_at(FUKUHARA,SHADOW_SKY,99).species==BD_CHATOT);
    assert(encounter_shadow_at(ROUTE56_EAST,SHADOW_DEPTHS,0).species==BD_CARVANHA);
    assert(encounter_shadow_at(GRAPEFRUITS,SHADOW_DEPTHS,99).species==BD_FINNEON);
    c.tree=true;
    c.area=NAVEL;
    int pineco=0,heracross=0;
    for(int i=0;i<4096;i++) {
        assert(roll(c,&p));
        int id=party_species(&p);
        assert(id==BD_PINECO || id==BD_HERACROSS || id==BD_TEDDIURSA);
        pineco+=id==BD_PINECO;
        heracross+=id==BD_HERACROSS;
    }
    near(pineco,4096,70,100,4);
    near(heracross,4096,20,100,4);
    c.tree=false;
    c.submerged=true;
    assert(encounter_dive_landmark()==127 && bd_dive_table(ROUTE55)==bd_reef_table());
    for(c.area=0;c.area<AREAS;c.area++) {
        int area=bd_dive_table(c.area);
        bool valid=c.area==ROUTE55 || c.area==ROUTE56_WEST || c.area==GRAPEFRUITS || c.area==ROUTE58;
        assert((area>=0)==valid);
        assert(roll(c,&p)==valid);
        if(!valid)continue;
        for(int k=0;k<4;k++) {
            assert(bd_rate(area,k)==7 && !bd_water_rate(area,k));
            assert(bd_roll(area,k,0).species==BD_SHELLDER);
            assert(bd_roll(area,k,99).species==BD_RELICANTH);
        }
        c.rock=true;
        if(c.area==GRAPEFRUITS || c.area==ROUTE58) {
            int rare=0;
            for(int i=0;i<4096;i++) {
                assert(roll(c,&p) && p.bytes[PM_LEVEL]==15);
                assert(party_species(&p)==BD_KRABBY || party_species(&p)==BD_STUNFISK);
                rare+=party_species(&p)==BD_STUNFISK;
            }
            near(rare,4096,5,100,2);
        } else assert(!roll(c,&p));
        c.rock=false;
    }
}

static unsigned habitat_at(uint16_t species,int area,int period) {
    EncounterHabitat row;
    FieldVisits one={0};
    field_visit(&one,area);
    if(!encounter_habitats(species,period,&one,&row,1))return 0;
    assert(row.area==area && row.methods);
    return row.methods;
}

static void habitats(void) {
    EncounterHabitat list[AREAS];
    FieldVisits all={0};
    for(int i=0;i<AREAS;i++)field_visit(&all,i);
    assert(!encounter_habitats(0,IW_DAY,&all,list,AREAS));
    assert(!encounter_habitats(UINT16_MAX,IW_DAY,&all,list,AREAS));
    assert(!encounter_habitats(BD_TENTACOOL,-2,&all,list,AREAS));
    assert(!encounter_habitats(BD_TENTACOOL,IW_EVE+1,&all,list,AREAS));
    assert(!encounter_habitats(BD_TENTACOOL,IW_DAY,0,list,AREAS));
    assert(!encounter_habitats(BD_TENTACOOL,IW_DAY,&all,NULL,AREAS));
    list[0].area=list[1].area=UINT8_MAX;
    assert(!encounter_habitats(BD_TENTACOOL,IW_DAY,&all,list,0) && list[0].area==UINT8_MAX);
    assert(encounter_habitats(BD_TENTACOOL,IW_DAY,&all,list,1)==1);
    assert(list[0].area==VALENCIA && list[0].methods==(HABITAT_FISH|HABITAT_SURF));
    assert(list[1].area==UINT8_MAX);

    // The same family can have different habitats. A known base form
    // must never disclose a regional variant, or vice versa.
    assert(habitat_at(BD_BELLSPROUT_VALENCIA,VALENCIA,IW_MORN)==HABITAT_GRASS);
    assert(!habitat_at(BD_BELLSPROUT,VALENCIA,-1));
    assert(!habitat_at(BD_BELLSPROUT_VALENCIA,VALENCIA,IW_NITE));
    assert(habitat_at(BD_VULPIX_ALOLA,NAVEL,IW_DAY)==HABITAT_GRASS);
    assert(!habitat_at(BD_VULPIX,NAVEL,-1));
    assert(!habitat_at(BD_SNEASEL,NAVEL,IW_DAY));
    assert(habitat_at(BD_SNEASEL,NAVEL,IW_EVE)==HABITAT_GRASS);
    assert(!encounter_habitats(BD_PIKACHU_PARTNER,-1,&all,list,AREAS));

    // Rods follow the actual shore and day/night substitutions. No Surf
    // table is needed. The Millsweet minigame is separate from normal rods.
    assert(habitat_at(BD_STARYU,ROUTE,IW_EVE)==HABITAT_FISH);
    assert(!habitat_at(BD_STARYU,ROUTE,IW_DAY));
    assert(habitat_at(BD_CORSOLA,ROUTE,IW_DAY)==HABITAT_FISH);
    assert(!habitat_at(BD_CORSOLA,ROUTE,IW_NITE));
    assert(habitat_at(BD_GOLDEEN,THICKET,-1)==HABITAT_FISH);
    assert(habitat_at(BD_TENTACOOL,MIKAN,-1)==HABITAT_FISH);
    assert(habitat_at(BD_MAGIKARP,MILLSWEET,-1)==(HABITAT_POND|HABITAT_FISH));
    assert(habitat_at(BD_FEEBAS,MILLSWEET,-1)==HABITAT_POND);
    assert(habitat_at(BD_GYARADOS,MILLSWEET,-1)==HABITAT_FISH);
    assert(!habitat_at(BD_TENTACOOL,ALTERING_CAVE,-1));
    assert(!habitat_at(BD_TENTACOOL,CRYSTAL_GATE,-1));
    assert(!habitat_at(BD_TENTACOOL,CRYSTAL_TREASURE,-1));
    assert(!habitat_at(BD_OMANYTE,FUKUHARA_1F,-1));
    assert(habitat_at(BD_OMANYTE,FUKUHARA_B2F,-1)==HABITAT_SURF);

    assert(habitat_at(BD_CHATOT,FUKUHARA,-1)==HABITAT_SKY);
    assert(habitat_at(BD_FINNEON,GRAPEFRUITS,-1)==HABITAT_DEPTHS);
    assert(habitat_at(BD_HERACROSS,NAVEL,-1)==HABITAT_TREE);
    assert(!habitat_at(BD_MUNCHLAX,VALENCIA,-1) && !habitat_at(BD_SHUCKLE,VALENCIA,-1));
    assert(habitat_at(BD_SMEARGLE,ALTERING_CAVE,-1)==HABITAT_GRASS);
    assert(habitat_at(BD_CHANSEY,PINKAN,-1)==HABITAT_GRASS);
    assert(habitat_at(BD_RELICANTH,ROUTE55,-1)==HABITAT_DIVE);
    assert(habitat_at(BD_STUNFISK,ROUTE58,-1)==HABITAT_DIVE_ROCK);
    assert(!habitat_at(BD_STUNFISK,ROUTE56_WEST,-1));

    // All forms, both halves of the travel bitmap. The union must have
    // exactly the same methods as three separate queries on visited maps.
    FieldVisits visited={{UINT64_C(0x5a5a5a5aa5a5a5a5)}};
    for(int species=1;species<=BD_NUM_POKEMON;species++) {
        unsigned expected[AREAS]={0},night[AREAS]={0};
        for(int t=IW_MORN;t<=IW_NITE;t++) {
            unsigned n=encounter_habitats(species,t,&all,list,AREAS);
            for(unsigned i=0;i<n;i++) {
                int area=list[i].area;
                assert(area<AREAS && list[i].methods && (!i || list[i-1].area<area));
                assert(area!=HANGAR && area!=KINNOW && area!=NAVEL_GYM && area!=MORO);
                if(field_visited(&visited,area))expected[area]|=list[i].methods;
                if(t==IW_NITE)night[area]=list[i].methods;
            }
        }
        unsigned n=encounter_habitats(species,-1,&visited,list,AREAS);
        for(unsigned i=0;i<n;i++) {
            int area=list[i].area;
            assert(area<AREAS && list[i].methods && list[i].methods==expected[area]);
            expected[area]=0;
        }
        n=encounter_habitats(species,IW_EVE,&all,list,AREAS);
        for(unsigned i=0;i<n;i++) {
            int area=list[i].area;
            assert(area<AREAS && list[i].methods && list[i].methods==night[area]);
            night[area]=0;
        }
        for(int i=0;i<AREAS;i++)assert(!expected[i] && !night[i]);
    }
    printf("Habitat lookup: %d exact species and forms across %d campaign areas\n",BD_NUM_POKEMON,AREAS);
}

int main(void) {
    habitats();
    validation();
    shadows();
    native_tables();
    rates();
    repel_and_lead();
    traits();
    weather();
    sweet_scent();
    rods();
    locations();
    cave();
    field_trainers();
    field_fishing();
    field_objects();
    eastern_triggers();
    puts("Verified 68 trainer objects, 15 story teams, swarms, trees, rocks, shadows, rods and kelp through Moro");
    printf("Encounter checks passed, %u attempts and %u generated leads\n",attempts,hits);
    return 0;
}
