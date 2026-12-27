// Outdoor models built from the Valencia and Route 49 facade blocks. Each
// wall ends at the actual edge of a pane or door. There are no pasted-on
// wall layers, view-dependent building swaps or distance sprites.
#include "houses.h"
#include "light.h"
#include "overworld.h"
#include <math.h>
#include <malloc.h>
#include <string.h>
#include <t3d/t3d.h>

#include "house_mesh.h"
#include "packet_dma.h"
#include "atlas.h"
#define P(x,y,z) ((V){(x),(y),(z)})
// A single fixed arena replaces all per-building allocations and the
// construction scratch. Identical facades share the first packed packet.
typedef struct {
    T3DVertPacked *mesh;
    const HouseRun *runs;
    uint32_t materials;
    float ground,eave,peak;
    uint8_t draws,alpha,visible,translated;
} Model;
static Model models[BUILDING_MAX];
static T3DMat4FP shifts[BUILDING_MAX] __attribute__((aligned(16)));
// The normal atlas already contains every texture. Only a machine that
// couldn't reserve it needs the smaller, per-district mesh buffer.
typedef uint16_t HousePage[HOUSE_PAGE_BYTES/2];
enum { HOUSE_PAGE_DATA=HOUSE_PAGES*HOUSE_PAGE_BYTES };
static uint8_t *house_cache;
static HousePage *house_pages;
static unsigned active,translucent;
static int model_count;
static NeighborHouse *adjacent;

float home_ridge(void) {
    return building_count?models[0].ground+models[0].peak+.154f:0;
}
static void read_packet(void *out,pi_addr_t at,unsigned size) {
    data_cache_hit_invalidate(out,size);
    dma_read(out,at,size);
}

static const Building *site(int i) {
    return i<building_count?buildings+i:&adjacent[i-building_count].lot;
}

int neighbor_style(unsigned district,const Building *lot) {
    return house_variant(district,lot);
}

typedef struct {
    HouseBank header;
    HouseRecord entry[HOUSE_STYLES];
} HouseDirectory;

// On an Expansion Pak the complete house bank can stay in memory.
// A single immutable mesh per style serves both shores and the air view.
// The two drawing queues never share a writable transform or model.
typedef struct {
    Model style[HOUSE_STYLES],air[BUILDING_MAX];
    int count;
    float ex,ez;
    T3DMat4FP shift[BUILDING_MAX] __attribute__((aligned(16)));
    uint8_t data[] __attribute__((aligned(16)));
} HouseAtlas;
static HouseAtlas *atlas;

static void decode_model(Model *m,const HouseRecord *p,uint8_t *packet,float ground) {
    unsigned prefix=(p->runs*4+15)&~15u;
    *m=(Model){.mesh=(T3DVertPacked *)(packet+prefix),.runs=(const HouseRun *)packet,
               .draws=p->runs,.ground=ground,.eave=p->eave*(1.f/4096),.peak=p->peak*(1.f/4096)};
    _Static_assert(MATERIALS<=32,"house material bit set");
    for(int j=0;j<p->runs;j++) {
        const HouseRun *run=m->runs+j;
        assert(run->mat<MATERIALS && run->side<SIDES && run->count && run->count<=16 &&
               run->start+run->count<=p->quads);
        assert(!j || run[-1].mat<=run->mat);
        m->materials|=1u<<run->mat;
    }
}

static void position_model(Model *m,T3DMat4FP *shift,float x,float y,float z) {
    m->translated=1;
    t3d_mat4fp_identity(shift);
    float delta[]={SCALE*x,lroundf(SCALE*y)-lroundf(SCALE*m->ground),SCALE*z};
    t3d_mat4fp_set_pos(shift,delta);
    data_cache_hit_writeback(shift,sizeof(*shift));
    m->ground=y;
}

enum { HOUSE_PREFIX=sizeof(HouseDirectory)+HOUSE_PAGE_DATA, HOUSE_TAIL=96 };
static unsigned mesh_size(const HouseRecord *p,unsigned file_size) {
    unsigned bytes=((p->runs*4+15u)&~15u)+64*p->quads;
    assert(p->runs && p->runs<=MAX_RUNS && p->quads && p->quads<=MAX_QUADS &&
           !(p->offset&15) && p->offset>=HOUSE_PREFIX && p->offset<=file_size &&
           p->bytes && p->bytes<=file_size-p->offset && p->bytes<=bytes &&
           packet_room(bytes,p->bytes==bytes?0:p->bytes)<=(bytes+HOUSE_TAIL));
    return bytes;
}

