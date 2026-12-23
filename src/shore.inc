// The first three routes are a single undivided field. Each gate beyond
// them swaps only this grid, its texture directory and the resident actors.
// IslandWalker movement and event coordinates stay relative to their map.
static inline bool in_area(const ShoreArea *a,int x,int z) {
    return (unsigned)(x-a->x)<a->w && (unsigned)(z-a->z)<a->d;
}

int shore_area(unsigned district,int x,int z) {
    switch(district) {
    case DIST_TANGELO:
        return z>=shores[TANGELO].z ? TANGELO :
               x>=shores[ROUTE51].x ? ROUTE51 : ROUTE50;
    case DIST_JUNGLE:return JUNGLE;
    case DIST_MIKAN:
        if (z>=shores[ROUTE52].z) return ROUTE52;
        return x<shores[MIKAN].x ? RANCH : MIKAN;
    case DIST_THICKET:return THICKET;
    case DIST_CAVE:return ALTERING_CAVE;
    default:
        if(x<WEST && z>=ROUTE_Z)return HANGAR;
        return z<ROUTE_Z?NORTH:x<TOWN_X?ROUTE:VALENCIA;
    }
}
int shore_by_id(uint16_t id) {
    if(id) for(int i=0;i<AREAS;i++)if(shores[i].map==id)return i;
    return -1;
}

const ShoreWarp *shore_exit(unsigned area,int index) {
    return area<AREAS && index>0 && index<=shores[area].exits ?
           &shores[area].warps[index-1] : NULL;
}
const ShoreWarp *shore_gate(int area,int x,int z) {
    if((unsigned)area>=AREAS)return NULL;
    const ShoreArea *m=&shores[area];
    if(!in_area(m,x,z))return NULL;
    for(unsigned i=0;i<m->exits;i++) {
        const ShoreWarp *e=&m->warps[i];
        if((x-m->x)/2==e->x && (z-m->z)/2==e->z)return e;
    }
    return NULL;
}

int shore_find(int area,int type,int index) {
    if(shore_events)for(int i=0;i<spot_count;i++)
        if(shore_events[i].area==area && (type<0 || spots[i].type==type) &&
           shore_events[i].index==index)return i;
    return -1;
}

static int shore_block(int x,int z) {
    const ShoreArea *m=&shores[shore_area(field_district,x,z)];
    if(!in_area(m,x,z))return 255;
    return m->blocks[((z-m->z)>>2)*(m->w>>2)+((x-m->x)>>2)];
}

int shore_count(int district) {
    return (unsigned)district<DISTRICTS?shore_banks[district].total:0;
}
uint64_t shore_allowed(int district) {
    int n=shore_count(district);
    return n==64?UINT64_MAX:(UINT64_C(1)<<n)-1;
}
int shore_total(void) {
    int found=0;
    for(int b=0;b<DISTRICTS;b++) {
        const ShoreBank *bank=&shore_banks[b];
        for(int i=0;i<bank->total;i++) {
            int t=bank->events[i].type;
            found+=t>=SHELL && t<=DIG;
        }
    }
    return found;
}
uint64_t shore_berries(int district) {
    return (unsigned)district<DISTRICTS?shore_banks[district].berries:0;
}
uint64_t shore_objects(const Game *g,int district) {
    return district==g->district?g->taken:g->stored[district];
}
void shore_day(Game *g) {
    for(int b=0;b<DISTRICTS;b++) {
        uint64_t *p=b==g->district?&g->taken:&g->stored[b];
        uint64_t fruit=*p&shore_banks[b].berries;
        *p&=~fruit;
        while(fruit && g->found>0) {g->found--;fruit&=fruit-1;}
    }
}

static char quadrant(const ShoreArea *m,int x,int z) {
    if((unsigned)x>=m->w || (unsigned)z>=m->d)return ' ';
    int block=m->blocks[(z>>2)*(m->w>>2)+(x>>2)];
    return m->quadrants[block][(z&2)+((x&2)>>1)];
}
static void draw_island(const ShoreArea *m) {
    for(int z=0;z<m->d;z+=2) for(int x=0;x<m->w;x+=2) {
        char t=quadrant(m,x,z);
        // The hop mark is the upper lip. Only the adjacent wall forms
        // the drop. A return in the uphill direction meets a solid bank.
        int b=m->blocks[(z>>2)*(m->w>>2)+(x>>2)];
        if(t=='#') {
            if(quadrant(m,x,z-2)=='v')t='v';
            else if(quadrant(m,x-2,z)=='>')t='>';
            else if(field_district!=DIST_CAVE && b<=0x27)t='o';
            else if(field_district<=DIST_JUNGLE && (b==0x4b || b==0x4f))t=b==0x4b?'.':':';
        } else if(t=='v'||t=='>')t='.';
        else if(t=='^')t='u';
        else if(t=='D'||t=='S'||t=='U'||t=='L'||t=='R')t='=';
        else if(t=='w')t='~';
        else if(t=='c')t='.';
        else if(t=='o')t='r'; // COLL_ROCK is land. COLL_WALL at sea is a reef.
        else if(t=='=' && field_district<=DIST_JUNGLE && b==0x3c)t='|';
        char under=t=='W'?'.':t=='u'?(field_district==DIST_CAVE?'a':'r'):t;
        if(t=='h'||t=='p')t='~';
        uint8_t q=layered(t,under);
        int u=m->x+x,v=m->z+z;
        tiles[v][u]=tiles[v][u+1]=tiles[v+1][u]=tiles[v+1][u+1]=q;
    }
}

