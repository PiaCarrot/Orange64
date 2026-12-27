// Yambera's movement lists, branch targets and dialogue are compiled from
// the GBC map. An event runs to its next movement, pause, cry or text page.
// All coordinates at that boundary are still GBC cells, with the centre
// of a step at (2*x+1, 2*z+1) in the continuous 3D world.
static const float yam_dir[]={0,3.14159265f,-1.57079633f,1.57079633f};
static const int8_t yam_dx[]={0,0,-1,1},yam_dz[]={1,-1,0,0};
static int yam_direction(float x,float z) {
    return fabsf(x)>fabsf(z)?(x>0?YD_RIGHT:YD_LEFT):(z>0?YD_DOWN:YD_UP);
}
static int yam_music(const Game *g) {
    return island_period(&g->clock)==IW_NITE?MUSIC_YAMBERA_NIGHT:MUSIC_YAMBERA;
}
static bool yam_flag(const YamEvent *e,int f) {
    return (e->flags&(1u<<f))!=0;
}
bool yam_at_home(const Yambera *y) {
    const YamEvent *e=&y->event;
    return !e->active && yam_flag(e,YF_MARIA_WAITING) && yam_flag(e,YF_TONY_WAITING);
}
bool yam_chasing(const Yambera *y) {
    return yam_flag(&y->event,YF_CHASE_STARTED) && !yam_at_home(y);
}
bool yam_birds_released(const Yambera *y) {
    return yam_flag(&y->event,YF_RELEASED_BIRDS);
}
const YamPage *yam_page(const Yambera *y) {
    return y->talking?&yam_pages[y->page]:NULL;
}
static void yam_face(YamEvent *e,int who,int other) {
    YamFigure *p=&e->cast[who],*q=&e->cast[other];
    if(p->x!=q->x || p->z!=q->z)p->dir=atan2f(q->x-p->x,q->z-p->z);
}
static void yam_say(Yambera *y,Game *g,int page) {
    const YamPage *p=&yam_pages[page];
    y->page=page;
    y->talking=true;
    y->event.voice=p->voice;
    if(!g->sfx)g->sfx=SFX_READ_TEXT_2;
    g->stride=g->speed=g->gait=0;
}
static void yam_give(Yambera *y,Game *g,int item,int page) {
    if(bag_add(&y->bag,item,1)) {
        g->sfx=SFX_ITEM;
        yam_say(y,g,page);
    }
}
static void yam_settle(YamEvent *e,int id,int x,int z) {
    YamFigure *p=e->cast+id;
    p->x=2*x+1;p->z=2*z+1;p->walk=p->jump=0;
}
static void yam_begin_event(Yambera *y,Game *g,int program,int scene,int subject) {
    YamEvent *e=&y->event;
    e->scene=scene;e->subject=subject;e->pc=program;e->back=0;
    e->active=true;e->voice=e->heart=e->mover=YA_NONE;
    e->elapsed=e->wait=e->sound=0;
    e->moving=e->align=false;
    e->value=0;e->col=(int)(y->x*.5f);
    e->dir=yam_direction(sinf(y->facing),cosf(y->facing));
    e->cast[YA_ORANGE]=(YamFigure){.x=y->x,.z=y->z,.dir=y->facing,.visible=true};
    g->stride=g->gait=g->speed=0;
}
// Slide to the exact standing square only when a script takes control.
// Outside the event Orange keeps her sub-tile position.
static void yam_align(Yambera *y,int x,int z) {
    YamEvent *e=&y->event;
    e->col=x;e->start_x=y->x;e->start_z=y->z;e->end_x=x*2+1;e->end_z=z*2+1;
    float length=hypotf(e->end_x-y->x,e->end_z-y->z);
    e->span=fmaxf(.05f,length/6.f);
    e->t=0;e->pose=0;e->align=e->moving=true;e->mover=YA_ORANGE;
}
static void yam_position(Yambera *y) {
    YamFigure *p=y->event.cast+YA_ORANGE;
    y->x=p->x;y->z=p->z;y->facing=p->dir;
}
static void yam_next_step(YamEvent *e) {
    YamFigure *p=&e->cast[e->mover];
    int step=yam_steps[e->path++],dir=step&3;
    if(step==255) {
        p->jump=p->walk=0;e->moving=false;
        return;
    }
    e->pose=step>>2;
    float length=e->pose==2?4.f:2.f;
    e->span=e->pose==2?.49f:e->pose==1?.175f:e->mover==YA_ORANGE?.32f:.297f;
    e->start_x=p->x;e->start_z=p->z;
    e->end_x=p->x+length*yam_dx[dir];e->end_z=p->z+length*yam_dz[dir];
    p->dir=yam_dir[dir];
    e->moving=true;
}
static void yam_move(Yambera *y,Game *g,float dt) {
    YamEvent *e=&y->event;
    YamFigure *p=&e->cast[e->mover];
    float x=p->x,z=p->z;
    e->t+=dt;
    while(e->moving) {
        float t=fminf(1,e->t/e->span);
        p->x=e->start_x+(e->end_x-e->start_x)*t;
        p->z=e->start_z+(e->end_z-e->start_z)*t;
        p->jump=e->pose==2?1.57f*4*t*(1-t):0;
        p->walk+=dt*(e->pose?3.82f:2.4f);
        if(t<1)break;
        e->t-=e->span;
        if(e->align) {e->align=e->moving=false;p->walk=0;break;}
        yam_next_step(e);
    }
    if(e->mover==YA_ORANGE) {
        float delta=hypotf(p->x-x,p->z-z);
        advance_stride(g,delta,dt);
        g->stride=e->moving?fminf(1,delta/(dt*1.9f+.001f)):0;
        if(!e->moving)g->speed=0;
    }
}
static void yam_finish(Yambera *y) {
    YamEvent *e=&y->event;
    e->active=false;e->align=e->moving=false;
    e->voice=e->heart=YA_NONE;
    e->wait=e->sound=0;
    y->look=0;
}
static void yam_script(Yambera *y,Game *g,float dt) {
    YamEvent *e=&y->event;
    e->elapsed+=dt;
    e->sound=fmaxf(0,e->sound-dt);
    e->wait=fmaxf(0,e->wait-dt);
    if(e->wait>0 || (e->fading && e->fade<1))return;
    if(e->moving) {
        yam_move(y,g,dt);
        if(e->moving)return;
    }
    e->heart=YA_NONE;
    // Only one level of scall is used by the source. End returns to the
    // caller for placement/refresh, otherwise it releases the controls.
    for(int budget=0;budget<64;budget++) {
        if(e->pc==YP_REUNION) {
            e->scene=YS_REUNION;
            e->elapsed=0;
        }
        YamCommand c=yam_commands[e->pc++];
        int a=c.a,b=c.b;
        switch(c.op) {
        case YC_DIRECTION:e->value=e->dir;break;
        case YC_COLUMN:e->value=e->col;break;
        case YC_CHECKEVENT:e->value=yam_flag(e,a);break;
        case YC_SETEVENT:e->flags|=1u<<a;break;
        case YC_CLEAREVENT:e->flags&=~(1u<<a);break;
        case YC_CHECKITEM:e->value=bag_quantity(&y->bag,b)>0;break;
        case YC_IFTRUE:if(e->value)e->pc=b;break;
        case YC_IFFALSE:if(!e->value)e->pc=b;break;
        case YC_IFEQUAL:if(e->value==a)e->pc=b;break;
        case YC_IFNOTEQUAL:if(e->value!=a)e->pc=b;break;
        case YC_SCALL:e->back=e->pc;e->pc=b;break;
        case YC_SJUMP:e->pc=b;break;
        case YC_END:
            if(e->back) {e->pc=e->back;e->back=0;break;}
            // The street reverse shows Emily leaving in the opposite
            // direction to Orange's camera. Hide the return cut.
            if(e->scene==YS_ENTRANCE) {
                if(!e->fading) {e->pc--;e->fading=true;return;}
                e->mix=0;e->fading=false;e->scene=YS_FREE;
            }
            yam_finish(y);
            return;
        case YC_PLACE:yam_settle(e,a,b&255,b>>8);break;
        case YC_APPEAR:e->cast[a].visible=true;break;
        case YC_DISAPPEAR:e->cast[a].visible=false;break;
        case YC_WRITEOBJECTXY:break; // Positions are already retained between visits to either house.
        case YC_REFRESH:
            e->cast[YA_MARIA].visible=e->cast[YA_TONY].visible=true;
            for(int id=YA_MARIA;id<=YA_TONY;id++) {
                bool waiting=yam_flag(e,id==YA_MARIA?YF_MARIA_WAITING:YF_TONY_WAITING);
                e->cast[id].dir=yam_dir[waiting?(id==YA_MARIA?YD_RIGHT:YD_LEFT):YD_DOWN];
            }
            break;
        case YC_TURN:e->cast[a].dir=yam_dir[b];break;
        case YC_FACE:yam_face(e,a,b);break;
        case YC_MOVE:
            e->path=b;e->mover=a;e->t=0;
            yam_next_step(e);
            return;
        case YC_CRY:
            g->cry=b;
            e->sound=b==BD_NIDORAN_F || b==BD_NIDORAN_M?.87f:1.56f;
            break;
        case YC_SOUND:g->sfx=b;break;
        case YC_WAITSFX:if(e->sound>0) {e->wait=e->sound;return;}break;
        case YC_HEART:e->heart=a;e->wait=b/30.f;return;
        case YC_PAUSE:e->wait=a/30.f;return;
        case YC_SAY:yam_say(y,g,a);return;
        case YC_VERBOSEGIVEITEM:
            yam_give(y,g,b,b==BAG_TM_ATTRACT?YT_ATTRACT:YT_ROD);
            e->value=y->talking;
            if(e->value)return;
            break;
        case YC_FADE:e->fading=true;return;
        case YC_WARP:
            yam_settle(e,YA_ORANGE,a,b);
            e->cast[YA_ORANGE].dir=0;
            y->arm=y->focus=e->mix=0;
            y->yaw=0;y->tilt=.295f;y->distance=8.6f;
            e->fading=false;
            break;
        case YC_QUIET:
            g->cue=MUSIC_NONE;e->quiet=true;
            e->elapsed=0;e->wait=.38f;
            return;
        case YC_RUSTLE:
            y->shake=3.25f;g->sfx=SFX_GRASS_RUSTLE;e->wait=.88f;
            return;
        case YC_DEPARTED:
            // The standalone map has no roaming world or story flags.
            // The following source instruction marks this flock as released.
            e->wait=.65f;return;
        case YC_RESUME:e->quiet=false;g->cue=yam_music(g);break;
        }
    }
    // No branch in the source can go 64 commands without yielding.
    yam_finish(y);
}

