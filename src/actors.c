#include "scene.h"
#include "battle_data.h"
#include "light.h"
#include "atlas.h"
#include "rig_data.h"
#include "people_data.h"
#include "coaches.inc"
#include <t3d/t3d.h>
#include <math.h>
#include <string.h>

// The compiler in tools/cast.py orders batches by material. Their vertex
// indices are local to a single RSP DMA. All multi-byte fields are big endian.
__asm__(".pushsection .rodata\n.balign 16\n"
        "hero_close:\n.incbin \"art/hero_close.mesh\"\n.balign 16\n"
        "hero_far:\n.incbin \"art/hero_far.mesh\"\n.balign 16\n"
        "hero_wide:\n.incbin \"art/hero_wide.mesh\"\n.balign 16\n"
        "hero_mesh:\n.incbin \"art/hero.mesh\"\n.popsection");
extern uint8_t hero_mesh[],hero_close[],hero_far[],hero_wide[];
enum { FACE_W=64, FACE_H=32 };
typedef struct {
    int16_t x,y,z;
    uint16_t joint;
    uint32_t rgb;
    int16_t u,v;
} Point;
typedef struct {
    uint16_t vertices, triangles, material, indices;
    Point v[];
} Batch;
typedef struct {float m[3][4];} Mat;
typedef struct {float q[4],p[3];} Transform;
typedef struct {int16_t q[4],p[3],pad;} Key;
// Adjacent frames are contiguous and shared by the entire cast. A small
// cache keeps common poses warm without making every frame resident.
enum { KEY_CACHE=8 };
static pi_addr_t key_bank;
static Key samples[KEY_CACHE][2][BONES] __attribute__((aligned(16)));
static unsigned loaded[KEY_CACHE];
static const Key (*keys_for(unsigned start))[BONES] {
    unsigned slot=start%KEY_CACHE;
    if(loaded[slot]!=start+1) {
        unsigned bytes=sizeof(samples[0]);
        data_cache_hit_invalidate(samples[slot],bytes);
        dma_wait_finished(dma_read_async(samples[slot],key_bank+start*bytes/2,bytes));
        loaded[slot]=start+1;
    }
    return samples[slot];
}

_Static_assert(sizeof(Point)==16 && sizeof(Batch)==8 && sizeof(Key)==16,"Mesh packer ABI");
// RSP matrices cannot be overwritten until the queued DMA completes.
enum { ACTORS=8, SKINNED=0xffff };
static T3DMat4FP transforms[ACTORS][BONES];
static int instance;


static inline int16_t *strip(const Batch *batch) {
    return (int16_t*)&batch->v[batch->vertices];
}
static inline Batch *next_batch(const Batch *batch) {
    return (Batch*)(((uintptr_t)(strip(batch)+batch->indices)+7)&~(uintptr_t)7);
}