static void district_tiles(void) {
    memset(tiles,' ',sizeof(tiles));
    for(int i=TANGELO;i<AREAS;i++)
        if(shores[i].district==field_district)draw_island(&shores[i]);
    // The unconnected forest edges extend beyond the playable block grid.
    // Leave the sea itself clear. This also hides the room behind a gate.
    for(int i=TANGELO;i<AREAS;i++) {
        const ShoreArea *m=&shores[i];
        if(m->district!=field_district)continue;
        bool cave=i==ALTERING_CAVE;
        int border=cave?2:8;
        // Repeat the map attribute, even where the last playable block is
        // sand, a pond or a door. The connected neighbour is already drawn.
        int trees=i==ROUTE50 || i==ROUTE51 || i==JUNGLE?0x01:
                  i==MIKAN || i==RANCH || i==THICKET?0xc8:0;
        for(int z=-border;z<m->d+border;z++) for(int x=-border;x<m->w+border;x++) {
            int u=m->x+x,v=m->z+z;
            if((unsigned)u>=WIDTH || (unsigned)v>=HEIGHT || tile(u,v)!=' ')continue;
            // Only the first 16 blocks of Route 51's south edge connect
            // to North. Keep the same channel clear east of Tangelo.
            if(field_district==DIST_TANGELO && v>=shores[TANGELO].z &&
               (unsigned)(u-shores[ROUTE51].x)<shores[NORTH].w)continue;
            // A single row of physical crowns suffices on the far side of
            // the sea. The three distant rows continue in tree_border().
            if(i==ROUTE51 && (x>=m->w+4 || z>=m->d+4))continue;
            // Route 52 uses a water border, except that its wooded south
            // bank continues behind the gate leading into Tangelo Jungle.
            char edge=trees?m->quadrants[trees][0]:
                      i==ROUTE52 && z>=m->d?m->quadrants[0x01][0]:
                      quadrant(m,x<0?0:x>=m->w?m->w-1:x,z<0?0:z>=m->d?m->d-1:z);
            if(cave)tiles[v][u]='#';
            else if(edge=='W' || edge=='g' || edge=='.' || edge=='=' ||
                    edge=='#' || edge=='^' || edge=='U' || edge=='S')
                tiles[v][u]=layered('W','.');
        }
    }
    // The rock shelf on Route 51 holds TM52. Its vertical faces are
    // walls on the handheld. Two shallow treads at the south tip give
    // the raised walk a way up in 3D, without moving the item.
    if(field_district==DIST_TANGELO)
        for(int z=66;z<68;z++)for(int x=166;x<170;x++)tiles[z][x]='r';
    // Obstacles occupy their placed footprints. The stone facade in the
    // block art is behind each door. Leave a complete tile of approach.
    for(int i=0;i<building_count;i++) {
        const Building *b=&buildings[i];
        for(int v=b->z;v<b->z+b->d;v++)for(int u=b->x;u<b->x+b->w;u++)
            tiles[v][u]='H';
        for(int v=b->z-1;v<=b->z+b->d;v++)for(int u=b->x-1;u<=b->x+b->w;u++) {
            if(tile(u,v)=='#' && !((u|v)&1)) {
                // Do not generate an extra cliff through a house wall.
                if(tile(u+1,v)=='H'||tile(u,v+1)=='H'||tile(u+1,v+1)=='H')
                    tiles[v][u]=layered('#','.');
            }
        }
    }
    for(int i=0;i<spot_count;i++) {
        const Spot *s=&spots[i];
        if(s->type==DOOR) {
            for(int v=s->z-1;v<=s->z;v++) for(int u=s->x-1;u<=s->x;u++)tiles[v][u]='=';
        } else if(s->type==BERRY || s->type==SIGN) {
            char under=tile(s->x,s->z);
            if(under=='#'||under=='W') {
                for(int v=s->z-1;v<=s->z;v++)for(int u=s->x-1;u<=s->x;u++)
                    if(tile(u,v)!='H')tiles[v][u]='.';
            }
            place(s->x,s->z,s->type==BERRY?'b':'s');
        }
        obstacle(s,true);
    }
    crowns();
    // Alternate palm and broadleaf crowns along beaches and narrow
    // jungle trails. Both share the same impassable understory.
    int palms=0;
    for(int z=2;z<HEIGHT-2;z++)for(int x=2;x<WIDTH-2;x++) {
        if(tile(x,z)!='K')continue;
        unsigned h=(x*33191u+z*127u)*16777619u;
        bool shore=false;
        for(int j=-4;j<=4;j+=2)for(int i=-4;i<=4;i+=2) {
            char t=tile(x+i,z+j);
            if(t==':' || t=='~' || t==',')shore=true;
        }
        if(palms<78 && ((shore && (h&7)<6) || (h>>8&15)==0)) {
            place(x,z,'P');palms++;
        }
    }
}

