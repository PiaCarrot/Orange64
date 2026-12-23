// engine/events/starfall_items.asm. One unsaved sparkle, never a real
// map slot. Its one-second timer stops in menus, scripts and combat.
static unsigned drop_roll(FieldDrop *p,int bound) {
    unsigned hi,limit=65536-65536%bound;
    do {
        p->rng=p->rng*1664525u+1013904223u;
        hi=p->rng>>16;
    } while(hi>=limit);
    return hi%bound;
}

static bool drop_open(const Game *g,int x,int z) {
    if(x<0 || z<0 || x>=WIDTH || z>=HEIGHT || area_at(x,z)!=g->area)return false;
    char c=tile(x,z);
    if(c!='.' && c!=':' && c!='=' && c!=',' && c!='g' && c!='~')return false;
    if(fabsf(x+.5f-g->x)<1 && fabsf(z+.5f-g->z)<1)return false;
    if(g->unearthed.type && abs(g->unearthed.x-x)<2 && abs(g->unearthed.z-z)<2)return false;
    if(g->guest && fabsf(g->guest_x-x-.5f)<1 && fabsf(g->guest_z-z-.5f)<1)return false;
    for(int j=0;j<spot_count;j++)
        if(abs(spots[j].x-x)<2 && abs(spots[j].z-z)<2)return false;
    return true;
}

static bool falling_drop(Adventure *a,Game *g,bool take,float dt) {
    FieldDrop *p=&g->drop;
    if(!field_starfall(g)) {
        p->item=0;p->time=0;
        return false;
    }
    float x=p->x+.5f-g->x,z=p->z+.5f-g->z;
    // Same ten by nine source-tile visibility window as on GBC.
    if(p->item && (x<-4.5f*SPAN || x>=5.5f*SPAN || fabsf(z)>=4.5f*SPAN)) {
        p->item=0;p->time=0;
    }
    if(p->item && take && x*x+z*z<1.86f*1.86f) {
        if(!bag_add(&a->bag,p->item,1)) {
            a->notice="No room in that pocket.";
            return true; // Preserve this particular reward.
        }
        snprintf(a->report,sizeof(a->report),"You found a %s!",bag_item(p->item)->name);
        a->notice=a->report;
        p->item=0;p->time=0;
        g->sound=GOT;
        g->speed=g->stride=0;
        return true;
    }
    p->time+=dt;
    if(p->time<1.f)return false;
    p->time-=1.f;
    if(p->item) {
        if(!--p->seconds)p->item=0;
    } else {
        if(!p->rng)p->rng=a->seed^g->weather.random^0xbd80fc01u;
        if(drop_roll(p,20))return false;
        for(int i=0;i<12;i++) {
            int u=((int)g->x/SPAN+(int)drop_roll(p,8)-3)*SPAN+1;
            int v=((int)g->z/SPAN+(int)drop_roll(p,7)-3)*SPAN+1;
            if(!drop_open(g,u,v))continue;
            unsigned r=drop_roll(p,100);
            p->x=u;p->z=v;p->seconds=10;
            p->item=r<80?BAG_STARDUST:r<95?BAG_STAR_PIECE:BAG_COMET_SHARD;
            break;
        }
    }
    return false;
}
