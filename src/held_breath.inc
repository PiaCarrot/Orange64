// The model's lower face has enough vertices to hold air in both cheeks.
// Change only the transient RSP upload. Land poses share the original mesh.
static float cheek_pressure(const Mount *m) {
    // The last bubble leaves at phase .138. Briefly soften the cheeks
    // as the air escapes and settle back into the puffed silhouette.
    float t=dive_pulse(m);
    float u=t<.16f?t/.16f:fmaxf(0,1-(t-.16f)/.32f);
    return 1.f-.17f*u*u*(3-2*u);
}

static const T3DVertPacked *puffed_face(const Batch *batch,float breath) {
    int n=(batch->vertices+1)&~1;
    T3DVertPacked *dst=scene_actor_vertices(n);
    memcpy(dst,batch->v,n*sizeof(Point));
    for(int i=0;i<batch->vertices;i++) {
        int16_t *v=t3d_vertbuffer_get_pos(dst,i);
        if(v[1]<2816 || v[1]>3136 || v[2]<=0)continue;
        float x=abs(v[0]),d=(v[1]-2976.f)/160.f;
        float cheek=breath*(1-d*d)*fminf(1,x/169.f)*fminf(1,v[2]/115.f);
        float outer=fminf(1,fmaxf(0,(x-296.f)/130.f));
        float lip=fmaxf(0,1-x/116.f)*fmaxf(0,1-fabsf(v[1]-2954.f)/64.f);
        float lower=fmaxf(0,-d);
        v[0]+=copysignf((71.f-17.f*outer+68.f*lower)*cheek,v[0]);
        v[1]-=(15.f-5.f*d)*cheek;
        v[2]+=cheek*(122.f-.124f*x+204.f*lower)+45.f*lip;
    }
    data_cache_hit_writeback(dst,n*sizeof(Point));
    return dst;
}

// A compact, pinched mouth below Elaine's original nose. Pool the warmth
// just below each eye, with a highlight over the full part of the cheek.
enum { PAGE_BREATH=1<<8 };
static void holding_breath(uint16_t p[][FACE_W]) {
    for(int y=22;y<=27;y++)for(int x=24;x<=39;x++)
        p[y][x]=p[y][23];
    for(int i=0;i<2;i++) {
        int center=i?45:18;
        for(int y=-2;y<=3;y++)for(int x=-7;x<=7;x++) {
            int q=x*x+y*y*5;
            if(q>45)continue;
            uint16_t *c=&p[y+23][center+x];
            uint16_t pink=half_ink(*c,face_ink(255,157,123));
            *c=half_ink(*c,q<22?pink:half_ink(*c,pink));
            if(y==-1 && abs(x)<2)*c=half_ink(*c,face_ink(255,240,189));
        }
    }
    // A single dark crease surrounded by a soft edge stays shut when
    // the RDP's three-point filter samples either side of the line.
    for(int x=31;x<=32;x++) {
        p[24][x]=face_ink(86,38,39);
        p[25][x]=face_ink(230,156,116);
    }
    p[24][30]=p[24][33]=face_ink(149,65,52);
}
