#include "gallery_ruler.h"

// The rental lobby and result screen share the same two streamed trainer
// slots. Project each pair onto the left panel, with the original party
// stamps below them. No secondary color buffer or portrait assets.
void scene_rental(const Game *g,const Practice *practice,float seconds,surface_t *surface) {
    const Trainer *tr=practice_trainer(practice);
    const int n=tr?(tr->partner_class?2:1):practice->opponent.count;
    int role[2];
    assert(n<=2);
    for(int i=0;i<n;i++) {
        if(tr)role[i]=actor_trainer(i?tr->partner_class:tr->class_id);
        else {
            const PartyMon *m=party_peek(&practice->opponent,i);
            role[i]=party_species(m);
            bool ok=monster_load_gender(i,role[i],party_shiny(m),m->bytes[PM_FORM]&PARTY_FEMALE);
            assert(ok);
            monster_play(i,MONSTER_IDLE,0);
        }
    }
    bool daylight=full_daylight;
    full_daylight=true;
    begin_stage(g,surface,P(0,1.02f,0),0,.135f,5.6f,42,false);
    rdpq_mode_zbuf(false,false);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    gradient(faceoff_at(0,0),faceoff_at(320,0),faceoff_at(320,240),faceoff_at(0,240),
             0x2b3e59,0x2b3e59);
    submit();
    rdpq_set_scissor(10,69,162,183);
    gradient(faceoff_at(9,68),faceoff_at(163,68),faceoff_at(163,184),faceoff_at(9,184),
             0x1d314f,0x59799e);
    Pt foot[2];
    for(int i=0;i<n;i++) {
        float depth=tr?7.04f*actor_match_scale(role[i]):n==1?4.63f:7.18f;
        float scale=depth/7.04f;
        float center=n==1?86:i?119:53;
        foot[i]=screen_at(center,tr?174:168,depth,.384f);
        Pt p=foot[i];
        disc(p.x,p.y,p.z,.599f*scale,.48f*scale,0x92c9ef);
        disc(p.x,p.y,p.z,.575f*scale,.45f*scale,0x3e6489);
        disc(p.x,p.y,p.z,.38f*scale,.24f*scale,0x1b3355);
    }
    submit();
    rdpq_mode_zbuf(true,true);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    if(tr)actors_begin();
    else begin_models();
    Game frame={.time=seconds,.challenge=true,.distance=5,.dialog=-1,.throw_ball=-1};
    for(int i=0;i<n;i++) {
        Pt p=foot[i];
        float dir=atan2f(eye_x-p.x,eye_z-p.z),side=i?-1:1;
        if(tr)actor_draw(&frame,role[i],p.x-origin_x,p.y,p.z-origin_z,
                         dir+side*.29f,false,false);
        else {
            const GalleryFit *fit=&gallery_fit[role[i]];
            float dx=(i?fit->right:-fit->left)/128.f;
            monster_draw(i,p.x-origin_x+dx,p.y+fit->lift/128.f,p.z-origin_z,
                         dir+side*fit->angle*.017453293f,fit->idle/128.f,seconds);
        }
    }
    finish_display();
    full_daylight=daylight;
}
