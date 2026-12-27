// Class/party pairs follow the trainer constants, never the mutable
// roster index. The final class pair has its own combined six-slot entry.
enum { N_YELLOW_CLASS=82 };
static unsigned north_team(int code) {
    static const uint8_t teams[][2]={
        {66,4},{77,1}, // receptionist, Looker
        {31,2},{31,3},{31,4},{31,5},{66,1},{66,2},{31,6},{66,3},
        {20,1},{74,1},{75,1},{74,2}
    };
    int k=north_bit(code);
    if((unsigned)k<IS_COUNT(teams))for(unsigned i=TRAINER_STORY_FIRST;i<trainer_count();i++) {
        const Trainer *t=trainer_at(i);
        if(t->class_id==teams[k][0] && t->id==teams[k][1] &&
           t->partner_class==(code==NORTH_PAIR?75:0))return i;
    }
    return trainer_count();
}
static bool north_yellow(PartyMon *raw,uint32_t seed) {
    // engine/battle/partners.asm .Yellow
    if(!party_generate(raw,BD_RATICATE,20,seed))return false;
    raw->bytes[PM_PERSONALITY]&=~0x60;
    static const uint16_t move[]={BD_HYPER_FANG,BD_SUPER_FANG,BD_WATER_GUN,BD_BITE};
    BattleMon m;
    party_read(raw,&m);
    m.item=BAG_LEFTOVERS;
    for(int i=0;i<4;i++) {
        m.move[i]=move[i];
        m.pp[i]=bd_move(m.move[i])->pp;
    }
    party_write(raw,&m);
    return true;
}
static uint32_t north_seed(Adventure *a) {
    chance(a,1);
    return a->seed;
}
static bool north_begin(Adventure *a,Game *g,int code) {
    if(!north_challenger(code) || a->mode!=PLAY_ROOM || north_won(&a->north,code) ||
       !north_healthy(&a->party,-1))return false;
    Duel *d=&a->duel;
    PartyMon raw;
    int landmark=encounter_landmark(MANDARIN);
    bool wild=code==NORTH_ZORUA;
    if(wild) {
        if(!(radio_layout(a)&RADIO_ZORUA) || !party_generate(&raw,BD_ZORUA,30,north_seed(a)))return false;
        party_owner(&raw,a->name,a->trainer,a->female,island_period(&g->clock),landmark);
        if(!duel_start(d,&a->pack,g,a->name,&raw,north_seed(a)))return false;
        adventure_remember(a,BD_ZORUA);
        d->battle.caught_count=dex_capture_count(&a->book);
        d->battle.allow_box=a->party.count==PARTY_CAPACITY && boxes_prepare(&a->boxes);
    } else {
        unsigned id=north_team(code);
        const Trainer *t=trainer_at(id);
        bool challenge=a->islands.flags&IS_CHALLENGE_MODE;
        Party *p=&a->practice.opponent;
        if(!t || !trainer_party_mode(id,p,north_seed(a),challenge))return false;
        if(code==NORTH_PAIR) {
            if(!north_yellow(&raw,north_seed(a)) ||
               !duel_paired(d,&a->pack,g,a->name,t,p,north_seed(a),&raw,N_YELLOW_CLASS))return false;
        } else if(!duel_trainer(d,&a->pack,g,a->name,t,p,north_seed(a)))return false;
    }
    a->challenger=d->challenger=code;
    progression_prepare(a);
    Battle *b=&d->battle;
    b->trainer_id=a->trainer;
    b->trainer_id_known=true;
    b->location=landmark;
    b->exp_share=a->exp_share && bag_quantity(&a->bag,BAG_EXP_SHARE);
    b->mega_key[0]=bag_quantity(&a->bag,BAG_MEGA_CHARM);
    b->weather=BW_CLEAR;b->terrain=BT_NONE;
    b->weather_turns=b->terrain_turns=0;
    b->surfing=false;b->environment=BENV_PLAIN;
    a->mode=PLAY_BATTLE;
    a->pack.screen=PACK_CLOSED;
    a->steps=0;
    a->scatter=b->mon[1].level>b->mon[0].level+3;
    a->transition=wild?duel_field_seconds(a->scatter):duel_transition_seconds(d,a->scatter);
    g->map=false;g->cue=d->song;
    g->speed=g->stride=g->title_time=g->long_idle_mix=g->still_time=0;
    g->sound=SILENT;g->sfx=g->overlay_sfx=SFX_NONE;
    g->spin=(Spin){0};
    return true;
}
RewardPayout north_finish(Adventure *a,Game *g,unsigned code,unsigned badges) {
    RewardPayout pay={0};
    if(!a || !g || !north_challenger(code) || code!=a->challenger)return pay;
    Battle *b=&a->duel.battle;
    bool wild=code==NORTH_ZORUA;
    unsigned id=north_team(code);
    if(b->phase!=BATTLE_DONE || b->trainer==wild ||
       (!wild && a->duel.trainer!=trainer_at(id)))return pay;
    a->challenger=CH_NONE;
    // AbandonedHouseZoruaScript sets its one-time flag on returning from
    // battle. Even running from the encounter resolves the illusion.
    if(wild)a->north.events|=N_ZORUA;
    if(b->result==BATTLE_LOST)rewards_whiteout(&a->rewards,&a->party,badges);
    else if(b->result==BATTLE_WON || b->result==BATTLE_CAUGHT) {
        if(!wild)north_win(&a->north,code);
        pay=rewards_win(&a->rewards,b,wild?0:id);
    }
    return pay;
}
// Consecutive three-line groups are imported from the original trainer
// declarations, in object order. Stop the build if the bank order changes.
_Static_assert(ISLE_RaticateRadioB1FScientistAfterText-ISLE_RaticateRadioB1FGrunt1SeenText==26,
               "Raticate Radio trainer lines must remain grouped");
