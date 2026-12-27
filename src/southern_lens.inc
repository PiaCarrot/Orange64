// Focus lies below the actor's eyes so the dialogue panel leaves the
// speaker clear. World coordinates are derived from the source events.
// A short acceleration, an even stride down the sand, and a soft stop.
// A full smoothstep here makes the middle of the walk much too fast.
static float prima_walk(const Game *g) {
    bool away=g->direction==CUT_GOODBYE;
    float t=g->shot_time-(away?PRIMA_TURN:0);
    const float ramp=.28f;
    float left=PRIMA_WALK-t;
    float u=t<=0?0:left<=0?1:
            t<ramp?t*t/(2*ramp*(PRIMA_WALK-ramp)):
            left<ramp?1-left*left/(2*ramp*(PRIMA_WALK-ramp)):
            (t-.5f*ramp)/(PRIMA_WALK-ramp);
    return away?1-u:u;
}

// Follow the moving speaker, not the tile they occupied before the scene.
// On Navel the entry shaft is two cells wide. Look along its length so
// the cliff on either side never passes between the two people.
static bool island_pair_shot(const Game *g,ShoreShot *q) {
    float dx=g->guest_x-g->x,dz=g->guest_z-g->z;
    float span=sqrtf(dx*dx+dz*dz);
    float x=g->x+.5f*dx,z=g->z+.5f*dz;
    float y=.5f*(field_height(g->x,g->z)+field_height(g->guest_x,g->guest_z));
    float travel=ease(g->shot_time,.05f,1.4f);
    switch(g->area) {
    case NAVEL_2F: {
        float side=g->guest_x<shore_x(NAVEL_2F,25)?1:-1;
        *q=(ShoreShot){x,y+.94f,z,.42f*side,.55f,5.84f+.87f*fmaxf(0,span-2)};
        break;
    }
    case FUKUHARA_1F:
        // The source puts both trainers against the south wall. Shoot
        // from the open row to their north, with the ladder behind them.
        *q=(ShoreShot){x,y+.94f,z,2.93f+.22f*travel,.80f,5.16f+.81f*fmaxf(0,span-2)};
        break;
    case NAVEL:
        if(span>8.f && g->subject==3) {
            // Danny is calling down from the summit.
            *q=(ShoreShot){g->guest_x,field_height(g->guest_x,g->guest_z)+1.19f,g->guest_z,
                           -.28f+.34f*travel,.14f,7.11f-.8f*travel};
        } else {
            float pan=g->summit_pan;
            *q=(ShoreShot){x+1.46f*pan,y+1.05f+.32f*pan,z,
                           -.72f-.28f*pan,.24f,5.73f+.69f*fmaxf(0,span-2)+1.48f*pan};
        }
        break;
    default:return false;
    }
    return true;
}

