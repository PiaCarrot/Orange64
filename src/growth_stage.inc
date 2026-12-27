// A reusable 3D stage for new team members and evolution. The actor keeps
// its live appearance bits throughout the hand-off between the two skins.
static void egg_shell(float x,float z,float phase,float reveal,float yaw) {
    static const float radius[]={.0f,.21f,.31f,.34f,.29f,.19f,0.f};
    static const float y[]={0,.06f,.19f,.37f,.61f,.78f,.87f};
    float tilt=sinf(phase*21.f)*.085f*(1-reveal);
    float c=cosf(tilt),s=sinf(tilt);
    Pt ring[2][10];
    for(int k=0;k<7;k++) {
        Pt *now=ring[k&1],*prev=ring[!(k&1)];
        for(int j=0;j<10;j++) {
            float a=j*.62831853f+yaw;
            float u=sinf(a)*radius[k],v=cosf(a)*radius[k];
            now[j]=P(x+(u*c-y[k]*s)*(1-reveal),.38f*reveal+(y[k]*c+u*s)*(1-reveal),
                     z+v*(1-reveal));
        }
        if(!k)continue;
        for(int j=0;j<10;j++) {
            int n=(j+1)%10;
            bool spot=(j==0 && k==3) || (j==8 && k==5) || (j==1 && k==2) ||
                      (j==7 && k==2) || (j==2 && k==4);
            Color pale=spot?0x9fc458:0xfffbe4,shade=spot?0x508448:0xc7bcc4;
            int light=(int)((6-k)*29+(sinf(j*.62831853f+yaw)+1)*29);
            gradient(now[j],now[n],prev[n],prev[j],color_mix(pale,shade,light),color_mix(pale,shade,light+22));
        }
    }
}

void scene_growth(const Game *g,const Adventure *a,surface_t *frame) {
    const Progression *p=&a->growth;
    if(p->screen==GROW_ENTRY) {
        // Keep the actual capture's palette, markings and gender.
        scene_preview(progression_member(a),a->seconds,p->yaw,frame);
        return;
    }
    float t=p->elapsed;
    bool typing=p->screen==GROW_TYPING;
    bool question=p->screen==GROW_NAME || p->screen==GROW_FORGET ||
                  p->screen==GROW_SKIP || p->screen==GROW_OFFER;
    bool transform=p->screen==GROW_CHANGE;
    bool hatch=p->screen==GROW_HATCH || p->screen==GROW_EMERGE;
    bool hatching=p->screen==GROW_EMERGE;
    float light_up=transform?ease(t,0,2.86f)*(1-ease(t,3.04f,3.5f)):
                   hatching?ease(t,.44f,1.46f)*(1-ease(t,1.56f,2.23f)):0;
    float emerge=hatching?ease(t,1.47f,1.82f):0;
    float pan=typing?1.14f:question?.42f:0;
    float distance=typing?4.25f:question?3.74f:3.47f;
    bool daytime=full_daylight;
    full_daylight=true;
    begin_stage(g,frame,P(pan,.45f,0),0,.128f,distance-.40f*light_up,39,false);
    float x=origin_x,z=origin_z;
    rdpq_mode_zbuf(false,false);
    int v=light_up*168;
    Color top=color_mix(0x13264c,0x7a89bd,v),horizon=color_mix(0x3699c4,0xffffff,v);
    gradient(P(x-4,4,z-2),P(x+4,4,z-2),P(x+4,-.1f,z-2),P(x-4,-.1f,z-2),top,horizon);
    gradient(P(x-4,-.1f,z-2),P(x+4,-.1f,z-2),P(x+4,-.1f,z+3),P(x-4,-.1f,z+3),
             color_mix(0x5fb6cd,0xfffff8,v),0x192e58);
    for(int k=0;k<3;k++) {
        float size=1.9f-fmodf(a->seconds*.17f+k*.42f,1.26f);
        disc(x,-.017f,z,size,size*.78f,0x96ddea);
        disc(x,-.014f,z,size-.024f,size*.78f-.019f,color_mix(0x428eb5,0xbefaff,v));
    }
    disc(x,.002f,z,.40f,.26f,color_mix(0x24466e,0xacebee,v));
    for(int k=0;k<18;k++) {
        unsigned bits=seed(k,7);
        float t0=a->seconds*(.21f+.037f*(k&3))+(bits%127)*.029f;
        float h=fmodf(t0,2.32f);
        float u=((int)(bits&255)-128)*.016f;
        glint(P(x+u,h,z-.73f),(.019f+.026f*light_up)*sinf(1.35f*h),.19f,0x95e7ff);
    }
    submit();
    rdpq_mode_zbuf(true,true);
    if(hatch && emerge<.984f)egg_shell(x,z,hatching?t:0,emerge,0);
    if(transform || hatching)for(int k=0;k<18;k++) {
        float bend=k*2.4f+t*(2+light_up*4);
        float radius=.86f-.51f*light_up;
        float h=fmodf(k*.31f+t*.83f,1.7f);
        glint(P(x+radius*sinf(bend),h,z+radius*cosf(bend)),
              .081f*light_up,.25f,k%2?0xffffa5:0xb3ffff);
    }
    if(hatching)ball_flash(P(x,.48f,z),t-1.40f,false);
    if(transform)ball_flash(P(x,.61f,z),t-2.91f,false);
    begin_models();
    if(!hatch || emerge>.01f) {
        const PartyMon *raw=progression_member(a);
        uint16_t id=party_species(raw);
        bool result=transform && t>=3.f;
        if(result)id=p->target;
        int slot=result?1:0;
        bool ok=monster_load_form(slot,id,party_shiny(raw),raw->bytes[PM_FORM]);
        assert(ok);
        monster_play(slot,MONSTER_IDLE,0);
        float h=hatch?emerge:transform?1-ease(t,2.43f,2.99f)+ease(t,3.01f,3.34f):1;
        float yaw=transform?.27f+6.283185f*ease(t,.28f,3.24f):typing?.74f:.27f;
        if(h>.02f)monster_draw(slot,0,.53f*(1-h),0,yaw,h*(typing?.99f:1.18f),a->seconds);
    }
    finish_display();
    full_daylight=daytime;
}