// All styles live in the same allocation as before. Place the whole packed
// bank at the top and expand forward. No second copy of the bank is needed.
static void open_houses(pi_addr_t bank,unsigned length) {
    HouseBank header __attribute__((aligned(16)));
    read_packet(&header,bank,sizeof(header));
    assert(header.id==HOUSE_PACKED && header.bytes>=length && !(header.bytes&15) &&
           header.bytes<=HOUSE_PREFIX+HOUSE_STYLES*(MAX_QUADS*64+MAX_RUNS*4) &&
           header.pages==HOUSE_PAGES && header.styles==HOUSE_STYLES);
    if(get_memory_size()>=8*1024*1024)atlas=memalign(16,sizeof(*atlas)+header.bytes+HOUSE_TAIL);
    if(!atlas) {
        house_pages=memalign(16,HOUSE_PAGE_DATA+HOUSE_CACHE+HOUSE_TAIL);
        assertf(house_pages,"No memory for the local building cache");
        house_cache=(uint8_t *)(house_pages+HOUSE_PAGES);
        read_packet(house_pages,bank+sizeof(HouseDirectory),HOUSE_PAGE_DATA);
        return;
    }
    atlas->count=0;
    uint8_t *source=atlas->data+header.bytes+HOUSE_TAIL-length;
    read_packet(source,bank,length);
    memmove(atlas->data,source,HOUSE_PREFIX);
    house_pages=(HousePage *)(atlas->data+sizeof(HouseDirectory));
    const HouseDirectory *dir=(HouseDirectory *)atlas->data;
    unsigned cursor=HOUSE_PREFIX,next=HOUSE_PREFIX;
    for(int i=0;i<HOUSE_STYLES;i++) {
        const HouseRecord *p=dir->entry+i;
        unsigned bytes=mesh_size(p,length);
        uint8_t *packet=atlas->data+cursor,*block=source+p->offset;
        assert(p->offset==next && cursor+bytes<=header.bytes &&
               block+((p->bytes+15u)&~15u)>=packet+bytes+HOUSE_TAIL);
        if(p->bytes==bytes)memmove(packet,block,bytes);
        else if(decompress_lz4_full_inplace(block,p->bytes,packet,bytes)!=(int)bytes)
            assertf(false,"Bad building style %d",i);
        decode_model(&atlas->style[i],p,packet,0);
        cursor+=bytes;
        next+=(p->bytes+15u)&~15u;
    }
    assert(cursor==header.bytes && next==length);
    data_cache_hit_writeback(atlas->data,header.bytes);
}

int houses_refresh(NeighborHouse *neighbors,int count) {
    // Region transitions retire all queued RSP reads before calling us.
    HouseDirectory fallback __attribute__((aligned(16)));
    pi_addr_t bank=dfs_rom_addr("houses.bin");
    int length=dfs_rom_size("houses.bin");
    _Static_assert(!(sizeof(fallback)&15) && !(HOUSE_PAGE_DATA&15),"house DMA alignment");
    assert(bank && length>=HOUSE_PREFIX && !(length&15));
    if(!house_pages)open_houses(bank,length);
    if(!atlas) {
        count=0;
        read_packet(&fallback,bank,sizeof(fallback));
    }
    const HouseDirectory *dir=atlas?(HouseDirectory *)atlas->data:&fallback;
    adjacent=neighbors;
    model_count=building_count+count;
    assert((unsigned)model_count<=BUILDING_MAX);
    active=translucent=0;
    unsigned cursor=0;
    int8_t first[HOUSE_STYLES];
    memset(first,-1,sizeof(first));
    for(int i=0;i<model_count;i++) {
        bool outer=i>=building_count;
        const Building *s=site(i);
        Model *m=models+i;
        int style=outer?s->style:house_variant(field_district,s);
        assert((unsigned)style<HOUSE_STYLES);
        const HouseRecord *p=dir->entry+style;
        if(outer) {
            Building *b=&neighbors[i-building_count].lot;
            b->w=p->w;b->d=p->d;b->entry=p->entry;
        }
        assertf(s->w==p->w && s->d==p->d && s->entry==p->entry,
                "Site %d style %d dimensions %d/%d/%d expected %d/%d/%d",i,style,
                s->w,s->d,s->entry,p->w,p->d,p->entry);
        float ground=outer?neighbors[i-building_count].ground:ground_y(s->x+s->w*.5f,s->z+s->d*.5f);
        // A mountain rises behind the facade. The threshold is the
        // reference plane for a tunnel, even when its roof is buried.
        if(!outer && s->style==CAVE_STYLE)ground=ground_y(s->x+s->entry+.5f,s->z+s->d+.5f);
        if(atlas) {
            *m=atlas->style[style];
            position_model(m,shifts+i,s->x-WIDTH/2,ground,s->z+s->d-HEIGHT/2);
            continue;
        }
        int prior=first[style];
        if(prior>=0) {
            const Building *b=site(prior);
            *m=models[prior];
            position_model(m,shifts+i,s->x-b->x,ground,s->z-b->z);
            continue;
        }
        first[style]=i;
        unsigned bytes=mesh_size(p,length);
        assert(cursor+bytes<=HOUSE_CACHE);
        uint8_t *packet=house_cache+cursor;
        if(!packet_fetch(packet,bytes+HOUSE_TAIL,bank+p->offset,bytes,p->bytes<bytes?p->bytes:0))
            assertf(false,"Bad local style %d",style);
        cursor+=bytes;
        decode_model(m,p,packet,ground);
        int dx=(s->x-WIDTH/2)*SCALE,dy=lroundf(ground*SCALE),dz=(s->z+s->d-HEIGHT/2)*SCALE;
        for(int j=0;j<p->quads*4;j++) {
            int16_t *v=t3d_vertbuffer_get_pos(m->mesh,j);
            v[0]+=dx;v[1]+=dy;v[2]+=dz;
        }
        data_cache_hit_writeback(m->mesh,p->quads*64);
    }
    return count;
}

