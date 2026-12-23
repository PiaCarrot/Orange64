#include "monsters.h"
#include "overworld.h"
#include "battle_data.h"
#include "light.h"
#include "pose_stream.h"
#include <malloc.h>
#include <math.h>
#include <string.h>

// tools/battle_sprites.py packs the island's actual party icons. Palette
// index zero is transparent and both palette choices share the same pixels.
typedef struct {
    uint16_t species, colors[2][4];
    uint8_t pixels[2][16][4];
    uint8_t reserved[14];
} PartyIcon;

_Static_assert(sizeof(PartyIcon)==160, "IslandWalker icon ABI");
static inline void read_rom(void *dst, pi_addr_t source, unsigned bytes) {
    data_cache_hit_invalidate(dst,bytes);
    dma_wait_finished(dma_read_async(dst,source,bytes));
}
static bool read_icon(PartyIcon *icon, uint16_t species) {
    static pi_addr_t base;
    if (!base) {
        pi_addr_t start=dfs_rom_addr("monster.icons");
        struct {char tag[4];uint16_t count,stride;uint8_t pad[8];} header __attribute__((aligned(16)));
        if (!start || dfs_rom_size("monster.icons")<(int)((BD_NUM_POKEMON+1)*sizeof(*icon)))return false;
        read_rom(&header,start,sizeof(header));
        if (memcmp(header.tag,"IWI2",4) ||
            header.count!=BD_NUM_POKEMON || header.stride!=sizeof(*icon)) return false;
        base=start;
    }
    if (!species || species>BD_NUM_POKEMON) return false;
    read_rom(icon,base+species*sizeof(*icon),sizeof(*icon));
    return icon->species==species;
}

void monster_icon(uint16_t *fb,uint16_t species,bool shiny,int x,int y,int scale,int frame) {
    if (!fb || scale<1 || scale>16 || x>=320 || y>=240 || x<=-16*scale || y<=-16*scale) return;
    PartyIcon icon __attribute__((aligned(16)));
    if (!read_icon(&icon,species)) return;
    const uint16_t *colors=icon.colors[shiny];
    for (int row=0;row<16;row++) {
        const uint8_t *pixels=icon.pixels[frame&1][row];
        for (int col=0;col<16;col++) {
            unsigned index=(pixels[col>>2]>>(6-2*(col&3)))&3;
            if (!index) continue;
            for (int j=y+row*scale;j<y+(row+1)*scale;j++) {
                if ((unsigned)j>=240) continue;
                for (int i=x+col*scale;i<x+(col+1)*scale;i++)
                    if ((unsigned)i<320) fb[j*320+i]=colors[index];
            }
        }
    }
}

#include "party_icons.inc"

// Each terrain loan holds two actors. The compressed animation stream
// stays in ROM. Two neighboring keys per slot feed Tiny3D skinning.
// This also lets the shiny color set share every vertex and animation.
enum { SIDES=4, SLOT_BYTES=37152, MAX_JOINTS=90, PREFIX_BYTES=2560, UNTEXTURED=65535,
       ONE=8192, POSE_ONE=4096, ACTION_FRAMES=123, EXTENDED_FRAMES=150,
       RETURN_FRAMES=163, VERTEX_TAG=160 };
// Start of each 30 Hz motion in the optional pose stream. See COUNTS in
// tools/stadium_models.py. The idle loop precedes these and is variable.
static const uint8_t action_start[]={0,0,27,60,81,ACTION_FRAMES,EXTENDED_FRAMES,RETURN_FRAMES};
typedef struct {
    uint16_t species, variants;
    uint32_t start, geometry_bytes, texture_bytes;
} Entry;
typedef struct {
    char magic[4];
    uint16_t count, species;
    uint32_t lookup, version;
} Directory;
typedef struct {
    uint16_t width, height;
    uint32_t page, closed;
    uint16_t source;
    uint8_t channel, mirror;
} Material;
typedef struct {
    uint16_t frames;
    uint16_t vertices;
    uint8_t bones, materials, fire_joint, action_frames;
    uint32_t geometry, fire;
    Material material[];
} Model;
typedef struct {
    uint32_t motion, expressions;
    uint16_t poses, extent[3];
    uint16_t steps[];
} Schedule;
static inline Schedule *schedule(Model *m) {
    return (Schedule *)&m->material[m->materials];
}
typedef struct {
    int16_t x,y,z;
    uint16_t bone;
    int8_t nx,ny,nz,pad;
    int16_t u,v;
} Vertex;
typedef struct {
    uint16_t vertices;  // Physical vertices including padding after conversion.
    union { uint16_t paired, live; }; // ROM paired count, then live RSP count.
    uint16_t material, indices;
    Vertex v[];
} Batch;
typedef struct {
    uint8_t joint, center;
    int16_t offset[3];
} AttackPoint;
#include "attack_points.inc"
typedef struct {
    uint8_t first, count;
    int16_t pivot[3];
} Hinge;
#include "mega_fire.inc"
__asm__(".pushsection .rodata\n.balign 16\nmega_fire_tex:\n.incbin \"art/mega_fire.i4\"\n.popsection");
extern uint8_t mega_fire_tex[];
typedef enum { FIELD_RIG, BATTLE_RIG, REEF_RIG } RigStorage;
typedef struct {
    Model *model;
    Batch *prefix;
    const AttackPoint *point;
    float launch[3];
    bool posed;
    pi_addr_t motion, pages, expressions, end;
    uint16_t last,previous; // one-based pose keys, zero if no previous action
    MotionCache *stream;
    float start;
    uint16_t face[3],source_mode[3];
    uint16_t species;
    RigStorage storage;
    bool shiny,has_run,returning;
    uint8_t action,color;
    bool daylight,attempted;
    uint16_t charge;
    rspq_block_t *block;
} Actor;
_Static_assert(sizeof(Directory)==16 && sizeof(Entry)==16 && sizeof(Vertex)==16 && sizeof(Batch)==8 &&
               sizeof(Model)==16 && sizeof(Material)==16 && sizeof(Schedule)==16, "Stadium model ABI");

enum { COMMAND_RESERVE=17*1024, COMMAND_BUDGET=40*1024, HEAP_FLOOR=48*1024 };
static unsigned command_bytes;
static Actor active[SIDES];
_Static_assert(STAGE_RING_BYTES+sizeof(MotionCache)*SIDES<=STAGE_LAYER_OFFSET,
               "decoded poses overlap move particles");
// A dive has no battle prefixes, pose streams or particle layers in
// this loan. Put the shared fish model after the live transform ring.
// The mount keeps its field allocation across the surface transition.
enum { RING_LIMIT=(STAGE_RING_BYTES-PREFIX_BYTES*SIDES)/16, SCHOOL_OFFSET=RING_LIMIT*16 };
_Static_assert(SCHOOL_OFFSET+34144+sizeof(MotionCache)+PREFIX_BYTES<=STAGE_LIMIT,
               "Finneon and its pose stream must fit behind the ring");
static T3DVertPacked *ring;
static int cursor, available;
static float eye_x, eye_y, eye_z,tail_curl;
static float bow,call,spread;
// The final spare row holds selectors for up to three expression channels.
static int16_t keys[MAX_JOINTS+1][3][4] __attribute__((aligned(16)));

static inline int action_size(const Model *model) {
    return (model->bones*12+8+15)&~15;
}

static inline int16_t *strip(const Batch *b) { return (int16_t*)&b->v[b->vertices]; }
static inline Batch *next_batch(const Batch *b) {
    return (Batch*)(((uintptr_t)(strip(b)+b->indices)+7)&~(uintptr_t)7);
}
static inline void *at(Model *model, uint32_t offset) {
    return (uint8_t*)model+offset;
}

