// A live, day-lit viewport in the party summary. Reuse one model slot
// between pages. The battle renderer restores the lead on return.
static void egg_shell(float x,float z,float phase,float reveal,float yaw);
void scene_preview(const PartyMon *raw,float seconds,float angle,surface_t *surface) {
    uint16_t species=party_species(raw);
    bool egg=party_is_egg(raw);
    int base=egg?0:bd_base_species(species);
    if(!egg) {
        bool ok=monster_load_form(0,species,party_shiny(raw),raw->bytes[PM_FORM]);
        assert(ok);
        monster_play(0,MONSTER_IDLE,0);
    }
    static T3DViewport portrait;
    static bool ready;
    if(!ready) {
        portrait=t3d_viewport_create();
        t3d_viewport_set_area(&portrait,0,53,149,110);
        t3d_viewport_set_projection(&portrait,T3D_DEG_TO_RAD(37),SCALE*.23f,SCALE*24.f);
        ready=true;
    }
    float front=base==BD_PIDGEY?1.60f:base==BD_BULBASAUR?2.12f:base==BD_RATTATA?2.15f:1.9f;
    float h=base==BD_PIDGEY?.68f:base==BD_BULBASAUR?.43f:.47f;
    float eye=h+.36f;
    t3d_viewport_look_at(&portrait,&(fm_vec3_t){{0,eye*SCALE,front*SCALE}},
        &(fm_vec3_t){{0,h*SCALE,0}},&(fm_vec3_t){{0,1,0}});
    bool daylight=full_daylight;
    full_daylight=true;
    cursor=count=index_count=0;
    y_base=0;
    rdpq_attach(surface,display_get_zbuf());
    t3d_frame_start();
    t3d_screen_clear_color(RGBA32(43,62,89,255));
    t3d_screen_clear_depth();
    t3d_viewport_attach(&portrait);
    rdpq_mode_antialias(AA_NONE);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    rdpq_mode_zbuf(false,false);
    float x=origin_x,z=origin_z;
    gradient(P(x-5,3,z-2),P(x+5,3,z-2),P(x+5,-1.1f,z-2),P(x-5,-1.1f,z-2),0x293957,0x57769d);
    disc(x,-.04f,z,.72f,.62f,0x6887b1);
    disc(x,-.035f,z,.705f,.603f,0x43648a);
    disc(x,.005f,z,.385f,.30f,0x243956);
    submit();
    if(egg) {
        t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
        rdpq_mode_zbuf(true,true);
        float t=fmodf(seconds,raw->bytes[PM_HAPPINESS]<6?1.9f:4.6f);
        egg_shell(x,z,t<.60f?t:0,0,angle);
        submit();
    } else {
        monsters_begin(overworld_borrow(2,STAGE_RING_BYTES),STAGE_RING_BYTES/16);
        monsters_eye(0,eye,front);
        if(base==BD_MAGIKARP) {
            monster_swim(0,0);
            monster_draw(0,0,0,0,1.48f+angle,1.015f,seconds);
        } else monster_draw(0,0,0,0,.4f+angle,1,seconds);
    }
    rdpq_detach_wait();
    full_daylight=daylight;
}
