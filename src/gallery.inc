#include "gallery_ruler.h"

// The same banks and actor slots as an actual battle. A preview
// never mutates the party or simulates a transformation.
void scene_gallery(const Game *g,const Practice *p,surface_t *frame) {
    bool noon=full_daylight;
    full_daylight=true;
    unsigned id[2]={practice_model(p,false),practice_model(p,true)};
    const MonsterMotion motion[]={MONSTER_IDLE,MONSTER_ATTACK,MONSTER_CRITICAL,
                                  MONSTER_HIT,MONSTER_FAINT,MONSTER_EXTRA};
    for(int i=0;i<2;i++) {
        bool ok=monster_load(i,id[i],practice_model_shiny(p,i));
        assertf(ok,"Gallery model %d",id[i]);
        if(p->pose_time==0)monster_play(i,motion[p->motion],0);
    }
    float pitch=.102f;
    begin_stage(g,frame,P(0,.429f,0),0,pitch,4.02f,36,false);
    rdpq_mode_zbuf(false,false);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    float u=origin_x,v=origin_z;
    gradient(P(u-6,4,v-3),P(u+6,4,v-3),P(u+6,-.6f,v-3),P(u-6,-.6f,v-3),
             0x26395c,0x7f9cba);
    // An inset studio floor with alternating rings. Its layer order
    // is fixed, so no coplanar surfaces compete for the Z buffer.
    gradient(P(u-6,-.01f,v-3),P(u+6,-.01f,v-3),P(u+6,-.01f,v+3),P(u-6,-.01f,v+3),
             0x5d7e9f,0x23375b);
    const float spacing=.86f;
    // Fit a pair using one ruler. Their individual envelopes already
    // account for motion, yaw and perspective. Only scale down here.
    float orbit=fminf(1,fabsf(sinf(p->yaw*.5f))*5.76f);
    // Keep a little room around very small subjects. Start also lets
    // the player inspect their full-resolution art at the fitted size.
    float fit_size[2],cap[2];
    for(int i=0;i<2;i++) {
        const GalleryFit *fit=&gallery_fit[id[i]];
        fit_size[i]=(fit->idle+(fit->turn-fit->idle)*orbit)/128.f;
        cap[i]=fit_size[i];
#ifdef IW_GALLERY_CAPS
        // One envelope for the entire clip, including the apex of a
        // leap. Changing the selected yaw can adjust this limit just
        // as in idle. The elapsed time never changes the model scale.
        if(p->motion>GALLERY_IDLE && p->motion<GALLERY_ACTIONS) {
            const uint8_t *bounds=gallery_caps[id[i]]+2*(p->motion-1);
            cap[i]=(bounds[0]+(bounds[1]-bounds[0])*orbit)/128.f;
        }
#endif
    }
    float magnification[2];
    gallery_magnify(id,fit_size,cap,p->gallery_zoom,magnification);
    for(int i=0;i<2;i++) {
        float x=u+(i?spacing:-spacing);
        disc(x,-.072f,v,.754f,.757f,0x2d4a72);
        disc(x,-.023f,v,.756f,.756f,i?0xf6c832:0x9cd6ec);
        disc(x,-.018f,v,.693f,.693f,0x526f95);
        disc(x,-.015f,v,.569f,.569f,0x5c7da4);
        disc(x,0,v,.358f*magnification[i],.313f*magnification[i],0x293f65);
    }
    submit();
    rdpq_mode_zbuf(true,true);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    begin_models();
    // The idle and turn sizes come from all the decoded joint poses.
    // Blend into the turn envelope over the first 20 degrees of orbit.
    for(int i=0;i<2;i++) {
        const GalleryFit *fit=&gallery_fit[id[i]];
        float size=fit_size[i]*magnification[i];
        float angle=(i?-1:1)*fit->angle*.017453293f;
        float dx=(i?fit->right:fit->left)*(1-orbit)/128.f;
        float lift=fit->lift*magnification[i]/128.f;
        if(p->motion==GALLERY_FAINT || p->motion==GALLERY_HIT)size*=.87f;
        else if(p->motion!=GALLERY_IDLE)size*=.91f;
        monster_draw(i,(i?1:-1)*(spacing+dx*magnification[i]),lift,0,angle+p->yaw,size,p->pose_time);
    }
    finish_display();
    full_daylight=noon;
}
