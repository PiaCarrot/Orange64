// The first three routes are a single undivided field. Each gate beyond
// them swaps only this grid, its texture directory and the resident actors.
// IslandWalker movement and event coordinates stay relative to their map.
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
    case DIST_SUNBURST:
        return z<shores[ROUTE53].z?ROUTE54:z>=shores[SUNBURST].z?SUNBURST:ROUTE53;
    case DIST_MANDARIN:
        return z<shores[ROUTE68_SOUTH].z?MILLSWEET:z>=shores[MANDARIN].z?MANDARIN:ROUTE68_SOUTH;
    case DIST_CRYSTAL:
        if(z<78)return x<112?CRYSTAL_1F:CRYSTAL_B1F;
        if(z<138)return CRYSTAL_GATE;
        return x<112?CRYSTAL_B2F:CRYSTAL_TREASURE;
    case DIST_PINKAN:
        return x>=shores[PINKAN].x?PINKAN:z<shores[ROUTE55].z?ROUTE55_COVE:ROUTE55;
    case DIST_FUKUHARA:return x<shores[FUKUHARA].x?ROUTE56_WEST:FUKUHARA;
    case DIST_KINNOW:return z<shores[ROUTE56_EAST].z?KINNOW:ROUTE56_EAST;
    case DIST_ROUTE57:return z<shores[ROUTE57].z?OVALE:ROUTE57;
    case DIST_GRAPEFRUITS:return GRAPEFRUITS;
    case DIST_NAVEL:return x<shores[ROUTE58_EAST].x?ROUTE58:x<shores[NAVEL].x?ROUTE58_EAST:NAVEL;
    case DIST_MORO:return z<shores[MORO].z?ROUTE59:MORO;
    case DIST_FUKUHARA_CAVE:
        if(z<56)return x<78?FUKUHARA_1F:x<140?FUKUHARA_TUNNEL:FUKUHARA_2F;
        return z>=152?FUKUHARA_B3F:x<96?FUKUHARA_B1F:FUKUHARA_B2F;
    case DIST_FUKUHARA_PAST:
        return x<94?FUKUHARA_PAST:FUKUHARA_2F_PAST;
    case DIST_MT_NAVEL:return z>=108?NAVEL_B1F:x<78?NAVEL_1F:NAVEL_2F;
    case DIST_NAVEL_GYM:return NAVEL_GYM;
    case DIST_VALENCIA:
        if(x<WEST && z>=ROUTE_Z)return HANGAR;
        return z<ROUTE_Z?NORTH:x<TOWN_X?ROUTE:VALENCIA;
    default:
        if(district<=DIST_NAVEL_GYM || district>=DISTRICTS)return -1;
        return shore_match(shores,AREAS,district,x,z);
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
// SaveDigWarp remembers the exterior door across indoor transfers. The
// reciprocal interior warp uses a byte each for the map and door number.
// Validate both directions before using an entry restored from a save.
const ShoreWarp *shore_dig_exit(unsigned area,uint16_t warp) {
    unsigned mouth=warp&255;
    int index=warp>>8;
    if(!index || area>=AREAS || mouth>=AREAS || shores[area].district!=shores[mouth].district)
        return NULL;
    switch(shores[area].district) {
    case DIST_CRYSTAL:case DIST_MT_NAVEL:break;
    case DIST_FUKUHARA_CAVE:
        // Celebi's upper chamber has no ladder to the basement network.
        if((area==FUKUHARA_2F)!=(mouth==FUKUHARA_2F))return NULL;
        break;
    default:return NULL; // Single exits need no saved state.
    }
    const ShoreWarp *exit=shore_exit(mouth,index);
    if(!exit)return NULL;
    int outside=shore_by_id(exit->to);
    if(outside<0 || cave_area(outside))return NULL;
    const ShoreWarp *entrance=shore_exit(outside,exit->index);
    return entrance && entrance->to==shores[mouth].map && entrance->index==index?exit:NULL;
}
uint16_t shore_dig_entry(const Game *g,unsigned area,unsigned index) {
    if(cave_area(g->area))
        return shore_dig_exit(area,g->dig_warp)?g->dig_warp:0;
    if(!index || index>255 || area>=AREAS)return 0;
    uint16_t warp=(index<<8)|area;
    const ShoreWarp *exit=shore_dig_exit(area,warp);
    return exit && exit->to==shores[g->area].map?warp:0;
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
    int area=shore_area(field_district,x,z);
    if(area<0)return 255;
    const ShoreArea *m=shores+area;
    if(!in_area(m,x,z))return 255;
    return m->blocks[((z-m->z)>>2)*(m->w>>2)+((x-m->x)>>2)];
}

