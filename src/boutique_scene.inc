// A sea-facing fitting room. The player, the turning platform and the
// floor share the ordinary model camera and depth buffer.

static Pt studio_point(float x,float y) {
    return screen_at(x,y,12,.3249197f);
}
static void studio_band(float x,float y,float w,float h,Color a,Color b) {
    gradient(studio_point(x,y),studio_point(x+w,y),studio_point(x+w,y+h),studio_point(x,y+h),a,b);
}
static void studio_leaf(float x,float y,float u,float v,float w,Color c) {
    Pt root=studio_point(x,y),tip=studio_point(x+u,y+v);
    float mx=x+.58f*u,my=y+.55f*v-.42f*w;
    float k=w/hypotf(u,v);
    tri(root,tip,studio_point(mx+v*k,my-u*k),c);
    tri(root,studio_point(mx-v*k,my+u*k),tip,shade(c,180));
}
static void studio_palm(float x,float y,float k) {
    for(int i=0;i<8;i++) {
        float a=i*.785398f;
        float u=(cosf(a)*27-4)*k,v=(sinf(a)*17-20)*k;
        float wind=1.45f*wave_sin(1.6f*clock_s+.5f*i+x);
        studio_leaf(x,y,u+wind,v,4.8f*k,i&1?0x289f82:0x62c172);
    }
    studio_band(x-10*k,y,20*k,4*k,0xffd89a,0xf39e59);
    gradient(studio_point(x-9*k,y+4*k),studio_point(x+9*k,y+4*k),
             studio_point(x+6*k,y+17*k),studio_point(x-6*k,y+17*k),0xe77654,0xaa493f);
}
static void studio_window(float mid) {
    // The open arch leaves a clear area behind the fitting pose.
    studio_band(0,0,320,153,0x60c7df,0xfaf1c7);
    studio_band(0,109,320,47,0x46b7c7,0x72dfcf);
    studio_band(0,109,320,1,0xfff6bf,0xfff6bf);
    for(int side=-1;side<=1;side+=2) {
        float u=mid+side*57;
        for(int i=0;i<4;i++) {
            float x=u+side*(i*11-13),top=92+6*wave_sin(i*2.17f+side);
            gradient(studio_point(x-8,top+3),studio_point(x+3,top),
                     studio_point(x+24,110),studio_point(x-27,110),0x66ab98,0x9fd8b0);
        }
        studio_band(u-23,110,46,1.6f,0xffefbc,0xffefbc);
    }
    for(int i=0;i<19;i++) {
        unsigned h=seed(201,i);
        float x=mid-71+(h%136)+1.68f*wave_sin(clock_s*1.3f+i);
        studio_band(x,113+(h>>8)%34,4+(h>>16)%11,1,0xb8f0de,0xb8f0de);
    }
    // Shell-pink plaster and a gilded arch, with the curtains gathered
    // at the sides. The central panel stays open while Orange turns.
    for(int side=-1;side<=1;side+=2) {
        float edge=mid+side*78,far=side<0?0:320;
        studio_band(edge,0,far-edge,158,0xffddb5,0xffcc94);
        studio_band(edge,141,far-edge,17,0xaa563d,0x6c3845);
        for(int j=0;j<12;j++) {
            float a=j*.1308997f,b=(j+1)*.1308997f;
            float x=mid+side*78*sinf(a),u=mid+side*78*sinf(b);
            float y=92-65*cosf(a),v=92-65*cosf(b);
            gradient(studio_point(x,0),studio_point(u,0),studio_point(u,v),
                     studio_point(x,y),0xf7af86,0xffdfb9);
            gradient(studio_point(x,y),studio_point(u,v),studio_point(u-side*3,v+3),
                     studio_point(x-side*3,y+3),0xe7a054,0xffdc7d);
        }
        studio_band(edge,90,-side*3,65,0xe7a054,0xffecaa);
        for(int i=0;i<4;i++) {
            float x=edge-side*(24-i*8),u=edge-side*(7-i*4);
            Color c=i&1?0xf27c69:0xffac79;
            gradient(studio_point(x,28),studio_point(x+side*8,28),
                     studio_point(u+side*4,109),studio_point(u,109),c,shade(c,166));
            gradient(studio_point(u,108),studio_point(u+side*4,108),
                     studio_point(x+side*8,151),studio_point(x,154),shade(c,130),c);
        }
        studio_band(edge-side*8,104,side*18,6,0xffed98,0xcf8036);
    }
    studio_band(0,152,320,5,0xffda89,0xbc754c);
    studio_band(0,157,320,83,0xca834e,0xffd98f);
    for(int i=-12;i<=12;i++) {
        float a=mid+i*19,b=mid+i*40;
        gradient(studio_point(a,157),studio_point(a+1,157),studio_point(b+2,240),
                 studio_point(b,240),0x995333,0xc8844e);
    }
    for(int i=0;i<4;i++)studio_band(0,163+7*i+3*i*i,320,1,0xb96b42,0xb96b42);
    studio_palm(mid-66,147,.83f);
    studio_palm(mid+69,154,1.06f);
}
static void studio_plinth(void) {
    float x=origin_x,z=origin_z;
    for(int i=0;i<24;i++) {
        float a=i*.2617994f,b=(i+1)*.2617994f;
        float u=x+.74f*cosf(a),v=z+.69f*sinf(a),p=x+.74f*cosf(b),q=z+.69f*sinf(b);
        gradient(P(u,-.03f,v),P(p,-.03f,q),P(p,-.134f,q),P(u,-.134f,v),
                 0xf2b454,0xa53d33);
        tri(P(x,-.03f,z),P(u,-.03f,v),P(p,-.03f,q),0xffefb8);
        float r=x+.676f*cosf(a),s=z+.628f*sinf(a);
        tri(P(x,-.015f,z),P(r,-.015f,s),P(x+.676f*cosf(b),-.015f,z+.628f*sinf(b)),0x35998d);
    }
    disc(x,0,z,.405f,.265f,0x19726d);
}

void boutique_scene(Game *g,surface_t *frame,const Boutique *b,float angle) {
    bool large=b->screen==BOUTIQUE_LOOK || b->screen==BOUTIQUE_LEAVE;
    bool daylight=full_daylight;
    full_daylight=true;
    light_update(g);
    float mid=large?160:241,distance=large?5.02f:5.26f;
    float offset=(160-mid)*distance*.3249197f/120;
    begin_stage(g,frame,P(offset,1.12f,0),0,.082f,distance,36,false);
    rdpq_mode_zbuf(false,false);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    studio_window(mid);
    submit();
    rdpq_mode_zbuf(true,true);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    studio_plinth();
    begin_models();
    actors_begin();
    actor_outfit(b->selected,b->screen!=BOUTIQUE_LEAVE && !b->relaxed);
    if(g->sfx==SFX_SHINE || b->screen==BOUTIQUE_WEAR)actor_expression(ACT_ORANGE,FACE_SMILE);
    actor_draw(g,ACT_ORANGE,0,0,0,angle+atan2f(offset,distance),false,false);
    finish_display();
    full_daylight=daylight;
}
