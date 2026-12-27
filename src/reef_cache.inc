#include "field_tags.h"

// Fixed, full-size reef rocks keep the same twelve corners. A compact
// CPU cache stores only the packed positions and facet normals. Wind,
// tides, the smaller companions and the far growth band stay dynamic.
typedef struct {int16_t x,y,z;uint16_t normal;} __attribute__((aligned(8))) ReefPoint;
typedef struct {
    ReefPoint rim[6],foot[6];
    float nx[6],nz[6],c,s;
    Color face[6];
    ReefTag tag;
} ReefShape;
enum {REEF_BUCKETS=8,REEF_WAYS=4};
static ReefShape shoals[REEF_BUCKETS][REEF_WAYS];
// The longer shore can put several nearby reefs in the same small
// hash bucket. Give their shape records more sets in the expanded view.
enum { SHORE_SETS=64 };
static ReefShape (*shore_shapes)[REEF_WAYS];
static unsigned reef_tick;

static inline ReefPoint reef_point(Pt p) {
    return (ReefPoint){(int)((p.x-origin_x)*SCALE+32768.5f)-32768,
                       (int)(p.y*SCALE+32768.5f)-32768,
                       (int)((p.z-origin_z)*SCALE+32768.5f)-32768,0};
}

static void reef_face(int u,int v,int w,int h,const ReefPoint *a,const ReefPoint *b,
                      const ReefPoint *c,const ReefPoint *d,Color hi,Color lo) {
    T3DVertPacked *q=next_quad(BASALT);
    // Each pair uses two 8-byte positions, two colors and two UVs.
    uint8_t *dst=(void*)q;
    memcpy(dst,b,8);memcpy(dst+8,c,8);
    memcpy(dst+32,a,8);memcpy(dst+40,d,8);
    q[0].rgbaA=q[1].rgbaA=(hi<<8)|255;
    q[0].rgbaB=q[1].rgbaB=(lo<<8)|255;
    q[0].stA[0]=q[0].stB[0]=(u+w-1)*32+8;
    q[1].stA[0]=q[1].stB[0]=u*32+8;
    q[0].stA[1]=q[1].stA[1]=v*32+8;
    q[0].stB[1]=q[1].stB[1]=(v+h-1)*32+8;
}

static ReefShape *reef_fixed(int tx,int tz,float x,float z,float w,float d,float height,
                             float turn,unsigned h,bool tidal,bool foam) {
    // A position can be visible on either side of a district crossing.
    // Cache vertices in each district's own coordinate system.
    uint32_t key=reef_position(field_district,tx,tz);
    ReefShape *row=shore_shapes?shore_shapes[h&(SHORE_SETS-1)]:shoals[h>>29];
    ReefShape *oldest=row,*r=NULL;
    for(int i=0;i<REEF_WAYS;i++) {
        if(reef_hit(&row[i].tag,key,tidal,foam)) {r=row+i;break;}
        if(row[i].tag.age<oldest->tag.age)oldest=row+i;
    }
    Color tone=rock_tint(h);
    if(!r) {
        Pt foot[6],rim[6];
        r=oldest;
        r->tag.position=key;r->tag.tidal=tidal;r->tag.foam=foam;
        r->c=cosf(turn);r->s=sinf(turn);
        rock_edges(x,z,w,d,height,r->c,r->s,h,1,foot,rim);
        for(int j=0;j<6;j++) {
            int m=(j+1)%6;
            r->rim[j]=reef_point(rim[j]);
            r->foot[j]=reef_point(foot[j]);
            r->nx[j]=foot[m].z-foot[j].z;
            r->nz[j]=foot[j].x-foot[m].x;
            r->face[j]=rock_face(r->nx[j],r->nz[j],j,tone,h);
        }
    }
    r->tag.age=++reef_tick;
    for(int j=0;j<6;j++) {
        if(r->nx[j]*(eye_x-x)+r->nz[j]*(eye_z-z)<-1.6f)continue;
        int m=(j+1)%6;
        reef_face(((h>>j)&1)*14,2,17,29,&r->rim[j],&r->rim[m],
                  &r->foot[m],&r->foot[j],r->face[j],0x364c72);
    }
    reef_face(1,1,27,16,r->rim,r->rim+1,r->rim+2,r->rim+3,0xfff7e6,shade(tone,231));
    reef_face(2,15,28,15,r->rim+3,r->rim+4,r->rim+5,r->rim,shade(tone,213),tone);
    if(foam)rock_spray(x,z,w,d,turn,h,r->c,r->s);
    return r;
}

