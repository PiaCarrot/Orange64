// Read the cartridge's actual peer index as the N64 renderer does.
// Check both directions of every open coast, including banks shared
// by more than one crossing, and the original North footer.
#include "east_views.h"
#include "scenery.h"
#include "shore_archive.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned char *land,*sight,*scenery;
static unsigned pages,roots,windows,joins,crossings,channel_pages,packets_end,peer_stride;

static unsigned char *load(const char *path,unsigned *size) {
    FILE *f=fopen(path,"rb");
    assert(f && !fseek(f,0,SEEK_END));
    unsigned n=(unsigned)ftell(f);
    assert(n && !fseek(f,0,SEEK_SET));
    unsigned char *p=malloc(n);
    assert(p && fread(p,1,n,f)==n);
    fclose(f);
    if(size)*size=n;
    return p;
}
static unsigned word(const void *data) {
    const unsigned char *b=data;
    return b[0]*256u+b[1];
}
static unsigned number(const void *data) {
    return word(data)*65536u+word((const unsigned char *)data+2);
}
static const unsigned char *metadata(unsigned bank) {
    return land+number(land+16*(1+bank));
}
static bool connects(unsigned bank,unsigned other) {
    for(int a=PINKAN;a<=ROUTE59;a++)for(int b=PINKAN;b<=ROUTE59;b++)
        if(shores[a].district==bank && shores[b].district==other && coast_join(a,b))return true;
    return false;
}

static void check_vertices(const unsigned char *meta,unsigned u,unsigned v,unsigned offset,unsigned end) {
    const unsigned char *base=meta+2080;
    assert(offset<end && peer_stride<=end-offset);
    const unsigned char *vertex=sight+offset;
    PeerPacket packet;
    if(peer_stride==sizeof(packet)) {
        memcpy(&packet,vertex,sizeof(packet));
        for(int i=0;i<25;i++)packet.word[i]=(int16_t)word(vertex+i*2);
        assert(!packet.pad && !(packet.pair[12]&240));
    }
    for(int b=0;b<=8;b+=2)for(int a=0;a<=8;a+=2) {
        int x=u*8+a,z=v*8+b;
        int id=word(base+2*(x/8+GROUND_COLS*(z/8)))+((x>>1)&3)+2*(z&6);
        const unsigned char *pt=base+2*GROUND_WORDS+4*id;
        unsigned n=(b/2)*5+a/2;
        if(peer_stride==sizeof(packet)) {
            uint32_t ink=number(sight+16+4*peer_key(&packet,n));
            assert(peer_elevation(&packet,n)==(int16_t)word(pt));
            assert((ink>>24)==pt[2] && (ink&255)==pt[3]);
            assert(ink==peer_color((GroundSample){0,pt[2],pt[3]}));
        } else assert(!memcmp(pt,vertex+4*n,4));
    }
}

static void check_channel(unsigned bank,unsigned size) {
    const unsigned char *meta=metadata(bank);
    unsigned at=number(sight+4+4*bank),index=number(sight+12);
    unsigned next=bank?number(sight+size-12):number(sight+8);
    assert(index==3680 && at+index<=next && next<size);
    for(unsigned cell=0;cell<COLS*ROWS;cell++) {
        unsigned u=cell%COLS,v=cell/COLS;
        unsigned page=word(sight+at+cell*2);
        bool visible=bank || (u*8<=132 && v*8<128);
        assert(page==(visible?word(meta+512+2*cell):0));
        if(!page)continue;
        check_vertices(meta,u,v,at+index+peer_stride*(page-1),next);
        channel_pages++;
    }
}

