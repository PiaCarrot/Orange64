// The opening uses a close view of the two shells. The field pickup's
// rear hinge is the common pivot here too, even for the latch and lettering.
typedef struct {Pt c,x,y,z;} BallFrame;
typedef struct {
    BallFrame lid,base;
    float inverse,reveal,charge,open,time;
    bool rocket;
} ShowBall;
static inline Pt gs_point(const BallFrame *m,float x,float y,float z) {
    return P(m->c.x+x*m->x.x+y*m->y.x+z*m->z.x,
             m->c.y+x*m->x.y+y*m->y.y+z*m->z.y,
             m->c.z+x*m->x.z+y*m->y.z+z*m->z.z);
}
static BallFrame gs_hinge(BallFrame m,float angle) {
    float s=sinf(angle),c=cosf(angle);
    Pt y=m.y,z=m.z;
    m.c=gs_point(&m,0,s,c-1);
    m.y=P(y.x*c-z.x*s,y.y*c-z.y*s,y.z*c-z.z*s);
    m.z=P(y.x*s+z.x*c,y.y*s+z.y*c,y.z*s+z.z*c);
    return m;
}
static BallFrame gs_frame(Pt center,float radius,float turn,float tilt,float roll) {
    float c=cosf(turn),s=sinf(turn),a=cosf(roll),b=sinf(roll);
    BallFrame m={
        center,P(radius*c*a,radius*c*b,-radius*s),
        P(-radius*b,radius*a,0),P(radius*s*a,radius*s*b,radius*c)
    };
    // Pitch the closed ball about its centre before separating the halves.
    m=gs_hinge(m,-tilt);
    m.c=center;
    return m;
}

// Twenty meridians. Three adjacent rings fit in one RSP vertex batch.
enum {GS_SIDES=20};
static const float gs_circle[GS_SIDES+5]={
    0,.309017f,.587785f,.809017f,.951057f,1,.951057f,.809017f,.587785f,.309017f,
    0,-.309017f,-.587785f,-.809017f,-.951057f,-1,-.951057f,-.809017f,-.587785f,-.309017f,
    0,.309017f,.587785f,.809017f,.951057f
};
static inline float gs_limit(float a) {return fminf(1,fmaxf(0,a));}

// Broad light from the left, a warm reflection near the lower edge and
// a travelling highlight on the enamel. Transform normals with each lid.
static Color gs_enamel(const ShowBall *ball,const BallFrame *m,Pt p,bool top) {
    float x=(p.x-m->c.x)*ball->inverse,y=(p.y-m->c.y)*ball->inverse,z=(p.z-m->c.z)*ball->inverse;
    float light=gs_limit(.47f-.39f*x+.40f*y+.32f*z);
    float rim=gs_limit(1.63f-3.14f*z);
    float gloss=gs_limit(top?-.48f*x+.61f*y+.635f*z:-.54f*x-.49f*y+.69f*z);
    gloss*=gloss;gloss*=gloss;gloss*=gloss;gloss*=gloss;
    float shine=gloss*gloss;
    Color c;
    if(ball->rocket) {
        c=top?color_mix(0x060511,0x313a5a,204*light*light):color_mix(0x6f0324,0xff213a,34+222*light);
        c=color_mix(c,top?0xda2746:0xff9172,139*rim);
    } else {
        // The lid catches the sun. The silver bowl mirrors the sky
        // along its upper left and picks up the dark sea under that arc.
        if(top) {
            float shadow=gs_limit(.5f+6.5f*(x-.69f-1.14f*y));
            c=color_mix(0xec7905,0xffbc14,235*light);
            c=color_mix(c,0x8b3007,217*shadow);
            c=color_mix(c,0xffd368,83*rim*(1-shadow));
        } else {
            float horizon=y+.62f-.42f*x-.46f*x*x;
            Color dark=color_mix(0x171c29,0x58617a,188*gs_limit(.62f-.55f*x+.20f*z));
            Color sky=color_mix(0x656e8a,0xeaf3ff,256*gs_limit(.67f-.68f*x+.12f*z));
            c=color_mix(dark,sky,256*gs_limit(.5f+8*horizon));
            c=color_mix(c,0xa7b8d4,61*rim);
        }
        float sweep=gs_limit(1-7*fabsf(.68f*x-.49f*y+.74f-ball->time));
        c=color_mix(c,0xfffadd,(top?42:25)*sweep);
        Color shade=color_mix(0x05051a,0xc5efff,217*rim*rim);
        c=color_mix(shade,c,256*ball->reveal);
    }
    if(top || ball->rocket)
        c=color_mix(c,0xfffcee,gs_limit(.32f*gloss+2.1f*shine*shine)*252*ball->reveal);
    return c;
}

