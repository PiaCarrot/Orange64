// The prologue and the two Mandarin desks share the same keyboard.
// Keep the selected party index separate from the entered nickname.
static const char name_rater[]="Name Rater";
static const char reminder[]="Move Reminder";
static void north_tutor(Adventure *a,int obj) {
    if(obj==1)caption(a,name_rater,"Hello, hello! I'm the Name Rater.\nI rate the names of Pok\303\251mon. Would you like me to rate names?",N_NICK_OFFER,true);
    else caption(a,reminder,"I'm the Move Reminder! I help Pok\303\251mon remember moves.\nOne Heart Scale for each move learned. Shall I help your Pok\303\251mon?",N_RECALL_OFFER,true);
}
static bool north_typed(Adventure *a,Game *g,bool ok) {
    Story *s=&a->story;
    int action=s->script;
    if(action!=NORTH_CODE_PROMPT && action!=NORTH_NICKNAME)return false;
    s->ask=ASK_NONE;s->line=LINE_NONE;s->script=END_ISLE;s->naming=false;
    if(action==NORTH_CODE_PROMPT) {
        char *code=a->north.rival;
        memset(code,0,sizeof(a->north.rival));
        if(ok)memcpy(code,s->name,strlen(s->name));
        else memcpy(code,north_code(a),3);
        north_coded(a,ISLE_RaticateRadioB1FLookerText3,N_NAMED);
    } else {
        PartyMon *m=party_at(&a->party,s->offer);
        char str[164],nick[PARTY_NAME_SIZE];
        if(!m)return true;
        party_name(m,nick);
        bool change=ok && strcmp(nick,s->name);
        if(change) {
            party_set_nickname(m,s->name);
            party_name(m,nick);
        }
        snprintf(str,sizeof(str),"All right. This Pok\303\251mon is now named %s.\n%s Well done!",nick,
                 change?"That's a better name than before!":"It might look the same as before, but this new name is much better!");
        caption(a,name_rater,str,END_ISLE,false);
    }
    g->sfx=SFX_READ_TEXT_2;
    return true;
}
enum { NORTH_MORE=0x8000 };
static void north_move_list(Adventure *a,unsigned first) {
    Story *s=&a->story;
    uint16_t list[GROWTH_REMINDER_MAX];
    unsigned n=growth_reminder(party_at(&a->party,s->object),list,GROWTH_REMINDER_MAX);
    if(!n) {caption(a,reminder,"It doesn't seem to have any moves to remember.",END_ISLE,false);return;}
    if(first>=n)first=0;
    caption(a,reminder,"Which move should it remember?",N_MOVE,false);
    s->options=0;
    for(unsigned i=first;i<n && i<first+5;i++)option(s,bd_move(list[i])->name,list[i]);
    if(n>5)option(s,first+5<n?"More...":"First page",NORTH_MORE|(first+5));
    option(s,"Cancel",0);
}
static void north_teach(Adventure *a,Game *g,int slot) {
    Story *s=&a->story;
    if(growth_remind(&a->bag,party_at(&a->party,s->object),s->offer,slot)) {
        g->sfx=SFX_LEVEL_UP;
        caption(a,reminder,"Your Pok\303\251mon remembered a move!\nThanks for the Heart Scale!",END_ISLE,false);
    } else caption(a,reminder,"Come back anytime!",END_ISLE,false);
}
static void north_tutor_answer(Adventure *a,Game *g,int action,int choice) {
    Story *s=&a->story;
    const char *goodbye="OK, then. Come again sometime.";
    const char *later="Come back anytime!";
    bool yes=choice==0;
    unsigned id=(unsigned)choice<s->options?s->values[choice]:0;
    switch(action) {
    case N_NICK_OFFER:
        if(yes)north_choose(a,name_rater,"Which Pok\303\251mon's nickname should I rate for you?",N_NICK);
        else caption(a,name_rater,goodbye,END_ISLE,false);
        break;
    case N_NICK: {
        PartyMon *m=party_at(&a->party,id);
        if(!m)caption(a,name_rater,goodbye,END_ISLE,false);
        else if(party_is_egg(m))caption(a,name_rater,"Whoa... That's just an Egg.",END_ISLE,false);
        else if(party_species(m)==BD_MEOWTH_ROCKET)caption(a,"Meowth","I'm keepin' my name!",END_ISLE,false);
        else {
            char nick[PARTY_NAME_SIZE],line[152];
            party_name(m,nick);
            snprintf(line,sizeof(line),"Hm... %s... That's a fairly decent name.\nBut, how about a slightly better nickname? Want me to give it a better name?",nick);
            s->offer=id;
            caption(a,name_rater,line,N_BETTER,true);
        }
        break;
    }
    case N_BETTER:
        if(yes)caption(a,name_rater,"All right. What name should we give it, then?",N_TYPE,false);
        else caption(a,name_rater,goodbye,END_ISLE,false);
        break;
    case N_TYPE:keyboard(s,true);s->script=NORTH_NICKNAME;break;
    case N_RECALL_OFFER:
        if(!yes)caption(a,reminder,later,END_ISLE,false);
        else if(!bag_quantity(&a->bag,BAG_HEART_SCALE))caption(a,reminder,"Please bring me a Heart Scale.",END_ISLE,false);
        else north_choose(a,reminder,"Which Pok\303\251mon needs my help?",N_RECALL);
        break;
    case N_RECALL: {
        PartyMon *m=party_at(&a->party,id);
        if(!m)caption(a,reminder,later,END_ISLE,false);
        else if(party_is_egg(m))caption(a,reminder,"An Egg can't remember moves!",END_ISLE,false);
        else {s->object=id;north_move_list(a,0);}
        break;
    }
    case N_MOVE: {
        if(!id) {caption(a,reminder,later,END_ISLE,false);break;}
        if(id&NORTH_MORE) {north_move_list(a,id&~NORTH_MORE);break;}
        BattleMon m;
        party_read(party_at(&a->party,s->object),&m);
        s->offer=id;
        if(!m.move[3]) {north_teach(a,g,-1);break;}
        char prompt[92];
        snprintf(prompt,sizeof(prompt),"Which move should it forget to learn %s?",bd_move(id)->name);
        caption(a,reminder,prompt,N_FORGET,false);
        s->options=0;
        for(int i=0;i<4;i++)option(s,bd_move(m.move[i])->name,i);
        option(s,"Cancel",4);
        break;
    }
    case N_FORGET:
        if(id<4)north_teach(a,g,id);
        else caption(a,reminder,later,END_ISLE,false);
        break;
    }
}