static bool east_shot(const Game *g,ShoreShot *q) {
    if(g->direction==CUT_EAST && g->subject)return island_pair_shot(g,q);
    float t=g->shot_time;
    switch(g->area) {
    case SUNBURST: {
        if(g->direction==CUT_OUTCROP) {
            *q=(ShoreShot){83.18f,ground_y(82,190)+1.32f,189.92f,
                           1.18f-.21f*ease(t,0,2.6f),.324f,6.05f};
            return true;
        }
        float leave=g->direction==CUT_BRIDGE_LEAVE?ease(t,.15f,1.46f):0;
        float turn=g->direction==CUT_BRIDGE?0:1;
        float x=shore_x(SUNBURST,14)+leave*5.25f;
        float z=shore_z(SUNBURST,40)+.38f;
        *q=(ShoreShot){x,field_height(x,z)+.88f,z,.19f-.5f*leave,.283f,8+1.4f*turn+leave*3};
        return true;
    }
    case CRYSTAL_1F: {
        float x=shore_x(CRYSTAL_1F,23)+.5f;
        float z=shore_z(CRYSTAL_1F,19)+.5f;
        if(!g->subject)z-=4.3f*ease(t,.08f,1);
        *q=(ShoreShot){x,field_height(x,z)+.83f,z,1.33f+.48f*ease(t,0,4),.35f,8.53f};
        return true;
    }
    case CRYSTAL_B1F: {
        if(g->direction==CUT_ONIX) {
            // Keep both heads clear of the dialogue even if approached
            // from behind the falls. Orbit from the open side of the lake.
            float ax=g->talk_x,az=g->talk_z;
            float yaw=atan2f(az,-ax);
            if(cosf(yaw)<0)yaw+=3.14159265f;
            float arc=ease(t,.08f,1.82f);
            *q=(ShoreShot){g->x+ax,1.34f,g->z+az,
                yaw+.19f*(1-arc),.276f-.065f*arc,10.06f-.68f*arc};
            return true;
        }
        float x=shore_x(CRYSTAL_B1F,18)+.5f,z=shore_z(CRYSTAL_B1F,22)+.5f;
        float reveal=g->direction==CUT_LAKE?ease(t,.12f,1.47f):
                     g->direction==CUT_CRYSTAL?1:
                     g->direction==CUT_TREMOR?ease(t,.39f,1.24f):
                     g->direction==CUT_HOMECOMING && !g->subject?1-ease(t,.15f,1.21f):0;
        float rise=g->direction==CUT_CRYSTAL?ease(t,.22f,1.53f):
                   g->direction==CUT_HOMECOMING && !g->subject?reveal:0;
        float tremor=g->direction==CUT_TREMOR?.146f*wave_sin(59*t):0;
        // The landing is four units wide with a solid wall just south of
        // the bend. Keep the lens inside the bend, west of Orange's
        // shoulder, then crane up as the pair walk past her.
        float y=field_height(x,z);
        if(g->direction==CUT_GOODBYE || (g->direction==CUT_HOMECOMING && g->subject)) {
            // Approaching Mateo from the other side calls for the
            // opposite shoulder. The eastern wall is a little closer.
            float dx=g->x-x-1;
            float side=fmaxf(-1,fminf(1,dx*1.28f));
            // Aim between the speakers if Orange is in the middle.
            if(fabsf(dx)<.75f)side=-side;
            if(g->z<z-.34f) {
                // From the lake, take the reverse angle across the water.
                *q=(ShoreShot){x+1+.29f*side,y+.86f,z-.48f,
                    3.14159f+.66f*side,.48f,4.88f};
            } else {
                float bye=g->direction==CUT_GOODBYE?ease(t,.04f,1.08f):0;
                *q=(ShoreShot){x+1+.29f*side-.64f*bye,y+.86f-.20f*bye,z+.77f+.84f*bye,
                    fminf(.37f,-.46f*side)+.68f*bye,.37f+.46f*bye,4.66f+.69f*bye};
            }
        } else {
            // Pass above their heads on the way to the lake. The far
            // endpoint stays on the water side of the crystal outcrops.
            *q=(ShoreShot){x+1-reveal,y+.97f+reveal*.40f+tremor+.58f*rise,
                z+.63f-12.24f*reveal,-.23f+.042f*wave_sin(1.34f*t),
                .56f-.36f*reveal-.08f*rise+.52f*reveal*(1-reveal),
                5.91f+3.69f*reveal-1.52f*rise};
        }
        return true;
    }
    case ROUTE55: {
        float step=prima_walk(g);
        float x=g->guest_x,z=g->guest_z+(g->z+2.23f-g->guest_z)*step;
        *q=(ShoreShot){x,field_height(x,z)+.98f,z-step*.86f,1.73f-.64f*step,
                       .35f-.15f*step,9.48f-3.27f*step};
        return true;
    }
    case PINKAN: {
        float detour=reserve_detour(g->z);
        float w=g->direction==CUT_CALLOUT?1:g->direction==CUT_RESUME?
                ease(t,.04f,.75f+detour):1-ease(t,.1f,.78f+detour);
        float look=g->direction==CUT_RESERVE?ease(t,.85f+detour,5.25f+detour):0;
        *q=(ShoreShot){g->x-1.04f-.89f*w-.13f*look,field_height(g->x,g->z)+.97f,
                      g->z-1.41f*detour*w,-.32f+.46f*w+.44f*look,.205f+.06f*w,
                      5.86f+2.09f*w-.35f*look};
        return true;
    }
    default:return false;
    }
}