static void gs_shell(const ShowBall *ball,bool top) {
    const BallFrame *m=top?&ball->lid:&ball->base;
    static const float latitude[]={0,.065f,.079f,.31f,.539f,.73f,.878f,.97f,1};
    float side=top?1:-1;
    submit();
    for(int row=0;row<8;row+=2) {
        for(int j=row;j<=row+2;j++) {
            float v=latitude[j]*side,r=j<2?.981f:sqrtf(1-v*v);
            for(int i=0;i<GS_SIDES;i++) {
                Pt p=gs_point(m,r*gs_circle[i],v,r*gs_circle[i+5]);
                Color ink;
                if(j<2) {
                    if(ball->rocket)ink=j?0xd4d8ec:0xffffff;
                    else ink=color_mix(0xbcc5cc,j?0x0c0912:0x120d16,256*ball->reveal);
                } else ink=gs_enamel(ball,m,p,top);
                vertex(p,ink);
            }
        }
        belt(0,GS_SIDES);belt(GS_SIDES,GS_SIDES);
        submit();
    }
    if(ball->open<=0)return;
    // Recessed metal inner bowl and a bright annular lip. Its outer edge
    // shares the equator's exact positions, right down to the hinge pin.
    static const float radii[]={.981f,.905f,0};
    static const float levels[]={0,.018f,.64f};
    static const Color metal[]={0x222139,0xffb342,0xfffee2};
    for(int j=0;j<3;j++)for(int i=0;i<GS_SIDES;i++) {
        vertex(gs_point(m,radii[j]*gs_circle[i],side*levels[j],radii[j]*gs_circle[i+5]),metal[j]);
    }
    belt(0,GS_SIDES);belt(GS_SIDES,GS_SIDES);
    submit();
}
static Pt gs_button(const ShowBall *ball) {
    static const float size[]={.246f,.245f,.192f,.144f,.108f,.085f,0};
    static const float depth[]={.933f,1.012f,1.036f,1.036f,1.048f,1.073f,1.092f};
    static const Color rocket[]={0x8e0c26,0xfffcf0,0xf1eced,0x151327,0x383455,0xe2e3ed,0xffffff};
    // The GS clasp has a black collar, a brushed metal ring and
    // a domed blue-black lens with a tiny reflected window.
    static const Color gs[]={0x110d14,0x08070c,0x100d17,0xb8c5d9,0xd4dcf0,0x131c33,0x394566};
    static const float silver[]={.244f,.244f,.155f,.151f,.088f,.083f,0};
    int step=ball->rocket?2:1,n=GS_SIDES/step;
    float push=.027f*ball->charge;
    for(int row=0;row<6;row+=2) {
        for(int j=row;j<=row+2;j++) {
            float z=depth[j]-(j>3?push:0);
            float r=ball->rocket?size[j]:silver[j];
            Color metal=ball->rocket?rocket[j]:gs[j];
            for(int i=0;i<GS_SIDES;i+=step) {
                Color c=shade(metal,217+37*gs_circle[i+5]);
                if(!ball->rocket)c=color_mix(j&1?0xe7f7ff:0x070912,c,256*ball->reveal);
                if(j>2)c=color_mix(c,0xffffff,256*ball->charge);
                vertex(gs_point(&ball->lid,r*gs_circle[i],r*gs_circle[i+5],z),c);
            }
        }
        belt(0,n);belt(n,n);
        submit();
    }
    if(!ball->rocket && ball->reveal>0) {
        float z=1.096f-push;
        Color spark=color_mix(0x222a49,0xf4fbff,256*ball->reveal);
        // Recessed lens, seen with two different-size reflections.
        for(int i=0;i<8;i++) {
            float r=i&1?.707107f:1;
            vertex(gs_point(&ball->lid,-.02f+.041f*dx[i]*r,.022f+.032f*dz[i]*r,z),spark);
        }
        for(int i=1;i<7;i++)face(0,i,i+1);
        submit();
        quad(gs_point(&ball->lid,.022f,-.008f,z),gs_point(&ball->lid,.041f,-.013f,z),
             gs_point(&ball->lid,.037f,-.032f,z),gs_point(&ball->lid,.018f,-.027f,z),spark);
        submit();
    }
    return gs_point(&ball->lid,0,0,1.12f-.027f*ball->charge);
}

