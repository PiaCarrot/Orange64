// The same duel renderer and turn loop as the cartridge, with a fixed seed.
#include "../src/scene.h"
static Duel duel;
static Party party;
static Bag bag;
static Pack pack;
static Game field;
#include "doll.inc"
static void example(int i) {
    const int species[]={BD_CHARMANDER,BD_SQUIRTLE,BD_BULBASAUR,BD_PIKACHU_PARTNER,BD_DRATINI_PARTNER,BD_EEVEE_PARTNER};
    const int wilds[]={BD_RATTATA,BD_PIDGEY,BD_NIDORAN_M,BD_NIDORAN_F,BD_RATTATA,BD_PIDGEY};
    field.area=ROUTE;
    party_init(&party);
    bag_init(&bag);
    bag_add(&bag,BAG_POKE_BALL,5);
    bag_add(&bag,BAG_POTION,3);
    PartyMon wild;
    for(int j=0;j<3;j++) {
        PartyMon m;
        party_generate(&m,species[(i+j)%6],7,131+j);
        const uint8_t examples[]={4,3,2,1,12,40};
        m.bytes[PM_CAUGHT_BALL]=(m.bytes[PM_CAUGHT_BALL]&0xc0)|examples[(i+j)%6];
        party_set_item(&m,BAG_ORAN_BERRY);
        party_add(&party,&m);
    }
    party_generate(&wild,wilds[i],5,9993);
    pack_init(&pack,&party,&bag);
    duel_start(&duel,&pack,&field,"Orange",&wild,51+i);
    field.cue=duel.song;
}
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    display_set_fps_limit(30);
    joypad_init();rdpq_init();
    int i=0;
    start_game(&field);
    example(i);
    scene_init();hud_init();sound_init();
    kernel_init();
    for(;;) {
        surface_t *s=display_get();
        joypad_poll();
        joypad_buttons_t b=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        if(b.start || duel.finished)example(i=(i+1)%6);
        if(b.c_left)substitute_battle();
        if(b.c_up)field.clock.source=13*3600;
        if(b.c_down)field.clock.source=22*3600;
        bool in_pack=pack.screen!=PACK_CLOSED;
        duel_update(&duel,(MenuInput){b.d_right-b.d_left,b.d_down-b.d_up,b.a,b.b,false,b.z,b.c_right},1.f/30);
        field.time+=1.f/30;
        field.cry=duel.cry;
        field.sfx=in_pack && (b.a || b.b)?SFX_READ_TEXT_2:duel.sfx;
        field.overlay_sfx=duel.overlay_sfx;
        sound_update(&field);
        if(pack.screen)hud_pack(&pack,true,field.time,s);
        else {scene_duel(&field,&duel,s);hud_duel(&duel,s);}
        assert(!audio_starves());
        display_show(s);
    }
}
