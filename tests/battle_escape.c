// Drive the field, command menu, party picker and battle clock from
// controller input. Fixtures only set up the next decision or hit.
#include "adventure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Adventure a;
static Game g;
static Duel *const d=&a.duel;
static Battle *const b=&a.duel.battle;
static Pack *const p=&a.pack;
static Party foes;
static Trainer trainer;
static unsigned frames,fights,serial,seen[BE_FIELD+1][4];
static int fled_by,first_spike;
static bool doll_text;
static void frame(Controls c) {
    adventure_update(&a,&g,c,1.f/30);
    frames++;
    if(a.mode!=PLAY_BATTLE || b->phase!=BATTLE_EVENT || serial==d->serial)return;
    serial=d->serial;
    BattleEvent e=b->event;
    assert(e.kind<=BE_FIELD && e.side<4);
    seen[e.kind][e.side]++;
    if(e.kind==BE_FLED) {
        fled_by=e.move;
        doll_text=strstr(d->line[0],"Doll")!=NULL;
    }
    if(e.kind==BE_RESIDUAL && first_spike<0 && (seen[BE_SEND][0] || seen[BE_SEND][2]))
        first_spike=e.side;
}
static void A(void) {frame((Controls){.action=true});}
static void B(void) {frame((Controls){.cancel=true});}
static void stick(int x,int y) {
    frame((Controls){.right=x,.up=-y});
    frame((Controls){0});
}
static void settle(void) {
    for(int i=0;i<3600 && a.mode==PLAY_BATTLE;i++) {
        if(b->phase!=BATTLE_EVENT && b->phase!=BATTLE_DONE && !d->ordering)return;
        frame((Controls){.action=duel_prompt(d)});
    }
    assert(a.mode!=PLAY_BATTLE);
}
static void command(int id) {
    assert(a.mode==PLAY_BATTLE && b->phase==BATTLE_CHOICE && !d->choosing && !p->screen);
    for(int i=0;i<CMD_COUNT && d->command!=id;i++)stick(0,1);
    assert(d->command==id);
    A();
}
static void fight(void) {
    command(CMD_FIGHT);
    assert(d->choosing);
    A();
    if(d->aiming)A();
    settle();
}
static void add(Party *team,int species,int move,int seed) {
    PartyMon raw;
    BattleMon m;
    assert(party_generate(&raw,species,40,seed));
    party_read(&raw,&m);
    m.item=0;
    for(int i=0;i<4;i++)m.move[i]=m.pp[i]=0;
    m.move[0]=move;
    m.pp[0]=bd_move(move)->pp;
    party_write(&raw,&m);
    if(team==&a.party)party_owner(&raw,a.name,a.trainer,a.female,1,1);
    assert(party_add(team,&raw));
}
static void launch(bool trainer_battle,bool doubles,int ours,int theirs,int move,int response,bool mega) {
    adventure_free(&a);
    field_reset(&g);
    adventure_init(&a,&g,89);
    adventure_quick(&a,&g);
    a.menu.skip_nicknames=true;
    party_init(&a.party);
    party_init(&foes);
    bag_init(&a.bag);
    for(int i=0;i<ours;i++)add(&a.party,i?BD_WARTORTLE:BD_BLASTOISE,move,230+i);
    if(mega) {
        add(&foes,BD_BLASTOISE,response,703);
        party_set_item(foes.slot,BAG_BLASTOISINITE);
    } else for(int i=0;i<theirs;i++)add(&foes,i?BD_LAPRAS:BD_SNORLAX,response,248+i);
    if(trainer_battle) {
        trainer=*trainer_at(0);
        trainer.doubles=doubles;
        trainer.count=foes.count;
        trainer.items[0]=trainer.items[1]=0;
        assert(duel_trainer(d,p,&g,a.name,&trainer,&foes,186));
    } else assert(duel_wild_pair(d,p,&g,a.name,foes.slot,doubles?foes.slot+1:NULL,186));
    b->wild_mega=mega;
    progression_prepare(&a);
    a.mode=PLAY_BATTLE;
    serial=0;
    fights++;
    settle();
    assert(b->phase==BATTLE_CHOICE && !p->screen);
    for(int i=0;i<(doubles?4:2);i++) {
        b->mon[i].ability=BD_NO_ABILITY;
        b->mon[i].spe=400-90*i;
    }
    memset(seen,0,sizeof(seen));
    fled_by=first_spike=-1;
    doll_text=false;
}
static void begin(bool trainer_battle,bool doubles,int ours,int theirs,int move,int response) {
    launch(trainer_battle,doubles,ours,theirs,move,response,false);
}
static void equip(int item) {
    b->mon[0].item=item;
    party_set_item(a.party.slot,item);
}
static void picker(void) {
    assert(b->phase==BATTLE_SWITCH_REQUIRED && p->screen==PACK_PARTY && !p->notice);
    B();
    frame((Controls){.start=true});
    assert(p->screen==PACK_PARTY && b->phase==BATTLE_SWITCH_REQUIRED);
}
static void select_slot(int pos) {
    assert(p->screen==PACK_PARTY);
    for(int i=0;i<PARTY_CAPACITY && p->mon!=pos;i++)stick(0,1);
    assert(p->mon==pos);
    A();
    assert(p->screen==PACK_MEMBER);
    A();
    settle();
}
static void rejected(int pos) {
    select_slot(pos);
    assert(p->notice && p->screen==PACK_MEMBER);
    A();B();
    assert(!p->notice && p->screen==PACK_PARTY);
}
static void fled(void) {
    settle();
    assert(a.mode==PLAY_FIELD && b->phase==BATTLE_DONE && b->result==BATTLE_FLED);
    assert(!p->screen);
}

