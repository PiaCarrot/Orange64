// Connected islands. A single cache tag identifies one far page across
// every neighbor in the current view. Only a landing needs a second
// detailed window. Either memory size sees all three straits at once.
static void east_load(void) {
    east_rom=dfs_rom_addr("sight.bin");
    uint32_t header[4] __attribute__((aligned(16)));
    int size=dfs_rom_size("sight.bin");
    assert(east_rom && size>=16*(DIST_MORO-DIST_PINKAN+2));
    data_cache_hit_invalidate(header,sizeof(header));
    dma_read(header,east_rom+size-16*(DIST_MORO-field_district+2),sizeof(header));
    assert((header[0]==0x49575832 || header[0]==0x49575833) && !((header[1]|header[2]|header[3])&15) &&
           header[2]>=sizeof(east_view)-sizeof(east_view.patch) && header[2]<=sizeof(east_view) &&
           header[3] && header[3]<=EAST_ROOTS*sizeof(*east_roots) &&
           header[1]<=(unsigned)size &&
           header[2]+header[3]+16*(DIST_MORO-DIST_PINKAN+2)<=(unsigned)size-header[1]);
    peer_format(east_rom,header[0]==0x49575833);
    // Counts in each shore delimit both arrays. Skip their unused tails.
    pi_addr_t at=east_rom+header[1];
    data_cache_hit_invalidate(&east_view,header[2]);
    dma_read(&east_view,at,header[2]);
    data_cache_hit_invalidate(east_roots,header[3]);
    dma_read(east_roots,at+header[2],header[3]);
    if(ledge_room==LEDGE_CAP) {
        bluff_mesh=cliff_store->east.mesh;
        ledge_room=EAST_CAP;
    }
}

static bool east_in_range(const EastShore *s) {
    float x=eye_x-east_dx(field_district,s),z=eye_z-east_dz(field_district,s);
    float radius=field_limit*1.32f+16;
    return x>s->x0-radius && x<s->x1+radius && z>s->z0-radius && z<s->z1+radius;
}
static bool east_visible(void) {
    for(int k=0;k<EAST_NEIGHBORS;k++) {
        const EastShore *s=east_view.shore+k;
        if(s->district && east_in_range(s))return true;
    }
    return false;
}

// Water tiles extend past the local map. Translate just their samples
// through the same offsets as the ground. A dive trench touching the
// map edge then has a continuous depth gradient from both directions.
static bool east_shallows(int x,int z) {
    for(int k=0;k<EAST_NEIGHBORS;k++) {
        const EastShore *s=east_view.shore+k;
        if(!s->district)break;
        int u=x-east_dx(field_district,s),v=z-east_dz(field_district,s);
        if(u+8>=s->x0 && u<=s->x1 && v+8>=s->z0 && v<=s->z1)return true;
    }
    return false;
}
static char east_water(int x,int z,unsigned *deep) {
    for(int k=0;k<EAST_NEIGHBORS;k++) {
        const EastShore *s=east_view.shore+k;
        if(!s->district)break;
        int u=x-east_dx(field_district,s),v=z-east_dz(field_district,s);
        if(u<s->x0 || u>=s->x1 || v<s->z0 || v>=s->z1)continue;
        int id=shore_area(s->district,u,v);
        char t=shore_base(id,u,v);
        if(t==' ')continue;
        if(t=='i')*deep+=dive_patch(id,u,v);
        if(t=='i' || t=='j' || t=='w')return '~';
        if(t=='o')return 'r';
        if(t=='#') {
            const ShoreArea *m=shores+id;
            int block=m->blocks[((v-m->z)>>2)*(m->w>>2)+((u-m->x)>>2)];
            if(block<=0x27 && (id<ROUTE56_WEST || (block!=0x0d && block!=0x1f)))return 'o';
        }
        return t;
    }
    return ' ';
}

