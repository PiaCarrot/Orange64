#include "scene.h"
#include "mikan.h"
#include "challengers.h"
#include "trainers.h"
#include "monsters.h"
#include "ball_colors.h"
#include "light.h"
#include "atlas.h"
#include "houses.h"
#include "departure.h"
#include "overworld.h"
#include "scenery.h"
#include <t3d/t3d.h>
#include <math.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

// Values derived from the animation clock can exceed the fast range of
// newlib's trigonometric functions in a few minutes. Reduce to the nearest
// quadrant in double precision, keeping the phase of the original float.
static inline float wave_sin(float angle) {
    int q=(int)(angle*.63661977236758f+(angle<0?-.5f:.5f));
    float x=(float)((double)angle-q*1.57079632679489661923);
    float y=q&1?cosf(x):sinf(x);
    return q&2?-y:y;
}

// Geometry is specified in movement tiles. Seven fixed-point fractional bits
// keep small props crisp without overflowing the RSP's signed coordinates.
typedef struct {float x,y,z;} Pt;
typedef uint32_t Color;
#define P(a,b,c) ((Pt){(a),(b),(c)})
#define RING 2048
#define BATCH 64
#ifndef IW_COUNT_FILL
#define IW_COUNT_FILL(i) ((void)0)
#endif
_Static_assert(RING*16<=STAGE_RING_BYTES,"stage vertex ring overlaps pose keys");
static T3DViewport viewport;
static T3DVertPacked *vtx;
static int cursor, count, index_count;
static uint8_t indices[6*BATCH];
static const Game *game;
static float cs,sn,ct,st,focus_x,focus_z,clock_s,cam_dist;
enum {origin_x=WIDTH/2,origin_z=HEIGHT/2};
static float eye_x,eye_y,eye_z,y_base;
static const FieldWeather *sky_weather;
static bool sky_battle;
static uint16_t *weather_ground(void);
static int sector_count;
#define VIEW_TAN .510f
#define ASPECT (4.f/3.f)
#define FAR_DRAW 68.f
#define WIDE_DRAW 96.f
// Indoor, battle and cinematic views keep their own sight lines.
static float field_limit=FAR_DRAW;
static inline bool long_view(void) {return field_limit>FAR_DRAW;}
static const float dx[8]={1,.7071f,0,-.7071f,-1,-.7071f,0,.7071f};
static const float dz[8]={0,.7071f,1,.7071f,0,-.7071f,-1,-.7071f};

static inline Color shade(Color c,unsigned a) {
    return ((((c&0xff00ff)*a)>>8)&0xff00ff) | ((((c&0x00ff00)*a)>>8)&0x00ff00);
}


// Group textured quads by TMEM page to avoid per-tile material switches.
enum { BASALT=ATLAS_BORDER, TROPICAL, WOOD, TREELINE, VORTEX, FAR_BASALT, CANE_LINE, CANE_BOW, SPRING_INK, INDOOR_BASE, PAGES=INDOOR_BASE+INDOOR_PAGES, CHUNKS=48, PER_CHUNK=BATCH/4 };
typedef struct {
    T3DVertPacked vertices[BATCH/2];
    int next,quads;
} __attribute__((aligned(16))) Textured;
static Textured textured[CHUNKS];
static int first[PAGES],used;
static void draw_materials(void);

static inline void put_corner(T3DVertPacked *dst,int i,Pt p,Color c,int s,int t) {
    int16_t *pos=t3d_vertbuffer_get_pos(dst,i);
    pos[0]=(int)((p.x-origin_x)*SCALE+32768.5f)-32768;
    pos[1]=(int)((p.y+y_base)*SCALE+32768.5f)-32768;
    pos[2]=(int)((p.z-origin_z)*SCALE+32768.5f)-32768;
    *t3d_vertbuffer_get_color(dst,i)=(c<<8)|255;
    int16_t *uv=t3d_vertbuffer_get_uv(dst,i);
    uv[0]=s;uv[1]=t;
}

static inline void quad_vertices(T3DVertPacked *dst,int u,int v,int w,int h,
                                 Pt a,Pt b,Pt c,Pt d,Color hi,Color lo) {
    int l=u*32+8,r=(u+w-1)*32+8,t=v*32+8,bot=(v+h-1)*32+8;
    put_corner(dst,0,b,hi,r,t);
    put_corner(dst,1,c,lo,r,bot);
    put_corner(dst,2,a,hi,l,t);
    put_corner(dst,3,d,lo,l,bot);
}

static T3DVertPacked *next_quad(int page) {
    assert((unsigned)page<PAGES);
    int j=first[page];
    if(j<0 || textured[j].quads==PER_CHUNK) {
        if (used==CHUNKS) {
            draw_materials();
            // The RSP may still be reading these vertices.
            rspq_wait();
            used=0;
            for (int i=0;i<PAGES;i++) first[i]=-1;
            rdpq_mode_alphacompare(0);
            light_ink(light.stone,light.ambient);
            light_solid();
            t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
        }
        j=used++;
        textured[j].next=first[page];
        textured[j].quads=0;
        first[page]=j;
    }
    Textured *chunk=&textured[j];
    return chunk->vertices+2*(PER_CHUNK-++chunk->quads);
}
static void tex(int page,int u,int v,int w,int h,Pt a,Pt b,Pt c,Pt d,Color hi,Color lo) {
    quad_vertices(next_quad(page),u,v,w,h,a,b,c,d,hi,lo);
}

static inline T3DVertPacked *chunk_base(Textured *chunk) {
    return chunk->vertices+2*(PER_CHUNK-chunk->quads);
}

static void submit(void) {
    if (!count) return;
    int n=(count+1)&~1;
    T3DVertPacked *base=&vtx[cursor/2];
    data_cache_hit_writeback(base,n*16);
    t3d_vert_load(base,0,n);
    if (!index_count) t3d_quad_draw_unindexed(0,n/4);
    else for (int i=0;i<index_count;i+=3)
        t3d_tri_draw(indices[i],indices[i+1],indices[i+2]);
    t3d_tri_sync();
    cursor+=n;
    // Even the densest forest is safe. Wait before recycling live DMA data.
    if (cursor+BATCH>RING) {rspq_wait(); cursor=0;}
    count=index_count=0;
}
// Skinned people draw after the opaque pass. Append to its ring until it
// wraps, leaving one complete block for foliage in front of the player.
// A wrap is the only point at which the RSP must release the old vertices.
void *scene_actor_vertices(unsigned n) {
    assert(!count && n && n<=BATCH && !(n&1));
    if(cursor+n+BATCH>RING) {rspq_wait();cursor=0;}
    T3DVertPacked *buffer=&vtx[cursor/2];
    cursor+=n;
    return buffer;
}
static inline void vertex(Pt p, Color c) {
    int i=cursor+count++;
    int16_t *pos=t3d_vertbuffer_get_pos(vtx,i);
    pos[0]=(int)((p.x-origin_x)*SCALE+32768.5f)-32768;
    pos[1]=(int)((p.y+y_base)*SCALE+32768.5f)-32768;
    pos[2]=(int)((p.z-origin_z)*SCALE+32768.5f)-32768;
    *t3d_vertbuffer_get_color(vtx,i)=(c<<8)|255;
}
static inline void face(int a,int b,int c) {
    assert(index_count+3<=6*BATCH);
    indices[index_count++]=a;indices[index_count++]=b;indices[index_count++]=c;
}
static void tri(Pt a,Pt b,Pt c, Color col) {
    if (count>BATCH-3) submit();
    face(count,count+1,count+2);
    vertex(a,col);vertex(b,col);vertex(c,col);
}

// The stage submits immutable spans alongside the current frame's quads.
static uint16_t arena_pages;
static void arena_submit(int page);
#include "reef_strip.inc"
#include "bath_art.inc"

static void draw_materials(void) {
    float base=y_base;y_base=0;
    submit();
    light_texture(true);
    rdpq_mode_filter(FILTER_BILINEAR);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    uint16_t *rooms=NULL;
    for (int page=0;page<PAGES;page++) {
        bool resident=page<16 && (arena_pages&(1u<<page));
        if (first[page]<0 && !resident) continue;
        if (page==9 || page==12 || page==13 || (page>=TROPICAL && page!=FAR_BASALT)) light_ink(light.leaf,light.leaf_shade);
        else light_ink(light.stone,light.ambient);
        rdpq_mode_alphacompare((page==9 || page==12 || page==13 || page>=BASALT)?112:0);
        if(page==SPRING_INK) {
            rdpq_mode_tlut(TLUT_RGBA16);
            rdpq_tex_upload_tlut((uint16_t *)spring_ink,0,16);
            surface_t img=surface_make_linear((void *)(spring_ink+16),FMT_CI4,64,32);
            rdpq_tex_upload(TILE0,&img,NULL);
        } else if(page>=INDOOR_BASE) {
            // Interior batches come last. Load all their 16-color banks once.
            if(!rooms) {
                rooms=indoor_pages();
                rdpq_mode_tlut(TLUT_RGBA16);
                rdpq_tex_upload_tlut(rooms,0,INDOOR_PALETTES);
            }
            int bank=page-INDOOR_BASE;
            uint8_t *data=(uint8_t *)(rooms+INDOOR_PALETTES)+bank*INDOOR_PAGE_BYTES;
            surface_t img=surface_make_linear(data,FMT_CI4,INDOOR_PAGE_WIDTH,INDOOR_PAGE_HEIGHT);
            rdpq_tex_upload(TILE0,&img,&(rdpq_texparms_t){.palette=bank});
        } else atlas_upload(page==FAR_BASALT?BASALT:page==CANE_LINE?ATLAS_CANE_LINE:page==CANE_BOW?ATLAS_BAMBOO:page,NULL);
        for (int j=first[page];j>=0;j=textured[j].next) {
            int n=textured[j].quads;
            T3DVertPacked *dst=chunk_base(&textured[j]);
            data_cache_hit_writeback(dst,n*64);
            if(page==FAR_BASALT) {shoal_draw(dst,n);continue;}
            t3d_vert_load(dst,0,n*4);
            t3d_quad_draw_unindexed(0,n);
            t3d_tri_sync();
        }
        if(resident)arena_submit(page);
    }
    arena_pages=0;
    atlas_end();
    y_base=base;
}
static void gradient(Pt a,Pt b,Pt c,Pt d,Color top,Color bottom) {
    if (count>BATCH-4) submit();
    face(count,count+1,count+2);face(count,count+2,count+3);
    vertex(a,top);vertex(b,top);vertex(c,bottom);vertex(d,bottom);
}
static inline void quad(Pt a,Pt b,Pt c,Pt d,Color color) {
    gradient(a,b,c,d,color,color);
}
static void floor_rect(float x,float y,float z,float w,float d,Color c) {
    quad(P(x,y,z),P(x+w,y,z),P(x+w,y,z+d),P(x,y,z+d),c);
}
static void wall(float x,float y,float z,float w,float h,Color c) {
    quad(P(x,y,z),P(x+w,y,z),P(x+w,y+h,z),P(x,y+h,z),c);
}
static void box(float x,float y,float z,float w,float h,float d,Color c) {
    // draw top and camera-facing sides
    float f=z+(focus_z+cs*ct*cam_dist>z+d*.5f?d:0);
    float s=x+(focus_x+sn*ct*cam_dist>x+w*.5f?w:0);
    floor_rect(x,y+h,z,w,d,c);
    wall(x,y,f,w,h,shade(c,224));
    quad(P(s,y,z),P(s,y,z+d),P(s,y+h,z+d),P(s,y+h,z),shade(c,177));
}
static void disc(float x,float y,float z,float w,float d,Color c) {
    if (count>BATCH-8) submit();
    int k=count;
    for (int i=0;i<8;i++) vertex(P(x+dx[i]*w,y,z+dz[i]*d),c);
    for (int i=1;i<7;i++) face(k,k+i,k+i+1);
}
static void gem(float x,float y,float z,float w,float h,float d, Color c) {
    // Faceted rocks, clipped hedges, fruit and flower heads.
    Pt top=P(x-.12f*w,y+h,z);
    for (int i=0;i<8;i+=2) {
        int j=(i+2)&7;
        tri(P(x+dx[i]*w,y,z+dz[i]*d),P(x+dx[j]*w,y,z+dz[j]*d),top,
            shade(c,(unsigned[]){208,254,226,172}[i/2]));
    }
}

// The same camera basis is used for sector traversal and per-prop clipping.
static inline bool in_frustum(float x,float y,float z,float radius,float tangent) {
    float u=x-eye_x, v=z-eye_z;
    float ahead=-u*sn-v*cs, dy=y-eye_y;
    float depth=ahead*ct-dy*st;
    return depth>-radius && depth<field_limit+radius &&
           fabsf(u*cs-v*sn)<depth*(tangent*ASPECT)+radius*1.24f &&
           fabsf(ahead*st+dy*ct)<depth*tangent+radius*1.18f;
}
static bool in_view(float x,float y,float z,float radius) {
    return in_frustum(x,y,z,radius,VIEW_TAN);
}
// A person's silhouette is much narrower than a sphere through the
// crown and feet. Project the upright cylinder onto each clipping plane
// so outfits outside the shot need no pose calculation or transfer.
static bool cast_visible(float x,float y,float z,float lens) {
    const float radius=.79f,height=1.10f;
    float u=x-eye_x,v=z-eye_z,h=y+height-eye_y;
    float ahead=-u*sn-v*cs,depth=ahead*ct-h*st;
    if(depth< -1.4f || depth>FAR_DRAW+1.4f)return false;
    float side=u*cs-v*sn,ty=ahead*st+h*ct;
    float span=depth*lens;
    if(fabsf(side)>span*ASPECT+1.25f*radius+height*fabsf(st*lens*ASPECT))return false;
    if(ty>span+radius*fabsf(st-ct*lens)+height*fabsf(ct+st*lens))return false;
    return -ty<=span+radius*fabsf(st+ct*lens)+height*fabsf(ct-st*lens);
}
static bool visible(float x,float z,float radius) {
    return in_view(x,ground_y(x,z)+.6f*radius,z,radius);
}

#include "mikan.inc"

static float field_height(float x,float z) {
    float deck=spring_deck(x,z);
    if(deck>=0)return deck;
    char t=ground_at((int)x,(int)z);
    return wet(t)?0:t=='|'?.42f:ground_y(x,z);
}

// The jump starts and ends on real ground. Follow the chord between
// those points so neither the camera nor Orange snaps down the rock face.
static float jump_floor(const Game *g) {
    float t=1-g->hop;
    float x=g->x-t*g->hop_x,z=g->z-t*g->hop_z;
    float high=field_height(x,z);
    float low=field_height(x+g->hop_x,z+g->hop_z);
    return high+(low-high)*t;
}
static float player_height(const Game *g) {
    return g->hop ? jump_floor(g)+3.28f*g->hop*(1-g->hop) : field_height(g->x,g->z);
}

// Shared corners make a continuous rock shelf. End points pull in slightly,
// leaving a chamfer around the coves instead of a line of separate cubes.

// Ledge corners are deterministic. Cache a local patch for camera
// clearance and mesh construction, avoiding a full island of spare points.
// Tangelo's stalls, rails and flower boxes use their neighboring wall
// quadrants. A compact lookup keeps those inquiries on the same shore
// as the mesh during a distant draw, without changing player collision.
static const uint8_t (*far_walls)[WIDTH/2];
static int yard_wall(int x,int z) {
    if(!far_walls)return cliff(x,z)?block_at(x,z):-1;
    if((unsigned)x>=WIDTH || (unsigned)z>=HEIGHT)return -1;
    int code=far_walls[z/2][x/2];
    return code?code:-1;
}

static inline bool terrace(int x,int z) {
    return (field_district==DIST_TANGELO || far_walls) &&
           ((x>=148 && x<184 && z>=36 && z<76) || (x>=76 && x<112 && z>=8 && z<116));
}
static Pt make_crest(int x,int z) {
    unsigned h=seed(x-WEST,z);
    float offset_x=0,offset_z=0;
    float rise=0;
    for(int j=-2;j<=0;j+=2) for(int i=-2;i<=0;i+=2) {
        int b=yard_wall(x+i,z+j);
        if(b<0)continue;
        offset_x+=i+1;offset_z+=j+1;
        float amount=field_district==DIST_CAVE?6.76f:(b>=0x54 && b<=0x5e)?2.37f:1.79f;
        if((field_district==DIST_THICKET || field_district==DIST_TANGELO || far_walls) && b==0x9b)
            amount=.65f;
        else if(terrace(x+i,z+j))amount=b==0x61?1.76f:.22f;
        else if(!field_district && !far_walls && b>=0x70 && b<=0x7a)amount=1.20f;
        rise=fmaxf(rise,amount);
    }
    rise*=.73f+.38f*((h>>2)&31)/31.f;
    float u=x+offset_x*.172f+(.019f*((int)((h>>13)&15)-7));
    float v=z+offset_z*.172f+(.019f*((int)((h>>18)&15)-7));
    return P(u,ground_y(x,z)+rise,v);
}

static Pt crest(int x,int z) {
    typedef struct { Pt p; int key; } Corner;
    static Corner corners[16][16];
    Corner *c=&corners[(z>>1)&15][(x>>1)&15];
    int key=1+(far_walls?DIST_TANGELO:field_district)*16384+(z>>1)*(WIDTH/2+1)+(x>>1);
    if (c->key!=key) {
        c->p=make_crest(x,z);
        c->key=key;
    }
    return c->p;
}

static inline float ease(float value,float low,float high);
#include "cavern.inc"
#include "towns.inc"

static void bluff(int x,int z) {
    if(field_district==DIST_CAVE) {cavern_wall(x,z);return;}
    int b=block_at(x,z);
    const Outcrop *rock=outcrop(x,z);
    if(rock) {
        if(x==rock->x+(rock->w==12?4:0) && z==rock->z)basalt_cluster(rock);
        return;
    }
    if(town_map()) {town_block(x,z,b);return;}
    if((b>=0x70 && b<=0x7a) || b==0xc0 || b==0x69) {yard_scarp(x,z,b);return;}
    if(b==0x61) {yard_rock(x,z,true);return;}
    if(b==0x45 || b==0x47) {
        y_base=ground_y(x+1,z+1);
        box(x+.12f,-.12f,z+.83f,.22f,1.13f,.22f,0xb77141);
        box(x,.38f,z+.89f,2,.23f,.1f,0xe7b876);
        box(x,.759f,z+.89f,2,.136f,.1f,0xeaad62);
        return;
    }
    Pt a[4]={crest(x,z),crest(x+2,z),crest(x+2,z+2),crest(x,z+2)};
    int u[4]={x,x+2,x+2,x},v[4]={z,z,z+2,z+2};
    for(int i=0;i<4;i++) {
        if(cliff(x+2*dx[(i*2+6)&7],z+2*dz[(i*2+6)&7])) continue;
        int j=(i+1)&3;
        Pt side_a=P(u[i],ground_y(u[i],v[i])-.29f,v[i]);
        Pt side_b=P(u[j],ground_y(u[j],v[j])-.29f,v[j]);
        Color c=(Color[]){0xb6a597,0xae8d89,0xffebc8,0xfae6c6}[i];
        tex(14,((x+z)&2)*16,0,32,32,a[i],a[j],side_b,side_a,c,shade(c,155));
    }
    Color c=field_district==DIST_CAVE?0x615071:0xbdd8ce;
    tex(0,0,0,16,16,a[0],a[1],a[2],a[3],shade(c,226),c);
}
// Understory geometry is static, just like the stone and grass banks.
// Bake the root height and tangent of each fan once. A few split leaves
// lean out over it, breaking the straight lines of the imported tiles.
static void fern(int x,int z,int nx,int nz) {
    unsigned h=seed(x-WEST,z);
    bool edge=nx || nz;
    if(!((edge && ((x+z)%2 || (h&7)<2)) || (x%4==1 && z%4==1)))return;
    float u=x+.5f,v=z+.5f,y=ground_y(u,v);
    float k=.87f+((h>>5)&7)*.083f;
    float angle=edge?atan2f(-nx,nz):(h>>10&7)*.8f;
    angle+=((int)(h>>21&15)-7)*.062f;
    Color tint=(Color[]){0xffefb3,0xe2ffa9,0xe7ffeb,0xfffcd8}[h&3];
    // The longest axis follows the wood edge. A second, lower fan fills
    // the gaps where two clumps meet around a bend or a steep root.
    int fans=!edge || (h>>15&3)==0?2:1;
    for(int j=0;j<fans;j++,angle+=1.45f) {
        float span=1.28f*k;
        float a=cosf(angle)*span,b=sinf(angle)*span;
        float l=ground_y(u-a*.69f,v-b*.69f),r=ground_y(u+a*.69f,v+b*.69f);
        float height=k*(j?.72f:1);
        tex(TROPICAL,32,0,32,32,P(u-a,l+height,v-b),P(u+a,r+height,v+b),
            P(u+a,r-.22f,v+b),P(u-a,l-.22f,v-b),tint,0x638d78);
    }
    if(!edge || (h>>11&7)>2)return;
    for(int j=0;j<4;j++) {
        int i=(h/16+3*j)&7;
        float reach=(.97f-.154f*j)*k;
        float tip=y+(.64f+.27f*j+.035f*((h>>(8+j))&7))*k;
        float a=u+dx[i]*reach,b=v+dz[i]*reach;
        float p=dz[i]*.37f*k,q=-dx[i]*.37f*k;
        tex(TROPICAL,0,0,32,32,P(a-p,tip,b-q),P(a+p,tip,b+q),
            P(u+.7f*p,y-.05f,v+.7f*q),P(u-.7f*p,y-.05f,v-.7f*q),tint,0x5f957c);
    }
}

static void bracken(int x,int z) {
    char t=tile(x,z);
    if(t!='W' && t!='K')return;
    int nx=0,nz=0;
    for(int j=0;j<8;j+=2) {
        int u=dx[j],v=dz[j];
        char other=tile(x+u,z+v);
        if(!forest(other) && other!='#' && other!=' ' && other!='H') {nx+=u;nz+=v;}
    }
    fern(x,z,nx,nz);
}

// Solid ledges never change. Pack them into aligned, sector-local batches
// once instead of rebuilding every face and looking up its four tiles.
typedef struct {uint16_t start,count;} LedgeBatch;
typedef struct {
    LedgeBatch batch[ROWS][COLS][3];
    uint32_t tag[ROWS][COLS];
} LedgeMap;
static LedgeMap ordinary,*ledge_map=&ordinary;