// AskUseNextPokemon in core.asm and PlaceYesNoBox in home/menu.asm.
// B and an explicit No both ask for exactly one escape attempt.
static void after_faint(void) {
    enum { SEND, FAST, RUN_AWAY, SMOKE, SLOW, FIXED, BOUND, EMBARGO };
    for(int mode=SEND;mode<=EMBARGO;mode++) {
        begin(false,false,3,1,BD_SPLASH,BD_QUICK_ATTACK);
        b->mon[0].hp=1;
        b->mon[0].spe=mode==FAST?500:1;
        if(mode==RUN_AWAY || mode==FIXED)b->mon[0].ability=BD_RUN_AWAY;
        if(mode==FIXED)b->fixed_trap=true;
        if(mode==BOUND)b->mon[1].ability=BD_SHADOW_TAG;
        if(mode==SMOKE || mode==BOUND || mode==EMBARGO)equip(BAG_SMOKE_BALL);
        if(mode==EMBARGO)b->effect[0].embargo=4;
        PartyMon reserve=a.party.slot[1];
        fight();
        assert(seen[BE_FAINT][0]==1 && !seen[BE_SEND][0] && seen[BE_USED][1]==1);
        assert(b->phase==BATTLE_SWITCH_REQUIRED && !p->screen && !d->move);
        assert(!d->visible[0] && d->visible[1] && !strcmp(d->line[0],"Use next Pokémon?"));
        b->rng=123456; // A failed Speed roll when the active Pokémon has Speed 1.
        unsigned before=d->serial;
        for(int i=0;i<60;i++)frame((Controls){0});
        assert(d->serial==before && b->turn==1 && b->rng==123456);
        if(mode==SEND)A();
        else if(mode==FAST || mode==SLOW) {stick(0,1);assert(d->move==1);A();}
        else B();
        settle();
        assert(!memcmp(&a.party.slot[1],&reserve,sizeof(reserve)) && b->turn==1);
        assert(!seen[BE_SEND][0] && seen[BE_USED][1]==1);
        if(mode>=FAST && mode<=SMOKE) {
            fled();
            assert(seen[BE_FLED][0]==1 && !fled_by && !seen[BE_NO_ESCAPE][0]);
            if(mode==SMOKE)assert(party_item(a.party.slot)==BAG_SMOKE_BALL);
        } else {
            assert(seen[BE_NO_ESCAPE][0]==(mode!=SEND));
            picker();
            rejected(0);
            select_slot(2);
            assert(b->phase==BATTLE_CHOICE && b->index[0]==2 && d->visible[0]);
            assert(seen[BE_SEND][0]==1 && seen[BE_USED][1]==1 && b->turn==1);
        }
    }
}

