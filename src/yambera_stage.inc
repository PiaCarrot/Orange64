// The valley has its own terrain, so it can be visited before the route
// leading to it exists. Reuse the field's texture queue and an inactive
// overworld page slot. Field models are managed in yambera_cast.inc.
typedef struct {int16_t x,y,z;uint8_t light,depth;} YamVertex;
typedef struct {
    uint32_t magic[4];
    uint16_t pages[YAM_PAGES*2048];
    YamVertex mesh[31][31];
} YamBank;
_Static_assert(sizeof(YamBank)<=STAGE_SIDE_BYTES,"Yambera must fit a single field slot");
static YamBank *yam_bank;
static inline unsigned yam_hash(int x,int z) {
    uint32_t n=(unsigned)x*214013u+(unsigned)z*2531011u+18659u;
    n=(n^(n>>15))*16807u;
    return n^(n>>16);
}
static inline float yam_sq(float x,float z) {return x*x+z*z;}
static bool yam_wet(int i,int j) {
    int b=yam_block(i,j);
    return b==0x39 || b==0x3a || (b>=0x52 && b<=0x5b) ||
           (j==10 && (i==22 || i==23)) || (j==25 && (i==12 || i==13));
}
static void yam_prepare(void) {
    static const uint32_t tag[4]={0x59414d31,0x0b01001e,0x00100020,0x8888fada};
    yam_bank=overworld_borrow(0,sizeof(YamBank));
    assert(yam_bank);
    yam_textures=yam_bank->pages;
    if(!memcmp(yam_bank->magic,tag,sizeof(tag)))return;
    _Static_assert(sizeof(yam_bank->pages)==65536,"Yambera atlas format");
    // The terrain mesh is still scratch until the following loop.
    overworld_yambera_art(yam_textures,sizeof(*yam_bank)-offsetof(YamBank,pages));
    // Read the 30x30 map once. The ridge depth test below reuses rows.
    uint32_t rocks[30]={0};
    for(int row=0;row<30;row++)for(int col=0;col<30;col++)
        if(yam_rock(col,row))rocks[row]|=1u<<col;
    for(int j=0;j<=30;j++)for(int i=0;i<=30;i++) {
        unsigned h=yam_hash(i,j);
        float x=i*4,z=j*4,y=yam_height(x,z);
        // One height per shared corner. The four cells around an exposed
        // edge stay attached to the path, then the ridge rises in tiers.
        int d=0;
        for(;d<5;d++) {
            // Samples outside the map repeat the nearest edge cell.
            int l=i-1-d<0?0:i-1-d,r=i+d>29?29:i+d;
            int a=j-1-d<0?0:j-1-d,b=j+d>29?29:j+d;
            uint32_t mask=(2u<<r)-(1u<<l);
            while(a<=b && (rocks[a]&mask)==mask)a++;
            if(a<=b)break;
        }
        int lum=237+(h&15);
        if(d && !(i>=12 && j<=8)) {
            float peak=1.8f*wave_sin(i*1.15f+j*.83f)+.84f*wave_sin(j*2.f);
            y+=2.1f+d*3.32f+peak+((h>>6)&7)*.24f;
            x+=((int)(h&15)-7)*.117f;
            z+=((int)((h>>12)&15)-7)*.121f;
            lum=188+((h>>18)&63);
        } else {
            uint32_t near=rocks[j?j-1:0]|rocks[j<30?j:29];
            if(near&(i?3u<<(i-1):1u))lum-=29;
        }
        yam_bank->mesh[j][i]=(YamVertex){(int)(x*64),(int)(y*64),(int)(z*64),lum,d};
    }
    memcpy(yam_bank->magic,tag,sizeof(tag));
}
static inline Pt yam_node(int i,int j) {
    const YamVertex *v=&yam_bank->mesh[j][i];
    return P(v->x*(1.f/64),v->y*(1.f/64),v->z*(1.f/64));
}
// Bake the static surfaces in spatial batches once per visit. These
// buffers live only during the visit. Every quad uses the standard
// material upload path, so window light still follows the RTC.
static const SeaShelf yam_spurs[]={
    // Under the western arch, on either side of the handholds
    {50,12,2,9,16},{56,12,2,11,13},{60,12,2,8,20},{63,12,2,6,8},
    {68,12,2,6,13},{71,12,2,8,16},{74,16,2,9,11},
    {78,16,2,9,17},{82,16,2,7,10},{85,16,2,10,18},{89,16,2,8,11},
    // Behind the walkable ledge, with gaps at both cave jambs
    {62,8,2,9,15},{66,8,2,10,10},{71,8,2,8,19},{74,8,2,7,10},
    {78,12,2,10,14},{82,12,2,8,9},{86,12,2,9,15},{89,12,2,8,9},
    {93,16,2,9,11},{97,16,2,11,14},{104,16,2,7,10},
    {94,20,2,9,16},{98,20,2,10,11},{101,20,2,8,18},
    {108,22,4,7,9},{108,25,4,6,12},{108,29,4,7,7}
};
enum { YAM_POOL=YAM_PAGES+1, YAM_SPURS=sizeof(yam_spurs)/sizeof(*yam_spurs),
       YAM_QUADS=2560+16*YAM_SPURS,YAM_GROUPS=824+YAM_SPURS,YAM_WATER=112 };