static void east_pose(const Game *g,const ShoreEvent *e,ShorePose *p) {
    if(e->area!=g->area)return;
    float t=g->shot_time;
    int id=e->index;
    if(g->area==SUNBURST && (id==11 || id==12)) {
        if(g->direction==CUT_BRIDGE)return;
        float a=id==11?0:1.15f;
        float f=ease(t-a,0,id==11?1.12f:.85f);
        if(id==12 && g->subject==11)f=0;
        float move=g->direction==CUT_BRIDGE_LEAVE?ease(t-(id==11?0:.18f),.04f,1.52f):0;
        if(g->direction==CUT_BRIDGE_LEAVE)f=1;
        p->x=shore_x(SUNBURST,10)+.5f+f*(id==11?8:6)+move*16;
        p->z=shore_z(SUNBURST,41)+.5f-2*ease(f,.13f,.48f)-1.86f*ease(move,0,.17f);
        p->face=true;p->dir=1.5708f;
        if(f<1 || (move>0 && move<1))p->step=f*5+move*9.55f;
    } else if(g->area==CRYSTAL_1F && (id==1 || id==2)) {
        float f=g->subject?0:ease(t,.09f*(id-1),1);
        p->z-=8.7f*f;p->step=5.24f*f;p->face=true;
        p->dir=g->subject?atan2f(g->x-p->x,g->z-p->z):3.14159f;
    } else if(g->area==CRYSTAL_B1F && id<=3) {
        p->face=true;
        if(id==3) {
            p->dir=-.36f;
            if(g->direction==CUT_CRYSTAL) {
                float u=ease(t,0,.87f);
                p->lift=-4.91f*(1-u)+.54f*wave_sin(5.83f*t)*(1-ease(t,.78f,1.72f));
            }
        } else if(g->direction==CUT_GOODBYE) {
            // Mateo leads down the little causeway. Brock first circles
            // Orange, joining the same track two units farther along.
            // Turn west only after clearing the buttress at the lake.
            const float straight=3.45f,radius=1.55f,quarter=1.5707963f;
            float d=6.11f*fmaxf(0,t-(id==1?.13f:0));
            float x=shore_x(CRYSTAL_B1F,18)+.5f,z=shore_z(CRYSTAL_B1F,22)+.5f;
            float face=atan2f(g->x-p->x,g->z-p->z);
            p->step=d*.58f;
            if(id==1 && d<2*quarter) {
                float a=d*.5f;
                p->x=x+2-2*sinf(a);p->z=z+2-2*cosf(a);
                p->dir=a-quarter;
            } else {
                if(id==1)d+=2-2*quarter;
                float turn=fminf(quarter,fmaxf(0,(d-straight)/radius));
                p->x=x-radius*(1-cosf(turn))-fmaxf(0,d-straight-radius*quarter);
                p->z=z+fminf(d,straight)+radius*sinf(turn);
                p->dir=-turn;
            }
            p->dir=face+(p->dir-face)*ease(t,0,.16f);
        } else {
            float face=atan2f(g->x-p->x,g->z-p->z);
            p->dir=g->direction==CUT_HOMECOMING?face:
                 3.14f+(id==1?.13f:-.1f);
        }
    } else if(g->area==ROUTE55 && id==12) {
        bool away=g->direction==CUT_GOODBYE;
        float f=prima_walk(g);
        p->x=g->guest_x;
        p->z=g->guest_z+(g->z+2.23f-g->guest_z)*f;
        p->dir=3.14159f*(away?1-ease(t,0,PRIMA_TURN):1);
        p->face=true;
        p->step=f>0 && f<1?.25f+4.0f*(away?1-f:f):0;
    } else if(g->area==PINKAN && id==4) {
        const float right=1.570796f;
        bool leaving=g->direction==CUT_RESUME;
        p->face=true;p->dir=right;
        if(g->direction==CUT_CALLOUT) {
            float surprise=ease(t,.035f,.37f);
            p->lift=.45f*surprise*(1-surprise);
            return;
        }
        float south=reserve_detour(g->z);
        float f=leaving?1-ease(t,.095f,.66f):ease(t,.085f+south,.65f+south);
        float h=south?(leaving?1-ease(t,.66f,1.23f):ease(t,.085f,.65f)):f;
        p->x+=(g->x-p->x-2.1f)*f;p->z+=(g->z-p->z)*h;
        if(leaving) {
            p->dir=right+2*right*ease(t,0,.17f);
            if(south)p->dir-=right*ease(t,.55f,.743f);
            p->dir+=(south?-right:2*right)*ease(t,.7f+south,.99f+south);
        } else if(south)p->dir=right*(1-ease(t,0,.16f)+ease(t,.54f,.726f));
        if(f>0 && f<1)p->step=1.41f*(leaving?1-f:f);
        else if(h>0 && h<1)p->step=1.41f*(leaving?1-h:h);
    }
}
