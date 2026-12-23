// Approach the same throw and command poses with all 106 trainer IDs.
// The held Ball, playback and lens are still driven by the real events.
static bool coach_review;
static void coach_replay(bool instruction,bool inspect) {
    coach_review=inspect;
    static unsigned at[2];
    static Trainer tr;
    static Party opponent;
    static const unsigned first[]={64,63,67,78,79};
    unsigned index=at[instruction]++%106,role=index+1;
    for(unsigned i=0;i<sizeof first/sizeof *first;i++) {
        if(index==i)role=first[i];
        else if(index+1==first[i])role=i+1;
    }
    assert(trainer_party(TRAINER_BLUE,&opponent,491));
    tr=*trainer_at(TRAINER_BLUE);
    tr.class_id=role;
    tr.name=tr.title="Trainer";
    a.party=a.practice.roster;
    pack_init(&a.pack,&a.party,&a.bag);
    selection=sweep=-1;fx_index=elapsed=0;
    page=SINGLE;
    g.sailing=false;
    Duel *d=&a.duel;
    assert(duel_trainer(d,&a.pack,&g,a.name,&tr,&opponent,496));
    g.cue=d->song;
    for(int j=0;j<65 && d->battle.event.kind!=BE_SEND;j++)duel_update(d,(MenuInput){.ok=duel_prompt(d)},.12f);
    assert(d->battle.event.kind==BE_SEND && d->incoming);
    d->clock=.45f;
    d->elapsed=.105f;
    if(instruction) {
        d->battle.event=(BattleEvent){.kind=BE_USED,.side=1};
        d->ordering=true;
        d->order_time=.10f;
        d->elapsed=0;
    }
    d->line[0][0]=d->line[1][0]=0;
    if(inspect) {
        d->elapsed=-.24f;
        d->ordering=false;
        d->battle.event.kind=BE_SEND;
    }
}
