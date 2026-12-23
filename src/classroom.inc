// Orange's desk faces the north windows. Use metre coordinates for
// the furniture so actor joints can meet the tabletop and seat exactly.
static void solid_at(float x,float z,float y,float w,float d,float h,Color tone) {
    box(origin_x+x-w*.5f,y,origin_z+z-d*.5f,w,h,d,tone);
}

static void notebook(float x,float z,float y) {
    // Ink, page folds and cover share a single top face.
    float u=origin_x+x-.255f,v=origin_z+z-.173f;
    wall(u,y,eye_z<v+.173f?v:v+.346f,.51f,.035f,0x234564);
    float side=eye_x<u+.255f?u:u+.51f;
    quad(P(side,y,v),P(side,y,v+.346f),P(side,y+.035f,v+.346f),P(side,y+.035f,v),0xc99367);
    room_surface(IT_JOURNAL,P(u,y+.035f,v),P(u+.51f,y+.035f,v),
                 P(u+.51f,y+.035f,v+.346f),P(u,y+.035f,v+.346f),0xfff7f0,0xffffff);
    solid_at(x+.316f,z,y,.029f,.308f,.027f,0xee7c24);
}

static void volumes(float x,float z,float y,int n,float scale) {
    float w=.092f*n*scale;
    bindings(IT_BINDINGS,origin_x+x-.046f*scale,origin_z+z-.11f*scale,y,
             w,.22f*scale,.333f*scale,0xffdf91);
}

static void study_desk(void) {
    float x=-1.06f;
    disc(origin_x+x,.017f,origin_z+.69f,1.15f,.83f,0x7c8d90);
    disc(origin_x+x,.023f,origin_z+1.07f,.45f,.49f,0x556776);
    for(int a=-1;a<=1;a+=2) {
        for(int b=-1;b<=1;b+=2) {
            solid_at(x+.77f*a,.372f+.30f*b,.012f,.085f,.085f,.742f,0x5c4944);
            solid_at(x+.25f*a,1.08f+.226f*b,.015f,.051f,.051f,.426f,0x365167);
        }
        solid_at(x+.249f*a,1.324f,.41f,.051f,.048f,.547f,0x426880);
    }
    solid_at(x,1.09f,.38f,.61f,.56f,.088f,0xb67b42);
    solid_at(x,1.087f,.46f,.592f,.54f,.043f,0xe4a34b);
    solid_at(x,1.342f,.719f,.602f,.068f,.218f,0xb67140);
    solid_at(x,1.342f,.927f,.628f,.071f,.038f,0xe79743);
    solid_at(x,.369f,.663f,1.684f,.669f,.113f,0x8b5234);
    solid_at(x,.369f,.743f,1.854f,.846f,.073f,0xad693c);
    solid_at(x,.369f,.815f,1.86f,.853f,.026f,0xf2b862);
    notebook(x+.484f,.42f,.842f);
    solid_at(x-.558f,.24f,.842f,.372f,.27f,.047f,0x1f5b74);
    solid_at(x-.558f,.237f,.884f,.362f,.253f,.039f,0xffe4b0);
    solid_at(x-.56f,.24f,.923f,.372f,.27f,.031f,0x4e959e);
}

