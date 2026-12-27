// Race scenery stays near the origin. Only the atlas, two battle slots,
// the ordinary trainer cache and the stage vertex ring are needed.
#define RACE_UNIT .105f
#define RACE_SWELL .098f
static Pt race_pt(float x,float y,float z) {return P(origin_x+x,y,origin_z+z);}

typedef struct {
    float x,y,z,heading,pitch,bank,swim;
    Saddle shell;
} RaceRider;

// Build a row at every change of slope. Subtle irregularities along the
// whitecap disappear at Lapras's lane so takeoff follows the play surface.
static void race_sea(float px,float time) {
    enum { ROW=11 };
    static const float depth[ROW]={-86,-39,-20,-10,-3,-1,1,2.8f,5.2f,9,54};
    static const float slope[ROW]={0,0,0,0,0,.12f,.84f,1,.92f,.34f,0};
    static const Color sea[ROW]={0x9ac9e9,0x73b4e7,0x518cca,0x3d8cd2,0x28c7e5,
        0x45dbf1,0x57c6ee,0x429fdb,0x3688cb,0x286ebc,0x3a73ac};
    static const int step[]={-40,-30,-21,-13,-6,0,6,13,21,30,40};
    float phase=px*RACE_UNIT;
    int scroll=(int)(phase*247)&2047;
    float x[40],y[40];
    int centers[3],waves=0,n=0;
    x[n]=-88;y[n++]=0;
    int page=(int)px>>8;
    for(int i=page-1;i<=page+1;i++)if(i>=0 && i<WAVE_PAGES) {
        int probe=(i<<8)+128;
        int top=probe+trials_wave_crest(probe);
        if(fabsf(top-px)>285)continue;
        centers[waves++]=n+5;
        for(unsigned j=0;j<sizeof(step)/sizeof(*step);j++) {
            int at=top+step[j];
            x[n]=(at-px)*RACE_UNIT;
            y[n++]=trials_wave_height(at)*RACE_SWELL;
        }
    }
    x[n]=88;y[n++]=0;
    water_material(false);
    for(int start=0;start<n-1;start+=4) {
        int end=start+4<n?start+4:n-1;
        for(int i=start;i<=end;i++) {
            float key=y[i]*25;
            for(int j=0;j<ROW;j++) {
                float h=slope[j]*y[i];
                Color c=key>0?color_mix(sea[j],0xe1ffff,(int)(key*slope[j]*3.5f)):sea[j];
                uv_point(race_pt(x[i],h,depth[j]),scroll+x[i]*247,depth[j]*224,c);
            }
        }
        water_strips(end-start,ROW);
    }
    water_material_end();
    for(int i=0;i<waves;i++) {
        float a=x[centers[i]],h=y[centers[i]];
        if(a< -12 || a>19)continue;
        // Two ragged edges break up the crest when seen from the side.
        for(int j=0;j<12;j++) {
            float z=.36f+j*.38f;
            float l=.64f+.36f*sinf(j*4.5f+time*9.4f);
            float b=.68f+.32f*sinf((j+1)*4.5f+time*9.4f);
            float v=h*(z<1?.84f+.36f*(z-1):z<2.8f?1+.089f*(z-2.8f):1-.033f*(z-2.8f));
            float w=h*(z<.62f?.84f+.36f*(z-.62f):z<2.42f?1+.089f*(z-2.42f):1-.033f*(z-2.42f));
            gradient(race_pt(a-.41f*l,v+.011f,z),race_pt(a-.41f*b,w+.011f,z+.38f),
                     race_pt(a+.30f*b,w+.056f*b,z+.38f),race_pt(a+.30f*l,v+.056f*l,z),
                     0x8deffa,0xf2ffff);
            if(j&1)energy_core(race_pt(a-.43f*l,v+.29f*l,z),.107f*l,0xffffff,0xa1eaff);
        }
    }
}

