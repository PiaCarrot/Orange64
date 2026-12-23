// In the distant chain of reefs, four outcrops share a single RSP
// dispatch. Eight vertices per outcrop form four faces and a tilted cap.
// Restart on every cap and every neighbouring rock, with at most 32
// vertices resident so the microcode has space for the index stream.
enum { STACK_POINTS=8, STACK_INDICES=14, STACK_BATCH=4 };
static int16_t shoal_strip[STACK_BATCH][STACK_INDICES*STACK_BATCH] __attribute__((aligned(16)));

static void shoal_init(void) {
    static const uint16_t sequence[STACK_INDICES]={0,4,1,5,2,6,3,7,0,4,0x8000,1,3,2};
    for(int i=1;i<=STACK_BATCH;i++) {
        int16_t *p=shoal_strip[i-1];
        for(int j=0;j<i;j++)for(int k=0;k<STACK_INDICES;k++) {
            int index=sequence[k]+j*STACK_POINTS;
            p[STACK_INDICES*j+k]=index | ((j && !k)?0x8000:0);
        }
        t3d_indexbuffer_convert(p,i*STACK_INDICES);
    }
    data_cache_hit_writeback(shoal_strip,sizeof(shoal_strip));
}
static void shoal_draw(T3DVertPacked *dst,unsigned pairs) {
    assert(!(pairs&1));
    for(unsigned i=0;i<pairs;i+=2*STACK_BATCH) {
        unsigned n=(pairs-i)/2;
        if(n>STACK_BATCH)n=STACK_BATCH;
        t3d_vert_load(dst+2*i,0,STACK_POINTS*n);
        t3d_tri_draw_strip_and_sync(shoal_strip[n-1],STACK_INDICES*n);
    }
}
