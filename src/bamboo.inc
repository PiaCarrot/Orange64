// Clustered bamboo uses the existing tree and palm vertex slots. The
// two kinds of planting share one 64 x 32 page and use the same root
// clearance and camera fades as the woodland they replace.
static void cane_spray(T3DVertPacked *mesh,int slot,Pt centre,unsigned i,float k,Color tone) {
    float w=1.95f*k,h=1.26f*k;
    float x=centre.x,z=centre.z,y=centre.y;
    float a=dx[i&7]*w,b=dz[i&7]*w;
    float lift=(((i>>2)&1)?-.22f:.22f)*k;
    // Angle the boughs into a roof on the puzzle side, so the same
    // leaf texture remains visible under the nearly vertical camera.
    float roof=field_district==DIST_MIKAN;
    // The same stems occur on both sides of the open walk. Lean them
    // progressively into the ceiling in the shared stretch of forest.
    bool thicket=field_district==DIST_THICKET;
    float u=x-(thicket?CANE_SOUTH_X:CANE_NORTH_X);
    float v=z-(thicket?CANE_SOUTH_Z:CANE_NORTH_Z);
    if((roof || thicket) && fabsf(u)<12 && fabsf(v)<10)
        roof=ease(v,-6.5f,1.5f);
    float q=.732f*roof;
    h*=1-.53f*roof;
    palm_quad(mesh,slot,16,0,48,32,
        P(x-a-b*q,y+h-lift,z-b+a*q),P(x+a-b*q,y+h+lift,z+b+a*q),
        P(x+a+b*q,y-h+lift,z+b-a*q),P(x-a+b*q,y-h-lift,z-b-a*q),tone,shade(tone,201));
}

// Twelve existing bark quads fit four triangular culms. A few lower
// boughs break up the straight lines near the path. The tips move in
// the sea breeze with the same 64-vertex update as a palm.
static void bake_bamboo(Palm *p) {
    const unsigned h=p->seed;
    float k=.91f+.034f*(h%8);
    p->k=k;p->cx=p->x;p->cz=p->z;
    static const float ux[]={.866f,-.866f,0,.866f},uz[]={.5f,.5f,-1,.5f};
    for(int j=0;j<4;j++) {
        int dir=(2*j+((h>>11)&7))&7;
        float x=p->x+.57f*dx[dir],z=p->z+.57f*dz[dir];
        float a=dx[dir]*.487f,b=dz[dir]*.436f;
        float w=.162f+.019f*((h>>(j*3))&3);
        float rise=k*(4.36f+.21f*((h>>(4*j))&7));
        for(int f=0;f<3;f++) {
            Color hi=f==0?0xfff6c2:0xa8de93;
            palm_quad(p->mesh->bark,j*3+f,(j&1)*8,0,8,32,
                     P(x+a+ux[f]*w,p->y+rise,z+b+uz[f]*w),
                     P(x+a+ux[f+1]*w,p->y+rise,z+b+uz[f+1]*w),
                     P(x+ux[f+1]*w,p->y-.28f,z+uz[f+1]*w),
                     P(x+ux[f]*w,p->y-.28f,z+uz[f]*w),hi,shade(hi,169));
        }
        for(int i=0;i<4;i++) {
            float t=.978f-.151f*i;
            Pt at=P(x+a*t,p->y+t*rise,z+b*t);
            cane_spray(p->mesh->leaves,4*j+i,at,(h>>8)+dir+i*2,
                       k*(1-.083f*i),i<2?0xf7ffbf:0xafdbae);
            if(i==3)p->tips[j]=at;
        }
    }
}

#define CANE_BREAK(i) (0x8000 | (i))
static int16_t cane_strip[] __attribute__((aligned(16)))={
    0,3,1,4,2,5,0,3,
    CANE_BREAK(6),9,7,10,8,11,6,9,
    CANE_BREAK(12),13,14,15,CANE_BREAK(16),17,18,19,
    CANE_BREAK(20),21,22,23,CANE_BREAK(24),25,26,27,
    CANE_BREAK(28),29,30,31
};
#undef CANE_BREAK
enum { CANE_COUNT=sizeof(cane_strip)/sizeof(*cane_strip) };

static void bake_canes(T3DVertPacked *mesh,float x,float y,float z,float k,unsigned h,int side) {
    // Match the orientation as well as the scale selected by init_woods.
    if(thicket_bend(x,z))h=seed((int)x-CANE_SHIFT_X-WEST,(int)z-CANE_SHIFT_Z);
    for(int j=0;j<2;j++) {
        int dir=((h>>12)&3)+4*j;
        float a=.43f*k*dx[dir],b=.43f*k*dz[dir];
        float rise=k*(side==j?5.18f:4.48f);
        float r=k*.191f;
        for(int i=0;i<3;i++) {
            float u=(float[]){.866f,-.866f,0}[i]*r;
            float v=(float[]){.5f,.5f,-1}[i]*r;
            int s=(j*8+(int[]){1,6,3}[i])*32+8;
            Color c=i==0?0xfffacc:i==1?0xdff4b3:0x97cc8a;
            put_corner(mesh,6*j+i,P(x+1.99f*a+u,y+rise,z+1.99f*b+v),c,s,8);
            put_corner(mesh,6*j+3+i,P(x+a+u,y-.35f,z+b+v),shade(c,172),s,31*32);
        }
        for(int i=0;i<2;i++) {
            Pt at=P(x+1.92f*a,y+rise-(.14f+.93f*i)*k,z+1.92f*b);
            cane_spray(mesh,3+2*j+i,at,(h>>5)+i*2+3*j,k,i?0xdaeaa8:0xfffcb8);
        }
    }
    cane_spray(mesh,7,P(x,y+2.64f*k,z),h>>9,k*.973f,0x9bc593);
}