static void check_pages(unsigned bank,const EastShore *s,const EastView *view,
                        const PeerRoot *props,bool *tags,unsigned *trunks) {
    unsigned d=s->district;
    const unsigned char *meta=metadata(d);
    const unsigned char *local=metadata(bank);
    assert(!!s->palette==!!memcmp(meta,local,512));
    for(int i=0;i<256;i++) {
        int dst=s->palette?view->lookup[i]:i;
        assert(!((word(meta+2*i)^word(local+2*dst))&1));
    }
    bool cells[COLS*ROWS]={false};
    for(int j=s->first;j<s->past;j++) {
        const EastPatch *p=view->patch+j;
        int first=word(&p->first);
        assert(first+p->roots<=EAST_ROOTS);
        for(int i=0;i<p->roots;i++) {
            const PeerRoot *r=props+first+i;
            assert(p->cell==r->x/16+16*(r->z/16));
            if(r->kind&EAST_CLOSE) {
                int kind=r->kind&~EAST_CLOSE;
                assert(kind>=EAST_TREE && kind<EAST_PALM);
                (*trunks)++;
            } else if(r->kind>=EAST_BUILDING) {
                const Building *lot=shore_building(d,r->kind-EAST_BUILDING);
                assert(lot && lot->x==r->x && lot->z==r->z);
            }
            roots++;
        }
        for(int i=0;i<4;i++) {
            unsigned code=word(p->page+i),page=east_image(code);
            if(!page)continue;
            unsigned u=2*(p->cell&15)+(i&1),v=2*(p->cell>>4)+(i>>1);
            unsigned cell=u+v*COLS,tag=east_page(s,page);
            assert(u<COLS && v<ROWS && !cells[cell]);
            assert(page==word(meta+512+2*cell));
            assert(tag>COLS*ROWS && tag<=2*COLS*ROWS && !tags[tag]);
            cells[cell]=tags[tag]=true;
            assert(east_vertex(code)<page);
            assert(s->vertices<packets_end);
            check_vertices(meta,u,v,s->vertices+peer_stride*east_vertex(code),packets_end);
            pages++;
        }
    }
    // Every unit of overlap has the same translated landing and no
    // missing land page. Exclude perpendicular entry into another map.
    int tx=east_dx(bank,s),tz=east_dz(bank,s);
    for(int a=PINKAN;a<=ROUTE59;a++)for(int b=PINKAN;b<=ROUTE59;b++) {
        const ShoreArea *from=shores+a,*to=shores+b;
        if(from->district!=bank || to->district!=d || !coast_join(a,b))continue;
        int count=0;
        for(int side=0;side<4;side++) {
            int dx=(int[]){0,1,0,-1}[side],dz=(int[]){-1,0,1,0}[side];
            for(int i=0;i<(dx?from->d:from->w);i++) {
                int x=from->x+(dx?dx<0?0:from->w-1:i);
                int z=from->z+(dz?dz<0?0:from->d-1:i);
                int u=x+dx-tx,v=z+dz-tz;
                if(u<to->x || u>=to->x+to->w || v<to->z || v>=to->z+to->d)continue;
                Game g={.area=a,.district=bank,.x=x+.375f,.z=z+.625f};
                float lx,lz;
                assert(shore_landing(&g,dx,dz,&lx,&lz)==b);
                assert(lx==u+.375f && lz==v+.625f);
                unsigned cell=u/8+COLS*(v/8);
                if(word(meta+512+2*cell))assert(cells[cell]);
                count++;
            }
        }
        assert(count>0);
        crossings+=count;
        joins++;
    }
}

int main(void) {
    unsigned n;
    land=load("filesystem/shores.bin",&n);
    assert(n>=16*(DISTRICTS+1) && number(land+4)==DISTRICTS &&
           shore_archive_header(number(land),DISTRICTS,number(land+8),number(land+12)));
    sight=load("filesystem/sight.bin",&n);
    scenery=load("build/scenery.raw",NULL);
    unsigned directory=n-16*(DIST_MORO-DIST_PINKAN+2);
    bool packed=!memcmp(sight,"IWV3",4);
    assert((packed || !memcmp(sight,"IWV2",4)) && !memcmp(sight+n-16,"IWE1",4));
    peer_stride=packed?sizeof(PeerPacket):PEER_RAW;
    assert(number(sight+4)==16+(packed?4*PEER_SHADES:0));
    check_channel(DIST_VALENCIA,n);
    check_channel(DIST_TANGELO,n);
    packets_end=number(sight+directory+4);
    unsigned end=packets_end;
    for(unsigned d=DIST_PINKAN;d<=DIST_MORO;d++) {
        const unsigned char *dir=sight+directory+16*(d-DIST_PINKAN);
        assert(!memcmp(dir,packed?"IWX3":"IWX2",4) && end==number(dir+4));
        unsigned view_bytes=number(dir+8),root_bytes=number(dir+12);
        assert(!((end|view_bytes|root_bytes)&15));
        assert(view_bytes>=sizeof(EastView)-EAST_PATCHES*sizeof(EastPatch) && view_bytes<=sizeof(EastView));
        assert(root_bytes && root_bytes<=EAST_ROOTS*sizeof(PeerRoot));
        const EastView *v=(const EastView *)(sight+end);
        const PeerRoot *r=(const PeerRoot *)(sight+end+view_bytes);
        end+=view_bytes+root_bytes;
        assert(end<=directory);
        bool tags[2*COLS*ROWS+1]={false},seen[DISTRICTS]={false};
        unsigned trunks=number(scenery+number(scenery+8+4*d)+8);
        for(int k=0;k<EAST_NEIGHBORS;k++) {
            const EastShore *src=v->shore+k;
            if(!src->district)break;
            EastShore s=*src;
            s.vertices=number(&src->vertices);
            s.first=word(&src->first);s.past=word(&src->past);
            s.pages_before=word(&src->pages_before);
            assert(eastern_shore(s.district) && !seen[s.district]);
            assert(s.first<s.past && s.past<=EAST_PATCHES);
            assert(sizeof(*v)-sizeof(v->patch)+s.past*sizeof(EastPatch)<=view_bytes);
            for(unsigned i=s.first;i<s.past;i++)
                assert((word(&v->patch[i].first)+v->patch[i].roots)*sizeof(PeerRoot)<=root_bytes);
            assert(!s.palette || k==EAST_NEIGHBORS-1 || !v->shore[k+1].district);
            seen[s.district]=true;
            check_pages(d,&s,v,r,tags,&trunks);
            windows++;
        }
        for(unsigned b=0;b<DISTRICTS;b++)assert(seen[b]==connects(d,b));
        assert(trunks<=SCENERY_WOODS);
    }
    assert(end==directory);
    printf("Connected coast views: %u channel sectors, %u neighbors, %u joins, %u translated entries, "
           "%u eastern sectors, %u roots.\n",channel_pages,windows,joins,crossings,pages,roots);
    free(scenery);free(sight);free(land);
    return 0;
}
