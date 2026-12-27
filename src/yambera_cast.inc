// The title visit uses the same animated actors as the rest of the field.
// Slots 0 and 3 carry the two Nidoran, 1 carries Slowpoke and 2 a ride.
// During the tree sequence the camera stays in the garden, so the birds
// can borrow those three slots without evicting a visible partner.
static int yam_owner_role(int id) {
    return actor_costume(id==YA_EMILY?120:119);
}
static int yam_slot(int id) {
    return id==YA_MARIA || id==YA_ARTICUNO?0:id==YA_ZAPDOS?1:3;
}
static bool yam_flock(const Yambera *y) {
    return y->event.scene==YS_BIRDS && y->event.quiet;
}
static unsigned yam_models(const Yambera *y) {
    if(y->room || y->view)return 0;
    unsigned mask=0;
    bool birds=yam_flock(y);
    for(int id=birds?YA_ARTICUNO:YA_MARIA;id<=(birds?YA_MOLTRES:YA_TONY);id++) {
        const YamFigure *p=y->event.cast+id;
        if(birds || (p->visible && yam_sq(p->x-y->x,p->z-y->z)<25*25))
            mask|=1u<<yam_slot(id);
    }
    return mask;
}
static void yam_load_cast(const Yambera *y,unsigned mask) {
    static const uint16_t species[YA_NONE]={
        [YA_MARIA]=BD_NIDORAN_F,[YA_TONY]=BD_NIDORAN_M,
        [YA_ARTICUNO]=BD_ARTICUNO_GALAR,[YA_ZAPDOS]=BD_ZAPDOS_GALAR,
        [YA_MOLTRES]=BD_MOLTRES_GALAR,
    };
    bool birds=yam_flock(y);
    for(int id=birds?YA_ARTICUNO:YA_MARIA;id<=(birds?YA_MOLTRES:YA_TONY);id++) {
        int slot=yam_slot(id);
        if(!(mask&(1u<<slot)))continue;
        bool ok=monster_load_field(slot,species[id],false);
        assert(ok);
    }
}
// Hold the approach just in front of the visible trunk. The GBC sprites
// can walk over the canopy, while the 3D forest needs real clearance.
static Pt yam_animal_at(const YamFigure *p,int id) {
    float x=p->x,z=p->z,lift=p->jump;
    float t=clock_s;
    if(id==YA_ARTICUNO) {
        // Bank over the west row of trees before hovering by the roots.
        x-=1.62f;
        z=60.8f+.52f*(p->z-57);
        lift+=1.11f+.123f*wave_sin(t*3.56f)+.73f*fmaxf(0,64-p->x);
    } else if(id==YA_MOLTRES) {
        // At z=58 the underside of the crown is only three units above
        // the ground. Swoop along the outside lip, clear of the blossom,
        // and accelerate back above the grove on the last northward run.
        bool away=p->walk && cosf(p->dir)<-.5f;
        float flight=away?(59-z)/12.f:fmaxf(0,55-z)/6.f;
        x+=.08f+flight*9.4f;
        z=64.65f+1.44f*flight-.19f*fmaxf(0,p->z-55);
        lift+=2.06f+.12f*wave_sin(t*3.07f)+(away?6.8f:4.9f)*flight*flight;
    } else if(id==YA_ZAPDOS) {
        x+=1.89f;
        z=65.61f+.76f*(z-65);
        lift+=.17f*fabsf(wave_sin(p->walk*6.2831853f));
    } else if(p->walk) {
        float beat=wave_sin(p->walk*6.2831853f);
        lift+=.29f*beat*beat;
    }
    return P(x,yam_feet(x,z)+lift,z);
}
// Back out from under the branches when the tree stirs. The two GBC
// trigger columns still govern the script. Orange steps around the sign
// and back to her original place once the last bird clears the garden.
static Pt yam_tree_stage(const Yambera *y) {
    const YamEvent *e=&y->event;
    float t=ease(e->elapsed,.19f,1.35f);
    if(e->elapsed>2 && !e->cast[YA_MOLTRES].visible && !e->cast[YA_ARTICUNO].visible)
        t=ease(e->wait,0,.65f);
    float x=y->x+(69.02f-y->x)*ease(t,0,.32f);
    float z=y->z+4.9f*ease(t,.22f,1);
    return P(x,yam_height(x,z),z);
}
static void yam_stand_back(const Game *g,const Yambera *y,Pt *hero,float *facing) {
    const YamEvent *e=&y->event;
    *hero=yam_tree_stage(y);
    Game *pose=&yam_geo->rider;
    *pose=*g;
    float delta=(y->x-hero->x)+(hero->z-y->z);
    pose->gait=0;
    pose->phase=-delta*2.64f;
    pose->stride=ease(delta,0,.51f)*(1-ease(hero->z-y->z,4.42f,4.9f));
    if(e->quiet && e->elapsed>1.26f) {
        int id=y->facing<-.74f?YA_ARTICUNO:y->facing<2?YA_ZAPDOS:YA_MOLTRES;
        const YamFigure *p=&e->cast[id];
        if(p->visible) {
            Pt at=yam_animal_at(p,id);
            *facing=atan2f(at.x-hero->x,at.z-hero->z);
        }
    }
}
static void yam_heart(Pt p,float time) {
    // A small faceted, camera-facing heart floats out of each happy cry.
    static const int8_t outline[11][2]={
        {0,4},{3,7},{7,6},{9,3},{8,0},{0,-8},{-8,0},{-9,3},{-7,6},{-3,7},{0,4}
    };
    float f=1-time/.8f;
    float radius=.035f*ease(f,0,.18f)*(1-ease(f,.77f,1));
    float h=p.y+1.21f+.44f*f;
    Pt center=P(p.x+.09f*sn,h,p.z+.09f*cs),last={0};
    for(int i=0;i<=10;i++) {
        float side=radius*outline[i][0],v=radius*outline[i][1];
        Pt q=P(p.x+cs*side,h+v,p.z-sn*side);
        if(i)tri(last,q,center,i==9?0xffc8e0:i>=7?0xff7599:i>3?0xd11958:0xff346a);
        last=q;
    }
}
static void yam_cast_draw(const Yambera *y,unsigned mask,bool shadows) {
    const YamEvent *e=&y->event;
    bool birds=yam_flock(y);
    for(int id=birds?YA_ARTICUNO:YA_MARIA;id<=(birds?YA_MOLTRES:YA_TONY);id++) {
        const YamFigure *p=e->cast+id;
        if(!p->visible || !(mask&(1u<<yam_slot(id))))continue;
        Pt at=yam_animal_at(p,id);
        if(!air_visible(at.x,at.y+.59f,at.z,birds?4.3f:1.3f,23))continue;
        if(shadows) {
            float r=birds?.81f:.44f;
            yam_shadow(at.x,at.z,r,r*.72f,birds?0x5d6b3d:0x706032);
            if(e->heart==id)yam_heart(at,e->wait);
        } else {
            float h=id==YA_ARTICUNO?2.49f:id==YA_ZAPDOS?2.37f:id==YA_MOLTRES?2.72f:.91f;
            float dir=p->dir;
            Pt hero=birds?yam_tree_stage(y):at;
            if(birds && !p->walk)dir=atan2f(hero.x-at.x,hero.z-at.z);
            if(id==YA_MOLTRES && p->walk) {
                if(cosf(p->dir)<-.5f)dir=1.07f;
                else if(p->z<55)dir=-1.27f;
                else dir=atan2f(hero.x-at.x,hero.z-at.z);
            }
            if(id==YA_MOLTRES && !p->walk && p->z<=55)dir=-.85f;
            monster_draw(yam_slot(id),at.x-origin_x,at.y,at.z-origin_z,dir,h,clock_s);
        }
    }
}
static void yam_faces(const Yambera *y) {
    const YamEvent *e=&y->event;
    if(e->scene==YS_ENTRANCE && e->active) {
        if(!e->cast[YA_EMILY].visible)actor_expression(ACT_ORANGE,FACE_SURPRISED);
        if(e->cast[YA_RALPH].visible && y->talking) {
            actor_expression(yam_owner_role(YA_EMILY),FACE_FOCUSED);
            actor_expression(yam_owner_role(YA_RALPH),FACE_FOCUSED);
        }
    } else if(e->scene==YS_REUNION || (y->room && y->focus>0 && yam_at_home(y))) {
        actor_expression(ACT_ORANGE,FACE_WARM);
        actor_expression(yam_owner_role(YA_EMILY),FACE_WARM);
        actor_expression(yam_owner_role(YA_RALPH),FACE_WARM);
    } else if(yam_flock(y) && e->elapsed<2.1f)actor_expression(ACT_ORANGE,FACE_SURPRISED);
}
static void yam_owners(const Game *g,const Yambera *y,bool shadows) {
    if(y->room || y->view)return;
    const YamEvent *e=&y->event;
    for(int id=YA_EMILY;id<=YA_RALPH;id++) {
        const YamFigure *p=e->cast+id;
        if(!p->visible)continue;
        float x=p->x,z=p->z,h=yam_height(x,z);
        if(!air_visible(x,h+1,z,1.5f,24))continue;
        if(shadows)yam_shadow(x,z,.55f,.38f,0x766041);
        else actor_draw_step(g,yam_owner_role(id),x-origin_x,h,z-origin_z,p->dir,
                             y->talking && e->voice==id,yam_sq(x-eye_x,z-eye_z)>169,
                             false,p->walk,STANCE_GROUND);
    }
}

