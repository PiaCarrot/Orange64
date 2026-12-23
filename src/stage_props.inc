static bool particle_prop(const ParticleShot *s) {
    ParticleLayer *l=&emit.layers[0];
    unsigned key=l->key;
    if(key<335 || key>340)return false;
    float t=s->time;
    float amount=ease(t,.03f,.16f)*(1-ease(t,.84f,.98f));
    if(amount<=0)return true;
    static const uint8_t cycles[]={20,13,1,10,10,50};
    int clock=(int)(t*60);
    int frame=clock*l->frames/cycles[key-335];
    particle_bind(0,frame);
    if(key==337) {
        // Leave five points around the feet. Each has its own takeoff,
        // flight, spin and landing. In doubles the field gets one set.
        Pt end=s->to;
        end.y=.095f;
        for(int j=0;j<5;j++) {
            float u=(t-.05f-j*.052f)*1.83f;
            if(u<=0)continue;
            u=fminf(1,u);
            float angle=j*2.4f,r=j?.69f:.11f;
            Pt p=line_point(s->launch,P(end.x+r*cosf(angle),end.y,end.z+r*sinf(angle)),u);
            p.y+=u*(1-u)*(4.62f+.45f*j);
            float w=(.24f+.052f*u)*amount;
            particle_card(p,w,w,6.28318f*u,0xbbc1e9,1);
        }
        return true;
    }
    bool other=key==339 || key==340;
    float wide=other?s->size:s->caster;

    Pt origin=other?s->to:s->from;
    float head=other?s->top:s->head;
    // Keep the icon inside the safe picture at every camera distance.
    // The mask is a gesture over the model. It must clear wings and hair.
    float depth=(eye_y-origin.y)*st+ct*(sn*(eye_x-origin.x)+cs*(eye_z-origin.z));
    if(depth<.50f)return true;
    float unit=depth/312.61f;
    float w=wide*(key==335?1.04f:key==338?.70f:key==340?1.50f:1.28f);
    float cap=key==335?57:key==338?46:key==340?85:76;
    w=fminf(cap*unit,fmaxf(w,unit*cap*.72f));
    float h=w*l->height/l->width;
    float rise=key==335 || key==339?head+.30f*wide:key==338?head*.77f:-.04f*wide;
    float side=key==338?.57f:key==336?.13f:0;
    float x=160+(cs*(origin.x-eye_x)-sn*(origin.z-eye_z))/unit;
    float y=120+(st*(sn*(origin.x-eye_x)+cs*(origin.z-eye_z))-ct*(origin.y-eye_y))/unit;
    float cx=fmaxf(13+.5f*cap,fminf(307-.5f*cap,x+side*wide*s->dir/unit));
    float cy=fmaxf(41+.5f*h/unit,fminf(177-.5f*h/unit,y-rise/unit));
    Pt c=screen_at(cx,cy,depth,.383864f);
    submit();
    rdpq_mode_zbuf(false,false);
    float rock=(key==336?.056f:key==338?.11f:.024f)*sinf(24*t);
    particle_card(facing_point(c,.019f,-.031f,-.009f),w*amount,h*amount,rock,0x332652,.76f);
    particle_card(c,w*amount,h*amount,rock,0xfff8dd,1);
    if(key==335) {
        particle_bind(1,clock);
        for(int j=0;j<5;j++) {
            float a=6*t+j*1.2566f,q=(.48f+.11f*sinf(25*t+j))*w;
            Pt p=facing_point(c,q*cosf(a),q*sinf(a),.018f);
            float r=(.14f+.107f*sinf(a+21*t))*amount;
            particle_card(p,r,r,a,0xffed8b,1);
        }
    } else if(key==336 || key==339) {
        float beat=unit_cycle(t*(key==336?4.61f:6.f));
        if(key==336) {
            particle_bind(1,clock);
            for(int j=0;j<4;j++) {
                float v=unit_cycle(t*2.6f+j*.25f);
                int side=j&1?1:-1;
                Pt p=facing_point(c,w*side*(.25f+.30f*v),v*w*.73f,.02f);
                particle_card(p,.33f,.33f,-side*.34f,j&2?0xffd747:0xf95f44,amount*(1-v*v));
            }
        }
        particle_bind(key==336?2:1,clock);
        particle_ring(facing_point(c,0,0,.022f),(.18f+.52f*beat)*w,2*t,0xffd252,amount*(1-beat));
    } else if(key==338) {
        particle_bind(1,clock);
        particle_card(c,w*1.23f,w*1.23f,t*7,0xffac47,.75f*amount);
        particle_bind(2,clock);
        float r=s->size*.51f*ease(t,.47f,.61f)*amount;
        particle_card(facing_point(s->to,0,s->top+.13f,s->front),r,r,.3f*sinf(t*34),0xff3322,1);
    }
    submit();
    rdpq_mode_zbuf(true,false);
    return true;
}
