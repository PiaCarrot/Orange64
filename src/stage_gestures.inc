// Five of the Wii scripts animate an actor or the camera exclusively.
// Reuse the loaded rig. The same timestamp keeps its streamed keys in
// place, and the final draw of the real actor restores its joint sockets.
static void after_image(int i,float x,float y,float z,float yaw,float h,float seconds,float alpha) {
    if(alpha<.02f)return;
    rdpq_mode_push();
    rdpq_set_fog_color(RGBA32(0,0,0,(uint8_t)(255*alpha)));
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
    monster_draw(i,x,y,z,yaw,h,seconds);
    rdpq_mode_pop();
}

static void actor_gesture(const Duel *d,const float x[4],const float y[4],const float z[4],
                          const float yaw[4],const float h[4],const bool doll[4]) {
    const MoveFx *f=&d->fx;
    int j=f->actor,k=f->target;
    if(j>=4 || k>=4 || h[j]<=.02f || doll[j])return;
    float t=duel_fx_time(d)/f->seconds;
    float scale=fminf(1.22f,.62f+h[j]*.31f);
    if(f->move==BD_AGILITY) {
        float phase=5.f*fminf(1,fmaxf(0,(t-.08f)/.84f));
        int at=phase>=5?4:(int)phase;
        float a=ease(phase-at,0,.52f);
        Pt old=P(0,0,0);
        float start=(.08f+.84f*at/5)*f->seconds;
        FxPose p=move_fx_pose(f,j,duel_fx_time(d));
        FxPose q=move_fx_pose(f,j,start);
        old.x=x[j]+q.x-p.x;old.z=z[j]+q.z-p.z;
        after_image(j,old.x,y[j]-p.y,old.z,yaw[j],h[j],d->clock,.32f*sinf(a*3.141593f));
    } else if(f->move==BD_DOUBLE_TEAM) {
        float u=ease(t,.09f,.44f)*(1-ease(t,.58f,.92f));
        for(int i=-1;i<=1;i+=2) {
            float side=i*u*scale*(.83f+.079f*cosf(18*t));
            float depth=-.21f;
            after_image(j,x[j]+side*cs+depth*sn,y[j],z[j]-side*sn+depth*cs,
                        yaw[j],h[j],d->clock,.42f*u);
        }
    } else if(f->move==BD_ROLE_PLAY && d->visible[k] && !doll[k] && j!=k) {
        float pulse=ease(t,.09f,.41f)*(1-ease(t,.63f,.97f));
        float gap=.24f*scale;
        after_image(k,x[j]+sn*gap,y[j]+.03f,z[j]+cs*gap,yaw[j],
                    h[j]*(.93f+.24f*pulse),d->clock,.59f*pulse);
    }
}

// The matrix is only borrowed once per frame. Center the scaling about
// the moving feet so the three hops settle onto the original shadow.
static void splash_body(const Duel *d,int j,float x,float y,float z,float yaw,float h) {
    static T3DMat4FP squash __attribute__((aligned(16)));
    float phase=3.f*fminf(1,fmaxf(0,(duel_fx_time(d)/d->fx.seconds-.055f)/.895f));
    int leg=(int)phase;
    float step=phase-leg,lo=leg?-1.f:0,hi=leg>=2?0:-1.f;
    float a=step<.5f?lo+(1-lo)*ease(step,0,.5f):1+(hi-1)*ease(step,.5f,1);
    if(phase>=3.f)a=0;
    float sx=1-.05f*a,sy=1+.1f*a;
    t3d_mat4fp_from_srt_euler(&squash,(float[]){sx,sy,sx},(float[]){0,0,0},
        (float[]){x*SCALE*(1-sx),y*SCALE*(1-sy),z*SCALE*(1-sx)});
    data_cache_hit_writeback(&squash,sizeof(squash));
    t3d_matrix_push(&squash);
    monster_draw(j,x,y,z,yaw,h,d->clock);
    t3d_matrix_pop(1);
}