// The ROM loader copied these sections into RAM. Convert each strip in
// place once, keeping the character data independent of RSP DMEM addresses.
static void prepare(uint8_t *mesh) {
    for(Batch *b=(Batch*)mesh;b->vertices;b=next_batch(b)) {
        assert(b->vertices<=54 && b->indices<=288);
        // The ROM retains the triangle count for the importer. In memory
        // reuse that field to tell the drawing path which matrix to load.
        unsigned joint=b->v[0].joint;
        bool rigid=joint<BONES && (b->vertices&1)==0;
        for(int i=1;rigid && i<b->vertices;i++) rigid=b->v[i].joint==joint;
        b->triangles=rigid?joint:SKINNED;
        if(rigid) {
            for(int i=0;i<b->vertices;i+=2) {
                Point a=b->v[i],c=b->v[i+1];
                T3DVertPacked v={.posA={a.x,a.y,a.z},.posB={c.x,c.y,c.z},
                    .rgbaA=(a.rgb<<8)|255,.rgbaB=(c.rgb<<8)|255,
                    .stA={a.u,a.v},.stB={c.u,c.v}};
                memcpy(b->v+i,&v,sizeof(v));
            }
            data_cache_hit_writeback(b->v,b->vertices*sizeof(Point));
        }
        t3d_indexbuffer_convert(strip(b),b->indices);
        data_cache_hit_writeback(strip(b),b->indices*2);
    }
}
// Only the player is resident. Keep geometry and expression pages separate:
// the RSP consumes the former, the RDP can still be reading the latter.
// Two maximum-size outfits also hold a group of smaller sideline
// meshes. Keep them packed so a crowded room does not DMA each resident
// every frame. The RAM budget is the same as two fixed-size slots.
enum { CACHE_COUNT=10, WARDROBE=2*ACTOR_BYTES };
static pi_addr_t people,coaches;
extern int decompress_lz4_full_inplace(const uint8_t *,size_t,uint8_t *,size_t);
int actor_costume(unsigned id) {
    if(!id || id>COACH_COUNT)return ACT_TRAVELER;
    return coach_asset[id].bytes?ACT_COUNT+(int)id:coach_asset[id].face;
}
int actor_trainer(unsigned id) {
    return id<=TRAINER_CLASS_COUNT?actor_costume(id):ACT_TRAVELER;
}
static const CoachAsset *kit(int role) {
    // Use the same packed trainer in the story, catching lesson and battles.
    // Keep the field role for dialogue, movement and facial expressions.
    if(role==ACT_CROSS)return &coach_asset[COACH_CROSS];
    if(role==ACT_PRIMA)return &coach_asset[COACH_LORELEI];
    return role>ACT_COUNT && role<=ACT_COUNT+COACH_COUNT?&coach_asset[role-ACT_COUNT]:NULL;
}
static unsigned age;
static uint8_t mesh_cache[WARDROBE] __attribute__((aligned(16)));
typedef struct {unsigned code,at,end,last;} MeshTag;
static MeshTag mesh_tag[CACHE_COUNT];
// A compressed 4 KiB page ends at the back of its own buffer. Up to 15
// bytes of DMA alignment leave the 48 bytes libdragon requires in place.
enum { PAGE_SIZE=FACE_W*FACE_H*2, PAGE_MARGIN=64 };
static uint16_t cloth[ACTORS-1][2][(PAGE_SIZE+PAGE_MARGIN)/2] __attribute__((aligned(16)));
static struct {int who,expr,palette; unsigned last;bool used;} look[ACTORS-1];
static bool issued[CACHE_COUNT];
static void fetch(void *target,unsigned off,unsigned length) {
    assert(!(length&15) && off+length<=PEOPLE_LENGTH);
    data_cache_hit_invalidate(target,length);
    dma_wait_finished(dma_read_async(target,people+off,length));
}
// All ranges start on cache-line boundaries. Discard stale meshes
// before active ones and fence the RSP only when reusing a live range.
static int room_for_mesh(unsigned size,unsigned *base) {
    assert(size<=WARDROBE);
    for(;;) {
        unsigned start=0;
        int free=-1,victim=-1;
        for(int i=0;i<CACHE_COUNT;i++) {
            if(!mesh_tag[i].code) {free=i;continue;}
            if(victim<0 || mesh_tag[i].last<mesh_tag[victim].last)victim=i;
        }
        while(free>=0 && start+size<=WARDROBE) {
            unsigned next=start;
            for(int j=0;j<CACHE_COUNT;j++) {
                MeshTag m=mesh_tag[j];
                if(m.code && m.at<start+size && start<m.end && next<m.end)next=m.end;
            }
            if(start==next) {*base=start;return free;}
            start=next;
        }
        assert(victim>=0);
        if(issued[victim]) {rspq_wait();memset(issued,0,sizeof(issued));}
        mesh_tag[victim].code=0;
    }
}
// Modular outfits arrive with their shirt page just after the mesh.
// The RDP reads that page from cloth[] only. Reuse the 4 KiB tail after
// expression_page has copied it, even when a second NPC has a different
// expression. If every copy has expired, reload the pair together.
static int fabric_slot(int role) {
    for(int k=0;k<ACTORS-1;k++)if(look[k].who==role)return k;
    return -1;
}
static uint8_t *costume(int role,bool far,bool wide,bool across_field,unsigned *mesh_bytes) {
    const CoachAsset *a=kit(role);
    unsigned bytes,at,packed=0;
    bool small=far && !a;
    if(a) {
        at=a->at;bytes=a->bytes+(a->face?4096u:0);packed=a->packed;
        if(across_field || (!a->face && wide))for(unsigned k=0;k<sizeof(wide_coaches)/sizeof(*wide_coaches);k++) {
            const WideCoach *w=wide_coaches+k;
            if(w->full!=a->at)continue;
            at=w->at;bytes=w->bytes+(a->face?4096u:0);packed=w->packed;
            small=true;
            break;
        }
    } else {
        const ActorAsset *data=actor_assets+role;
        at=far?data->far_at:data->near_at;
        bytes=far?data->far_len:data->near_len;
    }
    // The cloth follows the selected mesh in its own compressed packet.
    // A cached far kit and a close kit use identical cloth and portraits.
    *mesh_bytes=a && a->face?bytes-4096u:bytes;
    const unsigned code=role*2+small;
    for(int k=0;k<CACHE_COUNT;k++) {
        if(mesh_tag[k].code==code) {
            if(a && a->face && fabric_slot(role)<0) {
                // Every issued mesh pins at least one expression slot.
                assert(!issued[k]);
                mesh_tag[k].code=0;
                break;
            }
            mesh_tag[k].last=++age;
            issued[k]=true;
            return mesh_cache+mesh_tag[k].at;
        }
    }
    unsigned n=(packed+15u)&~15u,span=(bytes+15u)&~15u,base;
    // The compressed DMA buffer is temporary, even for an outfit with
    // a 4 KiB fabric page at the end of the decompressed data.
    int i=room_for_mesh(span+n+(packed?16:0),&base);
    uint8_t *dest=mesh_cache+base;
    if(a) {
        assert(at+n<=COACH_BANK_BYTES);
        uint8_t *src=dest+span+16;
        data_cache_hit_invalidate(src,n);
        dma_wait_finished(dma_read_async(src,coaches+at,n));
        int got=decompress_lz4_full_inplace(src,packed,dest,bytes);
        assertf(got==(int)bytes,"Trainer mesh at %lu",(unsigned long)at);
    } else fetch(dest,at,bytes);
    prepare(dest);
    unsigned kept=a && a->face?*mesh_bytes:span;
    mesh_tag[i]=(MeshTag){code,base,base+kept,++age};
    issued[i]=true;
    return dest;
}
static void fetch_portrait(void *dest,const CoachAsset *a,unsigned page) {
    assert(page<4 && !a->face);
    const uint16_t *sizes=coach_pages[a-coach_asset];
    unsigned off=a->at+((a->packed+15u)&~15u);
    for(unsigned i=0;i<page;i++)off+=(sizes[i]+15u)&~15u;
    unsigned n=sizes[page],span=(n+15u)&~15u;
    assert(n && span<=PAGE_SIZE && off+span<=COACH_BANK_BYTES);
    uint8_t *src=(uint8_t *)dest+(n<PAGE_SIZE?PAGE_SIZE+PAGE_MARGIN-span:0);
    data_cache_hit_invalidate(src,span);
    dma_wait_finished(dma_read_async(src,coaches+off,span));
    if(n<PAGE_SIZE) {
        int got=decompress_lz4_full_inplace(src,n,dest,PAGE_SIZE);
        assertf(got==PAGE_SIZE,"Trainer texture at %lu",(unsigned long)off);
        data_cache_hit_writeback(dest,PAGE_SIZE);
    }
}
// The low two bits select the supplied open, shut or talking page. Mood
// changes are drawn into the existing cached portrait only on a cache miss.
// All the field faces use the same 64 x 32 projection, including Orange.
enum { PAGE_OPEN, PAGE_SHUT, PAGE_TALK };
static uint16_t face_ink(unsigned r,unsigned g,unsigned b) {
    return (r>>3)<<11 | (g>>3)<<6 | (b>>3)<<1 | 1;
}
static uint16_t half_ink(uint16_t a,uint16_t b) {
    return (((unsigned)a&0xf7bc)+((unsigned)b&0xf7bc))/2+1;
}

#include "held_breath.inc"

// The inner ends rise at the bridge, tapering down toward the temples.
// Two closed sets of lashes hold the smile. One starts to twitch.
static void cissy_grin(uint16_t p[][FACE_W],int tension) {
    uint16_t lash=face_ink(72,37,45),brow=face_ink(124,64,52);
    for(int side=-1;side<=1;side+=2)for(int d=-8;d<=8;d++) {
        int x=side<0?19-d:44+d;
        uint16_t skin=p[10][31];
        int pinch=side>0?tension:0;
        for(int j=2;j<=19;j++)p[j][x]=skin;
        static const uint8_t arc[]={6,6,7,7,7,7,7,7,7,8,8,8,8,8,9,9,9};
        int y=arc[d+8]-(d<3?pinch/2:0);
        p[y][x]=brow;
        if(d<4)p[y+1][x]=half_ink(skin,brow);
        // A small crease over the upper lid, then the lashes and the
        // outward flick at the corner. Raise the right lash in two steps.
        y=16-(d*d+4)/28-pinch;
        if(d>=-5 && d<=-2)p[y-2][x]=half_ink(skin,brow);
        if(d>=-7) {
            p[y][x]=lash;
            if(d>=-4 && d<=6)p[y+1][x]=lash;
            if(d==6 || d==7)p[y-1][x]=brow;
        }
    }
    // Retain her original small closed-lip smile even during text.
    for(int x=24;x<=39;x++)for(int y=23;y<=28;y++)p[y][x]=p[y][x<32?23:40];
    uint16_t lip=face_ink(119,51,55);
    for(int x=-5;x<=5;x++) {
        int y=26-(x*x+6)/12;
        p[y][32+x]=lip;
        p[y-1][32+x]=half_ink(p[y-1][32+x],lip);
    }
}

