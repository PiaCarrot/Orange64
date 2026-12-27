// The physical edge ends after the last border block. Extend the same
// forest behind it with a rolling, closed forest floor and three staggered
// rows of crowns. No collision cells, houses or actors beyond the gate.
typedef struct {
    uint8_t district,x,z,length;
    int8_t nx,nz;
    uint8_t bamboo; // Extent along this edge from the starting coordinate.
} Treeline;
static const Treeline treelines[]={
    // $01 forest. Tangelo's east and south coast stay open.
    {DIST_TANGELO,68,8,44,0,-1,0}, {DIST_TANGELO,68,8,108,-1,0,0},
    {DIST_TANGELO,112,8,28,1,0,0}, {DIST_TANGELO,112,36,80,0,-1,0},
    {DIST_TANGELO,192,36,80,1,0,0},{DIST_TANGELO,176,116,16,0,1,0},
    {DIST_JUNGLE,76,64,80,0,-1,0},{DIST_JUNGLE,76,144,80,0,1,0},
    {DIST_JUNGLE,76,64,80,-1,0,0},{DIST_JUNGLE,156,64,80,1,0,0},
    // The $c8 groves continue beyond Mikan and the ranch. Across the
    // southern gate of Route 52 is the other half of Tangelo Jungle.
    {DIST_MIKAN,96,8,72,0,-1,72},{DIST_MIKAN,168,8,68,1,0,36},
    {DIST_MIKAN,96,8,20,-1,0,20},{DIST_MIKAN,96,68,8,-1,0,0},{DIST_MIKAN,148,76,20,0,1,0},
    {DIST_MIKAN,56,28,40,0,-1,40},{DIST_MIKAN,56,28,40,-1,0,12},
    {DIST_MIKAN,56,68,40,0,1,0},{DIST_MIKAN,96,204,52,0,1,0},
    {DIST_THICKET,84,76,60,0,-1,60},{DIST_THICKET,84,136,60,0,1,60},
    {DIST_THICKET,84,76,60,-1,0,60},{DIST_THICKET,144,76,60,1,0,60},
};

static Pt tree_bank(const Treeline *e,int u,int row) {
    int ix=e->nz?1:0,iz=1-ix;
    int x=e->x+ix*u,z=e->z+iz*u;
    // The first bank used to run across both bamboo gates. Start it
    // beyond the copy of the opposite trail in each field. Offset the
    // shared vertices of all three rows so adjoining strips stay closed.
    if(e->district==DIST_MIKAN && e->nz<0 && z==CANE_NORTH_Z &&
       x>=CANE_NORTH_X-2 && x<=CANE_NORTH_X+6)z-=8;
    if(e->district==DIST_THICKET && e->nz>0 && z==CANE_SOUTH_Z &&
       x>=CANE_SOUTH_X-14 && x<=CANE_SOUTH_X+2)z+=4;
    int distance=(int[]){0,9,22,42}[row];
    float y;
    if(!row)y=field_district?fmaxf(.025f,ground_y(x,z)-.22f):.025f;
    else {
        unsigned h=seed(x,z+47*row);
        y=(float[]){0,1.8f,4.9f,8.2f}[row]+(float)(h&15)*.109f*row;
        // Round off both ends of Route 51's southeast headland so the
        // hillside dips into the sea when viewed from Route 49 North.
        if(e->district==DIST_TANGELO && e->nz>0) {
            distance=row*5;
            if(!u)x+=row;
            if(row==2)y*=.5f;
            if(!u || u>=e->length+8 || row==3)y=-.37f;
        }
        if(e->district==DIST_TANGELO && e->x==192 && u>e->length)y=-.37f;
    }
    if(!field_district) {x-=64;z-=116;}
    return P(x+distance*e->nx,y,z+distance*e->nz);
}

// A boundary strip is static except for the camera-facing crowns. On
// expanded hardware retain its floor and both seeded tree placements.
// The largest district is Mikan, with 63 eight-unit strips in each row.
enum { FOREST_SEGMENTS=64 };
typedef struct {
    float x,z,mid_x,mid_z,mid_y;
} ForestBounds;
typedef struct {
    T3DVertPacked turf[2];
    ForestBounds bounds;
    float base;
    struct {float x,z,high;unsigned seed;} tree[2];
    uint8_t count;
} ForestBank;
static ForestBank *banks,*forest_memory;
static ForestBounds *border_bounds;
static unsigned bounds_count;
static void init_banks(void) {
    // Route 51 can be drawn in either district's coordinate system.
    // Keep both strips across a turn instead of rebuilding all crowns.
    forest_memory=memalign(16,2*3*FOREST_SEGMENTS*sizeof(*banks));
}

// A strip's bounds also stay valid while it is outside the frustum.
// With 4 MiB, keep as many bounds as fit after the local props and
// reef cache. Uncached rows still use exactly the same clipping test.
static void reset_border(void *room,unsigned bytes) {
    if(forest_memory) {
        static int owner[2]={-1,-1};
        unsigned slot=field_district==DIST_TANGELO;
        banks=forest_memory+slot*3*FOREST_SEGMENTS;
        if(owner[slot]==(int)field_district)return;
        owner[slot]=field_district;
        for(int i=0;i<3*FOREST_SEGMENTS;i++) {
            banks[i].count=UINT8_MAX;
            banks[i].bounds.mid_y=0;
        }
        return;
    }
    border_bounds=room;
    bounds_count=bytes/sizeof(*border_bounds);
    if(bounds_count>3*FOREST_SEGMENTS)bounds_count=3*FOREST_SEGMENTS;
    memset(room,0,bounds_count*sizeof(*border_bounds));
}

