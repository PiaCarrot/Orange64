// Ivy Research, South Bayview. The supplied ground-level and overhead
// references use the same blue bays seen from very different angles.
// Center X on the original door, Z=0 on the threshold. Back is negative Z.
#define BAY_WHITE UVS(20,0,4,32)
#define BAY_SMALL UVS(0,0,20,32)
#define EAST_FRONT (-2.82f)
#define BAY_SASH UVS(24,0,32,32)

static void ivy_quad(int mat,UV uv,V a,V b,V c,V d,Ink tl,Ink tr,Ink br,Ink bl) {
    quad(mat,uv,a,b,c,d,tl,bl);
    Corner *p=parts[total-1].vertex;
    p[0].shade=tr;p[1].shade=br;
}
static void ledge(float a,float b,float z,float back,float y,Ink top) {
    color(P(a,y,back),P(b,y,back),P(b,y,z),P(a,y,z),top,top);
}
static void strip(float a,float b,float z,float back,float y,float h,Ink hi,Ink lo) {
    band(a,y,b,h,z,hi,lo);
    band(a,y,b,h,back,mix_rgb(hi,0x656995,100),mix_rgb(lo,0x474875,112));
    for(int i=0;i<2;i++) {
        float x=i?b:a;
        color(P(x,h,z),P(x,h,back),P(x,y,back),P(x,y,z),
              mix_rgb(hi,0x636697,i?48:111),mix_rgb(lo,0x474875,i?57:145));
    }
}
// Trim ends at the inset on all four sides. One surface per pixel even
// on the high camera, where a full slab behind it can fight the roof.
static void border_top(float a,float b,float z,float back,float y,float dx,float dz,Ink c) {
    ledge(a,b,z,z-dz,y,c);
    ledge(a,b,back+dz,back,y,c);
    ledge(a,a+dx,z-dz,back+dz,y,c);
    ledge(b-dx,b,z-dz,back+dz,y,c);
}
static void terrace(float a,float b,float z,float back,float y) {
    strip(a-.08f,b+.08f,z+.08f,back-.08f,y-.164f,y,0xfbf8ec,0x8388ac);
    border_top(a-.08f,b+.08f,z+.08f,back-.08f,y,.165f,.165f,0xb5b7c3);
    ledge(a+.085f,b-.085f,z-.085f,back+.085f,y,0xf6f1df);
}

// Three windows in a shallow bowed bay at the west end of the station.
static void west_wing(void) {
    static const float x[6]={-6.45f,-6.18f,-5.05f,-3.92f,-2.79f,-2.31f};
    static const float z[6]={-1.58f,-1.53f,-1.18f,-1.18f,-1.53f,-1.58f};
    const float back=-5.91f,top=2.98f;
    for(int i=0;i<5;i++) {
        float a=x[i],b=x[i+1],l=z[i],r=z[i+1];
        bool ends=i==0 || i==4;
        float hl=ends && !i?2.14f:2.35f-(a+4.49f)*(a+4.49f)*.088f;
        float hr=ends && i?2.14f:2.35f-(b+4.49f)*(b+4.49f)*.088f;
        // A recessed navy arch, pale footing and upper fascia.
        quad(IVY_WHITE,ends?BAY_WHITE:BAY_SASH,P(a,hl,l),P(b,hr,r),P(b,.34f,r),P(a,.34f,l),
             i==1?0xc7c6e2:0xd9dbee,0xfff4e6);
        color(P(a,hl+.119f,l),P(b,hr+.119f,r),P(b,hr,r),P(a,hl,l),0x686e92,0x363f67);
        color(P(a,top,l),P(b,top,r),P(b,hr+.119f,r),P(a,hl+.119f,l),0xa9aacc,0xf5f2ee);
        color(P(a,.34f,l),P(b,.34f,r),P(b,-.16f,r),P(a,-.16f,l),0xc5c3d3,0x8d8396);
        color(P(a,top,l),P(b,top,r),P(b,top,-1.58f),P(a,top,-1.58f),0xd9d8df,0xedeae6);
    }
    float a=x[0],b=x[5];
    for(int i=0;i<3;i++) {
        float u=a+(b-a)*i/3.f,r=a+(b-a)*(i+1)/3.f;
        face(IVY_WHITE,BAY_SASH,u,-.15f,r,top,back,0x929bc4,0xd1d3e4);
        float c=back+(-1.58f-back)*i/3.f,d=back+(-1.58f-back)*(i+1)/3.f;
        quad(IVY_WHITE,BAY_SASH,P(a,top,c),P(a,top,d),P(a,-.15f,d),P(a,-.15f,c),
             0x8b92ba,0xc8c9e0);
    }
    terrace(a,b,-1.58f,back,top+.17f);
}

