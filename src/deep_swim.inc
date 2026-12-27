// The mapped seabeds share a coordinate system with the surface.
// The field remains at the launch point until the player actually rises.
static void deep_beacons(Mount *m) {
    // Only refresh when changing cells. The broad light patches come
    // from the grid, the bubbles just mark their centres in the view.
    int area=m->place;
    int i=deep_i(area,m->x),j=deep_j(area,m->z);
    if(m->openings && m->dx==i && m->dz==j)return;
    m->dx=i;m->dz=j;m->openings=0;
    float best[OPENINGS]={0};
    DiveGrid grid=deep_grid(area);
    for(int b=1;b<2*grid.cz;b+=2)for(int a=1;a<2*grid.cx;a+=2) {
        if(dive_cell(area,a,b)!='j')continue;
        Opening p={4*(a-deep_cx(area)),4*(b-deep_cz(area))};
        float d=reef_dist2(m->x,m->z,p);
        // Preserve a stable lattice of shafts across a large pool.
        if(area==ROUTE55 && dive_cell(area,a-2,b)=='j' && (a&2))continue;
        if(area==ROUTE55 && dive_cell(area,a,b-2)=='j' && (b&2))continue;
        int k=m->openings;
        while(k && d<best[k-1]) {
            if(k<OPENINGS) {m->opening[k]=m->opening[k-1];best[k]=best[k-1];}
            k--;
        }
        if(k<OPENINGS) {
            best[k]=d;m->opening[k]=p;
            if(m->openings<OPENINGS)m->openings++;
        }
    }
}

static void deep_start(const Game *g,Mount *m) {
    Opening o=deep_origin(g->area);
    m->x=(g->x-o.x)*2;m->z=(g->z-o.z)*2;
    // Launch a little clear of a wall if the surface permits a closer approach.
    float cx=4*floorf(m->x*.25f)+2,cz=4*floorf(m->z*.25f)+2;
    if(!deep_clear(g->area,m->x,m->z,1.02f)) {m->x=cx;m->z=cz;}
    deep_beacons(m);
}

static void deep_cross(Game *g,Mount *m) {
    m->place=m->place==ROUTE55?CRYSTAL_B2F:ROUTE55;
    Opening p=deep_pass(m->place);
    float sign=m->place==ROUTE55?1:-1;
    m->x=p.x;m->z=p.z+sign*4.5f;
    m->heading=sign>0?0:3.14159265f;
    m->y=fminf(-4.55f,fmaxf(-9.6f,m->y));
    m->hint=m->openings=0;
    m->velocity=m->vertical=m->pitch=m->bank=m->alert=m->clock=0;
    m->look=m->tilt=m->portrait=0;
    g->bank=g->ride=0;
    g->sfx=SFX_BUBBLEBEAM;
    deep_beacons(m);
}

// Seven Grapefruits connects directly to the south of Route 58. A two
// block offset on the north edge sends columns 2,3 to columns 6,7.
// The player's depth, momentum and distance into the new map survive.
static void deep_channel(Mount *m) {
    int from=m->place,to=from==ROUTE58?GRAPEFRUITS:ROUTE58;
    DiveGrid src=deep_grid(from),dst=deep_grid(to);
    m->x+=4*(src.cx+src.dx-dst.cx-dst.dx);
    m->z+=(from==ROUTE58?-4:4)*(src.cz+dst.cz);
    m->place=to;
    m->hint=m->dive_target=m->openings=0;
    m->alert=m->clock=0;
    deep_beacons(m);
}

// Prefer the swimmer's own position. Near the edge of a patch a swimmer
// may have to emerge in its centre to clear the shore or a parked swimmer.
static bool deep_surface(Adventure *a,Game *g,const Mount *m) {
    int area=m->place;
    Opening o=deep_origin(area);
    float x=o.x+.5f*m->x,z=o.z+.5f*m->z;
    if(deep_at(area,m->x,m->z)!='j')return false;
    float cx=o.x+2*floorf(m->x*.25f)+1,cz=o.z+2*floorf(m->z*.25f)+1;
    // The loaded district is global. Probe with a scratch game and put
    // the original back if an actor blocks the destination.
    Game target=*g;
    if(area!=g->area) {
        field_arrive(&target,area);
        island_flags(a,&target);
    }
    target.sailing=true;
    if(!field_open_water(&target,x,z)) {x=cx;z=cz;}
    if(!field_open_water(&target,x,z)) {
        if(area!=g->area) {shore_bind(g);island_flags(a,g);}
        return false;
    }
    target.crossing=area!=g->area;
    target.x=x;target.z=z;
    *g=target;
    return true;
}

