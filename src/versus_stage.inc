// A single perspective pass. The two actors and any tournament partner
// write to the ordinary depth buffer, with no render-to-texture portraits.
static Pt faceoff_at(float x,float y) {return screen_at(x,y,6,.384f);}

static void versus_backdrop(float t,float impact) {
    rdpq_mode_zbuf(false,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    // The red GBC slash narrows down to the bright spine of the split.
    float bias=(1-ease(t,.52f,1.05f))*55;
    float top=196+bias,bot=124-bias;
    float xx[]={top,top*.55f+bot*.45f,bot};
    const float yy[]={0,108,240};
    const Color palette[2][3]={{0x942536,0xff9044,0xde342b},{0x163d80,0x4fcee8,0x1167a4}};
    for(int side=0;side<2;side++) {
        const Color *colors=palette[side];
        for(int j=0;j<2;j++) {
            float a=side?xx[j]:0,b=side?320:xx[j];
            float c=side?320:xx[j+1],d=side?xx[j+1]:0;
            gradient(faceoff_at(a,yy[j]),faceoff_at(b,yy[j]),faceoff_at(c,yy[j+1]),
                     faceoff_at(d,yy[j+1]),colors[j],colors[j+1]);
        }
        for(int i=0;i<18;i++) {
            unsigned hash=seed(i+1,side+27);
            float v=19+(hash&255)*.75f;
            float size=16+(hash>>9&63),h=i%5?.93f:4.1f;
            float dx=fmodf(t*(95+(hash>>16&127))+i*55,235)-size;
            float edge=top+(bot-top)*(v/240);
            float a=side?fmaxf(320-dx-size,edge+6):dx;
            float b=side?320-dx:fminf(dx+size,edge-6);
            if(b<=a)continue;
            Color tint=side?0xbcf6ff:0xffd97b;
            Color ink=color_mix(colors[1],tint,(i%5?112:64)+(unsigned)(78*impact));
            float rise=(b-a)*.085f;
            quad(faceoff_at(a,v),faceoff_at(b,v-rise),faceoff_at(b,v+h-rise),faceoff_at(a,v+h),ink);
        }
    }
    for(int i=0;i<3;i++) {
        float w=i==0?6:i==1?3:1;
        Color color=i==0?0x181d37:i==1?(t<1.61f?0xeb283c:0xffad28):0xfff7c0;
        quad(faceoff_at(top-w,0),faceoff_at(top+w,0),faceoff_at(bot+w,240),faceoff_at(bot-w,240),color);
    }
    submit();
    rdpq_mode_zbuf(true,true);
}

// The Trainer Card uses the same live face, hands and badge props as
// the two ceremonies. Keep the field pose and camera completely separate.
void scene_card(const Game *g,const Adventure *a,surface_t *surface) {
    bool daylight=full_daylight;
    full_daylight=true;
    begin_stage(g,surface,P(0,1.20f,0),0,0,2.5f,42,false);
    rdpq_mode_zbuf(false,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    Color sky=a->female?0xf68b38:0x6a5bb5;
    Color sea=a->female?0xffda7b:0xd3acfe;
    gradient(faceoff_at(0,0),faceoff_at(320,0),faceoff_at(0,213),faceoff_at(320,213),sky,sea);
    for(int j=0;j<7;j++) {
        float y=21+j*35;
        Color shade=color_mix(sky,sea,48+28*j);
        quad(faceoff_at(0,y),faceoff_at(230,y-70),faceoff_at(0,y+9),faceoff_at(230,y-61),shade);
    }
    submit();
    rdpq_mode_zbuf(true,true);
    actors_begin();
    unsigned n=a->menu.badge;
    bool show=a->menu.page==START_BADGES && (n==0?(a->islands.flags&IS_CISSY)!=0:
                                              n==1 && (a->islands.east&EAST_DANNY));
    Game frame={.time=a->seconds,.distance=4,.dialog=-1,.area=n?NAVEL_GYM:MIKAN};
    actor_expression(ACT_ORANGE,show?FACE_JOY:FACE_WARM);
    if(show)actor_badge(1);
    float depth=show?2.95f:2.89f;
    float px=show?103:81;
    actor_draw(&frame,ACT_ORANGE,(px-160)*depth/312.6f,-.129f,2.5f-depth,show?.19f:.48f,false,false);
    finish_display();
    full_daylight=daylight;
}

static void versus_stage(const Game *g,const Adventure *a,surface_t *surface,float t) {
    const Trainer *trainer=a->duel.trainer;
    bool pair=trainer->partner_class!=0;
    bool daylight=full_daylight;
    full_daylight=true;
    begin_stage(g,surface,P(0,1.45f,0),0,0,2.5f,42,false);
    float hit=ease(t,1.53f,1.62f)*(1-ease(t,1.62f,1.88f));
    versus_backdrop(t,hit);
    actors_begin();
    Game frame={.time=t,.challenge=true,.versus=true,.distance=5,.dialog=-1};
    for(int i=0;i<(pair?3:2);i++) {
        int role=i?actor_opponent(trainer,i!=1):ACT_ORANGE;
        float side=i?-1:1,age=t-(i==2?.13f:0);
        float scale=actor_match_scale(role);
        float entry=ease(age,DUEL_VS_CUT,1.11f);
        float turn=ease(age,.77f,1.33f);
        float lift=ease(age,1.18f,1.68f);
        float slide=1-entry;
        float center=i?(pair?(i==2?277:205):246):72;
        float zoom=ease(age,.72f,2.92f);
        float depth=(2.25f-.18f*zoom-.062f*hit+(pair && i?.59f:0))*scale;
        float px=center-side*(177*slide+3*hit);
        float x=(px-160)*depth/312.6f,z=2.5f-depth;
        float y=1.45f-(1.43f+(pair && i?.024f:0))*scale;
        // Keep the tip of Blue's crest inside the letterbox.
        if(i && !pair && trainer->class_id==trainer_at(TRAINER_BLUE)->class_id)
            y-=.125f*scale;
        float dir=side*(1.24f-.50f*turn+.034f*hit);
        if(pair && i==1)dir+=.22f;
        frame.gaze=turn;
        frame.open_palm=hit;
        frame.gesture=lift;
        frame.throw_ball=i?-1:1.065f+.40f*turn+.29f*lift+.08f*hit;
        if(!i) {
            actor_expression(role,FACE_FOCUSED);
            float grip[3];
            actor_throw_grip(&frame,role,dir,x,z,grip);
            ball_spin(origin_x+grip[0],y+grip[1],origin_z+grip[2],.35f,
                      BAG_POKE_BALL,.22f*(1-turn));
        } else {
            bool cross=a->duel.challenger==CH_CROSS;
            ActorExpression face=turn<.62f?(cross?FACE_GLANCE:FACE_CLOSED):FACE_FOCUSED;
            actor_expression(role,face);
        }
        actor_draw(&frame,role,x,y,z,dir,false,false);
    }
    finish_display();
    full_daylight=daylight;
}