static inline bool in_texture_bank(const Entry *e, uint32_t page, uint32_t bytes) {
    return !(page&15) && bytes<=e->texture_bytes &&
           page-e->geometry_bytes<=e->texture_bytes-bytes;
}

// The bank stores the exact paired Tiny3D layout plus the odd vertices.
// Validate the joint runs and the original strip bounds before converting
// each strip to this build of Tiny3D's microcode addresses.
static bool valid_batch(const Batch *b,const Model *m) {
    if ((b->paired&1) || b->paired>b->vertices) return false;
    for (int i=0;i<b->paired;) {
        const T3DVertPacked *v=(const T3DVertPacked *)&b->v[i];
        unsigned joint=(v->rgbaA&255u)-VERTEX_TAG;
        unsigned n=(v->rgbaB&255u)-VERTEX_TAG;
        if (joint>=m->bones || !n || (n&1) || i+n>b->paired) return false;
        i+=n;
    }
    bool tail[MAX_JOINTS]={false};
    for (int i=b->paired;i<b->vertices;i++) {
        unsigned joint=b->v[i].pad;
        if (joint>=m->bones || tail[joint]) return false;
        tail[joint]=true;
    }
    for (int i=0;i<b->indices;i++)
        if ((strip(b)[i]&32767)>=b->vertices) return false;
    return true;
}

// Original vertices are paired by joint, with one leftover for each
// odd-length run. Tiny3D reads complete pairs. Pad those runs at load
// time and have the following load overwrite the unused DMEM entry.
// Triangle order, UV seams and the number of active vertices stay fixed.
static T3DVertPacked odd_pair(const Vertex *v) {
    return (T3DVertPacked){.posA={v->x,v->y,v->z},.normA=v->bone,
                           .rgbaA=0xffffffff,.stA={v->u,v->v}};
}

static void pack_batch(Batch *dst,const Batch *src) {
    // src and dst can overlap. Finish reading the input before committing
    // the output, including the remapped strip restarts.
    T3DVertPacked pairs[54];
    uint8_t map[54],odd[MAX_JOINTS]={0};
    uint16_t indices[288];
    int paired=src->paired,real=src->vertices;
    int group=src->material,nidx=src->indices;
    for(int i=paired;i<real;i++)odd[(unsigned)src->v[i].pad]=i+1;
    int count=0,used=0;
    for(int i=0;i<paired;) {
        const T3DVertPacked *p=(const T3DVertPacked *)&src->v[i];
        int joint=(p->rgbaA&255)-VERTEX_TAG;
        int n=(p->rgbaB&255)-VERTEX_TAG;
        int first=used;
        memcpy(&pairs[used],p,n*16);
        for(int k=0;k<n;k++)map[i+k]=count++;
        i+=n;used+=n/2;
        if(odd[joint]) {
            unsigned tail=odd[joint]-1;
            odd[joint]=0;
            map[tail]=count++;
            pairs[used++]=odd_pair(&src->v[tail]);
            pairs[first].rgbaB++;
        }
    }
    for(int i=paired;i<real;i++) {
        unsigned joint=src->v[i].pad;
        if(!odd[joint])continue;
        map[i]=count++;
        pairs[used]=odd_pair(&src->v[i]);
        pairs[used].rgbaA=0xffffff00|((unsigned)VERTEX_TAG+joint);
        pairs[used++].rgbaB=VERTEX_TAG+1;
    }
    assert(count==real && used*2==2*real-paired);
    for(int i=0;i<nidx;i++) {
        unsigned old=(uint16_t)strip(src)[i];
        indices[i]=(old&0x8000)|map[old&32767];
    }
    dst->vertices=used*2;
    dst->live=real;
    dst->indices=nidx;
    dst->material=group;
    memcpy(dst->v,pairs,used*sizeof(*pairs));
    memcpy(strip(dst),indices,nidx*2);
    t3d_indexbuffer_convert(strip(dst),nidx);
    data_cache_hit_writeback(dst,(uintptr_t)next_batch(dst)-(uintptr_t)dst);
}

#include "lapras_face.inc"

static bool prepare(Model *model, const Entry *entry, Batch *prefix,bool young) {
    if (!model->bones || model->bones>MAX_JOINTS || !model->frames ||
        (model->action_frames && model->action_frames!=ACTION_FRAMES &&
         model->action_frames!=EXTENDED_FRAMES && model->action_frames!=RETURN_FRAMES) ||
        model->geometry!=sizeof(*model)+model->materials*sizeof(Material)+sizeof(Schedule)+
            ((2u*(model->frames+model->action_frames)+15u)&~15u) ||
        model->geometry+sizeof(Batch)>entry->geometry_bytes || model->vertices>2044) return false;
    if (model->fire && (model->fire>entry->geometry_bytes || model->fire&15 ||
        entry->geometry_bytes-model->fire<8192 || model->fire_joint>=model->bones)) return false;
    for (int i=0;i<model->materials;i++) {
        Material m=model->material[i];
        if (!m.width || !m.height || m.width>64 || m.height>64 || m.channel>3) return false;
        uint32_t size=m.width*m.height*2u;
        if (size>4096 || !in_texture_bank(entry,m.page,size) ||
            (m.closed && !in_texture_bank(entry,m.closed,size))) return false;
    }
    unsigned total=0,extra=0;
    Batch *start=at(model,model->geometry);
    for(Batch *b=start;b->vertices;b=next_batch(b)) {
        if(b->vertices>54 || !b->indices || b->indices>288 ||
           (b->material!=UNTEXTURED && b->material>=model->materials) ||
           (uintptr_t)next_batch(b)+8>(uintptr_t)model+entry->geometry_bytes ||
           !valid_batch(b,model))return false;
        total+=(b->vertices+1)&~1;
        extra+=(b->vertices-b->paired)*16;
    }
    if(total!=model->vertices)return false;
    // Grow the batches in place. Store the first few whole batches in
    // the space previously used to restage single vertices every frame.
    // As soon as they cover the growth of the entire mesh, every remaining
    // output ends inside already-read input.
    Batch *head=prefix,*src=start,*dst=start;
    while(src->vertices) {
        Batch *next=next_batch(src);
        if(young)partner_face(src);
        if((uintptr_t)head-(uintptr_t)prefix<extra) {
            size_t bytes=(uintptr_t)next-(uintptr_t)src+(src->vertices-src->paired)*16;
            if((uintptr_t)head+bytes+8>(uintptr_t)prefix+PREFIX_BYTES)return false;
            pack_batch(head,src);
            head=next_batch(head);
        } else {
            pack_batch(dst,src);
            dst=next_batch(dst);
            assert((uintptr_t)dst<=(uintptr_t)next);
        }
        src=next;
    }
    memset(head,0,sizeof(Batch));
    memset(dst,0,sizeof(Batch));
    return true;
}

static void release(Actor *actor) {
    if (actor->block) {
        command_bytes-=actor->charge;
        rspq_block_free(actor->block);
    }
    if (actor->storage==FIELD_RIG) free(actor->model);
    *actor=(Actor){0};
}

