#include "duel.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static Duel duel;
static Party party;
static Bag bag;
static Pack pack;
static Game field;
#include "doll.inc"
#include "battle_staging.inc"

// Drive the real command selector and party menu through a wild KO. The
// player can use either the highlighted Run command or the B shortcut.
static void faint_menu(void) {
    const float dt=1.f/30;
    const MenuInput ok={.ok=true},back={.back=true},down={.y=1},idle={0};
    enum { SWITCH, RUN, SHORTCUT, FAILED };
    for(int mode=SWITCH;mode<=FAILED;mode++) {
        party_init(&party);bag_init(&bag);
        PartyMon mon,wild;
        assert(party_generate(&mon,BD_SQUIRTLE,37,90));
        fixture_moves(&mon,BD_SPLASH,0);
        mon.bytes[PM_HP]=0;mon.bytes[PM_HP+1]=1;
        assert(party_add(&party,&mon));
        assert(party_generate(&mon,BD_BULBASAUR,21,75) && party_add(&party,&mon));
        assert(party_generate(&wild,BD_RATTATA,5,125));
        fixture_moves(&wild,BD_QUICK_ATTACK,0);
        pack_init(&pack,&party,&bag);
        assert(duel_start(&duel,&pack,&field,"Orange",&wild,48));
        Battle *b=&duel.battle;
        b->fixed_trap=mode==FAILED;
        for(int t=0;t<900 && b->phase==BATTLE_EVENT;t++)duel_update(&duel,idle,dt);
        assert(b->phase==BATTLE_CHOICE && !duel.choosing);
        duel_update(&duel,ok,dt);
        duel_update(&duel,ok,dt);
        for(int t=0;t<900 && b->phase==BATTLE_EVENT;t++)duel_update(&duel,idle,dt);
        assert(b->phase==BATTLE_SWITCH_REQUIRED && pack.screen==PACK_CLOSED);
        assert(!duel.visible[0] && duel.visible[1] && !duel.move);
        assert(!strcmp(duel.line[0],"Use next Pokémon?") && !duel.line[1][0]);
        unsigned serial=duel.serial,rng=b->rng;
        for(int t=0;t<90;t++)duel_update(&duel,idle,dt);
        assert(duel.serial==serial && b->rng==rng && b->turn==1);
        if(mode==RUN) {
            duel_update(&duel,down,dt);
            assert(duel.move==1 && b->rng==rng);
        }
        duel_update(&duel,mode>=SHORTCUT?back:ok,dt);
        if(mode==RUN || mode==SHORTCUT) {
            assert(b->event.kind==BE_FLED && !strcmp(duel.line[0],"Got away safely!"));
            for(int t=0;t<180 && !duel.finished;t++)duel_update(&duel,idle,dt);
            assert(duel.finished && b->result==BATTLE_FLED && pack.screen==PACK_CLOSED);
        } else {
            if(mode==FAILED) {
                assert(b->event.kind==BE_NO_ESCAPE && !strcmp(duel.line[0],"Can't escape!"));
                for(int t=0;t<180 && b->phase==BATTLE_EVENT;t++)duel_update(&duel,idle,dt);
                assert(!battle_can_choose(b,BATTLE_RUN,0));
            }
            assert(pack.screen==PACK_PARTY && b->phase==BATTLE_SWITCH_REQUIRED);
            duel_update(&duel,back,dt);
            assert(pack.screen==PACK_PARTY);
            duel_update(&duel,down,dt);
            duel_update(&duel,ok,dt);
            duel_update(&duel,ok,dt);
            assert(pack.screen==PACK_CLOSED && b->event.kind==BE_SEND && b->active==1);
            for(int t=0;t<240 && b->phase==BATTLE_EVENT;t++)duel_update(&duel,idle,dt);
            assert(b->phase==BATTLE_CHOICE && duel.visible[0] && b->turn==1);
        }
    }
}

