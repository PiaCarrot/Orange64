#pragma GCC push_options
#pragma GCC optimize("Os")
#include "stage_pages.inc"
#include "move_analogs.inc"
#include "stage_gestures.inc"

typedef struct {
    Pt from,launch,to;
    float near,front,head,top,caster,size,dir,time,hit;
    int tick,move;
    FxMesh mesh;
    bool self,status;
} ParticleShot;
#include "stage_props.inc"
#include "stage_trails.inc"

static Color particle_color(int i,float t) {
    ParticleLayer *l=&emit.layers[i];
    if(l->format&1)return 0xffffff;
    uint32_t c=color_mix(particle_rgb(l->first),particle_rgb(l->last),(unsigned)(t*255));
    if(((c>>16)+(c>>8&255)+(c&255))<78)c=color_mix(c,0xab92d4,65);
    return c;
}

static bool arc_texture(int k) {
    switch(k) {
        case 0:case 1:case 4:case 8:case 12:case 19:case 20:
        case 24:case 47:case 50:case 51:case 86:case 87:case 88:case 89:
        case 91:case 95:case 98:case 111:case 136:case 148:case 199:
        case 216:case 243:case 289:case 290:return true;
        default:return false;
    }
}

static void particle_stamp(int i,int tick,Pt p,float width,float angle,Color c,float alpha) {
    if(alpha<.02f || width<.03f)return;
    particle_bind(i,tick);
    const ParticleLayer *l=&emit.layers[i];
    if(arc_texture(l->key))particle_ring(p,.55f*width,angle,c,alpha);
    else particle_card(p,width,width*l->height/l->width,angle,c,alpha);
}

static void particle_hit(const ParticleShot *s) {
    // The peak straddles first contact. Some of the short source scripts
    // end exactly on the attack frame. Allow them a visible lead-in.
    float t=s->time;
    float start=fmaxf(.03f,s->hit-.36f),u=(t-start)/(1-start);
    if(u<=0 || u>=1)return;
    float pulse=ease(u,0,.31f)*(1-ease(u,.48f,1));
    Pt p=facing_point(s->to,0,0,s->front);
    int tick=s->tick;
    float w=(.84f+.45f*u)*s->size;
    float angle=s->dir*(.25f-.54f*u);
    int accent=particle_find(39);
    if(accent>=0) {
        particle_bind(accent,tick);
        for(int j=0;j<3;j++) {
            Pt a=facing_point(p,s->dir*(-.56f+j*.16f)*w,w*(.58f-j*.08f),.025f);
            Pt b=facing_point(a,s->dir*.78f*w,-w,0);
            particle_strip(a,line_point(a,b,ease(u,.07f*j,.38f+.07f*j)),.061f,.119f,0xfffca2,pulse,false);
        }
    }
    for(int i=0;i<emit.cue.count && i<3;i++) {
        ParticleLayer *l=&emit.layers[i];
        if(i==accent || ((l->format>>2)==1 && i))continue;
        float scale=i==0?1.09f:i==1?.76f:.55f;
        Color c=particle_color(i,t);
        particle_stamp(i,tick,p,w*scale,i==0?angle:-angle,c,pulse*(i?.86f:1.f));
    }
}

#include "stage_motifs.inc"