// Raised enamel strokes follow the spherical lid. Short sections keep the
// longer curves above the metal as the ball turns and the lid swings back.
static Pt gs_letter_point(const BallFrame *m,float u,float v,float offset) {
    return gs_point(m,u,v,sqrtf(1-u*u-v*v)+offset);
}
// Four little dents in the gold. Each outline follows the lid's
// curvature and carries a narrow shadow on its upper edge.
static void gs_stamp(const ShowBall *ball) {
    static const int8_t sections[][8][2]={
        {{-7,46},{-5,44},{-8,41},{-10,37},{-10,32},{-14,33},{-15,39},{-12,44}},
        {{-6,37},{-4,37},{-3,35},{-3,33},{-5,32},{-7,33},{-8,35},{-7,36}},
        {{ 3,41},{ 6,45},{11,46},{14,44},{14,41},{10,40},{ 7,39},{ 3,38}},
        {{10,38},{14,37},{14,34},{11,31},{ 7,31},{ 5,33},{ 6,36},{ 8,37}}
    };
    for(int k=0;k<4;k++) {
        const int8_t (*p)[2]=sections[k];
        float cx=0,cy=0;
        for(int i=0;i<8;i++) {cx+=p[i][0]*.00125f;cy+=p[i][1]*.00125f;}
        for(int i=0;i<8;i++) {
            float x=.01f*p[i][0],y=.01f*p[i][1];
            float dy=y-cy;
            Color rim=dy<-.012f?0xffd74e:0x8d3a06;
            vertex(gs_letter_point(&ball->lid,x,y,.009f),color_mix(0x242132,rim,256*ball->reveal));
        }
        for(int i=0;i<8;i++) {
            float x=.01f*p[i][0],y=.01f*p[i][1];
            vertex(gs_letter_point(&ball->lid,.74f*x+.26f*cx,.71f*y+.29f*cy,.010f),
                   color_mix(0x12122c,y>cy?0xc76a09:0xdc8510,256*ball->reveal));
        }
        belt(0,8);
        vertex(gs_letter_point(&ball->lid,cx,cy,.011f),color_mix(0x19182b,0xc16a0c,256*ball->reveal));
        for(int i=0;i<8;i++)face(16,8+i,8+((i+1)&7));
        submit();
    }
}
static void gs_mark(const ShowBall *ball) {
    if(!ball->rocket) {gs_stamp(ball);return;}
    static const int8_t p[][2]={
        {-17,30},{-17,68},{12,68},{17,62},{17,53},{11,48},{-17,48},
        {99,0},{1,48},{18,30}
    };
    int n=sizeof(p)/sizeof(*p);
    for(int pass=0;pass<2;pass++) {
        float z=pass?.022f:.005f;
        float w=pass?.042f:.068f;
        Color ink=pass?0xff1835:0xffffff;
        for(int i=1;i<n;i++) {
            if(p[i-1][0]==99 || p[i][0]==99)continue;
            float x=p[i-1][0]*.01f,y=p[i-1][1]*.01f;
            float u=p[i][0]*.01f-x,v=p[i][1]*.01f-y;
            float length=sqrtf(u*u+v*v);
            int steps=1+(int)(length*7);
            float a=u*w/length,b=v*w/length;
            for(int j=0;j<steps;j++) {
                float l=x+u*j/steps-(j?0:.65f*a);
                float t=y+v*j/steps-(j?0:.65f*b);
                float r=x+u*(j+1)/steps+(j==steps-1?.65f*a:0);
                float d=y+v*(j+1)/steps+(j==steps-1?.65f*b:0);
                quad(gs_letter_point(&ball->lid,l-b,t+a,z),gs_letter_point(&ball->lid,r-b,d+a,z),
                     gs_letter_point(&ball->lid,r+b,d-a,z),gs_letter_point(&ball->lid,l+b,t-a,z),ink);
            }
        }
    }
}

