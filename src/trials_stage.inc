// Shooting Gallery. The hit tests use the GBC's 160 x 144 view, centered
// between the two wings of the pier. A perspective plane per prop keeps
// depth and occlusion without shifting a target away from its sight.
static Pt range_at(float x,float y,float d) {
    return screen_at(x,y,d,.4f);
}
static Pt range_target(TrialPoint p,float d) {
    return range_at(32+1.6f*p.x,4+1.6f*p.y,d);
}
static void range_plank(float x,float y,float w,float h,float d,bool vertical,Color tint) {
    tex(8,vertical?49:0,vertical?0:22,vertical?14:46,vertical?32:10,
        range_at(x,y,d),range_at(x+w,y,d),range_at(x+w,y+h,d),range_at(x,y+h,d),
        tint,shade(tint,201));
}

// Poles line up with the eight-pixel side masks in rounds two and three.
// The exposed ends of the open range sit below the plate trajectories.
static void range_pier(bool closed) {
    for(int j=0;j<5;j++) {
        float x=j*74-20;
        range_plank(x,132,74,7,8.43f,false,0xfffec8);
        range_plank(x,139,74,13,8.43f,false,0xffcf9b);
        range_plank(x,152,74,5,8.43f,false,0xab825b);
        if(closed)range_plank(x,-1,74,18,7.4f,false,0xffcac4);
        for(int k=0;k<2;k++)
            energy_core(range_at(x+6+62*k,145,8.29f),.048f,0x704328,0x563725);
    }
    for(int j=0;j<2;j++) {
        float x=j?(closed?275:295):(closed?-1:2);
        if(closed) {
            range_plank(j?298:-1,0,24,161,7.57f,true,0x976277);
            if(!j)x+=23;
            range_plank(x,0,23,130,7.57f,true,0xebae91);
            range_plank(x+2,28,19,87,7.44f,true,0xbb7e76);
            range_plank(x-1,18,25,10,7.42f,false,0x875879);
            energy_core(range_at(x+11,23,7.33f),.065f,0xffefbc,0xbc7b43);
        } else range_plank(x-1,118,25,6,7.4f,false,0xfff6ce);
        range_plank(x,122,23,78,7.53f,true,0xfac19b);
        for(int k=0;k<3;k++) {
            float y=126+4*k;
            range_plank(x-1,y,25,4,7.41f,false,0xffe8bc);
        }
        if(closed)range_plank(j?298:-1,133,24,23,7.41f,false,0xdba584);
    }
}

static void range_ripples(Pt p,float time) {
    disc(p.x,p.y-.006f,p.z,.327f,.21f,0x135a94);
    for(int i=0;i<2;i++) {
        float u=unit_cycle(time*.95f+i*.5f);
        float r=.25f+.31f*u;
        for(int j=0;j<8;j++) {
            int k=(j+1)&7;
            if((j+i)%4==1)continue;
            Pt a=P(p.x+dx[j]*r,p.y+.005f,p.z+dz[j]*r*.75f);
            Pt b=P(p.x+dx[k]*r,p.y+.005f,p.z+dz[k]*r*.75f);
            energy_strip(a,b,.017f*(1-u),.008f,0xcdffff,0x2ccfdb);
        }
    }
}

static void range_scenery(const Trials *t,float time) {
    // Borrow two slots of the existing battle clearing. Field streaming
    // rebuilds these cached palm vertices when we leave the indoor scene.
    clearing_init();
    runs=arena_pages=0;
    memset(head,0,sizeof(head));
    for(int j=0;j<2;j++) {
        StagePalm *p=&land->palm[j];
        float x=origin_x+(j?4.64f:6.57f);
        if(!p->prepared || p->x!=x)
            bake_stage_palm(p,x,origin_z-(j?7.2f:6.3f),j?2.97f:4.32f,j?.61f:-.59f);
        queue_span(7,p->bark,6);
        queue_span(12,p->leaf,16);
    }
    // Wide sea rows taper in the distance. Stagger whitecaps on the
    // smaller swells behind the planks and in Seadra's foreground pool.
    static const int row[]={87,103,124,154,255},depth[]={84,34,18,10,5};
    static const Color water[]={0x73b3df,0x639bc7,0x84ccdf,0x396eb5,0x60b5c8};
    for(int j=0;j<4;j++)for(int i=0;i<4;i++) {
        int u=row[j],v=row[j+1],a=depth[j],b=depth[j+1];
        float x=i*86-12+4*sinf(time*.87f+j*.95f);
        tex(10,0,0,64,32,range_at(x,u,a),range_at(x+86,u,a),
            range_at(x+86,v,b),range_at(x,v,b),water[j],water[j+1]);
    }
    for(int j=0;j<32;j++) {
        float phase=time*2.2f+j*2.39f;
        float x=(j*43)%325+2*sinf(phase),y=99+j*11%32;
        if(j&1)y+=69;
        float d=y>150?5.1f:13.f;
        glint(range_at(x,y,d),d*.012f*fmaxf(0,sinf(phase)),.21f,0xaeffff);
    }
    range_pier(t->round>0);
}

