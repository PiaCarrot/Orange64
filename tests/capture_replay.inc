// Use the actual Bag route for both a console replay and the host checks.
static void scripted_catch(Party *roster,Bag *bag0,Pack *pack0,Duel *d,Game *g0,uint32_t seed) {
    PartyMon lead,wild;
    party_init(roster);
    assert(party_generate(&lead,BD_CHARIZARD,50,66));
    assert(party_add(roster,&lead));
    assert(party_generate(&wild,BD_RATTATA,48,161));
    bag_init(bag0);
    assert(bag_add(bag0,BAG_POKE_BALL,3));
    assert(bag_add(bag0,BAG_CATCHING_CHARM,1));
    pack_init(pack0,roster,bag0);
    g0->sailing=false;
    assert(duel_wild_pair(d,pack0,g0,"Orange",&wild,NULL,496));
    Battle *b=&d->battle;
    for(int j=0;j<240 && b->phase!=BATTLE_CHOICE;j++)duel_update(d,(MenuInput){0},.12f);
    assert(b->phase==BATTLE_CHOICE);
    b->caught_count=400;
    b->rng=seed;
    d->camera=d->home;
    pack_open(pack0,b,true);
    assert(pack0->pocket==BAG_BALLS);
    duel_update(d,(MenuInput){.ok=true},1.f/30);
    assert(pack0->screen==PACK_ACTION);
    duel_update(d,(MenuInput){.ok=true},1.f/30);
    assert(pack0->screen==PACK_CLOSED);
}