#include "headlands.inc"

static void tree_border(void) {
    draw_headlands();
    // Keep Route 51's southeast corner in view on either side of the
    // crossing. This end of the channel uses the north/south offset
    // from intercoast.inc. Seed the same positions in Route 51 space.
    bool peer=field_district==DIST_VALENCIA;
    if(field_district>DIST_THICKET || (peer && game->area!=NORTH))return;
    int tx=peer?64:0,tz=peer?116:0;
    float bend=peer?channel_bend:0;
    int total=0;
    float far2=long_view()?120.f*120.f:84.f*84.f;
    for(unsigned i=0;i<sizeof(treelines)/sizeof(*treelines);i++) {
        const Treeline *e=treelines+i;
        if(peer) {
            if(e->district!=DIST_TANGELO)continue;
        } else if(e->district!=field_district)continue;
        // The 8-unit return between the ranch and Route 52 must fit
        // exactly. Stop the south bank of Route 51 at North's open sea.
        bool corner=e->length==8;
        int first=corner || (e->district==DIST_TANGELO && e->nz>0)?0:-8;
        int end=e->length+(corner?0:8);
        int start=total;
        total+=(end-first+7)/8;
        assert(total<=FOREST_SEGMENTS);
        if(peer && !long_view() && e->x<176)continue;
        float depth=(e->x-tx-eye_x)*e->nx+(e->z-tz+bend-eye_z)*e->nz;
        bool headland=e->district==DIST_TANGELO && e->x>=176;
        bool open=long_view()?headland:peer;
        if(depth>field_limit-3 || (!open && depth< -19))continue;
        // Don't bring the forest behind a different, already visible shore.
        if(!open && (game->x+tx-e->x)*e->nx+(game->z+tz-bend-e->z)*e->nz>1)continue;
        for(int j=first;j<end;j+=8,start++) {
            bool cane=e->bamboo && (e->bamboo==e->length || j+4<e->bamboo);
            int material=cane?CANE_LINE:TREELINE;
            for(int row=1;row<=3;row++) {
                unsigned index=3*start+row-1;
                ForestBank scratch;
                ForestBank *c=banks?banks+index:&scratch;
                ForestBounds *q=!banks && index<bounds_count?border_bounds+index:&c->bounds;
                // Even at the submerged tip, mid_y is at least 1.63.
                bool fresh=(!banks && index>=bounds_count) || q->mid_y==0;
                Pt a,b,l;
                if(fresh) {
                    a=tree_bank(e,j,row);b=tree_bank(e,j+8,row);
                    l=tree_bank(e,j,row-1);
                    q->x=.5f*(a.x+b.x);q->z=.5f*(a.z+b.z);
                    q->mid_x=.5f*(q->x+l.x);q->mid_z=.5f*(q->z+l.z);
                    q->mid_y=a.y+2;
                }
                float u=q->x-eye_x,v=q->z+bend-eye_z;
                if(u*u+v*v>far2)break;
                if(!in_view(q->mid_x,q->mid_y,q->mid_z+bend,10+row*2))continue;
                if(!banks || c->count==UINT8_MAX) {
                    if(!fresh) {
                        a=tree_bank(e,j,row);b=tree_bank(e,j+8,row);
                        l=tree_bank(e,j,row-1);
                    }
                    Pt r=tree_bank(e,j+8,row-1);
                    Color shade_top=row==1?0x719969:row==2?0x63885e:0x4f7b5f;
                    quad_vertices(c->turf,0,0,16,16,a,b,r,l,shade_top,shade(shade_top,191));
                    c->base=fminf(a.y,b.y)-1.76f;
                    c->count=a.y+b.y>0?2:0;
                    for(int k=0;k<c->count;k++) {
                        unsigned h=seed((int)q->x+tx+7*k,(int)q->z+tz);
                        float mix=.2f+.50f*k+.008f*(h&15);
                        float shift=((int)((h>>6)&7)-3)*.4f;
                        c->tree[k].x=a.x+(b.x-a.x)*mix+shift*e->nx;
                        c->tree[k].z=a.z+(b.z-a.z)*mix+shift*e->nz;
                        c->tree[k].high=a.y+(b.y-a.y)*mix+row*1.14f+4.27f+.21f*((h>>12)&15);
                        c->tree[k].seed=h;
                    }
                }
                T3DVertPacked *floor=next_quad(0);
                memcpy(floor,c->turf,sizeof(c->turf));
                if(bend)for(int j=0;j<4;j++)t3d_vertbuffer_get_pos(floor,j)[2]+=(int)(bend*SCALE);
                float radius=2.88f+.67f*row;
                for(int k=0;k<c->count;k++) {
                    float x=c->tree[k].x,z=c->tree[k].z+bend,high=c->tree[k].high;
                    // Fold the outer crown into the hill beyond the fog
                    // line. Tall, fully fogged tips must not snap onto
                    // the painted mountain silhouette in one frame.
                    if(long_view() && row>1) {
                        float dx=x-eye_x,dz=z-eye_z;
                        high+=(c->base-high)*ease(dx*dx+dz*dz,88*88,102*102);
                        if(high<c->base+.24f)continue;
                    }
                    if(!in_view(x,high-3,z,radius+2))continue;
                    if((x-eye_x)*(x-eye_x)+(z-eye_z)*(z-eye_z)<26)continue;
                    unsigned h=c->tree[k].seed;
                    Color color=(Color[]){0xe4f693,0xd6edac,0xe8eca8,0xbde5a3}[(h>>17)&3];
                    crown_quad(material,(h>>22)&1,x,z,high,c->base,radius,color,0x85a88b);
                }
            }
        }
    }
}