// The rear axle is fixed to the centre frame. The collars at its ends
// belong to the base, and the central barrel turns with the top half.
static void gs_axle(const BallFrame *m) {
    for(int part=-1;part<=1;part++) {
        float x=part*.21f;
        if(count>BATCH-16)submit();
        int k=count;
        for(int j=-1;j<=1;j+=2)for(int i=0;i<8;i++) {
            vertex(gs_point(m,x+j*.102f,.063f*dx[i],-1+.063f*dz[i]),
                   shade(part?0x9d9caf:0xffc862,189+66*dx[i]));
        }
        belt(k,8);
        for(int j=k;j<k+16;j+=8)for(int i=1;i<7;i++)face(j,j+i,j+i+1);
    }
}

static void gs_spark(Pt p,float r,float angle,Color edge) {
    if(r<.042f)return;
    // A cluster of four tapered rays with a common white point.
    if(count>BATCH-17)submit();
    int k=count;
    sky_point(P(p.x,p.y,p.z+.06f),0xffffff,255);
    float c=cosf(angle),s=sinf(angle);
    for(int i=0;i<8;i++) {
        float u=dx[i]*c-dz[i]*s,v=dz[i]*c+dx[i]*s;
        float d=r*(i&1?.195f:(i&2)?1.13f:.88f);
        sky_point(P(p.x+d*u,p.y+d*v,p.z),0xffffff,243);
        sky_point(P(p.x+d*1.31f*u,p.y+d*1.31f*v,p.z-.02f),edge,i&1?122:226);
        int a=k+1+2*i,b=k+1+2*((i+1)&7);
        face(k,a,b);face(a,b,a+1);face(a+1,b,b+1);
    }
}
static void gs_glints(const ShowBall *ball,float t,Pt latch) {
    // Six 72-frame cycles match the original sparkle cue. In the last
    // cycle the light leaves the rim and converges on the release button.
    float beat=(t-9.35f)/1.2f;
    if(beat<0 || beat>6.3f)return;
    static const float sites[][3]={
        {-.43f,.75f,.51f},{.92f,.22f,.35f},{-.88f,.24f,.44f},
        {.37f,.84f,.40f},{-.48f,-.61f,.64f}
    };
    ocean_blend(true);
    for(int i=0;i<5;i++) {
        float f=weather_phase(beat+1-i*.196f);
        float size=(ease(f,0,.065f)-ease(f,.07f,.38f))*.69f;
        if(size<.042f)continue;
        const float *v=sites[i];
        Pt p=gs_point(i==4?&ball->base:&ball->lid,v[0]*1.04f,v[1]*1.04f,v[2]*1.04f);
        p.x+=.14f*f+(latch.x-p.x)*ball->charge;
        p.y+=(latch.y-p.y)*ball->charge;
        p.z+=(latch.z-p.z)*ball->charge;
        gs_spark(p,size,.28f*f-.12f,i==4?0x827add:0x6c85ba);
    }
    ocean_blend_end();
}