static void classroom(void) {
    for(int z=-4;z<=4;z++)for(int x=-4;x<=4;x++) {
        if(in_view(room_x(x),0,room_z(z),1.56f))
            top_tile(IT_LAB_FLOOR,x,z,0,1,1,(x+z)&1?0xe3e8e8:0xe8ecea);
    }
    for(int side=-1;side<=1;side+=2) {
        window_wall(0,3.88f*side,8.2f,.19f,4.2f,side>0?-.68f:.65f,4.75f,1.06f,2.16f,0xf7f7ea);
        cuboid(0,3.76f*side,0,8.1f,.12f,.9f,0x8db7c0);
        cuboid(0,3.69f*side,.84f,8,.066f,.069f,0x41708d);
        cuboid(0,3.69f*side,0,8,.07f,.18f,0x496886);
        cuboid(4*side,0,0,.18f,7.76f,4.2f,0xd1e1e5);
        cuboid(3.89f*side,0,0,.09f,7.68f,.9f,0x88b4bb);
        cuboid(3.84f*side,0,.82f,.08f,7.7f,.081f,0x4b7183);
        cuboid(3.82f*side,0,0,.08f,7.82f,.147f,0x466783);
        // The lecture room catches the bay from both sides.
        vista(side>0?-.68f:.65f,3.71f*side,1.06f,4.75f,2.16f,4);
    }
    floor_rect(origin_x-5.4f,4.19f,origin_z-5.2f,10.8f,10.4f,0xe7eee9);
    for(int i=0;i<2;i++) {
        float shelf=-3.224f+1.036f*i;
        fixture(IT_LAB_BOOKCASE,shelf,-3.39f,1.021f,.52f,2.318f,0x947453);
        cuboid(shelf,3.45f,0,1.014f,.52f,.94f,0x6e9aad);
        front_tile(IT_DRAWERS,shelf,3.168f,.048f,1.005f,.854f,0xffe8b7);
        cuboid(shelf,3.423f,.94f,1.027f,.59f,.072f,0xd4e7e9);
    }
    volumes(-3.95f,4.34f,1.012f,6,1.17f);
    // Recessed chalkboard and ledge on the wall behind Orange.
    solid_at(-4.939f,.12f,1.14f,.084f,4.14f,1.808f,0x835743);
    solid_at(-4.885f,.12f,1.2f,.052f,4.016f,1.69f,0x236365);
    solid_at(-4.84f,.12f,1.116f,.264f,4.22f,.066f,0xcb9058);
    for(int i=0;i<3;i++) {
        solid_at(-4.797f,.3f+i*.218f,1.187f,.055f,.151f,.051f,i?0xffe4ad:0xd3eaec);
        for(int j=0;j<4;j++)
            solid_at(-4.851f,-1.372f+i*1.23f+.355f,2.65f-.183f*j,.021f,
                     .44f+.168f*((i+2*j)%4),.035f,j?0x97c2ad:0xffeda1);
    }
    solid_at(-.86f,-4.174f,0,3.272f,.784f,.84f,0x5d93a4);
    solid_at(-.86f,-4.174f,.842f,3.39f,.865f,.084f,0xd0e7ee);
    volumes(-1.97f,-3.99f,.93f,7,1.237f);
    houseplant(3.61f,-2.14f);
    houseplant(-3.33f,2.54f);
    study_desk();
}

static void present_butterfree(Game *actor,float x,float z,float yaw,float t) {
    const Pt socket=P(origin_x+1.954f,1.564f,origin_z-.31f);
    float f=t-IVY_OPEN;
    if(f<.24f) {
        float hand[3],save=actor->gesture;
        actor->gesture=.27f;
        actor_ivy_grip(actor,yaw,x,z,hand);
        actor->gesture=save;
        float u=fminf(1,(t-IVY_RELEASE)/(IVY_OPEN-IVY_RELEASE));
        float px=(origin_x+hand[0])*(1-u)+socket.x*u;
        float py=hand[1]*(1-u)+socket.y*u+1.613f*u*(1-u);
        float pz=(origin_z+hand[2])*(1-u)+socket.z*u;
        float size=.456f*(1-ease(f,.128f,.24f));
        ball_shell(px,py,pz,size,BAG_POKE_BALL,6.2831853f*u,ease(f,-.021f,.154f));
    }
    ball_flash(socket,f-.076f,false);
}