// The short per-sector lists in sight.bin cover static shared scenery.
// Local walls still use the full tile scan on their own side.
enum { EDGE_ROOTS=2048, LOCAL_EDGE=0x8000 };
typedef struct {uint8_t x,z,shape,direction;} EdgeRoot;
typedef struct {
    uint16_t start[COLS*ROWS+1];
    EdgeRoot roots[EDGE_ROOTS];
} EdgeList;
_Static_assert(sizeof(EdgeList)==9760,"tools/shore_views.py edge index");
typedef struct {uint8_t x,z,kind,y;} PeerRoot;
typedef struct {
    uint16_t row[ROWS+1];
    uint8_t pad[8];
    PeerRoot root[192];
} PeerFringe;
_Static_assert(sizeof(PeerFringe)==832,"tools/shore_views.py outer roots");
// A 16-unit square can contain a whole row of crowns. The two
// channels are static, so retain one index for each side on 8 MiB.
enum { GROVE_W=(WIDTH+15)/16, GROVE_H=(HEIGHT+15)/16 };
typedef struct {
    T3DVertPacked leaves[8];
    float z;
    uint8_t owner;
} Fronds;
typedef struct {
    PeerRoot p;
    unsigned seed;
    uint16_t next,frond;
} BankRoot;
typedef struct {
    BankRoot root[512+192];
    Fronds palms[SCENERY_PALMS];
    uint16_t head[GROVE_H][GROVE_W];
    bool ready;
} BankGrid;
enum { INLET_COLS=19, INLET_ROWS=18 };
typedef struct {
    uint8_t dense[INLET_ROWS][INLET_COLS];
    uint8_t tone[4*INLET_ROWS+1][4*INLET_COLS+1];
    uint8_t pad[5];
} InletWater;
_Static_assert(sizeof(InletWater)==5968,"tools/shore_views.py common shallows");
typedef struct {
    EdgeList index[2];
    PeerFringe fringe;
    InletWater inlet[2];
    uint8_t walls[HEIGHT/2][WIDTH/2];
    LedgeMap other;
    T3DMat4FP shift[5] __attribute__((aligned(16)));
    struct {uint8_t u,v,offset;bool fronds;} view[COLS*ROWS];
    unsigned count;
    BankGrid grid[2];
} BankDetail;
static BankDetail *banks_detail;
static LedgeMap *opposite_ledge;

// Only the front of the island can be in the frustum. A fixed-size cache
// keeps the ledge geometry budget independent of the size of each forest.
// Stamps use virtual quad addresses so a wrap invalidates only overwritten
// sectors. A completely empty sector keeps a permanent tag.
enum { LEDGE_CAP=1792 };
// On 4 MiB the current shoreline index can share the tail of this
// cache. The other districts still get all the space for their cliffs.
enum { COAST_CAP=LEDGE_CAP-(sizeof(EdgeList)+63)/64 };
static union {
    T3DVertPacked all[LEDGE_CAP*2];
    struct {T3DVertPacked mesh[COAST_CAP*2];EdgeList list;} coast;
} cliff_store __attribute__((aligned(16)));
_Static_assert(sizeof(cliff_store.coast)<=sizeof(cliff_store.all),"Ledge storage");
static T3DVertPacked *bluff_mesh=cliff_store.all;
static const EdgeList *local_edges;
static unsigned ledge_room=LEDGE_CAP;
static uint32_t ledge_head;
static int ledge_quads;

static void load_edges(pi_addr_t base,bool wide) {
    if(!banks_detail) {
        uint32_t end[4] __attribute__((aligned(16)));
        data_cache_hit_invalidate(end,sizeof(end));
        dma_read(end,base+dfs_rom_size("sight.bin")-sizeof(end),sizeof(end));
        unsigned extra=sizeof(PeerFringe)+2*sizeof(InletWater);
        if(end[0]!=0x49574531 || end[2]!=sizeof(EdgeList) || end[3]!=extra)return;
        if(!wide) {
            EdgeList *dst=&cliff_store.coast.list;
            data_cache_hit_invalidate(dst,sizeof(*dst));
            dma_read(dst,base+end[1]+field_district*sizeof(*dst),sizeof(*dst));
            bluff_mesh=cliff_store.coast.mesh;
            ledge_room=COAST_CAP;
            local_edges=dst;
            return;
        }
        banks_detail=memalign(16,sizeof(*banks_detail));
        if(!banks_detail)return;
        unsigned size=sizeof(banks_detail->index)+extra;
        data_cache_hit_invalidate(banks_detail,size);
        dma_read(banks_detail,base+end[1],size);
        memset(banks_detail->walls,0,sizeof(banks_detail->walls));
        memset(banks_detail->grid,0,sizeof(banks_detail->grid));
        const EdgeList *town=&banks_detail->index[DIST_TANGELO];
        unsigned count=town->start[COLS*ROWS];
        assert(count<=EDGE_ROOTS);
        for(unsigned i=0;i<count;i++) {
            const EdgeRoot *e=&town->roots[i];
            if(!e->shape)continue;
            // Shelf neighbors share the same elevation and edge rules.
            banks_detail->walls[e->z/2][e->x/2]=e->shape==1?0x61:e->shape==2?0x58:e->direction;
        }
        banks_detail->count=0;
        opposite_ledge=&banks_detail->other;
    }
    // The offset changes by one block at the unwalkable corner. All
    // ordinary ledges stay in their own district coordinate system so
    // they can become local without another geometry build.
    float side=field_district?SCALE:-SCALE;
    for(int k=0;k<=4;k++) {
        float delta[]={64*side,0,(116+k)*side};
        t3d_mat4fp_identity(&banks_detail->shift[k]);
        t3d_mat4fp_set_pos(&banks_detail->shift[k],delta);
    }
    data_cache_hit_writeback(banks_detail->shift,sizeof(banks_detail->shift));
}

static void pack_ledge(LedgeMap *map,int slot,int x,int z) {
    int page=slot==2?TROPICAL:slot?14:0;
    LedgeBatch *b=&map->batch[z][x][slot];
    b->start=ledge_quads;
    for(int j=first[page];j>=0;j=textured[j].next) {
        int n=textured[j].quads;
        memcpy(&bluff_mesh[2*ledge_quads],chunk_base(&textured[j]),n*64);
        ledge_quads+=n;
    }
    b->count=ledge_quads-b->start;
}



// The headland is a single piece of terrain. Join its outer grid edge to
// the water with a turf lip, an uneven sandstone face and a darker base.
// Neighbours compute identical corners, even across streaming boundaries.
static Pt bluff_vertex(int x,int z,float *out_x,float *out_z) {
    float nx=0,nz=0; int water=0;
    for (int i=-1;i<=1;i+=2) for (int j=-1;j<=1;j+=2) {
        if (wet(ground_at(x+i,z+j))) {nx+=i;nz+=j;water++;}
    }
    if (out_x) {*out_x=nx;*out_z=nz;}
    // Ease the stair steps where a curved bay crosses the square grid.
    float shift=water==1?.56f:water==3?-.31f:0;
    return P(x+shift*nx,vertex_y(x,z),z+shift*nz);
}
typedef struct {Pt top,lip,rock,foot;} CliffEdge;
static CliffEdge coast_edge(int x,int z) {
    unsigned h=seed(x-WEST,z);
    float nx,nz;
    Pt top=bluff_vertex(x,z,&nx,&nz);
    if (!on_bluff(x,z)) { top.x=x; top.z=z; nx=nz=0; }
    float y=top.y,r=.164f+.012f*(h&7);
    // Pin all three skirt rings at the low-water ends of the headland.
    float taper=fminf(1.f,fmaxf(0.f,(y-.14f)*.66f));
    nx*=taper;nz*=taper;
    float s=.096f+.038f*((h>>3)&7),k=.14f+.055f*((h>>6)&7);
    float chip=.048f*((int)((h>>12)&7)-3)*taper;
    return (CliffEdge){
        top,P(top.x+nx*r,y-.18f*taper+chip,top.z+nz*r),
        P(top.x+nx*s+nz*chip,y*(.40f+chip),top.z+nz*s-nx*chip),
        P(top.x+nx*k,-.46f,top.z+nz*k)
    };
}
static void sea_cliff(int x,int z) {
    if (wet(ground_at(x,z))) return;
    int u[4]={x,x+2,x+2,x},v[4]={z,z,z+2,z+2};
    for(int i=0;i<4;i++) {
        int j=(i+1)&3;
        if(!wet(ground_at(x+2*dx[(i*2+6)&7],z+2*dz[(i*2+6)&7]))) continue;
        CliffEdge a=coast_edge(u[i],v[i]),b=coast_edge(u[j],v[j]);
        unsigned h=seed(u[i]-WEST,v[i]);
        Color sun=(Color[]){0xadbbdf,0xffe7c5,0xfff6d2,0x979dd9}[i];
        sun=shade(sun,166+(h%90));
        int s=((h>>6)%4)*16;
        tex(14,s,0,16,7,a.top,b.top,b.lip,a.lip,0xfffac8,0xaaba80);
        tex(14,s,8,16,24,a.lip,b.lip,b.rock,a.rock,sun,shade(sun,202));
        tex(14,s,13,16,19,a.rock,b.rock,b.foot,a.foot,shade(sun,199),0x465685);
    }
}
static void init_ledges(void) {
    static unsigned previous=DISTRICTS;
    if(opposite_ledge && previous<=DIST_TANGELO && field_district<=DIST_TANGELO &&
       previous!=field_district && ledge_head<UINT32_MAX-65536) {
        LedgeMap *swap=ledge_map;
        ledge_map=opposite_ledge;
        opposite_ledge=swap;
        // Some sectors were only partially drawn across the channel.
        // They need their individual walls on this side of the water.
        const EdgeList *list=&banks_detail->index[field_district];
        for(int v=0;v<ROWS;v++)for(int u=0;u<COLS;u++)
            if(list->start[v*COLS+u]&LOCAL_EDGE)ledge_map->tag[v][u]=0;
    } else {
        ledge_head=1;
        memset(ledge_map->tag,0,sizeof(ledge_map->tag));
        if(opposite_ledge)memset(opposite_ledge->tag,0,sizeof(opposite_ledge->tag));
    }
    previous=field_district;
}

static bool ledge_cached(const LedgeMap *map,int x,int z) {
    uint32_t stamp=map->tag[z][x];
    return stamp && (stamp==UINT32_MAX || ledge_head-stamp<=ledge_room);
}

static void cache_ledge(LedgeMap *map,int i,int j) {
    used=0;
    first[0]=first[14]=first[TROPICAL]=-1;
    bool peer=map==opposite_ledge;
    const EdgeList *list=banks_detail && field_district<=DIST_TANGELO?
        &banks_detail->index[field_district^peer]:local_edges;
    int cell=j*COLS+i;
    bool scan=!list || (!peer && (list->start[cell]&LOCAL_EDGE));
    if(scan)for(int v=0;v<8;v+=2) for(int u=0;u<8;u+=2) {
        int x=8*i+u,z=8*j+v;
        if(cliff(x,z) && !fence(x,z))bluff(x,z);
        if(on_bluff(x,z) || (!field_district && x==ROUTE_X && z>=160 && z<=174))sea_cliff(x,z);
    }
    if(list) {
        unsigned end=list->start[cell+1]&~LOCAL_EDGE;
        assert(end<=EDGE_ROOTS);
        for(unsigned k=list->start[cell]&~LOCAL_EDGE;k<end;k++) {
            const EdgeRoot *e=&list->roots[k];
            int d=e->direction;
            if(!e->shape)fern(e->x,e->z,d%3-1,d/3-1);
            else if(!scan) {
                if(e->shape==1)yard_rock(e->x,e->z,true);
                else if(e->shape==2)shelf_face(e->x,e->z,d);
                else town_block(e->x,e->z,d);
            }
        }
    } else {
        for(int v=0;v<8;v++)for(int u=0;u<8;u++)bracken(8*i+u,8*j+v);
    }
    int n=0;
    for(int k=0;k<used;k++)n+=textured[k].quads;
    assert((unsigned)n<=ledge_room);
    unsigned at=(ledge_head-1)%ledge_room;
    if(at+n>ledge_room) {ledge_head+=ledge_room-at;at=0;}
    ledge_quads=at;
    for(int slot=0;slot<3;slot++)pack_ledge(map,slot,i,j);
    assert(ledge_quads==(int)at+n);
    map->tag[j][i]=n?ledge_head:UINT32_MAX;
    if(n)data_cache_hit_writeback(&bluff_mesh[at*2],n*64);
    ledge_head+=n;
    used=0;
    first[0]=first[14]=first[TROPICAL]=-1;
}


static inline float ease(float value,float low,float high) {
    float t=(value-low)/(high-low);
    if(t<=0) return 0;
    if(t>=1) return 1;
    return t*t*(3-2*t);
}

// Static fronds share the ledge batches. At the forest perimeter the
// camera can pass directly through a leaf without touching its tree.
// Fold just the offending quads back to their roots in the per-frame
// vertex ring. The source mesh, collision and far border stay intact.
static T3DVertPacked *near_fronds(T3DVertPacked *src,int n) {
    T3DVertPacked *dst=NULL;
    for(int j=0;j<n;j++) {
        T3DVertPacked *q=src+2*j;
        const int16_t *a=t3d_vertbuffer_get_pos(q,0);
        const int16_t *b=t3d_vertbuffer_get_pos(q,2);
        float x=(a[0]+b[0])*(.5f/SCALE)+origin_x-eye_x;
        float z=(a[2]+b[2])*(.5f/SCALE)+origin_z-eye_z;
        float y=fmaxf(0,eye_y-fmaxf(a[1],b[1])/SCALE);
        float d=x*x+z*z+y*y;
        if(d>31)continue;
        // The high side of a jungle bank can put the fronds between
        // the lens and Orange even when the centre is several units out.
        float forward=-(x*sn+z*cs),side=fabsf(x*cs-z*sn);
        float block=(1-ease(side,1.35f,2.65f))*(1-ease(y-forward*st,.55f,1.65f))*
                    ease(cam_dist-forward,.1f,1.4f)*(1-ease(d,20.f,31.f));
        float k=ease(d,4.15f,10.0f)*(1-block);
        if(!dst) {
            assert(!count && cursor+4*n<=RING);
            dst=&vtx[cursor/2];
            memcpy(dst,src,64*n);
        }
        for(int corner=0;corner<=2;corner+=2) {
            int16_t *tip=t3d_vertbuffer_get_pos(dst+2*j,corner);
            const int16_t *root=t3d_vertbuffer_get_pos(dst+2*j,corner+1);
            for(int m=0;m<3;m++)tip[m]=root[m]+(tip[m]-root[m])*k;
        }
    }
    if(!dst)return src;
    data_cache_hit_writeback(dst,64*n);
    cursor+=4*n;
    return dst;
}

static void prepare_far_bank(void) {
    if(!banks_detail || !banks_detail->count)return;
    if(!overworld_ground(true)) {banks_detail->count=0;return;}
    if(field_district==DIST_VALENCIA)far_walls=banks_detail->walls;
    for(unsigned i=0;i<banks_detail->count;i++) {
        int x=banks_detail->view[i].u,z=banks_detail->view[i].v;
        if(!ledge_cached(opposite_ledge,x,z))cache_ledge(opposite_ledge,x,z);
    }
    far_walls=NULL;
    overworld_ground(false);
}

static void draw_far_bank(int slot,bool active) {
    if(!banks_detail || !banks_detail->count || (!slot && field_district))return;
    if(!slot)active=false;
    int offset=-1;
    for(unsigned i=0;i<banks_detail->count;i++) {
        int x=banks_detail->view[i].u,z=banks_detail->view[i].v;
        if(slot==2 && !banks_detail->view[i].fronds)continue;
        const LedgeBatch *b=&opposite_ledge->batch[z][x][slot];
        if(!b->count || !ledge_cached(opposite_ledge,x,z))continue;
        if(!active) {
            if(slot==2) {
                light_texture(true);
                light_ink(light.leaf,light.leaf_shade);
                rdpq_mode_alphacompare(112);
            }
            if(!slot) {
                light_texture(true);
                rdpq_mode_alphacompare(112);
                yard_material();
            } else atlas_upload(slot==2?TROPICAL:14,NULL);
            active=true;
        }
        if(offset!=banks_detail->view[i].offset) {
            if(offset>=0)t3d_matrix_pop(1);
            offset=banks_detail->view[i].offset;
            t3d_matrix_push(&banks_detail->shift[offset]);
        }
        for(int k=0;k<b->count;k+=16) {
            int n=b->count-k;
            if(n>16)n=16;
            t3d_vert_load(&bluff_mesh[2*(b->start+k)],0,n*4);
            t3d_quad_draw_unindexed(0,n);
            t3d_tri_sync();
        }
    }
    if(offset>=0)t3d_matrix_pop(1);
    if(!slot && active) {
        rdpq_mode_alphacompare(0);
        light_texture(false);
    }
}

static void draw_ledges(void) {
    submit();
    light_ink(light.stone,light.ambient);
    light_texture(false);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    // finish_display has retired the previous frame. Fill all misses
    // before issuing any DMA reads from the cache this frame.
    if(ledge_head>UINT32_MAX-65536)init_ledges();
    const Sector *view[COLS*ROWS];
    int visible_count=0;
    float radius2=long_view()?113.f*113.f:54.f*54.f;
    for(int i=0;i<sector_count;i++) {
        const Sector *s=overworld_sector(i);
        if(ledge_map->tag[s->z][s->x]==UINT32_MAX)continue;
        float x=s->x*8+4,z=s->z*8+4,u=x-eye_x,v=z-eye_z;
        if(u*u+v*v>radius2 || !in_view(x,4,z,7.8f))continue;
        view[visible_count++]=s;
        if(!ledge_cached(ledge_map,s->x,s->z))cache_ledge(ledge_map,s->x,s->z);
    }
    prepare_far_bank();
    for(int slot=0;slot<3;slot++) {
        if(slot==1 && town_map()) {
            rdpq_mode_alphacompare(0);
            light_texture(false);
        }
        bool active=false;
        for(int i=0;i<visible_count;i++) {
            const Sector *s=view[i];
            // Even when a packed forest exceeds the whole cache, the
            // next write cannot overtake a queued RSP vertex read.
            if(!ledge_cached(ledge_map,s->x,s->z)) {rspq_wait();cache_ledge(ledge_map,s->x,s->z);}
            const LedgeBatch *b=&ledge_map->batch[s->z][s->x][slot];
            if(!b->count)continue;
            float u=s->x*8+4-eye_x,v=s->z*8+4-eye_z;
            // At this scale individual ferns cover at most a few pixels.
            if(slot==2 && u*u+v*v>54*54)continue;
            if(!active) {
                if(slot==2) {
                    light_texture(true);
                    light_ink(light.leaf,light.leaf_shade);
                    rdpq_mode_alphacompare(112);
                }
                if(slot==0 && town_map()) {
                    light_texture(true);
                    rdpq_mode_alphacompare(112);
                    yard_material();
                } else if(field_district==DIST_CAVE && slot<2)cavern_material();
                else atlas_upload(slot==2?TROPICAL:slot?14:0,NULL);
                active=true;
            }
            for(int k=0;k<b->count;k+=16) {
                int n=b->count-k;
                if(n>16)n=16;
                T3DVertPacked *src=&bluff_mesh[2*(b->start+k)];
                if(slot==2 && u*u+v*v<12.f*12.f)src=near_fronds(src,n);
                if(field_district==DIST_CAVE && u*u+v*v<(cam_dist+18)*(cam_dist+18))
                    src=cavern_window(src,n);
                t3d_vert_load(src,0,n*4);
                t3d_quad_draw_unindexed(0,n);
                t3d_tri_sync();
                if(cursor+BATCH>RING) {rspq_wait();cursor=0;}
            }
        }
        draw_far_bank(slot,active);
    }
    atlas_end();
    rdpq_mode_alphacompare(0);
    light_ink(light.stone,light.ambient);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}

// Irregular six-sided stacks, cut slabs and low companions. The wide
// shoulders and dark splash zone meet sea level even on distant rocks.
static void rock_edges(float x,float z,float w,float d,float height,float c,float s,
                       unsigned h,float growth,Pt foot[6],Pt rim[6]) {
    // Width of the ledge at the crown, with one side sheared away.
    float k=.36f+.023f*((h>>17)&15);
    float slope=.18f+.022f*((h>>24)&7);
    float lean=.34f*(1-k);
    float broad=height<.58f?.175f:0;
    float radius=.50f+.50f*growth;
    w*=radius;d*=radius;height*=growth;
    float low=-.11f-(1-growth)*.071f;
    static const float a[6]={1,.52f,-.62f,-1,-.53f,.51f};
    static const float b[6]={.07f,.91f,.84f,-.12f,-.86f,-1};
    for(int j=0;j<6;j++) {
        float stretch=.86f+.021f*(h>>(j*4)&15);
        float u=a[j]*w*stretch,v=b[j]*d*stretch;
        foot[j]=P(x+u*c+v*s,low,z-u*s+v*c);
        float amount=k+broad+.021f*((h>>(j*3))&3);
        u=u*amount+w*lean;
        v=v*amount+d*.064f;
        float top=height*(.79f+a[j]*slope+.037f*((h>>(j*3+1))&3)-.107f*fabsf(b[j]));
        rim[j]=P(x+u*c+v*s,top,z-u*s+v*c);
    }
}
static inline Color rock_tint(unsigned h) {
    return (Color[]){0xece2de,0xd4dfed,0xe4d2ca,0xd9d3ed}[(h>>18)&3];
}
static inline Color rock_face(float nx,float nz,int j,Color tone,unsigned h) {
    int intensity=181+(int)(-nx*32+nz*19)+(int)((h>>(j+5))&15);
    return shade(tone,intensity<110?110:intensity>252?252:intensity);
}
static void rock_spray(float x,float z,float w,float d,float turn,unsigned h,float c,float s) {
    float tide=1.27f+.051f*wave_sin(clock_s*1.9f+turn*5);
    float u=c*w*tide,v=-s*w*tide,p=s*d*tide,q=c*d*tide;
    // Lift above the water mesh by a fixed depth step. Gaps in the
    // alpha silhouette let the scrolling wave page show through.
    float y=.02344f+.0078125f*(h&1);
    tex(BASALT,32,0,32,32,P(x-u-p,y,z-v-q),P(x+u-p,y,z+v-q),
        P(x+u+p,y,z+v+q),P(x-u+p,y,z-v+q),0xffffff,0xddfaff);
}
#include "reef_cache.inc"

static void basalt(float x,float z,float w,float d,float height,float turn,
                   unsigned h,bool foam,float growth) {
    float c=cosf(turn),s=sinf(turn);
    Pt rim[6],foot[6];
    rock_edges(x,z,w,d,height,c,s,h,growth,foot,rim);
    Color tone=rock_tint(h);
    for(int j=0;j<6;j++) {
        int m=(j+1)%6;
        float nx=foot[m].z-foot[j].z,nz=foot[j].x-foot[m].x;
        // Omit hidden sides. Tops and the sea-level apron remain closed.
        if (nx*(eye_x-x)+nz*(eye_z-z)<-1.6f)continue;
        Color sun=rock_face(nx,nz,j,tone,h);
        tex(BASALT,((h>>j)&1)*14,2,17,29,rim[j],rim[m],foot[m],foot[j],sun,0x364c72);
    }
    tex(BASALT,1,1,27,16,rim[0],rim[1],rim[2],rim[3],0xfff7e6,shade(tone,231));
    tex(BASALT,2,15,28,15,rim[3],rim[4],rim[5],rim[0],shade(tone,213),tone);
    if(foam) {
        float radius=.50f+.50f*growth;
        rock_spray(x,z,w*radius,d*radius,turn,h,c,s);
    }
}

