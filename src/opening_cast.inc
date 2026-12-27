#include "outfits.h"

void opening_cast_hud(surface_t *surface,int shot,float t);

// Frame the portraits independently so the lower pair look out at eye level.
static void cast_plate(float l,float y,float r,float b,Color top,Color bottom) {
    gradient(faceoff_at(l,y),faceoff_at(r,y),faceoff_at(r,b),faceoff_at(l,b),top,bottom);
}
static void cast_panel(int x,int y,int w,int h,Color top,Color bottom,float t) {
    int r=x+w,b=y+h;
    cast_plate(x+3,y+4,r+7,b+7,0x382035,0x362442);
    cast_plate(x-3,y-3,r+3,b+3,0x14152b,0x23152c);
    cast_plate(x-1,y-1,r+1,b+1,0xfff7de,0xffd8a1);
    cast_plate(x,y,r,b,top,bottom);
    // Oblique highlights rise behind each portrait, clipped to the plate.
    for(int i=0;i<5;i++) {
        float a=weather_phase(.13f*t+i*.2f);
        float u=y+h*a;
        float v=u-h*.17f;
        Color ink=color_mix(top,bottom,(int)(a*224));
        ink=color_mix(ink,0xfffbc4,43);
        if(v>y && u+3<b)
            quad(faceoff_at(x,u),faceoff_at(r,v),faceoff_at(r,v+3),faceoff_at(x,u+3),ink);
    }
}
// The fruit in the corners turns in opposite directions. Subdivide each
// segment so the rim and the fine strips of pith stay round at 320x240.
static Pt citrus_at(float x,float y,float r,float a) {
    return faceoff_at(x+r*cosf(a),y+r*sinf(a));
}
static void citrus_slice(float x,float y,float r,float turn) {
    Pt center=faceoff_at(x,y);
    for(int i=0;i<32;i++) {
        float a=turn+i*.19634954f,b=a+.19634954f;
        Pt p0=citrus_at(x,y,.945f*r,a),p1=citrus_at(x,y,.945f*r,b);
        tri(center,p0,p1,0xfff7bd);
        quad(p0,p1,citrus_at(x,y,r,b),citrus_at(x,y,r,a),0xf77922);
        float s=a+((i&3)==0?.022f:0),e=b-((i&3)==3?.022f:0);
        Pt u=citrus_at(x,y,.87f*r,s),v=citrus_at(x,y,.87f*r,e);
        gradient(citrus_at(x,y,.105f*r,s),citrus_at(x,y,.105f*r,e),v,u,
                 0xffdb54,i&4?0xff8923:0xffa333);
    }
}
static void citrus_star(float x,float y,float r) {
    if(r<1)return;
    for(int i=0;i<4;i++) {
        int a=i*2,b=(a+1)&7,d=(a+2)&7;
        quad(faceoff_at(x,y),faceoff_at(x+.73f*dx[a]*r,y+dz[a]*r),
            faceoff_at(x+.28f*dx[b]*r,y+.28f*dz[b]*r),
            faceoff_at(x+.73f*dx[d]*r,y+dz[d]*r),0xfffef4);
    }
}
static void orange_sun(float t) {
    float lift=ease(t,.8f,1.20f),cx=161,cy=130;
    cast_plate(-1,-1,321,121,0x138eae,0x36d8cb);
    cast_plate(-1,120,321,241,0x36d8cb,0xc4f3ca);
    for(int i=0;i<14;i++) {
        float a=t*.116f+i*.448799f;
        gradient(citrus_at(cx,cy,26,a),citrus_at(cx,cy,26,a+.17f),
                 citrus_at(cx,cy,227,a+.14f),citrus_at(cx,cy,227,a-.035f),
                 0xf8fcaf,color_mix(0x1a9ab5,0x90e0c6,(int)(256*ease(sinf(a),-.32f,.32f))));
    }
    citrus_slice(-16+9*lift,32-4*wave_sin(2*t),56,-.4f*t);
    citrus_slice(337,220-20*lift,88,.34f*t);
    citrus_slice(288,7-6*wave_sin(t),28,-.52f*t);
    citrus_star(59,65,12*ease(t,1.25f,1.44f)*(1-ease(t,1.44f,1.80f)));
    static const uint16_t spark[][3]={{25,147,8},{53,203,11},{78,51,5},
                                     {273,102,13},{234,41,7},{297,65,6},{35,121,3}};
    for(unsigned i=0;i<sizeof(spark)/sizeof(*spark);i++) {
        float phase=weather_phase(.69f*t+.27f*i);
        citrus_star(spark[i][0],spark[i][1]-12*phase,spark[i][2]*wave_sin(3.14159f*phase));
    }
}

