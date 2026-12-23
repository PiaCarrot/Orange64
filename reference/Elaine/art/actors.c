#include "scene.h"
#include "rig_data.h"
#include "cast_data.h"
#include <t3d/t3d.h>
#include <math.h>
#include <string.h>

// The compiler in tools/cast.py orders batches by material. Their vertex
// indices are local to a single RSP DMA. All multi-byte fields are big endian.
__asm__(".pushsection .rodata\n.balign 16\n"
        "motion_keys:\n.incbin \"art/motion.bin\"\n.balign 16\n"
        "hero_close:\n.incbin \"art/hero_close.mesh\"\n.balign 16\n"
        "hero_far:\n.incbin \"art/hero_far.mesh\"\n.balign 16\n"
        "hero_mesh:\n.incbin \"art/hero.mesh\"\n.balign 16\n"
        "hero_pages:\n.incbin \"art/hero.rgba16\"\n.balign 16\n"
        "cast_data:\n.incbin \"art/cast.mesh\"\n.balign 16\n"
        "cast_far:\n.incbin \"art/cast_far.mesh\"\n.balign 16\n"
        "actor_clothing:\n.incbin \"art/outfit.rgba16\"\n.balign 16\n"
        "face_data:\n.incbin \"art/faces.rgba16\"\n.popsection");
extern uint8_t hero_mesh[],hero_close[],hero_far[];
extern uint16_t hero_pages[];
extern uint32_t cast_data[],cast_far[];
extern uint16_t face_data[],actor_clothing[];
enum { FACE_W=64, FACE_H=32, CAPACITY=4096 };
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
extern const Key motion_keys[][BONES];

_Static_assert(sizeof(Point)==16 && sizeof(Batch)==8 && sizeof(Key)==16,"Mesh packer ABI");
static T3DVertPacked vertices[CAPACITY/2] __attribute__((aligned(16)));
// RSP matrices cannot be overwritten until the queued DMA completes.
enum { ACTORS=6, SKINNED=0xffff };
static T3DMat4FP transforms[ACTORS][BONES];
static int cursor,instance;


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
void actors_init(void) {
    prepare(hero_mesh); prepare(hero_far); prepare(hero_close);
    for(int i=0;i<5;i++) {
        prepare((uint8_t*)cast_data+cast_data[i]);
        prepare((uint8_t*)cast_far+cast_far[i]);
    }
}

void actors_begin(void) {
    cursor=instance=0;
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
    const Key *key=motion_keys[clips[id].first+i];
    const Key *next=motion_keys[clips[id].first+i+1];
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

static void animate(Transform *p,const Game *g,int role,bool speaking,float dir) {
    float t=g->time+role*.71f;
    if(role) {
        int state=speaking?MOTION_TALK:MOTION_IDLE;
        sample(p,state,cycle(t,state),1);
        if(speaking && g->wave_time>0) sample(p,MOTION_WAVE,1-g->wave_time/1.84f,.96f);
    } else if (g->sailing) {
        sample(p,MOTION_SURF,cycle(t,MOTION_SURF),1);
    } else if (g->hop>0) {
        sample(p,MOTION_JUMP,1-g->hop,1);
    } else {
        float move=g->stride>.998f?1:g->stride;
        float gait=g->gait>.998f?1:g->gait;
        float phase=g->phase*.15915494f;
        if (move<.999f) {
            int state=g->dialog>=0?MOTION_BREATHING:MOTION_IDLE;
            sample(p,state,cycle(t,state),1);
            if(g->long_idle_mix>.001f && g->dialog<0)
                sample(p,MOTION_LONG_IDLE,g->long_idle,g->long_idle_mix);
        }
        if(move>.001f) {
            // With a fully extended stride only one cycle needs decoding.
            if(gait<.999f) sample(p,MOTION_WALK,phase,move);
            sample(p,MOTION_RUN,phase,gait*move);
        }
        if(g->pickup_time>0 && g->dialog>=0)
            sample(p,MOTION_FOUND,1-g->pickup_time/1.12f,1);
    }
    // Lift the chin just enough for an overhead camera, preserving the
    // brim adjustment in the long idle.
    float look=fmaxf(0,cosf(dir-g->yaw));
    p[BONE_HEAD].q[0]-=.109f*look*fminf(1,g->tilt*1.9f)*(role?1:1-g->long_idle_mix);
}

static void pose(Mat *m,const Game *g,int role,float dir,float x,float y,float z,bool speaking) {
    Transform local[BONES];
    animate(local,g,role,speaking,dir);
    float scale=actor_scale[role]*SCALE;
    float c=cosf(dir)*scale,s=sinf(dir)*scale;
    Mat world={{{c,0,s,x*SCALE},{0,scale,0,y*SCALE},{-s,0,c,z*SCALE}}};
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

// Each blink has exactly two states. Hold the shut texture for about
// four NTSC game frames. Stagger the intervals across the cast.
static bool eyes_closed(float seconds,int role) {
    const float at[]={2.40f,6.08f,8.95f,13.36f,16.97f};
    float t=fmodf(seconds+role*1.71f,19.14f);
    for(int i=0;i<5;i++) if(t>=at[i] && t<at[i]+.134f) return true;
    return false;
}

void actor_draw(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant) {
    Mat bone[BONES];
    pose(bone,g,role,dir,x,y,z,speaking);
    const uint8_t *model=g->distance<5.74f?hero_close:
                         g->distance>13.f?hero_far:hero_mesh;
    if(role) {
        const uint32_t *data=distant && !speaking?cast_far:cast_data;
        model=(const uint8_t*)data+data[role-1];
    }
    const Batch *batch=(const Batch *)model;
    assert(instance<ACTORS);
    T3DMat4FP *matrices=transforms[instance++];
    uint32_t ready=0;
    unsigned material=UINT32_MAX,current=SKINNED;
    int expr=eyes_closed(g->time,role)?1:speaking && sinf(g->time*16)>-.41f?2:0;
    while (batch->vertices) {
        if(material!=batch->material) {
            material=batch->material;
            int flags=T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT;
            if(material) {
                rdpq_mode_combiner(RDPQ_COMBINER_TEX_SHADE);
                flags|=T3D_FLAG_TEXTURED;
                surface_t img;
                if (role) {
                    uint16_t *page=material==1?face_data+((role-1)*3+expr)*FACE_W*FACE_H:
                                               actor_clothing+(role-1)*FACE_W*FACE_H;
                    img=surface_make_linear(page,FMT_RGBA16,FACE_W,FACE_H);
                } else {
                    int page=material-2;
                    if ((page==0 || page==9) && expr==1) page++;
                    img=surface_make_linear(hero_pages+page*2048,FMT_RGBA16,64,32);
                }
                rdpq_tex_upload(TILE0,&img,NULL);
            } else rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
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
            t3d_vert_load((const T3DVertPacked*)batch->v,0,n);
            t3d_tri_draw_strip_and_sync(strip(batch),batch->indices);
            batch=next_batch(batch);
            continue;
        }
        if (cursor+n>CAPACITY) {rspq_wait();cursor=0;}
        T3DVertPacked *buffer=&vertices[cursor/2];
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
        cursor+=n;
        batch=next_batch(batch);
    }
    if(current!=SKINNED) t3d_matrix_pop(1);
}
