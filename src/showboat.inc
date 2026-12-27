// The Showboat remains moored at Kinnow's south quay. Heights are in
// field units. The gangway and the public deck share the map's y=1 floor.
// The bow is west. The stern paddle turns around a north-south axle.
#pragma GCC push_options
#pragma GCC optimize ("Os")
enum {
    SB_IVORY=0xfff7df, SB_SHADE=0xa8bfd0, SB_IRON=0x23334e, SB_CRIMSON=0xb1263b,
    SB_WINE=0x681e38, SB_BRASS=0xffbc50, SB_OAK=0xb96741, SB_GLASS=0x3a92b4
};

// A thin fitting is a ribbon in the camera plane. Large posts, decks,
// housings and the wheel use solid faces so they read from below too.
static void boat_wire(Pt a,Pt b,float w,Color c) {
    float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    float u=y*cs*ct-z*st,v=(z*sn-x*cs)*ct,t=x*st-y*sn*ct;
    float m=u*u+v*v+t*t;
    if(m<.0001f)return;
    float k=w/sqrtf(m);u*=k;v*=k;t*=k;
    gradient(P(a.x+u,a.y+v,a.z+t),P(b.x+u,b.y+v,b.z+t),
             P(b.x-u,b.y-v,b.z-t),P(a.x-u,a.y-v,a.z-t),c,shade(c,181));
}
static void boat_face(float x,float z,float u,float v,float top,float base,Color sun,Color low) {
    gradient(P(x,top,z),P(u,top,v),P(u,base,v),P(x,base,z),sun,low);
}
static void boat_rail(float x,float z,float u,float v,float y,int n,bool black) {
    Color tone=black?SB_IRON:SB_CRIMSON,shadow=black?0x171f3c:SB_WINE;
    float a=(x+u)*.5f,b=(z+v)*.5f;
    if(!in_view(a,y+.5f,b,.7f+.5f*(fabsf(x-u)+fabsf(z-v))))return;
    float distance=(a-eye_x)*(a-eye_x)+(b-eye_z)*(b-eye_z);
    boat_wire(P(x,y+.91f,z),P(u,y+.91f,v),.065f,tone);
    if(distance>42*42)return;
    if(distance<21*21)boat_wire(P(x,y+.45f,z),P(u,y+.45f,v),.034f,shadow);
    if(distance>26*26)n=(n+1)/2;
    for(int i=0;i<n;i++) {
        float f=(float)i/n,p=x+(u-x)*f,q=z+(v-z)*f;
        boat_wire(P(p,y,q),P(p,y+.91f,q),!i?.065f:.037f,shadow);
        if(!i && distance<15*15)
            boat_wire(P(p,y+.92f,q),P(p,y+1.035f,q),.085f,SB_BRASS);
    }
}
static void boat_line(float x,float z,float u,float v) {
    Pt a=P(x,.91f,z);
    for(int i=1;i<=5;i++) {
        float t=i*.2f;
        Pt b=P(x+t*(u-x),.91f+.19f*t-1.68f*t*(1-t),z+t*(v-z));
        boat_wire(a,b,.041f,0xa67b55);
        a=b;
    }
}

