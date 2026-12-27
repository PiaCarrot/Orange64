// Shared N64 and portable model geometry. Positions are relative to the
// front-left corner. Each wall is split at the actual window and door edges.
#include "house_mesh.h"
#include <assert.h>
#include <math.h>
static Part *parts;
static int side,total;
static void corner(Corner *v,int i,V at,float u,float t,Ink shade) {
    v[i]=(Corner){at,u,t,shade};
}
static Ink mix_rgb(Ink a,Ink b,unsigned n) {
    unsigned m=256-n;
    return (((a&0xff00ff)*m+(b&0xff00ff)*n)>>8 & 0xff00ff)
         | (((a&0xff00)*m+(b&0xff00)*n)>>8 & 0xff00);
}
#define P(x,y,z) ((V){(x),(y),(z)})
typedef struct { int u,v,w,h; } UV;
#define UVS(u,v,w,h) ((UV){u,v,w,h})
#define WHOLE UVS(0,0,64,32)
static void quad(int mat,UV uv,V a,V b,V c,V d,Ink hi,Ink lo) {
    assert(total<MAX_QUADS);
    Part *p=&parts[total++];
    p->mat=mat;p->side=side;
    int r=uv.u+uv.w-1,t=uv.v+uv.h-1;
    corner(p->vertex,0,b,r,uv.v,hi);
    corner(p->vertex,1,c,r,t,lo);
    corner(p->vertex,2,a,uv.u,uv.v,hi);
    corner(p->vertex,3,d,uv.u,t,lo);
}
static void color(V a,V b,V c,V d,Ink hi,Ink lo) {
    quad(SOLID,WHOLE,a,b,c,d,hi,lo);
}
static void face(int mat,UV uv,float x,float l,float r,float h,float z,Ink top,Ink base) {
    quad(mat,uv,P(x,h,z),P(r,h,z),P(r,l,z),P(x,l,z),top,base);
}
static void band(float x,float y,float r,float top,float z,Ink hi,Ink lo) {
    face(SOLID,WHOLE,x,y,r,top,z,hi,lo);
}
// Timber with a sunlit cap. The open rear sits flush in the wall.
static void beam(float a,float b,float y,float h,float z,float deep,Ink hi,Ink front,Ink dark) {
    band(a,y,b,y+h,z+deep,front,dark);
    color(P(a,y+h,z),P(b,y+h,z),P(b,y+h,z+deep),P(a,y+h,z+deep),hi,front);
    for(int i=0;i<2;i++) {
        float u=i?b:a;
        color(P(u,y+h,z),P(u,y+h,z+deep),P(u,y,z+deep),P(u,y,z),front,dark);
    }
}

// Facade plane in local units. The left door and right paired window have
// a real recess. Keep the plaster pattern continuous across the cut edges.
static void siding(int mat,float w,float e,float x,float l,float r,float h) {
    if (r-x<.01f || h-l<.01f) return;
    int u=roundf(54*x/w),v=roundf(30*(e-h)/e);
    int ux=roundf(54*r/w),vy=roundf(30*(e-l)/e);
    Ink hi=mix_rgb(0xfffbdc,0x986364,(unsigned)(h*h*256/(e*e)));
    Ink lo=mix_rgb(0xfffbdc,0x986364,(unsigned)(l*l*256/(e*e)));
    face(mat,UVS(u,v,ux-u+1,vy-v+1),x,l,r,h,0,hi,lo);
}

static void paired_window(int mat,float w,float e,float a,float b,float center) {
    float half=.828f;
    float x=center-half,r=center+half,l=1.30f,h=2.374f;
    siding(mat,w,e,a,.23f,x,e);
    siding(mat,w,e,x,h,r,e);
    siding(mat,w,e,x,.23f,r,l);
    siding(mat,w,e,r,.23f,b,e);
    float z=-.096f;
    face(GLASS,UVS(16,0,16,12),x,l,r,h,z,0xfff0b9,0xffffff);
    for(int i=0;i<2;i++) {
        float u=i?r:x;
        color(P(u,h,z),P(u,h,0),P(u,l,0),P(u,l,z),0x623727,0xc58336);
    }
    color(P(x,h,z),P(r,h,z),P(r,h,0),P(x,h,0),0x814223,0x673328);
    color(P(x,l,z),P(r,l,z),P(r,l,0),P(x,l,0),0xf7cb63,0xffdf81);
    beam(x-.093f,r+.093f,l-.135f,.135f,0,.155f,0xffdf7a,0xd3943c,0x935628);
    beam(x-.043f,r+.043f,h,.074f,0,.074f,0xe8aa51,0x915124,0x834321);
}