static Model *reserve(int side,RigStorage storage,unsigned bytes,unsigned field_extra) {
    if (!bytes || bytes>SLOT_BYTES || (bytes&15)) return NULL;
    if (storage==FIELD_RIG) return memalign(16,bytes+field_extra);
    if (storage==REEF_RIG) {
        uint8_t *slot=overworld_borrow(2,SCHOOL_OFFSET+bytes+field_extra);
        return slot?(Model *)(slot+SCHOOL_OFFSET):NULL;
    }
    unsigned skip=side>=2?SLOT_BYTES:0;
    uint8_t *slot=overworld_borrow(side&1,skip+bytes);
    return slot?(Model *)(slot+skip):NULL;
}

// libdragon's block decoder is also used by the SDK's asset loader.
// It can copy eight bytes past its output. Mesh blocks have that margin
// inside their texture allocation. Each page stores its final eight bytes
// literally, so a face change never writes to a neighboring image.
extern int decompress_lz4_full_inplace(const uint8_t *,size_t,uint8_t *,size_t);
static __attribute__((noinline)) bool load_page(uint16_t *pixels,pi_addr_t source,pi_addr_t limit,
                                                unsigned size,unsigned mode) {
    unsigned length=mode?(mode&0x3fff):size;
    unsigned bytes=(length+15u)&~15u;
    if (source>limit || bytes>limit-source || !length) return false;
    if (!mode) {
        read_rom(pixels,source,size);
        return true;
    }
    uint16_t workspace[1088] __attribute__((aligned(16)));
    if (bytes>sizeof(workspace)) return false;
    read_rom(workspace,source,bytes);
    if (mode&0x4000) {
        const uint8_t *block=(uint8_t *)workspace;
        if (length<=8 || bytes>=size ||
            decompress_lz4_full_inplace(block,length-8,(uint8_t*)pixels,size-8)!=(int)size-8) return false;
        memcpy((uint8_t*)pixels+size-8,block+length-8,8);
    } else {
        unsigned packed=mode&32768?size/4:size/2;
        if (length!=bytes || length<=packed) return false;
        uint8_t *indices=(uint8_t*)workspace+length-packed;
        if (mode&32768) {
            for (unsigned k=0;k<packed;k++) {
                unsigned idx=indices[k];
                pixels[2*k]=workspace[idx>>4];
                pixels[2*k+1]=workspace[idx&15];
            }
        } else {
            for (unsigned k=0;k<packed;k++) pixels[k]=workspace[indices[k]];
        }
    }
    data_cache_hit_writeback(pixels,size);
    return true;
}

static bool read_pages(Model *m,const Entry *e,pi_addr_t base,unsigned color,unsigned bytes,
                       uint16_t modes[3],bool predicted) {
    unsigned stride=(m->materials*8u+15u)&~15u;
    unsigned first=e->geometry_bytes+stride*e->variants;
    Schedule *timing=schedule(m);
    if (timing->motion<first || timing->motion>bytes || (timing->motion&15) ||
        timing->expressions!=timing->motion+timing->poses*action_size(m) ||
        (!predicted && timing->expressions>bytes) || !timing->poses || timing->poses>=512) return false;
    for (int i=0;i<3;i++) if ((timing->extent[i]&15)>7) return false;
    // The Q7 timeline records a neighboring key pair and interpolation
    // amount for each playback tick, preserving the source's 30 Hz clock.
    for (int i=0;i<m->frames+m->action_frames;i++)
        if (timing->steps[i]>(timing->poses-1)*128) return false;

    // This temporary directory is only read upon a party switch. Even the
    // largest possible material count fits in the common pose scratch.
    if (!stride) return true;
    read_rom(keys,base+e->geometry_bytes+color*stride,stride);
    const uint16_t *offsets=(uint16_t *)keys;
    for (int j=0;j<m->materials;j++) {
        Material *t=&m->material[j];
        uint32_t size=t->width*t->height*2u;
        for (int b=0;b<1+(t->closed!=0);b++) {
            unsigned source=16u*offsets[4*j+2*b];
            unsigned mode=offsets[4*j+2*b+1];
            if (source<first ||
                !load_page(at(m,b?t->closed:t->page),base+source,base+timing->motion,size,mode)) return false;
            if (!b && t->channel) modes[t->channel-1]=mode;
        }
        t->source=offsets[4*j];
    }
    return true;
}

static void coin_tint(Actor *actor);

static bool load_model(int side,uint16_t species,bool shiny,RigStorage storage) {
    bool staged=storage==BATTLE_RIG;
    if ((unsigned)side>=SIDES || !species || (species>552 && (species<560 || species>=576))) return false;
    Actor *actor=&active[side];
    if (actor->model && actor->species==species && actor->shiny==shiny && actor->storage==storage) return true;
    // IW 254 is Wingull. Use the supplied flight rig only on the field.
    pi_addr_t base=0;
    unsigned size=0,n=0,color=0;
    bool from_pbr=false,from_mega=false,from_forms=false;
    Directory index __attribute__((aligned(16)));
    // The regional/later rigs override any older colour-only stand-in.
    // Use their build-time mask to avoid opening another DFS file for
    // ordinary species, including the display-only female variants.
    bool newer=species<=552 && (form_models[species/8] & (1u<<(species%8)));
    for (int bank=newer?-2:species>=560?1:species>=502?-1:0;bank<2;bank++) {
        if (bank==-1 && species<502) continue;
        if (!bank && species==254 && staged) continue;
        const char *name=bank==-2?"forms.bin":bank==-1?"mega.bin":bank?"pbr.bin":"monsters.bin";
        int length=dfs_rom_size(name);
        if (length<0 && bank) continue;
        if (length<=0) return false;
        size=(unsigned)length;
        base=dfs_rom_addr(name);
        if (!base || size<sizeof(index)) return false;
        read_rom(&index,base,sizeof(index));
        if (memcmp(index.magic,"IWM1",4) || (index.version!=4 && index.version!=5) || index.count>255 ||
            index.lookup!=16u*(index.count+1) || species>=index.species ||
            (index.species&7) || index.lookup+2u*index.species>size) return false;
        uint8_t row[16] __attribute__((aligned(16)));
        read_rom(row,base+index.lookup+(species&~7u)*2,16);
        n=row[2*(species&7)];
        color=row[2*(species&7)+1];
        if (n) {from_pbr=bank==1;from_mega=bank==-1;from_forms=bank==-2;break;}
    }
    if (!n || n>index.count) return false;
    Entry entries[2] __attribute__((aligned(16)));
    read_rom(entries,base+n*16,n<index.count?32:16);
    Entry e=entries[0];
    color+=(shiny && e.variants>1);
    if (color>=e.variants || e.variants>16 || e.geometry_bytes<32 ||
        e.geometry_bytes>SLOT_BYTES || e.texture_bytes>SLOT_BYTES ||
        (e.start|e.geometry_bytes|e.texture_bytes)&15) return false;
    uint32_t end=n<index.count?entries[1].start:size;
    if (e.start<index.lookup+2u*index.species || e.start>end || end>size || end-e.start<32) return false;
    // A switch happens between completed frames. Two pairs use the same
    // total terrain scratch as a singles battle, including both color sets.
    release(actor);
    unsigned allocation=e.geometry_bytes+e.texture_bytes;
    Model *m=reserve(side,storage,allocation,sizeof(MotionCache)+PREFIX_BYTES);
    if (!m) return false;
    base+=e.start;
    unsigned bytes=end-e.start;
    Actor next={.model=m,.storage=storage,.species=species,.shiny=shiny,.end=base+bytes,.color=color};
    read_rom(m,base,sizeof(Model));
    unsigned packed=m->fire>>16;
    m->fire&=0xffff;
    unsigned raw=e.geometry_bytes-sizeof(Model);
    unsigned stored=packed?(packed+15)&~15u:raw;
    if (stored>bytes-sizeof(Model)) goto failed;
    if (packed) {
        // Match libdragon's in-place margin, plus the PI transfer padding.
        // All page and pose offsets remain relative to the unpacked mesh.
        if (stored>=raw || e.texture_bytes<32u+(packed>>8)+stored-packed) goto failed;
        uint8_t *src=(uint8_t*)m+allocation-stored;
        read_rom(src,base+sizeof(Model),stored);
        if (decompress_lz4_full_inplace(src,packed,(uint8_t*)m+sizeof(Model),raw)!=(int)raw)
            goto failed;
        base-=raw-stored;
        bytes+=raw-stored;
        if (m->fire && m->fire<=e.geometry_bytes && e.geometry_bytes-m->fire>=8192)
            data_cache_hit_writeback(at(m,m->fire),8192);
    } else read_rom((uint8_t*)m+sizeof(Model),base+sizeof(Model),raw);
    if(staged) {
        uint8_t *stage=overworld_borrow(2,STAGE_RING_BYTES);
        if(!stage)goto failed;
        next.prefix=(Batch *)(stage+STAGE_RING_BYTES-(side+1)*PREFIX_BYTES);
    } else next.prefix=at(m,allocation+sizeof(MotionCache));
    bool young=species==BD_LAPRAS_PARTNER && e.species==BD_LAPRAS && m->bones==24 && m->materials==15;
    if (!prepare(m,&e,next.prefix,young) || !read_pages(m,&e,base,color,bytes,next.source_mode,index.version==5)) goto failed;
    if(young && m->material[10].width==32 && m->material[10].height==32)
        partner_eyes(at(m,m->material[10].page));
    const AttackPoint *points=from_forms?forms_points:from_pbr?pbr_points:from_mega?mega_points:monsters_points;
    unsigned slots=from_forms?sizeof(forms_points):from_pbr?sizeof(pbr_points):from_mega?sizeof(mega_points):sizeof(monsters_points);
    if (slots!=index.count*sizeof(*points) || points[n-1].joint>=m->bones)goto failed;
    next.point=&points[n-1];
    Schedule *timing=schedule(m);
    next.motion=base+timing->motion;
    next.pages=base;
    if(index.version==5) {
        if(staged) {
            unsigned start=STAGE_RING_BYTES+side*sizeof(MotionCache);
            uint8_t *mem=overworld_borrow(2,start+sizeof(MotionCache));
            if(!mem)goto failed;
            next.stream=(MotionCache *)(mem+start);
        } else next.stream=(MotionCache *)at(m,allocation);
        unsigned used=motion_open(next.stream,next.motion,bytes-timing->motion,
                                  timing->poses,m->bones,read_rom);
        if(!used)goto failed;
        next.expressions=next.motion+used;
    } else next.expressions=base+timing->expressions;
    next.has_run=m->action_frames==RETURN_FRAMES || (from_pbr && m->action_frames==EXTENDED_FRAMES);
    if(species==BD_GHOLDENGO)coin_tint(&next);
    *actor=next;
    return true;
failed:
    if (storage==FIELD_RIG) free(m);
    return false;
}