// Fenders and mooring eyes are bolted to the outside of the wall, so
// neither the waterfront footpath nor the mouth of the gangway is blocked.
static void boat_fender(float p,float q,float u,float v,float range) {
    int step=range<16*16?1:2;
    if(step==1) {
        boat_wire(P(p-.19f*u,.87f,q-.19f*v),P(p,.63f,q),.029f,SB_OAK);
        boat_wire(P(p+.19f*u,.87f,q+.19f*v),P(p,.63f,q),.029f,SB_OAK);
    }
    for(int k=0;k<8;k+=step) {
        int j=(k+step)&7;
        gradient(P(p+.374f*dx[k]*u,.43f+.374f*dz[k],q+.374f*dx[k]*v),
                 P(p+.374f*dx[j]*u,.43f+.374f*dz[j],q+.374f*dx[j]*v),
                 P(p+.207f*dx[j]*u,.43f+.207f*dz[j],q+.207f*dx[j]*v),
                 P(p+.207f*dx[k]*u,.43f+.207f*dz[k],q+.207f*dx[k]*v),
                 k<4?0x465367:0x222a3a,0x131d2e);
    }
}
static void boat_quay(bool east) {
    int bays=east?3:10;
    float dx=east?0:1,dz=east?1:0;
    if((east?eye_x-190:eye_z-86)<-.08f && eye_y<5)return;
    for(int i=0;i<bays;i++) {
        float x=east?190:150+4*i,z=east?74+4*i:86;
        if(!in_view(x+2*dx,.45f,z+2*dz,2.6f))continue;
        float a=x+4*dx,b=z+4*dz;
        boat_face(x,z,a,b,1,-.19f,0x9eafba,0x576779);
        float u=x+.08f*dz,v=z+.08f*dx;
        boat_face(u,v,a+.08f*dz,b+.08f*dx,.993f,.81f,0xfff6de,0xc3bab5);
        if(!east && x==174)continue;
        float p=x+2*dx+.13f*dz,q=z+2*dz+.13f*dx;
        float range=(p-eye_x)*(p-eye_x)+(q-eye_z)*(q-eye_z);
        if(range>24*24 || (east?eye_x-190:eye_z-86)<-.03f)continue;
        boat_face(x+.01f*dz,z+.01f*dx,x+.12f*dx+.01f*dz,z+.12f*dz+.01f*dx,
                  .82f,-.16f,0x636575,0x3a455c);
        boat_fender(p,q,dx,dz,range);
    }
}
static void boat_gangway(void) {
    if(!in_view(176,1,88,3.8f))return;
    for(int k=0;k<2;k++) {
        float x=174+4*k;
        boat_face(x,86,x,90,1,.51f,0xe9a869,0x784452);
        boat_face(x+k*.04f-.02f,86,x+k*.04f-.02f,90,.87f,.79f,SB_BRASS,SB_OAK);
        boat_rail(x,86,x,90,1,4,false);
        if(fabsf(eye_x-176)+fabsf(eye_z-88)<20)for(int i=0;i<3;i++) {
            float z=86+2*i;
            boat_wire(P(x,.78f,z),P(x,1.94f,z),.089f,SB_IRON);
            boat_wire(P(x,1.91f,z),P(x,2.04f,z),.127f,SB_BRASS);
        }
    }
    if(fabsf(eye_x-176)+fabsf(eye_z-88)<24) {
        for(int i=0;i<=8;i++)floor_rect(174,1.016f,86+.5f*i,4,.033f,0x6e4038);
        for(int i=0;i<2;i++)floor_rect(174.12f+i*3.67f,1.023f,86,.09f,4,0xffce7e);
    }
}