static void particle_cast(const ParticleShot *s) {
    float t=s->time;
    float scale=s->self?s->caster:s->size;
    Pt center=s->self?s->from:s->to;
    float top=s->self?s->head:s->top;
    float depth=s->self?s->near:s->front;
    float pulse=ease(t,.025f,.23f)*(1-ease(t,.77f,.998f));
    Pt p=facing_point(center,0,0,depth);
    if(s->move==BD_SWORDS_DANCE) {
        // The original glints travel with the points of the solid blades.
        float w=blade_extent(s->size,t);
        if(w>.06f) {
            particle_bind(3,s->tick);
            for(int i=0;i<4;i++) {
                Pt hilt=blade_anchor(s->to,s->size,t,i);
                Pt tip=facing_point(hilt,0,w,.011f);
                float k=w*(.31f+.12f*sinf(26*t+1.65f*i));
                particle_card(tip,k,k,t,0xfff099,pulse);
            }
        }
        return;
    }
    if(s->move==BD_REST) {
        particle_bind(0,s->tick);
        for(int i=0;i<3;i++) {
            float u=unit_cycle(t*1.28f+i*.333f);
            float w=scale*(.20f+.24f*u);
            Pt at=facing_point(center,-.41f*scale-.41f*u,top*.69f+u*.48f,depth);
            particle_card(facing_point(at,-.022f,-.022f,0),w,w,u*.42f,0x2f235f,pulse);
            particle_card(at,w,w,u*.42f,0xc3f1ff,pulse);
        }
        return;
    }
    for(int i=0;i<emit.cue.count && i<3;i++) {
        float u=unit_cycle(t*1.5f+i*.333f);
        int k=emit.layers[i].key;
        Color c=particle_color(i,t);
        if(i==0 && (k==204 || k==200 || k==265 || k==268 || k==269 || k==275 || k==304)) {
            particle_stamp(i,s->tick,facing_point(p,.22f,top+.20f*scale,0),scale*.6f*pulse,
                           .13f*cosf(14*t),c,pulse);
        } else if(i==0) {
            particle_stamp(i,s->tick,p,scale*(1.42f+.18f*sinf(t*13))*pulse,.16f*sinf(10*t),c,pulse*.84f);
        } else {
            for(int j=0;j<4;j++) {
                float ang=j*1.57f+i+t*5;
                float v=unit_cycle(u+j*.25f);
                float w=scale*(.13f+.33f*v);
                float r=scale*(.51f+.062f*sinf(7*t+j));
                Pt at=facing_point(center,r*cosf(ang),scale*(v-.37f),r*sinf(ang));
                particle_stamp(i,s->tick,at,w,ang*.1f,c,pulse*sinf(v*3.14159f));
            }
        }
    }
}

static void particle_flight(const ParticleShot *s) {
    float t=s->time;
    const ParticleCue *cue=&emit.cue;
    float marker=cue->cut+cue->delay;
    float launch=(cue->flags&1) && cue->ready<cue->cut && cue->delay<255 && marker>1?
        fminf(.62f,cue->ready/marker):.25f;
    float at=s->status?.68f:s->hit;
    float u=ease(t,at*launch,at);
    float pulse=ease(t,.02f,.18f)*(1-ease(t,at,.9999f));
    float gain=.30f+.46f*ease(t,0,at*launch+.01f);
    for(int i=0;i<emit.cue.count && i<3;i++) {
        ParticleLayer *l=&emit.layers[i];
        int role=l->format>>2;
        Color c=particle_color(i,t);
        if(role==2 && i) {
            if(u<.50f)continue;
            float k=ease(u,.5f,1)*(1-ease(t,at,1));
            Pt p=facing_point(s->to,0,0,s->front);
            particle_stamp(i,s->tick,p,s->size*(i==1?1.2f:.74f),.08f*sinf(t*16),c,k);
        } else if(l->format&2 && u>.03f) {
            particle_bind(i,s->tick);
            Pt q=line_point(s->launch,s->to,u);
            particle_strip(s->launch,q,.11f,.19f,c,pulse,false);
        } else {
            int n=i?2:4;
            for(int j=0;j<n;j++) {
                float v=fmaxf(0,u-.084f*j);
                float size=gain*(1.f-.18f*j);
                Pt p=line_point(s->launch,s->to,v);
                float r=sinf(v*3.141593f);
                p.y+=r*(.21f+.10f*cosf(18*t+j+i));
                p=facing_point(p,i?.29f*r*cosf(20*t+i):0,0,v*s->front);
                particle_stamp(i,s->tick,p,size*(i?.56f:1),.2f*sinf(t*21+j),c,pulse*(1.f-.19f*j));
                if(u<=.02f)break;
            }
        }
    }
}

