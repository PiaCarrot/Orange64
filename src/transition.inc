#include "wipe.inc"
void hud_wipe(surface_t *frame,float left,bool scatter,uint32_t seed) {
    // Original map is 20x18 tiles. Edge division covers all 240 lines
    // without assuming that a tile scales to an integer number of rows.
    int tick=(int)(.5f+left*30);
    static uint8_t pattern[360];
    static uint32_t last_seed;
    static bool init;
    if(scatter && (!init || last_seed!=seed)) {
        uint16_t index[360];
        last_seed=seed;
        init=true;
        memset(pattern,255,sizeof(pattern));
        for(int i=0;i<360;i++)index[i]=i;
        for(int i=0;i<192;i++) {
            seed=seed*1664525u+1013904223u;
            int j=i+((seed>>9)%(360-i));
            pattern[index[j]]=i/12;
            index[j]=index[i];
        }
    }
    rdpq_attach(frame,NULL);
    rdpq_set_mode_fill(RGBA32(0,0,0,255));
    if(tick<=2) rdpq_fill_rectangle(0,0,320,240);
    else for(int y=0;y<18;y++) {
        int first=-1;
        for(int x=0;x<=20;x++) {
            bool covered=x<20 && (scatter?pattern[y*20+x]<=18-tick:wipe_time[y][x]<=23-tick);
            if(covered && first<0)first=x;
            if(!covered && first>=0) {
                rdpq_fill_rectangle(first*16,y*240/18,x*16,(y+1)*240/18);
                first=-1;
            }
        }
    }
    rdpq_detach_wait();
}
#include "versus.inc"