static void doubles(void) {
    for(int trainer_battle=0;trainer_battle<=1;trainer_battle++) {
        // If two allies faint in a turn, refill both lanes without ever
        // offering Shift or the wild singles escape question.
        begin(trainer_battle,true,4,2,BD_SPLASH,BD_SPLASH);
        b->shift_style=true;
        for(int s=0;s<=2;s+=2) {
            b->mon[s].hp=1;
            b->mon[s].status=BS_POISON;
        }
        fight();fight();
        assert(seen[BE_FAINT][0]==1 && seen[BE_FAINT][2]==1 && b->chooser==0);
        picker();
        assert(!battle_can_choose(b,BATTLE_RUN,0));
        select_slot(3);
        assert(b->index[0]==3 && b->chooser==2);
        picker();
        assert(!battle_can_choose(b,BATTLE_RUN,0));
        rejected(3);
        select_slot(2);
        assert(b->phase==BATTLE_CHOICE && b->index[2]==2 && b->chooser==0 && b->turn==1);
        assert(seen[BE_SEND][0]==1 && seen[BE_SEND][2]==1 && !seen[BE_NO_ESCAPE][0]);

        // With no bench the other lane is still playable.
        begin(trainer_battle,true,2,2,BD_SPLASH,BD_SPLASH);
        b->mon[0].hp=1;
        b->mon[0].status=BS_BURN;
        fight();fight();
        assert(!p->screen && b->phase==BATTLE_CHOICE && b->chooser==2);
        assert(!seen[BE_SEND][0] && seen[BE_FAINT][0]==1 && !d->visible[0]);
        if(trainer_battle) {
            fight();
            assert(b->turn==2 && b->phase==BATTLE_CHOICE && b->chooser==2);
        } else {
            b->mon[2].ability=BD_RUN_AWAY;
            command(CMD_RUN);
            fled();
            assert(seen[BE_FLED][2]==1);
        }
    }

    // A trap on the far side must block the second command without
    // spending the first choice or allowing either opponent to act.
    begin(false,true,2,2,BD_SPLASH,BD_SPLASH);
    b->mon[3].ability=BD_SHADOW_TAG;
    fight();
    assert(b->chooser==2 && b->ready==1);
    unsigned rng=b->rng;
    command(CMD_RUN);settle();
    assert(b->phase==BATTLE_CHOICE && b->chooser==2 && b->ready==1 && !b->turn);
    assert(b->rng==rng && seen[BE_NO_ESCAPE][2]==1 && !seen[BE_USED][0]);
    B();
    assert(!b->chooser && !b->ready && b->rng==rng);
}

static void trainer_faint(void) {
    begin(true,false,2,1,BD_SPLASH,BD_QUICK_ATTACK);
    b->shift_style=true;
    b->mon[0].hp=1;
    fight();
    picker();
    assert(!battle_can_choose(b,BATTLE_RUN,0));
    select_slot(1);
    assert(b->phase==BATTLE_CHOICE && b->index[0]==1 && b->turn==1 && seen[BE_SEND][0]==1);
    assert(!seen[BE_FLED][0] && !seen[BE_NO_ESCAPE][0]);
}

static void move_escapes(void) {
    // Teleport escapes a wild battle, even under Mean Look. In a trainer
    // battle it is a normal mandatory switch with no passed stat stages.
    begin(false,false,2,1,BD_TELEPORT,BD_SPLASH);
    b->effect[0].trapped=true;
    b->effect[0].trapper=1;
    fight();
    fled();
    assert(fled_by==BD_TELEPORT && seen[BE_FLED][0]==1);
    begin(true,false,2,1,BD_TELEPORT,BD_SPLASH);
    b->effect[0].stage[0]=2;
    fight();
    picker();
    assert(!battle_can_choose(b,BATTLE_RUN,0));
    select_slot(1);
    assert(b->phase==BATTLE_CHOICE && b->index[0]==1 && !b->effect[0].stage[0]);
    assert(seen[BE_SEND][0]==1 && !seen[BE_FLED][0]);

    begin(false,false,2,1,BD_TELEPORT,BD_SPLASH);
    b->effect[0].ingrain=true;
    fight();
    assert(b->phase==BATTLE_CHOICE && seen[BE_FAILED][0]==1 && !seen[BE_FLED][0]);
    equip(BAG_SMOKE_BALL);
    fight();
    fled();
    assert(fled_by==BD_TELEPORT && party_item(a.party.slot)==BAG_SMOKE_BALL);

    // Roar, Whirlwind and Dragon Tail end wild fights. Trainer targets
    // are replaced automatically without opening the party selector.
    const int moves[]={BD_ROAR,BD_WHIRLWIND,BD_DRAGON_TAIL};
    for(int i=0;i<3;i++)for(int side=0;side<2;side++) {
        for(int t=0;t<2;t++) {
            begin(t,false,2,1+t,side?BD_SPLASH:moves[i],side?moves[i]:BD_SPLASH);
            b->mon[side].ability=BD_NO_GUARD;
            b->shift_style=true;
            fight();
            if(t) {
                assert(b->phase==BATTLE_CHOICE && !p->screen);
                assert(b->index[!side]==1 && b->index[side]==0 && seen[BE_SEND][!side]==1);
                assert(!seen[BE_FLED][!side]);
            } else {
                fled();
                assert(fled_by==moves[i] && seen[BE_FLED][!side]==1);
            }
        }
    }
    for(int i=0;i<4;i++) {
        begin(false,false,2,1,BD_ROAR,BD_SPLASH);
        if(i==0)b->fixed_trap=true;
        if(i==1)b->effect[1].ingrain=true;
        if(i>=2)b->mon[1].ability=BD_SUCTION_CUPS;
        if(i==3)b->mon[0].ability=BD_MOLD_BREAKER;
        fight();
        if(i==3)fled();
        else assert(b->phase==BATTLE_CHOICE && b->index[0]==0 && !seen[BE_FLED][1]);
    }
}

