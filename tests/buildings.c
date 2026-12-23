#include "house_mesh.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static Part mesh[MAX_QUADS];

static void check(const Building *s,const char *name) {
    float eave,peak;
    int n=house_model(mesh,s,&eave,&peak);
    assert(n>0 && n<=MAX_QUADS);
    assert(peak>eave && eave>2.6f);
    int tally[MATERIALS][SIDES]={0};
    int windows=0,draws=0;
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
        if(p->mat==GLASS || p->mat==IVY_BLUE || p->mat==HANGAR_GLASS) windows++;
        for (int j=0;j<4;j++) {
            Corner v=p->vertex[j];
            V at=v.point;
            assert(at.x>=-1 && at.x<s->w+1 && at.z<=1.1f && at.z>=-s->d-1);
            assert(at.y>=-.25f && at.y<=peak+.2f);
            assert(v.u>=0 && v.u<64 && v.v>=0 && v.v<32 && v.shade<=0xffffff);
            if(f) fprintf(f,"%d %d %d %d %g %g %06x\n",p->mat,
                          (int)roundf(128*(at.x-s->w*.5f)),(int)roundf(at.y*128),
                          (int)roundf(128*(at.z+s->d*.5f)),v.u,v.v,v.shade);
        }
    }
    for(int i=0;i<MATERIALS;i++)
        for(int j=0;j<SIDES;j++) draws+=(tally[i][j]+15)/16;
    assert(windows && draws<=MAX_RUNS);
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
}
