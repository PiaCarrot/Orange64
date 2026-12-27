// Exercise the real field, FlashRAM, story and battle code. There are no
// alternate collision rules or direct calls to the gym script in this test.
#define main journey_checks
#include "journey.c"
#undef main
#include "fixture_cart.h"

static const SaveDevice flash={read_at,write_at};
static const float north=3.14159265f;

static void gym_setup(bool strong) {
    reset(strong);
    a.islands.flags|=IS_CISSY;
    coast(NAVEL_GYM);
    REQUIRE(g.district==DIST_NAVEL_GYM && navel_gym_colors(&g)==5);
    REQUIRE(challenger_id(NAVEL_GYM,1)==CH_DANNY);
    for(int i=2;i<=6;i++) {
        int code=challenger_id(NAVEL_GYM,i);
        REQUIRE(code && code<=CH_ORDINARY && !challenger_defeated(&a.islands,code));
    }
}

static void stand(int x,int z,float angle) {
    g.x=shore_x(NAVEL_GYM,x);g.z=shore_z(NAVEL_GYM,z);
    g.dir=g.facing=angle;g.yaw=0;g.nearby=-1;
    REQUIRE(!solid(tile(g.x,g.z)));
    idle();
    REQUIRE(g.area==NAVEL_GYM && !s->line && !a.notice);
}

static void strips(unsigned colors) {
    REQUIRE(navel_gym_colors(&g)==colors);
    for(int i=0;i<GYM_ROUTES;i++) {
        const uint8_t *r=navel_routes[i];
        int x=shore_x(NAVEL_GYM,r[0])-1,z=shore_z(NAVEL_GYM,r[1])-1;
        char expected=colors&(1u<<r[3])?'C':'#';
        for(int j=0;j<SPAN*r[2];j++)
            for(int k=0;k<SPAN;k++)REQUIRE(tile(x+k,z+j)==expected);
    }
    for(int i=0;i<GYM_PAIRS;i++) {
        const uint8_t *p=navel_pairs[i];
        for(int j=0;j<3;j++) {
            char t=tile(shore_x(NAVEL_GYM,p[0]+j),shore_z(NAVEL_GYM,p[1]));
            REQUIRE(solid(t)==(j!=1));
        }
    }
    for(int x=27;x<=29;x++)for(int z=0;z<2;z++)
        REQUIRE(solid(tile(shore_x(NAVEL_GYM,x),shore_z(NAVEL_GYM,z))));
}

static void buttons(void) {
    static const unsigned masks[]={3,5,6,9,10,12};
    gym_setup(true);
    outside(NAVEL_GYM,LOCAL,7);dismiss();
    REQUIRE(seen[ISLE_NavelGymGuide_Advice]);
    for(unsigned m=0;m<6;m++)for(int i=0;i<GYM_PAIRS;i++)for(int side=0;side<2;side++) {
        const uint8_t *p=navel_pairs[i];
        unsigned mask=(1u<<p[2])|(1u<<p[3]),old=masks[m],active=mask&old;
        g.gym_colors=old;
        navel_gym_restore(&g);
        stand(p[0]+2*side,p[1]+1,north);
        REQUIRE(navel_gym_target(&g)==i+1);
        ok();
        if(active==0 || active==mask) {
            REQUIRE(s->talk_line==ISLE_NavelGymSwitch_LockedText);
            dismiss();
            strips(old);
        } else {
            REQUIRE(!s->line && g.sfx==SFX_SWITCH_POCKETS && g.gym_pair==mask);
            strips(old^mask);
            stand(p[0]+1,p[1],side?north/2:-north/2);
            REQUIRE(navel_gym_target(&g)==i+1);
            ok();
            strips(old);
        }
    }
    for(int x=27;x<=29;x++) {
        stand(x,2,north);
        REQUIRE(navel_gym_target(&g)==-1);
        ok();REQUIRE(s->talk_line==ISLE_NavelGymCableCar_LockedText);dismiss();
    }
    coast(NAVEL);coast(NAVEL_GYM);
    strips(5);
    // The central yellow route starts retracted. Walking into it must not
    // lift the player onto the wall, even with a level-100 lead.
    stand(26,36,north);
    for(int i=0;i<32;i++)frame((Controls){.up=1});
    REQUIRE(!navel_gym_clinging(&g) && g.z>shore_z(NAVEL_GYM,35));
}

