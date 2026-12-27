// Host fixture generator for medicine_probe.py. Use the field and battle
// entry points directly. The cartridge emulator sees starting state only.
#include "../src/battle.c"
#include <assert.h>

enum { FIELD_USE, ACTIVE_USE, BENCH_USE };
enum { CONFUSED=1, EMBARGOED=2, FOCUSED=4, MISTED=8, HEAL_BLOCKED=16 };
#define COUNT_ROWS(a) (int)(sizeof(a)/sizeof(*(a)))

static void medicine_row(const char *kind,int item,int mode,int hp,int max_hp,int status,
                         int flags,int ability_id,int stage,int slot,const uint8_t *pp) {
    Bag bag;
    Party party;
    Battle b;
    bag_init(&bag);
    party_init(&party);
    battle_init(&b,&party,&bag,1);
    assert(bag_add(&bag,item,2));
    int target=mode==BENCH_USE;
    BattleMon mon={.species=BD_CHARMANDER,.level=50,.hp=hp,.max_hp=max_hp,.status=status,
                   .move={BD_TACKLE,BD_HYPER_BEAM,BD_SPLASH,BD_SKETCH}};
    PartyMon raw={0};
    party_write(&raw,&mon);
    raw.bytes[PM_HAPPINESS]=100;
    for (int i=0;i<4;i++) raw.bytes[PM_PP+i]=pp?pp[i]:1;
    if (target) {
        BattleMon active=mon;
        active.hp=active.max_hp=100;
        active.status=0;
        PartyMon other={0};
        party_write(&other,&active);
        other.bytes[PM_HAPPINESS]=100;
        for (int i=0;i<4;i++) other.bytes[PM_PP+i]=raw.bytes[PM_PP+i];
        assert(party_add(&party,&other));
    }
    assert(party_add(&party,&raw));
    PartyMon *p=&party.slot[target];
    b.trainer=true;
    b.index[0]=b.index[1]=0;
    b.index[2]=b.index[3]=BATTLE_NO_SLOT;
    party_read(&party.slot[0],&b.mon[0]);
    b.mon[0].ability=ability_id;
    b.mon[1]=(BattleMon){.species=BD_CHARMANDER,.ability=BD_ILLUMINATE,.hp=100,.max_hp=100};
    BattleEffects *e=b.effect;
    e->confused=!!(flags&CONFUSED);
    e->confusing=e->confused?3:0;
    e->embargo=!!(flags&EMBARGOED);
    e->heal_block=!!(flags&HEAL_BLOCKED);
    e->focus=!!(flags&FOCUSED);
    b.team[0].mist=(flags&MISTED)?3:0;
    for (int i=0;i<7;i++) e->stage[i]=stage-7;
    bool eligible;
    if (mode==FIELD_USE) {
        eligible=bag_can_use(&bag,item,p,slot);
        bool used=bag_use(&bag,item,p,slot);
        assert(used==eligible);
    } else {
        BattleChoice choice={.action=BATTLE_ITEM,.item=item,.slot=target,.target=slot,.bag_row=0};
        eligible=usable(&b,0,target,slot,item);
        use_item(&b,0,&choice);
    }
    int left=bag_quantity(&bag,item);
    assert(left==2-eligible);
    party_read(p,&mon);
    int stages=0;
    for (int i=0;i<7;i++) stages=stages*16+e->stage[i]+7;
    printf("%s %d %d %d %d %d %d %d %d %d",kind,item,mode,hp,max_hp,status,flags,ability_id,stage,slot);
    for (int i=0;i<4;i++) printf(" %d",raw.bytes[PM_PP+i]);
    printf(" | %d %d %d %d %d %d %d %d %d",eligible,left,mon.hp,mon.status,!!e->confused,
           stages,e->focus,b.team[0].mist,p->bytes[PM_HAPPINESS]);
    for (int i=0;i<4;i++) printf(" %d",p->bytes[PM_PP+i]);
    if (mode!=FIELD_USE) {
        const PartyMon *current=&party.slot[0];
        printf(" %d %d",b.mon[0].hp,b.mon[0].status);
        // BattleRestorePP on the source cartridge misdirects the PP
        // mirror writes. Require live PP to agree with the permanent
        // record here, independently of that known source defect.
        for (int i=0;i<4;i++) {
            assert(b.mon[0].pp[i]==(current->bytes[PM_PP+i]&63));
            printf(" %d",b.mon[0].pp[i]);
        }
    }
    putchar('\n');
}