// Small sandy islets pass behind the far lane. Their palm crowns use the
// same two atlas pages as the field and bend at the crown.
static void race_palm(float x,float z,float h,float lean) {
    float w=h*.04f;
    for(int i=0;i<2;i++) {
        float y=i*h*.47f+.42f,tx=x+lean*i*i*.25f,u=tx+lean*(1+2*i)*.25f;
        tex(7,32,1,30,30,race_pt(u-w,y+.47f*h,z),race_pt(u+w,y+.47f*h,z),
            race_pt(tx+w,y,z),race_pt(tx-w,y,z),0xfff6c7,0xc3a488);
    }
    x+=lean;
    for(int i=0;i<8;i++) {
        float u=dx[i],v=dz[i],l=h*(i&1?.44f:.64f),a=.18f*h;
        float top=h*(i&1?1.29f:1.16f);
        Pt root0=race_pt(x+.31f*a*v,h+.36f,z-.31f*a*u);
        Pt root1=race_pt(x-.31f*a*v,h+.36f,z+.31f*a*u);
        Pt mid0=race_pt(x+.56f*l*u+a*v,top,z+.56f*l*v-a*u);
        Pt mid1=race_pt(x+.56f*l*u-a*v,top,z+.56f*l*v+a*u);
        Pt tip0=race_pt(x+l*u+.34f*a*v,top-.63f*l,z+l*v-.34f*a*u);
        Pt tip1=race_pt(x+l*u-.34f*a*v,top-.63f*l,z+l*v+.34f*a*u);
        tex(12,i&1?32:0,0,32,18,root0,root1,mid1,mid0,0xbde893,0xe9ffcf);
        tex(12,i&1?32:0,17,32,15,mid0,mid1,tip1,tip0,0xf1ffc3,0x609f80);
    }
}
static void race_islets(float phase,float time) {
    // A different gap, profile and lean on each side of the crossing.
    int first=(int)(phase/36)-2;
    for(int j=first;j<=first+4;j++) {
        float x=j*36+8-phase,z=-25-5*(j&3);
        float r=7.f+2.7f*(j&1);
        if(x< -62 || x>52)continue;
        unsigned key=seed(j+9,41);
        if((j&3)==1) {
            // Low, dark outcrops and a pass through the reefs.
            for(int i=0;i<5;i++)basalt(origin_x+x+i*3.1f-6.f,origin_z+z+6.f-(i&1)*3.f,
                2.4f+(i&1),1.93f,1.24f+(i*5)%3,.5f*i,key>>(i*2),true,1);
            continue;
        }
        for(int k=0;k<8;k++) {
            int l=(k+1)&7;
            Pt a=race_pt(x+dx[k]*r*.61f,.77f,z+dz[k]*3.5f);
            Pt b=race_pt(x+dx[l]*r*.61f,.77f,z+dz[l]*3.5f);
            Pt c=race_pt(x+dx[l]*r,.027f,z+dz[l]*6.8f);
            Pt d=race_pt(x+dx[k]*r,.027f,z+dz[k]*6.8f);
            gradient(a,b,c,d,0xf1ce78,0xfff4cd);
            gradient(c,d,race_pt(x+dx[k]*(r+.5f),.01f,z+dz[k]*7.3f),
                     race_pt(x+dx[l]*(r+.5f),.01f,z+dz[l]*7.3f),0xfdffff,0x79eadc);
            tri(a,b,race_pt(x,1.8f,z),k%2?0x7aad55:0x67a04b);
        }
        if(j&1) {
            // A larger volcanic island above the tree line.
            for(int i=0;i<4;i++)basalt(origin_x+x+3.24f*i-4.61f,origin_z+z-1.8f,
                3.31f,4.12f,4.1f+(i*7)%5,.61f*i,key>>(i*2),false,1);
            race_palm(x+r*.44f,z+3.2f,4.9f,1.05f);
        } else {
            race_palm(x-r*.37f,z,5.8f+(j&2),-1.32f);
            race_palm(x+r*.23f,z+1,7.6f-(j&2),1.5f);
            if(!(j&2))race_palm(x+r*.44f,z-1,4.9f,.64f);
        }
        for(int i=-2;i<=2;i++) {
            float u=x+i*1.7f;
            tex(13,0,0,32,32,race_pt(u-1,2.9f,z+2),race_pt(u+1,2.9f,z+2),
                race_pt(u+1,.68f,z+2),race_pt(u-1,.68f,z+2),0xbeea9c,0x638462);
        }
    }
    // A single sailing dinghy crosses a gap between the headlands.
    if(phase>RACE_UNIT*(WAVE_FINISH-200))return;
    float x=53.f-105.f*unit_cycle((phase+.8f*time-20.f)/105.f);
    float y=.31f+.1f*sinf(time*2.6f);
    gradient(race_pt(x-1.7f,y,-16),race_pt(x+1.5f,y+.03f,-16),
             race_pt(x+1.2f,-.13f,-16),race_pt(x-1,-.13f,-16),
             0xa14c3c,0x57253a);
    energy_strip(race_pt(x,y,-16),race_pt(x,y+3.64f,-16),.055f,.024f,0x73432a,0x50221e);
    tri(race_pt(x+.10f,y+3.5f,-16),race_pt(x+.10f,y+.28f,-16),
        race_pt(x+1.6f,y+.44f,-15.9f),0xffefce);
    tri(race_pt(x-.10f,y+2.76f,-16),race_pt(x-.10f,y+.32f,-16),
        race_pt(x-1.32f,y+.45f,-15.9f),0xff7747);
}
static void race_flag(float x,float z,float y,float h,Color cloth,bool check) {
    energy_strip(race_pt(x,y,z),race_pt(x,y+h+.10f,z),.084f,.063f,0xf7ecc4,0x725448);
    float u=.094f*sinf(clock_s*7+z),v=.1f*sinf(clock_s*7+z-1.3f);
    if(check) {
        for(int i=0;i<5;i++)for(int j=0;j<3;j++) {
            float a=x-.344f*i,b=y+h-.344f*j;
            gradient(race_pt(a,b-u*i,z),race_pt(a-.344f,b-u*(i+1),z+v),
                     race_pt(a-.344f,b-.344f-u*(i+1),z+v),race_pt(a,b-.344f-u*i,z),
                     (i+j)&1?0x112237:0xfff7df,(i+j)&1?0x2d4662:0xffffff);
        }
    } else {
        float top=y+h;
        tri(race_pt(x,top,z),race_pt(x,top-.62f,z),race_pt(x-1.23f,top-.2f+u,z+v),cloth);
    }
}
static void race_course_props(float px,float time) {
    // Lane buoys alternate colours every half page. Pennants stand one
    // full course marker apart. Their spacing is fixed to the wake.
    int first=(int)px>>7;
    for(int i=first-2;i<first+3;i++) {
        if(i<0 || i>=WAVE_PAGES*2)continue;
        float x=(i*128-px)*RACE_UNIT;
        if(x< -13 || x>18)continue;
        Color tint=i&1?0x2893ee:0xff4431;
        for(int j=0;j<2;j++) {
            float z=j?-10.f:-1.84f;
            float y=.07f+.05f*sinf(time*3.4f+i*5+j*4);
            disc(origin_x+x,.035f,origin_z+z,.54f,.42f,0xb7f9ff);
            for(int k=0;k<3;k++) {
                float a=y+.16f*k;
                float r=k==0?.35f:k==1?.295f:.21f;
                energy_strip(race_pt(x,a,z),race_pt(x,a+.16f,z),
                             r,r-.055f,k==1?0xffffff:tint,k==1?0xddecee:shade(tint,145));
            }
            if(j && i%2==0)race_flag(x,z,y+.42f,j?1.93f:1.32f,tint,false);
        }
    }
    float end=(WAVE_FINISH-px)*RACE_UNIT;
    if(end>47)return;
    float x=end+4.44f;
    for(int j=-5;j<5;j++) {
        float z=j*4.f,q=.13f*sinf(time*4+j*2),p=.13f*sinf(time*4+(j+1)*2);
        gradient(race_pt(x+q-.45f,.02f,z),race_pt(x+p-.45f,.02f,z+4),
                 race_pt(x+p,.08f,z+4),race_pt(x+q,.08f,z),0x73d6e2,0xffffff);
        gradient(race_pt(x+q,.08f,z),race_pt(x+p,.08f,z+4),
                 race_pt(x+.56f,.23f,z+4),race_pt(x+.56f,.23f,z),0xd6b77a,0xffd696);
        tex(0,32,0,32,32,race_pt(x+.56f,.23f,z),race_pt(x+.56f,.23f,z+4),
            race_pt(x+7,.34f,z+4),race_pt(x+7,.34f,z),0xffe8cc,0xffffff);
        tex(0,32,0,32,32,race_pt(x+7,.34f,z),race_pt(x+7,.34f,z+4),
            race_pt(x+16,.34f,z+4),race_pt(x+16,.34f,z),0xffffff,0xfff3da);
    }
    floor_rect(origin_x+x+16,.34f,origin_z-20,16,40,0xffdc9e);
    // Keep a clear lane between the near camera and either winner.
    for(int j=0;j<2;j++) {
        float z=j==0?-10.1f:-2.3f;
        float at=x+(j==0?4.82f:.96f);
        race_flag(at,z,.26f,3.2f,0xffffff,true);
        box(origin_x+at-.17f,.18f,origin_z+z-.17f,.34f,.44f,.34f,0x9a4435);
    }
    race_palm(x+6.72f,-11.f,7.2f,-1.6f);
    race_palm(x+8.8f,-9.f,5.7f,.78f);
    race_palm(x+8.8f,1.25f,6.2f,1.2f);
    disc(origin_x+x+8.75f,.36f,origin_z+1.31f,2.25f,1.42f,0xd3ad78);
}