// Cut to the front for individual gestures. Keep a stable ground mark
// while a body jumps or multiplies. Reserve the space above the crown
// for signs, and a clear bottom band for the two-line announcement.
#include "guard_moves.h"
static int gesture_camera(const Duel *d,Lens *cam,const DuelSize dims[4]) {
    const MoveFx *f=&d->fx;
    if(!f->data || f->actor>=4 || f->target>=4)return -1;
    int m=f->move,j=f->actor;
    if(f->charge) {
        if(move_fx_mesh(f)==FX_TRAVEL)return -1;
        float x,z;
        duel_position(d,j,&x,&z);
        float progress=ease(d->elapsed/d->duration,0,1);
        float top=fminf(3.5f,dims[j].top);
        float dist=fmaxf(4.38f,top*2.41f+1.07f);
        float yaw=(j&1?-.10f:3.02f)-.38f*progress;
        *cam=(Lens){x,top*.46f+.14f,z,yaw,.26f-.11f*progress,dist+.74f*(1-progress)};
        return j;
    }
    if(m==BD_TAILWIND) {
        float x,z;
        duel_position(d,j,&x,&z);
        float u=ease(d->elapsed/d->duration,0,1);
        float gap=fmaxf(6.37f,dims[j].top*2.5f+1.02f);
        if(d->battle.doubles) {
            float ax,az;
            duel_position(d,j^2,&ax,&az);
            x=(x+ax)*.5f;z=(z+az)*.5f;gap=fmaxf(gap,d->home.distance);
        }
        *cam=(Lens){x,.52f+.22f*dims[j].top,z,1.15f+.54f*u,.21f,gap};
        return -1;
    }
    if(field_move(m)) {
        if(m!=BD_MAKE_IT_RAIN) {
            float orbit=ease(d->elapsed/d->duration,0,1);
            *cam=(Lens){0,.52f,-.31f,.22f+.38f*orbit,.45f-.22f*orbit,d->home.distance+1.1f};
        }
        return -1;
    }
    if(guard_move(m)) {
        float x,z;
        duel_position(d,j,&x,&z);
        bool duo=guard_team(m) && d->battle.doubles && dims[j^2].height>.01f;
        float span=0,top=fminf(dims[j].top,3.7f);
        if(duo) {
            float u,v;
            duel_position(d,j^2,&u,&v);
            span=fabsf(u-x);x=(u+x)*.5f;z=(v+z)*.5f;
            top=fmaxf(top,fminf(dims[j^2].top,3.7f));
        }
        float p=ease(d->elapsed/d->duration,.05f,.92f);
        float size=fmaxf(.48f,dims[j].height*dims[j].shadow);
        float dist=fmaxf(4.22f+span,top*2.61f+1.11f);
        dist=fmaxf(dist,span+size*4.63f+1.2f);
        float yaw=(j&1?-.62f:2.52f)+.46f*p;
        *cam=(Lens){x,.12f+top*.46f,z,yaw,.24f-.112f*p,dist+.42f*(1-p)};
        return j;
    }
    bool sign=m==BD_METRONOME || m==BD_HELPING_HAND || m==BD_REST;
    if(m==BD_HELPING_HAND || m==BD_TICKLE)j=f->target;
    else if(m!=BD_ROLE_PLAY && m!=BD_NATURE_POWER &&
            (j!=f->target || move_fx_mesh(f)!=FX_PARTICLES || bd_move(m)->category!=BD_STATUS))return -1;
    if(m==BD_SUBSTITUTE || m==BD_BATON_PASS || m==BD_TELEPORT)return -1;
    float top=dims[j].top;
    float x,z;
    duel_position(d,j,&x,&z);
    float t=ease(d->elapsed/d->duration,0,1);
    float yaw=(j&1?-.18f:2.90f)+(t-.5f)*(m==BD_NATURE_POWER?.92f:.34f);
    float extra=sign?.56f:m==BD_SPLASH?.73f:m==BD_DOUBLE_TEAM?.35f:.08f;
    float width=fmaxf(.48f,dims[j].height*dims[j].shadow);
    float gap=fmaxf(fmaxf(2.82f,top*2.50f+.47f),width*3.96f);
    gap+=1.47f*extra;
    if(m==BD_AGILITY || m==BD_DOUBLE_TEAM)gap+=1.04f;
    gap+=.24f*(1-t);
    float shift=gap*.05f;
    float y=top*.423f+extra*.38f;
    *cam=(Lens){x-cosf(yaw)*shift,y,z+sinf(yaw)*shift,yaw,.17f-.055f*t,gap};
    return j;
}
