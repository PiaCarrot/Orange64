// A near upload spans two movement cells. At the edge of the glacier
// either half can be stone, a wall or a pit, even in the middle of a slide.
static inline void draw_near_cells(T3DVertPacked *mesh,int bits) {
    t3d_vert_load(mesh,0,6);
    if(bits==3)t3d_tri_draw_strip_and_sync(small_strip,6);
    else {
        int k=bits-1;
        t3d_tri_draw(k+3,k,k+4);
        t3d_tri_draw(k+4,k,k+1);
        t3d_tri_sync();
    }
}

static void ground_material(uint16_t *palette) {
    rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(0,0,0,TEX0)));
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_alphacompare(116);
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut(palette,0,256);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    page_width=0;
    rdpq_set_tile(TILE1,FMT_RGBA16,0,0,NULL);
}

// Trapped object centers come from the tile art in cave_details.inc.
enum { ICE_ORANGE=1, ICE_SLOWPOKE=2, ICE_BALL=4, ICE_SLOT=1 };
typedef struct {
    T3DVertPacked *mesh;
    const uint8_t *image;
    uint8_t cells,glaze;
} IceStrip;
typedef struct {
    float x1,z1,x2,z2,y,shear;
    uint8_t n,want,draw;
    // Twelve strips for Orange. Four in the narrow passage and at
    // most two by three over the ball, even if both are in view.
    IceStrip strip[12+4+6];
} IceMirror;

static bool ice_mirror_begin(IceMirror *m) {
    m->n=m->want=m->draw=0;
    if(game->area==NAVEL_1F) {
        if(in_view(SLOW_X,-.56f,SLOW_Z,2.f))m->want|=ICE_SLOWPOKE;
        if(in_view(BALL_X,-.30f,BALL_Z,.72f))m->want|=ICE_BALL;
    }
    if(game->costume!=ACT_ORANGE || game->portal<0 || game->sailing || game->mount.kind ||
       (!ice_moving(game) && shore_base(game->area,game->x,game->z)!='I'))return m->want!=0;
    // Project from the mirrored crown to the eye. At a steep angle a
    // small shear keeps the shoulders visible below the contact shadow.
    float x=game->x,z=game->z,y=field_height(x,z);
    if(eye_y<=y)return m->want!=0;
    float t=2.13f/(eye_y-y+2.13f);
    float shear=.237f*ease(st,.69f,.96f);
    float u=x+t*(eye_x-x)+(1-t)*2.13f*shear*sn;
    float v=z+t*(eye_z-z)+(1-t)*2.13f*shear*cs;
    // The footprint is less than six units on either axis. This bounds
    // the second pass to three columns of strips and four rows.
    m->x1=fmaxf(x-4,fminf(x,u))-.84f;
    m->z1=fmaxf(z-4,fminf(z,v))-.84f;
    m->x2=fminf(x+4,fmaxf(x,u))+.84f;
    m->z2=fminf(z+4,fmaxf(z,v))+.84f;
    m->want|=ICE_ORANGE;
    m->y=y;m->shear=shear;
    return true;
}

static int ice_reserve(IceMirror *m,int x,int z,T3DVertPacked *mesh,const uint8_t *image) {
    unsigned frozen=0;
    if((m->want&ICE_SLOWPOKE) && x==SLOW_X-2 && z>=SLOW_Z-4 && z<SLOW_Z+4)frozen=ICE_SLOWPOKE;
    if((m->want&ICE_BALL) && x+4>BALL_X-3 && x<BALL_X+3 && z>=BALL_Z-3 && z<BALL_Z+3)frozen=ICE_BALL;
    bool hero=(m->want&ICE_ORANGE) && x+4>m->x1 && x<m->x2 && z+2>m->z1 && z<m->z2;
    if(!frozen && !hero)return 0;
    int mask=0;
    for(int k=0;k<2;k++,x+=2)if((frozen || (x+2>m->x1 && x<m->x2)) &&
        shore_base(game->area,x,z)=='I' && ground_at(x,z)!='#')mask|=1<<k;
    if(mask) {
        assert(m->n<sizeof(m->strip)/sizeof(*m->strip));
        m->strip[m->n++]=(IceStrip){mesh,image,mask,frozen?123:152};
        m->draw|=frozen|(hero?ICE_ORANGE:0);
    }
    return mask;
}