// Circular windows on the low hull. The brass collar is concentric
// with the blue glass at the signed outward normal of each plate.
static void boat_port(float x,float z,float u,float v) {
    Pt ring[8];
    for(int i=0;i<8;i++)ring[i]=P(x+.286f*dx[i]*u,.555f+.265f*dz[i],z+.286f*dx[i]*v);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Pt a=P(x+.171f*dx[i]*u,.555f+.166f*dz[i],z+.171f*dx[i]*v);
        Pt b=P(x+.171f*dx[j]*u,.555f+.166f*dz[j],z+.171f*dx[j]*v);
        gradient(ring[i],ring[j],b,a,i<4?SB_IRON:0x657184,i<4?SB_BRASS:0xffead1);
        tri(a,b,P(x,.555f,z),i<4?0x28527c:0x4c99ad);
    }
}
// The flight renderer shares the hull outline and the two gallery rims.
static const float boat_waterline[][2]={
    {158,96},{158.86f,93.43f},{161.04f,91.18f},{164,90},
    {174,90},{178,90},{184,90},{186.91f,90.52f},{187.72f,92},
    {187.72f,100},{186.91f,101.48f},{184,102},{164,102},
    {161.04f,100.82f},{158.86f,98.57f},{158,96}
};
static void boat_hull(void) {
    // Walk from the stem around the north rail and back along the south.
    // The inner face of the boarding platform remains the actual field.
    for(int i=0;i<15;i++) {
        float x=boat_waterline[i][0],z=boat_waterline[i][1];
        float u=boat_waterline[i+1][0],v=boat_waterline[i+1][1];
        float a=(x+u)*.5f,b=(z+v)*.5f;
        float du=u-x,dv=v-z,length=hypotf(du,dv);
        if(!in_view(a,.85f,b,1.55f+.5f*length))continue;
        if(i<3 || i>=12)tri(P(164,.992f,96),P(x,.992f,z),P(u,.992f,v),0xd99966);
        if(i>=6 && i<11)tri(P(184,.992f,96),P(x,.992f,z),P(u,.992f,v),0xe9ad76);
        if(i!=4)boat_rail(x,z,u,v,1,(int)ceilf(length*.78f),false);
        if(dv*(eye_x-a)-du*(eye_z-b)<-.8f)continue;
        float nx=dv/length,nz=-du/length;
        float light=227+18*nz-11*nx;
        Color high=shade(SB_IVORY,(unsigned)light);
        boat_face(x,z,u,v,.995f,-.15f,high,shade(0xb7d4e7,(unsigned)light));
        float l=x+.034f*nx,r=u+.034f*nx,p=z+.034f*nz,q=v+.034f*nz;
        boat_face(l,p,r,q,.22f,-.1f,0x314276,0x1d2f66);
        boat_face(l,p,r,q,.996f,.85f,0xffdb84,0x956352);
        if((a-eye_x)*(a-eye_x)+(b-eye_z)*(b-eye_z)>25*25)continue;
        int n=length>3?(int)(length*.34f):1;
        for(int j=0;j<n;j++) {
            float t=(j+.5f)/n,px=l+t*du,pz=p+t*dv;
            if(!in_view(px,.55f,pz,.4f))continue;
            if((px-eye_x)*(px-eye_x)+(pz-eye_z)*(pz-eye_z)<14*14)
                boat_port(px,pz,du/length,dv/length);
            else boat_wire(P(px,.38f,pz),P(px,.71f,pz),.184f,SB_IRON);
            float w=.19f+.077f*wave_sin(clock_s*2.4f+j+i);
            quad(P(px-.49f,.039f,pz),P(px+w*nx,.039f,pz+w*nz),
                 P(px+.49f,.039f,pz),P(px+.12f*nx,.039f,pz+.12f*nz),0xb2f2ea);
        }
    }
    floor_rect(164,.992f,94,20,8,0xd99966);
    for(int k=0;k<2;k++) {
        float x=k?184:164;
        boat_rail(x,90,x,94,1,3,false);
    }
    if(in_view(174,1,92,11) && fabsf(eye_z-92)<23.f) {
        for(int j=0;j<8;j++)floor_rect(164,1.016f,90+.5f*j,20,.027f,0x865338);
        floor_rect(164,1.024f,90,10,.13f,0xffde96);
        floor_rect(178,1.024f,90,6,.13f,0xffde96);
    }
}

// A stationary stern wheel. The red blades run the full width between
// two open spider frames, with enough clearance for the water beneath.
static void boat_paddle(void) {
    if(!in_view(189.25f,.81f,96,5.93f))return;
    const float x=189.12f,y=.81f;
    float range=(eye_x-x)*(eye_x-x)+(eye_z-96)*(eye_z-96);
    bool near=range<31*31;
    Pt rim[13],inner[13];
    for(int i=0;i<=12;i++) {
        float a=i*.52359878f,c=cosf(a),s=sinf(a);
        rim[i]=P(x+2.46f*c,y+2.46f*s,91.84f);
        inner[i]=P(x+1.92f*c,y+1.92f*s,91.84f);
    }
    for(int i=0;i<12;i++) {
        Pt a=rim[i],b=inner[i],c=rim[i+1];
        if(a.y<-.32f && c.y<-.32f)continue;
        float l=a.x+.29f*(c.x-a.x),h=a.y+.29f*(c.y-a.y);
        gradient(a,P(a.x,a.y,100.16f),P(b.x,b.y,100.16f),b,0xeb3540,0x74192d);
        gradient(a,P(a.x,a.y,100.16f),P(l,h,100.16f),P(l,h,91.84f),
                 i<6?0xf14945:SB_CRIMSON,0x9c1432);
        if(near) {
            float u=x+.59f*(a.x-x),v=y+.59f*(a.y-y);
            float p=x+.59f*(c.x-x),q=y+.59f*(c.y-y);
            gradient(P(u,v,92.13f),P(u,v,99.87f),P(p,q,99.87f),P(p,q,92.13f),0xb21f33,0x601731);
        }
    }
    for(int side=-1;side<=1;side+=2) {
        float z=96+side*4.19f;
        if((eye_z-96)*side < -4.1f)continue;
        for(int j=0;j<12;j++) {
            Pt a=rim[j],b=rim[j+1],c=inner[j+1],d=inner[j];
            a.z=b.z=c.z=d.z=z;
            if(a.y<-.18f && b.y<-.18f)continue;
            gradient(a,b,c,d,j<6?0xf13c47:SB_CRIMSON,SB_WINE);
            boat_wire(P(x,y,z),P(d.x,d.y,z),.107f,SB_CRIMSON);
            if(near) {
                float px=.5f*(a.x+d.x),py=.5f*(a.y+d.y);
                box(px-.054f,py-.054f,z+side*.055f-.05f,.108f,.108f,.1f,0xffbe73);
            }
        }
        float v=z+side*.13f;
        boat_wire(P(186.82f,.91f,v),P(x,y,v),.21f,SB_IRON);
        boat_wire(P(185.34f,4.11f,v),P(x,y,v),.105f,SB_SHADE);
        for(int i=0;i<8;i++) {
            int k=(i+1)&7;
            float p=v+side*.1f;
            tri(P(x,y,p),P(x+.435f*dx[i],y+.435f*dz[i],p),P(x+.435f*dx[k],y+.435f*dz[k],p),
                i<4?SB_BRASS:0xcb7339);
        }
        box(x-.155f,y-.155f,v+side*.146f-.107f,.31f,.31f,.214f,SB_WINE);
    }
}

