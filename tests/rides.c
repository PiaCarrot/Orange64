// Controller-level travel checks. Only the setup jumps between fixtures.
// Every mount, landing, pickup and return uses the normal adventure loop.
#include "adventure.h"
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
    assert(bag_quantity(&a.bag,BAG_HM_SURF)==1);
    assert(bag_quantity(&a.bag,BAG_HM_FLY)==1);
    assert(bag_quantity(&a.bag,BAG_HM_DIVE)==1);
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
    assert(g.mount.shiny && g.mount.species==BD_SQUIRTLE);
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
    assert(g.mount.rig==MOUNT_COINS && g.mount.hint==PACK_DIVE);
    ok();
    confirm(PACK_DIVE,1,RIDE_DIVE);
    leave();
    assert(g.mount.kind==RIDE_SURF && g.mount.slot==1);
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
    for(int i=0;i<600 && reef_dist2(m->x,m->z,target)>11*11;i++) {
        assert(m->kind==RIDE_FLY);
        steer(target);
        TAP(.up=1,.fast=true);
    }
    assert(m->hint && m->place==area);
    ok();
    if(area==SKY_ORCHARD || area==SKY_GROVE) {
        assert(m->kind==(area==SKY_ORCHARD?RIDE_COVE:RIDE_GLADE));
        assert(!save_allowed(&a,&g));
        return;
    }
    assert(!m->kind && !g.sailing && g.area==area && g.district==shores[area].district);
    assert(g.x==landing[area][0]+.5f && g.z==landing[area][1]+.5f);
    assert(!solid(tile(g.x,g.z)) && tile(g.x,g.z)!='~' && (g.visited&(1u<<area)));
    rest(2);
    assert(g.area==area && a.mode==PLAY_FIELD);
}
static void waypoints(void) {
    kit();
    float x=g.x,z=g.z;
    fly(2);
    hold((Controls){.up=1,.rise=true,.orbit=1,.camera_hold=true},100);
    assert(g.mount.y==SKY_TOP && g.mount.z<z-60 && !g.mount.hint);
    assert(g.mount.portrait>.9f && g.mount.look>.5f);
    ok();
    assert(g.mount.kind==RIDE_FLY && g.mount.alert>0 && g.sfx==SFX_WRONG);
    hold((Controls){.up=-1,.descend=true},110);
    assert(g.mount.y==SKY_FLOOR && g.mount.velocity<0);
    leave();
    assert(g.area==VALENCIA && g.x==x && g.z==z && !g.mount.kind);
    for(int k=0;k<ALTERING_CAVE;k++) {
        fly(2);
        land(k);
    }
    field_arrive(&g,ALTERING_CAVE);
    rest(2);
    select_move(2,"Fly");
    assert(a.pack.notice && !g.mount.kind);
    close_pack();
}

static void orange(int where,bool first) {
    uint32_t flag=where==SKY_ORCHARD?IS_ORANGE_COVE:IS_ORANGE_GROVE;
    assert(((a.islands.flags&flag)==0)==first);
    land(where);
    hold((Controls){.up=1,.right=1},24);
    hold((Controls){.up=1},18);
    assert(g.mount.hint==(first?1:0));
    ok();
    if(first) {
        float x=g.mount.dx,z=g.mount.dz;
        hold((Controls){.up=-1},10);
        assert(g.mount.dx==x && g.mount.dz==z);
        int pickup=0;
        for(int i=0;i<26;i++) {
            rest(1);
            if(g.sound==GOT)pickup++;
        }
        assert(pickup==1);
    } else assert(!g.mount.alert);
    assert(a.islands.flags&flag);
    assert(!g.mount.hint && g.mount.fruit==(a.islands.flags>>30));
    hold((Controls){.up=-1,.right=-1},46);
    assert(g.mount.hint==2);
    ok();
    assert(g.mount.kind==RIDE_FLY);
}
static void oranges(void) {
    kit();
    fly(2);
    orange(SKY_ORCHARD,true);
    leave();
    round_trip();
    assert(a.quick);
    fly(2);
    orange(SKY_ORCHARD,false);
    orange(SKY_GROVE,true);
    land(JUNGLE);
    round_trip();
    assert(g.area==JUNGLE && a.quick);
    fly(2);
    orange(SKY_GROVE,false);
    orange(SKY_ORCHARD,false);
    leave();
}

static void outcrops(void) {
    unsigned seen=0;
    for(int area=0;area<AREAS;area++) {
        if(area==ALTERING_CAVE)continue;
        for(int j=-8;j<=8;j++)for(int i=-8;i<=8;i++) {
            ReefPatch p=reef_patch(area,i,j);
            if(!reef_rock(p) || p.x*p.x+p.z*p.z>=REEF_RADIUS*REEF_RADIUS)continue;
            float top=reef_bottom(p.x,p.z)+.79f*p.size;
            assert(reef_clearance(area,p.x,p.z)>top);
            seen++;
        }
    }
    assert(seen>800);
}

static void reef(void) {
    kit();
    north(26.5f);
    float x=g.x,z=g.z;
    Mount *m=&g.mount;
    assert(m->kind==RIDE_SURF && m->hint==PACK_DIVE);
    ok();
    confirm(PACK_DIVE,1,RIDE_DIVE);
    assert(m->openings>=2 && m->opening[0].x==0 && m->opening[0].z==0);
    Opening next=m->opening[1];
    assert(field_open_water(&g,x+next.x,z+next.z));
    hold((Controls){.descend=true},95);
    assert(m->y>reef_bottom(m->x,m->z)+2 && m->y<-10);
    steer(next);
    hold((Controls){.up=1},42);
    rest(36);
    assert(!m->hint);
    hold((Controls){.rise=true},90);
    assert(m->kind==RIDE_DIVE && m->alert>0 && m->y<=-3);
    // Stop short so coasting carries us inside the second shaft of light.
    for(int i=0;i<120 && reef_dist2(m->x,m->z,next)>2.4f*2.4f;i++) {
        assert(m->kind==RIDE_DIVE);
        TAP(.up=1);
    }
    rest(40);
    assert(m->hint && m->kind==RIDE_DIVE && reef_dist2(m->x,m->z,next)<1);
    for(int i=0;i<50 && on_excursion(&g);i++)TAP(.rise=true);
    assert(m->kind==RIDE_SURF && g.sailing && m->slot==1);
    assert(g.x==x+next.x && g.z==z+next.z && field_open_water(&g,g.x,g.z));
    rest(3);
    select_move(1,"Dive");
    confirm(PACK_DIVE,1,RIDE_DIVE);
    hold((Controls){.up=1,.right=-1,.fast=true},15);
    leave();
    assert(g.sailing && m->kind==RIDE_SURF && g.x==x+next.x && g.z==z+next.z);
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
    assert(g.mount.rig==MOUNT_TANDEM && g.mount.hint==PACK_DIVE);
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
    story_shore();
    sandbars();
    party_order();
    waypoints();
    oranges();
    outcrops();
    reef();
    rental();
    puts("Verified Surf, skateboard, 12 Fly landings, two saved oranges and Dive exits");
    adventure_free(&a);
    return 0;
}