typedef struct {
    float x,y,z,r;
    uint16_t first;
    int16_t next;
    uint8_t count;
} YamGroup;
typedef struct {
    T3DVertPacked mesh[16];
    Pt at;
    float size;
} __attribute__((aligned(16))) YamWood;
typedef struct {
    T3DVertPacked faces[YAM_QUADS*2];
    T3DVertPacked canopy[5][16];
    Pt rim[YAM_SPURS][5],blossoms[9][16];
    Game rider;
    bool striking;
    float cast_width;
    YamGroup groups[YAM_GROUPS];
    int16_t first[YAM_POOL+1];
    struct { uint8_t i,j; bool deck; } pond[YAM_WATER];
    int groups_used,quads,wet,faded;
    struct {uint16_t id;uint8_t alpha;} fade[48];
    YamWood woods[];
} YamGeometry;
static YamGeometry *yam_geo;
static bool yam_baking;
static int yam_begin;
static YamGroup yam_region;

static void yam_cluster(float x,float y,float z,float r) {
    yam_region=(YamGroup){.x=x,.y=y,.z=z,.r=r};
    yam_begin=yam_geo->groups_used;
}
static T3DVertPacked *yam_vertices(int page) {
    YamGeometry *m=yam_geo;
    int g=m->first[page];
    if(g<yam_begin || m->groups[g].count==16 ||
       m->groups[g].first+m->groups[g].count!=m->quads) {
        assert(m->groups_used<YAM_GROUPS);
        int id=m->groups_used++;
        m->groups[id]=yam_region;
        m->groups[id].first=m->quads;
        m->groups[id].next=g;
        m->first[page]=id;
        g=id;
    }
    assert(m->quads<YAM_QUADS);
    m->groups[g].count++;
    return m->faces+2*m->quads++;
}
static inline void yam_face(int page,int u,Pt a,Pt b,Pt c,Pt d,Color top,Color foot) {
    if(yam_baking) {
        quad_vertices(yam_vertices(page),u,0,32,32,a,b,c,d,top,foot);
        return;
    }
    tex(YAM_BASE+page,u,0,32,32,a,b,c,d,top,foot);
}
static inline void yam_front(int pg,int u,float x,float y,float z,float w,float h,Color c) {
    yam_face(pg,u,P(x,y+h,z),P(x+w,y+h,z),P(x+w,y,z),P(x,y,z),c,c);
}
// The church doors sit three steps above the main street. Only use
// the steps for feet, leaving the ground mesh under the stairs intact.
static float yam_feet(float x,float z) {
    if(fabsf(x-68.f)<=1.84f && z>=39.5f && z<=41.19f) {
        int tread=z<=40.08f?4:z<=40.45f?3:z<=40.82f?2:1;
        return yam_height(68,40)+.18f*tread-.03f;
    }
    return yam_height(x,z);
}
static void yam_shadow(float x,float z,float w,float d,Color c) {
    float h=yam_feet(x,z);
    if(fabsf(h-yam_feet(x,z+d))<.026f && fabsf(h-yam_feet(x-w,z))<.026f)
        disc(x,h+.022f,z,w,d,c);
    else {
        Pt last=P(x+w,yam_feet(x+w,z)+.022f,z);
        for(int i=1;i<=8;i++) {
            float u=x+dx[i&7]*w,v=z+dz[i&7]*d;
            Pt p=P(u,yam_feet(u,v)+.022f,v);
            tri(P(x,h+.022f,z),last,p,c);
            last=p;
        }
    }
}
static bool yam_paved(int b) {
    return b==6 || b==0x4b || b==0x61 || (b>=0x16 && b<=0x18) || b==0x3f;
}

