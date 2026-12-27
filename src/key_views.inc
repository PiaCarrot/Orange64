bool itemfinder_ping(const Adventure *a,const Game *g) {
    if(a->mode==PLAY_ROOM)return story_itemfinder(a);
    if(a->mode!=PLAY_FIELD)return false;
    const Mount *m=&g->mount;
    if(m->kind==RIDE_DIVE) {
        int x=deep_i(m->place,m->x),z=deep_j(m->place,m->z);
        for(int i=0;i<DIVE_SITES;i++) {
            const DiveSite *p=dive_sites+i;
            if(p->hidden && deep_active(m,i) && itemfinder_range(p->col-x,p->row-z))return true;
        }
        return false;
    }
    // Only BGEVENT_ITEM responds. Dig spots and buried shells have
    // separate scripts, as does the local Shell Box at Valencia.
    int x=(int)g->x/SPAN,z=(int)g->z/SPAN;
    for(int i=0;i<spot_count;i++) {
        const Spot *p=spots+i;
        if(p->type!=DIG || collected(g,i) || (!shore_events && i==V_BOX))continue;
        int area=shore_events?shore_events[i].area:area_at(p->x,p->z);
        if(area==g->area && itemfinder_range(p->x/SPAN-x,p->z/SPAN-z))return true;
    }
    return false;
}

// See engine/items/berry_log.asm and engine/items/pokescan.asm.
static void berry_log_open(KeyViews *v,const Bag *bag) {
    // Only opening the log registers currently carried berries. A berry
    // used earlier does not count, and storage is separate from the Bag.
    int n=bag_count(bag,BAG_BERRIES);
    for(int i=0;i<n;i++) {
        unsigned bit=bag_id(bag,BAG_BERRIES,i)-BAG_PECHA_BERRY;
        if(bit<BAG_LOG_ENTRIES && bag_stack(bag,BAG_BERRIES,i))
            v->berries[bit>>3]|=1u<<(bit&7);
    }
    v->count=0;
    for(unsigned i=0;i<BAG_LOG_BYTES;i++)v->count+=__builtin_popcount(v->berries[i]);
}

static void scan_next(KeyViews *v) {
    v->method=(v->method+(v->reverse?POKESCAN_METHODS-1:1))%POKESCAN_METHODS;
}
static void scan_find(Adventure *a,const Game *g) {
    KeyViews *v=&a->views;
    v->cursor=v->scroll=0;
    unsigned sky=v->submerged?SKY_AUTO:field_weather(g);
    EncounterContext ctx={
        .area=v->area,.period=v->period,.submerged=v->submerged,.party=&a->party,
        .swarm_block=v->area==PINKAN?a->islands.pinkan_block:a->islands.cave_block,
        .shooting_stars=sky==SKY_STARFALL,.thunderstorm=sky==SKY_STORM
    };
    bool blocked=fukuhara_cave(v->area) && !(a->islands.east&EAST_BLOOD_MOON);
    bool pond=millsweet_enabled(a,g);
    for(int i=0;i<POKESCAN_METHODS;i++) {
        v->count=encounter_scan(&ctx,v->method,blocked,pond,v->species);
        if(v->count)break;
        scan_next(v);
    }
}
bool key_views_open(Adventure *a,Game *g,uint16_t item) {
    if((item!=BAG_BERRY_LOG && item!=BAG_POKESCAN) || !bag_quantity(&a->bag,item))return false;
    KeyViews *v=&a->views;
    v->item=item;v->active=true;
    v->cursor=v->scroll=v->method=0;
    v->detail=v->reverse=false;
    v->submerged=g->mount.kind==RIDE_DIVE;
    v->area=v->submerged?g->mount.place:a->mode==PLAY_FIELD?g->area:AREAS;
    if(item==BAG_BERRY_LOG)berry_log_open(v,&a->bag);
    else {
        v->period=island_period(&g->clock);
        if(v->period==IW_EVE)v->period=IW_NITE;
        scan_find(a,g);
    }
    return true;
}
void key_views_update(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    (void)c;(void)dt;
    KeyViews *v=&a->views;
    if(!v->active)return;
    if(k.back || k.start) {
        if(v->detail && !k.start)v->detail=false;
        else v->active=false;
        return;
    }
    if(v->item==BAG_BERRY_LOG) {
        if(v->detail)return;
        if(k.ok)v->detail=berry_log_seen(v,v->cursor);
        else if(k.y)v->cursor=(v->cursor+BAG_LOG_ENTRIES+k.y)%BAG_LOG_ENTRIES;
        else if(k.x) {
            int dest=v->cursor+BAG_LOG_ROWS*k.x;
            v->cursor=dest<0?0:dest>=BAG_LOG_ENTRIES?BAG_LOG_ENTRIES-1:dest;
        }
        if(v->cursor<v->scroll)v->scroll=v->cursor;
        else if(v->cursor>=v->scroll+BAG_LOG_ROWS)v->scroll=v->cursor-BAG_LOG_ROWS+1;
    } else if(k.ok) {
        v->period=(v->period+1)%3;
        scan_find(a,g);
    } else if(v->count && k.x) {
        v->reverse=k.x<0;
        scan_next(v);scan_find(a,g);
    } else if(v->count && k.y) {
        v->cursor=(v->cursor+v->count+k.y)%v->count;
        v->scroll=v->cursor>0?v->cursor-1:0;
        if(v->scroll+3>v->count)v->scroll=v->count>3?v->count-3:0;
    }
}