static void cast_quartet(float t) {
    static const Color inks[][2]={{0x00636e,0x6bdba6},{0xaa2930,0xff9663},
                                  {0x69327e,0xd569c2},{0x215b94,0x8ad4e9}};
    cast_plate(-1,-1,321,241,0xff9b36,0xed5540);
    for(int i=0;i<6;i++) {
        float x=i*88-27;
        quad(faceoff_at(x,-1),faceoff_at(x+24,-1),faceoff_at(x-78,241),faceoff_at(x-102,241),0xf77829);
    }
    for(int i=0;i<4;i++)
        cast_panel(21+149*(i&1),10+115*(i>>1),129,89,inks[i][0],inks[i][1],t+i*.35f);
}
static void cast_rocket(int y) {
    cast_plate(-1,-1,321,241,0x02010b,0x000002);
    cast_plate(52,y-3,268,y+130,0xe51843,0x700d2a);
    cast_plate(54,y-1,266,y+128,0xffdf95,0xcc5730);
    cast_plate(55,y,265,y+127,0x111534,0x291333);
    // The diagonal red leg of the R continues behind Meowth's ears.
    int x=64;
    cast_plate(x,y+8,x+15,y+118,0xfe2145,0xb80932);
    cast_plate(x+13,y+8,x+61,y+21,0xfe2145,0xf51d42);
    cast_plate(x+53,y+17,x+68,y+56,0xf51d42,0xe01237);
    cast_plate(x+13,y+46,x+61,y+59,0xe01237,0xd10e34);
    quad(faceoff_at(x+25,y+54),faceoff_at(x+45,y+54),faceoff_at(x+87,y+118),
         faceoff_at(x+65,y+118),0xd00e34);
    quad(faceoff_at(247,y),faceoff_at(265,y),faceoff_at(265,y+16),
         faceoff_at(144,y+127),0x861232);
}
static void cast_actor(Game *frame,int role,float px,float py,float depth,float dir,
                       ActorExpression mood,float time) {
    float scale=actor_match_scale(role);
    depth*=scale;
    float x=(px-160)*depth/312.6f;
    float y=1.46f-(py-120)*depth/312.6f-1.50f*scale;
    frame->time=time;
    actor_expression(role,mood);
    actor_draw_step(frame,role,x,y,2.5f-depth,dir+atan2f(-x,depth),false,false,false,0,STANCE_GROUND);
}

static void cast_gallery(int x,int y) {
    // All four screens share immutable view matrices. Only the scissor
    // and raster origin change, so no panel looks down on its subject.
    static T3DViewport panel;
    static bool ready;
    if(!ready) {
        panel=t3d_viewport_create();
        t3d_viewport_set_area(&panel,x,y,129,89);
        t3d_viewport_set_projection(&panel,T3D_DEG_TO_RAD(16.20f),SCALE*.30f,SCALE*14);
        t3d_viewport_look_at(&panel,&(fm_vec3_t){{0,1.46f*SCALE,2.5f*SCALE}},
            &(fm_vec3_t){{0,1.46f*SCALE,0}},&(fm_vec3_t){{0,1,0}});
        ready=true;
    }
    t3d_viewport_set_area(&panel,x,y,129,89);
    t3d_viewport_attach(&panel);
}

