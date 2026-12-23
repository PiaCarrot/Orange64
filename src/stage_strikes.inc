// The leading edge arrives on the source script's contact frame. Blades
// bow around the victim and teeth hinge from behind it to its near side.
// These meshes share the scene's Z buffer and transient vertex ring.
enum { STRIKE_CLAW, STRIKE_BLADE, STRIKE_CROSS, STRIKE_FANG };
typedef struct {uint16_t move,shape; Color edge,light;} StrikeStyle;
static const StrikeStyle *strike_style(unsigned move) {
    static const StrikeStyle styles[]={
        {BD_SCRATCH,     STRIKE_CLAW, 0xbc5930,0xffe987},
        {BD_FURY_SWIPES, STRIKE_CLAW, 0xc83b29,0xffb451},
        {BD_CRUSH_CLAW,  STRIKE_CLAW, 0x9b2123,0xff8445},
        {BD_METAL_CLAW,  STRIKE_CLAW, 0x385687,0x9beaff},
        {BD_DRAGON_CLAW, STRIKE_CLAW, 0x117f75,0x7eff4f},
        {BD_SHADOW_CLAW, STRIKE_CLAW, 0x250e58,0xba6eff},
        {BD_CUT,         STRIKE_BLADE,0x265989,0xacf9ff},
        {BD_SLASH,       STRIKE_BLADE,0xc34228,0xffd454},
        {BD_FALSE_SWIPE, STRIKE_BLADE,0x4a689e,0xe2ffff},
        {BD_FURY_CUTTER, STRIKE_BLADE,0x376e23,0xe1ff36},
        {BD_LEAF_BLADE,  STRIKE_BLADE,0x0b7441,0x9bff48},
        {BD_NIGHT_SLASH, STRIKE_BLADE,0x241441,0xf949a7},
        {BD_SACRED_SWORD,STRIKE_BLADE,0x6071df,0xffd848},
        {BD_X_SCISSOR,   STRIKE_CROSS,0x267351,0xc5ff43},
        {BD_CROSS_POISON,STRIKE_CROSS,0x691687,0xff7cd4},
        {BD_BITE,        STRIKE_FANG, 0x382841,0xffad51},
        {BD_CRUNCH,      STRIKE_FANG, 0x221a38,0xda476f},
        {BD_HYPER_FANG,  STRIKE_FANG, 0x912730,0xff9147},
        {BD_SUPER_FANG,  STRIKE_FANG, 0x862951,0xffca53},
        {BD_BUG_BITE,    STRIKE_FANG, 0x34572b,0xb1fa39},
        {BD_POISON_FANG, STRIKE_FANG, 0x50156e,0xf05cfd},
        {BD_FIRE_FANG,   STRIKE_FANG, 0xc6230f,0xffaa25},
        {BD_THUNDER_FANG,STRIKE_FANG, 0xb56200,0xffff31},
        {BD_ICE_FANG,    STRIKE_FANG, 0x195bce,0x53f4ff},
        {BD_PSYCHIC_FANGS,STRIKE_FANG,0x872174,0xff6daa}
    };
    for(unsigned i=0;i<sizeof(styles)/sizeof(*styles);i++)
        if(styles[i].move==move)return styles+i;
    return NULL;
}
static bool strike_move(unsigned move) {
    return strike_style(move)!=NULL;
}

