// Controller-level travel checks. Only the setup jumps between fixtures.
// Every mount, landing, pickup and return uses the normal adventure loop.
#include "adventure.h"
#include "encounter.h"
#include "reef.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fixture_cart.h"

static Adventure a;
static Game g;
static const SaveDevice flash={read_at,write_at};
static const float dt=1.f/30;

static void tick(Controls c) {
    adventure_update(&a,&g,c,dt);
    g.crossing=false; // consumed by the terrain loader on the cartridge
}
#define TAP(...) tick((Controls){__VA_ARGS__})
static void hold(Controls c,int count) {while(count-->0)tick(c);}
static void rest(int count) {hold((Controls){0},count);}
static void ok(void) {TAP(.action=true);}
static void down(void) {TAP(.up=-1);rest(1);}

static void title(void) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,8);
    story_open(&a,&g);
}
static void kit(void) {
    title();
    TAP(.reset=true);
    assert(a.mode==PLAY_FIELD && a.quick && !a.practice.active);
    a.repel=250;
    rest(2);
}

static void trial(void) {
    title();
    TAP(.hour_step=1); // R from the title
    assert(a.mode==PLAY_PRACTICE);
    TAP(.up=1);rest(1);ok();
    assert(a.mode==PLAY_FIELD && a.practice.field_test && a.quick && a.notice);
    ok(); // temporary-party warning
    a.repel=250;
    rest(2);
}
static void check_kit(void) {
    assert(bag_quantity(&a.bag,BAG_SKATEBOARD)==1);
    assert(bag_quantity(&a.bag,BAG_HM_CUT)==1);
    assert(bag_quantity(&a.bag,BAG_HM_SURF)==1);
    assert(bag_quantity(&a.bag,BAG_HM_ROCK_SMASH)==1);
    assert(bag_quantity(&a.bag,BAG_HM_FLY)==1);
    assert(bag_quantity(&a.bag,BAG_HM_DIVE)==1);
    assert(bag_quantity(&a.bag,BAG_HM_STRENGTH)==1);
    assert(bag_quantity(&a.bag,BAG_HM_WATERFALL)==1);
    assert(bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB)==1);
}
// North shore at x=90.5. Sand gives way to shallows at z=16 and sea at z=18.
static void north(float z) {
    field_arrive(&g,NORTH);
    island_flags(&a,&g);
    g.x=90.5f;g.z=z;g.dir=g.facing=g.yaw=0;
    g.sailing=tile(g.x,g.z)=='~';
    rest(2);
    assert(g.dialog<0 && !a.notice && !g.map);
}

static void open_pack(bool bag) {
    assert(a.mode==PLAY_FIELD && !g.map && !a.notice && !a.pack.screen);
    TAP(.start=true);
    assert(g.map);
    TAP(.team=!bag,.bag=bag);
    assert(a.pack.screen==(bag?PACK_LIST:PACK_PARTY));
}
static void close_pack(void) {
    if(a.pack.notice)ok();
    TAP(.start=true);
    assert(!a.pack.screen && !g.map);
    rest(1);
}
static int field_choice(int slot,const char *label) {
    open_pack(false);
    for(int i=0;i<slot;i++)down();
    ok();
    assert(a.pack.screen==PACK_MEMBER && a.pack.mon==slot);
    const char *opts[PACK_CHOICES];
    int n=pack_choices(&a.pack,opts),pos=-1;
    if(strcmp(label,"Switch")) {
        int i=0;
        while(i<n && strcmp(opts[i],"Field"))i++;
        if(i==n)return -1;
        while(i--)down();
        ok();
        assert(a.pack.screen==PACK_FIELD_MENU && a.pack.mon==slot);
        n=pack_choices(&a.pack,opts);
    }
    for(int i=0;i<n;i++)if(!strcmp(opts[i],label)) {
        assert(pos<0);
        pos=i;
    }
    return pos;
}
static void select_move(int slot,const char *label) {
    int pos=field_choice(slot,label);
    assert(pos>=0);
    for(int i=0;i<pos;i++)down();
    assert(a.pack.choice==pos);
    ok();
}
static void board(void) {
    open_pack(true);
    for(int i=0;i<BAG_POCKETS && a.pack.pocket!=BAG_KEY;i++)TAP(.hour_step=1);
    assert(a.pack.pocket==BAG_KEY);
    for(int i=0;i<bag_count(&a.bag,BAG_KEY) && pack_item(&a.pack)!=BAG_SKATEBOARD;i++)down();
    assert(pack_item(&a.pack)==BAG_SKATEBOARD);
    ok();assert(a.pack.screen==PACK_ACTION);
    ok();
}

static void confirm(int action,int slot,int kind) {
    assert(!a.pack.screen && !g.map && a.notice && a.pack.field_action==action);
    assert(a.pack.mon==slot && !save_allowed(&a,&g));
    rest(5);
    assert(a.notice && a.pack.field_action==action);
    ok();
    assert(!a.notice && !a.pack.field_action && g.mount.kind==kind);
    assert(g.mount.slot==slot && g.mount.species==party_species(a.party.slot+slot));
    assert(g.mount.shiny==party_shiny(a.party.slot+slot));
    assert(!save_allowed(&a,&g));
}
static void leave(void) {
    assert(on_excursion(&g));
    TAP(.start=true);
    assert(g.mount.returning);
    TAP(.cancel=true);
    assert(!g.mount.returning && on_excursion(&g));
    TAP(.start=true);ok();
    assert(!on_excursion(&g) && !g.map && a.mode==PLAY_FIELD);
}
static void round_trip(void) {
    SaveInfo info=save_probe(&flash);
    assert(save_allowed(&a,&g));
    assert(save_store(&flash,&info,&a,&g,-1)==SAVE_VALID);
    title();
    info=save_probe(&flash);
    assert(save_resume(&flash,&info,&a,&g,-1)==SAVE_VALID);
    assert(a.mode==PLAY_FIELD);
    rest(2);
}

