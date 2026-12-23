// engine/events/rock_climb.asm. The Route 51 block is missing its
// COLL_ROCK_CLIMB marker in the Valencia tileset. Keep this face specific
// to the Hiker's wall, and leave the surrounding cliffs impassable.
enum { CLIMB_X=157, CLIMB_Z=51 };

static bool facing_climb(const Game *g) {
    if(g->area!=ROUTE51 || field_district!=DIST_TANGELO || g->gathering || g->hop)return false;
    int x=FIELD_UNIT((int)g->x/SPAN),z=FIELD_UNIT((int)g->z/SPAN);
    float dx=sinf(g->dir),dz=cosf(g->dir);
    if(fabsf(dz)>=fabsf(dx))z+=dz>0?SPAN:-SPAN;
    else x+=dx>0?SPAN:-SPAN;
    if(x!=CLIMB_X || z!=CLIMB_Z || tile(x,z)!='#')return false;
    // A resident on the facing tile gets the interaction before terrain.
    int i=g->nearby;
    return i<0 || i>=spot_count || (spots[i].x/SPAN!=x/SPAN || spots[i].z/SPAN!=z/SPAN);
}

static const PartyMon *climb_user(const Adventure *a,const Game *g) {
    if(g->sailing || FIELD_UNIT((int)g->x/SPAN)!=CLIMB_X)return NULL;
    int landing=CLIMB_Z+(g->z<CLIMB_Z?SPAN:-SPAN);
    char t=tile(CLIMB_X,landing);
    if(solid(t) || t=='~')return NULL;
    // CheckPartyMoveIndex requires HM09 even if the move is known. It
    // permits a compatible non-egg with the disc, with no badge test.
    return party_peek(&a->party,bag_field_user(&a->bag,&a->party,BD_ROCK_CLIMB));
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
    s->jump_x=CLIMB_X;s->jump_z=CLIMB_Z+(g->z<CLIMB_Z?SPAN:-SPAN);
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
    g->climb=fmaxf(0,g->climb-dt/1.42f);
    float t=1-g->climb;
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