bool monster_load(int side,uint16_t species,bool shiny) {
    return load_model(side,species,shiny,BATTLE_RIG);
}
#include "pbr_gender.inc"
bool monster_load_gender(int side,uint16_t species,bool shiny,bool female) {
    // 560..575 are model-bank indices only. Never write a display
    // variant back into a PartyMon or use it for the icon or cry.
    if(female && species>=272 && species<=337) {
        for(unsigned i=0;i<sizeof(female_models)/sizeof(*female_models);i++)
            if(species==female_models[i] && load_model(side,560+i,shiny,BATTLE_RIG))return true;
    }
    return monster_load(side,species,shiny);
}
bool monster_load_field(int side,uint16_t species,bool shiny) {
    return load_model(side,species,shiny,FIELD_RIG);
}
bool monster_load_school(uint16_t species) {
    if(species!=BD_LUVDISC && species!=BD_FINNEON)return false;
    return load_model(1,species,false,REEF_RIG);
}
void monsters_keep_field(unsigned mask) {
    for(int i=0;i<SIDES;i++)if(active[i].model && active[i].storage!=BATTLE_RIG && !(mask&(1u<<i)))
        release(&active[i]);
}
void monsters_enter_field(void) {
    for(int i=0;i<SIDES;i++)if(active[i].storage==BATTLE_RIG)release(&active[i]);
}
void monsters_unload(void) {
    for (int i=0;i<SIDES;i++) release(&active[i]);
    ring=NULL;
    cursor=available=0;
}

// Apply the same bank and pitch as Orange about the contact point on
// her partner's back. Other Pokémon continue to use the regular pose.
static struct {float cr,sr,cp,sp,height,forward,speed;bool on,flying,kicking;} ride_axis;
static float kick_feet[2][3];

bool monsters_kicks(float feet[2][3]) {
    if(!ride_axis.kicking)return false;
    memcpy(feet,kick_feet,sizeof kick_feet);
    return true;
}

void monsters_flight(float speed) {
    ride_axis.flying=true;
    ride_axis.speed=fmaxf(0.f,fminf(speed,1.f));
}
void monsters_bank_rider(float roll,float pitch,float height,float forward) {
    ride_axis.cr=cosf(roll);ride_axis.sr=sinf(roll);
    ride_axis.cp=cosf(pitch);ride_axis.sp=sinf(pitch);
    ride_axis.height=height;ride_axis.forward=forward;
    ride_axis.on=true;
}
static inline void ride_rotate(float *x,float *y,float *z) {
    float u=ride_axis.cr*(*x)-ride_axis.sr*(*y);
    float h=ride_axis.sr*(*x)+ride_axis.cr*(*y);
    *x=u;*y=ride_axis.cp*h-ride_axis.sp*(*z);*z=ride_axis.sp*h+ride_axis.cp*(*z);
}

// The middle claw on Dodrio and the gap between Doduo's two long toes
// are the centers of the soles. Read the joints after the animated kick,
// while the blended pose is still available in the shared matrix cache.
static void kick_sockets(bool three,float c,float s,float height) {
    for(int i=0;i<2;i++) {
        int a=three?15+9*i:28+11*i,b=three?a:a+4;
        float p[3];
        for(int j=0;j<3;j++)p[j]=(keys[a][j][3]+keys[b][j][3])*(height*(.5f/POSE_ONE));
        p[1]-=ride_axis.height;p[2]-=ride_axis.forward;
        ride_rotate(p,p+1,p+2);
        p[1]+=ride_axis.height;p[2]+=ride_axis.forward;
        kick_feet[i][0]=c*p[0]+s*p[2];
        kick_feet[i][1]=p[1];
        kick_feet[i][2]=c*p[2]-s*p[0];
    }
    ride_axis.kicking=true;
}

void monsters_begin(T3DVertPacked *vertices, int capacity) {
    ride_axis.on=ride_axis.flying=ride_axis.kicking=false;
    ring=vertices;
    cursor=0;
    // Reserve four permanent prefixes behind the matrix ring. Each
    // model still fits by itself even if a group of heavy rigs wraps.
    _Static_assert(RING_LIMIT>=MAX_JOINTS*4+20,"Largest model must fit");
    available=capacity<RING_LIMIT?capacity:RING_LIMIT;
    tail_curl=bow=call=spread=0;
    for(int i=0;i<SIDES;i++)active[i].posed=false;
}
bool monster_launch_point(unsigned side,float xyz[3]) {
    if(side>=SIDES || !active[side].posed)return false;
    memcpy(xyz,active[side].launch,3*sizeof(float));
    return true;
}
float monster_center_height(unsigned side) {
    const AttackPoint *p=side<SIDES?active[side].point:NULL;
    return p?p->center/256.f:.5f;
}