static void skateboard(void) {
    kit();check_kit();
    north(13.5f);
    board();
    assert(!a.pack.screen && g.mount.kind==RIDE_BOARD);
    TAP(.up=-1,.cancel=true,.fast=true);
    hold((Controls){.up=-1,.fast=true},2);
    assert(g.speed>RUN_SPEED && g.mount.kind==RIDE_BOARD);
    TAP(.cancel=true);
    assert(!g.mount.kind);
    board();board();
    assert(!g.mount.kind && bag_quantity(&a.bag,BAG_SKATEBOARD)==1);
    // In the field test, rolling over the waterline must hand off to Surf.
    board();
    hold((Controls){.up=-1},24);
    assert(g.sailing && g.mount.kind==RIDE_SURF && g.mount.slot==1);
    board();
    assert(a.pack.notice && g.mount.kind==RIDE_SURF);
    close_pack();
}
static void pinkan_board(void) {
    kit();
    field_arrive(&g,PINKAN);island_flags(&a,&g);
    for(int i=0;i<PINKAN_RAILS;i++) {
        const SkateRail *r=skate_tracks+i;
        assert(r->length>1 && r->length<13);
        for(int k=0;k<r->length;k++) {
            float bend=r->point[k].bend/16.f;
            float x=r->x+(r->horizontal?k:bend),z=r->z+(r->horizontal?bend:k);
            assert(skate_rail(x,z) && !rail_gap(x,z) && ground_at(x,z)=='~');
            assert(skate_lift(x,z)==r->point[k].lift/16.f);
            assert(bend>-.8f && bend<.8f);
        }
    }
    assert(rail_gap(183,165) && ground_at(183,165)=='~' && ground_at(183,163)=='~');
    assert(ground_at(178,158)=='#' && solid(tile(178,158)));
    g.x=170.62f;g.z=153;g.facing=g.dir=-1.570796f;g.yaw=0;
    rest(2);
    assert(g.mount.hint==PACK_BOARD);
    ok();
    assert(g.mount.kind==RIDE_BOARD && !g.mount.loan);
    hold((Controls){.right=-1},13);
    assert(on_rail(&g)=='T' && !save_allowed(&a,&g) && skate_lift(g.x,g.z)>.85f);
    assert(g.z<152.85f && !g.sailing && !g.wake_count);
    board();
    assert(a.pack.notice && g.mount.kind==RIDE_BOARD);
    close_pack();
    TAP(.cancel=true);
    assert(g.mount.kind==RIDE_BOARD);
    for(int i=0;i<25 && on_rail(&g);i++)TAP(.right=1);
    assert(!on_rail(&g) && g.mount.kind==RIDE_BOARD);
    assert(g.speed>RUN_SPEED*1.52f);
    TAP(.cancel=true);
    assert(g.mount.kind==RIDE_NONE && save_allowed(&a,&g));
    round_trip();
    assert(g.area==PINKAN && !on_rail(&g) && g.mount.hint==PACK_BOARD);
    field_arrive(&g,MILLSWEET);island_flags(&a,&g);
    g.x=108;g.z=33.5f;g.sailing=true;g.nearby=-1;
    rest(5);
    assert(g.sailing && g.mount.kind==RIDE_SURF && !g.mount.hint);
}
static void sandbars(void) {
    kit();
    north(21.5f);
    g.x=102.5f; // Deep water on either side of a long wading bar.
    rest(15);
    int shallow=0;
    for(int i=0;i<90 && g.z<30.5f;i++) {
        TAP(.up=-1);
        assert(g.sailing && g.mount.kind==RIDE_SURF && !g.mount.launch);
        assert(g.mount.species==BD_LAPRAS_PARTNER);
        if(tile(g.x,g.z)==',') {
            shallow++;
            assert(!field_open_water(&g,g.x,g.z) && g.mount.hint!=PACK_DIVE);
        }
    }
    assert(shallow>=15 && g.z>=30.5f && tile(g.x,g.z)=='~');
    for(int i=0;i<60 && g.z>26.5f;i++)TAP(.up=1);
    assert(tile(g.x,g.z)==',');
    rest(4);
    assert(g.sailing && !g.mount.launch);
    rest(5);
    assert(!g.sailing && g.mount.launch && g.mount.landing && !save_allowed(&a,&g));
    float x=g.x,z=g.z;
    rest(13);
    assert(!g.mount.kind && !g.sailing && g.x==x && g.z==z);

    // Dry land gets a single hop even with the stick held forward.
    north(20.5f);
    rest(15);
    for(int i=0;i<60 && g.sailing;i++)TAP(.up=1);
    assert(!g.sailing && tile(g.x,g.z)==':' && g.mount.landing);
    z=g.z;
    hold((Controls){.up=1},10);
    assert(g.z==z && g.mount.landing);
    rest(4);
    assert(!g.sailing && !g.mount.kind && g.z==z);
}

