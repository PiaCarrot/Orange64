// Exercise the island story from the same inputs as the cartridge.
#define main journey_checks
#include "journey.c"
#undef main

static void crystal_fight(bool flee) {
    outside(CRYSTAL_B1F,CREATURE,3);
    dismiss();
    Duel *d=&a.duel;
    REQUIRE(a.crystal_event && a.mode==PLAY_BATTLE && !a.challenger);
    REQUIRE(d->battle.mon[1].species==BD_ONIX_CRYSTAL && d->battle.mon[1].level==20);
    REQUIRE(strstr(d->line[0],"Crystal Onix"));
    for(int i=0;a.mode==PLAY_BATTLE;i++) {
        REQUIRE(i<7500);
        if(flee && d->battle.phase==BATTLE_CHOICE && d->command!=CMD_RUN)cancel();
        else ok();
    }
    REQUIRE(!a.crystal_event && d->battle.result==(flee?BATTLE_FLED:BATTLE_WON));
    REQUIRE(a.mode==PLAY_FIELD && g.area==CRYSTAL_B1F);
    if(flee) {
        REQUIRE(!(a.islands.east&(EAST_ONIX|EAST_B1F_END)) && !s->line);
        REQUIRE(!shore_hidden(&g,shore_find(g.area,CREATURE,3)));
    } else {
        REQUIRE(s->talk_line==ISLE_CrystalCaveB1FCrystalOnixText2);
        dismiss();
        REQUIRE(seen[ISLE_CrystalCaveB1FCrystalOnixText3a]);
        REQUIRE((a.islands.east&(EAST_PASSION|EAST_B1F_END))==(EAST_PASSION|EAST_B1F_END));
        REQUIRE(shore_hidden(&g,shore_find(g.area,CREATURE,3)));
    }
}
static void crystal(void) {
    reset(true);
    coast(CRYSTAL_GATE);
    REQUIRE(solid(tile(117,89)));
    door(SUNBURST,2);
    for(int i=0;!s->line && i<90;i++)idle();
    dismiss();
    REQUIRE(seen[ISLE_MateosHouseBrockText8] && (a.islands.east&EAST_MATEO));
    coast(SUNBURST);
    g.x=84.39f;g.z=189.92f;idle();
    REQUIRE(g.nearby==shore_find(SUNBURST,MONUMENT,1));
    ok();REQUIRE(s->talk_line==ISLE_OnixRockText && !g.cry);dismiss();
    g.x=108.09f;g.z=193;g.yaw=0;
    frame((Controls){.right=-1});
    dismiss();
    REQUIRE(a.islands.east&EAST_TREES);
    coast(CRYSTAL_1F);
    outside(CRYSTAL_1F,LOCAL,2);dismiss();
    REQUIRE(a.islands.east&EAST_1F);
    coast(CRYSTAL_B1F);
    REQUIRE(shore_hidden(&g,shore_find(g.area,CREATURE,3)));
    g.x=181.25f;g.z=57.05f;g.yaw=0;
    frame((Controls){.up=1});
    dismiss();
    REQUIRE((a.islands.east&EAST_B1F) && seen[ISLE_CrystalCaveB1FCrystalOnixEventText4]);
    outside(g.area,CREATURE,3);
    dismiss();REQUIRE(!a.crystal_event && a.mode==PLAY_FIELD);
    outside(g.area,LOCAL,1);
    duel(CH_BROCK,true);
    REQUIRE((a.islands.east&EAST_BROCK) && !(a.islands.east&EAST_ONIX));
    crystal_fight(true);
    crystal_fight(false);
    coast(CRYSTAL_GATE);
    REQUIRE(!solid(tile(117,89)));
    outside(CRYSTAL_GATE,LOCAL,2);dismiss();
    REQUIRE((a.islands.east&EAST_STONE) && bag_quantity(&a.bag,BAG_HARD_STONE)==1);
    outside(CRYSTAL_GATE,LOCAL,2);dismiss();
    REQUIRE(bag_quantity(&a.bag,BAG_HARD_STONE)==1);
    door(SUNBURST,2);
    for(int i=0;i<120;i++)idle();
    REQUIRE(!s->line && a.mode==PLAY_ROOM);
}
static void reserve(void) {
    reset(true);
    coast(ROUTE55);
    g.x=49.44f;g.z=81.92f;g.yaw=0;
    frame((Controls){.up=-1});
    REQUIRE(g.direction==CUT_PRIMA);
    duel(CH_PRIMA,true);
    REQUIRE((a.islands.east&EAST_PRIMA) && bag_quantity(&a.bag,BAG_EXP_SHARE)==1);
    coast(PINKAN);
    walk_on(13,10);dismiss();
    REQUIRE((a.islands.east&EAST_JENNY) && seen[ISLE_PinkanJennyWelcomeText]);
    outside(PINKAN,SIGN,1);
    REQUIRE(s->talk_line==ISLE_PinkanIslandStrangeDeviceText);
    dismiss();
    a.islands.flags|=IS_FEEDERS;
    REQUIRE(bag_add(&a.bag,BAG_GRASSY_BLOCK,2));
    a.islands.cave_block=BAG_ZAPPY_BLOCK;
    outside(PINKAN,SIGN,1);
    dismiss();
    REQUIRE(a.islands.pinkan_block==BAG_GRASSY_BLOCK && !a.islands.cave_block);
    REQUIRE(seen[ISLE_PinkanFeederPlacedBlockText] && g.feeder==1);
    coast(ALTERING_CAVE);
    REQUIRE(!g.feeder);
    outside(ALTERING_CAVE,SIGN,1);
    dismiss();
    REQUIRE(a.islands.cave_block==BAG_GRASSY_BLOCK && !a.islands.pinkan_block);
    REQUIRE(!bag_quantity(&a.bag,BAG_GRASSY_BLOCK) && g.feeder==1);
    coast(PINKAN); REQUIRE(!g.feeder);
    coast(ALTERING_CAVE); REQUIRE(g.feeder==1);
}
static void race_invitation(void) {
    reset(true);
    a.islands.flags=IS_CISSY|IS_TM_SCALD;
    a.islands.wave_best=5500;
    door(MIKAN,7);
    face(9,2,3.14159f);
    ok();dismiss();
    REQUIRE(seen[ISLE_WaveRaceInvite_Invite] && seen[ISLE_WaveRaceInvite_Rules]);
    REQUIRE(a.trials.active && a.trials.racing && a.trials.race.best==5500);
    REQUIRE(a.trials.return_cue==MUSIC_GYM);
}
// Move from the entrance, around the unscalable shelf, to the far side
// of the vault. A held input must stop at the shelf after two pushes.
static void approach(float tx,float tz) {
    for(int i=0;i<120;i++) {
        float x=tx-g.x,z=tz-g.z,d=hypotf(x,z);
        if(d<.125f)return;
        frame((Controls){.right=x/d*.72f,.up=-z/d*.72f});
        REQUIRE(a.mode==PLAY_FIELD && g.area==CRYSTAL_TREASURE && !s->line);
    }
    fprintf(stderr,"Approach failed at %.2f %.2f towards %.2f %.2f\n",g.x,g.z,tx,tz);
    REQUIRE(0);
}
static void vault(void) {
    reset(true);
    coast(CRYSTAL_TREASURE);
    g.x=175;g.z=183;g.yaw=0;
    a.repel=255;
    approach(175,181);approach(179.5f,180.53f);
    REQUIRE(g.nearby!=shore_find(g.area,ITEM,8));
    approach(173.5f,180.53f);
    REQUIRE(g.nearby!=shore_find(g.area,ITEM,7));
    approach(169,181);approach(169,165);
    approach(173,165);approach(173,173);
    approach(175,173.55f);
    int blocked=shore_find(g.area,BOULDER,6);
    REQUIRE(g.nearby==blocked);
    ok();dismiss();
    REQUIRE(!g.strength.ready && seen[ISLE_BouldersMayMoveText]);
    REQUIRE(bag_add(&a.bag,BAG_HM_STRENGTH,1));
    ok();dismiss();
    REQUIRE(g.strength.ready && seen[ISLE_UseStrengthText]);
    for(int i=0;i<15;i++)frame((Controls){.up=-1});
    REQUIRE(spots[blocked].z==175 && !g.strength.moving);
    approach(175,173);approach(177,173);
    int middle=shore_find(g.area,BOULDER,3);
    int sound=0;
    for(int i=0;i<75;i++) {
        float last=field_rock_z(&g,middle);
        frame((Controls){.up=-1});
        sound+=g.sfx==SFX_STRENGTH;
        float z=field_rock_z(&g,middle);
        REQUIRE(z>=last && z-last<.25f && z>g.z+1);
    }
    REQUIRE(sound==2 && spots[middle].z==179 && g.z<178 && !g.strength.moving);
    // The other side of the wall cannot be used to push the stone back.
    const int aisle[][2]={{177,173},{173,173},{173,165},{169,165},{169,181},{177,181}};
    int steps=sizeof(aisle)/sizeof(*aisle);
    for(int i=0;i<steps;i++)approach(aisle[i][0],aisle[i][1]);
    for(int i=0;i<24;i++) {
        frame((Controls){.up=1});
        REQUIRE(g.nearby!=middle && g.sfx!=SFX_STRENGTH && g.z>=180.2f);
    }
    REQUIRE(spots[middle].z==179 && !g.strength.moving);
    for(int i=steps-1;i>=0;i--)approach(aisle[i][0],aisle[i][1]);
    approach(177,177);
    approach(175,177);
    REQUIRE(spots[shore_find(g.area,BOULDER,2)].x==173);
    approach(175,179.44f);
    REQUIRE(g.nearby==shore_find(g.area,ITEM,7));
    ok();
    for(int i=0;i<90;i++)ok();
    REQUIRE(bag_quantity(&a.bag,BAG_HUGE_CRYSTAL)==1);
    coast(CRYSTAL_B2F);
    REQUIRE(!g.strength.ready && spots[middle].z==175);
}
static void waterfall(int area,int x,int lip) {
    reset(true);coast(area);
    g.x=x+.92f;g.z=lip+8.82f;g.yaw=0;g.dir=g.facing=3.14159f;
    g.sailing=true;
    REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1));
    for(int i=0;i<15;i++)idle();
    REQUIRE(g.mount.kind==RIDE_SURF && facing_waterfall(&g)==x);
    ok();dismiss();REQUIRE(!g.climb && seen[ISLE_HugeWaterfallText]);
    REQUIRE(bag_add(&a.bag,BAG_HM_WATERFALL,1));
    ok();cancel();dismiss();REQUIRE(!g.climb);
    ok();dismiss();
    REQUIRE(g.climb && seen[ISLE_UseWaterfallText]);
    // The board and saddle rotate in opposite directions upstream
    // and downstream, then level off smoothly before controls resume.
    float last=g.z,prev=board_tilt(&g).sp,peak=0;
    int face=0;
    for(int i=0;g.climb;i++) {
        REQUIRE(i<60 && g.sailing);
        frame((Controls){.up=1,.start=true});
        REQUIRE(g.z<=last && !g.map);
        if(area==MILLSWEET) {
            REQUIRE(camp_level(g.z)-camp_level(last)<.69f);
            if(g.z>CAMP_CREST && g.z<CAMP_FOOT)face++;
        }
        float now=board_tilt(&g).sp;
        REQUIRE(fabsf(now-prev)<.09f);
        prev=now;peak=fminf(peak,now);
        last=g.z;
    }
    REQUIRE(peak<-.4f && fabsf(prev)<.04f);
    if(area==MILLSWEET)REQUIRE(face>=16 && peak<-.70f);
    REQUIRE(g.z==lip-2 && g.x==x && g.sailing && tile(g.x,g.z)=='~');
    for(int i=0;!g.climb;i++) {REQUIRE(i<35);frame((Controls){.up=-1});}
    peak=0;prev=board_tilt(&g).sp;
    last=g.z;face=0;
    for(int i=0;g.climb;i++) {
        REQUIRE(i<45);
        idle();
        if(area==MILLSWEET) {
            REQUIRE(g.z>=last && camp_level(last)-camp_level(g.z)<.87f);
            if(g.z>CAMP_CREST && g.z<CAMP_FOOT)face++;
            last=g.z;
        }
        float now=board_tilt(&g).sp;
        REQUIRE(fabsf(now-prev)<.09f);
        prev=now;peak=fmaxf(peak,now);
    }
    REQUIRE(peak>.4f && fabsf(prev)<.04f);
    if(area==MILLSWEET)REQUIRE(face>=11 && peak>.70f);
    REQUIRE(g.z==lip+10 && g.x==x && g.sailing && tile(g.x,g.z)=='~');
}
static void cut_tree(int area) {
    reset(true);
    coast(area);
    int i=0;
    while(i<spot_count && spots[i].type!=TREE)i++;
    REQUIRE(i<spot_count);
    a.quick=false;
    a.islands.wins=(UINT64_C(1)<<CH_OLD_ORDINARY)-1;
    near_spot(i);
    REQUIRE(!bag_quantity(&a.bag,BAG_HM_CUT) && solid(tile(spots[i].x,spots[i].z)));
    ok();REQUIRE(s->talk_line==ISLE_CanCutText && s->ask==ASK_NONE);
    dismiss();REQUIRE(!collected(&g,i));
    REQUIRE(bag_add(&a.bag,BAG_HM_CUT,1));
    PartyMon m;
    REQUIRE(party_generate(&m,BD_CHARMANDER,20,91));
    party_set_nickname(&m,"Sparks");
    party_init(&a.party);REQUIRE(party_add(&a.party,&m));
    REQUIRE(bag_field_user(&a.bag,&a.party,BD_CUT)==0);
    ok();REQUIRE(s->talk_line==ISLE_AskCutText);
    for(int k=0;k<12 && s->text[s->offset];k++)ok();
    REQUIRE(s->ask==ASK_YES);
    cancel();dismiss();
    REQUIRE(!collected(&g,i) && solid(tile(spots[i].x,spots[i].z)));
    idle();ok();dismiss();
    REQUIRE(seen[ISLE_UseCutText] && !strcmp(s->name,"Sparks"));
    REQUIRE(collected(&g,i) && !solid(tile(spots[i].x,spots[i].z)));
    REQUIRE(g.sfx==SFX_CUT && g.effect==i && g.pickup_time>1);
    REQUIRE(g.dialog<0 && g.nearby<0 && !s->line);
}

int main(void) {
    cut_tree(ROUTE53);cut_tree(VALENCIA);
    waterfall(CRYSTAL_B1F,174,28);waterfall(CRYSTAL_B1F,190,28);
    waterfall(MILLSWEET,106,36);waterfall(MILLSWEET,110,36);
    vault();
    crystal();reserve();race_invitation();
    adventure_free(&a);
    printf("Pinkan journey: %u updates, %u duels, Crystal Onix retry, feeders and race invite.\n",frames,duels);
    return 0;
}
