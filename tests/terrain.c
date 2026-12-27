// Test the production floor sampler against the two triangles sent to
// Tiny3D for every playable grid cell. Use the actual big-endian ROM data.
#include "overworld.h"
#include "shore_archive.h"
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
    ground_init(map,DIST_VALENCIA);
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

// Read the packed banks independently of the build tools. In particular,
// a shared point at the rim of a pit has two valid heights. The side that
// owns the movement square must win, including on a sector boundary.
static uint32_t read_word(FILE *f) {
    unsigned char b[4];
    assert(fread(b,1,4,f)==4);
    return (uint32_t)b[0]<<24 | (uint32_t)b[1]<<16 | (uint32_t)b[2]<<8 | b[3];
}

static GroundMap *load_shore(FILE *f,int id) {
    enum { offset=(512+2*ROWS*COLS+15)&~15 };
    assert(!fseek(f,16*(id+1),SEEK_SET));
    unsigned address=read_word(f);
    unsigned bytes=read_word(f)-offset;
    assert(bytes>=sizeof(GroundMap) && bytes<=24576 && !(bytes&3));
    GroundMap *data=malloc(bytes);
    assert(data && !fseek(f,address+offset,SEEK_SET));
    unsigned n=(bytes-sizeof(*data))/sizeof(GroundSample);
    for(int i=0;i<GROUND_WORDS;i+=2) {
        uint32_t pages=read_word(f);
        data->base[i]=pages>>16;
        data->base[i+1]=pages&65535;
        assert(data->base[i]+16u<=n && data->base[i+1]+16u<=n);
    }
    for(unsigned i=0;i<n;i++) {
        uint32_t v=read_word(f);
        data->samples[i]=(GroundSample){(int16_t)(v>>16),v>>8,v};
    }
    ground_init(data,id);
    return data;
}

static unsigned verify_splits(void) {
    unsigned total=0;
    for(int z=0;z<HEIGHT;z+=8)for(int x=0;x<WIDTH;x+=8) {
        uint16_t mask=0;
        for(int j=0;j<4;j++)for(int i=0;i<4;i++) {
            int a=x+i*2,b=z+j*2;
            const GroundCut *cut=ground_cut(a,b);
            if(!cut)continue;
            assert(cut->x==a && cut->z==b);
            mask|=1u<<(j*4+i);
            ++total;
            for(int k=0;k<4;k++) {
                assert(ground_corner(a,b,k)==cut->y[k]/128.f);
                // A step cannot share a vertex displaced by a shore bank.
                Point p=field_vertex(a+2*(k&1),b+(k&2));
                assert(p.x==a+2*(k&1) && p.z==b+(k&2));
            }
            for(int v=0;v<8;v++)for(int u=0;u<8;u++) {
                int m=u>v?u:v,l=u+v-m;
                int y=(8-m)*cut->y[0]+l*cut->y[3]+(m-l)*cut->y[u>v?1:2];
                assert(ground_y(a+u*.25f,b+v*.25f)==y/1024.f);
            }
        }
        assert(ground_splits(x,z)==mask);
    }
    return total;
}

static unsigned stairways;
static void verify_run(int x,int z,int length) {
    for(int lane=1;lane<=3;lane++) {
        float u=x+.5f*lane,top=ground_y(u,z-.01f),base=ground_y(u,z+length+.01f);
        assert(top>base+1);
        for(int i=0;i<=16;i++) {
            float expected=top+(base-top)*(i/16.f);
            assert(fabsf(ground_y(u,z+length*i/16.f)-expected)<.012f);
        }
    }
    ++stairways;
}

static void verify_stair(int x,int z) {
    verify_run(x,z,2);
}

static void verify_cape(Game *g) {
    // Check every reachable 2x2 square from the top of Rock Climb.
    // A wall on the north rim blocks an edge, not the standing surface.
    field_arrive(g,ROUTE51);
    int queue[WIDTH*HEIGHT/4]={48*WIDTH+156};
    bool seen[HEIGHT/2][WIDTH/2]={{false}};
    seen[24][78]=true;
    int count=1;
    for(int k=0;k<count;k++) {
        int x=queue[k]%WIDTH,z=queue[k]/WIDTH;
        float lo=100,hi=-100;
        for(int i=0;i<4;i++) {
            float h=ground_y(x+2*(i&1),z+(i&2));
            lo=fminf(lo,h);
            hi=fmaxf(hi,h);
        }
        assert(hi-lo<1.15f);
        for(int d=0;d<4;d++) {
            int u=x+2*((d==0)-(d==1)),v=z+2*((d==2)-(d==3));
            if((unsigned)u>=WIDTH || (unsigned)v>=HEIGHT || seen[v/2][u/2] || solid(tile(u,v)))continue;
            if(v!=z && (tile(u,v>z?v:z)=='u' || tile(u,v<z?v:z)=='d'))continue;
            queue[count++]=v*WIDTH+u;
            seen[v/2][u/2]=true;
        }
    }
    assert(count==102 && seen[63/2][169/2] && !seen[53/2][157/2]);
}