static void doorway(float a,float b,bool lab) {
    float h=lab?2.62f:2.44f;
    float z=lab?-.61f:-.142f;
    for(int j=0;j<2;j++) {
        float u=j?b:a;
        color(P(u,h,z),P(u,h,0),P(u,.14f,0),P(u,.14f,z),0x583828,0x8f5125);
    }
    color(P(a,h,z),P(b,h,z),P(b,h,0),P(a,h,0),0x4e2528,0x693718);
    if(lab) {
        face(DETAIL,UVS(16,24,16,8),a,.14f,b,h,z,0x7f6183,0xc99781);
        color(P(a,.18f,z),P(b,.18f,z),P(b,.18f,0),P(a,.18f,0),0x603631,0xce933a);
    } else {
        face(DETAIL,UVS(0,0,16,32),a,.14f,b,1.29f,z,0xffecd9,0xffdea1);
        face(GLASS,UVS(16,12,16,12),a,1.29f,b,h,z,0xffdeb2,0xfff6d4);
    }
    float post=.133f;
    beam(a-post,a,0,h,0,.124f,0xf7b55c,0xc98a38,0x87472a);
    beam(b,b+post,0,h,0,.124f,0xf7b55c,0xc98a38,0x87472a);
    beam(a-.19f,b+.19f,h,.168f,0,.178f,0xffd572,0xe6a040,0x93541f);
    float recess=lab?0.f:z;
    beam(a-.19f,b+.19f,-.15f,.33f,recess,.48f-recess,0xfdda88,0xb17a39,0x703720);
}

static void front_wall(const Building *s,float e) {
    bool lab=s->style==HALL_STYLE;
    int mat=lab?REED:STUCCO;
    float w=s->w;
    side=FRONT;
    if(s->entry<0) {
        paired_window(mat,w,e,.17f,w/2,w*.225f);
        paired_window(mat,w,e,w/2,w-.17f,w*.775f);
        band(.17f,-.21f,w-.17f,.23f,0,0xd3963b,0x754527);
        return;
    }
    float center=s->entry+.38f, half=lab?.924f:.728f;
    float l=center-half,r=center+half;
    siding(mat,w,e,.17f,.23f,l,e);
    siding(mat,w,e,l,lab?2.62f:2.44f,r,e);
    if(s->style==LOW_STYLE) siding(mat,w,e,r,.23f,w-.17f,e);
    else paired_window(mat,w,e,r,w-.17f,lab?w-1.66f:w-1.538f);
    band(.17f,-.21f,l,.23f,0,0xd3963b,0x754527);
    band(r,-.21f,w-.17f,.23f,0,0xd3963b,0x754527);
    doorway(l,r,lab);
}

