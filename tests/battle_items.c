// Exercise the real battle Bag through adventure_update. Every split
// starts with an untouched stack of 99 before the one the player picks.
#include "save.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Adventure a;
static Game g;
static Battle *const b=&a.duel.battle;
static Pack *const p=&a.pack;
static Party enemy;
static Trainer trainer;
static struct {
    unsigned serial,throws,shakes,blocked,warning,escaped,caught;
    bool deflect,hit;
    uint16_t ball;
} logbook;
static unsigned frames;

static void frame(Controls c) {
    adventure_update(&a,&g,c,1.f/30);
    frames++;
    if(a.mode!=PLAY_BATTLE || b->phase!=BATTLE_EVENT)return;
    BattleEvent e=b->event;
    if(e.kind==BE_THROW && a.duel.sfx==SFX_DAMAGE)logbook.hit=true;
    if(logbook.serial==a.duel.serial)return;
    logbook.serial=a.duel.serial;
    if(e.kind==BE_THROW) {
        logbook.throws++;
        logbook.ball=e.item;
        logbook.deflect=duel_deflect(&a.duel);
    }
    if(e.kind==BE_SHAKE)logbook.shakes++;
    if(e.kind==BE_CAUGHT)logbook.caught++;
    if(e.kind==BE_BREAK_FREE)logbook.escaped++;
    if(e.kind==BE_FIELD && e.message) {
        if(strstr(e.message,"blocked the Ball"))logbook.blocked++;
        if(strstr(e.message,"thief"))logbook.warning++;
    }
}
static void A(void) {frame((Controls){.action=true});}
static void B(void) {frame((Controls){.cancel=true});}
static void stick(int x,int y) {
    frame((Controls){.right=x,.up=-y});
    frame((Controls){0});
}
static void drain(void) {
    for(int i=0;i<3200 && a.mode==PLAY_BATTLE;i++) {
        if(b->phase==BATTLE_CHOICE && !a.duel.ordering)return;
        frame((Controls){.action=duel_prompt(&a.duel)});
    }
    assert(a.mode!=PLAY_BATTLE);
}
static void command(unsigned which) {
    assert(a.mode==PLAY_BATTLE && b->phase==BATTLE_CHOICE && !p->screen);
    for(int i=0;i<CMD_COUNT && a.duel.command!=which;i++)stick(0,1);
    assert(a.duel.command==which);
    A();
}
static void highlight(uint16_t id,int row) {
    if(!p->screen)command(CMD_BAG);
    assert(p->screen==PACK_LIST && !p->notice);
    int pocket=bag_item(id)->pocket;
    for(int i=0;i<BAG_POCKETS && p->pocket!=pocket;i++)stick(1,0);
    assert(p->pocket==pocket && row<bag_count(&a.bag,pocket));
    for(int i=0;i<bag_count(&a.bag,pocket) && p->row[pocket]!=row;i++)stick(0,1);
    assert(p->row[pocket]==row && pack_item(p)==id);
    A();
    assert(p->screen==PACK_ACTION && !p->notice);
}
static void use(uint16_t id,int row,int target) {
    highlight(id,row);
    A();
    if(target<0)return;
    assert(p->screen==PACK_USE && !p->notice);
    for(int i=0;i<a.party.count && p->mon!=target;i++)stick(0,1);
    assert(p->mon==target);
    A();
}
static BattleMon member(int slot) {
    BattleMon m;
    party_read(&a.party.slot[slot],&m);
    return m;
}
static void reset(int count) {
    adventure_free(&a);
    field_reset(&g);
    adventure_init(&a,&g,89);
    adventure_quick(&a,&g);
    a.menu.skip_nicknames=true;
    party_init(&a.party);
    bag_init(&a.bag);
    memset(&logbook,0,sizeof(logbook));
    for(int i=0;i<count;i++) {
        PartyMon m;
        assert(party_generate(&m,i?BD_SNORLAX:BD_BLASTOISE,i?28:48,755+i));
        party_set_item(&m,BAG_NONE);
        party_owner(&m,a.name,a.trainer,a.female,1,1);
        assert(party_add(&a.party,&m));
    }
    assert(save_allowed(&a,&g));
}
static void split(uint16_t id,int n) {
    assert(bag_add(&a.bag,id,BAG_STACK_MAX+n));
}
static void check_split(uint16_t id,int left) {
    int pocket=bag_item(id)->pocket;
    assert(bag_count(&a.bag,pocket)==(left?2:1));
    assert(bag_id(&a.bag,pocket,0)==id && bag_stack(&a.bag,pocket,0)==BAG_STACK_MAX);
    assert(!left || (bag_id(&a.bag,pocket,1)==id && bag_stack(&a.bag,pocket,1)==left));
}
enum { WILD, TRAINER, TOURNAMENT, SAFARI, MEGA };
static void begin(int kind,bool doubles) {
    party_init(&enemy);
    for(int i=0;i<=doubles;i++) {
        PartyMon raw;
        assert(party_generate(&raw,kind==MEGA?BD_BLASTOISE:BD_MAGIKARP,6,121+i));
        BattleMon m;
        party_read(&raw,&m);
        for(int j=0;j<4;j++)m.move[j]=m.pp[j]=0;
        m.move[0]=BD_SPLASH;
        m.pp[0]=bd_move(BD_SPLASH)->pp;
        m.item=kind==MEGA?BAG_BLASTOISINITE:BAG_NONE;
        party_write(&raw,&m);
        assert(party_add(&enemy,&raw));
    }
    if(kind==TRAINER || kind==TOURNAMENT) {
        trainer=*trainer_at(0);
        trainer.tournament=kind==TOURNAMENT;
        trainer.doubles=doubles;
        trainer.count=enemy.count;
        trainer.items[0]=trainer.items[1]=0;
        assert(duel_trainer(&a.duel,p,&g,a.name,&trainer,&enemy,54));
    } else if(kind==SAFARI)
        assert(duel_safari(&a.duel,p,&g,a.name,enemy.slot,54));
    else assert(duel_wild_pair(&a.duel,p,&g,a.name,enemy.slot,doubles?enemy.slot+1:NULL,54));
    progression_prepare(&a);
    b->wild_mega=kind==MEGA;
    a.mode=PLAY_BATTLE;
    drain();
    assert(b->phase==BATTLE_CHOICE && !save_allowed(&a,&g));
}

