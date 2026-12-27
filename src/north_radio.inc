static void radio_dir(Story *s,int id,float dir) {
    StoryActor *r=north_actor(s,id);
    if(r)r->dir=dir;
}
static void radio_looker(Adventure *a,Game *g) {
    Story *s=&a->story;
    north_face(s,15);s->offer=NORTH_LOOKER;
    s->startled=true;g->cue=MUSIC_LOOKER;
    north_pause(s,g,N_QUESTION,s->hero.z>=2.5f?.84f:.65f);
}
static void radio_pair(Adventure *a,Game *g) {
    Story *s=&a->story;
    if(!north_healthy(&a->party,-1)) {
        north_face(s,3);
        tell(a,ISLE_RaticateRadioB2F_NeedMonText,END_ISLE);
        return;
    }
    s->offer=NORTH_PAIR;
    north_pause(s,g,N_JOIN,s->hero.x>=6.5f?.27f:.12f);
}
uint16_t radio_item(unsigned k) {
    static const uint16_t items[]={BAG_ESCAPE_ROPE,BAG_SMOKE_BALL,BAG_TM_THIEF,BAG_ETHER,BAG_BLACKGLASSES};
    return k<sizeof(items)/sizeof(*items)?items[k]:BAG_NONE;
}
static void radio_prize(Adventure *a,Game *g,int k) {
    uint16_t item=radio_item(k);
    NorthStory *n=&a->north;
    int bit=1<<k;
    if(n->items&bit)return;
    if(!bag_add(&a->bag,item,1)) {
        caption(a,NULL,"There's no room in that pocket.",END_ISLE,false);
        return;
    }
    n->items|=bit;
    island_cast(a,g);
    gift_text(a,g,item,END_ISLE);
    if(k==2)g->sfx=SFX_GET_TM;
    else if(k>=3)g->sfx=SFX_SECOND_PART_OF_ITEMFINDER;
}
static void radio_computer(Adventure *a,int bg) {
    static const uint8_t page[]={0,1,2,3,4,4,5,5,6,6,0,0,7,0,8};
    int k=page[bg];
    IslandLine line=k==8?ISLE_RaticateRadioPC8Text:k==7 && (a->north.events&N_VACATED)?
        ISLE_RaticateRadioPC7Text2:ISLE_RaticateRadioPC0Text+k;
    tell(a,line,END_ISLE);
}
static bool radio_talk(Adventure *a,Game *g,int room,int obj,bool bg) {
    Story *s=&a->story;
    NorthStory *n=&a->north;
    if(room==ROOM_RADIO_LOBBY) {
        if(bg && obj==1) {
            if(n->events&N_STAIRS)tell(a,ISLE_RaticateRadioFoundASwitchText2,END_ISLE);
            else ask(a,ISLE_RaticateRadioFoundASwitchText,N_OPEN);
        } else if(!bg && obj==1) {
            s->offer=NORTH_AGENT;
            tell(a,ISLE_RaticateRadioLobbyReceptionistText1,N_FIGHT);
        } else if(!bg && obj==2)tell(a,ISLE_RaticateRadioLobbyLookerText,END_ISLE);
        else return false;
    } else if(room==ROOM_RADIO_B1) {
        if(bg && obj==13)radio_prize(a,g,3);
        else if(bg && obj>0 && obj<=14) {g->sfx=SFX_BOOT_PC;radio_computer(a,obj);}
        else if(bg)return false;
        else if(obj>=1 && obj<=9) {
            int code=NORTH_GRUNT+obj-1;
            bool won=north_won(n,code);
            s->offer=code;
            if(!won)g->cue=MUSIC_ROCKET_OVERTURE;
            tell(a,radio_line(code,won?2:0),won?END_ISLE:N_FIGHT);
        } else if(obj>=10 && obj<=12)radio_prize(a,g,obj-10);
        else if(obj==13 || obj==14) {
            bool butch=obj==13;
            s->offer=butch?NORTH_BUTCH:NORTH_CASSIDY;
            radio_dir(s,obj,butch?RIGHT:UP);
            tell(a,butch?ISLE_RaticateRadioB1FButchText1:ISLE_RaticateRadioB1FCassidyText1,
                 butch?N_BUTCH_INTRO:N_CASSIDY_INTRO);
        } else if(obj==15)radio_looker(a,g);
        else return false;
    } else if(room==ROOM_RADIO_B2) {
        if(bg && obj==1)radio_prize(a,g,4);
        else if(!bg && !(n->events&N_VACATED))radio_pair(a,g);
        else return false;
    } else return false;
    return true;
}
static void radio_answer(Adventure *a,Game *g,int action,int choice) {
    Story *s=&a->story;
    NorthStory *n=&a->north;
    switch(action) {
    case N_OPEN:
        if(!choice) {
            n->events|=N_STAIRS;
            g->sfx=SFX_ENTER_DOOR;
            tell(a,ISLE_RaticateRadioFoundASwitchText3,N_STAIRS_FOUND);
        }
        break;
    case N_STAIRS_FOUND:
        north_face(s,2);s->startled=true;
        north_pause(s,g,N_STAIRS_GO,.38f);break;
    case N_STAIRS_GO:
        s->startled=false;
        tell(a,ISLE_RaticateRadioLobbyLookerText2,N_STAIRS_END);
        break;
    case N_STAIRS_END:
        north_pause(s,g,N_RESUME,.36f);break;
    case N_RESUME:
        g->sfx=SFX_ENTER_DOOR;
        island_cast(a,g);break;
    case N_QUESTION:
        s->startled=false;
        north_face(s,15);
        tell(a,ISLE_RaticateRadioB1FLookerText1,N_FIGHT);
        break;
    case N_FIGHT:
        s->startled=false;
        if(s->offer==NORTH_PAIR) {s->hero.dir=UP;radio_dir(s,8,UP);}
        if(!north_begin(a,g,s->offer)) {
            g->cue=island_interior_music(s->room,g);
            caption(a,NULL,"You need a healthy Pok\303\251mon.",END_ISLE,false);
        }
        break;
    case N_NAME:
        keyboard(s,false);s->script=NORTH_CODE_PROMPT;
        s->choice=52; // Put the cursor on 0 for agent numbers.
        break;
    case N_NAMED:north_pause(s,g,N_LOOKER_EXIT,1.1f);break;
    case N_LOOKER_EXIT:case N_BUTCH_OUT:case N_LOOKER_OUT:
        if(action==N_LOOKER_OUT)g->sfx=SFX_WARP_TO;
        g->cue=island_interior_music(s->room,g);
        island_cast(a,g);
        break;
    case N_BUTCH_INTRO:case N_CASSIDY_INTRO: {
        bool butch=action==N_BUTCH_INTRO;
        north_face(s,butch?13:14);
        s->startled=true;
        tell(a,butch?ISLE_RaticateRadioB1FButchText2:ISLE_RaticateRadioB1FCassidyText2,N_FIGHT);
        break;
    }
    case N_FLEE:north_pause(s,g,N_BUMP,.47f);break;
    case N_BUMP:
        g->sfx=SFX_NOT_VERY_EFFECTIVE;
        north_pause(s,g,N_BUTCH_EXIT,.38f);
        break;
    case N_BUTCH_EXIT:north_pause(s,g,N_BUTCH_OUT,1.23f);break;
    case N_PANEL:
        radio_dir(s,14,UP);g->sfx=SFX_BOOT_PC;
        north_pause(s,g,N_WARP,.44f);
        break;
    case N_WARP:north_pause(s,g,N_CASSIDY_OUT,.54f);break;
    case N_CASSIDY_OUT: {
        g->sfx=SFX_WARP_TO;g->cue=MUSIC_LOOKER;
        north_pause(s,g,N_HEAL_OFFER,.88f);
        island_cast(a,g);
        StoryActor *r=north_actor(s,15);
        if(r)*r=player(34,s->hero.z>30.5f?36:35,UP,r->role);
        break;
    }
    case N_HEAL_OFFER:
        north_face(s,15);
        north_coded(a,ISLE_RaticateRadioB1FLookerText4,N_HEAL);break;
    case N_HEAL:
        party_heal(&a->party);a->care.poison=0;
        g->cue=MUSIC_HEAL;g->replay_music=true;
        north_pause(s,g,N_HEALED,1.62f);break;
    case N_HEALED:
        g->cue=MUSIC_LOOKER;
        tell(a,ISLE_RaticateRadioB1FLookerAfterHealingText,N_LOOKER_WARP);break;
    case N_LOOKER_WARP:north_pause(s,g,N_LOOKER_OUT,.64f);break;
    case N_TRANSMIT:
        radio_dir(s,3,atan2f(2,-3));
        tell(a,ISLE_RaticateRadioB2F_BroadcastText,N_LISTEN);
        break;
    case N_LISTEN:
        north_pause(s,g,N_PULL_BACK,.91f);break;
    case N_PULL_BACK:
        n->events|=N_OVERHEARD;
        s->focus=0;break;
    case N_JOIN:
        s->hero.dir=UP;north_face(s,3);s->hero.dir=UP;
        tell(a,ISLE_RaticateRadioB2FLookerText1,N_BANG);break;
    case N_BANG:
        g->cue=MUSIC_NONE;g->sfx=SFX_TACKLE;
        radio_dir(s,2,RIGHT);s->startled=true;
        north_pause(s,g,N_BANG2,.47f);break;
    case N_BANG2:
        g->sfx=SFX_TACKLE;radio_dir(s,1,RIGHT);
        north_pause(s,g,N_BREAK_IN,.46f);break;
    case N_BREAK_IN:
        s->startled=false;
        tell(a,ISLE_RaticateRadioB2FLookerText2,N_YELLOW);break;
    case N_YELLOW:
        g->sfx=SFX_TACKLE;g->cue=MUSIC_YELLOW;
        s->hero.dir=RIGHT;radio_dir(s,3,RIGHT);
        tell(a,ISLE_RaticateRadioB2FYellowText,N_VOLTORB);break;
    case N_VOLTORB:north_pause(s,g,N_SIGNAL,1.0f);break;
    case N_SIGNAL:
        radio_dir(s,2,PI/4);
        tell(a,ISLE_RaticateRadioB2FYellowText2,N_PARTNERS);break;
    case N_PARTNERS:
        north_face(s,3);
        north_coded(a,ISLE_RaticateRadioB2FLookerText3,N_ATTACK);break;
    case N_ATTACK:
        radio_dir(s,1,DOWN);radio_dir(s,2,DOWN);radio_dir(s,3,UP);
        north_pause(s,g,N_SAVE,1.53f);break;
    case N_SAVE:
        s->hero.dir=UP;radio_dir(s,8,UP);
        tell(a,ISLE_RaticateRadioB2FButchCassidyText,N_ALLIES);
        break;
    case N_ALLIES:
        north_face(s,8);
        tell(a,ISLE_RaticateRadioB2FYellowPartnerText,N_FIGHT);
        break;
    case N_SAVED:
        north_face(s,3);
        north_coded(a,ISLE_RaticateRadioB2FLookerText4,N_PHONE);break;
    case N_PHONE:
        north_pause(s,g,N_ESCORT,.48f);break;
    case N_ESCORT: {
        s->fade=.35f;
        north_coded(a,ISLE_RaticateRadioB2FYellowText3,N_PROTOGEAR);
        island_cast(a,g);
        StoryActor *yellow=north_actor(s,8);
        if(yellow)*yellow=player(7,5,LEFT,yellow->role);
        north_face(s,8);break;
    }
    case N_PROTOGEAR:
        g->sound=GOT;
        passage(a,ISLE_ReceivedItemText,"Pok\303\251gear",N_CONTACTS,false);break;
    case N_CONTACTS:
        // ENGINE_POKEGEAR, ENGINE_PHONE_CARD, Mom, Elm, Nanu and Yellow.
        n->gear|=0x3f;
        tell(a,ISLE_YellowGivesPokegearText,N_EMPTY);
        break;
    case N_EMPTY:
        north_pause(s,g,N_STUDIO_OUT,.48f);break;
    case N_STUDIO_OUT:
        s->fade=.35f;
        n->events|=N_VACATED|N_MET;
        g->cue=island_interior_music(s->room,g);
        g->sfx=SFX_EXIT_BUILDING;
        island_cast(a,g);island_flags(a,g);
        break;
    }
}

