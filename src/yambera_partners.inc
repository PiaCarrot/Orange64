// The visitor has the same saddle, grip and surf motion as the main field.
// Only the temporary ride pose sees a mounted Game. The title and the
// adventure keep their own position, party, inventory and movement flags.
static float yam_ride_mix(const Yambera *y) {
    float t=y->trip==YAM_BOARD?y->step:y->trip==YAM_DOCK?1-y->step:1;
    return t*t*(3-2*t);
}

// The logical rider stays in her navigation cell. Keep the shell and
// the projecting neck inside the water even in the last wet half-cell.
// Resolve against the nearest point of each local dry square so this
// works on the corners of the island and along the bridge rails too.
static Pt yam_water_point(const Yambera *y) {
    float x=y->trip==YAM_BOARD?y->x1:y->trip==YAM_DOCK?y->x0:y->x;
    float z=y->trip==YAM_BOARD?y->z1:y->trip==YAM_DOCK?y->z0:y->z;
    int i=(int)(x*.5f),j=(int)(z*.5f);
    float sx=sinf(y->facing),sz=cosf(y->facing);
    for(int r=j-2;r<=j+2;r++)for(int c=i-2;c<=i+2;c++) {
        if(yam_tile(0,c,r)=='~')continue;
        float u=x-fminf(2*c+2,fmaxf(2*c,x)),v=z-fminf(2*r+2,fmaxf(2*r,z));
        float sq=u*u+v*v;
        if(sq<.001f || sq>6.25f)continue;
        float d=sqrtf(sq);
        float facing=-(sx*u+sz*v)/d;
        float space=1.29f+fmaxf(facing*1.16f,-facing*.51f);
        if(d>=space)continue;
        float move=(space-d)/d;
        x+=u*move;z+=v*move;
    }
    return P(x,.17f,z);
}

static void yam_wake(const Yambera *y,const Game *g,Pt p) {
    float mix=yam_ride_mix(y);
    float speed=fminf(1,g->speed/7.5f);
    float sx=sinf(y->facing),sz=cosf(y->facing);
    static const float wave[16]={
        0,.382683f,.707107f,.923880f,1,.923880f,.707107f,.382683f,
        0,-.382683f,-.707107f,-.923880f,-1,-.923880f,-.707107f,-.382683f
    };
    for(int k=0;k<2;k++) {
        float r=.98f+(.1f+.45f*k)*mix+.09f*wave_sin(4*clock_s+k);
        float w=(k?.058f:.127f)*mix;
        float length=1.26f+speed*1.2f;
        Pt old={0},edge={0};
        for(int j=0;j<=16;j++) {
            float u=wave[(j+4)&15],v=wave[j&15];
            float z=v>0?v*1.37f:v*length;
            Pt t=P(p.x+r*(u*sz+z*sx),.211f,p.z+r*(z*sz-u*sx));
            Pt b=P(t.x-w*(u*sz+z*sx),.212f,t.z-w*(z*sz-u*sx));
            if(j && !((j+k)%5==0 && k))
                quad(old,t,b,edge,k?0x90e4db:0xdbfeff);
            old=t;edge=b;
        }
    }
    if(speed<.1f && mix>.96f)return;
    for(int i=0;i<12;i++) {
        float t=clock_s*2.61f+i*.31f;
        t-=floorf(t);
        float u=(i&1?1:-1)*(.81f+t*.82f),v=.52f-t*1.54f;
        float h=.19f+(1.25f+2.6f*(1-mix))*t*(1-t);
        gem(p.x+u*sz+v*sx,h,p.z+v*sz-u*sx,.06f,.12f,.07f,0xbfeffa);
    }
}
static Pt yam_lapras(const Game *g,const Yambera *y,Pt feet) {
    float k=yam_ride_mix(y);
    Game *r=&yam_geo->rider;
    *r=*g;
    r->mount=(Mount){.kind=RIDE_SURF,.species=BD_LAPRAS_PARTNER,.rig=MOUNT_BACK,
                     .blend=k,.clock=clock_s,.heading=y->facing};
    r->sailing=true;r->bank=0;r->ride=fminf(1,r->speed/7.5f);
    Saddle s=saddle(&r->mount);
    feet.y+=.06f*wave_sin(2.13f*clock_s)-s.draft-(1-k)*(s.height-s.draft);
    Pt seat=ride_seat(feet,s,y->facing);
    if(y->trip) {
        float x=y->trip==YAM_BOARD?y->x0:y->x1,z=y->trip==YAM_BOARD?y->z0:y->z1;
        float base=yam_height(x,z);
        // Arc over the neck on the way out. On the way in Lapras is
        // facing away, so Orange can settle onto the shell sooner.
        seat.y=base+(seat.y-base)*k+(y->trip==YAM_BOARD?5.42f:8.37f)*k*(1-k);
        seat.x=x+(seat.x-x)*k;
        seat.z=z+(seat.z-z)*k;
    }
    monsters_bank_rider(0,0,s.seat,s.forward);
    monster_draw(2,feet.x-origin_x,feet.y,feet.z-origin_z,y->facing,s.height,clock_s);
    return seat;
}