// DoublesReplaceFainted fills all vacancies before DoublesEntrances
// applies Spikes in speed order. A hazard KO starts a fresh round of picks.
static void hazards(void) {
    for(int mode=0;mode<3;mode++) {
        begin(mode==1,true,5,2,BD_SPLASH,BD_SPLASH);
        b->team[0].spikes=1;
        if(mode==1)b->trick_room=4;
        for(int i=0;i<2;i++) {
            b->mon[2*i].hp=1;
            b->mon[2*i].status=BS_POISON;
            BattleMon m;
            party_read(a.party.slot+2+i,&m);
            m.spe=i?300:30;
            if(!i && mode==2)m.hp=1;
            party_write(a.party.slot+2+i,&m);
        }
        fight();fight();
        picker();
        BattleMon before,after;
        party_read(a.party.slot+2,&before);
        select_slot(2);
        picker();
        party_read(a.party.slot+2,&after);
        assert(b->chooser==2 && before.hp==after.hp && first_spike<0);
        select_slot(3);
        assert(first_spike==(mode==1?0:2));
        assert(seen[BE_SEND][0]==1 && seen[BE_SEND][2]==1);
        party_read(a.party.slot+2,&after);
        assert(after.hp<before.hp);
        if(mode==2) {
            picker();
            assert(!after.hp && b->chooser==0 && !battle_can_choose(b,BATTLE_RUN,0));
            select_slot(4);
            assert(b->index[0]==4 && seen[BE_SEND][0]==2);
        }
        assert(b->phase==BATTLE_CHOICE && b->index[2]==3 && b->turn==1);
    }
}

