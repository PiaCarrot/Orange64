// Hand-to-hand attack cues. All paths use the active pair's approach axis
// and move in arena space. BE_DAMAGE owns the timing of a second contact.
enum { F_SHOT,F_HEAVY,F_KICK,F_DIVE,F_SPIN,F_LOW,F_DASH,F_RISE };
enum { E_GOLD,E_HOT,E_FIRE,E_ICE,E_ZAP,E_SAND,E_STAR,E_AIR,E_FOCUS,E_IRON,E_GHOST,E_DARK,E_LEECH,E_EMBER };
typedef struct {uint16_t move;uint8_t type,element;} BrawlMove;
static const BrawlMove brawl_moves[]={
    {BD_COMET_PUNCH,F_SHOT,E_GOLD},
    {BD_MEGA_PUNCH,F_HEAVY,E_HOT},
    {BD_FIRE_PUNCH,F_SHOT,E_FIRE},
    {BD_ICE_PUNCH,F_SHOT,E_ICE},
    {BD_THUNDERPUNCH,F_SHOT,E_ZAP},
    {BD_DOUBLE_KICK,F_KICK,E_GOLD},
    {BD_MEGA_KICK,F_KICK,E_HOT},
    {BD_JUMP_KICK,F_DIVE,E_GOLD},
    {BD_ROLLING_KICK,F_SPIN,E_HOT},
    {BD_LOW_KICK,F_LOW,E_SAND},
    {BD_HI_JUMP_KICK,F_DIVE,E_HOT},
    {BD_DIZZY_PUNCH,F_SHOT,E_STAR},
    {BD_TRIPLE_KICK,F_KICK,E_STAR},
    {BD_MACH_PUNCH,F_DASH,E_AIR},
    {BD_DYNAMICPUNCH,F_HEAVY,E_STAR},
    {BD_FOCUS_PUNCH,F_HEAVY,E_FOCUS},
    {BD_BLAZE_KICK,F_KICK,E_FIRE},
    {BD_METEOR_MASH,F_HEAVY,E_IRON},
    {BD_SHADOW_PUNCH,F_DASH,E_GHOST},
    {BD_SKY_UPPERCUT,F_RISE,E_AIR},
    {BD_SUCKER_PUNCH,F_DASH,E_DARK},
    {BD_DRAIN_PUNCH,F_SHOT,E_LEECH},
    {BD_BULLET_PUNCH,F_DASH,E_IRON},
    {BD_THUNDEROUS_KICK,F_DIVE,E_EMBER},
};
static const BrawlMove *brawl_style(unsigned move) {
    for(unsigned i=0;i<sizeof(brawl_moves)/sizeof(*brawl_moves);i++)
        if(brawl_moves[i].move==move)return &brawl_moves[i];
    return NULL;
}
static bool brawl_move(unsigned move) {return brawl_style(move)!=NULL;}

typedef struct {Color edge,core;} PunchColors;
static const PunchColors punch_colors[]={
    [E_GOLD]={0xf47921,0xffea7a},[E_HOT]={0xff3320,0xffce46},
    [E_FIRE]={0xf3320e,0xffcf1a},[E_ICE]={0x25a8eb,0xbfffff},
    [E_ZAP]={0xffb004,0xffff75},[E_SAND]={0xad6328,0xffedb2},
    [E_STAR]={0xff6847,0xfff03b},[E_AIR]={0x2199df,0x99f9ff},
    [E_FOCUS]={0x6247de,0x6ffff5},[E_IRON]={0x5164a3,0xd4faff},
    [E_GHOST]={0x4c2084,0xd893ff},[E_DARK]={0x3e165d,0xff758e},
    [E_LEECH]={0x14a863,0xd1ff62},[E_EMBER]={0xce2c10,0xffb42a},
};
typedef struct {
    Pt from,to;
    float ux,uz,r,turn;
    PunchColors ink;
    int type,element;
} Brawl;

