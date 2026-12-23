// The sea connections in North don't have a gate or loading screen.
// The far bank only needs an index, not a second field. Heights for a
// visible sector ride into the normal far mesh cache on a cache miss.
typedef struct {
    uint16_t page[COLS*ROWS+1],row[ROWS+1];
    uint8_t pad[8];
    PeerRoot root[512];
} PeerView;
static PeerView opposite_view __attribute__((aligned(16)));
static pi_addr_t opposite_vertices;
_Static_assert(sizeof(PeerView)==3680,"tools/shore_views.py index");

static void peer_load(void) {
    if(local_edges) {
        local_edges=NULL;
        bluff_mesh=cliff_store.all;
        ledge_room=LEDGE_CAP;
    }
    if(field_district>DIST_TANGELO)return;
    pi_addr_t base=dfs_rom_addr("sight.bin");
    uint32_t header[4] __attribute__((aligned(16)));
    assert(base);
    data_cache_hit_invalidate(header,sizeof(header));
    dma_read(header,base,sizeof(header));
    assert(header[0]==0x49575631 && header[3]==sizeof(opposite_view));
    pi_addr_t index=base+header[2-field_district];
    data_cache_hit_invalidate(&opposite_view,sizeof(opposite_view));
    dma_read(&opposite_view,index,sizeof(opposite_view));
    opposite_vertices=index+sizeof(opposite_view);
    load_edges(base,neighbor_detail!=NULL);
}

static inline bool peer_visible(void) {
    float reach=field_limit-FAR_DRAW;
    if(field_district==DIST_VALENCIA)return eye_z<146+reach && eye_x<185+reach;
    return field_district==DIST_TANGELO && eye_z>42-reach && eye_x>34-reach;
}

// GBC has a one-block difference between the two connection offsets.
// Spread the difference across the unwalkable corner of the inlet. A
// shared vertex (including the edge of a page) always projects the same.
static inline int peer_x(int x) {return x+(field_district?64:-64);}
static int channel_z(int x,int z,bool into_tangelo) {
    if(into_tangelo) {
        int t=z-(x-48)+6;
        return z+116+(t<=0?0:t>=12?4:(t+1)/3);
    }
    int t=z-x+2;
    return z-116-(t<=0?0:t>=16?4:(t+2)/4);
}
// The shared camera bias matches the offset of the nearer exit. Bend
// only the image of the other shore so that the fog line, water, cliffs
// and trees line up from both directions, even looking along an edge.
static float channel_bend;
static inline int packed_channel(int x,int z,bool into_tangelo) {
    if(banks_detail)return z+(into_tangelo?116:-116);
    return channel_z(x,z,into_tangelo);
}
static inline int peer_z(int x,int z) {
    return packed_channel(x,z,field_district==DIST_TANGELO);
}

// Expanded hardware keeps both windows in their own district space.
// During a crossing the palette and camera origin change, but neither
// window needs to rebuild its vertices. Base hardware has one window.
static NearMesh *detail_slot(int x,int z,bool peer) {
    bool other=banks_detail && field_district==DIST_TANGELO?!peer:peer;
    NearMesh (*bank)[WINDOW]=other?neighbor_detail:geometry.field.detailed;
    return &bank[z&(WINDOW-1)][x&(WINDOW-1)];
}
// Keep the same buildings on screen when the west beach comes into
// view from North. sight.bin supplies their anchors in Tangelo space.
static int neighbor_count;
static void district_houses(void) {
    int n=0;
    if(neighbor_homes && field_district==DIST_VALENCIA) {
        static const uint8_t styles[]={BEACH_STYLE,HOME_STYLE,CENTER_STYLE,MART_STYLE,CAVE_STYLE};
        for(int i=0;i<opposite_view.row[ROWS];i++) {
            const PeerRoot *p=opposite_view.root+i;
            if(p->kind<3)continue;
            assert(p->kind-3<(int)sizeof(styles) && n<BUILDING_MAX-building_count);
            neighbor_homes[n++]=(NeighborHouse){
                .lot={.x=peer_x(p->x),.z=peer_z(p->x,p->z),.style=styles[p->kind-3]},
                .ground=p->y*(1.f/32)
            };
        }
    }
    neighbor_count=houses_refresh(neighbor_homes,n);
}