static void yam_basin(int i,int j,Pt a,Pt b,Pt c,Pt d) {
    int id=yam_geo->wet++;
    assert(id<YAM_WATER);
    bool deck=yam_block(i,j)==6;
    yam_geo->pond[id].i=i;
    yam_geo->pond[id].j=j;
    yam_geo->pond[id].deck=deck;
    Pt ab=a,bb=b,cb=c,db=d;
    ab.y=bb.y=cb.y=db.y=.17f;
    if(!deck) {
        Color deep=0xb3daec,rim=0xbafcea;
        bool n=!yam_wet(i,j-1),s=!yam_wet(i,j+1),w=!yam_wet(i-1,j),e=!yam_wet(i+1,j);
        yam_face(YAM_POOL,0,ab,bb,cb,db,n?rim:deep,s?rim:deep);
        if(n)yam_face(11,32,a,b,bb,ab,0xe5f89e,0x706957);
        if(s)yam_face(11,32,d,c,cb,db,0xe5f89e,0x706957);
        if(w)yam_face(11,32,a,d,db,ab,0xe5f89e,0x706957);
        if(e)yam_face(11,32,b,c,cb,bb,0xe5f89e,0x706957);
    } else yam_face(9,32,a,b,c,d,0xf6e4d1,0xffffff);
}

static void yam_rails(Pt a) {
    for(int k=0;k<2;k++) {
        float x=a.x,z=a.z+k*4;
        box(x,a.y-.47f,z-.08f,4,.46f,.16f,0x6a3824);
        box(x,a.y+.69f,z-.075f,4,.122f,.15f,0x8b512f);
        for(int q=0;q<2;q++)
            box(x+q*2+.11f,a.y-.55f,z-.12f,.24f,1.52f,.24f,0xae7345);
    }
}

#include "yambera_rocks.inc"
static void yam_bake_ground(void) {
    for(int r=0;r<30;r+=3)for(int k=0;k<30;k+=3) {
        yam_cluster(k*4+6,2,r*4+6,9.9f);
        for(int j=r;j<r+3;j++)for(int i=k;i<k+3;i++) {
            if(yam_wet(i,j)) {
                yam_region.y=2;yam_region.r=9.9f;
                yam_basin(i,j,yam_node(i,j),yam_node(i+1,j),yam_node(i+1,j+1),yam_node(i,j+1));
                continue;
            }
            int id=yam_block(i,j);
            bool rock=yam_rock(i,j);
            if(rock && i>=12 && j<8) {
                yam_region.y=9;yam_region.r=17.5f;
                for(int z=2*j;z<=2*j+1;z++)for(int x=2*i;x<=2*i+1;x++)yam_crag(x,z);
                continue;
            }
            Pt a=yam_node(i,j),b=yam_node(i+1,j),c=yam_node(i+1,j+1),d=yam_node(i,j+1);
            yam_region.y=rock?9:2;
            yam_region.r=rock?16:9.9f;
            if(rock) {
                yam_stone(a,b,c,d,false);
                continue;
            }
            const YamVertex *s=&yam_bank->mesh[j][i];
            int u=yam_paved(id)?32:0,pg=0;
            int l=s[0].light,r=s[1].light,t=yam_bank->mesh[j+1][i+1].light,f=yam_bank->mesh[j+1][i].light;
            Color color=id==5?0xace4ac:0xffffff;
            T3DVertPacked *v=yam_vertices(pg);
            put_corner(v,0,b,shade(color,r),(u+31)*32+8,8);
            put_corner(v,1,c,shade(color,t),(u+31)*32+8,31*32+8);
            put_corner(v,2,a,shade(color,l),u*32+8,8);
            put_corner(v,3,d,shade(color,f),u*32+8,31*32+8);
        }
    }
}

