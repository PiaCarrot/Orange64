// Host measurements for tools/model_guide.py --measure. Link with
// src/battle_data.c to read the actual registry and immediate parent.
#include <stdio.h>
#include <stdlib.h>
#include "gallery_ruler.h"
#include "duel_size.inc"

// The battle camera functions share duel_size.inc but cannot be called
// during an offline measurement of the two stationary pedestals.
uint16_t duel_species(const Duel *d,int side) {
    (void)d;
    (void)side;
    abort();
}

int main(void) {
    (void)&portrait_view;
    puts("form,base,stature_dm,height,top,base_ratio,form_ratio,base_fit,form_fit");
    for(unsigned i=1;i<=BD_NUM_POKEMON;i++) {
        unsigned id[2]={bd_parent_species(i),i};
        float cap[2]={gallery_fit[id[0]].idle/128.f,gallery_fit[i].idle/128.f};
        float compare[2],inspect[2];
        gallery_magnify(id,cap,cap,false,compare);
        gallery_magnify(id,cap,cap,true,inspect);
        for(int side=0;side<2;side++) {
            if(!id[side] || !(compare[side]>0 && compare[side]<=1)
               || inspect[side]!=1)return EXIT_FAILURE;
        }
        DuelSize s=duel_size(i);
        printf("%u,%u,%u,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g\n",
               i,id[0],duel_stature(i),s.height,s.top,
               gallery_ratio(id[0],i,id[0]),gallery_ratio(id[0],i,i),
               compare[0],compare[1]);
    }
    return EXIT_SUCCESS;
}