static Pt brawl_offset(const Brawl *s,Pt p,float side,float up,float forward) {
    return P(p.x+side*s->uz+forward*s->ux,p.y+up,p.z-side*s->ux+forward*s->uz);
}
static Pt brawl_lerp(Pt a,Pt b,float u) {
    return P(a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.z+(b.z-a.z)*u);
}
static void brawl_color(Pt p,Color color,float alpha) {
    vertex(p,color);
    *t3d_vertbuffer_get_color(vtx,cursor+count-1)=(color<<8)|(unsigned)alpha;
}

// The outside edge is a wide arc for a roundhouse, a blade along the
// ground for a sweep, and a short straight flare for a quick jab.
static Pt brawl_swing(const Brawl *s,float k) {
    float span=k*(1-k)*4*s->r;
    float side=.21f,up=.19f,reach=0;
    switch(s->type) {
        case F_KICK:side=.86f;up=.39f;reach=.14f;break;
        case F_DIVE:side=.27f;up=.66f;break;
        case F_SPIN:side=1.23f;up=.18f;reach=.21f;break;
        case F_LOW:side=.99f;up=-.066f;reach=.29f;break;
        case F_HEAVY:side=.42f;up=.27f;break;
        case F_DASH:side=up=0;break;
        case F_RISE:side=.19f;up=-.62f;reach=.16f;break;
    }
    return brawl_offset(s,brawl_lerp(s->from,s->to,k),
                        s->turn*side*span,up*span,reach*span);
}
static void brawl_trail(const Brawl *s,float dt,float prep) {
    if(dt< -prep || dt>.113f)return;
    float head=fminf(1.f,1+dt/prep);
    float end=.93f*ease(dt,-.065f,.115f);
    float power=ease(dt,-prep,-prep*.5f)*(1-ease(dt,.02f,.113f));
    if(power<.012f)return;
    if(dt<-.032f)glint(brawl_swing(s,head),.134f*s->r*power,.37f,s->ink.core);
    float high=s->type==F_RISE?.23f:s->type==F_LOW?.125f:.19f;
    if(count>BATCH-24)submit();
    for(int i=0;i<=5;i++) {
        float k=i*.2f;
        Pt p=brawl_swing(s,end+(head-end)*k);
        float w=s->r*power*(.048f+.96f*k);
        float a=power*(.15f+.85f*k);
        int c=count;
        brawl_color(brawl_offset(s,p,0,high*w,0),s->ink.edge,164*a);
        brawl_color(brawl_offset(s,p,w*.14f,0,0),0xfffee4,241*a);
        brawl_color(brawl_offset(s,p,0,-high*w,0),s->ink.core,198*a);
        brawl_color(brawl_offset(s,p,-w*.14f,0,0),s->ink.core,220*a);
        if(i) {
            for(int j=0;j<4;j++) {
                int v=c+j,n=c+((j+1)&3);
                face(v-4,v,n);face(n-4,v-4,n);
            }
        }
    }
    // Narrow slipstreams peel away behind the arm or leg.
    for(int j=-1;j<=1;j+=2) {
        if(count>BATCH-4)submit();
        int first=count;
        for(int i=0;i<3;i++) {
            float f=i*.5f;
            float k=end+(head-end)*(.14f+f*.76f);
            float flare=s->r*(1.f-.62f*f);
            float y=j*.255f*flare;
            Pt p=brawl_offset(s,brawl_swing(s,k),j*.16f*flare,y,0);
            brawl_color(p,s->ink.edge,185*power);
            if(i==1) {
                p.y+=j*.083f*power*s->r;
                brawl_color(p,s->ink.core,240*power);
            }
        }
        face(first,first+1,first+2);face(first+1,first+2,first+3);
    }
}