static void shift_menu(void) {
    const float dt=1.f/30;
    const MenuInput ok={.ok=true},back={.back=true},down={.y=1},idle={0};
    const Trainer tr={.class_id=1,.id=1,.name="Cissy",.title="Leader",.count=2};
    enum { SWITCH, STAY, BACK, CANCEL, SET };
    for(int mode=SWITCH;mode<=SET;mode++) {
        Party foes;
        PartyMon mon;
        party_init(&foes);party_init(&party);bag_init(&bag);
        assert(party_generate(&mon,BD_CHARIZARD,60,93));
        fixture_moves(&mon,BD_AERIAL_ACE,0);
        assert(party_add(&party,&mon));
        assert(party_generate(&mon,BD_BULBASAUR,55,222) && party_add(&party,&mon));
        for(int i=0;i<2;i++) {
            assert(party_generate(&mon,i?BD_WARTORTLE:BD_HORSEA,7,324+i));
            fixture_moves(&mon,BD_SPLASH,0);
            assert(party_add(&foes,&mon));
        }
        pack_init(&pack,&party,&bag);
        assert(duel_trainer(&duel,&pack,&field,"Orange",&tr,&foes,91));
        Battle *b=&duel.battle;
        b->shift_style=mode!=SET;
        for(int t=0;t<900 && b->phase==BATTLE_EVENT;t++)
            duel_update(&duel,duel_prompt(&duel)?ok:idle,dt);
        assert(b->phase==BATTLE_CHOICE && !duel.choosing);
        duel_update(&duel,ok,dt);
        duel_update(&duel,ok,dt);
        for(int t=0;t<900 && b->phase==BATTLE_EVENT;t++)
            duel_update(&duel,duel_prompt(&duel)?ok:idle,dt);
        if(mode!=SET) {
            assert(b->phase==BATTLE_SHIFT_OFFER && !duel.move);
            assert(!strcmp(duel.line[0],"Wartortle is up next."));
            assert(!strcmp(duel.line[1],"Change Pokémon?"));
            unsigned serial=duel.serial,rng=b->rng;
            for(int t=0;t<60;t++)duel_update(&duel,idle,dt);
            assert(duel.serial==serial && !duel.visible[1] && duel.visible[0] && b->rng==rng);
            if(mode==STAY)duel_update(&duel,down,dt);
            duel_update(&duel,mode==BACK?back:ok,dt);
            if(mode==SWITCH || mode==CANCEL) {
                assert(pack.screen==PACK_PARTY && b->phase==BATTLE_SHIFT_OFFER);
                if(mode==CANCEL)duel_update(&duel,back,dt);
                else {
                    duel_update(&duel,down,dt);
                    duel_update(&duel,ok,dt);
                    duel_update(&duel,ok,dt);
                }
            }
            assert(pack.screen==PACK_CLOSED && b->phase==BATTLE_EVENT);
            assert(b->event.kind==BE_SEND && b->event.side==1 && duel.visible[1]);
            assert(!strcmp(duel.line[0],"Cissy sent out Wartortle!"));
            for(int t=0;t<600 && b->phase==BATTLE_EVENT;t++)duel_update(&duel,idle,dt);
        }
        assert(b->phase==BATTLE_CHOICE && b->active==(mode==SWITCH) && b->turn==1);
        assert(duel.visible[0] && duel.visible[1] && b->index[1]==1);
    }
}