static void treatment(const char *kind,int item,int mode,int hp,int max_hp,int status,int flags) {
    medicine_row(kind,item,mode,hp,max_hp,status,flags,BD_ILLUMINATE,7,0,NULL);
}

static void hp_items(void) {
    static const int items[]={BAG_POTION,BAG_SUPER_POTION,BAG_HYPER_POTION,BAG_MAX_POTION,
        BAG_FRESH_WATER,BAG_SODA_POP,BAG_LEMONADE,BAG_MOOMOO_MILK,BAG_RAGECANDYBAR,
        BAG_ENERGYPOWDER,BAG_ENERGY_ROOT,BAG_BERRY_JUICE,BAG_ORAN_BERRY,BAG_SITRUS_BERRY,
        BAG_FIGY_BERRY,BAG_WIKI_BERRY,BAG_MAGO_BERRY,BAG_AGUAV_BERRY,BAG_IAPAPA_BERRY,
        BAG_FULL_RESTORE};
    static const int health[][2]={{1,513},{49,101},{99,101},{250,417},{101,101},{0,101}};
    for (int i=0;i<COUNT_ROWS(items);i++) {
        for (int mode=FIELD_USE;mode<=BENCH_USE;mode++) {
            for (int k=0;k<COUNT_ROWS(health);k++) {
                int hp=health[k][0];
                if (mode==ACTIVE_USE && !hp) continue;
                treatment("hp",items[i],mode,hp,health[k][1],hp?BS_POISON:0,0);
            }
        }
        treatment("hp",items[i],ACTIVE_USE,1,101,0,EMBARGOED);
        treatment("hp",items[i],BENCH_USE,1,101,0,EMBARGOED);
        treatment("hp",items[i],ACTIVE_USE,1,101,0,HEAL_BLOCKED);
    }
}

static void status_items(void) {
    static const int cures[]={BAG_ANTIDOTE,BAG_BURN_HEAL,BAG_ICE_HEAL,BAG_AWAKENING,
        BAG_PARLYZ_HEAL,BAG_FULL_HEAL,BAG_FULL_RESTORE,BAG_HEAL_POWDER,
        BAG_PECHA_BERRY,BAG_CHERI_BERRY,BAG_ASPEAR_BERRY,BAG_RAWST_BERRY,
        BAG_CHESTO_BERRY,BAG_LUM_BERRY,BAG_PUMKIN_BERRY,BAG_YAGO_BERRY,BAG_DRASH_BERRY,
        BAG_PEWTER_ARARE,BAG_SEVENTH_HEAVEN};
    static const int statuses[]={0,3,BS_BURN,BS_POISON,BS_POISON|BS_TOXIC,BS_FREEZE,BS_PARALYSIS};
    for (int i=0;i<COUNT_ROWS(cures);i++) {
        int id=cures[i];
        for (int k=0;k<COUNT_ROWS(statuses);k++) {
            int status=statuses[k];
            treatment("status",id,FIELD_USE,100,100,status,0);
            treatment("status",id,ACTIVE_USE,100,100,status,0);
            treatment("status",id,ACTIVE_USE,100,100,status,CONFUSED);
            treatment("status",id,BENCH_USE,100,100,status,CONFUSED);
        }
        treatment("status",id,ACTIVE_USE,100,100,BS_POISON,EMBARGOED|CONFUSED);
    }
    // The damaged-HP route of Full Restore also has to clear confusion.
    for (int k=0;k<COUNT_ROWS(statuses);k++) {
        treatment("status",BAG_FULL_RESTORE,ACTIVE_USE,1,257,statuses[k],CONFUSED);
        treatment("status",BAG_FULL_RESTORE,ACTIVE_USE,1,257,statuses[k],CONFUSED|HEAL_BLOCKED);
    }
    static const int confusion[]={BAG_PERSIM_BERRY,BAG_REPED_BERRY};
    for (int i=0;i<COUNT_ROWS(confusion);i++) for (int flags=0;flags<4;flags++)
        treatment("status",confusion[i],ACTIVE_USE,65,100,BS_BURN,flags);
}

