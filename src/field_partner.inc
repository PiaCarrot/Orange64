// A field partner shares the party and battle model bank. The camera,
// shadow, chips and attack all follow the same live object coordinates.
typedef struct {
    bool active;
    int side;
    float played;
    float age,hit,k,size,scale,reach,step,stamp_x,stamp_z;
    float x,y,z,dir,lean,hero_x,hero_z;
    float tx,ty,tz;
} HelperPose;
static HelperPose helper;

static void assist_prepare(const Game *g) {
    HelperPose *p=&helper;
    const FieldAssist *a=&g->assist;
    if(!p->active)p->played=-1;
    p->active=false;
    if(!a->user.species || a->area!=g->area || g->flight.active || g->dratini || g->map)return;
    bool climb=a->kind==ASSIST_CLIMB,push=a->kind==ASSIST_PUSH;
    float t=g->time-a->start,h=g->time-a->contact;
    float end=climb?.01f:push?1.54f:.68f;
    if(t<0 || h>=end || (climb?!g->climb:a->object>=spot_count))return;
    // Slot two normally belongs to a ride. Retain the mount at a water's edge.
    p->side=g->mount.kind==RIDE_SURF?3:2;
    p->age=t;p->hit=h;
    p->hero_x=g->x;p->hero_z=g->z;
    p->k=ease(t,0,push?.49f:.55f)*(1-ease(h,end-.47f,end));
    p->scale=ease(t,.03f,push?.25f:.30f)*(1-ease(h,end-.29f,end-.04f));
    DuelSize body=duel_size(a->user.species);
    p->size=fminf(climb?1.88f:2.09f,fmaxf(1.07f,body.height*.96f));
    p->reach=fminf(.99f,fmaxf(.32f,p->size*body.reach));
    p->lean=p->step=0;
    if(climb) {
        const ClimbFace *wall=climb_at(g);
        if(!wall || wall->area!=g->area)return;
        // Climb ahead to the next hold. On the return the lead stays uphill
        // under tension until Orange has her feet back on level ground.
        bool down=a->z0<wall->z;
        float pull=ease(t,.11f,.54f);
        float stride=sinf(14.28f*t)*ease(t,.18f,.48f)*(1-ease(t,1.17f,1.57f));
        p->z=fmaxf(wall->z-(g->area==FUKUHARA?4.41f:2.41f),g->z-1.37f*pull+.12f*stride);
        p->x=wall->x+1.23f+.068f*stride;
        p->hero_x-=.25f*p->k;
        float turn=down?1:ease(t,1.02f,1.48f);
        p->dir=3.53f+1.85f*turn+.15f*stride;
        float incline=field_height(p->x,p->z-.26f)-field_height(p->x,p->z+.26f);
        p->lean=(1.57f*turn-1)*fminf(.67f,fmaxf(0,incline*.72f))+.09f*stride;
        p->y=field_height(p->x,p->z)+.032f+.123f*fabsf(stride)+.15f*fabsf(p->lean);
        p->tx=g->x;p->tz=g->z;p->ty=field_height(p->hero_x,g->z);
    } else {
        int i=a->object;
        if(spots[i].type!=(push?BOULDER:a->kind==ASSIST_CUT?TREE:SMASH))return;
        p->tx=field_rock_x(g,i);p->tz=field_rock_z(g,i);
        p->ty=field_height(p->tx,p->tz);
        p->dir=a->bearing;
        float u=sinf(p->dir),v=cosf(p->dir);
        float wind=ease(h,-.47f,-.23f)*(1-ease(h,-.23f,-.05f));
        float drive=ease(h,-.22f,.018f)*(1-ease(h,.065f,.41f));
        float gap=p->reach+1.04f;
        float gap_hero=gap+1.06f+.27f*p->size;
        // Long quadruped rigs carry their tails well past the hind
        // feet. Make room behind them before bringing them on screen.
        float length=push?ease(p->reach,.66f,.86f):0;
        if(length>0) {
            gap_hero+=1.22f*length;
            p->scale*=ease(t,.06f,.26f);
        }
        // Leave the logical controller and puzzle position untouched.
        // Step back to make space and face the same object during the hit.
        if(!g->sailing && g->mount.kind!=RIDE_BOARD) {
            float away=fminf(3.84f,fmaxf(0,gap_hero-((p->tx-g->x)*u+(p->tz-g->z)*v)));
            float step=ease(t,.01f,.28f)*(1-ease(h,end-.32f,end));
            float across=sinf(a->yaw-p->dir)<0?-.52f:.52f;
            p->hero_x-=(away*u-length*across*v)*step;
            p->hero_z-=(away*v+length*across*u)*step;
            if(away>.03f && step>0 && step<1)p->step=step-1;
            if(push && h>0 && h<.34f)p->step=-ease(h,0,.34f);
        }
        if(push) {
            gap+=.20f*(1-ease(t,.27f,.47f))+.15f*drive;
            p->lean=-.11f*wind+.10f*drive;
        } else {
            gap+=.25f*wind-.72f*drive;
            p->lean=-.15f*wind+.07f*drive;
        }
        p->x=p->tx-u*gap;p->z=p->tz-v*gap;
        p->y=field_height(p->x,p->z)+.028f+(push?0:.22f*drive);
    }
    // The attack clip carries the body forward over its planted foot.
    float shift=climb?0:(push?.52f:.22f)*ease(h,-.16f,.07f)*(1-ease(h,.13f,.42f));
    p->stamp_x=p->x+shift*sinf(p->dir);p->stamp_z=p->z+shift*cosf(p->dir);
    p->active=true;
}