static void peer_vertices(const Sector *s,T3DVertPacked *dst) {
    union {GroundSample pt[25];uint8_t bytes[112];} v __attribute__((aligned(16)));
    unsigned index=s->page-COLS*ROWS-1;
    data_cache_hit_invalidate(&v,sizeof(v));
    dma_read(&v,opposite_vertices+112*index,sizeof(v));
    for(int j=0,n=0;j<=8;j+=2)for(int i=0;i<=8;i+=2,n++) {
        int x=s->x*8+i,z=s->z*8+j;
        GroundSample pt=v.pt[n];
        int d=pt.detail;
        int16_t *pos=t3d_vertbuffer_get_pos(dst,n);
        pos[0]=((banks_detail?x:peer_x(x))-origin_x)*SCALE+((d&16)?80:0)-((d&32)?80:0);
        pos[1]=pt.elevation;
        pos[2]=((banks_detail?z:peer_z(x,z))-origin_z)*SCALE+((d&64)?80:0)-((d&128)?80:0);
        *t3d_vertbuffer_get_color(dst,n)=((pt.brightness*0x010101u+(d&15))<<8)|255;
        int16_t *uv=t3d_vertbuffer_get_uv(dst,n);
        uv[0]=12+121*i;uv[1]=4+123*j;
    }
    data_cache_hit_writeback(dst,26*16);
}

static FarMesh *far_mesh(const Sector *s);
static inline void ground_page(const uint8_t *data,int w);
// On the smaller system, spend idle slots on the location where Orange
// would step ashore. These pages stay in the same buffer across the seam.
static void approach_bank(void) {
    if(game->area!=NORTH && game->area!=TANGELO && game->area!=ROUTE51)return;
    float x,z;
    if(shore_landing(game,11*sinf(game->dir),11*cosf(game->dir),&x,&z)<0)return;
    int left=(int)floorf((x-sn*4)/SECTOR+.5f)-WINDOW/2;
    int top=(int)floorf((z-cs*4)/SECTOR+.5f)-WINDOW/2;
    overworld_approach(opposite_view.page,left,top);
}

// Mirror the active 4x4 window across the channel. The first pass
// warms at most one compressed page per frame, before RSP submission.
// Drawing then uses only the tags already present, never reusing a
// slot while a queued texture transfer can still reference it.
static int channel_left,channel_top;
static void peer_prepare(void) {
    int x=(int)game->x,z=(int)game->z;
    if(banks_detail) {
        float west=field_district?112-game->x:game->z;
        float north=field_district?120-game->z:game->x-WEST;
        float sign=field_district?1:-1;
        float amount=north<=0?1:west<=0?0:ease(west/(west+north),.18f,.82f);
        channel_bend=4*sign*amount;
        t3d_mat4fp_set_pos(banks_detail->shift,(float[]){64*sign*SCALE,0,(116*sign+channel_bend)*SCALE});
        data_cache_hit_writeback(banks_detail->shift,sizeof(*banks_detail->shift));
    }
    float next_x=game->x+(field_district?-64:64);
    float next_z=game->z+channel_z(x,z,!field_district)-z;
    if(banks_detail)next_z=game->z+(field_district?-116:116)-channel_bend;
    // Aim at the landing point before the half-stride across an edge
    // can round the window onto an unprepared fourth column or row.
    if(game->area==NORTH) {
        if(game->x<WEST+4 && game->z>4)next_x=111.42f;
        if(game->z<4 && game->x>WEST+4)next_z=115.42f;
    }
    if(game->area==TANGELO && game->x>108)next_x=WEST+.58f;
    if(game->area==ROUTE51 && game->z>112)next_z=.58f;
    channel_left=(int)floorf((next_x-sn*4)/SECTOR+.5f)-WINDOW/2;
    channel_top=(int)floorf((next_z-cs*4)/SECTOR+.5f)-WINDOW/2;
    int budget=1;
    for(int v=channel_top;budget && v<channel_top+WINDOW;v++) {
        if((unsigned)v>=ROWS)continue;
        for(int u=channel_left;budget && u<channel_left+WINDOW;u++) {
            if((unsigned)u>=COLS)continue;
            int id=opposite_view.page[v*COLS+u];
            if(id)overworld_peer_image(u,v,id,&budget);
        }
    }
}