typedef struct {float x,h,z,yaw,tilt,d;} YamShot;
static float yam_turn(float a,float b,float k) {
    return a+atan2f(sinf(b-a),cosf(b-a))*k;
}
static void yam_frame(const Yambera *y,float time,float *x,float *h,float *z,float *yaw,float *tilt,float *d) {
    const YamEvent *e=&y->event;
    if(e->mix<=0 || (e->scene==YS_CHAT && e->subject==YA_NONE))return;
    const YamFigure *m=e->cast+YA_MARIA,*girl=e->cast+YA_EMILY,*boy=e->cast+YA_RALPH;
    bool both=girl->visible && boy->visible;
    YamShot shot={*x,*h,*z,*yaw,*tilt,*d};
    if(e->scene==YS_ENTRANCE) {
        if(!girl->visible) {
            // The south side of this street is only seven units deep.
            // Look down the street from the open lane beside the house,
            // letting Maria pass the lens on her run out of the square.
            float pass=m->visible?ease(m->z,25,32):0;
            shot=(YamShot){50.1f+pass*1.21f,4.4f,25.22f+pass,.78f+.22f*pass,.229f,7.57f};
        } else if(y->talking) {
            float offset=e->voice==YA_RALPH?.31f:-.21f;
            shot=(YamShot){both?51:52,4.68f,25,offset,.158f,both?5.87f:4.62f};
        } else if(both && ((e->mover==YA_RALPH && boy->dir<0) || e->mover==YA_EMILY)) {
            // The last turn takes Emily into the side street. Cut
            // from the end of the square to the mouth of that lane.
            if(girl->x<45) {
                float follow=ease(girl->z,27,41);
                *x=41.55f;*z=31.6f+4.64f*follow;*h=4.79f-follow*1.72f;
                *yaw=3.141593f;*tilt=.31f;*d=9.58f+1.79f*follow;
                return;
            }
            *x=45.85f;*h=4.56f;*z=25.26f;*yaw=-.665f;*tilt=.245f;*d=6.95f;
            return;
        } else {
            shot=(YamShot){50.35f,4.51f,25.4f,.52f,.245f,6.47f};
        }
    } else if(e->scene==YS_REUNION) {
        if(e->heart!=YA_NONE || e->elapsed<1.81f) {
            shot=(YamShot){44,2.14f,59,.21f-.26f*e->elapsed,.21f,4.11f};
        } else if(y->talking) {
            // Keep the Nidoran above the text panel. Behind them the two
            // owners turn from their partners to each other and to Orange.
            bool gift=boy->dir>1.4f;
            float aim=gift?45.62f:44.75f;
            shot=(YamShot){aim,1.95f,57.84f,gift?.27f:e->voice==YA_RALPH?.083f:-.122f,
                           gift?.22f:.314f,gift?6.0f:7.18f};
        } else if(girl->visible && girl->z>=47 && girl->z<=57) {
            shot=(YamShot){48.23f,2.67f,55.86f,.24f,.43f,11.63f};
        } else shot=(YamShot){44,2.6f,58,.37f,.47f,10.2f};
    } else if(e->scene==YS_BIRDS) {
        if(!e->quiet || e->elapsed<1.2f) {
            shot=(YamShot){70,8.82f,58,-.1f,.163f,29.65f};
        } else {
            const YamFigure *a=e->cast+YA_ARTICUNO,*b=e->cast+YA_ZAPDOS,*c=e->cast+YA_MOLTRES;
            if(!b->visible && a->visible) {
                Pt at=yam_animal_at(a,YA_ARTICUNO);
                shot=(YamShot){fmaxf(62,at.x+.18f),at.y+1.16f,at.z,.88f,.03f,5.82f};
            } else if(!c->visible && b->visible) {
                Pt at=yam_animal_at(b,YA_ZAPDOS);
                shot=(YamShot){fminf(79,at.x-.18f),at.y+1.22f,at.z,-.52f,.136f,5.53f};
            } else if(c->visible && c->z<=55 && a->visible &&
                      e->mover==YA_MOLTRES && (e->moving || e->sound>.3f)) {
                Pt at=yam_animal_at(c,YA_MOLTRES);
                shot=(YamShot){at.x-.16f,at.y+1.25f,at.z,-.01f,.28f,5.21f};
            } else if(!b->visible && c->visible) {
                Pt at=yam_animal_at(c,YA_MOLTRES);
                shot=(YamShot){70.1f+.5f*(at.x-70),3.64f+.89f*(at.y-3),62.87f,-.24f,-.013f,9.5f};
            } else {
                shot=(YamShot){70+(y->x-70)*.53f,3.03f,62.81f,-.094f+.024f*(e->elapsed-10),.245f,11.23f};
            }
        }
    } else if(e->subject>=YA_MARIA && e->subject<=YA_RALPH) {
        const YamFigure *p=&e->cast[e->subject];
        if(p->visible) {
            float dx=p->x-y->x,dz=p->z-y->z;
            float length=sqrtf(dx*dx+dz*dz);
            float r=fminf(.65f,3.25f/fmaxf(.3f,length));
            float aim=atan2f(dx,dz);
            float offset=atan2f(sinf(aim-*yaw),cosf(aim-*yaw));
            float angle=aim+(offset>0?-1.37f:1.37f);
            float u=y->x+dx*r,v=y->z+dz*r;
            float level=yam_height(u,v)+(e->subject<=YA_TONY?.72f:1.09f);
            float reach=4.86f+.43f*fminf(11,fmaxf(0,length-2));
            float pitch=e->subject<=YA_TONY?.34f:.22f;
            yam_camera_clear(y,u,level,v,angle,&pitch,&reach);
            shot=(YamShot){u,level,v,angle,pitch,reach};
        }
    } else return;
    // The subjects can turn sharply at a command boundary. Blend framings
    // on the shortest arc and retain the last shot while control returns.
    static YamShot last;
    static float when;
    float dt=time-when;
    when=time;
    float amount=fminf(1,dt*5.45f);
    if(dt<=0 || dt>.19f || e->mix<.18f)amount=1;
    if(e->active) {
        last.x+=(shot.x-last.x)*amount;last.z+=(shot.z-last.z)*amount;
        last.h+=(shot.h-last.h)*amount;last.yaw=yam_turn(last.yaw,shot.yaw,amount);
        last.tilt+=(shot.tilt-last.tilt)*amount;last.d+=(shot.d-last.d)*amount;
    }
    float k=e->mix*e->mix*(3-2*e->mix);
    *x+=(last.x-*x)*k;*z+=(last.z-*z)*k;*h+=(last.h-*h)*k;
    *yaw=yam_turn(*yaw,last.yaw,k);*tilt+=(last.tilt-*tilt)*k;*d+=(last.d-*d)*k;
}