static void frame(const Building *s,float e) {
    float w=s->w,d=s->d;
    int mat=s->style==HALL_STYLE?REED:STUCCO;
    front_wall(s,e);
    // Corner stiles meet the panels edge-to-edge. The shaded side walls
    // have the same reed pattern and bindings as the front elevation.
    side=BACK;
    float mid=w*.5f;
    for(int i=0;i<2;i++) {
        float a=i?mid+.07f:.17f,b=i?w-.17f:mid-.07f;
        face(mat,UVS(0,0,32,32),a,.23f,b,e,-d,0x78575d,0xf4d699);
    }
    face(STUCCO,UVS(56,0,8,32),mid-.07f,.23f,mid+.07f,e,-d,0xd48c6a,0xe5c081);
    band(.17f,-.21f,w-.17f,.23f,-d,0xbe7832,0x663823);
    for(int j=0;j<2;j++) {
        float x=j?w:0,u=j?w-.17f:.17f;
        float a=j?u:x,b=j?x:u;
        side=FRONT;
        face(STUCCO,UVS(56,0,8,32),a,-.21f,b,e,0,0xba7751,0xffd897);
        side=BACK;
        face(STUCCO,UVS(56,0,8,32),a,-.21f,b,e,-d,0x8b5432,0xcc8b3e);
        side=j?RIGHT:LEFT;
        for(int k=0;k<2;k++) {
            float z=k?-.17f:-d;
            color(P(x,e,z),P(x,e,z+.17f),P(x,-.21f,z+.17f),P(x,-.21f,z),0x7a472b,0xbe7936);
        }
        for(int i=0;i<3;i++) {
            float z=i==0?-d+.17f:i==1?-d*.5f-.09f:-d*.5f+.09f;
            float r=i==0?-d*.5f-.09f:i==1?-d*.5f+.09f:-.17f;
            quad(i==1?STUCCO:mat,i==1?UVS(56,0,8,32):UVS(0,0,24,32),
                 P(x,e,z),P(x,e,r),P(x,.23f,r),P(x,.23f,z),
                 j?0x9c7558:0x845658,j?0xf5d294:0xd9aa79);
        }
        color(P(x,.23f,-d+.17f),P(x,.23f,-.17f),P(x,-.21f,-.17f),P(x,-.21f,-d+.17f),0xbe783e,0x693326);
    }
}

static void awning(float w,float e) {
    side=FRONT;
    for(int j=0;j<3;j++) {
        float a=(w+.36f)*(j/3.f)-.18f,b=(w+.36f)*((j+1)/3.f)-.18f;
        quad(STRIPE,UVS(0,0,64,20),P(a,e-.08f,.016f),P(b,e-.08f,.016f),
             P(b,e-.58f,1.04f),P(a,e-.58f,1.04f),0xce8c82,0xfff8e0);
        face(STRIPE,UVS(0,20,64,12),a,e-.93f,b,e-.58f,1.04f,0xfff3cf,0xebc4ba);
    }
    // Two poles to the right of the door, as on block 8e.
    for(int j=0;j<2;j++) {
        float a=w-2.8f+j*.77f;
        beam(a,a+.117f,.13f,e-.71f,.795f,.119f,0xc29663,0xaf7739,0x62402d);
        beam(a-.08f,a+.197f,-.21f,.56f,.74f,.228f,0xe4cb88,0xffebbb,0x997151);
    }
}