// Count the messages that actually reach the player. The battle engine also
// emits individual XP events for bench recipients, which the duel consumes.
enum { XP_WILD, XP_PAIR, XP_SWAP, XP_OFF, XP_CAPPED, XP_LEAD_CAP, XP_FAINTED, XP_LEVEL, XP_SWAP_LEVEL };
static void xp_display(int mode) {
    bool pair=mode==XP_PAIR,swap=mode==XP_SWAP || mode==XP_SWAP_LEVEL,share=mode!=XP_OFF;
    int active=swap?2:0,learner=mode==XP_LEVEL || mode==XP_SWAP_LEVEL?0:pair?2:1;
    bool learns=share && mode!=XP_CAPPED && mode!=XP_FAINTED;
    int foes=pair?2:1;
    BattleMon before[6];
    party_init(&party);
    bag_init(&bag);
    for(int i=0;i<6;i++) {
        PartyMon mon;
        int species=i==learner?BD_CHARMANDER:i?BD_SQUIRTLE:BD_BULBASAUR;
        int level=i==4 || (i && mode==XP_CAPPED) || (!i && mode==XP_LEAD_CAP)?20:i==learner?6:12;
        assert(party_generate(&mon,species,level,701+i));
        fixture_moves(&mon,BD_SWIFT,BD_GROWL);
        BattleMon *m=&before[i];
        party_read(&mon,m);
        m->item=0;
        // A full moveset forces the level-seven Ember prompt.
        if(level==6) {
            m->exp=bd_xp(species,7)-1;
            m->move[2]=BD_SCRATCH;
            m->move[3]=BD_TACKLE;
            for(int j=2;j<4;j++)m->pp[j]=bd_move(m->move[j])->pp;
        }
        if(i==5 || (i && mode==XP_FAINTED))m->hp=0;
        party_write(&mon,m);
        // In doubles the second fighter and one reserve are traded.
        if(pair)party_owner(&mon,"Orange",i==1?0x1235:i==3?0x1334:0x1234,true,2,17);
        party_set_nickname(&mon,i==learner?"Spark":i?"Wave":"Vine");
        assert(party_add(&party,&mon));
    }
    PartyMon foe;
    assert(party_generate(&foe,BD_RATTATA,3,822));
    fixture_moves(&foe,BD_SPLASH,0);
    BattleMon wild;
    party_read(&foe,&wild);
    wild.hp=1;
    wild.item=0;
    party_write(&foe,&wild);
    pack_init(&pack,&party,&bag);
    if(pair)assert(duel_wild_pair(&duel,&pack,&field,"Orange",&foe,&foe,333));
    else assert(duel_start(&duel,&pack,&field,"Orange",&foe,333));
    Battle *b=&duel.battle;
    if(pair)b->trainer_id=0x1234;
    b->exp_share=share;
    b->level_cap=20;
    unsigned serial=0;
    // A Lv. 3 Rattata gives 10 EXP at Lv. 12 or 5 to a shared Lv. 12
    // recipient. A participating Lv. 6 learner gets 22 EXP.
    int counts[2]={0},summary=0,levels=0,prompts=0,resolved=0;
    for(int tick=0;tick<2400 && !duel.finished;tick++) {
        MenuInput key={0};
        bool fresh=serial!=duel.serial;
        serial=duel.serial;
        if(pack.screen==PACK_PARTY) {
            assert(swap);
            if(pack.mon==active)key.ok=true;
            else key.y=1;
        } else if(pack.screen==PACK_MEMBER)key.ok=true;
        else if(b->phase==BATTLE_CHOICE) {
            if(swap && !b->turn)key.y=1; // Fight -> Team
            key.ok=true;
        } else if(b->phase==BATTLE_LEARN_REQUIRED) {
            assert(learns && b->recipient==learner && b->learn_move==BD_EMBER);
            if(fresh) {
                assert(levels==1 && !summary && !prompts);
                assert(!strcmp(duel.line[0],"Spark wants to learn"));
                assert(!strcmp(duel.line[1],"Ember. Forget a move?"));
                prompts++;
            }
            if(swap && !duel.declining)key.back=true;
            else key.ok=true;
        } else if(fresh && b->phase==BATTLE_EVENT) {
            BattleEvent e=b->event;
            if(e.kind==BE_XP) {
                assert(!e.detail && (e.side==0 || (pair && e.side==2)));
                int i=e.side?1:active;
                assert(b->recipient==i && b->index[e.side]==i);
                assert(counts[e.side/2]==summary);
                counts[e.side/2]++;
                bool boosted=pair && i==1;
                assert(e.amount==(boosted?14:i==learner?22:10));
                assert(!strcmp(duel.line[0],i==learner?"Spark gained":i?"Wave gained":"Vine gained"));
                assert(!strcmp(duel.line[1],boosted?"a boosted 14 EXP.!":i==learner?"22 EXP.!":"10 EXP.!"));
                BattleMon meter;
                duel_health(&duel,e.side,&meter);
                assert(meter.exp+e.amount==b->mon[e.side].exp);
            } else if(e.kind==BE_LEVEL) {
                assert(learns && !summary && b->recipient==learner && e.amount==7);
                assert(!strcmp(duel.line[0],"Spark grew to") && !strcmp(duel.line[1],"level 7!"));
                // A switched-out participant still levels in party order.
                assert(counts[0]==(mode!=XP_LEAD_CAP && mode!=XP_SWAP_LEVEL) && counts[1]==pair);
                levels++;
            } else if(e.kind==BE_LEARNED || e.kind==BE_DECLINED) {
                assert(prompts==1 && !summary && b->recipient==learner && e.move==BD_EMBER);
                assert(e.kind==(swap?BE_DECLINED:BE_LEARNED));
                resolved++;
            } else if(e.kind==BE_PARTY_XP) {
                assert(!strcmp(duel.line[0],"The rest of the"));
                assert(!strcmp(duel.line[1],"party gained EXP.!"));
                assert(resolved==learns);
                summary++;
                assert(counts[0]==(mode==XP_LEAD_CAP?0:summary));
                assert(counts[1]==(pair?summary:0));
            }
        }
        if(duel_prompt(&duel)) {
            // EXP, shared EXP and learning pages wait indefinitely at
            // the final meter value without consuming another event.
            unsigned rng=b->rng;
            for(int j=0;j<45;j++)duel_update(&duel,(MenuInput){0},1.f/30);
            assert(duel_prompt(&duel) && serial==duel.serial && rng==b->rng);
            key.back=true;
        }
        duel_update(&duel,key,1.f/30);
    }
    assert(duel.finished && b->result==BATTLE_WON);
    assert(counts[0]==(mode==XP_LEAD_CAP?0:foes) && counts[1]==(pair?foes:0));
    assert(summary==(share && mode!=XP_FAINTED?foes:0));
    assert(levels==learns && prompts==learns && resolved==learns);
    for(int i=0;i<6;i++) {
        BattleMon m;
        party_read(&party.slot[i],&m);
        bool participant=!i || (pair && i==1) || (swap && i==active);
        bool paid=before[i].hp && (participant || share);
        assert(m.ev[3]==before[i].ev[3]+(paid?foes:0));
        if(!paid || before[i].level==20)assert(m.exp==before[i].exp);
        else if(i==learner)assert(m.level==7 && m.move[0]==(swap?BD_SWIFT:BD_EMBER));
        else {
            int gain=pair && i==1?14:pair && i==3?7:participant?10:5;
            assert(m.exp==before[i].exp+foes*gain);
        }
    }
}