static void revives(void) {
    static const int items[]={BAG_REVIVE,BAG_MAX_REVIVE,BAG_REVIVAL_HERB};
    static const int max_hp[]={1,35,100,101,512,513};
    for (int i=0;i<COUNT_ROWS(items);i++) for (int k=0;k<COUNT_ROWS(max_hp);k++)
    for (int live=0;live<=1;live++) {
        treatment("revive",items[i],FIELD_USE,live,max_hp[k],0,0);
        treatment("revive",items[i],BENCH_USE,live,max_hp[k],0,EMBARGOED);
    }
}

static void pp_items(void) {
    // Tackle, Hyper Beam, Splash, Sketch. High bits encode PP Ups.
    static const int singles[]={BAG_ETHER,BAG_MAX_ETHER,BAG_LEPPA_BERRY,BAG_HOPO_BERRY,BAG_PP_UP};
    static const int all[]={BAG_ELIXIR,BAG_MAX_ELIXIR};
    static const uint8_t cases[][4]={{0,0,0,0},{1,4,37,1},{35,5,40,1},{64,128,192,0},
        {41+64,7+128,60+192,1},{56+192,8+192,61+192,1}};
    for (int k=0;k<COUNT_ROWS(cases);k++) for (int mode=FIELD_USE;mode<=BENCH_USE;mode++) {
        for (int i=0;i<COUNT_ROWS(singles);i++) for (int slot=0;slot<4;slot++) {
            int item=singles[i];
            if (item==BAG_PP_UP && mode!=FIELD_USE) continue;
            medicine_row("pp",item,mode,64,100,0,0,BD_ILLUMINATE,7,slot,cases[k]);
        }
        for (int i=0;i<COUNT_ROWS(all);i++)
            medicine_row("pp",all[i],mode,64,100,0,0,BD_ILLUMINATE,7,0,cases[k]);
    }
    for (int i=0;i<COUNT_ROWS(singles)+COUNT_ROWS(all);i++) {
        int item=i<COUNT_ROWS(singles)?singles[i]:all[i-COUNT_ROWS(singles)];
        if (item==BAG_PP_UP) continue;
        treatment("pp",item,ACTIVE_USE,64,100,0,EMBARGOED);
        treatment("pp",item,BENCH_USE,0,100,0,EMBARGOED);
        treatment("pp",item,FIELD_USE,0,100,0,0);
    }
}

// The two games intentionally have different PP Max effects. Enumerate
// every legal PP value and boost count on the four moves in medicine_row.
// The unrelated moves start at distinct values to detect a wrong slot.
static void pp_max_items(void) {
    static const uint8_t limits[][4]={{35,42,49,56},{5,6,7,8},{40,47,54,61},{1,0,0,0}};
    for (int slot=0;slot<4;slot++) for (int ups=0;ups<4;ups++) {
        int cap=limits[slot][ups];
        if (!cap) continue;
        for (int n=0;n<=cap;n++) {
            uint8_t pp[]={17,3,29,1};
            pp[slot]=(uint8_t)((ups<<6)|n);
            medicine_row("ppmax",BAG_PP_MAX,FIELD_USE,64,100,0,0,BD_ILLUMINATE,7,slot,pp);
        }
    }
}

static void boosts(void) {
    static const int items[]={BAG_X_ATTACK,BAG_X_DEFEND,BAG_X_SP_ATK,BAG_X_SP_DEF,
        BAG_X_SPEED,BAG_X_ACCURACY,BAG_X_EVADE,BAG_DIRE_HIT,BAG_GUARD_SPEC};
    static const int abilities[]={BD_ILLUMINATE,BD_SIMPLE,BD_CONTRARY};
    static const int stage[]={1,2,7,12,13};
    for (int i=0;i<COUNT_ROWS(items);i++) {
        for (int a=0;a<COUNT_ROWS(abilities);a++) for (int j=0;j<COUNT_ROWS(stage);j++)
            medicine_row("boost",items[i],ACTIVE_USE,80,100,0,0,abilities[a],stage[j],0,NULL);
        treatment("boost",items[i],ACTIVE_USE,80,100,0,EMBARGOED);
    }
    treatment("boost",BAG_DIRE_HIT,ACTIVE_USE,80,100,0,FOCUSED);
    treatment("boost",BAG_GUARD_SPEC,ACTIVE_USE,80,100,0,MISTED);
}

int main(void) {
    hp_items();
    status_items();
    revives();
    pp_items();
    pp_max_items();
    boosts();
}
