// The partner model banks about the same point as the lower hand grip.
// A triangular section gives the spars a highlight from either side.
static void spar(BoardTilt t,Pt a,Pt b,float r,Color color) {
    float u=b.x-a.x,v=b.y-a.y;
    float f=r/sqrtf(fmaxf(.0001f,u*u+v*v));
    u*=f;v*=f;
    Pt l=deck(t,a.x-v,a.y+u,a.z),m=deck(t,a.x+v,a.y-u,a.z);
    Pt n=deck(t,b.x-v,b.y+u,b.z),o=deck(t,b.x+v,b.y-u,b.z);
    for(int j=-1;j<=1;j+=2) {
        Pt p=deck(t,a.x,a.y,a.z+j*r),q=deck(t,b.x,b.y,b.z+j*r);
        gradient(l,n,q,p,0xffed90,color);
        gradient(p,q,o,m,color,shade(color,141));
    }
}
// The sky has no battle effects, so the five envelopes can live in the
// 32 KiB effects bank. Strings, sparkle and basket still move freely.
enum { ENVELOPES=5 };
typedef struct {
    T3DVertPacked skin[ENVELOPES][64] __attribute__((aligned(16)));
    T3DMat4FP pose[ENVELOPES] __attribute__((aligned(16)));
    uint32_t magic;
} SkyCluster;
#if AIR_WIDE
_Static_assert(sizeof(SkyCluster)<=AIR_RELIEF_OFFSET,"balloons overlap the Fly relief cache");
#else
_Static_assert(sizeof(SkyCluster)<=STAGE_FX_BYTES,"balloon cache");
#endif
static const Color rubber[ENVELOPES]={0xf9283c,0x1ba1ed,0xffbd12,0x34bf83,0xec6292};