static void blocked(uint16_t id,bool doubles) {
    reset(PARTY_CAPACITY);
    split(id,3);
    begin(TRAINER,doubles);
    assert(!b->allow_box && !battle_can_target(b,BATTLE_BALL,0,-1,id,false));
    Bag intact=a.bag;
    unsigned turn=b->turn;
    highlight(id,1);
    B(); B();
    assert(!p->screen && !memcmp(&intact,&a.bag,sizeof(intact)));
    use(id,1,-1);
    if(doubles) {
        assert(!p->screen && b->chooser==2 && !memcmp(&intact,&a.bag,sizeof(intact)));
        B();
        assert(!b->ready && !b->chooser && !memcmp(&intact,&a.bag,sizeof(intact)));
        use(id,1,-1);
        use(id,0,-1);
        assert(p->notice && !memcmp(&intact,&a.bag,sizeof(intact)));
        A(); B(); B();
        command(CMD_FIGHT);
        A();
        if(a.duel.aiming)A();
    }
    assert(!p->screen);
    drain();
    assert(b->phase==BATTLE_CHOICE && b->result==BATTLE_ONGOING && b->turn==turn+1);
    assert(logbook.throws==1 && logbook.ball==id && logbook.deflect && logbook.hit);
    assert(logbook.blocked==1 && logbook.warning==1);
    assert(!logbook.caught && !logbook.escaped && !logbook.shakes && !b->critical_capture);
    assert(a.duel.visible[1] && (!doubles || a.duel.visible[3]) && !b->boxed);
    check_split(id,2);
}

