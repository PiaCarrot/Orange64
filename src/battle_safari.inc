// IslandWalker engine/battle/{safari,safari_rules}.asm. Orange is the
// only actor on the player's side. No party slot, ability or trainer item
// participates. The ball counter belongs to the Safari session.
static unsigned safari_escape_factor(uint16_t species) {
    switch(bd_parent_species(species)) {
    case BD_NIDORAN_F:case BD_NIDORAN_M:case BD_PARAS:case BD_VENONAT:case BD_PSYDUCK:
    case BD_POLIWAG:case BD_SLOWPOKE:case BD_DODUO:case BD_GOLDEEN:return 50*100/1275;
    case BD_NIDORINA:case BD_NIDORINO:case BD_PARASECT:case BD_VENOMOTH:
    case BD_EXEGGCUTE:case BD_RHYHORN:case BD_SEAKING:return 75*100/1275;
    case BD_DRATINI:return 100*100/1275;
    case BD_CHANSEY:case BD_KANGASKHAN:case BD_SCYTHER:case BD_PINSIR:
    case BD_TAUROS:case BD_DRAGONAIR:return 125*100/1275;
    default:return 2;
    }
}

static unsigned safari_catch_factor(uint16_t species) {
    return bd_species(species)->catch_rate*4/51;
}

// CheckCaptureShake in engine/battle_anims/pokeball_wobble.asm.
// Four independent 16-bit tests, including a threshold of zero.
static const uint16_t safari_thresholds[21]={
    0,26214,30840,34952,37448,38835,41942,43690,45589,45589,47661,
    47661,49931,49931,52428,52428,52428,55187,55187,55187,55187
};

bool battle_begin_safari(Battle *b,const PartyMon *wild,unsigned balls) {
    if(!b || !b->party || (b->phase!=BATTLE_IDLE && b->phase!=BATTLE_DONE) ||
       !valid_member(wild) || balls>SAFARI_BALLS)return false;
    PartyMon copy=*wild;
    battle_init(b,b->party,b->bag,b->rng);
    b->wild=copy;
    b->target=WILD;
    send_out(b,WILD,0);
    uint16_t id=b->mon[WILD].species;
    b->safari=(SafariState){.active=true,.balls=balls,.factor=safari_catch_factor(id),
                            .escape=safari_escape_factor(id)};
    b->phase=BATTLE_EVENT;
    b->step=SAFARI_MENU;
    emit(b,BE_APPEARED,WILD,0,0);
    return battle_advance(b);
}

static void safari_finish(Battle *b,int who) {
    b->result=BATTLE_FLED;
    b->step=FINISHED;
    if(who<0)field_note(b,"No Safari Balls left!");
    else emit(b,BE_FLED,who,0,0);
}
static void safari_menu(Battle *b) {
    if(!b->safari.balls) {safari_finish(b,-1);return;}
    b->chooser=PLAYER;
    b->phase=BATTLE_CHOICE;
    b->event=(BattleEvent){0};
}
static unsigned safari_flee_percent(const SafariState *s) {
    int n=s->escape;
    if(s->angry)n=min_i(20,n*2);
    else if(s->eating)n=max_i(1,n/4);
    return 5*n;
}

static void safari_choose(Battle *b,BattleAction action) {
    SafariState *s=&b->safari;
    b->phase=BATTLE_EVENT;
    b->action=action;
    b->acting=PLAYER;
    b->target=WILD;
    b->item=0;
    if(action==BATTLE_RUN) {safari_finish(b,PLAYER);return;}
    // The flee decision uses the mood *before* this throw. A catch,
    // cancelled throw or failed last Ball discards that decision.
    s->flee=(unsigned)pick(b,100)<safari_flee_percent(s);
    if(action==BATTLE_BALL && party_count(b->party)>=PARTY_CAPACITY && !b->allow_box) {
        b->step=SAFARI_MENU;
        field_note(b,"No room for another catch!");
        return;
    }
    b->turn++;
    if(action==BATTLE_BALL) {
        s->balls--;
        b->shakes=0;
        b->critical_capture=false;
        b->item=BAG_SAFARI_BALL;
        b->move_power=s->factor;
        b->step=SHAKE;
        emit(b,BE_THROW,PLAYER,0,0);
        return;
    }
    if(action==BATTLE_BAIT) {
        s->angry=0;
        s->factor=max_i(3,s->factor/2);
        s->eating=min_i(6,s->eating+2+pick(b,5));
    } else {
        s->eating=0;
        s->factor=min_i(20,2*s->factor);
        s->angry=min_i(6,s->angry+2+pick(b,5));
    }
    b->step=SAFARI_REPLY;
    emit(b,BE_SAFARI_TOSS,PLAYER,action,0);
}

static void safari_reply(Battle *b) {
    SafariState *s=&b->safari;
    if(!s->balls) {safari_finish(b,-1);return;}
    if(s->flee) {safari_finish(b,WILD);return;}
    // Expiring anger resets the catch factor. Bait expiring does not.
    if(s->angry && !--s->angry)s->factor=safari_catch_factor(b->effect[WILD].original_species);
    else if(s->eating)s->eating--;
    note(b,WILD,s->angry?"is angry!":s->eating?"is eating bait!":"is watching carefully!");
    b->step=SAFARI_MENU;
}