static void opening_cast(Game *g,surface_t *surface,int shot,float t) {
    bool daylight=full_daylight;
    full_daylight=true;
    arena_pages=0;
    if(shot==2)monster_load(0,BD_MEOWTH,false);
    begin_stage(g,surface,P(0,1.46f,0),0,0,2.5f,42,false);
    ocean_solid(false);
    int y=53+(int)(236*ease(t,POSTER_LEAVE,WANTED_END-FRIENDS_END));
    if(!shot)orange_sun(t);
    else if(shot==1)cast_quartet(t);
    else cast_rocket(y);
    ocean_solid(true);
    if(shot==1) {
        // This shot has no monsters. Their two adjacent, empty slots
        // hold the four close meshes, with no new permanent allocation.
        uint8_t *a=overworld_borrow(0,STAGE_SIDE_BYTES);
        uint8_t *b=overworld_borrow(1,STAGE_SIDE_BYTES);
        assert(a && b==a+STAGE_SIDE_BYTES);
        actors_begin_cast(a,2*STAGE_SIDE_BYTES);
    } else actors_begin();
    Game frame={.distance=4,.dialog=-1,.throw_ball=-1};
    if(!shot) {
        // Catch the passing gull, follow it with the eyes, then turn
        // into the same right-handed V as the last beat of a field spin.
        float turn=ease(t,.31f,1.12f);
        float rise=ease(t,.72f,1.24f),snap=ease(t,1.17f,1.41f);
        float relax=ease(t,1.45f,1.8f);
        float zoom=ease(t,.07f,2.86f);
        float dir=.88f*(1-turn)-.13f*turn;
        float px=151+22*turn,py=122-7*rise-7*snap+6*relax;
        frame.flight.active=true;
        frame.flight.turn=-.31f*(1-ease(t,.32f,.83f));
        frame.flight.look=.74f*(1-ease(t,.35f,.95f));
        if(t>.69f) {
            frame.spin.direction=1;
            frame.spin.brake=.1f;
            float pose=.32f*ease(t,.69f,1.27f)+.39f*ease(t,1.25f,3.28f);
            frame.spin.stop=.1f+pose*SPIN_POSE_SECONDS;
        }
        ActorExpression mood=t<.36f?FACE_GLANCE:t<1.08f?FACE_WARM:
                             t>1.31f && t<1.97f?FACE_WINK:FACE_JOY;
        cast_actor(&frame,ACT_ORANGE,px,py,2.17f-.4f*zoom-.1f*(snap-relax),dir,mood,t+1.96f);
    } else if(shot==1) {
        enum {TRACEY_CLASS=70};
        const int role[]={actor_trainer(TRACEY_CLASS),ACT_CROSS,ACT_IVY,ACT_PRIMA};
        static const ActorExpression mood[]={FACE_WARM,FACE_FOCUSED,FACE_WARM,FACE_AUTO};
        for(int i=0;i<4;i++) {
            int x=21+149*(i&1),v=10+115*(i>>1);
            cast_gallery(x,v);
            float turn=ease(t-i*.16f,.03f,.97f);
            float dir=(i&1?-1:1)*(.69f-.42f*turn);
            // Leave clearance above Cross's spikes and Prima's cowlick.
            static const int center[]={128,137,128,137};
            float range=(i==3?3.49f:3.32f)-.18f*ease(t,0,3);
            cast_actor(&frame,role[i],160,center[i],range,dir,mood[i],t+i*.65f+.47f);
        }
    } else if(y<240) {
        enum {JESSIE_CLASS=78,JAMES_CLASS=79};
        rdpq_set_scissor(55,y,265,y+127<240?y+127:240);
        float zoom=ease(t,0,3.62f);
        cast_actor(&frame,actor_trainer(JESSIE_CLASS),218,y+52,2.93f-.22f*zoom,
                   -.91f+.45f*ease(t,.12f,1.26f),FACE_WARM,t+.41f);
        cast_actor(&frame,actor_trainer(JAMES_CLASS),147,y+81,2.51f-.2f*zoom,
                   .78f-.49f*ease(t,.35f,1.45f),FACE_FOCUSED,t+1.4f);
        begin_models();
        Pt p=screen_at(89,y+145,1.32f,.384f);
        monster_draw(0,p.x-origin_x,p.y,p.z-origin_z,.55f,.52f,t+.41f);
    }
    rdpq_set_scissor(0,0,320,240);
    if(!shot) {
        float fade=1-ease(t,0,.13f)+ease(t,3.09f,ORANGE_END-PORT_END);
        if(fade>0)ocean_exposure(0x0a142a,fade);
    }
    finish_display();
    full_daylight=daylight;
    if(shot)opening_cast_hud(surface,shot,t);
}
