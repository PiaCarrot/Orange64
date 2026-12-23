// Two-turn attacks keep their own sound cues. Draw the four stationary
// windups at the user's actual body and release socket. Dig/Dive/Fly and
// Bounce already animate the whole actor with the travel path.
static void gather_charge(const Duel *d,const float x[4],const float y[4],const float z[4],
                          const float h[4],const DuelSize dims[4]) {
    const MoveFx *f=&d->fx;
    int a=f->actor;
    float time=duel_fx_time(d);
    if(a>=4 || h[a]<=.02f || time<0 || time>=f->seconds)return;
    float t=time/f->seconds;
    float fade=ease(t,0,.23f)*(1-ease(t,.8f,1));
    float size=fminf(1.58f,.54f+fmaxf(.31f,h[a]*dims[a].shadow));
    Pt foot=P(origin_x+x[a],y[a]+.021f,origin_z+z[a]);
    Pt center=P(foot.x,foot.y+h[a]*(duel_substitute(d,a)?.50f:monster_center_height(a)),foot.z);
    bool solar=f->move==BD_SOLARBEAM,sky=f->move==BD_SKY_ATTACK,wind=f->move==BD_RAZOR_WIND;
    AirInk ink=solar?(AirInk){0x4cbb23,0xfffd7b,0x94ed49}:
               sky?(AirInk){0x4380ec,0x94ecff,0x65deff}:
               wind?wind_ink(f->move):(AirInk){0xa75916,0xffe88a,0xffae43};
    Pt focus=center;
    float launch[3];
    if(!duel_substitute(d,a) && monster_launch_point(a,launch))
        focus=P(origin_x+launch[0],launch[1],origin_z+launch[2]);
    if(focus.y<.12f || focus.y>4.17f)focus=center;
    air_begin();
    if(!solar)air_floor(foot,size*(1.12f-.28f*t),time*10,fade,ink);
    if(wind || sky) {
        for(int i=0;i<3;i++) {
            if(count>BATCH-45)submit();
            for(int j=0;j<=14;j++) {
                float v=j/14.f,angle=i*2.0944f+time*10.9f+v*4.77f;
                float radial=size*(1.16f-.34f*t+.15f*v);
                float y=foot.y+(.14f+v*1.71f)*size;
                Pt p=P(foot.x+radial*cosf(angle),y,foot.z+radial*sinf(angle));
                Pt q=p;q.y-=.23f*size;
                air_edge(q,p,ink,(int)(fade*843*v*(1-v)),j);
            }
        }
    }
    for(int i=0;i<24;i++) {
        float u=unit_cycle(t*(solar?1.83f:1.46f)+.38197f*i);
        float angle=2.4f*i+time*(wind?5.f:1.13f);
        float radius=(1-u)*size*(solar?1.93f:1.36f);
        Pt p=solar?focus:center;
        p.x+=radius*cosf(angle);p.z+=radius*sinf(angle);
        p.y+=radius*(solar?.36f+((i*5)%7)*.21f:.39f*sinf(angle+i));
        if(sky)p.y=foot.y+u*size*1.96f;
        float s=fade*u*(1-u)*.46f*size;
        if(wind)air_fleck(p,s,angle*2,ink.debris,true);
        else {
            Pt tail=solar?line_point(focus,p,1.18f):P(p.x,p.y-.23f,p.z);
            energy_strip(tail,p,0,s*.35f,ink.edge,ink.mist);
            glint(p,s,.28f,ink.edge);
        }
    }
    if(!wind) {
        float s=size*fade*ease(t,0,.75f);
        glint(focus,s*.47f,.29f,ink.edge);
        energy_core(focus,s*.21f,0xfffff6,ink.edge);
    }
    submit();rdpq_mode_pop();
}
