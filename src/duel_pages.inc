// Match the source class table. Tournament pairs share the challenge
// shot and field both trainers. Ordinary pairs use the Ball transition.
#include "versus_data.inc"

static unsigned class_card(unsigned id) {
    return id<sizeof(versus_class)?versus_class[id]:DUEL_BALL;
}
unsigned duel_card(const Trainer *tr) {
    if(!tr)return DUEL_BALL;
    unsigned card=class_card(tr->class_id);
    if(tr->partner_class && card!=DUEL_ROCKET &&
       (!tr->tournament || class_card(tr->partner_class)!=DUEL_VS))return DUEL_BALL;
    return card;
}
unsigned duel_ball_row(unsigned row) {
    return row<16?versus_ball[row]:0;
}
float duel_transition_seconds(const Duel *d,bool scatter) {
    unsigned card=duel_card(d->trainer);
    if(card==DUEL_ROCKET)return DUEL_ROCKET_END;
    if(card==DUEL_VS)return DUEL_VS_END;
    return duel_field_seconds(scatter)+(d->trainer?DUEL_STAMP:0);
}

static Lens challenge_view(const Duel *d) {
    return d->trainer->partner_class?(Lens){1.38f,1.10f,-.15f,-.23f,.055f,4.40f}:
                                      (Lens){1.87f,1.27f,.02f,-.27f,.038f,3.18f};
}

// The victory MIDI loops after a short fanfare. Protect that first phrase
// even for a capped party with no EXP text. Start at the last faint, so
// reading the ordinary reward pages counts towards it.
static void victory(Duel *d) {
    if(d->victory_until)return;
    d->song=d->trainer?duel_trainer_music(d->trainer,true):MUSIC_WILD_VICTORY;
    // loopStart markers, plus a little room for queued mixer buffers.
    float intro=d->song==MUSIC_GYM_VICTORY?2.914f:d->trainer?1.507f:1.583f;
    d->victory_until=d->clock+intro+.14f;
}

bool duel_page(const Duel *d) {
    if(d->demo || d->showcase)return false;
    if(d->ending)return d->ending<=DUEL_COINS;
    if(d->battle.phase!=BATTLE_EVENT)return false;
    switch(d->battle.event.kind) {
    case BE_APPEARED:return d->trainer!=NULL;
    case BE_XP:case BE_PARTY_XP:case BE_LEVEL:
    case BE_LEARNED:case BE_DECLINED:case BE_CAUGHT:case BE_LOST:return true;
    default:return false;
    }
}

bool duel_prompt(const Duel *d) {
    return duel_page(d) && d->elapsed>=d->duration;
}

// The simulation and account changes have already finished. No extra
// battle advance or reward operation occurs while any of these pages wait.
static void result_page(Duel *d) {
    const RewardPayout *p=&d->prize;
    d->line[0][0]=d->line[1][0]=0;
    d->elapsed=0;
    d->duration=.34f;
    if(d->ending<DUEL_DEFEATED && d->trainer && d->battle.result==BATTLE_WON) {
        d->ending=DUEL_DEFEATED;
        d->duration=.68f;
        d->camera=challenge_view(d);
        memset(d->visible,0,sizeof(d->visible));
        snprintf(d->line[0],sizeof(d->line[0]),"%s defeated",d->player);
        snprintf(d->line[1],sizeof(d->line[1]),"%s!",d->trainer->name);
    } else if(d->ending<DUEL_REPLY && d->reply) {
        d->ending=DUEL_REPLY;
        d->order_time=d->clock;
    } else if(d->ending<DUEL_MONEY && (p->wallet || p->mom)) {
        d->ending=DUEL_MONEY;
        snprintf(d->line[0],sizeof(d->line[0]),"%s $%u%s",
                 d->trainer?"Received":"Picked up",(unsigned)(p->wallet+p->mom),
                 d->trainer?" in prize money!":" after the battle!");
        if(p->mom)snprintf(d->line[1],sizeof(d->line[1]),"Sent $%u home to Mom.",(unsigned)p->mom);
    } else if(d->ending<DUEL_COINS && p->coins) {
        d->ending=DUEL_COINS;
        snprintf(d->line[0],sizeof(d->line[0]),"Picked up %u Gimmighoul Coin%s!",p->coins,p->coins==1?"":"s");
    } else {
        // Finish a short fanfare before fading. One full black frame
        // separates the arena renderer from room or overworld uploads.
        d->ending=DUEL_FADE;
        d->duration=DUEL_FADE_TIME+fmaxf(0,d->victory_until-d->clock);
    }
}

bool duel_close(Duel *d,MenuInput key,float dt) {
    if(!d->ending) {
        d->forfeit=d->ordering=false;
        d->look=(BattleCamera){0};
        result_page(d);
        return false;
    }
    d->clock+=dt;
    if(d->ending==DUEL_FADE && d->elapsed>=d->duration)return true;
    if(duel_prompt(d) && (key.ok || key.back)) {
        d->sfx=SFX_READ_TEXT_2;
        if(d->ending==DUEL_REPLY && island_defeat_next(d->reply,d->player)) {
            d->order_time=d->clock;
            d->elapsed=0;
            return false;
        }
        result_page(d);
        return false;
    }
    d->elapsed=fminf(d->duration,d->elapsed+dt);
    if(d->ending==DUEL_DEFEATED) {
        Lens close=challenge_view(d),wide=close;
        wide.distance+=.81f;
        wide.yaw+=.18f;
        d->camera=dolly(wide,close,d->elapsed,0,d->duration);
    }
    return false;
}