static void story_shore(void) {
    title();
    a.mode=PLAY_FIELD;
    a.mom=a.mission=a.prima=true;
    a.repel=250;
    assert(adventure_partner(&a,&g,BD_CHARMANDER));
    assert(adventure_gift(&a,&g,BD_LAPRAS_PARTNER)==0);
    assert(adventure_gift(&a,&g,BD_PIDGEOT)==0);
    north(16.5f);
    assert(!a.quick && g.shore_lock && !g.mount.hint);
    assert(!bag_quantity(&a.bag,BAG_HM_CUT));
    assert(field_choice(1,"Surf")==-1);
    close_pack();
    hold((Controls){.up=-1},15);
    assert(!g.sailing && g.z<18 && !g.mount.kind);
    assert(bag_add(&a.bag,BAG_HM_FLY,1) && bag_add(&a.bag,BAG_HM_DIVE,1));
    select_move(2,"Fly");
    assert(a.pack.notice && !g.mount.kind);
    close_pack();
    assert(bag_add(&a.bag,BAG_HM_SURF,1));
    rest(1);
    assert(g.mount.hint==PACK_SURF && !g.sailing);
    float z=g.z;
    ok();confirm(PACK_SURF,1,RIDE_SURF);
    assert(g.mount.launch && g.sailing);
    rest(7);
    assert(g.mount.launch && g.z>z && g.z<z+g.mount.dz);
    TAP(.start=true);rest(9);
    assert(!g.map && !g.mount.launch && field_open_water(&g,g.x,g.z));
    assert(!g.mount.hint);
    select_move(1,"Dive");
    assert(a.pack.notice && g.mount.kind==RIDE_SURF);
    close_pack();
    round_trip();
    assert(!a.quick && g.sailing && g.mount.kind==RIDE_SURF && g.mount.slot==1);
    // A legacy save on the sea without a disc must still be able to reach shore.
    assert(bag_remove(&a.bag,BAG_HM_SURF,1));
    round_trip();
    assert(g.sailing && !g.mount.kind && !g.mount.hint);
    hold((Controls){.up=1},8);
    assert(!g.sailing && !g.mount.kind);
    hold((Controls){.up=-1},12);
    assert(!g.sailing && g.z<18);

    // The Route 53 pier divides the water. Reboard from the planks.
    a.islands.flags|=IS_CISSY|IS_CROSS|IS_LAPRAS;
    assert(bag_add(&a.bag,BAG_HM_SURF,1));
    field_arrive(&g,ROUTE53);island_flags(&a,&g);
    g.x=84.5f;g.z=96.5f;g.facing=g.dir=-1.570796f;g.yaw=0;g.sailing=false;
    rest(2);
    assert(g.shore_lock && tile(g.x,g.z)=='|' && g.mount.hint==PACK_SURF);
    ok();confirm(PACK_SURF,1,RIDE_SURF);rest(18);
    assert(g.sailing && g.x<84 && !g.mount.launch && field_open_water(&g,g.x,g.z));

    field_arrive(&g,ROUTE53);island_flags(&a,&g);
    g.x=119.5f;g.z=89.5f;g.facing=g.dir=1.570796f;g.yaw=0;g.sailing=false;
    rest(2);
    assert(tile(g.x,g.z)=='|' && g.mount.hint==PACK_SURF);
    ok();confirm(PACK_SURF,1,RIDE_SURF);rest(18);
    assert(g.sailing && g.x>=120 && !g.mount.launch && field_open_water(&g,g.x,g.z));

    // Only four units of shore at the lake, with two people standing on it.
    a.islands.east=EAST_MATEO|EAST_TREES|EAST_1F|EAST_B1F|EAST_BROCK;
    field_arrive(&g,CRYSTAL_B1F);island_flags(&a,&g);
    g.x=182.5f;g.z=52.5f;g.facing=g.dir=.785398f;g.yaw=0;g.sailing=false;
    rest(2);
    assert(g.nearby==shore_find(g.area,LOCAL,1) && !g.mount.hint);
    ok();
    assert(a.story.line && a.mode==PLAY_FIELD);
    for(int i=0;i<200 && a.story.line;i++) {rest(2);ok();}
    assert(!a.story.line && !a.notice);
    hold((Controls){.up=1,.digital=true},4);
    assert(tile(g.x,g.z)=='a' && g.shore_lock && !g.sailing);
    assert(g.nearby<0 && g.mount.hint==PACK_SURF);
    ok();confirm(PACK_SURF,1,RIDE_SURF);rest(18);
    assert(g.sailing && g.z<52 && !g.mount.launch && field_open_water(&g,g.x,g.z));
}

static void party_order(void) {
    kit();
    north(16.5f);
    assert(adventure_gift(&a,&g,BD_SQUIRTLE)==0);
    PartyMon *turtle=party_at(&a.party,3);
    BattleMon b;
    party_read(turtle,&b);
    b.move[0]=BD_SURF;
    b.pp[0]=bd_move(BD_SURF)->pp;
    party_write(turtle,&b);
    turtle->bytes[PM_PERSONALITY]|=PARTY_SHINY;
    party_reconcile(&a.party);
    assert(bag_remove(&a.bag,BAG_HM_SURF,1));
    rest(2);
    assert(!g.mount.hint && field_choice(3,"Surf")==-1);
    close_pack();
    assert(bag_add(&a.bag,BAG_HM_SURF,1));
    turtle->bytes[PM_FORM]|=PARTY_EGG;
    party_reconcile(&a.party);
    assert(!bag_ride_user(&a.bag,turtle,BD_SURF));
    assert(bag_field_user(&a.bag,&a.party,BD_SURF)==1);
    turtle->bytes[PM_FORM]&=~PARTY_EGG;
    party_reconcile(&a.party);
    rest(2);
    // The member that actually knows Surf beats the earlier compatible one.
    assert(g.mount.hint==PACK_SURF);
    ok();
    confirm(PACK_SURF,3,RIDE_SURF);
    rest(18);
    assert(g.mount.shiny && g.mount.species==BD_SQUIRTLE && g.mount.tow);
    select_move(3,"Switch");
    assert(a.pack.screen==PACK_SWAP);
    TAP(.up=1);rest(1);ok();
    close_pack();
    assert(g.mount.kind==RIDE_SURF && g.mount.slot==2 && g.mount.species==BD_SQUIRTLE);
    assert(g.mount.shiny);
    // An explicit party selection overrides automatic priority.
    assert(adventure_gift(&a,&g,BD_GHOLDENGO)==0);
    select_move(4,"Surf");
    confirm(PACK_SURF,4,RIDE_SURF);
    rest(18);
    assert(g.mount.rig==MOUNT_COINS && g.mount.hint!=PACK_DIVE);
    select_move(1,"Dive");
    assert(a.pack.notice && g.mount.rig==MOUNT_COINS);
    close_pack();
    assert(g.mount.kind==RIDE_SURF && g.mount.slot==4);
}

