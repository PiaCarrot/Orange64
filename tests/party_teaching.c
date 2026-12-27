// Check GBC compatibility at the point a lesson or evolution is committed.
#include "adventure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Adventure a;
static Game g;

static void reset(void) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,89);
    a.dex=a.mom=a.prima=a.quick=true;
    g.dialog=-1;
    bag_init(&a.bag);
}

// Only the locked slot varies by lesson. None of the three ordinary moves
// are TM, HM or tutor moves. Distinct PP Up bits expose collateral updates.
static Party setup(uint16_t species,uint16_t locked) {
    Party team;
    party_init(&team);
    PartyMon mon;
    assert(party_generate(&mon,species,37,173));
    BattleMon m;
    party_read(&mon,&m);
    m.item=BAG_EVERSTONE;
    m.move[0]=locked;
    m.move[1]=BD_TACKLE;
    m.move[2]=BD_GROWL;
    m.move[3]=BD_SCRATCH;
    for(int i=0;i<4;i++)m.pp[i]=i+1;
    party_write(&mon,&m);
    for(int i=0;i<4;i++)mon.bytes[PM_PP+i]|=(1+i%3)<<6;
    mon.bytes[PM_HAPPINESS]=70;
    assert(party_add(&team,&mon));
    return team;
}

static void check_lesson(const Party *before,uint16_t move,bool hm) {
    const PartyMon *m=party_peek(&a.party,0),*old=party_peek(before,0);
    assert(party_species(m)==party_species(old) && party_item(m)==BAG_EVERSTONE);
    assert(m->bytes[PM_HAPPINESS]==(hm?70:71));
    for(int i=0;i<3;i++) {
        assert(party_move_id(m,i)==party_move_id(old,i));
        assert(m->bytes[PM_PP+i]==old->bytes[PM_PP+i]);
    }
    assert(party_move_id(m,3)==move && m->bytes[PM_PP+3]==bd_move(move)->pp);
}

#define PACK(...) pack_update(&a.pack,&(MenuInput){__VA_ARGS__})
#define OK() PACK(.ok=true)
#define BACK() PACK(.back=true)

static void machine_list(uint16_t id) {
    pack_init(&a.pack,&a.party,&a.bag);
    pack_open(&a.pack,NULL,true);
    assert(pack_item(&a.pack)==id);
    OK();OK();
    assert(a.pack.screen==PACK_TEACH && a.pack.machine==id);
}

static Party vacancy(Party team) {
    BattleMon m;
    party_read(&team.slot[0],&m);
    m.move[3]=m.pp[3]=0;
    party_write(&team.slot[0],&m);
    party_reconcile(&team);
    return team;
}