// Depth, edges and planks are immutable. Only submit rails and small
// moving highlights here. Traverse the actual pond, not the whole town.
static void yam_surface_water(void) {
    for(int k=0;k<yam_geo->wet;k++) {
        int i=yam_geo->pond[k].i,j=yam_geo->pond[k].j;
        float x=i*4+2,z=j*4+2;
        bool deck=yam_geo->pond[k].deck;
        if(!air_visible(x,.44f,z,3.4f,deck?66:27))continue;
        if(deck) {
            yam_rails(yam_node(i,j));
            continue;
        }
        float t=wave_sin(clock_s*1.68f+i*2.1f+j*1.7f);
        unsigned h=yam_hash(i,j);
        x+=-1.14f+(h&31)*.071f;z+=-1.62f+((h>>7)&63)*.049f;
        float w=.45f+.39f*t;
        quad(P(x-w,.19f,z),P(x,.19f,z-.043f),P(x+w,.19f,z),
             P(x-.18f,.19f,z+.06f),t>.61f?0xd0ffff:0x88dbdb);
    }
}
#include "yambera_gardens.inc"
#include "yambera_homes.inc"
#include "yambera_pond.inc"

static void yam_prebake(void) {
    if(yam_geo)return;
    size_t bytes=sizeof(*yam_geo)+yam_tree_count*sizeof(YamWood);
    if(ledge_room==WIDE_LEDGES && bytes<=WIDE_MESH_BYTES)
        yam_geo=(void *)bluff_mesh;
    else
        yam_geo=memalign(16,bytes);
    assert(yam_geo);
    yam_geo->groups_used=yam_geo->quads=yam_geo->wet=0;
    yam_geo->striking=false;
    for(int i=0;i<=YAM_POOL;i++)yam_geo->first[i]=-1;
    yam_baking=true;
    yam_bake_ground();
    yam_bake_spurs();
    yam_bake_canopy();
    yam_bake_reflection();
    yam_bake_greenery();
    yam_bake_roofs();
    yam_baking=false;
    data_cache_hit_writeback(yam_geo->faces,yam_geo->quads*64);
    data_cache_hit_writeback(yam_geo->woods,yam_tree_count*sizeof(YamWood));
}

void scene_yambera_leave(void) {
    // finish_display waited for the previous frame's DP interrupt.
    // A return through the title can resume the very same shore. Discard
    // both sets of cache tags even if the district number stays unchanged.
    if(yam_geo==(void *)bluff_mesh)clear_ledge_tags();
    else free(yam_geo);
    yam_geo=NULL;
    monsters_keep_field(0);
}

