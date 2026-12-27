// Real battle turns with deterministic parties. Always check the party
// record as well as the active copy before and after leaving battle.
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Party us,foes;
static Battle b;
static Bag bag;
static unsigned turns,events,damage[4],used[4];

static void add(Party *p,int species,int item,int move) {
    PartyMon raw;
    assert(party_generate(&raw,species,50,837+p->count));
    BattleMon m;
    party_read(&raw,&m);
    m.item=item;
    m.move[0]=move;
    m.move[1]=p==&us?BD_SPLASH:0;
    m.move[2]=p==&us?BD_RECYCLE:0;
    m.move[3]=p==&us?BD_SWIFT:0;
    for(int i=0;i<4;i++)m.pp[i]=m.move[i]?bd_move(m.move[i])->pp:0;
    party_write(&raw,&m);
    assert(party_add(p,&raw));
}
static void setup(int ours,int move,int theirs,int response) {
    party_init(&us);
    party_init(&foes);
    bag_init(&bag);
    add(&us,BD_BLASTOISE,ours,move);
    add(&foes,BD_SNORLAX,theirs,response);
    battle_init(&b,&us,&bag,186);
}
static void extra(int slot,int move) {
    BattleMon m;
    party_read(us.slot,&m);
    m.move[slot]=move;
    m.pp[slot]=bd_move(move)->pp;
    party_write(us.slot,&m);
}
static void drain(void) {
    unsigned n=0;
    while(b.phase==BATTLE_EVENT) {
        assert(++n<500);
        events++;
        BattleEvent e=b.event;
        if(e.kind==BE_DAMAGE)damage[e.side]+=e.amount;
        if(e.kind==BE_USED)used[e.side]=e.move;
        assert(battle_advance(&b));
    }
}
static void start(bool trainer,bool doubles) {
    if(trainer)assert(battle_begin_trainer(&b,&foes,doubles));
    else if(doubles)assert(battle_begin_double(&b,foes.slot,foes.slot+1));
    else assert(battle_begin(&b,foes.slot));
    drain();
    assert(b.phase==BATTLE_CHOICE);
    for(int i=0;i<(doubles?4:2);i++) {
        b.mon[i].ability=BD_NO_ABILITY;
        b.mon[i].spe=400-i*100;
        b.mon[i].atk=10;
        b.mon[i].def=160;
    }
}
static void choose(BattleAction action,int slot,int target,int id) {
    if(!b.ready) {
        memset(damage,0,sizeof(damage));
        memset(used,0,sizeof(used));
        turns++;
    }
    assert(battle_choose_target(&b,action,slot,target,id,false));
    drain();
}
static void move(int slot) {choose(BATTLE_MOVE,slot,-1,0);}
static void win(void) {
    assert(b.phase==BATTLE_CHOICE && !b.doubles);
    b.mon[1].hp=1;
    move(3);
    assert(b.phase==BATTLE_DONE && b.result==BATTLE_WON);
}
static void escape(void) {
    b.mon[0].ability=BD_RUN_AWAY;
    choose(BATTLE_RUN,0,-1,0);
    assert(b.phase==BATTLE_DONE && b.result==BATTLE_FLED);
}
static void capture(void) {
    assert(bag_add(&bag,BAG_MASTER_BALL,1));
    choose(BATTLE_BALL,0,-1,BAG_MASTER_BALL);
    assert(b.phase==BATTLE_DONE && b.result==BATTLE_CAUGHT);
}
static void items(int ours,int theirs) {
    if(party_item(us.slot)!=ours || party_item(b.trainer?foes.slot:&b.wild)!=theirs)
        fprintf(stderr,"turn %u got %d,%d expected %d,%d\n",turns,party_item(us.slot),
                party_item(b.trainer?foes.slot:&b.wild),ours,theirs);
    assert(party_item(us.slot)==ours && b.mon[0].item==ours);
    assert(party_item(b.trainer?foes.slot:&b.wild)==theirs && b.mon[1].item==theirs);
}