static void machines(void) {
    // Number of set bits per column of BaseData1..5 and FormsBaseData in
    // the original 552-row tmhm array, machine order from item_constants.asm.
    static const unsigned expected[]={
        144,33,163,103,132,109,125,50,58,137,381,162,187,178,300,167,
        530,364,104,149,84,157,215,173,155,185,49,225,137,201,194,475,
        138,149,135,119,133,124,181,175,125,525,39,530,470,280,64,71,
        87,46,70,123,95,64,73,218,103,504,81,66,79,21,85,51,100,164,
        56,299,59,193,108,66,160,63,151,87,158,55,98,177,54,523,199,
        100,121,147,484,34,76,532,51,69, // TM01..92
        153,55,149,222,125,251,90,76,83  // HM01..09
    };
    _Static_assert(sizeof expected/sizeof *expected==BAG_TM_SIZE,"All machines");
    Pack *p=&a.pack;
    unsigned learned=0;
    for(unsigned i=0;i<BAG_TM_SIZE;i++) {
        uint16_t id=BAG_TM_FOCUS_PUNCH+i,move=bd_tm_move(id);
        assert(move && bd_hm_move(move)==(i>=BD_NUM_TMS));
        assert(!bag_item(id)->can_hold);
        bag_init(&a.bag);
        assert(bag_add(&a.bag,id,1));
        const Bag original=a.bag;
        unsigned used=0;
        for(unsigned s=1;s<=BD_NUM_POKEMON;s++) {
            Party before=setup(s,move==BD_CUT?BD_FLY:BD_CUT);
            a.party=before;
            machine_list(id);
            OK();
            if(!bd_can_learn_tm(s,move)) {
                assert(p->screen==PACK_TEACH && p->notice);
                assert(!memcmp(&a.party,&before,sizeof before));
            } else {
                assert(p->screen==PACK_COMPARE && p->move==1);
                PACK(.y=-1,.ok=true); // protected HM
                assert(p->screen==PACK_COMPARE && p->notice && !p->move);
                OK();
                PACK(.y=-1,.ok=true);
                assert(p->screen==PACK_FORGET && p->choice==1 && p->move==3);
                OK(); // default No
                assert(p->screen==PACK_COMPARE);
                OK();BACK();BACK();BACK();
                assert(p->screen==PACK_LIST && !memcmp(&a.party,&before,sizeof before));
                assert(!memcmp(&a.bag,&original,sizeof original));
                OK();OK();OK();
                PACK(.y=1);PACK(.y=1,.ok=true);
                assert(p->screen==PACK_FORGET && p->move==3);
                PACK(.x=-1);OK();
                assert(p->screen==PACK_LIST && p->notice);
                check_lesson(&before,move,i>=BD_NUM_TMS);
                Party after=a.party;
                OK();OK();OK();OK();
                assert(p->screen==PACK_TEACH && p->notice);
                assert(!memcmp(&a.party,&after,sizeof after));
                // A vacant slot needs confirmation but no deletion prompt.
                a.party=vacancy(before);
                machine_list(id);
                OK();
                assert(p->screen==PACK_COMPARE && p->move==3);
                BACK();
                assert(p->screen==PACK_TEACH && !party_move_id(&a.party.slot[0],3));
                OK();OK();
                assert(p->screen==PACK_LIST && p->notice);
                check_lesson(&before,move,i>=BD_NUM_TMS);
                used++;
            }
            assert(!memcmp(&a.bag,&original,sizeof original));
        }
        assert(used==expected[i]);
        learned+=used;
    }
    printf("Machine menus covered %u replacements and %u refusals. All %d discs retained.\n",
           learned,BD_NUM_POKEMON*BAG_TM_SIZE-learned,BAG_TM_SIZE);
}

#define TRAIN(...) records_update(&a,&g,(Controls){0},(MenuInput){__VA_ARGS__},1.f/30)
static void tutor_page(const Party *team) {
    a.party=*team;
    a.mode=PLAY_FIELD;
    a.notice=NULL;
    records_open(&a,&g);
    TRAIN(.y=-1,.ok=true);
    assert(a.records.screen==RECORD_TRAINING && a.records.menu==TRAIN_HOME);
    TRAIN(.y=1,.ok=true);
}

