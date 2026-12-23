// Test the production floor sampler against the two triangles sent to
// Tiny3D for every playable grid cell. Use the actual big-endian ROM data.
#include "overworld.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static GroundSample heightmap[FIELD_ROWS][FIELD_COLS];
static unsigned triangles, samples, shifted;

static void load_ground(void) {
    FILE *f=fopen("art/ground.ci8","rb");
    assert(f && fseek(f,(512+2*ROWS*COLS+15)&~15,SEEK_SET)==0);
    for(int v=0;v<FIELD_ROWS;v++) for(int u=0;u<FIELD_COLS;u++) {
        unsigned char b[4];
        assert(fread(b,1,4,f)==4);
        heightmap[v][u]=(GroundSample){(int16_t)(b[0]*256+b[1]),b[2],b[3]};
        if(b[3]&240) shifted++;
    }
    assert(shifted>0 && !ferror(f));
    fclose(f);
    // Decode the compact ROM copy independently in the host byte order.
    f=fopen("build/terrain.bin","rb");
    long start=(512+2*ROWS*COLS+15)&~15;
    assert(f && fseek(f,0,SEEK_END)==0);
    long bytes=ftell(f)-start;
    assert(bytes>(long)sizeof(GroundMap) && bytes<(long)sizeof(heightmap));
    assert(fseek(f,start,SEEK_SET)==0);
    GroundMap *map=malloc((size_t)bytes);
    assert(map);
    unsigned count=(bytes-sizeof(*map))/sizeof(GroundSample);
    for(int i=0;i<GROUND_WORDS;i++) {
        int hi=fgetc(f),lo=fgetc(f);
        assert(hi>=0 && lo>=0 && hi*256u+lo+15<count);
        map->base[i]=hi*256+lo;
    }
    for(unsigned i=0;i<count;i++) {
        unsigned char b[4];
        assert(fread(b,1,4,f)==4);
        map->samples[i]=(GroundSample){(int16_t)(b[0]*256+b[1]),b[2],b[3]};
    }
    assert(fgetc(f)==EOF);
    fclose(f);
    ground_init(map);
    for(int v=0;v<FIELD_ROWS;v++) for(int u=0;u<FIELD_COLS;u++) {
        GroundSample expected=heightmap[v][u];
        int16_t p[3];
        uint32_t ink=ground_vertex(u*2,v*2,p);
        assert(p[1]==expected.elevation);
        assert(p[0]==(u*2-WIDTH/2)*128+80*(!!(expected.detail&16)-!!(expected.detail&32)));
        assert(p[2]==(v*2-HEIGHT/2)*128+80*(!!(expected.detail&64)-!!(expected.detail&128)));
        assert(ink==expected.brightness*0x010101u+(expected.detail&15));
        assert(vertex_y(u*2,v*2)==expected.elevation/128.f);
    }
}

typedef struct { float x,y,z; } Point;
static Point field_vertex(int x,int z) {
    int16_t p[3];
    ground_vertex(x,z,p);
    return (Point){p[0]/128.f+WIDTH/2,p[1]/128.f,p[2]/128.f+HEIGHT/2};
}

static void diagonal(Point a,Point b,Point c) {
    float area=(b.x-a.x)*(c.z-a.z)-(c.x-a.x)*(b.z-a.z);
    assert(area>.001f);
    triangles++;
    // Include every shared edge and vertex, as well as the interior.
    for(int i=0;i<=8;i++) for(int j=0;j<=8-i;j++) {
        int k=8-i-j;
        float x=(a.x*i+b.x*j+c.x*k)*.125f;
        float z=(a.z*i+b.z*j+c.z*k)*.125f;
        if(x>=WIDTH || z>=HEIGHT) continue;
        float expected=(a.y*i+b.y*j+c.y*k)*.125f;
        float actual=ground_y(x,z);
        if(!(fabsf(expected-actual)<.0001f)) {
            fprintf(stderr,"Mismatch at %g,%g (%.6f vs %.6f)\n",x,z,expected,actual);
            assert(0);
        }
        samples++;
    }
}

// A ledge has an uphill tread, an impassable face and a lower landing.
// Check every accessible lane, including the corners and the tidal ledges.
static void ledge_check(void) {
    int tests=0,tides=0;
    Game g;
    start_game(&g);
    for(int z=1;z<HEIGHT;z++) for(int x=1;x<WIDTH;x++) {
        char t=tile(x,z);
        if(t!='v' && t!='>') continue;
        int dx=t=='>',dz=t=='v';
        if(solid(tile(x-dx,z-dz)) || solid(tile(x+2*dx,z+2*dz))) continue;
        float a=x+.5f-dx,b=z+.5f-dz;
        float drop=ground_y(a,b)-ground_y(a+3*dx,b+3*dz);
        bool tidal=ground_at(x,z)=='o';
        if(!tidal && drop<.02f) {
            fprintf(stderr,"Non-descending ledge %c at %d,%d (%.3f)\n",t,x,z,drop);
            assert(0);
        }
        for(int rate=20;rate<=60;rate+=10) {
            g=(Game){.x=a,.z=b,.dialog=-1,.nearby=-1};
            float dt=1.f/rate;
            int ticks=0;
            while(!g.hop && ticks++<rate)update(&g,(Controls){.right=dx,.up=-dz},dt);
            assert(g.hop==1);
            int airtime=0;
            while(g.hop>0) {
                assert(airtime++<rate);
                update(&g,(Controls){.right=-dx,.up=dz},dt);
            }
            assert(fabsf(airtime*dt-HOP_SECONDS)<=dt+.0001f);
            assert(fabsf(g.x-(a+3*dx))<.002f && fabsf(g.z-(b+3*dz))<.002f);
            for(int tick=0;tick<rate/2;tick++)
                update(&g,(Controls){.right=-dx,.up=dz},dt);
            assert(!g.hop && g.x>=x+2*dx && g.z>=z+2*dz);
            tests++;tides+=tidal;
        }
    }
    assert(tests>=260 && tides>0);
    printf("Passed %d one-way jumps including %d tidal crossings at 20-60 Hz\n",tests,tides);
}

int main(void) {
    load_ground();
    for(int z=0;z<HEIGHT;z+=2) for(int x=0;x<WIDTH;x+=2) {
        Point a=field_vertex(x,z),b=field_vertex(x+2,z);
        Point c=field_vertex(x,z+2),d=field_vertex(x+2,z+2);
        diagonal(a,b,d);diagonal(a,d,c);
    }
    printf("Verified %u triangles, %u height samples and %u displaced vertices\n",triangles,samples,shifted);
    ledge_check();
}