static void gs_core(Pt p,float t,float power) {
    float spread=ease(t,16.79f,18.44f);
    float radius=.37f+power*(.96f+4.6f*spread);
    ocean_blend(true);
    for(int i=0;i<20;i++) {
        unsigned f=seed(i,82);
        float angle=i*.3141593f+.31f*spread;
        float u=cosf(angle),v=sinf(angle);
        float l=radius*(1.23f+.04f*(f&63)+.51f*wave_sin(t*4.2f+i));
        float w=l*(.031f+.012f*((f>>12)&7));
        float z=p.z+((int)((f>>8)&15)-7)*.081f*l;
        if(count>BATCH-4)submit();
        int k=count;
        sky_point(p,0xffffff,255);
        sky_point(P(p.x+l*u-w*v,p.y+l*v+w*u,z),0xffd157,0);
        sky_point(P(p.x+l*u,p.y+l*v,z),0xfff9ce,107);
        sky_point(P(p.x+l*u+w*v,p.y+l*v-w*u,z),0xffd157,0);
        face(k,k+1,k+2);face(k,k+2,k+3);
    }
    ocean_fan(p,radius*2.4f,radius*2.4f,0xffc92a,220,0);
    ocean_fan(p,radius*1.4f,radius*1.4f,0xffffc4,255,0);
    for(int i=0;i<11;i++) {
        float a=i*2.4f+spread*.35f;
        float q=weather_phase(i*.173f+2*spread);
        float d=1.2f+6.62f*q;
        gs_spark(P(p.x+d*cosf(a),p.y+d*sinf(a),p.z+3.7f*q),
                 power*q*(1-q)*1.5f,a,0xffbf4b);
    }
    ocean_blend_end();
    // Glare spills across the near rim too. The sparks and shafts above
    // remain occluded by the lid while the lens catches the bloom.
    ocean_blend(false);
    ocean_fan(p,radius*1.54f,radius*1.54f,0xffffff,255,0);
    ocean_fan(p,radius*1.17f,radius*1.17f,0xffffff,255,0);
    ocean_fan(p,radius*.83f,radius*.83f,0xffffff,255,30);
    ocean_blend_end();
}

static void gs_showpiece(float t) {
    bool rocket=t<4.3f;
    float drop=ease(t,-.08f,.66f),rise=ease(t,5.13f,9.78f);
    float reveal=rocket?1:ease(t,9.12f,9.46f);
    float charge=ease(t,15.67f,16.58f);
    float open=ease(t,16.72f,17.57f);
    float push=ease(t,9.35f,16.76f);
    float yaw=rocket?-.13f+.16f*sinf(2.31f*t)-.74f*(1-drop):-.15f+.121f*wave_sin(t*1.42f);
    yaw+=.70f*ease(t,16.22f,17.63f);
    float tilt=(rocket?.32f:.198f)+(rocket?.061f:.028f)*wave_sin(t*1.71f)-.08f*open;
    float roll=rocket?.26f*(1-drop)+.041f*sinf(3.1f*t):.027f*wave_sin(t*1.52f);
    float size=rocket?2.92f:3.14f+.81f*push-1.37f*open;
    float y=rocket?-65+165*drop-9*ease(t,.61f,1.03f):312-191*rise+21*open;
    Pt center=screen_at(160,y+1.7f*wave_sin(t*2.11f),16,.384f);
    BallFrame body=gs_frame(center,size,yaw,tilt,roll);
    ShowBall ball={
        .lid=gs_hinge(body,1.58f*open),.base=gs_hinge(body,-.41f*open),
        .inverse=1/size,.open=open,.reveal=reveal,.charge=charge,.rocket=rocket,
        .time=.7f+.96f*wave_sin(t*2.05f)
    };
    ocean_solid(true);
    gs_shell(&ball,true);
    gs_shell(&ball,false);
    if(open<.59f)gs_mark(&ball);
    submit();
    Pt latch=gs_button(&ball);
    if(open)gs_axle(&body);
    if(rocket) {
        float pulse=.5f+.5f*wave_sin(7.63f*t);
        ocean_blend(true);
        ocean_fan(latch,.82f+1.28f*pulse,.82f+1.28f*pulse,0xff1230,49+117*pulse,0);
        ocean_fan(latch,.24f+.24f*pulse,.24f+.24f*pulse,0xffffff,255,72);
        ocean_blend_end();
    } else {
        gs_glints(&ball,t,latch);
        if(charge && t<17.24f) {
            float f=charge*(1-ease(t,16.71f,17.24f));
            ocean_blend(true);
            ocean_fan(latch,3.8f*f,3.8f*f,0xffe42c,210*f,0);
            ocean_fan(latch,1.32f*f,1.32f*f,0xffffff,255,0);
            gs_spark(latch,1.82f*f,t*.88f,0xffeba4);
            ocean_blend_end();
        }
        if(open)gs_core(gs_point(&body,0,.22f,.67f),t,open);
    }
}