static void reef(int tx,int tz,unsigned h,float dist2,bool tidal,float bend) {
    float turn=(h&255)*.0245437f;
    float x=tx+((int)(h>>11&15)-7)*.035f;
    float z=tz+((int)(h>>15&15)-7)*.037f+bend;
    if(outer_reef)tz=(int)(z*SCALE);
    float growth=1-(long_view()?ease(dist2,66*66,77*77):ease(dist2,39*39,55*55));
    if(growth<.025f)return;
    unsigned style=(h>>21)&7;
    float width=(float[]){1.18f,1.01f,.73f,.92f,.69f,1.03f,.79f,1.12f}[style];
    float height=(float[]){.37f,.60f,1.41f,.78f,.58f,1.03f,.72f,.49f}[style];
    height*=.74f+.052f*((h>>7)&15);
    float depth=width*(.59f+.027f*((h>>25)&15));
    // A few taller volcanic outcrops mark the far side of Bayview.
    if(x>WEST+152 && x<WEST+162 && z<130)height+=.33f+.26f*(h&7);
    if(tidal) {height=.28f+.071f*(h&3);width=1.09f;depth=.67f;turn*=.09f;}
    float change=16.f+(float)((h>>9)&7);
    if(dist2>change*change) {
        reef_stack(tx,tz,x,z,width,depth,height,turn,h,growth);
        return;
    }
    ReefShape *main=reef_fixed(tx,tz,x,z,width,depth,height,turn,h,tidal,true);
    if ((style==2 || style==4 || style==6) && !tidal) {
        // The small companion sinks before the parent switches meshes.
        float near=1-ease(dist2,(change-6)*(change-6),change*change);
        float u=x-.67f*main->c,v=z+.67f*main->s,y=.18f+.21f*height;
        if(near==1 && shore_shapes)
            reef_fixed(tx,tz,u,v,.47f,.38f,y,turn+.79f,h^0x61c97a25,false,false);
        else if(near>.05f)
            basalt(u,v,.47f,.38f,y,turn+.79f,h^0x61c97a25,false,near);
    }
}

// Only shore patches need the dense shallows mesh. Open sea is a large
// scrolling quad and the interior of dry islands has no water at all.
static uint8_t sea[ROWS][COLS];
// The high-detail water covers at most four adjacent 16 m squares
// on each axis. Each square comprises 2x2 sectors. Thus (u,v) mod 8
// has no aliases among the meshes queued for a frame.
static T3DVertPacked coast[64][13] __attribute__((aligned(16)));
static uint16_t shore_tag[64];

static Color water_tint(int x,int z) {
    if(banks_detail && field_district<=DIST_TANGELO) {
        int i=field_district?x-64:x,j=field_district?z-72:z+48;
        if((unsigned)i<=8*INLET_COLS && (unsigned)j<=8*INLET_ROWS) {
            unsigned code=banks_detail->inlet[field_district].tone[j/2][i/2];
            return (Color[]){0x62c9ed,0x66cff3,0x70defa,0x78ecf9,
                             0x80f5fa,0x9dfff5,0xc8fff2,0x96ffdf,0x63dec0}[code];
        }
    }
    int light=0;
    for(int j=-1;j<=0;j++) for(int i=-1;i<=0;i++) {
        char t=ground_at(x+i,z+j);
        if(t=='h')return 0x96ffdf;
        if(t=='p')return 0x63dec0;
        light+=t==','?3:(!wet(t) && t!='|')?2:0;
    }
    return (Color[]){0x62c9ed,0x66cff3,0x70defa,0x78ecf9,
                     0x80f5fa,0x9dfff5,0xc8fff2}[light/2];
}


static T3DVertPacked *coast_mesh(int u,int v) {
    int slot=(u&7)+8*(v&7);
    T3DVertPacked *dst=coast[slot];
    int id=1+(v+32)*64+u+32;
    if(shore_tag[slot]!=id) {
        shore_tag[slot]=id;
        int i=0;
        for(int b=0;b<=8;b+=2) for(int a=0;a<=8;a+=2) {
            int x=u*8+a,z=v*8+b;
            int16_t *pos=t3d_vertbuffer_get_pos(dst,i);
            pos[0]=(x-origin_x)*SCALE;pos[1]=0;pos[2]=(z-origin_z)*SCALE;
            int16_t *uv=t3d_vertbuffer_get_uv(dst,i);
            uv[0]=a*8*32;uv[1]=(((v*56)&31)+b*7)*32;
            *t3d_vertbuffer_get_color(dst,i)=(water_tint(x,z)<<8)|255;
            i++;
        }
        data_cache_hit_writeback(dst,sizeof(coast[0]));
    }
    return dst;
}

static inline void uv_point(Pt p,int u,int v,Color color) {
    int16_t *uv=t3d_vertbuffer_get_uv(vtx,cursor+count);
    uv[0]=u;uv[1]=v;
    vertex(p,color);
}

// Both levels use the same 2-unit triangles. The far cache holds visible
// pages and their vertices together, regardless of the full map size.
enum { FAR_SLOTS=96 };
typedef struct {
    uint8_t image[1024];
    T3DVertPacked vertices[13];
    uint16_t page;
} __attribute__((aligned(16))) FarMesh;
typedef struct {
    T3DVertPacked vertices[8][3];
    uint16_t page;
} NearMesh;
// The battle arena has its own ground. Reuse the field mesh storage
// while its command menu is on screen. A fresh field frame retires the
// menu and invalidates page tags before looking up either terrain LOD.
static union {
    struct {
        FarMesh land_cache[FAR_SLOTS];
        NearMesh detailed[WINDOW][WINDOW] __attribute__((aligned(16)));
    } field;
    uint16_t commands[232*320];
} geometry __attribute__((aligned(16)));
static bool commands_live;
uint16_t *scene_command_pixels(bool *valid) {
    *valid=commands_live;
    commands_live=true;
    return geometry.commands;
}
// The larger view needs distinct RSP-readable slots for the terrain
// on both sides of a channel and for the cliffs holding up its shore.
// Reserve these only on an Expansion Pak. The original scene/battle
// overlay remains usable if external memory is unavailable.
enum { WIDE_SLOTS=240, WIDE_LEDGES=4096 };
typedef struct {
    T3DVertPacked vertices[32];
    Color day,shade,base;
} __attribute__((aligned(16))) IslandRim;
typedef struct {
    IslandRim ridge[11];
    T3DMat4FP shift;
} Headlands;
static Headlands *headlands;
static void init_headlands(Headlands *p) {
    for(int i=0;i<11;i++)p->ridge[i].day=UINT32_MAX;
    t3d_mat4fp_identity(&p->shift);
}
typedef struct {
    FarMesh land[WIDE_SLOTS];
    Headlands hills;
    T3DVertPacked cliffs[WIDE_LEDGES*2];
    NeighborHouse homes[BUILDING_MAX-BUILDING_COUNT];
    OuterReef rocks;
    NearMesh coast[WINDOW][WINDOW];
    Fronds fronds[SCENERY_PALMS];
} DistanceCache;
static Fronds *palm_fronds;
static NeighborHouse *neighbor_homes;
static NearMesh (*neighbor_detail)[WINDOW];
static FarMesh *land_cache=geometry.field.land_cache;
static unsigned land_room=FAR_SLOTS;
static uint8_t far_index[COLS*ROWS*2+1],far_live[WIDE_SLOTS];
_Static_assert(WIDE_SLOTS<=UINT8_MAX,"Distant sector indices are one-based bytes");

static void init_rails(void);
static void init_banks(void);
static void init_distance(void) {
    if(get_memory_size()<8*1024*1024 || land_room!=FAR_SLOTS)return;
    DistanceCache *extra=memalign(16,sizeof(*extra));
    if(!extra)return;
    headlands=&extra->hills;
    init_headlands(headlands);
    palm_fronds=extra->fronds;
    for(int i=0;i<SCENERY_PALMS;i++)palm_fronds[i].owner=0;
    neighbor_homes=extra->homes;
    neighbor_detail=extra->coast;
    outer_reef=&extra->rocks;
    shore_shapes=outer_reef->near;
    memset(outer_reef->tag,0,sizeof(outer_reef->tag));
    memset(shore_shapes,0,sizeof(outer_reef->near));
    land_cache=extra->land;
    bluff_mesh=extra->cliffs;
    land_room=WIDE_SLOTS;
    ledge_room=WIDE_LEDGES;
    init_banks();
    init_rails();
    for(unsigned i=0;i<land_room;i++)land_cache[i].page=0;
}
static unsigned far_next;
static int16_t ground_strip[40] __attribute__((aligned(16)));
static int16_t small_strip[8] __attribute__((aligned(16)));

// Use topology for the high shoreline. A transparent texel in the grass
// would otherwise reveal sky between the plateau and the cliff. A cell
// bit always describes the same two triangles at both levels of detail.
typedef struct {
    int16_t strip[40];
    uint16_t cells;
    uint8_t count;
} __attribute__((aligned(16))) CutMesh;

static void cut_mesh(CutMesh *m,uint16_t cells) {
    m->cells=cells;
    int n=0;
    for(int j=0;j<4;j++) {
        int i=0;
        while(i<4) {
            if(!(cells&(1u<<(4*j+i)))) {i++;continue;}
            int first=i;
            do i++; while(i<4 && (cells&(1u<<(4*j+i))));
            for(int k=first;k<=i;k++) {
                m->strip[n]=(j+1)*5+k+((n && k==first)?0x8000:0);
                m->strip[n+1]=j*5+k;
                n+=2;
            }
        }
    }
    assert(n<=40);
    m->count=n;
    if(n) {
        t3d_indexbuffer_convert(m->strip,n);
        data_cache_hit_writeback(m->strip,sizeof(m->strip));
    }
}
enum { RIM_X=7, RIM_Z=16, RIM_ROWS=8 };
static CutMesh rim[RIM_ROWS][RIM_X];
typedef struct { CutMesh patch; int event; } Current;
static Current currents[2];
static CutMesh peer_whirl;

static void init_ground(void) {
    int whirlpools=0;
    for(int i=0;i<spot_count;i++) if(spots[i].type==WHIRLPOOL) {
        const Spot *s=&spots[i];
        int u=s->x/8,v=s->z/8;
        assert(whirlpools<2 && (sea[v][u]==SEA_COAST || sea[v][u]==SEA_OPEN));
        int k=(s->z%8/2)*4+s->x%8/2;
        currents[whirlpools].event=i;
        cut_mesh(&currents[whirlpools].patch,0xffffu^(1u<<k));
        sea[v][u]=SEA_CURRENT+whirlpools++;
    }
    // Both channel whirlpools are on odd tile centres. Their shore
    // offsets are a multiple of four, so the same 2x2 cut fits either side.
    if(field_district<=DIST_TANGELO) {
        cut_mesh(&peer_whirl,0xffffu^(1u<<6));
    }
    static bool strips;
    if(strips)return;
    strips=true;
    for(int j=0;j<RIM_ROWS;j++) for(int i=0;i<RIM_X;i++) {
        uint16_t cells=0;
        for(int k=0;k<16;k++) {
            int x=8*i+2*(k%4),z=8*(j+RIM_Z)+2*(k/4);
            if(x>=ROUTE_X+2 || z<130 || !wet(ground_at(x,z))) cells|=1u<<k;
        }
        cut_mesh(&rim[j][i],cells);
    }
    int n=0;
    for(int j=0;j<4;j++) for(int i=0;i<=4;i++) {
        ground_strip[n++]=(j+1)*5+i+(j && !i ? 0x8000:0);
        ground_strip[n++]=j*5+i;
    }
    for(int i=0;i<3;i++) {
        small_strip[2*i]=3+i;
        small_strip[2*i+1]=i;
    }
    t3d_indexbuffer_convert(ground_strip,40);
    t3d_indexbuffer_convert(small_strip,6);
    data_cache_hit_writeback(ground_strip,sizeof(ground_strip));
    data_cache_hit_writeback(small_strip,sizeof(small_strip));
}

static void make_mesh(T3DVertPacked *dst,int x,int z,int w,int d,bool near) {
    int index=0;
    for(int j=0;j<=d;j+=2) for(int i=0;i<=w;i+=2) {
        int u=x+i,v=z+j;
        int16_t *pos=t3d_vertbuffer_get_pos(dst,index);
        Color tint=ground_vertex(u,v,pos);
        if(bridge_bank(u,v))pos[1]=-40;
        // Dapple the sand as the leaves part above the winding trail.
        if(bamboo_walk(u,v))tint=shade(tint,185+(seed(u,v)&63));
        if (on_bluff(u,v)) {
            Pt at=bluff_vertex(u,v,NULL,NULL);
            pos[0]=roundf((at.x-origin_x)*SCALE);
            pos[2]=roundf((at.z-origin_z)*SCALE);
        }
        int16_t *uv=t3d_vertbuffer_get_uv(dst,index);
        uv[0]=near?48+480*i:12+121*i;
        uv[1]=near?16+480*j:4+123*j;
        *t3d_vertbuffer_get_color(dst,index)=(tint<<8)|255;
        index++;
    }
    data_cache_hit_writeback(dst,(near?6:26)*16);
}

// Both vertical edges of a far crown share X/Z and the two rows
// share Y. Pack each value only once for the RSP.
static void crown_quad(int page,int side,float x,float z,float high,float base,
                       float radius,Color top,Color foot) {
    T3DVertPacked *q=next_quad(page);
    float u=cs*radius,v=-sn*radius;
    int t=(int)(high*SCALE+32768.5f)-32768;
    int b=(int)(base*SCALE+32768.5f)-32768;
    for(int j=0;j<2;j++,u=-u,v=-v) {
        q[j].posA[0]=q[j].posB[0]=(int)((x+u-origin_x)*SCALE+32768.5f)-32768;
        q[j].posA[2]=q[j].posB[2]=(int)((z+v-origin_z)*SCALE+32768.5f)-32768;
        q[j].posA[1]=t;q[j].posB[1]=b;
        q[j].rgbaA=(top<<8)|255;q[j].rgbaB=(foot<<8)|255;
        q[j].stA[0]=q[j].stB[0]=side*1024+(j?8:1000);
        q[j].stA[1]=8;q[j].stB[1]=1000;
    }
}

#include "intercoast.inc"

static FarMesh *far_mesh(const Sector *s) {
    if(far_index[s->page]) {
        unsigned slot=far_index[s->page]-1;
        far_live[slot]=1;
        return land_cache+slot;
    }
    // Never reclaim a slot referenced by an outstanding RSP/RDP command.
    // Ordinarily one frame uses fewer than the available slots. Even a
    // larger future frustum can drain the queue safely before wrapping.
    unsigned scanned=0;
    while (far_live[far_next]) {
        if(++far_next==land_room)far_next=0;
        if(++scanned==land_room) {
            rspq_wait();
            memset(far_live,0,sizeof(far_live));
        }
    }
    unsigned slot=far_next;
    if(++far_next==land_room)far_next=0;
    FarMesh *mesh=&land_cache[slot];
    IW_COUNT_FILL(2);
    bool peer=s->page>COLS*ROWS;
    if(peer)peer_vertices(s,mesh->vertices);
    uint64_t ticket=overworld_read_far(s->page,mesh->image);
    far_index[mesh->page]=0;
    mesh->page=s->page;
    far_index[s->page]=slot+1;
    far_live[slot]=1;
    if(!peer) make_mesh(mesh->vertices,s->x*8,s->z*8,8,8,false);
    dma_wait_finished(ticket);
    return mesh;
}

// Every stream page is tightly packed CI8 with 32 rows. Use a fixed
// loader tile and change the sampler only when we cross a detail level.
// The two-byte load format transfers a pair of palette indices per word.
static int page_width;
static inline void ground_page(const uint8_t *data,int w) {
    if (page_width!=w) {
        const rdpq_tileparms_t clamp={.s.clamp=true,.t.clamp=true};
        rdpq_set_tile(TILE0,FMT_CI8,0,w,&clamp);
        rdpq_set_tile_size(TILE0,0,0,w,32);
        page_width=w;
    }
    rdpq_set_texture_image_raw(0,PhysicalAddr(data),FMT_RGBA16,w/2,32);
    rdpq_load_block(TILE1,0,0,w*16,w);
}

static void draw_section(const Sector *s) {
    int x=s->x*8,z=s->z*8;
    float y=vertex_y(x+4,z+4);
    if(!in_view(x+4,y,z+4,6.71f)) return;
    CutMesh *edge=!field_district && s->x<RIM_X && (unsigned)(s->z-RIM_Z)<RIM_ROWS ?
        &rim[s->z-RIM_Z][s->x]:NULL;
    if(edge && !edge->cells) return;
    if(s->detail) {
        uint8_t *data=overworld_image(s);
        NearMesh *mesh=detail_slot(s->x,s->z,false);
        if(s->page!=mesh->page) {
            for(int j=0;j<8;j++)
                make_mesh(mesh->vertices[j],x+4*(j&1),z+2*(j>>1),4,2,true);
            mesh->page=s->page;
        }
        for (int j=0;j<8;j++) {
            int u=x+4*(j&1),v=z+2*(j>>1);
            int bits=edge?(edge->cells>>(2*j))&3:3;
            if(!bits)continue;
            if(!in_view(u+2,vertex_y(u+2,v),v+1,2.86f)) continue;
            ground_page(data+2048*j,64);
            t3d_vert_load(mesh->vertices[j],0,6);
            if(bits==3) t3d_tri_draw_strip_and_sync(small_strip,6);
            else {
                int k=bits-1;
                t3d_tri_draw(k+3,k,k+4);
                t3d_tri_draw(k+4,k,k+1);
                t3d_tri_sync();
            }
        }
    } else {
        FarMesh *mesh=far_mesh(s);
        ground_page(mesh->image,32);
        t3d_vert_load(mesh->vertices,0,26);
        if(edge && edge->cells!=0xffff) t3d_tri_draw_strip_and_sync(edge->strip,edge->count);
        else t3d_tri_draw_strip_and_sync(ground_strip,40);
    }
}

static void land_pages(void) {
    static unsigned last=DISTRICTS;
    if(commands_live || last!=field_district) {
        bool across=banks_detail && last<=DIST_TANGELO && field_district<=DIST_TANGELO;
        if(!neighbor_detail || last!=field_district) {
            far_next=0;
            memset(far_index,0,sizeof(far_index));
            for(unsigned i=0;i<land_room;i++) {
                FarMesh *m=land_cache+i;
                if(!across || !m->page) {m->page=0;continue;}
                m->page+=m->page>COLS*ROWS?-(COLS*ROWS):COLS*ROWS;
                far_index[m->page]=i+1;
            }
        }
        if(commands_live || !across) {
            for(int z=0;z<WINDOW;z++)for(int x=0;x<WINDOW;x++) {
                geometry.field.detailed[z][x].page=0;
                if(neighbor_detail)neighbor_detail[z][x].page=0;
            }
        }
        commands_live=false;
        last=field_district;
    }
    memset(far_live,0,sizeof(far_live));
    rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(0,0,0,TEX0)));
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_alphacompare(116);
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut(sky_weather?weather_ground():light_palette(),0,256);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    page_width=0;
    rdpq_set_tile(TILE1,FMT_RGBA16,0,0,NULL);
    for(int i=0;i<sector_count;i++) draw_section(overworld_sector(i));
    if(peer_visible())peer_terrain();
    rdpq_mode_tlut(TLUT_NONE);
    rdpq_mode_alphacompare(0);
}

static void open_sea(int x,int z,int size) {
    if(count>BATCH-4) submit();
    int s=((x*8)&63)*32,t=((z*7)&31)*32;
    int w=size*8*32,h=size*7*32;
    uv_point(P(x+size,0,z),s+w,t,0x62c9ed);
    uv_point(P(x+size,0,z+size),s+w,t+h,0x62c9ed);
    uv_point(P(x,0,z),s,t,0x62c9ed);
    uv_point(P(x,0,z+size),s,t+h,0x62c9ed);
}

static inline int sea_kind(int u,int v) {
    int kind=(unsigned)u<COLS && (unsigned)v<ROWS?sea[v][u]:SEA_OPEN;
    if(kind<SEA_COAST && banks_detail && field_district<=DIST_TANGELO) {
        int x=field_district?u-8:u,z=field_district?v-9:v+6;
        if((unsigned)x<INLET_COLS && (unsigned)z<INLET_ROWS &&
           banks_detail->inlet[field_district].dense[z][x])return SEA_COAST;
    }
    return kind;
}

// Replace exactly one sea quad. The square border overlaps the water a
// fraction below the surface. Two moving foam arms follow the raised rim
// down into the hollow, speeding up as the radius falls.
static float current_power(int id) {
    const Spot *s=&spots[id];
    float x=s->x-focus_x,z=s->z-focus_z;
    float p=1-ease(x*x+z*z,12*12,16*16);
    if(collected(game,id)) {
        if(game->effect!=id)return 0;
        p*=ease(game->pickup_time,.39f,1.12f);
    }
    return p;
}

// The rim angles are fixed. One sine and cosine rotate all three
// spirals and drive the three waves going around the funnel.
enum { EDDY_STEPS=16, EDDY_POINTS=2*(EDDY_STEPS+1) };
static int16_t eddy_strip[EDDY_POINTS] __attribute__((aligned(16)));
static int16_t eddy_fan[EDDY_STEPS*3] __attribute__((aligned(16)));
static struct {float x,z,boundary;} eddy[EDDY_STEPS];
static struct {float x,z,r,w,y;} froth[10];

static void eddy_init(void) {
    for(int i=0;i<EDDY_POINTS;i++)eddy_strip[i]=i;
    // The innermost edge collapses to a single point. Its triangles
    // restart so the water can still wrap between neighboring UVs.
    for(int i=0;i<EDDY_STEPS;i++) {
        eddy_fan[3*i]=2*i|(i?0x8000:0);
        eddy_fan[3*i+1]=2*i+1;
        eddy_fan[3*i+2]=2*i+2;
    }
    t3d_indexbuffer_convert(eddy_fan,3*EDDY_STEPS);
    data_cache_hit_writeback(eddy_fan,sizeof(eddy_fan));
    t3d_indexbuffer_convert(eddy_strip,EDDY_POINTS);
    data_cache_hit_writeback(eddy_strip,sizeof(eddy_strip));
    for(int i=0;i<EDDY_STEPS;i++) {
        float a=i*(6.2831853f/EDDY_STEPS);
        float x=cosf(a),z=sinf(a);
        eddy[i]=(typeof(*eddy)){x,z,1.025f/fmaxf(fabsf(x),fabsf(z))};
    }
    for(int i=0;i<10;i++)
        froth[i]=(typeof(*froth)){cosf(i*.209f),sinf(i*.209f),1.59f-i*.072f,
                      .022f+.056f*sinf(i*.321f),.033f+.006f*i+.048f*ease(i,6,9)};
}

