#include "overworld.h"
#include <math.h>
#include <stdio.h>
#include <assert.h>
#include <stdint.h>

// Independent point-in-trapezoid test. Every sector containing a point
// inside the camera's ground footprint must be included by the row walker.
static void check_view(float x,float z,float sn,float cs,float range,float width) {
    OverworldStep state;
    overworld_start(&state,x,z,sn,cs,range,width);
    OverworldSlice s;
    bool seen[ROWS][COLS]={0};
    unsigned slices=0;
    do {
        s=overworld_step(&state);
        assert(isfinite(state.current_y) && isfinite(state.min_x) && isfinite(state.max_x));
        assert(0<=s.min_x && s.min_x<=s.max_x && s.max_x<=COLS && s.y>=0 && s.y<ROWS);
        for(int i=s.min_x;i<s.max_x;i++) {
            assert(!seen[s.y][i]);
            seen[s.y][i]=true;
        }
        assert(++slices<80);
    } while(s.has_more);
    for(int j=0;j<ROWS;j++) for(int i=0;i<COLS;i++)
        for(int sample=0;sample<5;sample++) {
            float u=i*8-x+(sample==4?4.f:sample&1?.02f:7.98f);
            float v=j*8-z+(sample==4?4.f:sample&2?.02f:7.98f);
            float ahead=-u*sn-v*cs;
            float lateral=fabsf(u*cs-v*sn);
            float edge=5+(width-5)*(ahead+3)/(range+3);
            if (ahead> -2.999f && ahead<range-.001f && lateral<edge-.001f)
                assert(seen[j][i]);
        }
}

int main(void) {
    static const float places[][2]={{0,0},{WIDTH,HEIGHT},{0,HEIGHT},{WIDTH,0},{-9,105},
        {WEST+122,225},{WEST+24,90},{WEST+115.5f,135.5f},{WEST+40,109},
        {WEST+67.5f,138.5f},{WEST+144,149},{WEST+82,104},
        {17.5f,169.5f},{WEST+1,169},{25,188}};
    static const int axis[]={0,1,0,-1};
    unsigned checked=0;
    for (unsigned i=0;i<sizeof(places)/sizeof(places[0]);i++) for(unsigned j=0;j<72;j++) {
        float a=j*6.283185307f/72;
        float sn=j%18?sinf(a):axis[j/18],cs=j%18?cosf(a):axis[(j/18+1)%4];
        check_view(places[i][0],places[i][1],sn,cs,73,54.64f);
        check_view(places[i][0],places[i][1],sn,cs,58,45);
        checked+=2;
    }
    printf("Checked %u sector footprints including all four axes and map boundaries\n",checked);
}