static void expression_ink(uint16_t *page,int role,int expr) {
    const int mood=expr>>2;
    const int frame=expr&3;
    bool talking=role==ACT_ORANGE && frame==PAGE_TALK;
    if(mood<=FACE_CLOSED && !talking)return;
    uint16_t (*p)[FACE_W]=(uint16_t (*)[FACE_W])page;
    if(talking && mood!=FACE_SURPRISED) {
        // Orange's base atlas has a closed smile but no dialogue page.
        // Open the same mouth, leaving the nose and cheek tint untouched.
        for(int y=-2;y<=2;y++)for(int x=-5;x<=5;x++) {
            if(x*x+6*y*y<=27)
                p[25+y][32+x]=y>0?face_ink(222,100,86):face_ink(103,39,52);
        }
    }
    if(mood>=FACE_STRAINED && role==ACT_COUNT+COACH_CISSY) {
        cissy_grin(p,mood-FACE_STRAINED);
    } else if(mood==FACE_GLANCE) {
        // Move the irises alone. Keep the original lids, brow and mouth.
        if(frame!=PAGE_SHUT)for(int y=12;y<=19;y++) {
            int shift=y==12 || y>=18?1:role==ACT_CROSS?3:2;
            for(int eye=0;eye<2;eye++) {
                int center=eye?44:19;
                for(int d=-5;d<=5;d++) {
                    int edge=6-(d<0?-d:d);
                    int x=center+d;
                    p[y][x]=p[y][x+(shift<edge?shift:edge)];
                }
            }
        }
    } else if(mood>FACE_CLOSED) {
        uint16_t ink=face_ink(56,30,42),lip=face_ink(120,46,46);
        if(frame!=PAGE_SHUT || mood==FACE_SMILE) {
            for(int i=-6;i<=6;i++)for(int side=-1;side<=1;side+=2) {
                int x=side<0?19-i:44+i;
                if(mood==FACE_SMILE) {
                    // The smiling eyes are curved upward on the closed
                    // page. Clear the old eyelids using the adjacent cheek.
                    for(int y=11;y<=19;y++)p[y][x]=p[20][x];
                    int y=14+(i*i+6)/14;
                    p[y][x]=ink;
                    p[y+1][x]=half_ink(ink,p[y+1][x]);
                } else if(mood==FACE_SURPRISED) {
                    // Raise brow and upper lash together without moving
                    // the catchlight or distorting the iris.
                    for(int y=4;y<=(role==ACT_IVY?15:12);y++)p[y][x]=p[y+2][x];
                } else if(mood==FACE_FOCUSED && role!=ACT_CROSS) {
                    // Drop the inner end of each eyebrow. Preserve the
                    // athlete's eye shape and the shading above the brow.
                    bool high=role==ACT_MOM || role==ACT_AIDE;
                    int base=high?5:role==ACT_IVY || role==ACT_COUNT+COACH_CISSY?8:6;
                    if(high)for(int j=3;j<=5;j++)p[j][x]=p[6][x];
                    int y=base-i/3;
                    p[y][x]=ink;
                    p[y-1][x]=half_ink(ink,p[y-1][x]);
                }
            }
        }
        // Keep the natural talking mouth for dialogue. A surprised face
        // holds the little O until the director changes the expression.
        if(frame!=PAGE_TALK || mood==FACE_SURPRISED) {
            for(int y=23;y<=28;y++)for(int x=24;x<=39;x++)
                p[y][x]=p[y][x<32?23:40];
            if(mood==FACE_SURPRISED) {
                for(int y=-2;y<=2;y++)for(int x=-3;x<=3;x++)
                    if(x*x+y*y<=7)p[25+y][32+x]=y>0?face_ink(212,100,87):ink;
            } else {
                int span=mood==FACE_SMILE?6:4;
                for(int i=-span;i<=span;i++) {
                    int y=mood==FACE_SMILE?26-(i*i+6)/12:25+(i*i>12);
                    p[y][32+i]=lip;
                    if(mood==FACE_SMILE)p[y+1][32+i]=half_ink(p[y+1][32+i],lip);
                }
            }
        }
    }
    data_cache_hit_writeback(page,4096);
}

// Orange's regular pages are indexed. Decode one on demand only when
// directed, and reuse that page across subsequent frames of the shot.
static void player_expression(int expr) {
    static uint16_t page[FACE_W*FACE_H] __attribute__((aligned(16)));
    static int last=-1;
    if(last!=expr) {
        atlas_read_rgba16(ATLAS_HERO+((expr&3)==PAGE_SHUT),page);
        if(expr&PAGE_BREATH) {
            holding_breath((uint16_t (*)[FACE_W])page);
            data_cache_hit_writeback(page,sizeof(page));
        } else expression_ink(page,ACT_ORANGE,expr);
        last=expr;
    }
    atlas_end();
    surface_t img=surface_make_linear(page,FMT_RGBA16,FACE_W,FACE_H);
    rdpq_tex_upload(TILE0,&img,NULL);
}
static unsigned expression_page(int role,int expr,int palette,const uint8_t *fabric) {
    int slot=-1;
    for(int k=0;k<ACTORS-1;k++) {
        if(look[k].who==role && look[k].expr==expr && look[k].palette==palette) {slot=k;break;}
        if(!look[k].used && (slot<0 || look[k].last<look[slot].last || look[k].who==role))slot=k;
        if(!look[k].used && look[k].who==role)break;
    }
    assert(slot>=0);
    const CoachAsset *a=kit(role);
    unsigned base=actor_assets[a?a->face:role].tex_at;
    if(look[slot].who!=role || look[slot].expr!=expr) {
        unsigned frame=expr&3;
        if(a && !a->face)fetch_portrait(cloth[slot][0],a,frame);
        else fetch(cloth[slot][0],base+4096*frame,4096);
        expression_ink(cloth[slot][0],role,expr);
    }
    if(look[slot].who!=role || look[slot].palette!=palette) {
        if(a && !a->face)fetch_portrait(cloth[slot][1],a,3);
        else if(a) {
            // The RDP may still sample this page after the RSP has
            // finished the mesh. Keep it in the expression cache.
            int from=fabric_slot(role);
            if(from<0)memcpy(cloth[slot][1],fabric,4096);
            else if(from!=slot)memcpy(cloth[slot][1],cloth[from][1],4096);
            data_cache_hit_writeback(cloth[slot][1],4096);
        } else fetch(cloth[slot][1],base+4096*(3+palette),4096);
    }
    look[slot].who=role;look[slot].expr=expr;look[slot].palette=palette;
    look[slot].used=true;look[slot].last=++age;
    return slot;
}
void actors_init(void) {
    _Static_assert(sizeof(actor_assets)/sizeof(*actor_assets)==ACT_COUNT,"NPC directory");
    coaches=dfs_rom_addr("coaches.bin");
    assert(coaches && dfs_rom_size("coaches.bin")==COACH_BANK_BYTES);
    people=dfs_rom_addr("people.bin");
    assert(people && dfs_rom_size("people.bin")==PEOPLE_LENGTH);
    key_bank=dfs_rom_addr("motion.bin");
    unsigned frames=clips[MOTIONS-1].first+clips[MOTIONS-1].steps+1;
    assert(key_bank && (unsigned)dfs_rom_size("motion.bin")==frames*BONES*sizeof(Key));
    prepare(hero_mesh); prepare(hero_far); prepare(hero_close); prepare(hero_wide);
}
static uint8_t face_override[ACT_COUNT+COACH_COUNT+1];
void actor_expression(int role,ActorExpression expression) {
    assert((unsigned)role<sizeof(face_override) && (unsigned)expression<=FACE_STRAINED);
    assert(expression!=FACE_STRAINED || role==ACT_COUNT+COACH_CISSY);
    face_override[role]=expression;
}
void actor_cissy_loss(float elapsed) {
    // The first pinch is longer. Leave a small gap before a second
    // involuntary flick, then give her time to hold the awkward smile.
    float t=fmodf(elapsed,1.83f);
    int tension=0;
    if(t>=.12f && t<.46f)tension=(t>=.19f && t<.36f)?2:1;
    else if(t>=.51f && t<.70f)tension=(t>=.55f && t<.65f)?2:1;
    face_override[ACT_COUNT+COACH_CISSY]=FACE_STRAINED+tension;
}
void actors_begin(void) {
    memset(face_override,FACE_AUTO,sizeof(face_override));
    memset(issued,0,sizeof(issued));
    for(int i=0;i<ACTORS-1;i++)look[i].used=false;
    light_ink(light.actor,light.bounce);
    instance=0;
    rdpq_mode_alphacompare(0);
    rdpq_mode_filter(FILTER_BILINEAR);
}