static void medicine(const BagItem *it) {
    uint16_t id=it->id;
    reset(2);
    split(id,3);
    bool revive=it->effect==BAG_FX_REVIVE || it->effect==BAG_FX_REVIVAL_HERB;
    int target=revive?1:0;
    BattleMon m=member(target);
    int hp=m.max_hp;
    switch(it->effect) {
    case BAG_FX_STATUS_HEALING:case BAG_FX_HEAL_POWDER:
        m.status=it->manual==255?BS_BURN:it->manual==136?BS_POISON:it->manual==7?3:it->manual;
        break;
    case BAG_FX_FULL_RESTORE:m.status=BS_BURN;m.hp=1;break;
    case BAG_FX_RESTORE_PP:
        assert(m.move[1]);m.pp[1]=0;
        if(!bag_pp_target(id))m.pp[0]=0;
        break;
    case BAG_FX_REVIVE:case BAG_FX_REVIVAL_HERB:
        m.hp=0;
        if(id==BAG_REVIVE)hp/=2;
        break;
    case BAG_FX_BITTER_BERRY:case BAG_FX_NO:break;
    default: {
        m.hp=1;
        int heal=id==BAG_SITRUS_BERRY?hp/4:it->manual?it->manual:hp/2;
        if(heal+1<hp)hp=heal+1;
        break;
    }
    }
    party_write(&a.party.slot[target],&m);
    begin(WILD,false);
    if(it->effect==BAG_FX_BITTER_BERRY) {
        b->effect[0].confused=true;
        b->effect[0].embargo=3;
    }
    use(id,1,target);
    if(id==BAG_EGGANT_BERRY) { // NoEffect in engine/items/item_effects.asm.
        assert(p->notice && b->phase==BATTLE_CHOICE);
        check_split(id,3);
        return;
    }
    if(bag_pp_target(id)) {
        assert(p->screen==PACK_PP);
        stick(0,1); A();
    }
    assert(!p->screen);
    drain();
    assert(b->phase==BATTLE_CHOICE && !b->effect[0].confused);
    check_split(id,2);
    BattleMon after=member(target);
    assert(!after.status && after.hp==hp);
    if(!target)assert(b->mon[0].hp==hp && !b->mon[0].status);
    if(it->effect==BAG_FX_RESTORE_PP)for(int k=0;k<4;k++) {
        int limit=party_pp_max(&a.party.slot[target],k);
        int restored=(id==BAG_MAX_ETHER || id==BAG_MAX_ELIXIR || limit<10)?limit:10;
        int want=m.pp[k]?m.pp[k]:restored;
        assert(after.pp[k]==want && b->mon[0].pp[k]==want);
    }
}

static void battle_effect(uint16_t id) {
    reset(1);
    split(id,3);
    begin(WILD,false);
    use(id,1,-1);
    assert(!p->screen);
    drain();
    check_split(id,2);
    if(id==BAG_POKE_DOLL)assert(b->result==BATTLE_FLED && a.mode==PLAY_FIELD);
    else if(id==BAG_GUARD_SPEC)assert(b->team[0].mist==4);
    else if(id==BAG_DIRE_HIT)assert(b->effect[0].focus);
    else {
        const uint16_t stats[]={BAG_X_ATTACK,BAG_X_DEFEND,BAG_X_SPEED,BAG_X_SP_ATK,
                                BAG_X_SP_DEF,BAG_X_ACCURACY,BAG_X_EVADE};
        for(int i=0;i<7;i++)assert(b->effect[0].stage[i]==(id==stats[i]?2:0));
    }
}

static void catalog(void) {
    unsigned balls=0,targets=0,direct=0;
    for(unsigned i=0;i<bag_num_items();i++) {
        const BagItem *it=bag_at(i);
        if(!it->battle_menu)continue;
        if(it->pocket==BAG_BALLS) {blocked(it->id,false);balls++;}
        else if(it->battle_menu==5) {medicine(it);targets++;}
        else {battle_effect(it->id);direct++;}
    }
    assert(balls==40 && targets==50 && direct==10);
    printf("Battle Bag through controller input: %u Balls, %u targeted items and %u direct actions.\n",
           balls,targets,direct);
}

static void refuse(int mode,bool doubles,uint16_t id,int target) {
    reset(doubles?2:PARTY_CAPACITY);
    split(id,3);
    begin(mode,doubles);
    Bag keep=a.bag;
    Party party=a.party;
    uint32_t rng=b->rng;
    use(id,1,target);
    assert(p->notice && b->phase==BATTLE_CHOICE && !b->ready && !logbook.throws);
    assert(!memcmp(&keep,&a.bag,sizeof(keep)) && !memcmp(&party,&a.party,sizeof(party)));
    assert(rng==b->rng);
}

