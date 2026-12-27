// Keep the pond open in the depth buffer until the masonry, grass and
// decking are in place. Only the gaps between the banks see the inverted
// scenery. The water then writes its own depth, including under the wake.
static void yam_bake_reflection(void) {
    static const uint8_t tiers[]={0,1,3,5,6,8};
    static const Color tone[]={0x912c4c,0xc72765,0xf54277,0xff7997,0xffe0f4,0xffffff};
    float y=yam_height(70,58);
    for(int i=0;i<5;i++)for(int j=0;j<8;j++) {
        Pt *top=yam_geo->blossoms[tiers[i+1]];
        Pt *low=yam_geo->blossoms[tiers[i]];
        int a=2*j,b=(a+2)&15;
        Pt p=top[a],q=top[b],r=low[b],s=low[a];
        p.y+=y;q.y+=y;r.y+=y;s.y+=y;
        quad_vertices(yam_geo->canopy[i]+2*j,(j&1)*32,0,32,32,
                      p,q,r,s,tone[i+1],tone[i]);
    }
    data_cache_hit_writeback(yam_geo->canopy,sizeof(yam_geo->canopy));
}

// Project a reflected sample onto the surface. Reject objects whose image
// would fall entirely under dry ground, including on the two bridges.
static bool yam_in_water(float x,float y,float z) {
    float t=(y-.17f)/(eye_y+y-.34f);
    float u=x+(eye_x-x)*t,v=z+(eye_z-z)*t;
    if(u<20 || u>=100 || v<20 || v>=112 || !air_visible(u,.17f,v,2.6f,54))return false;
    int i=(int)(u*.25f),j=(int)(v*.25f);
    return yam_wet(i,j) && yam_block(i,j)!=6;
}

static void yam_reflect(const Yambera *y,Pt hero) {
    // An actual second camera would cost a framebuffer. The extra matrix
    // uses the live eye and doubles the distance to the .17 water plane.
    // Tint the very top of the open water without sealing its depth.
    // A deep horizontal sky card would leave a line at the far bank.
    rdpq_mode_zbuf(true,false);
    gradient(P(18,.12f,18),P(102,.12f,18),P(102,.12f,114),P(18,.12f,114),0x66abdc,0x9ed7ec);
    submit();
    rdpq_mode_zbuf(true,true);
    static T3DMat4FP flip;
    T3DMat4 m={.m={{1,0,0,0},{.041f*wave_sin(clock_s*2.11f),-1,.032f*wave_sin(clock_s*1.74f),0},
                   {0,0,1,0},{0,.34f*SCALE,0,1}}};
    t3d_mat4_to_fixed_3x4(&flip,&m);
    data_cache_hit_writeback(&flip,sizeof(flip));
    t3d_matrix_push(&flip);
    if(air_visible(70,-9,58,12,67)) {
        float h=yam_height(70,58);
        float a=cs*1.1f,b=-sn*1.1f;
        gradient(P(70-a,h,58-b),P(70+a,h,58+b),P(70+a,h+4,58+b),P(70-a,h+4,58-b),
                 0x543432,0x443042);
        submit();
        light_texture(true);
        yam_ink(8);
        t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
        surface_t petals=surface_make_linear(yam_textures+8*2048,FMT_RGBA16,64,32);
        rdpq_tex_upload(TILE0,&petals,NULL);
        for(int j=0;j<5;j++) {
            t3d_vert_load(yam_geo->canopy[j],0,32);
            t3d_quad_draw_unindexed(0,8);
            t3d_tri_sync();
        }
    }
    int n=0;
    for(int k=0;k<yam_tree_count && n<6;k++) {
        const YamWood *tree=yam_geo->woods+k;
        Pt p=tree->at;
        if(yam_sq(p.x-eye_x,p.z-eye_z)>34*34 || !yam_in_water(p.x,p.y+tree->size*(yam_plantings[k].narrow?2.5f:3.6f),p.z))continue;
        if(!n) {
            light_ink(light.leaf,light.leaf_shade);
            light_texture(true);
            t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
            wood_material(GROVE_WOOD);
        }
        wood_geometry(yam_geo->woods[k].mesh,GROVE_WOOD);
        n++;
    }
    atlas_end();
    if(!y->sailing && !y->trip && !y->view &&
       (yam_in_water(hero.x,hero.y+1.72f,hero.z) || yam_in_water(hero.x,hero.y+.78f,hero.z))) {
        actors_begin_reflection();
        actor_draw_step(game,ACT_ORANGE,hero.x-origin_x,hero.y,hero.z-origin_z,
                        y->facing,false,true,true,0,STANCE_GROUND);
    }
    t3d_matrix_pop(1);
}

static void yam_pond(const Yambera *y,Pt hero) {
    bool ready=false,mirror=false;
    for(int id=yam_geo->first[YAM_POOL];id>=0;id=yam_geo->groups[id].next) {
        YamGroup *b=yam_geo->groups+id;
        if(!air_visible(b->x,b->y,b->z,b->r,76))continue;
        if(!ready) {
            mirror=eye_y>.4f;
            if(mirror)yam_reflect(y,hero);
            light_ink(light.stone,light.ambient);
            light_texture(true);
            rdpq_mode_tlut(TLUT_NONE);
            rdpq_mode_alphacompare(0);
            t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
            surface_t img=surface_make_linear(yam_textures+9*2048,FMT_RGBA16,64,32);
            rdpq_tex_upload(TILE0,&img,NULL);
            if(mirror) {
                rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
                rdpq_set_fog_color(light_rgba(light.fog,(int)(121+81*st)));
            }
            ready=true;
        }
        t3d_vert_load(yam_geo->faces+2*b->first,0,4*b->count);
        t3d_quad_draw_unindexed(0,b->count);
        t3d_tri_sync();
    }
    if(!ready)return;
    if(mirror) {
        rdpq_mode_blender(0);
        rdpq_set_fog_color(light_rgba(light.fog,255));
    }
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}
