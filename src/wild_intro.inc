// The points are the ends of tapered glints along the four screen edges.
// Draw directly in the current RDP pass. No frame copy or texture upload.
static void wild_light(float x,float y,float phase,float energy,float white) {
    static const struct {int16_t x,y;uint8_t width,delay;} ray[]={
        {9,0,5,1},{64,0,2,3},{73,0,4,2},{136,0,2,6},
        {200,0,3,4},{257,0,6,0},{271,0,2,1},
        {320,27,3,5},{320,79,5,2},{320,93,2,2},{320,143,2,6},
        {320,190,5,0},{320,222,3,4},{267,240,2,3},{213,240,4,5},
        {138,240,2,4},{86,240,5,1},{75,240,2,2},{24,240,3,6},
        {0,192,5,2},{0,139,2,3},{0,91,4,6},{0,54,6,0},{0,45,2,1}
    };
    if(energy<=0 && white<=0)return;
    rdpq_set_mode_standard();
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    if(energy>0 && white<.96f) {
        rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
        for(unsigned i=0;i<sizeof(ray)/sizeof(ray[0]);i++) {
            float age=phase-.061f*ray[i].delay;
            float strength=energy*ease(age,0,.28f)*(1-ease(age,.62f,1.17f));
            if(strength<.03f)continue;
            float u=ray[i].x,v=ray[i].y;
            float width=ray[i].width*(.30f+.70f*strength);
            float dx=v==0 || v==240?width:0,dy=dx?0:width;
            float a=(.48f+.063f*ray[i].width)*strength;
            float scale=.97f-(.36f+.054f*ray[i].width)*ease(age,0,.52f)
                        +.52f*ease(age,.53f,1.14f);
            if(scale>=.99f)continue;
            float tip[]={x+(u-x)*scale,y+(v-y)*scale,.94f,.98f,1,.045f*strength};
            float l[]={u-dx,v-dy,1,1,1,a},r[]={u+dx,v+dy,1,1,1,a};
            rdpq_triangle(&TRIFMT_SHADE,tip,l,r);
        }
    }
    if(white>0) {
        rdpq_mode_combiner(RDPQ_COMBINER_FLAT);
        rdpq_set_prim_color(RGBA32(255,255,255,(int)(255.f*white+.5f)));
        rdpq_fill_rectangle(0,0,320,240);
    }
}
static void wild_field_flash(const Game *g,float age) {
    // Project Orange's upper body. With a high orbit or a low shore
    // camera she's below the optical centre until the lens catches up.
    float dxp=g->x-eye_x,dzp=g->z-eye_z,dy=field_height(g->x,g->z)+1.03f-eye_y;
    float across=cs*dxp-sn*dzp,ahead=sn*dxp+cs*dzp;
    float f=120.f/(VIEW_TAN*fmaxf(.6f,-ct*ahead-st*dy));
    float x=160+f*across,y=120+f*(st*ahead-ct*dy);
    float hit=ease(age,0,.135f)*(1-ease(age,.135f,.39f));
    float fade=ease(age,.44f,.945f);
    wild_light(x,y,age*1.40f,1,.41f*hit+fade);
}
static void wild_arrival(float t) {
    float reveal=1-ease(t,.025f,.34f);
    float glint=ease(t,.09f,.24f)*(1-ease(t,.37f,.73f));
    wild_light(160,116,t*1.7f,.48f*glint,reveal);
}