void monsters_eye(float x, float y, float z) {
    eye_x=x;
    eye_y=y;
    eye_z=z;
}

float monster_play(int side, MonsterMotion motion, float seconds) {
    if ((unsigned)side>=SIDES || (unsigned)motion>MONSTER_RETURN) return 0;
    Actor *actor=&active[side];
    if (!actor->model || !actor->model->action_frames) return 0;
    if (motion==MONSTER_RETURN && !actor->has_run) return 0;
    actor->returning=motion==MONSTER_RETURN;
    // PBR's fifth track is a run. Selected Stadium rigs keep all three
    // attacks and have an additional 13-frame stride after the fifth track.
    bool shared=actor->has_run && actor->model->action_frames==EXTENDED_FRAMES;
    if (actor->returning && shared) motion=MONSTER_EXTRA;
    else if (motion==MONSTER_EXTRA &&
             (shared || actor->model->action_frames<EXTENDED_FRAMES))
        motion=MONSTER_ATTACK;
    actor->action=motion;
    actor->previous=actor->last;
    if(actor->stream && actor->previous)motion_keep(actor->stream,actor->previous-1);
    actor->start=seconds;
    return actor->returning?.42f:(action_start[motion+1]-action_start[motion])*(1.f/30.f);
}

typedef union {
    uint32_t words[POSE_WORDS];
    uint8_t bytes[POSE_BYTES];
} __attribute__((aligned(16))) PoseSpace;
_Static_assert(POSE_BYTES>=12*MAX_JOINTS+8,"pose cache stride");

static bool read_pose(PoseSpace *space,Actor *actor,unsigned id,int blend) {
    Model *m=actor->model;
    // Load only the requested key and expand it into shared Q12 scratch.
    // A second key, when needed, reuses the same input buffer.
    static const int16_t factors[8]={65,88,117,155,205,282,390,521};
    const Schedule *timing=schedule(m);
    const uint32_t *frame;
    if(actor->stream) {
        MotionCache *stream=actor->stream;
        if(blend && id==actor->previous && stream->previous==(int)id-1)
            frame=stream->outgoing;
        else {
            frame=motion_seek(stream,id-1,space->bytes,read_rom);
            if(!frame)return false;
            if(blend && id==actor->previous)motion_keep(stream,id-1);
        }
    } else {
        unsigned n=action_size(m);
        read_rom(space->words,actor->motion+(id-1)*n,n);
        frame=space->words;
    }
    if (!blend) memcpy(keys[m->bones],frame+3*m->bones,8);
    for (int i=0;i<m->bones;i++) {
        const uint32_t *v=frame+3*i;
        unsigned index=(v[0]&1)|((v[1]&1)<<1)|((v[2]&1)<<2);
        int factor=factors[index];
        for (int j=0;j<3;j++) {
            uint32_t word=v[j];
            uint16_t bound=timing->extent[j];
            int t=(int16_t)(bound&0xfff0)+(int)(((word>>1)&1023)<<(bound&15));
            int row[4]={((int32_t)word>>25)*factor,
                        ((int32_t)(word<<7)>>25)*factor,
                        ((int32_t)(word<<14)>>25)*factor,t};
            int16_t *target=keys[i][j];
            if (!blend) {
                for (int k=0;k<4;k++) target[k]=row[k];
            } else {
                for (int k=0;k<4;k++) target[k]+=((row[k]-target[k])*blend+64)>>7;
            }
        }
    }
    return true;
}

static inline void fixed_row(T3DVec4FP *out,uint32_t a,uint32_t b,uint32_t c,unsigned last) {
    uint64_t hi=((uint64_t)((a&0xffff0000u)|(b>>16))<<32)|(c&0xffff0000u)|last;
    uint64_t lo=((uint64_t)((a<<16)|(b&0xffffu))<<32)|(c<<16);
    memcpy(out->i,&hi,8);
    memcpy(out->f,&lo,8);
}

// Apply the current blended joint matrix in the same units as the skin.
static void mounted(const AttackPoint *p,float *out,float x,float y,float z,float c,float s,float height) {
    const int16_t (*mat)[4]=keys[p->joint];
    float q[3];
    for(int i=0;i<3;i++) {
        float v=mat[i][3]*ONE;
        for(int j=0;j<3;j++)v+=mat[i][j]*(float)p->offset[j];
        q[i]=v*(height/(ONE*POSE_ONE));
    }
    out[0]=x+c*q[0]+s*q[2];
    out[1]=y+q[1];
    out[2]=z+c*q[2]-s*q[0];
}

void monsters_formation(float curl) {
    tail_curl=curl;
}

// The original Charizard tail is nearly horizontal. Turn its last two
// segments around their actual parent pivots, including the flame socket.
// Keep translation and rotation together so the seams stay stitched.
static void fold_tail(int joint,float yaw,float pitch) {
    float c=cosf(yaw),s=sinf(yaw),cp=cosf(pitch),sp=sinf(pitch);
    float p[3]={keys[joint][0][3],keys[joint][1][3],keys[joint][2][3]};
    for(int i=joint;i<=4;i++)for(int j=0;j<4;j++) {
        float x=keys[i][0][j],y=keys[i][1][j],z=keys[i][2][j];
        if(j==3) {x-=p[0];y-=p[1];z-=p[2];}
        float forward=cp*z+sp*y;
        keys[i][0][j]=c*x+s*forward+(j==3?p[0]:0);
        keys[i][1][j]=cp*y-sp*z+(j==3?p[1]:0);
        keys[i][2][j]=c*forward-s*x+(j==3?p[2]:0);
    }
}

void monsters_reveal(float dip,float cry,float wings) {
    bow=dip;
    call=cry;
    spread=wings;
}

// Transform the exported hinge by its current skin matrix. Rotate every
// descendant about that point, including the translation column. The
// idle feet, tail and hips remain in contact throughout the reveal.
static void hinge(const Hinge *h,int axis,float radians) {
    int a=(axis+1)%3,b=(axis+2)%3;
    const int16_t (*m)[4]=keys[h->first];
    float u=m[a][3],v=m[b][3];
    for(int j=0;j<3;j++) {
        u+=m[a][j]*(h->pivot[j]*(1.f/ONE));
        v+=m[b][j]*(h->pivot[j]*(1.f/ONE));
    }
    float c=cosf(radians),s=sinf(radians);
    for(int k=h->first;k<h->first+h->count;k++)for(int j=0;j<4;j++) {
        float x=keys[k][a][j],y=keys[k][b][j];
        if(j==3) {x-=u;y-=v;}
        keys[k][a][j]=c*x-s*y+(j==3?u:0);
        keys[k][b][j]=s*x+c*y+(j==3?v:0);
    }
}
static void reveal_pose(const Hinge *h) {
    hinge(h,0,.121f*bow-.073f*call);
    hinge(h+1,0,.182f*bow-.203f*call);
    hinge(h+2,0,.207f*bow-.358f*call);
    hinge(h+3,0,.57f*call);
    for(int i=0;i<2;i++) {
        float sign=i?-1.f:1.f;
        hinge(h+4+i,2,sign*(.21f*spread-.29f*bow));
        hinge(h+6+i,2,sign*(.34f*spread-.13f*bow));
    }
}

#include "coin_stance.inc"

#include "flight_pose.inc"