// Blend local rotations in the same hemisphere before walking the skeleton.
// The generated keys already choose the shortest arc within each clip.
static void sample(Transform *out,int id,float t,float weight) {
    if(weight<.001f) return;
    float at=fminf(1.f,fmaxf(0,t))*clips[id].steps;
    int i=(int)at;
    if(i>=clips[id].steps) i--;
    float b=at-i,a=1-b;
    const Key (*frames)[BONES]=keys_for(clips[id].first+i);
    const Key *key=frames[0],*next=frames[1];
    for(int j=0;j<BONES;j++) {
        float q[4];
        for(int k=0;k<4;k++) q[k]=(key[j].q[k]*a+next[j].q[k]*b)*(1.f/16384);
        if(weight>.999f) {
            for(int k=0;k<4;k++) out[j].q[k]=q[k];
            for(int k=0;k<3;k++) out[j].p[k]=(key[j].p[k]*a+next[j].p[k]*b)*(1.f/4096);
        } else {
            float d=0;
            for(int k=0;k<4;k++) d+=out[j].q[k]*q[k];
            float w=d<0?-weight:weight;
            for(int k=0;k<4;k++) out[j].q[k]=out[j].q[k]*(1-weight)+q[k]*w;
            for(int k=0;k<3;k++) {
                float r=(key[j].p[k]*a+next[j].p[k]*b)*(1.f/4096);
                out[j].p[k]+=(r-out[j].p[k])*weight;
            }
        }
    }
}

static float cycle(float t,int id) {
    float v=t/clips[id].seconds;
    return v-floorf(v);
}

// Extend the opposite hand as a knee rises. Blend from/to a planted
// stance, reusing the walk cycle's foot roll, shoulders and ponytail.
static void climb_pose(Transform *p,const Game *g) {
    float k=fminf(1,5*fminf(g->climb,1-g->climb));
    float turn=g->phase*.15915494f;
    sample(p,MOTION_IDLE,cycle(g->time,MOTION_IDLE),1);
    sample(p,MOTION_WALK,turn-floorf(turn),k);
    // Follow the visible stone treads above the underlying terrain.
    p[BONE_ROOT].p[1]+=.28f*sinf(3.14159265f*(1-g->climb));
    p[BONE_SPINE].q[0]+=.092f*k;
    p[BONE_HEAD].q[0]-=.159f*k;
    float wave=cosf(g->phase);
    for(int i=0;i<2;i++) {
        int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
        int leg=i?BONE_THIGH_R:BONE_THIGH_L;
        float reach=.5f+(i?-.5f:.5f)*wave;
        float *q=p[arm].q;
        q[0]+=k*(-.51f-.37f*reach-q[0]);
        q[3]+=k*(.86f-.39f*reach-q[3]);
        p[i?BONE_SHOULDER_L:BONE_SHOULDER_R].p[1]+=.055f*k*reach;
        p[arm+1].q[0]-=k*(.35f-.22f*reach);
        p[leg].q[0]-=.30f*k*reach;
        p[leg+1].q[0]+=.30f*k*reach;
    }
}

#include "riding.inc"
// Both wrists and the elbow pole are solved in tools/riding.py. Keep the
// grip fixed while the legs trail in the water or under the flying partner.
static void ride_grip(Transform *p,int pose,float k) {
    if(k<1)sample(p,MOTION_JUMP,.45f+.33f*k,1);
    for(int i=0;i<BONES;i++) {
        const int16_t *v=riding_pose[pose][i];
        if(k>=1) {
            for(int j=0;j<4;j++)p[i].q[j]=v[j]*(1.f/16384);
            for(int j=0;j<3;j++)p[i].p[j]=v[4+j]*(1.f/4096);
        } else {
            float d=0;
            for(int j=0;j<4;j++)d+=p[i].q[j]*v[j];
            float amount=k*(d<0?-1.f:1.f)/16384;
            for(int j=0;j<4;j++)p[i].q[j]=(1-k)*p[i].q[j]+amount*v[j];
            for(int j=0;j<3;j++)p[i].p[j]=(1-k)*p[i].p[j]+k*v[4+j]*(1.f/4096);
        }
    }
}
static void lapras_pose(Transform *p,const Game *g) {
    float k=g->mount.kind==RIDE_DIVE?1:g->mount.blend;
    ride_grip(p,GRIP_SHELL,k);
    float t=g->mount.clock;
    p[BONE_SPINE].q[0]+=k*(.013f*sinf(3*t)+.036f*g->ride);
    p[BONE_HEAD].q[0]-=k*(.023f+.026f*sinf(2.16f*t));
    p[BONE_HEAD].q[1]-=k*.24f*g->bank;
    p[BONE_PONYTAIL].q[0]-=k*(.16f*g->ride+.049f*sinf(5.3f*t));
    p[BONE_PONYTAIL].q[2]-=k*.22f*g->bank;
    for(int j=0;j<2;j++) {
        int shin=j?BONE_SHIN_L:BONE_SHIN_R;
        p[shin].q[0]+=k*.054f*sinf(t*3.2f+j*1.97f);
        p[shin+1].q[0]-=k*.036f*sinf(t*3.2f+j*1.97f);
    }
}
static void swim_pose(Transform *p,const Game *g) {
    float speed=g->ride;
    float beat=g->mount.clock*5.8f+g->phase*.61f;
    float k=g->mount.kind==RIDE_DIVE?1:g->mount.blend;
    ride_grip(p,GRIP_TRAIL,k);
    p[BONE_ROOT].p[1]+=k*(.019f*sinf(beat*2)+.021f*speed);
    p[BONE_HEAD].q[1]-=k*.115f*g->bank;
    p[BONE_PONYTAIL].q[0]+=k*(.45f+.09f*sinf(beat));
    p[BONE_PONYTAIL].q[1]+=k*.21f*g->bank;
    for(int i=0;i<2;i++) {
        int leg=i?BONE_THIGH_L:BONE_THIGH_R;
        float side=i?k:-k;
        p[leg].q[0]+=side*sinf(beat)*(.075f+.13f*speed);
        p[leg+1].q[0]+=side*.10f*cosf(beat);
        p[leg+2].q[0]+=.093f*side*sinf(beat-1.f);
    }
}