// A full hipped thatch silhouette. The flared lower course, deep cut edge
// and tied ridge are geometry. All individual leaves stay on a 64x32 page.
static void thatch(float w,float d,float e,float peak,bool lab) {
    side=ALL;
    int mat=lab?GOLD:TILE;
    float hip=lab?1.72f:1.45f;
    float extent[4]={hip,.073f,-.52f,-.56f};
    float inset[4]={d*.5f-.16f,.04f,-.60f,-.62f};
    float height[4]={peak,e+.68f,e+.43f,e-.058f};
    int rows[4]={0,20,25,31};
    V rings[4][4];
    for(int i=0;i<4;i++) {
        float x=extent[i],z=inset[i],h=height[i];
        rings[i][0]=P(x,h,-z); rings[i][1]=P(w-x,h,-z);
        rings[i][2]=P(w-x,h,z-d);rings[i][3]=P(x,h,z-d);
    }
    for(int j=0;j<4;j++) {
        int k=(j+1)&3;
        Ink tone[4][4]={
            {0xfff8d6,0xffefd3,0xffdfbc,0x784133},
            {0xf0c4bf,0xdba392,0xe6b498,0x692f34},
            {0xd99aa1,0xc08c92,0xc78771,0x623035},
            {0xd6a4ad,0xad7781,0xce977f,0x612836}
        };
        for(int i=0;i<3;i++) {
            // Keep u constant along the roof, independent of the diagonal
            // used by the two triangles of this tapered strip.
            int top=i==0?(j&1?29:16):i==1?5:0;
            int bottom=i==0?5:0;
            UV area=UVS(bottom,rows[i],64-2*bottom,1+rows[i+1]-rows[i]);
            quad(mat,area,rings[i][j],rings[i][k],rings[i+1][k],rings[i+1][j],
                 tone[j][i],tone[j][i+1]);
            Corner *mesh=parts[total-1].vertex;
            mesh[2].u=top;
            mesh[0].u=63-top;
        }
    }
    color(rings[2][0],rings[2][1],rings[2][2],rings[2][3],0x65382a,0x491932);
    // The mat under the fringe closes the gap over the walls.
    for(int i=0;i<4;i++) {
        int j=(i+1)&3;
        V a=rings[2][i],b=rings[2][j];
        V c=P(j==0||j==3?0:w,e,j<2?0:-d),d0=P(i==0||i==3?0:w,e,i<2?0:-d);
        color(a,b,c,d0,0x713026,0x492131);
    }
    // Tied bundle across the crown.
    float crest=peak+.154f;
    V l=P(hip,crest,-d*.5f),r=P(w-hip,crest,-d*.5f);
    for(int j=0;j<2;j++) {
        int a=j?3:0,b=j?2:1;
        quad(mat,UVS(0,0,64,5),l,r,rings[0][b],rings[0][a],0xffe9cc,j?0x995570:0xf1ae97);
    }
    color(l,rings[0][3],rings[0][0],l,0x824632,0x64263b);
    color(r,rings[0][2],rings[0][1],r,0x824632,0x64263b);
}

static void flat_roof(float w,float d,float e) {
    // Route 49's ochre, stepped roof, blocks 80/82. Its front has no door.
    side=ALL;
    V rings[4][4];
    for(int i=0;i<4;i++) {
        float t=(float[]){-.33f,-.33f,.28f,.28f}[i];
        float y=e+(float[]){0,.24f,.56f,.69f}[i];
        rings[i][0]=P(t,y,-t);rings[i][1]=P(w-t,y,-t);
        rings[i][2]=P(w-t,y,t-d);rings[i][3]=P(t,y,t-d);
    }
    for(int j=0;j<4;j++) {
        int k=(j+1)&3;
        for(int i=0;i<3;i++)
            quad(DETAIL,UVS(32,0,32,16),rings[i+1][j],rings[i+1][k],rings[i][k],rings[i][j],
                 i==1?0xffeeb5:0xefad65,i==1?0xffddaf:0x99483b);
    }
    color(rings[0][0],rings[0][1],rings[0][2],rings[0][3],0x864123,0x692934);
    quad(DETAIL,UVS(32,16,32,16),rings[3][3],rings[3][2],rings[3][1],rings[3][0],0xffdda2,0xfff8cb);
}



#include "ivy_lab.inc"
#include "hangar.inc"
#include "island_facades.inc"
#include "pinkan_facades.inc"
#include "east_facades.inc"

int house_model(Part *out,const Building *s,float *eave,float *peak) {
    parts=out;
    side=ALL;
    total=0;
    if(s->style>=GROVE_STORE)east_facade(s,eave,peak);
    else if(s->style>=ABANDONED_STYLE)pinkan_facade(s,eave,peak);
    else if(s->style>=BEACH_STYLE)island_facade(s,eave,peak);
    else if(s->style==HANGAR_STYLE) {
        *eave=4.26f; *peak=6.70f;
        blimp_hangar();
    } else if(s->style==LAB_STYLE) {
        *eave=3.43f;
        *peak=7.54f;
        ivy_lab();
    } else {
        bool hall=s->style==HALL_STYLE,flat=s->style==FLAT_STYLE,low=s->style==LOW_STYLE;
        *eave=hall?3.78f:low?2.93f:3.153f;
        *peak=*eave+(hall?2.04f:flat?.69f:low?1.168f:1.89f);
        frame(s,*eave);
        if(hall) awning(s->w,*eave);
        if(flat) flat_roof(s->w,s->d,*eave);
        else thatch(s->w,s->d,*eave,*peak,hall);
    }
    return total;
}