static void yam_draw_geometry(void) {
    submit();
    light_texture(true);
    rdpq_mode_filter(FILTER_BILINEAR);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    light_ink(light.stone,light.ambient);
    rdpq_mode_tlut(TLUT_NONE);
    rdpq_mode_alphacompare(0);
    for(int p=0;p<=YAM_PAGES;p++) {
        bool ready=false;
        for(int i=yam_geo->first[p];i>=0;i=yam_geo->groups[i].next) {
            YamGroup *b=&yam_geo->groups[i];
            if(!air_visible(b->x,b->y,b->z,b->r,76))continue;
            if(!ready && p==YAM_PAGES) {
                light_ink(light.stone,light.ambient);
                houses_upload_limestone();
                ready=true;
            } else if(!ready) {
                int day=p==1 && light.lamps>68?2:p;
                yam_ink(day);
                surface_t img=surface_make_linear(yam_textures+day*2048,FMT_RGBA16,64,32);
                rdpq_tex_upload(TILE0,&img,NULL);
                ready=true;
            }
            t3d_vert_load(yam_geo->faces+2*b->first,0,4*b->count);
            t3d_quad_draw_unindexed(0,b->count);
            t3d_tri_sync();
        }
    }
    rdpq_mode_tlut(TLUT_NONE);
    light_ink(light.leaf,light.leaf_shade);
    wood_material(GROVE_WOOD);
    yam_woods();
    atlas_end();
    light_ink(light.stone,light.ambient);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}