static void sky_grip(Transform *p,const Game *g) {
    bool bar=g->mount.rig==MOUNT_GLIDER;
    float t=g->mount.clock,wind=g->ride;
    ride_grip(p,bar?GRIP_GLIDE:GRIP_CARRY,1);
    p[BONE_NECK].q[0]+=.02f*sinf(t*2.6f);
    p[BONE_HEAD].q[1]-=.214f*g->bank;
    p[BONE_PONYTAIL].q[0]+=(bar?.295f:-.11f)+.075f*sinf(t*6.61f);
    p[BONE_PONYTAIL].q[2]-=.247f*g->bank;
    if(!bar)p[BONE_UPPER_ARM_L].q[2]+=.18f*wind+.126f*sinf(t*1.83f);
    for(int i=0;i<2;i++) {
        int leg=i?BONE_THIGH_L:BONE_THIGH_R;
        float sign=i?1:-1;
        p[leg].q[0]+=.085f*sign*sinf(t*3.12f)+(bar?0:.183f*wind);
        p[leg].q[2]+=.19f*g->bank;
        p[leg+1].q[0]+=.065f*sign*cosf(t*3.12f);
    }
}

static void animate(Transform *p,const Game *g,int role,bool speaking,float dir,float step) {
    float t=g->time+role*.71f;
    if(g->seat>0) {
        // The transition ends in a stable rest. Breathe and turn the
        // upper body toward a visitor without rotating the legs.
        sample(p,MOTION_SIT_DOWN,g->seat,1);
        float mix=g->seat*g->seat*(3-2*g->seat);
        p[BONE_SPINE].q[0]+=.012f*sinf(t*2.21f)*mix;
        p[BONE_CHEST].q[1]+=.154f*g->gaze*mix;
        p[BONE_HEAD].q[1]+=(.345f*g->gaze+.053f*sinf(t*1.13f))*mix;
        p[BONE_HEAD].q[0]+=(.022f*sinf(t*2.06f)-(speaking?.115f:.016f))*mix;
        p[BONE_PONYTAIL].q[0]+=.053f*sinf(t*1.95f)*mix;
        return;
    }
    if(!role && g->at_desk) {
        sample(p,MOTION_WAKE_AT_DESK,g->desk_pose,1);
        p[BONE_SPINE].q[0]+=.012f*sinf(t*2.21f);
        p[BONE_HEAD].q[1]+=g->gaze*.5f;
        p[BONE_HEAD].q[0]-=.045f*g->desk_pose;
        return;
    }
    if(role==ACT_IVY && g->professor) {
        if(g->pocket>0)sample(p,MOTION_IVY_POCKET,g->pocket,1);
        else sample(p,MOTION_IVY_TOSS,g->gesture,1);
        p[BONE_SPINE].q[0]+=.012f*sinf(t*2.43f);
        p[BONE_HEAD].q[1]+=g->gaze*.5f;
        p[BONE_HEAD].q[0]+=.016f*sinf(t*3.84f)+.106f*(1-g->desk_pose);
        return;
    }
    if(!role && g->climb) {
        climb_pose(p,g);
    } else if(g->challenge) {
        if(g->throw_ball>=0) {
            sample(p,MOTION_SEND_OUT,g->throw_ball/clips[MOTION_SEND_OUT].seconds,1);
            float settle=fminf(1,fmaxf(0,(g->throw_ball-2.75f)*4));
            if(settle>0)sample(p,MOTION_BATTLE_GUARD,cycle(t,MOTION_BATTLE_GUARD),settle);
        } else {
            sample(p,MOTION_BATTLE_GUARD,cycle(t,MOTION_BATTLE_GUARD),1);
            if(g->gesture>0 && g->gesture<1)sample(p,MOTION_BATTLE_ORDER,g->gesture,1);
        }
    } else if(role) {
        int state=speaking?MOTION_TALK:MOTION_IDLE;
        sample(p,state,cycle(t,state),1);
        if(step>0)sample(p,MOTION_WALK,fmodf(step,1.f),.98f);
        else if(g->npc_stride>0 && (!g->guest || g->guest==role))sample(p,MOTION_WALK,g->npc_phase,g->npc_stride);
        if(speaking && g->wave_time>0) sample(p,MOTION_WAVE,1-g->wave_time/1.84f,.96f);
        if(role==ACT_CROSS && g->cross_turn>0) {
            p[BONE_HEAD].q[1]-=.451f*g->gaze;
            p[BONE_HEAD].q[0]+=.052f*g->gaze;
            p[BONE_NECK].q[1]-=.103f*g->gaze;
            p[BONE_CHEST].q[1]-=.112f*g->gaze*g->gaze;
        }
    } else if(g->mount.kind>=RIDE_COVE && g->mount.alert>1.84f) {
        sample(p,MOTION_PICK_UP,(2.8f-g->mount.alert)/.96f,1);
    } else if (g->gathering) {
        bool berry=spots[g->dialog].type==BERRY;
        sample(p,berry?MOTION_PICK_BERRY:MOTION_PICK_UP,g->reach,1);
        if(g->reach<0) {
            float step=1+g->reach/STEP_TO_PICKUP;
            float dist=sqrtf(g->step_x*g->step_x+g->step_z*g->step_z);
            float k=fminf(1,dist*1.55f);
            sample(p,MOTION_WALK,.25f+.50f*step,k*sinf(step*3.14159265f));
        }
    } else if (g->mount.kind==RIDE_FLY && (g->mount.rig==MOUNT_GLIDER || g->mount.rig==MOUNT_CARRY)) {
        sky_grip(p,g);
    } else if (g->mount.tow && (g->mount.kind==RIDE_SURF || g->mount.kind==RIDE_DIVE)) {
        swim_pose(p,g);
    } else if ((g->mount.kind==RIDE_SURF || g->mount.kind==RIDE_DIVE) &&
               (g->mount.species==BD_LAPRAS || g->mount.species==BD_LAPRAS_PARTNER)) {
        lapras_pose(p,g);
    } else if (g->mount.kind>=RIDE_SURF && g->mount.kind<=RIDE_DIVE &&
               g->mount.rig!=MOUNT_TANDEM && g->mount.rig!=MOUNT_COINS) {
        // Start at the seated pose. Open the knees around the saddle,
        // bring the wrists forward, and counter-lean through a bank.
        float k=g->mount.kind==RIDE_SURF?g->mount.blend:1;
        bool deep=g->mount.kind==RIDE_DIVE;
        float grip=(deep?.90f:.32f)+g->ride*.47f;
        if(k<1)sample(p,MOTION_JUMP,.45f+.33f*k,1);
        sample(p,MOTION_SIT_DOWN,1,k);
        p[BONE_ROOT].p[1]-=.45f*k;
        p[BONE_ROOT].p[2]-=.077f*k;
        p[BONE_SPINE].q[0]+=grip*.16f*k;
        p[BONE_CHEST].q[0]+=grip*.07f*k;
        p[BONE_HEAD].q[0]-=grip*.16f*k;
        p[BONE_HEAD].q[1]-=g->bank*.16f*k;
        p[BONE_SPINE].q[2]+=.09f*g->bank*k;
        p[BONE_PONYTAIL].q[0]-=(.08f*grip+.075f*sinf(t*4.6f))*k;
        for(int i=0;i<2;i++) {
            int leg=i?BONE_THIGH_L:BONE_THIGH_R;
            int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
            float side=i?1:-1;
            bool wide=g->mount.kind==RIDE_FLY && g->mount.rig==MOUNT_BACK;
            p[leg].q[1]+=side*(wide?.45f:.34f)*k;
            p[leg].q[2]+=side*(wide?.33f:.26f)*k;
            p[leg+1].q[0]+=.083f*k;
            p[arm].q[0]-=grip*.27f*k;
            p[arm].q[2]+=side*.08f*k;
            p[arm+1].q[0]+=grip*.08f*k;
        }
    } else if ((g->sailing && g->mount.kind<RIDE_COVE) || g->mount.kind==RIDE_BOARD || g->mount.landing) {
        float phase=cycle(t,MOTION_SURF);
        float k=g->mount.kind==RIDE_SURF?g->mount.blend:1;
        sample(p,MOTION_SURF,phase,k);
        sample(p,MOTION_SURF_RIDE,phase,g->ride*k);
        // Look through the turn. Let the back hand and hair trail it,
        // leaving both planted legs in the board's coordinate system.
        p[BONE_SPINE].q[2]-=.064f*g->bank;
        p[BONE_CHEST].q[1]+=.069f*g->bank;
        p[BONE_HEAD].q[1]+=.15f*g->bank;
        p[BONE_HEAD].q[2]+=.096f*g->bank;
        p[BONE_PONYTAIL].q[2]-=.24f*g->bank;
        p[BONE_UPPER_ARM_R].q[2]+=.22f*g->bank;
        p[BONE_UPPER_ARM_L].q[2]+=.16f*g->bank;
    } else if (g->spin.direction) {
        const Spin *s=&g->spin;
        if (s->brake && s->stop>=s->brake) {
            sample(p,MOTION_PEACE_SIGN,(s->stop-s->brake)/SPIN_POSE_SECONDS,1);
        } else {
            float mix=fminf(1,s->time*7.5f);
            if (mix<1) sample(p,MOTION_RUN,g->phase*.15915494f,1);
            float phase=cycle(s->time,MOTION_SPIN);
            float speed=s->brake?1-s->stop/s->brake:1;
            if(phase>.5f) phase-=1;
            phase*=speed;
            sample(p,MOTION_SPIN,phase<0?1+phase:phase,mix);
            // Reverse the loose equipment with the turn, keeping the
            // final right-handed gesture independent of spin direction.
            p[BONE_PONYTAIL].q[1]*=s->direction*speed;
            p[BONE_PONYTAIL].q[2]*=s->direction*speed;
            p[BONE_DAYPACK].q[1]*=s->direction*speed;
        }
    } else if (g->hop>.16f && g->hop<.84f) {
        sample(p,MOTION_JUMP,1-g->hop,1);
    } else {
        float move=g->stride>.998f?1:g->stride;
        float gait=g->gait>.998f?1:g->gait;
        float phase=g->phase*.15915494f;
        if (move<.999f) {
            int state=g->dialog>=0?MOTION_BREATHING:MOTION_IDLE;
            sample(p,state,cycle(t,state),1);
            if(g->long_idle_mix>.001f && g->dialog<0) {
                static const uint8_t rest[IDLE_VARIANTS]={
                    [FIX_HAIR]=MOTION_LONG_IDLE,
                    [HANDS_ON_HIPS]=MOTION_HANDS_ON_HIPS,
                    [WRISTBAND]=MOTION_WRISTBAND
                };
                sample(p,rest[g->idle_variant],g->long_idle,g->long_idle_mix);
            }
        }
        if(move>.001f) {
            // With a fully extended stride only one cycle needs decoding.
            if(gait<.999f) sample(p,MOTION_WALK,phase,move);
            sample(p,MOTION_RUN,phase,gait*move);
        }
        // Let the current stride push off and blend back into a planted
        // foot over the first and final two frames at 30 Hz.
        if (g->hop>0)
            sample(p,MOTION_JUMP,1-g->hop,fminf(1,fminf(g->hop,1-g->hop)*6.25f));
        if(g->pickup_time>0 && g->dialog>=0)
            sample(p,MOTION_FOUND,1-g->pickup_time/1.12f,1);
    }
    // Lift the chin just enough for an overhead camera, preserving the
    // hand position in each long idle.
    float look=fmaxf(0,cosf(dir-g->yaw));
    if(!role && g->mount.kind==RIDE_DIVE) {
        // Follow the underwater portrait camera with a slight head turn.
        float q=g->mount.portrait;
        bool shell=g->mount.species==BD_LAPRAS || g->mount.species==BD_LAPRAS_PARTNER;
        p[BONE_HEAD].q[1]-=(shell?.615f:.374f)*q;
        p[BONE_HEAD].q[0]-=.04f*q;
        p[BONE_PONYTAIL].q[0]-=.14f+.083f*sinf(t*2.1f);
    } else if(role || !g->gathering)
        p[BONE_HEAD].q[0]-=.109f*look*fminf(1,g->tilt*1.9f)*(role?1:1-g->long_idle_mix);
    if(!role && g->flight.active) {
        float lift=g->flight.look;
        p[BONE_SPINE].q[0]-=.038f*lift;
        p[BONE_NECK].q[0]-=.076f*lift;
        p[BONE_HEAD].q[0]-=.172f*lift;
        p[BONE_HEAD].q[1]+=.42f*g->flight.turn;
        p[BONE_PONYTAIL].q[0]+=.225f*lift;
    }
    if (!role && g->spin.stop>g->spin.brake) {
        float k=fminf(1,(g->spin.stop-g->spin.brake)*5);
        float wide=fmaxf(0,(g->distance-DEFAULT_DISTANCE)/(HIGH_DISTANCE-DEFAULT_DISTANCE));
        p[BONE_HEAD].q[0]-=k*fminf(.29f,.19f*wide+.22f*fmaxf(0,g->tilt-.31f));
        p[BONE_PONYTAIL].q[1]*=k;
        p[BONE_PONYTAIL].q[2]*=k;
        p[BONE_DAYPACK].q[1]*=k;
    }
}