// A five-vertex, six-facet shard. Narrow shards burst through the impact
// ring, and a broader profile gives the ice and cinder variants volume.
static void brawl_facet(Pt a,Pt b,Pt split,float w,PunchColors ink,float alpha) {
    Pt m=brawl_lerp(a,b,.47f);
    if(count>BATCH-5)submit();
    int j=count;
    brawl_color(a,ink.edge,59*alpha);
    brawl_color(P(m.x+split.x*w,m.y+split.y*w,m.z+split.z*w),ink.core,245*alpha);
    brawl_color(P(m.x-split.x*w,m.y-split.y*w,m.z-split.z*w),ink.edge,217*alpha);
    brawl_color(P(m.x+.53f*sn*w,m.y+.67f*w,m.z+.53f*cs*w),0xffffff,232*alpha);
    brawl_color(b,ink.core,116*alpha);
    face(j,j+1,j+2);face(j,j+2,j+3);face(j,j+3,j+1);
    face(j+4,j+2,j+1);face(j+4,j+3,j+2);face(j+4,j+1,j+3);
}
static void brawl_wave(const Brawl *s,float k,float power) {
    // A foreshortened shock front propagates on the strike axis. Low Kick
    // drives it across the floor instead.
    float r=s->r*(.24f+1.03f*k);
    float bright=power*183*(1-ease(k,.52f,.91f));
    if(bright<1.f)return;
    bool floor=s->type==F_LOW;
    if(count>BATCH-16)submit();
    int first=count;
    for(int i=0;i<8;i++) {
        float x=r*dx[i],y=r*dz[i],z=.13f*x+.21f*y+k*.17f;
        if(s->type==F_SPIN || s->type==F_KICK)y=y*.54f+.52f*x*s->turn;
        if(s->type==F_DIVE)y-=k*.46f*s->r;
        if(floor) {z=y;y=.011f;}
        int j=count,m=first+2*((i+1)&7);
        brawl_color(brawl_offset(s,s->to,x,y,z),s->ink.edge,bright*.62f);
        brawl_color(brawl_offset(s,s->to,.89f*x,.89f*y,.89f*z-.024f),0xfffade,bright);
        face(j,j+1,m);face(m,j+1,m+1);
    }
}

static void brawl_zap(const Brawl *s,float u,float power) {
    unsigned flicker=(unsigned)(8*u);
    for(int i=0;i<4;i++) {
        float turn=i&1?1.f:-1.f,lift=i&2?1.f:-1.f;
        Pt root=s->to;
        for(int j=1;j<=4;j++) {
            unsigned f=seed(flicker*5+i,j);
            float length=j*.25f*s->r*(.68f+.55f*u);
            float kink=(j&1?.196f:-.072f)+.018f*(f&7);
            Pt end=brawl_offset(s,s->to,turn*(length+kink*s->r),
                                lift*(length-kink*s->r),.12f*s->r*((int)(f>>4&7)-4));
            float w=(.076f-.011f*j)*s->r;
            if(count>BATCH-4)submit();
            int k=count;
            Pt mid=brawl_lerp(root,end,.42f);
            brawl_color(root,0xffffeb,249*power);
            brawl_color(brawl_offset(s,mid,turn*w,-lift*w,0),s->ink.edge,241*power);
            brawl_color(brawl_offset(s,mid,-turn*w,lift*w,0),s->ink.core,247*power);
            brawl_color(end,0xfffed5,228*power);
            face(k,k+1,k+2);face(k+1,k+2,k+3);
            root=end;
        }
        glint(root,.11f*power*s->r,.25f,s->ink.core);
    }
}

// A five-tongued flame front curls up from the point of contact.
static void brawl_fire(const Brawl *s,float u,float power) {
    for(int j=-2;j<=2;j++) {
        float fan=(.31f+.59f*u)*s->r;
        float lift=(u*u+.19f*u-.17f)*s->r;
        float w=s->r*power*(j&1?.18f:.22f);
        float bend=s->r*((j&1?-.12f:.15f)+j*.061f);
        float h=s->r*(j&1?.80f:1.17f)*(1-.145f*fabsf((float)j))*(.68f+u);
        Pt root=brawl_offset(s,s->to,.44f*j*fan,lift,j&1?.08f:-.13f);
        if(count>BATCH-6)submit();
        int k=count;
        brawl_color(root,0xffb411,207*power);
        brawl_color(brawl_offset(s,root,-w,.23f*h,0),0xe5210a,221*power);
        brawl_color(brawl_offset(s,root,w,.29f*h,0),0xff5021,228*power);
        brawl_color(brawl_offset(s,root,.22f*bend,.25f*h,-w),0xfffa76,254*power);
        brawl_color(brawl_offset(s,root,bend,.58f*h,w*.3f),0xff9907,231*power);
        brawl_color(brawl_offset(s,root,-.34f*bend,h,0),0xff4404,126*power);
        face(k,k+1,k+3);face(k,k+2,k+3);
        face(k+1,k+3,k+4);face(k+2,k+3,k+4);
        face(k+1,k+4,k+5);face(k+2,k+4,k+5);
    }
}