// The four small windows are on the far wing, behind the patio.
static void east_wing(void) {
    float a=2.31f,b=4.47f,front=EAST_FRONT,back=-5.91f,h=3.51f;
    for(int row=0;row<2;row++) {
        float bottom=-.14f+(h+.14f)*row*.5f,top=bottom+(h+.14f)*.5f;
        for(int j=0;j<2;j++) {
            float l=a+(b-a)*.5f*j,r=l+(b-a)*.5f;
            ivy_quad(IVY_WHITE,BAY_SMALL,P(l,top,front),P(r,top,front),P(r,bottom,front),P(l,bottom,front),
                     j?0xfaf7ff:0xbdc2de,0xfffafe,0xf1f0f4,j?0xf1f0f4:0xb3bddc);
            face(IVY_WHITE,BAY_SMALL,l,bottom,r,top,back,0xabb2ce,0xa1aac6);
            float u=back+(front-back)*j*.5f,v=back+(front-back)*(j+1)*.5f;
            quad(IVY_WHITE,BAY_SMALL,P(b,top,u),P(b,top,v),P(b,bottom,v),P(b,bottom,u),
                 0xbcc2df,0xb4b9d7);
        }
    }
    terrace(a,b,front,back,h+.16f);
}

// A small sheltered entrance in the east wall of the round lobby. Positive
// X faces the channel. The long tile edges run from the lobby to the eave.
static void patio(float z) {
    const float x=2.31f, rear=EAST_FRONT, a=-2.32f,b=-1.088f;
    const float head=2.19f,step=.112f,inside=x-.18f;
    #define WALL(u,v,l,h,c,d) color(P(x,h,u),P(x,h,v),P(x,l,v),P(x,l,u),c,d)
    WALL(z,rear,head,3.30f,0xafb5ce,0x939bb9);
    WALL(z,b,-.20f,head,0x9ea6c9,0xe4e1e2);
    WALL(a,rear,-.20f,head,0x858eae,0xbec2d7);
    WALL(b,a,-.20f,step,0x8289a3,0x565678);
    #undef WALL
    for(int i=0;i<2;i++) {
        float d=i?a:b;
        color(P(x,head,d),P(inside,head,d),P(inside,step,d),P(x,step,d),0x555e83,i?0x939abb:0xc0c3de);
    }
    color(P(x,head,a),P(x,head,b),P(inside,head,b),P(inside,head,a),0x494d6e,0x333952);
    color(P(inside,step,a),P(inside,step,b),P(x,step,b),P(x,step,a),0xc1c5d5,0xf0ece0);
    quad(IVY_BLUE,UVS(0,0,12,32),P(inside,head,b),P(inside,head,a),
         P(inside,step,a),P(inside,step,b),0xa9b4d5,0xe6eaf9);

    // One continuous, side-sloping clay roof, with a thick white fascia
    // and a shadowed underside. The lip ties into the wing at the back.
    const float outer=3.48f,high=2.61f,low=2.29f,t=.115f,tip=z+.11f;
    quad(IVY_BRICK,UVS(0,0,36,16),P(x,high,tip),P(x,high,rear),P(outer,low,rear),P(outer,low,tip),
         0xe6abba,0xffdeaf);
    color(P(x,high-t,tip),P(x,high-t,rear),P(outer,low-t,rear),P(outer,low-t,tip),0x4f4964,0x86839c);
    color(P(x,high,tip),P(outer,low,tip),P(outer,low-t,tip),P(x,high-t,tip),0xfdf2df,0xa49db2);
    color(P(outer,low,tip),P(outer,low,rear),P(outer,low-t,rear),P(outer,low-t,tip),0xf6ebe3,0x9893a8);
}

