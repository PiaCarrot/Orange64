// Move the district scan out of a cartridge frame. Given the packed shore
// surfaces and the original map rules, produce directly addressable scenery.
#include <stdio.h>
#include <stdlib.h>
#include "../src/world.c"
#include "../src/scenery.h"

static uint16_t be16(uint16_t v) {
    return *(uint8_t *)(uint16_t[]){1} ?
           (uint16_t)(v>>8 | v<<8) : v;
}
static uint32_t be32(uint32_t v) {
    return *(uint8_t *)(uint16_t[]){1} ? (uint32_t)be16(v)<<16 | be16(v>>16) : v;
}
static void write_block(const void *src,unsigned bytes) {
    assert(!(bytes&15));
    if(bytes && fwrite(src,bytes,1,stdout)!=1)exit(1);
}
static void read_ground(FILE *in,unsigned id) {
    enum { OFFSET=(512+2*SCENERY_COUNT+15)&~15 };
    uint32_t entry[4];
    if(fseek(in,16*(id+1),SEEK_SET) || fread(entry,sizeof(entry),1,in)!=1)exit(1);
    unsigned count=be32(entry[1])-OFFSET,addr=be32(entry[0])+OFFSET;
    static GroundMap *map;
    assert(count>=sizeof(GroundMap) && count<=24576 && count%4==0);
    free(map);
    map=malloc(count);
    if(!map || fseek(in,addr,SEEK_SET) || fread(map,count,1,in)!=1)exit(1);
    unsigned n=(count-sizeof(GroundMap))/sizeof(GroundSample);
    for(int i=0;i<GROUND_WORDS;i++) {
        map->base[i]=be16(map->base[i]);
        assert(map->base[i]+16u<=n);
    }
    for(unsigned i=0;i<n;i++)map->samples[i].elevation=be16(map->samples[i].elevation);
    ground_init(map);
}

static int16_t packed_height(float y) {
    int dy=y*512;
    int16_t level=dy>INT16_MIN && dy<=INT16_MAX && y==dy*(1.f/512)?dy:INT16_MIN;
    return (int16_t)be16(level);
}
static Trunk trunk(int x,int z) {
    return (Trunk){x,z,packed_height(ground_y(x+.5f,z+.5f))};
}

static void export_bank(int district) {
    static SceneryDetails detail;
    static Prop props[SCENERY_PROPS+4];
    static uint16_t offsets[SCENERY_COUNT+1];
    unsigned n=0,trees=0,palms=0;
    memset(&detail,0,sizeof(detail));
    memset(props,0,sizeof(props));
    for(int v=0;v<ROWS;v++)for(int u=0;u<COLS;u++) {
        bool liquid=false,land=false;
        for(int j=-1;j<=8;j++)for(int i=-1;i<=8;i++) {
            char t=ground_at(u*8+i,v*8+j);
            if(t=='~'||t==' '||t=='o'||t=='p'||t=='h') liquid=true;
            else if(t==',' || t=='|') {liquid=true;land=true;}
            else land=true;
        }
        detail.sea[v][u]=!liquid?SEA_DRY:land?SEA_COAST:SEA_OPEN;
    }
    for(int z=0;z<HEIGHT;z++)for(int x=field_district?0:WEST;x<WIDTH;x++) {
        if(tile(x,z)!='K')continue;
        assert(trees<SCENERY_WOODS);
        detail.trees[trees++]=trunk(x,z);
    }
    for(int i=0;i<SCENERY_COUNT;i++) {
        unsigned start=n;
        for(int j=0;j<64;j++) {
            int x=(i%COLS)*8+j%8,z=i/COLS*8+j/8;
            char t=tile(x,z);
            if(t==' ') continue;
            unsigned h=seed(x-WEST,z);
            int kind=0,radius=1;
            if(t=='T' || t=='F' || t=='P') {
                assert(palms<SCENERY_PALMS);
                detail.coconuts[palms++]=trunk(x,z);
                continue;
            }
            if(forest(t) || t=='b' || t=='c')continue;
            if(t=='o' || (t=='v' && ground_at(x,z)=='o')) {
                if((x&1) && (z&1) && (x>=WEST || (h&3)==0)) {kind=REEF;radius=3;}
            } else if(wet(t)) {if((h&7)==1) kind=GLINT;}
            else if(cliff(x,z)) {
                if(!((x|z)&1) && fence(x,z)) {kind=BLUFF;radius=2;}
            } else if(t=='g') {
                if((h>>24)>14) {kind=GRASS; radius=2;}
            } else if(field_district!=DIST_CAVE && block_at(x,z)==5 && (x&3)==1 && (z&3)==1) {
                kind=FLOWERS;radius=2;
            } else if(t=='.' && (h&31)==6)kind=GRASS;
            if(!kind)continue;
            if(kind==REEF || kind==BLUFF)start|=4096;
            assert(n<SCENERY_PROPS);
            // The static ground lattice uses units of 1/512. Re-evaluate
            // the rare nonrepresentable samples on displaced shore edges.
            float y=wet(t)?0:ground_y(x+.5f,z+.5f);
            props[n++]=(Prop){x,z,kind,radius,packed_height(y)};
        }
        offsets[i]=be16(start);
    }
    offsets[SCENERY_COUNT]=be16(n);
    detail.district=be32(district);detail.props=be32(n);
    detail.woods=be32(trees);detail.palms=be32(palms);
    write_block(&detail,sizeof(detail));
    write_block(offsets,sizeof(offsets));
    write_block(props,(n*sizeof(Prop)+15)&~15u);
    fprintf(stderr,"Shore %d: %u decorations, %u trees, %u palms\n",district,n,trees,palms);
}

int main(void) {
    SceneryIndex idx={.magic=be32(SCENERY_MAGIC),.districts=be32(DISTRICTS)};
    FILE *in=fopen("filesystem/shores.bin","rb");
    uint32_t header[4];
    if(!in || fread(header,sizeof(header),1,in)!=1 ||
       be32(header[0])!=0x49575331 || be32(header[1])!=DISTRICTS)return 1;
    write_block(&idx,sizeof(idx));
    for(int i=0;i<DISTRICTS;i++) {
        select_shore(i);
        read_ground(in,i);
        idx.offset[i]=be32(ftell(stdout));
        export_bank(i);
    }
    fclose(in);
    if(fseek(stdout,0,SEEK_SET))return 1;
    write_block(&idx,sizeof(idx));
    return fflush(stdout)!=0 || ferror(stdout);
}