static void resume_on_wall(void) {
    REQUIRE(navel_gym_clinging(&g) && navel_gym_colors(&g)==6);
    idle();
    float x=g.x,z=g.z;
    SaveInfo info=save_probe(&flash);
    REQUIRE(save_allowed(&a,&g));
    REQUIRE(save_store(&flash,&info,&a,&g,-1)==SAVE_VALID);
    reset(true);
    info=save_probe(&flash);
    REQUIRE(save_resume(&flash,&info,&a,&g,-1)==SAVE_VALID);
    REQUIRE(g.area==NAVEL_GYM && navel_gym_clinging(&g) && g.x==x && g.z==z);
    strips(6);
    g.crossing=false;
    for(int i=0;i<10;i++)frame((Controls){.right=1});
    REQUIRE(fabsf(g.x-x)<.21f && g.z==z && cosf(g.dir)<-.99f);
    for(int i=0;i<5;i++)frame((Controls){.up=-1});
    REQUIRE(g.z>z && navel_gym_clinging(&g) && cosf(g.dir)<-.99f);
}

static void run_wall(void) {
    // One shortest walk on the original quadrants. Distances count
    // movement squares. Each A faces north and presses one plunger.
    const char *route=
        "U2L4U6L1AL3U20L4D7L6D6R1AD1L1D7R6D6R1AL1U22L6U13R1A"
        "D1R5D6R1AD1R3D8R4D5R3AD1L3D6L1AD1R1D5R6U5R6D6R6U7R2U7R1A"
        "L1U6L4D6L1AL3U14R1AD1R3D6R3U1R1U5R4D27L8U1L4U13R1A"
        "R3U7R3U1R1U5R4D27L8U1L4U6L5U1L1U13R1AL1U8L2U5";
    static const uint8_t colors[]={6,10,9,5,3,10,9,5,3,10,12,9};
    int presses=0,x=24,z=38;
    bool resumed=false;
    stand(x,z,north);
    while(*route) {
        char key=*route++;
        if(key=='A') {
            frame((Controls){.up=.5f});
            REQUIRE(navel_gym_target(&g)>0);
            ok();
            REQUIRE(!s->line && presses<12);
            strips(colors[presses++]);
            continue;
        }
        int n=0;
        while(*route>='0' && *route<='9')n=n*10+*route++-'0';
        int dx=(key=='R')-(key=='L'),dz=(key=='D')-(key=='U');
        x+=n*dx;z+=n*dz;
        int budget=45*n+90;
        while((shore_x(NAVEL_GYM,x)-g.x)*dx+(shore_z(NAVEL_GYM,z)-g.z)*dz>.12f) {
            REQUIRE(--budget>0 && g.area==NAVEL_GYM);
            frame((Controls){.up=-dz,.right=dx});
            if(s->line) {
                int code=s->offer;
                REQUIRE(code>0 && code<=CH_ORDINARY && challenger_area(code)==NAVEL_GYM);
                duel(code,true);
                REQUIRE(challenger_defeated(&a.islands,code));
            }
            if(!resumed && presses==1 && g.z<shore_z(NAVEL_GYM,27)) {
                resume_on_wall();
                resumed=true;
            }
        }
    }
    REQUIRE(resumed && presses==12 && x==24 && z==3 && duels>0);
    REQUIRE(!challenger_defeated(&a.islands,challenger_id(NAVEL_GYM,6)));
    // The pickup radius is shorter than a full square.
    for(int i=0;i<3;i++)frame((Controls){.up=1});
    REQUIRE(g.nearby==shore_find(NAVEL_GYM,LOCAL,1));
}

// The room and field use different animation clocks. In either one the
// receipt stays on screen for the rise and a readable full handoff, even
// when the player is still pressing A through the end of the battle.
static void show_badge(bool ruby,bool mash) {
    float x=g.x,z=g.z,dir=g.dir;
    int tm=ruby?BAG_TM_AVALANCHE:BAG_TM_SCALD,copies=bag_quantity(&a.bag,tm);
    int line=ruby?ISLE_NavelGymDanny_Badge:ISLE_PlayerReceivedCoralEyeBadgeText;
    if(ruby)REQUIRE(g.area==NAVEL_GYM && g.costume==ACT_ORANGE && g.gym_badge>0);
    else REQUIRE(s->room==ROOM_MIKAN_GYM && !g.gym_badge);
    char receipt[sizeof s->page];
    memcpy(receipt,s->page,sizeof receipt);
    REQUIRE(s->page[0][0] && g.cue==MUSIC_GYM_VICTORY);
    int hold=mash?50:65;
    for(int tick=0;tick<hold;tick++) {
        float expected=fminf(1,tick*(1.19f/30));
        REQUIRE(fabsf((ruby?navel_gym_presentation(&g):s->badge)-expected)<.003f);
        REQUIRE(s->talk_line==line && s->line==LINE_COUNT && !s->wait);
        REQUIRE(!memcmp(receipt,s->page,sizeof receipt));
        REQUIRE(g.x==x && g.z==z && g.dir==dir);
        frame((Controls){.action=mash && tick%3==0,.cancel=mash && tick%3==1,.fast=mash});
    }
    REQUIRE(s->talk_line==line && (ruby?navel_gym_presentation(&g):s->badge)==1);
    frame((Controls){.fast=mash,.action=!mash});
    if(ruby)REQUIRE(g.gym_badge<0 && !g.cue && s->talk_line==ISLE_NavelGymDanny_Avalanche);
    else REQUIRE(g.cue==MUSIC_GYM && s->talk_line==ISLE_CissyExplainTMText);
    float reach=ruby?navel_gym_presentation(&g):s->badge;
    REQUIRE(reach>.92f);
    for(int tick=0;tick<20;tick++) {
        idle();
        float next=ruby?navel_gym_presentation(&g):s->badge;
        REQUIRE(fabsf(next-fmaxf(0,reach-2.06f/30))<.003f);
        REQUIRE(g.x==x && g.z==z && g.dir==dir);
        reach=next;
    }
    REQUIRE(reach==0 && bag_quantity(&a.bag,tm)==copies);
}

