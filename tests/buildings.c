#include "house_mesh.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static Part mesh[MAX_QUADS];

static void check(const Building *s,const char *name) {
    float eave,peak;
    int n=house_model(mesh,s,&eave,&peak);
    assert(n>0 && n<=MAX_QUADS);
    assert(peak>eave && eave>2.6f);
    int tally[MATERIALS][SIDES]={0};
    int windows=0,dark=0,draws=0;
    FILE *f=NULL;
    if(name) {
        char path[96];
        snprintf(path,sizeof(path),"build/%s.geometry",name);
        f=fopen(path,"w");
        assert(f);
    }
    for(int k=0;k<n;k++) {
        Part *p=&mesh[k];
        assert(p->side>=0 && p->side<SIDES && p->mat>=0 && p->mat<MATERIALS);
        tally[p->mat][p->side]++;
        if(p->mat==GLASS || p->mat==IVY_BLUE || p->mat==HANGAR_GLASS || p->mat==LANTERN) windows++;
        // Unoccupied houses use the window UVs on a non-luminous
        // material, even at night. Test the door and four side panes.
        if(p->mat==DETAIL && p->vertex[2].u==16 && p->vertex[2].v<=12)dark++;
        for (int j=0;j<4;j++) {
            Corner v=p->vertex[j];
            V at=v.point;
            assert(at.x>=-1 && at.x<s->w+1 && at.z<=1.1f && at.z>=-s->d-1);
            assert(at.y>=(s->style==MORO_MUSEUM?-3.78f:-.25f) && at.y<=peak+.2f);
            assert(v.u>=0 && v.u<64 && v.v>=0 && v.v<32 && v.shade<=0xffffff);
            if(f) fprintf(f,"%d %d %d %d %g %g %06x\n",p->mat,
                          (int)roundf(128*(at.x-s->w*.5f)),(int)roundf(at.y*128),
                          (int)roundf(128*(at.z+s->d*.5f)),v.u,v.v,v.shade);
        }
    }
    for(int i=0;i<MATERIALS;i++)
        for(int j=0;j<SIDES;j++) draws+=(tally[i][j]+15)/16;
    if(s->style==ABANDONED_STYLE)assert(!windows && dark==5);
    else assert(windows);
    assert(draws<=MAX_RUNS);
    if(f) {
        fclose(f);
        printf("%s %d quads, %d runs, %.2f units tall\n",name,n,draws,peak);
    }
}

int main(void) {
    const char *names[]={"Valencia-House",NULL,"Bayview-Cottage","Ivy-Research","Blimp-Hangar"};
    Game g;
    start_game(&g);
    for(int i=0;i<BUILDING_COUNT;i++) {
        const Building *b=&buildings[i];
        check(b,names[i]);
        if(b->entry<0)continue;
        int found=0;
        for(int j=0;j<spot_count;j++)
            if(spots[j].type==DOOR && spots[j].x==b->x+b->entry && spots[j].z==b->z+b->d-1)found++;
        assert(found==1);
        assert(tile(b->x+b->entry,b->z+b->d-1)=='H');
        assert(!solid(tile(b->x+b->entry,b->z+b->d)));
    }
    // Keep the retired Route 49 flat as an export without placing it
    // on the airfield approach. Route 49 has no source warp.
    check(&(Building){0,0,6,5,-1,FLAT_STYLE},"Route-49-House");
    // The former research station stays available as its own reusable model.
    check(&(Building){0,0,9,6,2,HALL_STYLE},"Island-Hall");
    // Exercise the placed lots rather than only synthetic bank profiles.
    // The unmarked building beside the radio square has no entrance.
    unsigned seen=0;
    const int sites[]={SUNBURST,MANDARIN,PINKAN};
    for(unsigned n=0;n<sizeof(sites)/sizeof(*sites);n++) {
        field_arrive(&g,sites[n]);
        for(int i=0;i<building_count;i++) {
            const Building *b=buildings+i;
            if(b->style<ABANDONED_STYLE)continue;
            assert(b->style<HOUSE_STYLES);
            check(b,NULL);
            seen|=1u<<b->style;
            int x=b->x+b->entry,z=b->z+b->d;
            int count=0;
            for(int j=0;j<spot_count;j++) {
                const Spot *s=spots+j;
                if(s->type!=DOOR || s->z!=z+1 || s->x<b->x || s->x>=b->x+b->w)continue;
                assert(b->entry>0 && (s->x==x || (b->style==RADIO_STYLE && abs(s->x-x)==1)));
                assert(!solid(tile(s->x,z)) && !solid(tile(s->x,z+1)));
                count++;
            }
            assert(count==(b->style==CLOSED_STYLE?0:b->style==RADIO_STYLE?2:1));
        }
    }
    for(int i=ABANDONED_STYLE;i<=CLOSED_STYLE;i++)assert(seen&(1u<<i));
    // Build each regional model at its placed dimensions and check the
    // single and paired entrance cells in front of Navel's thresholds.
    uint64_t regional=0;
    const int east[]={FUKUHARA,KINNOW,ROUTE57,GRAPEFRUITS,NAVEL,MORO};
    for(unsigned n=0;n<sizeof(east)/sizeof(*east);n++) {
        field_arrive(&g,east[n]);
        for(int i=0;i<building_count;i++) {
            Building lot=buildings[i];
            lot.style=house_variant(g.district,&lot);
            assert((unsigned)lot.style<HOUSE_STYLES);
            if(lot.style<GROVE_STORE)continue;
            check(&lot,NULL);
            regional|=UINT64_C(1)<<lot.style;
            if(lot.style==ALPINE_GYM || lot.style==ALPINE_STATION ||
               lot.style==ALPINE_HOME || lot.style==ALPINE_CENTER || lot.style==ALPINE_MART) {
                int x=lot.x+lot.entry,z=lot.z+lot.d+1;
                assert(!solid(tile(x,z)));
                if(lot.style==ALPINE_GYM)assert(!solid(tile(x-1,z)) && !solid(tile(x+1,z)));
            }
        }
    }
    for(int i=GROVE_STORE;i<HOUSE_STYLES;i++)assert(regional&(UINT64_C(1)<<i));
    printf("Checked %d original profiles and %d eastern variants.\n",
           GROVE_STORE,HOUSE_STYLES-GROVE_STORE);
}