// BattleCommand_Thief protects player slots, even in ally-targeting
// doubles. The separate FinishPickpocket reaction still uses DoThief.
static void theft(void) {
    for(int kind=0;kind<2;kind++) {
        int id=kind?BD_COVET:BD_THIEF;
        for(int trainer=0;trainer<=1;trainer++) {
            setup(BAG_HARD_STONE,BD_SPLASH,0,id);
            start(trainer,false);
            move(0);
            assert(used[1]==(unsigned)id && damage[0]);
            items(BAG_HARD_STONE,0);
            if(trainer)win();else escape();
            items(BAG_HARD_STONE,0);

            setup(0,id,BAG_HARD_STONE,BD_SPLASH);
            start(trainer,false);
            b.mon[1].ability=BD_UNBURDEN;
            move(0);
            assert(damage[1] && b.effect[1].unburden);
            items(BAG_HARD_STONE,0);
            if(trainer)win();else capture();
            items(BAG_HARD_STONE,0);
            assert(!bag_quantity(&bag,BAG_HARD_STONE));
            if(!trainer)assert(!party_item(us.slot+1));
        }

        setup(0,id,0,BD_SPLASH);
        add(&us,BD_LAPRAS,BAG_NUGGET,BD_SPLASH);
        add(&foes,BD_LAPRAS,0,BD_SPLASH);
        start(false,true);
        choose(BATTLE_MOVE,0,2,0);
        move(0);
        assert(damage[2] && !b.mon[0].item && b.mon[2].item==BAG_NUGGET);
        assert(party_item(us.slot+1)==BAG_NUGGET);

        static const struct { int ours,theirs,ability; } blocked[]={
            {0,BAG_COVERT_CLOAK,BD_NO_ABILITY},
            {0,BAG_POSTCARD,BD_NO_ABILITY},
            {BAG_HARD_STONE,BAG_CHARCOAL,BD_NO_ABILITY},
            {0,BAG_CHARCOAL,BD_SHIELD_DUST},
            {0,BAG_CHARCOAL,BD_STICKY_HOLD},
            {0,BAG_ABILITY_SHIELD,BD_STICKY_HOLD},
        };
        for(unsigned i=0;i<sizeof(blocked)/sizeof(*blocked);i++) {
            setup(blocked[i].ours,id,blocked[i].theirs,BD_SPLASH);
            start(false,false);
            b.mon[1].ability=blocked[i].ability;
            if(blocked[i].theirs==BAG_ABILITY_SHIELD)b.mon[0].ability=BD_MOLD_BREAKER;
            move(0);
            assert(damage[1]);
            items(blocked[i].ours,blocked[i].theirs);
        }
        setup(0,id,BAG_CHARCOAL,BD_SPLASH);
        start(false,false);
        b.effect[1].substitute=1;
        move(0);
        assert(!b.effect[1].substitute);
        items(0,BAG_CHARCOAL);

        // Sticky Hold stops protecting the item once its holder faints.
        b.mon[1].ability=BD_STICKY_HOLD;
        b.mon[1].hp=1;
        move(0);
        items(BAG_CHARCOAL,0);
    }
    setup(0,BD_TACKLE,BAG_STICKY_BARB,BD_SPLASH);
    start(false,false);
    b.mon[1].ability=BD_STICKY_HOLD;
    move(0);
    items(BAG_STICKY_BARB,0);
    setup(BAG_CHARCOAL,BD_TACKLE,0,BD_SPLASH);
    start(false,false);
    b.mon[1].ability=BD_PICKPOCKET;
    move(0);
    items(0,BAG_CHARCOAL);
    capture();
    assert(party_item(us.slot+1)==BAG_CHARCOAL && !party_item(us.slot));
}

// GBC ExitBattle restores Knock Off first, returns existing Trick loans,
// then processes consumption records in their original order.
static void loans(void) {
    // A stolen item that is then lent via Trick has priority over a
    // previously thrown item when the original holder's slot is empty.
    setup(BAG_HARD_STONE,BD_FLING,BAG_CHARCOAL,BD_SPLASH);
    extra(1,BD_THIEF);
    extra(2,BD_TRICK);
    start(true,false);
    move(0);items(0,BAG_CHARCOAL);
    move(1);items(BAG_CHARCOAL,0);
    move(2);items(0,BAG_CHARCOAL);
    win();
    items(BAG_CHARCOAL,0);
    assert(bag_quantity(&bag,BAG_HARD_STONE)==1 && !bag_quantity(&bag,BAG_CHARCOAL));

    // Two different opponents fling two loans from the same player
    // slot. Losing the second record would delete a held item.
    for(int full=0;full<=2;full++) {
        setup(BAG_HARD_STONE,BD_TRICK,0,BD_FLING);
        extra(1,BD_COVET);
        add(&foes,BD_SNORLAX,BAG_CHARCOAL,BD_FLING);
        if(full)assert(bag_add(&bag,BAG_WISE_GLASSES,192*BAG_STACK_MAX));
        if(full==2)assert(bag_pc_add(&bag,BAG_WISE_GLASSES,100*BAG_STACK_MAX));
        start(true,false);
        move(0);
        assert(!b.mon[0].item && !b.mon[1].item && b.recovery_owner[0]==0x17);
        b.mon[1].hp=1;
        move(3);
        assert(b.index[1]==1 && b.mon[1].item==BAG_CHARCOAL);
        move(1);
        assert(b.mon[0].item==BAG_CHARCOAL && !b.mon[1].item);
        move(0);
        assert(!b.mon[0].item && !b.mon[1].item && b.recovery_owner[1]==0x18);
        win();
        assert(!party_item(foes.slot) && !party_item(foes.slot+1));
        assert(party_item(us.slot)==BAG_HARD_STONE);
        assert(bag_quantity(&bag,BAG_CHARCOAL)==(full==0));
        assert(bag_pc_quantity(&bag,BAG_CHARCOAL)==(full==1));
        assert(b.overflow_count==(full==2));
        if(full==2)assert(b.overflow_item[0]==BAG_CHARCOAL);
    }
}

