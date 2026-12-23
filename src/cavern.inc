// Altering Cave is an outdoor field in the source, with animated events,
// the ordinary collision grid and a single shore warp. Only its rendering
// is different. Cache layered stone on the normal cliff pages, then fold
// the part between the camera and Orange down to the edge of the floor.
typedef struct {uint8_t x,z; int8_t nx,nz; uint8_t kind,height;} CavernLode;
#include "cavern_art.inc"

typedef struct {Pt ring[5];} Shale;
static Shale cavern_column(int x,int z) {
    unsigned bits=seed(x,z);
    Pt p=crest(x,z);
    float u=p.x-x,v=p.z-z;
    const ShoreArea *a=shores+ALTERING_CAVE;
    bool edge=x<=a->x || z<=a->z || x>=a->x+a->w || z>=a->z+a->d;
    float floor=ground_y(x,z);
    float h=(edge?3.94f:1.83f)+(p.y-floor)*.35f;
    float foot=.46f+.033f*(bits&7);
    float fold=.464f+.019f*((bits>>5)&7);
    return (Shale){{
        P(x+.035f*u,floor-.227f,z+.035f*v),
        P(x+.636f*u,floor+foot,z+.636f*v),
        P(x+.978f*u,floor+h*fold,z+.978f*v),
        P(x+.622f*u,floor+h*.874f,z+.622f*v),
        P(x+1.568f*u,floor+h,z+1.568f*v)
    }};
}

static void cavern_wall(int x,int z) {
    Shale a[4]={cavern_column(x,z),cavern_column(x+2,z),
                cavern_column(x+2,z+2),cavern_column(x,z+2)};
    static const int height[]={31,25,13,4,0};
    static const Color seam[]={0x3f3551,0x977f9f,0x77698b,0xb0a2be,0x645d81};
    for(int i=0;i<4;i++) {
        if(cliff(x+2*dx[(i*2+6)&7],z+2*dz[(i*2+6)&7]))continue;
        int j=(i+1)&3;
        unsigned bits=seed(x+i,z-i);
        unsigned light=(unsigned[]){222,196,238,208}[i]+(bits&15);
        int u=(bits>>4)&31;
        for(int k=0;k<4;k++) {
            Color hi=shade(seam[k+1],light);
            Color lo=shade(seam[k],light);
            if(k==2)lo=shade(lo,181);
            tex(14,u,height[k+1],32,1+height[k]-height[k+1],
                a[i].ring[k+1],a[j].ring[k+1],a[j].ring[k],a[i].ring[k],hi,lo);
        }
    }
    tex(0,(x^z)&31,3,32,27,a[0].ring[4],a[1].ring[4],a[2].ring[4],a[3].ring[4],
        0x322d50,0x4a4269);
}

// A confined pocket benefits from a little more of the floor in view.
// Sample around Orange rather than along her orbit, so turning the camera
// never pushes her abruptly into an overhead shot.
static float cavern_pitch(const Game *g,float pitch,float talk,float push) {
    int x=(int)g->x&~1,z=(int)g->z&~1;
    float enclosure=0;
    for(int j=z-4;j<=z+4;j+=2)for(int i=x-4;i<=x+4;i+=2) {
        float a=i+1-g->x,b=j+1-g->z;
        float d=a*a+b*b;
        if(d<12 && cliff(i,j))enclosure+=1-d*(1.f/12);
    }
    float lift=.334f*ease(enclosure,1.16f,3.34f)*ease(cam_dist,3.3f,7.5f);
    return fmaxf(.35f+(.108f+lift)*(1-talk)*(1-push),pitch);
}

static void cavern_material(void) {
    rdpq_mode_tlut(TLUT_NONE);
    surface_t grain=surface_make_linear((void*)cavern_ink,FMT_I8,64,32);
    rdpq_tex_upload(TILE0,&grain,NULL);
}

// Evaluate against shared world coordinates, never a tile or a quad
// midpoint. The cut edge stays welded even across sector boundaries.
static inline float cavern_lift(float x,float z) {
    float rx=x-game->x,rz=z-game->z;
    float d=rx*sn+rz*cs;
    if(d<=-4 || d>cam_dist+4)return 1;
    float f=fmaxf(0,d),back=d-f;
    float u=(rx*cs-rz*sn)/(1+.059f*f);
    float r=(u*u+1.86f*back*back)*(1.f/24);
    if(r>=1)return 1;
    // Keep the face directly *ahead* of the actor upright in a narrow
    // passage. It cannot block the camera behind her.
    if(d<-.33f)r=fmaxf(r,.63f*(1-ease(d,-3.1f,-.33f)));
    float low=.018f+.042f*f;
    return low+(1-low)*r*(1.53f-.53f*r);
}

