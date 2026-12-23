// Root motion is presentation only. Measure elapsed time around the one
// contact shared with the hit spark, sound, recoil clip and HP change.
static float approach(float seconds,float start,float end) {
    return smooth01(clamp01((seconds-start)/(end-start)));
}
static void seismic_arc(float t,int actor,int victim,float x[4],float y[4],float z[4],
                        float yaw[4],float dx,float dz,float stop,float height) {
    // Dash in, catch the opponent, lift together, release, then land first.
    // The victim returns to its own position at impact. Recoil moves it
    // away from there, so neither trajectory follows the other by accident.
    float run=approach(t,-1.76f,-1.29f);
    float away=approach(t,-.83f,-.29f);
    float carry=approach(t,-1.32f,-1.03f)*(1-approach(t,-.76f,0));
    float leap=clamp01((t+1.19f)/.96f);
    float flight=clamp01((t+1.28f)/1.28f);
    float rotate=approach(t,-1.21f,-.13f);
    float high=4*flight*(1-flight);
    float amount=stop*run*(1-away);
    x[actor]+=dx*amount;
    z[actor]+=dz*amount;
    y[actor]+=3.85f*leap*(1-leap);
    x[victim]-=dx*carry*(1-stop)*.77f;
    z[victim]-=dz*carry*(1-stop)*.77f;
    y[victim]+=high*(1.94f+.43f*height);
    yaw[victim]+=6.2831853f*(rotate-1);
}
// x, y and z already include the native clip's root offset and recoil.
// Always aim along the line between the original two roster positions.
// A bounced hit, an ally and the outside lanes in doubles all use it.
static float attack_contact(DuelSize actor,DuelSize target,float ha,float hv,float distance) {
    // Reach is the 93rd percentile of each model's front vertices.
    // The last few extremities can overlap, the bodies should stay apart.
    float front=actor.reach*ha+target.reach*hv;
    float padding=.069f*(fminf(3.f,ha)+fminf(3.f,hv))+.048f;
    return fminf(distance*.76f,front*(.835f+.158f*approach(front,1,2.2f))+padding);
}

void duel_attack(const Duel *d,float x[4],float y[4],float z[4],float yaw[4],const float h[4]) {
    const MoveFx *f=&d->fx;
    const BattleEvent *e=&d->battle.event;
    if(!f->data || d->battle.phase!=BATTLE_EVENT)return;
    int a=f->actor,v=f->target;
    if(a>=4 || v>=4 || a==v || h[a]<.02f || h[v]<.02f)return;
    const BdMove *m=bd_move(f->move);
    if(!m)return;
    bool wind=e->kind==BE_USED;
    bool hit=e->kind==BE_DAMAGE || (e->kind==BE_EFFECT && e->doll);
    bool attack=m->category!=BD_STATUS && !f->charge;
    if(!wind && !attack)return;
    float u,w,p,q;
    duel_position(d,a,&u,&w);
    duel_position(d,v,&p,&q);
    float dx=p-u,dz=q-w;
    float t=wind?d->elapsed-d->duration-.085f:d->elapsed-.085f;
    float face=wind?approach(d->elapsed,0,.12f):1-approach(t,.08f,.42f);
    if(!attack)face*=1-approach(d->elapsed,d->duration-.26f,d->duration);
    if(face<=0 && t>=.48f)return;
    float angle=atan2f(dx,dz)-yaw[a];
    if(angle>3.141593f)angle-=6.2831853f;
    if(angle< -3.141593f)angle+=6.2831853f;
    yaw[a]+=angle*face;
    if(!attack)return;
    FxPath path=move_fx_path(f->move);
    if(path==PATH_FIXED && !(m->flags&BD_MOVE_CONTACT))return;
    float distance=sqrtf(dx*dx+dz*dz);
    if(distance<.01f)return;
    // Preserve space for the snout, chest, wings and a Substitute in
    // front of a large opponent. Two adjacent allies start much closer.
    float gap=attack_contact(duel_size(duel_species(d,a)),duel_size(duel_species(d,v)),h[a],h[v],distance);
    float stop=1-gap/distance;
    if(path==PATH_TOSS) {
        if(t<0 && (wind || hit))seismic_arc(t,a,v,x,y,z,yaw,dx,dz,stop,h[a]);
        return;
    }
    // Short stationary swings keep their original reach. Do not run a
    // Vine Whip or a Power Whip up to the end of its own extended vine.
    if(path==PATH_FIXED) {
        if(f->move==BD_VINE_WHIP || f->move==BD_POWER_WHIP)return;
        float lean=fminf(.54f/distance,stop)*approach(t,-.32f,-.025f)*(1-approach(t,.035f,.39f));
        x[a]+=lean*dx;z[a]+=lean*dz;
        return;
    }
    // Hold back through the first half of a cut so the shoulder can
    // turn into it. A bite dips lower and closes over a shorter arc.
    bool swing=path==PATH_SWING,snap=path==PATH_SNAP;
    float windup=swing?.386f:snap?.299f:path==PATH_DASH?.235f:path==PATH_SOAR?.58f:path==PATH_LEAP?.54f:
                  path==PATH_DIG?.58f:path==PATH_FLY?.53f:.415f;
    float out=approach(t,-windup,-.014f);
    float back=approach(t,.042f,.47f);
    float span=out*(1-back);
    float lean=path==PATH_RAM?.113f*approach(t,-windup-.17f,-windup)*(1-out):0;
    if(swing || snap) {
        float sign=(a&1?-1.f:1.f)*(f->move==BD_NIGHT_SLASH?-1.f:1.f);
        float curl=approach(t,-windup-.19f,-windup*.82f)*(1-approach(t,-.18f,0));
        float sweep=swing?-.32f*curl+.21f*span:.13f*curl-.096f*span;
        yaw[a]+=sign*sweep;
        lean+=(snap?.086f:.14f)*curl;
        float drift=sign*span*(1-out)*.44f/distance;
        x[a]+=dz*drift;z[a]-=dx*drift;
    }
    float step=stop*span-lean/distance;
    x[a]+=step*dx;z[a]+=step*dz;
    // A short hop back gives the planted idle a clear start. No foot
    // slide or extra contact upon rejoining the ally on the near side.
    float height=path==PATH_LEAP?1.04f:path==PATH_SOAR?.77f:path==PATH_DASH?.061f:
                 swing?.123f:snap?.18f:path==PATH_RAM?.146f:0;
    float arc=clamp01(1+t/windup);
    y[a]+=4*height*arc*(1-arc)+back*(1-back)*(path==PATH_FLY?2.31f:.94f);
    if(path==PATH_SOAR || f->move==BD_ROLLING_KICK || f->move==BD_DRILL_RUN)
        yaw[a]+=(a&1?-1:1)*.43f*4*out*(1-out);
}