static void boat_window(float x,float y,float z,float w,float h,int side,bool near) {
    float l=x-.5f*w,r=x+.5f*w;
    float v=z+.048f*side;
    boat_face(l,z,r,z,y+h,y,SB_IRON,0x596777);
    Color glass=light.lamps>110?0xffd36a:0x99dff2;
    Color base=light.lamps>110?0xb95430:0x33789c;
    boat_face(l+.088f,v,r-.088f,v,y+h-.094f,y+.087f,glass,base);
    if(!near)return;
    float q=v+.018f*side;
    if(light.lamps<111)
        gradient(P(r-.12f,y+h-.116f,q),P(x+.04f,y+h-.116f,q),P(l+.11f,y+.34f,q),
                 P(l+.11f,y+.117f,q),0xfaffee,0xa0d8ec);
    boat_face(l-.061f,q,r+.061f,q,y+.061f,y-.077f,SB_IVORY,0x758a9e);
    boat_face(l+.053f,q,r-.053f,q,y+h-.188f,y+h-.239f,SB_IRON,SB_SHADE);
}

// A small illuminated wooden sign. Consecutive lit cells in each row
// share one face so the letters stay sharp at normal walking distance.
static void boat_sign(void) {
    static const uint8_t sign[8][5]={
        {7,4,7,1,7},{5,5,7,5,5},{7,5,5,5,7},{17,17,21,21,10},
        {6,5,6,5,6},{7,5,5,5,7},{2,5,7,5,5},{7,2,2,2,2}
    };
    for(int i=0;i<8;i++) {
        float x=173.98f+.505f*i,top=3.98f-.013f*(i-3.5f)*(i-3.5f);
        boat_face(x,93.61f,x+.51f,93.61f,top,top-.78f,0xffde89,0xf8b25d);
        boat_face(x,93.57f,x+.51f,93.57f,top+.094f,top,SB_WINE,SB_CRIMSON);
        boat_face(x,93.57f,x+.51f,93.57f,top-.77f,top-.84f,SB_CRIMSON,SB_WINE);
        int cols=i==4?5:3; // Give W room for the two diagonal strokes.
        float step=.36f/cols;
        for(int j=0;j<5;j++) {
            float y=top-.122f-j*.109f;
            // Looking south from the quay, right on screen is west.
            for(int k=0;k<cols;k++)if(sign[7-i][j]&(1<<k)) {
                float l=x+.075f+step*k;
                while(k+1<cols && (sign[7-i][j]&(2<<k)))k++;
                boat_face(l,93.55f,x+.075f+step*(k+1),93.55f,y,y-.11f,0xa92329,0x811a33);
            }
        }
    }
}
static void boat_entry(bool near) {
    if(!in_view(176,2.59f,94,3.11f))return;
    // The passage, curtains and gilded trim are recessed behind the
    // public strip. The striped supports frame a four-unit boarding axis.
    boat_face(174.41f,94.19f,177.59f,94.19f,3.49f,1,0x211834,0x573550);
    for(int i=0;i<2;i++) {
        int s=i?1:-1;
        float x=176+s*1.73f,z=94.04f;
        float a=176+s*1.55f,b=176+s*.89f;
        gradient(P(a,3.31f,94.13f),P(b,3.31f,94.13f),P(a-s*.32f,1.87f,94.13f),
                 P(a,1.87f,94.13f),0xf54c53,SB_WINE);
        boat_face(a,94.13f,a-.39f*s,94.13f,1.88f,1,SB_WINE,SB_CRIMSON);
        boat_face(a,94.11f,a-.37f*s,94.11f,1.98f,1.83f,SB_BRASS,0xd68632);
        box(x-.141f,1,z-.066f,.282f,2.61f,.28f,SB_IVORY);
        if(near)for(int j=0;j<6;j++) {
            float h=1.18f+.373f*j;
            gradient(P(x-.137f,h,93.94f),P(x+.137f,h+.193f,93.94f),
                     P(x+.137f,h+.36f,93.94f),P(x-.137f,h+.17f,93.94f),0x269fa1,0x136475);
        }
        box(x-.197f,1,z-.106f,.395f,.216f,.369f,SB_BRASS);
        box(x-.197f,3.24f,z-.106f,.395f,.174f,.369f,SB_BRASS);
        if(near) {
            float u=176+s*2.17f;
            box(u-.128f,2.35f,93.96f,.256f,.47f,.26f,SB_IRON);
            box(u-.106f,2.43f,93.917f,.212f,.302f,.257f,light.lamps>100?0xfff3a0:0xffcc57);
        }
    }
    if(near)boat_sign();
    else {
        boat_face(174,93.61f,178,93.61f,3.93f,3.19f,SB_BRASS,0xe9882f);
        for(int i=0;i<8;i++)boat_face(174.1f+i*.49f,93.53f,174.42f+i*.49f,93.53f,
                                      3.78f,3.41f,SB_WINE,SB_CRIMSON);
    }
    if(near && fabsf(eye_z-94)<16) {
        floor_rect(174.65f,1.032f,92,2.7f,2.27f,SB_CRIMSON);
        for(int i=0;i<2;i++)floor_rect(174.74f+i*2.45f,1.048f,92,.073f,2.27f,SB_BRASS);
    }
}

