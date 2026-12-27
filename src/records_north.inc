// Records exposed by the Mandarin and Millsweet scripts. Keep the PC
// controls and the initial five entries unchanged on a new adventure.
int records_tabs(const Adventure *a,uint8_t tabs[RECORD_ROWS]) {
    tabs[0]=RECORD_DEX;
    tabs[1]=RECORD_BOX;
    tabs[2]=RECORD_ITEMS;
    tabs[3]=RECORD_MONEY;
    tabs[4]=a->practice.field_test?RECORD_TRAINING:RECORD_CHALLENGE;
    int n=5;
    if((a->north.gear&NORTH_PHONE)==NORTH_PHONE)tabs[n++]=RECORD_GEAR;
    if(a->north.jobs&NORTH_JUMP_DEX)tabs[n++]=RECORD_JUMP;
    return n;
}

static void jump_update(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Records *r=&a->records;
    if(k.back || k.start) {
        if(r->dex.jump) {
            r->dex.jump=false;
            r->screen=RECORD_DEX;
            r->row=r->dex.last_row;r->first=r->dex.last_first;
            g->sfx=SFX_READ_TEXT_2;
        } else exit_screen(a,g);
        return;
    }
    if(k.y || k.x) {
        r->row=cycle(r->row,k.y?k.y:k.x,32);
        scroll(r,32,8);
        r->yaw=0;
    }
    r->yaw+=dt*c.orbit*2.24f;
    if(k.ok && (a->north.seen[r->row/8]&(1<<(r->row%8))))g->cry=BD_MAGIKARP;
}

// The four radio contacts are permanent. Faith is offered separately in
// Ivy's house. The contact index corresponds to saved gear bits 2..6.
const char *gear_name(int contact) {
    static const char *const name[GEAR_COUNT]={"Mom","Professor Ivy","000","Yellow","Faith"};
    return (unsigned)contact<GEAR_COUNT?name[contact]:"";
}
bool gear_contact(const Adventure *a,int contact) {
    return (unsigned)contact<GEAR_COUNT && (a->north.gear&(4<<contact));
}
static int gear_next(const Adventure *a,int from,int step) {
    for(int i=0;i<GEAR_COUNT;i++) {
        from=cycle(from,step,GEAR_COUNT);
        if(gear_contact(a,from))return from;
    }
    return -1;
}
static void gear_time(Records *r,const IslandClock *clock) {
    r->number=island_seconds(clock);
    r->source=(clock->weekday+7)%7;
}
static void gear_open(Adventure *a,const Game *g) {
    Records *r=&a->records;
    r->row=gear_next(a,GEAR_COUNT-1,1);
    gear_time(r,&g->clock);
}

// engine/phone/scripts. A true result indicates another A-button page.
// The home number checks the exact room, not all of Valencia Island.
bool gear_message(const Adventure *a,char text[GEAR_TEXT]) {
    const Records *r=&a->records;
    const char *line="";
    bool more=false;
    if(r->action==GEAR_OFFLINE)line="You're out of the service area.";
    else if(r->action==GEAR_TALK) {
        int p=r->menu;
        switch(r->row) {
        case GEAR_MOM:
            if(r->back==PLAY_ROOM && a->story.room==ROOM_HOME_1F)
                line="Just go talk to that person!";
            else {
                line=p?"Rooting for you, kiddo!":"Hello? Oh! Hey, kiddo! How's your journey going?";
                more=!p;
            }
            break;
        case GEAR_IVY:
            if(!p) {
                snprintf(text,GEAR_TEXT,"Hello, %s? Try not to overdo it.",a->name);
                return true;
            }
            line="Be sure to heal your Pok\303\251mon if they are hurt.";
            break;
        case GEAR_AGENT:
            if(!p) {
                snprintf(text,GEAR_TEXT,"No. %s... First of all, I want to welcome you to the team.",north_code(a));
                return true;
            }
            line=p==1?"I have no orders for you right now. I will contact you later.":"Stay always vigilant.";
            more=p==1;
            break;
        case GEAR_YELLOW:
            if(!p) {
                snprintf(text,GEAR_TEXT,"%s? Hi! Looker and I are currently heading to Trovitopolis.",a->name);
                return true;
            }
            line=p==1?"Watch out for Team Rocket!":"Talk to ya later!";
            more=p==1;
            break;
        case GEAR_FAITH:
            if(!p) {
                snprintf(text,GEAR_TEXT,"Hello, %s! Would you like to change the date and time?",a->name);
                return true;
            }
            line=r->selection?"Call me whenever your clock needs adjusting!":"Of course! Let's set your clock.";
            break;
        }
    }
    snprintf(text,GEAR_TEXT,"%s",line);
    return more;
}