static void range_can(Pt p) {
    // Rolled metal ends around a green-painted tin, with a cream band.
    static const float h[]={.374f,.319f,.214f,-.192f,-.315f,-.365f};
    static const Color band[]={0xfffee8,0x058340,0x14dc53,0xfff89d,0x91d2d4};
    for(int i=0;i<8;i++) {
        int k=(i+1)&7;
        int sun=174+(int)(62*dz[i]-28*dx[i]);
        for(int j=0;j<5;j++) {
            float w=(j==0||j==4)?.303f:.269f;
            Pt a=P(p.x+w*dx[i],p.y+h[j],p.z+w*dz[i]);
            Pt b=P(p.x+w*dx[k],p.y+h[j],p.z+w*dz[k]);
            Pt c=P(b.x,p.y+h[j+1],b.z),d=P(a.x,c.y,a.z);
            gradient(a,b,c,d,shade(band[j],sun),shade(band[j],sun-23));
            if(!j)tri(a,b,P(p.x,p.y+h[0],p.z),0xfaffee);
        }
    }
    glint(P(p.x-.118f,p.y+.055f,p.z+.266f),.084f,.41f,0xd4ffdf);
}
static void range_plate(Pt p,float t) {
    // The inset ceramic face and raised rim wobble together around the
    // flight axis. Use a real bevel so the edge catches the light.
    float tilt=.4f*sinf(t),lean=.25f*cosf(t);
    Pt prev[4];
    static const float radius[]={.345f,.326f,.244f,.188f};
    static const float relief[]={-.049f,.036f,.066f,.024f};
    for(int j=0;j<=12;j++) {
        float x=cosf(.5235988f*j),y=sinf(.5235988f*j);
        Pt ring[4];
        for(int k=0;k<4;k++) {
            float r=radius[k],d=relief[k];
            ring[k]=facing_point(p,x*r-tilt*d,y*r-lean*d,d+(x*tilt+y*lean)*r);
            if(!j || !k)continue;
            Color c=k==1?0x640b21:k==2?0xea1936:0xffffdd;
            quad(prev[k-1],ring[k-1],ring[k],prev[k],shade(c,204+(int)(47*y)));
        }
        if(j)tri(prev[3],ring[3],p,shade(0xff2824,222+(int)(28*y)));
        memcpy(prev,ring,sizeof(prev));
    }
}

#include "wave_stage.inc"

static void trials_stage(const Game *g,const Adventure *a,surface_t *surface) {
    const Trials *t=&a->trials;
    if(t->racing){wave_stage(g,a,surface);return;}
    float time=a->seconds;
    light_update(g);
    bool daytime=full_daylight;
    full_daylight=true;
    begin_stage(g,surface,P(0,1.6f,0),0,.13f,9,43.60282f,true);
    range_scenery(t,time);
    bool play=t->phase==TRIAL_PLAY || t->phase==TRIAL_DRAIN || t->phase==TRIAL_PAUSE;
    if(!t->active && a->mode==PLAY_PRACTICE) {
        range_can(range_at(160+49*sinf(time*.76f),112,9.18f));
        range_plate(range_at(105+58*sinf(time*1.4f),76+14*cosf(time*1.64f),8.12f),4*time);
        range_plate(range_at(230+55*cosf(time*1.17f),92+18*sinf(time*.75f),8.66f),5*time);
    } else if(play) {
        if(t->target[0].y)range_can(range_target(t->target[0],9.18f));
        for(int j=1;j<3;j++)if(t->target[j].y)
            range_plate(range_target(t->target[j],j==1?8.12f:8.66f),7*time+j);
    }
    // Only the perfect-score flourish changes the displayed model.
    // This Seadra is Senta's loaner and never enters the party or Dex.
    int evolve=t->phase==TRIAL_RESULTS && t->hits==TRIAL_PERFECT?t->timer-TRIAL_FLASH:-1;
    bool king=evolve>=31;
    int side=king?1:0;
    bool loaded=monster_load(side,king?BD_KINGDRA:BD_SEADRA,false);
    assert(loaded);
    float height=king?1.37f:1.29f;
    float kick=play && t->cooldown?.05f*sinf(t->cooldown*.2244f):0;
    float glow=evolve<0?0:ease(evolve,0,31)*(1-ease(evolve,31,TRIAL_EVOLVE));
    Pt p=range_at(61,228,4);
    float yaw=2.14f+(80-t->aim.x)*.0042f;
    if(evolve>=0)yaw=2.4f-1.92f*ease(evolve,31,TRIAL_EVOLVE);
    range_ripples(p,time);
    glint(P(p.x,p.y+.48f,p.z-.14f),1.01f*glow,.36f,0xbcfcff);
    begin_models();
    monster_play(side,MONSTER_IDLE,0);
    monster_draw(side,p.x-origin_x-kick,p.y+.013f*sinf(3.3f*time),p.z-origin_z+kick,
        yaw,height*(1-.69f*glow),time);
    if((play && t->cooldown>=4) || glow>.01f) {
        light_solid();
        rdpq_mode_alphacompare(0);
        t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
        if(play) {
            float pos[3];
            Pt mouth=monster_launch_point(side,pos)?
                P(origin_x+pos[0],pos[1],origin_z+pos[2]):range_at(95,173,4);
            Pt hit=range_target(t->shot,7.9f);
            float u=(15-t->cooldown)/11.f;
            water_stream(mouth,hit,u,.69f,BD_WATER_GUN);
            if(t->hit && u>.22f)glint(hit,.53f*(1-u),.29f,t->hit==1?0x67ff8e:0xff6d46);
        } else energy_core(P(p.x,p.y+.52f,p.z+.17f),.50f*glow,0xffffff,0x9bedff);
        submit();
    }
    finish_display();
    full_daylight=daytime;
}