static void tutors(void) {
    // Three MoveTutor choices and fourteen add_mt entries. Several flags
    // have no recipients at all in IslandWalker's original BaseData.
    const unsigned counts[]={135,173,187,43,43,43,0,0,0,13,0,0,0,0,0,59,126};
    unsigned actual[BD_TUTOR_COUNT]={0},taught=0;
    _Static_assert(sizeof counts/sizeof *counts==BD_TUTOR_COUNT,"All tutors");
    Records *r=&a.records;
    a.practice.field_test=true;
    bag_init(&a.bag);
    assert(bag_add(&a.bag,BAG_HEART_SCALE,2));
    const Bag original=a.bag;
    for(unsigned s=1;s<=BD_NUM_POKEMON;s++) {
        Party full=setup(s,BD_CUT);
        tutor_page(&full);
        TrainingList list=training_options(&a);
        int row=0;
        for(unsigned i=0;i<BD_TUTOR_COUNT;i++) {
            uint16_t move=bd_tutor_move(i);
            if(!bd_can_learn_tm(s,move))continue;
            assert(row<list.count && list.id[row]==move);
            for(int slot=0;slot<2;slot++) {
                Party before=slot?full:vacancy(full);
                tutor_page(&before);
                assert(r->menu==TRAIN_TUTOR && !a.notice);
                for(int j=0;j<row;j++)TRAIN(.y=1);
                assert(r->row==row);
                TRAIN(.ok=true);
                if(slot) {
                    assert(r->action==RECORD_REPLACE && !r->source);
                    TRAIN(.ok=true);
                    assert(a.notice && r->action==RECORD_REPLACE);
                    a.notice=NULL;
                    TRAIN(.y=-1,.ok=true);
                    assert(r->source==3);
                }
                assert(r->action==RECORD_CONFIRM);
                TRAIN(.back=true);
                if(slot)TRAIN(.back=true);
                assert(!r->action && r->row==row && r->menu==TRAIN_TUTOR);
                assert(!memcmp(&a.party,&before,sizeof before));
                assert(!memcmp(&a.bag,&original,sizeof original));
                TRAIN(.ok=true);
                if(slot)TRAIN(.y=-1,.ok=true);
                TRAIN(.ok=true);
                assert(r->menu==TRAIN_HOME && a.notice);
                check_lesson(&before,move,false);
                assert(!bag_can_tutor(&a.party.slot[0],move));
                assert(!memcmp(&a.bag,&original,sizeof original));
            }
            row++;
            actual[i]++;
            taught++;
        }
        if(row)assert(list.count==row);
        else assert(r->menu==TRAIN_HOME && a.notice && !memcmp(&a.party,&full,sizeof full));
    }
    for(unsigned i=0;i<BD_TUTOR_COUNT;i++)assert(actual[i]==counts[i]);
    printf("Tutor menus covered %u compatible pairs with full and open movesets.\n",taught);
}

static void variants(bool rows) {
    // Compatibility is per form. An additional field ride does not let the
    // holder permanently learn a battle move outside the original bitset.
    assert(!bd_can_learn_tm(BD_EEVEE,BD_SURF) && bd_can_learn_tm(BD_EEVEE_PARTNER,BD_SURF));
    assert(!bd_can_learn_tm(BD_CORSOLA,BD_DIVE) && bd_can_learn_tm(BD_CORSOLA_GALAR,BD_DIVE));
    assert(!bd_can_learn_tm(BD_SLOWKING,BD_DIVE) && bd_can_learn_tm(BD_SLOWKING_GALAR,BD_DIVE));
    static const uint16_t riders[]={BD_PIKACHU,BD_PIKACHU_PARTNER,BD_EEVEE_PARTNER,BD_GHOLDENGO};
    for(unsigned i=0;i<sizeof riders/sizeof *riders;i++) {
        unsigned move=riders[i]==BD_GHOLDENGO?BD_SURF:BD_FLY;
        unsigned item=bag_field_disc(move);
        if(rows)printf("F %u %u\n",move,riders[i]);
        Party before=setup(riders[i],BD_CUT);
        a.party=before;
        bag_init(&a.bag);
        assert(bag_add(&a.bag,item,1));
        assert(bag_ride_user(&a.bag,&a.party.slot[0],move));
        machine_list(item);
        OK();
        assert(a.pack.screen==PACK_TEACH && a.pack.notice);
        assert(!memcmp(&a.party,&before,sizeof before) && bag_quantity(&a.bag,item)==1);
    }
}

#define FIELD(...) adventure_update(&a,&g,(Controls){__VA_ARGS__},.10f)
#define A() FIELD(.action=true)
#define B() FIELD(.cancel=true)

static void select_stack(uint16_t id,int row,bool give) {
    Pack *p=&a.pack;
    pack_open(p,NULL,true);
    p->pocket=bag_item(id)->pocket;
    p->row[p->pocket]=row;
    assert(pack_item(p)==id);
    A();
    assert(p->screen==PACK_ACTION);
    if(give) {
        const char *labels[PACK_CHOICES];
        assert(pack_choices(p,labels)>=2 && !strcmp(labels[1],"Give"));
        p->choice=1;
    }
    A();
    assert(p->screen==(give?PACK_GIVE:PACK_USE));
    A();
}