static void item(int id,int pos) {
    assert(bag_add(&a.bag,id,BAG_STACK_MAX+1));
    command(CMD_BAG);
    int pocket=bag_item(id)->pocket;
    for(int i=0;i<BAG_POCKETS && p->pocket!=pocket;i++)stick(1,0);
    assert(p->pocket==pocket && p->screen==PACK_LIST);
    if(!p->row[pocket])stick(0,1);
    assert(p->row[pocket]==1 && pack_item(p)==id);
    A();A();
    if(pos>=0) {
        assert(p->screen==PACK_USE && !p->notice);
        for(int i=0;i<PARTY_CAPACITY && p->mon!=pos;i++)stick(0,1);
        assert(p->mon==pos);
        A();
    }
    settle();
}
static void doll(void) {
    for(int fixed=0;fixed<2;fixed++) {
        begin(false,false,2,1,BD_SPLASH,BD_SPLASH);
        b->fixed_trap=fixed;
        b->effect[0].embargo=4;
        b->effect[0].ingrain=true;
        b->mon[1].ability=BD_SHADOW_TAG;
        command(CMD_RUN);settle();
        assert(seen[BE_NO_ESCAPE][0]==1 && !b->turn);
        item(BAG_POKE_DOLL,-1);
        fled();
        assert(!seen[BE_USED][1] && seen[BE_FLED][0]==1 && doll_text);
        assert(bag_quantity(&a.bag,BAG_POKE_DOLL)==BAG_STACK_MAX);
    }
    begin(true,false,2,1,BD_SPLASH,BD_SPLASH);
    item(BAG_POKE_DOLL,-1);
    assert(p->notice && b->phase==BATTLE_CHOICE && !b->turn);
    assert(bag_quantity(&a.bag,BAG_POKE_DOLL)==BAG_STACK_MAX+1);
}
static void delayed_run(void) {
    // A failed attempt commits only that position. B cannot undo the roll
    // and the partner can choose a move or try an independent escape.
    for(int retry=0;retry<2;retry++) {
        begin(false,true,2,2,BD_SPLASH,BD_SPLASH);
        b->mon[0].spe=1;
        b->mon[1].spe=999;
        b->rng=123456;
        unsigned pp=b->mon[0].pp[0];
        command(CMD_RUN);settle();
        assert(b->phase==BATTLE_CHOICE && b->chooser==2 && b->ready==1 && !b->turn);
        assert(seen[BE_NO_ESCAPE][0]==1 && !seen[BE_USED][1] && !seen[BE_USED][3]);
        unsigned rng=b->rng;
        B();
        assert(b->chooser==2 && b->ready==1 && b->rng==rng);
        if(retry) {
            b->mon[2].ability=BD_RUN_AWAY;
            command(CMD_RUN);
            fled();
            assert(seen[BE_FLED][2]==1 && !seen[BE_USED][1] && !seen[BE_USED][3]);
        } else {
            fight();
            assert(b->turn==1 && seen[BE_USED][2]==1 && seen[BE_USED][1]==1 && seen[BE_USED][3]==1);
        }
        assert(!seen[BE_USED][0] && b->mon[0].pp[0]==pp && seen[BE_NO_ESCAPE][0]==1);
    }
    // A pending attack or Mega choice does not execute on a successful exit.
    for(int by_item=0;by_item<2;by_item++) {
        begin(false,true,2,2,BD_SPLASH,BD_SPLASH);
        equip(BAG_BLASTOISINITE);
        b->mega_key[0]=true;
        b->mon[2].ability=BD_RUN_AWAY;
        frame((Controls){.reset=true});
        assert(d->mega);
        fight();
        assert(b->chooser==2 && b->choice[0].mega);
        if(by_item)item(BAG_POKE_DOLL,-1);
        else command(CMD_RUN);
        fled();
        assert(!seen[BE_MEGA][0] && !b->mega_used[0] && !seen[BE_USED][0] && !seen[BE_USED][1]);
        if(by_item)assert(doll_text && bag_quantity(&a.bag,BAG_POKE_DOLL)==BAG_STACK_MAX);
    }
}
static void committed(void) {
    // The GBC menu commits a switch or Bag use before the second command.
    // Preserve those decisions even though this engine queues both choices.
    for(int swapping=0;swapping<=1;swapping++)for(int by_item=0;by_item<=1;by_item++) {
        begin(false,true,3,2,BD_SPLASH,BD_SPLASH);
        b->mon[2].ability=BD_RUN_AWAY;
        if(swapping) {
            command(CMD_TEAM);
            select_slot(2);
        } else {
            b->mon[0].hp=1;
            BattleMon m;
            party_read(a.party.slot,&m);
            m.hp=1;
            party_write(a.party.slot,&m);
            item(BAG_POTION,0);
        }
        assert(b->chooser==2 && b->ready==1);
        if(by_item)item(BAG_POKE_DOLL,-1);
        else command(CMD_RUN);
        fled();
        assert(!seen[BE_USED][1] && !seen[BE_USED][3]);
        if(swapping)assert(seen[BE_RECALL][0]==1 && seen[BE_SEND][0]==1 && b->index[0]==2);
        else {
            BattleMon m;
            party_read(a.party.slot,&m);
            assert(m.hp==21 && bag_quantity(&a.bag,BAG_POTION)==BAG_STACK_MAX);
        }
    }
    // A first-slot Master Ball against the sole remaining opponent ends
    // the battle before the second-slot escape.
    begin(false,true,2,2,BD_SWIFT,BD_SPLASH);
    b->mon[1].hp=1;
    fight();fight();
    assert(b->phase==BATTLE_CHOICE && b->mon[3].hp && !b->mon[1].hp);
    b->mon[2].ability=BD_RUN_AWAY;
    item(BAG_MASTER_BALL,-1);
    if(b->phase==BATTLE_CHOICE) {
        assert(b->chooser==2);
        command(CMD_RUN);settle();
    }
    assert(b->result==BATTLE_CAUGHT && a.party.count==3 && !seen[BE_FLED][2]);
    assert(party_species(a.party.slot+2)==BD_LAPRAS && bag_quantity(&a.bag,BAG_MASTER_BALL)==BAG_STACK_MAX);
}

