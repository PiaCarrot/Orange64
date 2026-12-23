static float lid_curve(float t,float a,float b) {
    if(t<=a)return 0;
    if(t>=b)return 1;
    float p=(t-a)/(b-a);
    return p*p*(3-2*p);
}
static void eyelids(float t) {
    // Time both blinks independently of frame rate. The upper lid
    // travels farther than the lower one, with a soft arc at the edges.
    float a=lid_curve(t,.14f,.76f)-lid_curve(t,.81f,.96f)+lid_curve(t,.997f,1.32f)
            -lid_curve(t,1.52f,1.66f)+lid_curve(t,1.69f,2.14f);
    if(a>=.999f)return;
    if(a<.004f) {fill(0,0,320,240,RGB(0));return;}
    for(int x=0;x<320;x+=2) {
        float u=(x-159)/160.f;
        float arch=u*u*(1-a);
        float split=134.f+14*arch;
        int top=split-a*(151-117*arch);
        int bottom=split+a*(119-98*arch);
        if(top>0)fill(x,0,2,top,RGB(0));
        if(bottom<240)fill(x,bottom,2,240-bottom,RGB(0));
    }
}
static void wake_view(const Story *s) {
    if(s->setup==WAKE_BLINK) {eyelids(s->elapsed);return;}
    if(s->setup==WAKE_DOZE && s->elapsed<.95f)return;
    int h=s->hour%12?s->hour%12:12;
    const char *ampm=s->hour<12?"AM":"PM";
    char question[60];
    const char *line="",*extra=NULL;
    bool picker=false,confirm=false;
    switch(s->setup) {
        case WAKE_DOZE:line="Zzz... Hm? Wha...?";extra="Uh, I dozed off...";break;
        case WAKE_LOOK:line="Let me check the clock...";break;
        case WAKE_HOUR:line="What time does it say? Let's see...";picker=true;break;
        case WAKE_CONFIRM_HOUR:
            snprintf(question,sizeof(question),"Eh? %d o'clock in the %s?",h,
                     s->hour<12?"morning":s->hour<17?"afternoon":"evening");
            if(s->hour==12 || !s->hour)snprintf(question,sizeof(question),"Eh? %s?",s->hour?"Noon":"Midnight");
            line=question;confirm=true;break;
        case WAKE_MINUTE:line="How many minutes?";picker=true;break;
        case WAKE_CONFIRM_MINUTE:
            snprintf(question,sizeof(question),"Whoa! %d minute%s?",s->minute,s->minute==1?"":"s");
            line=question;confirm=true;break;
        case WAKE_RESPONSE:
            line=s->hour<4 || s->hour>=20?"No wonder it's so dark!":
                 s->hour<11?"I overslept!":s->hour<17?"Yikes! I overslept!":"I napped for too long!";
            break;
        case WAKE_DAY:line="What day is it?";picker=true;break;
        case WAKE_CONFIRM_DAY:
            snprintf(question,sizeof(question),"%s, is it?",weekday_names[s->weekday]);
            line=question;confirm=true;break;
        case WAKE_NAP:line="... Five more minutes...";break;
        case WAKE_CALL:line="Hey, it's time to wake up!";break;
    }
    dialogue_panel(s->setup==WAKE_CALL?"Professor Ivy":NULL,line,extra);
    if(confirm || picker) {
        bool day=s->setup>=WAKE_DAY;
        int x=202,y=23;
        round_rect(x-2,y-2,104,43,RGB(0x657388));
        round_rect(x,y,100,39,TAB);
        story_center(x+50,y+4,day?"Weekday":"What time?",TAB,RGB(0xc3e8f6),false);
        if(day) {
            round_rect(x+3,y+16,94,20,picker?SELECTED:PAGE);
            story_center(x+50,y+19,weekday_names[s->weekday],picker?SELECTED:PAGE,TYPE,true);
        } else {
            char field[8];
            round_rect(x+3,y+16,94,20,PAGE);
            for(int i=0;i<2;i++) {
                int left=x+5+33*i;
                bool focus=s->setup==(i?WAKE_MINUTE:WAKE_HOUR);
                if(focus)round_rect(left,y+17,25,18,SELECTED);
                snprintf(field,sizeof(field),"%02u",(unsigned)(i?s->minute:h)%100);
                story_center(left+12,y+19,field,focus?SELECTED:PAGE,TYPE,true);
            }
            story_center(x+34,y+19,":",PAGE,TYPE,true);
            story_center(x+80,y+19,ampm,PAGE,TYPE,true);
        }
        if(picker) {
            round_rect(x,y+41,100,16,TAB);
            story_center(x+50,y+44,"Adjust     A  OK",TAB,PAGE,false);
        } else {
            const char *options[]={"Yes","No"};
            story_list(232,119,62,options,2,s->choice);
        }
    } else {
        for(int j=0;j<4;j++)fill(280+j,214+j,7-2*j,1,RGB(0x63778b));
    }
}