static void whirlpool(float x,float z,float power) {
    float phase=fmodf(clock_s*2.16f,6.2831853f);
    rdpq_texparms_t sample={.s={.repeats=REPEAT_INFINITE}};
    atlas_upload(VORTEX,&sample);
    static const float radius[]={1,.959f,.714f,.412f,.185f,0};
    static const float drop[]={0,.127f,.056f,-.124f,-.457f,-.748f};
    static const int v[]={0,7,13,20,27,31};
    static const Color tint[]={0xfbffff,0xffffff,0xdffaff,0x96d2f1,0x3488ba,0x0b335e};
    float ca=cosf(phase),sa=sinf(phase);
    float cos2=.035f*(ca*ca-sa*sa),sin2=.070f*ca*sa;
    float wave[EDDY_STEPS];
    int spin=(int)(phase*325.94932f);
    for(int i=0;i<EDDY_STEPS;i++) {
        int j=(i*3)&15;
        wave[i]=eddy[j].z*cos2-eddy[j].x*sin2;
    }
    // Share each inner edge with the next strip. Keep the repeated
    // closing vertex so the wrapped water spans exactly two repeats.
    Pt edge[EDDY_STEPS];
    for(int i=0;i<EDDY_STEPS;i++)
        edge[i]=P(x+eddy[i].x*eddy[i].boundary,-.024f,z+eddy[i].z*eddy[i].boundary);
    Color c=color_mix(0xd1ffff,tint[0],(int)(power*256));
    for(int k=1;k<6;k++) {
        Color d=color_mix(0xd1ffff,tint[k],(int)(power*256));
        T3DVertPacked *band=scene_actor_vertices(EDDY_POINTS);
        float r=radius[k]*(.14f+.86f*power);
        int u=-spin-9*v[k-1],t=16+32*v[k-1];
        int next=-spin-9*v[k],next_t=16+32*v[k];
        for(int i=0;i<EDDY_STEPS;i++) {
            float h=power*(drop[k]+wave[i]*radius[k]);
            put_corner(band,2*i,edge[i],c,i*128+u,t);
            edge[i]=P(x+eddy[i].x*r,h,z+eddy[i].z*r);
            put_corner(band,2*i+1,edge[i],d,i*128+next,next_t);
        }
        band[EDDY_STEPS]=band[0];
        band[EDDY_STEPS].stA[0]+=2048;
        band[EDDY_STEPS].stB[0]+=2048;
        data_cache_hit_writeback(band,EDDY_POINTS*16);
        t3d_vert_load(band,0,EDDY_POINTS);
        if(k==5)t3d_tri_draw_strip_and_sync(eddy_fan,3*EDDY_STEPS);
        else t3d_tri_draw_strip_and_sync(eddy_strip,EDDY_POINTS);
        c=d;
    }
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    for(int j=0;j<3;j++) {
        Pt a={0},b={0};
        for(int i=0;i<10;i++) {
            float u=(ca*froth[i].x-sa*froth[i].z)*power;
            float v=(sa*froth[i].x+ca*froth[i].z)*power;
            float r=froth[i].r,w=froth[i].w,y=froth[i].y*power;
            Pt p=P(x+u*(r-w),y,z+v*(r-w));
            Pt q=P(x+u*(r+w),y+.02f*power,z+v*(r+w));
            if(i) {
                if(count>BATCH-4)submit();
                Color top=i<3?0x84d7f5:0xe1ffff,bottom=i<3?0xb1efff:0xf8fffd;
                vertex(b,top);vertex(q,bottom);vertex(a,top);vertex(p,bottom);
            }
            a=p;b=q;
        }
        float prev=ca;
        ca=-.5f*ca-.8660254f*sa;
        sa=.8660254f*prev-.5f*sa;
    }
    submit();
}

// Both open ocean and the patches beyond indoor windows use the same
// indexed water page, scroll and time-of-day grade.
static void bind_ocean(void) {
    light_ink(light.water,light.reflection);
    light_texture(true);
    float tide=fmodf(clock_s*.8f,32.f);
    // The water repeats every 32 texels, at seven texels per unit.
    // The two offsets (116 and 120) thus differ by twelve or eight.
    float slide=long_view() && field_district==DIST_TANGELO?
        12-channel_bend:0;
    rdpq_texparms_t parms={
        .s={.repeats=REPEAT_INFINITE,.translate=64-2*tide},
        .t={.repeats=REPEAT_INFINITE,.translate=32-tide+.81f*wave_sin(.85f*clock_s)+1+slide}
    };
    atlas_upload(10,&parms);
}
static void water_field(void) {
    int vortex=-1;
    // The Route 51 and North whirlpools can be visible before crossing.
    // Read their own district's clear flag, never the current map's flag.
    int px=field_district?117:85,pz=field_district?139:-5;
    float peer_power=0;
    bool has_peer=false;
    if(field_district<=DIST_TANGELO) {
        float dx=px-focus_x,dz=pz-focus_z;
        int id=field_district?39:shore_count(DIST_TANGELO)-1;
        if(!(game->stored[1-field_district]&(UINT64_C(1)<<id)))
            peer_power=1-ease(dx*dx+dz*dz,12*12,16*16);
    }
    bind_ocean();
    int x0=(int)eye_x&~15,z0=(int)eye_z&~15;
    int extent=long_view()?128:96;
    for(int z=z0-extent;z<=z0+extent;z+=16)
        for(int x=x0-extent;x<=x0+extent;x+=16) {
            if(!in_view(x+8,0,z+8,11.5f)) continue;
            int u=x/8,v=z/8;
            int a=sea_kind(u,v),b=sea_kind(u+1,v),c=sea_kind(u,v+1),d=sea_kind(u+1,v+1);
            if(a==SEA_DRY && b==SEA_DRY && c==SEA_DRY && d==SEA_DRY) continue;
            bool pierce=peer_power>.023f && (unsigned)(px-x)<16 && (unsigned)(pz-z)<16;
            if(!pierce && (!(a|b|c|d) || fabsf(x+8-focus_x)>24 || fabsf(z+8-focus_z)>24)) {
                open_sea(x,z,16);
                continue;
            }
            for(int j=0;j<2;j++) for(int i=0;i<2;i++) {
                int k=sea_kind(u+i,v+j);
                if(k==SEA_DRY || !in_view(x+i*8+4,0,z+j*8+4,6)) continue;
                if(pierce && (unsigned)(px-x-8*i)<8 && (unsigned)(pz-z-8*j)<8) {
                    t3d_vert_load(coast_mesh(u+i,v+j),0,26);
                    t3d_tri_draw_strip_and_sync(peer_whirl.strip,peer_whirl.count);
                    has_peer=true;
                } else if(k==SEA_OPEN) open_sea(x+8*i,z+8*j,8);
                else {
                    t3d_vert_load(coast_mesh(u+i,v+j),0,26);
                    if(k>=SEA_CURRENT && current_power(currents[k-SEA_CURRENT].event)>.023f) {
                        Current *p=&currents[k-SEA_CURRENT];
                        t3d_tri_draw_strip_and_sync(p->patch.strip,p->patch.count);
                        vortex=p->event;
                    } else t3d_tri_draw_strip_and_sync(ground_strip,40);
                }
            }
        }
    submit();
    if(vortex>=0)whirlpool(spots[vortex].x,spots[vortex].z,current_power(vortex));
    if(has_peer)whirlpool(px,pz,peer_power);
    atlas_end();
    light_ink(light.stone,light.ambient);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}

static void ocean(int x,int z,char t,unsigned h) {

    if((h&7)!=1 || t==' ') return;
    float wave=wave_sin(clock_s*2.17f+z*1.41f+x*.59f);
    if(wave<-.48f) return;
    float u=x+.32f+((h>>3)%10)*.033f+wave*.12f;
    float v=z+.22f+((h>>10)%9)*.065f;
    float r=.109f+wave*.103f;
    Color glint=t==','?0xe2fff4:wave>.93f?0xeaffff:0x93e6ff;
    quad(P(u-r,.026f,v),P(u,.026f,v-.052f),P(u+r,.026f,v),P(u,.026f,v+.04f),glint);
}

static void tuft(float x,float z,float w,float h,int u) {
    float sway=wave_sin(clock_s*2+z*.92f+x*.62f)*.093f;
    float a=cs*w,b=-sn*w;
    tex(13,u,0,32,32,P(x-a+sway,h,z-b),P(x+a+sway,h,z+b),
        P(x+a,-.12f,z+b),P(x-a,-.12f,z-b),0xfff6d9,0xb0dcad);
}

#include "mikan_walk.inc"

static void bridge(float x,float z) {
    if(!in_view(x+4,.64f,z+2,4.93f)) return;
    bool far=(eye_x-x-4)*(eye_x-x-4)+(eye_z-z-2)*(eye_z-z-2)>15*15;
    // Walkable 8x4 footprint. The four bays share the actual plank tile.
    box(x,.177f,z,8,.197f,4,0x763e29);
    for(int i=0;i<4;i++) {
        float a=x+2*i,b=a+2;
        tex(6,32,1,32,30,P(a,.42f,z+.069f),P(b,.42f,z+.069f),
            P(b,.42f,z+3.931f),P(a,.42f,z+3.931f),0xffefd1,0xf0bb8c);
    }
    for(int side=0;side<2;side++) {
        float v=z+.06f+3.88f*side;
        box(x,.18f,v-.083f,8,.32f,.166f,0x934a29);
        for (int k=0;k<5;k++) {
            float u=x+.078f+k*1.962f;
            box(u-.097f,-.39f,v-.092f,.194f,1.66f,.184f,0xbb6c35);
            if(!far) box(u-.125f,1.24f,v-.121f,.251f,.111f,.245f,0xf1ba66);
            if(!far) box(u-.12f,1.049f,v-.113f,.24f,.108f,.226f,0x663331);
            if (k==4) continue;
            int step=far?2:1;
            for (int j=0;j<4;j+=step) {
                float a=u+.4905f*j,b=a+.4905f*step;
                float h=.878f+.063f*(j-2)*(j-2),l=.878f+.063f*(j+step-2)*(j+step-2);
                gradient(P(a,h+.036f,v),P(b,l+.036f,v),P(b,l-.048f,v),P(a,h-.048f,v),0xf2be75,0x733422);
                if(!far) quad(P(a,h,v-.038f),P(b,l,v-.038f),P(b,l,v+.038f),P(a,h,v+.038f),0xe3ad5d);
            }
        }
    }
}

static void flowers(float x,float z) {
    // Leave the path between Cross and the north gate clear for the scuffle.
    if(field_district==DIST_JUNGLE && x>108 && x<115 && z>76 && z<79.5f)return;
    tuft(x-.35f,z-.21f,.53f,.64f,32);
    tuft(x+.31f,z+.19f,.44f,.505f,32);
}

// Range changes approach zero with zero slope at both ends. Distances
// are squared so each blade avoids a square root in the inner prop loop.
static void grass(float x,float z,unsigned h,bool tall,float distance2) {
    // Vary the far edge by seed to avoid revealing a line of clumps.
    float full=tall?(h&4?11.f:14.f):12.f;
    float end=full+8.f+(float)((h>>17)&3);
    float growth=1-ease(distance2,full*full,end*end);
    // Flatten a blade approaching the lens before it can cover the
    // player on the lower trail. Keep grass outside the sightline tall.
    if(distance2<40.f) {
        float dx=x-eye_x,dz=z-eye_z,depth=-dx*sn-dz*cs;
        float h=eye_y-y_base-(tall?1.3f:.5f)-depth*st;
        float near=(1-ease(fabsf(dx*cs-dz*sn),1.2f,2.34f))*
                   (1-ease(h,.23f,1.16f))*ease(cam_dist-depth,.15f,1.4f);
        growth*=1-near*(1-ease(distance2,22.f,40.f));
    }
    if(growth<.018f) return;
    float width=tall?.885f+((h>>19)&15)*.016f:.401f+((h>>19)&15)*.007f;
    float height=tall?.772f+((h>>14)&7)*.049f:.238f+((h>>14)&7)*.017f;
    if(tall) {
        x+=-.246f+((h>>5)&15)*.0328f;
        z+=-.254f+((h>>9)&15)*.034f;
    }
    // A clump stays rooted and parts around the ankles. The original
    // ground pattern is visible underneath at all viewing distances.
    float u=x-game->x,v=z-game->z;
    float bend=1-ease(u*u+v*v,.027f,1.042f);
    float tip=(u*cs-v*sn)*bend*.67f;
    float sway=wave_sin(clock_s*2+z*.92f+x*.62f)*.093f*height*growth;
    float cross=width*(.62f+.38f*growth);
    // Reverse some fans and tilt the tops into the field. The extra
    // coverage in the overhead camera costs no more vertices or draws.
    if(tall && (h&2))cross=-cross;
    float a=cs*cross,b=-sn*cross;
    float push=tip+sway;
    float top=height*growth*(1-(tall?.589f:.81f)*bend);
    // Match both roots to the terrain so the edge doesn't float above
    // a slope as the camera turns. Narrow the base of the clump.
    float base=tall?.84f:.74f;
    float l=x-base*a,r=x+base*a,back=z-base*b,front=z+base*b;
    float yl=ground_y(l,back)-y_base,yr=ground_y(r,front)-y_base;
    Color lit=shade(tall && (h&16)?0xf2ffd8:0xfff6d9,200+(unsigned)(55*growth));
    float lean=tall?top*(.13f+.20f*st):0;
    float roll=tall?top*(float)((int)((h>>24)&7)-3)*.041f:0;
    float tx=x+push*cs-lean*sn,tz=z-push*sn-lean*cs;
    tex(13,0,0,32,32,P(tx-a,top+yl-roll,tz-b),P(tx+a,top+yr+roll,tz+b),
        P(r,yr-.080f,front),P(l,yl-.080f,back),lit,tall?0x9acc88:0xc7f1b2);
}

// Keep each tree's crown and collision silhouette resident. Bake only
// visible meshes, keeping the same vertices at every distance. An LRU
// entry can be recycled only after the RSP has finished reading it.
// The wide hangar view alone can draw 26 trees in two material passes.
enum {PALMS=88, PALM_CACHE=30, BARK_QUADS=12, LEAF_QUADS=16};
typedef struct {
    T3DVertPacked bark[BARK_QUADS*2],leaves[LEAF_QUADS*2];
} PalmMesh;
typedef struct {
    PalmMesh *mesh;
    unsigned seed;
    float x,z,y,k,cx,cz,dist2;
    Pt tips[4];
    uint8_t opacity;
    bool broadleaf;
    int16_t wind;
} Palm;
static Palm palms[PALMS] __attribute__((aligned(16)));
enum { COAST_PALMS=16 };
static Palm *coast_palms;
static unsigned palm_count,palm_active,palm_stamp;
// The field and the battle clearing never use their stand of trees
// at the same time. Reuse their vertex storage, leaving the heap alone.
enum { WOOD_CACHE=64 };
typedef struct {
    PalmMesh palm[PALM_CACHE];
    T3DVertPacked tree[WOOD_CACHE][16];
} Grove;
typedef struct {
    T3DVertPacked bark[12],leaf[32];
    float x;
    uint8_t prepared;
} StagePalm;
typedef struct {
    T3DVertPacked crown[32],base[14];
    float x;
    uint8_t facing;
} StageShrub;
typedef struct {
    StagePalm palm[7];
    StageShrub shrub[41];
    T3DVertPacked ground[14][22],sea[8][6];
    uint16_t baked[14];
    uint8_t waves[8],terrain;
} Clearing;
_Static_assert(sizeof(Clearing)<=sizeof(Grove),"Battle clearing exceeds field mesh storage");
static union {Grove field; Clearing stage;} tree_storage __attribute__((aligned(16)));
static PalmMesh *const palm_meshes=tree_storage.field.palm;
static T3DVertPacked (*const wood_mesh)[16]=tree_storage.field.tree;
static bool in_clearing;
static struct {
    Palm *tree;
    unsigned stamp;
    bool busy,pinned;
} palm_cache[PALM_CACHE];
static bool grove_active;
static bool palm_blend;
static Palm *visible_palm[PALMS];

// The nearest palms beyond the crossing use the same mesh queue, wind
// and view clearance as local ones. Keep their roots outside gameplay.
static bool coast_palm(float x,float y,float z,unsigned seed) {
    if(!coast_palms || coast_count==COAST_PALMS)return false;
    Palm *p=coast_palms+coast_count++;
    if(p->seed!=seed || p->x!=x || p->z!=z || p->y!=y) {
        if(p->mesh)palm_cache[p->mesh-palm_meshes].tree=NULL;
        *p=(Palm){.x=x,.y=y,.z=z,.seed=seed};
    }
    return true;
}

// Trunks and the upper leaf caps share these six directions. Keep
// the seventh sample for the wrap, including its original rounding.
static float trunk_x[7],trunk_z[7];
static inline int trunk_coord(float value) {
    float scaled=value*SCALE;
    return (int)(scaled+copysignf(.5f,scaled));
}
static void palm_quad(T3DVertPacked *mesh,int slot,int u,int v,int w,int h,
                      Pt a,Pt b,Pt c,Pt d,Color hi,Color lo) {
    Pt points[]={a,b,c,d};
    T3DVertPacked *dst=mesh+2*slot;
    for(int j=0;j<4;j++) {
        int i=(int[]){1,2,0,3}[j];
        int16_t *pos=t3d_vertbuffer_get_pos(dst,j);
        pos[0]=trunk_coord(points[i].x-origin_x);
        pos[1]=trunk_coord(points[i].y);
        pos[2]=trunk_coord(points[i].z-origin_z);
        int16_t *uv=t3d_vertbuffer_get_uv(dst,j);
        uv[0]=(u+((i==1||i==2)?w-1:0))*32+8;
        uv[1]=(v+(i>1?h-1:0))*32+8;
        *t3d_vertbuffer_get_color(dst,j)=((i>1?lo:hi)<<8)|255;
    }
}

static void crown_shape(Pt ring[3][6],float cx,float y,float cz,float k,unsigned h) {
    float top=y+4.13f*k;
    for(int j=0;j<6;j++) {
        float a=j*1.04719755f+(h&7)*.23f;
        float x=cosf(a)*k,z=sinf(a)*k;
        float wave=.09f*((int)(h>>(4*j)&7)-3);
        ring[0][j]=P(cx+1.19f*x,top+(1.24f+wave)*k,cz+1.19f*z);
        ring[1][j]=P(cx+2.52f*x,top+(-.32f+wave)*k,cz+2.52f*z);
        ring[2][j]=P(cx+1.64f*x,top-(1.91f+wave)*k,cz+1.64f*z);
    }
}

static void plant_crown(Palm *p,unsigned h) {
    Pt ring[3][6];
    float k=p->k,top=p->y+4.13f*k;
    crown_shape(ring,p->cx,p->y,p->cz,k,h);
    Color high=h&16?0xffffce:0xdffa94;
    for(int j=0;j<6;j++) {
        int i=(j+1)%6;
        Color mid=shade(high,175+(h>>(3*j)&63));
        palm_quad(p->mesh->leaves,j,0,0,32,18,ring[0][j],ring[0][i],ring[1][i],ring[1][j],high,mid);
        palm_quad(p->mesh->leaves,6+j,32,14,32,18,ring[1][j],ring[1][i],ring[2][i],ring[2][j],mid,0x507269);
    }
    for(int j=0;j<2;j++) {
        Pt *r=ring[2*j];Color c=j?0x455e52:high;
        palm_quad(p->mesh->leaves,12+j*2,0,0,32,18,r[0],r[1],r[2],r[3],c,c);
        palm_quad(p->mesh->leaves,13+j*2,32,0,32,18,r[3],r[4],r[5],r[0],c,c);
    }
    for(int i=0;i<4;i++) p->tips[i]=P(p->cx+2.4f*k*dx[2*i],top-.5f,p->cz+2.4f*k*dz[2*i]);
}
#include "bamboo.inc"
static void bake_palm(Palm *p) {
    if(field_district==DIST_THICKET) {
        bake_bamboo(p);
        data_cache_hit_writeback(p->mesh,sizeof(*p->mesh));
        return;
    }
    float x=p->x,y=p->y,z=p->z;
    unsigned h=p->seed;
    bool broadleaf=p->broadleaf;
    float k=.85f+.041f*(h%9),rise=4.13f*k;
    float r=((int)(h>>8&31)-15)*.045f;
    float q=((int)(h>>14&31)-15)*.038f;
    float u=x+r,v=z+q;
    p->x=x; p->z=z; p->y=y; p->k=k; p->cx=u; p->cz=v;
    for(int j=0;j<2;j++) {
        float t0=j*.5f,t1=t0+.5f;
        float x0=x+r*t0*t0,z0=z+q*t0*t0;
        float x1=x+r*t1*t1,z1=z+q*t1*t1;
        float w0=.23f*k*(1.52f-.73f*t0),w1=.23f*k*(1.52f-.73f*t1);
        for(int i=0;i<6;i++) {
            float xa=trunk_x[i],za=trunk_z[i],xb=trunk_x[i+1],zb=trunk_z[i+1];
            int l=212+(int)(-12*(xa+xb)+18*(za+zb));
            Color hi=shade(0xfff9e9,l);
            float y0=y+rise*t0-(j==0?.19f:0),y1=y+rise*t1;
            palm_quad(p->mesh->bark,j*6+i,32,1,30,30,
                P(x1+xa*w1,y1,z1+za*w1),P(x1+xb*w1,y1,z1+zb*w1),
                P(x0+xb*w0,y0,z0+zb*w0),P(x0+xa*w0,y0,z0+za*w0),
                hi,shade(hi,j?233:186));
        }
    }
    p->broadleaf=broadleaf;
    if(broadleaf) {
        plant_crown(p,h);
        data_cache_hit_writeback(p->mesh,sizeof(*p->mesh));
        return;
    }
    float phase=(h%14)*.055f;
    float co=cosf(phase),si=sinf(phase);
    for(int i=0;i<8;i++) {
        float ux=dx[i]*co-dz[i]*si,uz=dz[i]*co+dx[i]*si;
        float len=(i%2?2.01f:2.62f)*k;
        float lift=(i%2?1.12f:.46f)*k;
        float end=lift-len*.69f;
        float w=(i%2?.61f:.76f)*k;
        float top=y+rise;
        Pt a=P(u+uz*.42f*w,top,v-ux*.42f*w), b=P(u-uz*.42f*w,top,v+ux*.42f*w);
        float mx=u+ux*len*.54f,mz=v+uz*len*.54f;
        Pt c=P(mx+uz*w,top+lift,mz-ux*w),d=P(mx-uz*w,top+lift,mz+ux*w);
        float ex=u+ux*len,ez=v+uz*len;
        if(!(i&1))p->tips[i/2]=P(ex,top+end,ez);
        Pt e=P(ex+uz*w*.39f,top+end,ez-ux*w*.39f),f=P(ex-uz*w*.39f,top+end,ez+ux*w*.39f);
        Color sunny=i%2?0xf9ffc8:0xcce6b8;
        int s=i%2?0:32;
        palm_quad(p->mesh->leaves,i*2,s,0,32,18,a,b,d,c,shade(sunny,201),sunny);
        palm_quad(p->mesh->leaves,i*2+1,s,17,32,15,c,d,f,e,sunny,shade(sunny,179));
    }
    data_cache_hit_writeback(p->mesh,sizeof(*p->mesh));
}

