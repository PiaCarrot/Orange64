// Host-only bake. A region needs one packet per distinct building style.
// cc -std=c11 -O2 -Isrc tools/house_bank.c src/house_mesh.c -lm -o build/house_bank
// build/house_bank art/island_facades.ci4 filesystem/houses.bin
#include "house_mesh.h"
#include <assert.h>
#if defined(NDEBUG)
#error "Enable host checks when baking house packets"
#endif
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {const char *name; int w,d,entry;} Profile;
static const Profile profile[HOUSE_STYLES]={
    [HOME_STYLE]={"Home",6,5,2}, [LOW_STYLE]={"Cottage",6,4,2},
    [HALL_STYLE]={"Hall",9,6,2}, [FLAT_STYLE]={"Flat",6,5,-1},
    [LAB_STYLE]={"Lab",11,6,6}, [HANGAR_STYLE]={"Hangar",22,8,10},
    [BEACH_STYLE]={"Beach",6,4,2}, [TRAD_STYLE]={"Traditional",6,5,2},
    [BERRY_STYLE]={"Berry",6,5,2}, [CENTER_STYLE]={"Center",7,6,2},
    [MART_STYLE]={"Mart",7,6,2}, [GYM_STYLE]={"Gym",10,6,5},
    [EW_GATE_STYLE]={"East-west",8,6,4}, [NS_GATE_STYLE]={"North-south",8,6,4},
    [BARN_STYLE]={"Barn",7,6,4}, [CAVE_STYLE]={"Cave",7,4,3},
    [CISSY_STYLE]={"Cissy",7,6,2}, [ABANDONED_STYLE]={"Abandoned",7,6,2},
    [RADIO_STYLE]={"Radio",12,8,6}, [FISH_LAB_STYLE]={"Magikarp lab",9,6,2},
    [LODGE_STYLE]={"Lodge",7,6,3}, [GLASS_STYLE]={"Glassworks",7,6,2},
    [CURIO_STYLE]={"Curio shop",9,6,4}, [RANGER_STYLE]={"Ranger",7,6,3},
    [MANDARIN_HOME_STYLE]={"North cottage",6,5,2}, [CLOSED_STYLE]={"Twin windows",8,8,-1},
    [GROVE_STORE]={"Fruit store",8,6,3},
    [ALPINE_STATION]={"Cable station",7,6,3}, [ALPINE_HOME]={"Navel home",6,5,2},
    [ALPINE_CENTER]={"Navel Center",7,6,2}, [ALPINE_MART]={"Navel Mart",7,6,2},
    [ALPINE_GYM]={"Navel Gym",10,6,5}, [MORO_MUSEUM]={"Moro Museum",18,11,9},
    [MORO_FLAT]={"Moro flat",8,2,3}, [MORO_HOME]={"Moro home",7,6,3},
    [MORO_CENTER]={"Moro Center",7,6,3}, [MORO_MART]={"Moro Mart",7,6,3}
};

static FILE *fp;
static HouseRecord entry[HOUSE_STYLES];
static Part parts[MAX_QUADS];
static void byte(int v) {
    if(fputc(v&255,fp)==EOF) { perror("houses.bin"); exit(EXIT_FAILURE); }
}
static void short_be(int n) {byte(n>>8);byte(n);}
static void word(unsigned n) {short_be((int)(n>>16));short_be((int)n);}
static void fixed(float n,int scale) {
    int v=(int)roundf(n*scale);
    assert(v>=-32768 && v<=32767);
    short_be(v);
}
static void pair(const Corner *a) {
    // Tiny3D interleaves positions, RGBA and s10.5 UVs of adjacent vertices.
    for(int i=0;i<2;i++) {
        fixed(a[i].point.x,128);
        fixed(a[i].point.y,128);
        fixed(a[i].point.z,128);
        short_be(0);
    }
    for(int i=0;i<2;i++)word(a[i].shade*256+255);
    for(int i=0;i<2;i++) {
        short_be((int)roundf(a[i].u*32)+8);
        short_be((int)roundf(a[i].v*32)+8);
    }
}
static void model(int style) {
    const Profile *p=&profile[style];
    Building b={0,0,p->w,p->d,p->entry,style};
    float e=0,h=0;
    int n=house_model(parts,&b,&e,&h);
    assert(n>0 && n<=255 && e>0 && h>e && p->name);
    int order[MAX_QUADS],q=0,nr=0;
    HouseRun list[MAX_RUNS];
    for(int mat=0;mat<MATERIALS;mat++)for(int side=0;side<SIDES;side++) {
        HouseRun *run=NULL;
        for(int k=0;k<n;k++) {
            Part *m=parts+k;
            if(m->mat!=mat || m->side!=side)continue;
            if(!run || run->count==16) {
                assert(nr<MAX_RUNS);
                run=list+nr++;
                *run=(HouseRun){mat,side,0,q};
            }
            for(int j=0;j<4;j++) {
                Corner v=m->vertex[j];
                V a=v.point;
                assert(v.u>=0 && v.u<64 && v.v>=0 && v.v<32 && v.shade<=0xffffff);
                assert(a.x>=-1.1f && a.x<=b.w+1.1f && a.z>=-b.d-1.1f && a.z<=1.1f);
                assert(a.y>=(style==MORO_MUSEUM?-3.78f:-.25f) && a.y<h+.25f);
            }
            order[q++]=k;
            run->count++;
        }
    }
    assert(n==q);
    long start=ftell(fp);
    assert(start>=0 && !(start&15));
    for(int i=0;i<nr;i++) {
        byte(list[i].mat);byte(list[i].side);byte(list[i].count);byte(list[i].start);
    }
    while(ftell(fp)%16)byte(0);
    for(int i=0;i<n;i++) {
        const Corner *c=parts[order[i]].vertex;
        pair(c);pair(c+2);
    }
    int bytes=(int)(ftell(fp)-start);
    assert(bytes==((nr+3)/4)*16+n*64);
    entry[style]=(HouseRecord){start,bytes,n,lroundf(e*4096),lroundf(h*4096),
                                p->w,p->d,p->entry,nr};
    printf("%-14s %3d quads %2d runs %5d bytes\n",p->name,n,nr,bytes);
}
static void budget(const char *region,int count,const int *ids) {
    _Static_assert(HOUSE_STYLES<=64,"Style budget bitmask");
    uint64_t mask=0;
    unsigned n=0;
    assert(count<=BUILDING_MAX);
    for(int i=0;i<count;i++) {
        uint64_t bit=UINT64_C(1)<<ids[i];
        if(!(mask&bit))n+=entry[ids[i]].bytes;
        mask|=bit;
    }
    printf("%-14s %5u / %u bytes\n",region,n,HOUSE_CACHE);
    assert(n<=HOUSE_CACHE);
}
#define CHECK(name,...) do { const int ids[]={__VA_ARGS__}; \
                             budget(name,sizeof(ids)/sizeof(*ids),ids); } while(0)