static void throws(void) {
    refuse(WILD,false,BAG_MASTER_BALL,-1); // full party, no box space
    refuse(WILD,true,BAG_MASTER_BALL,-1);  // two wild targets
    refuse(TOURNAMENT,true,BAG_MASTER_BALL,-1);
    refuse(TOURNAMENT,false,BAG_GUARD_SPEC,-1);
    refuse(TRAINER,false,BAG_POKE_DOLL,-1);
    refuse(WILD,false,BAG_RARE_CANDY,-1);
    refuse(WILD,false,BAG_POTION,0);
    refuse(WILD,false,BAG_REVIVE,1);
    blocked(BAG_MASTER_BALL,true);
    for(int full=0;full<=1;full++) {
        reset(full?PARTY_CAPACITY:1);
        split(BAG_SAFARI_BALL,2);
        begin(SAFARI,false);
        assert(!battle_choose_item(b,BAG_SAFARI_BALL,1,0,-1));
        command(0);
        assert(logbook.throws==1u-full && b->safari.balls==SAFARI_BALLS-1+full);
        check_split(BAG_SAFARI_BALL,2);
    }
    reset(1);
    split(BAG_POKE_BALL,2);
    begin(WILD,false);
    use(BAG_POKE_BALL,1,-1);
    drain();
    assert(logbook.throws==1 && !logbook.deflect && logbook.escaped && !logbook.caught);
    check_split(BAG_POKE_BALL,1);
    // The wild Mega bats the first throw away, before checking storage.
    // Once defeated, it can be caught directly from the shortened menu.
    reset(PARTY_CAPACITY);
    BattleMon lead=member(0);
    lead.move[0]=BD_SWIFT;
    lead.pp[0]=bd_move(BD_SWIFT)->pp;
    party_write(a.party.slot,&lead);
    split(BAG_POKE_BALL,2);
    begin(MEGA,false);
    assert(!b->allow_box && !b->boss_weakened && b->mon[1].species==BD_BLASTOISE_MEGA);
    use(BAG_POKE_BALL,1,-1);
    drain();
    assert(logbook.throws==1 && logbook.deflect && !logbook.blocked && a.duel.visible[1]);
    check_split(BAG_POKE_BALL,1);
    command(CMD_FIGHT); A(); drain();
    assert(b->boss_weakened && a.duel.command==CMD_BAG);
    use(BAG_POKE_BALL,1,-1);
    assert(p->notice && logbook.throws==1);
    check_split(BAG_POKE_BALL,1);
    A(); B();
    b->allow_box=true;
    use(BAG_POKE_BALL,1,-1);
    assert(logbook.throws==2 && !logbook.deflect);
    drain();
    assert(b->result==BATTLE_CAUGHT && b->boxed && logbook.caught==1);
    check_split(BAG_POKE_BALL,0);
}

