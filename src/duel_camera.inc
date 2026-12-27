// The inspection lens lives entirely in presentation state. Its ring
// follows the two player slots, the two opposing slots, Orange and the
// trainers behind the far team. Skipping a mark never selects a target.
static bool view_available(const Duel *d,unsigned view) {
    if(!view)return true;
    if(view>=LOOK_TRAINER) {
        int owners=d->battle.guest_class?4:d->trainer?(d->trainer->partner_class?3:2):1;
        return view-LOOK_TRAINER<(unsigned)owners;
    }
    int i=view-1;
    if((!d->battle.doubles && i>=2) || !d->visible[i] || !d->battle.mon[i].hp ||
       !duel_species(d,i))return false;
    const BattleEffects *e=&d->battle.effect[i];
    return !e->charging || (e->last_move!=BD_FLY && e->last_move!=BD_BOUNCE &&
                            e->last_move!=BD_DIG && e->last_move!=BD_DIVE);
}

static void next_focus(Duel *d) {
    static const uint8_t next[]={1,3,4,2,LOOK_TRAINER,LOOK_TRAINER+1,LOOK_TRAINER+2,LOOK_TRAINER+3,0};
    BattleCamera *v=&d->look;
    do v->focus=next[v->focus];while(!view_available(d,v->focus));
    if(!v->focus)v->goal=d->home;
    else if(v->focus>=LOOK_TRAINER) {
        int owner=v->focus-LOOK_TRAINER;
        float x,z;
        duel_stand(d,owner,&x,&z);
        float center=!owner && d->battle.environment==BENV_UNDERWATER?1.21f:1.09f;
        v->goal=(Lens){x,center,z,owner==3?-2.85f:owner?-.10f:2.85f,.096f,3.94f};
    } else {
        int i=v->focus-1;
        uint16_t id=duel_species(d,i);
        v->goal=portrait_view(d,i,i&1?-.077f:2.86f,.157f,1.32f);
        if(id==BD_EXEGGUTOR_ALOLA) {
            // The regular angle frames its legs. A deliberate inspection
            // can see the entire coconut crown, even on the far team.
            v->goal.y=duel_size(id).top*.49f;
        }
    }
    v->base=v->goal.distance;
}

static float orbit_input(float axis,bool digital) {
    if(digital)return axis>0?1:axis<0?-1:0;
    float a=clamp01((fabsf(axis)-STICK_CENTER)/(1.f-STICK_CENTER));
    return copysignf(a*(.46f+.54f*a),axis);
}

static float short_angle(float a) {
    const float pi=3.14159265f;
    if(a>pi)a-=2*pi;
    if(a<-pi)a+=2*pi;
    return a;
}

static void follow_view(Duel *d,const Lens *to,float dt) {
    Lens *c=&d->camera;
    float k=1.f-expf(-dt*9.4f);
    c->yaw=short_angle(c->yaw+short_angle(to->yaw-c->yaw)*k);
    c->pitch+=(to->pitch-c->pitch)*k;
    c->x+=(to->x-c->x)*k;
    c->y+=(to->y-c->y)*k;
    c->z+=(to->z-c->z)*k;
    c->distance+=(to->distance-c->distance)*k;
}

// L stays independent of R even while both shoulders are pressed.
// R alone can preview an actor without leaving the battle menu. With L
// held, frame a clean shot and keep the menu and RNG completely still.
bool duel_frame_input(Duel *d,Controls c,MenuInput *input,float dt) {
    BattleCamera *v=&d->look;
    if(d->battle.phase!=BATTLE_CHOICE || d->demo || d->showcase || d->forfeit ||
       d->pack->screen!=PACK_CLOSED) {
        *v=(BattleCamera){0};
        return false;
    }
    bool held=c.camera_hold;
    bool focus=c.camera_next;
    bool lean=fabsf(c.right)>STICK_CENTER || fabsf(c.up)>STICK_CENTER;
    if(v->held && !held) {
        // Don't turn a held zoom into a new move or a different target
        // as the stick springs back. Buttons remain usable on release.
        v->held=false;
        v->focus=0;
        v->neutral=lean;
        v->returning=true;
        d->wide=false;
        d->elapsed=0;
    }
    if(v->neutral) {
        if(!lean)v->neutral=false;
        else input->x=input->y=0;
    }
    if(held && !v->held) {
        if(!v->focus) {
            v->goal=d->camera;
            v->base=v->goal.distance;
        }
        v->held=true;
    }
    if(focus)next_focus(d);
    if(held || focus) {
        *input=(MenuInput){0};
        d->elapsed=0;
        v->returning=!v->focus && !held;
        d->wide=false;
        if(held) {
            float turn=orbit_input(c.right,c.digital),zoom=orbit_input(c.up,c.digital);
            v->goal.yaw=short_angle(v->goal.yaw+turn*1.87f*dt);
            if(zoom) {
                float limit=fmaxf(v->base*1.88f,d->home.distance*1.16f);
                v->goal.distance=between(v->goal.distance*expf(-zoom*1.38f*dt),
                                         fmaxf(.74f,v->base*.49f),limit);
            }
        }
        return true;
    }
    if(v->focus && (input->x || input->y || input->ok || input->back ||
                     input->z || input->start || c.team || input->more)) {
        v->focus=0;
        v->returning=true;
        d->elapsed=0;
        if(input->back)input->back=false;
    }
    return false;
}
