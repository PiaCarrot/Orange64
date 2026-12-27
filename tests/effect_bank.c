// Sweep every sound and a deliberately awkward mix with interruptions.
// Check the actual signed output, including the music underneath a jingle.
#include "../src/cries.c"

static short stereo[2*BLOCK];
static uint32_t fingerprint=2166136261u;
static uint64_t cycles;
static unsigned ticks,frames,hits,worst;
static uint32_t calls=2166136261u;
static unsigned species,played,slowest;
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
    // Keep the effects fingerprint stable when a contributor changes a
    // recording. Still exercise overlapping calls in this sequence.
    for(unsigned i=0;i<n;i++) {
        add(v?v[i]:0);
        add(stereo[2*i]);
        add(stereo[2*i+1]);
    }
    if(sequence)cry_mix(stereo,n);
}
static bool sweep_cries(void) {
    // A long replacement for the last overlapping call may still be
    // playing when the effects test ends. Drain it before counting PCM.
    if (!species && (voice.frames || queued.frames)) {
        memset(stereo,0,sizeof(stereo));
        cry_mix(stereo,BLOCK);
        return false;
    }
    if(!voice.frames && !queued.frames) {
        if(species==BD_NUM_DEX_POKEMON)return true;
        cry_start(++species);
        assert(queued.frames);
    }
    unsigned n=voice.frames?voice.frames:queued.frames;
    if(n>BLOCK)n=BLOCK;
    memset(stereo,0,sizeof(stereo));
    uint32_t start=TICKS_READ();
    cry_mix(stereo,n);
    uint32_t elapsed=TICKS_READ()-start;
    if(elapsed>slowest)slowest=elapsed;
    assert(!voice.rate || !ded.failed);
    for(unsigned i=0;i<n;i++) {
        assert(stereo[2*i]==stereo[2*i+1]);
        calls=(calls^(uint16_t)stereo[2*i])*16777619u;
    }
    played+=n;
    return false;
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
    bool complete=false;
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
                if(step>=256) {
                    if(sweep_cries()) { complete=true; break; }
                    continue;
                }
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
        // Present all four records only after the last cry's true end.
        static unsigned bank;
        unsigned ready=complete?256:0;
        unsigned a[]={0x681,ready,hits,fingerprint,fingerprint>>12,fingerprint>>24,key};
        unsigned b[]={0x682,ready,frames,frames>>12,worst/47,cycles/ticks/47,(worst/47)>>12};
        unsigned c[]={0x683,ready,species,calls,calls>>12,calls>>24,slowest/47};
        unsigned d[]={0x684,ready,played,played>>12,played>>24,slowest/47,(slowest/47)>>12};
        unsigned *rows[]={a,b,c,d};
        unsigned *v=rows[bank++%4];
        for(int k=0;k<7;k++)for(int i=0;i<12;i++) {
            uint16_t c=v[k]&(1u<<i)?0xffff:1;
            for(int y=5;y<9;y++)for(int x=0;x<4;x++)
                fb[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
        }
        display_show(s);
    }
}