static void fly(int slot) {
    select_move(slot,"Fly");
    confirm(PACK_FLY,slot,RIDE_FLY);
}
// Guide the mount with the stick. Headings are world-relative and wrap at pi.
static void steer(Opening target) {
    Mount *m=&g.mount;
    for(int i=0;i<60;i++) {
        float goal=atan2f(target.x-m->x,target.z-m->z);
        float delta=remainderf(m->heading-goal,6.2831853f);
        if(fabsf(delta)<.04f)return;
        TAP(.right=copysignf(1,delta));
    }
    assert(0 && "could not turn toward destination");
}
static void land(int area) {
    Mount *m=&g.mount;
    assert(m->kind==RIDE_FLY);
    Opening target=fly_landing(area);
    rest(2);
    for(int i=0;i<1400 && reef_dist2(m->x,m->z,target)>11*11;i++) {
        assert(m->kind==RIDE_FLY);
        steer(target);
        TAP(.up=1,.fast=true);
    }
    assert(m->hint && m->place==area);
    if(area<AREAS && !field_visited(&g.visited,area)) {
        FieldVisits before=g.visited;
        assert(m->hint==2);
        ok();
        assert(m->kind==RIDE_FLY && m->alert>0 && g.sfx==SFX_WRONG && !memcmp(&g.visited,&before,sizeof(before)));
        // Supply a previous visit for the successful landing case.
        field_visit(&g.visited,area);
        rest(1);
    }
    assert(m->hint==1);
    ok();
    if(sky_clearing(area)) {
        assert(m->kind==(area==SKY_ORCHARD?RIDE_COVE:RIDE_GLADE));
        assert(m->place==area && !save_allowed(&a,&g));
        return;
    }
    assert(!m->kind && !g.sailing && g.area==area && g.district==shores[area].district);
    assert(g.x==landing[area][0]+.5f && g.z==landing[area][1]+.5f);
    assert(!solid(tile(g.x,g.z)) && tile(g.x,g.z)!='~' && field_visited(&g.visited,area));
    rest(2);
    assert(g.area==area && a.mode==PLAY_FIELD);
}
static void waypoints(void) {
    kit();
    float x=g.x,z=g.z;
    PartyMon before=a.party.slot[2];
    fly(2);
    assert(g.mount.mega==BD_PIDGEOT_MEGA && !g.mount.powered);
    hold((Controls){.up=1,.fast=true},3);
    assert(!g.mount.powered);
    hold((Controls){.up=1,.fast=true},26);
    assert(g.mount.powered && g.mount.velocity>73 && !memcmp(&before,&a.party.slot[2],sizeof(before)));
    hold((Controls){.up=1},19);
    assert(!g.mount.powered && g.mount.velocity<30);
    leave();
    assert(!memcmp(&before,&a.party.slot[2],sizeof(before)));
    party_set_item(&a.party.slot[2],0);
    fly(2);
    assert(!g.mount.mega);
    hold((Controls){.up=1,.fast=true},26);
    assert(!g.mount.powered && g.mount.velocity>40 && g.mount.velocity<44);
    leave();
    a.party.slot[2]=before;
    assert(bag_remove(&a.bag,BAG_MEGA_CHARM,1));
    fly(2);
    assert(!g.mount.mega);
    hold((Controls){.up=1,.rise=true,.orbit=1,.camera_hold=true},100);
    assert(g.mount.y==SKY_TOP && g.mount.z<z-60 && !g.mount.hint);
    assert(g.mount.portrait>.9f && g.mount.look>.5f);
    ok();
    assert(g.mount.kind==RIDE_FLY && g.mount.alert>0 && g.sfx==SFX_WRONG);
    hold((Controls){.up=-1,.descend=true},110);
    assert(g.mount.y==SKY_FLOOR && g.mount.velocity<0);
    leave();
    assert(g.area==VALENCIA && g.x==x && g.z==z && !g.mount.kind);
    // A shared met location must never unlock a neighbouring landing.
    assert(encounter_landmark(ROUTE55)==encounter_landmark(ROUTE55_COVE));
    assert(encounter_landmark(ROUTE)==encounter_landmark(NORTH));
    assert(encounter_landmark(ROUTE)==encounter_landmark(HANGAR));
    unsigned places=0;
    for(int k=0;k<AREAS;k++) {
        if(cave_area(k) || k==FUKUHARA_PAST) {
            assert(!sky_waypoint(k) && !sky_landable(&(FieldVisits){{UINT64_MAX,UINT64_MAX,UINT64_MAX,UINT64_MAX}},k));
            continue;
        }
        FieldVisits only={0};
        field_visit(&only,k);
        assert(sky_waypoint(k) && !sky_landable(&(FieldVisits){0},k) && sky_landable(&only,k));
        for(int other=0;other<AREAS;other++)assert(sky_landable(&only,other)==(k==other));
        Opening p=fly_landing(k);
        assert(p.x>=SKY_X0 && p.x<=SKY_X1 && p.z>=SKY_Z0 && p.z<=SKY_Z1);
        if(k>=ROUTE56_WEST) {
            // Neither launching a flight nor scouting a new shore may
            // create a visit bit. This also exercises bits 32 through 38.
            assert(!field_visited(&g.visited,k));
            unsigned d=shores[k].district;
            Opening origin=sky_offset(k);
            assert(origin.x==338+sea_origin_x(d) && origin.z==-198+sea_origin_z(d));
        }
        FieldVisits before=g.visited;
        fly(2);
        land(k);
        field_visit(&before,k);
        assert(!memcmp(&g.visited,&before,sizeof(before)));
        places++;
    }
    assert(places==33);
    for(int k=AREAS;k<SKY_PLACES;k++) {
        assert(sky_waypoint(k) && sky_landable(&(FieldVisits){0},k));
        Opening p=fly_landing(k);
        assert(p.x>=SKY_X0 && p.x<=SKY_X1 && p.z>=SKY_Z0 && p.z<=SKY_Z1);
    }
    assert(!sky_waypoint(SKY_SEA) && !sky_landable(&(FieldVisits){{UINT64_MAX,UINT64_MAX,UINT64_MAX,UINT64_MAX}},SKY_SEA));
    // Both time periods of the upper cave are forbidden. The open-air
    // scene in the past and the indoor climbing gym also reject Fly.
    for(int k=0;k<AREAS;k++)if(cave_area(k) || k==FUKUHARA_PAST) {
        field_arrive(&g,k);
        island_flags(&a,&g);
        rest(2);
        select_move(2,"Fly");
        assert(a.pack.notice && !g.mount.kind);
        close_pack();
    }
}