static void struggle_menu(void) {
    // The first slot is self-targeted, so using its metadata for Struggle
    // would silently skip aiming in a double battle.
    for(int paired=0;paired<2;paired++)for(int reason=0;reason<3;reason++) {
        party_init(&party);
        bag_init(&bag);
        PartyMon user,foe;
        assert(party_generate(&user,BD_CHARMANDER,30,801));
        assert(party_generate(&foe,BD_RATTATA,50,123));
        fixture_moves(&foe,BD_SPLASH,0);
        fixture_moves(&user,BD_SUBSTITUTE,BD_TAIL_WHIP);
        BattleMon m;
        party_read(&user,&m);
        m.move[2]=BD_LEER;
        m.move[3]=BD_GROWL;
        m.item=reason==1?BAG_ASSAULT_VEST:0;
        for(int i=0;i<4;i++)m.pp[i]=reason?bd_move(m.move[i])->pp:0;
        party_write(&user,&m);
        assert(party_add(&party,&user));
        if(paired)assert(party_add(&party,&user));
        pack_init(&pack,&party,&bag);
        assert(duel_wild_pair(&duel,&pack,&field,"Orange",&foe,paired?&foe:NULL,333));
        Battle *b=&duel.battle;
        const MenuInput ok={.ok=true},back={.back=true},right={.x=1};
        const float dt=1.f/30;
        for(int t=0;t<900 && b->phase!=BATTLE_CHOICE;t++)duel_update(&duel,(MenuInput){0},dt);
        for(int lane=0;lane<=paired;lane++) {
            int s=lane*2;
            assert(b->phase==BATTLE_CHOICE && b->chooser==s);
            if(reason==2)b->effect[s].taunt=2;
            assert(battle_must_struggle(b));
            duel_update(&duel,ok,dt);
            assert(duel.choosing && !duel.aiming && !duel.move);
            duel_update(&duel,right,dt);
            assert(!duel.move);
            duel_update(&duel,(MenuInput){.y=-1},dt);
            assert(!duel.move);
            for(int t=0;t<60;t++)duel_update(&duel,(MenuInput){0},dt);
            assert(fabsf(duel.camera.pitch-duel.home.pitch)<.001f);
            duel_update(&duel,ok,dt);
            if(paired) {
                assert(duel.aiming && duel.target==(s^1));
                assert(duel.targets==(15^(1<<s)));
                duel_update(&duel,back,dt);
                assert(!duel.aiming && duel.choosing && !duel.move);
                duel_update(&duel,ok,dt);
                duel_update(&duel,right,dt);
                assert(duel.aiming && duel.target==(s^3));
                duel_update(&duel,ok,dt);
            }
            assert(b->choice[s].move==BD_STRUGGLE && b->choice[s].target==(paired?s^3:1));
        }
        int used=0;
        for(int t=0;t<1200 && b->phase==BATTLE_EVENT;t++) {
            if(b->event.kind==BE_USED && !(b->event.side&1)) {
                assert(b->event.move==BD_STRUGGLE);
                used|=1<<b->event.side;
            }
            duel_update(&duel,(MenuInput){0},dt);
        }
        assert(used==(paired?5:1) && b->phase==BATTLE_CHOICE);
        for(int s=0;s<=2*paired;s+=2)assert(!memcmp(m.pp,b->mon[s].pp,sizeof(m.pp)));
    }
}

