// Native checks for the source interiors and the N64 Blimp Hangar. Each shot holds five warm frames
// to let the RSP, RDP, animation and paging use their real transient storage.
#include "room_fixture.h"

static const Look looks[]={
    {0,4,5,0}, {1,3,3,0},{2,5,5,0},{3,3,2,0},{4,3,5,0},{5,4,4,0},
    {6,5,4,0},{7,4,6,0},{8,4,6,0},{9,4,6,0},
    {10,3,5,0},{11,3,5,0},{12,3,5,0},{13,3,5,0},{14,3,4,0},{15,4,6,0},
    {16,5,6,0},{17,5,5,0},{18,5,6,0},{19,5,5,0},{20,5,5,0},{21,6,4,0},
    {22,4,4,0},{23,5,6,0},{24,3,5,0},{25,3,5,0},{ROOM_MIKAN_GYM,9,18,0},{27,4,4,0},
    {28,6,5,0},{29,3,5,0},{30,4,5,0},{31,3,5,0},{32,5,6,0},{33,5,5,0},
    {14,3,4,0},{0,4,5,0},{15,4,6,0},{2,12,6,0},{14,3,4,0},
    {ROOM_MIKAN_GYM,2,12,0},{ROOM_MIKAN_GYM,2,8,0},{ROOM_MIKAN_GYM,9,6,0},{ROOM_MIKAN_GYM,9,2,0},{ROOM_MIKAN_GYM,17,11,0},{ROOM_MIKAN_GYM,17,6,0},
    {6,12,5,0},{16,10,7,0},{16,1,5,0},{18,5,3,0},{17,4,4,0},{27,8,6,0},
    {14,3,3,1},{15,3,3,1},{17,3,7,1},{25,2,5,1},{ROOM_MIKAN_GYM,9,2,4},{27,4,3,1},
    {10,7,1,0},{14,9,1,0},{15,8,7,0},{18,5,10,0},{20,4,5,0},{ROOM_MIKAN_GYM,9,4,0},
    {ROOM_HANGAR,2,7,0},{ROOM_HANGAR,10,7,0},{ROOM_HANGAR,6,4,0},
    {ROOM_HANGAR,2,3,1},{0,4,5,0},{ROOM_HANGAR,6,4,0},
    {ROOM_LAB,2,7,0},{ROOM_LAB,3,7,0},
    // Conversation across the table, and approaches from the aisle.
    {ROOM_TANGELO_NORTH_HOUSE,5,3,1},{ROOM_TANGELO_NORTH_HOUSE,1,3,1},
    {ROOM_TANGELO_EAST_HOUSE,5,5,1},{ROOM_TANGELO_WEST_HOUSE,6,1,1},
    {ROOM_TANGELO_WEST_HOUSE,7,2,1},{ROOM_TANGELO_SOUTH_HOUSE,5,4,1},
    {ROOM_ARIAS_HOUSE,5,4,1},{ROOM_THICKET_HOUSE,2,4,1},
    {ROOM_POKECENTER_2F,13,3,0},
    // The camera must look into the room even for a conversation at
    // the open edge of the pool. A negative target uses the other team.
    {ROOM_MIKAN_GYM,9,18,15},{ROOM_MIKAN_GYM,7,18,15},{ROOM_MIKAN_GYM,8,19,15},{ROOM_MIKAN_GYM,8,17,15},
    {ROOM_MIKAN_GYM,10,17,1},{ROOM_MIKAN_GYM,9,16,1},{ROOM_MIKAN_GYM,11,16,1},{ROOM_MIKAN_GYM,3,16,2},
    {ROOM_MIKAN_GYM,1,16,2},{ROOM_MIKAN_GYM,2,17,2},{ROOM_MIKAN_GYM,8,1,4},{ROOM_MIKAN_GYM,10,1,4},
    {ROOM_MIKAN_GYM,17,12,5},{ROOM_MIKAN_GYM,16,11,5},{ROOM_MIKAN_GYM,17,6,6},{ROOM_MIKAN_GYM,13,8,7},
    {ROOM_MIKAN_GYM,16,16,-3},{ROOM_MIKAN_GYM,18,16,-3},{ROOM_MIKAN_GYM,17,17,-3},{ROOM_MIKAN_GYM,2,12,-8},
    {ROOM_MIKAN_GYM,3,11,-8},{ROOM_MIKAN_GYM,2,8,-9},{ROOM_MIKAN_GYM,6,8,-10},{ROOM_MIKAN_GYM,9,18,0},
    // Standing at the route gate counters, with the TV in front.
    {ROOM_ROUTE_52_GATE,8,5,0},{ROOM_ROUTE_52_GATE,9,5,0},
    {ROOM_ROUTE_52_GATE,7,5,0},{ROOM_ROUTE_52_GATE,8,5,1},
    {ROOM_ROUTE_52_GATE,9,5,1},{ROOM_ROUTE_52_GATE,7,4,0},
    {ROOM_ROUTE_52_GATE,8,9,0},{ROOM_ROUTE_52_GATE,8,9,1},
    {ROOM_ROUTE_51_GATE,9,5,1},{ROOM_ROUTE_53_GATE,9,5,1},
    // The radio floors use 40-column source coordinates. Visit each
    // disconnected wing and alternate lab, workshop and cabin banks.
    {ROOM_ABANDONED_HOUSE,4,3,0},{ROOM_MANDARIN_HOUSE,4,5,0},
    {ROOM_CUT_MASTER_HOUSE,3,5,0},{ROOM_NAME_RATER_HOUSE,4,5,0},
    {ROOM_MANDARIN_CENTER,4,4,0},{ROOM_MANDARIN_MART,3,5,0},
    {ROOM_RADIO_B1,38,2,0},{ROOM_RADIO_B1,29,3,0},{ROOM_RADIO_B1,38,10,0},
    {ROOM_RADIO_B1,34,15,0},{ROOM_RADIO_B1,35,22,0},{ROOM_RADIO_B1,23,37,0},
    {ROOM_RADIO_B1,9,33,0},{ROOM_RADIO_B1,8,27,0},{ROOM_RADIO_B1,15,10,0},
    {ROOM_RADIO_B1,8,12,0},{ROOM_RADIO_B1,4,18,0},{ROOM_RADIO_B1,1,3,0},
    {ROOM_RADIO_B1,35,31,0},{ROOM_RADIO_B1,35,37,0},
    {ROOM_RADIO_B2,7,12,0},{ROOM_RADIO_B2,7,6,0},
    {ROOM_RADIO_LOBBY,3,10,0},{ROOM_RADIO_LOBBY,8,7,0},{ROOM_RADIO_LOBBY,3,3,0},
    {ROOM_MILLSWEET_LAB,5,6,0},{ROOM_MILLSWEET_LAB,10,3,0},{ROOM_MILLSWEET_LAB,5,8,0},
    {ROOM_MAGIKARP_HOUSE,3,5,0},{ROOM_SUNBURST_CENTER,4,5,0},
    {ROOM_MATEOS_HOUSE,5,6,0},{ROOM_MATEOS_HOUSE,8,10,0},{ROOM_MATEOS_HOUSE,2,7,0},
    {ROOM_GLASSBLOWERS_HOUSE_1,4,6,0},{ROOM_GLASSBLOWERS_HOUSE_2,4,6,0},
    {ROOM_CURIO_SHOP,6,5,0},{ROOM_CURIO_SHOP,6,8,0},{ROOM_SUNBURST_HOUSE,4,5,0},
    {ROOM_ROUTE_55_MANIACS_HOUSE,4,5,0},{ROOM_PINKAN_HOUSE,3,5,0},
    {ROOM_RADIO_B1,8,12,0},{ROOM_MILLSWEET_LAB,5,6,0},{ROOM_PINKAN_HOUSE,3,5,0},
    // Cross each new gate, the two stations and the snowy town.
    {ROOM_FUKUHARA_CENTER,5,6,0},{ROOM_ROUTE_56_GATE,6,7,0},
    {ROOM_ROUTE_57_GATE,5,7,0},{ROOM_SHELL_HOUSE,6,7,0},
    {ROOM_ROUTE_58_GATE,5,6,0},{ROOM_NAVEL_LOWER,6,8,0},
    {ROOM_NAVEL_UPPER,6,8,0},{ROOM_NAVEL_HOUSE,6,7,0},
    {ROOM_NAVEL_CENTER,5,6,0},{ROOM_NAVEL_MART,5,7,0},
    {ROOM_ROUTE_59_GATE,6,7,0},{ROOM_NAVEL_LOWER,6,8,0},
    {ROOM_NAVEL_UPPER,6,8,0},{ROOM_SHELL_HOUSE,6,7,0},
    {ROOM_NAVEL_LOWER,6,5,0},{ROOM_NAVEL_UPPER,6,5,0},
    // Meet Quackenpoker beside the workbench and from the center aisle.
    {ROOM_MILLSWEET_LAB,5,3,1},{ROOM_MILLSWEET_LAB,6,4,1},
    // Kinnow's entrances, both sides of its extra aisle and every local.
    {ROOM_KINNOW_CENTER,2,7,0},{ROOM_KINNOW_CENTER,3,3,1},
    {ROOM_KINNOW_CENTER,1,6,2},{ROOM_KINNOW_CENTER,9,5,3},
    {ROOM_KINNOW_MART,3,7,0},{ROOM_KINNOW_MART,3,3,1},
    {ROOM_KINNOW_MART,8,2,2},{ROOM_KINNOW_MART,5,3,3},{ROOM_KINNOW_MART,11,3,0},
    {ROOM_KINNOW_SKATE,4,7,0},{ROOM_KINNOW_SKATE,2,3,1},
    {ROOM_KINNOW_SKATE,7,3,2},{ROOM_KINNOW_SKATE,2,5,3},{ROOM_KINNOW_SKATE,7,2,0},
    {ROOM_KINNOW_MAIL,3,7,0},{ROOM_KINNOW_MAIL,7,3,1},
    {ROOM_KINNOW_MAIL,2,2,2},{ROOM_KINNOW_MAIL,7,5,3},{ROOM_KINNOW_MAIL,8,5,0},
    // The two free stools on the short side of the table need a
    // different angle from Orange's seat beside the Lass.
    {ROOM_KINNOW_CENTER,0,7,2},{ROOM_KINNOW_CENTER,7,6,3},
    {ROOM_KINNOW_CENTER,7,7,3},{ROOM_KINNOW_CENTER,8,4,3},
    // Switch just the bed between frames, then restore the same view.
    // This exercises both directions of the single-page floor update.
    {ROOM_CURIO_SHOP,6,8,0},{ROOM_CURIO_SHOP,6,8,0},{ROOM_CURIO_SHOP,6,8,0},
    // Show each delivery and make sure it left its display at the shop.
    {ROOM_HOME_1F,5,5,0},{ROOM_HOME_2F,3,3,0},{ROOM_CURIO_SHOP,6,5,0},
};
enum { TICKS=6, SHOTS=sizeof(looks)/sizeof(*looks) };
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    Game g;
    start_game(&g);
    adventure_init(&a,&g,8);adventure_quick(&a,&g);
    scene_init();hud_init();kernel_init();
    unsigned shot=0,tick=0;
    a.mode=PLAY_ROOM;a.female=true;g.clock.source=13*3600;
    for(;;) {
        surface_t *f=display_get();
        if(!tick) {
            memset(&a.story,0,sizeof(a.story));
            a.islands.curio=shot>=SHOTS-3?0x2fc:shot==SHOTS-5?1<<9:0;
            cast(&a.story,&looks[shot],&g);
            if(shot==SHOTS-2) {
                a.story.room_reveal=3;
                a.prima=true;
                a.doll=BD_PIKACHU_PARTNER;
            }
        }
        g.time=9.82f+.0333333f*tick;
        uint32_t start=TICKS_READ();
        scene_story(&g,&a,f);
        uint32_t work=TICKS_READ()-start;
        unsigned words[]={0x951,shot,tick,work*10000.f/TICKS_PER_SECOND,SHOTS};
        uint16_t *px=f->buffer;
        for(int k=0;k<5;k++)for(int i=0;i<12;i++) {
            uint16_t c=words[k]&(1u<<i)?0xffff:1;
            for(int x=0;x<4;x++)px[12+k*48+i*4+x]=c;
        }
        if(++tick==TICKS) {tick=0;if(++shot==SHOTS)shot=0;}
        display_show(f);
    }
}
