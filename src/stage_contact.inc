// Dust, droplets and speed lines use the same path as the animated body.
// There are no new textures or per-species effect tables.
static void dig_spray(Pt foot,float u,bool water) {
    if(u<=0 || u>=1)return;
    float wave=4*u*(1-u),r=.12f+.59f*u;
    Color ink=water?0xc9faff:0xd49854,edge=water?0x1a9dda:0x6f3d2b;
    if(water)ripple(foot.x,foot.z,r+.15f,.094f*wave,0xe1ffff,0x33);
    for(int i=0;i<8;i++) {
        float speed=r*(i&1?.85f:1.12f);
        float y=foot.y+wave*(.18f+.07f*(i%4));
        Pt p=P(foot.x+speed*dx[i],y,foot.z+speed*dz[i]);
        float w=wave*(.058f+.017f*(i%3));
        if(water && !(i&1))glint(p,w,.58f,ink);
        else gradient(P(p.x-dz[i]*w,y,p.z+dx[i]*w),P(p.x,y+w*1.36f,p.z),
                      P(p.x+dz[i]*w,y,p.z-dx[i]*w),P(p.x,y-w,p.z),ink,edge);
    }
}
static void toss_streaks(Pt p,float height,float t) {
    // The two sets of tapered lines switch direction at the top of the arc.
    float k=ease(t,-1.25f,-1.04f)*(1-ease(t,-.21f,.09f));
    if(k<=0)return;
    float slope=(ease(t,-.89f,-.45f)-.5f)*1.73f;
    float trail=k*slope;
    for(int i=0;i<8;i++) {
        float f=unit_cycle(t*3+i*.39f);
        float r=.42f*height+.16f*f;
        float x=p.x+r*dx[i],z=p.z+r*dz[i];
        float y=p.y+height*(.25f+.56f*f);
        float w=.033f*k;
        tri(P(x-cs*w,y,z+sn*w),P(x+cs*w,y,z-sn*w),P(x,y+trail*(.47f+.56f*f),z),
            i&1?0xffd351:0xfffcd1);
    }
}
typedef struct {Color ink,rim;int count;} Trail;
static Trail charge_color(uint16_t move) {
    switch(move) {
    case BD_VOLT_TACKLE:case BD_WILD_CHARGE:return (Trail){0xffa100,0xfffa62,9};
    case BD_FLAME_CHARGE:case BD_FLARE_BLITZ:return (Trail){0xff3905,0xffdb4a,10};
    case BD_AQUA_JET:case BD_WAVE_CRASH:return (Trail){0x098ada,0xc9ffff,9};
    case BD_DRAGON_RUSH:case BD_GIGA_IMPACT:return (Trail){0x7940cc,0xffb7e9,9};
    case BD_SKY_ATTACK:case BD_BRAVE_BIRD:case BD_AERIAL_ACE:case BD_EXTREMESPEED:
        return (Trail){0x61bdff,0xffffff,7};
    case BD_SHADOW_SNEAK:return (Trail){0x45276c,0xb08acb,5};
    default:return (Trail){0xffedbd,0xfffff0,5};
    }
}
// On a long windup, wrap the effect around the actual animated body.
// Shrink the orbit into the dash and never mask the face with a sprite.
static void charge_aura(Pt p,float h,float t,float rel,uint16_t move) {
    float power=ease(t,.035f,.32f)*(1-ease(rel,-.39f,-.098f));
    if(power<=.01f)return;
    Trail palette=charge_color(move);
    float size=power*h;
    bool electric=move==BD_VOLT_TACKLE || move==BD_WILD_CHARGE;
    if(electric) {
        for(int j=0;j<2;j++) {
            Pt last=p;
            for(int i=0;i<6;i++) {
                float r=(.33f+.035f*(seed(i+j*6,(int)(t*16))&7))*h;
                float a=j*3.141593f+.29f*i+t*7;
                Pt q=P(p.x+cosf(a)*r,p.y+.034f+i*.194f*h,p.z+sinf(a)*r);
                if(i) {
                    float w=.025f*size;
                    gradient(P(last.x-cs*w,last.y,last.z+sn*w),P(q.x-cs*w,q.y,q.z+sn*w),
                             P(q.x+cs*w,q.y,q.z-sn*w),P(last.x+cs*w,last.y,last.z-sn*w),
                             palette.ink,0xffffa5);
                }
                last=q;
            }
        }
    }
    for(int i=0;i<8;i++) {
        float u=unit_cycle(i*.38197f+t*1.55f);
        float a=i*2.39996f+t*(i&1?2.7f:4.5f);
        float r=(.67f-.34f*u)*h;
        float x=p.x+cosf(a)*r,z=p.z+sinf(a)*r;
        float y=p.y+.056f+.82f*u*h;
        float w=.067f*size*(1-u*u);
        if(move==BD_FLARE_BLITZ || move==BD_FLAME_CHARGE) {
            gradient(P(x-cs*w,y,z+sn*w),P(x+cs*w,y,z-sn*w),
                P(x+.051f,y+4.9f*w,z),P(x-.029f,y+3.2f*w,z),palette.rim,palette.ink);
        } else glint(P(x,y,z),w,.32f,palette.rim);
    }
}
static void charge_trail(Pt p,float h,float vx,float vz,float power,uint16_t move) {
    Trail palette=charge_color(move);
    Color ink=palette.ink,rim=palette.rim;
    int n=palette.count;
    bool spark=n>=9;
    for(int i=0;i<n;i++) {
        float k=(i*5%11)*.091f;
        float len=power*(.68f+k*.81f);
        float offset=(i&1?-1:1)*(.27f+.12f*k)*h;
        float wobble=.063f*sinf(24*power+i);
        Pt a=P(p.x+vz*offset,p.y+(.23f+.56f*k)*h+wobble,p.z-vx*offset);
        float w=(spark?.086f:.036f)*power;
        Pt end=P(a.x-len*vx,a.y-wobble*2,a.z-len*vz);
        gradient(P(a.x,a.y-w,a.z),P(a.x,a.y+w,a.z),end,
                 P(end.x,end.y-.007f,end.z),rim,ink);
        if(spark && (i%3)==1)glint(end,.107f*power,.27f,rim);
    }
}
static void contact_effect(const Duel *d,const float x[4],const float y[4],const float z[4],
                           const float h[4],bool sea) {
    const MoveFx *f=&d->fx;
    int a=f->actor,v=f->target;
    if(a>=4 || v>=4 || a==v)return;
    bool active=d->battle.event.kind==BE_USED;
    float rel=active?d->elapsed-d->duration-.085f:d->elapsed-.085f;
    if(rel>.51f)return;
    float base=sea?REEF_Y+.033f:.041f;
    FxPath path=move_fx_path(f->move);
    Pt sole=P(origin_x+x[a],base,origin_z+z[a]);
    if(path==PATH_TOSS) {
        toss_streaks(P(origin_x+x[v],y[v],origin_z+z[v]),h[v],rel);
        dig_spray(P(origin_x+x[v],base,origin_z+z[v]),rel*2.3f,sea);
        return;
    }
    if(path==PATH_DIG) {
        bool water=f->move==BD_DIVE;
        if(f->charge) {
            float k=ease(duel_fx_time(d)/f->seconds,.08f,.49f);
            if(k>.02f) {
                if(water)ripple(sole.x,sole.z,.56f*k,.08f,0xd4ffff,0x33);
                else disc(sole.x,base+.01f,sole.z,.42f*k,.31f*k,0x543129);
            }
            dig_spray(sole,(duel_fx_time(d)/f->seconds-.09f)*1.08f,water);
        }
        else {
            // The disturbance follows the user along the ground.
            float k=ease(rel,-.58f,-.055f)*(1-ease(rel,-.04f,.115f));
            if(k>.01f) {
                if(water)ripple(sole.x,sole.z,.42f*k,.098f*k,0xceffff,0x33);
                else {
                    disc(sole.x,base,sole.z,.41f*k,.28f*k,0x724927);
                    disc(sole.x,base+.015f,sole.z,.28f*k,.19f*k,0x432b25);
                }
            }
            dig_spray(sole,(rel+.265f)*1.83f,water);
        }
        return;
    }
    if(path==PATH_FLY) {
        dig_spray(sole,f->charge?duel_fx_time(d)*2.6f:rel*2.86f,sea);
        if(f->charge)return;
    }
    if(active && d->duration>.79f && rel<-.10f)
        charge_aura(P(sole.x,y[a],sole.z),h[a],d->elapsed,rel,f->move);
    float run=path==PATH_DASH?.22f:path==PATH_LEAP || path==PATH_SOAR?.47f:.36f;
    float power=ease(rel,-run,-.102f)*(1-ease(rel,-.079f,.064f));
    if(power>.01f && h[a]>.05f) {
        float u,w,p,q;
        duel_position(d,a,&u,&w);duel_position(d,v,&p,&q);
        float len=sqrtf((p-u)*(p-u)+(q-w)*(q-w));
        charge_trail(P(sole.x,y[a],sole.z),h[a],(p-u)/len,(q-w)/len,power,f->move);
    }
}