static IslandLine radio_line(int code,int part) {
    return ISLE_RaticateRadioB1FGrunt1SeenText+3*(code-NORTH_GRUNT)+part;
}
static bool north_defeat_text(Adventure *a,int code) {
    if(!north_challenger(code))return false;
    if(code==NORTH_ZORUA)return true;
    IslandLine line;
    switch(code) {
    case NORTH_AGENT:line=ISLE_RaticateRadioLobbyReceptionistWinText;break;
    case NORTH_LOOKER:line=ISLE_RaticateRadioB1FLookerWinText;break;
    case NORTH_BUTCH:line=ISLE_RaticateRadioB1FButchWinText;break;
    case NORTH_CASSIDY:line=ISLE_RaticateRadioB1FCassidyWinText;break;
    case NORTH_PAIR:line=ISLE_RaticateRadioB2FButchCassidyWinText;break;
    default:line=radio_line(code,1);break;
    }
    tell(a,line,END_ISLE);
    a->duel.reply=&a->story;
    return true;
}
static bool north_after_duel(Adventure *a,Game *g,int code) {
    if(!north_challenger(code))return false;
    Story *s=&a->story;
    a->mode=PLAY_ROOM;
    s->room=code==NORTH_AGENT?ROOM_RADIO_LOBBY:code==NORTH_PAIR?ROOM_RADIO_B2:
            code==NORTH_ZORUA?ROOM_ABANDONED_HOUSE:ROOM_RADIO_B1;
    g->cue=island_interior_music(s->room,g);
    g->dialog=-1;
    s->focus=s->wait=s->script=0;s->line=LINE_NONE;s->ask=ASK_NONE;
    switch(code) {
    case NORTH_LOOKER:
        g->cue=MUSIC_LOOKER;
        north_face(s,15);
        tell(a,ISLE_RaticateRadioB1FLookerText2,N_NAME);
        break;
    case NORTH_BUTCH:
        north_face(s,13);
        tell(a,ISLE_RaticateRadioB1FButchText3,N_FLEE);
        break;
    case NORTH_CASSIDY:
        north_face(s,14);
        tell(a,ISLE_RaticateRadioB1FCassidyText3,N_PANEL);
        break;
    case NORTH_PAIR: {
        island_cast(a,g);
        StoryActor *yellow=north_actor(s,8);
        if(yellow)*yellow=player(7,5,DOWN,yellow->role);
        g->sfx=SFX_BALL_POOF;
        north_pause(s,g,N_SAVED,1.1f);
        break;
    }
    default:island_cast(a,g);break;
    }
    return true;
}