static void ice_faces(const IceMirror *m,bool seal) {
    int glaze=0;
    for(int i=0;i<m->n;i++) {
        const IceStrip *s=m->strip+i;
        if(seal && glaze!=s->glaze) {
            glaze=s->glaze;
            rdpq_set_fog_color(light_rgba(light.fog,glaze));
        }
        ground_page(s->image,64);
        draw_near_cells(s->mesh,s->cells);
    }
}

static void ice_reflect_orange(const IceMirror *m) {
    static T3DMat4FP flip;
    float a=sn*m->shear,b=cs*m->shear,h=m->y*SCALE;
    T3DMat4 model={.m={{1,0,0,0},{a,-1,b,0},{0,0,1,0},{-a*h,2*h,-b*h,1}}};
    t3d_mat4_to_fixed_3x4(&flip,&model);
    data_cache_hit_writeback(&flip,sizeof(flip));
    t3d_matrix_push(&flip);
    actors_begin_reflection();
    light_ink(0xbadcec,0x16385b);
    actor_draw_step(game,ACT_ORANGE,game->x-origin_x,m->y+.021f,game->z-origin_z,
                    game->facing,false,true,true,0,STANCE_GROUND);
    t3d_matrix_pop(1);
}

static void frozen_slowpoke(void) {
    if(!monster_load_field(ICE_SLOT,BD_SLOWPOKE,false))return;
    // Rest the idle rig on a bank of ice with the muzzle tipped up
    // forty degrees. Keep the tail and both ears below the surface.
    float x=SLOW_X-.085f-origin_x,z=SLOW_Z+.67f-origin_z;
    float y=field_height(SLOW_X,SLOW_Z)-1.73f;
    T3DMat4 model={.m={{.939693f,0,.342020f,0},{.219846f,.766044f,-.604023f,0},
                       {-.262003f,.642788f,.719846f,0},{x*SCALE,y*SCALE,z*SCALE,1}}};
    T3DMat4FP *rest=scene_actor_vertices(4);
    t3d_mat4_to_fixed_3x4(rest,&model);
    data_cache_hit_writeback(rest,sizeof(*rest));
    t3d_matrix_push(rest);
    // Keep these matrices in the frame ring, outside every later
    // scenery and actor allocation. No extra staging buffer or fence.
    enum { BONES=4*90 };
    if(cursor+BONES+BATCH>RING) {rspq_wait();cursor=0;}
    monsters_begin(vtx+cursor/2,BONES);
    cursor+=BONES;
    monster_draw(ICE_SLOT,0,0,0,0,2.f,0);
    t3d_matrix_pop(1);
}

static void frozen_ball(float x,float y,float z);

static void ice_mirror_draw(const IceMirror *m,uint16_t *palette) {
    // Fill the reserved patches once without depth. Everywhere else the
    // opaque floor already clips the figures, including along pit rims.
    rdpq_mode_zbuf(true,false);
    ice_faces(m,false);
    rdpq_mode_zbuf(true,true);
    rdpq_mode_tlut(TLUT_NONE);
    if(m->draw&ICE_SLOWPOKE)frozen_slowpoke();
    if(m->draw&ICE_BALL)frozen_ball(BALL_X,field_height(BALL_X,BALL_Z)-.67f,BALL_Z);
    if(m->draw&ICE_ORANGE)ice_reflect_orange(m);
    // Put the very same texels back over the reflection and seal the
    // surface depth for scenery, footprints and actors above the ice.
    ground_material(palette);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
    ice_faces(m,true);
    rdpq_mode_blender(0);
    rdpq_set_fog_color(light_rgba(light.fog,255));
    light_ink(light.stone,light.ambient);
}