static void brawl_burst(const Brawl *s,float dt) {
    if(dt<=-.038f || dt>=.33f)return;
    float u=fmaxf(0,dt/.33f);
    float power=ease(dt,-.038f,.012f)*(1-ease(u,.35f,.99f));
    float burst=1.f-(1.f-u)*(1.f-u);
    bool fire=s->element==E_FIRE,ice=s->element==E_ICE;
    if(s->element==E_ZAP)brawl_zap(s,u,power);
    else if(fire) {
        brawl_wave(s,burst,power);
        brawl_fire(s,u,power);
    }
    else {
        brawl_wave(s,burst,power);
        for(int i=0;i<8;i++) {
            float x=dx[i],y=dz[i];
            float z=i&1?-.39f:.31f;
            float r=s->r*(.40f+burst)*(i&1?.76f:1.f);
            float lift=0,swirl=0;
            float w=.102f;
            if(ice) {
                lift=-.56f*u*u*s->r;
                w=.203f;
            } else if(s->type==F_RISE)lift=.94f*u*s->r;
            else if(s->type==F_DIVE) {
                y*=.76f;
                lift=-.82f*u*s->r;
            } else if(s->type==F_KICK || s->type==F_SPIN) {
                float speed=s->type==F_SPIN?.75f:.44f;
                swirl=y*s->turn*speed;
                y-=x*s->turn*speed;
            }
            else if(s->type==F_LOW) {
                z=y;y=fabsf(x)*.43f*u;
            } else if(s->element==E_GHOST || s->element==E_DARK) {
                swirl=.34f*y;w=.14f;
            }
            float start=r*(.12f+.55f*u);
            Pt a=brawl_offset(s,s->to,x*start,y*start+lift*.41f,z*start);
            Pt b=brawl_offset(s,s->to,(x+swirl)*r,y*r+lift,z*r);
            Pt axis=P(y*s->uz,-x,-y*s->ux);
            brawl_facet(a,b,axis,w*s->r,s->ink,power);
            if((i&1) && (s->element==E_STAR || s->element==E_IRON || ice))
                glint(b,(ice?.1f:.179f)*power*s->r,ice?.18f:.44f,s->ink.core);
        }
    }
    float pulse=power*(1-ease(u,.06f,.48f))*s->r;
    if(pulse>.01f)glint(s->to,pulse*.309f,.39f,s->ink.core);
}

static void brawl_return(const Brawl *s,float dt) {
    // Drain Punch pulls the light back to the moving user.
    for(int i=0;i<4;i++) {
        float u=(dt-.036f*i)*2.6f;
        if(u<=0 || u>=1)continue;
        float k=u*(1-u)*4,f=k*s->r;
        Pt p=brawl_offset(s,brawl_lerp(s->to,s->from,u),dx[i*2]*f*.45f,
                          (.55f+dz[i*2]*.44f)*f,0);
        glint(p,.154f*f,.64f,s->ink.core);
    }
}

