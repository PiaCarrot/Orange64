#pragma GCC push_options
#pragma GCC optimize ("Os")

// The south end of the Thicket looks back down a trail that continues
// for eight units on the neighbouring map. Ease the lens above the bend
// before that view runs out, in either direction. Neither yaw nor the
// player's hand-set pitch and zoom are changed here.
static float bamboo_approach(const Game *g) {
    bool thicket=g->area==THICKET;
    float x=g->x-(thicket?CANE_SOUTH_X:CANE_NORTH_X);
    float z=g->z-(thicket?CANE_SOUTH_Z:CANE_NORTH_Z);
    if(z< -6.5f || z>4 || fabsf(x)>4.5f)return 0;
    return ease(z,-6.5f,-.22f)*(1-ease(z,2.4f,4))*(1-ease(fabsf(x),2,4.5f));
}

// The close bridge view already has all of Mikan behind it. Remember
// each bay's fixed railing on expanded hardware. Pack all four sides
// once so turning the camera never rebuilds a post.
typedef struct {
    T3DVertPacked vertices[60*2];
    unsigned district,count;
} __attribute__((aligned(16))) RailSpan;
static RailSpan *rail_spans;
static void init_rails(void) {
    rail_spans=memalign(16,5*sizeof(RailSpan));
    if(rail_spans)for(int i=0;i<5;i++)rail_spans[i].district=0;
}
static void rail_face(RailSpan *span,Pt a,Pt b,Pt c,Pt d,Color top,Color low) {
    if(!span) {
        // Feed four corners to Tiny3D in its implicit quad order.
        // A base console streams the visible faces through the normal
        // ring instead of keeping every side of every post resident.
        if(index_count || count>BATCH-4)submit();
        vertex(b,top);vertex(c,low);vertex(a,top);vertex(d,low);
        return;
    }
    assert(span->count<60);
    quad_vertices(span->vertices+2*span->count++,0,0,1,1,a,b,c,d,top,low);
}
static void rail_post(RailSpan *span,float x,float y,float z,float w,float h,float d,Color c) {
    float top=y+h,r=x+w,f=z+d;
    rail_face(span,P(x,top,z),P(r,top,z),P(r,top,f),P(x,top,f),c,c);
    Color face=shade(c,224),side=shade(c,177);
    for(int k=0;k<(span?2:1);k++) {
        float a=span?(k?x:r):(eye_x>x+w*.5f?r:x);
        float b=span?(k?z:f):(eye_z>z+d*.5f?f:z);
        rail_face(span,P(x,y,b),P(r,y,b),P(r,top,b),P(x,top,b),face,face);
        rail_face(span,P(a,y,z),P(a,y,f),P(a,top,f),P(a,top,z),side,side);
    }
}
static void rail_draw(RailSpan *span) {
    submit();
    for(unsigned j=0;j<span->count;j+=PER_CHUNK) {
        unsigned n=span->count-j>PER_CHUNK?PER_CHUNK:span->count-j;
        t3d_vert_load(span->vertices+2*j,0,4*n);
        t3d_quad_draw_unindexed(0,n);
        t3d_tri_sync();
    }
}