static void fling_table(void) {
    unsigned spent=0,kept=0,expendable=0;
    for(unsigned i=0;i<bag_num_items();i++) {
        const BagItem *it=bag_at(i);
        if(!it->can_hold)continue;
        int id=it->id;
        setup(0,BD_FLING,BAG_CHARCOAL,BD_SPLASH);
        start(false,false);
        // Equip after send-out so entry effects like Berserk Gene
        // cannot consume the test object before the move is chosen.
        b.mon[0].item=id;
        party_set_item(us.slot,id);
        move(0);
        // The 298 listed objects and 89 Berry-pocket entries are throwable.
        // The Apricorn subrange does not trigger a Berry's hit effect.
        bool stone=id>=BAG_CHARIZARDITE_X && id<=BAG_ZENITH_ORB;
        bool allowed=!stone && id!=BAG_EEVIUM && !bag_is_mail(id) && it->pocket!=BAG_BALLS;
        if(used[0]!=BD_FLING || (damage[1]>0)!=allowed)
            fprintf(stderr,"Fling mismatch for %s (%d) move %u, hit %u, lost %u\n",
                    it->name,id,used[0],damage[1],b.lost_item[0][0]);
        assert(used[0]==BD_FLING && (damage[1]>0)==allowed);
        assert(b.lost_item[0][0]==(allowed?id:0));
        items(allowed?0:id,BAG_CHARCOAL);
        escape();
        bool consumed=it->pocket==BAG_BERRIES;
        items(consumed?0:id,BAG_CHARCOAL);
        assert(!bag_quantity(&bag,id) && !bag_pc_quantity(&bag,id) && !b.overflow_count);
        if(allowed)spent++;else kept++;
        if(consumed)expendable++;
    }
    assert(spent==387 && kept==107 && expendable==89);
    printf("Fling: %u throwable, %u protected, %u expendable items.\n",spent,kept,expendable);
}
static void fling_effects(void) {
    for(int i=0;i<3;i++) {
        setup(BAG_FLAME_ORB,BD_FLING,i==1?BAG_COVERT_CLOAK:BAG_CHARCOAL,BD_SPLASH);
        start(true,false);
        if(i==2)b.mon[1].ability=BD_SHIELD_DUST;
        move(0);
        assert(damage[1] && !b.mon[0].item && b.mon[1].status==(i?0:BS_BURN));
        move(2);
        assert(!b.lost_item[0][0] && b.mon[0].item==BAG_FLAME_ORB);
        win();
        assert(party_item(us.slot)==BAG_FLAME_ORB && !bag_quantity(&bag,BAG_FLAME_ORB));
    }
    setup(BAG_LIGHT_BALL,BD_FLING,0,BD_PROTECT);
    start(false,false);
    move(0);
    assert(!damage[1] && !b.mon[1].status && b.lost_item[0][0]==BAG_LIGHT_BALL);
    escape();
    items(BAG_LIGHT_BALL,0);
    setup(BAG_LIGHT_BALL,BD_FLING,0,BD_SPLASH);
    start(false,false);
    b.effect[1].substitute=1;
    move(0);
    assert(!b.effect[1].substitute && !b.mon[1].status && b.lost_item[0][0]==BAG_LIGHT_BALL);

    for(int i=0;i<2;i++) {
        setup(BAG_ORAN_BERRY,BD_FLING,0,BD_SPLASH);
        start(false,false);
        if(i)b.mon[1].ability=BD_UNNERVE;
        else b.effect[0].embargo=3;
        move(0);
        assert(!damage[1] && !b.lost_item[0][0]);
        items(BAG_ORAN_BERRY,0);
    }
    setup(BAG_ORAN_BERRY,BD_FLING,BAG_CHARCOAL,BD_SPLASH);
    start(false,false);
    b.mon[0].ability=BD_UNNERVE;
    b.effect[1].embargo=3;
    b.mon[1].hp-=30;
    int hp=b.mon[1].hp;
    move(0);
    assert(damage[1] && b.mon[1].hp==hp-(int)damage[1]+10);
    items(0,BAG_CHARCOAL);
    move(2);escape();
    items(BAG_ORAN_BERRY,BAG_CHARCOAL);

    setup(BAG_RED_APRICORN,BD_FLING,0,BD_SPLASH);
    start(false,false);
    b.mon[1].ability=BD_UNNERVE;
    move(0);
    assert(damage[1] && b.lost_item[0][0]==BAG_RED_APRICORN);
    move(2);escape();
    items(BAG_RED_APRICORN,0);
}