static void wound(int slot) {
    BattleMon m=member(slot);
    m.hp-=30;
    party_write(&a.party.slot[slot],&m);
}
static void pairs(void) {
    for(int same=1;same<=2;same++) {
        reset(2);
        split(BAG_POTION,same);
        wound(0);wound(1);
        begin(WILD,true);
        Bag keep=a.bag;
        Party party=a.party;
        uint32_t rng=b->rng;
        use(BAG_POTION,1,0);
        assert(!p->screen && b->chooser==2 && b->ready==1);
        B();
        assert(!b->chooser && !b->ready && b->rng==rng);
        assert(!memcmp(&keep,&a.bag,sizeof(keep)) && !memcmp(&party,&a.party,sizeof(party)));
        use(BAG_POTION,1,0);
        use(BAG_POTION,1,1);
        if(same==1) {
            // Only one unit in this row. Choose the other stack explicitly.
            assert(p->notice && !memcmp(&keep,&a.bag,sizeof(keep)));
            A(); B();
            use(BAG_POTION,0,1);
        }
        assert(!p->screen);
        drain();
        assert(bag_count(&a.bag,BAG_MEDICINE)==1);
        assert(bag_stack(&a.bag,BAG_MEDICINE,0)==BAG_STACK_MAX+same-2);
        for(int i=0;i<2;i++)assert(member(i).hp==member(i).max_hp-10);
    }
    for(int j=0;j<2;j++) {
        reset(2);
        wound(1);
        a.party.slot[0].bytes[PM_STATUS]=BS_POISON;
        // [1 Antidote, 99 Potions, 2 Potions, 99 Potions]. When the
        // Antidote goes first, the selected 2 move from row 2 to row 1.
        assert(bag_add(&a.bag,BAG_ANTIDOTE,1));
        split(BAG_POTION,BAG_STACK_MAX+2);
        assert(bag_move(&a.bag,BAG_MEDICINE,3,2));
        begin(WILD,true);
        assert(b->mon[0].spe>b->mon[2].spe);
        if(!j) {use(BAG_ANTIDOTE,0,0);use(BAG_POTION,2,1);}
        else {use(BAG_POTION,2,1);use(BAG_ANTIDOTE,0,0);}
        drain();
        assert(!member(0).status && member(1).hp==member(1).max_hp-10);
        assert(bag_count(&a.bag,BAG_MEDICINE)==3);
        for(int row=0;row<3;row++)
            assert(bag_stack(&a.bag,BAG_MEDICINE,row)==(row==1?1:BAG_STACK_MAX));
    }
    // DoublesChooseAction commits the first slot's Potion before
    // the second slot can escape. The stack can still be undone above.
    reset(2);
    split(BAG_POTION,3);
    wound(0);
    begin(WILD,true);
    use(BAG_POTION,1,0);
    command(CMD_RUN);drain();
    assert(b->result==BATTLE_FLED && member(0).hp==member(0).max_hp-10);
    check_split(BAG_POTION,2);
}

static void rollback(void) {
    reset(1);
    split(BAG_ETHER,2);
    begin(WILD,false);
    Party party=a.party;
    Bag before=a.bag;
    use(BAG_ETHER,1,0);
    assert(p->screen==PACK_PP);
    stick(0,1); A();
    assert(p->notice && p->screen==PACK_PP);
    A(); B(); B(); B();
    assert(!p->screen && b->phase==BATTLE_CHOICE && !b->ready);
    assert(!memcmp(&before,&a.bag,sizeof(before)) && !memcmp(&party,&a.party,sizeof(party)));

    // Empty the last row, then reopen at Balls and page back. Clamp to
    // the adjacent remaining stack before interpreting another up/down.
    reset(1);
    split(BAG_ANTIDOTE,2);
    assert(bag_add(&a.bag,BAG_POTION,1) && bag_add(&a.bag,BAG_POKE_BALL,1));
    wound(0);
    begin(WILD,false);
    use(BAG_POTION,2,0);drain();
    command(CMD_BAG);
    assert(p->pocket==BAG_BALLS);
    for(int i=BAG_BALLS;i<BAG_MEDICINE;i++)stick(1,0);
    assert(p->pocket==BAG_MEDICINE && p->row[BAG_MEDICINE]==1 && pack_item(p)==BAG_ANTIDOTE);
    stick(0,1);
    assert(!p->row[BAG_MEDICINE]);
    B();

    // Only the battle copy is confused. Its normally unusable Full
    // Heal still comes from the selected stack, once.
    reset(1);
    split(BAG_FULL_HEAL,2);
    begin(WILD,false);
    b->effect[0].confused=true;
    use(BAG_FULL_HEAL,1,0);
    drain();
    assert(!b->effect[0].confused);
    check_split(BAG_FULL_HEAL,1);

    // Both commands are legal on selection. The faster position's
    // Full Restore makes the partner's Potion unnecessary at execution.
    reset(2);
    wound(0);
    split(BAG_POTION,3);
    assert(bag_add(&a.bag,BAG_FULL_RESTORE,1));
    begin(WILD,true);
    use(BAG_FULL_RESTORE,2,0);
    use(BAG_POTION,1,0);
    assert(!p->screen);
    drain();
    assert(member(0).hp==member(0).max_hp);
    check_split(BAG_POTION,3);

    // Once one of two wild opponents faints, a successful catch ends
    // the turn before the second position can spend its pending Potion.
    reset(2);
    wound(1);
    split(BAG_MASTER_BALL,2);
    split(BAG_POTION,2);
    BattleMon lead=member(0);
    lead.move[0]=BD_TACKLE;
    lead.pp[0]=bd_move(BD_TACKLE)->pp;
    party_write(a.party.slot,&lead);
    BattleMon ally=member(1);
    ally.move[0]=BD_SPLASH;
    ally.pp[0]=bd_move(BD_SPLASH)->pp;
    party_write(a.party.slot+1,&ally);
    begin(WILD,true);
    command(CMD_FIGHT); A(); A();
    assert(b->chooser==2);
    command(CMD_FIGHT); A(); if(a.duel.aiming)A();
    drain();
    assert((!b->mon[1].hp)!=(!b->mon[3].hp));
    use(BAG_MASTER_BALL,1,-1);
    assert(!p->screen && b->chooser==2);
    B();
    check_split(BAG_MASTER_BALL,2);
    use(BAG_MASTER_BALL,1,-1);
    use(BAG_POTION,1,1);
    drain();
    assert(b->result==BATTLE_CAUGHT && logbook.caught==1);
    check_split(BAG_MASTER_BALL,1);
    check_split(BAG_POTION,2);
}