// Broad round entrance below the nearly square tower. Use shared endpoints
// for the bow, the rail, and the roof glass, including the edge of the door.
static void bow(void) {
    static const float x[]={-2.31f,-1.89f,-1.58f,-1.19f,0,1.19f,1.58f,1.89f,2.31f};
    static const Ink tint[]={0x8492bc,0xbac4e7,0xd7dbf6,0xf5eff2,0xfff8eb,0xfff6f2,0xf3edf5,0xe9e6f8,0xb3b9d6};
    float z[9];
    for (int i=0;i<9;i++) z[i]=-.015f-.14f*x[i]*x[i];
    for (int i=0;i<8;i++) {
        float a=x[i],b=x[i+1],u=z[i],v=z[i+1];
        Ink c=tint[i],d=tint[i+1];
        if(i==3 || i==4) {
            float hl=i==3?2.50f:2.653f,hr=i==3?2.653f:2.50f;
            // Two curved sliding panes and a dark, shallow transom.
            quad(IVY_BLUE,UVS(i==3?0:12,0,12,32),P(a,hl,u),P(b,hr,v),P(b,.055f,v),P(a,.055f,u),
                0xe2e6fd,0xf8fcff);
            parts[total-1].vertex[0].v=(2.653f-hr)*(31.f/2.598f);
            parts[total-1].vertex[2].v=(2.653f-hl)*(31.f/2.598f);
            color(P(a,.055f,u),P(b,.055f,v),P(b,-.154f,v),P(a,-.154f,u),0xa4abc0,0x41466d);
            color(P(a,hl+.067f,u),P(b,hr+.067f,v),P(b,hr,v),P(a,hl,u),0x727795,0x303457);
            ivy_quad(SOLID,WHOLE,P(a,3.30f,u),P(b,3.30f,v),P(b,hr+.067f,v),P(a,hl+.067f,u),
                     0xb7bfdc,0xb7bfdc,d,c);
        } else {
            bool slit=i==1 || i==6;
            if (slit) {
                quad(IVY_BLUE,UVS(2,0,7,29),P(a,1.99f,u),P(b,1.99f,v),P(b,1.095f,v),P(a,1.095f,u),
                     0xabaccc,0xe7e6f8);
                ivy_quad(SOLID,WHOLE,P(a,1.095f,u),P(b,1.095f,v),P(b,.071f,v),P(a,.071f,u),
                         c,d,mix_rgb(d,0xbcb6c2,84),mix_rgb(c,0xa9a4c2,84));
            }
            float h=slit?1.99f:.071f;
            ivy_quad(SOLID,WHOLE,P(a,3.30f,u),P(b,3.30f,v),P(b,h,v),P(a,h,u),
                     mix_rgb(c,0x8489b6,113),mix_rgb(d,0x8489b6,113),d,c);
            color(P(a,.071f,u),P(b,.071f,v),P(b,-.22f,v),P(a,-.22f,u),0xb6abc2,0x79798c);
        }
        float edge=u+.073f,edge2=v+.073f;
        color(P(a,3.30f,u),P(b,3.30f,v),P(b,3.30f,edge2),P(a,3.30f,edge),0x60668c,0x787ea1);
        ivy_quad(SOLID,WHOLE,P(a,3.515f,edge),P(b,3.515f,edge2),P(b,3.30f,edge2),P(a,3.30f,edge),
                 c,d,0x8287ab,0x8287ab);
        int l=roundf(63*(a+2.31f)/4.62f),r=roundf(63*(b+2.31f)/4.62f);
        quad(IVY_RAIL,UVS(l,0,r-l+1,32),P(a,4.018f,edge),P(b,4.018f,edge2),
             P(b,3.515f,edge2),P(a,3.515f,edge),0xffffff,0xe1def4);
        // White rim and the sloping glass canopy seen from overhead.
        color(P(a,3.515f,edge),P(b,3.515f,edge2),P(b,3.515f,v-.102f),P(a,3.515f,u-.102f),
              0xfff7e9,0xe1e1ef);
        int g0=roundf(39*(a+2.31f)/4.62f),g1=roundf(39*(b+2.31f)/4.62f);
        quad(IVY_BLUE,UVS(g0+24,25,g1-g0+1,7),P(a,3.85f,-1.55f),P(b,3.85f,-1.55f),
             P(b,3.515f,v-.102f),P(a,3.515f,u-.102f),0xc4c4df,0xffffff);
    }
    for(int i=0;i<2;i++) {
        float a=i?2.31f:-2.31f;
        quad(IVY_RAIL,UVS(0,0,12,32),P(a,4.018f,z[0]+.073f),P(a,4.018f,-1.55f),
             P(a,3.515f,-1.55f),P(a,3.515f,z[0]+.073f),0xe5e8ff,0xa5a7c5);
        color(P(a,3.515f,z[0]+.073f),P(a,3.85f,-1.55f),P(a,3.30f,-1.55f),
              P(a,3.30f,z[0]+.073f),0xd0cee0,0x797da5);
        if(i) patio(z[0]);
        else color(P(a,3.30f,z[0]),P(a,3.30f,-5.91f),P(a,-.2f,-5.91f),P(a,-.2f,z[0]),
                   0x8790b1,0xe9e2e2);
    }
}