static void thrown_effects(void) {
    // ApplyFlingHit protects against the added status and flinch, while
    // both herbs and external Berries still work through a Covert Cloak.
    static const struct { int item,status; } effects[]={
        {BAG_POISON_BARB,BS_POISON},{BAG_TOXIC_ORB,BS_POISON|BS_TOXIC},
        {BAG_LIGHT_BALL,BS_PARALYSIS},{BAG_AURORA_ORB,BS_FREEZE},
        {BAG_KINGS_ROCK,0},{BAG_RAZOR_FANG,0},{BAG_MAGIC_POWDER,0}
    };
    for(unsigned i=0;i<sizeof(effects)/sizeof(*effects);i++)for(int cloak=0;cloak<=1;cloak++) {
        int id=effects[i].item;
        setup(id,BD_FLING,cloak?BAG_COVERT_CLOAK:BAG_CHARCOAL,BD_SPLASH);
        start(false,false);
        move(0);
        assert(damage[1] && b.mon[1].status==(cloak?0:effects[i].status));
        if(id==BAG_MAGIC_POWDER)assert((b.effect[1].type[0]==BD_PSYCHIC_TYPE)==!cloak);
        if(id==BAG_KINGS_ROCK || id==BAG_RAZOR_FANG)assert(used[1]==(cloak?BD_SPLASH:0));
        escape();
        items(id,cloak?BAG_COVERT_CLOAK:BAG_CHARCOAL);
    }
    const int helpful[]={BAG_WHITE_HERB,BAG_MENTAL_HERB,BAG_ORAN_BERRY};
    for(int i=0;i<3;i++) {
        setup(helpful[i],BD_FLING,BAG_COVERT_CLOAK,BD_SPLASH);
        start(false,false);
        b.effect[1].stage[0]=-2;
        b.effect[1].heal_block=i==1?3:0;
        b.mon[1].hp-=30;
        int hp=b.mon[1].hp;
        move(0);
        assert(damage[1] && !b.effect[1].heal_block && b.effect[1].stage[0]==(i?-2:0));
        assert(b.mon[1].hp==hp-(int)damage[1]+(i==2?10:0));
        items(0,BAG_COVERT_CLOAK);
    }
}

