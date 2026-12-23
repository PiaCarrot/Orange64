// Playable path from field choice to the real wild encounter, including
// the event music. Direct EncounterContext tests live in encounter.c.
#include "adventure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Adventure a;
static Game g;
static void route(void) {
    start_game(&g);
    adventure_init(&a,&g,0x591c3);
    adventure_quick(&a,&g);
    g.clock.source=21*3600;
    field_arrive(&g,ROUTE);
    g.weather.choice=SKY_STARFALL;
    assert(field_starfall(&g));
}
static void move_to(char ground) {
    for(int z=ROUTE_Z+6;z<HEIGHT-6;z++)
        for(int x=ROUTE_X+5;x<TOWN_X-5;x++) {
            if(area_at(x,z)!=ROUTE || tile(x,z)!=ground)continue;
            g.x=x+.5f;g.z=z+.5f;g.sailing=ground=='~';
            return;
        }
    assert(!"missing test surface");
}
static void wild(bool sea) {
    route();
    move_to(sea?'~':'g');
    unsigned stars=0,ordinary=0;
    // Surf has a one-percent base rate, rounded down to two of 256.
    for(int i=0;i<(sea?200000:25000);i++) {
        if(!adventure_wild(&a,&g))continue;
        Battle *b=&a.duel.battle;
        assert(b->terrain==BT_MISTY && b->terrain_turns==255 && !b->weather);
        if(a.duel.song==MUSIC_FALLING_STARS) {
            int species=party_species(&b->wild);
            assert(!b->doubles);
            if(sea)assert(species==BD_STARYU || species==BD_STARMIE);
            else assert(species==BD_CLEFFA || species==BD_CLEFAIRY || species==BD_CLEFABLE);
            stars++;
        } else {
            assert(a.duel.song==MUSIC_BATTLE_NIGHT || a.duel.song==MUSIC_BATTLE_HIGH);
            ordinary++;
        }
        assert(island_music(&g)==a.duel.song);
        a.mode=PLAY_FIELD;
        a.transition=g.cue=0;
    }
    assert(stars>100 && stars*6>ordinary && stars*2<ordinary);
    printf("Starfall on %s: %u of %u encounters, same song, Misty Terrain\n",
           sea?"water":"grass",stars,ordinary+stars);
    adventure_free(&a);
}
static void climates(void) {
    route();
    static const uint8_t expected[]={BW_CLEAR,BW_CLEAR,BW_RAIN,BW_RAIN,BW_SNOW,BW_SAND,BW_HAIL,BW_FOG,BW_SUN};
    PartyMon raw;
    assert(party_generate(&raw,BD_RATTATA,2,123));
    g.weather.automatic=SKY_AUTO;
    for(int i=0;i<SKY_WEATHERS;i++) {
        g.weather.choice=i;
        g.weather.preview=SKY_SUN;
        assert(duel_start(&a.duel,&a.pack,&g,a.name,&raw,77));
        Battle *b=&a.duel.battle;
        for(int j=0;j<100 && b->phase==BATTLE_EVENT;j++)battle_advance(b);
        assert(b->phase==BATTLE_CHOICE && b->weather==expected[i]);
        assert(b->weather_turns==(expected[i]?255:0));
        assert(b->terrain==(i==SKY_STARFALL?BT_MISTY:i==SKY_STORM?BT_ELECTRIC:BT_NONE));
        assert(b->terrain_turns==(b->terrain?255:0));
    }
    g.clock.source=4*3600;g.weather.choice=SKY_STARFALL;
    assert(duel_start(&a.duel,&a.pack,&g,a.name,&raw,77));
    assert(!a.duel.battle.terrain && !a.duel.battle.weather);
    adventure_free(&a);
}
static void step(bool take) {
    adventure_update(&a,&g,(Controls){.action=take},1.f/30);
}
static void drops(void) {
    route();
    move_to('.');
    // No wild roll or displacement while standing still.
    uint32_t seed=a.seed;
    for(int i=0;i<30*300 && !g.drop.item;i++)step(false);
    assert(g.drop.item && g.drop.seconds==10 && seed==a.seed);
    uint16_t id=g.drop.item;
    assert(id==BAG_STARDUST || id==BAG_STAR_PIECE || id==BAG_COMET_SHARD);
    g.map=true;
    for(int i=0;i<600;i++)step(false);
    assert(g.drop.item==id && g.drop.seconds==10);
    g.map=false;
    for(int i=0;i<285;i++)step(false);
    assert(g.drop.item==id && g.drop.seconds==1);
    for(int i=0;i<17;i++)step(false);
    assert(!g.drop.item);
    for(int i=0;i<30*300 && !g.drop.item;i++)step(false);
    assert(g.drop.item);
    g.x=g.drop.x+.5f;g.z=g.drop.z+.5f;
    g.nearby=-1;
    id=g.drop.item;
    while(bag_add(&a.bag,id,99)) {}
    while(bag_add(&a.bag,id,1)) {}
    step(true);assert(a.notice && g.drop.item==id);
    step(true);assert(!a.notice);
    int n=bag_quantity(&a.bag,id);
    assert(bag_remove(&a.bag,id,1));
    step(true);
    assert(g.sound==GOT && a.notice && !g.drop.item && bag_quantity(&a.bag,id)==n);
    step(true);
    g.drop.item=id;
    field_arrive(&g,VALENCIA);
    assert(!g.drop.item);
    adventure_free(&a);
}
int main(void) {
    wild(false);wild(true);climates();drops();
    puts("All weather entries, temporary items, full Bag and departure passed.");
}