static void coral_eye(void) {
    reset(true);
    door(MIKAN,7);
    face(9,2,north);
    ok();dismiss();
    REQUIRE(a.mode==PLAY_BATTLE && a.challenger==CH_CISSY);
    int budget=18000;
    while(a.mode==PLAY_BATTLE) {REQUIRE(--budget>0);ok();}
    show_badge(false,true);
    dismiss();
    REQUIRE((a.islands.flags&IS_CISSY) && bag_quantity(&a.bag,BAG_TM_SCALD)==1);
}

static void fight_danny(bool win,bool full) {
    if(full)REQUIRE(bag_add(&a.bag,BAG_TM_AVALANCHE,BAG_STACK_MAX));
    unsigned badges=island_badges(&a.islands);
    ok();REQUIRE(s->talk_line==ISLE_NavelGymDanny_Challenge);dismiss();
    REQUIRE(a.mode==PLAY_BATTLE && a.challenger==CH_DANNY && a.duel.last_mon);
    REQUIRE(a.duel.battle.weather==BW_CLEAR && a.duel.battle.environment==BENV_PLAIN);
    int budget=18000;
    while(a.mode==PLAY_BATTLE) {
        REQUIRE(--budget>0);
        ok();
    }
    if(!win) {
        REQUIRE(a.duel.battle.result==BATTLE_LOST && g.area!=NAVEL_GYM);
        REQUIRE(!(a.islands.east&(EAST_DANNY|EAST_TM_AVALANCHE)));
        return;
    }
    REQUIRE(a.duel.battle.result==BATTLE_WON && seen[ISLE_NavelGymDanny_Beaten]);
    REQUIRE((a.islands.east&EAST_DANNY) && island_badges(&a.islands)==badges+1);
    show_badge(true,full);
    dismiss();
    REQUIRE(seen[ISLE_NavelGymDanny_Avalanche] && seen[ISLE_NavelGymDanny_Ride]);
    for(int j=0;j<20;j++)idle();
    REQUIRE(navel_gym_presentation(&g)==0 && !g.cue);
    for(int i=2;i<=6;i++)
        REQUIRE(challenger_defeated(&a.islands,challenger_id(NAVEL_GYM,i)));
    if(full) {
        REQUIRE(!(a.islands.east&EAST_TM_AVALANCHE));
        REQUIRE(bag_remove(&a.bag,BAG_TM_AVALANCHE,BAG_STACK_MAX));
        outside(NAVEL_GYM,LOCAL,1);
        REQUIRE(s->talk_line==ISLE_NavelGymDanny_Avalanche);
        dismiss();
    }
    REQUIRE(a.islands.east&EAST_TM_AVALANCHE);
    outside(NAVEL_GYM,LOCAL,1);
    REQUIRE(s->talk_line==ISLE_NavelGymDanny_AfterText);dismiss();
    REQUIRE(bag_quantity(&a.bag,BAG_TM_AVALANCHE)==1);
    unsigned colors=navel_gym_colors(&g);
    stand(28,2,north);ok();
    REQUIRE(g.sfx==SFX_HIT_END_OF_EXP_BAR && !s->line);
    REQUIRE(g.x==shore_x(NAVEL_GYM,24) && g.z==shore_z(NAVEL_GYM,38));
    strips(colors);
    outside(NAVEL_GYM,LOCAL,7);dismiss();
    REQUIRE(seen[ISLE_NavelGymGuide_Congrats]);
}