void actor_grip(const Game *g,float *x,float *y,float *z) {
    float t=fminf(31.999f,fmaxf(0,g->reach*32));
    int i=(int)t;
    const int16_t (*p)[3]=held_item[spots[g->dialog].type==BERRY];
    float a=(1-(t-i))/4096,b=(t-i)/4096;
    float u=a*p[i][0]+b*p[i+1][0],v=a*p[i][2]+b*p[i+1][2];
    float c=cosf(g->facing),s=sinf(g->facing);
    *x=g->x+u*c+v*s;
    *y=a*p[i][1]+b*p[i+1][1];
    *z=g->z+v*c-u*s;
}

#include "cissy_pose.inc"

// Cissy folds only the arms. Preserve her head turns and breathing, and
// release the pose before the throw reaches for the ball or she points.
static void cissy_stance(Transform *local,const Game *g,float step) {
    float mix=1;
    if(g->challenge && !g->versus) {
        if(g->throw_ball>=0)mix=fmaxf(1-4*g->throw_ball,(g->throw_ball-2.70f)*3.34f);
        else if(g->gesture>0 && g->gesture<1)mix=1-6*fminf(g->gesture,1-g->gesture);
    } else if(step>0 || g->npc_stride>0)return;
    if(mix<=0)return;
    mix=fminf(1,mix);
    mix=mix*mix*(3-2*mix);
    for(int j=BONE_SHOULDER_R;j<=BONE_HAND_L;j++) {
        const Key *target=&cissy_folded[j-BONE_SHOULDER_R];
        Transform *p=&local[j];
        float dot=0;
        for(int k=0;k<4;k++)dot+=p->q[k]*target->q[k];
        float a=(dot<0?-mix:mix)/16384;
        for(int k=0;k<4;k++)p->q[k]=p->q[k]*(1-mix)+a*target->q[k];
        for(int k=0;k<3;k++)p->p[k]=p->p[k]*(1-mix)+mix*target->p[k]/4096;
    }
}
#include "versus_pose.inc"

