// OakSpeech calls InitClock before Professor Ivy resumes the lesson.
// Keep the setting tentative until the player confirms the weekday.
static float progress(float t,float start,float stop) {
    float p=fminf(1.f,fmaxf(0.f,(t-start)/(stop-start)));
    return p*p*(3-2*p);
}

static Lens dolly(Lens from,Lens to,float t) {
    return (Lens){from.x+(to.x-from.x)*t,from.y+(to.y-from.y)*t,from.z+(to.z-from.z)*t,
                  from.yaw+(to.yaw-from.yaw)*t,from.pitch+(to.pitch-from.pitch)*t,
                  from.distance+(to.distance-from.distance)*t};
}

static const Lens asleep={-1.01f,1.125f,.79f,2.61f,.14f,1.82f};
static const Lens both={-.23f,1.21f,.17f,.82f,.13f,3.96f};
static const Lens from_desk={.61f,1.49f,-.77f,-.514f,-.047f,2.39f};
static const Lens trainer={.67f,1.11f,-.78f,-.241f,.054f,3.98f};
static const Lens listen={-.985f,1.27f,.81f,1.83f,.12f,2.27f};
static const Lens specimen={1.29f,1.41f,-.48f,-.28f,.083f,3.53f};

static void begin_lesson(Adventure *a,Game *g) {
    Story *s=&a->story;
    a->mode=PLAY_CLOCK;
    island_edit(&g->clock);
    int now=island_seconds(&g->clock);
    *s=(Story){.room=ROOM_OUTSIDE,.setup=WAKE_DOZE,.hour=now/3600,.minute=now/60%60,
               .weekday=g->clock.weekday,.shot=asleep,.fade=.35f,.ball_time=-1};
    g->cue=MUSIC_INTRO;
}

static void setup_page(Story *s,int page) {
    s->setup=page;
    s->elapsed=0;
    s->choice=0;
}

static void clock_step(Adventure *a,Game *g,MenuInput key,float dt) {
    Story *s=&a->story;
    s->lesson_time+=dt;
    float t=s->elapsed;
    if(s->setup==WAKE_BLINK) {
        // Cut to the view through Orange's eyes only under a closed lid.
        s->desk=progress(t,.12f,1.84f);
        s->shot=dolly((Lens){.46f,1.11f,-.65f,-.71f,.02f,2.07f},
                      from_desk,progress(t,.02f,2.53f));
        if(t>=WAKE_DURATION) {
            a->mode=PLAY_LECTURE;
            s->ball_time=-1;
            say(a,LINE_IVY_SPEECH_1);
        }
        return;
    }
    bool nap=s->setup==WAKE_NAP || s->setup==WAKE_CALL;
    float up=s->setup==WAKE_DOZE?0:nap?.01f:.92f;
    s->desk+=(up-s->desk)*fminf(1.f,dt*(nap?4.2f:2.9f));
    Lens goal=asleep;
    if(s->setup==WAKE_CALL)goal=both;
    else if(nap)goal=(Lens){-.92f,1.126f,.67f,1.89f,.132f,2.36f};
    else if(s->setup==WAKE_DOZE)goal=(Lens){-1.06f,1.138f,.71f,2.295f,.117f,1.66f};
    else if(s->setup<WAKE_DAY)goal=(Lens){-.81f,1.28f,.75f,1.817f,.14f,2.48f};
    else goal=(Lens){-.63f,1.22f,.55f,1.41f,.26f,3.47f};
    s->shot=dolly(s->shot,goal,fminf(1.f,dt*(s->setup==WAKE_DOZE?.62f:2.7f)));
    bool picker=s->setup==WAKE_HOUR || s->setup==WAKE_MINUTE || s->setup==WAKE_DAY;
    bool confirm=s->setup==WAKE_CONFIRM_HOUR || s->setup==WAKE_CONFIRM_MINUTE || s->setup==WAKE_CONFIRM_DAY;
    int step=key.x?key.x:-key.y;
    if(step && confirm)s->choice^=1;
    if(step && picker) {
        if(s->setup==WAKE_DAY)s->weekday=(s->weekday+step+7)%7;
        else {
            if(s->setup==WAKE_HOUR)s->hour=(s->hour+step+24)%24;
            else s->minute=(s->minute+step+60)%60;
            s->time_changed=true;
        }
    }
    if(!(key.back || key.ok || key.start))return;
    g->sfx=SFX_READ_TEXT_2;
    if(key.back || (confirm && s->choice)) {
        if(s->setup==WAKE_DOZE) {
            island_finish(&g->clock,false);
            a->mode=PLAY_TIMELINE;
            g->cue=MUSIC_LAB;
            s->choice=a->mega;s->fade=0;
        } else if(s->setup==WAKE_MINUTE || s->setup==WAKE_RESPONSE ||
                  s->setup==WAKE_DAY || s->setup==WAKE_NAP) {
            setup_page(s,s->setup==WAKE_MINUTE?WAKE_HOUR:s->setup==WAKE_NAP?WAKE_DAY:WAKE_MINUTE);
        } else setup_page(s,s->setup-1);
        return;
    }
    if(s->setup==WAKE_CALL) {
        int set=s->hour*3600+s->minute*60;
        if(s->time_changed || island_seconds(&g->clock)/60!=set/60)g->clock.preview=set;
        island_finish(&g->clock,true);
        g->clock.weekday=s->weekday;
        s->shot=from_desk;
    }
    setup_page(s,s->setup+1);
}