static void eastern_furniture(void) {
    // Each pair of thresholds shares the centre line of its visible mat.
    static const int lobbies[][3]={
        {ROOM_SHELL_HOUSE,2,7},{ROOM_NAVEL_HOUSE,2,7},
        {ROOM_FUKUHARA_CENTER,2,7},{ROOM_NAVEL_CENTER,2,7},{ROOM_NAVEL_MART,3,7},
        {ROOM_NAVEL_LOWER,6,11},{ROOM_NAVEL_UPPER,6,11},
        {ROOM_ROUTE_56_GATE,5,11},{ROOM_ROUTE_59_GATE,5,11},
    };
    for(unsigned i=0;i<sizeof lobbies/sizeof *lobbies;i++)for(int j=0;j<2;j++) {
        int room=lobbies[i][0],x=lobbies[i][1]+j,z=lobbies[i][2];
        REQUIRE(indoor_warp(room,x,z) && indoor_collision(room,x,z)==IN_WARP_CARPET_DOWN);
        if(north_gate(room))REQUIRE(indoor_warp(room,x,2) && indoor_collision(room,x,2)==IN_DOOR);
    }
    for(int r=ROOM_ROUTE_57_GATE;r<=ROOM_ROUTE_58_GATE;r++)if(east_gate(r))
        for(int z=6;z<=7;z++)for(int x=0;x<=11;x+=11)
            REQUIRE(indoor_warp(r,x,z) && indoor_collision(r,x,z)==
                    (x?IN_WARP_CARPET_RIGHT:IN_WARP_CARPET_LEFT));
    // Approach every new bench and side stool from a free tile, then
    // stand up and check that the stick returns control to the aisle.
    for(int r=ROOM_ROUTE_56_GATE;r<=ROOM_ROUTE_59_GATE;r++) {
        if(!cable_station(r) && !east_gate(r))continue;
        reset(true);
        a.mode=PLAY_ROOM;
        s->room=r;
        if(r==ROOM_NAVEL_UPPER) {
            if(!bag_quantity(&a.bag,BAG_SHELL_BOX))REQUIRE(bag_add(&a.bag,BAG_SHELL_BOX,1));
            while(bag_shells(&a.bag)<19)REQUIRE(bag_collect(&a.bag,"Mysterious Shell"));
            island_restore(&a,&g);
            REQUIRE(!s->helper.role);
            REQUIRE(bag_collect(&a.bag,"Mysterious Shell") && bag_shells(&a.bag)==20);
        }
        island_restore(&a,&g);
        int used=0;
        for(int z=0;z<indoor_height(r);z++)for(int x=0;x<indoor_width(r);x++) {
            int dir=indoor_chair(r,x,z);
            if(!dir)continue;
            REQUIRE(indoor_walkable(r,x,z) && !indoor_warp(r,x,z));
            int dx=dir==2?0:-dir,dz=dir==2?(cable_station(r)?-1:1):0;
            face(x-dx,z-dz,atan2f(dx,dz));
            for(int j=0;j<42;j++)frame((Controls){.right=dx,.up=-dz});
            used++;
            if(r==ROOM_NAVEL_UPPER && x==4 && z==10) {
                REQUIRE(s->chair.state==SEAT_FREE && !s->hero.sit);
                REQUIRE(s->helper.role && s->helper.sit && s->source[1]==5);
                face(5,10,-1.5708f);
                ok();
                REQUIRE(s->talk_line==ISLE_NavelUpperStationRangi_Dialogue);
                dismiss();
                for(int j=0;j<45;j++)idle();
                REQUIRE((a.islands.east&EAST_RANGI) && !s->helper.role);
                face(4,11,3.14159f);
                for(int j=0;j<42;j++)frame((Controls){.up=1});
                REQUIRE(s->chair.state==SEAT_REST && s->hero.sit==1);
                cancel();
                for(int j=0;j<30;j++)idle();
                continue;
            }
            REQUIRE(s->chair.state==SEAT_REST && s->hero.sit==1);
            REQUIRE(s->hero.x==x && s->hero.z==z);
            REQUIRE((dir==2?cosf(s->hero.dir):dir*sinf(s->hero.dir))>.99f);
            cancel();
            for(int j=0;j<30;j++)idle();
            REQUIRE(s->chair.state==SEAT_FREE && !s->hero.sit);
        }
        REQUIRE(used==(cable_station(r)?8:north_gate(r)?4:6));
    }
}

int main(void) {
    memset(cartridge,0xff,sizeof(cartridge));
    buttons();
    gym_setup(true);
    run_wall();
    fight_danny(true,false);
    gym_setup(true);
    a.islands.flags|=IS_CHALLENGE_MODE;
    near_spot(shore_find(NAVEL_GYM,LOCAL,1));
    fight_danny(true,true);
    gym_setup(false);
    near_spot(shore_find(NAVEL_GYM,LOCAL,1));
    fight_danny(false,false);
    coral_eye();
    eastern_furniture();
    adventure_free(&a);
    printf("Navel Gym: 120 button states, 40 lanes, 12-swap walk, FlashRAM, Danny, both badge ceremonies, TM, cable, 11 interiors and 36 seats OK\n");
    return 0;
}