static bool pose(PoseSpace *space, T3DMat4FP *mats, float tail[3], Actor *actor, float x, float y, float z,
                 float yaw, float height, float seconds,const float offset[3]) {
    Model *m=actor->model;
    float ticks=fmaxf(0.f,(seconds-actor->start)*30.f);
    if (actor->returning) ticks*=actor->action==MONSTER_RETURN?13.f/12.6f:27.f/12.6f;
    int frame=(int)(ticks+.001f);
    int action=actor->action;
    if (action) {
        int duration=action_start[action+1]-action_start[action];
        if (frame>=duration) {
            if (action==MONSTER_FAINT) frame=duration-1;
            else {
                action=actor->action=MONSTER_IDLE;
                actor->start+=actor->returning?.42f:duration*(1.f/30.f);
                actor->returning=false;
                ticks=fmaxf(0.f,(seconds-actor->start)*30.f);
            }
        }
    }
    if (action) {
        ticks=frame+m->frames+action_start[action];
    } else {
        frame=(int)(ticks+.5f);
        // The roof departure is a single shot. Never wrap into the perch.
        if (actor->species==254 && actor->storage!=BATTLE_RIG) {
            if (frame>=m->frames) frame=m->frames-1;
        } else frame%=m->frames;
        ticks=frame;
    }
    const FlightRig *fly=flight_rig(actor);
    if(fly)ticks=fly->first+((int)(seconds*30.f+.5f)%fly->frames);
    unsigned step=schedule(m)->steps[(int)ticks];
    actor->last=1+(step>>7);
    if(!read_pose(space,actor,actor->last,0))return false;
    if (step&127) {
        if(!read_pose(space,actor,actor->last+1,step&127))return false;
        if (step&64) actor->last++;
    }
    if (action && frame<3 && actor->previous &&
        !read_pose(space,actor,actor->previous,(3-frame)*32))return false;
    if(fly)flight_pose(fly,height,seconds);
    if(call>0 || bow>0 || spread>0) {
        if(actor->species==BD_CHARIZARD_MEGA_X && m->bones==24)reveal_pose(call_502);
        if(actor->species==BD_CHARIZARD_MEGA_Y && m->bones==18)reveal_pose(call_503);
    }
    if(tail_curl>0 && actor->species==BD_CHARIZARD && actor->model->fire_joint==4 &&
       (actor==active || actor==active+2)) {
        float u=tail_curl;
        if(action)u*=fmaxf(0,1-frame*.25f);
        else u*=fminf(1,ticks*.2f);
        fold_tail(3,1.08f*u,.31f*u);
        fold_tail(2,.60f*u,.105f*u);
    }
    float s=sinf(yaw), c=cosf(yaw);
    if(fly && (fly->species==BD_DODUO || fly->species==BD_DODRIO))
        kick_sockets(fly->species==BD_DODRIO,c,s,height);
    // Use the same blended local matrix as the face. In particular a
    // PokÃ©mon leaning into an attack can move a full head length in
    // a few ticks. Its flame or jet must follow, even on a reverse shot.
    if(actor->point && actor->storage==BATTLE_RIG) {
        mounted(actor->point,actor->launch,x,y,z,c,s,height);
        actor->posed=true;
    }
    float k=height*SCALE/(ONE*POSE_ONE);
    // Convert directly to Tiny3D's 16.16 rows. Multiplication by a
    // power of two commutes with the coordinate scale, preserving the
    // original float rounding and the final truncation.
    float scale=k*65536.f;
    float translation=k*ONE;
    bool riding=ride_axis.on && actor==active+2;
    if(riding && actor->species==BD_GHOLDENGO && m->bones==COIN_JOINTS)coin_stance(seconds);
    float seat=riding?ride_axis.height*SCALE/translation:0;
    float forward=riding?ride_axis.forward*SCALE/translation:0;
    x*=SCALE;y*=SCALE;z*=SCALE;
    for (int i=0;i<m->bones;i++) {
        // In the packed variant waist_b and all twelve descendants
        // occupy joints 16..28. Translate their common origin once,
        // leaving the animated pose and the mother's matrices intact.
        if(i==16 && offset && actor->species==BD_KANGASKHAN_MEGA && m->bones==29) {
            x+=offset[0]*SCALE;y+=offset[1]*SCALE;z+=offset[2]*SCALE;
        }
        const int16_t (*a)[4]=keys[i];
        T3DVec4FP *row=mats[i].m;
        for (int j=0;j<3;j++) {
            float u=a[0][j],v=a[1][j],w=a[2][j];
            if(riding)ride_rotate(&u,&v,&w);
            fixed_row(row+j,(int32_t)((c*u+s*w)*scale),(int32_t)(v*scale),
                      (int32_t)((c*w-s*u)*scale),0);
        }
        float u=a[0][3],v=a[1][3],w=a[2][3];
        if(riding) {
            v-=seat;w-=forward;
            ride_rotate(&u,&v,&w);
            v+=seat;w+=forward;
        }
        float tx=x+(c*u+s*w)*translation,ty=y+v*translation,tz=z+(c*w-s*u)*translation;
        if (i==m->fire_joint) {tail[0]=tx;tail[1]=ty;tail[2]=tz;}
        fixed_row(row+3,T3D_F32_TO_FIXED(tx),T3D_F32_TO_FIXED(ty),T3D_F32_TO_FIXED(tz),1);
    }
    data_cache_hit_writeback(mats,m->bones*64);
    return true;
}

static inline int16_t quantize(float a) {
    return (int)(a+32768.5f)-32768;
}

static void mesh_batch(const Batch *b,const T3DMat4FP *pose) {
    const T3DVertPacked *p=(const T3DVertPacked*)b->v;
    for(int i=0;i<b->live;) {
        int n=(p->rgbaB&255)-VERTEX_TAG;
        int j=(p->rgbaA&255)-VERTEX_TAG;
        t3d_matrix_set(&pose[j],true);
        t3d_vert_load(p,i,n);
        p+=(n+1)/2;
        i+=n;
    }
    t3d_tri_draw_strip_and_sync(strip(b),b->indices);
}