static void pose(Mat *m,const Game *g,int role,float dir,float x,float y,float z,bool speaking,float step,bool swimming) {
    Transform local[BONES];
    if(g->versus)versus_pose(local,g,role);
    else animate(local,g,role,speaking,dir,step);
    if(role==ACT_COUNT+COACH_CISSY)cissy_stance(local,g,step);
    if(swimming) {
        // Scull with the forearms. Keep the face high while the body bobs.
        float beat=g->time*3.06f+.48f*x;
        local[BONE_SPINE].q[0]+=.075f;
        local[BONE_HEAD].q[0]-=.066f;
        for(int i=0;i<2;i++) {
            int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
            float side=i?1:-1;
            local[arm].q[0]-=.28f+.095f*sinf(beat);
            local[arm].q[2]+=side*(.35f+.095f*cosf(beat));
            local[arm+1].q[0]-=.32f-.094f*sinf(beat);
        }
    }
    const CoachAsset *a=kit(role);
    float scale=(a?a->scale*.01f:actor_scale[role])*SCALE;
    float c=cosf(dir)*scale,s=sinf(dir)*scale;
    Mat world={{{c,0,s,x*SCALE},{0,scale,0,y*SCALE},{-s,0,c,z*SCALE}}};
    if(!role && g->mount.kind<RIDE_COVE && (g->sailing || g->mount.kind>=RIDE_BOARD)) {
        BoardTilt t=board_tilt(g);
        for(int i=0;i<3;i++) {
            float *p=world.m[i],a=p[0],b=p[1],d=p[2];
            float vertical=b*t.cp+d*t.sp;
            p[0]=a*t.cr+vertical*t.sr;
            p[1]=-a*t.sr+vertical*t.cr;
            p[2]=d*t.cp-b*t.sp;
        }
    }
    // Concatenate the bind inverse, joint transform and world transform
    // once per bone. Vertices are packed in Q11 movement coordinates.
    for(int j=0;j<BONES;j++) {
        float *q=local[j].q;
        float a=q[0],b=q[1],d=q[2],w=q[3];
        float k=2/(a*a+b*b+d*d+w*w);
        float r[3][3]={
            {1-k*(b*b+d*d),k*(a*b-w*d),k*(a*d+w*b)},
            {k*(a*b+w*d),1-k*(a*a+d*d),k*(b*d-w*a)},
            {k*(a*d-w*b),k*(b*d+w*a),1-k*(a*a+b*b)}
        };
        const Mat *parent=j?&m[rig[j].parent]:&world;
        float u=rig[j].x,v=rig[j].y,l=rig[j].z;
        float *shift=local[j].p;
        for(int row=0;row<3;row++) {
            const float *p=parent->m[row];
            float *t=m[j].m[row];
            for(int col=0;col<3;col++)
                t[col]=p[0]*r[0][col]+p[1]*r[1][col]+p[2]*r[2][col];
            t[3]=p[3]+p[0]*(u+shift[0])+p[1]*(v+shift[1])+p[2]*(l+shift[2])
                -t[0]*u-t[1]*v-t[2]*l;
        }
    }
    for(int j=0;j<BONES;j++) for(int row=0;row<3;row++) {
        for(int col=0;col<3;col++) m[j].m[row][col]*=1.f/2048;
        m[j].m[row][3]+=.5f;
    }
}

static inline float transform(const float *mat,float x,float y,float z) {
    return x*mat[0]+y*mat[1]+z*mat[2]+mat[3];
}

// The closed fist needs no extra vertices on ordinary frames. Only
// extend these two small solids during the held right-handed gesture.
static void peace_sign(const Mat *hand,float t) {
    float stretch=fminf(1,fminf((t-.208f)*15,(.818f-t)*15));
    if (stretch<=0) return;
    T3DVertPacked *v=scene_actor_vertices(16);
    for (int i=0;i<16;i++) {
        int16_t *pos=t3d_vertbuffer_get_pos(v,i);
        for (int k=0;k<3;k++)
            pos[k]=transform(hand->m[k],finger_base[0]+fingers[i].x*stretch,
                             finger_base[1]+fingers[i].y*stretch,finger_base[2]+fingers[i].z*stretch);
        *t3d_vertbuffer_get_color(v,i)=(fingers[i].color<<8)|255;
    }
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    data_cache_hit_writeback(v,16*16);
    t3d_vert_load(v,0,16);
    for (unsigned i=0;i<sizeof(finger_faces)/sizeof(*finger_faces);i++)
        t3d_tri_draw(finger_faces[i][0],finger_faces[i][1],finger_faces[i][2]);
    t3d_tri_sync();
}

// Each blink has exactly two states. Hold the shut texture for about
// four NTSC game frames. Stagger the intervals across the cast.
static bool eyes_closed(float seconds,int role) {
    const float at[]={2.40f,6.08f,8.95f,13.36f,16.97f};
    float t=fmodf(seconds+role*1.71f,19.14f);
    for(int i=0;i<5;i++) if(t>=at[i] && t<at[i]+.134f) return true;
    return false;
}

#include "ivy_hand.inc"

void actor_ivy_grip(const Game *g,float dir,float x,float z,float out[3]) {
    Mat bones[BONES];
    pose(bones,g,ACT_IVY,dir,x,0,z,true,0,false);
    // Center the shell over the palm ring, between wrist and knuckles.
    // Its bottom sinks just into the curled hand at the catch.
    for(int j=0;j<3;j++) {
        const float *v=bones[BONE_HAND_L].m[j];
        out[j]=(transform(v,.290f*2048,.801f*2048,.065f*2048)-.5f)/SCALE;
    }
    out[1]+=.107f;
}

