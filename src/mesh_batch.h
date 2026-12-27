#ifndef IW_MESH_BATCH_H
#define IW_MESH_BATCH_H

#include <assert.h>
#include <t3d/t3d.h>
#include "mesh_stream.h"

enum { MAX_JOINTS=90, PREFIX_BYTES=2560, UNTEXTURED=65535, VERTEX_TAG=MESH_TAG };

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
static inline int16_t *strip(const Batch *b) { return (int16_t*)&b->v[b->vertices]; }
static inline Batch *next_batch(const Batch *b) {
    return (Batch*)(((uintptr_t)(strip(b)+b->indices)+7)&~(uintptr_t)7);
}
// The bank stores the exact paired Tiny3D layout plus the odd vertices.
// Validate the joint runs and the original strip bounds before converting
// each strip to this build of Tiny3D's microcode addresses.
static bool valid_batch(const Batch *b,unsigned bones) {
    if ((b->paired&1) || b->paired>b->vertices) return false;
    for (int i=0;i<b->paired;) {
        const T3DVertPacked *v=(const T3DVertPacked *)&b->v[i];
        unsigned joint=(v->rgbaA&255u)-VERTEX_TAG;
        unsigned n=(v->rgbaB&255u)-VERTEX_TAG;
        if (joint>=bones || !n || (n&1) || i+n>b->paired) return false;
        i+=n;
    }
    bool tail[MAX_JOINTS]={false};
    for (int i=b->paired;i<b->vertices;i++) {
        unsigned joint=b->v[i].pad;
        if (joint>=bones || tail[joint]) return false;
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

static void pack_legacy_batch(Batch *dst,const Batch *src) {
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
}

_Static_assert(sizeof(Vertex)==16 && sizeof(Batch)==8 && sizeof(T3DVertPacked)==32,
               "Tiny3D batch format");

// Validate the spans before writing. The filtered path validates commands
// and strip indices during decoding. Older or custom-colored batches still
// use the original Tiny3D layout.
static bool mesh_prepare(Batch *start,unsigned bytes,unsigned vertices,unsigned bones,
                         unsigned materials,Batch *prefix,void (*edit)(Batch *)) {
    if (bytes<8 || !bones || bones>MAX_JOINTS) return false;
    unsigned total=0,extra=0;
    for(Batch *b=start;b->vertices;b=next_batch(b)) {
        unsigned paired=b->paired&~(MESH_FILTERED|MESH_MIRROR);
        if(b->vertices>54 || !b->indices || b->indices>288 ||
           paired>b->vertices || (paired&1) ||
           (b->material!=UNTEXTURED && b->material>=materials) ||
           (uintptr_t)next_batch(b)+8>(uintptr_t)start+bytes) return false;
        if (!(b->paired&MESH_FILTERED) && !valid_batch(b,bones)) return false;
        total+=(b->vertices+1)&~1;
        extra+=(b->vertices-paired)*16;
    }
    if(total!=vertices) return false;
    // Grow the batches in place. The prefix holds enough whole batches
    // to ensure that every remaining output ends inside already-read input.
    Batch *head=prefix,*main=start;
    for(Batch *src=start;src->vertices;) {
        Batch *next=next_batch(src);
        unsigned n=src->vertices, paired=src->paired&~(MESH_FILTERED|MESH_MIRROR);
        unsigned span=(uintptr_t)next-(uintptr_t)src+(n-paired)*16;
        bool early=(uintptr_t)head-(uintptr_t)prefix<extra;
        Batch *dst=early?head:main;
        if(early) {
            if((uintptr_t)head+span+8>(uintptr_t)prefix+PREFIX_BYTES) return false;
        } else if((uintptr_t)main+span>(uintptr_t)next) return false;
        if(src->paired&MESH_FILTERED) {
            unsigned group=src->material, count=src->indices;
            if(!mesh_unpack((uint8_t*)dst->v,(const uint8_t*)src->v,n,
                            src->paired&~MESH_FILTERED,count,bones))
                return false;
            dst->vertices=2*n-paired;
            dst->live=n;
            dst->indices=count;
            dst->material=group;
        } else {
            pack_legacy_batch(dst,src);
        }
        if(edit) edit(dst);
        t3d_indexbuffer_convert(strip(dst),dst->indices);
        data_cache_hit_writeback(dst,span);
        if(early)head=next_batch(dst);
        else main=next_batch(dst);
        src=next;
    }
    memset(head,0,sizeof(Batch));
    memset(main,0,sizeof(Batch));
    return true;
}

#endif