static void lecture_step(Story *s,Game *g,float dt) {
    s->lesson_time+=dt;
    bool butterfly=s->line==LINE_IVY_SPEECH_4 || s->line==LINE_IVY_SPEECH_5;
    if(s->ball_time>=0) {
        s->ball_time+=dt;
        if(s->ball_time>=IVY_TOSS_DURATION)s->ball_time=-1;
    }
    if(s->line==LINE_IVY_SPEECH_1 && s->elapsed-dt<.73f && s->elapsed>=.73f)
        s->ball_time=0;
    if(ivy_example(s->line)) {
        float last=s->display_time,t=s->display_time+=dt;
        if(t>=0)s->ball_time=t>=IVY_SCOOP && t<IVY_SCOOP+IVY_TOSS_DURATION?t-IVY_SCOOP:-1;
        if(last<IVY_RELEASE-.077f && t>=IVY_RELEASE-.077f)g->sfx=SFX_THROW_BALL;
        if(last<IVY_OPEN-.035f && t>=IVY_OPEN-.035f)g->sfx=SFX_BALL_POOF;
        if(last<IVY_OPEN+.286f && t>=IVY_OPEN+.286f)g->cry=BD_BUTTERFREE_VALENCIA;
    } else s->display_time=0;
    Lens goal=both;
    if(s->line==LINE_IVY_SPEECH_1) {
        if(s->page_number<=2)goal=from_desk;
        else if(s->page_number==3)goal=trainer;
        else goal=both;
    } else if(s->line==LINE_IVY_SPEECH_2) {
        // Leave the right of the picture open for the names and keyboard.
        goal=(Lens){-.88f,1.329f,.441f,1.956f,.103f,2.124f};
    } else if(s->line==LINE_IVY_SPEECH_3)goal=both;
    else if(butterfly) {
        goal=specimen;
        goal.yaw+=.32f*progress(s->display_time,1.f,6.f);
    } else if(s->line==LINE_IVY_SPEECH_6)goal=(Lens){1.222f,1.37f,-.49f,.36f,.17f,3.74f};
    else if(s->line==LINE_IVY_SPEECH_7 && !s->text[s->offset])goal=listen;
    s->shot=dolly(s->shot,goal,fminf(1.f,dt*(butterfly?4.5f:2.58f)));
}
