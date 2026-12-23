// Shared real-turn fixture. Two fixed-damage hits absorb and break the
// doll, then a third lands on the user. The opponent has only one move.
static void fixture_moves(PartyMon *m,unsigned one,unsigned two) {
    BattleMon raw;
    party_read(m,&raw);
    for(int i=0;i<4;i++) {
        int id=i==0?one:i==1?two:0;
        raw.move[i]=id;
        raw.pp[i]=id?bd_move(id)->pp:0;
    }
    party_write(m,&raw);
}
static void substitute_battle(void) {
    party_init(&party);
    bag_init(&bag);
    PartyMon user,enemy;
    assert(party_generate(&user,BD_CHARMANDER,50,131));
    assert(party_generate(&enemy,BD_RATTATA,20,9993));
    fixture_moves(&user,BD_SUBSTITUTE,BD_TAIL_WHIP);
    fixture_moves(&enemy,BD_SEISMIC_TOSS,0);
    assert(party_add(&party,&user));
    pack_init(&pack,&party,&bag);
    assert(duel_start(&duel,&pack,&field,"Orange",&enemy,997));
    field.cue=duel.song;
}