// The normal save codec, backed by private RAM. Fail the second sector
// write once to exercise recovery before the new generation commits.
static uint8_t flash[SAVE_STORAGE];
static int writes;
static bool read_flash(void *dest,unsigned offset,unsigned size) {
    assert(offset+size<=sizeof(flash));
    memcpy(dest,flash+offset,size);
    return true;
}
static bool write_flash(const void *src,unsigned offset) {
    assert(offset+SAVE_SECTOR<=sizeof(flash));
    if(!writes)return false;
    writes--;
    memcpy(flash+offset,src,SAVE_SECTOR);
    return true;
}
static const SaveDevice device={read_flash,write_flash};

static void persistence(void) {
    reset(1);
    wound(0);
    split(BAG_POTION,3);
    split(BAG_MASTER_BALL,1);
    assert(boxes_store(&a.boxes,a.party.slot));
    memset(flash,255,sizeof(flash));
    SaveInfo save=save_probe(&device);
    writes=8;
    assert(save_store(&device,&save,&a,&g,-1)==SAVE_VALID);
    Bag original=a.bag;
    begin(WILD,false);
    use(BAG_POTION,1,0);
    drain();
    assert(member(0).hp==member(0).max_hp-10);
    check_split(BAG_POTION,2);
    int remaining=writes;
    assert(save_store(&device,&save,&a,&g,-1)==SAVE_UNSAFE && writes==remaining);
    use(BAG_MASTER_BALL,1,-1);
    drain();
    assert(logbook.throws==1 && logbook.caught && b->result==BATTLE_CAUGHT);
    for(int i=0;i<300 && a.mode==PLAY_GROWTH;i++)B();
    assert(a.mode==PLAY_FIELD && a.party.count==2 && save_allowed(&a,&g));
    check_split(BAG_MASTER_BALL,0);
    check_split(BAG_POTION,2);
    assert((a.party.slot[1].bytes[PM_CAUGHT_BALL]&63)==((BAG_MASTER_BALL+1)&63));
    Bag played=a.bag;
    writes=1;
    assert(save_store(&device,&save,&a,&g,-1)==SAVE_FAILED);
    assert(!memcmp(&played,&a.bag,sizeof(played)));
    save=save_probe(&device);
    assert(save.status==SAVE_VALID && save.generation==1);
    Adventure loaded={0};
    Game loaded_game;
    field_reset(&loaded_game);
    assert(save_resume(&device,&save,&loaded,&loaded_game,-1)==SAVE_VALID);
    assert(loaded.party.count==1 && !memcmp(&original,&loaded.bag,sizeof(original)));
    writes=8;
    assert(save_store(&device,&save,&a,&g,-1)==SAVE_VALID);
    save=save_probe(&device);
    assert(save.status==SAVE_VALID && save.generation==2);
    assert(save_resume(&device,&save,&loaded,&loaded_game,-1)==SAVE_VALID);
    assert(loaded.party.count==2 && !memcmp(&played,&loaded.bag,sizeof(played)));
    assert(!memcmp(&a.party.slot[0],&loaded.party.slot[0],sizeof(PartyMon)));
    assert(!memcmp(&a.party.slot[1],&loaded.party.slot[1],sizeof(PartyMon)));
    adventure_free(&loaded);
}