static bool radio_sight(Adventure *a,Game *g) {
    Story *s=&a->story;
    static const uint8_t ranges[]={4,4,4,4,2,2,4,4};
    static const float directions[]={DOWN,LEFT,UP,RIGHT};
    for(int i=1;i<=8;i++) {
        if(north_won(&a->north,NORTH_GRUNT+i-1))continue;
        StoryActor *r=north_actor(s,i);
        if(!r)continue;
        if(i==3 || i==8) {
            // SPINRANDOM_FAST changes the visible direction as well as
            // the sight lane. Don't use encounter RNG for idle movement.
            unsigned tick=(unsigned)(g->time*1.5f);
            unsigned bits=tick*2654435761u+(unsigned)i*2246822519u;
            r->dir=directions[(bits^(bits>>11))>>30];
        }
        int dx=roundf(sinf(r->dir)),dz=roundf(cosf(r->dir));
        float x=s->hero.x-r->x,z=s->hero.z-r->z;
        float length=x*dx+z*dz;
        if(length<.5f || length>ranges[i-1]+.45f || fabsf(x*dz-z*dx)>.43f)continue;
        bool open=true;
        for(int k=1;k<(int)roundf(length);k++) {
            int col=(int)r->x+dx*k,row=(int)r->z+dz*k;
            if(!indoor_walkable(s->room,col,row) || island_prop(s,col,row)) {open=false;break;}
            for(unsigned j=0;j<IS_COUNT(s->source);j++)if(s->source[j]) {
                StoryActor *p=resident_actor(s,j+1);
                if(p->x==col && p->z==row) {open=false;break;}
            }
            if(!open)break;
        }
        if(!open)continue;
        north_face(s,i);
        s->startled=true;
        island_talk(a,g,s->room,i,false);
        return true;
    }
    return false;
}
static bool north_indoor_step(Adventure *a,Game *g,float dt) {
    Story *s=&a->story;
    NorthStory *n=&a->north;
    if(s->room==ROOM_ABANDONED_HOUSE && !(n->events&(N_EXPOSED|N_ZORUA))) {
        // The room callback arms one whisper per arrival. Leave the
        // timer armed if the scope is declined and cancel on exposure.
        if(s->panel_x<0) {
            s->panel_x=0;s->lesson_time=0;
            if(bag_quantity(&a->bag,BAG_EXCEL_SCOPE)) {
                ask(a,ISLE_MandarinNorthExcelScopeReaction,N_SCOPE);
                return true;
            }
        }
        if(s->panel_x==0 && (s->lesson_time+=dt)>=20.f) {
            s->panel_x=1;
            tell(a,ISLE_AbandonedHouseWhisperGetOutText+chance(a,3),END_ISLE);
            return true;
        }
        return false;
    }
    if((s->room!=ROOM_RADIO_B1 && s->room!=ROOM_RADIO_B2) || (n->events&N_VACATED) ||
       s->door_lock || s->chair.state!=SEAT_FREE)return false;
    int x=roundf(s->hero.x),z=roundf(s->hero.z);
    if(s->room==ROOM_RADIO_B1) {
        if(!north_healthy(&a->party,-1))return false;
        if(x==32 && (z==2 || z==3) && !north_won(n,NORTH_LOOKER)) {
            radio_looker(a,g);return true;
        }
        return radio_sight(a,g);
    }
    if((x==6 || x==7) && z==11 && !(n->events&N_OVERHEARD)) {
        north_face(s,2);
        s->hero.dir=UP;
        radio_dir(s,1,atan2f(-2,3));radio_dir(s,2,atan2f(-3,3));radio_dir(s,3,atan2f(3,-3));
        tell(a,ISLE_RaticateRadioB2F_TrapText,N_TRANSMIT);
        return true;
    }
    if((x==6 || x==7) && z==7) {
        if(s->offer==NORTH_PAIR && !north_healthy(&a->party,-1))return false;
        radio_pair(a,g);
        s->offer=NORTH_PAIR;
        return true;
    }
    s->offer=0;
    return false;
}