// A vermilion drum bridge for the spring, an unpainted cedar span
// continuing the same walk on the far side of the bamboo.
static void bath_bridge(void) {
    SpringBridge b=spring_bridge();
    float x=b.x,n=b.length;
    bool hall=field_district==DIST_MIKAN;
    if(!in_view(x,1.5f,b.north+n*.5f,n*.5f+2.7f))return;
    Color red=hall?0xe05027:0xc07234;
    for(int j=hall?0:-2;j<=b.length;j+=j<0?2:4) {
        int end=j<0 || j==b.length?j+2:j+4;
        float a=b.north+j,f=b.north+end,u=spring_bay(b,j),v=spring_bay(b,end);
        bool landing=j<0 || j==b.length;
        if(!in_view(x,u+.25f,(a+f)*.5f,3.88f))continue;
        bool near=fabsf(x-eye_x)+fabsf(a-eye_z)<24;
        tex(6,32,1,landing?16:32,30,P(x-2,u,a),P(x-2,v,f),P(x+2,v,f),P(x+2,u,a),
            0xffeac9,0xf2c499);
        int bay=j<0?0:j/4+!hall;
        RailSpan *span=rail_spans && long_view()?rail_spans+bay:NULL;
        if(span) {
            if(span->district==field_district) {rail_draw(span);continue;}
            span->count=0;
            near=true;
        }
        for(int side=-1;side<=1;side+=2) {
            float p=x+2*side;
            rail_face(span,P(p,u,a),P(p,v,f),P(p,v-.36f,f),P(p,u-.36f,a),0x954024,0x46292a);
            float r=p-.065f*side;
            if(j>=0) {
                bool tip=!j || j==b.length;
                float w=tip?.143f:.115f,top=u+(tip?1.195f:1.03f);
                rail_post(span,r-w,-.09f,a-w,2*w,top+.09f,2*w,red);
                if(near) {
                    rail_post(span,r-w-.02f,top-.084f,a-w-.02f,2*w+.04f,.122f,2*w+.04f,0x36414a);
                    rail_post(span,r-w-.024f,top-.106f,a-w-.024f,2*w+.048f,.048f,2*w+.048f,0xffc75e);
                    if(tip) {
                        for(int k=0;k<8;k+=2) {
                            Pt t=P(r-.023f,top+.223f,a);
                            int m=(k+2)&7;
                            Color c=shade(0xffcb6a,(unsigned[]){208,254,226,172}[k/2]);
                            rail_face(span,P(r+dx[k]*.193f,top+.028f,a+dz[k]*.19f),
                                      P(r+dx[m]*.193f,top+.028f,a+dz[m]*.19f),t,t,c,c);
                        }
                    }
                }
            }
            if(landing)continue;
            for(int k=0;k<(near?3:1);k++) {
                float h=k==0?.875f:k==1?.43f:.14f;
                float y=u+h,t=v+h,th=k==1?.082f:.145f;
                rail_face(span,P(r,y,a),P(r,t,f),P(r,t-th,f),P(r,y-th,a),
                    k?red:0xff7043,shade(red,148));
                if(k==1)continue;
                rail_face(span,P(r-.077f,y,a),P(r-.077f,t,f),P(r+.077f,t,f),P(r+.077f,y,a),
                     k?red:0x4f2f32,k?red:0x4f2f32);
            }
            if(near) {
                float mid=(u+v)*.5f;
                rail_post(span,r-.066f,mid-.038f,a+1.94f,.132f,.871f,.12f,red);
            }
        }
        if(span) {
            span->district=field_district;
            data_cache_hit_writeback(span->vertices,span->count*64);
            rail_draw(span);
        }
    }
    // The following scenery may use indexed triangles.
    if(!rail_spans || !long_view())submit();
}

// When the lens turns north from a side angle, the outer corners of
// the shot can see past the eight-unit copy of the neighbouring trail.
// Continue its low leaves across the join with the distant bamboo bank.
static void bamboo_fringe(void) {
    if(!in_view(CANE_NORTH_X,2,0,7))return;
    for(int i=-3;i<=3;i++) {
        float x=CANE_NORTH_X+2*i,y=ground_y(x,0);
        if(!in_view(x,y+.6f,-.7f,2.64f))continue;
        float end=1.75f+.23f*(i&3),a=y+.16f+.16f*(i&1);
        tex(TROPICAL,32,0,32,32,P(x-1.71f,y+1.19f,-2.95f),P(x+1.38f,y+1.25f,-2.95f),
            P(x+end,a,.69f),P(x-1.53f,a+.09f,.61f),0xcdf2a7,0x85b16c);
        tex(CANE_BOW,16,0,48,32,P(x-1.52f,y+.57f,.25f),P(x+1.51f,y+.44f,.51f),
            P(x+1.28f,y+1.77f,-1.85f),P(x-1.27f,y+1.61f,-1.77f),0xeaffb7,0x98c770);
    }
}

