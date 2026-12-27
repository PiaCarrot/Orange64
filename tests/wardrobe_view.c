// Render pairs against the same floor as the model gallery. No added
// assets, live player data, encounter edits or timing changes in the game.
#include "../src/scene.c"

uint32_t wardrobe_verify(unsigned index);
bool wardrobe_open(float t,int a,int b);

unsigned wardrobe_count(void);
int wardrobe_professor(void);
bool wardrobe_wide(int role);
enum { PASSES=4 };
static void studio(Game *g,surface_t *frame,int left,int right,int phase) {
    full_daylight=true;
    g->time=.86f;
    while(!wardrobe_open(g->time,left,right))g->time+=.15f;
    light_update(g);
    bool far=phase==2;
    float spin=phase==1?1.25f:phase==2?3.f:phase==3?.27f:0.f;
    begin_stage(g,frame,P(0,1.125f,0),0,.075f,4.14f,36,false);
    rdpq_mode_zbuf(false,false);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    float x=origin_x,z=origin_z;
    gradient(P(x-6,4,z-3),P(x+6,4,z-3),P(x+6,-.6f,z-3),P(x-6,-.6f,z-3),
             0x283e5f,0x7397b1);
    gradient(P(x-6,-.01f,z-3),P(x+6,-.01f,z-3),P(x+6,-.01f,z+3),P(x-6,-.01f,z+3),
             0x5d7e9f,0x23375b);
    for(int i=0;i<2;i++) {
        float at=x+(i?.82f:-.82f);
        disc(at,-.005f,z,.67f,.67f,i?0xa1e0e8:0xffcd73);
        disc(at,0,z,.64f,.64f,0x506f90);
        disc(at,.01f,z,.384f,.290f,0x2b4263);
    }
    submit();
    rdpq_mode_zbuf(true,true);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    begin_models();
    actors_begin();
    if(phase==1) {
        actor_expression(left,FACE_CLOSED);
        actor_expression(right,FACE_CLOSED);
    }
    for(int i=0;i<2;i++) {
        int role=i?right:left;
        actor_draw_step(g,role,i?.82f:-.82f,0,0,(i?-spin:spin),
                        phase==3,far,far,0,STANCE_GROUND);
    }
    finish_display();
}

static unsigned outfit_at(unsigned position) {
    static const uint8_t order[]={
        118,20, // Dr Namba and a regular Scientist
        1,110,36,72,38,39,29,70,107,109,111,112,108,115,113,114,59,62,40,65,
        41,60,116,61,27,28,53,54,32,50,71,67,63,64,78,79
    };
    if(position<sizeof order)return order[position];
    unsigned at=sizeof order;
    for(unsigned id=1;id<=wardrobe_count();id++) {
        unsigned i=0;
        while(i<sizeof order && order[i]!=id)i++;
        if(i==sizeof order && at++==position)return id;
    }
    assert(0);
    return 0;
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    Game g;
    start_game(&g);
    scene_init();hud_init();kernel_init();
    // Raticate Radio and the challenge must resolve to the same resident.
    // Other Scientists, including the glassblowers, keep the class outfit.
    Trainer scientist={.class_id=20,.id=1,.partner_class=20};
    int namba=actor_costume(room_outfits[ROOM_RADIO_B1][9]);
    assert(namba==actor_opponent(&scientist,false) && namba!=actor_trainer(20));
    assert(actor_opponent(&scientist,true)==actor_trainer(20));
    scientist.id=2;
    assert(actor_opponent(&scientist,false)==actor_costume(room_outfits[ROOM_GLASSBLOWERS_HOUSE_1][3]));
    int professor=actor_costume(room_outfits[ROOM_MILLSWEET_LAB][1]);
    assert(professor==wardrobe_professor() && professor!=namba && professor!=actor_trainer(10));
    // Both sailors and the gentleman use their full character on the
    // street and in the stores. Each street costume has a distance mesh.
    for(int i=1;i<=9;i++) {
        ShoreEvent e={ACT_TRAVELER,KINNOW,i};
        int challenge,role=shore_role(&e,&challenge);
        assert(!challenge && wardrobe_wide(role));
        if(i==1)assert(role==actor_costume(room_outfits[ROOM_KINNOW_MAIL][2]));
        if(i==5 || i==7)assert(role==actor_costume(room_outfits[ROOM_KINNOW_CENTER][2]));
    }
    g.clock.source=13*3600;
    unsigned pair=0,phase=0;
    uint32_t sum[2];
    for(;;) {
        surface_t *f=display_get();
        unsigned a=outfit_at(2*pair),b=outfit_at((2*pair+1)%wardrobe_count());
        if(!phase){sum[0]=wardrobe_verify(a);sum[1]=wardrobe_verify(b);}
        studio(&g,f,actor_costume(a),actor_costume(b),phase);
        unsigned words[]={0xa57,a,b,phase,sum[0],sum[0]>>12,sum[0]>>24,
                          sum[1],sum[1]>>12,sum[1]>>24};
        uint16_t *px=f->buffer;
        for(int k=0;k<10;k++)for(int i=0;i<12;i++) {
            uint16_t c=words[k]&(1u<<i)?0xffff:1;
            for(int x=0;x<2;x++)px[12+k*28+i*2+x]=c;
        }
        display_show(f);
        if(++phase==PASSES) {phase=0;pair=(pair+1)%((wardrobe_count()+1)/2);}
    }
}
