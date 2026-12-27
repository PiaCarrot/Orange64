// Optional table probe for teaching_compare.py. The roster preview inserts
// retained moves for display. Exercise the real acquisition paths here.
#include "ride_roster.h"

static void retain_ride(Party *team,Bag *bag,unsigned id,unsigned move) {
    unsigned from=catalog[id].from,n;
    const BdEvolution *chain=bd_evolutions(from,&n);
    PartyMon mon;
    assert(party_generate(&mon,from,50,42));
    assert(bag_use(bag,bag_field_disc(move),&mon,0));
    assert(party_add(team,&mon));
    for(unsigned k=0;k<n;k++) {
        const BdEvolution *e=chain+k;
        if(e->species!=id || e->method==BD_EVOLVE_TRADE || e->method==BD_EVOLVE_NEVER)continue;
        GrowthContext ctx={.bag=bag};
        if(e->method==BD_EVOLVE_HOLD)party_set_item(team->slot,e->param);
        if(e->method==BD_EVOLVE_PARTY) {
            assert(party_generate(&mon,e->param,20,42) && party_add(team,&mon));
        }
        if(e->method==BD_EVOLVE_ITEM) {
            ctx.item=e->param;
            assert(bag_add(bag,ctx.item,1));
        }
        for(ctx.period=0;ctx.period<4;ctx.period++)
            if(growth_apply(team,0,id,&ctx))return;
    }
    assert(0 && "No usable previous form for this ride");
}

static void sketch_ride(Party *team,Bag *bag,unsigned move) {
    Party enemy;
    party_init(&enemy);
    PartyMon mon;
    assert(party_generate(&mon,BD_SMEARGLE,49,42));
    party_set_item(&mon,BAG_FOCUS_SASH);
    assert(party_move_id(&mon,0)==BD_SKETCH && party_add(team,&mon));
    int foe=move==BD_FLY?BD_PIDGEOT:BD_STARMIE;
    assert(party_generate(&mon,foe,50,42) && bd_can_learn_tm(foe,move));
    BattleMon m;
    party_read(&mon,&m);
    memset(m.move,0,sizeof m.move);
    memset(m.pp,0,sizeof m.pp);
    m.move[0]=move;
    m.pp[0]=bd_move(move)->pp;
    party_write(&mon,&m);
    assert(party_add(&enemy,&mon));
    Battle b;
    battle_init(&b,team,bag,42);
    assert(battle_begin_trainer(&b,&enemy,false));
    while(b.phase==BATTLE_EVENT)assert(battle_advance(&b));
    if(move!=BD_SURF) {
        // Spend the turn when the opponent is in the sky or underwater.
        assert(bag_add(bag,BAG_X_DEFEND,1));
        assert(battle_choose_target(&b,BATTLE_ITEM,0,-1,BAG_X_DEFEND,false));
        while(b.phase==BATTLE_EVENT)assert(battle_advance(&b));
    }
    assert(battle_choose(&b,BATTLE_MOVE,0));
    while(b.phase==BATTLE_EVENT)assert(battle_advance(&b));
    assert(party_move_id(team->slot,0)==move);
}

static bool offers_ride(const Bag *bag,const PartyMon *mon,unsigned move) {
    uint16_t menu[BAG_FIELD_MOVES];
    int n=bag_field_moves(bag,mon,false,menu);
    for(int k=0;k<n;k++)if(menu[k]==move)return true;
    return false;
}

static int teaching_rows(void) {
    for(int i=0;i<BAG_TM_SIZE+BD_TUTOR_COUNT;i++) {
        unsigned move=i<BAG_TM_SIZE?bd_tm_move(BD_FIRST_TMHM_ITEM+i):bd_tutor_move(i-BAG_TM_SIZE);
        printf("M %u ",move);
        for(int s=1;s<=BD_NUM_POKEMON;s++)putchar(bd_can_learn_tm(s,move)?'1':'0');
        putchar('\n');
    }
    evolution_items(true);
    variants(true);
    for(int i=0;i<TRIPS;i++) {
        unsigned move=moves[i],disc=bag_field_disc(move);
        Bag stock;
        bag_init(&stock);
        assert(bag_add(&stock,disc,1));
        ride_roster(&stock,move);
        for(unsigned s=1;s<=BD_NUM_POKEMON;s++) {
            RideEntry entry=catalog[s];
            if(!entry.via)continue;
            Party team;
            party_init(&team);
            Bag bag=stock;
            if(entry.via==VIA_EVO)retain_ride(&team,&bag,s,move);
            else if(entry.via==VIA_SKETCH)sketch_ride(&team,&bag,move);
            else {
                PartyMon mon;
                ride_member(&bag,&mon,s,move);
                assert(party_add(&team,&mon));
            }
            assert(party_species(team.slot)==s && bag_ride_user(&bag,team.slot,move));
            assert(bag_field_user(&bag,&team,move)==0 && offers_ride(&bag,team.slot,move));
            assert(bag_remove(&bag,disc,1) && !bag_ride_user(&bag,team.slot,move));
            assert(bag_field_user(&bag,&team,move)<0 && !offers_ride(&bag,team.slot,move));
            printf("R %u %u %u %u\n",move,s,entry.via,entry.from);
        }
    }
    return 0;
}
