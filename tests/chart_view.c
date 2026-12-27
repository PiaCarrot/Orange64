// Survey every destination in the real HUD. The selected place can be in
// another district, and travel may originate from a save at any landing.
#include "../src/scene.h"

enum { VIEWS=2*AREAS+4, TICKS=4 };
static void select_view(Game *g,int shot) {
    int current=shot<AREAS?VALENCIA:(shot-AREAS)%AREAS;
    int target=shot%AREAS;
    if(shot>=AREAS*2) {
        switch(shot-AREAS*2) {
        case 0:current=target=VALENCIA;break;
        case 1:current=ROUTE51;target=THICKET;break;
        case 2:current=target=MIKAN;break;
        default:current=target=VALENCIA;break;
        }
    }
    g->map=true;
    g->shore_lock=shot<AREAS || shot==2*AREAS;
    g->selection=target;
    g->area=current;
    g->district=shores[current].district;
    g->x=landing[current][0]+.5f;
    g->z=landing[current][1]+.5f;
    g->mute_music=shot>=AREAS;
    g->clock.hardware=shot>=AREAS;
    g->clock.source=shot%2?22*3600:15*3600+37*60;
    g->clock.weekday=3;
    g->found=shot>=AREAS?shore_total():0;
    field_visit(&g->visited,current);
    field_visit(&g->visited,VALENCIA);
    if(!shot || shot==2*AREAS) {
        g->x-=7;
        g->z+=10;
        g->clock.hardware=g->mute_music=false;
        g->found=0;
    }
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    Game g;
    start_game(&g);hud_init();
    unsigned shot=0,tick=0;
    for(;;) {
        surface_t *f=display_get();
        if(!tick)select_view(&g,shot);
        uint32_t start=TICKS_READ();
        if(shot>=VIEWS-2)hud_travel(&g,f);
        else hud_draw(&g,f);
        uint32_t work=TICKS_READ()-start;
        unsigned words[]={0x95b,shot,tick,work*10000.f/TICKS_PER_SECOND,VIEWS};
        uint16_t *px=f->buffer;
        for(int k=0;k<5;k++)for(int i=0;i<12;i++) {
            uint16_t c=words[k]&(1u<<i)?0xffff:1;
            for(int x=0;x<4;x++)px[12+k*48+i*4+x]=c;
        }
        if(++tick==TICKS) {tick=0;if(++shot==VIEWS)shot=0;}
        display_show(f);
    }
}