static void inflate(SkyCluster *cluster) {
    static const float profile[][2]={{0,-.71f},{.41f,-.35f},{.554f,.08f},{.402f,.453f},{0,.62f}};
    cluster->magic=0x49574642;
    for(int i=0;i<ENVELOPES;i++) {
        Color color=rubber[i];
        for(int b=0;b<4;b++) {
            float r=profile[b][0],j=profile[b+1][0];
            float y=profile[b][1],z=profile[b+1][1];
            for(int a=0;a<8;a++) {
                int n=(a+1)&7;
                int shine=(a==2 || a==3)?57:a<4?36:0;
                quad_vertices(cluster->skin[i]+(b*8+a)*2,0,0,1,1,
                    P(origin_x+dx[a]*j,z,origin_z+dz[a]*j),P(origin_x+dx[n]*j,z,origin_z+dz[n]*j),
                    P(origin_x+dx[n]*r,y,origin_z+dz[n]*r),P(origin_x+dx[a]*r,y,origin_z+dz[a]*r),
                    color_mix(color,0xfffff9,shine+15*b),shade(color,150+b*18+shine/2));
            }
        }
    }
    data_cache_hit_writeback(cluster->skin,sizeof(cluster->skin));
}
static void sky_balloons(BoardTilt t) {
    static const Pt offsets[ENVELOPES]={{0,3.51f,.12f},{-.89f,2.89f,.10f},{.87f,2.87f,.13f},
                                       {-.18f,2.93f,1.03f},{.19f,2.93f,-.85f}};
    SkyCluster *cluster=overworld_borrow(3,sizeof(SkyCluster));
    if(resident_ride!=RIDE_FLY || cluster->magic!=0x49574642)inflate(cluster);
    // Derive the local basis from the same roll and pitch as the gondola.
    T3DMat4FP basis;
    t3d_mat4fp_identity(&basis);
    for(int col=0;col<3;col++) {
        Pt d=deck(t,col==0,col==1,col==2);
        t3d_mat4fp_set_float(&basis,col,0,d.x-ax);
        t3d_mat4fp_set_float(&basis,col,1,d.y-ay);
        t3d_mat4fp_set_float(&basis,col,2,d.z-az);
    }
    for(int i=0;i<ENVELOPES;i++) {
        float k=game->mount.clock+i*1.9f;
        float u=offsets[i].x+.11f*wave_sin(k*1.97f),h=offsets[i].y+.095f*wave_sin(k*2.74f);
        float v=offsets[i].z-.86f*game->ride-.12f*wave_sin(k*2.43f);
        Pt base=P(u,h-.672f,v);
        spar(t,P(u*.34f,.42f,v*.32f),base,.016f,0x936341);
        spar(t,base,P(u,h-.802f,v),.066f,rubber[i]);
        Pt p=deck(t,u,h,v);
        cluster->pose[i]=basis;
        t3d_mat4fp_set_pos(cluster->pose+i,(float[]){(p.x-origin_x)*SCALE,p.y*SCALE,(p.z-origin_z)*SCALE});
        float x=p.x+sn*.483f,z=p.z+cs*.483f;
        gradient(P(x+.065f*cs,p.y+.39f,z-.065f*sn),P(x+.22f*cs,p.y+.34f,z-.22f*sn),
                 P(x+.25f*cs,p.y+.18f,z-.25f*sn),P(x+.17f*cs,p.y+.16f,z-.17f*sn),0xffffff,0xffefce);
    }
    submit();
    data_cache_hit_writeback(cluster->pose,sizeof(cluster->pose));
    t3d_matrix_push_pos(1);
    for(int i=0;i<ENVELOPES;i++) {
        t3d_matrix_set(cluster->pose+i,true);
        for(int j=0;j<2;j++) {
            t3d_vert_load(cluster->skin[i]+j*32,0,64);
            t3d_quad_draw_unindexed(0,16);
            t3d_tri_sync();
        }
    }
    t3d_matrix_pop(1);
}
static Pt harness(const Mount *m,Pt *feet,Saddle s) {
    Pt a=ride_seat(*feet,s,m->heading);
    ax=a.x;ay=a.y;az=a.z;ac=cosf(m->heading);as=sinf(m->heading);
    BoardTilt t=board_tilt(game);
    const Color brass=0xe7ac39;
    switch(m->rig) {
    case MOUNT_GLIDER:
        spar(t,P(-.69f,0,0),P(.69f,0,0),.066f,brass);
        for(int i=-1;i<=1;i+=2) {
            spar(t,P(0,0,0),P(i*.89f,-1.43f,0),.035f,brass);
            spar(t,P(i*.52f,-1.43f,0),P(0,-1.13f,-.91f),.023f,0xb07435);
            spar(t,P(i*.61f,-1.43f,0),P(i*.88f,-1.43f,0),.061f,0xca4122);
        }
        spar(t,P(-.77f,-1.43f,0),P(.77f,-1.43f,0),.047f,brass);
        return deck(t,0,-1.43f,0);
    case MOUNT_CARRY:
        for(int i=-1;i<=1;i+=2) {
            spar(t,P(i*.10f,0,0),P(i*.172f,-.36f,0),.028f,0xd1461c);
            spar(t,P(i*.172f,-.36f,0),P(i*.13f,-.483f,0),.031f,0x7f3927);
        }
        spar(t,P(-.15f,-.483f,0),P(.15f,-.483f,0),.041f,brass);
        return deck(t,.45f,-.483f,-.095f);
    case MOUNT_BALLOON: {
        // Fore and aft seats in a shared wicker gondola.
        for(int j=0;j<8;j++) {
            int k=(j+1)&7;
            float x=dx[j],z=dz[j],u=dx[k],v=dz[k];
            gradient(deck(t,x*.69f,.49f,z*1.04f),deck(t,u*.69f,.49f,v*1.04f),
                     deck(t,u*.53f,-.11f,v*.83f),deck(t,x*.53f,-.11f,z*.83f),
                     0xffc557,0x96502b);
            gradient(deck(t,x*.71f,.51f,z*1.06f),deck(t,u*.71f,.51f,v*1.06f),
                     deck(t,u*.71f,.413f,v*1.06f),deck(t,x*.71f,.413f,z*1.06f),0xffefb7,0xb34621);
            tri(deck(t,0,.072f,0),deck(t,x*.6f,.072f,z*.92f),deck(t,u*.6f,.072f,v*.92f),0x713628);
        }
        sky_balloons(t);
        *feet=deck(t,0,.267f,.49f);
        return deck(t,0,.361f,-.37f);
    }
    default:return a;
    }
}