// Full facades for the closest lots on any visible bank. Sort once at
// switch time, keeping the shared house list within its resident capacity.
static int east_houses(void) {
    int room=BUILDING_MAX-building_count;
    if(room>BUILDING_MAX-BUILDING_COUNT)room=BUILDING_MAX-BUILDING_COUNT;
    float score[BUILDING_MAX-BUILDING_COUNT];
    int n=0;
    for(int k=0;k<EAST_NEIGHBORS;k++) {
        const EastShore *s=east_view.shore+k;
        if(!s->district)break;
        for(int j=s->first;j<s->past;j++) {
            const EastPatch *p=east_view.patch+j;
            for(int i=0;i<p->roots;i++) {
                const PeerRoot *r=east_roots+p->first+i;
                if(r->kind<EAST_BUILDING || (r->kind&EAST_CLOSE))continue;
                const Building *b=shore_building(s->district,r->kind-EAST_BUILDING);
                assert(b);
                int x=b->x+east_dx(field_district,s),z=b->z+east_dz(field_district,s);
                float limit=160*160;
                for(int a=ROUTE55;a<=MORO;a++) {
                    const ShoreArea *m=shores+a;
                    if(m->district!=field_district)continue;
                    float u=fmaxf(0,fmaxf(m->x-x-b->w,x-m->x-m->w));
                    float v=fmaxf(0,fmaxf(m->z-z-b->d,z-m->z-m->d));
                    limit=fminf(limit,u*u+v*v);
                }
                int at=0;
                while(at<n && score[at]<=limit)at++;
                if(at>=room)continue;
                if(n<room)n++;
                for(int ii=n-1;ii>at;ii--) {
                    neighbor_homes[ii]=neighbor_homes[ii-1];
                    score[ii]=score[ii-1];
                }
                score[at]=limit;
                NeighborHouse *h=neighbor_homes+at;
                h->lot=*b;
                h->lot.style=neighbor_style(s->district,b);
                h->lot.x=x;h->lot.z=z;
                h->ground=peer_height(r);
            }
        }
    }
    return n;
}

// Prefer the actual landing if Orange is on course for a crossing. The
// small bias on the current bank keeps the window stable while rotating
// at the Ovale / Grapefruit corner. Load only one new texture per frame.
static void east_prepare(void) {
    if(!neighbor_detail)return;
    float x,z;
    int landing=shore_landing(game,11*sinf(game->dir),11*cosf(game->dir),&x,&z);
    const EastShore *best=NULL;
    float score=64*64;
    for(int k=0;k<EAST_NEIGHBORS;k++) {
        const EastShore *s=east_view.shore+k;
        if(!s->district)break;
        if(landing>=0 && shores[landing].district==s->district) {best=s;break;}
        x=game->x-east_dx(field_district,s);
        z=game->z-east_dz(field_district,s);
        float u=fmaxf(0,fmaxf(s->x0-x,x-s->x1));
        float v=fmaxf(0,fmaxf(s->z0-z,z-s->z1));
        float d=u*u+v*v-(s==east_detail?36:0);
        if(d<score) {score=d;best=s;}
    }
    east_detail=best;
    if(!best)return;
    if(!overworld_focus(best->district)) {east_detail=NULL;return;}
    x=game->x-east_dx(field_district,best);
    z=game->z-east_dz(field_district,best);
    channel_left=(int)floorf((x-sn*4)/SECTOR+.5f)-WINDOW/2;
    channel_top=(int)floorf((z-cs*4)/SECTOR+.5f)-WINDOW/2;
    int budget=1;
    const uint16_t *pages=overworld_pages(true);
    static const uint8_t order[]={5,6,9,10,1,2,4,7,8,11,13,14,0,3,12,15};
    for(int i=0;budget && i<WINDOW*WINDOW;i++) {
        int u=channel_left+order[i]%WINDOW,v=channel_top+order[i]/WINDOW;
        if((unsigned)u>=COLS || (unsigned)v>=ROWS)continue;
        int id=pages[v*COLS+u];
        if(id)overworld_peer_image(u,v,id,&budget);
    }
}

