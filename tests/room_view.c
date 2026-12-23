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
            cast(&a.story,&looks[shot],&g);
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
