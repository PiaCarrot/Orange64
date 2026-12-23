// Sweep every sound and a deliberately awkward mix with interruptions.
// Check the actual signed output, including the music underneath a jingle.
#include "../src/cries.c"

static short stereo[2*BLOCK];
static uint32_t fingerprint=2166136261u,cycles;
static unsigned ticks,frames,hits,worst;
static void add(int16_t x) {
    fingerprint=(fingerprint^(uint16_t)x)*16777619u;
}
static bool active(void) {
    for(int k=0;k<3;k++)if(fx[k].now.frames || fx[k].next.frames)return true;
    return false;
}
static void render(unsigned n,bool sequence) {
    for(unsigned i=0;i<2*n;i++)stereo[i]=(int16_t)(829*ticks+41*i);
    uint32_t start=TICKS_READ();
    const short *v=sfx_block(stereo,n);
    uint32_t elapsed=TICKS_READ()-start;
    if(elapsed>worst)worst=elapsed;
    ticks++;
    cycles+=elapsed;
    if(sequence)cry_mix(stereo,n);
    for(unsigned i=0;i<n;i++) {
        add(v?v[i]:0);
        add(stereo[2*i]);
        add(stereo[2*i+1]);
    }
}
static void overlap(int step) {
    switch(step) {
    case 0: sfx_start(SFX_MEGA_TRANSFORMATION);sfx_start(SFX_DAMAGE);sfx_start(SFX_MENU);break;
    case 4: cry_start(1);break;
    case 7: sfx_start(SFX_SWITCH_POCKETS);sfx_start(SFX_SUPER_EFFECTIVE);break;
    case 13: sfx_start(SFX_THROW_BALL);break;
    case 14: sfx_start(SFX_BALL_POOF);break;
    case 15: sfx_start(SFX_READ_TEXT_2);break;
    case 16: cry_start(4);break;
    case 17: sfx_start(SFX_SAVE);sfx_start(SFX_NOT_VERY_EFFECTIVE);break;
    case 43: sfx_start(SFX_LEVEL_UP);break;
    }
}
int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    int status=dfs_init(DFS_DEFAULT_LOCATION);
    assert(status==0);
    unsigned key=0,step=0;
    for(;;) {
        surface_t *s=display_get();
        uint16_t *fb=s->buffer;
        for(int k=0;k<24;k++) {
            if(!active() && key<255) {
                do {
                    sfx_start(++key);
                } while(!active() && key<255);
                if(active())hits++;
            }
            if(key==255 && (!active() || step)) {
                if(step>=256)break;
                overlap(step++);
                render(step%5==2?65:step%3==1?511:378,true);
            } else {
                int left=0;
                for(int j=0;j<3;j++)left+=fx[j].now.frames+fx[j].next.frames;
                unsigned n=ticks%4==2?433:BLOCK;
                if(n>(unsigned)left)n=left;
                assert(n>0);
                frames+=n;
                render(n,false);
            }
        }
        // Two alternating records, so the spectator can read all 12 words.
        static unsigned bank;
        unsigned a[]={0x681,step,hits,fingerprint,fingerprint>>12,fingerprint>>24,key};
        unsigned b[]={0x682,step,frames,frames>>12,worst/47,cycles/ticks/47,ticks>>4};
        unsigned *v=(bank++&1)?a:b;
        for(int k=0;k<7;k++)for(int i=0;i<12;i++) {
            uint16_t c=v[k]&(1u<<i)?0xffff:1;
            for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                fb[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
        }
        display_show(s);
    }
}