static void substitute(void) {
    substitute_battle();
    Battle *b=&duel.battle;
    unsigned seen=0,turns=0,hit_sounds=0;
    int start=b->mon[0].hp;
    assert(start/4>20 && start/4<=40);
    for(int i=0;i<1800;i++) {
        MenuInput k={0};
        if(b->phase==BATTLE_CHOICE) {
            if(!duel.choosing) {
                if(turns==3)break;
                assert(duel_substitute(&duel,0)==(turns==1));
            } else {
                k.y=turns!=0;
                turns++;
            }
            k.ok=true;
        }
        duel_update(&duel,k,1.f/30.f);
        if(duel.sfx==SFX_DAMAGE)hit_sounds++;
        if(b->phase!=BATTLE_EVENT)continue;
        BattleEvent e=b->event;
        if(e.kind==BE_USED && e.side==0)assert(!duel_substitute(&duel,0));
        if(e.kind==BE_DAMAGE && e.side==0) {
            assert(turns==3 && e.amount==20);
            assert(!duel_substitute(&duel,0));
        }
        if(!e.doll)continue;
        assert(e.kind==BE_EFFECT && e.side==0 && !e.amount);
        assert(b->mon[0].hp==start-start/4);
        bool shown=duel_substitute(&duel,0);
        if(e.doll==DOLL_CREATE) {
            assert(turns==1 && shown==(duel.elapsed>=.16f));
            assert(!strcmp(duel.line[1],"made a substitute!"));
        } else if(e.doll==DOLL_HIT) {
            assert(turns==1 && shown && b->effect[0].substitute==start/4-20);
            assert(strstr(duel.line[1],"Charmander"));
        } else {
            assert(e.doll==DOLL_BREAK && turns==2 && shown==(duel.elapsed<.44f));
            assert(!b->effect[0].substitute && strstr(duel.line[1],"faded"));
        }
        seen|=1u<<e.doll;
    }
    assert(turns==3 && seen==14 && hit_sounds==3);
    assert(b->mon[0].hp==start-start/4-20 && !duel_substitute(&duel,0));
}
static void locations(void) {
    static const uint16_t clips[]={BD_SWIFT,BD_ROCK_THROW,BD_SAND_ATTACK,BD_WATER_PULSE,BD_ICE_BEAM,
        BD_EMBER,BD_MAGICAL_LEAF,BD_VINE_WHIP,BD_BUBBLEBEAM,BD_WATER_GUN,BD_MOONBLAST,
        BD_THUNDERSHOCK,BD_PSYBEAM,BD_SHADOW_BALL,BD_SCALD,BD_MUD_SLAP,BD_ROCK_THROW};
    substitute_battle();
    for(int i=BENV_PLAIN;i<=BENV_ROCK;i++) {
        duel.battle.environment=i;
        duel_show_move(&duel,BD_SECRET_POWER);
        assert(duel.fx.data && duel.fx.move==clips[i]);
        assert(duel.battle.event.move==BD_SECRET_POWER);
    }
    duel.battle.terrain=BT_ELECTRIC;
    duel_show_move(&duel,BD_SECRET_POWER);
    assert(duel.fx.move==BD_THUNDERSHOCK);
}
static void check_path(int id,int actor,int victim,bool doubles) {
    substitute_battle();
    Battle *b=&duel.battle;
    b->doubles=doubles;
    b->mon[2]=b->mon[0];b->mon[3]=b->mon[1];
    duel_show_move_from(&duel,id,actor,victim);
    assert(duel.fx.target==victim && duel.fx.actor==actor);
    float home_x[4],home_z[4],h[]={1.3f,1.4f,1.15f,1.18f};
    for(int i=0;i<4;i++)duel_position(&duel,i,&home_x[i],&home_z[i]);
    int ticks=0;
    float min_gap=20,high=0,prev=0;
    bool returned=false,hit=false,in_air=false,in_ground=false;
    while(ticks++<350) {
        float x[4],y[4]={0},z[4],yaw[4]={0};
        memcpy(x,home_x,sizeof(x));memcpy(z,home_z,sizeof(z));
        FxPose pose=move_fx_pose(&duel.fx,actor,duel_fx_time(&duel));
        y[actor]+=pose.y;
        duel_attack(&duel,x,y,z,yaw,h);
        for(int i=0;i<4;i++) {
            assert(isfinite(x[i]+y[i]+z[i]+yaw[i]));
            if(i!=actor && i!=victim)assert(x[i]==home_x[i] && z[i]==home_z[i] && !y[i] && !yaw[i]);
        }
        float gone=hypotf(x[actor]-home_x[actor],z[actor]-home_z[actor]);
        float gap=hypotf(x[actor]-x[victim],z[actor]-z[victim]);
        assert(fabsf(gone-prev)<1.3f);
        prev=gone;
        min_gap=fminf(min_gap,gap);
        high=fmaxf(high,y[victim]);
        in_ground|=y[actor]<-2.f;
        in_air|=y[actor]>4.f;
        if(duel.fx.charge)assert(gone==0);
        if(b->event.kind==BE_DAMAGE && duel.elapsed>=duel.start[victim]) {
            if(!hit) {
                if(id!=BD_SEISMIC_TOSS)assert(gap<1.15f);
                assert(fabsf(y[actor])<.09f && fabsf(y[victim])<.09f);
                hit=true;
            }
            if(duel.elapsed>.64f) {
                assert(gone<.001f && !y[actor] && !y[victim]);
                returned=true;break;
            }
        }
        duel_replay_move(&duel,1.f/30);
    }
    assert(hit && returned && min_gap<1.15f);
    assert((high>2)==(id==BD_SEISMIC_TOSS));
    assert(in_air==(move_fx_path(id)==PATH_FLY));
    assert(in_ground==(move_fx_path(id)==PATH_DIG));
}
static void travel(void) {
    int paths=0;
    for(int i=1;i<=BD_NUM_ATTACKS;i++)if(move_fx_path(i)!=PATH_FIXED) {
        ++paths;
        check_path(i,0,1,false);
        check_path(i,1,0,false);
        check_path(i,0,3,true);
        check_path(i,3,2,true);
    }
    assert(paths>82);
    assert(move_fx_path(BD_FIRE_PUNCH)==PATH_SWING && move_fx_path(BD_BITE)==PATH_SNAP);
    printf("Checked %d attack paths in both directions and both doubles lanes.\n",paths);
}
static void child_strike(unsigned move,unsigned life,unsigned hits,bool follow,int actor) {
    // Use the battle engine for scheduling. Test a real paired move, a
    // natural two-hit move and a knockout that cancels the second strike.
    party_init(&party);
    bag_init(&bag);
    PartyMon adult,enemy;
    assert(party_generate(&adult,BD_KANGASKHAN,50,175));
    assert(party_generate(&enemy,BD_SNORLAX,48,24));
    fixture_moves(&adult,move,0);
    fixture_moves(&enemy,BD_SPLASH,0);
    assert(party_add(&party,actor?&enemy:&adult));
    pack_init(&pack,&party,&bag);
    assert(duel_start(&duel,&pack,&field,"Orange",actor?&adult:&enemy,997));
    Battle *b=&duel.battle;
    int target=actor^1;
    unsigned count=0,last=0,sound=0;
    bool playing=false;
    for(int frame=0;frame<1000;frame++) {
        MenuInput k={0};
        if(b->phase==BATTLE_CHOICE) {
            if(!playing) {
                playing=true;
                b->mon[actor].species=BD_KANGASKHAN_MEGA;
                b->mon[actor].ability=BD_PARENTAL_BOND;
                if(life)b->mon[target].hp=life;
            } else if(count)break;
            k.ok=true;
        }
        duel_update(&duel,k,1.f/30);
        if(b->phase!=BATTLE_EVENT || b->event.kind!=BE_DAMAGE || b->event.side!=target)continue;
        if(last!=duel.serial) {
            last=duel.serial;
            count++;
            assert(duel.motion[target]==AN_HURT);
            bool child=follow && count==2;
            assert((duel.motion[actor]==AN_EXTRA)==child);
            assert((duel.start[target]>.30f)==child);
            assert(duel_child(&duel,NULL)==child);
        }
        if(follow && count==2) {
            assert(!duel.fx.data);
            if(duel.sfx==SFX_DAMAGE) {
                assert(duel.elapsed>=.33f-.077f && duel.elapsed<.33f-.077f+1.f/30);
                sound++;
            }
            BattleMon shown;
            duel_health(&duel,target,&shown);
            if(duel.elapsed<.33f)assert(shown.hp==duel.old_hp[target]);
            if(duel.elapsed>.77f)assert(shown.hp==b->mon[target].hp);
        }
        if(count==hits && duel.elapsed>.95f)break;
    }
    assert(playing && count==hits && sound==follow);
}
static void bond_lanes(void) {
    // The child reaches the near edge of the actual target, even in a
    // diagonal lane. The camera looks across that line from either team.
    for(int actor=0;actor<4;actor++)for(int target=1-(actor&1);target<4;target+=2) {
        substitute_battle();
        Battle *b=&duel.battle;
        b->doubles=b->parental=true;b->hit_num=2;
        for(int s=0;s<4;s++) {
            b->index[s]=s/2;
            b->mon[s].species=s==actor?BD_KANGASKHAN_MEGA:BD_SNORLAX;
            duel.visible[s]=true;
        }
        b->phase=BATTLE_EVENT;
        b->event=(BattleEvent){.kind=BE_DAMAGE,.side=target,.amount=18};
        duel.attacker=actor;duel.motion[actor]=AN_EXTRA;
        duel.start[target]=.33f;duel.duration=1.46f;
        duel_arrange(&duel);
        float x,z,vx,vz;
        duel_position(&duel,actor,&x,&z);duel_position(&duel,target,&vx,&vz);
        float gap=hypotf(vx-x,vz-z),h=duel_size(BD_KANGASKHAN_MEGA).height;
        ChildLeap start,air,hit,back;
        duel.elapsed=0;assert(duel_child(&duel,&start));
        duel.elapsed=.18f;assert(duel_child(&duel,&air));
        duel.elapsed=.33f;duel_update(&duel,(MenuInput){0},0);
        assert(duel_child(&duel,&hit));
        Lens c=duel.camera;
        float right=cosf(c.yaw)*(vx-x)-sinf(c.yaw)*(vz-z);
        assert(fabsf(right-(actor&1?-gap:gap))<.001f);
        assert(fabsf(right)*312.611f/c.distance<260);
        assert(air.shift[1]>.5f && air.radius<start.radius);
        assert(hypotf(hit.x-hit.contact[0],hit.z-hit.contact[2])<.14f*h);
        assert(hypotf(hit.x-start.x,hit.z-start.z)>.75f);
        duel.elapsed=.90f;assert(duel_child(&duel,&back));
        for(int i=0;i<3;i++)assert(!start.shift[i] && !back.shift[i]);
        assert(back.x==start.x && back.z==start.z);
    }
}
static void mega_reveal(void) {
    substitute_battle();
    Battle *b=&duel.battle;
    b->phase=BATTLE_EVENT;duel.duration=MEGA_SECONDS;
    for(int s=0;s<2;s++)for(int i=BD_FIRST_MEGA_POKEMON;i<=BD_NUM_POKEMON;i++) {
        b->event=(BattleEvent){.kind=BE_MEGA,.side=s,.amount=i};
        b->mon[s].species=i;
        duel.elapsed=MEGA_REVEAL;
        duel_update(&duel,(MenuInput){0},0);
        float top=duel_size(i).top;
        Lens c=duel.camera;
        float high=120-312.611f*(top-c.y)*cosf(c.pitch)/(c.distance-(top-c.y)*sinf(c.pitch));
        float low=120+312.611f*c.y*cosf(c.pitch)/(c.distance+c.y*sinf(c.pitch));
        assert(high>10 && low<185);
    }
}
static void mega_badges(void) {
    Battle *b=&duel.battle;
    memset(&duel,0,sizeof(duel));
    b->doubles=true;
    for(int side=0;side<4;side++) {
        duel.visible[side]=true;
        b->index[side]=side;
        b->mon[side].hp=1;
        b->mon[side].species=bd_mega(BD_DRAGONITE_PARTNER,bd_mega_item(BD_DRAGONITE_PARTNER));
        assert(!duel_mega_badge(&duel,side));
    }
    for(int i=0;i<2;i++) {
        b->mega_used[i]=true;
        b->mega_slot[i]=i+2;
        // Even another mon copying a Mega's appearance has no badge.
        assert(!duel_mega_badge(&duel,i) && duel_mega_badge(&duel,i+2));
        b->index[i+2]=4;
        assert(!duel_mega_badge(&duel,i+2));
        b->index[i+2]=i+2;
        assert(duel_mega_badge(&duel,i+2));
        b->mon[i+2].hp=0;
        assert(!duel_mega_badge(&duel,i+2));
        b->mega_slot[i]=i;
        assert(duel_mega_badge(&duel,i));
        duel.visible[i]=false;
        assert(!duel_mega_badge(&duel,i));
        duel.visible[i]=true;
        b->mon[i].species=BD_DRAGONITE;
        assert(!duel_mega_badge(&duel,i));
    }
    assert(!duel_mega_badge(&duel,-1) && !duel_mega_badge(&duel,4));
    memset(&duel,0,sizeof(duel));
}
int main(void) {
    mega_badges();
    start_game(&field);
    staging();
    faint_menu();
    shift_menu();
    puts("Verified Switch/Run after wild KOs and Switch/Stay for trainer Shift and Set");
    for(int mode=XP_WILD;mode<=XP_SWAP_LEVEL;mode++)xp_display(mode);
    puts("Verified Exp. Share dialogue, switches, both active slots, caps and learning prompts");
    struggle_menu();
    puts("Verified Struggle menu, suppression, targeting and recoil in singles and doubles");
    substitute();
    locations();
    for(int side=0;side<2;side++) {
        child_strike(BD_TACKLE,0,2,true,side);
        child_strike(BD_DOUBLE_KICK,0,2,false,side);
        child_strike(BD_TACKLE,1,1,false,side);
    }
    bond_lanes();
    mega_reveal();
    travel();
    puts("Presentation: Substitute creation, absorption, break and HP return, Secret Power on every ground");
}