static void plant_palm(float x,float y,float z,unsigned h,bool broadleaf) {
    assert(palm_count<PALMS);
    Palm *p=&palms[palm_count++];
    *p=(Palm){.x=x,.y=y,.z=z,.broadleaf=broadleaf,.seed=h};
}

static void palm_resident(Palm *p,bool drawing) {
    unsigned slot=0;
    if(p->mesh)slot=p->mesh-palm_meshes;
    else {
        // Keep both passes of the same tree together. Even if a future
        // view fills the pool, only the last slot cycles through overflow
        // trees. A single miss must never evict the whole visible grove.
        slot=PALM_CACHE-1;
        for(unsigned k=0;k<PALM_CACHE-1;k++) {
            if(palm_cache[k].pinned)continue;
            if(palm_cache[slot].pinned || palm_cache[k].stamp<palm_cache[slot].stamp)slot=k;
        }
        if(palm_cache[slot].busy) {
            rspq_wait();
            for(int k=0;k<PALM_CACHE;k++)palm_cache[k].busy=false;
        }
        if(palm_cache[slot].tree)palm_cache[slot].tree->mesh=NULL;
        palm_cache[slot].tree=p;
        p->mesh=&palm_meshes[slot];
        p->wind=0;
        IW_COUNT_FILL(0);
        bake_palm(p);
    }
    palm_cache[slot].stamp=++palm_stamp;
    if(drawing)palm_cache[slot].busy=palm_cache[slot].pinned=true;
}

static void palm_wind(Palm *p,float d2) {
    float strength=1-ease(d2,13*13,25*25);
    int wind=strength>0?(int)(11.f*strength*wave_sin(clock_s*1.5f+p->x)):0;
    int delta=wind-p->wind;
    if(!delta)return;
    p->wind=wind;
    for(int i=0;i<64;i++) {
        // Indices zero and two are at the root of each eight-vertex leaf.
        if((i&5)==0) continue;
        t3d_vertbuffer_get_pos(p->mesh->leaves,i)[1]+=delta;
    }
    data_cache_hit_writeback(p->mesh->leaves,sizeof(p->mesh->leaves));
}

// Instead of removing whole trees or individual leaves over the player,
// ease coverage where a trunk or low canopy crosses the sight line.
// During the route to the hidden beach the subjects are several metres
// apart. Fade only foreground vegetation in the two-shot, including
// the nearer trunk, even when the line to Orange herself is clear.
static float tour_visibility(float x,float z) {
    if(game->flight.active) {
        const RoofFlight *b=&game->flight;
        float focus=b->landing?ease(b->time,1.f,3.7f):
                    ease(b->time,1.38f,2.23f)*(1-ease(b->seconds,1.53f,1.8f));
        // The subject is the flying gull. Its path is offset from Orange.
        float dx=b->x-eye_x,dz=b->z-eye_z;
        float t=((x-eye_x)*dx+(z-eye_z)*dz)/fmaxf(.01f,dx*dx+dz*dz);
        float u=x-eye_x-dx*t,v=z-eye_z-dz*t;
        return 1-focus*ease(t,-.8f,-.21f)*(1-ease(t,1.1f,1.72f))*
               (1-ease(u*u+v*v,2.77f*2.77f,4.3f*4.3f));
    }
    if(field_district==DIST_JUNGLE && game->direction>=CUT_RIVAL) {
        float dx=x-eye_x,dz=z-eye_z;
        float depth=-dx*sn-dz*cs,side=fabsf(dx*cs-dz*sn);
        // The catcher and Cross are near opposite edges of the picture.
        // Preserve trees behind the action, even in the reverse angle.
        return 1-ease(game->conversation,.03f,.44f)*ease(depth,-3.1f,-1.36f)*
               (1-ease(depth,cam_dist-.42f,cam_dist+1.26f))*
               (1-ease(side,3.88f,5.64f));
    }
    if(game->guest!=ACT_IVY || game->framing<=1.04f)return 1;
    float dx=x-eye_x,dz=z-eye_z;
    float depth=-dx*sn-dz*cs,side=fabsf(dx*cs-dz*sn);
    return 1-ease(game->framing,1.04f,1.49f)*(1-ease(side,1.49f,2.9f))*
           ease(depth,-1,0)*(1-ease(depth,cam_dist-.13f,cam_dist+1.23f));
}

static void prepare_palms(void) {
    palm_active=0;
    for(int i=0;i<PALM_CACHE;i++)palm_cache[i].busy=palm_cache[i].pinned=false;
    grove_active=false;
    palm_blend=false;
    float along=(eye_x-game->x)*sn+(eye_z-game->z)*cs;
    Pt view=P(game->x-eye_x,player_height(game)+1.12f-eye_y,game->z-eye_z);
    float inv=1.f/fmaxf(.1f,view.x*view.x+view.y*view.y+view.z*view.z);
    for(unsigned i=0;i<palm_count+coast_count;i++) {
        Palm *p=i<palm_count?&palms[i]:&coast_palms[i-palm_count];
        float x=p->x,z=p->z,dx0=x-eye_x,dz0=z-eye_z;
        float d2=dx0*dx0+dz0*dz0;
        if(d2>=(long_view()?119*119:64*64) || !in_view(x,p->y+2.7f,z,4.65f))continue;
        if(i>=palm_count && palm_active>=PALM_CACHE-2) {
            shore_palm(x,p->y,z,p->seed,NULL);
            continue;
        }
        float swap=35.f+(p->seed>>26&7);
        if((long_view() || field_district==DIST_JUNGLE) && d2>swap*swap) {
            if(p->broadleaf || field_district==DIST_THICKET) {
                float k=.85f+.041f*(p->seed%9);
                crown_quad(field_district==DIST_THICKET?CANE_LINE:TREELINE,(p->seed>>11)&1,
                           x,z,p->y+5.57f*k,p->y-.43f*k,2.64f*k,0xfaffbf,0xe1e7ce);
            } else shore_palm(x,p->y,z,p->seed,palm_fronds && i<palm_count?palm_fronds+i:NULL);
            continue;
        }
        // The first bake also records the projected crown and leaf tips.
        // Those stay valid after eviction, including during a camera fade.
        if(!p->k)palm_resident(p,false);
        p->dist2=d2;
        float opacity=long_view()?1:1-ease(d2,51*51,64*64);
        if(d2<(cam_dist+4)*(cam_dist+4)) {
            float front=(x-game->x)*sn+(z-game->z)*cs;
            float off=fabsf((dx0+(p->cx-x)*.22f)*cs-(dz0+(p->cz-z)*.22f)*sn);
            float screen=fminf(1.f,fmaxf(0,1-front/fmaxf(.01f,along)));
            float between=ease(front,.0f,.73f)*(1-ease(front,along-.36f,along+.69f));
            float pass=1-ease(front*st-3.8f*ct,.4f,1.3f);
            float trunk=between*(1-ease(off,.34f+.32f*screen,.72f+.46f*screen))*pass;
            float du=p->cx-eye_x,dv=p->cz-eye_z;
            float height=p->y+3.85f*p->k-eye_y;
            float depth=-(du*sn+dv*cs);
            float side=fabsf(du*cs-dv*sn);
            float projected=depth*st+height*ct;
            float canopy=ease(along-depth,-.57f,1.49f)*(1-ease(side,.76f,2.44f))
                        *(1-ease(fabsf(projected),.84f,2.45f));
            // On a hillside even an off-center palm can lower a long
            // leaf across the player. Test the four drooping ends along
            // the actual eye-to-player line, including the ledge arc.
            if(side<4.58f && fabsf(projected)<4.02f && depth<along+3.9f) {
                for(int f=0;f<4;f++) {
                    Pt tip=p->tips[f];
                    float a=tip.x-eye_x,b=tip.y-eye_y,c=tip.z-eye_z;
                    float at=(a*view.x+b*view.y+c*view.z)*inv;
                    if(at<-.04f || at>1.14f)continue;
                    a-=view.x*at; b-=view.y*at; c-=view.z*at;
                    float hit=a*a+b*b+c*c;
                    float r=.62f+.41f*at;
                    float mask=1-ease(hit,r*r,(r+.89f)*(r+.89f));
                    mask*=ease(at,-.04f,.11f)*(1-ease(at,.86f,1.14f));
                    canopy=fmaxf(canopy,mask);
                }
            }
            // Project the crown and trunk separately, but fade them as
            // one silhouette. A detached canopy looks like a cut tree.
            opacity*=(1-fmaxf(trunk,canopy))*tour_visibility(x,z);
            // The nearest leaf can reach the lens even if its center
            // isn't on the viewing ray. Use the crown's scaled envelope.
            float gap=fmaxf(0,fabsf(height)-(p->broadleaf?1.98f:1.57f)*p->k);
            float lens=du*du+dv*dv+1.60f*gap*gap;
            float k2=p->k*p->k;
            opacity*=ease(lens,2.48f*2.48f*k2,3.94f*3.94f*k2);
        }
        p->opacity=(int)(opacity*255+.5f);
        if(!p->opacity)continue;
        if(p->opacity<255)palm_blend=true;
        visible_palm[palm_active++]=p;
        if(p->mesh)palm_cache[p->mesh-palm_meshes].pinned=true;
        if (p->broadleaf) {grove_active=true;continue;}
        if(field_district==DIST_THICKET)continue;
        float fruit=opacity*opacity*(1-ease(d2,11*11,19*19));
        if(fruit>.09f) {
            float rise=p->y+4.13f*p->k-.29f;
            for(int j=0;j<3;j++) {
                float a=p->cx+dx[j*3]*.274f,b=p->cz+dz[j*3]*.274f;
                gem(a,rise,b,.222f*fruit,.324f*fruit,.218f*fruit,j==1?0xe08532:0xc68534);
                gem(a,rise,b,.222f*fruit,-.22f*fruit,.218f*fruit,0x985339);
            }
        }
    }
}

// The first blender cycle holds distance fog. The second mixes the
// unobstructed scene with the palm using a constant coverage fraction.
// Keep texel alpha for the gaps between leaflets.
static void draw_palms(bool translucent) {
    if(!palm_active || (translucent && !palm_blend))return;
    if(translucent) {
        t3d_fog_set_enabled(true);
        rdpq_mode_fog(RDPQ_FOG_STANDARD);
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
        rdpq_mode_zbuf(true,false);
    }
    light_texture(true);
    for(int slot=0;slot<(grove_active?3:2);slot++) {
        if(slot) light_ink(light.leaf,light.leaf_shade);
        else light_ink(light.stone,light.ambient);
        int quads=slot?LEAF_QUADS:BARK_QUADS;
        int last=-1;
        for(unsigned i=0;i<palm_active;i++) {
            Palm *p=visible_palm[i];
            if(slot && p->broadleaf!=(slot==2)) continue;
            int alpha=p->opacity;
            if(alpha==0 || (alpha<255)!=translucent)continue;
            if(last<0) {
                int flags=T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT;
                if(translucent && slot==0 && field_district!=DIST_THICKET) flags|=T3D_FLAG_CULL_BACK;
                t3d_state_set_drawflags(flags);
                rdpq_mode_alphacompare(slot==1?112:0);
                atlas_upload(field_district==DIST_THICKET?ATLAS_BAMBOO:slot==2?ATLAS_HANGAR+3:slot?12:7,NULL);
            }
            if(translucent && alpha!=last)rdpq_set_fog_color(light_rgba(light.fog,alpha));
            last=alpha;
            palm_resident(p,true);
            if(slot==1)palm_wind(p,p->dist2);
            t3d_vert_load(slot?p->mesh->leaves:p->mesh->bark,0,4*quads);
            t3d_quad_draw_unindexed(0,quads);
            t3d_tri_sync();
        }
    }
    atlas_end();
    rdpq_mode_alphacompare(0);
    if(translucent) {
        rdpq_mode_blender(0);
        rdpq_mode_fog(0);
        t3d_fog_set_enabled(false);
        rdpq_mode_zbuf(true,true);
    }
}

// The border shares the terminal's three-ring crown. An indexed trunk,
// two leaf bands and caps fit a complete tree in a single 32-vertex load.
// The darker underside reuses the bottom ring. Only the top needs UVs
// for a separate overhead view, as seen when zooming out on a hill.
typedef struct Tree {
    float x,y,z,k,near2;
    struct Tree *next;
    uint8_t alpha,side,slot,source_row;
} Tree;
static int opposite_trees;
static Tree trees[512],*visible_tree[4];
// Trees are stored north to south. Bound the walk before reading any
// records, including trees near the two outer corners of the frustum.
static uint16_t wood_row[HEIGHT+1];
// 300 fixed placements, at most 56 in range on the current island.
// Keep the exact mesh for nearby crowns. The far silhouette only needs
// position, scale and side. Reserve slot zero as the nonresident tag.
static Tree *wood_owner[WOOD_CACHE];
static bool wood_issued[WOOD_CACHE];
static unsigned wood_next;

#define NEXT_STRIP(i) (0x8000 | (i))
static int16_t wood_strip[] __attribute__((aligned(16)))={
    0,4,1,5,2,6,3,7,0,4,
    NEXT_STRIP(8),14,9,15,10,16,11,17,12,18,13,19,8,14,
    NEXT_STRIP(14),20,15,21,16,22,17,23,18,24,19,25,14,20,
    NEXT_STRIP(26),27,31,28,30,29,
    NEXT_STRIP(20),25,21,24,22,23
};
#undef NEXT_STRIP
enum { WOOD_INDEX_COUNT=sizeof(wood_strip)/sizeof(*wood_strip) };

// The bamboo forest starts on Mikan Island, before the warp. Keep
// the grove local so the gym, ranch and beach retain their oak crowns.
static __attribute__((noinline)) bool cane_grove(const Tree *tree) {
    return field_district==DIST_THICKET || (field_district==DIST_MIKAN &&
        tree->x>=104 && tree->z<(tree->x>140?38:23));
}

static void bake_tree(const Tree *tree,T3DVertPacked *mesh) {
    float x=tree->x,y=tree->y,z=tree->z,k=tree->k;
    unsigned h=tree->source_row ? seed((int)x-WEST+(field_district?-64:64),tree->source_row-1) :
                               seed((int)x-WEST,(int)z);
    if(cane_grove(tree)) {
        bake_canes(mesh,x,y,z,k,h,tree->side);
        return;
    }
    float u=x+((int)((h>>8)&15)-7)*.052f;
    float v=z+((int)((h>>12)&15)-7)*.047f;
    for(int i=0;i<4;i++) {
        float a=dx[2*i+1]*k,b=dz[2*i+1]*k;
        int s=(i&1?49:62)*32;
        Color c=shade(0xffefd9,198+(int)(b*36-a*19));
        put_corner(mesh,i,P(u+.26f*a,y+3.48f*k,v+.26f*b),c,s,12);
        put_corner(mesh,4+i,P(x+.49f*a,y-.48f,z+.49f*b),shade(c,187),s,31*32);
    }
    Pt ring[3][6];
    crown_shape(ring,u,y,v,k,h);
    Color high=(Color[]){0xfdffca,0xe1fc9a,0xffee93,0xe9ffca}[(h>>17)&3];
    for(int j=0;j<6;j++) {
        Color mid=shade(high,170+((h>>(3*j))&63));
        int s=32*(1+15*(j<=3?j:6-j));
        put_corner(mesh, 8+j,ring[0][j],high,s,16);
        put_corner(mesh,14+j,ring[1][j],mid,s,16*32);
        put_corner(mesh,20+j,ring[2][j],0x5c7863,s,31*32);
        put_corner(mesh,26+j,ring[0][j],high,
            32*(int)(23+21*trunk_x[j]),32*(int)(16+14*trunk_z[j]));
    }
}

static T3DVertPacked *tree_mesh(Tree *tree) {
    unsigned i;
    if(tree->slot)i=tree->slot-1;
    else {
        for(unsigned scanned=0;wood_issued[wood_next];scanned++) {
            wood_next=(wood_next+1)%WOOD_CACHE;
            // Larger future maps may put more than a cacheful in one
            // pass. Drain the RSP before overwriting any queued mesh.
            if(scanned+1==WOOD_CACHE) {
                rspq_wait();
                memset(wood_issued,0,sizeof(wood_issued));
            }
        }
        i=wood_next;
        wood_next=(i+1)%WOOD_CACHE;
        if(wood_owner[i])wood_owner[i]->slot=0;
        wood_owner[i]=tree;
        tree->slot=i+1;
        IW_COUNT_FILL(1);
        bake_tree(tree,wood_mesh[i]);
        data_cache_hit_writeback(wood_mesh[i],sizeof(wood_mesh[i]));
    }
    wood_issued[i]=true;
    return wood_mesh[i];
}

static void init_woods(const SceneryDetails *info) {
    static bool converted;
    unsigned n=0;
    memset(wood_owner,0,sizeof(wood_owner));
    for(int z=0;z<HEIGHT;z++) {
        wood_row[z]=n;
        while(n<info->woods && info->trees[n].z==z) {
            Trunk root=info->trees[n];
            int x=root.x;
            unsigned h=seed(x-WEST,z);
            float end=17.f+(h>>22&7);
            assert(n<512);
            trees[n++]=(Tree){.x=x+.5f,.z=z+.5f,.y=trunk_y(root),
                              .k=.91f+.041f*(h%11),.near2=end*end,.side=(h>>11)&1};
        }
    }
    wood_row[HEIGHT]=n;
    opposite_trees=0;
    if(field_district<=DIST_TANGELO)for(int i=0;i<opposite_view.row[ROWS];i++) {
        const PeerRoot *p=&opposite_view.root[i];
        if(!peer_crown(p))continue;
        unsigned h=seed(p->x-WEST,p->z);
        float end=17.f+(h>>22&7);
        assert(n<sizeof(trees)/sizeof(*trees));
        trees[n++]=(Tree){.x=peer_x(p->x)+.5f,.z=peer_z(p->x,p->z)+.5f,.y=p->y*(1.f/32),
                          .k=.91f+.041f*(h%11),.near2=end*end,.side=(h>>11)&1,.source_row=p->z+1};
        opposite_trees++;
    }
    if(!converted) {
        for(int i=0;i<=6;i++) {
            trunk_x[i]=cosf(i*1.04719755f);
            trunk_z[i]=sinf(i*1.04719755f);
        }
        t3d_indexbuffer_convert(cane_strip,CANE_COUNT);
        data_cache_hit_writeback(cane_strip,sizeof(cane_strip));
        t3d_indexbuffer_convert(wood_strip,WOOD_INDEX_COUNT);
        data_cache_hit_writeback(wood_strip,sizeof(wood_strip));
        converted=true;
    }
}

static void prepare_woods(void) {
    // finish_display has retired the preceding frame's display list.
    memset(wood_issued,0,sizeof(wood_issued));
    memset(visible_tree,0,sizeof(visible_tree));
    float along=(eye_x-game->x)*sn+(eye_z-game->z)*cs;
    float radius=long_view()?119.f:66.f;
    int row_a=(int)fminf(HEIGHT,fmaxf(0,eye_z-radius-.5f));
    int row_b=(int)fmaxf(0,fminf(HEIGHT,eye_z+radius+1));
    int end=wood_row[row_b],extra=peer_visible()?opposite_trees:0;
    for(int i=wood_row[row_a];i<end+extra;i++) {
        Tree *t=&trees[i<end?i:wood_row[HEIGHT]+i-end];
        if(t->source_row && banks_detail) {
            float z=t->source_row-.5f+(field_district?116:-116)+channel_bend;
            if(t->z!=z) {
                if(t->slot)wood_owner[t->slot-1]=NULL;
                t->z=z;t->slot=0;
            }
        }
        float x=t->x-eye_x,z=t->z-eye_z;
        float d2=x*x+z*z;
        if(d2>=radius*radius || !in_view(t->x,t->y+2.74f*t->k,t->z,3.52f*t->k)) continue;
        // Far trees are four vertices each. Vary the changeover by tree
        // so that a whole row never changes together when the camera pans.
        if(d2>t->near2) {
            float k=t->k;
            crown_quad(cane_grove(t)?CANE_LINE:TREELINE,t->side,t->x,t->z,
                       t->y+5.57f*k,t->y-.43f*k,2.64f*k,0xfaffbf,0xe1e7ce);
            continue;
        }
        float opacity=1;
        if(d2<(cam_dist+5)*(cam_dist+5)) {
            float side=fabsf(x*cs-z*sn),depth=-(x*sn+z*cs);
            float y=t->y+3.88f*t->k-eye_y;
            float screen=fabsf(depth*st+y*ct);
            // The broadleaf silhouette extends two units below its centre.
            // Use the closest height on the crown, including when its centre
            // passes behind the lens near the west Valencia doorway.
            float k=t->k;
            float gap=fmaxf(0.f,fabsf(y)-1.98f*k);
            float lens=d2+gap*gap*1.5f;
            float pad=fmaxf(0.f,fminf(1.f,depth/fmaxf(.1f,along)));
            float crown=(1-ease(side,1.80f*k,3.21f*k))*
                        (1-ease(screen,2.0f*k+.87f*pad,2.94f*k+pad));
            float trunk=(1-ease(side,.94f,1.50f))*(1-ease(depth*st+(t->y-eye_y)*ct,.46f,1.19f));
            float mask=fmaxf(crown,trunk)*ease(along-depth,-.41f,1.08f)*ease(depth,-1,.04f);
            opacity*=(1-mask)*ease(lens,8.8f*k*k,15*k*k)*tour_visibility(t->x,t->z);
        }
        int alpha=(int)(opacity*255+.5f);
        if(!alpha)continue;
        t->alpha=alpha;
        int pass=(alpha<255)+2*cane_grove(t);
        t->next=visible_tree[pass];
        visible_tree[pass]=t;
    }
}

