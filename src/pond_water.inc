// POND_WATER shares swimming collision with the sea. Use the preserved
// ground type for shading, even on cells occupied by a fishing event.
// Pages are eight world units square. The only tagged pages sharing
// water with another material are the two covered by Millsweet Falls.
enum { SEA_POND=SEA_CURRENT+2 };
static void pond_pages(void) {
    for(int z=0;z<HEIGHT;z+=2)for(int x=0;x<WIDTH;x+=2) {
        if(ground_at(x,z)!='p')continue;
        // Alpha-cut banks wander a few texels across the collision
        // line. Include the adjoining edge of a page at the ranch.
        for(int j=(z-1)/8;j<=(z+2)/8;j++)for(int i=(x-1)/8;i<=(x+2)/8;i++)
            if((unsigned)i<COLS && (unsigned)j<ROWS && sea[j][i]!=SEA_DRY)
                sea[j][i]=SEA_POND;
    }
}

// A dark, cool middle with a band of shallow celadon at the bank.
// Sample the surrounding quadrants so adjacent pages agree on every edge.
static Color pond_tint(int x,int z) {
    int depth=0;
    for(int j=-3;j<=3;j+=2)for(int i=-3;i<=3;i+=2)
        depth+=ground_at(x+i,z+j)=='p';
    static const Color colors[]={
        0xbaf0c6,0xa6edc4,0x95e6be,0x86ddbc,0x76d8b7,0x69d2b4,
        0x59c9b2,0x52bdad,0x4ab8ac,0x46b1aa,0x3eaca8,0x3ca7a6,
        0x389fa5,0x339da2,0x309ba3,0x2e98a2,0x2993a1
    };
    return colors[depth];
}

// Soft highlights over the reflected scene. I8 keeps the subtle changes
// in value continuous, even when the camera is low over a pool.
static void pond_texture(void) {
    static uint8_t sheen[32][64] __attribute__((aligned(16)));
    if(!sheen[0][0]) {
        float sine[64];
        for(int i=0;i<64;i++)sine[i]=sinf(i*.09817477f);
        for(int y=0;y<32;y++)for(int x=0;x<64;x++) {
            int p=2*y+(int)(3*sine[x]+2*sine[(3*x+2*y)&63]);
            float a=sine[(p+x)&63],b=sine[(2*p-x)&63],c=sine[(3*p+x)&63];
            float light=fmaxf(0,a+b+.46f*c-1.1f);
            sheen[y][x]=(int)fminf(255,224+6*a+5*b+2*c+12*light*light);
        }
        data_cache_hit_writeback(sheen,sizeof(sheen));
    }
    atlas_end();
    surface_t img=surface_make_linear(sheen,FMT_I8,64,32);
    rdpq_texparms_t sampler={
        .s={.repeats=REPEAT_INFINITE,.translate=4.1f+3.2f*wave_sin(clock_s*.51f)},
        .t={.repeats=REPEAT_INFINITE,.translate=2.3f+1.6f*wave_sin(clock_s*.67f)}
    };
    rdpq_tex_upload(TILE0,&img,&sampler);
}

static bool pond_mirror(void);
static void pond_circles(void);
