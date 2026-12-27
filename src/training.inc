// Field trial shortcut to IslandWalker's move services. Regular PCs do
// not grant access to NPC services or free supplies. Keep one cursor in
// the list while picking a slot, so B never loses the original selection.
_Static_assert(TRAIN_MAX>=(int)GROWTH_REMINDER_MAX && TRAIN_MAX>=(int)BD_TUTOR_COUNT,
               "Training list must cover every available move");

TrainingList training_options(const Adventure *a) {
    const Records *r=&a->records;
    const PartyMon *raw=party_peek(&a->party,r->selection);
    TrainingList t={0};
    if(!raw || party_is_egg(raw))return t;
    switch(r->menu) {
    case TRAIN_HOME:
        t.count=growth_appliance(raw,1,NULL)?TRAIN_APPLIANCE:TRAIN_CAP;
        for(int i=0;i<t.count;i++)t.id[i]=i+1;
        break;
    case TRAIN_REMIND:
        t.count=growth_reminder(raw,t.id,TRAIN_MAX);
        break;
    case TRAIN_TUTOR:
        for(int i=0;i<BD_TUTOR_COUNT;i++) {
            uint16_t id=bd_tutor_move(i);
            if(id && bag_can_tutor(raw,id))t.id[t.count++]=id;
        }
        break;
    case TRAIN_DELETE: {
        BattleMon mon;
        party_read(raw,&mon);
        while(t.count<BD_MOVE_SLOTS && mon.move[t.count]) {
            t.id[t.count]=mon.move[t.count];
            t.count++;
        }
        break;
    }
    case TRAIN_CAP:
        t.count=7;
        for(int i=0;i<7;i++)t.id[i]=i;
        break;
    case TRAIN_APPLIANCE:
        for(int i=1;i<=5;i++)t.id[t.count++]=growth_appliance(raw,i,NULL);
        break;
    }
    return t;
}

static void training_home(Records *r) {
    r->row=r->menu?r->menu-1:0;
    r->source=-1;
    r->menu=TRAIN_HOME;
    r->first=r->action=0;
}
static void training_commit(Adventure *a,Game *g,PartyMon *raw,unsigned move) {
    Records *r=&a->records;
    bool done=false;
    switch(r->menu) {
    case TRAIN_REMIND:
        done=growth_remind(&a->bag,raw,move,r->source);
        if(done)a->notice="Remembered the move!";
        break;
    case TRAIN_TUTOR:
        done=bag_tutor(raw,move,r->source);
        if(done)a->notice="Learned the new move!";
        break;
    case TRAIN_DELETE:
        done=growth_forget(raw,r->row);
        if(done)a->notice="Forgot the move.";
        break;
    case TRAIN_CAP: {
        int result=bag_train(&a->bag,raw,r->row);
        done=result==BAG_TRAINED;
        if(done)a->notice="Training complete!";
        else if(result==BAG_TRAIN_MAX)a->notice="Already at the maximum.";
        else if(result==BAG_TRAIN_MISSING)
            a->notice=r->row?"You need a Silver Cap.":"You need a Gold Cap.";
        break;
    }
    case TRAIN_APPLIANCE: {
        uint16_t id=growth_rotom(&a->party,r->selection,r->row+1);
        if(id) {
            dex_see(&a->book,id,true);
            g->cry=id;
            done=true;
            a->notice=id==BD_ROTOM?"Rotom left the appliance.":"Rotom changed form!";
        }
        break;
    }
    }
    if(done) {
        party_reconcile(&a->party);
        g->sfx=SFX_ITEM;
        if(r->direct && r->menu==TRAIN_CAP) {
            r->action=0;
            a->notice="Training complete! Thank you for the cap. I think James would like it.";
        } else training_home(r);
    } else {
        if(!a->notice)a->notice="That won't work.";
        r->action=0;
    }
}
static void training(Adventure *a,Game *g,MenuInput k) {
    Records *r=&a->records;
    // A street appointment only grants access to the Bottle Cap page.
    bool appointment=r->direct && r->menu==TRAIN_CAP;
    if((!a->practice.field_test && !appointment) || !party_count(&a->party)) {
        exit_screen(a,g);
        return;
    }
    if(k.back || k.start) {
        if(r->action==RECORD_CONFIRM)
            r->action=(r->menu==TRAIN_REMIND || r->menu==TRAIN_TUTOR) &&
                       r->source>=0?RECORD_REPLACE:0;
        else if(r->action==RECORD_REPLACE)r->action=0;
        else if(r->menu && !appointment)training_home(r);
        else exit_screen(a,g);
        return;
    }
    if(k.x && (!r->menu || (appointment && !r->action)))r->selection=cycle(r->selection,k.x,a->party.count);
    PartyMon *raw=party_at(&a->party,r->selection);
    TrainingList list=training_options(a);
    if(!list.count) {
        if(k.ok)a->notice="An Egg can't train.";
        return;
    }
    if(r->action==RECORD_CONFIRM) {
        if(k.ok)training_commit(a,g,raw,list.id[r->row]);
        return;
    }
    BattleMon m;
    party_read(raw,&m);
    if(r->action==RECORD_REPLACE) {
        r->source=cycle(r->source,k.y,BD_MOVE_SLOTS);
        if(k.ok) {
            if(bd_hm_move(m.move[r->source]))a->notice="Only the Move Deleter can remove an HM.";
            else r->action=RECORD_CONFIRM;
        }
        return;
    }
    scroll(r,list.count,TRAIN_ROWS);
    r->row=cycle(r->row,k.y+(r->menu && !appointment?k.x*TRAIN_ROWS:0),list.count);
    scroll(r,list.count,TRAIN_ROWS);
    if(!k.ok)return;
    g->sfx=SFX_CHOOSE_PC_OPTION;
    if(!r->menu) {
        r->menu=list.id[r->row];
        r->row=r->first=0;
        r->source=-1;
        list=training_options(a);
        if(!list.count) {
            a->notice=r->menu==TRAIN_TUTOR?"No compatible new tutor moves.":"No moves to remember.";
            training_home(r);
        } else if(r->menu==TRAIN_DELETE && list.count<2) {
            a->notice="Keep at least one move.";
            training_home(r);
        }
        return;
    }
    if(r->menu==TRAIN_REMIND && !bag_quantity(&a->bag,BAG_HEART_SCALE)) {
        a->notice="You need a Heart Scale.";
        return;
    }
    if(r->menu==TRAIN_CAP) {
        static const int stat[]={0,0,1,2,4,5,3};
        bool max=true;
        for(int i=0;i<6;i++)if((!r->row || i==stat[r->row]) && m.iv[i]<31)max=false;
        if(max) {a->notice="Already at the maximum.";return;}
    }
    if((r->menu==TRAIN_REMIND || r->menu==TRAIN_TUTOR) && m.move[3]) {
        r->action=RECORD_REPLACE;
        r->source=0;
    } else {
        if(r->menu==TRAIN_APPLIANCE) {
            int slot;
            if(!growth_appliance(raw,r->row+1,&slot))return;
            r->source=slot;
        }
        r->action=RECORD_CONFIRM;
    }
}
