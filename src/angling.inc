// The lure flies to the last continuous patch of water in range. A
// narrow pond or a rock in the way shortens the cast automatically.
static void cast(Adventure *a,Game *g,uint16_t id) {
    if(!party_count(&a->party)) {a->pack.notice="You need a Pokémon first.";return;}
    if(!recover(a)) {a->pack.notice="Free some room in your Bag or PC first.";return;}
    if(millsweet_enabled(a,g)) {
        if(!millsweet_begin(a,g,id)) {a->pack.notice="You need a healthy Pokémon.";return;}
    } else {
        a->pond.landing=0;
        CastLine *line=&g->fishing;
        float dx=sinf(g->facing),dz=cosf(g->facing);
        float length=id==BAG_SUPER_ROD?6.25f:id==BAG_GOOD_ROD?5.25f:4.25f;
        float end=0;
        for(float t=.75f;t<=length;t+=.25f) {
            if(tile(g->x+t*dx,g->z+t*dz)=='~')end=t;
            else if(end>0)break;
        }
        if(!end) {a->pack.notice="Face the water to cast your line.";return;}
        *line=(CastLine){.rod=id,.x=g->x+end*dx,.z=g->z+end*dz,
                         .stop=1.59f+.094f*(a->seed%8)};
    }
    // Both activities begin outside of the inventory. The triggering A
    // press is consumed before any casting or reeling input is accepted.
    a->pack.screen=PACK_CLOSED;
    g->map=false;g->dir=g->facing;g->nearby=-1;g->roaming=false;
    g->speed=g->stride=g->long_idle_mix=g->still_time=g->title_time=0;
    g->spin=(Spin){0};g->mount=(Mount){0};
    g->sfx=SFX_READ_TEXT_2;
}
static void fishing_step(Adventure *a,Game *g,Controls c,float dt) {
    g->time+=dt;
    g->roaming=false;
    if(a->pond.phase) {
        PartyMon fish;
        if(millsweet_step(a,g,c,dt,&fish))
            start_encounter(a,g,a->pond.rod,SHADOW_NONE,0,&fish);
        return;
    }
    CastLine *line=&g->fishing;
    uint16_t id=line->rod;
    float prev=line->time,now=line->time+=dt;
    if(prev<.31f && now>=.31f)g->sfx=SFX_CUT;
    if(prev<.76f && now>=.76f) {
        g->sound=SPLASH;
        g->wake[g->wake_count++%WAKE_COUNT]=(Wake){line->x,line->z,g->time,g->dir,false};
    }
    if(c.cancel && now<line->stop && now>.78f) {
        line->stop=now;line->retract=true;
    }
    if(prev<line->stop && now>=line->stop && !line->retract) {
        // Roll once, as the float dips. Reuse this exact record after the
        // pull so the lead, chain and shiny checks are never run twice.
        EncounterContext ctx={.party=&a->party,.bag=&a->bag,.area=g->area,
            .period=island_period(&g->clock),.water=true,.rod=id,.fishing_chain=a->chain,
            .repel=a->repel!=0,.lure=a->lure!=0};
        line->bite=encounter_generate(&a->hooked,&ctx,&a->seed);
        if(line->bite) {
            g->sfx=SFX_WATER_GUN;
            g->wake[g->wake_count++%WAKE_COUNT]=(Wake){line->x,line->z,g->time,g->dir,false};
        }
    }
    if(now<line->stop+.61f)return;
    bool bite=line->bite,skip=line->retract;
    *line=(CastLine){0};
    if(skip)return;
    if(bite) {
        start_encounter(a,g,id,SHADOW_NONE,0,&a->hooked);
        return;
    }
    reel_find(a,g,id);
    a->notice=a->pack.notice;a->pack.notice=NULL;
}