static bool particle_draw(const ParticleShot *s) {
    if(particle_prop(s) || particle_trail(s) || particle_motif(s))return true;
    if(s->mesh==FX_WEATHER || s->mesh==FX_BREAKER || s->mesh==FX_WHIRL) {
        if(s->mesh==FX_WEATHER)particle_cast(s);
        else if(s->time>.41f)particle_hit(s);
    } else if(s->self || emit.cue.kind==PFX_CAST)particle_cast(s);
    else if(emit.cue.kind==PFX_PHASED && s->mesh==FX_PARTICLES)particle_flight(s);
    else particle_hit(s);
    return true;
}

static bool particles(const Duel *d,FxMesh mesh,const float x[4],const float y[4],const float z[4],
                      const float h[4],const DuelSize dims[4],const bool doll[4]) {
    const MoveFx *f=&d->fx;
    int a=f->actor,b=f->target;
    unsigned visual=move_analog(f->move);
    if(a>=4 || b>=4 || !particle_select(visual))return false;
    if(!emit.cue.count)return !doll[a];
    if(f->frames<2)return false;
    const BdMove *move=bd_move(f->move);
    bool all=move->target==BD_MOVE_TARGET_ALL_OTHERS;
    bool spread=d->battle.doubles && (all || move->target==BD_MOVE_TARGET_BOTH_FOES);
    float duration=f->seconds;
    float time=duel_fx_time(d);
    ParticleShot s={.move=visual,.time=time/duration,.tick=(int)(time*30),
        .hit=fminf(.995f,fmaxf(.31f,f->strike/duration)),.mesh=mesh,.status=move->category==BD_STATUS};
    float base=doll[a]?.5f:monster_center_height(a);
    s.from=P(origin_x+x[a],y[a]+h[a]*base,origin_z+z[a]);
    s.head=fmaxf(.36f,h[a]*(doll[a]?.51f:.92f-base));
    s.near=fminf(1.19f,.064f+fmaxf(.32f,dims[a].shadow*h[a]));
    s.caster=fminf(1.72f,.67f+h[a]*.43f);
    float p[3];
    s.launch=s.from;
    if(!doll[a] && h[a]>.02f && monster_launch_point(a,p))
        s.launch=P(origin_x+p[0],p[1],origin_z+p[2]);
    else s.launch.y+=.18f*h[a];
    // Opaque models and scenery already occupy Z. Translucent marks can
    // pass behind a shoulder without punching holes through the next one.
    rdpq_mode_push();
    rdpq_set_mode_standard();
    rdpq_mode_antialias(AA_NONE);
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_persp(true);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_alphacompare(3);
    rdpq_set_env_color(RGBA32(70,59,99,255));
    t3d_state_set_drawflags(T3D_FLAG_TEXTURED|T3D_FLAG_DEPTH|T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    bool shown=false;
    for(int j=0;j<4;j++) {
        if(spread?(j==a || (!all && (j&1)==(a&1))):j!=b)continue;
        if(h[j]<=.02f && f->move!=BD_ROLE_PLAY)continue;
        float middle=doll[j]?.5f:monster_center_height(j);
        s.to=P(origin_x+x[j],y[j]+h[j]*middle,origin_z+z[j]);
        s.front=fminf(1.37f,.094f+fmaxf(.34f,dims[j].shadow*h[j]));
        s.size=fminf(1.78f,.68f+h[j]*.43f);
        s.top=fmaxf(.34f,h[j]*(doll[j]?.51f:.92f-middle));
        s.dir=s.to.x*cs-s.to.z*sn>=s.from.x*cs-s.from.z*sn?1:-1;
        s.self=j==a;
        shown|=particle_draw(&s);
    }
    submit();
    rdpq_mode_pop();
    return shown;
}
#pragma GCC pop_options