// A single extra palette upload at Pinkan's pink berry forest. The new
// islands share a ramp. Remapping the current palette preserves weather,
// daylight and alpha without rewriting any of the streamed CI8 pixels.
static void east_palette(void) {
    const uint16_t *src=sky_weather?weather_ground():light_palette();
    uint16_t *lit=coast_index.islands.lit;
    for(int i=0;i<256;i++)lit[i]=src[east_view.lookup[i]];
    data_cache_hit_writeback(lit,512);
    rdpq_tex_upload_tlut(lit,0,256);
    rdpq_set_tile(TILE1,FMT_RGBA16,0,0,NULL);
    page_width=0;
}

static void east_terrain(void) {
    coast_index.islands.cuts=0;
    for(int k=0;k<EAST_NEIGHBORS;k++) {
        const EastShore *s=east_view.shore+k;
        if(!s->district || !east_in_range(s))continue;
        east_source=s;
        coast_dx=east_dx(field_district,s);
        coast_dz=east_dz(field_district,s);
        bool detailed=long_view() && s==east_detail && overworld_ground(true);
        bool change=s->palette;
        for(int j=s->first;j<s->past;j++) {
            const EastPatch *p=east_view.patch+j;
            int left=(p->cell&15)*2,top=(p->cell>>4)*2;
            if(!in_view(left*8+coast_dx+8,7,top*8+coast_dz+8,16.5f))continue;
            for(int i=0;i<4;i++) {
                unsigned code=p->page[i],page=east_image(code);
                if(!page)continue;
                int u=left+(i&1),v=top+(i>>1);
                if(!in_view(u*8+coast_dx+4,7,v*8+coast_dz+4,11.5f))continue;
                if(change) {east_palette();change=false;}
                opposite_vertices=east_rom+s->vertices+peer_stride*east_vertex(code);
                Sector far={u,v,east_page(s,page),false};
                FarMesh *mesh=far_mesh(&far);
                uint16_t splits=detailed?ground_splits(u*8,v*8):0;
                if(splits) {
                    unsigned n=coast_index.islands.cuts++;
                    assert(n<255);
                    coast_index.islands.split[n].x=u*8;
                    coast_index.islands.split[n].z=v*8;
                }
                if(detailed && (unsigned)(u-channel_left)<WINDOW && (unsigned)(v-channel_top)<WINDOW) {
                    int budget=0;
                    uint8_t *data=overworld_peer_image(u,v,page,&budget);
                    if(data) {peer_close(u,v,far.page,mesh->vertices,data,splits);continue;}
                }
                ground_page(mesh->image,32);
                if(splits) {
                    split_ground(mesh->vertices,u*8,v*8,false);
                    continue;
                }
                t3d_vert_load(mesh->vertices,0,26);
                t3d_tri_draw_strip_and_sync(ground_strip,40);
            }
        }
        if(detailed)overworld_ground(false);
    }
    east_source=NULL;
}