#ifdef IW_PACKED_SHORES
#include "tile_rows.h"
#include "../build/tile_rows.inc"
#endif
static void select_shore(unsigned id) {
    assert(id<DISTRICTS);
    field_district=id;
    const ShoreBank *bank=&shore_banks[id];
    buildings=bank->homes;building_count=bank->count;
    spots=bank->events;spot_count=bank->total;shore_events=bank->info;
    next_cell=128;
    for(int i=0;i<128;i++)field_cells[i]=(FieldCell){i,i};
#ifdef IW_PACKED_SHORES
    tile_rows(tiles,field_cells,&next_cell,shore_rows+shore_at[id]);
    return;
#endif
    if(!id)home_tiles();else district_tiles();
}
void shore_switch(Game *g,unsigned id) {
    if(id>=DISTRICTS)id=DIST_VALENCIA;
    if(g->district!=id) {
        g->stored[g->district]=g->taken&~shore_banks[g->district].rocks;
        g->taken=g->stored[id];
        g->district=id;
        g->hidden=0;
        g->crossing=true;
    }
    shore_bind(g);
}
// The binoculars can hold a remote bank while a message has the
// controls. Restore all live collision and event tables on dismissal.
void shore_bind(const Game *g) {
    if(field_district!=g->district)select_shore(g->district);
    field_restore_obstacles(g);
}
void shore_reset(Game *g) {
    if(field_district!=DIST_VALENCIA)select_shore(DIST_VALENCIA);
    g->district=DIST_VALENCIA;
    g->hidden=g->taken=0;
    g->visited=0;
    memset(g->stored,0,sizeof(g->stored));
}

// Two edges connect the new district to Route 49 North. The source
// aligns Tangelo's east bank a block above Route 49 North. The northern
// connection has no offset. Preserve Orange's speed and orbit at the seam.
int shore_landing(const Game *g,float dx,float dz,float *to_x,float *to_z) {
    float x=g->x,z=g->z;
    int area=-1;
    const ShoreArea *t=&shores[TANGELO],*r=&shores[ROUTE51];
    if(g->area==NORTH && dx<0 && x+dx<WEST+.225f && z<t->d-4) {
        x=t->x+t->w-.58f;z+=t->z+4;area=TANGELO;
    } else if(g->area==NORTH && dz<0 && z+dz<.225f && x<WEST+shores[NORTH].w) {
        x+=r->x-WEST;z=r->z+r->d-.58f;area=ROUTE51;
    } else if(g->area==TANGELO && dx>0 && x+dx>t->x+t->w-.225f && z>=t->z+4) {
        x=WEST+.58f;z-=t->z+4;area=NORTH;
    } else if(g->area==ROUTE51 && dz>0 && z+dz>r->z+r->d-.225f && x<r->x+shores[NORTH].w) {
        x-=r->x-WEST;z=.58f;area=NORTH;
    }
    *to_x=x;*to_z=z;
    return area;
}
bool shore_edge(Game *g,float dx,float dz) {
    if(g->hop>0 || g->crossing || !(dx || dz))return false;
    float x,z;
    int area=shore_landing(g,dx,dz,&x,&z);
    if(area<0)return false;
    char dest=area==NORTH?cover(((int)x-WEST)/2,(int)z/2):quadrant(&shores[area],(int)x-shores[area].x,(int)z-shores[area].z);
    if((g->shore_lock && !g->sailing && dest=='~') || solid(dest) || dest=='c' || dest=='w' || dest=='^')return false;
    unsigned old=g->district;
    shore_switch(g,shores[area].district);
    if(solid(tile(x,z))) {shore_switch(g,old);g->crossing=false;return false;}
    g->area=g->selection=area;
    g->trainer_time=0;
    g->visited|=1u<<area;
    g->x=x;g->z=z;
    char under=tile(x,z);
    g->sailing=under=='~' || (under==',' && g->sailing && g->mount.kind==RIDE_SURF);
    g->nearby=g->dialog=g->effect=-1;
    g->wake_count=g->print_count=0;
    g->shadows_taken=0;
    g->title_time=LOCATION_SECONDS;
    g->sound=OPEN;
    weather_rules(g,true);
    return true;
}