// A three-sided glint runs along the cutting edge. The tips dip away
// from the eye so they can disappear behind a plume, wing or shoulder.
static void strike_arc(Pt mid,float r,float depth,float dir,float p,
                       int i,const StrikeStyle *s) {
    bool claw=s->shape==STRIKE_CLAW,cross=s->shape==STRIKE_CROSS;
    if(cross && i)dir=-dir;
    p-=cross?(i?.063f:-.063f):.078f*i;
    float head=ease(p,-.85f,cross?.26f:.45f),tail=ease(p,cross?.15f:-.14f,.89f);
    if(head-tail<.04f)return;
    float sweep=r*(claw?.88f:cross?1.04f:1.24f);
    float width=r*(claw?.084f:cross?.096f:.121f);
    if(s->move==BD_CRUSH_CLAW || s->move==BD_NIGHT_SLASH)width*=1.28f;
    float pitch=s->move==BD_FALSE_SWIPE?.35f:s->move==BD_SACRED_SWORD?1.42f:.93f;
    if(count>BATCH-32)submit();
    for(int n=0;n<=7;n++) {
        float u=n*(1.f/7),t=tail+(head-tail)*u,k=t+t-1;
        float bend=r*((claw?.17f:cross?.05f:.49f)*k*k+(claw?.225f*i:0));
        float w=width*(4*u*(1-u))*(head-tail);
        float a=dir*(sweep*k+bend),b=bend-sweep*k*pitch;
        float z=(depth+.20f*r)*(1.12f-1.24f*k*k)+(cross?.063f*r*i:0);
        int j=count;
        if(!claw && !cross)
            vertex(facing_point(mid,a-dir*1.56f*w,b-1.56f*w,z-.31f*w),s->light);
        vertex(facing_point(mid,a-dir*w,b-w,z),s->edge);
        vertex(facing_point(mid,a,b,z+w),0xffffeb);
        vertex(facing_point(mid,a+dir*w,b+w,z-w*.4f),s->light);
        if(n) {
            int stride=claw || cross?3:4;
            for(int k=j;k<count-1;k++) {
                face(k-stride,k+1-stride,k);
                face(k+1-stride,k,k+1);
            }
        }
    }
}

// Each jaw is a curved row of six enamel wedges. Offset the lower
// canines and shorten the central teeth so they can interlock.
static void strike_jaw(Pt mid,float r,float depth,float jaw,float p,const StrikeStyle *s) {
    float size=r*ease(p,-1,-.68f)*(1-ease(p,.26f,.86f));
    if(size<.012f)return;
    float open=1-ease(p,-.62f,0);
    float rim=r*(.35f+.63f*open+.20f*ease(p,.23f,.9f));
    bool heavy=s->move==BD_CRUNCH || s->move==BD_SUPER_FANG;
    // Join the crowns with a narrow coloured ridge that turns away
    // at both corners of the mouth.
    if(count>BATCH-26)submit();
    int base=count;
    float spread=r*(1+.16f*jaw);
    float reach=depth+(.29f-.05f*jaw)*r;
    for(int n=-3;n<=3;n++) {
        float u=n*.34f;
        float a=u*spread,b=jaw*(rim-.16f*r*u*u)+a*.13f;
        float z=reach*(1.12f-1.31f*u*u);
        vertex(facing_point(mid,a,b+jaw*.10f*size,z-.06f*size),s->edge);
        vertex(facing_point(mid,a,b,z),s->light);
    }
    for(int n=-3;n<3;n++) {
        float u=(n+.5f)*.34f;
        bool long_tip=n==1 || n==-2;
        float a=u*spread,b=jaw*(rim-.16f*r*u*u)+a*.13f;
        float z=reach*(1.12f-1.31f*u*u);
        float h=size*(long_tip?.61f:.30f)*(heavy?1.14f:1.f);
        int j=base+2*(n+3),k=count;
        vertex(facing_point(mid,a,b-jaw*.15f*h,z+.13f*size),0xfffbe5);
        vertex(facing_point(mid,a-u*.12f*size,b-jaw*h,z-.085f*size),0xffffff);
        face(j,j+1,j+2);face(j+2,j+1,j+3);
        face(j+1,k,j+3);face(j+1,k,k+1);face(k,j+3,k+1);
    }
}

static void strike_sparks(Pt mid,float r,float depth,float p,const StrikeStyle *s) {
    if(p<0 || p>.95f)return;
    float length=r*.37f*(1-p);
    float reach=r*(.16f+p*1.22f);
    for(int i=0;i<8;i++) {
        float u=dx[i]-.30f*dz[i],v=dz[i]+.30f*dx[i];
        float l=length*(i&1?.68f:1);
        float a=reach*(i&1?1:.76f);
        float z=depth+r*(.30f+((i&2)?-.78f:.34f)*p);
        Pt tip=facing_point(mid,u*(a+l),v*(a+l),z+l*.34f);
        Pt root=facing_point(mid,u*a,v*a,z);
        Pt side=facing_point(mid,u*a+v*l*.13f,v*a-u*l*.13f,z-l*.12f);
        Pt edge=facing_point(mid,u*a-v*l*.13f,v*a+u*l*.13f,z-l*.12f);
        tri(side,tip,root,s->light);
        tri(edge,tip,root,i&1?0xffffff:s->edge);
    }
}

