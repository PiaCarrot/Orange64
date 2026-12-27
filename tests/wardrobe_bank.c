// Read the pages in nonsequential order through the real cartridge loader.
// The host compares their entire contents with the original .model files.
#include "../src/actors.c"

unsigned wardrobe_count(void) {return COACH_COUNT;}
int wardrobe_professor(void) {return actor_costume(COACH_LOCAL_QUACKENPOKER);}
bool wardrobe_wide(int role) {
    const CoachAsset *a=kit(role);
    if(!a)return false;
    for(unsigned i=0;i<sizeof(wide_coaches)/sizeof(*wide_coaches);i++) {
        const WideCoach *w=wide_coaches+i;
        if(w->full==a->at)return w->bytes && w->bytes<a->bytes;
    }
    return false;
}

uint32_t wardrobe_verify(unsigned index) {
    static uint8_t arena[PAGE_SIZE+PAGE_MARGIN+32] __attribute__((aligned(16)));
    static const unsigned order[]={3,1,0,2};
    assert(index>=1 && index<=COACH_COUNT);
    const CoachAsset *a=coach_asset+index;
    if(!a->bytes || a->face)return 0;
    uint32_t sum=2166136261u;
    for(unsigned page=0;page<4;page++) {
        memset(arena,0xa5,sizeof(arena));
        uint8_t *pixels=arena+16;
        fetch_portrait(pixels,a,order[page]);
        for(int j=0;j<16;j++)assert(arena[j]==0xa5 && arena[sizeof(arena)-1-j]==0xa5);
        for(int j=0;j<PAGE_SIZE;j++)sum=(sum^pixels[j])*16777619u;
    }
    return sum;
}

bool wardrobe_open(float t,int a,int b) {
    return !eyes_closed(t,a) && !eyes_closed(t,b);
}
