// The two reserve crossings bend above the water. Only the southeast
// pair have free ends. Each has a gold kick plate over its final post.
static Pt rail_top(const SkateRail *r,int k) {
    float bend=r->point[k].bend/16.f;
    float x=r->x+(r->horizontal?k:bend),z=r->z+(r->horizontal?bend:k);
    return P(x,rail_deck(x)+.021f+r->point[k].lift/16.f,z);
}

// Store the fixed beams and footings once, in drawing order. Adjacent
// visible spans can share a single Tiny3D quad command. Only the contact
// sparks, ripples and the collectible need new vertices while riding.
typedef struct {
    float x,y,z,radius;
    uint16_t start;
    uint8_t post;
} SkateSpan;
typedef struct {
    T3DVertPacked quad[896][2];
    SkateSpan span[144];
    int faces,parts;
} __attribute__((aligned(16))) SkateMesh;
static SkateMesh *track_mesh;

static void skate_part(float x,float y,float z,float radius,bool post) {
    SkateMesh *mesh=track_mesh;
    assert(mesh->parts+1<(int)(sizeof(mesh->span)/sizeof(*mesh->span)));
    mesh->span[mesh->parts++]=(SkateSpan){x,y,z,radius,mesh->faces,post};
}
static void skate_panel(Pt a,Pt b,Pt c,Pt d,Color top,Color low) {
    SkateMesh *mesh=track_mesh;
    assert(mesh->faces<(int)(sizeof(mesh->quad)/sizeof(*mesh->quad)));
    quad_vertices(mesh->quad[mesh->faces++],0,0,1,1,a,b,c,d,top,low);
}
// One narrow square shaft, then the wider painted collar and foot. The
// back of a support must stay solid as the camera swings around the bend.
static void skate_tube(float x,float low,float z,float r,float top,Color ink,bool cap) {
    Color front=shade(ink,224),side=shade(ink,177);
    for(int i=-1;i<=1;i+=2) {
        float u=x+r*i,v=z+r*i;
        skate_panel(P(x-r,low,v),P(x+r,low,v),P(x+r,top,v),P(x-r,top,v),front,front);
        skate_panel(P(u,low,z-r),P(u,low,z+r),P(u,top,z+r),P(u,top,z-r),side,side);
    }
    if(cap)skate_panel(P(x-r,top,z-r),P(x+r,top,z-r),P(x+r,top,z+r),P(x-r,top,z+r),ink,ink);
}

static void rail_segment(Pt a,Pt b,bool across,bool gold) {
    float u=across?0:.117f,v=across?.117f:0;
    skate_panel(P(a.x-u,a.y,a.z-v),P(b.x-u,b.y,b.z-v),
             P(b.x+u,b.y,b.z+v),P(a.x+u,a.y,a.z+v),
             gold?0xffe670:0xf7fff4,gold?0xffac25:0x8dddec);
    for(int k=-1;k<=1;k+=2) {
        float x=u*k,z=v*k;
        skate_panel(P(a.x+x,a.y,a.z+z),P(b.x+x,b.y,b.z+z),
                 P(b.x+x,b.y-.159f,b.z+z),P(a.x+x,a.y-.159f,a.z+z),
                 gold?0xff9922:0x638bb5,gold?0xc73119:0x2c3956);
    }
}
static void sky_orange(float x,float y,float z,float k,bool ground);
static void rail_orange(const RailCircuit *line) {
    const Mount *m=&game->mount;
    float time=RAIL_GRAB_SECONDS-m->alert;
    if(!riding_circuit(game) || ((m->fruit&FRUIT_RAIL) && time>.43f))return;
    const RailNode *a=line->nodes+line->lip[1],*b=a+1;
    // The fruit sits just to Orange's right, clear of her cap at the apex.
    float u=(a->z-b->z)/(b->at-a->at),v=(b->x-a->x)/(b->at-a->at);
    float x=.5f*(a->x+b->x)+u*.53f,z=.5f*(a->z+b->z)+v*.53f;
    float y=a->y+3.31f;
    if(!(m->fruit&FRUIT_RAIL)) {
        if(in_view(x,y,z,1.3f))sky_orange(x,y,z,1.08f,false);
        return;
    }
    float reach=ease(time,0,.13f);
    float h=player_height(game)+1.61f+1.58f*game->hop*(1-game->hop);
    x+=(game->x+u*.49f-x)*reach;
    z+=(game->z+v*.49f-z)*reach;
    y+=(h-y)*reach;
    float size=1-ease(time,.064f,.21f);
    if(size>0)sky_orange(x,y,z,.91f*size,false);
    float f=time/.43f;
    for(int i=0;i<8;i++) {
        float r=.16f+f*(i&1?1.3f:.95f);
        crystal_flash(x+dx[i]*r*cs,y+dz[i]*r+.41f*f,z-dx[i]*r*sn,.56f*f*(1-f));
    }
}

