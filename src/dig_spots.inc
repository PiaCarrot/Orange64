// Map script: a buried item goes in the Bag. A conch jumps onto an
// adjacent tile and only sets its permanent flag when actually picked up.
static const PartyMon *dig_user(const Adventure *a) {
    int index=bag_field_user(&a->bag,&a->party,BD_DIG);
    return index<0?NULL:party_peek(&a->party,index);
}

static bool shell_destination(Game *g,int shell) {
    static const int8_t offsets[][2]={{1,0},{-1,0},{0,1},{0,-1}};
    // One original square spans four N64 floor cells. Choose a spot
    // within that square that Orange can reach from where she dug.
    for(int d=0;d<4;d++) {
        int tx=(int)g->x/SPAN+offsets[d][0],tz=(int)g->z/SPAN+offsets[d][1];
        bool occupied=false;
        for(int i=0;i<spot_count;i++) {
            const Spot *p=spots+i;
            if(i!=shell && !collected(g,i) && p->x/SPAN==tx &&
               p->z/SPAN==tz) {occupied=true;break;}
        }
        if(occupied)continue;
        float best=10;
        for(int v=0;v<SPAN;v++)for(int u=0;u<SPAN;u++) {
            int x=tx*SPAN+u,z=tz*SPAN+v;
            if((unsigned)x>=WIDTH || (unsigned)z>=HEIGHT || area_at(x,z)!=g->area)continue;
            char base=tile(x,z);
            if(base!='.' && base!='=' && base!=':' && base!='g')continue;
            if(g->guest && fabsf(x+.5f-g->guest_x)<1 && fabsf(z+.5f-g->guest_z)<1)continue;
            if(g->drop.item && g->drop.x==x && g->drop.z==z)continue;
            float dx=x+.5f-g->x,dz=z+.5f-g->z,r2=dx*dx+dz*dz;
            float error=fabsf(r2-1.48f*1.48f);
            if(r2<.84f*.84f || r2>=PICKUP_RANGE*PICKUP_RANGE || error>=best)continue;
            g->unearthed=spots[shell];
            g->unearthed.x=x;g->unearthed.z=z;
            best=error;
        }
        if(!g->unearthed.type)continue;
        g->shell_time=.54f;
        return true;
    }
    return false;
}

static bool dig_prompt(Adventure *a,Game *g) {
    int i=g->nearby;
    if(i<0 || i>=spot_count || collected(g,i) || !dig_required(g,i))return false;
    g->speed=g->stride=g->long_idle_mix=0;
    g->spin=(Spin){0};
    g->sfx=SFX_READ_TEXT_2;
    if(g->sailing || !dig_user(a))tell(a,ISLE_DigSpotNeedDigText,END_ISLE);
    else {
        a->story.offer=i;
        ask(a,ISLE_AskDigSpotText,USE_DIG);
    }
    return true;
}

static void dig_answer(Adventure *a,Game *g,int action,bool yes) {
    Story *s=&a->story;
    int i=s->offer;
    if(i<0 || i>=spot_count || !dig_required(g,i) || collected(g,i))return;
    if(action==USE_DIG) {
        const PartyMon *user=dig_user(a);
        if(!yes || !user)return;
        party_name(user,s->name);
        passage(a,ISLE_UseDigText,s->name,DIG_IN,false);
    } else if(action==DIG_IN) {
        island_motion(s,g,CUT_FREE,DIG_REVEAL,.59f);
        g->sfx=SFX_STRENGTH;
    } else if(dig_shell(i)) {
        if(!shell_destination(g,i)) {
            caption(a,NULL,"There is no room for a shell here.",END_ISLE,false);
            return;
        }
        g->dialog=i;
        g->nearby=-1;
        g->dir=atan2f(spot_x(&g->unearthed)-g->x,spot_z(&g->unearthed)-g->z);
        island_motion(s,g,CUT_FREE,END_ISLE,g->shell_time);
    } else field_pickup(g,i);
}