static void fight(int slot) {
    command(CMD_FIGHT);
    assert(a.duel.choosing);
    for(int i=0;i<slot;i++)stick(0,1);
    assert(a.duel.move==slot);
    A();
    drain();
}
static void check_returns(const Adventure *who,int full) {
    assert(party_item(who->party.slot)==BAG_CHARCOAL);
    assert(!bag_quantity(&who->bag,BAG_CHARCOAL) && !bag_pc_quantity(&who->bag,BAG_CHARCOAL));
    assert(bag_quantity(&who->bag,BAG_HARD_STONE)==(full==0));
    assert(bag_pc_quantity(&who->bag,BAG_HARD_STONE)==(full==1));
    assert(who->unclaimed_count==(full==2));
    if(full==2)assert(who->unclaimed[0]==BAG_HARD_STONE);
}
// Fling the original item, steal another and lend it back via Trick.
// The live loan re-equips first. Preserve the consumed item through the
// field, cartridge save and reload, even when both stores were full.
static void held_returns(void) {
    for(int full=0;full<=2;full++) {
        reset(1);
        BattleMon m=member(0);
        const int moves[]={BD_FLING,BD_THIEF,BD_TRICK,BD_SWIFT};
        for(int i=0;i<4;i++) {
            m.move[i]=moves[i];
            m.pp[i]=bd_move(moves[i])->pp;
        }
        m.item=BAG_HARD_STONE;
        party_write(a.party.slot,&m);
        if(full)assert(bag_add(&a.bag,BAG_WISE_GLASSES,192*BAG_STACK_MAX));
        if(full==2)assert(bag_pc_add(&a.bag,BAG_WISE_GLASSES,100*BAG_STACK_MAX));
        begin(TRAINER,false);
        // Let the low-level trainer fixture survive until the last hit.
        b->mon[0].atk=1;
        b->mon[1].def=999;
        b->mon[1].item=BAG_CHARCOAL;
        party_set_item(enemy.slot,BAG_CHARCOAL);
        fight(0);
        assert(!party_item(a.party.slot) && party_item(enemy.slot)==BAG_CHARCOAL);
        fight(1);
        assert(party_item(a.party.slot)==BAG_CHARCOAL && !party_item(enemy.slot));
        fight(2);
        assert(!party_item(a.party.slot) && party_item(enemy.slot)==BAG_CHARCOAL);
        fight(3);
        for(int i=0;i<1000 && (a.notice || a.mode==PLAY_GROWTH);i++)B();
        assert(a.mode==PLAY_FIELD && save_allowed(&a,&g));
        assert(b->result==BATTLE_WON && !party_item(enemy.slot));
        check_returns(&a,full);
        memset(flash,255,sizeof(flash));
        SaveInfo save=save_probe(&device);
        writes=8;
        assert(save_store(&device,&save,&a,&g,-1)==SAVE_VALID);
        save=save_probe(&device);
        Adventure loaded={0};
        Game world;
        field_reset(&world);
        assert(save_resume(&device,&save,&loaded,&world,-1)==SAVE_VALID);
        check_returns(&loaded,full);
        if(full==2) {
            assert(bag_remove(&loaded.bag,BAG_WISE_GLASSES,BAG_STACK_MAX));
            pack_open(&loaded.pack,NULL,true);
            adventure_update(&loaded,&world,(Controls){0},1.f/30);
            check_returns(&loaded,0);
        }
        adventure_free(&loaded);
    }
    puts("Held items returned to holder, Bag, PC and pending recovery across save and reload.");
}

int main(void) {
    start_game(&g);
    catalog();
    throws();
    pairs();
    rollback();
    persistence();
    held_returns();
    adventure_free(&a);
    printf("Battle Bag: split stacks, cancellations, doubles, capture and save recovery passed in %u frames.\n",frames);
}
