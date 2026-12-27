// Surfing with the current is free. Swimming against it needs the HM and
// a compatible party member, even if a different one is carrying Orange.
static void cascade_start(Story *s,Game *g,int column,bool up) {
    s->jump_from_x=g->x;s->jump_from_z=g->z;
    s->jump_x=column;s->jump_z=cascade_lip(g->area)+(up?-2:10);
    g->climb=1;
    g->dir=g->facing=up?UP:DOWN;
    g->speed=g->ride=g->stride=g->title_time=g->bank=0;
    g->sfx=SFX_SURF_JUMP;g->nearby=-1;g->mount.hint=0;
}
static void cascade_step(const Story *s,Game *g,float dt) {
    bool up=s->jump_z<s->jump_from_z;
    float old=g->climb;
    g->climb=fmaxf(0,g->climb-dt/(up?1.76f:1.21f));
    float k=1-g->climb;
    float t=k*k*(3-2*k);
    g->x=s->jump_from_x+(s->jump_x-s->jump_from_x)*t;
    g->z=s->jump_from_z+(s->jump_z-s->jump_from_z)*t;
    if(g->climb && g->area==MILLSWEET) {
        // Travel along the water, counting the drop by height instead of
        // spending nearly the entire ride on the two flat approaches.
        float width=CAMP_FOOT-CAMP_CREST,extra=CAMP_RISE-width;
        float d=g->z-extra*(up?t:1-t);
        g->z=d<CAMP_FOOT-CAMP_RISE?d+extra:
             d<CAMP_FOOT?CAMP_FOOT-(CAMP_FOOT-d)*(width/CAMP_RISE):d;
    }
    g->speed=(up?9.5f:15.f)*4*k*(1-k);
    g->ride=fminf(1,g->speed*.18f);
    g->mount.clock+=dt;g->time+=dt;
    if(old>.72f && g->climb<=.72f)g->sfx=SFX_SURF;
    if(!g->climb) {
        g->sfx=SFX_SURF_LAND;
        g->wake[g->wake_count++%WAKE_COUNT]=(Wake){g->x,g->z,g->time,g->dir,true};
    }
}
static void waterfall_prompt(Adventure *a,Game *g) {
    g->speed=g->stride=g->title_time=0;
    g->dir=g->facing=UP;
    g->sfx=SFX_READ_TEXT_2;
    if(bag_field_user(&a->bag,&a->party,BD_WATERFALL)>=0)
        ask(a,ISLE_AskWaterfallText,FALL_ASK);
    else tell(a,ISLE_HugeWaterfallText,END_ISLE);
}
static void waterfall_answer(Adventure *a,Game *g,int action,bool yes) {
    int column=facing_waterfall(g);
    if(!column || !yes)return;
    int slot=field_slot(a,BD_WATERFALL);
    if(slot<0)return;
    if(action==FALL_ASK) {
        Story *s=&a->story;
        party_name(party_peek(&a->party,slot),s->name);
        passage(a,ISLE_UseWaterfallText,s->name,FALL_START,false);
    } else cascade_start(&a->story,g,column,true);
}
