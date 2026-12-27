// Interact through the playable field controls. Verify both the Shell Box
// record and each island flag, including failure before the hand closes.
#define main journey_checks
#include "journey.c"
#undef main
#include "fixture_cart.h"

static void restart(void) {
    const SaveDevice device={read_at,write_at};
    SaveInfo info=save_probe(&device);
    REQUIRE(save_allowed(&a,&g));
    REQUIRE(save_store(&device,&info,&a,&g,-1)==SAVE_VALID);
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,53);
    REQUIRE(save_resume(&device,&info,&a,&g,-1)==SAVE_VALID);
    REQUIRE(!g.unearthed.type && !g.shell_time && !g.gathering && g.dialog<0);
    idle();
}
static void go_to(int i) {
    if(!dig_shell(i) || !g.unearthed.type)near_spot(i);
    else {
        // No teleport or extra step should be needed when the hop ends.
        idle();
        REQUIRE(g.nearby==i);
    }
}
static void pickup(int i,int shells) {
    int found=g.found;
    go_to(i);ok();
    int n=0;
    while(g.gathering && ++n<80)idle();
    REQUIRE(!g.gathering && collected(&g,i) && bag_shells(&a.bag)==shells);
    REQUIRE(g.found==found+1 && g.dialog==i);
    ok();idle();
    REQUIRE(g.dialog<0 && g.nearby!=i);
}
static void dig(int i) {
    go_to(i);ok();
    REQUIRE(s->talk_line==ISLE_AskDigSpotText);
    int n=0,impact=0;
    while(s->line && ++n<100) {
        ok();
        impact+=g.sfx==SFX_STRENGTH;
    }
    REQUIRE(!s->line && seen[ISLE_UseDigText] && impact==1);
}
static void route58_shell(void) {
    reset(false);
    a.islands.wins_east=UINT32_MAX;
    coast(ROUTE58_EAST);
    int i=shore_find(ROUTE58_EAST,SHELL,3);
    REQUIRE(i>=0 && dig_shell(i) && !solid(tile(spots[i].x,spots[i].z)));
    REQUIRE(spots[i].x==shore_x(ROUTE58_EAST,16) && spots[i].z==shore_z(ROUTE58_EAST,12));
    go_to(i);ok();
    REQUIRE(s->talk_line==ISLE_DigSpotNeedDigText);dismiss();
    REQUIRE(bag_add(&a.bag,BAG_TM_DIG,1));
    go_to(i);ok();REQUIRE(s->ask==ASK_YES);cancel();dismiss();
    REQUIRE(!g.unearthed.type && !collected(&g,i));
    dig(i);
    REQUIRE(g.unearthed.type==SHELL && !collected(&g,i));
    REQUIRE(area_at(g.unearthed.x,g.unearthed.z)==ROUTE58_EAST && !solid(tile(g.unearthed.x,g.unearthed.z)));
    go_to(i);ok();
    REQUIRE(a.notice && strstr(a.notice,"Shell Box") && !collected(&g,i));
    dismiss();restart();
    REQUIRE(!collected(&g,i) && !bag_shells(&a.bag));
    REQUIRE(bag_add(&a.bag,BAG_SHELL_BOX,1));
    dig(i);
    pickup(i,1);
    REQUIRE(!g.unearthed.type && g.taken==(UINT64_C(1)<<i));
    restart();adventure_days(&a,&g,2);
    REQUIRE(g.area==ROUTE58_EAST && collected(&g,i) && bag_shells(&a.bag)==1);
    coast(VALENCIA);
    REQUIRE(!collected(&g,V_SEASHELL) && g.found==1);
}
int main(void) {
    memset(cartridge,255,sizeof(cartridge));
    reset(false);
    coast(VALENCIA);
    REQUIRE(!bag_shells(&a.bag) && !bag_quantity(&a.bag,BAG_SHELL_BOX));
    go_to(11);ok();
    REQUIRE(a.notice && strstr(a.notice,"Shell Box") && !collected(&g,11));
    ok();
    pickup(V_BOX,0);
    REQUIRE(bag_quantity(&a.bag,BAG_SHELL_BOX)==1 && !collected(&g,V_SEASHELL));
    go_to(V_SEASHELL);ok();
    REQUIRE(s->talk_line==ISLE_DigSpotNeedDigText);dismiss();
    REQUIRE(!g.unearthed.type && !collected(&g,V_SEASHELL));
    REQUIRE(bag_add(&a.bag,BAG_TM_DIG,1));
    REQUIRE(bag_field_user(&a.bag,&a.party,BD_DIG)>=0);
    go_to(V_SEASHELL);ok();REQUIRE(s->ask==ASK_YES);
    cancel();dismiss();
    REQUIRE(!g.unearthed.type && !collected(&g,V_SEASHELL));
    dig(V_SEASHELL);
    REQUIRE(g.unearthed.type==SHELL && !collected(&g,V_SEASHELL));
    int dx=abs((int)g.x/SPAN-g.unearthed.x/SPAN),dz=abs((int)g.z/SPAN-g.unearthed.z/SPAN);
    REQUIRE(dx+dz==1 && !solid(tile(g.unearthed.x,g.unearthed.z)));
    REQUIRE(!bag_shells(&a.bag));
    restart();
    REQUIRE(collected(&g,V_BOX) && !collected(&g,V_SEASHELL));
    dig(V_SEASHELL);
    pickup(V_SEASHELL,1);
    REQUIRE(!g.unearthed.type);
    pickup(11,2);
    coast(NORTH);
    pickup(12,3);
    coast(ROUTE52);
    int i=shore_find(ROUTE52,SHELL,11);
    REQUIRE(i>=0);
    pickup(i,4);
    restart();
    REQUIRE(bag_shells(&a.bag)==4 && g.area==ROUTE52 && collected(&g,i));
    coast(VALENCIA);adventure_days(&a,&g,3);
    REQUIRE(collected(&g,11) && collected(&g,12) && collected(&g,V_BOX) && collected(&g,V_SEASHELL));
    REQUIRE(g.found==5);
    // Ordinary hidden items stay distinct from soft ground.
    coast(ROUTE);
    pickup(23,4);
    dig(26);
    REQUIRE(g.gathering);
    for(int j=0;j<60 && g.gathering;j++)idle();
    REQUIRE(collected(&g,26) && bag_quantity(&a.bag,BAG_TINYMUSHROOM)==1);
    ok();idle();
    reset(true);coast(VALENCIA);
    REQUIRE(bag_add(&a.bag,BAG_SHELL_BOX,1));
    for(int j=0;j<BAG_SHELL_MAX;j++)REQUIRE(bag_collect(&a.bag,"Mysterious Shell"));
    go_to(11);ok();
    for(int j=0;j<60 && g.gathering;j++)idle();
    REQUIRE(a.notice && strstr(a.notice,"full") && !collected(&g,11) && !g.found);
    REQUIRE(bag_shells(&a.bag)==BAG_SHELL_MAX);
    route58_shell();
    adventure_free(&a);
    printf("Conches: 5 pickups, missing/full box, TM28, cancel, four restarts and rollover in %u frames.\n",frames);
    return 0;
}