static void knock(void) {
    unsigned plain=0,boosted=0;
    for(int i=0;i<6;i++) {
        int item=i==0?0:i==1?BAG_POSTCARD:BAG_CHARCOAL;
        setup(0,BD_KNOCK_OFF,item,BD_SPLASH);
        start(false,false);
        b.mon[0].atk=120;
        b.mon[1].def=90;
        if(i>=3)b.mon[1].ability=BD_STICKY_HOLD;
        if(i==4)b.mon[0].ability=BD_MOLD_BREAKER;
        if(i==5)b.effect[1].substitute=1;
        move(0);
        if(i==0)plain=damage[1];
        if(i==1)assert(damage[1]==plain);
        if(i==2) {boosted=damage[1];assert(boosted>plain);}
        if(i==3 || i==4)assert(damage[1]==boosted);
        if(i==5)assert(!b.effect[1].substitute);
        bool taken=i==2 || i==4;
        assert(b.knocked_off[1][0]==(taken?item:0) && !b.lost_item[1][0]);
        items(0,taken?0:item);
        capture();
        assert(party_item(us.slot+1)==item);
    }
    // Both sides of a Trick are protected by bound equipment, even
    // before Mega Evolution. Ordinary Pokémon can lose an unrelated stone.
    const int moves[]={BD_KNOCK_OFF,BD_THIEF,BD_TRICK,BD_SWITCHEROO};
    for(int j=0;j<4;j++)for(int i=0;i<2;i++) {
        int gear=i?BAG_EEVIUM:BAG_BLASTOISINITE;
        setup(0,moves[j],0,BD_SPLASH);
        party_init(&foes);
        add(&foes,i?BD_EEVEE_PARTNER:BD_BLASTOISE,gear,BD_SPLASH);
        start(false,false);
        move(0);
        items(0,gear);
    }
    setup(0,BD_THIEF,BAG_BLASTOISINITE,BD_SPLASH);
    start(false,false);
    move(0);
    items(BAG_BLASTOISINITE,0);

    setup(BAG_HARD_STONE,BD_FLING,BAG_CHARCOAL,BD_KNOCK_OFF);
    extra(1,BD_TRICK);
    extra(3,BD_COVET);
    add(&us,BD_BLASTOISE,0,BD_SPLASH);
    start(false,false);
    b.mon[1].spe=900;
    move(0);
    assert(!damage[1] && b.knocked_off[0][0]==BAG_HARD_STONE && !b.lost_item[0][0]);
    choose(BATTLE_SWITCH,1,-1,0);
    choose(BATTLE_SWITCH,0,-1,0);
    for(int k=1;k<=3;k++) {
        move(k);
        items(0,BAG_CHARCOAL);
    }
    escape();
    items(BAG_HARD_STONE,BAG_CHARCOAL);
    assert(!party_item(us.slot+1) && !bag_quantity(&bag,BAG_HARD_STONE));
}

static void exchanges(void) {
    for(int kind=0;kind<2;kind++) {
        int id=kind?BD_SWITCHEROO:BD_TRICK;
        for(int opponent=0;opponent<2;opponent++) {
            setup(BAG_HARD_STONE,opponent?BD_SPLASH:id,BAG_CHARCOAL,opponent?id:BD_SPLASH);
            start(true,false);
            move(0);
            items(BAG_CHARCOAL,BAG_HARD_STONE);
            win();
            items(BAG_HARD_STONE,BAG_CHARCOAL);
            assert(!b.overflow_count);

            // Wild Trick is permanent only when the player initiates it.
            setup(BAG_HARD_STONE,opponent?BD_SPLASH:id,BAG_CHARCOAL,opponent?id:BD_SPLASH);
            start(false,false);
            move(0);
            items(opponent?BAG_HARD_STONE:BAG_CHARCOAL,opponent?BAG_CHARCOAL:BAG_HARD_STONE);
            capture();
            assert(party_item(us.slot+1)==(opponent?BAG_CHARCOAL:BAG_HARD_STONE));
        }
        // Check the user's item too. A bound stone or a letter must not
        // be given away, and a target's Substitute blocks the exchange.
        const int ours[]={BAG_POSTCARD,BAG_BLASTOISINITE,BAG_CHARCOAL};
        for(int i=0;i<3;i++) {
            setup(ours[i],id,BAG_HARD_STONE,BD_SPLASH);
            start(true,false);
            if(i==2)b.effect[1].substitute=1;
            move(0);
            items(ours[i],BAG_HARD_STONE);
            assert(!b.trick_owner[1][0] && !b.trick_owner[0][0]);
        }
        setup(BAG_HARD_STONE,id,BAG_CHARCOAL,BD_SPLASH);
        start(true,false);
        b.mon[1].ability=BD_STICKY_HOLD;
        move(0);
        items(BAG_HARD_STONE,BAG_CHARCOAL);
        b.mon[0].ability=BD_MOLD_BREAKER;
        move(0);
        items(BAG_CHARCOAL,BAG_HARD_STONE);
        b.mon[0].hp=1;
        b.mon[0].status=BS_BURN;
        move(1);
        assert(b.phase==BATTLE_DONE && b.result==BATTLE_LOST);
        items(BAG_HARD_STONE,BAG_CHARCOAL);
    }
    setup(BAG_HARD_STONE,BD_TRICK,BAG_CHARCOAL,BD_SPLASH);
    extra(1,BD_KNOCK_OFF);
    start(true,false);
    move(0);move(1);
    items(BAG_CHARCOAL,0);
    assert(b.knocked_off[1][0]==BAG_HARD_STONE);
    win();
    items(BAG_HARD_STONE,BAG_CHARCOAL);

    // Recycling removes just the corresponding consumed loan. Flinging
    // it a second time creates one fresh record with the original lender.
    setup(BAG_HARD_STONE,BD_TRICK,BAG_CHARCOAL,BD_SPLASH);
    extra(1,BD_FLING);
    start(true,false);
    move(0);move(1);
    assert(b.recovery_owner[0]==0x71 && b.recycle_owner[0][0]==7);
    move(2);
    assert(!b.recovery_owner[0] && b.trick_owner[0][0]==7);
    move(1);
    win();
    items(BAG_HARD_STONE,BAG_CHARCOAL);
    assert(!bag_quantity(&bag,BAG_CHARCOAL) && !b.overflow_count);
}

