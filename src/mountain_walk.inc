// Ice uses the handheld movement squares, not the half-sized display
// cells. Orange can choose another direction only after she comes to rest.
// Store the next center rather than deriving it during an in-progress
// slide, so the same stick flick works at 20, 30 and 60 frames per second.
static bool navel_ice(const Game *g) {
    return g->district==DIST_MT_NAVEL && shore_base(g->area,g->x,g->z)=='I';
}

static bool ice_next(Game *g,int x,int z,int dx,int dz) {
    int u=x+dx*SPAN,v=z+dz*SPAN;
    if(!in_area(shores+g->area,u,v) || !clear(g,u,v) ||
       !clear(g,x+dx,z+dz))return false;
    g->ice=(IceMotion){.dx=dx,.dz=dz,.x=u,.z=v};
    return true;
}

static void glide(Game *g,float dt) {
    IceMotion *m=&g->ice;
    float left=dt*10.75f;
    while(left>0 && ice_moving(g)) {
        float dx=m->x-g->x,dz=m->z-g->z,d=hypotf(dx,dz);
        if(d>left) {
            g->x+=dx*left/d;g->z+=dz*left/d;
            break;
        }
        left-=d;
        g->x=m->x;g->z=m->z;
        if(!navel_ice(g) || !ice_next(g,m->x,m->z,m->dx,m->dz))g->ice=(IceMotion){0};
    }
    g->speed=ice_moving(g)?10.75f:0;
    g->stride=g->gait=g->phase=g->long_idle_mix=g->still_time=0;
    g->facing=g->dir;
    g->nearby=-1;
    if(!ice_moving(g))nearby(g);
}

// The camera eases towards the closest cardinal view. Choose the axis
// from that fixed view even during the ease, so tiny stick and camera
// variations at a diagonal cannot send a second slide down a side lane.
static int ice_quarter(float yaw) {
    return (int)roundf(atan2f(sinf(yaw),cosf(yaw))*.6366197724f);
}

static void ice_view(Game *g,float dt,bool on_ice) {
    if(g->district!=DIST_MT_NAVEL) {g->ice_view=g->ice_balance=0;return;}
    g->ice_balance=fminf(1,fmaxf(0,g->ice_balance+dt*(ice_moving(g)?8.f:-5.8f)));
    g->ice_view=fminf(1,fmaxf(0,g->ice_view+dt*(on_ice?2.5f:-2.f)));
    if(!on_ice)return;
    float goal=ice_quarter(g->yaw)*1.570796327f;
    float d=atan2f(sinf(g->yaw-goal),cosf(g->yaw-goal));
    g->yaw=fabsf(d)<.002f?goal:goal+d*fmaxf(0,1-10*dt);
}

static bool start_glide(Game *g,int dx,int dz,bool entering) {
    int u=FIELD_UNIT((int)g->x/SPAN),v=FIELD_UNIT((int)g->z/SPAN);
    g->dir=g->facing=atan2f(dx,dz);
    g->spin=(Spin){0};
    if(entering) {
        g->ice=(IceMotion){.dx=dx,.dz=dz,.x=u,.z=v};
        g->nearby=-1;
        return true;
    }
    return ice_next(g,u,v,dx,dz);
}

static void ice_push(Game *g,Controls c,float dt) {
    // Down/up precede left/right on the original D-pad. Treat near-tied
    // analog axes the same way to allow for noise at the gate corners.
    int dx=0,dz=0;
    if(fabsf(c.right)>fabsf(c.up)+.04f)dx=c.right>0?1:-1;
    else dz=c.up>0?-1:1;
    int view=ice_quarter(g->yaw);
    if(view==1 || view==-1) {
        int side=dz*view;
        dz=-dx*view;
        dx=side;
    } else if(view) {dx=-dx;dz=-dz;}
    if(start_glide(g,dx,dz,false))glide(g,dt);
    else {g->speed=g->stride=0;nearby(g);}
}

// On rock the stick still moves freely. At an ice seam it is the edge
// Orange crossed that fixes her initial slide, even on a grazing approach.
// Test axes separately so one diagonal substep cannot skip a corner.
static void ice_approach(Game *g,float dx,float dz) {
    bool vertical=fabsf(dz)>=fabsf(dx);
    for(int i=0;i<2;i++,vertical=!vertical) {
        float x=g->x+(vertical?0:dx),z=g->z+(vertical?dz:0);
        if((vertical?!dz:!dx) || !traversable(g,x,z))continue;
        int u=(int)x/SPAN,v=(int)z/SPAN;
        bool ice=shore_base(g->area,x,z)=='I';
        if(ice && !clear(g,FIELD_UNIT(u),FIELD_UNIT(v)))continue;
        g->x=x;g->z=z;
        if(ice) {
            start_glide(g,vertical?0:dx>0?1:-1,vertical?(dz>0?1:-1):0,true);
            break;
        }
    }
}