static void boat_salon(int level) {
    float floor=level?4.32f:1,top=level?7.04f:4.07f;
    for(int side=-1;side<=1;side+=2) {
        float z=side<0?94.32f:100.56f;
        if((eye_z-z)*side<-.12f)continue;
        float dist=fabsf(eye_z-z);
        boat_face(163,z,185.44f,z,top,floor,0xb3cad6,SB_IVORY);
        if(dist>49)continue;
        boat_face(163,z+.02f*side,185.44f,z+.02f*side,floor+.31f,floor,0x9cb9c9,0x667c9b);
        for(int i=0;i<11;i++) {
            float x=164+2*i;
            if(!level && side<0 && i>=5 && i<=7)continue;
            if(!in_view(x,floor+1.38f,z,1.85f))continue;
            bool near=dist+fabsf(eye_x-x)<19;
            bool door=!level && (i==1 || i==9);
            boat_window(x,floor+(door?.06f:.71f),z+.043f*side,
                        door?1.21f:1.15f,door?2.31f:1.38f,side,near);
            if(door && near) {
                boat_face(x-.54f,z+.14f*side,x+.54f,z+.14f*side,floor+.98f,floor+.08f,
                          0x5c8197,0x2a4867);
                box(x+.28f,floor+1.01f,z+.16f*side-.075f,.154f,.154f,.15f,SB_BRASS);
            }
        }
        if(!level && side<0)boat_entry(dist+fabsf(eye_x-176)<20);
    }
    // Quarter-round forward saloon. Pale corner pieces surround blue
    // glass and carry the same rim as the broadside balconies.
    for(int i=0;i<2;i++) {
        float x=i?185.44f:163,u=i?186.85f:161.18f,side=i?1:-1;
        if((eye_x-x)*side<0 && fabsf(eye_z-97.45f)<3.1f)continue;
        boat_face(x,94.32f,u,95.54f,top,floor,SB_SHADE,0xe9eafb);
        boat_face(u,95.54f,u,99.34f,top,floor,0xb7cfdd,SB_IVORY);
        boat_face(u,99.34f,x,100.56f,top,floor,0xdbdfdf,SB_SHADE);
        if((eye_x-u)*side>0 && fabsf(eye_x-u)<37) {
            for(int j=0;j<2;j++) {
                float v=95.84f+1.72f*j;
                boat_face(u+.043f*side,v,u+.043f*side,v+1.42f,floor+2.17f,floor+.64f,SB_IRON,SB_IRON);
                boat_face(u+.084f*side,v+.093f,u+.084f*side,v+1.33f,floor+2.08f,floor+.73f,0xc4f0f7,0x316e95);
            }
        }
    }
}