static void peer_close(int u,int v,int page,T3DVertPacked *vertices,uint8_t *data) {
    NearMesh *near=detail_slot(u,v,true);
    if(near->page!=page) {
        // Reuse the same shoreline vertices as the far mesh.
        for(int j=0;j<8;j++) {
            T3DVertPacked *dst=near->vertices[j];
            int start=(j&1)*2+(j>>1)*5;
            for(int k=0;k<6;k++) {
                int source=start+k+(k<3?0:2);
                memcpy(t3d_vertbuffer_get_pos(dst,k),t3d_vertbuffer_get_pos(vertices,source),6);
                *t3d_vertbuffer_get_color(dst,k)=*t3d_vertbuffer_get_color(vertices,source);
                int16_t *uv=t3d_vertbuffer_get_uv(dst,k);
                uv[0]=48+960*(k%3);uv[1]=16+960*(k/3);
            }
        }
        near->page=page;
        data_cache_hit_writeback(near->vertices,sizeof(near->vertices));
    }
    for(int j=0;j<8;j++) {
        int x=8*u+4*(j&1)+2,z=8*v+2*(j>>1)+1;
        float y=t3d_vertbuffer_get_pos(near->vertices[j],1)[1]*(1.f/SCALE);
        if(!in_view(peer_x(x),y,peer_z(x,z)+channel_bend,3.32f))continue;
        ground_page(data+2048*j,64);
        t3d_vert_load(near->vertices[j],0,6);
        t3d_tri_draw_strip_and_sync(small_strip,6);
    }
}

static void peer_terrain(void) {
    OverworldStep area;
    if(banks_detail) {
        // Wide views already placed shift[0] for the ledges. Other
        // cameras have no bend, including the view behind the title.
        if(!long_view()) {
            float side=field_district?SCALE:-SCALE;
            t3d_mat4fp_set_pos(banks_detail->shift,(float[]){64*side,0,116*side});
            data_cache_hit_writeback(banks_detail->shift,sizeof(*banks_detail->shift));
        }
        t3d_matrix_push(banks_detail->shift);
    }
    float x=eye_x+(field_district?-64:64),z=eye_z+(field_district?-118:118);
    overworld_start(&area,x,z,sn,cs,field_limit+10,(field_limit+5)*ASPECT*VIEW_TAN+10);
    OverworldSlice row;
    do {
        row=overworld_step(&area);
        int v=row.y;
        for(int u=row.min_x;u<row.max_x;u++) {
            int page=opposite_view.page[v*COLS+u];
            if(!page)continue;
            int a=u*8+4,b=v*8+4;
            if(!in_view(peer_x(a),2,peer_z(a,b)+channel_bend,8.6f))continue;
            if(long_view() && banks_detail) {
                int offset=abs(peer_z(a,b)-b)-116;
                assert((unsigned)offset<=4 && banks_detail->count<COLS*ROWS);
                float dx=peer_x(a)-eye_x,dz=peer_z(a,b)+channel_bend-eye_z;
                int i=banks_detail->count++;
                banks_detail->view[i]=(typeof(*banks_detail->view)){u,v,offset,dx*dx+dz*dz<=54*54};
            }
            Sector far={u,v,page+COLS*ROWS,false};
            FarMesh *mesh=far_mesh(&far);
            if(long_view() && (unsigned)(u-channel_left)<WINDOW && (unsigned)(v-channel_top)<WINDOW) {
                int budget=0;
                uint8_t *data=overworld_peer_image(u,v,page,&budget);
                if(data) {peer_close(u,v,page,mesh->vertices,data);continue;}
            }
            ground_page(mesh->image,32);
            t3d_vert_load(mesh->vertices,0,26);
            t3d_tri_draw_strip_and_sync(ground_strip,40);
        }
    } while(row.has_more);
    if(banks_detail)t3d_matrix_pop(1);
}

