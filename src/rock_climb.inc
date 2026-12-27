static const ClimbFace *climb_face(const Game *g) {
    const ClimbFace *face=climb_at(g);
    return face && g->area==face->area?face:NULL;
}

static bool facing_climb(const Game *g) {
    const ClimbFace *f=climb_face(g);
    if(!f || g->gathering || g->hop)return false;
    int x=FIELD_UNIT((int)g->x/SPAN),z=FIELD_UNIT((int)g->z/SPAN);
    float dx=sinf(g->dir),dz=cosf(g->dir);
    if(fabsf(dz)>=fabsf(dx))z+=dz>0?SPAN:-SPAN;
    else x+=dx>0?SPAN:-SPAN;
    int reach=f->area==FUKUHARA?SPAN:0;
    if(x!=f->x || z<f->z-reach || z>f->z+reach || tile(x,z)!='#')return false;
    // A resident on the facing tile gets the interaction before terrain.
    int i=g->nearby;
    return i<0 || i>=spot_count || (spots[i].x/SPAN!=x/SPAN || spots[i].z/SPAN!=z/SPAN);
}

static int climb_exit(const ClimbFace *f,float z) {
    int reach=f->area==FUKUHARA?2*SPAN:SPAN;
    return f->z+(z<f->z?reach:-reach);
}
static const PartyMon *climb_user(const Adventure *a,const Game *g) {
    const ClimbFace *f=climb_face(g);
    if(!f || g->sailing || FIELD_UNIT((int)g->x/SPAN)!=f->x)return NULL;
    int landing=climb_exit(f,g->z);
    char t=tile(f->x,landing);
    if(solid(t) || t=='~')return NULL;
    // CheckPartyMoveIndex requires HM09 even if the move is known. It
    // permits a compatible non-egg with the disc, with no badge test.
    return party_peek(&a->party,field_slot(a,BD_ROCK_CLIMB));
}

static void climb_prompt(Adventure *a,Game *g) {
    // InterfaceText1709 and InterfaceText1711.
    g->speed=g->stride=g->title_time=g->long_idle_mix=g->still_time=0;
    g->spin=(Spin){0};
    g->sfx=SFX_READ_TEXT_2;
    if(climb_user(a,g))caption(a,NULL,"The wall is rocky.\nUse Rock Climb?",CLIMB_ASK,true);
    else caption(a,NULL,"The wall is rocky.\nA Pokémon may be able to scale it.",END_ISLE,false);
}

static void climb_answer(Adventure *a,Game *g,int action,bool yes) {
    if(!yes || !facing_climb(g))return;
    const PartyMon *p=climb_user(a,g);
    if(!p)return;
    Story *s=&a->story;
    if(action==CLIMB_ASK) {
        // InterfaceText1710 uses the selected party nickname.
        char used[48];
        party_name(p,s->name);
        snprintf(used,sizeof(used),"%s used\nRock Climb!",s->name);
        caption(a,NULL,used,CLIMB_START,false);
        return;
    }
    s->jump_from_x=g->x;s->jump_from_z=g->z;
    const ClimbFace *f=climb_face(g);
    s->jump_x=f->x;s->jump_z=climb_exit(f,g->z);
    g->assist=(FieldAssist){.user=field_partner(p),.kind=ASSIST_CLIMB,.area=g->area,
        .start=g->time,.contact=g->time+ASSIST_ASCENT,.z0=g->z,.yaw=g->yaw};
    g->climb=1;
    g->sfx=SFX_STRENGTH;
    g->nearby=-1;
    g->dir=g->facing=UP;
    g->phase=g->gait=0;
}

static void climb_step(const Story *s,Game *g,float dt) {
    // Feet and camera follow the actual sloped terrain. Keep facing the
    // wall on descent, reverse the gait, then turn back on the landing.
    bool down=s->jump_z>s->jump_from_z;
    g->time+=dt;
    g->climb=fmaxf(0,g->climb-dt/ASSIST_ASCENT);
    // The leading partner gains purchase before Orange follows.
    float t=fminf(1,fmaxf(0,(1-g->climb-.16f)/.79f));
    float u=t*t*(3-2*t);
    g->x=s->jump_from_x+(s->jump_x-s->jump_from_x)*u;
    g->z=s->jump_from_z+(s->jump_z-s->jump_from_z)*u;
    g->phase=(down?-4:4)*PI*t;
    if(!g->climb) {
        g->x=s->jump_x;g->z=s->jump_z;
        g->dir=g->facing=down?DOWN:UP;
        g->phase=0;
    }
}