static const float boat_rim[][2]={
    {159.22f,96.94f},{159.86f,95.18f},{161.36f,93.85f},{163.76f,93.15f},
    {174,93.15f},{178,93.15f},{185.4f,93.15f},{187.31f,93.61f},
    {187.64f,94.89f},{187.64f,99.89f},{186.55f,101.24f},{184.1f,101.66f},
    {174,101.66f},{163.22f,101.66f},{160.58f,100.41f},{159.4f,98.79f},{159.22f,96.94f}
};
static void boat_gallery(int level) {
    float y=level?7.29f:4.32f;
    for(int j=0;j<16;j++) {
        float x=boat_rim[j][0],z=boat_rim[j][1],u=boat_rim[j+1][0],v=boat_rim[j+1][1];
        float length=hypotf(u-x,v-z),a=.5f*(x+u),b=.5f*(z+v);
        // The cap and soffit share the fan. Keep both continuous even
        // if only the central roof is inside a steep camera's frustum.
        if(eye_y>y-.24f)tri(P(174,y,97.3f),P(x,y,z),P(u,y,v),level?0xffecd0:0xe9b783);
        else tri(P(174,y-.245f,97.3f),P(x,y-.245f,z),P(u,y-.245f,v),0x9aa9bb);
        if(!in_view(a,y,b,.5f*length+1.7f))continue;
        float range=(a-eye_x)*(a-eye_x)+(b-eye_z)*(b-eye_z);
        if((v-z)*(eye_x-a)-(u-x)*(eye_z-b)<0 && (!level || eye_y<y-.7f))continue;
        boat_face(x,z,u,v,y,y-.246f,SB_IVORY,0xc5c2bb);
        if(range<30*30)boat_face(x,z,u,v,y-.246f,y-.295f,0x976042,SB_WINE);
        boat_rail(x,z,u,v,y,(int)ceilf(length*1.17f),level);
        int n=(int)ceilf(length*.256f);
        for(int i=0;i<n;i++) {
            float f=(float)i/n,p=x+(u-x)*f,q=z+(v-z)*f;
            // Ground supports stand outside the walkable deck.
            if(!level && p>=164 && p<=184 && q<94)continue;
            if(range>29*29 || !in_view(p,y-1.63f,q,2.1f))continue;
            boat_wire(P(p,level?4.3f:1,q),P(p,y-.22f,q),.063f,0xfff1ce);
            if(range<24*24) {
                float dx=.45f*(u-x)/length,dz=.45f*(v-z)/length;
                boat_wire(P(p,y-.81f,q),P(p+dx,y-.24f,q+dz),.052f,0x927057);
                boat_wire(P(p,y-.81f,q),P(p-dx,y-.24f,q-dz),.052f,0x927057);
            }
        }
    }
}

static void boat_stack(float x,float z) {
    if(!in_view(x,9.87f,z,3.17f))return;
    if((eye_x-x)*(eye_x-x)+(eye_z-z)*(eye_z-z)>31*31) {
        boat_wire(P(x,7.23f,z),P(x,11.65f,z),.37f,SB_IRON);
        boat_wire(P(x,11.54f,z),P(x,12.33f,z),.53f,SB_WINE);
        return;
    }
    static const float height[]={7.27f,7.69f,11.53f,11.65f,12.26f,12.37f};
    static const float radius[]={.58f,.404f,.328f,.492f,.59f,.62f};
    static const Color tone[]={0x47536a,0x24354c,SB_BRASS,SB_CRIMSON,SB_WINE};
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        float u=dx[i]+dx[j],v=dz[i]+dz[j];
        if(u*(eye_x-x)+v*(eye_z-z)<-.48f)continue;
        unsigned sun=193+(int)(v*20-u*17);
        for(int k=0;k<5;k++) {
            float a=radius[k+1],b=radius[k],h=height[k+1],l=height[k];
            gradient(P(x+a*dx[i],h,z+a*dz[i]),P(x+a*dx[j],h,z+a*dz[j]),
                     P(x+b*dx[j],l,z+b*dz[j]),P(x+b*dx[i],l,z+b*dz[i]),
                     shade(tone[k],sun),shade(tone[k],sun-26));
        }
    }
    if(eye_y>12.3f)disc(x,12.36f,z,.61f,.61f,0x141827);
}

