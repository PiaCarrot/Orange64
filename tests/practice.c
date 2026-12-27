// Enter via the title control and keep every input on the production
// practice or battle menu path. No direct battle state edits.
#include "adventure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static Adventure a;
static Game g;
static Practice *p=&a.practice;
static Duel *d=&a.duel;
static Battle *b=&a.duel.battle;
#define MENU(...) practice_update(&a,&g,(Controls){0},(MenuInput){__VA_ARGS__},1.f/30)
#define PLAY(...) adventure_update(&a,&g,(Controls){__VA_ARGS__},1.f/30)
#define A() PLAY(.action=true)
#define B() PLAY(.cancel=true)
#define Z() PLAY(.reset=true)
static void enter(void) {
    start_game(&g);
    adventure_init(&a,&g,83347);
    story_open(&a,&g);
    PLAY(.hour_step=1);
    assert(a.mode==PLAY_PRACTICE && p->active && p->roster.count==6);
    assert(p->format==TEST_SINGLE && practice_trainer(p)->count==p->opponent.count);
}
static void wait_choice(void) {
    for(int i=0;i<1800 && b->phase==BATTLE_EVENT;i++)PLAY(.action=duel_prompt(d));
    assert(a.mode==PLAY_BATTLE && b->phase==BATTLE_CHOICE);
}
static void quit_match(void) {
    PLAY(.start=true);assert(d->forfeit);B();assert(!d->forfeit);
    PLAY(.start=true);A();
    for(int n=0;n<20 && a.mode==PLAY_BATTLE;n++)PLAY(0);
    assert(a.mode==PLAY_PRACTICE && p->screen==TEST_RESULTS);
    B();assert(p->screen==TEST_LOBBY);
}
static void inspection(void) {
    static const uint8_t ring[]={1,3,2,4,5,6,7,0};
    static Battle before;
    before=*b;
    Lens start=d->camera;
    PLAY(.camera_hold=true,.start=true,.team=true,.reset=true,.action=true);
    assert(d->look.held && !d->forfeit && !d->choosing && !d->mega && !d->details);
    for(int i=0;i<48;i++)PLAY(.camera_hold=true,.up=1,.right=1);
    assert(d->camera.distance<start.distance*.55f && fabsf(d->camera.yaw-start.yaw)>1);
    for(int i=0;i<60;i++)PLAY(.camera_hold=true,.up=-1,.right=-1);
    assert(d->camera.distance<=start.distance*1.89f && d->camera.distance>start.distance);
    for(unsigned n=0;n<sizeof(ring);n++) {
        PLAY(.camera_hold=true,.camera_next=true);
        assert(d->look.focus==ring[n]);
        for(int j=0;j<19;j++)PLAY(.camera_hold=true);
        assert(fabsf(d->camera.distance-d->look.goal.distance)<.08f);
    }
    for(int i=0;i<24;i++)PLAY(.up=-1);
    assert(!d->look.held && d->look.neutral && d->command==CMD_FIGHT);
    PLAY(0);assert(!d->look.neutral && !d->look.returning);
    PLAY(.camera_next=true);assert(d->look.focus==1);
    B();assert(!d->look.focus && !d->forfeit && !d->choosing);
    assert(!memcmp(&before,b,sizeof(before)));
}
static void doubles(void) {
    Party saved=p->roster;
    MENU(.x=1);assert(p->format==TEST_DOUBLE && practice_trainer(p)->doubles);
    MENU(.start=true);
    assert(a.mode==PLAY_BATTLE && b->doubles && b->trainer);
    assert(d->song==MUSIC_LEGENDS_BATTLE && g.cue==d->song);
    assert(duel_trainer_music(trainer_at(TRAINER_KUKUI_GEETA),false)==MUSIC_WORLD_TOURNAMENT_FINAL);
    assert(duel_trainer_music(trainer_at(TRAINER_KUKUI),false)==MUSIC_WORLD_TOURNAMENT_FINAL);
    assert(duel_trainer_music(trainer_at(TRAINER_BLUE),false)==MUSIC_RIVAL_CHAMPION);
    assert(duel_trainer_music(trainer_at(TRAINER_BLUE),true)==MUSIC_GYM_VICTORY);
    assert(duel_trainer_music(trainer_at(TRAINER_KUKUI),true)==MUSIC_TRAINER_VICTORY);
    assert(duel_special_music(BD_LATIAS,0)==MUSIC_LATI_BATTLE);
    assert(duel_special_music(BD_ZAPDOS_GALAR,0)==MUSIC_GALARIAN_BIRDS_BATTLE);
    assert(duel_special_music(BD_SUICUNE,0)==MUSIC_SUICUNE_BATTLE);
    assert(duel_special_music(BD_HO_OH,9)==MUSIC_HO_OH_BATTLE);
    assert(duel_special_music(BD_ZAPDOS,9)==9);
    for(unsigned k=0;k<trainer_count();k++) {
        const Trainer *tr=trainer_at(k);
        unsigned start=duel_trainer_music(tr,false),finish=duel_trainer_music(tr,true);
        assert(start>=MUSIC_ORANGE_TRAINER_BATTLE && start<=MUSIC_LEGENDS_BATTLE);
        assert(finish==MUSIC_GYM_VICTORY || finish==MUSIC_TRAINER_VICTORY);
    }
    assert(a.transition>0 && duel_card(d->trainer)==DUEL_VS);
    for(int n=0;n<220;n++)PLAY(0);
    assert(duel_prompt(d) && !strcmp(d->line[0],"Blue & Red"));
    assert(!strcmp(d->line[1],"want to battle!"));
    unsigned arrivals=0;
    for(int i=0;i<1800 && b->phase==BATTLE_EVENT;i++) {
        if(b->event.kind==BE_SEND && (b->event.side&1)) {
            unsigned side=b->event.side;
            const char *owner=side==1?"Blue sent out ":"Red sent out ";
            assert(!strncmp(d->line[0],owner,strlen(owner)));
            arrivals|=1u<<side;
        }
        PLAY(.action=duel_prompt(d));
    }
    assert(arrivals==10 && b->phase==BATTLE_CHOICE);
    for(int k=0;k<4;k++)assert(d->visible[k] && duel_species(d,k));
    assert(b->chooser==0 && battle_can_mega(b,0));
    inspection();
    PLAY(.team=true);assert(d->details);
    B();assert(!d->details && d->command==CMD_FIGHT);
    A();PLAY(.team=true);assert(d->details && d->choosing);B();B();
    assert(!d->choosing && !d->details);
    Z();assert(d->mega && !duel_mega_badge(d,0));
    A();A();assert(d->aiming && d->target==1);
    PLAY(.camera_next=true,.hour_step=1);
    assert(d->look.focus==1 && d->aiming && d->target==1);
    B();assert(!d->look.focus && d->aiming && d->target==1);
    PLAY(.right=1);
    assert(d->target==3);
    A();assert(b->chooser==2);
    B();assert(b->chooser==0 && !b->ready);
    Z();A();A();A();assert(b->chooser==2);
    A();A();A();
    bool started=false,changed=false,recoil=false,cue=false,hit=false;
    for(int i=0;i<3000 && b->phase==BATTLE_EVENT;i++) {
        if(b->event.kind==BE_MEGA && b->event.side==0) {
            if(!started)assert(duel_species(d,0)==BD_CHARIZARD);
            started=true;
            if(d->elapsed>MEGA_REVEAL) {
                assert(duel_species(d,0)==BD_CHARIZARD_MEGA_X);
                assert(duel_mega_badge(d,0) && !duel_mega_badge(d,2));
                changed=true;
            }
            if(d->sfx==SFX_MEGA_TRANSFORMATION)cue=true;
        }
        if(b->event.kind==BE_USED) {
            assert(d->fx.data && d->fx.move==(b->event.move==BD_SECRET_POWER?BD_SWIFT:b->event.move));
            hit=true;
        }
        if(b->event.kind==BE_DAMAGE && b->event.amount) {
            float x=0,y=0,z=0;
            duel_knockback(d,b->event.side,&x,&y,&z);
            recoil|=fabsf(x)+fabsf(z)>.1f;
        }
        PLAY(.action=duel_prompt(d));
    }
    assert(started && changed && cue && recoil && hit);
    assert(!memcmp(&saved,&p->roster,sizeof(saved)));
    // A forced switch is possible against a stronger team.
    if(b->phase==BATTLE_SWITCH_REQUIRED) {
        assert(a.pack.screen==PACK_PARTY);
        for(int i=0;i<2;i++)PLAY(.up=-1);
        A();A();
        wait_choice();
    }
    assert(b->phase==BATTLE_CHOICE);
    quit_match();
}
static void lists(void) {
    int trainers=0;
    for(int i=0;i<2;i++) {
        MENU(.y=1,.ok=true);
        assert(p->screen==TEST_LIST && p->list==PICK_TRAINER);
        int n=practice_count(p);
        for(int k=0;k<n;k++) {
            unsigned id=practice_key(p,k);
            assert(id<trainer_count() && trainer_at(id)->doubles==(p->format==TEST_DOUBLE));
            assert(practice_option(p,k)[0]);
        }
        trainers+=n;
        B();MENU(.y=-1,.x=-1);
    }
    assert(p->format==TEST_SAFARI);MENU(.x=-1);
    assert(trainers==(int)trainer_count() && p->format==TEST_BOSS);
    MENU(.y=1,.ok=true);
    int bosses=practice_count(p);
    assert(bosses>30 && bosses<BD_FIRST_MEGA_POKEMON);
    for(int k=0;k<bosses;k++) {
        uint16_t id=practice_key(p,k);
        assert(id && bd_mega(id,practice_stone(id)));
    }
    A();MENU(.start=true);
    assert(b->wild_mega && !b->trainer && !b->doubles);
    wait_choice();assert(duel_mega_badge(d,1) && !duel_mega_badge(d,0));quit_match();
    MENU(.y=-1,.x=-1,.ok=true);
    wait_choice();assert(b->doubles && !b->trainer && !b->wild_mega);
    quit_match();
    MENU(.x=-1,.ok=true);
    wait_choice();assert(!b->doubles && !b->trainer && !b->wild_mega);
    quit_match();
}
static void team(void) {
    MENU(.y=2,.ok=true);assert(p->screen==TEST_TEAM);
    MENU(.x=-1,.z=true);assert(party_species(&p->roster.slot[0])==BD_LUCARIO);
    A();assert(p->screen==TEST_MEMBER);
    PartyMon *m=&p->roster.slot[0];
    int old=m->bytes[PM_FORM];
    PLAY(.team=true);assert((old^m->bytes[PM_FORM])==PARTY_FEMALE);
    A();assert(p->list==PICK_SPECIES && practice_count(p)==BD_FIRST_MEGA_POKEMON-1);
    MENU(.y=BD_GARDEVOIR-BD_LUCARIO,.ok=true);
    assert(party_species(m)==BD_GARDEVOIR);
    MENU(.y=1,.ok=true);
    assert(p->list==PICK_ITEM && practice_key(p,p->row)==BD_GARDEVOIRITE);
    for(int i=1;i<practice_count(p);i++)assert(bag_item(practice_key(p,i))->can_hold);
    MENU(.y=-p->row,.ok=true);
    BattleMon mon;
    party_read(m,&mon);assert(mon.item==0);
    unsigned ability=mon.ability;
    MENU(.y=1,.ok=true);
    party_read(m,&mon);assert(mon.ability!=ability);
    MENU(.y=1,.ok=true);assert(party_shiny(m));
    MENU(.y=1,.ok=true);assert(p->list==PICK_MOVE && practice_count(p)==BD_NUM_ATTACKS);
    MENU(.y=BD_NUM_ATTACKS-1-p->row,.ok=true);
    party_read(m,&mon);assert(mon.move[0]==BD_NUM_ATTACKS);
    B();B();assert(p->screen==TEST_LOBBY);
}
static void viewer(void) {
    Party roster=p->roster;
    unsigned seed=a.seed;
    MENU(.y=1,.ok=true);
    assert(p->screen==TEST_FILM && d->showcase);
    int charged=0;
    for(int i=0;i<BD_NUM_ATTACKS;i++) {
        unsigned before=p->demo_move;
        MENU(.x=1);
        unsigned id=before%BD_NUM_ATTACKS+1;
        assert(p->demo_move==id && d->fx.move==(id==BD_SECRET_POWER?BD_SWIFT:id) && d->fx.data);
        assert(d->battle.event.move==p->demo_move);
        assert(d->duration>=.4f);
        assert(d->fx.charge==move_fx_has_charge(id));
        if(d->fx.charge) {
            ++charged;
            assert(b->event.detail==1);
            int ticks=0;
            while(d->fx.charge && ticks++<120)MENU(0);
            assert(ticks<=120 && b->event.kind==BE_USED && !b->event.detail);
            assert(b->event.move==id && d->fx.move==id && d->elapsed==0);
        }
        bool impact=bd_move(id)->category!=BD_STATUS && d->fx.actor!=d->fx.target && d->fx.frames>1;
        float contact=move_fx_impact(&d->fx);
        int frames=0;
        if(impact) {
            assert(contact>0 && contact<=d->fx.seconds);
            assert(fabsf(contact-(d->duration+d->fx_offset+.085f))<.001f);
        }
        while(b->event.kind==BE_USED && frames++<120)MENU(0);
        assert(frames<=120);
        if(impact) {
            assert(b->event.kind==BE_DAMAGE && d->fx.data);
            assert(fabsf(contact-(duel_fx_time(d)+d->start[1]))<.035f);
            assert(d->sfx==SFX_DAMAGE);
        }
        if(id==BD_SUBSTITUTE) {
            assert(b->event.doll==DOLL_CREATE && !duel_substitute(d,0));
            assert(!b->effect[0].substitute && !b->effect[1].substitute);
        }
        for(int samples=0;samples<20;samples++)MENU(0);
        if(id==BD_SUBSTITUTE)assert(duel_substitute(d,0) && !duel_substitute(d,1));
        if(impact)assert(d->fx.cursor==d->fx.frames);
    }
    assert(charged==8);
    PLAY(.team=true);
    assert(p->reverse && d->fx.actor==1 && d->fx.target==0);
    assert(b->mon[1].species==party_species(&p->roster.slot[p->actor]));
    assert(b->mon[0].species==party_species(&p->roster.slot[p->target]));
    bool received=false;
    for(int i=0;i<195;i++) {
        MENU(0);
        if(b->event.kind==BE_DAMAGE) {
            assert(b->event.side==0 && d->motion[0]==AN_HURT);
            received=true;
        } else if(received)break;
    }
    assert(received && d->fx.actor==1 && d->fx.target==0);
    PLAY(.team=true);
    assert(!p->reverse && d->fx.actor==0 && d->fx.target==1);
    Z();PLAY(.toggle_music=true);
    assert(p->actor==1 && p->target==2);
    assert(!memcmp(&roster,&p->roster,sizeof(roster)) && a.seed==seed);
    B();assert(p->screen==TEST_LOBBY);
    MENU(.y=2,.ok=true);
    assert(p->screen==TEST_MODELS && practice_model_count(p)==50);
    for(unsigned i=0;i<practice_model_count(p);i++) {
        assert(p->gallery==i);
        unsigned base=practice_model(p,false),mega=practice_model(p,true);
        assert(bd_species(base) && bd_parent_species(mega)==base);
        assert(mega>=BD_FIRST_MEGA_POKEMON && mega<=BD_VICTREEBEL_VALENCIA_MEGA);
        MENU(.x=1);
    }
    assert(!p->gallery);
    bool seen[BD_NUM_POKEMON+1]={0};
    int forms=0;
    do {
        assert(*practice_gallery_title(p));
        for(unsigned i=0;i<practice_model_count(p);i++) {
            unsigned id=practice_model(p,true);
            assert(id && id<=BD_NUM_POKEMON && !seen[id]);
            assert(p->gallery==i && (id<BD_FORM_POKEMON?id:bd_parent_species(id))==practice_model(p,false));
            assert(practice_palette_pair(p)==(id<BD_FORM_POKEMON));
            assert(!practice_model_shiny(p,false) && practice_model_shiny(p,true)==(id<BD_FORM_POKEMON));
            seen[id]=true;
            forms++;
            MENU(.x=1);
        }
        assert(!p->gallery);
        PLAY(.team=true);
        assert(p->pose_time==0 && p->yaw==0);
    } while(p->gallery_group);
    assert(forms==BD_NUM_POKEMON);
    PLAY(.bag=true);
    assert(practice_model(p,true)==BD_FERROSEED);
    Z();assert(practice_model_shiny(p,false) && !practice_model_shiny(p,true));Z();
    MENU(.x=-1);
    assert(practice_model(p,true)==BD_UNOWN);
    PLAY(.team=true);PLAY(.team=true);
    assert(practice_model(p,true)==BD_CATERPIE_VALENCIA);
    MENU(.x=2);A();assert(g.cry==BD_BUTTERFREE_VALENCIA);
    PLAY(.bag=true);assert(!p->gallery && !p->gallery_group);
    MENU(.y=1);assert(p->motion==GALLERY_ATTACK);
    Z();assert(p->gallery_shiny);
    assert(!p->gallery_zoom);
    MENU(.start=true);assert(p->gallery_zoom && !p->yaw);
    MENU(.start=true);assert(!p->gallery_zoom && !p->yaw);
    A();assert(p->pose_time==0);
    assert(!memcmp(&roster,&p->roster,sizeof(roster)) && a.seed==seed);
    B();assert(p->screen==TEST_LOBBY);
    MENU(.y=1,.x=-1);assert(p->level==45);
    A();assert(a.mode==PLAY_FIELD && a.practice.field_test && a.notice);
    A();
    assert(g.area==ROUTE && a.party.count==6 && a.party.slot[0].bytes[PM_LEVEL]==45);
    assert(bag_quantity(&a.bag,BAG_MEGA_CHARM)==1 && a.exp_share && bag_quantity(&a.bag,BAG_MASTER_BALL)==10);
    assert(collected(&g,V_BOX) && bag_quantity(&a.bag,BAG_SHELL_BOX)==1);
    assert(bag_quantity(&a.bag,BAG_TM_DIG)==1 && bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB)==1);
    assert(bag_quantity(&a.bag,BAG_HM_CUT)==1);
    assert(bag_field_user(&a.bag,&a.party,BD_DIG)>=0);
    assert(bag_field_user(&a.bag,&a.party,BD_ROCK_CLIMB)>=0);
    assert(boxes_count(&a.boxes,0)==3 && boxes_species(&a.boxes,0,0)==BD_CHARMANDER);
    PartyMon raw;
    assert(boxes_get(&a.boxes,0,2,&raw) && (raw.bytes[PM_FORM]&PARTY_EGG));
    // An unhatched member keeps its hidden record for hatching, but
    // neither summary entry nor cycling between members may play its cry.
    a.party.slot[0]=raw;
    party_reconcile(&a.party);
    pack_open(&a.pack,NULL,false);
    A();A();assert(a.pack.screen==PACK_SUMMARY && !g.cry);
    A();assert(!g.cry);
    PLAY(.team=true);assert(!a.pack.detail && !g.cry);
    PLAY(.hour_step=1);assert(a.pack.mon==1 && g.cry==party_species(&a.party.slot[1]));
    PLAY(.hour_step=-1);assert(a.pack.mon==0 && !g.cry);
    B();B();assert(a.pack.screen==PACK_CLOSED);
    a.pack.pocket=BAG_MEDICINE;
    pack_open(&a.pack,NULL,true);
    uint16_t med=pack_item(&a.pack);
    int amount=bag_quantity(&a.bag,med);
    assert(amount>0);
    for(int give=0;give<2;give++) {
        a.pack.screen=give?PACK_GIVE:PACK_USE;
        A();
        assert(a.pack.notice && !a.pack.pending && bag_quantity(&a.bag,med)==amount);
        assert(!memcmp(&a.party.slot[0],&raw,sizeof(raw)));
        B();
    }
    a.pack.screen=PACK_CLOSED;
    static uint8_t closed[HEIGHT][WIDTH];
    memcpy(closed,tiles,sizeof(closed));
    field_open_pass(&g,true);
    assert(memcmp(closed,tiles,sizeof(closed)));
    PLAY(.start=true);Z();assert(a.mode==PLAY_RECORDS);
    PLAY(.bag=true);assert(a.records.action==RECORD_CONFIRM);
    B();assert(a.mode==PLAY_RECORDS && !a.records.action);
    PLAY(.bag=true);A();assert(a.mode==PLAY_PRACTICE && !p->field_test && !a.party.count);
    assert(!memcmp(closed,tiles,sizeof(closed)) && !g.taken);
    assert(!memcmp(&roster,&p->roster,sizeof(roster)) && !boxes_count(&a.boxes,0));
    Z();assert(!p->use_mega);
    A();assert(a.mode==PLAY_FIELD && p->field_test && !bag_quantity(&a.bag,BAG_MEGA_CHARM));
    A();PLAY(.start=true);Z();PLAY(.bag=true);A();
    assert(a.mode==PLAY_PRACTICE && !p->field_test);
    B();assert(a.mode==PLAY_TITLE && !a.practice.active && !a.party.count && !bag_count(&a.bag,BAG_BALLS));
}
static void music_room(void) {
    unsigned seed=a.seed;
    Party team=p->roster;
    g.mute_music=true;
    int old_area=g.area;
    g.area=ROUTE;
    PLAY(.bag=true);
    assert(p->screen==TEST_MUSIC && p->row==MUSIC_LAB && !g.mute_music);
    assert(island_music(&g)==MUSIC_LAB);
    for(int i=0;i<MUSIC_COUNT;i++) {
        int before=island_music(&g);
        MENU(.y=1);
        assert(island_music(&g)==before);
        assert(p->row==(i+1+MUSIC_LAB)%MUSIC_COUNT);
        assert(p->first<=p->row && p->row<p->first+8 && p->first+8<=MUSIC_COUNT);
        A();assert(island_music(&g)==p->row && g.sfx==SFX_NONE);
    }
    PLAY(.hour_step=-1);
    assert(p->row==MUSIC_COUNT+MUSIC_LAB-8);
    Z();assert(g.mute_music);
    A();assert(!g.mute_music && island_music(&g)==p->row);
    B();
    assert(p->screen==TEST_LOBBY && !g.audition && g.mute_music && island_music(&g)==MUSIC_LAB);
    assert(g.area==ROUTE && a.seed==seed && !memcmp(&team,&p->roster,sizeof(team)));
    g.area=old_area;g.mute_music=false;
}
static void safari(void) {
    Party rentals=p->roster;
    const uint16_t lead=p->wild[0], partner=p->wild[1];
    PLAY(.right=-1);PLAY(0);
    assert(p->format==TEST_SAFARI && p->wild[0]==BD_RHYHORN);
    Z();assert(p->use_mega);
    for(int choice=0;choice<4;choice++) {
        A();
        assert(a.mode==PLAY_BATTLE && d->practice && b->safari.active && !b->trainer);
        assert(!b->mega_key[0] && b->safari.balls==30 && !duel_member(d,0));
        assert(!duel_species(d,0) && duel_species(d,1)==BD_RHYHORN);
        wait_choice();assert(d->command==0 && !d->visible[0] && d->visible[1]);
        PLAY(.camera_next=true);assert(d->look.focus==2);
        PLAY(.camera_next=true);assert(d->look.focus==LOOK_TRAINER);
        PLAY(.camera_next=true);assert(!d->look.focus);
        PLAY(.team=true);B();Z();assert(!d->details && !d->mega && !a.pack.screen);
        for(int j=0;j<choice;j++) {PLAY(.up=-1);PLAY(0);}
        assert(d->command==choice);
        A();
        if(!choice)assert(b->safari.balls==29 && b->event.kind==BE_THROW && d->ball==BAG_SAFARI_BALL);
        else if(choice==3)assert(b->event.kind==BE_FLED);
        else {
            assert(b->event.kind==BE_SAFARI_TOSS);
            assert(b->event.detail==(choice==1?BATTLE_BAIT:BATTLE_ROCK));
        }
        int toss=0,hit=0;
        for(int f=0;f<390 && a.mode==PLAY_BATTLE && b->phase!=BATTLE_CHOICE;f++) {
            PLAY(.action=duel_prompt(d));
            toss+=g.sfx==SFX_THROW_BALL;
            hit+=g.sfx==SFX_TACKLE;
        }
        assert(toss==(choice!=3) && hit==(choice==2));
        if(a.mode==PLAY_BATTLE) {
            assert(b->phase==BATTLE_CHOICE && choice!=3 && d->command==choice);
            quit_match();
        } else {
            assert(p->screen==TEST_RESULTS && (p->result==BATTLE_CAUGHT || p->result==BATTLE_FLED));
            B();
        }
        assert(!memcmp(&p->roster,&rentals,sizeof(rentals)));
    }
    MENU(.x=1);assert(p->format==TEST_SINGLE && p->wild[0]==lead && p->wild[1]==partner);
}
static void wild_defaults(void) {
    const uint16_t lead=p->wild[0], partner=p->wild[1];
    PLAY(.right=1);PLAY(0);PLAY(.right=1);PLAY(0);
    assert(p->format==TEST_WILD);
    A();wait_choice();
    assert(!b->trainer && !b->doubles && duel_species(d,1)==lead);
    quit_match();
    PLAY(.right=1);PLAY(0);
    assert(p->format==TEST_PAIR);
    A();wait_choice();
    assert(!b->trainer && b->doubles && duel_species(d,1)==lead && duel_species(d,3)==partner);
    printf("Wild practice: %s in singles, %s and %s in doubles\n",
        bd_species(lead)->name,bd_species(lead)->name,bd_species(partner)->name);
    quit_match();
}
static void island_games(void) {
    start_game(&g);
    adventure_init(&a,&g,87645);
    story_open(&a,&g);
    PLAY(.hour_step=-1);
    assert(a.mode==PLAY_PRACTICE && p->active && p->screen==TEST_GAMES && !p->row);
    A();
    assert(a.trials.active && a.trials.racing && g.cue==MUSIC_BUENAS_PASSWORD);
    A();assert(a.trials.phase==TRIAL_COUNT);
    PLAY(.start=true);
    for(int i=0;i<300 && a.trials.active;i++)B();
    assert(a.mode==PLAY_PRACTICE && !a.trials.active && p->row==GAME_WAVE);
    PLAY(.hour_step=-1);A();
    assert(p->row==GAME_SHOOT && !a.trials.racing && a.trials.active);
    A();assert(a.trials.phase==TRIAL_COUNT);
    PLAY(.start=true);
    for(int i=0;i<300 && a.trials.active;i++)B();
    assert(!a.trials.active && p->row==GAME_SHOOT);
    a.islands.best=31;a.islands.wave_best=5688;
    PLAY(.hour_step=-1);A();
    assert(a.mode==PLAY_FIELD && p->field_test && g.area==MILLSWEET && a.pond.phase==POND_AIM);
    assert(!a.notice && a.party.count==6 && g.cue==MUSIC_MAGIKARP);
    B();
    assert(a.mode==PLAY_PRACTICE && !a.pond.phase && !p->field_test && p->row==GAME_POND);
    assert(!a.party.count && !a.trials.active && !bag_count(&a.bag,BAG_KEY));
    A();
    for(int j=0;j<30 && a.pond.phase!=POND_HOOK;j++) {
        PLAY(.action=true,.reel=true);
        for(int i=0;i<115 && a.pond.phase!=POND_HOOK;i++)PLAY(0);
        for(int i=0;i<40 && a.pond.phase!=POND_HOOK && a.pond.phase!=POND_AIM;i++)PLAY(.reel=true);
    }
    assert(a.pond.phase==POND_HOOK);
    for(int i=0;i<260 && a.mode!=PLAY_BATTLE;i++)
        PLAY(.reel=((a.pond.fight+1)&127)>=POND_STRUGGLE);
    assert(a.mode==PLAY_BATTLE && b->fishing && b->environment==BENV_POND);
    for(int i=0;i<900 && b->phase!=BATTLE_CHOICE;i++)A();
    assert(b->phase==BATTLE_CHOICE);
    PLAY(.up=1);A();
    for(int i=0;i<900 && a.mode==PLAY_BATTLE;i++)A();
    assert(a.mode==PLAY_PRACTICE && p->row==GAME_POND && !p->field_test && !a.party.count);
    assert(a.islands.best==31 && a.islands.wave_best==5688 && !a.played);
    B();assert(a.mode==PLAY_TITLE && !a.practice.active && !a.islands.best && !a.islands.wave_best);
    Z();assert(a.mode==PLAY_FIELD && bag_quantity(&a.bag,BAG_BAMBOO_ROD)==1);
    adventure_free(&a);
}
int main(void) {
    island_games();
    enter();music_room();doubles();lists();team();viewer();
    adventure_free(&a);
    enter();safari();wild_defaults();adventure_free(&a);
    puts("Practice: camera, music room, Safari, all formats, roster, undo, Mega, knockback and all move previews passed");
}