static void verify_ridge_trails(void) {
    // Route 50's tread art follows the full approach, not just its lower cell.
    const int flights[][2]={{88,24},{84,40},{80,88}};
    for(unsigned s=0;s<sizeof(flights)/sizeof(*flights);s++) {
        int x=flights[s][0],z=flights[s][1];
        float top=ground_y(x,z),base=ground_y(x,z+4);
        assert(top>base+2 && top<base+2.7f);
        for(int lane=1;lane<=3;lane++)for(int i=0;i<=32;i++) {
            float expected=top+(base-top)*(i/32.f);
            assert(fabsf(ground_y(x+lane*.5f,z+i*.125f)-expected)<.012f);
        }
    }
    assert(ground_y(89,35)<2 && ground_y(83,99)<2);
    // Route 51 has a gated rock face and two paths that meet at a hairpin.
    assert(ground_y(157,49)>4.5f && ground_y(157,53)<1);
    assert(ground_y(163,57)>4 && ground_y(167,57)>ground_y(163,57)+3);
    for(int x=167;x<=169;x++) {
        float top=ground_y(x,63),last=top;
        assert(top==ground_y(x,62) && top==ground_y(x,64));
        for(int i=0;i<=80;i++) {
            float h=ground_y(x,64+i*.125f);
            assert(h<=last+.001f && last-h<.063f);
            last=h;
        }
        assert(top-last>2);
    }
}

// Decode the actual district heights on both shoulders and along the
// centre of each bank. A painted patch on level turf is a bug.
static unsigned surface_drops(Game *g,int district) {
    unsigned total=0;
    for(int id=0;id<AREAS;id++) {
        const ShoreArea *m=&shores[id];
        if(m->district!=district)continue;
        field_arrive(g,id);
        for(int z=m->z;z<m->z+m->d;z+=2)for(int x=m->x;x<m->x+m->w;x+=2) {
            char face=tile(x,z);
            int dx=(face=='>')-(face=='<'),dz=face=='v';
            if(!dx && !dz)continue;
            int u=x+1-2*dx,v=z+1-2*dz;
            if(solid(tile(u,v)))continue; // outside of a convex join
            for(int lane=-1;lane<=1;lane++) {
                float i=u+.5f*(dx+lane*dz),j=v+.5f*(dz+lane*dx);
                float drop=ground_y(i,j)-ground_y(i+3*dx,j+3*dz);
                if(drop<.02f) {
                    fprintf(stderr,"Flat surface lip %c in area %d at %d,%d\n",face,id,u,v);
                    assert(0);
                }
            }
            total++;
        }
    }
    return total;
}

// Check the actual sides of the two floors that meet at a border,
// including private corners. Equal sea-level vertices alone would miss
// a cliff in a raised path on one side of a district change.
static void east_joins(int id) {
    static const struct {int first,second,x,z,length,horizontal;} joins[]={
        {DIST_FUKUHARA,DIST_KINNOW,212,68,64,0},
        {DIST_ROUTE57,DIST_GRAPEFRUITS,136,104,8,0},
        {DIST_ROUTE57,DIST_NAVEL,136,36,16,0},
        {DIST_ROUTE57,DIST_NAVEL,136,56,8,0},
        {DIST_NAVEL,DIST_GRAPEFRUITS,24,156,46,1},
        {DIST_NAVEL,DIST_GRAPEFRUITS,108,156,16,1},
        {DIST_GRAPEFRUITS,DIST_MORO,56,152,24,1},
        {DIST_GRAPEFRUITS,DIST_MORO,96,152,12,1}
    };
    static float saved[sizeof(joins)/sizeof(*joins)][64];
    for(unsigned i=0;i<sizeof(joins)/sizeof(*joins);i++) {
        int a=joins[i].first,b=joins[i].second;
        if(id!=a && id!=b)continue;
        int u=joins[i].horizontal,v=1-u;
        int x=joins[i].x+sea_origin_x(a)-sea_origin_x(id)-(id==a?2*v:0);
        int z=joins[i].z+sea_origin_z(a)-sea_origin_z(id)-(id==a?2*u:0);
        for(int k=0;k<joins[i].length;k++) {
            int corner=(id==a?2*u+v:0)+(k&1)*(u+2*v);
            float h=ground_corner(x+u*(k&~1),z+v*(k&~1),corner);
            if(id==a?b>id:a>id)saved[i][k]=h;
            else assert(saved[i][k]==h);
        }
    }
}