static void boat_flag(float x,float z,float y) {
    if(!in_view(x+.8f,y-1.13f,z,2.7f))return;
    boat_wire(P(x,7.28f,z),P(x,y+.24f,z),.045f,SB_IRON);
    box(x-.08f,y+.19f,z-.08f,.16f,.16f,.16f,SB_BRASS);
    Pt a=P(x,y,z);
    for(int k=1;k<=6;k++) {
        float t=k/6.f,phase=clock_s*3.1f+x-k*1.3f;
        Pt b=P(x+1.86f*t,y+t*(.103f*wave_sin(phase)-.073f),z+t*(.23f*wave_sin(phase+1.4f)-.47f));
        float h=k==6?.53f:1.07f;
        gradient(a,b,P(b.x,b.y-h,b.z),P(a.x,a.y-1.07f,a.z),k&1?0xffdf4f:0xfff1ab,0xffad3c);
        if(k>1 && k<5) {
            float d=eye_z>z?.024f:-.024f;
            float l=k==2?.04f:.295f,r=k==4?.04f:.295f;
            quad(P(a.x,a.y-.52f+l,a.z+d),P(b.x,b.y-.52f+r,b.z+d),
                 P(b.x,b.y-.52f-r,b.z+d),P(a.x,a.y-.52f-l,a.z+d),SB_CRIMSON);
            if(k==3)quad(P(a.x,a.y-.395f,a.z+2*d),P(b.x,b.y-.395f,b.z+2*d),
                         P(b.x,b.y-.645f,b.z+2*d),P(a.x,a.y-.645f,a.z+2*d),SB_IVORY);
        }
        a=b;
    }
}
// The service steps are on the seaward side, behind the upper gallery.
// The two flights meet at the intermediate landing and leave the
// public boarding strip on the opposite side entirely clear.
static void boat_steps(void) {
    if(eye_z<100.57f || !in_view(168,4.2f,101.45f,4.74f))return;
    for(int k=0;k<2;k++) {
        float a=k?170.4f:165.4f,s=k?-1:1,h=k?4.32f:1,l=k?7.29f:4.32f;
        float b=a+5*s;
        gradient(P(a,h,101.88f),P(b,l,101.88f),P(b,l-.27f,101.88f),
                 P(a,h-.27f,101.88f),SB_IVORY,SB_IRON);
        gradient(P(a,h,100.81f),P(b,l,100.81f),P(b,l,101.87f),
                 P(a,h,101.87f),0x6d8498,0x45546c);
        boat_wire(P(a,h+.91f,101.91f),P(b,l+.91f,101.91f),.055f,k?SB_IRON:SB_CRIMSON);
        for(int j=0;j<=10;j++) {
            float t=j*.1f,y=h+(l-h)*t,x=a+(b-a)*t;
            if(!(j&1))boat_wire(P(x,y,101.91f),P(x,y+.91f,101.91f),.039f,SB_IRON);
            if(j<10 && fabsf(eye_x-x)+eye_z-101<32)
                floor_rect(x-.24f+.24f*s,y+.21f,100.83f,.49f,1.035f,0xe7c191);
        }
    }
}

