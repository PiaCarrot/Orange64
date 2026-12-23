// Psychic effects are volumes in the same coordinates as the two models.
// Keep the far side of a ring hidden by the actor and the near side luminous.
// All the transparent strips share the air pass and its 64-vertex batches.
enum { MIND_SWARM=1,MIND_ORBIT,MIND_RAY,MIND_SIGHT,MIND_CUT,MIND_FOCUS };
static int mind_move(unsigned move) {
    switch(move) {
    case BD_PSYSHOCK:case BD_PSYSTRIKE:case BD_PSYCHO_BOOST:case BD_DREAM_EATER:
        return MIND_SWARM;
    case BD_PSYCHIC_M:case BD_CONFUSION:case BD_EXTRASENSORY:case BD_EERIE_SPELL:
        return MIND_ORBIT;
    case BD_PSYBEAM:case BD_TWIN_BEAM:case BD_PSYWAVE:case BD_HYPNOSIS:
    case BD_FREEZING_GLARE:case BD_LUSTER_PURGE:return MIND_RAY;
    case BD_FUTURE_SIGHT:case BD_DOOM_DESIRE:return MIND_SIGHT;
    case BD_PSYCHO_CUT:return MIND_CUT;
    case BD_KINESIS:case BD_CALM_MIND:case BD_MEDITATE:case BD_AMNESIA:
    case BD_MIRACLE_EYE:return MIND_FOCUS;
    default:return 0;
    }
}
static bool mind_doll(const BattleEvent *e) {
    return e->kind==BE_EFFECT && (e->doll==DOLL_HIT || e->doll==DOLL_BREAK);
}
static bool mind_echo(const BattleEvent *e) {
    // Delayed strikes arrive without a move script. A Life Orb could
    // produce another residual event on the caster in this same action.
    bool doll=mind_doll(e);
    if(e->side==e->target && ((e->kind==BE_RESIDUAL && e->amount>0) || doll) &&
       (e->move==BD_FUTURE_SIGHT || e->move==BD_DOOM_DESIRE))return true;
    return (e->kind==BE_DAMAGE || doll) && e->move==BD_TWIN_BEAM;
}
static AirInk mind_ink(unsigned move) {
    switch(move) {
    case BD_FREEZING_GLARE:case BD_CALM_MIND:case BD_FUTURE_SIGHT:
        return (AirInk){0x3d2fca,0xa3fdff,0x498aff};
    case BD_LUSTER_PURGE:case BD_DOOM_DESIRE:case BD_EXTRASENSORY:case BD_MIRACLE_EYE:
        return (AirInk){0xf14e37,0xfffcca,0xffb437};
    case BD_EERIE_SPELL:case BD_DREAM_EATER:case BD_HYPNOSIS:
        return (AirInk){0x34138c,0xe3adff,0x9853ea};
    case BD_PSYCHO_BOOST:case BD_PSYSTRIKE:
        return (AirInk){0x821271,0xffefbb,0xff3a77};
    case BD_CONFUSION:case BD_AMNESIA:case BD_PSYWAVE:
        return (AirInk){0x7945cc,0x86fff2,0x6da8fc};
    default:return (AirInk){0x5b24cb,0xffbcfb,0xf540ac};
    }
}
// The same basis describes the hoops crossing a ray and the tilted
// orbits encircling a combatant. Neither depends on the viewing angle.
typedef struct {Pt u,v;} MindPlane;
static MindPlane mind_tilt(float spin,float tilt) {
    float c=cosf(spin),s=sinf(spin),h=cosf(tilt);
    return (MindPlane){P(c,0,s),P(-s*h,sinf(tilt),c*h)};
}
static Pt mind_point(Pt p,MindPlane plane,float x,float y) {
    return P(p.x+plane.u.x*x+plane.v.x*y,p.y+plane.u.y*x+plane.v.y*y,p.z+plane.u.z*x+plane.v.z*y);
}
static void mind_arc(Pt p,MindPlane plane,float r,float w,float angle,float arc,AirInk ink,int alpha) {
    if(r<.018f || alpha<5)return;
    if(count>BATCH-39)submit();
    // A bevel extending out of the orbital plane gives the band a
    // visible edge when its orbit turns parallel to the eye.
    Pt normal=P(plane.u.y*plane.v.z-plane.u.z*plane.v.y,
                plane.u.z*plane.v.x-plane.u.x*plane.v.z,
                plane.u.x*plane.v.y-plane.u.y*plane.v.x);
    ink.edge=ink.debris;
    for(int i=0;i<=12;i++) {
        float t=i/12.f,a=angle+arc*t,u=cosf(a),v=sinf(a);
        float fade=4*t*(1-t),width=w*(.14f+.86f*fade);
        Pt outer=mind_point(p,plane,u*(r+width),v*(r+width));
        Pt inner=mind_point(p,plane,u*(r-.15f*width),v*(r-.15f*width));
        float rise=width*.75f;
        outer.x+=normal.x*rise;outer.y+=normal.y*rise;outer.z+=normal.z*rise;
        air_edge(outer,inner,ink,(int)(alpha*(.53f+.47f*fade)),i);
    }
}
// A rotating octahedral crystal with two cold facets and a bright tip.
static void mind_gem(Pt p,float r,float phase,AirInk ink) {
    if(r<.012f)return;
    if(count>BATCH-6)submit();
    int k=count;
    float c=cosf(phase)*r,s=sinf(phase)*r;
    air_vert(P(p.x+s*.46f,p.y+1.39f*r,p.z-c*.46f),0xffffff,253);
    air_vert(P(p.x-s*.46f,p.y-1.39f*r,p.z+c*.46f),ink.mist,228);
    air_vert(P(p.x+c,p.y,p.z+s),ink.debris,248);
    air_vert(P(p.x-s,p.y+.32f*r,p.z+c),ink.edge,245);
    air_vert(P(p.x-c,p.y,p.z-s),ink.mist,230);
    air_vert(P(p.x+s,p.y-.32f*r,p.z-c),ink.edge,245);
    for(int i=0;i<4;i++) {
        int a=k+2+i,b=k+2+((i+1)&3);
        face(k,a,b);face(k+1,b,a);
    }
}
// Taper to the previous world position. The orthogonal cross section
// keeps a sliver of colour visible even looking down the projectile.
static void mind_tail(Pt a,Pt b,float width,AirInk ink) {
    if(count>BATCH-5)submit();
    int k=count;
    air_vert(a,ink.mist,18);
    air_vert(facing_point(b,width,0,0),ink.debris,100);
    air_vert(facing_point(b,0,width,0),ink.edge,169);
    air_vert(facing_point(b,-width,0,0),ink.debris,100);
    air_vert(facing_point(b,0,-width,0),ink.edge,169);
    for(int i=0;i<4;i++)face(k,k+1+i,k+1+((i+1)&3));
}
static void mind_burst(Pt p,float r,float t,AirInk ink,bool falling) {
    if(t<0 || t>=1)return;
    float expand=1-(1-t)*(1-t),size=(1-t)*r;
    mind_arc(p,mind_tilt(.37f,.48f),r*(.38f+expand),size*.44f,t*5,6.2f,ink,225*(1-t));
    for(int i=0;i<8;i++) {
        float angle=i*2.4f,dist=r*(.48f+expand*(i&1?1.22f:.84f));
        Pt q=P(p.x+cosf(angle)*dist,p.y+dist*((i%3)*.68f-.49f)-r*t*t*.53f,p.z+sinf(angle)*dist);
        Pt tail=falling?P(q.x-.18f,q.y+size*2.13f,q.z+.34f):line_point(q,p,.62f*(1-t));
        mind_tail(tail,q,.104f*size,ink);
        if(falling || (i&1))mind_gem(q,.13f*size,i+10*t,ink);
    }
}
// Collect the individual shards first, then accelerate each along its
// own curved approach. Keep the spread until just before the hit frame.
static void mind_swarm(Pt src,Pt to,MindPlane plane,float p,float time,float r,AirInk ink,unsigned move) {
    bool drain=move==BD_DREAM_EATER,high=move==BD_PSYSTRIKE,boost=move==BD_PSYCHO_BOOST;
    if(drain) {Pt tmp=src;src=to;to=tmp;}
    int n=boost?1:high?7:5;
    float spin=time*(boost?6.f:3.7f),open=ease(p,0,.25f);
    mind_arc(src,plane,.56f*open,.17f,spin,5.8f,ink,210*open*(1-ease(p,.49f,.81f)));
    for(int i=0;i<n;i++) {
        float a=spin+i*6.283185f/n,begin=.38f+i*.21f/n;
        float travel=fmaxf(0,(p-begin)/(1-begin));
        float launch=travel*(.55f+.45f*travel),build=ease(p,.028f*i,.18f+.03f*i);
        float arc=(1-launch)*(.62f+1.14f*launch)*build;
        float u=cosf(a)*arc,v=sinf(a)*arc;
        Pt q=line_point(src,to,launch);
        q=mind_point(q,plane,boost?0:u,(boost?.27f:v)+launch*(1-launch)*(high?4.9f:1.57f));
        float size=(boost?.47f:high?.165f:.15f)*build*(.78f+.29f*r);
        if(launch>.015f) {
            Pt tail=line_point(q,src,.39f);
            tail.y+=launch*(high?.48f:.17f);
            mind_tail(tail,q,size*1.08f,ink);
        }
        if(boost) {
            mind_arc(q,mind_tilt(spin,.81f),size*1.26f,size*.52f,spin,5.9f,ink,216);
            mind_arc(q,mind_tilt(-spin,-.74f),size*1.19f,size*.44f,-spin,5.5f,ink,201);
        }
        mind_gem(q,size,a*3,ink);
    }
}
static void mind_rays(Pt src,Pt to,MindPlane plane,float p,float time,float fade,AirInk ink,unsigned move) {
    bool twin=move==BD_TWIN_BEAM,beam=move==BD_PSYBEAM,pulse=move==BD_PSYWAVE || move==BD_HYPNOSIS;
    float open=ease(p,0,.25f),front=ease(p,.19f,1),back=ease(p,.81f,1.24f),spin=time*11;
    mind_gem(src,.22f*open*fade,spin,ink);
    if(front<=back)return;
    if(!pulse)for(int lane=0;lane<2;lane++) {
        AirInk color=lane?ink:mind_ink(beam?BD_CALM_MIND:twin?BD_EXTRASENSORY:move);
        color.edge=color.debris;
        if(count>BATCH-39)submit();
        for(int j=0;j<=12;j++) {
            float t=j/12.f,d=back+t*(front-back),a=d*(twin?8:15)-spin+3.141593f*lane;
            float wave=.42f+2.32f*d*(1-d),width=wave*(twin?.22f:.14f);
            float u=cosf(a),v=sinf(a);
            Pt q=line_point(src,to,d);
            Pt outer=mind_point(q,plane,u*(width+.22f),v*(width+.22f));
            Pt inner=mind_point(q,plane,u*width,v*width);
            air_edge(outer,inner,color,242*open*fade,j);
        }
    }
    // Spectral wavefronts travel along the actual line between the joints.
    int waves=pulse?4:beam?3:1;
    for(int j=0;j<waves;j++) {
        float d=front*(1.f-(float)j/waves);
        if(d<back || (p>=1 && !pulse))continue;
        Pt q=line_point(src,to,d);
        float width=(pulse?.31f+.43f*d:.29f+.13f*d)*open;
        AirInk hue=beam && j?mind_ink(j==1?BD_LUSTER_PURGE:BD_CALM_MIND):ink;
        mind_arc(q,plane,width,.18f,spin+j*2,6.15f,hue,233*fade*open);
        if(!pulse)mind_gem(q,.144f*fade*open,spin,hue);
    }
}
// A bent silver spoon for Kinesis. The narrow stem and concave bowl
// turn as a single object until the neck folds under the psychic force.
static void mind_spoon(Pt c,float r,float p,float time) {
    float grow=ease(p,0,.19f)*(1-ease(p,.81f,1));
    if(grow<.04f)return;
    float bend=1.72f*ease(p,.31f,.64f),phase=.68f*sinf(time*3.1f),size=r*grow;
    float u=sinf(bend),v=cosf(bend);
    MindPlane plane={P(cs*cosf(phase)+sn*sinf(phase),0,-sn*cosf(phase)+cs*sinf(phase)),P(0,1,0)};
    if(count>BATCH-39)submit();
    for(int j=0;j<=12;j++) {
        bool head=j>=5;
        float q=(j-5)/7.f,w=head?.04f*(1-q)+.21f*sqrtf(4*q*(1-q)):(j==0?.027f:j<3?.088f:.042f);
        float t=head?.82f*q:.16f*(j-5),a=head?u:0,b=head?v:1;
        Pt at=mind_point(c,plane,size*t*a,size*t*b);
        int k=count;
        for(int i=-1;i<=1;i++) {
            float offset=w*size*i;
            Pt point=mind_point(at,plane,b*offset,-a*offset);
            if(!i)point=facing_point(point,0,0,w*size*(head?-.53f:.68f));
            Color shade=i==1?0x3b377e:i<0?0x918be0:head && q<.67f?0x6875a2:0xf8ffff;
            air_vert(point,shade,252*grow);
        }
        if(j)for(int i=k;i<k+2;i++) {
            face(i-3,i-2,i);face(i,i-2,i+1);
        }
    }
    mind_arc(c,mind_tilt(time,.15f),.56f*size,.14f*size,7*time,5.7f,mind_ink(BD_KINESIS),212*grow);
}
// Two gold lids open in front of the eye and close around a floating iris.
static void mind_eye(Pt c,float r,float p,float time) {
    float open=ease(p,0,.26f)*(1-ease(p,.72f,1));
    if(open<.02f)return;
    MindPlane plane={P(cs,0,-sn),P(sn*.27f,.69f*open,cs*.27f)};
    AirInk ink=mind_ink(BD_MIRACLE_EYE);
    for(int i=-1;i<=1;i+=2) {
        Pt q=mind_point(c,plane,0,-i*.41f*r);
        mind_arc(q,plane,.91f*r,.22f*r,i*.47f,i*2.20f,ink,open*250);
    }
    mind_gem(c,.251f*r*open,5*time,mind_ink(BD_CALM_MIND));
}
static void mind_orbit(Pt c,float r,float p,float time,AirInk ink,unsigned move,bool calm) {
    bool trance=move==BD_MEDITATE,amnesia=move==BD_AMNESIA;
    bool eerie=move==BD_EERIE_SPELL;
    float open=ease(p,0,.26f),contract=ease(p,.71f,1);
    float fade=open*(calm?1-contract:1-.52f*contract);
    float spin=time*(calm?2.5f:4.25f)+contract*2;
    float wide=r*(1.27f-.43f*contract)*(.63f+.37f*open);
    if(amnesia){c.y+=r*.68f;wide*=.82f;}
    for(int i=-1;i<=1;i++) {
        if(i==0 && (calm || move==BD_CONFUSION))continue;
        float a=spin*(i<0?-1:1)+i*2.094f;
        MindPlane plane=mind_tilt(.65f+spin*.29f,i*(trance?.11f:eerie?.99f:.63f));
        Pt q=c;
        q.y+=i*(calm?.43f:.24f)*r;
        if(calm)q.y+=r*(p-.5f)*(amnesia?.67f:1.04f);
        AirInk hue=i?ink:mind_ink(BD_CALM_MIND);
        mind_arc(q,plane,wide,(eerie?.39f:.32f)*r,a,eerie?4.f:5.74f,hue,245*fade);
        if(!trance && !eerie)mind_gem(mind_point(q,plane,wide*cosf(a),wide*sinf(a)),r*fade*(calm?.085f:.123f),a,hue);
    }
}
// The cast suspends a slowly closing aperture. Only the real delayed hit
// (or the move viewer) releases the downward shower, even after a switch.
static void mind_sight(Pt c,float r,float p,float time,AirInk ink) {
    float fade=ease(p,0,.25f)*(1-ease(p,.77f,1));
    float w=.83f*r*fade,a=time*3;
    c.y+=r*(.77f+.48f*p);
    mind_arc(c,mind_tilt(a,.38f),w,.23f*r,a,6.24f,ink,228*fade);
    mind_arc(c,mind_tilt(-a,1.32f),w*.83f,.21f*r,-a,5.7f,mind_ink(BD_DOOM_DESIRE),230*fade);
    mind_gem(c,.32f*r*fade,a*2,ink);
    for(int j=0;j<6;j++) {
        float theta=a+j*1.0472f;
        mind_gem(P(c.x+w*cosf(theta),c.y,c.z+w*sinf(theta)),r*.103f*fade,theta,ink);
    }
}
static void mind_scene(const Duel *d,const float x[4],const float y[4],const float z[4],
                       const float h[4],const DuelSize dims[4]) {
    const MoveFx *f=&d->fx;
    const BattleEvent *e=&d->battle.event;
    float time=duel_fx_time(d);
    bool echo=(!f->data || time>=f->seconds) && mind_echo(e);
    unsigned move=echo?e->move:f->move;
    int v=echo?e->side:f->target,a=f->actor,kind=mind_move(move);
    if(!kind || v>=4 || h[v]<.02f)return;
    Pt c=P(origin_x+x[v],y[v]+h[v]*(duel_substitute(d,v)?.5f:monster_center_height(v)),origin_z+z[v]);
    float depth=fminf(1.65f,fmaxf(.24f,dims[v].shadow*h[v]));
    float r=fminf(1.49f,.18f+.24f*h[v]+.34f*depth);
    AirInk ink=mind_ink(move);
    if(echo) {
        if(move==BD_TWIN_BEAM && (d->battle.hit_num<2 || d->battle.parental))return;
        float t=(d->elapsed-d->start[v])/.42f;
        if(t<0 || t>=1)return;
        air_begin();
        mind_burst(c,r,t,ink,kind==MIND_SIGHT);
        submit();rdpq_mode_pop();
        return;
    }
    if(!f->data || f->charge || a>=4 || time<0 || time>=f->seconds)return;
    bool calm=kind==MIND_FOCUS || move==BD_HYPNOSIS;
    float contact=calm?f->seconds:f->strike;
    if(contact<=0)return;
    float p=time/contact,tail=fmaxf(.04f,fminf(.41f,f->seconds-contact));
    float post=(time-contact)/tail;
    if(post>=1)return;
    Pt src=P(origin_x+x[a],y[a]+.67f*h[a],origin_z+z[a]);
    float launch[3];
    if(h[a]>.02f && !duel_substitute(d,a) && monster_launch_point(a,launch))
        src=P(origin_x+launch[0],launch[1],origin_z+launch[2]);
    float vx=c.x-src.x,vy=c.y-src.y,vz=c.z-src.z;
    float flat=sqrtf(.001f+vx*vx+vz*vz),len=sqrtf(flat*flat+vy*vy);
    MindPlane plane={P(vz/flat,0,-vx/flat),P(-vx*vy/(flat*len),flat/len,-vz*vy/(flat*len))};
    // Terminate incoming objects at the visible shell, before the centre
    // of a broad target can hide the projectile several frames early.
    Pt aim=line_point(c,src,fminf(.28f,depth*.86f/len));
    air_begin();
    if(kind==MIND_RAY) {
        float fade=calm?1-ease(p,.8f,1):1-ease(post,0,.67f);
        if(fade>.01f)mind_rays(src,aim,plane,p,time,fade,ink,move);
    } else if(p<1) {
        switch(kind) {
        case MIND_SIGHT:mind_sight(c,r,p,time,ink);break;
        case MIND_SWARM:mind_swarm(src,aim,plane,p,time,r,ink,move);break;
        case MIND_ORBIT:case MIND_FOCUS:
            if(move==BD_KINESIS)mind_spoon(facing_point(c,-.94f*r,.44f*r,depth+.19f*r),r,p,time);
            else if(move==BD_MIRACLE_EYE)mind_eye(facing_point(c,0,.93f*r,depth+.29f*r),r,p,time);
            else mind_orbit(c,r,p,time,ink,move,calm);
            break;
        case MIND_CUT: {
            float u=ease(p,.25f,1),size=ease(p,0,.31f);
            Pt q=line_point(src,aim,u);
            mind_arc(q,plane,.66f*size,.46f*size,time*9,3.86f,ink,249);
            mind_arc(q,plane,.86f*size,.14f*size,time*9+.18f,3.11f,ink,224);
            break;
        }
        }
    }
    if(post>=0 && !calm && (kind!=MIND_SIGHT || d->showcase) &&
       (e->kind==BE_DAMAGE || mind_doll(e) || d->showcase))
        mind_burst(c,r,post,ink,kind==MIND_SIGHT);
    submit();rdpq_mode_pop();
}