static void facade_page(int page,const rdpq_texparms_t *sampler) {
    uint16_t *data=house_pages[page];
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut(data,0,16);
    surface_t img=surface_make_linear(data+16,FMT_CI4,64,32);
    rdpq_tex_upload(TILE0,&img,sampler);
}

static void exterior_material(int mat) {
    if((mat>=CERAMIC && mat<=CAVE_ROCK) || mat==DISTRICT_SIGNS) {
        facade_page(mat==DISTRICT_SIGNS?4:mat==CAVE_ROCK?5:mat-CERAMIC,NULL);
    } else {
        int page=mat==GLASS?DETAIL:mat==HANGAR_GLASS?HANGAR_TRIM:mat;
        unsigned slot=page==HEDGE?ATLAS_BORDER+2:
                      page>=HANGAR_ROOF?ATLAS_HANGAR+page-HANGAR_ROOF:
                      page>=IVY_RAIL?ATLAS_IVY+page-IVY_RAIL:page;
        atlas_upload(slot,NULL);
    }
}

// The exposed ledges use the same stone as the two cave portals.
void houses_upload_cliff(bool foliage) {
    assert(house_pages);
    facade_page(foliage?6:5,NULL);
}

// Ridge geometry has world-space UVs. Repeat over the whole rock face.
void houses_upload_limestone(void) {
    assert(house_pages);
    rdpq_texparms_t sampler={.s={.repeats=REPEAT_INFINITE},.t={.repeats=REPEAT_INFINITE}};
    facade_page(5,&sampler);
}