static void east_prop(const EastShore *s,const PeerRoot *p,int x,int z,bool wide) {
    if(p->kind&EAST_CLOSE)return; // prepare_woods owns these full meshes
    unsigned h=seed(p->x-WEST,p->z);
    float a=x+.5f,b=z+.5f,y=peer_height(p);
    float u=a-eye_x,v=b-eye_z,d=u*u+v*v;
    if(!p->kind) {
        if(d<(wide?76*76:55*55) && in_view(a,.9f,b,2))reef(x,z,h,d,false,0);
    } else if(p->kind>=EAST_BUILDING) {
        if(!in_view(x+4,y+2,z+3,12))return;
        if(wide)for(int i=0;i<neighbor_count;i++)
            if(neighbor_homes[i].lot.x==x && neighbor_homes[i].lot.z==z)return;
        const Building *lot=shore_building(s->district,p->kind-EAST_BUILDING);
        assert(lot);
        int kind=lot->style==CAVE_STYLE?7:lot->style==MART_STYLE?6:
                 lot->style==CENTER_STYLE?5:lot->style==HOME_STYLE?4:3;
        coast_roof(x,y,z,kind);
    } else if(d<(wide?119*119:66*66) && in_view(a,y+3,b,4.5f)) {
        if(p->kind==EAST_PALM) {
            float swap=35.f+(h>>26&7);
            if(!wide || d>swap*swap || !coast_palm(a,y,b,h))shore_palm(a,y,b,h,NULL);
        } else {
            int grove=p->kind-EAST_TREE;
            float scale=.91f+.041f*(h%11);
            if(snow_belt(s->district,p->x,p->z)) {
                fir_silhouette(a,y,b,scale,(h>>11)&1);
                return;
            }
            bool pink=grove==GROVE_PINK || grove==GROVE_BLUSH;
            crown_quad(grove==GROVE_BAMBOO?CANE_LINE:pink?PINK_LINE:TREELINE,
                       pink?grove==GROVE_PINK:(h>>11)&1,a,b,y+5.57f*scale,y-.43f*scale,
                       2.64f*scale,0xfaffbf,0xe1e7ce);
        }
    }
}

static void east_scenery(void) {
    bool wide=long_view();
    for(int k=0;k<EAST_NEIGHBORS;k++) {
        const EastShore *s=east_view.shore+k;
        if(!s->district || !east_in_range(s))continue;
        int x=east_dx(field_district,s),z=east_dz(field_district,s);
        for(int j=s->first;j<s->past;j++) {
            const EastPatch *p=east_view.patch+j;
            int a=(p->cell&15)*16,b=(p->cell>>4)*16;
            if(!p->roots || !in_view(x+a+8,9,z+b+8,23))continue;
            for(int i=0;i<p->roots;i++) {
                const PeerRoot *r=east_roots+p->first+i;
                east_prop(s,r,x+r->x,z+r->z,wide);
            }
        }
    }
}

// Split squares have two perfectly valid heights at one edge. Close the
// exposed rock between them on the approaching shore too. Scan only the
// split bits in visible sectors, drawing a shared edge exactly once.
static void east_terraces(const EastShore *s) {
    static const int order[]={0,1,3,2,0};
    static const int du[]={0,2,0,-2},dv[]={-2,0,2,0};
    bool ice=s->district==DIST_NAVEL;
    // The earlier ground pass has already tested each sector against
    // the same camera, including the ones with a nearby texture.
    for(unsigned j=0;j<coast_index.islands.cuts;j++) {
        int u=coast_index.islands.split[j].x,v=coast_index.islands.split[j].z;
        unsigned mask=ground_splits(u,v);
        for(;mask;mask&=mask-1) {
            int bit=__builtin_ctz(mask);
            int x=u+2*(bit&3),z=v+2*(bit>>2);
            for(int side=0;side<4;side++) {
                int tx=x+du[side],tz=z+dv[side];
                if((unsigned)tx>=WIDTH || (unsigned)tz>=HEIGHT)continue;
                if(side>=2 && ground_cut(tx,tz))continue;
                int a=order[side],b=order[side+1],flip=side&1?1:2;
                float h=ground_corner(x,z,a),k=ground_corner(x,z,b);
                float l=ground_corner(tx,tz,a^flip),m=ground_corner(tx,tz,b^flip);
                if(h==l && k==m)continue;
                Pt tl=P(x+coast_dx+2*(a&1),h,z+coast_dz+(a&2));
                Pt tr=P(x+coast_dx+2*(b&1),k,z+coast_dz+(b&2));
                Pt bl=P(tl.x,l,tl.z),br=P(tr.x,m,tr.z);
                Color hi=ice?0xd6f7ff:0xc5d98f,lo=ice?0x44669c:0x876666;
                int t=seed(x,z)&31;
                if(h+k>=l+m)tex(14,t,0,17,31,tl,tr,br,bl,hi,lo);
                else tex(14,t,0,17,31,br,bl,tl,tr,hi,lo);
            }
        }
    }
}