static void sea_loop(void) {
    kit();
    field_arrive(&g,PINKAN);island_flags(&a,&g);
    g.x=185;g.z=157;g.facing=g.dir=g.yaw=0;
    rest(2);
    assert(g.mount.hint==PACK_BOARD);
    ok();
    hold((Controls){.up=-1},40);
    assert(circuit_entry(&g));
    for(int run=0;run<3;run++) {
        ok();
        assert(riding_circuit(&g));
        int jumps=0,frames=0,taps=0,grabs=0,opportunity=0;
        unsigned slides=0;
        float high=0,peak=0;
        while(riding_circuit(&g)) {
            assert(!g.sailing && !save_allowed(&a,&g));
            assert(++frames<700);
            high=fmaxf(high,g.mount.y);
            if(!g.hop && g.mount.pitch>.15f)peak=fmaxf(peak,g.speed);
            float left=next_rail_jump(g.mount.circuit);
            bool jumping=g.hop>0;
            if(g.hop)assert(!board_slide(&g));
            if(board_slide(&g)==1) {
                slides|=1u<<jumps;
                BoardTilt t=board_tilt(&g);
                if(g.mount.pitch>.10f)assert(t.sr>0);
            }
            bool ready=rail_orange_in_reach(&g);
            if(ready) {
                opportunity++;
                assert(jumps==2 && run!=2);
            }
            if(!run && !left) {
                float at=g.mount.circuit;
                rest(9);
                assert(!g.hop && !g.speed && g.mount.circuit==at);
                TAP(.cancel=true);
            } else if(run==1 && left<1.15f && !jumping && !g.mount.jump_buffer) {
                TAP(.cancel=true);
                taps++;
            } else {
                // Miss on either side of the apex on the first run,
                // catch the second time, and try again after collecting.
                bool reach=jumping && (run?g.hop>.45f && g.hop<.56f:!ready);
                TAP(.right=run!=0,.fast=run==2,.action=reach);
            }
            if(g.sound==GOT) {
                assert(ready && run==1 && g.mount.alert>1);
                grabs++;
            }
            if(!jumping && g.hop)jumps++;
            if(g.hop)assert(rail_transfer(&g));
        }
        assert(jumps==2 && high>5 && (!taps || taps==2));
        // The raised beach puts a descent before the first gap too.
        // All three downhills reach the sideways stance. Both jumps
        // and the final climb back to the junction must straighten it.
        const RailCircuit *loop=pinkan_circuit();
        assert(loop->nodes[0].y==rail_deck(185)+RAIL_LIP/16.f);
        assert(loop->nodes[0].y-loop->nodes[loop->lip[0]].y>1);
        assert(loop->nodes[loop->count-1].y==loop->nodes[0].y);
        assert(slides==7 && !board_slide(&g));
        assert(peak>(run?13:9) && peak<14.7f);
        if(!run)assert(opportunity>=9 && opportunity<=11);
        assert(grabs==(run==1) && !!(a.islands.east&EAST_ORANGE_RAIL)==(run>0));
        assert(circuit_entry(&g) && !g.mount.jump_buffer && !g.sailing);
    }
    TAP(.right=-1,.cancel=true,.fast=true);
    assert(rail_transfer(&g));
    rest(25);
    assert(!g.hop && g.x<182 && on_rail(&g)=='V');
    hold((Controls){.up=1},14);
    assert(!on_rail(&g));
    TAP(.cancel=true);
    round_trip();
    assert(sky_oranges(&a.islands)==FRUIT_RAIL);
}

static void clearing_motion(void) {
    kit();
    fly(2);
    land(SKY_ORCHARD);
    Controls walk={0},run={0};
    movement_input(&walk,37,0,0,0,false);
    movement_input(&run,0,75,0,0,false);
    hold(walk,30);
    assert(fabsf(g.mount.dx-2.4f)<.01f && g.gait<.01f);
    int steps=0;
    for(int i=0;i<29;i++) {
        tick(run);
        if(g.sound==STEP)steps++;
        assert(g.phase>=0 && g.phase<6.283186f);
    }
    assert(steps>=3 && g.gait>.9f);
    hold((Controls){.up=1},180);
    assert(g.stride<.01f && g.speed<.01f && g.sound!=STEP);
    assert(hypotf(g.mount.dx,g.mount.dz)<5.701f);
    for(int i=0;i<48;i++) {
        TAP(.up=-1,.right=-.59f);
        assert(hypotf(g.mount.dx+2,g.mount.dz-2.5f)>1.159f);
    }
}

static void orange(int where,bool first) {
    unsigned bit=clearings[where-AREAS].fruit;
    unsigned before=sky_oranges(&a.islands);
    FieldVisits visits=g.visited;
    assert(((before&bit)==0)==first);
    land(where);
    hold((Controls){.up=1,.right=1},11);
    hold((Controls){.up=1},10);
    assert(g.mount.hint==(first?1:0));
    ok();
    if(first) {
        float x=g.mount.dx,z=g.mount.dz;
        hold((Controls){.up=-1},10);
        assert(g.mount.dx==x && g.mount.dz==z);
        TAP(.start=true);
        float timer=g.mount.alert;
        rest(30);
        assert(g.mount.returning && g.mount.alert==timer);
        TAP(.cancel=true);
        int pickup=0;
        for(int i=0;i<26;i++) {
            rest(1);
            if(g.sound==GOT)pickup++;
        }
        assert(pickup==1);
    } else assert(!g.mount.alert);
    assert(sky_oranges(&a.islands)==(before|bit));
    assert(!g.mount.hint && g.mount.fruit==sky_oranges(&a.islands));
    hold((Controls){.up=-1,.right=-1},24);
    assert(g.mount.hint==2);
    ok();
    assert(g.mount.kind==RIDE_FLY && !memcmp(&g.visited,&visits,sizeof(visits)));
}
static void oranges(void) {
    kit();
    fly(2);
    orange(SKY_ORCHARD,true);
    leave();
    round_trip();
    assert(a.quick);
    assert(sky_oranges(&a.islands)==FRUIT_COVE);
    a.islands.east|=EAST_ORANGE_RAIL;
    fly(2);
    orange(SKY_ORCHARD,false);
    orange(SKY_GROVE,true);
    land(JUNGLE);
    round_trip();
    assert(g.area==JUNGLE && a.quick);
    unsigned original=FRUIT_COVE|FRUIT_GROVE|FRUIT_RAIL;
    assert(sky_oranges(&a.islands)==original);
    FieldVisits visits=g.visited;
    float x=g.x,z=g.z;
    fly(2);
    orange(SKY_GROVE,false);
    orange(SKY_ORCHARD,false);
    orange(SKY_SUNBURST,true);
    assert((a.islands.east&EAST_ORANGE_SUNBURST) && !(a.islands.east&EAST_ORANGE_PINKAN));
    leave();
    round_trip();
    assert(g.area==JUNGLE && !memcmp(&g.visited,&visits,sizeof(visits)) && g.x==x && g.z==z);
    assert(sky_oranges(&a.islands)==(original|FRUIT_SUNBURST));
    fly(2);
    orange(SKY_SUNBURST,false);
    orange(SKY_PINKAN,true);
    assert(a.islands.east&EAST_ORANGE_PINKAN);
    land(SKY_PINKAN);
    leave(); // Return directly from the bluff without taking off again.
    round_trip();
    assert(g.area==JUNGLE && !memcmp(&g.visited,&visits,sizeof(visits)) && g.x==x && g.z==z);
    assert(sky_oranges(&a.islands)==(original|FRUIT_SUNBURST|FRUIT_PINKAN));
    fly(2);
    orange(SKY_PINKAN,false);
    orange(SKY_SUNBURST,false);
    leave();
}

