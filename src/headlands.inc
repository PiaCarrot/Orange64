// Profiled terrain beyond exposed map edges. The inner edge has every
// two-unit height of the original ground. The remaining three points are
// the tree line, the shelf and its submerged toe. Coordinates are in the
// source bank, including when the next district looks across the strait.
enum { CAPE_WOODS, CAPE_STONE, CAPE_PINK, CAPE_SNOW };
typedef struct { int16_t x,z,y; } CapePoint;
typedef struct {
    CapePoint p[4];
    int16_t middle;
    uint8_t flags,seed; // crowns in bits 0..1, radius in 2..6, clearing in 7
} CapeRib;
typedef struct {
    uint8_t district,kind;
    uint16_t first,count;
} CapeSection;
typedef struct {
    int16_t level,span,edge[21];
} CapeLanding;
#include "../build/headland_points.inc"

static bool cape_offset(unsigned d,int *x,float *z) {
    *x=0;*z=0;
    if(field_district==d)return true;
    if(field_district<=DIST_TANGELO && d==(field_district^1) && peer_visible()) {
        *x=peer_x(0);*z=coast_dz+channel_bend;
        return true;
    }
    if(mandarin_visible && d==(field_district^1)) {
        *x=coast_dx;*z=coast_dz;
        return true;
    }
    if(eastern_shore(field_district) && eastern_shore(d)) {
        for(int i=0;i<EAST_NEIGHBORS;i++) {
            const EastShore *s=east_view.shore+i;
            if(s->district==d) {
                *x=east_dx(field_district,s);*z=east_dz(field_district,s);
                return true;
            }
        }
    }
    return false;
}

static inline Pt cape_point(CapePoint p,int x,float z) {
    return P(x+p.x*(1.f/128),p.y*(1.f/128),z+p.z*(1.f/128));
}

static void cape_trees(const CapeRib *rib,unsigned kind,int x,float z) {
    for(unsigned k=0;k<2;k++) {
        if(!(rib->flags&(1<<k)))continue;
        Pt p=cape_point(rib->p[k+1],x,z);
        unsigned seed=rib->seed+37*k;
        float scale=.91f+.039f*(seed&7);
        if(!in_view(p.x,p.y+2.5f,p.z,4.9f) || leaf_in_lens(p,2.4f*scale,5.7f*scale))continue;
        if(kind==CAPE_SNOW)fir_silhouette(p.x,p.y,p.z,scale,seed&1);
        else {
            bool pink=kind==CAPE_PINK;
            crown_quad(pink?PINK_LINE:TREELINE,seed&1,p.x,p.z,
                       p.y+5.62f*scale,p.y-.55f*scale,2.72f*scale,
                       pink?0xfff3ef:0xf0ffbc,pink?0xc5aba4:0x96b588);
        }
    }
}

static void cape_strip(const CapeRib *left,const CapeRib *right,unsigned kind,int x,float z) {
    Pt a[4],b[4];
    for(int i=0;i<4;i++) {
        a[i]=cape_point(left->p[i],x,z);
        b[i]=cape_point(right->p[i],x,z);
    }
    // Match the seam on a curved bank. The outer edge of this pair
    // remains straight, sharing a single shelf quad all the way down.
    Pt mid=P(.5f*(a[0].x+b[0].x),right->middle*(1.f/128),.5f*(a[0].z+b[0].z));
    Pt crest=P(.5f*(a[1].x+b[1].x),.5f*(a[1].y+b[1].y),.5f*(a[1].z+b[1].z));
    bool snow=kind==CAPE_SNOW,rock=kind==CAPE_STONE;
    int page=snow?FROST_LINE:0,u=snow?33:0;
    unsigned sun=220+(left->seed&31);
    Color high=shade(snow?0xf1ffff:kind==CAPE_PINK?0xebfcad:0x97c68b,sun);
    Color low=shade(high,201);
    bool clearing=(left->flags&right->flags&128)!=0;
    if(clearing)high=kind==CAPE_PINK?0xffffb3:0xfff4bc;
    int h=snow?6:16;
    if(abs(left->p[0].y+right->p[0].y-2*right->middle)<=1)
        tex(page,u,0,16,h,a[0],b[0],b[1],a[1],low,high);
    else {
        tex(page,u,0,16,h,a[0],mid,crest,a[1],low,high);
        tex(page,u,0,16,h,mid,b[0],b[1],crest,low,high);
    }
    if(snow) {
        tex(FROST_LINE,33,5,22,14,a[1],b[1],b[2],a[2],high,0x9accf4);
        tex(FROST_LINE,33,15,22,16,a[2],b[2],b[3],a[3],0x9accf4,0x4378a9);
    } else {
        int s=left->seed&31;
        if(clearing && kind==CAPE_WOODS)
            tex(0,32,0,32,32,a[1],b[1],b[2],a[2],high,0xecc693);
        else if(rock)tex(LIMESTONE,s,0,30,24,a[1],b[1],b[2],a[2],shade(0xf5d6bd,sun),0xad8c84);
        else tex(0,0,0,16,16,a[1],b[1],b[2],a[2],high,low);
        if(rock || kind==CAPE_PINK)
            tex(LIMESTONE,s,6,30,26,a[2],b[2],b[3],a[3],0xd6ad93,0x685571);
        else tex(0,32,0,32,32,a[2],b[2],b[3],a[3],0xffe4b2,0xe1ba96);
    }
}

static void draw_headlands(void) {
    for(unsigned i=0;i<sizeof(capes)/sizeof(*capes);i++) {
        const CapeSection *s=capes+i;
        int x;
        float z;
        if(!cape_offset(s->district,&x,&z))continue;
        const CapeRib *r=cape_ribs+s->first;
        for(int j=1;j<s->count;j++,r++) {
            // The baked sphere includes the crest and both crowns.
            float u=x+(r->p[0].x+r->p[3].x)*(1.f/256);
            float v=z+(r->p[0].z+r->p[3].z)*(1.f/256);
            if(!in_view(u,4,v,(r->flags>>2)&31))continue;
            cape_strip(r,r+1,s->kind,x,z);
            if(r->flags&3)cape_trees(r,s->kind,x,z);
        }
    }
}
