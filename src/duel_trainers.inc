// Owner zero is the player. In a tag match the incoming party index
// selects the trainer, even if the two partners have swapped positions.
int duel_owner(const Duel *d,int slot) {
    if((unsigned)slot>=4)return -1;
    if(slot==2 && d->battle.guest_class)return 3;
    if(!(slot&1))return 0;
    if(!d->trainer)return -1;
    if(d->trainer->split && d->battle.index[slot]!=BATTLE_NO_SLOT)
        return d->battle.index[slot]>=d->trainer->split?2:1;
    return slot==3 && d->trainer->partner_class?2:1;
}

void duel_stand(const Duel *d,int owner,float *x,float *z) {
    float distance=d->home.distance;
    if(owner==3) {
        *x=fmaxf(2.83f,.54f*(distance-4.26f)+.59f);
        *z=4.26f;
        return;
    }
    if(!owner) {
        if(d->battle.safari.active) {duel_position(d,0,x,z);return;}
        *x=fminf(-2.83f,-.56f*(distance-4.26f)-.59f);
        *z=4.26f;
        return;
    }
    *z=-(d->battle.doubles?5.73f:4.04f)-.90f*d->back-(owner==1 && d->battle.doubles?.36f:0);
    float depth=distance-*z;
    if(d->trainer && d->trainer->partner_class)
        *x=owner==1?-.066f*depth:.242f*depth;
    else *x=d->battle.doubles?.244f*depth:.368f*depth;
}

// A compact throw for the opposite team and a doubles teammate. The
// first draw and the switch close-up retain the longer original timing.
static Lens team_shot(const Duel *d,int slot) {
    int owner=duel_owner(d,slot);
    float x,z,mx,mz;
    duel_stand(d,owner,&x,&z);
    duel_position(d,slot,&mx,&mz);
    float t=d->elapsed;
    float side=(slot&1)?1.f:-1.f;
    float a=owner==3?-2.69f:owner?.051f:2.69f;
    Lens draw={x-.18f*side,1.15f,z,a,.055f,4.14f};
    Lens release={x-.19f*side,1.27f,z,a+.20f,.034f,4.65f};
    // Frame the thrower beside the landing point. If their marks line
    // up, look across the lane until even an open wing clears the face.
    Lens landing=portrait_view(d,slot,3.10f,.173f,4.27f);
    if(owner && owner!=3) {
        float gap=fabsf(mx-x);
        float range=fmaxf(1.4f,mz-z);
        float reach=fminf(3.48f,.44f*landing.distance+.46f);
        float yaw=asinf(fminf(.86f,reach/sqrtf(gap*gap+range*range)))-atan2f(gap,range);
        landing.yaw=(mx>=x?-1:1)*fminf(.75f,fmaxf(-.29f,yaw));
        landing.distance=fmaxf(landing.distance,1.41f*gap);
    }
    landing.x=mx+(x-mx)*.36f;
    landing.z=mz+(z-mz)*.23f;
    landing.y=fmaxf(.82f,landing.y);
    landing.distance+=.93f;
    Lens view=dolly(draw,release,t,.02f,DUEL_TEAM_THROW);
    view=dolly(view,landing,t,DUEL_TEAM_THROW-.11f,DUEL_TEAM_LAND+.24f);
    // A straight cut at the end avoids orbiting through the other
    // three actors on the return from a reverse shot.
    return view;
}

static Lens order_shot(const Duel *d,int actor) {
    int owner=duel_owner(d,actor);
    float x,z;
    duel_stand(d,owner,&x,&z);
    // A scripted address faces the player. Leave the lower third for
    // the same nameplate and dialogue panel used on the island.
    if(d->last_mon && d->battle.event.kind==BE_SEND) {
        float u=smooth01(clamp01(d->order_time/1.08f));
        return (Lens){x-.10f,1.46f,z,-.32f-.13f*u,.016f,3.04f-.27f*u};
    }
    float u=smooth01(clamp01(d->order_time/DUEL_ORDER));
    float dir=owner==3?-1.805f:owner?.203f:1.805f;
    float eye=!owner && d->battle.environment==BENV_UNDERWATER?1.49f:1.39f;
    return (Lens){x+(owner?-.14f:.047f),eye-.118f*u,z-(owner?0:.15f),
                  dir+(owner?.165f:-.195f)*u,.022f,3.32f+.38f*u};
}

// In a wide shot solve the projected horizontal bounds of every participant.
// A short but broad monster can need more room than the person behind it.
static void frame_bounds(float *left,float *right,float x,float z,float high,float radius,
                         float cs,float sn,float ct,float st) {
    float u=cs*x-sn*z;
    float margin=radius+.439f*(ct*(sn*x+cs*z)+st*high);
    *left=fminf(*left,u-margin);
    *right=fmaxf(*right,u+margin);
}
static Lens sideline(const Duel *d,float t) {
    float k=smooth01(clamp01(t/5.33f));
    float yaw=.496f+.253f*k,pitch=d->battle.doubles?.413f-.026f*k:.238f-.043f*k;
    float cs=cosf(yaw),sn=sinf(yaw),ct=cosf(pitch),st=sinf(pitch);
    float left=0,right=0,x,z;
    bool duo=d->battle.doubles;
    for(int i=0;i<(d->battle.guest_class?4:d->trainer->partner_class?3:2);i++) {
        duel_stand(d,i,&x,&z);
        frame_bounds(&left,&right,x,z,2.29f,.49f,cs,sn,ct,st);
    }
    float far=0;
    for(int i=0;i<(duo?4:2);i++) {
        uint16_t id=duel_species(d,i);
        if(!id || !d->visible[i])continue;
        DuelSize size=duel_size(id);
        const Silhouette *s=&silhouettes[id];
        duel_position(d,i,&x,&z);
        float r=fmaxf(fmaxf(s->left,s->right),fmaxf(s->far_left,s->far_right));
        frame_bounds(&left,&right,x,z,size.top,r*size.height/96.f,cs,sn,ct,st);
        if(i&1)far=fmaxf(far,size.top);
    }
    float center=.5f*(left+right);
    float y=duo?-.23f+fmaxf(0,far-2.1f)*.34f:-.12f;
    return (Lens){cs*center,y,-sn*center,yaw,pitch,
                  fmaxf(10.5f,(right-left)/.878f-st*y)};
}