const Building *shore_building(unsigned district,unsigned index) {
    if(district>=DISTRICTS || index>=(unsigned)shore_banks[district].count)return NULL;
    return &shore_banks[district].homes[index];
}
const Spot *shore_object(unsigned district,unsigned index,const ShoreEvent **event) {
    if(district>=DISTRICTS || index>=(unsigned)shore_banks[district].total)return NULL;
    const ShoreBank *s=&shore_banks[district];
    *event=&s->info[index];
    return &s->events[index];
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
// Consult the permanent quadrants here. Neither entering a passage nor
// looking for daylight should page out the district we launched from.
char shore_base(unsigned area,int x,int z) {
    if(area>=AREAS)return ' ';
    const ShoreArea *m=shores+area;
    return quadrant(m,x-m->x,z-m->z);
}

// Match the original map offsets without rounding the lateral part of a
// diagonal. The same translation is used by the sea charts and horizon.
static int coast_neighbor(int area,float *x,float *z) {
    if(area<PINKAN || area>ROUTE59 || in_area(shores+area,(int)*x,(int)*z))return -1;
    unsigned from=shores[area].district;
    for(int b=PINKAN;b<=ROUTE59;b++) {
        if(!coast_join(area,b))continue;
        unsigned to=shores[b].district;
        int dx=sea_origin_x(from)-sea_origin_x(to),dz=sea_origin_z(from)-sea_origin_z(to);
        // Determine ownership in the original precision. For instance,
        // 23.999998f + 112 rounds to 136, just *outside* Ovale. Keep
        // both axes inside the translated cell, including a diagonal.
        int u=(int)floorf(*x)+dx,v=(int)floorf(*z)+dz;
        if(in_area(shores+b,u,v)) {
            *x=fminf(*x+dx,u+.99998f);
            *z=fminf(*z+dz,v+.99998f);
            return b;
        }
    }
    return -1;
}
static char coast_walk(char t) {
    if(t=='i'||t=='j')return '~';
    if(t=='W'||t=='#'||t=='w'||t=='^'||t=='F'||t=='c'||t=='r'||t=='C')return '#';
    if(t=='o')return 'r';
    return t;
}
// Look one collision sample over the join for the player's radius. The
// actual district changes only when the centre crosses the boundary.
static char adjoining_cell(int area,int x,int z) {
    char t=' ';
    if(area==ROUTE54 && z==shores[ROUTE54].z-1)
        t=shore_base(MANDARIN,x-mandarin_dx(),z+mandarin_dz());
    else if(area==MANDARIN && z==shores[MANDARIN].z+shores[MANDARIN].d)
        t=shore_base(ROUTE54,x+mandarin_dx(),z-mandarin_dz());
    else if(area>=PINKAN && area<=ROUTE59) {
        float u=x,v=z;
        int peer=coast_neighbor(area,&u,&v);
        if(peer>=0)t=coast_walk(shore_base(peer,u,v));
    }
    // A rock in deep water is a physical obstacle on the approach too.
    return t=='#'?'o':t;
}
char dive_cell(int area,int col,int row) {
    if(area==ROUTE55 && (unsigned)col<52 && (unsigned)row<60)return dive_route[row][col];
    if(area==CRYSTAL_B2F && (unsigned)col<14 && (unsigned)row<16)return dive_cave[row][col];
    if(area==ROUTE56_WEST && (unsigned)col<40 && (unsigned)row<40) {
        // The source puts TM Brine in an enclosed one-cell trench. Leave
        // a notch on its west side so a swimmer can reach the actual ball.
        if(col==20 && row==35)return '=';
        return dive_west[row][col];
    }
    // The two submerged maps touch directly. Sample beyond the seam for
    // a mount's radius and for the walls visible on the opposite shore.
    if(area==GRAPEFRUITS && row<0 && row>=-28 && (unsigned)col<6)
        return dive_strait[row+28][col+4];
    if(area==ROUTE58 && row>=28 && row<44 && col>=4 && col<10)
        return dive_grape[row-28][col-4];
    if(area==GRAPEFRUITS && (unsigned)col<44 && (unsigned)row<16)return dive_grape[row][col];
    if(area==ROUTE58 && (unsigned)col<10 && (unsigned)row<28)return dive_strait[row][col];
    return '#';
}
bool dive_patch(int area,float x,float z) {
    if(area!=ROUTE55 && area!=CRYSTAL_B2F && area!=ROUTE56_WEST &&
       area!=GRAPEFRUITS && area!=ROUTE58)return false;
    const ShoreArea *m=shores+area;
    int u=(int)x-m->x,v=(int)z-m->z;
    if(quadrant(m,u,v)!='i')return false;
    // Route 56 also paints Dive tiles at the west border, over solid
    // scenery and disconnected pockets. Keep that stretch navigable by
    // Surf and offer a descent only over its two paired light wells.
    return area!=ROUTE56_WEST || dive_cell(area,u/SPAN,v/SPAN)=='j';
}

static void draw_island(const ShoreArea *m) {
    for(int z=0;z<m->d;z+=2) for(int x=0;x<m->w;x+=2) {
        char t=quadrant(m,x,z);
        bool rail=m==shores+PINKAN && (t=='t'||t=='T'||t=='V');
        // The hop mark is the upper lip. Only the adjacent wall forms
        // the drop. A return in the uphill direction meets a solid bank.
        int b=m->blocks[(z>>2)*(m->w>>2)+(x>>2)];
        // Route 68 ends at the camp for now. The two outer bays would
        // otherwise require sailing in from the missing north coast.
        // Cut a one-cell channel on each side of the central inlet.
        if(m==&shores[ROUTE68_SOUTH] && b==0x03 &&
           ((z==12 && (x==28 || x==30)) || (z==14 && (x==44 || x==46))))t='~';
        if(m==&shores[ROUTE55]) {
            // Keep the northern cove behind Dive. The return channel from
            // its beach must connect to the eastern surfacing patch.
            if(b==0x17 && z==8 && (x==80 || x==82))t='~';
        }
        // Keep the extra source collisions available through shore_base.
        // In the movement grid 's' and 'u' already mean sign and up wall.
        if(t=='s')t='.';
        if(t=='u'||t=='I')t='a';
        if(t=='r' || t=='C')t='#';
        if(m==shores+MORO && t=='~')t='#';
        // Closed seawall and the Showboat hull make the harbour a dry
        // walking route. Never turn its blank water into a Surf launch.
        if(m==shores+KINNOW && t=='#')t='H';
        if(t=='#') {
            // Model both faces of convex corners. The extra outside
            // quadrant joins the slopes. It has no walkable launch pad.
            char west=quadrant(m,x-2,z);
            if(drops_south(quadrant(m,x,z-2)))t='v';
            else if(west=='>' || west==']' || quadrant(m,x-2,z-2)==']')t='>';
            else if(quadrant(m,x+2,z)=='[' || quadrant(m,x+2,z-2)=='[')t='<';
            else if(!cave_area((int)(m-shores)) && b<=0x27 &&
                    !(m>=shores+ROUTE56_WEST && (b==0x0d || b==0x1f)))t='o';
            else if(field_district<=DIST_JUNGLE && (b==0x4b || b==0x4f))t=b==0x4b?'.':':';
        } else if(drops_south(t)||t=='>')t='.';
        else if(t=='^')t='u';
        else if(t=='F')t='#'; // Waterfall ascents cross the lip in one scripted movement.
        else if(t=='l')t='a';
        else if(t=='i'||t=='j')t='~';
        else if(t=='t'||t=='T'||t=='V')t='=';
        else if(t=='D'||t=='S'||t=='U'||t=='L'||t=='R')t='=';
        else if(t=='w')t='~';
        else if(t=='c')t='.';
        else if(t=='o')t='r'; // COLL_ROCK is land. COLL_WALL at sea is a reef.
        else if(t=='=' && b==0x3c && (field_district<=DIST_JUNGLE || m==&shores[ROUTE53]))t='|';
        // UP_WALL and DOWN_WALL describe the edge of a walkable square.
        // Keep the collision, but don't draw a strip of exposed soil on it.
        char under=t=='W'?'.':(t=='u'||t=='d')?(cavern_district(field_district)?'a':'.'):t;
        // Retain the waterfall collision while leaving space for the moving surface.
        if(m==&shores[MILLSWEET] && b==0x33)under='~';
        if(t=='h'||t=='p')t='~';
        int u=m->x+x,v=m->z+z;
        if(m==shores+GRAPEFRUITS && (t=='=' && (quadrant(m,x,z)=='t' ||
           quadrant(m,x,z)=='T' || quadrant(m,x,z)=='V')))under='~';
        if(m==shores+GRAPEFRUITS && t=='#' &&
           ((b>=0xc8 && b<=0xcc && u>=142 && u<=154 && v>=80 && v<=108) || b==0xe7 || b==0xd7 || b==0xdf || b==0xce || b==0xcf))under='~';
        if(m==shores+PINKAN) {
            // Keep the reserve's original obstacles and rail entrances,
            // but cut sea channels through the raised land around them.
            // The east pier starts farther north than its two neighbours.
            // Keep the inside corner by the tree on the original bank.
            bool inlet=(u>=178 && u<188 && v>=(u>=182?158:162) && v<168) ||
                       (u>=158 && u<170 && v>=150 && v<156) ||
                       (u>=158 && u<164 && v>=134 && v<144);
            if(rail)under='~';
            else if(inlet && (t=='#' || (t=='W' && v>=136 && v<144))) {
                t='#';under='~';
            }
        }
        if(m==shores+KINNOW) {
            if(t=='H')under='=';
            else if(t=='~')t=' ';
        }
        uint8_t q=layered(t,under);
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
        bool cave=cave_area(i);
        int border=cave?2:8;
        // Repeat the map attribute, even where the last playable block is
        // sand, a pond or a door. The connected neighbour is already drawn.
        int trees=i==ROUTE50 || i==ROUTE51 || i==JUNGLE || i==MANDARIN || i==MILLSWEET?0x01:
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
            if(i==MANDARIN && z>=m->d && (unsigned)(x-16)<shores[ROUTE54].w)continue;
            if(i==ROUTE54 && z<0)continue;
            char edge=trees?m->quadrants[trees][0]:
                      i>=ROUTE53 && !cave?'~':
                      i==ROUTE52 && z>=m->d?m->quadrants[0x01][0]:
                      quadrant(m,x<0?0:x>=m->w?m->w-1:x,z<0?0:z>=m->d?m->d-1:z);
            if(i==NAVEL && (x>=0 || z<0 || z>=m->d))edge='W';
            if(i==MORO && (z>=0 || x<0 || x>=m->w))edge='W';
            if(cave)tiles[v][u]='#';
            else if(edge=='W' || edge=='g' || edge=='.' || edge=='=' ||
                    edge=='#' || edge=='^' || edge=='U' || edge=='S')
                tiles[v][u]=layered('W','.');
        }
    }
    // Continue both the sandy bend and the grass leading out through
    // the bamboo. The surrounding forest stays solid all the way round.
    if(field_district==DIST_MIKAN)
        for(int v=0;v<CANE_NORTH_Z;v++)for(int u=CANE_NORTH_X-2;u<CANE_NORTH_X+2;u++)
            tiles[v][u]=v<CANE_NORTH_Z-2?'.':'=';
    if(field_district==DIST_THICKET)
        for(int v=CANE_SOUTH_Z;v<CANE_SOUTH_Z+4;v++)for(int u=CANE_SOUTH_X-14;u<CANE_SOUTH_X+2;u++)
            tiles[v][u]='=';
    // The rock shelf on Route 51 holds TM52. Its vertical faces are
    // walls on the handheld. Two shallow treads at the south tip give
    // the raised walk a way up in 3D, without moving the item.
    if(field_district==DIST_TANGELO)
        for(int z=66;z<68;z++)for(int x=166;x<170;x++)tiles[z][x]='r';
    // Obstacles occupy their placed footprints. The stone facade in the
    // block art is behind each door. Leave a complete tile of approach.
    for(int i=0;i<building_count;i++) {
        const Building *b=&buildings[i];
        // Eastern entrances are inset in the wall below the trail. The
        // stone arch must not stamp a second wall on the shelf above it.
        if(field_district>=DIST_FUKUHARA && b->style==CAVE_STYLE)continue;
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
        if(field_district==DIST_NAVEL && x>=shores[ROUTE58_EAST].x)continue;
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

#if defined(IW_PACKED_SHORES) && !defined(IW_STREAM_ROWS)
#include "tile_rows.h"
#include "../build/tile_rows.inc"
#endif
#include "strength.inc"

static void select_shore(unsigned id) {
    assert(id<DISTRICTS);
    field_district=id;
    const ShoreBank *bank=&shore_banks[id];
    buildings=bank->homes;building_count=bank->count;
    spots=bank->events;spot_count=bank->total;shore_events=bank->info;
    if(id==DIST_CRYSTAL) {
        memcpy(cave_spots,spots,bank->total*sizeof(Spot));
        spots=cave_spots;
    }
    next_cell=128;
    for(int i=0;i<128;i++)field_cells[i]=(FieldCell){i,i};
#ifdef IW_STREAM_ROWS
    overworld_collision(id,tiles,field_cells,&next_cell);
    return;
#elif defined(IW_PACKED_SHORES)
    tile_rows(tiles,field_cells,&next_cell,shore_rows+shore_at[id]);
    return;
#endif
    if(!id)home_tiles();else district_tiles();
}
void shore_switch(Game *g,unsigned id) {
    if(id>=DISTRICTS)id=DIST_VALENCIA;
    if(g->district!=id) {
        g->gym_colors=g->gym_pair=0;
        g->gym_time=g->gym_badge=0;
        g->strength=(Strength){0};
        g->stored[g->district]=g->taken&~shore_banks[g->district].rocks;
        g->taken=g->stored[id];
        g->district=id;
        g->peer_hidden=g->hidden=0;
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
    g->peer_hidden=g->hidden=g->taken=0;
    g->visited=(FieldVisits){0};
    g->dig_warp=0;
    g->gym_colors=g->gym_pair=0;
    g->gym_time=g->gym_badge=0;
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
    // Mandarin's southern forest has a four-block inset for Route 54.
    // Carry the continuous X offset, including sub-tile motion, both ways.
    const ShoreArea *m=&shores[MANDARIN],*s=&shores[ROUTE54];
    if(g->area==ROUTE54 && dz<0 && z+dz<s->z) {
        x=x+dx-mandarin_dx();
        // Adding 164 can round a very small crossing back onto the far edge.
        z=fminf(m->z+m->d-.00003f,z+dz+mandarin_dz());area=MANDARIN;
    } else if(g->area==MANDARIN && dz>0 && z+dz>=m->z+m->d &&
              x+dx>=m->x+16 && x+dx<m->x+16+s->w) {
        x=x+dx+mandarin_dx();z=z+dz-mandarin_dz();area=ROUTE54;
    }
    // The original two adjacent warps describe the width of one path.
    // Carry the full motion, including the fractional last step, across.
    if(g->area==MIKAN && dz<0 && z+dz<CANE_NORTH_Z && fabsf(x+dx-CANE_NORTH_X)<2) {
        x+=dx+CANE_SHIFT_X;
        z=fminf(CANE_SOUTH_Z-.00003f,z+dz+CANE_SHIFT_Z);
        area=THICKET;
    } else if(g->area==THICKET && dz>0 && z+dz>=CANE_SOUTH_Z && fabsf(x+dx-CANE_SOUTH_X)<2) {
        x+=dx-CANE_SHIFT_X;
        z=z+dz-CANE_SHIFT_Z;
        area=MIKAN;
    }
    if(area<0 && eastern_shore(g->district)) {
        x+=dx;z+=dz;
        area=coast_neighbor(g->area,&x,&z);
        if(area<0) {x=g->x;z=g->z;}
    }
    *to_x=x;*to_z=z;
    return area;
}
bool shore_edge(Game *g,float dx,float dz) {
    if(g->hop>0 || g->crossing || !(dx || dz))return false;
    float x,z;
    int area=shore_landing(g,dx,dz,&x,&z);
    if(area<0)return false;
    // Check both sides of the player's footprint while we still have
    // access to the bank we are leaving. A diagonal can't cut the corner.
    bool outer=eastern_shore(g->district);
    bool paired=mandarin_link(g->district),bamboo=bamboo_link(area);
    if(outer) {
        float sx=g->x+dx,sz=g->z+dz;
        const ShoreArea *m=&shores[g->area];
        if(!clear(g,fminf(m->x+m->w-.001f,fmaxf(m->x,sx)),
                    fminf(m->z+m->d-.001f,fmaxf(m->z,sz))))return false;
    }
    if((paired || bamboo) && !clear(g,g->x+dx,g->z))return false;
    char dest=area==NORTH?cover(((int)x-WEST)/2,(int)z/2):quadrant(&shores[area],(int)x-shores[area].x,(int)z-shores[area].z);
    if(outer)dest=coast_walk(dest);
    if((g->shore_lock && !g->sailing && dest=='~') || solid(dest) || dest=='c' || dest=='w' || dest=='^')return false;
    unsigned old=g->district;
    uint64_t old_hidden=g->hidden,old_peer=g->peer_hidden;
    shore_switch(g,shores[area].district);
    bool blocked=solid(tile(x,z));
    if(outer || bamboo) {
        int original=g->area;
        float sx=g->x,sz=g->z;
        g->area=area;g->x=x;g->z=z;
        if(!clear(g,x,z))blocked=true;
        g->area=original;g->x=sx;g->z=sz;
    }
    if(blocked) {
        shore_switch(g,old);
        g->hidden=old_hidden;g->peer_hidden=old_peer;
        g->crossing=false;
        return false;
    }
    g->area=g->selection=area;
    if(paired || outer || bamboo) {
        float move_x=x-(g->x+dx),move_z=z-(g->z+dz);
        for(unsigned j=0;j<g->print_count && j<PRINT_COUNT;j++) {
            g->prints[j].x+=move_x;g->prints[j].z+=move_z;
        }
        for(int j=0;j<WAKE_COUNT;j++) {
            g->wake[j].x+=move_x;g->wake[j].z+=move_z;
        }
    } else {
        g->trainer_time=0;
        g->wake_count=g->print_count=0;
        for(int j=0;j<WAKE_COUNT;j++)g->wake[j].time=-1;
    }
    field_visit(&g->visited,area);
    g->x=x;g->z=z;
    char under=tile(x,z);
    g->sailing=under=='~' || (under==',' && g->sailing && g->mount.kind==RIDE_SURF);
    g->nearby=g->dialog=g->effect=-1;
    g->shadows_taken=0;
    g->title_time=LOCATION_SECONDS;
    weather_rules(g,true);
    return true;
}
