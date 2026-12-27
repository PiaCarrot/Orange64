// Replay short cardinal routes in source tiles. Indoor actors move in
// single-tile units. The outdoor camera follows the same guest anchor as
// the coast renderer and advances in two-unit field tiles.
static void north_route(float *x,float *z,const char *steps,float progress) {
    float remaining=fminf(1.f,fmaxf(0.f,progress))*strlen(steps);
    for(;*steps && remaining>0;steps++,remaining-=1) {
        float d=fminf(1.f,remaining);
        switch(*steps) {
        case 'l':*x-=d;break;
        case 'r':*x+=d;break;
        case 'u':*z-=d;break;
        case 'd':*z+=d;break;
        }
    }
}
static void north_walk(StoryActor *r,float x,float z,const char *steps,float progress,float dt) {
    if(!r)return;
    north_route(&x,&z,steps,progress);
    walk(r,x,z,INDOORS,dt);
    if(progress>=1)r->stride=0;
}
static float north_x(Game *g,float x) {return shores[g->area].x+SPAN*x+1.5f;}
static float north_z(Game *g,float z) {return shores[g->area].z+SPAN*z+1.5f;}
static void north_place(Game *g,int id,float x,float z,float dir) {
    g->subject=id;g->guest=0;g->npc_stride=g->npc_phase=0;
    g->guest_x=north_x(g,x);g->guest_z=north_z(g,z);g->guest_dir=dir;
}
static void guest_walk_to(Game *g,float x,float z,float t,float dt) {
    StoryActor m={.x=g->guest_x,.z=g->guest_z,.dir=g->guest_dir,.phase=g->npc_phase,.stride=g->npc_stride};
    walk(&m,x,z,1.f,dt);
    if(g->area==NAVEL)guest_snow_step(g,m.x,m.z,m.dir,m.phase);
    g->guest_x=m.x;g->guest_z=m.z;g->guest_dir=m.dir;
    g->npc_stride=t>=1?0:m.stride;g->npc_phase=m.phase;
}
static void north_outside(Game *g,float x,float z,const char *steps,float t,float dt) {
    north_route(&x,&z,steps,t);
    guest_walk_to(g,north_x(g,x),north_z(g,z),t,dt);
}
static float north_fraction(float dt,float wait) {return wait>dt?dt/wait:1;}
static void north_player(Game *g,float x,float z,float k,float dt) {
    StoryActor m={.x=g->x,.z=g->z,.dir=g->dir,.phase=g->phase,.stride=g->stride};
    walk(&m,g->x+(north_x(g,x)-g->x)*k,g->z+(north_z(g,z)-g->z)*k,1.f,dt);
    g->x=m.x;g->z=m.z;g->dir=g->facing=m.dir;g->stride=k>=1?0:m.stride;g->phase=m.phase;
}
static void north_motion(Adventure *a,Game *g,float dt) {
    Story *s=&a->story;
    if(s->script<N_JENNY || s->script>=N_NORTH_STOP || !s->stage)return;
    float t=1.f-fmaxf(0,s->wait-dt)*1000.f/s->stage,k=north_fraction(dt,s->wait);
    switch(s->script) {
    case N_WATCH:north_player(g,13,10,k,dt);break;
    case N_NERVOUS:
        if(t<.14f)g->guest_dir=LEFT;
        else if(t<.28f)g->guest_dir=RIGHT;
        else if(t<.83f)north_outside(g,14,8,"lll",(t-.28f)/.55f,dt);
        else {north_outside(g,14,8,"lll",1,dt);g->guest_dir=UP;}
        break;
    case N_FOLLOW:north_outside(g,11,8,"ddr",t,dt);break;
    case N_GONE:north_outside(g,12,10,"uuu",t,dt);break;
    case N_SHOVED:
        north_player(g,26,20,k,dt);g->dir=g->facing=UP;
        north_outside(g,25,19,"d",fminf(1,t*1.5f),dt);
        if(t>.7f)g->guest_dir=RIGHT;
        break;
    case N_RUN_DONE:north_outside(g,25,20,"dddlllll",t,dt);break;
    case N_THANKS:north_outside(g,9,25,"u",t,dt);break;
    case N_HOME:north_player(g,6,24,k,dt);break;
    case N_HOME_DONE:north_outside(g,9,24,"lluull.u",t,dt);break;
    case N_RESUME:north_walk(north_actor(s,2),11,11,"u",t,dt);break;
    case N_QUESTION:north_walk(north_actor(s,15),29,2,s->hero.z>=2.5f?"drr":"rr",t,dt);break;
    case N_LOOKER_EXIT:north_walk(north_actor(s,15),31,s->hero.z>=2.5f?3:2,"lllll",t,dt);break;
    case N_BUMP:north_walk(north_actor(s,13),18,27,"rrr",t,dt);break;
    case N_BUTCH_EXIT:north_walk(north_actor(s,13),21,27,"ll",t,dt);break;
    case N_BUTCH_OUT:north_walk(north_actor(s,13),19,27,"rruuurrr",t,dt);break;
    case N_CASSIDY_OUT:north_walk(north_actor(s,14),34,30,s->hero.z>30.5f?"lld":"dll",t,dt);break;
    case N_HEAL_OFFER:
        if(s->hero.z>30.5f)north_walk(north_actor(s,15),34,36,"uuuu",t,dt);
        else north_walk(north_actor(s,15),34,35,"uuuuu",t,dt);
        break;
    case N_LOOKER_OUT:
        if(s->hero.z>30.5f)north_walk(north_actor(s,15),34,32,"llu",t,dt);
        else north_walk(north_actor(s,15),34,30,s->hero.x>34?"lld":"dll",t,dt);
        break;
    case N_ESCORT:case N_STUDIO_OUT:
        // Close the shutter, then hold for the party change in the dark.
        s->fade=.35f*fminf(1,2.f*t);break;
    case N_JOIN:
        walk(&s->hero,s->hero.x+(6-s->hero.x)*k,s->hero.z+(7-s->hero.z)*k,INDOORS,dt);
        if(k>=1)s->hero.stride=0;
        break;
    case N_SIGNAL:north_walk(north_actor(s,8),12,4,"lldl",t,dt);break;
    case N_SAVE:
        north_walk(&s->hero,6,7,"uu",t*2.5f,dt);
        if(t>.4f)north_walk(north_actor(s,8),9,5,"dllu",fminf(1,(t-.4f)*1.75f),dt);
        break;
    case N_INCUBATE:north_walk(north_actor(s,1),6,3,s->hero.x>10.5f?"rrrr":"rrr",t,dt);break;
    case N_EXIT:
        if(s->hero.x>10.5f)north_walk(north_actor(s,1),10,3,"llll",t,dt);
        else north_walk(north_actor(s,1),9,3,"lll",t,dt);
        break;
    case N_SAVED:
        if(t>.2f)north_walk(north_actor(s,3),4,7,"rru",fminf(1,(t-.2f)*1.3f),dt);
        break;
    }
}
