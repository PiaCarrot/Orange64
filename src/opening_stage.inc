// Looking through the eyes of the Wingull that breaks away over Lapras.
// Air coordinates, houses, harbours and trees come from regular flight.
// Cut on the approach. The new-game scene after Ivy owns the landing.
static void wing_view(float t,float bank,float reach) {
    float flap=wave_sin(t*6.18f+.41f);
    travel_solid();
    for(int sign=-1;sign<=1;sign+=2) {
        float y=171+28*flap+sign*bank*90+44*(1-reach);
        float x=160+sign*(117+6*flap+55*(1-reach));
        Pt tip=screen_at(x,y,.65f,.508f);
        Pt mid=screen_at(x+sign*13,y+2,.58f,.508f);
        Pt side=screen_at(x+sign*17,y+13,.56f,.508f);
        Pt back=screen_at(x+sign*8,y+8,.63f,.508f);
        Pt wing=screen_at(x+sign*59,y+8,.46f,.508f);
        Pt low=screen_at(x+sign*64,y+34+5*flap,.46f,.508f);
        quad(tip,mid,side,back,0x274066);
        gradient(mid,wing,low,side,0xfff9eb,0xa6cef7);
    }
    submit();
}

static void opening_flight(Game *g,surface_t *frame,float t,bool home) {
    const float length=home?VALENCIA_END-ORANGE_END:PORT_END-FLOCK_END;
    float u=fminf(1,t/length);
    LightSet prior=light;
    bool day=full_daylight;
    light=*light_noon();
    full_daylight=true;
    float yaw,pitch,bank,y;
    Mount m={.kind=RIDE_FLY,.clock=t+14};
    if(!home) {
        Opening harbor=sky_offset(KINNOW);
        m.x=harbor.x+207-66*u+11*u*(1-u);
        m.z=harbor.z+132-62*u-26*u*(1-u);
        y=23-6*wave_sin(3.14f*u)+13*u*u;
        yaw=.47f+.63f*ease(t,.18f,3.35f);
        pitch=.36f+.27f*u;
        bank=.16f*wave_sin(3.14f*u)-.05f;
    } else {
        const Building *b=&buildings[0];
        float roof_x=b->x+b->w*.5f+.86f;
        float roof_z=b->z+b->d*.5f+GULL_TOES_Z;
        // Pull up just before the ridge comes under the lens.
        u-=.068f*ease(u,.75f,1);
        float glide=(1-u)*(1-.27f*u);
        m.x=roof_x+(57+17*u)*glide;
        m.z=roof_z+(31+41*u)*glide;
        y=7.62f+(17+4*u)*glide+1.1f*wave_sin(3.14f*u);
        yaw=1.15f-.51f*ease(t,.2f,4.3f);
        pitch=.38f+.30f*u-.14f*ease(u,.78f,.94f);
        bank=-.145f*wave_sin(4.45f*u)+.027f;
    }
    float level=home?ease(u,.77f,.93f):0;
    float reach=home?level:1-ease(u,.22f,.54f);
    pitch+=.009f*wave_sin(6.18f*t+.83f);
    y+=(1-level)*.135f*wave_sin(t*6.18f);
    AirView *atlas=air_prepare();
    monster_load_field(2,BD_WINGULL,false);
    // The camera's eye is the atlas sample, never a chase-camera offset.
    float dx=-sinf(yaw),dz=-cosf(yaw);
    int kind=g->mount.kind;
    g->mount.kind=RIDE_FLY;
    lens_bank=bank*(1-level);
    begin_stage(g,frame,P(dx*cosf(pitch)*5,y-sinf(pitch)*5,dz*cosf(pitch)*5),
                yaw,pitch,5,54,true);
    clock_s=t+14;
    air_land(&m,atlas);
    begin_models();
    houses_air_draw();
    rdpq_mode_fog(0);
    t3d_fog_set_enabled(false);
    rdpq_mode_alphacompare(0);
    // Flockmates from the previous shot peel away from our approach.
    for(int i=0;i<2;i++) {
        float side=i?1:-1;
        float forward=8.1f+3.4f*i+1.4f*t;
        float across=side*(2.41f+.57f*t+.42f*i+t*t*(home?1.8f:.6f));
        if(fabsf(across)>forward*.89f)continue;
        float lift=.32f*wave_sin(t*4.8f+i*1.7f);
        monsters_bank_rider(bank+side*t*.105f,-.11f,0,0);
        monsters_flight(.56f);
        monster_draw(2,dx*forward-dz*across,y-.31f*forward+lift,
                     dz*forward+dx*across,yaw+3.141593f-side*.23f*t,
                     .85f,14.4f+t*.86f+i*.31f);
    }
    if(reach>0)wing_view(t,bank,reach);
    float leave=ease(t,length-(home?.45f:.33f),length);
    float enter=1-ease(t,0,home?.34f:.44f);
    if(enter>0)ocean_exposure(home?0x071632:0xfff9db,enter);
    if(leave>0)ocean_exposure(0x0a142a,leave);
    finish_display();
    resident_ride=RIDE_FLY;
    g->mount.kind=kind;
    full_daylight=day;
    light=prior;
}

void scene_film(Game *g,surface_t *frame,const TitleFilm *film) {
    float t=film->t;
    switch(film_shot(t)) {
    case CREDIT_REEF:opening_ocean(g,frame,t);break;
    case FLIGHT_PORT:opening_flight(g,frame,t-FLOCK_END,false);break;
    case CAST_ORANGE:opening_cast(g,frame,0,t-PORT_END);break;
    case FLIGHT_HOME:opening_flight(g,frame,t-ORANGE_END,true);break;
    case CAST_FOUR:opening_cast(g,frame,1,t-VALENCIA_END);break;
    case CAST_WANTED:opening_cast(g,frame,2,t-FRIENDS_END);break;
    case BALL_REVEAL:opening_ball(g,frame,t-WANTED_END);break;
    case TITLE_SEA: {
        float age=t-TITLE_START;
        opening_title(g,frame,age,film->launch);
        int offset=opening_title_offset(film->launch);
        rdpq_attach(frame,NULL);
        hud_sea_mark(offset);
        float fade=1-ease(age,0,.84f)+ease(film->launch,3.28f,3.68f);
        if(fade>0) {
            rdpq_set_mode_standard();
            rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
            rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
            rdpq_set_prim_color(RGBA32(255,255,255,(uint8_t)(fade*255)));
            rdpq_fill_rectangle(0,0,320,240);
        }
        rdpq_detach_wait();
        break;
    }
    default:break;
    }
}