// Projected wakes split at the bow. An airborne rider leaves a contact
// shadow on the travelling swell until the last droplets hit the water.
static void race_wake(const RaceRider *body,float surface,float pace,
                      float jump,float splash,bool jet,bool ice,float time) {
    float x=body->x,z=body->z,h=surface+.045f;
    // Keep the contact shade inside Lapras's silhouette on a steep face.
    float shadow=1.f-ease(surface,.012f,.66f);
    if(shadow>.04f && jump<1.15f)
        disc(origin_x+x,h-.017f,origin_z+z,1.31f*shadow,.83f*shadow,0x23669b);
    float grounded=1-ease(jump,.1f,1.1f);
    float size=.55f+.52f*pace;
    for(int k=-1;k<=1;k+=2) {
        float w=(.86f+.13f*body->swim)*k;
        if(grounded>.01f) {
            for(int j=0;j<3;j++) {
                float f=j*1.08f,edge=w*(.94f+.25f*f),u=time*9+j*3+k;
                float q=(.21f+.10f*sinf(u))*size*grounded;
                float wake=1.2f-.43f*j;
                Pt a=race_pt(x+1.15f-f-.52f*body->swim,h+.036f,z+edge);
                Pt b=race_pt(x-f,h+q*1.7f,z+edge*1.3f);
                Pt c=race_pt(x-.13f-f,h-.03f,z+edge*.91f);
                gradient(a,b,c,race_pt(x+.71f-f,h,z+edge*.8f),0xf5ffff,0x42aadb);
                energy_strip(b,race_pt(x-.68f-f,h,z+edge*1.51f),
                             .13f*wake*grounded,.013f,0xf3ffff,0x8eeeee);
            }
        }
        if(jet) {
            Pt a=race_pt(x-.45f,body->y+1.65f,z+k*.58f);
            Pt b=race_pt(x-4.21f,h+.17f,z+k*1.18f);
            energy_strip(a,b,.135f,.27f,0xf2ffff,0x19bfff);
            for(int j=0;j<3;j++) {
                float u=unit_cycle(time*2.36f+j*.333f);
                energy_core(line_point(a,b,u),.14f+.12f*u,0xf3ffff,0x91e7ff);
            }
        }
        if(ice) {
            for(int j=0;j<5;j++) {
                float u=unit_cycle(time*2.67f+j*.20f);
                float q=x+1.11f-4.3f*u;
                float w2=z+k*(.74f+.95f*u);
                float tip=(.28f+.80f*u)*(1-splash*.44f);
                Pt apex=race_pt(q-.63f*tip,h+tip,w2);
                tri(race_pt(q-.28f,h,w2),race_pt(q+.19f,h,w2),apex,0xaffcff);
                tri(race_pt(q+.19f,h,w2),race_pt(q,h,w2-.24f),apex,0x5087da);
                glint(apex,.17f*u,.24f,0x6defff);
            }
        }
        int drops=splash>0?10:4;
        for(int j=0;j<drops;j++) {
            float u=unit_cycle(time*(1.8f+.1f*(j%3))+j*.318f);
            float side=z+w*(1.14f+u*(1.18f+splash));
            float size2=(.05f+.11f*(1-u))*(grounded*pace+splash+(jet?.5f:0));
            float top=(.65f+.84f*splash+.42f*(j&1))*size;
            if(size2>.02f)energy_core(race_pt(x+.47f-u*2.3f,h+top*4*u*(1-u),side),
                                      size2,0xfaffff,0x90edff);
        }
    }
}
static void race_draw_mount(int side,const RaceRider *r,float time) {
    monster_play(side,MONSTER_IDLE,0);
    if(side==0)monster_swim(side,r->swim);
    monsters_bank_rider(r->bank,r->pitch,r->shell.seat,r->shell.forward);
    monster_draw(side,r->x,r->y,r->z,r->heading,r->shell.height,time);
}
static void race_draw_rider(const RaceRider *r,int role,float time,float pace,bool happy) {
    Pt seat=ride_seat(P(r->x,r->y,r->z),r->shell,r->heading);
    Game actor={.time=time,.challenge=true,.sailing=true,.throw_ball=-1,
        .bank=-5.f*r->bank,.ride=pace,.distance=cam_dist,.dialog=-1,
        .mount={.kind=RIDE_SURF,.species=role?BD_BLASTOISE:BD_LAPRAS_PARTNER,
                .blend=1,.clock=time,.pitch=r->pitch}};
    if(happy)actor_expression(role,FACE_SMILE);
    else if(pace>.55f)actor_expression(role,FACE_FOCUSED);
    actor_draw(&actor,role,seat.x,seat.y,seat.z,r->heading,false,role && cam_dist>9.7f);
}
static void wave_stage(const Game *g,const Adventure *a,surface_t *surface) {
    const Trials *t=&a->trials;
    const WaveRace *r=&t->race;
    float time=g->time;
    bool guide=t->phase==TRIAL_GUIDE;
    bool results=t->phase==TRIAL_RESULTS;
    bool play=t->phase==TRIAL_PLAY;
    float hold=r->landed?(results?WAVE_BEACH:fminf(WAVE_BEACH,t->timer)):0;
    float approach=guide || (results && !r->landed)?1:t->phase==TRIAL_COUNT?ease(t->timer,96,192):0;
    float end=results && r->landed?1:ease(hold,1,64);
    float px=r->distance*.125f,phase=px*RACE_UNIT;
    float pace=play?ease(r->frame,0,22):r->landed?1-end:0;
    float ice=ease(r->boost,0,17)*(1-ease(r->boost,100,112));
    float sea=r->landed?0:trials_wave_height((unsigned)px)*RACE_SWELL;
    float rise=fmaxf(0,r->lift*RACE_SWELL-sea);
    float lead=((float)r->opponent-r->distance)*(.125f*RACE_UNIT);
    // Compress only the on-camera separation. Neither the route, the
    // progress markers nor either rider's pace samples this projection.
    lead=lead*4.3f/(fabsf(lead)+4.3f);
    float wave=wave_sin(3.47f*time);
    float arc=4.f*ease(hold,16,52)*(1-ease(hold,16,52));
    RaceRider p={.z=2.8f,.heading=1.5707963f+.025f*wave,
        .shell=saddle(&(Mount){.kind=RIDE_SURF,.species=BD_LAPRAS_PARTNER})};
    RaceRider b={.x=lead,.z=-6.7f,.heading=1.57f,.swim=1,
        .shell=saddle(&(Mount){.kind=RIDE_SURF,.species=BD_BLASTOISE})};
    p.y=sea+rise-p.shell.draft+.053f*wave;
    b.y=-b.shell.draft+.058f*wave_sin(time*5.1f);
    b.bank=.066f*wave_sin(time*7.95f)*(.32f+.68f*pace);
    b.pitch=-.034f+.039f*wave_sin(time*5.1f)-.055f*ease(r->jet,0,13);
    p.bank=.056f*wave_sin(time*4.72f);
    p.pitch=-.036f*pace+.014f*wave;
    if(r->jump) {
        float u=1-r->jump/(r->stunt?40.f:16.f);
        float plunge=r->trick?1-ease(r->dive,0,12):0;
        p.pitch+=(-.36f+.67f*u+.21f*plunge)*ease(r->jump,0,8);
        p.bank+=.29f*plunge*4*u*(1-u);
        p.heading+=.28f*plunge*4*u*(1-u);
    } else if(play) {
        int h=trials_wave_crest((unsigned)px);
        p.pitch-=.18f*ease(sea,0,.83f)*sinf(.07854f*h);
        if(r->drag>24)p.pitch+=.24f*(r->drag-24)/22.f;
    }
    if(r->landed) {
        RaceRider *winner=r->won?&p:&b;
        float land=ease(hold,32,52);
        winner->x=winner->x*(1-end)+end*6.6f;
        winner->y=winner->y*(1-land)+(r->won?-.157f:.33f)*land+1.73f*arc;
        winner->heading-=.31f*land;
        if(r->won)p.pitch-=.29f*sinf(6.28f*ease(hold,16,52));
        else {
            b.swim=1-ease(hold,19,52);
            b.shell.forward=-.53f+(.53f+b.shell.forward)*b.swim;
            b.shell.seat=2.11f+(b.shell.seat-2.11f)*b.swim;
            b.bank*=b.swim;b.pitch*=b.swim;
        }
    }
    float splash=r->flash?r->flash/18.f:r->drag>24?(r->drag-24)/22.f:0;
    float focus=results && !r->landed?0:end;
    const RaceRider *winner=r->won?&p:&b;
    float track=-.49f-.38f*ease(lead,0,4)+.22f*ease(-lead,0,4);
    float side=(1.24f-2.4f*sinf(track))/cosf(track);
    float turn=track+(.31f-track)*approach+(.095f-track)*end-.055f*ice;
    float chase=ease(lead,0,4)*(1-end);
    float pitch=.305f-.094f*approach-.17f*end-.024f*chase;
    float distance=13.55f-2.44f*approach-4.45f*end+.33f*rise+.39f*ice+1.25f*chase;
    float x=side+(3.46f-side)*approach+focus*(winner->x+2.31f-side);
    float z=.4f+1.42f*approach+focus*(winner->z-.4f);
    float y=1.23f+.26f*approach+.43f*(sea+rise)+1.11f*focus-.165f*chase;
    light_update(g);
    bool day=full_daylight;
    full_daylight=true;
    begin_stage(g,surface,P(x,y,z),turn,pitch,distance,46.f+4.f*ice,true);
    runs=arena_pages=0;
    memset(head,0,sizeof(head));
    race_sea(px,time);
    race_islets(phase,time);
    race_course_props(px,time);
    if(!r->landed || !r->won || hold<43)
        race_wake(&p,sea,pace,rise,splash,false,r->boost>0,time);
    if(!r->landed || r->won || hold<43)
        race_wake(&b,0,pace,0,0,r->jet>0,false,time);
    if(hold>=42) {
        disc(origin_x+winner->x,.372f,origin_z+winner->z,r->won?1.74f:1.07f,.92f,0xc89864);
        if(hold>=52)for(int i=0;i<8;i++) {
            float u=(hold-52)/12;
            energy_core(race_pt(winner->x+dx[i]*(1+u),.38f+2*u*(1-u),
                                winner->z+dz[i]*(1+u)),.1f*(1-u),0xfff9ce,0xe1ab63);
        }
    }
    bool ready=monster_load(2,BD_LAPRAS_PARTNER,false) && monster_load(0,BD_BLASTOISE,false);
    assert(ready);
    begin_models();
    race_draw_mount(0,&b,time*1.18f);
    race_draw_mount(2,&p,time);
    actors_begin();
    int role=actor_trainer(trainer_at(encounter_story(ENCOUNTER_CISSY,false))->class_id);
    race_draw_rider(&b,role,time,pace,r->landed && !r->won && end>.86f);
    race_draw_rider(&p,ACT_ORANGE,time,pace,r->won && end>.86f);
    if(r->boost) {
        float pos[3];
        if(monster_launch_point(2,pos)) {
            light_solid();
            rdpq_mode_alphacompare(0);
            t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
            Pt from=race_pt(pos[0],pos[1],pos[2]);
            Pt to=race_pt(5.72f,sea+.11f,p.z);
            float t=fminf(.43f,(112-r->boost)*.031f)*(1+.84f*unit_cycle(time*1.67f));
            if(r->boost<12)t=1-r->boost*(.2f/12);
            beam(from,to,t,.8f,BD_ICE_BEAM);
            submit();
        }
    }
    finish_display();
    full_daylight=day;
}
#undef RACE_UNIT
#undef RACE_SWELL
