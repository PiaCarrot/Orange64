// Guided shots keep the orbit the player chose. When the dialogue is
// dismissed the ordinary camera takes over in the opposite blend.
typedef struct {
    float x,y,z,yaw,pitch,distance;
} ShoreShot;
typedef struct {float x,z,lift,dir,step;bool face;} ShorePose;
#include "southern_lens.inc"
static bool shore_shot(const Game *g,ShoreShot *q) {
    if(g->direction>=CUT_BRIDGE)return east_shot(g,q);
    if((g->area==MANDARIN || g->area==ROUTE53) && g->dialog>=0 && g->subject) {
        float x=g->guest_x,z=g->guest_z;
        float dx=x-g->x,dz=z-g->z;
        float f=fminf(.44f,2.f/(.01f+sqrtf(dx*dx+dz*dz)));
        *q=(ShoreShot){x-f*dx,field_height(x,z)+1.08f,z-f*dz,
                      .30f-.46f*ease(g->shot_time,0,2),.23f,6.7f};
        return true;
    }
    if(!g->direction)return false;
    float t=g->shot_time;
    if(field_district==DIST_JUNGLE && g->direction>=CUT_RIVAL) {
        // Hold low on the two Pokémon. Follow the shove up to the catcher,
        // then track his escape to the gate and cut back for the glance.
        float h=field_height(107.5f,77.5f);
        if(g->direction==CUT_RIVAL || g->direction==CUT_SCARE) {
            float follow=g->direction==CUT_SCARE?ease(t,0,.48f):0;
            *q=(ShoreShot){111.57f+.63f*follow,h+1.09f-.04f*follow,77.5f+.16f*follow,
                           .075f-.46f*follow,.17f+.056f*follow,4.99f+.37f*follow};
        } else if(g->direction==CUT_RETREAT) {
            float move=ease(t,0,.78f);
            *q=(ShoreShot){112.34f+2.10f*move,h+1.05f-.03f*move,77.66f-.7f*move,
                           -.385f+.545f*move,.226f+.214f*move,5.2f+1.63f*move};
        } else {
            float gate=g->direction==CUT_GATE?1:g->direction==CUT_EXIT?ease(t,.03f,1.38f):
                       g->direction==CUT_OFFICER?1-ease(t,.66f,1.87f):0;
            float x=(g->x+107.5f)*.5f,z=(g->z+77.5f)*.5f;
            float d=hypotf(g->x-107.5f,g->z-77.5f);
            float close=fmaxf(4.87f,d*1.15f+1.95f);
            *q=(ShoreShot){x+(114.44f-x)*gate,h+1.02f,z+(76.96f-z)*gate,
                           -.53f+.69f*gate,.26f+.18f*gate,
                           close+(6.83f-close)*gate};
            if(g->direction==CUT_GLANCE || g->direction==CUT_REPLY) {
                // Cut on the gate sound. Let Cross's eyes move before
                // his shoulders, then ease out to include Orange's reply.
                float hold=g->direction==CUT_GLANCE?1:1-ease(t,.12f,1.53f);
                float angle=atan2f(g->x-107.5f,g->z-77.5f);
                float offset=atan2f(sinf(angle-.78f-q->yaw),cosf(angle-.78f-q->yaw));
                q->yaw+=hold*offset;
                q->x+=(107.5f-q->x)*hold;
                q->z+=(77.5f-q->z)*hold;
                q->pitch+=(.11f-q->pitch)*hold;
                q->distance+=(3.05f-q->distance)*hold;
                q->y+=(h+1.64f-q->y)*hold;
            }
        }
        return true;
    }
    if(field_district!=DIST_TANGELO)return false;
    if(g->direction==CUT_POOL_LEAVE) {
        float drift=ease(t,0,1.39f),follow=ease(t,.95f,2.24f);
        float turn=atan2f(sinf(g->yaw+g->talk_turn-.32f),cosf(g->yaw+g->talk_turn-.32f));
        float x=g->x+g->talk_x,z=g->z+g->talk_z;
        float h=field_height(g->x,g->z);
        *q=(ShoreShot){x+(73.38f-x)*drift+4.62f*follow,1.03f+h+(.42f-h)*drift,
                   z+(133.46f-z)*drift-1.09f*follow,
                   .32f+turn*(1-drift)-.51f*follow,
                   .23f+.22f*drift,5.45f+3.64f*drift+2.27f*follow};
        return true;
    }
    if(g->direction==CUT_POOL) {
        float x=g->x+g->talk_x,z=g->z+g->talk_z;
        if(g->subject==10) {
            // Shoot from the low wall on the east side of the clinic.
            // The approach lies perpendicular to the line to Lapras.
            float yaw=1.54f-atan2f(g->talk_x,-g->talk_z);
            *q=(ShoreShot){x,.95f,z,yaw,.225f,4.72f};
        } else *q=(ShoreShot){x,field_height(g->x,g->z)+1.03f,z,
                             g->yaw+g->talk_turn,.23f,5.45f};
        return true;
    }
    if(g->direction==CUT_MARILL || g->direction==CUT_MARILL_RUN) {
        bool leaving=g->direction==CUT_MARILL_RUN;
        float f=leaving?ease(t,.23f,1.12f):0;
        float x=g->x+g->talk_x,z=g->z+g->talk_z;
        float height=field_height(g->x,g->z)+.99f;
        *q=(ShoreShot){x-f*1.96f,height,z+(g->subject==2?f*3.1f:0),.15f+.22f*f,
                     .29f+.09f*f,fmaxf(6.55f,fabsf(g->talk_x)*2.1f+2.9f)+1.2f*f};
        return true;
    }
    // The shoreline rescue. Stay above the outcrops, keep the ongoing
    // confrontation on one side of the axis and follow Tracey to Orange.
    float push=g->direction==CUT_SHOVE?ease(t,0,.53f):
               g->direction==CUT_ROCKET?0:1;
    float over=g->direction==CUT_RESCUE?ease(t,0,.83f):0;
    float px=g->x,pz=g->z;
    *q=(ShoreShot){.5f*(57.65f+px)+.33f*push+.96f*over,1.27f-.27f*over,
                   .5f*(166.95f+pz),.34f-.19f*push+.48f*over,.49f-.105f*over,
                   8.38f-.68f*push-1.7f*over};
    return true;
}