static void shore_palm(float x,float y,float z,unsigned h,Fronds *cache) {
    float k=.85f+.041f*(h%9);
    float u=x+((int)(h>>8&31)-15)*.045f,v=z+((int)(h>>14&31)-15)*.038f;
    float a=.21f*cs,b=-.21f*sn,t=y+4.13f*k;
    tex(7,32,1,30,30,P(u-a,t,v-b),P(u+a,t,v+b),
        P(x+1.42f*a,y-.22f,z+1.42f*b),P(x-1.42f*a,y-.22f,z-1.42f*b),0xffefc3,0x8c755b);
    // The silhouette of the trunk follows the camera. Its four fronds
    // never change at this distance, so retain their world positions.
    // The common camera shift near the two channels can change Z
    // while both shores remain loaded. Rebuild only the affected tree.
    bool fresh=!cache || cache->owner!=field_district+1 || cache->z!=z;
    for(int i=0;i<8;i+=2) {
        T3DVertPacked *q=next_quad(12);
        if(!fresh) {memcpy(q,cache->leaves+i,64);continue;}
        float r=dx[i]*k,s=dz[i]*k;
        float l=2.58f;
        quad_vertices(q,32,0,32,32,P(u+.6f*s,t+.44f*k,v-.6f*r),P(u-.6f*s,t+.44f*k,v+.6f*r),
            P(u+l*r-.6f*s,t-.93f*k,v+l*s+.6f*r),P(u+l*r+.6f*s,t-.93f*k,v+l*s-.6f*r),
            0xe5ffbe,0x9cb490);
        if(cache)memcpy(cache->leaves+i,q,64);
    }
    if(cache && fresh) {cache->owner=field_district+1;cache->z=z;}
}

// Only roof slopes, deep eaves, the plaster and the blue window stripe
// survive at this distance. The full facade takes over across the channel.
static void coast_roof(float x,float y,float z,int kind) {
    float w=kind>=5?7:6,d=kind>=5?6:kind==4?5:4;
    if(kind==7) {gem(x+3,y-.4f,z+2,4,5,3,0x917666);return;}
    float h=kind>=5?3.98f:3.37f;
    box(x,y-.6f,z,w,h+.6f,d,kind>=5?0xffedd1:0xf7dfaf);
    box(x-.08f,y+1,z-.06f,w+.16f,1.21f,d+.12f,0x5c869b);
    Color tile=kind==6?0x4b86ae:kind==5?0xcd4c46:kind==4?0xb4534b:0xeb9b56;
    Pt top=P(x+w*.5f,y+h+2.2f,z+d*.5f);
    Pt edge[]={P(x-.45f,y+h,z-.48f),P(x+w+.45f,y+h,z-.48f),
               P(x+w+.45f,y+h,z+d+.48f),P(x-.45f,y+h,z+d+.48f)};
    for(int i=0;i<4;i++)tri(edge[i],edge[(i+1)&3],top,shade(tile,(int[]){164,201,248,209}[i]));
}