static bool dry_walk(int x,int z) {
    char floor=ground_at(x,z);
    return !solid(tile(x,z)) && floor!='~' && floor!=',' && floor!='o';
}

static unsigned east_walks(Game *g,int district) {
    unsigned total=0;
    for(int id=ROUTE56_WEST;id<AREAS;id++) {
        const ShoreArea *m=shores+id;
        if(m->district!=district)continue;
        field_arrive(g,id);
        for(int z=m->z;z<m->z+m->d;z+=2)for(int x=m->x;x<m->x+m->w;x+=2) {
            if(!dry_walk(x,z))continue;
            for(int n=0;n<2;n++) {
                int u=x+2*(1-n),v=z+2*n;
                if(!dry_walk(u,v))continue;
                if(n && (tile(x,z)=='d' || tile(u,v)=='u'))continue;
                for(int side=0;side<2;side++) {
                    int k=side*(2-n);
                    assert(ground_corner(x,z,k+n+1)==ground_corner(u,v,k));
                }
                total++;
            }
        }
    }
    return total;
}

static void shore_check(void) {
    FILE *f=fopen("filesystem/shores.bin","rb");
    assert(f);
    uint32_t magic=read_word(f),count=read_word(f),mask=read_word(f),reserved=read_word(f);
    assert(count==DISTRICTS && shore_archive_header(magic,count,mask,reserved));
    Game g;
    start_game(&g);
    unsigned patches=0,canopy=0,banks=0,walks=0;
    for(int id=1;id<DISTRICTS;id++) {
        GroundMap *data=load_shore(f,id);
        unsigned n=verify_splits();
        banks+=surface_drops(&g,id);
        if(id>=DIST_FUKUHARA) {
            east_joins(id);
            walks+=east_walks(&g,id);
        }
        patches+=n;
        assert((n!=0)==(id==DIST_CRYSTAL || id==DIST_PINKAN ||
                         (id>=DIST_FUKUHARA && id<=DIST_MORO) || id==DIST_FUKUHARA_PAST));
        if(id==DIST_TANGELO) {
            verify_cape(&g);
            verify_ridge_trails();
        } else if(id==DIST_SUNBURST) {
            field_arrive(&g,SUNBURST);
            for(int z=172;z<212;z++)for(int x=124;x<156;x++) {
                if(!forest(tile(x,z)))continue;
                assert(ground_y(x+.5f,z+.5f)>9);
                canopy++;
            }
            assert(canopy>=360);
            // Two stepped profiles, measured from the low approaches.
            assert(ground_y(141,191)<1.5f && ground_y(137,194)<1.7f);
            assert(ground_y(133,175)<1.1f && ground_y(133,170)>5);
            assert(ground_y(138,202)>4 && ground_y(138,205)-ground_y(138,202)>2);
            assert(ground_y(148,194)>5 && ground_y(151,194)-ground_y(148,194)>2);
        } else if(id==DIST_MANDARIN) {
            assert(ground_y(77,133)-ground_y(77,137)>2.5f);
            assert(ground_y(106,38)-ground_y(106,42)>10);
            assert(ground_y(108,28)>ground_y(106,38)+1);
        } else if(id==DIST_CRYSTAL) {
            const int stairs[][2]={{16,22},{60,26},{72,34},{40,46},{156,42},
                                   {52,182},{44,186},{172,166},{178,166}};
            for(unsigned i=0;i<sizeof(stairs)/sizeof(*stairs);i++)
                verify_stair(stairs[i][0],stairs[i][1]);
            for(int x=171;x<=181;x+=2) {
                assert(ground_y(x,181)==2.75f);
                assert(ground_y(x,179)==.125f);
            }
            assert(ground_y(175.5f,181.5f)-ground_y(175.5f,174.5f)==2.625f);
            // The south edge of the 1F exit is a wall, not a third hop.
            for(int x=31;x<38;x+=2)assert(ground_y(x,55.99f)-ground_y(x,56.01f)>.8f);
        } else if(id==DIST_PINKAN) {
            verify_stair(152,118);verify_stair(184,118);
            verify_stair(164,130);verify_stair(172,158);
            assert(ground_y(49,79)==1.5f && ground_y(48,70)>10);
            assert(ground_y(26,58)>9);
            assert(ground_y(169,141)==4.125f);
            assert(ground_y(173,163)==2.75f);
        } else if(id==DIST_FUKUHARA) {
            verify_stair(34,122);
            verify_run(166,94,6);
            assert(ground_y(169,87)>8 && ground_y(173,99)<1);
            assert(ground_y(133,109)>6 && ground_y(121,95)<1);
        } else if(id==DIST_KINNOW) {
            verify_stair(72,174);
            field_arrive(&g,KINNOW);
            // Check both sides of the seawall and the walk all the way to
            // the Showboat. Water shares no sloping triangles with the deck.
            for(int z=75;z<86;z++)for(int x=150;x<190;x++)
                assert(ground_y(x+.5f,z+.5f)==1.f);
            for(int z=86;z<104;z++)for(int x=150;x<192;x++) {
                bool dry=z<90?(x>=174 && x<178):(z<94 && x>=164 && x<184);
                float y=ground_y(x+.5f,z+.5f);
                assert(dry?y==1.f:y<.2f);
            }
            for(int x=134;x<138;++x) {
                float y=ground_y(x+.5f,98);
                assert(y==1.f);
                for(int i=1;i<=24;i++) {
                    float next=ground_y(x+.5f,98+.25f*i);
                    assert(next<=y && y-next<.04f);
                    y=next;
                }
                assert(y==.5625f);
            }
        } else if(id==DIST_ROUTE57) {
            assert(ground_y(107,65)-ground_y(107,69)>1.9f);
            assert(ground_y(133,59)==.125f);
        } else if(id==DIST_GRAPEFRUITS) {
            verify_stair(140,82);verify_stair(164,110);
            verify_stair(164,114);verify_stair(112,138);
            assert(ground_y(89,129)==3.625f && ground_y(111,129)==3.625f);
            assert(ground_y(149,81)==5.25f && ground_y(155,101)==5.25f);
            assert(ground_y(99,129)==.125f && ground_y(149,85)==.125f);
        } else if(id==DIST_NAVEL) {
            verify_stair(168,78);verify_stair(184,118);verify_stair(184,122);
            verify_stair(140,90);verify_stair(172,90);
            verify_stair(152,86);verify_stair(156,82);
            assert(ground_y(165,75)==12.625f && ground_y(25,111)==.125f);
            // Split corners carry the upper walk across both cave mouths.
            assert(ground_y(153,93)==4 && ground_y(153,95)==1.125f);
            assert(ground_y(165,85)==7 && ground_y(165,87)==4);
        } else if(id==DIST_MORO) {
            verify_stair(108,62);
            verify_run(88,128,4);
        } else if(id==DIST_FUKUHARA_CAVE) {
            verify_stair(132,98);verify_stair(160,98);
        } else if(id==DIST_FUKUHARA_PAST) {
            // Past Fukuhara's exterior landing and the upper cave.
            assert(ground_y(49,61)==3.25f && ground_y(125,47)==.375f);
        } else if(id==DIST_MT_NAVEL) {
            for(int i=NAVEL_1F;i<=NAVEL_B1F;i++) {
                const ShoreArea *m=shores+i;
                for(int z=0;z<m->d;z+=2)for(int x=0;x<m->w;x+=2) {
                    char kind=shore_base(i,x+m->x,z+m->z);
                    if(kind!='I' && kind!='u')continue;
                    for(int k=0;k<4;k++)assert(ground_corner(x+m->x,z+m->z,k)==.375f);
                }
            }
        } else if(id==DIST_NAVEL_GYM) {
            assert(ground_y(111,67)==45.375f && ground_y(111,143)==.375f);
        }
        free(data);
    }
    fclose(f);
    assert(banks>=111);
    printf("Verified %u one-way banks across the outlying districts\n",banks);
    printf("Verified %u eastern walking edges and all 8 dry district joins\n",walks);
    printf("Checked %u split quads, %u stairways and climbs, Route 51, Sunburst's %u wooded cells and the cave approaches\n",
           patches,stairways,canopy);
}

int main(void) {
    load_ground();
    assert(ground_y(180,172)>8 && ground_y(184,132)>7);
    assert(ground_y(80,142)>8 && ground_y(72,150)>8);
    assert(ground_y(100,134)>6 && ground_y(98,168)>7 && ground_y(104,102)>7);
    for(int z=0;z<HEIGHT;z+=2) for(int x=0;x<WIDTH;x+=2) {
        Point a=field_vertex(x,z),b=field_vertex(x+2,z);
        Point c=field_vertex(x,z+2),d=field_vertex(x+2,z+2);
        diagonal(a,b,d);diagonal(a,d,c);
    }
    printf("Verified %u triangles, %u height samples and %u displaced vertices\n",triangles,samples,shifted);
    ledge_check();
    shore_check();
}