static void outcrops(void) {
    unsigned seen=0;
    for(int area=0;area<AREAS;area++) {
        if(!deep_map(area))continue;
        for(int j=-deep_cz(area);j<deep_cz(area);j++)for(int i=-deep_cx(area);i<deep_cx(area);i++) {
            ReefPatch p=reef_patch(area,i,j);
            char c=deep_at(area,p.x,p.z);
            if(!reef_rock(p) || deep_wall(c) || c=='S' || c=='D' || c=='g')continue;
            if(deep_reserved(area,i+deep_cx(area),j+deep_cz(area)))continue;
            float top=reef_bottom(p.x,p.z)+.79f*p.size;
            assert(reef_clearance(area,p.x,p.z)>top);
            seen++;
        }
    }
    assert(seen>300);
}

// Check the party action and the Surf shortcut independently. A Surf
// destination (or dark-looking sea tile) is not itself a Dive entrance.
static void slowpoke_surf(void) {
    const int family[]={BD_SLOWPOKE,BD_SLOWPOKE_GALAR};
    for(int i=0;i<2;i++) {
        kit();
        north(16.5f);
        assert(party_generate(party_at(&a.party,1),family[i],55,368223));
        party_reconcile(&a.party);
        rest(2);
        select_move(1,"Surf");
        confirm(PACK_SURF,1,RIDE_SURF);
        rest(18);
        Mount *m=&g.mount;
        assert(g.sailing && !m->tow && m->rig==MOUNT_BACK && m->species==family[i]);
        field_arrive(&g,ROUTE55);
        island_flags(&a,&g);
        g.x=shore_x(ROUTE55,20);g.z=shore_z(ROUTE55,27);g.sailing=true;
        g.nearby=-1;rest(2);
        select_move(1,"Dive");
        confirm(PACK_DIVE,1,RIDE_DIVE);
        hold((Controls){.descend=true},45);
        assert(m->tow && m->species==family[i]);
        leave();
        assert(g.sailing && m->kind==RIDE_SURF && !m->tow && m->species==family[i]);
    }
}

static void reef(void) {
    int shallow=0,open=0;
    for(int area=0;area<AREAS;area++) {
        kit();
        field_arrive(&g,area);
        island_flags(&a,&g);
        bool tested=false;
        for(int j=0;j<shores[area].d;j+=2)for(int i=0;i<shores[area].w;i+=2) {
            float x=shores[area].x+i+1,z=shores[area].z+j+1;
            if(dive_patch(area,x,z)) {
                assert(deep_map(area));
                open++;continue;
            }
            if(tested)continue;
            g.x=x;g.z=z;g.sailing=true;
            if(!field_open_water(&g,x,z))continue;
            g.nearby=-1;
            rest(2);
            if(g.area!=area || g.mount.kind!=RIDE_SURF || g.nearby>=0 || a.notice)continue;
            assert(g.mount.hint!=PACK_DIVE);
            select_move(1,"Dive");
            assert(a.pack.notice && g.mount.kind==RIDE_SURF);
            close_pack();
            tested=true;shallow++;
        }
    }
    assert(shallow>=10 && open==140);
    kit();
    field_arrive(&g,ROUTE55);
    island_flags(&a,&g);
    g.x=shore_x(ROUTE55,20);g.z=shore_z(ROUTE55,27);g.sailing=true;
    g.nearby=-1;rest(2);
    float x=g.x,z=g.z;
    select_move(1,"Dive");
    confirm(PACK_DIVE,1,RIDE_DIVE);
    hold((Controls){.descend=true},95);
    Mount *m=&g.mount;
    assert(m->y>reef_bottom(m->x,m->z)+2 && m->y<-9);
    hold((Controls){.up=1,.right=-1,.fast=true},15);
    leave();
    assert(g.sailing && m->kind==RIDE_SURF && g.x==x && g.z==z);
}