static void yam_trail_event(Yambera *y,Game *g,int id) {
    const YamFigure *p=y->event.cast+id;
    int x=(int)(p->x*.5f),z=(int)(p->z*.5f);
    float dx=p->x-y->x,dz=p->z-y->z;
    int dir=yam_direction(dx,dz);
    y->facing=atan2f(dx,dz);
    static const uint16_t start[]={0,YP_MARIA,YP_TONY,YP_EMILY,YP_RALPH};
    yam_begin_event(y,g,start[id],id<=YA_TONY?YS_CHASE:YS_CHAT,id);
    y->event.dir=dir;
    // For the last approach the source tests Orange's column and walks
    // her round the pair before bringing Ralph and Emily through the arch.
    if((id==YA_MARIA && dir==YD_RIGHT && yam_flag(&y->event,YF_MARIA_GARDEN)) ||
       (id==YA_TONY && dir==YD_LEFT && yam_flag(&y->event,YF_TONY_GARDEN)))
        yam_align(y,x-yam_dx[dir],z-yam_dz[dir]);
}
static void yam_read_spot(Yambera *y,Game *g) {
    int id=y->look;
    y->speaker=id;
    g->stride=g->speed=g->gait=0;
    if(id==YAM_BOOKCASE || id==YAM_SCREEN) {
        yam_say(y,g,id==YAM_BOOKCASE?YT_PICTURE_BOOKSHELF:YT_TV);
        return;
    }
    if(id>=YAM_ACTOR) {yam_trail_event(y,g,id-YAM_ACTOR);return;}
    const YamSpot *s=&yam_spots[id];
    float sx,sz;
    yam_location(y,id,&sx,&sz);
    y->facing=atan2f(sx-y->x,sz-y->z);
    switch(s->kind) {
    case YAM_SIGN: {
        static const uint8_t pages[]={YT_SIGNPOST,YT_SIGNPOST_2,YT_SIGNPOST_3,YT_SIGNPOST_4,YT_SIGNPOST_5};
        yam_say(y,g,pages[id-11]);
        break;
    }
    case YAM_TREE: {
        y->shake=3.25f;
        g->sfx=SFX_GRASS_RUSTLE;
        y->facing=yam_dir[YD_UP];
        if(y->shakes<5)y->shakes++;
        bool birds=y->shakes==5 && !yam_birds_released(y);
        // The five shakes substitute for the post-League condition only
        // inside this title visit. This flag is local to the Dyna script.
        if(y->shakes==5)y->event.flags|=1u<<YF_DRAKE_DEFEATED;
        yam_begin_event(y,g,YP_DYNA_TREE_SCRIPT,birds?YS_BIRDS:YS_CHAT,YA_NONE);
        if(birds)yam_align(y,(int)(y->x*.5f),30);
        break;
    }
    case YAM_LOCAL: {
        static const uint8_t pages[]={YT_NPC1,YT_NPC2,YT_NPC3,YT_NPC4,YT_NPC5,YT_NPC6};
        if(s->role==ACT_FISHER)yam_begin_event(y,g,YP_NPC3,YS_CHAT,YA_NONE);
        else yam_say(y,g,pages[id-YAM_FIRST_LOCAL]);
        break;
    }
    case YAM_OWNER:yam_say(y,g,y->house==YAM_RALPH?YT_RALPH_HOME:YT_EMILY_HOME);break;
    case YAM_PET:
        g->cry=yam_companion(y);
        y->contact=1.66f;
        break;
    case YAM_TM:
        yam_give(y,g,BAG_TM_CALM_MIND,YT_CALM_MIND);
        y->found=bag_quantity(&y->bag,BAG_TM_CALM_MIND)>0;
        break;
    case YAM_BERRY:yam_say(y,g,YT_FRUIT_BEARING_TREE);break;
    }
}
static void yam_next_page(Yambera *y,Game *g) {
    if(yam_page(y)->more) {yam_say(y,g,y->page+1);return;}
    if(y->page==YT_FRUIT_BEARING_TREE) {
        yam_say(y,g,bag_quantity(&y->bag,BAG_CHOPLE_BERRY)?YT_NOTHING_HERE:YT_HEY_ITS_FRUIT);
        return;
    }
    if(y->page==YT_HEY_ITS_FRUIT) {
        yam_give(y,g,BAG_CHOPLE_BERRY,YT_OBTAINED_FRUIT);
        g->sfx=SFX_BERRY_FANFARE;
        return;
    }
    if(y->speaker==YAM_DYNA && y->shakes<5)y->tree_hold=1.14f;
    y->talking=false;
    y->event.voice=YA_NONE;
}