// Sample both sides of the attack axis before choosing a shot. The
// nearest wall at the edge of Altering Cave can conceal the target
// even when Orange herself is perfectly visible.
static float assist_obstruction(float x,float z,float bearing) {
    float u=sinf(bearing),v=cosf(bearing);
    for(float d=.85f;d<5.66f;d+=.56f) {
        int px=x+d*u,pz=z+d*v;
        if(cliff(px,pz))return 6-d;
    }
    return 0;
}

static float assist_camera(const Game *g,float yaw,float pitch,float target) {
    const FieldAssist *a=&g->assist;
    const HelperPose *p=&helper;
    bool climb=a->kind==ASSIST_CLIMB,push=a->kind==ASSIST_PUSH;
    // Aim across the line of action from the nearer side, never through
    // the slope. Keep some elevation in the narrow crystal galleries.
    float side=sinf(a->yaw-a->bearing)<0?-1:1;
    float bearing=a->bearing+side*(push?1.84f:2.f);
    bool overhead=climb && cosf(a->yaw)<.23f;
    if(overhead) {
        // From the uphill side a low orbit goes through solid rock.
        // Track over the lip in the original view instead.
        bearing=a->yaw;
    } else if(climb) {
        float rise=ease(climb_at(g)->z-g->z,-1.2f,1.6f);
        bearing=g->area==MANDARIN?.69f:.34f+.58f*rise;
    } else if(!push) {
        float far=a->bearing-side*2.f;
        float near_cost=assist_obstruction(p->tx,p->tz,bearing);
        if(near_cost>0 && near_cost>assist_obstruction(p->tx,p->tz,far)+.45f)
            bearing=far;
    }
    float k=p->k;
    float turn=atan2f(sinf(bearing-yaw),cosf(bearing-yaw));
    yaw+=k*fminf(1.48f,fmaxf(-1.48f,turn));
    if(overhead) {
        float tuck=ease(p->age,0,.24f)*(1-ease(p->hit,-.24f,0));
        pitch+=tuck*(fmaxf(1.18f,pitch)-pitch);
    } else pitch+=k*((climb?.34f:push?.73f:cavern_district(field_district)?.65f:.34f)-pitch);
    cs=cosf(yaw);sn=sinf(yaw);ct=cosf(pitch);st=sinf(pitch);
    float r=climb?.52f:push?1.12f:.65f;
    float x=p->tx+r*(p->x-p->tx),z=p->tz+r*(p->z-p->tz);
    focus_x+=k*(x-focus_x);focus_z+=k*(z-focus_z);
    float y=climb?.5f*(p->ty+p->y)+.94f:p->ty+(a->kind==ASSIST_CUT?1.12f:.83f);
    float range=(climb?5.66f:push?5.78f:5.07f)+.52f*p->size;
    if(!climb && p->hit>=0 && p->hit<.21f) {
        float pulse=sinf(57*p->hit)*(1-ease(p->hit,0,.21f));
        y+=(push?.043f:.078f)*pulse;
        range-=.13f*pulse;
    }
    cam_dist+=k*(range-cam_dist);
    return target+k*(y-target);
}

static void silk(Pt a,Pt b,float thickness,Color ink);

static void assist_rope(const Game *g,const HelperPose *p) {
    if(p->scale<.28f)return;
    float hand[3];
    actor_rod_grip(g,ACT_ORANGE,g->facing,p->hero_x-origin_x,p->ty+.021f,g->z-origin_z,hand);
    Pt a=P(origin_x+hand[0],hand[1],origin_z+hand[2]);
    Pt b=P(p->x,p->y+.57f*p->size*p->scale,p->z);
    float slack=.08f+.14f*(1-p->k)+.036f*cosf(14.28f*p->age);
    Pt prev=a;
    for(int i=1;i<=6;i++) {
        float f=i/6.f;
        Pt knot=P(a.x+f*(b.x-a.x),a.y+f*(b.y-a.y)-4*f*(1-f)*slack,a.z+f*(b.z-a.z));
        silk(prev,knot,.034f*p->scale,(i&1)?0xe16d28:0xffdb6a);
        prev=knot;
    }
}