static float yam_cut_power(const Yambera *y) {
    return ease(y->step,0,.19f)*(1-ease(y->step,.78f,.98f));
}
static Pt yam_cut_pose(const Yambera *y,Pt *hero) {
    // Both gates open along Z. Align Scyther with the narrow slot,
    // step Orange off the blade line, and move their shadows with them.
    float k=yam_cut_power(y),side=y->z0>y->z1?1:-1;
    float thrust=ease(y->step,.33f,.54f)*(1-ease(y->step,.56f,.77f));
    float gap=2.25f-.76f*thrust;
    hero->x+=(y->x1+side*.54f-hero->x)*k;
    hero->z+=(y->z1+side*3.75f-hero->z)*k;
    hero->y=yam_height(hero->x,hero->z);
    float x=y->x1-.08f*side,z=y->z1+side*gap;
    return P(x,yam_height(x,z)+.075f*thrust,z);
}
static void yam_scyther(const Yambera *y,Pt place) {
    float k=yam_cut_power(y);
    if(k<.03f)return;
    float age=y->step*1.47f;
    if(!yam_geo->striking && age>.35f) {
        monster_play(2,MONSTER_ATTACK,0);
        yam_geo->striking=true;
    }
    float heading=y->z0>y->z1?3.14159f:0;
    monster_draw(2,place.x-origin_x,place.y,place.z-origin_z,heading-.19f,1.67f*k,fmaxf(0,age-.35f));
}

// Keep the rope on Orange's actual animated hand. Machoke takes a step
// ahead on the ascent, then turns to belay her from the shoulder.
static Pt yam_climb_pose(const Game *g,const Yambera *y,HelperPose *p,Pt *hero) {
    Game *r=&yam_geo->rider;
    *r=*g;
    bool down=y->z1>11;
    float t=y->step,age=t*ASSIST_ASCENT;
    p->age=age;
    p->k=ease(t,0,.27f)*(1-ease(t,.75f,1));
    p->scale=ease(t,.015f,.17f)*(1-ease(t,.83f,1));
    float stride=sinf(14.28f*age)*p->k;
    float turn=down?1:ease(t,.54f,.86f);
    p->dir=3.5f+1.84f*turn+.15f*stride;
    p->x=66.16f+.071f*stride;
    p->z=fmaxf(8.96f,y->z-1.09f*p->k+.109f*stride);
    float incline=yam_height(p->x,p->z-.26f)-yam_height(p->x,p->z+.26f);
    p->lean=(1.57f*turn-1)*fminf(.74f,fmaxf(0,incline*.76f))+.09f*stride;
    p->y=yam_height(p->x,p->z)+.03f+.11f*fabsf(stride)+.14f*fabsf(p->lean);
    p->size=1.79f;
    p->hero_x=hero->x-=.23f*p->k;
    p->ty=hero->y=yam_height(hero->x,hero->z);
    r->x=hero->x;r->z=hero->z;r->sailing=false;
    r->climb=1-t;r->assist.kind=ASSIST_CLIMB;
    r->phase=(down?-12.56637f:12.56637f)*ease(t,.16f,.95f);
    r->facing=3.14159265f;
    return P(p->x,p->y,p->z);
}
static void yam_machoke(const HelperPose *p) {
    if(p->scale<.028f)return;
    if(!yam_geo->striking) {
        monster_play(2,MONSTER_RETURN,0);
        yam_geo->striking=true;
    }
    monsters_bank_rider(0,p->lean,0,0);
    monster_draw(2,p->x-origin_x,p->y,p->z-origin_z,p->dir,
                 p->size*p->scale,fmodf(p->age,.417f));
}
