// Each entry represents one way the species can actually have this
// field action. A retained move does not confer machine compatibility.
#pragma once
#include <assert.h>
#include "../src/bag.h"
#include "../src/battle.h"
#include "../src/battle_data.h"

enum { VIA_DISC=1,VIA_LEVEL=2,VIA_FIELD=4,VIA_EVO=8,VIA_SKETCH=16 };
typedef struct { uint16_t via,from; } RideEntry;
static const int moves[]={BD_FLY,BD_SURF,BD_DIVE};
enum { TRIPS=sizeof moves/sizeof *moves };
static RideEntry catalog[BD_NUM_POKEMON+1];

static void ride_roster(const Bag *bag,unsigned move) {
    for(unsigned id=1;id<=BD_NUM_POKEMON;id++) {
        unsigned flags=0;
        if(bd_can_learn_tm(id,move))flags|=VIA_DISC;
        for(unsigned i=0,x;(x=bd_level_entry(id,i,NULL));i++)
            if(x==move)flags|=VIA_LEVEL;
        if(!flags) {
            PartyMon p;
            bool ok=party_generate(&p,id,55,368223);
            assert(ok);
            if(bag_ride_user(bag,&p,move))flags=VIA_FIELD;
        }
        catalog[id]=(RideEntry){flags,0};
    }
    catalog[BD_SMEARGLE]=(RideEntry){VIA_SKETCH,0};
    bool changed;
    do {
        changed=false;
        for(unsigned id=1;id<=BD_NUM_POKEMON;id++) {
            if(!(catalog[id].via&(VIA_DISC|VIA_LEVEL|VIA_EVO)))continue;
            unsigned n;
            const BdEvolution *chain=bd_evolutions(id,&n);
            for(unsigned k=0;k<n;k++) {
                unsigned next=chain[k].species;
                if(!next || chain[k].method==BD_EVOLVE_NEVER || catalog[next].via)continue;
                catalog[next]=(RideEntry){VIA_EVO,id};
                changed=true;
            }
        }
    } while(changed);
}

static void ride_member(const Bag *bag,PartyMon *p,unsigned id,unsigned move) {
    bool ok=party_generate(p,id,55,368223);
    assert(ok);
    if(catalog[id].via&(VIA_SKETCH|VIA_EVO)) {
        assert(!bag_ride_user(bag,p,move));
        BattleMon b;
        party_read(p,&b);
        b.move[0]=move;
        b.pp[0]=bd_move(move)->pp;
        party_write(p,&b);
    }
    assert(bag_ride_user(bag,p,move));
}