// Between the two LOD transitions each eight-vertex outcrop is static.
// The districts with long reefs have 11 to 14 KiB left at the end of the
// scenery allocation. Keep copies there, never inside a live RSP queue.
// Vertex tint is independent of time-of-day lighting, applied on upload.
enum { REEF_SETS=8, REEF_SLOTS=8, REEF_BYTES=4*sizeof(T3DVertPacked),
       REEF_STORAGE=REEF_SETS*REEF_SLOTS*REEF_BYTES };
static struct {
    unsigned char *data;
    uint16_t pos[REEF_SETS][REEF_SLOTS];
    uint8_t next[REEF_SETS];
} mid_reef;

// Keep the distant chain resident on hardware with extra memory.
enum { OUTCROPS=1024 };
typedef struct {
    ReefShape near[SHORE_SETS][REEF_WAYS];
    uint32_t tag[OUTCROPS];
    T3DVertPacked points[OUTCROPS][4];
} OuterReef;
static OuterReef *outer_reef;

static inline unsigned char *reef_saved(unsigned h,int x,int z,T3DVertPacked *out) {
    if(outer_reef) {
        uint32_t key=reef_position(field_district,x,z);
        // A chain of adjacent reefs can fall in the same bucket. Check
        // neighbours before evicting to keep stable views stable.
        unsigned slot=h&(OUTCROPS-1);
        for(unsigned k=0;k<4;k++) {
            unsigned i=(slot+k)&(OUTCROPS-1);
            if(outer_reef->tag[i]==key) {
                memcpy(out,outer_reef->points[i],REEF_BYTES);
                return NULL;
            }
            if(!outer_reef->tag[i]) {slot=i;break;}
        }
        outer_reef->tag[slot]=key;
        return (unsigned char *)outer_reef->points[slot];
    }
    unsigned bucket=(h>>22)&(REEF_SETS-1);
    uint16_t tag=((unsigned)x<<8)|(uint8_t)z;
    // Scenery places one reef only at an odd tile centre. Zero marks a
    // vacant slot, and the complete table is dropped at district changes.
    uint16_t *row=mid_reef.pos[bucket];
    unsigned char *base=mid_reef.data+bucket*(REEF_BYTES*REEF_SLOTS);
    for(int j=0;j<REEF_SLOTS;j++)if(row[j]==tag) {
        memcpy(out,base+j*REEF_BYTES,REEF_BYTES);
        return NULL;
    }
    unsigned j=mid_reef.next[bucket]++&(REEF_SLOTS-1);
    row[j]=tag;
    return base+j*REEF_BYTES;
}

// Match the position, orientation, height and skew of the full-size
// reef. Keep distant silhouettes irregular as they lower into the tide.
static inline T3DVertPacked *reef_slot(void) {
    // Both reservations stay in the same chunk, in reverse order.
    next_quad(FAR_BASALT);
    return next_quad(FAR_BASALT);
}
static void reef_stack(T3DVertPacked *q,float x,float z,float w,float d,float height,float turn,
                       unsigned h) {
    float c=cosf(turn),s=sinf(turn);
    float k=.36f+.023f*((h>>17)&15);
    float slope=.18f+.022f*((h>>24)&7);
    float lean=w*.34f*(1-k);
    if(height<.58f)k+=.175f;
    Color tone=rock_tint(h);
    for(int i=0;i<4;i++) {
        float u=w*(i==0?1.f:i==1?-.49f:i==2?-1.f:.48f);
        float v=d*(i==0?.21f:i==1?.93f:i==2?-.42f:-.91f);
        float width=.88f+.018f*((h>>(i*4))&15);
        u*=width;v*=width;
        float y=height*(.76f+(i==0?slope:i==2?-slope:0)+.029f*((h>>(i*3+1))&3));
        int l=i==1 || i==2?56:848,m=i<2?48:452;
        put_corner(q,i+4,P(x+u*c+v*s,-.109f,z-u*s+v*c),0x344a70,l,927);
        float a=u*k+lean,b=v*k+d*.064f;
        put_corner(q,i,P(x+a*c+b*s,y,z-a*s+b*c),shade(tone,214+((h>>(i*3))&31)),l,m);
    }
}

static inline void reef_tide(T3DVertPacked *q,float growth) {
    // Only the height of the four top vertices changes at the horizon.
    // Keep the full shape cached and sink the copy sent to the RSP.
    if(growth<1.f)for(int i=0;i<4;i++) {
        int16_t *p=t3d_vertbuffer_get_pos(q,i);
        p[1]=(p[1]+6)*growth-6;
    }
}