int main(int argc,char **argv) {
    if(argc!=3) {
        fprintf(stderr,"Usage: %s art/island_facades.ci4 filesystem/houses.bin\n",argv[0]);
        return 1;
    }
    FILE *art=fopen(argv[1],"rb");
    fp=fopen(argv[2],"wb");
    assert(fp && art);
    for(int i=0;i<16*(1+HOUSE_STYLES);i++)byte(0);
    for(int i=0;i<HOUSE_PAGES*HOUSE_PAGE_BYTES;i++) {
        int v=fgetc(art);assert(v!=EOF);byte(v);
    }
    int tail=fgetc(art);
    assert(tail==EOF && !ferror(art));
    if(fclose(art))return 1;
    for(int style=0;style<HOUSE_STYLES;style++)model(style);
    CHECK("Valencia",HOME_STYLE,HOME_STYLE,LOW_STYLE,LAB_STYLE,HANGAR_STYLE);
    CHECK("Tangelo",BEACH_STYLE,BEACH_STYLE,HOME_STYLE,HOME_STYLE,CENTER_STYLE,MART_STYLE,
          EW_GATE_STYLE,CAVE_STYLE);
    CHECK("Jungle",TRAD_STYLE,EW_GATE_STYLE,NS_GATE_STYLE);
    CHECK("Mikan",CENTER_STYLE,CENTER_STYLE,MART_STYLE,TRAD_STYLE,TRAD_STYLE,BERRY_STYLE,
          GYM_STYLE,EW_GATE_STYLE,NS_GATE_STYLE,BARN_STYLE,HOME_STYLE);
    CHECK("Thicket",TRAD_STYLE,CISSY_STYLE);
    CHECK("Sunburst",EW_GATE_STYLE,CENTER_STYLE,GLASS_STYLE,GLASS_STYLE,GLASS_STYLE,
          CAVE_STYLE,CAVE_STYLE,CURIO_STYLE,BEACH_STYLE);
    CHECK("Mandarin",ABANDONED_STYLE,MANDARIN_HOME_STYLE,MANDARIN_HOME_STYLE,
          MANDARIN_HOME_STYLE,CENTER_STYLE,MART_STYLE,RADIO_STYLE,FISH_LAB_STYLE,LODGE_STYLE,CLOSED_STYLE);
    CHECK("Pinkan",CAVE_STYLE,LODGE_STYLE,RANGER_STYLE);
    CHECK("Fukuhara",CAVE_STYLE,CENTER_STYLE);
    CHECK("Kinnow",CAVE_STYLE,NS_GATE_STYLE);
    CHECK("Route 57",EW_GATE_STYLE);
    CHECK("Grapefruits",GROVE_STORE);
    CHECK("Navel",EW_GATE_STYLE,LODGE_STYLE,ALPINE_STATION,ALPINE_HOME,
          CAVE_STYLE,ALPINE_GYM,ALPINE_CENTER,ALPINE_MART);
    CHECK("Moro",NS_GATE_STYLE,MORO_MUSEUM,MORO_FLAT,MORO_CENTER,MORO_MART,MORO_HOME);
    long bytes=ftell(fp);
    rewind(fp);
    word(HOUSE_ID);word(bytes);short_be(HOUSE_STYLES);short_be(HOUSE_PAGES);
    short_be(MAX_QUADS);short_be(0);
    for(int i=0;i<HOUSE_STYLES;i++) {
        HouseRecord *r=&entry[i];
        word(r->offset);short_be(r->bytes);short_be(r->quads);
        short_be(r->eave);short_be(r->peak);
        byte(r->w);byte(r->d);byte(r->entry);byte(r->runs);
    }
    if(ferror(fp) || fclose(fp))return 1;
    printf("%ld bytes on cartridge\n",bytes);
    return 0;
}