// Peg stems to the sheltered sides of each original bamboo floor block,
// leaving all openings, forks and dead ends at their GBC coordinates.
// The canopy parts above Orange and closes behind her, hiding distant
// corners even from a high camera. Reuse the Thicket's small leaf page.
static void bamboo_roof(void) {
    bool thicket=field_district==DIST_THICKET;
    if(thicket?eye_z<105:eye_z>58 || eye_x<82)return;
    if(!thicket)bamboo_fringe();
    float focus=ground_y(game->x,game->z)+1.28f;
    float rise=1/fmaxf(.2f,eye_y-focus);
    // Draw the same last bend from the south edge of the Thicket.
    for(int z=thicket?CANE_SOUTH_Z+2:10;z<(thicket?CANE_SOUTH_Z+4:36);z+=4)
    for(int x=thicket?CANE_SOUTH_X-12:106;x<=(thicket?CANE_SOUTH_X:166);x+=4) {
        if(fabsf(x-eye_x)>22 || fabsf(z-eye_z)>22 || (!thicket && !bamboo_walk(x,z)) ||
           !in_view(x,ground_y(x,z)+1.98f,z,4.55f))continue;
        for(int j=0;j<8;j+=2) {
            int u=dx[j],v=dz[j];
            if(!forest(tile(x+u*3,z+v*3)))continue;
            for(int k=-1;k<=1;k+=2) {
                float a=x+2.097f*u+k*v*1.03f,b=z+2.097f*v-k*u*1.03f;
                int seed=(x*13+z*17+j*3+k*7-(thicket?CANE_SHIFT_X*13+CANE_SHIFT_Z*17:0))>>1;
                float y=ground_y(a,b),t=y+3.43f+.09f*(seed&7);
                float h=a-eye_x,m=b-eye_z;
                if(h*h+m*m>400)continue;
                float l=a-.32f*u,r=b-.32f*v;
                float width=.114f;
                tex(CANE_BOW,seed&1?8:0,0,8,32,
                    P(l-width*cs,t,r+width*sn),P(l+width*cs,t,r-width*sn),
                    P(a+width*cs,y-.29f,b-width*sn),P(a-width*cs,y-.29f,b+width*sn),
                    0xe2f7af,0x729e83);
                // Test the projected line of sight at crown height, not
                // just the floor underneath the leaves. A side branch
                // must never conceal Orange when hugging a bamboo wall.
                float s=fminf(1,fmaxf(0,(t-focus)*rise));
                float p=l-1.38f*u-game->x-s*(eye_x-game->x);
                float q=r-1.38f*v-game->z-s*(eye_z-game->z);
                float cover=ease(p*p+q*q,3.28f,12.25f);
                float arm=.087f+3.115f*cover;
                float lean=((seed>>2&3)-1.5f)*.184f;
                float end=l-u*arm+v*lean,back=r-v*arm-u*lean;
                if(cover>.025f) {
                    float a1=1.89f*cover;
                    tex(TROPICAL,32,0,32,32,P(end-a1*v,t+.46f,back+a1*u),
                        P(end+a1*v,t+.32f,back-a1*u),
                        P(l+a1*v,t+.03f,r-a1*u),P(l-a1*v,t+.07f,r+a1*u),
                        0xe8ffbd,0xaccf82);
                }
                // As a branch parts at the bend, leave a compact sprig
                // on its stem instead of an almost edge-on leaf plane.
                if((thicket || (z==10 && x>=150)) && cover<.16f) {
                    float w=.36f+.84f*cover;
                    tex(CANE_BOW,16,0,48,32,P(l-w*v,t+.25f,r+w*u),P(l+w*v,t+.25f,r-w*u),
                        P(l+w*(u+v),t-.22f,r+w*(v-u)),P(l+w*(u-v),t-.22f,r+w*(v+u)),
                        0xf8ffbd,0x92cc83);
                    continue;
                }
                tex(CANE_BOW,16,0,48,32,P(l-1.28f*v,t+.43f,r+1.28f*u),
                    P(end-1.17f*v,t+.02f,back+1.17f*u),
                    P(end+1.17f*v,t-1.01f,back-1.17f*u),P(l+1.28f*v,t-.59f,r-1.28f*u),
                    0xfeffbd,0x92cc83);
            }
        }
    }
}
#pragma GCC pop_options