// Use clearance along Orange's sight line, including the pitch of the
// roof. A grazing shot becomes translucent gradually, without replacing
// the entire model or moving the horizon. No fading in unobstructed views.
static int opacity(const Building *s,const Model *m,const Game *g,V eye,float floor_y) {
    float cx=s->x+s->w*.5f,cz=s->z+s->d*.5f;
    if(fabsf(cx-g->x)>s->w*.5f+20 || fabsf(cz-g->z)>s->d*.5f+20) return 255;
    float dx=eye.x-g->x,dz=eye.z-g->z;
    float y0=floor_y+1.27f-m->ground,dy=eye.y-m->ground-y0;
    float space=1,length=sqrtf(dx*dx+dz*dz);
    // Include the eye itself even on the high camera. Ignore the first
    // half step, so inspecting the front door from outside leaves it solid.
    for(int i=1;i<=32;i++) {
        float t=i*(1.f/32);
        float x=fabsf(g->x+dx*t-cx)-s->w*.5f;
        float z=fabsf(g->z+dz*t-cz)-s->d*.5f;
        float h=y0+dy*t;
        // Smooth the eave clearance too. A half-tile step here used
        // to make the whole house jump as a low camera tilted upwards.
        float u=fmaxf(0,fminf(1,(h-m->eave+.56f)/.70f));
        float ext=.5f*u*u*(3-2*u);
        float wall=fmaxf(x,z);
        float roof=m->peak+.16f;
        if(s->style!=FLAT_STYLE && s->style!=HANGAR_STYLE &&
           s->style!=EW_GATE_STYLE && s->style!=NS_GATE_STYLE)
            roof=fminf(roof,m->eave+.6f-fmaxf(x*.95f,z*.61f));
        float d=fmaxf(wall-ext,h-roof);
        if (s->style==HANGAR_STYLE) {
            float u=g->x+dx*t-s->x,v=g->z+dz*t-s->z;
            float terminal=fmaxf(fabsf(u-6)-6.18f,h-4.91f);
            float tower=fmaxf(fabsf(u-10.5f)-1.5f,fmaxf(fabsf(v-5.28f)-1.78f,h-6.36f));
            float r=(u-15.5f)/3.65f;
            float vault=fmaxf(fabsf(u-15.5f)-3.65f,h-6.7f+1.94f*r*r);
            float annex=fmaxf(fabsf(u-20.5f)-1.56f,fmaxf(v-7.06f,h-2.9f));
            d=fmaxf(z-ext,fminf(fminf(terminal,tower),fminf(vault,annex)));
        }
        if(s->style==LAB_STYLE) {
            // Don't ghost the whole building just because Orange has
            // stepped onto the open patio inside its bounding rectangle.
            float a=g->x+dx*t-(s->x+6.5f),b=g->z+dz*t-(s->z+s->d);
            float back=-b-5.96f;
            float main=fmaxf(fabsf(a)-2.31f,fmaxf(back,b+.015f+.14f*a*a));
            float tower=fmaxf(fabsf(a)-2.38f,fmaxf(back,b+1.45f));
            float west=fmaxf(fmaxf(-a-6.45f,a+2.31f),fmaxf(back,b+1.18f));
            float east=fmaxf(fmaxf(a-4.47f,2.31f-a),fmaxf(back,b+2.82f));
            float patio=fmaxf(fmaxf(a-3.48f,2.31f-a),fmaxf(b+.65f,-b-2.82f));
            d=fminf(fmaxf(main,h-3.55f),fmaxf(tower,h-7.54f));
            d=fminf(d,fminf(fmaxf(west,h-3.16f),fmaxf(east,h-3.68f)));
            d=fminf(d,fmaxf(patio,(fabsf(h-2.41f)-.19f)*2.7f));
        }
        float near=fminf(1,t*length);
        float clearance=d+(1-near);
        if(clearance<space) space=clearance;
    }
    float fade=fmaxf(0,fminf(1,(space+.17f)*.95f));
    return (int)(255*fade*fade*(3-2*fade)+.5f);
}

static unsigned visible_faces(int style,float ex,float ez,float x,float z,float w,float d) {
    if(style==LAB_STYLE || style==HANGAR_STYLE)return 0xff;
    return (1u<<ALL) | ((ez>z+d-.05f)<<FRONT) | ((ez<z+.05f)<<BACK) |
           ((ex<x+.05f)<<LEFT) | ((ex>x+w-.05f)<<RIGHT);
}

void houses_prepare(const Game *g,float ex,float ey,float ez,float floor_y,unsigned visible,float coast_z) {
    active=translucent=0;
    for(int i=0;i<model_count;i++) {
        if (!(visible&(1u<<i)))continue;
        Model *m=&models[i];
        const Building *s=site(i);
        // The entrance is cut directly into the contour of eastern
        // mountains by the same portal routine as the inside threshold.
        if(i<building_count && field_district>=DIST_FUKUHARA && s->style==CAVE_STYLE)continue;
        m->alpha=i>=building_count || g->costume<0 || g->cable?255:opacity(s,m,g,P(ex,ey,ez),floor_y);
        if (!m->alpha) continue;
        if (m->alpha<255) translucent|=1u<<i;
        else active|=1u<<i;
        float z=s->z;
        if(i>=building_count) {
            z+=coast_z;
            float delta[]={SCALE*(s->x-WIDTH/2),lroundf(SCALE*m->ground),SCALE*(z+s->d-HEIGHT/2)};
            t3d_mat4fp_set_pos(shifts+i,delta);
            data_cache_hit_writeback(shifts+i,sizeof(*shifts));
        }
        m->visible=visible_faces(s->style,ex,ez,s->x,z,s->w,s->d);
    }
}