static void fire(Model *m, const float tail[3], float height, float seconds) {
    float x=tail[0],y=tail[1],z=tail[2];
    float a=eye_x*SCALE-x, b=eye_z*SCALE-z, d=eye_y*SCALE-y;
    float dist=sqrtf(a*a+b*b+1.e-5f);
    float w=height*SCALE*.108f, h=height*SCALE*.435f;
    float inv=1.f/sqrtf(dist*dist+d*d);
    float rx=b/dist,rz=-a/dist;
    float sx=rz*d*inv,sy=dist*inv,sz=-rx*d*inv;
    T3DVertPacked *v=&ring[cursor/2];
    // Bottom of the bright core touches the original socket on the tail.
    for (int i=0;i<4;i++) {
        float u=i&2?w:-w;
        float t=(i&1?-.19f:.81f)*h;
        int16_t *p=t3d_vertbuffer_get_pos(v,i);
        p[0]=quantize(x+u*rx+t*sx);
        p[1]=quantize(y+t*sy);
        p[2]=quantize(z+u*rz+t*sz);
        int16_t *st=t3d_vertbuffer_get_uv(v,i);
        st[0]=i&2?1000:8;
        st[1]=i&1?2024:8;
        *t3d_vertbuffer_get_color(v,i)=0xffffffff;
    }
    unsigned phase=(int)(seconds*21.f)&7;
    surface_t image=surface_make_linear(at(m,m->fire+phase*1024),FMT_I4,32,64);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_alphacompare(8);
    rdpq_set_prim_color(RGBA32(255,250,120,255));
    rdpq_set_env_color(RGBA32(255,32,1,255));
    rdpq_mode_combiner(RDPQ_COMBINER1((PRIM,ENV,TEX0,ENV),(0,0,0,TEX0)));
    t3d_state_set_drawflags(T3D_FLAG_TEXTURED|T3D_FLAG_DEPTH|T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    rdpq_tex_upload(TILE0,&image,NULL);
    data_cache_hit_writeback(v,64);
    t3d_vert_load(v,0,4);
    t3d_quad_draw_unindexed(0,1);
    t3d_tri_sync();
    cursor+=4;
}

// The two Mega rigs share one small loop from the base model. Each
// cheek follows three of the original fire joints, so a turn of the head
// sweeps both streamers back along the neck, including during attacks.
static void flame_vertex(T3DVertPacked *v,int i,const float p[3],const float width[3],int side,int t) {
    int16_t *xyz=t3d_vertbuffer_get_pos(v,i);
    for(int j=0;j<3;j++)xyz[j]=quantize(SCALE*(p[j]+side*width[j]));
    int16_t *st=t3d_vertbuffer_get_uv(v,i);
    st[0]=side<0?8:488;
    st[1]=t;
    *t3d_vertbuffer_get_color(v,i)=0xffffffff;
}
static void mega_flames(float x,float y,float z,float yaw,float h,float seconds,bool blue) {
    float c=cosf(yaw),s=sinf(yaw);
    float p[3][3];
    T3DVertPacked *v=&ring[cursor/2];
    mounted(blue?flame_502:flame_503,p[0],x,y,z,c,s,h);
    float a=eye_x-p[0][0],b=eye_z-p[0][2],d=eye_y-p[0][1];
    float inv=1.f/sqrtf(a*a+b*b+.0001f);
    float w=h*(blue?.103f:.096f);
    float width[3]={b*inv*w,0,-a*inv*w};
    float t=h*(blue?.36f:.33f)/sqrtf(a*a+b*b+d*d+.0001f);
    float up[3]={-d*a*inv*t,t/inv,-d*b*inv*t};
    for(int j=0;j<3;j++) {
        p[1][j]=p[0][j]+up[j]*.83f;
        p[0][j]-=up[j]*.17f;
    }
    for(int i=0;i<4;i++)flame_vertex(v,i,p[i&1],width,i&2?1:-1,i&1?8:1000);
    for(int side=0;blue && side<2;side++) {
        const AttackPoint *point=flame_502+1+3*side;
        for(int j=0;j<3;j++)mounted(point+j,p[j],x,y,z,c,s,h);
        p[1][1]+=h*.011f*sinf(seconds*14+side);
        p[2][1]+=h*(.038f+.024f*sinf(seconds*17+side));
        // A single perpendicular keeps the two adjacent quads watertight.
        float dx=p[2][0]-p[0][0],dy=p[2][1]-p[0][1],dz=p[2][2]-p[0][2];
        float ax=eye_x-p[0][0],ay=eye_y-p[0][1],az=eye_z-p[0][2];
        float u=ay*dz-az*dy,r=az*dx-ax*dz,q=ax*dy-ay*dx;
        float k=.056f*h/sqrtf(u*u+r*r+1e-7f+q*q);
        width[0]=k*u;width[1]=k*r;width[2]=k*q;
        for(int j=0;j<8;j++) {
            int n=j/4+(j&1);
            flame_vertex(v,4+side*8+j,p[n],width,j&2?1:-1,n==2?8:n?632:927);
        }
    }
    int count=blue?20:4;
    unsigned phase=(int)(seconds*21.f)&7;
    surface_t image=surface_make_linear(mega_fire_tex+phase*256,FMT_I4,16,32);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_alphacompare(8);
    rdpq_set_prim_color(blue?RGBA32(206,255,255,255):RGBA32(255,250,120,255));
    rdpq_set_env_color(blue?RGBA32(3,111,255,255):RGBA32(255,32,1,255));
    rdpq_mode_combiner(RDPQ_COMBINER1((PRIM,ENV,TEX0,ENV),(0,0,0,TEX0)));
    t3d_state_set_drawflags(T3D_FLAG_TEXTURED|T3D_FLAG_DEPTH|T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    rdpq_tex_upload(TILE0,&image,NULL);
    data_cache_hit_writeback(v,count*16);
    t3d_vert_load(v,0,count);
    t3d_quad_draw_unindexed(0,count/4);
    t3d_tri_sync();
    cursor+=count;
}

// Reuse the resident face texture as a one-page cache. The source page is
// restored on demand at the end of a hit, a switch or an interrupted move.
static uint32_t expression(Actor *actor,const Material *mat,bool blink) {
    if (blink && mat->closed) return mat->closed;
    if (!mat->channel) return mat->page;
    int channel=mat->channel-1;
    unsigned page=actor->action?(uint16_t)keys[actor->model->bones][0][channel]:0;
    if (page==1 && mat->closed) return mat->closed;
    if (page!=actor->face[channel]) {
        unsigned size=mat->width*mat->height*2u;
        pi_addr_t source=actor->pages+16*mat->source;
        unsigned mode=actor->source_mode[channel];
        if (page) {
            unsigned choice=page&0x8000?actor->color:0;
            pi_addr_t index=actor->expressions+16*((page&0x7fff)+(choice>>2));
            if (index>actor->end || actor->end-index<16u) return mat->page;
            uint16_t row[8] __attribute__((aligned(16)));
            read_rom(row,index,16);
            source=actor->pages+16*row[2*(choice&3)];
            mode=row[2*(choice&3)+1];
        }
        if (!load_page(at(actor->model,mat->page),source,actor->motion,size,mode)) return mat->page;
        if(!page && actor->species==BD_LAPRAS_PARTNER &&
           actor->model->materials==15 && mat==actor->model->material+10 && size==2048)
            partner_eyes(at(actor->model,mat->page));
        actor->face[channel]=page;
    }
    return mat->page;
}

// Whole RGBA16 pages always occupy TMEM from byte 0. Set up this
// exact case directly with the same RDPQ tile and repeat parameters
// as the general texture loader.
static inline void upload_page(Model *m,const Material *mat,uint32_t addr) {
    unsigned w=mat->width,h=mat->height;
    unsigned pitch=(2*w+7)&~7u;
    bool sm=mat->mirror&1,tm=mat->mirror&2;
    rdpq_tileparms_t flags={0};
    if (sm || tm) {
        flags.s.clamp=flags.t.clamp=true;
        if (sm) { flags.s.mask=31-__builtin_clz(w);flags.s.mirror=true; }
        if (tm) { flags.t.mask=31-__builtin_clz(h);flags.t.mirror=true; }
    }
    rdpq_set_texture_image_raw(0,PhysicalAddr(at(m,addr)),FMT_RGBA16,w,h);
    // LoadBlock carries a fractional line counter. For wider,
    // non-power-of-two images, use the SDK's limits on DXT drift.
    static const uint8_t max_lines[]={20,42,26,14,19,32};
    if (!(w&3) && (w<=40 || h<=max_lines[(w>>2)-11])) {
        rdpq_set_tile(TILE1,FMT_RGBA16,0,0,NULL);
        rdpq_set_tile(TILE0,FMT_RGBA16,0,pitch,&flags);
        rdpq_load_block(TILE1,0,0,w*h,pitch);
    } else {
        rdpq_set_tile(TILE0,FMT_RGBA16,0,pitch,&flags);
        rdpq_load_tile(TILE0,0,0,w,h);
    }
    rdpq_set_tile_size(TILE0,0,0,w<<sm,h<<tm);
}

static inline void body_light(bool band) {
    if(band)t3d_light_set_ambient((uint8_t[]){68,89,146,255});
    else t3d_light_set_ambient((uint8_t[]){197,197,197,255});
}

static void body(Actor *actor,Model *m,T3DMat4FP *mats,bool closed,bool recording) {
    // Against the open water Wingull's cyan stripe can look like a
    // gap between feathers. Shade just the band during the glider ride.
    bool gull=ride_axis.flying && actor==active+2 && actor->storage==FIELD_RIG && actor->species==BD_WINGULL;
    bool coin=actor->species==BD_GHOLDENGO && m->bones==COIN_JOINTS;
    int material=-1,previous_flags=-1;
    for (int pass=0;pass<2;pass++) {
        Batch *first=pass?at(m,m->geometry):actor->prefix;
        for (Batch *batch=first;batch->vertices;batch=next_batch(batch)) {
            if (material!=batch->material) {
                if(coin && material==0) {
                    t3d_state_set_vertex_fx(T3D_VERTEX_FX_NONE,0,0);
                    body_light(false);
                }
                material=batch->material;
                int flags=T3D_FLAG_SHADED|T3D_FLAG_DEPTH;
                if (material==UNTEXTURED) light_solid();
                else {
                    const Material *mat=&m->material[material];
                    uint32_t addr=recording?mat->page:expression(actor,mat,closed);
                    upload_page(m,mat,addr);
                    if(coin && material==0) {
                        // Only the gold reflects the environment. Keep face,
                        // belt and satchel details in their authored UVs.
                        t3d_light_set_ambient((uint8_t[]){231,228,222,255});
                        t3d_state_set_vertex_fx(T3D_VERTEX_FX_SPHERICAL_UV,mat->width,mat->height);
                    }
                    if(mat->mirror&4)flags|=T3D_FLAG_CULL_BACK;
                    if (previous_flags<0 || !(previous_flags&T3D_FLAG_TEXTURED)) light_texture(true);
                    flags|=T3D_FLAG_TEXTURED;
                }
                if (flags!=previous_flags) {
                    t3d_state_set_drawflags(flags);
                    previous_flags=flags;
                }
            }
            bool band=gull && material==0;
            if(band)body_light(true);
            mesh_batch(batch,mats);
            if(band)body_light(false);
        }
    }
    if(coin && material==0)t3d_state_set_vertex_fx(T3D_VERTEX_FX_NONE,0,0);
}

void monster_draw(int side, float x, float y, float z, float yaw, float height, float seconds) {
    monster_draw_pair(side,x,y,z,yaw,height,seconds,NULL);
}

void monster_draw_pair(int side,float x,float y,float z,float yaw,float height,float seconds,
                       const float offset[3]) {
    if(side==2)ride_axis.kicking=false;
    if ((unsigned)side>=SIDES || !ring || height<=0) return;
    Actor *actor=&active[side];
    Model *m=actor->model;
    if (!m) return;
    // In the supplied banks every idle vertex, including the tail flame,
    // stays inside 1.74 times the height about the half-height center.
    // Test a larger sphere to absorb fixed-point projection rounding. The
    // animated attacks can travel farther and always take the normal path.
    if (actor->storage==BATTLE_RIG && !actor->action) {
        const T3DViewport *viewport=t3d_viewport_get();
        T3DVec3 center={{x*SCALE,(y+height*.5f)*SCALE,z*SCALE}};
        if (viewport && !t3d_frustum_vs_sphere(&viewport->viewFrustum,&center,
                                               (height*1.84f+.03f)*SCALE)) {
            float t=fmaxf(0.f,(seconds-actor->start)*30.f);
            int frame=(int)(t+.5f)%m->frames;
            unsigned step=schedule(m)->steps[frame];
            actor->last=1+((step+64)>>7);
            return;
        }
    }
    bool blue=actor->species==BD_CHARIZARD_MEGA_X;
    int flare=blue?20:actor->species==BD_CHARIZARD_MEGA_Y?4:0;
    int needed=m->bones*4+(m->fire?4:flare);
    if (needed>available) return;
    if (cursor+needed>available) {
        // Complete pending RSP reads before recycling the ring.
        rspq_wait();
        cursor=0;
    }
    if (seconds<0) seconds=0;
    PoseSpace space __attribute__((aligned(16)));
    float tail[3]={0};
    T3DMat4FP *mats=(T3DMat4FP*)&ring[cursor/2];
    cursor+=m->bones*4;
    if(!pose(&space,mats,tail,actor,x,y,z,yaw,height,seconds,offset)) {actor->posed=false;return;}
    bool closed=!actor->action && fmodf(seconds+side*1.6f+actor->species*.137f,3.83f)<.12f;
    t3d_matrix_push_pos(1);
    body_light(false);
    t3d_light_set_directional(0,(uint8_t[]){67,67,67,255},&(T3DVec3){{-.41f,.79f,.45f}});
    t3d_light_set_count(1);
    rdpq_mode_push();
    rdpq_mode_zbuf(true,true);
    rdpq_mode_persp(true);
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_alphacompare(96);
    light_ink(light.actor,light.bounce);
    // Each herd or shoal shares one rig. Rebind the pose segment for
    // each animal and keep space for a second field rig on 4 MiB.
    bool herd=actor->storage!=BATTLE_RIG && (actor->species==BD_MILTANK || actor->species==BD_TAUROS ||
                                    actor->species==BD_LUVDISC || actor->species==BD_FINNEON);
    if ((actor->storage==BATTLE_RIG || herd) && !actor->attempted) {
        actor->attempted=true;
        // Retain headroom before recording. The largest block measured
        // across all materials and lighting modes is 16,480 bytes.
        heap_stats_t before,after;
        sys_get_heap_stats(&before);
        if (command_bytes+COMMAND_RESERVE<=COMMAND_BUDGET &&
            before.free>=COMMAND_RESERVE+HEAP_FLOOR+(herd?SLOT_BYTES:0) &&
            before.free>=before.fragmented+COMMAND_RESERVE) {
            rspq_block_begin();
            body(actor,m,t3d_segment_placeholder(T3D_SEGMENT_SKELETON),false,true);
            rspq_block_t *block=rspq_block_end();
            sys_get_heap_stats(&after);
            unsigned cost=before.free-after.free;
            if (cost<=COMMAND_BUDGET-command_bytes && after.free>=HEAP_FLOOR) {
                actor->block=block;
                actor->charge=cost;
                command_bytes+=cost;
                actor->daylight=full_daylight;
            } else rspq_block_free(block);
        }
    }
    // A scripted expression may select the dedicated closed page. Use
    // the ordinary draw for this frame whenever the address changes.
    bool eligible=actor->block && actor->daylight==full_daylight;
    if (eligible) for (int i=0;i<m->materials;i++) {
        const Material *t=&m->material[i];
        if ((t->channel || t->closed) && expression(actor,t,closed)!=t->page) {
            eligible=false;
            break;
        }
    }
    if (eligible) {
        t3d_segment_set(T3D_SEGMENT_SKELETON,mats);
        rspq_block_run(actor->block);
    } else body(actor,m,mats,closed,false);
    t3d_matrix_pop(1);
    t3d_light_set_count(0);
    t3d_light_set_ambient((uint8_t[]){255,255,255,255});
    if (m->fire) fire(m,tail,height,seconds);
    else if(flare)mega_flames(x,y,z,yaw,height,seconds,blue);
    rdpq_mode_pop();
}
