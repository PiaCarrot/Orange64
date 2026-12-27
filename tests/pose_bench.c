// Compare the same seekable animations from two banks, in both DMA orders.
// This isolated ROM reads its own DFS. A nonzero result indicates a mismatch.
#include <libdragon.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>

#include "pose_dma.h"
#include "pose_stream.h"

static MotionCache cache[2];
static uint8_t scratch[2][POSE_BYTES+32] __attribute__((aligned(16)));

#include "bench_display.h"

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,2,GAMMA_NONE,FILTERS_RESAMPLE);
    assert(dfs_init(DFS_DEFAULT_LOCATION)==DFS_ESUCCESS);
    pi_addr_t start=dfs_rom_addr("poses.bin");
    assert(start);
    uint32_t header[4] __attribute__((aligned(16)));
    read_motion(header,start,16);
    for(unsigned pass=0;pass<3;pass++) {
        pi_addr_t pos=start+16;
        uint64_t ticks[2]={0};
        unsigned error=0,done=0;
        for(unsigned i=0;i<header[0];i++) {
            uint32_t row[4] __attribute__((aligned(16)));
            read_motion(row,pos,16);
            pos+=16;
            unsigned count=row[0],bones=row[1];
            for(int k=0;k<2;k++) {
                uint32_t before=TICKS_READ();
                unsigned span=motion_open(cache+k,pos,row[k+2],count,bones,header[2+k]>=7,read_motion);
                ticks[k]+=(uint32_t)(TICKS_READ()-before);
                if(!span || span!=row[k+2] || ((cache[k].unit==16)!=(header[2+k]==5)))error|=1u<<k;
                pos+=row[k+2];
            }
            if(error)break;
            memset(scratch,0x5a,sizeof(scratch));
            data_cache_hit_writeback_invalidate(scratch,sizeof(scratch));
            for(unsigned j=0;j<count;j++) {
                const uint32_t *words[2];
                for(unsigned side=0;side<2;side++) {
                    unsigned k=side^(pass&1);
                    uint32_t before=TICKS_READ();
                    words[k]=motion_seek(cache+k,j,scratch[k]+16,read_motion);
                    ticks[k]+=(uint32_t)(TICKS_READ()-before);
                    if(!words[k])error|=4u<<k;
                }
                if(!error && memcmp(words[0],words[1],(3*bones+2)*4))error|=16;
                if(error)break;
                done++;
            }
            for(int k=0;k<2;k++)motion_keep(cache+k,count-1);
            for(int k=0;k<2;k++)for(int j=0;j<16;j++)
                if(scratch[k][j]!=0x5a || scratch[k][POSE_BYTES+16+j]!=0x5a)error|=32;
            if(error)break;
        }
        unsigned us[2];
        for(int k=0;k<2;k++)us[k]=ticks[k]*1000000/TICKS_PER_SECOND;
        result(pass+1,done,us[0],us[1],header[1],error);
        wait_ms(120);
        if(error)break;
    }
    for(;;)wait_ms(1000);
}