static void trainer_refusal(void) {
    for(int doubles=0;doubles<=1;doubles++) {
        begin(true,doubles,2,2,BD_SPLASH,BD_SPLASH);
        if(doubles)fight();
        unsigned rng=b->rng,chooser=b->chooser,ready=b->ready;
        assert(!battle_can_choose(b,BATTLE_RUN,0));
        command(CMD_RUN);
        assert(b->event.kind==BE_NO_ESCAPE && strstr(d->line[1],"trainer battle"));
        settle();
        assert(b->phase==BATTLE_CHOICE && b->rng==rng && !b->turn && !b->escapes);
        assert(b->chooser==chooser && b->ready==ready && !seen[BE_USED][1]);
        fight();
        assert(seen[BE_USED][0]==1 && seen[BE_USED][2]==(unsigned)doubles);
    }
}

static void terminal(void) {
    // No replacement question when the whole party is out, or when the
    // last opposing Pokémon faints alongside the lead.
    for(int reserve=0;reserve<2;reserve++) {
        begin(false,false,1+reserve,1,BD_SPLASH,BD_SPLASH);
        b->mon[0].hp=b->mon[1].hp=1;
        b->weather=BW_SAND;
        b->weather_turns=2;
        fight();
        assert(b->phase==BATTLE_DONE && !p->screen && !seen[BE_SEND][0]);
        assert(seen[BE_FAINT][0]==1 && seen[BE_FAINT][1]==1);
        assert(b->result==(reserve?BATTLE_WON:BATTLE_LOST));
    }

    // A living pivot never gets the wild KO question. Sending a wounded
    // reserve into Spikes can then generate that question for a real KO.
    begin(false,false,3,1,BD_U_TURN,BD_SPLASH);
    b->team[0].spikes=1;
    BattleMon m;
    party_read(a.party.slot+1,&m);
    m.hp=1;
    party_write(a.party.slot+1,&m);
    fight();
    picker();
    assert(!battle_can_choose(b,BATTLE_RUN,0));
    select_slot(1);
    assert(seen[BE_FAINT][0]==1 && seen[BE_SEND][0]==1);
    assert(!p->screen && b->phase==BATTLE_SWITCH_REQUIRED && battle_can_choose(b,BATTLE_RUN,0));
    A();
    picker();
    select_slot(2);
    assert(b->index[0]==2 && b->phase==BATTLE_CHOICE && b->turn==1);
}
static void second_failure(void) {
    for(int first_failed=0;first_failed<2;first_failed++) {
        begin(false,true,2,2,BD_SPLASH,BD_SPLASH);
        b->mon[0].spe=b->mon[2].spe=1;
        b->mon[1].spe=b->mon[3].spe=999;
        if(first_failed) {
            b->rng=123456;
            command(CMD_RUN);settle();
        } else fight();
        assert(b->chooser==2 && b->ready==1);
        b->rng=123456;
        command(CMD_RUN);settle();
        assert(b->turn==1 && b->phase==BATTLE_CHOICE && b->chooser==0);
        assert(seen[BE_NO_ESCAPE][2]==1 && seen[BE_NO_ESCAPE][0]==(unsigned)first_failed);
        assert(seen[BE_USED][0]==!first_failed && !seen[BE_USED][2]);
        assert(seen[BE_USED][1]==1 && seen[BE_USED][3]==1);
        assert(b->escapes==1+first_failed);
    }
}

// DoTeleport only excludes explicitly trapped wild battle types. A
// wild Mega is free to leave until its defeat moves to the catch prompt.
static void mega_escapes(void) {
    const int command_moves[]={BD_TELEPORT,BD_ROAR,BD_SPLASH};
    for(int i=0;i<3;i++) {
        launch(false,false,2,1,command_moves[i],BD_SPLASH,true);
        assert(b->phase==BATTLE_CHOICE && b->wild_mega && b->mega_used[1]);
        if(i==2) {
            b->mon[0].ability=BD_RUN_AWAY;
            command(CMD_RUN);settle();
        } else fight();
        fled();
        assert(fled_by==(i==2?0:command_moves[i]));
    }
}

int main(void) {
    start_game(&g);
    after_faint();
    doubles();
    trainer_faint();
    move_escapes();
    hazards();
    doll();
    delayed_run();
    committed();
    trainer_refusal();
    terminal();
    second_failure();
    mega_escapes();
    adventure_free(&a);
    printf("Wild escapes, faint choices and forced switches passed in %u battles and %u controller frames.\n",fights,frames);
}