static void assist_effects(const Game *g) {
    const FieldAssist *a=&g->assist;
    const HelperPose *p=&helper;
    bool climb=a->kind==ASSIST_CLIMB,push=a->kind==ASSIST_PUSH;
    float r=(.18f+.21f*p->size)*p->scale;
    if(r>.01f) {
        char land=ground_at(p->stamp_x,p->stamp_z);
        Color ink=cavern_district(field_district)?0x393355:climb?0x876640:
            (land=='=' || land==':')?0xc6a16d:land=='.'?0x877c4c:0x517f43;
        float y=field_height(p->stamp_x,p->stamp_z);
        // Conform the contact shadow to the climb face.
        if(count>BATCH-9)submit();
        int k=count;
        vertex(P(p->stamp_x,y+.032f,p->stamp_z),ink);
        for(int i=0;i<8;i++) {
            float x=p->stamp_x+r*dx[i],z=p->stamp_z+r*.81f*dz[i];
            vertex(P(x,field_height(x,z)+.037f,z),ink);
            face(k,k+1+i,k+1+((i+1)&7));
        }
    }
    // A short expanding ring of sparkles, with a contracting return.
    if(p->scale>0 && p->scale<1) {
        float s=4*p->scale*(1-p->scale);
        for(int i=0;i<6;i++) {
            float t=i*1.04719755f+.91f*p->scale;
            float x=p->x+cosf(t)*.65f*s,z=p->z+sinf(t)*.65f*s;
            float y=p->y+.32f+.51f*p->scale+(i%3)*.25f;
            gem(x,y,z,.067f*s,.145f*s,.067f*s,i&1?0xffffdd:0xa3f9ff);
        }
    }
    if(climb) {
        assist_rope(g,p);
        // Loose chips trail each footfall down the face.
        if(p->age>.27f && p->age<1.42f)for(int i=0;i<4;i++) {
            float t=fmodf(2.28f*p->age+i*.25f,1.f);
            float x=p->x+(i&1?-.37f:.23f),z=p->z+.26f+t*.92f;
            float y=field_height(x,z)+.10f+t*(1-t)*.81f;
            float w=.082f*(1-t);
            gem(x,y,z,w,w*1.5f,w,i&1?0xcd995e:0x84563c);
        }
        return;
    }
    float h=p->hit;
    if(h<0 || h>.60f)return;
    if(a->kind==ASSIST_CUT) {
        // The sapling already scatters its own leaves on the cut frame.
        if(h>.18f)return;
        float arc=1-ease(h,.025f,.18f);
        Pt last=P(p->tx-.8f*cs,p->ty+1.53f,p->tz+.8f*sn);
        for(int i=1;i<=9;i++) {
            float t=i/9.f,w=.094f*arc*t*(1-t)*4;
            float u=t*1.60f-.8f,v=t*(1-t)*1.87f;
            Pt b=P(p->tx+cs*u+sn*v,p->ty+1.53f-1.17f*t,p->tz-sn*u+cs*v);
            silk(last,b,w,0xfffbc6);last=b;
        }
        return;
    }
    if(h<.16f) {
        // The point of contact is on the near face, not inside the rock.
        float f=h/.16f,x=p->tx-.69f*sinf(a->bearing),z=p->tz-.69f*cosf(a->bearing);
        float y=p->ty+(push?.95f:.62f);
        float radius=(.30f+.56f*f)*(push?.77f:1);
        for(int i=0;i<7;i++) {
            float angle=i*.8976f+.31f;
            float u=cosf(angle)*radius,v=sinf(angle)*radius;
            float k=.35f+.61f*f;
            Pt edge=P(x+cs*u,y+v,z-sn*u);
            Pt base=P(x+cs*u*k,y+v*k,z-sn*u*k);
            silk(base,edge,.057f*(1-f),i&1?0xffc343:0xfff5cf);
        }
    }
    for(int i=0;i<10;i++) {
        float t=h-.045f*(i%4);
        if(t<0 || t>.415f)continue;
        float angle=2.40f*i,span=.73f+t*(1.32f+.57f*(i%3));
        float x=p->tx+span*cosf(angle),z=p->tz+span*sinf(angle);
        float arc=1-ease(t,.18f,.415f);
        float y=p->ty+(push?.08f:.46f)*arc+((push?.28f:.84f)+.082f*(i%3))*t*(.415f-t)*20;
        float w=arc*(push?.085f:.13f);
        gem(x,y,z,w,w*1.38f,w,i%3==0?0xe5cb90:i%3==1?0xaa856d:0x856454);
    }
}

static void assist_draw(const Game *g) {
    const HelperPose *p=&helper;
    if(p->scale<.035f)return;
    bool climb=g->assist.kind==ASSIST_CLIMB;
    // Trigger the source clip once per strike. Rigs without a stride
    // retain their idle animation and still follow the paw placements.
    float seconds=climb?fmodf(p->age,.417f):p->hit+.41f;
    if(climb || seconds>=0) {
        if(p->played!=g->assist.contact) {
            monster_play(p->side,climb?MONSTER_RETURN:MONSTER_ATTACK,0);
            helper.played=g->assist.contact;
        }
    } else seconds=p->age;
    if(p->side==2 && g->assist.user.species!=BD_GHOLDENGO)monsters_bank_rider(0,p->lean,0,0);
    monster_draw(p->side,p->x-origin_x,p->y,p->z-origin_z,p->dir,p->size*p->scale,seconds);
}