// Offset both sides by the local normal so the strip has the same width
// in the hairpins as it does on the straights.
static void offshore_rails(const RailCircuit *line) {
    const RailNode *p=line->nodes;
    Pt a={0},b={0},c={0},d={0};
    for(int i=0;i<line->count;i++) {
        const RailNode *q=p+i,*lo=i?q-1:q,*hi=i+1<line->count?q+1:q;
        float vx=hi->z-lo->z,vz=lo->x-hi->x;
        float s=.121f/sqrtf(vx*vx+vz*vz);
        float x=q->x,y=q->y+.021f,z=q->z;
        float dx=vx*s,dz=vz*s;
        Pt left=P(x-dx,y,z-dz),right=P(x+dx,y,z+dz);
        Pt outer=P(x-dx,y-.17f,z-dz),inner=P(x+dx,y-.17f,z+dz);
        bool lip=i==line->lip[0] || i==line->lip[1];
        bool resume=i==line->lip[0]+1 || i==line->lip[1]+1;
        skate_part(x,y,z,3.5f,false);
        bool gold=lip || i==line->lip[0]+2 || i==line->lip[1]+2;
        if(i && !resume) {
            skate_panel(a,left,right,b,gold?0xffef86:0xfaffff,gold?0xff9419:0x95f2fd);
            Color top=gold?0xff981f:0x269ac6,base=gold?0xdb3421:0x273557;
            skate_panel(a,left,outer,c,top,base);
            skate_panel(b,right,inner,d,top,base);
            if(y>1.4f || lo->y>1.4f)skate_panel(c,outer,inner,d,base,base);
        }
        if(lip || resume)skate_panel(left,right,inner,outer,0xffd553,0xde3922);
        // Cantilever the high landing from the far side of the bridge.
        // The low rail and its tracking shot pass underneath this span.
        bool pier=i==line->lip[1]+5;
        if(pier) {
            skate_part(x,y,z,8.5f,false);
            Pt l=P(x,y-1.61f,z),r=P(x,y-.15f,z);
            for(int j=1;j<=4;j++) {
                const RailNode *node=p+i-j;
                float f=j*.25f,h=node->y-.14f;
                Pt s=P(node->x,h-1.46f*(1-f),node->z);
                Pt t=P(s.x,h,s.z);
                skate_panel(l,s,P(s.x,s.y+.13f,s.z),P(l.x,l.y+.13f,l.z),0x284663,0x4a7b8e);
                skate_panel(r,s,P(s.x,s.y+.08f,s.z),P(r.x,r.y+.08f,r.z),0x4a7b8e,0x79d2dc);
                l=s;r=t;
            }
        }
        if(i!=line->lip[1]+1 && (pier || lip || resume || (i%3==0 && i>1 && i+2<line->count))) {
            // Leave both lines clear at the overpass.
            if(fabsf(x-196.04f)>1.7f || fabsf(z-154)>1.7f) {
                skate_part(x,y*.5f,z,y*.5f+1.6f,true);
                skate_tube(x,-.12f,z,.079f,y-.138f,0x284663,false);
                skate_tube(x,y-.32f,z,.142f,y-.162f,lip || resume?0xff6e24:0xf74773,true);
                if(y>2.55f) {
                    skate_tube(x,.12f,z,.12f,.64f,0x50acc6,true);
                    // Split the load across a fork at the highest bends.
                    for(int s=-1;s<=1;s+=2) {
                        const RailNode *end=s<0?lo:hi;
                        if((lip && s>0) || (resume && s<0))continue;
                        float u=x+.58f*(end->x-x),v=z+.58f*(end->z-z);
                        float top=y+.58f*(end->y-y)-.135f;
                        skate_panel(P(x-dx*.5f,y-1.38f,z-dz*.5f),P(x+dx*.5f,y-1.38f,z+dz*.5f),
                                 P(u+dx*.5f,top,v+dz*.5f),P(u-dx*.5f,top,v-dz*.5f),0x344b71,0x7db8c7);
                        skate_panel(P(x,y-1.45f,z),P(x,y-1.23f,z),P(u,top+.055f,v),
                                 P(u,top-.13f,v),0x284663,0x4a7b8e);
                    }
                }
            }
        }
        a=left;b=right;c=outer;d=inner;
    }
}
static void bake_crossings(void) {
    bool grove=field_district==DIST_GRAPEFRUITS;
    for(int i=0;i<(grove?GROVE_RAILS:PINKAN_RAILS);i++) {
        const SkateRail *r=(grove?grove_tracks:skate_tracks)+i;
        Pt a=rail_top(r,0);
        for(int k=1;k<=r->length;k++) {
            Pt b=rail_top(r,k);
            bool end=k==r->length;
            skate_part(b.x,b.y,b.z,1.6f,false);
            rail_segment(a,b,r->horizontal,k==1 || end);
            if((k%3==2 && k+1<r->length) || (end && r->gap)) {
                // Slim pilings continue below the waterline, even at the
                // highest point of the grind. A bright collar marks the top.
                float x=b.x,z=b.z;
                if(end) {
                    z-=.26f;
                    skate_panel(P(x-.117f,b.y-.159f,b.z),P(x+.117f,b.y-.159f,b.z),
                                P(x+.117f,b.y,b.z),P(x-.117f,b.y,b.z),0xc83619,0xc83619);
                }
                skate_part(x,b.y*.5f,z,b.y*.5f+.5f,true);
                skate_tube(x,-.14f,z,.082f,b.y-.144f,0x2e526d,false);
                skate_tube(x,b.y-.31f,z,.144f,b.y-.163f,end?0xff6d1e:0xf35660,true);
                skate_tube(x,.009f,z,.129f,.135f,0x5894a5,true);
            }
            a=b;
        }
    }
}
static void skate_draw_range(int start,int end) {
    while(start<end) {
        unsigned n=(unsigned)(end-start)>PER_CHUNK?PER_CHUNK:end-start;
        t3d_vert_load(track_mesh->quad[start],0,4*n);
        t3d_quad_draw_unindexed(0,n);
        t3d_tri_sync();
        start+=n;
    }
}
static void reserve_rails(void) {
    bool grove=field_district==DIST_GRAPEFRUITS;
    if(grove) {
        if(!in_view(100,4,129,13) && !in_view(148,6,95,16))return;
    } else if(eye_x<111 || eye_z<89)return;
    const RailCircuit *line=grove?NULL:pinkan_circuit();
    static unsigned baked=DISTRICTS;
    if(!track_mesh || baked!=field_district) {
        if(!track_mesh)track_mesh=memalign(16,sizeof(SkateMesh));
        else rspq_wait(); // old track vertices may still be in flight
        assert(track_mesh);
        if(!track_mesh)return;
        track_mesh->faces=track_mesh->parts=0;
        baked=field_district;
        if(line)offshore_rails(line);
        bake_crossings();
        track_mesh->span[track_mesh->parts].start=track_mesh->faces;
        data_cache_hit_writeback(track_mesh->quad,track_mesh->faces*sizeof(track_mesh->quad[0]));
    }
    submit();
    int start=0,end=0;
    for(int i=0;i<track_mesh->parts;i++) {
        const SkateSpan *p=track_mesh->span+i;
        float x=p->x-eye_x,z=p->z-eye_z,d=x*x+z*z;
        if(d>(p->post?31*31:42*42) || !in_view(p->x,p->y,p->z,p->radius))continue;
        int first=p->start,last=p[1].start;
        // Beyond the bend the post is a pixel wide. Skip its foot, collar
        // and cross-braces, leaving the shaft in contact with the water.
        if(p->post) {
            if(d>20*20)last=first+4;
            else if(d>14*14)last=first+9;
        }
        if(first!=end) {
            skate_draw_range(start,end);
            start=first;
        }
        end=last;
    }
    skate_draw_range(start,end);
    for(int i=0;i<track_mesh->parts;i++) {
        const SkateSpan *p=track_mesh->span+i;
        if(!p->post)continue;
        float x=p->x-eye_x,z=p->z-eye_z;
        if(x*x+z*z<16*16 && in_view(p->x,0,p->z,.64f))
            ripple(p->x,p->z,.29f+.059f*wave_sin(clock_s*3+p->x),.031f,0xc3f6ee,0x12);
    }
    if(line)rail_orange(line);
    if(game->mount.kind!=RIDE_BOARD || !on_rail(game) || game->speed<4 || game->hop)return;
    float x=game->x,z=game->z;
    float h=riding_circuit(game)?game->mount.y:skate_lift(x,z);
    if(h<.18f)return;
    // Sparks move from the rear truck to the middle of the deck in a slide.
    float a=sinf(game->facing),b=cosf(game->facing),y=riding_circuit(game)?h:rail_deck(x)+h;
    float slide=board_slide(game),contact=.49f-.37f*slide;
    if(slide>.11f && slide<.89f)return;
    for(int j=0;j<4;j++) {
        float t=clock_s*6.28f+j*.37f;t-=floorf(t);
        float w=(j&1?1:-1)*(.08f+t*.21f);
        float u=x-a*(contact+.59f*t)+b*w,v=z-b*(contact+.59f*t)-a*w;
        float p=y+.06f+.44f*t*(1-t);
        tri(P(u,p+.047f,v),P(u-a*.208f,p-.047f,v-b*.208f),
            P(u+b*.061f,p-.047f,v-a*.061f),j%3?0xffcd46:0xfff9c4);
    }
}