static void brawl_scene(const Duel *d,const float x[4],const float y[4],const float z[4],
                        const float h[4],const DuelSize dims[4]) {
    const Battle *b=&d->battle;
    const BattleEvent *event=&b->event;
    const MoveFx *f=&d->fx;
    bool wind=event->kind==BE_USED;
    bool damage=event->kind==BE_DAMAGE;
    bool repeat=!f->data;
    if(!wind && !damage && !(event->kind==BE_EFFECT && event->doll))return;
    if(repeat && (!damage || b->hit_num<2 || b->parental))return;
    unsigned a=repeat?b->acting:f->actor,v=repeat?event->side:f->target;
    if(a>=4 || v>=4 || a==v || h[v]<=.02f || (!repeat && f->charge))return;
    const BrawlMove *m=brawl_style(repeat?event->move:f->move);
    if(!m)return;
    float dt=damage?d->elapsed-d->start[v]:duel_fx_time(d)-f->strike;
    float prep=repeat?.09f:m->type==F_DASH?.218f:m->type==F_SHOT?.286f:.315f;
    if(dt< -prep || dt>=(m->element==E_LEECH?.51f:.33f))return;
    float ax,az,bx,bz;
    duel_position(d,a,&ax,&az);duel_position(d,v,&bx,&bz);
    float vx=bx-ax,vz=bz-az,length=sqrtf(vx*vx+vz*vz);
    if(length<.05f)return;
    bool low=m->type==F_LOW;
    bool rising=m->type==F_RISE;
    bool kick=m->type==F_KICK || m->type==F_DIVE || m->type==F_SPIN || low;
    float reach=fminf(1.84f,fmaxf(.21f,h[v]*dims[v].shadow));
    float size=fminf(1.37f,.46f+.22f*h[v]+.17f*reach);
    if(m->type==F_HEAVY || m->move==BD_HI_JUMP_KICK)size*=1.22f;
    if(b->event.critical)size*=1.12f;
    float turn=(a&1?-1.f:1.f)*(b->hit_num && !(b->hit_num&1)?-1.f:1.f);
    Brawl s={.ux=vx/length,.uz=vz/length,.r=size,.turn=turn,
             .type=m->type,.element=m->element,.ink=punch_colors[m->element]};
    float middle=duel_substitute(d,v)?.5f:monster_center_height(v);
    float lift=low?.36f:rising?1.18f:m->type==F_DIVE?1.17f:1.f;
    float target_y=y[v]+fmaxf(.22f,h[v]*middle*lift);
    float mass=h[a]>.02f?h[a]:dims[a].height;
    float height=fminf(2.28f,fmaxf(.32f,mass*(kick?.30f:rising?.33f:.57f)));
    // Measure the snout separately from the floor shadow. Plant the core
    // on the near cheek of a wide target, even when the attacker stands
    // on its far side. The lateral contact point stays on the strike line.
    float front=fminf(1.96f,fmaxf(reach,h[v]*dims[v].reach));
    float hit=(low?.49f:.61f)*front;
    float near=fmaxf(0,.043f+.926f*reach+hit*(s.ux*sn+s.uz*cs));
    Pt target=P(origin_x+x[v]+sn*near,target_y,origin_z+z[v]+cs*near);
    s.to=brawl_offset(&s,target,0,0,-hit);
    float width=fminf(.91f,.70f*dims[a].shadow*mass);
    s.from=brawl_offset(&s,P(origin_x+x[a],y[a]+height,origin_z+z[a]),.47f*turn*width,0,width);
    s.from.x+=.72f*sn*width;s.from.z+=.72f*cs*width;
    if(rising)s.from.y=fminf(s.from.y,target_y*.46f);
    else if(m->type==F_DIVE)s.from.y=fmaxf(s.from.y,target_y+.39f*size);
    else if(low)s.from.y=fminf(s.from.y,target_y+.08f);

    submit();
    rdpq_mode_push();
    rdpq_set_mode_standard();
    rdpq_mode_antialias(AA_NONE);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_alphacompare(0);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    t3d_state_set_drawflags(T3D_FLAG_DEPTH|T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    brawl_trail(&s,dt,prep);
    // Open an oblique cone for a side view. A disc along the bare
    // approach axis collapses to a one-pixel line in that camera.
    float facing=s.uz*cs+s.ux*sn;
    if(fabsf(facing)<.57f) {
        float twist=(s.ux*cs-s.uz*sn)*facing<0?-.694f:.694f;
        float rx=s.ux;
        s.ux=.72f*rx-twist*s.uz;s.uz=.72f*s.uz+twist*rx;
    }
    brawl_burst(&s,dt);
    if(s.element==E_LEECH)brawl_return(&s,dt);
    submit();
    rdpq_mode_pop();
}