static void show_ball(Game *actor,float x,float z,float yaw) {
    float q[3],r[3],spin=0,t=actor->gesture;
    if(t<=.27f || t>=.77f)actor_ivy_grip(actor,yaw,x,z,q);
    else {
        // Sample both endpoints from the skeleton so changing Ivy's
        // proportions cannot separate the catch from the open palm.
        actor->gesture=.27f;actor_ivy_grip(actor,yaw,x,z,q);
        actor->gesture=.77f;actor_ivy_grip(actor,yaw,x,z,r);
        actor->gesture=t;
        float u=(t-.27f)*2;
        for(int j=0;j<3;j++)q[j]+=(r[j]-q[j])*u;
        q[1]+=2.34f*u*(1-u);
        spin=6.2831853f*u;
    }
    ball_spin(origin_x+q[0],q[1],origin_z+q[2],.456f,BAG_POKE_BALL,spin);
}

static void lesson_view(const Game *g,const Adventure *a,surface_t *surface) {
    const Story *s=&a->story;
    Lens shot=s->shot;
    bool dialog=a->mode==PLAY_LECTURE;
    bool pov=!dialog && s->setup==WAKE_BLINK;
    bool speaking=(dialog && s->line) || s->setup==WAKE_CALL;
    bool butterfly=ivy_example(s->line);
    float t=s->display_time;
    float flutter=ease(t,IVY_OPEN+.148f,IVY_OPEN+.49f);
    float look=ease(t,IVY_RELEASE-.185f,IVY_OPEN+.21f);
    if(butterfly && t<IVY_REVEAL)speaking=false;
    if(butterfly) {
        bool ok=monster_load(0,BD_BUTTERFREE_VALENCIA,false);assert(ok);
        monster_play(0,MONSTER_IDLE,0);
    } else monsters_unload();
    begin_stage(g,surface,P(shot.x,shot.y,shot.z),shot.yaw,shot.pitch,shot.distance,42,false);
    classroom();
    const float ix=.58f,iz=-.79f,yaw=-.54f;
    Game ivy={.time=g->time,.professor=true,.distance=3,.dialog=-1,.desk_pose=s->desk,
              .gesture=fmaxf(0,s->ball_time/IVY_TOSS_DURATION),.gaze=-.242f+.91f*look};
    ivy.open_palm=ease(ivy.gesture,.19f,.31f)*(1-ease(ivy.gesture,.684f,.797f));
    if(butterfly) {
        ivy.open_palm=fmaxf(ivy.open_palm,look);
        ivy.pocket=fminf(1,fmaxf(0,(t-IVY_OPEN-.47f)/.86f));
        if(s->line==LINE_IVY_SPEECH_7)ivy.gaze-=.91f*ease(s->elapsed,.01f,.58f);
    }
    disc(origin_x+ix,.024f,origin_z+iz,.407f,.297f,0x647680);
    if(butterfly && t>=IVY_RELEASE)present_butterfree(&ivy,ix,iz,yaw,t);
    else show_ball(&ivy,ix,iz,yaw);
    begin_models();
    if(butterfly && flutter>0) {
        float rise=1.564f+(-.328f+.062f*sinf(t*2.27f))*flutter;
        float drift=ease(t,IVY_REVEAL,IVY_REVEAL+2.2f);
        monster_draw(0,1.954f+.126f*drift*sinf(t*1.68f),rise,-.31f,-.47f+.27f*sinf(g->time*1.41f),
                     .792f*flutter,g->time);
    }
    actors_begin();
    actor_draw(&ivy,ACT_IVY,ix,0,iz,yaw,speaking,false);
    float dx=eye_x-origin_x+1.06f,dz=eye_z-origin_z-1.04f;
    if(!pov && dx*dx+dz*dz>.56f) {
        Game girl={.distance=3,.time=g->time,.dialog=-1,.at_desk=true,.desk_pose=s->desk,
                   .gaze=-s->desk*(.438f+.154f*look),.sleepy=!dialog,
                   .shut=s->desk<.39f || (!dialog &&
                         ((s->setup==WAKE_HOUR && s->elapsed>.69f && s->elapsed<.96f) ||
                          (s->setup==WAKE_DAY && s->elapsed>1.05f && s->elapsed<1.36f)))};
        actor_draw(&girl,ACT_ORANGE,-1.06f,0,1.04f,3.055f,false,false);
    }
    finish_display();
}
