// IslandWalker's GetSubstitutePic uses both facings of the 16x16
// MonsterSpriteGFX. Build the doll in those units so the ears, dark eyes,
// short arms, crest and round belly read from the two reverse angles.
#pragma GCC push_options
#pragma GCC optimize("Os")
typedef struct { Pt base; float c,s,height; } DollSpace;
static inline Pt doll_pt(DollSpace m,float x,float y,float z) {
    return P(m.base.x+m.c*x+m.s*z,m.base.y+m.height*y,m.base.z+m.c*z-m.s*x);
}
static void doll_band(DollSpace m,float y,float w,float d,float z,Color col) {
    for(int i=0;i<8;i++) {
        unsigned light=(unsigned[]){220,243,251,245,228,215,224,218}[i];
        vertex(doll_pt(m,w*dx[i],y,z+d*dz[i]),shade(col,light));
    }
}
static void doll_edge(int lo,int hi) {
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        face(lo+i,lo+j,hi+j);face(lo+i,hi+j,hi+i);
    }
}
static void doll_foot(DollSpace m,float cx,float y,float z,float w,float h,float d) {
    if(count>BATCH-10)submit();
    int start=count;
    for(int i=0;i<8;i++)
        vertex(doll_pt(m,cx+w*dx[i],y,z+d*dz[i]),dz[i]<0?0x389988:0x66c9a1);
    vertex(doll_pt(m,cx,y+h,z),0xa0e5b8);
    vertex(doll_pt(m,cx,y-h,z),0x297e77);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        face(start+i,start+j,start+8);
        face(start+j,start+i,start+9);
    }
}
static void doll_model(Pt at,float yaw,float h,float bounce) {
    float w=h*(1+bounce*.34f)/16;
    DollSpace m={at,cosf(yaw)*w,sinf(yaw)*w,h*(1-bounce*.54f)/16};
    // Round body, collar and broad cheeks. Join the rings by index
    // instead of resubmitting the eight edges once for every quadrant.
    if(count>BATCH-32)submit();
    int k=count;
    doll_band(m, .50f,2.50f,2.80f,.13f,0x256f6b);
    doll_band(m,3.85f,4.68f,4.36f,.16f,0x54b996);
    doll_band(m,6.20f,4.19f,3.50f,.12f,0x8cdbab);
    doll_band(m,8.35f,2.74f,2.50f,0,0x327f77);
    for(int i=0;i<3;i++)doll_edge(k+8*i,k+8*i+8);
    if(count>BATCH-32)submit();
    k=count;
    doll_band(m,7.61f,3.80f,3.2f,.29f,0x267d70);
    doll_band(m,9.52f,5.32f,4.4f,.42f,0x4db096);
    doll_band(m,12.33f,4.53f,3.64f,0,0x88dcb3);
    doll_band(m,13.82f,2.65f,2.17f,0,0xa6e7bd);
    for(int i=0;i<3;i++)doll_edge(k+8*i,k+8*i+8);
    for(int i=1;i<7;i++)face(k+24,k+24+i,k+25+i);
    // Cream chest and snout. Each panel follows the faceted base.
    for(int side=-1;side<=1;side+=2) {
        float f=side;
        Pt belly=doll_pt(m,f*3.31f,3.85f,3.33f),mid=doll_pt(m,0,3.85f,4.72f);
        gradient(doll_pt(m,0,6.26f,3.82f),doll_pt(m,2.95f*f,6.26f,2.8f),
                 belly,mid,0xfff3bf,0xffdb9d);
        gradient(belly,mid,doll_pt(m,0,.58f,3.18f),doll_pt(m,f*1.72f,.58f,2.37f),0xffdb9d,0xcb9058);
        Pt chin=doll_pt(m,0,8.01f,4.07f),nose=doll_pt(m,0,9.87f,5.26f);
        gradient(nose,doll_pt(m,f*3.28f,9.66f,4),doll_pt(m,f*2.4f,8.27f,3.39f),chin,0xffedbc,0xf0bc85);
        tri(doll_pt(m,0,8.84f,4.78f),doll_pt(m,1.31f*f,9.16f,4.64f),
            doll_pt(m,0,8.61f,4.7f),0x78554c);
        quad(doll_pt(m,1.64f*f,11.8f,3.53f),doll_pt(m,2.68f*f,12.03f,3.02f),
             doll_pt(m,2.61f*f,10.16f,3.83f),doll_pt(m,1.65f*f,10.13f,4.29f),0x14343c);
        Pt tip=doll_pt(m,6.91f*f,14.83f,-.4f),root=doll_pt(m,3.95f*f,10.16f,.09f);
        Pt front=doll_pt(m,2.05f*f,12.76f,2),back=doll_pt(m,2.12f*f,12.76f,-2.23f);
        tri(tip,front,back,0x90deb1);tri(tip,root,back,0x3a9785);
        tri(tip,front,root,0x68c8a4);
        tri(doll_pt(m,6.16f*f,14.18f,.26f),doll_pt(m,3.58f*f,12.73f,1.51f),
            doll_pt(m,4.57f*f,11.9f,.8f),0xffdfa0);
        doll_foot(m,4.57f*f,5.58f,.83f,2.16f,2.02f,1.93f);
        doll_foot(m,3.07f*f,1.5f,2.39f,2.15f,1.49f,2.36f);
    }
    // The source back sprite has a raised central seam down the spine.
    for(int i=0;i<3;i++) {
        float y=i==0?13.f:i==1?10.48f:4.7f;
        float z=i==0?-1.86f:-3.18f;
        Pt a=doll_pt(m,-1.32f,y,z),b=doll_pt(m,1.32f,y,z);
        Pt c=doll_pt(m,0,y+2.65f,z-1.53f),e=doll_pt(m,0,y-1.12f,z-1.42f);
        tri(a,c,b,0xffedac);tri(b,c,e,0xf3bf70);tri(a,c,e,0xffda85);
    }
    doll_foot(m,0,2.56f,-4.4f,1.79f,1.92f,2.7f);
}
#pragma GCC pop_options
