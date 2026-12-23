// Source Route 51 field interaction. Grant HM09 to the test fixture only.
// In the campaign the Hiker gives a hint and Danny awards HM09 later.
#include "adventure.h"
#include "save.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static Game g;
static Adventure a;
static Story *const s=&a.story;
static int hz;
static unsigned steps;
#define PI 3.14159265f
#define REQUIRE(c) do { if(!(c)) {fprintf(stderr,"climb %d: %s, %.2f %.2f dir %.3f nearby %d line %d %s\n", \
    __LINE__,#c,g.x,g.z,g.dir,g.nearby,s->line,s->text);assert(0);} } while(0)
static void frame(Controls c) {
    adventure_update(&a,&g,c,1.f/hz);
    REQUIRE(a.mode==PLAY_FIELD && !g.crossing && g.area==ROUTE51);
    steps++;
}
static void press(void) {frame((Controls){.action=true});}
static void settle(void) {
    int limit=6;
    while(s->line) {REQUIRE(--limit);press();}
}
static void add(uint16_t species,const char *name,bool knows) {
    PartyMon mon;
    REQUIRE(party_generate(&mon,species,30,88));
    BattleMon m;
    party_read(&mon,&m);
    memset(m.move,0,sizeof(m.move));memset(m.pp,0,sizeof(m.pp));
    m.move[0]=knows?BD_ROCK_CLIMB:BD_TACKLE;
    m.pp[0]=bd_move(m.move[0])->pp;
    party_write(&mon,&m);
    party_owner(&mon,a.name,a.trainer,true,IW_DAY,1);
    party_set_nickname(&mon,name);
    REQUIRE(party_add(&a.party,&mon));
}
static void start(void) {
    adventure_free(&a);
    start_game(&g);adventure_init(&a,&g,8);adventure_quick(&a,&g);
    field_arrive(&g,ROUTE51);
    g.x=157;g.z=53;g.yaw=0;g.dir=g.facing=PI;
    g.crossing=g.sailing=false;
    island_flags(&a,&g);
    party_init(&a.party);
    REQUIRE(!bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB));
    REQUIRE(tile(157,51)=='#' && !solid(tile(157,53)) && !solid(tile(157,49)));
}
static void denied(void) {
    press();
    REQUIRE(s->line && !s->ask && !s->speaker[0]);
    REQUIRE(!strcmp(s->text,"The wall is rocky.\nA Pokémon may be able to scale it."));
    settle();
    REQUIRE(!g.climb && !g.hop && g.z==53);
}
static void isolated(void) {
    // Even counting water as passable, the southern treads must connect
    // only the upper walks, never open a shortcut around the HM gate.
    static unsigned char seen[HEIGHT][WIDTH];
    static unsigned queue[HEIGHT*WIDTH];
    int n=1;
    queue[0]=49*WIDTH+157;
    seen[49][157]=1;
    for(int k=0;k<n;k++)for(int d=0;d<4;d++) {
        int x=(int)queue[k]%WIDTH+(d==0)-(d==1);
        int z=(int)queue[k]/WIDTH+(d==2)-(d==3);
        if((unsigned)x>=WIDTH || (unsigned)z>=HEIGHT || seen[z][x] || solid(tile(x,z)))continue;
        // COLL_UP_WALL leaves a standing tile but closes its upper edge.
        int prev_z=queue[k]/WIDTH,south=z>prev_z?z:prev_z;
        if(prev_z!=z && !(south&1) && tile(x,south)=='u')continue;
        seen[z][x]=1;
        queue[n++]=z*WIDTH+x;
    }
    REQUIRE(seen[63][169] && !seen[53][157]);
}
static void approval(const char *name) {
    press();
    REQUIRE(s->ask==ASK_YES && !strcmp(s->text,"The wall is rocky.\nUse Rock Climb?"));
    press();
    char text[48];
    snprintf(text,sizeof(text),"%s used\nRock Climb!",name);
    REQUIRE(s->line && !s->ask && !strcmp(s->text,text));
    press();
    REQUIRE(!s->line && g.climb==1 && g.sfx==SFX_STRENGTH);
}
static void gate(void) {
    start();add(BD_RHYDON,"Ridge",true);
    isolated();
    g.x=158;g.z=53.5f;g.dir=PI*.5f;
    frame((Controls){0});press();
    REQUIRE(s->line && !strcmp(s->speaker,"Hiker") && strstr(s->text,"HM Rock Climb!"));
    settle();
    REQUIRE(!bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB));
    g.x=157;g.z=53;g.dir=g.facing=PI;
    frame((Controls){0});
    denied(); // Even a natural user requires the disc.
    REQUIRE(bag_add(&a.bag,BAG_HM_ROCK_CLIMB,1));
    a.party.slot[0].bytes[PM_FORM]|=PARTY_EGG;
    denied();
    party_init(&a.party);add(BD_MAGIKARP,"Karp",false);
    denied();
    add(BD_RHYDON,"Ridge",false);add(BD_GEODUDE,"Pebble",true);
    uint8_t floor=tiles[49][157];
    tiles[49][157]='#';denied();tiles[49][157]=floor;
    g.sailing=true;
    denied();
    g.sailing=false;
    g.dir=0;press();REQUIRE(!s->line && !g.climb);
    g.dir=PI;g.z=55;press();REQUIRE(!s->line && !g.climb);
    g.z=53;press();REQUIRE(s->ask==ASK_YES);
    frame((Controls){.cancel=true});
    REQUIRE(!s->line && !g.climb && g.z==53);
    approval("Pebble"); // An actual move user precedes an earlier compatible one.
}
static void traverse(bool down) {
    float z=g.z;
    int limit=2*hz;
    Party before=a.party;
    approval("Ridge"); // Disc and compatibility alone suffice.
    while(g.climb) {
        REQUIRE(--limit>0 && g.facing==PI && !save_allowed(&a,&g));
        frame((Controls){.right=1,.up=-1,.team=true,.bag=true,.start=true,.action=true});
        REQUIRE(g.x>=156 && g.x<158 && !g.hop && !g.sailing && !g.map && !a.pack.screen);
        REQUIRE(down?g.z>=z:g.z<=z);
        z=g.z;
    }
    REQUIRE(g.x==157 && g.z==(down?53:49));
    REQUIRE(g.dir==(down?0:PI) && !solid(tile(g.x,g.z)));
    REQUIRE(save_allowed(&a,&g));
    REQUIRE(!memcmp(&before,&a.party,sizeof(before)) && bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB)==1);
}
static void walk(float x,float z) {
    for(int n=0;hypotf(x-g.x,z-g.z)>.15f;n++) {
        REQUIRE(n<hz*16);
        float k=.5f/hypotf(x-g.x,z-g.z);
        frame((Controls){.right=(x-g.x)*k,.up=(g.z-z)*k});
        REQUIRE(!g.climb && !g.hop && !g.sailing);
    }
}
static void plateau(void) {
    start();add(BD_RHYDON,"Ridge",false);
    for(int n=0;n<hz;n++)frame((Controls){.up=1});
    REQUIRE(g.z>=52.20f && g.z<52.6f);
    press();REQUIRE(s->line && !s->ask);settle();
    REQUIRE(!g.climb && !bag_quantity(&a.bag,BAG_TM_FOCUS_BLAST));
    REQUIRE(bag_add(&a.bag,BAG_HM_ROCK_CLIMB,1));
    traverse(false);
    walk(163,49);walk(163,69);walk(169,69);walk(169,63);
    REQUIRE(g.nearby>=0 && spots[g.nearby].x==169 && spots[g.nearby].z==63);
    press();
    for(int n=0;g.gathering;n++) {REQUIRE(n<3*hz);frame((Controls){0});}
    REQUIRE(bag_quantity(&a.bag,BAG_TM_FOCUS_BLAST)==1);
    press();
    walk(169,69);walk(163,69);walk(163,49);walk(157,49);
    for(int n=0;n<hz;n++)frame((Controls){.up=-1});
    REQUIRE(g.z<=49.8f && g.z>=49.4f);
    traverse(true);
    REQUIRE(bag_quantity(&a.bag,BAG_TM_FOCUS_BLAST)==1);
}
int main(void) {
    hz=30;
    gate();
    for(hz=20;hz<=60;hz+=10)plateau();
    adventure_free(&a);
    printf("Rock Climb: HM09 gate, nickname, refusal, TM52 and return at 20..60 Hz (%u inputs)\n",steps);
    return 0;
}