static void draw_models(Model *list,T3DMat4FP *offset,int size,unsigned mask,bool fading) {
    if(!mask) return;
    // Keep depth writes on through a fade. Otherwise the far walls can
    // paint over the roof as soon as a sight line grazes the silhouette.
    if(fading) rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_alphacompare(0);
    // The bank is sorted by material, then side. Walk each entry once
    // and coalesce adjacent visible walls up to one RSP vertex load.
    uint32_t pages=0;
    uint8_t at[BUILDING_MAX]={0};
    for(int i=0;i<size;i++)
        if(mask&(1u<<i))pages|=list[i].materials;
    for(int mat=0;mat<MATERIALS;mat++) {
        uint32_t page=1u<<mat;
        if(!(pages&page))continue;
        bool setup=false;
        for(int i=0;i<size;i++) {
            Model *m=&list[i];
            if(!(mask&(1u<<i)) || !(m->materials&page))continue;
            int j=at[i];
            while(j<m->draws && m->runs[j].mat==mat) {
                const HouseRun *r=&m->runs[j++];
                if(!(m->visible&(1u<<r->side)))continue;
                int n=r->count;
                while(j<m->draws) {
                    const HouseRun *next=m->runs+j;
                    if(next->mat!=mat || !(m->visible&(1u<<next->side)) ||
                       next->start!=r->start+n || n+next->count>16)break;
                    n+=next->count;j++;
                }
                if(!setup) {
                    bool cutout=mat==TILE || mat==GOLD || mat==IVY_RAIL;
                    rdpq_mode_alphacompare(cutout?108:0);
                    if(mat==GLASS || mat==LANTERN)
                        light_ink(color_mix(light.stone,0xffcb64,light.lamps),
                                  color_mix(light.ambient,0x431800,light.lamps));
                    else if(mat==SIGNS || mat==DISTRICT_SIGNS)
                        light_ink(color_mix(light.stone,0xffefd1,light.lamps*3/4),
                                  color_mix(light.ambient,0x29140b,light.lamps/2));
                    else if(mat==IVY_BLUE || mat==HANGAR_GLASS)
                        light_ink(color_mix(light.stone,0xb9dcfa,light.lamps),
                                  color_mix(light.ambient,0x111b2c,light.lamps));
                    else light_ink(mat==TILE?light.tile:light.stone,light.ambient);
                    int flags=T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT;
                    if(mat==SOLID) light_solid();
                    else {
                        flags|=T3D_FLAG_TEXTURED;
                        light_texture(cutout);
                        exterior_material(mat==LANTERN?MASONRY:mat);
                    }
                    t3d_state_set_drawflags(flags);
                    setup=true;
                }
                if(fading) rdpq_set_fog_color(light_rgba(light.fog,m->alpha));
                if(m->translated)t3d_matrix_push(offset+i);
                t3d_vert_load(&m->mesh[2*r->start],0,4*n);
                t3d_quad_draw_unindexed(0,n);
                t3d_tri_sync();
                if(m->translated)t3d_matrix_pop(1);
            }
            at[i]=j;
        }
    }
    rdpq_mode_alphacompare(0);
    atlas_end();
    if(fading) rdpq_mode_blender(0);
}

void houses_draw(bool fading) {
    draw_models(models,shifts,model_count,fading?translucent:active,fading);
}
void houses_air_begin(float eye_x,float eye_z) {
    if(!atlas)return;
    atlas->count=0;
    atlas->ex=eye_x;
    atlas->ez=eye_z;
}
bool houses_air_add(int style,float x,float ground,float z) {
    if(!atlas || (unsigned)style>=HOUSE_STYLES || atlas->count>=BUILDING_MAX)return false;
    const HouseDirectory *dir=(HouseDirectory *)atlas->data;
    const HouseRecord *p=dir->entry+style;
    int i=atlas->count++;
    Model *m=atlas->air+i;
    *m=atlas->style[style];
    x-=p->w*.5f;
    z-=p->d*.5f;
    position_model(m,atlas->shift+i,x-WIDTH/2,ground,z+p->d-HEIGHT/2);
    m->visible=visible_faces(style,atlas->ex,atlas->ez,x,z,p->w,p->d);
    return true;
}
void houses_air_draw(void) {
    if(atlas)draw_models(atlas->air,atlas->shift,atlas->count,(1u<<atlas->count)-1,false);
}