static T3DVertPacked *cavern_window(T3DVertPacked *src,int n) {
    T3DVertPacked *dst=NULL;
    int last_x=-4096,last_z=-4096;
    float k=1;
    for(int i=0;i<4*n;i++) {
        const int16_t *p=t3d_vertbuffer_get_pos(src,i);
        if(p[1]<43)continue;
        // All five folds of a column share one vertical scale.
        int x=(p[0]+SCALE)&~(2*SCALE-1),z=(p[2]+SCALE)&~(2*SCALE-1);
        if(x!=last_x || z!=last_z) {
            k=cavern_lift(origin_x+x*(1.f/SCALE),origin_z+z*(1.f/SCALE));
            last_x=x;last_z=z;
        }
        if(k>=1)continue;
        if(!dst) {
            assert(!count && cursor+4*n<=RING);
            dst=&vtx[cursor/2];
            memcpy(dst,src,64*n);
        }
        int16_t *v=t3d_vertbuffer_get_pos(dst,i);
        v[1]=42+(p[1]-42)*k;
    }
    if(!dst)return src;
    data_cache_hit_writeback(dst,64*n);
    cursor+=4*n;
    return dst;
}

static void cavern_prism(float x,float y,float z,float h,float r,float tx,float tz,
                         int kind,unsigned glint) {
    static const Color foot[]={0x18506e,0x553372};
    static const Color flank[][4]={{0x207eac,0x41b6cc,0x88f0eb,0x3ab9ea},
                                    {0x7955be,0xa779da,0xe399ef,0xb560b1}};
    if(count>BATCH-9 || index_count>6*BATCH-36)submit();
    int k=count;
    for(int j=0;j<4;j++) {
        int a=2*j;
        vertex(P(x+dx[a]*r,y-.124f,z+dz[a]*r),foot[kind]);
        Color c=flank[kind][j];
        if(j==2)c=color_mix(c,0xffffff,glint);
        vertex(P(x+dx[a]*r*.83f+tx*.71f,y+h*(j==1?.79f:.70f),z+dz[a]*r*.83f+tz*.71f),c);
        int b=k+a,d=k+((a+2)&7);
        face(b,d,b+1);face(b+1,d,d+1);face(b+1,d+1,k+8);
    }
    vertex(P(x+tx,y+h,z+tz),kind?0xffe7ff:0xe8ffff);
}

static void cavern_exit(void) {
    // The one-based warp sits on the two-unit opening at (16,25).
    const ShoreWarp *warp=shore_exit(ALTERING_CAVE,1);
    if(!warp)return;
    float x=shore_x(ALTERING_CAVE,warp->x),z=shore_z(ALTERING_CAVE,warp->z);
    if(!visible(x,z,2.9f))return;
    float y=ground_y(x,z)+.013f;
    unsigned dusk=light.stars;
    for(int i=0;i<3;i++) {
        float u=z-.83f+i*.57f;
        Color c=(Color[]){0x957584,0xc69077,0xfbbe82}[i];
        float t=y+.025f+i*.051f;
        for(int j=0;j<2;j++) {
            float l=x-.957f+.96f*j;
            box(l,y-.23f,u,.954f,.255f+.051f*i,.59f,shade(c,245-j*14));
            floor_rect(l,t+.021f,u,.953f,.096f,color_mix(c,0xffefbf,112));
        }
    }
    float h=cavern_lift(x,z+1);
    if(eye_z>z+.76f || h<.072f)return;
    h=fminf(1,h*1.39f);
    float edge=z+.876f,top=y+1.82f*h;
    float horizon=y+1.22f*h,shore=y+.79f*h;
    Color sun=color_mix(0xffffde,0xc6cce3,dusk);
    Color water=color_mix(0x9bd8d4,0x7786c9,dusk);
    // Several planes imply a small sliver of the outside shoreline.
    // The natural opening follows the compression of its host column.
    gradient(P(x-.976f,shore,edge),P(x+.976f,shore,edge),
             P(x+.976f,y,edge),P(x-.976f,y,edge),sun,0xffca83);
    gradient(P(x-.976f,horizon,edge),P(x+.976f,horizon,edge),
             P(x+.976f,shore,edge),P(x-.976f,shore,edge),water,sun);
    gradient(P(x-.976f,top,edge),P(x+.976f,top,edge),
             P(x+.976f,horizon,edge),P(x-.976f,horizon,edge),light.sky,sun);
    gradient(P(x-.526f,top+.495f*h,edge),P(x+.526f,top+.495f*h,edge),
             P(x+.976f,top,edge),P(x-.976f,top,edge),light.sky,light.sky);
    // A strip of sea and distant headlands, tinted by the outdoor
    // clock. Keep this entirely inside the recess of the opening.
    Color shore_ink=color_mix(0x6c9a91,0x4e4b87,dusk);
    float waterline=edge-.039f;
    tri(P(x-.931f,horizon,waterline),P(x+.219f,horizon,waterline),
        P(x-.381f,horizon+.345f*h,waterline),shore_ink);
    tri(P(x-.946f,horizon,waterline),P(x-.446f,horizon,waterline),
        P(x-.808f,horizon+.181f*h,waterline),shade(shore_ink,227));
    // A bent palm on the sunlit apron. Its leaf clusters share one tip.
    float stem=edge-.085f;
    Pt crown=P(x+.425f,top,stem);
    Color shade_leaf=color_mix(0x537f69,0x2b395a,dusk);
    gradient(P(x+.385f,top,stem),P(x+.468f,top,stem),
             P(x+.818f,shore,stem),P(x+.688f,shore,stem),0x624458,0x876042);
    for(int i=0;i<5;i++) {
        static const float tip[5][2]={{-.656f,-.165f},{-.4f,-.4f},{-.24f,.253f},{.398f,.15f},{.462f,-.256f}};
        float a=tip[i][0],b=tip[i][1];
        tri(crown,P(crown.x+a*.646f,top+(.109f+b*.75f)*h,stem),
            P(crown.x+a,top+b*h,stem),shade(shade_leaf,224+(i%3)*14));
    }
    for(int side=-1;side<=1;side+=2) {
        float a=x+side*1.12f;
        float width=side==1?.461f:.395f;
        Color c=side==1?0x6b6b9d:0x615273;
        for(int i=0;i<3;i++) {
            float b=a+side*(i==1?.055f:.012f);
            float bottom=y+h*i*.59f;
            Color rock=i==1?shade(c,193):c;
            box(b-.5f*width,bottom-.091f,edge-.16f,width,.594f*h+.091f,.315f,rock);
            gradient(P(b-side*width*.5f,bottom+h*.58f,edge-.174f),
                     P(b-side*.543f*width,bottom+h*.58f,edge-.174f),
                     P(b-side*.648f*width,bottom-.025f,edge-.169f),
                     P(b-side*.482f*width,bottom-.024f,edge-.169f),sun,0xe4985e);
        }
        gradient(P(x+side*.458f,top+.59f*h,edge-.128f),P(x+side*.716f,top+.782f*h,edge-.104f),
                 P(a+side*.14f,top-.04f,edge-.175f),P(a-side*.21f,top-.04f,edge-.175f),
                 0x9593b5,0x4e435f);
    }
    gradient(P(x-.627f,top+.756f*h,edge-.153f),P(x+.617f,top+.73f*h,edge-.17f),
             P(x+.493f,top+.441f*h,edge-.11f),P(x-.532f,top+.449f*h,edge-.125f),
             0x796184,0x3d3148);
}