#include "yambera_partners.inc"
#include "yambera_cast.inc"
static void yam_camera(const Game *g,const Yambera *y,Pt partner,surface_t *f) {
    float x=y->x,z=y->z,yaw=y->yaw,tilt=y->tilt,d=y->distance,fov=54;
    float h=y->room?1.25f:yam_height(x,z)+1.22f;
    int speaker=y->speaker?y->speaker:y->look;
    float focus=y->focus*y->focus*(3-2*y->focus);
    if(y->room) {
        // Keep the edges of the room just inside the frame. When Orange
        // speaks to either neighbour or pet, bring everyone to eye level.
        bool upper=y->room==YAM_UPSTAIRS;
        x=fmaxf(4.7f,fminf(upper?11.3f:19.3f,x));
        z=fmaxf(2.5f,fminf(upper?8.f:11.9f,z));
        if(speaker && speaker<YAM_LANDMARKS && focus>.001f) {
            const YamSpot *s=yam_spots+speaker;
            bool pet=s->kind==YAM_PET;
            float t=focus,side=y->x>s->x?1:-1;
            x+=((s->x*.60f+y->x*.40f)-x)*t;
            z+=((s->z*.58f+y->z*.42f)-z)*t;
            h+=((pet?.63f:.93f)-h)*t;
            if(pet || s->kind==YAM_OWNER) {
                // Look across the pair from the unobstructed side of
                // the rug, including when Orange approached from behind.
                float dx=s->x-y->x,dz=s->z-y->z;
                float limit=dz>0?1.21f:.94f;
                float sideview=fmaxf(-limit,fminf(limit,atan2f(dz,fabsf(dx)+.16f)));
                float sign=dx<0?1:-1;
                if(!pet && fabsf(dx)<.6f) {
                    // Look from the gap beside the door. The pet is on
                    // the far side of the pair, above the dialogue panel.
                    sideview=dz>0?1.39f:1.19f;
                    sign=-1;
                    x+=.43f*t;
                    h-=.14f*t;
                }
                yaw=yam_turn(yaw,sign*sideview,t);
            } else yaw+=side*.47f*t;
            d+=((pet?4.42f:5.52f)-d)*t;
            tilt+=(.25f-tilt)*t;
        }
    } else if(y->view) {
        float shift=.21f*wave_sin(y->pan*.33f);
        if(y->view==1) {x=23;z=33;h=5;yaw=.84f+shift*.43f;tilt=.36f;d=39;}
        if(y->view==2) {x=69.6f;z=58;h=10.7f;yaw=.43f+shift;tilt=.208f;d=26.91f;}
        if(y->view==3) {x=68;z=39.2f;h=8.47f;yaw=.034f+shift*.54f;tilt=.158f;d=11.46f;fov=73;}
        if(y->view==4) {x=28.2f;z=23;h=8.89f;yaw=.103f+shift*.4f;tilt=.15f;d=9.74f;fov=82;}
        if(y->view==5) {x=18;z=39;h=6.78f;yaw=-.42f+shift*.65f;tilt=.19f;d=9.52f;fov=82;}
        if(y->view==6) {x=62;z=65;h=7.38f;yaw=.545f+shift*.58f;tilt=.262f;d=35.8f;}
        if(y->view==YAM_RIDGE_VIEW) {
            // Pan over the bridge from just beyond the tip of the ledge.
            // Keep the eye anchored here while the look target moves.
            float lift=ease(y->pan,0,3.7f);
            yaw=2.155f+.26f*wave_sin(y->pan*.269f);
            tilt=.231f+.021f*lift;d=30;fov=59;
            x=105.84f-sinf(yaw)*cosf(tilt)*d;
            z=30.42f-cosf(yaw)*cosf(tilt)*d;
            h=yam_height(107,29)+1.89f+3.87f*lift-sinf(tilt)*d;
        }
    } else if(y->fly<1) {
        float p=1-y->fly;
        p=p*p*(3-2*p);
        // Aim down the main street before descending. A straight line
        // from the rooftops to Orange runs through the last red gable.
        x+=(28-x)*p*p;z+=(36-z)*p*p;h+=(4.6f-h)*p;
        yaw+=(.89f-yaw)*p;tilt+=(.48f-tilt)*p+.72f*p*(1-p);d+=(45-d)*p;
    } else if(!y->room) {
        if(y->arm>0) {tilt=y->pitch;d=y->arm;}
        else yam_camera_clear(y,x,h,z,yaw,&tilt,&d);
        float ride=y->trip==YAM_BOARD?y->step:y->trip==YAM_DOCK?1-y->step:y->sailing;
        if(ride>0) {
            float k=yam_ride_mix(y);
            x+=(partner.x-x)*k;z+=(partner.z-z)*k;
            h+=(2.31f-h)*k;
            // Swing around the boarding leap. When riding toward the
            // camera, ease to one shoulder so Orange clears the long neck.
            float front=ease(cosf(y->facing-yaw),.55f,.98f);
            float side=y->trip?front:y->paddle;
            yaw+=k*1.19f*side+2.81f*k*(1-k)*(1-front);
            tilt+=k*fabsf(side)*fmaxf(0,.44f-tilt);
            d+=1.18f*k;
            yam_camera_clear(y,x,h,z,yaw,&tilt,&d);
        }
        if(y->trip==YAM_WEST || y->trip==YAM_EAST) {
            float k=ease(y->step,0,.23f)*(1-ease(y->step,.79f,1));
            float side=y->z0>y->z1?1:-1;
            float a=side>0?1.10f:-1.95f;
            x+=(y->x1-x)*k;z+=(y->z1+1.64f*side-z)*k;
            yaw+=atan2f(sinf(a-yaw),cosf(a-yaw))*k;
            tilt+=((side>0?.54f:.67f)-tilt)*k;d+=(6.37f-d)*k;
            yam_camera_clear(y,x,h,z,yaw,&tilt,&d);
        }
        if(y->trip==YAM_CLIMB) {
            float k=ease(y->step,0,.22f)*(1-ease(y->step,.78f,1));
            x+=(65.42f-x)*k;
            h+=(partner.y+.91f-h)*.37f*k;
            z+=(partner.z-z)*.36f*k;
            yaw+=atan2f(sinf(.52f-yaw),cosf(.52f-yaw))*k;
            tilt+=(.32f-tilt)*k;d+=(7.56f-d)*k;
            yam_camera_clear(y,x,h,z,yaw,&tilt,&d);
        }
        if(focus>.001f && speaker && speaker<YAM_LANDMARKS) {
            const YamSpot *s=yam_spots+speaker;
            float k=focus,sx,sz;
            yam_location(y,speaker,&sx,&sz);
            x+=(sx-x)*.4f*k;z+=(sz-z)*.4f*k;
            if(s->kind==YAM_TREE) {
                // The roots, bud and drifting petals stay above the dialogue.
                x+=(s->x-x)*k;z+=(s->z-z)*k;
                h+=(yam_height(s->x,s->z)+7.34f-h)*k;
                d+=(31.07f-d)*k;tilt+=(.163f-tilt)*k;
                yaw+=atan2f(sinf(-.1f-yaw),cosf(-.1f-yaw))*k;
            } else if(speaker==YAM_SLOWPOKE) {
                // Look back over the bank, with the tail reaching the water.
                x+=(59.14f-x)*k;z+=(97.22f-z)*k;
                h+=(1.54f-h)*k;
                yaw+=atan2f(sinf(2.82f-yaw),cosf(2.82f-yaw))*k;
                tilt+=(.21f-tilt)*k;d+=(4.83f-d)*k;
            } else if(s->kind==YAM_LOCAL) {
                // Swing to the nearer side of a head-on conversation.
                // A straight zoom would hide the speaker behind Orange.
                float u=sx-y->x,v=sz-y->z;
                float delta=atan2f(u,v)-yaw;
                float offset=atan2f(sinf(delta),cosf(delta));
                float turn=(offset>0?1:-1)*1.31f;
                if(fabsf(offset)>1.57f)turn*=1.4f;
                yaw+=(offset-turn)*k;
                d+=(4.87f-d)*k;
                h-=.36f*k;
                tilt+=(.244f-tilt)*k;
                yam_camera_clear(y,x,h,z,yaw,&tilt,&d);
            }
        }
    }
    if(!y->room && !y->view)yam_frame(y,g->time,&x,&h,&z,&yaw,&tilt,&d);
    begin_stage(g,f,P(x-origin_x,h,z-origin_z),yaw,tilt,d,fov,!y->room);
}
void scene_yambera(const Game *g,const Yambera *y,surface_t *frame) {
    sky_weather=NULL;
    light_update(g);
    LightSet outdoors=light;
    if(y->room && !full_daylight) {
        light.stone=0xffe3bf;light.ambient=0x0e080c;
        light.actor=0xffedd6;light.bounce=0x150c09;
    }
    monsters_enter_field();
    bool riding=y->sailing || y->trip==YAM_BOARD;
    bool cut=y->trip==YAM_WEST || y->trip==YAM_EAST;
    bool climbing=y->trip==YAM_CLIMB;
    unsigned cast_mask=yam_models(y);
    bool pet=y->room==YAM_DOWNSTAIRS && yam_at_home(y);
    bool pond=!y->room && !y->view && !yam_flock(y) && yam_sq(y->x-58,y->z-97)<20*20;
    monsters_keep_field(cast_mask|(riding || cut || climbing?4:0)|(pond || pet?2:0));
    yam_load_cast(y,cast_mask);
    if(riding || cut || climbing) {
        int species=climbing?BD_MACHOKE:cut?BD_SCYTHER:BD_LAPRAS_PARTNER;
        bool ok=monster_load_ride(species,false,0);
        assert(ok);
    }
    bool companion=(pet || pond) && monster_load_field(1,yam_companion(y),false);
    yam_prepare();
    yam_prebake();
    Pt hero=P(y->x,y->room?0:yam_feet(y->x,y->z),y->z);
    float facing=y->facing;
    bool flock=yam_flock(y);
    if(flock)yam_stand_back(g,y,&hero,&facing);
    yam_geo->cast_width=flock?4.8f*y->event.mix:0;
    Pt partner={0};
    HelperPose lead={0};
    if(climbing)partner=yam_climb_pose(g,y,&lead,&hero);
    if(cut)partner=yam_cut_pose(y,&hero);
    if(riding)partner=yam_water_point(y);
    yam_camera(g,y,partner,frame);
    plant_count=0;
    if(!y->room) {
        travel_fog(color_mix(light.fog,light.ridge,100),38,82);
        yam_draw_geometry();
        yam_pond(y,hero);
        yam_mountains();
        yam_surface_water();
        yam_town_homes();
        yam_garden(y);
        for(int i=1;i<YAM_LANDMARKS;i++) {
            const YamSpot *s=&yam_spots[i];
            if(!yam_here(y,i) || !s->role)continue;
            float x,z;
            yam_location(y,i,&x,&z);
            if(air_visible(x,yam_height(x,z)+1,z,1.4f,24))yam_shadow(x,z,.59f,.43f,0x796446);
        }
        yam_cast_draw(y,cast_mask,true);
        yam_owners(g,y,true);
        if(!riding)yam_shadow(hero.x,hero.z,.51f,.36f,0x766041);
        if(cut) {
            float k=yam_cut_power(y);
            if(k>.03f)yam_shadow(partner.x,partner.z,.73f*k,.48f*k,0x56713d);
        }
        if(climbing) {
            if(lead.scale>.04f)
                yam_shadow(lead.x,lead.z,.59f*lead.scale,.31f*lead.scale,0x625142);
            assist_rope(&yam_geo->rider,&lead);
        }
        if(riding)yam_wake(y,g,partner);
    } else yam_rooms(y);
    begin_models();
    draw_plants(false);
    rdpq_mode_fog(0);t3d_fog_set_enabled(false);
    rdpq_mode_alphacompare(0);
    if(!y->room && light.lamps>40)yam_lantern(y);
    if(cast_mask)yam_cast_draw(y,cast_mask,false);
    if(companion && (pet || air_visible(58,1.2f,97,1.6f,22))) {
        float x=pet?11:58,z=pet?yam_pet_z(y):97.11f;
        float turn=y->speaker==YAM_SLOWPOKE?y->focus:0;
        float hop=pet && z>13?fmaxf(0,.13f*sinf((z-13)*3.53f)):0;
        monster_draw(1,x-origin_x,pet?hop:yam_height(x,z),z-origin_z,
                     pet?-.72f:.25f+2.03f*turn,pet?.91f:1.24f,clock_s);
    }
    if(cut)yam_scyther(y,partner);
    else if(climbing)yam_machoke(&lead);
    else yam_geo->striking=false;
    if(riding)hero=yam_lapras(g,y,partner);
    if(y->trip==YAM_DROP)hero.y+=4*y->step*(1-y->step)*1.24f;
    actors_begin();
    yam_faces(y);
    yam_owners(g,y,false);
    for(int i=1;i<YAM_LANDMARKS;i++) {
        const YamSpot *s=yam_spots+i;
        if(!yam_here(y,i) || !s->role)continue;
        float x,z;
        const YamWalker *w=yam_location(y,i,&x,&z);
        float h=y->room?0:yam_height(x,z);
        if(!air_visible(x,h+.87f,z,1.4f,24))continue;
        bool talking=y->talking && y->look==i;
        static const float direction[]={0,3.14159f,-1.5708f,1.5708f};
        float a=w?direction[w->dir]:1.51f;
        if(y->speaker==i)a=yam_turn(a,atan2f(y->x-x,y->z-z),fminf(1,3.f*y->focus));
        int role=s->kind==YAM_OWNER?yam_owner_role(y->house==YAM_EMILY?YA_EMILY:YA_RALPH):s->role;
        if(role<0)role=actor_costume((unsigned)-role);
        actor_draw_step(g,role,x-origin_x,h,z-origin_z,a,talking,yam_sq(x-eye_x,z-eye_z)>169,
                        false,w && !talking?w->walk:0,STANCE_GROUND);
    }
    actor_draw(riding || climbing || flock?&yam_geo->rider:g,ACT_ORANGE,hero.x-origin_x,hero.y,
               hero.z-origin_z,facing,false,false);
    if(!y->room && yam_geo->faded)yam_foreground();
    finish_display();
    light=outdoors;
}