// A brief, coloured streak trails each passing starter. Each shard sits
// at its own depth along the path, in front of the rising ball.
static void gs_starter(float a,int side,int species) {
    static const Color sky[]={0xd5ffcf,0xffe0bf,0xc1ecff};
    static const Color accents[]={0x56c693,0xff9650,0x579ee7};
    float light=ease(a,0,.15f)-ease(a,.69f,.97f);
    float depth=11.2f-4.55f*ease(a,.015f,.94f);
    float x=160+side*(a-.424f)*563,y=78+119*a-37*light;
    ocean_exposure(sky[species],light);
    ocean_blend(false);
    Pt at=screen_at(x,y,12,.384f);
    ocean_fan(at,9.3f,6.1f,0xffffff,252*light,0);
    for(int i=0;i<20;i++) {
        unsigned f=seed(i,species+9);
        float d=depth+1.68f+.13f*(f&15),u=x-side*(18+((f>>6)&255));
        float v=y+((int)((f>>14)&255)-128)*.77f;
        float w=9+((f>>22)&63);
        if(count>BATCH-3)submit();
        int k=count;
        Color c=i%3?0xffffff:accents[species];
        sky_point(screen_at(u,v,d,.384f),c,153*light);
        sky_point(screen_at(u-side*w,v-.27f*w,d,.384f),c,0);
        sky_point(screen_at(u-side*w*.37f,v-.021f*w,d,.384f),c,126*light);
        face(k,k+1,k+2);
    }
    ocean_blend_end();
    Pt m=screen_at(x,y,depth,.384f);
    ocean_solid(true);
    begin_models();
    // Sample the rig's stride at an absolute time, even when the scene
    // starts in the middle of the pass. Skip the crossfade from idle.
    float stride=monster_play(0,MONSTER_RETURN,0);
    float pose=stride?.105f+(stride-.11f)*ease(a,.02f,.82f):a+.63f;
    monster_draw(0,m.x-origin_x,m.y-1.44f,m.z-origin_z,side*(.89f-.72f*a),2.81f,pose);
}

static void opening_ball(Game *g,surface_t *surface,float t) {
    // The late music cue starts with three staggered flashes. Each starter
    // crosses in the direction of its original cut, ahead of the rising GS.
    static const float cut[]={4.56f,6.15f,7.68f};
    static const uint16_t pokemon[]={BD_BULBASAUR,BD_CHARMANDER,BD_SQUIRTLE};
    int cameo=-1;
    for(int i=0;i<3;i++)if(t>=cut[i]-.29f && t<cut[i]+.97f) {
        monster_load(0,pokemon[i],false);
        if(t>=cut[i])cameo=i;
    }
    bool daylight=full_daylight;
    full_daylight=true;
    arena_pages=0;
    begin_stage(g,surface,P(0,0,0),0,0,16,42,false);
    clock_s=t;
    float day=ease(t,9.12f,9.46f),white=ease(t,17.54f,18.63f);
    ocean_solid(false);
    Color top=color_mix(0x02020c,0xfff3d8,256*day);
    Color base=color_mix(0x000003,0xdfecff,256*day);
    gradient(faceoff_at(-3,-3),faceoff_at(323,-3),faceoff_at(323,243),faceoff_at(-3,243),top,base);
    if(t<4.16f || (t>5.35f && t<18.63f)) {
        ocean_blend(false);
        Pt p=screen_at(160,113,21,.384f);
        Color halo=t<4.16f?0x7e0726:color_mix(0x282349,0xffffff,256*day);
        ocean_fan(p,10,9,halo,t<4.16f?90:252,0);
        ocean_blend_end();
        gs_showpiece(t);
    }
    if(cameo>=0)gs_starter(t-cut[cameo],cameo==1?-1:1,cameo);
    if(t>=3.25f && t<4.3f)ocean_exposure(0,ease(t,3.25f,4.15f));
    if(white)ocean_exposure(0xffffff,white);
    submit();
    finish_display();
    full_daylight=daylight;
}
