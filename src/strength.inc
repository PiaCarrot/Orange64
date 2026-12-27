// Keep the immutable event bank for the initial layout. Every system which
// reads spots (collision, draw, HUD and item reach) sees the same live stones.
static Spot cave_spots[sizeof(coast_spots_8)/sizeof(Spot)];
static void layout_stones(const Game *g) {
    const ShoreBank *b=shore_banks+DIST_CRYSTAL;
    int n=0;
    for(int i=0;i<b->total;i++)if(b->events[i].type==BOULDER) {
        assert(n<CAVE_STONES);
        StoneShift s=g->strength.offset[n++];
        cave_spots[i].x=b->events[i].x+s.x;
        cave_spots[i].z=b->events[i].z+s.z;
    }
    assert(n==CAVE_STONES);
}

static bool stone_land(int area,int x,int z) {
    char t=shore_base(area,x,z);
    return t=='a' || t=='=' || t=='S';
}

// COLL_UP_WALL blocks the north edge of the lower aisle, not its floor.
// A player on that aisle cannot push or pick up an object above the lip.
static bool above_vault_wall(const Game *g,const Spot *s) {
    return g->area==CRYSTAL_TREASURE && (s->type==BOULDER || s->type==ITEM) &&
           g->z>=s->z+1 && shore_base(g->area,s->x,s->z+1)=='^';
}

// Check the save against the source grid, without changing the active district.
static bool check_stones(int area,const StoneShift *offset,float px,float pz,unsigned *old_lip) {
    const ShoreBank *b=shore_banks+DIST_CRYSTAL;
    int n=0;
    for(int i=0;i<b->total;i++)if(b->events[i].type==BOULDER) {
        if(n==CAVE_STONES)return false;
        StoneShift s=offset[n++];
        int x=b->events[i].x+s.x,z=b->events[i].z+s.z;
        if(s.x || s.z) {
            if(b->info[i].area!=area || (s.x|s.z)&1)return false;
            if(!stone_land(area,x,z)) {
                if(!old_lip || area!=CRYSTAL_TREASURE || z!=shore_z(area,12) ||
                   shore_base(area,x,z)!='^')return false;
                *old_lip|=1u<<(n-1);
            }
        }
        if(area!=b->info[i].area)continue;
        if(fabsf(px-x)<1.08f && fabsf(pz-z)<1.08f)return false;
        int k=0;
        for(int j=0;j<i;j++)if(b->events[j].type==BOULDER) {
            if(x==b->events[j].x+offset[k].x && z==b->events[j].z+offset[k].z)return false;
            k++;
        }
    }
    return n==CAVE_STONES;
}

bool field_stones_valid(int area,const StoneShift *offset,float px,float pz) {
    return check_stones(area,offset,px,pz,NULL);
}

// Early v3 builds allowed one extra push over the lip. Only cold reads can
// repair those positions. Keep every other stone and both item flags intact.
bool field_repair_vault(StoneShift *offset,float *px,float *pz) {
    unsigned old=0;
    if(!check_stones(CRYSTAL_TREASURE,offset,*px,*pz,&old) || !old)return false;
    for(int i=0;i<CAVE_STONES;i++)if(old&(1u<<i))offset[i].z-=SPAN;
    if(field_stones_valid(CRYSTAL_TREASURE,offset,*px,*pz))return true;
    // Orange may be standing on the square the stone needs again.
    *pz=shore_z(CRYSTAL_TREASURE,10);
    if(field_stones_valid(CRYSTAL_TREASURE,offset,*px,*pz))return true;
    // If two stones now share a square, use the normal room re-entry layout.
    memset(offset,0,sizeof(*offset)*CAVE_STONES);
    *px=landing[CRYSTAL_TREASURE][0];*pz=landing[CRYSTAL_TREASURE][1];
    return true;
}

// Press into the flat of a stone to move it one GBC cell. Walking diagonally
// past a corner should never change the puzzle, even with Strength enabled.
static void push_stone(Game *g,float x,float z) {
    Strength *s=&g->strength;
    if(!s->ready || g->sailing || s->moving)return;
    int dx=x>.88f?1:x<-.88f?-1:0,dz=z>.88f?1:z<-.88f?-1:0;
    if(!dx && !dz)return;
    int n=-1;
    for(int i=0;i<spot_count;i++)if(spots[i].type==BOULDER) {
        n++;
        float u=spots[i].x-g->x,v=spots[i].z-g->z;
        if(fabsf(u*dz-v*dx)>.65f || u*dx+v*dz<1 || u*dx+v*dz>1.34f)continue;
        if(above_vault_wall(g,spots+i))return;
        int tx=spots[i].x+SPAN*dx,tz=spots[i].z+SPAN*dz;
        if(!stone_land(g->area,tx,tz))return;
        for(int j=0;j<spot_count;j++)
            if(spots[j].x==tx && spots[j].z==tz && !collected(g,j))return;
        s->offset[n].x+=dx*SPAN;s->offset[n].z+=dz*SPAN;
        s->moving=i+1;s->dx=dx;s->dz=dz;
        s->left=SPAN;
        layout_stones(g);
        if(!s->user.species)g->sfx=SFX_STRENGTH;
        else {
            // Maintain one continuous shove while walking a row of tiles.
            FieldAssist *a=&g->assist;
            bool repeat=a->kind==ASSIST_PUSH && a->area==g->area && a->object==i &&
                        g->time>=a->contact && g->time-a->contact<1.19f;
            g->title_time=0;
            *a=(FieldAssist){.user=s->user,.kind=ASSIST_PUSH,.object=i,.area=g->area,
                .bearing=atan2f(dx,dz),.start=repeat?a->start:g->time,.yaw=repeat?a->yaw:g->yaw,
                .contact=g->time+(repeat?.22f:.47f)};
        }
        return;
    }
}
static void slide_stone(Game *g,float dt) {
    Strength *s=&g->strength;
    bool near=false;
    if(s->moving && !s->user.species) {
        int i=s->moving-1;
        float dx=field_rock_x(g,i)-g->x,dz=field_rock_z(g,i)-g->z;
        near=dx*dx+dz*dz<2.04f && dx*s->dx+dz*s->dz>=1;
    }
    s->brace=fminf(1,fmaxf(0,s->brace+dt*(near?12:-8)));
    if(!s->moving)return;
    if(s->user.species && s->left==SPAN) {
        if(g->time<g->assist.contact)return;
        g->assist.contact=g->time;
        g->sfx=SFX_STRENGTH;
    }
    s->left=fmaxf(0,s->left-dt*6.f);
    if(!s->left)s->moving=0;
}