void actor_dive_lips(const Game *g,float x,float y,float z,float out[3]) {
    Mat bones[BONES];
    pose(bones,g,ACT_ORANGE,g->mount.heading,x,y,z,false,0,false);
    for(int k=0;k<3;k++)
        out[k]=(transform(bones[BONE_HEAD].m[k],0,2954,465)-.5f)/SCALE;
}

void actor_throw_grip(const Game *g,int role,float dir,float x,float z,float out[3]) {
    Mat bones[BONES];
    pose(bones,g,role,dir,x,0,z,false,0,false);
    for(int j=0;j<3;j++) {
        const float *v=bones[BONE_HAND_R].m[j],*w=bones[BONE_HAND_L].m[j];
        float left=((w[0]*.30f+w[1]*.723f+w[2]*.084f)*2048+w[3]-.5f)/SCALE;
        float right=((v[0]*-.30f+v[1]*.723f+v[2]*.084f)*2048+v[3]-.5f)/SCALE;
        float mix=fminf(1,fmaxf(0,(g->throw_ball-1.04f)/.07f));
        out[j]=left+mix*(right-left);
    }
}

void actor_draw(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant) {
    actor_draw_step(g,role,x,y,z,dir,speaking,distant,false,0,false);
}
void actor_draw_step(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant,bool across_field,float step,bool swimming) {
    Mat bone[BONES];
    pose(bone,g,role,dir,x,y,z,speaking,step,swimming);
    bool breath=role==ACT_ORANGE && g->mount.kind==RIDE_DIVE;
    float pressure=breath?cheek_pressure(&g->mount):0;
    bool wide=g->challenge && distant && g->distance>=10.5f;
    // The dive camera orbits independently of the field zoom. Reserve
    // the portrait mesh for the actual push-in toward Orange's face.
    const uint8_t *model=wide?hero_wide:breath?(g->mount.portrait>.28f?hero_close:hero_mesh):
                         g->distance<5.74f?hero_close:g->distance>13.f?hero_far:hero_mesh;
    unsigned mesh_bytes=0;
    if(role) {
        assert(role>0 && (role<ACT_COUNT || kit(role)));
        bool far=distant && !speaking;
        if(!g->challenge || role==ACT_CROSS || role==ACT_PRIMA)wide=far;
        model=costume(role,far,wide,across_field && !speaking,&mesh_bytes);
    }
    const Batch *batch=(const Batch *)model;
    assert(instance<ACTORS);
    T3DMat4FP *matrices=transforms[instance++];
    uint32_t ready=0;
    unsigned material=UINT32_MAX,current=SKINNED;
    int mood=face_override[role];
    if(role==ACT_CROSS && g->cross_turn>0)mood=g->cross_turn<.59f?FACE_GLANCE:FACE_AUTO;
    bool blink=mood<FACE_STRAINED && eyes_closed(g->time,role);
    int frame=(g->shut || mood==FACE_CLOSED || mood==FACE_SMILE || mood>=FACE_STRAINED || blink)
              ?PAGE_SHUT:speaking && sinf(g->time*16)>-.41f?PAGE_TALK:PAGE_OPEN;
    int expr=frame|(mood<<2)|(breath?PAGE_BREATH:0);
    unsigned page_index=role?expression_page(role,expr,role==ACT_MOM && g->other_mom,model+mesh_bytes):0;
    while (batch->vertices) {
        if(material!=batch->material) {
            material=batch->material;
            int flags=T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT;
            if(material) {
                light_texture(false);
                flags|=T3D_FLAG_TEXTURED;
                if (role) {
                    uint16_t *page=cloth[page_index][material-1];
                    surface_t img=surface_make_linear(page,FMT_RGBA16,FACE_W,FACE_H);
                    rdpq_tex_upload(TILE0,&img,NULL);
                } else {
                    int page=material-2;
                    if(!page && (breath || mood>FACE_CLOSED || frame==PAGE_TALK))player_expression(expr);
                    else {
                        if(!page)page=frame==PAGE_SHUT?1:g->sleepy?8:0;
                        atlas_upload(ATLAS_HERO+page,NULL);
                    }
                }
            } else light_solid();
            t3d_state_set_drawflags(flags);
        }
        unsigned n=(batch->vertices+1)&~1;
        unsigned rigid=batch->triangles;
        if(rigid!=current) {
            if(rigid==SKINNED) {
                t3d_matrix_pop(1);
            } else {
                if(!(ready&(1u<<rigid))) {
                    // Tiny3D expects column-major local-to-world matrices.
                    // Remove the half-unit bias used only by CPU casts.
                    T3DMat4 mat;
                    for(int k=0;k<3;k++) for(int j=0;j<4;j++)
                        mat.m[j][k]=bone[rigid].m[k][j]-(j==3?.5f:0.f);
                    t3d_mat4_to_fixed_3x4(&matrices[rigid],&mat);
                    data_cache_hit_writeback(&matrices[rigid],sizeof(T3DMat4FP));
                    ready|=1u<<rigid;
                }
                if(current==SKINNED) t3d_matrix_push_pos(1);
                t3d_matrix_set(&matrices[rigid],true);
            }
            current=rigid;
        }
        if(rigid!=SKINNED) {
            const T3DVertPacked *mesh=(const T3DVertPacked*)batch->v;
            if(breath && material==2)mesh=puffed_face(batch,pressure);
            t3d_vert_load(mesh,0,n);
            t3d_tri_draw_strip_and_sync(strip(batch),batch->indices);
            batch=next_batch(batch);
            continue;
        }
        T3DVertPacked *buffer=scene_actor_vertices(n);
        for(int i=0;i<batch->vertices;i++) {
            const Point *p=&batch->v[i];
            const Mat *a=&bone[p->joint&31];
            int16_t *pos=t3d_vertbuffer_get_pos(buffer,i);
            float u=p->x,v=p->y,w=p->z;
            if(p->joint<32) {
                pos[0]=transform(a->m[0],u,v,w);
                pos[1]=transform(a->m[1],u,v,w);
                pos[2]=transform(a->m[2],u,v,w);
            } else {
                const Mat *b=&bone[(p->joint>>5)&31];
                float k=(p->joint>>10)*(1.f/64);
                for(int j=0;j<3;j++) {
                    float t=transform(a->m[j],u,v,w);
                    pos[j]=t+(transform(b->m[j],u,v,w)-t)*k;
                }
            }
            *t3d_vertbuffer_get_color(buffer,i)=(p->rgb<<8)|255;
            int16_t *uv=t3d_vertbuffer_get_uv(buffer,i);
            uv[0]=p->u;uv[1]=p->v;
        }
        data_cache_hit_writeback(buffer,n*16);
        t3d_vert_load(buffer,0,n);
        t3d_tri_draw_strip_and_sync(strip(batch),batch->indices);
        batch=next_batch(batch);
    }
    if(current!=SKINNED) t3d_matrix_pop(1);
    if(!role)atlas_end();
    if(role==ACT_IVY && g->professor && g->pocket<.23f)cradle(&bone[BONE_HAND_L],g->open_palm);
    if (!role && g->spin.stop>g->spin.brake)
        peace_sign(&bone[BONE_HAND_R],(g->spin.stop-g->spin.brake)/SPIN_POSE_SECONDS);
}