static void strike_scene(const Duel *d,const float x[4],const float y[4],const float z[4],
                         const float h[4],const DuelSize dims[4]) {
    const Battle *b=&d->battle;
    const MoveFx *f=&d->fx;
    unsigned victim=f->target,actor=f->actor,move=f->move;
    float before=f->strike,after=f->seconds-before,dt=duel_fx_time(d)-before;
    // A later multi-hit event has no second script, only a contact beat.
    if(!f->data) {
        if(b->event.kind!=BE_DAMAGE || b->event.move!=BD_FURY_SWIPES ||
           b->hit_num<2 || b->parental)return;
        victim=b->event.side;actor=b->acting;move=BD_FURY_SWIPES;
        if(victim>=4)return;
        before=d->start[victim];after=.22f;dt=d->elapsed-before;
    }
    if(f->charge || victim>=4 || actor>=4 || actor==victim || h[victim]<.02f ||
       b->event.kind==BE_MISS || b->event.kind==BE_IMMUNE)return;
    const StrikeStyle *s=strike_style(move);
    if(!s)return;
    before=fminf(before,s->shape==STRIKE_FANG?.36f:.22f);
    after=fminf(after,.28f);
    if(dt<=-before || dt>=after)return;
    float p=dt/(dt<0?before:after);
    float height=h[victim];
    float center=duel_substitute(d,victim)?.5f:monster_center_height(victim);
    Pt mid=P(origin_x+x[victim],y[victim]+center*height,origin_z+z[victim]);
    float depth=fminf(1.65f,fmaxf(.24f,dims[victim].shadow*height));
    // Anchor the bite or slash to the side the attacker actually reaches.
    // Use the marks, not a claw already sweeping through the target.
    float ax,az,vx,vz;
    duel_position(d,actor,&ax,&az);
    duel_position(d,victim,&vx,&vz);
    float lateral=((ax-vx)*cs-(az-vz)*sn)/fmaxf(.01f,hypotf(vx-ax,vz-az));
    float reach=fminf(1.96f,fmaxf(depth,dims[victim].reach*height));
    float contact=(s->shape==STRIKE_FANG?.59f:.49f)*reach;
    mid=facing_point(mid,lateral*contact,0,0);
    float r=fminf(1.49f,.18f+.24f*fminf(3.f,height)+.34f*depth);
    float dir=lateral<0?1.f:-1.f;
    if(move==BD_FURY_SWIPES && b->hit_num && !(b->hit_num&1))dir=-dir;

    rdpq_mode_push();
    light_ink(light.stone,light.ambient);
    light_solid();
    rdpq_mode_zbuf(true,true);
    rdpq_mode_alphacompare(0);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    if(s->shape==STRIKE_FANG) {
        // The opening view can put a broad-backed ally against the
        // bottom of the picture. Hinge higher on its back when needed,
        // then close at the normal contact point on the impact shot.
        if(dt<0) {
            float back=(eye_x-mid.x)*sn+(eye_z-mid.z)*cs;
            float dy=eye_y-mid.y;
            float below=ct*dy-st*back;
            float room=.28f*(ct*back+st*dy-1.12f*depth-.38f*r)-below;
            float excess=fmaxf(0,r*(1.07f-.63f*ease(p,-.62f,0))-room);
            mid=facing_point(mid,0,fminf(excess,.44f*r),0);
            r-=fminf(.26f*r,.49f*excess);
        }
        strike_jaw(mid,r,depth,1,p,s);
        strike_jaw(mid,r,depth,-1,p,s);
    } else {
        int first=s->shape==STRIKE_CLAW?-1:0;
        int last=s->shape==STRIKE_BLADE?0:1;
        for(int i=first;i<=last;i++)strike_arc(mid,r,depth,dir,p,i,s);
    }
    strike_sparks(mid,r,depth,p,s);
    submit();
    rdpq_mode_pop();
}