static void cavern_minerals(void) {
    y_base=0;
    submit();
    light_ink(0xfff9ff,0x120b20);
    light_solid();
    cavern_exit();
    for(unsigned j=0;j<sizeof(cavern_lodes)/sizeof(cavern_lodes[0]);j++) {
        const CavernLode *p=cavern_lodes+j;
        float x=p->x,z=p->z,rx=eye_x-x,rz=eye_z-z;
        float d=rx*rx+rz*rz;
        if(d>23*23 || !in_view(x,.94f,z,1.24f))continue;
        float ny=p->nz,nx=p->nx;
        if(rx*nx+rz*ny<-2.2f && cavern_lift(x,z)>.77f)continue;
        float lift=cavern_lift(x,z);
        float proximity=ease((x-game->x)*(x-game->x)+(z-game->z)*(z-game->z),.16f,1.84f);
        float h=p->height*.107f*(lift+(1-lift)*.4f*proximity)*(1-ease(d,18*18,23*23));
        if(h<.12f)continue;
        float y=ground_y(x,z)-.07f;
        float a=wave_sin(clock_s*2.844f+j*4.11f);
        int glow=(int)(ease(a,.71f,.99f)*245);
        cavern_prism(x,y,z,h,.271f,.23f*nx,.23f*ny,p->kind,glow);
        if(d<18*18)for(int i=-1;i<=1;i+=2) {
            float blend=1-ease(d,15*15,18*18);
            float u=x+i*ny*.314f+.08f*nx,v=z-i*nx*.314f+.08f*ny;
            cavern_prism(u,y,v,h*(i==1?.699f:.534f)*blend,.176f*blend,
                         .213f*nx+i*ny*.146f,.213f*ny-i*nx*.146f,p->kind,glow/2);
        }
        if(glow>128 && d<14*14) {
            float r=.173f*(glow-128)/127.f;
            float u=x+.355f*nx+sn*.082f,v=z+.355f*ny+cs*.082f;
            float m=y+h*.91f;
            for(int i=0;i<2;i++) {
                float w=i?r:r*.239f,k=i?r*.205f:r*1.334f;
                quad(P(u,m+k,v),P(u+w*cs,m,v-w*sn),P(u,m-k,v),P(u-w*cs,m,v+w*sn),0xfffffa);
            }
        }
    }
    submit();
    light_ink(light.stone,light.ambient);
}