// Stage the editor locally. A cancelled call must not modify the RTC,
// trigger a week's worth of berry growth, or put play back in the intro.
static void gear_clock(Adventure *a,Game *g,MenuInput k) {
    Records *r=&a->records;
    if(k.back || k.start) {
        r->action=GEAR_IDLE;
        gear_time(r,&g->clock);
        g->sfx=SFX_READ_TEXT_2;
        return;
    }
    if(k.x)r->menu=cycle(r->menu,k.x,3);
    int h=r->number/3600,m=r->number/60%60;
    if(k.y) {
        if(!r->menu)r->source=cycle(r->source,-k.y,7);
        else if(r->menu==1)h=cycle(h,-k.y,24);
        else m=cycle(m,-k.y,60);
        r->number=3600*h+60*m;
    }
    if(k.ok) {
        island_edit(&g->clock);
        g->clock.preview=r->number;
        island_finish(&g->clock,true);
        a->last_day=g->clock.weekday=r->source;
        r->action=GEAR_IDLE;
        g->sfx=SFX_READ_TEXT_2;
    }
}
static void gear_update(Adventure *a,Game *g,MenuInput k,float dt) {
    Records *r=&a->records;
    if(r->action==GEAR_CLOCK) {gear_clock(a,g,k);return;}
    gear_time(r,&g->clock);
    if(k.back || k.start) {
        if(r->action==GEAR_IDLE)exit_screen(a,g);
        else {
            if(r->action!=GEAR_OFFLINE)g->sfx=SFX_HANG_UP;
            r->action=GEAR_IDLE;
        }
        return;
    }
    switch(r->action) {
    case GEAR_IDLE:
        if(k.y)r->row=gear_next(a,r->row,k.y);
        if(k.ok && r->row>=0) {
            r->yaw=0;r->menu=r->selection=0;
            if(r->area==ALTERING_CAVE) {
                r->action=GEAR_OFFLINE;
                g->sfx=SFX_NO_SIGNAL;
            } else {
                r->action=GEAR_RING;
                g->sfx=SFX_CALL;
            }
        }
        break;
    case GEAR_RING:
        r->yaw+=dt;
        if(k.ok || r->yaw>=1.12f) {
            r->menu=0;
            r->action=GEAR_TALK;
        } else if(!r->menu && r->yaw>=.56f) {
            r->menu=1;
            g->sfx=SFX_CALL;
        }
        break;
    case GEAR_TALK: {
        if(r->row==GEAR_FAITH && !r->menu && (k.x || k.y))r->selection^=1;
        if(!k.ok)break;
        char text[GEAR_TEXT];
        if(gear_message(a,text)) {
            r->menu++;
            g->sfx=SFX_READ_TEXT_2;
        } else {
            r->action=r->row==GEAR_FAITH && !r->selection?GEAR_CLOCK:GEAR_IDLE;
            r->menu=0;
            g->sfx=SFX_HANG_UP;
        }
        break;
    }
    case GEAR_OFFLINE:
        if(k.ok)r->action=GEAR_IDLE;
        break;
    }
}