static void finish_growth(bool stop) {
    bool cancelled=false;
    for(int i=0;i<500 && a.mode==PLAY_GROWTH;i++) {
        if(a.growth.screen==GROW_LOOK && stop) {
            B();
            assert(a.growth.screen==GROW_STOPPED);
            cancelled=true;
        } else if(a.growth.screen==GROW_NAME || a.growth.screen==GROW_OFFER)B();
        else A();
    }
    assert(a.mode==PLAY_FIELD && cancelled==stop);
}

static void no_evolution(uint16_t id) {
    Party before=a.party;
    Bag stock=a.bag;
    select_stack(id,1,false);
    assert(a.mode==PLAY_FIELD && a.pack.notice);
    assert(!memcmp(&before,&a.party,sizeof before) && !memcmp(&stock,&a.bag,sizeof stock));
}

static void clock_at(bool night) {
    g.clock.source=night?22*3600:LOCAL_NOON;
    g.clock.offset=0;
    assert(island_period(&g.clock)==(night?IW_NITE:IW_DAY));
}

static void stone(uint16_t species,const BdEvolution *e) {
    reset();
    clock_at(false);
    uint16_t item=e->param;
    assert(bag_item(item)->effect==BAG_FX_EVO_STONE && bag_add(&a.bag,item,100));
    a.party=setup(species,BD_CUT);
    PartyMon *raw=a.party.slot;
    if(e->method==BD_EVOLVE_ITEM_MOVE_TYPE) {
        // Teach Pikachu Surf while it knows a Psychic-type move. The same
        // Thunder Stone without the combination takes the standard branch.
        assert(species==BD_PIKACHU && e->species==BD_RAICHU_ALOLA);
        BattleMon m;
        party_read(raw,&m);
        m.move[1]=BD_AGILITY;
        m.pp[1]=bd_move(BD_AGILITY)->pp;
        party_write(raw,&m);
        assert(bag_add(&a.bag,BAG_HM_SURF,1));
        assert(bag_use(&a.bag,BAG_HM_SURF,raw,2));
        assert(party_move_id(raw,2)==BD_SURF);
    }
    // The female Dawn Stone record has no landmark in macros/evolve.asm.
    // Follow the record and DetermineEvolutionItemResults when testing Snorunt.
    if(e->method==BD_EVOLVE_ITEM_MALE || e->method==BD_EVOLVE_ITEM_FEMALE) {
        if(species==BD_SNORUNT)assert(item==BAG_DAWN_STONE && e->species==BD_FROSLASS);
        raw->bytes[PM_FORM]&=~PARTY_FEMALE;
        if(e->method==BD_EVOLVE_ITEM_MALE)raw->bytes[PM_FORM]|=PARTY_FEMALE;
        party_set_item(raw,BAG_NONE);
        no_evolution(item);
        raw->bytes[PM_FORM]^=PARTY_FEMALE;
    }
    if(e->method==BD_EVOLVE_ITEM_TIME) {
        party_set_item(raw,BAG_NONE);
        no_evolution(item);
        clock_at(true);
    }
    party_set_item(raw,BAG_EVERSTONE);
    no_evolution(item);
    party_set_item(raw,BAG_ORAN_BERRY);
    raw->bytes[PM_FORM]|=PARTY_EGG;
    no_evolution(item);
    raw->bytes[PM_FORM]&=~PARTY_EGG;
    party_reconcile(&a.party);
    Bag stock=a.bag;
    select_stack(item,1,false);
    assert(a.mode==PLAY_GROWTH && a.growth.target==e->species);
    assert(a.growth.context.item_row==2 && !memcmp(&stock,&a.bag,sizeof stock));
    B();B(); // No cancellation once a compatible stone was accepted.
    finish_growth(false);
    assert(party_species(raw)==e->species && party_item(raw)==BAG_ORAN_BERRY);
    assert(bag_remove_stack(&stock,bag_item(item)->pocket,1,1));
    assert(!memcmp(&stock,&a.bag,sizeof stock));
}