static void tower(void) {
    float f=-1.55f,b=-5.91f,t=6.201f;
    // Six spans give the second-floor window its shallow elliptical arch.
    for (int i=0;i<6;i++) {
        float a=(i-3)*.589f,r=(i-2)*.589f;
        float l=5.91f-a*a*.142f,h=5.91f-r*r*.142f;
        int u=24+(39*i+3)/6,v=24+(39*(i+1)+3)/6;
        quad(IVY_BLUE,UVS(u,0,v-u+1,25),P(a,l,f),P(r,h,f),P(r,3.85f,f),P(a,3.85f,f),
             0xd3dafc,0xfffaff);
        // Crop one flat pane to the arch. Giving every span the full
        // texture would bend the straight transom and its reflections.
        parts[total-1].vertex[0].v=(5.91f-h)*(24.f/2.06f);
        parts[total-1].vertex[2].v=(5.91f-l)*(24.f/2.06f);
        color(P(a,l+.068f,f),P(r,h+.068f,f),P(r,h,f),P(a,l,f),0x7d83a1,0x414468);
        color(P(a,t,f),P(r,t,f),P(r,h+.068f,f),P(a,l+.068f,f),0xb4b9dd,0xede9ee);
    }
    for (int i=0;i<2;i++) {
        float a=i?1.767f:-2.31f,r=i?2.31f:-1.767f;
        float x=i?2.31f:-2.31f;
        band(a,3.85f,r,t,f,i?0xb2b6d1:0xaeb3da,i?0xfff8e8:0xd6daee);
        for(int j=0;j<3;j++) {
            float u=b+(f-b)*j/3,v=b+(f-b)*(j+1)/3;
            quad(IVY_WHITE,j==2?BAY_WHITE:BAY_SASH,P(x,t,u),P(x,t,v),P(x,3.30f,v),P(x,3.30f,u),
                 i?0xa9aec8:0x747fac,i?0xf6f2ed:0xbdc5e0);
        }
    }
    for(int y=0;y<2;y++) for(int i=0;i<3;i++)
        face(IVY_WHITE,BAY_SASH,-2.31f+1.54f*i,y?3.3f:-.16f,-2.31f+1.54f*(i+1),y?t:3.3f,b,
             0x7a80ab,0xd2d4e0);
    strip(-2.31f,2.31f,f,b,t,t+.063f,0x777398,0x454978);
    strip(-2.405f,2.405f,f+.095f,b-.095f,t+.063f,t+.29f,0xfffcec,0xadafc6);
    border_top(-2.405f,2.405f,f+.095f,b-.095f,t+.29f,.175f,.11f,0xf2ebe5);
    // Four planes inside the square white coping. The peak is shared by
    // all sides, while u stays aligned with the vertical clay ribs.
    V base[4]={P(-2.23f,t+.29f,f-.015f),P(2.23f,t+.29f,f-.015f),
               P(2.23f,t+.29f,b+.015f),P(-2.23f,t+.29f,b+.015f)};
    V apex=P(0,7.54f,(b+f)*.5f);
    for(int i=0;i<4;i++) {
        Ink c=(Ink[]){0xffeed9,0xd8b8bf,0xc48c9a,0xb4879e}[i];
        quad(IVY_BRICK,WHOLE,apex,apex,base[(i+1)&3],base[i],0xffc29a,c);
        parts[total-1].vertex[0].u=parts[total-1].vertex[2].u=31.5f;
    }
}
static void turret(void) {
    // The round tiled cap projects from behind the west edge of the tower.
    V apex=P(-2.65f,5.38f,-3.22f);
    for(int i=0;i<10;i++) {
        float a=i*.628318531f,b=(i+1)*.628318531f;
        float x=apex.x+sinf(a),z=apex.z+cosf(a),r=apex.x+sinf(b),t=apex.z+cosf(b);
        if(x>-2.31f && r>-2.31f) continue;
        Ink l=mix_rgb(0x78769e,0xfff6ed,roundf((cosf(a-.32f)+1)*98));
        Ink h=mix_rgb(0x78769e,0xfff6ed,roundf((cosf(b-.32f)+1)*98));
        ivy_quad(IVY_WHITE,i%2?BAY_SASH:BAY_WHITE,P(x,4.32f,z),P(r,4.32f,t),
                 P(r,3.21f,t),P(x,3.21f,z),l,h,h,l);
        color(P(x,4.41f,z),P(r,4.41f,t),P(r,4.32f,t),P(x,4.32f,z),0x82433c,0x442339);
        quad(IVY_BRICK,UVS(0,0,12,14),apex,apex,P(r,4.41f,t),P(x,4.41f,z),0xe68c76,l);
        parts[total-1].vertex[0].u=parts[total-1].vertex[2].u=5.5f;
    }
}

static void ivy_lab(void) {
    side=ALL;
    west_wing();
    east_wing();
    bow();
    tower();
    turret();
    for(int i=0;i<total;i++) for(int j=0;j<4;j++) parts[i].vertex[j].point.x+=6.5f;
}
#undef EAST_FRONT
#undef BAY_SMALL
#undef BAY_WHITE
#undef BAY_SASH