static void draw_woods(bool translucent) {
    if(!visible_tree[translucent] && !visible_tree[translucent+2])return;
    if(translucent) {
        t3d_fog_set_enabled(true);
        rdpq_mode_fog(RDPQ_FOG_STANDARD);
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
        rdpq_mode_zbuf(true,false);
    }
    light_texture(true);
    light_ink(light.leaf,light.leaf_shade);
    rdpq_mode_alphacompare(0);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    for(int cane=0;cane<2;cane++) {
        Tree *t=visible_tree[translucent+2*cane];
        if(!t)continue;
        if(cane)rdpq_mode_alphacompare(112);
        atlas_upload(cane?ATLAS_BAMBOO:WOOD,NULL);
        for(;t;t=t->next) {
            if(translucent)rdpq_set_fog_color(light_rgba(light.fog,t->alpha));
            t3d_vert_load(tree_mesh(t),0,32);
            if(cane)t3d_tri_draw_strip_and_sync(cane_strip,CANE_COUNT);
            else t3d_tri_draw_strip_and_sync(wood_strip,WOOD_INDEX_COUNT);
        }
    }
    atlas_end();
    if(translucent) {
        rdpq_set_fog_color(light_rgba(light.fog,255));
        rdpq_mode_blender(0);
        rdpq_mode_fog(0);
        t3d_fog_set_enabled(false);
        rdpq_mode_zbuf(true,true);
    }
}

#include "scenery.inc"

static void render_props(void) {
    static const int range[2][6]={{0,48*48,55*55,25*25,24*24,21*21},
                                  {0,78*78,76*76,25*25,24*24,21*21}};
    const int *range2=range[long_view()];
    OverworldStep state;
    float margin=fmaxf(0,st-.45f)*cam_dist*1.42f;
    overworld_start(&state,eye_x+sn*margin,eye_z+cs*margin,sn,cs,long_view()?82:58,long_view()?61:45);
    OverworldSlice row;
    do {
        row=overworld_step(&state);
        for(int i=row.y*COLS+row.min_x;i<row.y*COLS+row.max_x;i++) {
            unsigned tag=prop_start[i],j=tag&4095,to=prop_start[i+1]&4095;
            if(j==to)continue;
            float sx=(i%COLS)*8+4,sz=row.y*8+4;
            float u=sx-eye_x,v=sz-eye_z;
            if(!(tag&4096) && u*u+v*v>31*31)continue;
            if(!in_view(sx,2.5f,sz,9.1f))continue;
            for(;j<to;j++) {
                const Prop *p=&scenery.list[j];
                float x=p->x+.5f,z=p->z+.5f,dx=x-eye_x,dz=z-eye_z;
                float r=p->radius;
                if (dx*dx+dz*dz>range2[p->kind])continue;
                float y=p->y==INT16_MIN?ground_y(x,z):p->y*(1.f/512);
                if(!in_view(x,y+.58f*r,z,r))continue;
                // Recompute the coordinate hash only for visible props.
                unsigned h=seed(p->x-WEST,p->z);
                y_base=y;
                switch(p->kind) {
                    case BLUFF: y_base=0;bluff(p->x,p->z);break;
                    case REEF: y_base=0; reef(p->x,p->z,h,dx*dx+dz*dz,tile(p->x,p->z)=='v',0);break;
                    case GRASS:
                        grass(x,z,h,tile(p->x,p->z)=='g',dx*dx+dz*dz);
                        break;
                    case FLOWERS:flowers(x+.23f,z+.2f);break;
                    case GLINT:ocean(p->x,p->z,tile(p->x,p->z),h);break;
                }
            }
        }
    } while(row.has_more);
    y_base=0;
}

static void signpost(float x,float z) {
    // One sawn board. The writing is part of the wood, so there is no
    // decal or coplanar pale rectangle to shimmer as the camera turns.
    float left=x-.585f,right=x+.585f,back=z-.02f,front=z+.112f;
    float high=1.19f,low=.65f;
    float side=eye_x>x?1.f:-1.f;
    float p=x+side*.085f,q=eye_z>z-.1f?back:z-.18f;
    tex(8,49,0,14,32,P(x-.085f,1.145f,q),P(x+.085f,1.145f,q),
        P(x+.085f,-.18f,q),P(x-.085f,-.18f,q),0xffefd5,0xbc926e);
    tex(8,49,0,14,32,P(p,1.145f,z-.18f),P(p,1.145f,back),
        P(p,-.18f,back),P(p,-.18f,z-.18f),0xbb9782,0x90684b);
    floor_rect(x-.085f,1.145f,z-.18f,.17f,.16f,0xe3aa69);
    if(eye_z>front)
        tex(8,0,0,46,21,P(left,high,front),P(right,high,front),
            P(right,low,front),P(left,low,front),0xfffff4,0xffe5bf);
    if(eye_z<back)
        tex(8,0,22,46,10,P(right,high,back),P(left,high,back),
            P(left,low,back),P(right,low,back),0xeac292,0x9d7b6b);
    float end=side>0?right:left;
    gradient(P(end,high,back),P(end,high,front),P(end,low,front),P(end,low,back),
             0xc8894b,0x80462f);
    if(eye_y>y_base+high)
        tex(8,0,22,46,5,P(left,high,back),P(right,high,back),
            P(right,high,front),P(left,high,front),0xfff4ce,0xffeca4);
    else if(eye_y<y_base+low)
        floor_rect(left,low,back,right-left,front-back,0x704029);
}

static float ax,ay,az,ac,as;
static inline Pt local(float u,float y,float v) {
    return P(ax+ac*u+as*v,ay+y,az+ac*v-as*u);
}
typedef struct {
    float x,y,z,dir;
    int role;
    bool speaking,swimming;
    float step;
} Character;
static Character cast[7];
static unsigned actors;

static void ripple(float x,float z,float r,float thickness,Color tint,int breaks) {
    float inner=r-thickness;
    for(int i=0;i<8;i++) {
        if (breaks&(1<<i)) continue;
        int j=(i+1)&7;
        gradient(P(x+r*dx[i],.045f,z+r*dz[i]),P(x+r*dx[j],.045f,z+r*dz[j]),
                 P(x+inner*dx[j],.045f,z+inner*dz[j]),P(x+inner*dx[i],.045f,z+inner*dz[i]),
                 tint,0x89dadd);
    }
}

// Route 49 has a bird sweeping over the beach and a fish circling in
// the deep pool. Keep both wings on the sloped beach as they flap.
static Pt beach_point(float x,float z) {return P(x,ground_y(x,z)+.055f,z);}
static void roaming_shadow(void) {
    if(!game->roaming || game->area!=ROUTE)return;
    for(int kind=SHADOW_SKY;kind<=SHADOW_DEPTHS;kind++) {
        RouteShadow a;
        if(!route_shadow(game,kind,&a) || !visible(a.x,a.z,1.33f))continue;
        float x=a.x,z=a.z,d=a.dir;
        float wave=wave_sin(clock_s*(kind==SHADOW_SKY?5.17f:8.14f));
        if(kind==SHADOW_SKY) {
            float w=.89f+.23f*wave;
            Color c=0x785451;
            Pt neck=beach_point(x+.29f*d,z),base=beach_point(x-.32f*d,z);
            quad(neck,beach_point(x+.085f*d,z-.19f),base,beach_point(x+.085f*d,z+.19f),c);
            tri(beach_point(x+.51f*d,z),beach_point(x+.17f*d,z-.107f),beach_point(x+.17f*d,z+.107f),c);
            tri(beach_point(x-.11f*d,z),beach_point(x-.63f*d,z-.21f),beach_point(x-.63f*d,z+.21f),c);
            for(int side=-1;side<=1;side+=2) {
                Pt elbow=beach_point(x+.12f*d,z+side*w*.52f);
                Pt aft=beach_point(x-.25f*d,z+side*w*.47f);
                quad(beach_point(x-.21f*d,z),beach_point(x+.24f*d,z),elbow,aft,c);
                tri(aft,elbow,beach_point(x-(.53f-.13f*wave)*d,z+side*w),c);
            }
        } else {
            Color c=0x174880;
            float tail=z+wave*.10f;
            disc(x,.0234f,z,.61f,.31f,0x1e6798);
            disc(x,.03125f,z,.47f,.23f,c);
            tri(P(x-.24f*d,.039f,z),P(x-.74f*d,.039f,tail-.23f),P(x-.74f*d,.039f,tail+.23f),c);
            for(int j=0;j<2;j++) {
                float age=fmodf(clock_s*1.34f+j*.5f,1.f);
                ripple(x-d*age*.37f,z,.48f+.47f*age,.071f*(1-age),0xb0f5ff,j?0x33:0xcc);
            }
        }
    }
}

// One 128-byte IA8 sole for both shoes. The toe is at the top, the arch
// on the inside. Pale ridges separate the tread and the heel impression.
static const uint8_t sole[16][8] __attribute__((aligned(16)))={
    {0,0,0,0,0,0,0,0},
    {0,0x04,0x0c,0x0f,0x0e,0x06,0,0},
    {0,0x0e,0x19,0x19,0x19,0x0f,0x04,0},
    {0,0x0f,0x2c,0x2c,0x2c,0x1b,0x0a,0},
    {0,0x0c,0x05,0x05,0x05,0x07,0x0d,0},
    {0,0x0b,0x1d,0x1d,0x1d,0x1d,0x0c,0},
    {0,0x07,0x2b,0x2b,0x2b,0x2c,0x0a,0},
    {0,0,0xeb,0x38,0x29,0x2a,0x08,0},
    {0,0,0,0xf9,0x26,0x19,0x07,0},
    {0,0,0,0,0xf6,0x26,0x04,0},
    {0,0,0x07,0x0c,0x0f,0x0d,0x04,0},
    {0,0,0x0d,0x2b,0x2b,0x2b,0x05,0},
    {0,0,0x0c,0x1e,0x1e,0x1c,0x04,0},
    {0,0,0xf8,0x1a,0x1a,0x15,0,0},
    {0,0,0,0xf9,0xfb,0xf7,0,0},
    {0,0,0,0,0,0,0,0}
};

static void sand_prints(void) {
    _Static_assert(PRINT_COUNT*4<=BATCH,"The trail fits in one vertex load");
    // Newest first. Expiry of the first mark skips the entire pass.
    for (unsigned i=0;i<game->print_count && i<PRINT_COUNT;i++) {
        const SandPrint *p=&game->prints[(game->print_count-1-i)%PRINT_COUNT];
        float age=clock_s-p->time;
        if (age>=PRINT_SECONDS) break;
        if (!in_view(p->x,ground_y(p->x,p->z),p->z,.3f)) continue;
        int alpha=(int)(215*(1-ease(age,1.45f,PRINT_SECONDS)));
        if (!alpha) continue;
        for (int j=0;j<4;j++) {
            float side=j<2?.137f:-.137f,along=j&1?-.216f:.216f;
            float x=p->x+side*p->dz+along*p->dx,z=p->z-side*p->dx+along*p->dz;
            int s=((j<2)==p->left)?7*32:0;
            uv_point(P(x,ground_y(x,z)+.0234f,z),s,j&1?15*32:0,0xffffff);
            *t3d_vertbuffer_get_color(vtx,cursor+count-1)=0xffffff00u|alpha;
        }
    }
    if (!count) return;
    // Use the same dark and light sand inks as the streamed CI8 beach.
    rdpq_set_env_color(color_from_packed16(light_palette()[145]));
    rdpq_set_prim_color(color_from_packed16(light_palette()[192]));
    rdpq_mode_combiner(RDPQ_COMBINER1((PRIM,ENV,TEX0,ENV),(TEX0,0,SHADE,0)));
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_filter(FILTER_BILINEAR);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    surface_t img=surface_make_linear((void*)sole,FMT_IA8,8,16);
    rdpq_tex_upload(TILE0,&img,NULL);
    submit();
    rdpq_mode_blender(0);
    rdpq_mode_zbuf(true,true);
}

static void wake(void) {
    for(int j=0;j<WAKE_COUNT;j++) {
        const Wake *w=&game->wake[j];
        float age=clock_s-w->time;
        if(age<0 || age>.486f) continue;
        float t=age*2.055f;
        if(!w->board) {
            ripple(w->x,w->z,.174f+.61f*t,.103f-.084f*t,
                   t<.55f?0xfafff4:0xb1fff4,t<.46f?0x44:0x99);
        } else {
            ax=w->x;az=w->z;ay=.04f;ac=cosf(w->dir);as=sinf(w->dir);
            float width=.44f+.845f*t,foam=.184f*(1-t);
            for(int k=-1;k<=1;k+=2) {
                float end=k*width;
                gradient(local(end,0,.32f),local(end+k*.18f,0,-.38f),
                        local(end+k*(.18f-foam),0,-.456f),local(end-k*foam,0,.14f),
                        t<.52f?0xeefff7:0x86deed,0x73d7e7);
            }
        }
    }
}

static inline Pt deck(BoardTilt t,float u,float y,float v) {
    float h=t.sr*u+t.cr*y;
    return local(t.cr*u-t.sr*y,t.cp*h-t.sp*v,t.sp*h+t.cp*v);
}

static void surfboard(float x,float y,float z,float dir) {
    BoardTilt tilt=board_tilt(game);
    ax=x; az=z; ay=y; ac=cosf(dir); as=sinf(dir);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        float u=dx[i]*.498f,v=dz[i]*1.09f;
        float a=dx[j]*.498f,b=dz[j]*1.09f;
        float h=v>1?.14f:0,k=b>1?.14f:0;
        tri(deck(tilt,0,0,0),deck(tilt,u,h,v),deck(tilt,a,k,b),0xff6634);
        quad(deck(tilt,u,h,v),deck(tilt,a,k,b),deck(tilt,a,k-.105f,b),deck(tilt,u,h-.105f,v),0xffe796);
        tri(deck(tilt,.016f,.007f,0),deck(tilt,u*.87f,h*.87f,v*.87f),deck(tilt,a*.87f,k*.87f,b*.87f),0xffbf3a);
    }
    quad(deck(tilt,-.074f,.018f,-.992f),deck(tilt,.074f,.018f,-.992f),
         deck(tilt,.074f,.018f,.77f),deck(tilt,-.074f,.018f,.77f),0xfffee5);
    if (game->speed>.1f) for (int i=-1;i<=1;i+=2) {
        float r=game->ride*(.073f*wave_sin(11*clock_s+1.82f*i)+.25f*fmaxf(0,i*game->bank));
        gradient(local(i*.42f,-.056f,.39f),local(i*.62f,-.022f+r*.29f,-.31f),
                 local(i*(.93f+r),.03f-y,-1.34f),local(i*.37f,.02f-y,-.83f),0xf5ffef,0x84dce9);
        tri(local(i*.51f,-.036f,-.12f),local(i*(.63f+r),.046f+r,-.46f),
            local(i*(.79f+r),-.082f,-.85f),0xe6ffff);
    }
}

#include "saddle.inc"

static void person(float x,float z,float dir,int role,bool speaking,bool swimming) {
    float y=field_height(x,z);
    if(swimming) {
        float swell=wave_sin(2.67f*clock_s+.83f*x+.3f*z);
        y=-1.12f+.049f*swell;
        ripple(x,z,.47f+.047f*swell,.056f,0xe3fcff,0x24);
        ripple(x,z,.64f+.061f*swell,.023f,0xa6edf5,0x5a);
    } else if(!role && field_mount) {
        water_rider(&x,&y,&z,dir);
    } else if (role==0 && game->sailing) {
        y+=.092f+.016f*wave_sin(clock_s*4.76f);
        surfboard(x,y,z,dir);
        y+=.024f;
    } else {
        char t=ground_at(x,z);
        Color shadow=field_district==DIST_CAVE?0x1d1629:t==','?0x369baf:t=='|'?0x945537:
            (t=='=' || t==':')?0xc6a16d:0x579d4d;
        float size=role?1:1-1.24f*game->hop*(1-game->hop);
        bool plank=spring_deck(x,z)>=0;
        if(plank)shadow=0x773a21;
        if(wet(t) || t=='|') disc(x,y+.033f,z+.02f,.438f*size,.32f*size,shadow);
        else {
            // Drape the contact shadow over the actual ground triangles.
            if(count>BATCH-9) submit();
            int k=count;
            vertex(P(x,y+.039f,z),shadow);
            for(int j=0;j<8;j++) {
                float u=x+.438f*size*dx[j],v=z+.325f*size*dz[j];
                vertex(P(u,(plank?field_height(u,v):ground_y(u,v))+.038f,v),shadow);
                face(k,k+1+j,k+1+((j+1)&7));
            }
        }
        if(t==',' && (role || !game->hop)) {
            ripple(x,z,.42f+.066f*wave_sin(4*clock_s+role),.063f,0xe2fff6,0x11);
            y-=.055f;
        } else y+=.021f;
        if (!role && game->hop) y=player_height(game)+.021f;
        if(!role && game->mount.kind==RIDE_BOARD) {
            y+=.21f;
            skateboard(x,y,z,dir);
            y+=.025f;
        }
    }
    assert(actors<7);
    cast[actors++]=(Character){x,y,z,dir,role,speaking,swimming,0};
}

#include "pickup.inc"

// Both shells, the band and the raised latch share the same polar order.
// The field pickup turns its front toward the view like the original icon.
static void belt(int k,int n) {
    for (int i=0;i<n;i++) {
        int a=k+i,b=k+(i+1)%n;
        face(a,b,b+n);face(a,b+n,a+n);
    }
}
// Local spin axis lies across the throw, canted slightly toward the
// viewer so the centre button and equatorial seam both describe an arc.
static void ball_shell(float x,float y,float z,float size,uint16_t id,float rotation,float open) {
    submit();
    float k=size*.00246f;
    float tilt=fminf(.68f,.16f+.67f*st);
    float c=cosf(tilt),s=sinf(tilt),co=cosf(rotation),si=sinf(rotation);
    float lid=open?1.23f*open:0,base=-.51f*open;
    float lc=cosf(lid),ls=sinf(lid),bc=cosf(base),bs=sinf(base);
    int start=0;
    for(int j=0;j<3;j++) {
        int n=j==2?63:31;
        for (int i=0;i<n;i++) {
            const PickupVertex *p=&pickup_mesh[start+i];
            float py=p->y,pz=p->z;
            if(open>0) {
                // Hinge both shells on the rear edge. The button follows
                // the top. The two halves no longer share a solid belt.
                bool top=j==0 || (j==2 && (i<10 || i>=20));
                float ca=top?lc:bc,sa=top?ls:bs;
                py=p->y*ca+(p->z+96)*sa;
                pz=(p->z+96)*ca-p->y*sa-96;
            }
            float u=p->x*k,v=(py*c+pz*s)*k,w=(pz*c-py*s)*k;
            if(rotation!=0) {
                const float a=.9063078f,b=.4226183f;
                float axis=a*u+b*w, along=b*u-a*w;
                float rolled=along*co+v*si;
                v=v*co-along*si;
                u=a*axis+b*rolled;
                w=b*axis-a*rolled;
            }
            Color shade=ball_color(id,start+i,p->color);
            if(open>0 && j==2 && i<20)shade=color_mix(shade,0xc0ffff,(unsigned)(open*256));
            vertex(P(x+cs*u+sn*w,y+v,z+cs*w-sn*u),shade);
        }
        if(j!=2) {
            belt(0,10);belt(10,10);
            for(int i=0;i<10;i++) face(20+i,20+(i+1)%10,30);
        } else {
            if(open>0) {
                for(int cap=0;cap<20;cap+=10)
                    for(int i=1;i<9;i++)face(cap,cap+i,cap+i+1);
            } else belt(0,10);
            belt(20,14);belt(34,14);
            for(int i=0;i<14;i++) face(48+i,48+(i+1)%14,62);
        }
        submit();
        start+=n;
    }
}
static void ball_spin(float x,float y,float z,float size,uint16_t id,float rotation) {
    ball_shell(x,y,z,size,id,rotation,0);
}
static void ball_model(float x,float y,float z,float size) {
    ball_spin(x,y,z,size,BAG_POKE_BALL,0);
}
static void item_ball(float x,float y,float z,float size) {
    ball_model(x,y,z,size);
    float floor=field_height(x,z);
    // A narrow contact shadow follows the same terrain as Orange.
    if (y-floor>.49f) return;
    Color shadow=ground_at(x,z)==':'?0xbc895a:0x457e4d;
    for(int j=0;j<8;j++) {
        float u=x+.206f*dx[j],v=z+.175f*dz[j];
        vertex(P(u,field_height(u,v)+.024f,v),shadow);
    }
    for(int j=1;j<7;j++)face(0,j,j+1);
}

#include "plants.inc"
#include "conch.inc"

// A four-point reflection over the ground. The bright core remains
// visible in tall grass and on moving water for the whole pickup window.
static void ground_twinkle(const FieldDrop *drop) {
    float x=drop->x+.5f,z=drop->z+.5f;
    if(!visible(x,z,1))return;
    float y=field_height(x,z)+(tile(x,z)=='g'?.58f:.245f);
    float a=.225f+.079f*wave_sin(clock_s*7);
    float b=.69f*a;
    if(count>BATCH-9 || index_count>6*BATCH-24)submit();
    int k=count;
    vertex(P(x,y,z),0xffffff);
    for(int i=0;i<8;i++) {
        float w=(i&1)?.058f:b,h=(i&1)?.058f:a;
        vertex(P(x+cs*w*dx[i],y+h*dz[i]*ct,z-sn*w*dx[i]-h*dz[i]*st),
               (i&1)?0xfffbc0:0xffc433);
        face(k,k+1+i,k+1+((i+1)&7));
    }
}
#include "shore_motion.inc"
#include "shore_actors.inc"