static void held_evolution(uint16_t species,const BdEvolution *e) {
    reset();
    a.party=setup(species,BD_CUT);
    PartyMon *raw=a.party.slot;
    party_set_item(raw,BAG_NONE);
    uint16_t item=e->param;
    assert(bag_add(&a.bag,item,100));
    no_evolution(item); // Give, then gain a level at the right time of day.
    select_stack(item,1,true);
    assert(party_item(raw)==item && bag_quantity(&a.bag,item)==99);
    assert(bag_add(&a.bag,BAG_RARE_CANDY,3));
    for(int pass=0;pass<3;pass++) {
        bool night=(e->extra&BD_NITE)!=0;
        clock_at(pass?night:!night);
        select_stack(BAG_RARE_CANDY,0,false);
        if(a.pack.screen==PACK_QUANTITY)A();
        assert(a.mode==PLAY_GROWTH && a.growth.screen==GROW_LEVEL);
        finish_growth(pass==1); // Wrong time, B during evolution, then success.
        assert(party_species(raw)==(pass==2?e->species:species));
        assert(party_item(raw)==(pass==2?BAG_NONE:item));
        assert(bag_quantity(&a.bag,BAG_RARE_CANDY)==2-pass && bag_quantity(&a.bag,item)==99);
    }
}

// Trade is a rules-level check. No link session is required. A required
// item must be on this member, and the Bag is never charged a second time.
static void trade(uint16_t species,const BdEvolution *e) {
    Party team=setup(species,BD_CUT);
    PartyMon *m=team.slot;
    bool needs=e->param!=UINT16_MAX;
    uint16_t gift=needs?e->param:BAG_ORAN_BERRY;
    Bag stock;
    bag_init(&stock);
    assert(bag_add(&stock,gift,2));
    GrowthContext ctx={.bag=&stock,.trade=true};
    assert(!growth_evolution(&team,0,&ctx)); // Everstone
    if(needs) {
        party_set_item(m,BAG_NONE);
        assert(!growth_evolution(&team,0,&ctx));
        party_set_item(m,BAG_ORAN_BERRY);
        assert(!growth_apply(&team,0,e->species,&ctx));
        assert(party_species(m)==species && party_item(m)==BAG_ORAN_BERRY);
    }
    party_set_item(m,gift);
    assert(growth_evolution(&team,0,&ctx)==e->species);
    assert(growth_apply(&team,0,e->species,&ctx));
    assert(party_species(m)==e->species && party_item(m)==(needs?BAG_NONE:gift));
    assert(bag_quantity(&stock,gift)==2);
}

static void evolution_items(bool dump) {
    unsigned direct=0,held=0,trades=0;
    for(unsigned species=1;species<=BD_NUM_POKEMON;species++) {
        unsigned count;
        const BdEvolution *rows=bd_evolutions(species,&count);
        for(unsigned k=0;k<count;k++) {
            const BdEvolution *e=rows+k;
            switch(e->method) {
            case BD_EVOLVE_ITEM:case BD_EVOLVE_ITEM_TIME:case BD_EVOLVE_ITEM_MOVE_TYPE:
            case BD_EVOLVE_ITEM_MALE:case BD_EVOLVE_ITEM_FEMALE:
                if(!dump)stone(species,e);
                direct++;
                break;
            case BD_EVOLVE_HOLD:
                if(!dump)held_evolution(species,e);
                held++;
                break;
            case BD_EVOLVE_TRADE:
                if(!dump)trade(species,e);
                trades++;
                break;
            default:continue;
            }
            if(dump)printf("E %u %u %u %u %u %u\n",species,e->method,e->param,e->extra,e->other,e->species);
        }
    }
    assert(direct==64 && held==4 && trades==12);
    if(!dump)puts("All 64 active item evolutions, four timed held-item branches and 12 trade rules passed.");
}

#include "teaching_compare.inc"

int main(int argc,char **argv) {
    if(argc==2 && !strcmp(argv[1],"--rows"))return teaching_rows();
    if(argc!=1)return 2;
    reset();
    machines();
    tutors();
    variants(false);
    evolution_items(false);
    adventure_free(&a);
    return 0;
}