static bool deep_room(const Mount *m,float x,float z,float width) {
    if(!deep_clear(m->place,x,z,width))return false;
    // Keep a lane above the rocks. At seabed level the swimmer has to
    // turn around the obstacle or use Rock Smash.
    if(m->y<-7 && (m->place==ROUTE58 || m->place==GRAPEFRUITS)) {
        for(int i=0;i<DIVE_SITES;i++)if(deep_active(m,i)) {
            Opening p=deep_site(i);
            float reach=width+.92f;
            float d=reef_dist2(x,z,p);
            if(d<reach*reach && d<reef_dist2(m->x,m->z,p))return false;
        }
    }
    return true;
}

// Forward and sideways movement are resolved independently. Skimming
// a wall slides along it without snapping the trainer to a cell centre.
static bool deep_step(Game *g,Mount *m,float r) {
    float dx=r*sinf(m->heading),dz=r*cosf(m->heading);
    int area=m->place;
    float width=m->tow?.62f:1.02f;
    bool xx=deep_room(m,m->x+dx,m->z,width);
    if(xx)m->x+=dx;
    bool zz=deep_room(m,m->x,m->z+dz,width);
    if(zz)m->z+=dz;
    if((!xx && fabsf(dx)>fabsf(dz)) || (!zz && fabsf(dz)>fabsf(dx)))m->velocity*=.64f;
    if((area==ROUTE58 && m->z>=4*deep_cz(area)) ||
       (area==GRAPEFRUITS && m->z< -4*deep_cz(area))) {
        deep_channel(m);return true;
    }
    if(deep_tunnel(area) && m->clock>.5f && reef_dist2(m->x,m->z,deep_pass(area))<2.49f*2.49f) {
        deep_cross(g,m);return true;
    }
    deep_beacons(m);
    return false;
}

static bool deep_interact(Adventure *a,Game *g,bool action) {
    Mount *m=&g->mount;
    m->dive_target=0;
    if(m->y>=-7 || deep_tunnel(m->place))return false;
    float best=4.67f*4.67f;
    for(int i=0;i<DIVE_SITES;i++)if(deep_active(m,i)) {
        Opening p=deep_site(i);
        float d=reef_dist2(m->x,m->z,p);
        if(d>=best || (dive_sites[i].hidden && d>3.2f*3.2f))continue;
        if(!deep_clear(m->place,(m->x+p.x)*.5f,(m->z+p.z)*.5f,.08f))continue;
        best=d;
        m->dive_target=i+1;
    }
    if(!action || !m->dive_target)return false;
    unsigned i=m->dive_target-1;
    uint16_t item=dive_sites[i].item;
    m->velocity=m->vertical=g->ride=0;
    if(item) {
        if(bag_add(&a->bag,item,1)) {
            m->dive_taken|=1u<<i;
            a->islands.dive_items|=1u<<i;
            snprintf(a->report,sizeof(a->report),"Found %s!",bag_display_name(item));
            a->notice=a->report;
            g->sfx=SFX_ITEM;
        } else {
            a->notice="No room in that pocket.";
            g->sfx=SFX_WRONG;
        }
        m->dive_target=0;
    } else if(bag_field_user(&a->bag,&a->party,BD_ROCK_SMASH)>=0) {
        m->dive_action=DIVE_ASK;
        g->sfx=SFX_READ_TEXT_2;
    } else {
        a->notice="A Pokémon could break this rock with Rock Smash.";
        g->sfx=SFX_WRONG;
    }
    return true;
}

static void deep_strike(Adventure *a,Game *g,Controls c,float dt) {
    Mount *m=&g->mount;
    if(m->dive_action==DIVE_ASK) {
        if(c.cancel || c.start) {m->dive_action=DIVE_FREE;g->sfx=SFX_READ_TEXT_2;}
        else if(c.action) {
            m->dive_action=DIVE_STRIKE;
            m->dive_time=.86f;
            g->sfx=SFX_BUMP;
        }
        return;
    }
    unsigned bit=1u<<(m->dive_target-1);
    m->dive_time-=dt;
    if(m->dive_time<=.55f && !(m->dive_taken&bit)) {
        m->dive_taken|=bit;
        g->sfx=SFX_PLATE_CRASH;
    }
    if(m->dive_time<=0) {
        m->dive_target=m->dive_action=0;
        adventure_rock(a,g,false);
    }
}
