#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <t3d/t3d.h>
#include "rig_data.h"

enum { SKINNED=0xffff };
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

// The IWTC decoder writes Tiny3D pairs directly at these offsets.
_Static_assert(sizeof(Point)==16 && sizeof(Batch)==8 && BONES==22 &&
               sizeof(T3DVertPacked)==32 && offsetof(T3DVertPacked,posB)==8 &&
               offsetof(T3DVertPacked,rgbaA)==16 && offsetof(T3DVertPacked,rgbaB)==20 &&
               offsetof(T3DVertPacked,stA)==24 && offsetof(T3DVertPacked,stB)==28,
               "Actor mesh layout");

static inline int16_t *strip(const Batch *batch) {
    return (int16_t*)&batch->v[batch->vertices];
}
static inline Batch *next_batch(const Batch *batch) {
    return (Batch*)(((uintptr_t)(strip(batch)+batch->indices)+7)&~(uintptr_t)7);
}

// The ROM loader copied these sections into RAM. Convert each strip in
// place once, keeping the character data independent of RSP DMEM addresses.
static inline void actor_prepare(uint8_t *mesh,bool paired) {
    for(Batch *b=(Batch*)mesh;b->vertices;b=next_batch(b)) {
        assert(b->vertices<=54 && b->indices<=288);
        if(!paired) {
            // The ROM retains the triangle count for the importer. In memory
            // reuse that field to tell the drawing path which matrix to load.
            unsigned joint=b->v[0].joint;
            bool rigid=joint<BONES && (b->vertices&1)==0;
            for(int i=1;rigid && i<b->vertices;i++) rigid=b->v[i].joint==joint;
            b->triangles=rigid?joint:SKINNED;
            // Batch vertices are unlit. Keep blend selectors in the normal
            // fields so that even animated pairs have one ready-to-copy
            // block of colours and UVs. Leave an odd tail in disk format.
            for(int i=0;i+1<b->vertices;i+=2) {
                Point a=b->v[i],c=b->v[i+1];
                T3DVertPacked v={.posA={a.x,a.y,a.z},.posB={c.x,c.y,c.z},
                    .normA=rigid?0:a.joint,.normB=rigid?0:c.joint,
                    .rgbaA=(a.rgb<<8)|255,.rgbaB=(c.rgb<<8)|255,
                    .stA={a.u,a.v},.stB={c.u,c.v}};
                memcpy(b->v+i,&v,sizeof(v));
            }
        }
        if(b->triangles!=SKINNED)data_cache_hit_writeback(b->v,b->vertices*sizeof(Point));
        t3d_indexbuffer_convert(strip(b),b->indices);
        data_cache_hit_writeback(strip(b),b->indices*2);
    }
}
