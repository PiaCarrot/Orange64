// Move the district scan out of a cartridge frame. Given the packed shore
// surfaces and the original map rules, produce directly addressable scenery.
#include <stdio.h>
#include <stdlib.h>
#include "../src/world.c"
#include "../src/scenery.h"
#include "../src/east_views.h"
#include "../src/shore_archive.h"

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
static void read_ground(FILE *in,unsigned id,const uint32_t *entry) {
    enum { OFFSET=(512+2*SCENERY_COUNT+15)&~15 };
    unsigned count=entry[1]-OFFSET,addr=entry[0]+OFFSET;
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
    ground_init(map,id);
}

static int16_t packed_height(float y) {
    int dy=y*512;
    int16_t level=dy>INT16_MIN && dy<=INT16_MAX && y==dy*(1.f/512)?dy:INT16_MIN;
    return (int16_t)be16(level);
}
static Trunk trunk(int x,int z) {
    return (Trunk){x,z,packed_height(ground_y(x+.5f,z+.5f))};
}

// Read the original map block before the generated canopy offset or the
// choice of mesh. The beach sampler also picks some inland trunks.
static unsigned canopy_at(int x,int z,char tile_type) {
    if(field_district==DIST_THICKET)return GROVE_BAMBOO;
    if(field_district==DIST_MIKAN) {
        if(z<8 && x>=104)return GROVE_BAMBOO;
        switch(block_at(x,z)) {
            case 0xc8: case 0xc9: case 0xcc: case 0xcd: case 0xfe:
                return GROVE_BAMBOO;
        }
    }
    if(field_district==DIST_PINKAN && in_area(&shores[PINKAN],x,z)) {
        if(block_at(x,z)==0xf5)return GROVE_PINK;
        if(tile_type=='K' && (seed(x-WEST,z)&(1u<<11)))return GROVE_BLUSH;
    }
    return tile_type=='K' || tile_type=='F'?GROVE_WOOD:GROVE_PALM;
}
static void tag_trunk(SceneryDetails *s,unsigned i,int x,int z,char t) {
    unsigned kind=canopy_at(x,z,t);
    s->canopy[i>>1]|=kind<<((i&1)*4);
    assert(grove_kind(s,i)==kind);
}

// Mandarin and Route 54 share a horizon. Bake only the trunks and reefs
// visible from the other map, in exactly the local rendering order.
static PeerRoot shore_roots[2][512];
static unsigned crossing_counts[2];

static void export_crossing(unsigned district,const SceneryDetails *s,
                            unsigned woods,unsigned palms,const Prop *props,unsigned count) {
    if(!mandarin_link(district))return;
    bool to_town=district==DIST_SUNBURST;
    int shore=shores[MANDARIN].z+shores[MANDARIN].d;
    unsigned side=!to_town,n=0;
    for(int kind=1;kind<=2;kind++) {
        const Trunk *roots=kind==1?s->trees:s->coconuts;
        unsigned len=kind==1?woods:palms;
        for(unsigned i=0;i<len;i++) {
            Trunk p=roots[i];
            int distance=to_town?p.z-shores[ROUTE54].z:shore-p.z;
            if(distance>SCENERY_WIDE+10)continue;
            assert(n<512);
            float y=fmaxf(0,ground_y(p.x+.5f,p.z+.5f)*32+.5f);
            shore_roots[side][n++]=(PeerRoot){p.x,p.z,kind,(int)fminf(y,255)};
        }
    }
    for(unsigned i=0;i<count;i++) {
        const Prop *p=props+i;
        if(p->kind!=REEF)continue;
        int distance=to_town?p->z-shores[ROUTE54].z:shore-p->z;
        if(distance>80)continue;
        assert(n<512);
        shore_roots[side][n++]=(PeerRoot){p->x,p->z,0,0};
    }
    crossing_counts[side]=n;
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
        tag_trunk(&detail,trees,x,z,'K');
        detail.trees[trees++]=trunk(x,z);
    }
    for(int i=0;i<SCENERY_COUNT;i++) {
        unsigned start=n;
        for(int j=0;j<64;j++) {
            int x=(i%COLS)*8+j%8,z=i/COLS*8+j/8;
            char t=tile(x,z);
            if(t==' ' || field_district==DIST_CRYSTAL) continue;
            unsigned h=seed(x-WEST,z);
            int kind=0,radius=1;
            if(t=='T' || t=='F' || t=='P') {
                assert(palms<SCENERY_PALMS);
                tag_trunk(&detail,SCENERY_WOODS+palms,x,z,t);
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
    export_crossing(district,&detail,trees,palms,props,n);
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
    uint32_t header[4],entries[DISTRICTS][4];
    if(!in || fread(header,sizeof(header),1,in)!=1 ||
       be32(header[1])!=DISTRICTS ||
       !shore_archive_header(be32(header[0]),DISTRICTS,be32(header[2]),be32(header[3])) ||
       fread(entries,sizeof(entries),1,in)!=1 || fseek(in,0,SEEK_END))return 1;
    long size=ftell(in);
    if(size<=0 || (unsigned long)size>=SHORE_FAR_TAG)return 1;
    for(int i=0;i<DISTRICTS;i++)for(int j=0;j<4;j++)entries[i][j]=be32(entries[i][j]);
    for(int i=0;i<DISTRICTS;i++) {
        const uint32_t *p=entries[i];
        unsigned end=i+1<DISTRICTS?entries[i+1][0]:(unsigned)size;
        if(!shore_archive_entry(DISTRICTS,i,p[0],p[1],p[2],p[3],end))return 1;
    }
    write_block(&idx,sizeof(idx));
    for(int i=0;i<DISTRICTS;i++) {
        select_shore(i);
        read_ground(in,i,entries[i]);
        idx.offset[i]=be32(ftell(stdout));
        export_bank(i);
    }
    uint32_t join[4]={be32(0x49574a31),be32(crossing_counts[0]),be32(crossing_counts[1]),0};
    write_block(join,sizeof(join));
    for(int i=0;i<2;i++)write_block(shore_roots[i],(4*crossing_counts[i]+15u)&~15u);
    fclose(in);
    if(fseek(stdout,0,SEEK_SET))return 1;
    write_block(&idx,sizeof(idx));
    return fflush(stdout)!=0 || ferror(stdout);
}