// The source uses movement sequences between its lines of text. Advance
// them in seconds, so waiting at a prompt never repeats a jump or shove.
static void shore_pose(const Game *g,int index,ShorePose *p) {
    if(!field_district || !shore_events)return;
    const ShoreEvent *e=shore_events+index;
    if(g->direction==CUT_EAST && e->area==g->area && g->subject==e->index &&
       spots[index].type==LOCAL) {
        p->face=true;p->x=g->guest_x;p->z=g->guest_z;p->dir=g->guest_dir;
        // The subject alone receives the walk blend. The motion clip
        // advances with npc_phase, including while the weight is one.
        p->step=g->npc_stride;
        return;
    }
    if(g->direction>=CUT_BRIDGE) {east_pose(g,e,p);return;}
    if((e->area==MANDARIN || e->area==ROUTE53) && e->area==g->area &&
       g->subject==e->index && g->dialog>=0 && spots[index].type==LOCAL) {
        p->face=true;p->x=g->guest_x;p->z=g->guest_z;p->dir=g->guest_dir;p->step=g->npc_stride;
        return;
    }
    if(!g->direction)return;
    int id=e->index;
    float t=g->shot_time;
    if(e->area==JUNGLE && id>=6 && id<=10 && g->direction>=CUT_RIVAL) {
        p->face=true;
        if(id==9) {
            float jump=g->direction==CUT_SCARE?ease(t,.108f,.49f):0;
            p->x+=jump*1.06f;p->z+=jump*.74f;
            p->lift=2.38f*jump*(1-jump);
            p->dir=-.82f+.86f*jump;
        } else if(id==8) {
            float bump=g->direction==CUT_SCARE?ease(t,0,.12f)*(1-ease(t,.12f,.33f)):0;
            p->x+=bump*1.29f;p->lift=.12f*bump;
            p->dir=1.57f-(g->direction==CUT_GLANCE?ease(t,.18f,.49f):
                         g->direction>=CUT_REPLY?1:0)*3.14f;
        } else if(id==7) {
            float turn=g->direction==CUT_RIVAL?0:g->direction==CUT_SCARE?ease(t,.24f,.52f):1;
            p->dir=-1.57f+turn*3.14f;
            if(g->direction==CUT_RETREAT) {
                float right=ease(t,0,.39f),up=ease(t,.33f,.78f);
                p->x+=right*2;p->z-=up*2;p->dir+=1.57f*ease(t,.3f,.44f);
                p->step=1.34f*(right+up);
            }
        } else if(g->direction==CUT_EXIT) {
            float right=ease(t,.01f,1.10f),up=ease(t,1.01f,1.42f);
            p->x=107.5f+right*8;p->z=77.5f-up*2;
            p->dir=1.57f+1.57f*ease(t,.99f,1.14f);
            p->step=4.8f*right+1.2f*up;
        } else if(id==10) {
            float down=ease(t,0,.34f),left=ease(t,.69f,1.88f);
            p->x=115.5f-left*8;p->z=75.5f+down*2;
            float face=atan2f(g->x-107.5f,g->z-77.5f);
            float turn=atan2f(sinf(face+1.57f),cosf(face+1.57f));
            p->dir=-1.57f*ease(t,.39f,.62f)+turn*ease(t,1.71f,1.94f);
            if(down<1)p->step=1.2f*down;
            else if(left>0 && left<1)p->step=4.8f*left;
        } else {
            float face=atan2f(g->x-p->x,g->z-p->z);
            float turn=g->direction==CUT_GLANCE?ease(t,.38f,.87f):g->direction>=CUT_REPLY?1:0;
            p->dir=1.57f+turn*atan2f(sinf(face-1.57f),cosf(face-1.57f));
        }
        return;
    }
    if(e->area!=TANGELO || id>10)return;
    if(id==9 && g->direction==CUT_POOL_LEAVE) {
        float south=ease(t,.58f,1.19f),east=ease(t,1.15f,2.38f),north=ease(t,2.35f,3.88f);
        p->x+=(81.5f-p->x)*east;p->z+=4*south-12*north;
        p->face=true;
        p->dir=t<.44f?atan2f(g->x-p->x,g->z-p->z):
               1.57f*(ease(t,1.04f,1.29f)+ease(t,2.23f,2.56f));
        p->step=2.27f*south+5.12f*east+6.77f*north;
    } else if(id==1 || id==2) {
        if(g->subject!=id)return;
        float at=g->direction==CUT_MARILL_RUN?fmaxf(0,t-.22f):0;
        float dx=ease(at,0,id==1?.65f:.24f)*(id==1?4:2);
        float dz=id==1?0:ease(at,.22f,1.31f)*10;
        p->x-=dx;p->z+=dz;
        float jump=fminf(1,t/.38f);
        p->lift=1.98f*jump*(1-jump)+.31f*fabsf(wave_sin((dx+dz)*1.570796f));
        p->face=true;
        p->dir=at>0?(dz>0?0:-1.5708f):atan2f(g->x-p->x,g->z-p->z);
    } else if(id==3) {
        p->dir=-1.57f;p->face=true;
        if(g->direction==CUT_RESCUE) {
            float jump=fminf(1,t/.39f);
            float move=ease(t,.42f,1.58f);
            p->z-=1.95f*ease(t,.25f,.58f);
            p->x-=6.f*move;
            p->lift=1.67f*jump*(1-jump)+.26f*fabsf(wave_sin(9.425f*move));
            p->dir+=1.57f*ease(t,1.42f,1.72f);
        }
    } else if(id>=4 && id<=6) {
        float push=g->direction==CUT_ROCKET?0:g->direction==CUT_SHOVE?ease(t,0,.27f):1;
        p->face=true;
        if(id==5) {
            p->x+=1.63f*push;
            p->lift=1.18f*push*(1-push);
        }
        float turn=push<1?0:g->direction==CUT_SHOVE?ease(t,.39f,.72f):1;
        p->dir=-1.571f+3.142f*turn;
        if(g->direction==CUT_SCRAM) {
            float u=fmaxf(0.f,t-(id==4?.13f:id==5?0:.21f));
            p->z+=((id==4?164.99f:id==5?166.28f:167.43f)-p->z)*ease(u,0,.25f);
            p->x+=u*10.8f;
            p->step=3.7f*u;
        }
    } else if(id==7) {
        p->dir=1.5708f;p->face=true;
        if(g->direction==CUT_RESCUE) {
            float move=ease(t,0,.82f);
            p->x+=move*fminf(4.f,fmaxf(0.f,g->x-p->x-1.54f));
            p->dir=atan2f(g->x-p->x,g->z-p->z);
            if(move<1)p->step=move*2;
        }
    }
}