// Check serial loans to separate holders, returning an item by theft,
// wild recovery during capture, tournament rollback and guest parties.
static void exits(void) {
    setup(BAG_HARD_STONE,BD_TRICK,0,BD_SPLASH);
    extra(1,BD_ROAR);
    extra(2,BD_COVET);
    add(&foes,BD_BLASTOISE,BAG_CHARCOAL,BD_SPLASH);
    start(true,false);
    move(0);move(1);
    assert(b.index[1]==1 && b.mon[1].item==BAG_CHARCOAL);
    move(2);move(0);
    assert(!b.mon[0].item && b.trick_owner[1][0]==1 && b.trick_owner[1][1]==1);
    b.mon[1].hp=1;
    move(3);
    assert(!b.index[1] && b.mon[1].item==BAG_HARD_STONE);
    win();
    items(BAG_HARD_STONE,0);
    assert(!party_item(foes.slot+1) && bag_quantity(&bag,BAG_CHARCOAL)==1);

    setup(BAG_HARD_STONE,BD_TRICK,0,BD_SPLASH);
    extra(1,BD_THIEF);
    start(true,false);
    move(0);move(1);
    assert(b.trick_owner[0][0]==1 && !b.trick_owner[1][0]);
    win();
    items(BAG_HARD_STONE,0);
    assert(!bag_quantity(&bag,BAG_HARD_STONE));

    const int thrown[]={BAG_HARD_STONE,BAG_ORAN_BERRY,BAG_RED_APRICORN};
    for(int i=0;i<3;i++) {
        setup(BAG_CHARCOAL,BD_SPLASH,thrown[i],BD_FLING);
        start(false,false);
        move(0);
        assert(damage[0] && !b.mon[1].item);
        capture();
        assert(party_item(us.slot+1)==(i?0:thrown[i]));
        assert(!bag_quantity(&bag,thrown[i]));
    }

    setup(BAG_ORAN_BERRY,BD_FLING,BAG_CHARCOAL,BD_SPLASH);
    extra(1,BD_TRICK);
    assert(battle_begin_trainer(&b,&foes,false));
    b.tournament=true;
    drain();
    move(0);move(1);
    items(BAG_CHARCOAL,0);
    win();
    items(BAG_ORAN_BERRY,BAG_CHARCOAL);

    setup(BAG_HARD_STONE,BD_TRICK,0,BD_SPLASH);
    add(&foes,BD_SNORLAX,0,BD_SPLASH);
    Party guest;
    party_init(&guest);
    add(&guest,BD_LAPRAS,BAG_CHARCOAL,BD_SPLASH);
    assert(battle_begin_guest(&b,&foes,guest.slot,1));
    drain();
    choose(BATTLE_MOVE,0,2,0);
    assert(party_item(us.slot)==BAG_CHARCOAL && party_item(&b.wild_partner)==BAG_HARD_STONE);
    b.mon[0].hp=1;
    b.mon[0].status=BS_BURN;
    move(1);
    assert(b.phase==BATTLE_DONE && b.result==BATTLE_LOST);
    assert(party_item(us.slot)==BAG_HARD_STONE && party_item(&b.wild_partner)==BAG_CHARCOAL);
    assert(party_item(guest.slot)==BAG_CHARCOAL && !b.overflow_count);
}

int main(void) {
    theft();
    loans();
    fling_table();
    fling_effects();
    thrown_effects();
    knock();
    exchanges();
    exits();
    printf("Held-item changes across %u turns and %u battle events passed.\n",turns,events);
}
