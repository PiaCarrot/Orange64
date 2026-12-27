// A full party and supplies for native-resolution layout regression captures.
// These assets and controls are test-only, never the player's starting bag.
#include "../src/scene.h"
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    display_set_fps_limit(30);
    joypad_init();
    rdpq_init();
    Game g;
    start_game(&g);
    scene_init();
    hud_init();
    Party team;
    Bag inventory;
    party_init(&team);
    bag_init(&inventory);
    const int species[]={BD_CHARMANDER,BD_BULBASAUR,BD_SQUIRTLE,BD_NIDORAN_F,BD_PIDGEY,BD_RATTATA};
    for(int i=0;i<6;i++) {
        PartyMon mon;
        party_generate(&mon,species[i],14-i,57+i);
        party_set_item(&mon,i%2==0?BAG_ORAN_BERRY:0);
        BattleMon m;
        party_read(&mon,&m);
        m.hp-=m.max_hp*i/6;
        m.exp+=48;
        party_write(&mon,&m);
        party_add(&team,&mon);
    }
    const int supplies[]={BAG_POTION,BAG_FRESH_WATER,BAG_REVIVE,BAG_ETHER,BAG_ORAN_BERRY,BAG_SITRUS_BERRY,
        BAG_MICLE_BERRY,BAG_PECHA_BERRY,BAG_DRASH_BERRY,BAG_GS_BALL_KEY,BAG_SHELL_BOX,BAG_SEA_MAP,
        BAG_TINYMUSHROOM,BAG_BIG_PEARL,BAG_STAR_PIECE,BAG_BEACH_GLASS,BAG_TM_FALSE_SWIPE,BAG_POKE_BALL,0};
    for(int i=0;supplies[i];i++)bag_add(&inventory,supplies[i],bag_item(supplies[i])->pocket==BAG_KEY?1:i%4+1);
    Pack p;
    pack_init(&p,&team,&inventory);
    p.pocket=BAG_KEY;
    p.row[BAG_KEY]=1;
    pack_open(&p,NULL,true);
    float time=0;
    bool female=true;
    for(;;) {
        surface_t *s=display_get();
        joypad_poll();
        joypad_buttons_t b=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        if(b.start)female=!female;
        if(p.screen==PACK_SUMMARY)p.yaw+=joypad_get_inputs(JOYPAD_PORT_1).btn.c_right*.05f;
        pack_update(&p,&(MenuInput){b.d_right-b.d_left,b.d_down-b.d_up,b.a,b.b,false,b.z,b.c_right});
        if(p.screen==PACK_CLOSED)pack_open(&p,NULL,true);
        hud_pack(&p,female,time,s);
        time+=1.f/30;
        display_show(s);
    }
}