static void under(int area,int i,int j) {
    kit();
    field_arrive(&g,area);
    island_flags(&a,&g);
    g.x=shore_x(area,i);g.z=shore_z(area,j);g.sailing=true;g.facing=0;
    g.nearby=-1;g.dir=g.yaw=0;
    rest(2);
    assert(field_open_water(&g,g.x,g.z));
    assert(g.mount.hint==PACK_DIVE);
    ok();confirm(PACK_DIVE,1,RIDE_DIVE);
    assert(g.mount.place==area && g.mount.openings>0);
    assert(deep_clear(area,g.mount.x,g.mount.z,1.01f));
}
static void passages(void) {
    // The descent patches on Route 55 and B2F have different offsets.
    int entries=0,exits=0;
    for(int side=0;side<2;side++) {
        int area=side?CRYSTAL_B2F:ROUTE55;
        under(area,side?15:20,side?25:27);
        Mount *m=&g.mount;
        assert(deep_i(area,m->x)==(side?7:20) && deep_j(area,m->z)==(side?7:27));
        Opening start=deep_origin(area);
        for(int j=0;j<2*deep_cz(area);j++)for(int i=0;i<2*deep_cx(area);i++) {
            float x=4*(i-deep_cx(area))+2,z=4*(j-deep_cz(area))+2;
            float u=start.x+.5f*x,v=start.z+.5f*z;
            char c=dive_cell(area,i,j);
            assert(c==deep_at(area,x,z));
            if(dive_patch(area,u,v)) {
                assert(deep_clear(area,x,z,1.1f));
                entries++;
            }
            if(c=='j') {
                assert(deep_edge(area,x,z)<0 && tile(u,v)=='~');
                exits++;
            }
            if(deep_wall(c))assert(!deep_clear(area,x,z,.5f));
        }
        float x=g.x,z=g.z;
        FieldVisits visited=g.visited;
        Opening p=deep_pass(area);
        m->x=p.x;m->z=p.z+(side?-5:5);m->heading=side?0:3.14159265f;
        rest(20);
        for(int k=0;k<48 && m->place==area;k++)TAP(.up=1);
        assert(m->place==(side?ROUTE55:CRYSTAL_B2F) && m->kind==RIDE_DIVE);
        assert(!memcmp(&g.visited,&visited,sizeof(visited)) && g.area==area && field_district==shores[area].district);
        leave();
        assert(g.area==area && g.x==x && g.z==z && g.sailing);
        assert(!memcmp(&g.visited,&visited,sizeof(visited)) && g.mount.kind==RIDE_SURF);
        under(area,side?15:20,side?25:27);
        m->x=p.x;m->z=p.z+(side?-5:5);m->heading=side?0:3.14159265f;
        rest(20);
        for(int k=0;k<48 && m->place==area;k++)TAP(.up=1);
        hold((Controls){.rise=true},36);
        assert(m->kind==RIDE_DIVE && !m->hint && m->y<=-3);
        int next=m->place;
        if(!side) {
            // Going north from the entrance should reach cave daylight.
            for(int k=0;k<150 && !m->hint;k++)TAP(.up=1);
        } else {
            m->x=-22;m->z=-10;
        }
        rest(50);
        assert(m->hint);
        float tx=deep_origin(next).x+m->x*.5f,tz=deep_origin(next).z+m->z*.5f;
        for(int k=0;k<50 && on_excursion(&g);k++)TAP(.rise=true);
        assert(g.area==next && g.sailing && m->kind==RIDE_SURF);
        assert(fabsf(g.x-tx)<.2f && fabsf(g.z-tz)<.2f);
        field_visit(&visited,next);
        assert(!memcmp(&g.visited,&visited,sizeof(visited)));
        assert(field_open_water(&g,g.x,g.z));
    }
    assert(entries==96 && exits==278);
}
static void kelp(void) {
    // Swim due north from the same opening on two passes. The high
    // route leaves the encounter stream untouched, even with a Lure.
    for(int high=1;high>=0;high--) {
        under(ROUTE55,20,22);
        a.seed=8;a.lure=250;a.repel=0;
        party_set_item(party_at(&a.party,0),BAG_SMOKE_BALL);
        Mount *m=&g.mount;
        m->heading=3.14159265f;
        if(!high)hold((Controls){.descend=true},63);
        for(int k=0;k<164 && a.mode==PLAY_FIELD;k++)TAP(.up=1,.fast=true);
        assert(deep_at(ROUTE55,m->x,m->z)=='g');
        if(high) {
            assert(a.mode==PLAY_FIELD && a.seed==8);
            leave();continue;
        }
        assert(a.mode==PLAY_BATTLE && a.transition>0);
        Battle *b=&a.duel.battle;
        assert(b->environment==BENV_UNDERWATER && !b->surfing && !b->cave);
        assert(b->mon[1].level>=30 && b->mon[1].level<=31);
        int s=b->mon[1].species;
        assert(s==BD_SHELLDER || s==BD_CORSOLA || s==BD_MAREANIE || s==BD_SKRELP || s==BD_RELICANTH);
        float x=m->x,y=m->y,z=m->z;
        for(int j=0;a.mode==PLAY_BATTLE;j++) {
            if(j==7599)fprintf(stderr,"Phase=%d event=%d pack=%d msg=%s transition=%f cmd=%d res=%d end=%d\n",
                b->phase,b->event.kind,a.pack.screen,a.notice?a.notice:a.duel.line[0],
                a.transition,a.duel.command,b->result,a.duel.ending);
            assert(j<7600);
            if(b->phase==BATTLE_CHOICE && a.duel.command!=CMD_RUN)TAP(.cancel=true);
            else ok();
        }
        assert(b->result==BATTLE_FLED && a.mode==PLAY_FIELD && on_excursion(&g));
        assert(m->kind==RIDE_DIVE && m->x==x && m->y==y && m->z==z);
        leave();
        assert(g.area==ROUTE55 && g.sailing && g.x==61 && g.z==113);
    }
}
static void eastern_reefs(void) {
    // The northern Grapefruit opening has a negative source Z offset.
    // A dive always lands in its matching underwater cell.
    const int sites[][5]={{ROUTE56_WEST,32,6,32,6},{ROUTE56_WEST,10,34,10,34},
                         {GRAPEFRUITS,30,0,8,2},{GRAPEFRUITS,62,10,40,12},{ROUTE58,20,6,2,2}};
    Mount *m=&g.mount;
    int exits=0;
    for(int k=0;k<5;k++) {
        int area=sites[k][0];
        under(area,sites[k][1],sites[k][2]);
        assert(deep_i(area,m->x)==sites[k][3] && deep_j(area,m->z)==sites[k][4]);
        if(k==0 || k==2 || k==4) {
            DiveGrid grid=deep_grid(area);
            for(int j=0;j<2*grid.cz;j++)for(int i=0;i<2*grid.cx;i++) {
                if(dive_cell(area,i,j)!='j')continue;
                float x=shore_x(area,i+grid.dx),z=shore_z(area,j+grid.dz);
                assert(dive_patch(area,x,z) && field_open_water(&g,x,z));
                assert(deep_clear(area,4*(i-grid.cx)+2,4*(j-grid.cz)+2,1.1f));
                exits++;
            }
        }
        leave();
    }
    assert(exits==44);
    // Both directions of the open boundary. The field changes only
    // once the swimmer rises into the destination's shaft of light.
    for(int side=0;side<2;side++) {
        int from=side?GRAPEFRUITS:ROUTE58,to=side?ROUTE58:GRAPEFRUITS;
        under(from,side?30:20,side?0:6);
        FieldVisits visited=g.visited;
        m->x=side?-78:6;m->z=side?-31:55;m->heading=side?3.14159265f:0;
        m->y=-9;
        for(int i=0;i<40 && m->place==from;i++)TAP(.up=1);
        assert(m->place==to && m->velocity>0 && m->y==-9);
        assert(deep_i(to,m->x)==(side?6:2) && deep_j(to,m->z)==(side?27:0));
        assert(g.area==from && !memcmp(&g.visited,&visited,sizeof(visited)) && field_district==shores[from].district);
        m->velocity=0;
        m->x=side?-10:-54;m->z=side?-46:-22;
        rest(25);
        assert(m->hint);
        for(int i=0;i<90 && on_excursion(&g);i++)TAP(.rise=true);
        assert(g.area==to && g.sailing && m->kind==RIDE_SURF);
        field_visit(&visited,to);
        assert(!memcmp(&g.visited,&visited,sizeof(visited)) && field_open_water(&g,g.x,g.z));
        assert(g.x==shore_x(to,side?20:30) && g.z==shore_z(to,side?6:0));
    }
}
static void eastern_treasure(void) {
    static const uint16_t items[]={BAG_DIVE_BALL,BAG_MAX_ETHER,BAG_TM_BRINE,BAG_BIG_PEARL,BAG_STAR_PIECE};
    Mount *m=&g.mount;
    under(ROUTE56_WEST,32,6);
    for(int i=0;i<5;i++) {
        const DiveSite *site=dive_sites+i;
        assert(site->item==items[i] && site->hidden==(i>=3) && deep_active(m,i));
        Opening p=deep_site(i);
        m->x=p.x+(i==4?1.35f:0);m->z=p.z+(i==3?1.35f:0);m->y=-5;
        assert(deep_clear(m->place,m->x,m->z,1.02f));
        rest(2);assert(!m->dive_target);
        m->y=-11;
        rest(2);assert(m->dive_target==i+1);
        int n=bag_quantity(&a.bag,items[i]);
        if(i==2) {
            Bag before=a.bag;
            assert(bag_add(&a.bag,items[i],BAG_STACK_MAX-n));
            ok();assert(a.notice && deep_active(m,i));
            ok();a.bag=before;
        }
        ok();
        assert(a.notice && !deep_active(m,i) && bag_quantity(&a.bag,items[i])==n+1);
        ok();rest(2);assert(!m->dive_target);
    }
    assert(a.islands.dive_items==31);
    leave();
    round_trip();
    assert(a.islands.dive_items==31);
    ok();confirm(PACK_DIVE,1,RIDE_DIVE);
    assert(m->dive_taken==31);
    leave();
}
static void eastern_rocks(void) {
    Mount *m=&g.mount;
    for(int side=0;side<2;side++) {
        under(side?ROUTE58:GRAPEFRUITS,side?20:30,side?6:0);
        for(int i=side?7:5;i<(side?10:7);i++) {
            Opening p=deep_site(i);
            m->x=p.x+2.3f;m->z=p.z;m->y=-11;
            assert(deep_clear(m->place,m->x,m->z,1.02f));
            rest(2);assert(m->dive_target==i+1);
            ok();assert(m->dive_action==DIVE_ASK);
            TAP(.cancel=true);assert(!m->dive_action && deep_active(m,i));
            if(i==9) {a.lure=200;a.repel=0;}
            Bag expected=a.bag;
            uint32_t seed=a.seed;
            RewardFind drop={0};
            if(i!=9)drop=rewards_rock(&expected,&a.party,&seed);
            ok();ok();assert(m->dive_action==DIVE_STRIKE);
            for(int k=0;k<45 && m->dive_action;k++)rest(1);
            assert(!m->dive_action && !deep_active(m,i) && !a.islands.dive_items);
            assert(!memcmp(&expected,&a.bag,sizeof(Bag)));
            if(i!=9) {
                assert(seed==a.seed && !!a.notice==!!drop.status);
                if(a.notice){ok();assert(!a.notice);}
            }
        }
        if(!side) {
            leave();rest(2);ok();confirm(PACK_DIVE,1,RIDE_DIVE);
            assert(!m->dive_taken);
            leave();
        } else {
            Battle *b=&a.duel.battle;
            assert(a.mode==PLAY_BATTLE && b->environment==BENV_UNDERWATER && b->location==127);
            assert(b->mon[1].level==15 && (b->mon[1].species==BD_KRABBY || b->mon[1].species==BD_STUNFISK));
        }
    }
}
static void eastern_kelp(void) {
    const int sites[][5]={{ROUTE56_WEST,32,6,8,12},{GRAPEFRUITS,62,10,20,9},{ROUTE58,20,6,3,9}};
    Mount *m=&g.mount;
    for(int i=0;i<3;i++) {
        int area=sites[i][0];
        under(area,sites[i][1],sites[i][2]);
        m->x=4*(sites[i][3]-deep_cx(area))+2;m->z=4*(sites[i][4]-deep_cz(area))+2;
        assert(deep_at(area,m->x,m->z)=='g');
        a.seed=8;a.lure=250;a.repel=0;g.weather.choice=SKY_STORM;
        m->shallows=4;rest(1);assert(a.mode==PLAY_FIELD && a.seed==8);
        m->y=-10;
        for(int j=0;j<150 && a.mode==PLAY_FIELD;j++) {m->shallows=4;rest(1);}
        Battle *b=&a.duel.battle;
        assert(a.mode==PLAY_BATTLE && b->environment==BENV_UNDERWATER && b->location==127);
        assert(!b->cave && !b->surfing && b->weather==BW_CLEAR && b->terrain==BT_NONE);
        assert(b->mon[1].level>=30 && b->mon[1].level<=31);
    }
}
static void rental(void) {
    trial();check_kit();
    assert(!save_allowed(&a,&g));
    Party original=a.practice.roster;
    select_move(1,"Dive");
    assert(a.pack.notice && !g.mount.kind);
    close_pack();
    north(16.5f);
    select_move(3,"Surf");
    confirm(PACK_SURF,3,RIDE_SURF);
    hold((Controls){.up=-1},24);
    assert(g.mount.rig==MOUNT_TANDEM && g.mount.hint!=PACK_DIVE);
    select_move(1,"Dive");
    assert(a.pack.notice && g.mount.rig==MOUNT_TANDEM);
    close_pack();
    field_arrive(&g,ROUTE55);
    island_flags(&a,&g);
    g.x=shore_x(ROUTE55,20);g.z=shore_z(ROUTE55,27);g.sailing=true;
    g.nearby=-1;rest(2);
    assert(g.mount.hint==PACK_DIVE);
    float x=g.x,z=g.z;
    ok();
    confirm(PACK_DIVE,1,RIDE_DIVE);
    for(int i=0;i<60 && on_excursion(&g);i++)TAP(.rise=true);
    assert(g.mount.kind==RIDE_SURF && g.sailing && g.x==x && g.z==z);
    fly(3);
    assert(g.mount.rig==MOUNT_BALLOON);
    leave();
    assert(g.mount.kind==RIDE_SURF && g.sailing && g.x==x && g.z==z);
    fly(0);
    land(TANGELO);
    assert(!save_allowed(&a,&g));
    // Exit through the field trial prompt, leaving the rental editor untouched.
    TAP(.start=true);TAP(.reset=true);TAP(.bag=true);ok();
    assert(a.mode==PLAY_PRACTICE && !a.practice.field_test);
    assert(!memcmp(&original,&a.practice.roster,sizeof original));
    assert(!bag_quantity(&a.bag,BAG_SKATEBOARD));
}

int main(void) {
    memset(cartridge,255,sizeof cartridge);
    skateboard();
    pinkan_board();
    sea_loop();
    story_shore();
    sandbars();
    party_order();
    waypoints();
    clearing_motion();
    oranges();
    outcrops();
    slowpoke_surf();
    reef();
    passages();
    kelp();
    eastern_reefs();
    eastern_treasure();
    eastern_rocks();
    eastern_kelp();
    rental();
    puts("Verified Surf, skateboard, 33 Fly destinations, four hidden landings, five saved oranges, 140 launches, 322 reef exits, treasures, rocks and underwater crossings");
    adventure_free(&a);
    return 0;
}