// Low arched canopy over the stern, carried on six open posts.
static void boat_awning(void) {
    if(!in_view(181.3f,8.2f,97.4f,5.14f))return;
    static const float arch[]={8.77f,9.14f,9.28f,9.14f,8.77f};
    for(int i=0;i<4;i++) {
        float x=177.1f+i*2.03f,u=x+2.03f,y=arch[i],v=arch[i+1];
        gradient(P(x,y,95.18f),P(u,v,95.18f),P(u,v,99.66f),P(x,y,99.66f),
                 eye_y<y?0x758da6:SB_IVORY,eye_y<y?0xa3bace:0xd0dbd8);
        for(int j=0;j<2;j++) {
            float z=j?99.66f:95.18f;
            gradient(P(x,y,z),P(u,v,z),P(u,v-.15f,z),P(x,y-.15f,z),SB_IVORY,SB_WINE);
            if(!(i&1))boat_wire(P(x,7.27f,z),P(x,y,z),.058f,SB_SHADE);
            if(i==3)boat_wire(P(u,7.27f,z),P(u,v,z),.058f,SB_SHADE);
        }
    }
    if(eye_y>7.3f && fabsf(eye_x-181)+fabsf(eye_z-97)<29) {
        for(int i=0;i<2;i++)box(178.75f,7.29f,95.64f+2.97f*i,4.87f,.47f,.56f,SB_OAK);
        box(171.42f,7.28f,96.16f,2.58f,.29f,2.36f,SB_SHADE);
        floor_rect(171.6f,7.58f,96.34f,2.22f,2,SB_GLASS);
        for(int i=0;i<2;i++)floor_rect(172.3f+.83f*i,7.59f,96.33f,.1f,2.03f,SB_IVORY);
    }
}
static void boat_pilot(void) {
    boat_steps();
    boat_awning();
    if(in_view(167.8f,8.78f,97.4f,4.7f)) {
        box(165.58f,7.27f,95.39f,4.61f,2.46f,4.02f,SB_IVORY);
        box(165.35f,9.69f,95.21f,5.04f,.19f,4.39f,SB_WINE);
        box(165.44f,9.87f,95.3f,4.86f,.167f,4.21f,0xd74642);
        for(int i=0;i<2;i++) {
            float z=i?99.45f:95.35f,x=i?170.23f:165.54f,s=i?1:-1;
            if((eye_z-z)*s>0)for(int k=0;k<4;k++)
                boat_window(166.23f+1.09f*k,8.43f,z,.974f,1.19f,s,fabsf(eye_z-z)<25);
            if((eye_x-x)*s>0)for(int k=0;k<3;k++) {
                float u=95.58f+k*1.25f;
                boat_face(x,u,x,u+1.13f,9.58f,8.41f,SB_IRON,SB_IRON);
                boat_face(x+s*.043f,u+.066f,x+s*.043f,u+1.07f,9.511f,8.49f,0xaadfed,0x317695);
            }
        }
        boat_wire(P(168.6f,9.97f,97.2f),P(168.6f,11.53f,97.2f),.041f,SB_IRON);
        gem(168.6f,11.34f,97.2f,.21f,.31f,.21f,SB_BRASS);
    }
    boat_stack(163.97f,93.96f);
    boat_stack(163.97f,100.75f);
    if(in_view(163.97f,11.55f,97.36f,4.03f)) {
        // The little open truss between the twin funnels is especially
        // visible above the pilot house when approaching from the bow.
        for(int j=0;j<2;j++) {
            float y=10.44f+j*.84f;
            boat_wire(P(163.97f,y,93.96f),P(163.97f,y,100.75f),.044f,SB_IRON);
        }
        if(fabsf(eye_x-164)+fabsf(eye_z-97)<43)for(int i=0;i<10;i++) {
            float z=94.46f+i*.645f;
            boat_wire(P(163.97f,10.44f,z),P(163.97f,11.28f,z),.025f,SB_IRON);
        }
    }
    boat_flag(180.23f,94.4f,10.34f);
    boat_flag(184.22f,100.36f,10.71f);
}

static bool boat_in_lens(void) {
    // In a tight orbit the eye can cross the saloon. Open that side
    // for the shot, leaving the deck, handrails and gangway in place.
    float x=game->x,z=game->z;
    float dz=eye_z-z;
    if(z<84 || z>104 || x<150 || x>196 || fabsf(dz)<.03f)return false;
    if((z<=94 && dz<0) || (z>=102 && dz>0))return false;
    float t=((dz>0?93.14f:101.66f)-z)/dz;
    if(t>1)return false;
    if(t<0)t=0;
    float p=x+t*(eye_x-x),q=z+t*dz;
    return p>159 && p<188 && q>=93.12f && q<=101.68f && 2.32f+t*(eye_y-2.32f)<8.13f;
}

static void showboat_draw(void) {
    if(field_district!=DIST_KINNOW || !in_view(171,4.8f,88,26.4f))return;
    float previous=y_base;y_base=0;
    boat_quay(false);boat_quay(true);
    boat_gangway();
    if(in_view(175,5.6f,96,19.5f)) {
        boat_hull();
        boat_paddle();
        boat_line(154.81f,86.14f,160.87f,91.47f);
        boat_line(188.57f,86.13f,185.56f,90.42f);
        if(!boat_in_lens()) {
            for(int i=0;i<2;i++) {
                boat_salon(i);
                boat_gallery(i);
            }
            boat_pilot();
        }
    }
    y_base=previous;
}
#pragma GCC pop_options