static void event_models(void) {
    pet_count=0;
    if(game->drop.item && !game->clock.editing && field_starfall(game))ground_twinkle(&game->drop);
    if(game->guest && visible(game->guest_x,game->guest_z,2.f))
        person(game->guest_x,game->guest_z,game->guest_dir,game->guest,game->guest_speaking,false);
    for (int i=0;i<spot_count;i++) {
        const Spot *s=field_spot(game,i);
        float x=s->x+.5f,z=s->z+.5f;
        if(shore_hidden(game,i) || (dig_shell(i) && !collected(game,V_BOX)))continue;
        ShorePose p={.x=x,.z=z};
        if(game->direction && (s->type==LOCAL || s->type==CREATURE)) {
            shore_pose(game,i,&p);x=p.x;z=p.z;
        }
        if(s->type==BERRY || s->type==TREE) {plant_at(i,x,z);continue;}
        bool held=game->gathering && game->dialog==i && game->reach>=GRASP_TIME;
        if (s->type==DOOR || (collected(game,i) && !held) || !visible(x,z,1.75f)) continue;
        float u=x-eye_x,v=z-eye_z,d2=u*u+v*v;
        if(s->type==LOCAL && game->dialog!=i && !game->direction && d2>35*35)continue;
        float y=field_height(x,z)+.22f+.056f*wave_sin(3.9f*clock_s+i);
        int kind=dig_required(game,i)?BURIED:s->type;
        if(kind==SHELL) {
            y=field_height(x,z)+.004f*CONCH_LIFT;
            if(dig_shell(i) && game->shell_time>0) {
                float t=game->shell_time/.54f;
                y+=3.38f*t*(1-t);
            }
        }
        if (s->type==ITEM) y=field_height(x,z)+.287f+.027f*wave_sin(3.4f*clock_s+x);
        float size=1;
        if (held) {
            float u,v,h;
            actor_grip(game,&u,&h,&v);
            h+=field_height(game->x,game->z)+.021f;
            float k=ease(game->reach,GRASP_TIME,.585f);
            size=1-ease(game->reach,.683f,.855f);
            if(size<.05f)continue;
            x+=(u-x)*k;y+=(h-y)*k;z+=(v-z)*k;
        }
        // A pickup this far away spans five pixels at most. Keep its
        // colors and contact point without animating the latch or shell
        // ridges until the player is close enough to see them.
        if(!held && d2>24*24) {
            if(kind==ITEM) {
                gem(x,y,z,.237f,.227f,.237f,0xff3415);
                gem(x,y,z,.237f,-.229f,.237f,0xfff9ef);
                continue;
            }
            if(kind==SHELL) {
                gem(x,y,z,.345f,.19f,.23f,0x55ceff);
                gem(x,y,z,.345f,-.24f,.23f,0x144aa3);
                continue;
            }
        }
        switch(kind) {
        case SIGN: y_base=field_height(x,z);signpost(x,z);y_base=0;break;
        case SMASH:
            cracked_rock(x,field_height(x,z),z);
            break;
        case CREATURE:
            field_pet(i,x,field_height(x,z),z,&p);
            break;
        case LOCAL: {
            bool speak=game->dialog==i;
            if(field_district && !speak && !cast_visible(x,field_height(x,z),z,VIEW_TAN))break;
            bool swimming=false;
            int c=0;
            int role=field_district?shore_events[i].value:i-5;
            if(field_district) {
                int area=shore_events[i].area,obj=shore_events[i].index;
                c=challenger_id(area,obj);
                // Route 52 also has two walking swimmers on shore.
                swimming=area==ROUTE52 && obj>=4 && obj<=8 && wet(ground_at(x,z));
                if(area==TANGELO && obj>=4 && obj<=6)c=CH_GRUNT;
                if(!c && (unsigned)obj<16 && shore_outfits[area][obj])
                    role=actor_costume(shore_outfits[area][obj]);
                role=shore_costume(c,role);
            }
            if(actors<6) {
                unsigned n=actors;
                float dir=p.face?p.dir:resident_direction(i,c,x,z,.26f*wave_sin(clock_s*.48f+i));
                person(x,z,dir,role,speak,swimming);
                if(actors>n) {
                    cast[n].y+=p.lift;
                    cast[n].step=p.step;
                }
            }
            break;
        }
        case SHELL:
            conch(x,y,z,size,held);
            break;
        case ITEM:
            item_ball(x,y,z,size);
            break;
        case BURIED:case DIG:
            if (held || wave_sin(4*clock_s+i)>.27f) {
                floor_rect(x-.14f*size,y,z-.03f*size,.28f*size,.06f*size,0xffffff);
                floor_rect(x-.03f*size,y+.016f,z-.14f*size,.06f*size,.28f*size,0xfffa9c);
            }
            break;
        default: break;
        }
        y_base=0;
    }
}

// A band of sunlit headlands beyond the playable coastline. The peaks use
// different profiles around the compass to give the player fixed bearings.
static void islands(float angle,float width,float high,int n,Color day,Color shade_tint) {
    float a=sinf(angle),b=cosf(angle);
    if (a*sn+b*cs<.41f) return;
    bool cached=headlands!=NULL;
    float x=cached?origin_x-a*79:eye_x-a*79-(eye_x-100)*.063f;
    float z=cached?origin_z-b*79:eye_z-b*79-(eye_z-112)*.063f;
    if(!full_daylight) {
        day=light.ridge+day-0x85abbc;
        shade_tint=light.ridge_shade+shade_tint-0x6792b3;
    }
    // Two western peaks share noise seeds 3 and 4 with northern ones.
    // They can be queued together, so each needs separate RSP storage.
    unsigned slot=angle>5.f?(n==3?0:10):n;
    IslandRim *r=cached?&headlands->ridge[slot]:NULL;
    if(r && r->day==day && r->shade==shade_tint && r->base==light.ridge_base) {
        t3d_vert_load(r->vertices,0,64);
        t3d_quad_draw_unindexed(0,16);
        t3d_tri_sync();
        return;
    }
    const float rim[][17]={
        {0,.15f,.21f,.23f,.34f,.58f,.68f,.84f,.83f,.89f,.49f,.47f,.32f,.13f,.1f,.06f,0},
        {0,.05f,.36f,.34f,.49f,.69f,.98f,.93f,.63f,.42f,.52f,.56f,.48f,.31f,.38f,.31f,0},
        {0,.08f,.21f,.25f,.31f,.35f,.36f,.36f,.48f,.62f,.91f,1,.95f,.61f,.33f,.03f,0}
    };
    float rise=!cached && game->mount.kind==RIDE_FLY?.69f*eye_y:0;
    Pt last={0},lower={0};
    for(int i=0;i<=16;i++) {
        unsigned h=seed(i,n);
        float q=width*(i*.125f-1);
        float t=(i==0 || i==16)?0:rim[n%3][i]*(.78f+(h&31)*.011f);
        Pt top=P(x+b*q,rise+high*t,z-a*q);
        float p=q-width*.089f*(i>8?-1:1);
        Pt base=P(x+b*p,rise-.5f,z-a*p);
        if(i) {
            Color c=i%3==n%3?shade_tint:day;
            if(r)quad_vertices(r->vertices+2*(i-1),0,0,1,1,last,top,base,lower,c,light.ridge_base);
            else gradient(last,top,base,lower,c,light.ridge_base);
        }
        last=top;lower=base;
    }
    if(r) {
        r->day=day;r->shade=shade_tint;r->base=light.ridge_base;
        data_cache_hit_writeback(r->vertices,sizeof(r->vertices));
        t3d_vert_load(r->vertices,0,64);
        t3d_quad_draw_unindexed(0,16);
        t3d_tri_sync();
    }
}

// Fixed celestial bearings. The field camera can turn through a complete
// circle without moving the moon or dragging the stars across the horizon.
// A camera-centred sky wraps once around the horizon. Each 30-degree
// panel takes one 4 KiB intensity page. Reflect the four patterns between
// sectors so no view contains a repeated constellation.
enum { SKY_SIDES=12, SKY_PAGES=4, SKY_W=128, SKY_H=64, TWINKLES=8 };
typedef struct { float x,z; } SkyEdge;
typedef struct { float a,b,altitude; } Star;
static Star twinkles[TWINKLES];
static SkyEdge sky_ring[SKY_SIDES];
// On a base console the night sky and the daylight ridges share
// 16 KiB. Leave the tiles alone through the entire night, even if
// the camera tilts down and no stars are currently in the frame.
typedef uint8_t StarPages[SKY_PAGES][SKY_W*SKY_H/2];
static union { StarPages stars; Headlands hills; } sky_store __attribute__((aligned(16)));
_Static_assert(sizeof(Headlands)<=sizeof(StarPages),"Daylight horizon must fit the star atlas");
static int sky_density=-1;
static void prepare_sky(void) {
    if(land_room==WIDE_SLOTS)return;
    if(light.stars<20) {
        if(!headlands) {
            headlands=&sky_store.hills;
            init_headlands(headlands);
            sky_density=-1;
        }
    } else headlands=NULL;
}
static __attribute__((optimize("Os"))) void paint_stars(int density) {
    // Reuse the normal sky pages for starfall. Black gutters keep bilinear
    // samples in bounds. Stars stay fixed at each brightness level.
    memset(sky_store.stars,0,sizeof(sky_store.stars));
    sky_density=density;
    for(int k=0;k<SKY_PAGES;k++) {
        for(int n=0;n<18;n++) {
            unsigned r=seed(k+12,n+113);
            int x0=5+(n%6)*21+(r&15),y0=4+(n/6)*21+((r>>4)%14);
            int l=6+((r>>12)%10);
            for(int y=-1;y<=1;y++) for(int x=-1;x<=1;x++) {
                int v=l-(abs(x)+abs(y))*10;
                if(v<=0) continue;
                int i=(y0+y)*SKY_W+x0+x;
                sky_store.stars[k][i>>1]|=v<<((i&1)?0:4);
            }
        }
        if(density)for(int n=0;n<222;n++) {
            unsigned r=seed(24+k,n+1037);
            int i=(2+((r>>8)%60))*SKY_W+2+(r%124);
            int v=(2+((r>>20)%11))*density/4;
            sky_store.stars[k][i>>1]|=v<<((i&1)?0:4);
        }
    }
    data_cache_hit_writeback(sky_store.stars,sizeof(sky_store.stars));
}
static void init_sky(void) {
    for(int i=0;i<SKY_SIDES;i++) {
        float yaw=i*.523598776f;
        sky_ring[i]=(SkyEdge){sinf(yaw)*84,cosf(yaw)*84};
    }
    for(int i=0;i<TWINKLES;i++) {
        float angle=i*.785398163f+.137f;
        twinkles[i]=(Star){sinf(angle),cosf(angle),11+(seed(i,54)&7)};
    }
}
static void sky_point(Pt p,Color c,int alpha) {
    vertex(p,c);
    *t3d_vertbuffer_get_color(vtx,cursor+count-1)=(c<<8)|alpha;
}
#include "sky_weather.inc"
#include "bath_steam.inc"

static void starfield(void) {
    if(light.stars<20 || st>.44f) return;
    float stars=sky_weather && sky_weather->visible==SKY_STARFALL?sky_weather->strength:0;
    int density=(int)(stars*4+.5f);
    if(sky_density!=density)paint_stars(density);
    if(stars)starfall_sky(stars);
    // Transparent texels occupy almost the entire page. Discard them
    // before framebuffer blending on the RDP.
    rdpq_mode_alphacompare(4);
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,PRIM),(TEX0,0,PRIM,0)));
    rdpq_set_prim_color(light_rgba(0xd0eaff,light.stars));
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    // The edges are shared in 3D. Distances and angles stay fixed when
    // walking, turning through north or looking down from the high camera.
    for(int i=0;i<SKY_SIDES;i++) {
        const SkyEdge *a=&sky_ring[i],*b=&sky_ring[(i+1)%SKY_SIDES];
        if((a->x+b->x)*sn+(a->z+b->z)*cs<100.f) continue;
        surface_t page=surface_make_linear(sky_store.stars[i%SKY_PAGES],FMT_I4,SKY_W,SKY_H);
        rdpq_tex_upload(TILE0,&page,NULL);
        int l=(i/4==1?127:0)*32+8,r=127*32+16-l;
        int t=(i/4==2?63:0)*32+8,h=63*32+16-t;
        float top=eye_y+29,base=eye_y+3;
        uv_point(P(eye_x-b->x,top,eye_z-b->z),r,t,0xffffff);
        uv_point(P(eye_x-b->x,base,eye_z-b->z),r,h,0xffffff);
        uv_point(P(eye_x-a->x,top,eye_z-a->z),l,t,0xffffff);
        uv_point(P(eye_x-a->x,base,eye_z-a->z),l,h,0xffffff);
        if(stars && st<.18f) {
            // A second reflected band preserves the size of a star even
            // when the higher sky is visible above the default frustum.
            uv_point(P(eye_x-b->x,top+26,eye_z-b->z),l,h,0xffffff);
            uv_point(P(eye_x-b->x,top,eye_z-b->z),l,t,0xffffff);
            uv_point(P(eye_x-a->x,top+26,eye_z-a->z),r,h,0xffffff);
            uv_point(P(eye_x-a->x,top,eye_z-a->z),r,t,0xffffff);
        }
        submit();
    }
    rdpq_mode_alphacompare(0);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    // At 45 degrees apart, at most two can fall in the horizontal FOV.
    for(int i=0;i<TWINKLES;i++) {
        const Star *s=&twinkles[i];
        float angle=s->a*sn+s->b*cs;
        if(angle<.806f || (s->altitude-1.1f)*(ct+st*VIEW_TAN)>angle*84*(ct*VIEW_TAN-st)) continue;
        float x=eye_x-s->a*84,z=eye_z-s->b*84,h=eye_y+s->altitude;
        float u=s->b*.91f,v=-s->a*.91f;
        int power=light.stars*(.64f+.36f*wave_sin(clock_s*2.45f+i*4.1f));
        int k=count;
        sky_point(P(x,h,z),0xfff5cb,power);
        sky_point(P(x+u,h,z+v),0xfff5cb,0);
        sky_point(P(x,h+1.08f,z),0xfff5cb,0);
        sky_point(P(x-u,h,z-v),0xfff5cb,0);
        sky_point(P(x,h-1.08f,z),0xfff5cb,0);
        face(k,k+1,k+2);face(k,k+2,k+3);face(k,k+3,k+4);face(k,k+4,k+1);
    }
}
static void luminary(float bearing,float h,float radius,int weight,bool moon) {
    float a=sinf(bearing),b=cosf(bearing);
    if (weight<=0 || a*sn+b*cs<.68f) return;
    h+=eye_y;
    float x=eye_x-a*84,z=eye_z-b*84;
    // A feathered halo, then the sun disc or crescent. The far mountain
    // and cloud layers are drawn afterwards and can occlude both.
    if(count>BATCH-46)submit();
    int k=count;
    Color haze=moon?0x91bbff:0xffc34b;
    sky_point(P(x,h,z),haze,weight*(moon?54:132)/255);
    for(int j=0;j<8;j++) {
        float u=dx[j]*radius*3.3f;
        sky_point(P(x+b*u,h+dz[j]*radius*3.3f,z-a*u),haze,0);
        face(k,k+1+j,k+1+((j+1)&7));
    }
    for(int j=0;j<=12;j++) {
        float t=(j-6)*(.26179939f),r=cosf(t)*radius,v=sinf(t)*radius;
        float l=-r+(moon?v*.19f:0),u=moon?-.47f*r*r/radius+v*.19f:r;
        Color col=moon?0xfff5ce:color_mix(0xffc24e,0xffffd2,21*j);
        int p=count;
        sky_point(P(x+l*b,h+v,z-l*a),col,weight);
        sky_point(P(x+u*b,h+v,z-u*a),col,weight);
        if(j) {face(p-2,p-1,p);face(p-1,p+1,p);}
    }
}
static void celestial(void) {
    if(!light.stars && !light.sunrise && !light.sunset && !light.moon) return;
    if(st>.46f)return;
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    starfield();
    if(light.sunrise) luminary(-1.19f,11.8f,4.23f,light.sunrise,false);
    if(light.sunset) luminary(1.096f,11.2f,5.1f,light.sunset,false);
    if(light.moon) luminary(1.024f,14.f,3.81f,light.moon,true);
    submit();
    rdpq_mode_blender(0);
}

