// The field model only has folded wing covers (materials 2 and 3).
// For flight draw both sides of a feathered wing in root-bone space.
// Each primary tapers past the next covert, with a short red vane
// below. The shoulder drives the stroke, the wrist catches up later.
enum { CROW_VERTS=54 };

static bool open_wings(const Actor *a) {
    return a->species==BD_HONCHKROW && a->model->materials==4 && flight_rig(a);
}

static void wing_point(T3DVertPacked *v,int i,float x,float y,float z,uint32_t rgb) {
    int16_t *xyz=t3d_vertbuffer_get_pos(v,i);
    xyz[0]=(int16_t)(x*ONE);
    xyz[1]=(int16_t)(y*ONE);
    xyz[2]=(int16_t)(z*ONE);
    *t3d_vertbuffer_get_color(v,i)=(rgb<<8)|255;
}

static void open_fan(const T3DMat4FP *root,float seconds,bool shiny) {
    // In the reference a long recovery is followed by a much faster
    // power stroke. Angles are in degrees from horizontal; the last
    // column turns the leading edge into the oncoming air.
    static const int8_t arc[][4]={
        {0,  25,-52,-53},{ 5, 43,  4,-53},{10, 57, 26,-52},
        {15, 64, 48,-44},{19, 44, 59,-33},{22, 16, 58, -6},
        {25, -9,  4, 16},{28,-67,-74, 39},{31,-68,-99, 48},
        {34,-60,-97, 39},{37,-21,-85,-13},{41, 25,-52,-53}
    };
    int last=sizeof arc/sizeof arc[0]-1;
    int frames=arc[last][0];
    float tick=fmodf(seconds,frames*.04f)*25.f;
    int i=0;
    while(i<last-1 && tick>arc[i+1][0])i++;
    const int8_t *p=arc[i],*q=arc[i+1];
    float f=(tick-p[0])/(q[0]-p[0]);
    float k=(1.f-ride_axis.speed*.15f)*.017453293f;
    // Neighbouring key poses set the slope as the wrist changes
    // direction. Wrap both tangents across the 41-frame loop.
    const int8_t *prev=i?arc[i-1]:arc[last-1],*next=i<last-1?arc[i+2]:arc[1];
    float dt0=(q[0]-p[0])/(float)(q[0]-prev[0]+(i?0:frames));
    float dt1=(q[0]-p[0])/(float)(next[0]-p[0]+(i<last-1?0:frames));
    float curve=f*f*(3-2*f),weight=f*(1-f);
    float angle[3];
    for(int j=1;j<4;j++)
        angle[j-1]=k*(p[j]+curve*(q[j]-p[j])+weight*((1-f)*dt0*(q[j]-prev[j])-f*dt1*(next[j]-p[j])));
    float inner=angle[0],outer=angle[1],twist=angle[2];
    // Both folded-wing palettes have a red underside.
    static const uint32_t coverts[][4]={
        {0x203854,0x2a4c6c,0x142a40,0x132c46},
        {0x9553aa,0xb36cc9,0x6d357d,0x753d89}
    };
    const uint32_t *coat=coverts[shiny];
    const uint32_t colors[]={coat[0],coat[1],0xb62c43,0xa02538,coat[2],coat[3],0xb83246};
    float u=.138f,h=.157f,ct=cosf(twist),st=sinf(twist);
    T3DVertPacked *v=&ring[cursor/2];
    for(int j=0;j<=7;j++) {
        float bend=j<3?0.f:j<6?(j-2)*.3333333f:1.f;
        float slope=inner+(outer-inner)*bend;
        float ca=cosf(slope),sa=sinf(slope);
        if(j) {
            u+=.174f*ca;
            h+=.174f*sa;
        }
        float z=.080f-.012f*j-.0047f*j*j;
        static const uint8_t widths[]={32,42,51,53,53,43,29,5};
        float w=.01f*widths[j];
        for(int side=0;side<=1;side++) {
            T3DVertPacked *r=v+side*(CROW_VERTS/2);
            float s=side?1.f:-1.f;
            int b=5*j;
            // Displace along the local wing normal. Camber gives a
            // rounded leading edge even when seen directly edge on.
            for(int jx=0;jx<(j==7?5:7);jx++) {
                static const int8_t section[][3]={
                    {0, 46,  0},{0, 16, 8},{0, 23,-9},{0, -4,-6},
                    {0,-32,  0},{24,-66, 0},{14,-26,-8}};
                float d=section[jx][0]*.01f,l=w*section[jx][1]*.01f,n=w*section[jx][2]*.01f;
                float y=ct*n-st*l;
                int idx=jx<5?b+jx:40+2*j+jx-5;
                uint32_t shade=colors[jx];
                if(jx==6 && (j&1))shade=0x932439;
                if(jx==5 && (j&1))shade=coat[0];
                wing_point(r,idx,s*(u+d*ca-y*sa),h+d*sa+y*ca,z+ct*l+st*n,shade);
            }
        }
    }
    data_cache_hit_writeback(v,2*CROW_VERTS*16);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    t3d_matrix_set(root,true);
    for(int side=0;side<2;side++) {
        t3d_vert_load(v+side*(CROW_VERTS/2),0,CROW_VERTS);
        for(int j=0;j<7;j++) {
            int a=5*j,b=a+5,t=40+2*j;
            t3d_tri_draw(a,b,b+1);
            t3d_tri_draw(a,b+1,a+1);
            t3d_tri_draw(a+1,b+1,b+4);
            t3d_tri_draw(a+1,b+4,a+4);
            t3d_tri_draw(a+4,b+4,t);
            t3d_tri_draw(a,b,b+2);
            t3d_tri_draw(a,b+2,a+2);
            t3d_tri_draw(a+2,b+2,b+3);
            t3d_tri_draw(a+2,b+3,a+3);
            t3d_tri_draw(a+3,b+3,t+1);
            t3d_tri_draw(a+3,t+1,a+4);
            t3d_tri_draw(t+1,b+4,a+4);
            t3d_tri_draw(t+1,b+3,b+4);
        }
        t3d_tri_draw(35,36,37);
        t3d_tri_draw(36,37,38);
        t3d_tri_draw(36,38,39);
        t3d_tri_sync();
    }
    cursor+=2*CROW_VERTS;
}