static bool peer_crown(const PeerRoot *p) {
    if(p->kind!=1)return false;
    // Reuse the room left in the current tree list. North and Tangelo
    // occupy complementary portions of their respective grids.
    if(field_district)return p->x<=112 && p->z<100 && (p->x<76 || p->z<28);
    return p->x>=84 && p->z>=88;
}
static unsigned coast_count;
static bool coast_palm(float x,float y,float z,unsigned seed);
// The distant bank is seen in many more views with an Expansion Pak.
// Index its scattered trees, palms and rocks once. Omit the trees that
// are already in prepare_woods' close list. The compact index on 4 MiB
// continues to work a row at a time.
static void group_bank(void) {
    if(!banks_detail || field_district>DIST_TANGELO)return;
    BankGrid *grid=&banks_detail->grid[field_district];
    if(grid->ready)return;
    unsigned base=opposite_view.row[ROWS];
    const PeerFringe *outer=&banks_detail->fringe;
    unsigned total=base+(field_district==DIST_VALENCIA?outer->row[ROWS]:0);
    assert(total<=sizeof(grid->root)/sizeof(*grid->root));
    unsigned palms=0;
    for(unsigned i=total;i--;) {
        const PeerRoot *p=i<base?opposite_view.root+i:outer->root+(i-base);
        if(peer_crown(p))continue;
        assert(p->x<WIDTH && p->z<HEIGHT);
        uint16_t *cell=&grid->head[p->z>>4][p->x>>4];
        unsigned frond=p->kind==2?++palms:0;
        assert(frond<=SCENERY_PALMS);
        grid->root[i]=(BankRoot){*p,seed(p->x-WEST,p->z),*cell,frond};
        *cell=i+1;
    }
    grid->ready=true;
}

static void bank_prop(const PeerRoot *p,int u,int v,unsigned h,bool wide,Fronds *cache) {
    float x=u+.5f,z=v+.5f+channel_bend,y=p->y*(1.f/32);
    float fx=x-eye_x,fz=z-eye_z,d=fx*fx+fz*fz;
    if(!p->kind) {
        if(d<(wide?76*76:55*55) && in_view(x,.9f,z,2))reef(u,v,h,d,false,channel_bend);
    } else if(p->kind>=3) {
        if((!neighbor_count || !wide) && in_view(x+3,y+2,z+3,7.7f))coast_roof(u,y,v,p->kind);
    } else if(d<(wide?119*119:66*66) && in_view(x,y+3,z,4.5f)) {
        if(p->kind==2) {
            float swap=35.f+(h>>26&7);
            if(!wide || d>swap*swap || !coast_palm(x,y,z,h))shore_palm(x,y,z,h,cache);
        } else if((!wide || !banks_detail) && peer_crown(p)) {
            if(d<28*28) {
                float a=1.65f*cs,b=-1.65f*sn;
                tex(TROPICAL,32,0,32,32,P(x-a,y+1.31f,z-b),P(x+a,y+1.31f,z+b),
                    P(x+a,y-.42f,z+b),P(x-a,y-.42f,z-b),0xe6feb2,0x638d78);
            }
        } else {
            float k=.91f+.041f*(h%11);
            crown_quad(TREELINE,(h>>11)&1,x,z,y+5.57f*k,y-.43f*k,2.64f*k,0xfaffbf,0xe1e7ce);
        }
    }
}

static void peer_scenery(void) {
    bool wide=long_view();
    if(wide && banks_detail) {
        BankGrid *grid=&banks_detail->grid[field_district];
        int tx=field_district?64:-64,tz=field_district?116:-116;
        // An enclosing radius covers the far corner, the tallest tree,
        // and (during the approach to town) the raised roof overhang.
        float reach=neighbor_count?18:24;
        for(int j=0;j<GROVE_H;j++) {
            float z=j*16+8+tz+channel_bend;
            for(int i=0;i<GROVE_W;i++) {
                unsigned n=grid->head[j][i];
                if(!n || !in_view(i*16+8+tx,5.5f,z,reach))continue;
                do {
                    const BankRoot *r=grid->root+n-1;
                    bank_prop(&r->p,r->p.x+tx,r->p.z+tz,r->seed,true,
                              r->frond?grid->palms+r->frond-1:NULL);
                    n=r->next;
                } while(n);
            }
        }
        return;
    }
    int center=(int)eye_z+(field_district?-118:118);
    int radius=wide?121:75;
    int start=center-radius,end=center+radius+1;
    if(start>=HEIGHT || end<0)return;
    int first=start<0?0:start>>3,last=end>=HEIGHT?ROWS:1+(end>>3);
    for(int i=opposite_view.row[first];i<opposite_view.row[last];i++) {
        const PeerRoot *p=opposite_view.root+i;
        bank_prop(p,peer_x(p->x),peer_z(p->x,p->z),seed(p->x-WEST,p->z),wide,NULL);
    }
}