static void skyline(void) {
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    float x=eye_x-sn*90,z=eye_z-cs*90;
    float u=cs*108,v=-sn*108;
    // With a high camera the water mesh reaches the far clip before
    // the horizon. Extend it in the fog color and keep the distant ridge
    // and cloud banks together, beyond the reachable coastline.
    bool air=game->mount.kind==RIDE_FLY;
    float h=air?.69f*eye_y:0;
    if(air) {
        quad(P(x-u,-42,z-v),P(x+u,-42,z+v),P(x+u,h*.66f,z+v),P(x-u,h*.66f,z-v),light.fog);
        gradient(P(x-u,h*.66f,z-v),P(x+u,h*.66f,z+v),P(x+u,h,z+v),P(x-u,h,z-v),
                 light.fog,color_mix(light.horizon,light.shore,108));
    } else gradient(P(x-u,-42,z-v),P(x+u,-42,z+v),P(x+u,0,z+v),P(x-u,0,z-v),light.deep,light.shore);
    gradient(P(x-u,h,z-v),P(x+u,h,z+v),P(x+u,h+19,z+v),P(x-u,h+19,z-v),light.horizon,light.sky);
    gradient(P(x-u,h+19,z-v),P(x+u,h+19,z+v),P(x+u,h+61,z+v),P(x-u,h+61,z-v),light.sky,light.zenith);
    if(air || st<.025f)
        quad(P(x-u,h+61,z-v),P(x+u,h+61,z+v),P(x+u,h+106,z+v),P(x-u,h+106,z-v),light.zenith);
    submit();

    prepare_sky();
    celestial();
    // Slow cloud drift above the haze line.
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_alphacompare(110);
    rdpq_mode_combiner(RDPQ_COMBINER_TEX_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    atlas_upload(11,NULL);
    for(int i=0;i<15;i++) {
        float angle=(i*6.283185f)/15.f+.011f*(i%5)+clock_s*.0022f;
        float a=sinf(angle),b=cosf(angle);
        if(a*sn+b*cs<.55f) continue;
        float cx=eye_x-a*83,cz=eye_z-b*83;
        float w=12+(seed(13,i)&15),h=w*(i%3?.61f:.34f);
        if(i&1) w=-w;
        float y=2.4f+(seed(i,3)&7)+(i%3==0?6.6f:0);
        if(sky_weather && sky_weather->visible==SKY_STARFALL) {
            y+=(2.3f-y)*.73f*sky_weather->strength;
            h*=1-.43f*sky_weather->strength;
        }
        if(air)y+=eye_y*.69f;
        if(count>BATCH-4) submit();
        face(count,count+1,count+2);face(count,count+2,count+3);
        uv_point(P(cx-b*w,y+h,cz+a*w),0,0,light.cloud);
        uv_point(P(cx+b*w,y+h,cz-a*w),2016,0,light.cloud);
        uv_point(P(cx+b*w,y,cz-a*w),2016,992,light.cloud_low);
        uv_point(P(cx-b*w,y,cz+a*w),0,992,light.cloud_low);
    }
    submit();
    atlas_end();
    rdpq_mode_alphacompare(0);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    if(headlands) {
        // Use the same parallax frame on both shores. Moving across a
        // channel changes local coordinates by up to 120 field units.
        float x=eye_x,z=eye_z;
        if(long_view() && field_district==DIST_TANGELO && !air) {
            x-=64;
            z-=116+channel_bend;
        }
        float delta[]={SCALE*(eye_x-origin_x-(x-100)*.063f),SCALE*h,
                       SCALE*(eye_z-origin_z-(z-112)*.063f)};
        T3DMat4FP *background_shift=&headlands->shift;
        t3d_mat4fp_set_pos(background_shift,delta);
        data_cache_hit_writeback(background_shift,sizeof(*background_shift));
        t3d_matrix_push(background_shift);
    }
    islands(-.37f,29,9,1,0x85abbc,0x6792b3);
    islands(.14f,31,19,3,0x8dabc1,0x788db3);
    islands(.36f,25,7,4,0x6da9b2,0x598eae);
    islands(1.38f,33,19,7,0x8db1cb,0x728eb6);
    islands(1.67f,24,8,2,0x7aa9ae,0x6996a7);
    islands(2.53f,34,14,6,0x88b3c6,0x6b97b4);
    islands(2.26f,19,6,5,0x6fa7b5,0x6499b1);
    islands(3.06f,28,5.4f,8,0x80abc0,0x6a99b3);
    islands(4.19f,22,6,9,0x89b2b9,0x75a5b5);
    islands(5.17f,31,13,3,0x899fc0,0x7495ae);
    islands(5.46f,24,8.5f,4,0x7ba7aa,0x6194a1);
    if(headlands)t3d_matrix_pop(1);
    submit();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}

static unsigned scene_district;
// Fly and Dive share the field's terrain memory. A fade can render
// several frames at mount time zero, all using the same cached data.
static int resident_ride;
static void refresh_district(void) {
    if(scene_district==field_district)return;
    rspq_wait();
    sound_service();
    overworld_set_district(field_district);
    peer_load();
    load_scenery();
    init_ground();
    init_ledges();
    sound_service();
    district_houses();
    sound_service();
    scene_district=field_district;
}

void scene_init(void) {
    scene_district=field_district;
    init_distance();
    overworld_init();
    peer_load();
    t3d_init((T3DInitParams){});
    actors_init();
    init_plants();
    shoal_init();
    eddy_init();
    coin_init();
    load_scenery();
    init_ground();
    init_ledges();
    district_houses();
    init_sky();
    viewport=t3d_viewport_create();
    vtx=malloc(sizeof(T3DVertPacked)*RING/2);
    assert(vtx);
    t3d_viewport_set_projection(&viewport,T3D_DEG_TO_RAD(54.f),SCALE*.58f,SCALE*112);
}

// Look for terrain crossing the sight line. Raising only the eye would
// change the projection without updating the culling cone. Instead tilt
// the complete camera and release it gradually after passing a cliff.
static float safe_pitch(const Game *g,float pitch,float lead,float floor_y) {
    static float last_x,last_z,last_time,last_lift;
    float reach=cam_dist*cosf(pitch)-lead;
    float grade=0;
    for (float d=.36f;d<reach+.49f;d+=.49f) {
        float u=g->x+sn*d,v=g->z+cs*d;
        if (u<0 || v<0 || u>=WIDTH || v>=HEIGHT) continue;
        int x=(int)u&~1,z=(int)v&~1;
        float h=ground_y(u,v);
        if (cliff(x,z)) {
            int id=block_at(x,z);
            float cover=town_map()?yard_cover(id):((id==0x45 || id==0x47)?.93f:0);
            if(cover>0)h+=cover;
            else {
                float a=(u-x)*.5f,b=(v-z)*.5f;
                h=(crest(x,z).y*(1-a)+crest(x+2,z).y*a)*(1-b)
                 +(crest(x,z+2).y*(1-a)+crest(x+2,z+2).y*a)*b;
            }
        }
        grade=fmaxf(grade,(h-floor_y+(cliff(x,z)?.10f:-.28f))/d);
    }
    float required=grade>.3f?atanf(grade)-.163f:0;
    float lift=fmaxf(0,fminf(1.195f,required)-pitch);
    float dt=g->time-last_time;
    if(dt>0 && dt<.2f && fabsf(g->x-last_x)+fabsf(g->z-last_z)<2.5f)
        lift=last_lift+(lift-last_lift)*fminf(1,dt*(lift>last_lift?14.f:4.f));
    last_lift=lift;last_time=g->time;last_x=g->x;last_z=g->z;
    return fminf(1.28f,pitch+lift);
}
static void particles_retire(void);
static void camera(const Game *g,int budget,float push) {
    monsters_enter_field();
    particles_retire();
    float talk=g->conversation*g->conversation*(3-2*g->conversation);
    ShoreShot q={0};
    bool guided=talk>0 && shore_shot(g,&q);
    float turn=g->talk_turn;
    if(guided)turn=atan2f(sinf(q.yaw-g->yaw),cosf(q.yaw-g->yaw));
    float yaw=g->yaw+turn*talk;
    cs=cosf(yaw); sn=sinf(yaw);
    cam_dist=g->distance;
    float near=fmaxf(0, (DEFAULT_DISTANCE-cam_dist)/(DEFAULT_DISTANCE-CLOSE_DISTANCE));
    float wide=fminf(1,fmaxf(0,(cam_dist-DEFAULT_DISTANCE)/(HIGH_DISTANCE-DEFAULT_DISTANCE)));
    float pitch=fminf(1.28f,g->tilt+.54f*wide);
    pitch+=((guided?q.pitch:.18f)-pitch)*talk;
    if(guided)cam_dist+=(q.distance-cam_dist)*talk;
    float lead=(1.04f-.91f*near)*(1-talk);
    float floor_y=g->hop ? jump_floor(g) : field_height(g->x,g->z);
    if(push>0) {
        // Interpolate magnification. The sweep reads at both limits of
        // the field camera without changing the player's zoom or orbit.
        float end=fminf(2.57f,cam_dist*.55f);
        cam_dist/=1+push*(cam_dist/end-1);
        lead*=1-push;
        pitch+=(.269f-pitch)*push;
    }
    if(field_district==DIST_CAVE)pitch=cavern_pitch(g,pitch,talk,push);
    else if(!guided)pitch=safe_pitch(g,pitch,lead,floor_y);
    if(g->grove>0 && g->area==MIKAN && !guided) {
        float locked=ease(g->grove,0,1)*(1-talk)*(1-push)*(1-fminf(1,g->framing));
        pitch+=(1.373f-pitch)*locked;
        cam_dist+=(10.92f-cam_dist)*locked;
        lead*=1-locked;
        near*=1-locked;
    }
    // Lift the gaze at the very top of the C-Up range during starfall.
    // Raise the look target as well, keeping the eye clear of the shore.
    float gaze=g->weather.visible==SKY_STARFALL && !g->flight.active ?
               (1-ease(pitch,.089f,.205f))*(1-talk)*(1-push)*g->weather.strength:0;
    pitch-=.212f*gaze;
    ct=cosf(pitch);st=sinf(pitch);
    lead*=fminf(1,ct*1.6f);
    float target=floor_y+1.42f-.28f*near-.292f*talk;
    if(g->mount.kind==RIDE_SURF) {
        Saddle ride=saddle(&g->mount);
        target+=(ride.seat-ride.draft-(g->mount.tow?.72f:.36f))*ride_ease(g->mount.blend)*(1-talk);
        cam_dist+=.96f*ride_ease(g->mount.blend)*(1-talk)*(1-push);
    }
    target+=gaze*cam_dist*(.19f-.055f*near);
    if(push>0)target+=(floor_y+1.03f-target)*push;
    if (g->gathering)
        target-=.36f*ease(g->reach,-STEP_TO_PICKUP,.24f)*(1-ease(g->reach,.60f,1));
    // Keep a guide who has run ahead in view without zooming in on the player.
    float framing=fmaxf(talk,g->framing);
    float guide=ease(framing,1,1.73f);
    lead*=1-guide;
    target-=.58f*guide;
    if(framing>0) target+=(field_height(g->x+2*g->talk_x,g->z+2*g->talk_z)-floor_y)*.5f*framing;
    focus_x=g->x-sn*lead+framing*g->talk_x;
    focus_z=g->z-cs*lead+framing*g->talk_z;
    if(guided) {
        focus_x=g->x-sn*lead+(q.x-g->x)*talk;
        focus_z=g->z-cs*lead+(q.z-g->z)*talk;
        target+=(q.y-target)*talk;
    }
    if(g->flight.landing) {
        const RoofFlight *b=&g->flight;
        float t=b->time;
        float track=ease(t,1.12f,4.6f),low=ease(t,3.74f,10.43f);
        float flight=ease(t,-1.2f,9.53f);
        focus_x=g->x+(b->x-g->x)*track;
        focus_z=g->z+(b->z-g->z)*track;
        // Come down to the ridge as the wings fold. The side view keeps
        // the beak and both feet clear of the crest in projection.
        float by=home_ridge()+b->y+.042f;
        target=3.63f+(by-3.63f)*track;
        cam_dist=18.24f-5.2f*track-10.29f*low;
        float bearing=.79f-.63f*flight-.51f*low;
        float angle=.27f+.13f*track-.342f*low;
        cs=cosf(bearing);sn=sinf(bearing);ct=cosf(angle);st=sinf(angle);
    } else if(g->flight.active) {
        const RoofFlight *b=&g->flight;
        float t=b->time;
        float roof=ease(t,1.22f,2.23f);
        float swoop=ease(t,GULL_LAUNCH+.03f,GULL_LAUNCH+.64f);
        float follow=ease(t,GULL_LAUNCH+.16f,GULL_LAUNCH+1.48f);
        float back=ease(t,GULL_LAUNCH+1.91f,GULL_HOME);
        float bx=fminf(b->x,173.04f);
        float by=home_ridge()+.26f+.58f*ease(b->seconds,.02f,.25f)-1.96f*swoop+
                 1.12f*ease(b->seconds,.48f,.91f)+4.01f*ease(b->seconds,.84f,1.58f);
        float fx=g->x+(bx-g->x)*roof;
        float fz=g->z+(b->z-g->z)*roof;
        float fy=floor_y+1.36f+(by-floor_y-1.36f)*roof;
        focus_x=fx+(focus_x-fx)*back;
        focus_z=fz+(focus_z-fz)*back;
        target=fy+(target-fy)*back;
        float bearing=.64f-.44f*roof-.51f*follow;
        float angle=.14f-.046f*roof+.08f*swoop-.315f*follow;
        float range=4.38f-1.32f*roof+1.56f*swoop+1.12f*follow;
        bearing+=(yaw-bearing)*back;
        angle+=(pitch-angle)*back;
        cam_dist=range+(cam_dist-range)*back;
        cs=cosf(bearing);sn=sinf(bearing);ct=cosf(angle);st=sinf(angle);
    }
    eye_x=focus_x+sn*ct*cam_dist;
    eye_z=focus_z+cs*ct*cam_dist;
    eye_y=fmaxf(target+st*cam_dist,ground_y(eye_x,eye_z)+.81f);

    fm_vec3_t eye={{(eye_x-origin_x)*SCALE,eye_y*SCALE,(eye_z-origin_z)*SCALE}};
    fm_vec3_t at={{(focus_x-origin_x)*SCALE,target*SCALE,(focus_z-origin_z)*SCALE}};
    t3d_viewport_look_at(&viewport,&eye,&at,&(fm_vec3_t){{0,1,0}});
    // A fixed 4x4 window follows the player. Low detail reaches the fog.
    float margin=fmaxf(0,st-.45f)*cam_dist*1.42f;
    sector_count=overworld_prepare(eye_x+sn*margin,eye_z+cs*margin,g->x-sn*4,g->z-cs*4,sn,cs,
                                   field_limit+5,(field_limit+5)*ASPECT*VIEW_TAN+5,budget);
}

// Prime two detail slots per chart frame. Even a complete relocation
// leaves time to service audio and keeps the first island view sharp.
bool scene_prime(const Game *g) {
    resident_ride=RIDE_NONE;
    refresh_district();
    game=g;
    camera(g,2,0);
    return sector_count>=0;
}

// The sleeve pivots around its open mouth and trails the same breeze as
// the palms. A taper and slight droop keep it readable from the hillside.
static void windsock(float x,float y,float z) {
    box(x-.156f,y-.05f,z-.156f,.312f,.59f,.312f,0x45546c);
    box(x-.067f,y+.44f,z-.067f,.134f,4.24f,.134f,0xe4ebef);
    box(x-.087f,y+4.64f,z-.087f,.174f,.29f,.174f,0xff6130);
    float swing=.32f+.23f*wave_sin(1.43f*clock_s),a=cosf(swing),b=wave_sin(swing);
    Pt last[6];
    for(int i=0;i<=5;i++) {
        float t=i*.2f,r=.355f-.194f*t;
        float s=.12f*t*wave_sin(6.6f*clock_s-i*.97f);
        float u=.18f+2.28f*t;
        Pt ring[6];
        for(int j=0;j<6;j++) {
            float off=r*cosf(j*1.04719755f);
            ring[j]=P(x+u*a-b*(s+off),y+4.71f+r*sinf(j*1.04719755f)+s-.52f*t*t,
                      z+u*b+a*(s+off));
        }
        if(i) {
            Color c=i&1?0xff5924:0xfffbe2;
            for(int j=0;j<6;j++) {
                int k=(j+1)%6;
                gradient(last[j],ring[j],ring[k],last[k],
                         shade(c,j<3?255:188),shade(c,k<3?255:188));
            }
        }
        memcpy(last,ring,sizeof(ring));
    }
}

static void airfield(void) {
    // Ship's rail at the turn in the old Route 49 path. Follow the crown
    // of the cliff so the last post meets the sloping airfield road.
    if(in_view(52.5f,2.3f,163.f,5.4f)) {
        float x=52.5f;
        for(int i=0;i<4;i++) {
            float z=160.22f+i*1.82f,h=ground_y(x,z);
            box(x-.122f,h-.18f,z-.122f,.244f,1.246f,.244f,0x995635);
            box(x-.136f,h+1.024f,z-.136f,.272f,.088f,.272f,0xffd480);
            if(!i)continue;
            float v=z-1.82f,l=ground_y(x,v);
            for(int k=0;k<2;k++) {
                float p=h+.482f+k*.4f,q=l+.482f+k*.4f;
                quad(P(x-.078f,p,z),P(x+.078f,p,z),P(x+.078f,q,v),P(x-.078f,q,v),0xffe8ac);
                float a=x+(eye_x>x?.078f:-.078f);
                gradient(P(a,p,z),P(a,q,v),P(a,q-.147f,v),P(a,p-.147f,z),0xe49c54,0xad663c);
            }
        }
    }
    if(eye_x>WEST+57 || eye_z<80 || !in_view(22,8,162,21))return;
    const float x=33.5f,z=151.5f;
    if(in_view(x,9,z,5))windsock(x,ground_y(x,z),z);
    for(int i=0;i<2;i++) {
        float a=i?16.5f:11.5f,b=i?173.5f:152.5f,y=ground_y(a,b);
        if(!in_view(a,y+.33f,b,1.2f))continue;
        box(a-.59f,y-.08f,b-.46f,1.18f,.2f,.92f,0x8696aa);
        box(a-.31f,y+.12f,b-.27f,.62f,.45f,.54f,0x385172);
        box(a-.45f,y+.47f,b-.19f,.9f,.12f,.38f,0xd7e8ea);
        for(int j=-1;j<=1;j+=2) {
            float u=a+.43f*j;
            box(u-.062f,y+.12f,b-.24f,.124f,.636f,.48f,0x49647f);
            box(u-.068f,y+.72f,b-.25f,.136f,.13f,.5f,0xffb238);
        }
    }
}

#include "border.inc"

static void environments(void) {
    if(in_clearing) {
        // finish_display has already retired the previous frame.
        for(int i=0;i<PALM_CACHE;i++)if(palm_cache[i].tree)
            palm_cache[i].tree->mesh=NULL;
        for(int i=0;i<WOOD_CACHE;i++)if(wood_owner[i])wood_owner[i]->slot=0;
        memset(palm_cache,0,sizeof(palm_cache));
        memset(wood_owner,0,sizeof(wood_owner));
        in_clearing=false;
    }
    draw_ledges();
    if(field_district==DIST_CAVE)cavern_minerals();
    render_props();
    coast_count=0;
    if(peer_visible())peer_scenery();
    tree_border();
    prepare_palms();
    prepare_woods();
    if(!field_district) {
        airfield();
        bridge(WEST+104,156);bridge(WEST+128,152);
        if(peer_visible())bridge(peer_x(164),peer_z(164,80)+channel_bend);
    } else if(field_district==DIST_TANGELO)bridge(164,80);
    if(has_spring_bridge())bath_bridge();
    if(field_district==DIST_MIKAN) {
        bamboo_roof();
        if(in_view(162,2,8,4))trail_gate(162,7.848f,-1);
    } else if(field_district==DIST_THICKET && in_view(114,2,136,4))trail_gate(114,136.152f,1);
    unsigned structures=0;
    for(int i=0;i<building_count;i++) {
        const Building *b=&buildings[i];
        if(visible(b->x+b->w*.5f,b->z+b->d*.5f,b->w*.8f+2)) structures|=1u<<i;
    }
    if(long_view() && peer_visible())for(int i=0;i<neighbor_count;i++) {
        const NeighborHouse *h=neighbor_homes+i;
        const Building *b=&h->lot;
        if(in_view(b->x+b->w*.5f,h->ground+3,b->z+b->d*.5f+channel_bend,b->w*.8f+2))
            structures|=1u<<(building_count+i);
    }
    houses_prepare(game,eye_x,eye_y,eye_z,field_height(game->x,game->z),structures,channel_bend);
}

#ifdef MEASURE_LAYER
int layer;
#else
enum {layer=-1};
#endif

static void frame_ready(void *ready) {
    *(volatile bool *)ready = true;
}

// Arm the wait before queuing the callback. A fast DP can finish before
// the first sleep. Keep servicing interrupts while the RDP owns the surface.
static void finish_display(void) {
    volatile bool ready = false;
    kirq_wait_t wait = kirq_begin_wait_dp();
    rdpq_detach_cb(frame_ready, (void *)&ready);
    rspq_flush();
    while (!ready) kirq_wait(&wait);
}

#include "wild_intro.inc"

enum FieldView { FIELD_HERO, FIELD_TITLE, FIELD_LOOKOUT };
static void draw_field(const Game *g,surface_t *surface,enum FieldView view,float encounter) {
    bool title=view==FIELD_TITLE;
    resident_ride=RIDE_NONE;
    refresh_district();
    game=g;clock_s=g->time;
    light_update(g);
    sky_weather=(!title && !g->flight.active && !g->map && g->weather.strength>0)?&g->weather:NULL;
    LightSet dry;
    bool daylight=full_daylight;
    if(sky_weather || field_district==DIST_CAVE) {
        dry=light;
        if(sky_weather)weather_light();
        if(field_district==DIST_CAVE) {
            full_daylight=false;
            float mist=sky_weather && sky_weather->visible==SKY_FOG?sky_weather->strength:0;
            light.fog=color_mix(0x28223b,0x655e84,(int)(mist*256));
            light.ambient=0x22162c;
            light.stone=0xb1abd7;
            light.bounce=0x291a36;
            light.actor=0xd4c4de;
        }
    }
    if(land_room==WIDE_SLOTS && field_district!=DIST_CAVE && !g->flight.active && !title)
        field_limit=WIDE_DRAW;
    camera(g,WINDOW*WINDOW,ease(encounter,.09f,.88f));
    if(banks_detail)banks_detail->count=0;
    channel_bend=0;
    if(long_view() && peer_visible())peer_prepare();
    else if(!neighbor_detail && !title && field_district<=DIST_TANGELO)approach_bank();
    rdpq_attach(surface,display_get_zbuf());
    t3d_frame_start();
    t3d_viewport_attach(&viewport);
    rdpq_mode_antialias(AA_NONE);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_screen_clear_color(full_daylight?RGBA32(145,211,231,255):light_rgba(light.fog,255));
    t3d_screen_clear_depth();
    cursor=0;used=0;y_base=0;
    for (int i=0;i<PAGES;i++) first[i]=-1;
    // The fixed eyepieces and the observation text cover the corners
    // and lower quarter. Avoid shading the terrain beneath them.
    if(view==FIELD_LOOKOUT)rdpq_set_scissor(8,6,312,182);
    rdpq_mode_zbuf(false,false);
    if((layer<0 || layer>=1) && field_district!=DIST_CAVE) skyline();
    rdpq_mode_zbuf(true,true);
    rdpq_set_fog_color(light_rgba(light.fog,255));
    rdpq_mode_fog(RDPQ_FOG_STANDARD);
    t3d_fog_set_range(SCALE*(long_view()?24.f:16.f),SCALE*(field_limit-4.f));
    if(sky_weather)weather_visibility();
    if(field_district==DIST_CAVE) {
        // Start just behind Orange at every zoom, with a short, dense
        // falloff beyond the nearest pool. Keep the way out readable.
        float mist=sky_weather && sky_weather->visible==SKY_FOG?sky_weather->strength:0;
        float front=fmaxf(1.5f,cam_dist-1.45f*mist);
        t3d_fog_set_range(SCALE*front,SCALE*(front+21.f-12.f*mist));
    }
    t3d_fog_set_enabled(true);
    if(layer<0 || layer>=2) land_pages();
    if((layer<0 || layer>=3) && field_district!=DIST_CAVE) water_field();
    if(layer<0 || layer>=4) environments();
    actors=pet_count=0;
    plant_count=0;
    if(view!=FIELD_LOOKOUT && (layer<0 || layer>=5)) {
        event_models();
        roaming_shadow();
    }
    field_mount=false;
    if(!g->flight.active && !g->dratini) {
        unsigned slots=g->mount.kind==RIDE_SURF?4u:0;
        for(unsigned i=0;i<pet_count;i++)slots|=1u<<pets[i].side;
        bool beach=!(slots&1) && on_marill_beach();
        monsters_keep_field(slots | (beach?1u:0u));
        if(slots&4)field_mount=monster_load_field(2,g->mount.species,g->mount.shiny);
        if(beach)monster_load_field(0,BD_MARILL,false);
    }
    wake();
    if(g->costume>=0)person(g->x,g->z,g->facing,g->costume,false,false);
    draw_materials();
    if(layer<0 || layer>=4) {draw_plants(false);houses_draw(false);draw_palms(false);draw_woods(false);}
    rdpq_mode_fog(0);
    t3d_fog_set_enabled(false);
    sand_prints();
    actors_begin();
    if(g->direction==CUT_MARILL || g->direction==CUT_SHOVE || g->direction==CUT_SCARE)
        actor_expression(ACT_ORANGE,FACE_SURPRISED);
    else if(g->direction==CUT_GLANCE || g->direction==CUT_REPLY || g->direction==CUT_ROCKET)
        actor_expression(ACT_ORANGE,FACE_FOCUSED);
    else if(g->direction==CUT_POOL || g->direction==CUT_RESCUE || g->direction==CUT_OFFICER)
        actor_expression(ACT_ORANGE,FACE_SMILE);
    if(g->direction==CUT_REPLY)actor_expression(ACT_CROSS,FACE_FOCUSED);
    if(g->direction==CUT_SCARE)for(unsigned i=0;i<actors;i++) {
        Character *p=&cast[i];
        if(p->x>111 && p->role && p->role!=ACT_CROSS)actor_expression(p->role,FACE_SURPRISED);
    }
    for(unsigned i=0;i<actors;i++) {
        Character *a=&cast[i];
        if(layer>=0 && (a->role?layer<7:layer<6)) continue;
        float dx=eye_x-a->x,dz=eye_z-a->z,dy=eye_y-a->y-1;
        float d2=dx*dx+dz*dz+dy*dy;
        if(a->role && d2>35*35) continue;
        if(sky_weather && sky_weather->visible==SKY_FOG) {
            int fog=a->role?(int)(256*sky_weather->strength*ease(d2,15,368)):0;
            if(fog==256)continue;
            light_ink(color_mix(light.actor,0,fog),color_mix(light.bounce,light.fog,fog));
        }
        float lod=field_district && a->role?8.5f:11.f;
        actor_draw_step(g,a->role,a->x-origin_x,a->y,a->z-origin_z,a->dir,a->speaking,
                        d2>lod*lod,d2>13.5f*13.5f,a->step,a->swimming);
    }
    if(layer<0 || layer>=4) {draw_plants(true);houses_draw(true);draw_palms(true);draw_woods(true);}
    if(field_district==DIST_MIKAN && in_view(126,2,30,11))bath_steam(SPRING_GARDEN,clock_s);
    if(sky_weather && !encounter && g->dialog<0)weather_particles();
    if(g->flight.active && (g->flight.landing || g->flight.time<GULL_LAUNCH+GULL_SPAN)) {
        const RoofFlight *b=&g->flight;
        rspq_wait();
        bool loaded=monster_load_field(1,BD_WINGULL,false);
        assert(loaded);
        monsters_begin(vtx,RING);
        monsters_eye(eye_x-origin_x,eye_y,eye_z-origin_z);
        monster_draw(1,b->x-origin_x,home_ridge()+b->y,b->z-origin_z,b->yaw,GULL_HEIGHT,b->seconds);
    }
    if(g->dratini && visible(193.5f,195.5f,1.5f)) {
        rspq_wait();
        bool loaded=monster_load_field(1,BD_DRATINI_PARTNER,false);
        assert(loaded);
        monsters_begin(vtx,RING);
        monsters_eye(eye_x-origin_x,eye_y,eye_z-origin_z);
        monster_draw(1,193.5f-origin_x,field_height(193.5f,195.5f),195.5f-origin_z,1.22f,.91f,g->time);
    }
    if(pet_count || field_mount)draw_pets();
    if (g->title_time>0) hud_location(g);
    if (title)hud_title_mark();
    if(encounter>0)wild_field_flash(g,encounter);
    finish_display();
    field_limit=FAR_DRAW;
    if(sky_weather || field_district==DIST_CAVE) {light=dry;full_daylight=daylight;sky_weather=NULL;}
}
void scene_draw(const Game *g,surface_t *surface) {
    draw_field(g,surface,FIELD_HERO,0);
}

static void versus_stage(const Game *g,const Adventure *a,surface_t *surface,float age);
void scene_transition(const Game *g,const Adventure *a,surface_t *frame) {
    if(duel_wild_intro(&a->duel)) {
        float age=1-a->transition/duel_field_seconds(a->scatter);
        draw_field(g,frame,FIELD_HERO,age);
    } else {
        const Duel *d=&a->duel;
        unsigned card=duel_card(d->trainer);
        float age=duel_transition_seconds(d,a->scatter)-a->transition;
        float cut=card==DUEL_ROCKET?DUEL_ROCKET_CUT:DUEL_VS_CUT;
        if(d->practice && age<cut)age=cut;
        if(!card || age<cut) {
            if(a->challenger && a->story.room==ROOM_MIKAN_GYM)scene_story(g,a,frame);
            else scene_draw(g,frame);
        }
        if(card==DUEL_VS && age>=cut)versus_stage(g,a,frame,age);
        if(d->trainer)hud_versus(frame,a,age);
        else hud_wipe(frame,a->transition,a->scatter,a->seed);
    }
}

// Keep per-vertex field setup fast. Size optimization on the large,
// self-contained camera sequences leaves space for 4 MiB map streaming.
#pragma GCC push_options
#pragma GCC optimize ("Os")
#include "preview.inc"
#include "stage.inc"
#include "ride_stage.inc"
#include "gallery.inc"
#include "growth_stage.inc"
#include "trials_stage.inc"
#include "rooms.inc"
#pragma GCC pop_options
