#include "adventure.h"
#include "departure.h"
#include "encounter.h"
#include "island_text.h"
#include "challengers.h"
#include "growth.h"
#include <stdio.h>
#include <assert.h>
#include <math.h>
#include <string.h>

#define PI 3.14159265f
#define RIGHT (PI/2)
#define LEFT (-RIGHT)
#define UP PI
#define DOWN 0.f
#define INDOORS 1.28f

// Line breaks and new pages respect the paragraph marks in the original
// script. Widths are the actual advances of the baked English typeface.
static int advance(const char **s) {
    static const uint8_t body[96]={
#include "story_font.inc"
    };
    unsigned ch=(unsigned char)*(*s)++;
    if(ch=='$')return 9;
    if(ch==0xe2) {
        const unsigned char *p=(const unsigned char *)*s;
        if(p[0]==0x99 && (p[1]==0x80 || p[1]==0x82)) {
            *s+=2;
            return p[1]==0x80?9:10;
        }
        if(p[0]==0x80 && p[1]==0xa6) {*s+=2;return 3*body['.'-32];}
    }
    if(ch==0xc3 && (unsigned char)**s==0xa9) {(*s)++;ch=127;}
    return body[ch>=32 && ch<=127?ch-32:'?'-32];
}

int story_width(const char *s) {
    int w=0;
    while(*s)w+=advance(&s);
    return w;
}

static bool badge_page(const Story *s) {
    return s->line==LINE_COUNT && s->page_number==1 &&
           (s->talk_line==ISLE_PlayerReceivedCoralEyeBadgeText ||
            s->talk_line==ISLE_NavelGymDanny_Badge);
}

void story_page(Story *s) {
    s->page_number=s->offset?s->page_number+1:1;
    const char *src=s->text+s->offset;
    for(int row=0;row<2;row++) {
        char *out=s->page[row];
        const char *end=src,*stop=src;
        int w=0;
        while(*end && *end!='\n') {
            if(*end==' ')stop=end;
            const char *prev=end;
            w+=advance(&end);
            if(w>STORY_WIDTH || end-src>=STORY_ROW_BYTES) {
                end=stop!=src?stop:prev;
                break;
            }
        }
        memcpy(out,src,end-src);
        out[end-src]=0;
        src=end;
        while(*src==' ')src++;
        if(*src=='\n')src++;
    }
    s->offset=(int)(src-s->text);
    s->shown[0]=s->shown[1]=0;
    s->reveal=0;
    // Finish raising the badge as the battle fades back to the map,
    // then hold it for another .85 s with the receipt still on screen.
    s->repeat=badge_page(s)?1.f/1.19f+.85f:.235f;
}

static void say_for(Adventure *a,LineId id,uint16_t species) {
    Story *s=&a->story;
    const BdSpecies *mon=bd_species(species);
    const char *in=story_text(id);
    char *out=s->text;
    while(*in) {
        const char *word=NULL;
        if(!strncmp(in,"{PLAYER}",8)) {word=a->name;in+=8;}
        else if(!strncmp(in,"{MON}",5)) {word=mon?mon->name:"";in+=5;}
        if(word) {
            size_t n=strlen(word);
            assert(out+n<s->text+sizeof(s->text));
            memcpy(out,word,n);out+=n;
        } else *out++=*in++;
    }
    *out=0;
    s->line=id;
    s->offset=0;
    s->ask=ASK_NONE;
    s->choice=0;
    s->elapsed=0;
    story_page(s);
    if(id==LINE_IVY_WALK_OFFER || id==LINE_NICKNAME ||
       (id>=LINE_NICKNAME_EEVEE && id<=LINE_NICKNAME_DRATINI) ||
       (id>=LINE_TAKE_CHARMANDER && id<=LINE_TAKE_BULBASAUR) ||
       id==LINE_PRIMA_3 || id==LINE_LAB_HEAL || id==LINE_FAITH || id==LINE_BASEMENT_PC ||
       id==LINE_LAB_LOG_1 || id==LINE_LAB_LOG_CONTINUE)s->ask=ASK_YES;
    if(id==LINE_MOM_DOLL)s->ask=ASK_DOLL;
    if(id==LINE_HOPE)s->ask=ASK_HOPE;
    if(id==LINE_IVY_SPEECH_2) {s->ask=ASK_NAME;s->choice=1;}
}
static void say(Adventure *a,LineId id) {
    say_for(a,id,a->story.preview?a->story.preview:a->starter);
}

int story_options(Question ask) {
    return ask==ASK_NAME?5:ask==ASK_DOLL || ask==ASK_YES?2:ask==ASK_HOPE?4:0;
}
const char *story_choice(Question ask,int index) {
    if(index<0 || index>=story_options(ask))return "";
    if(ask==ASK_YES)return index?"No":"Yes";
    return story_text((ask==ASK_NAME?LINE_NAME_NEW:
                       ask==ASK_DOLL?LINE_DOLL_PIKACHU:LINE_MENU_FORMS)+index);
}

char story_letter(int index) {
    static const char keys[]="ABCDEFGHIJKLMNOPQRSTUVWXYZa"
                             "bcdefghijklmnopqrstuvwxyz01"
                             "23456789 -'!?.&/,:";
    _Static_assert(sizeof(keys)-1==STORY_COLUMNS*STORY_ROWS,"Name entry keyboard");
    return (unsigned)index<sizeof(keys)-1?keys[index]:0;
}

enum { MOVE_HOME=-1, MOVE_BASEMENT=-2, MOVE_LAB=-3, MOVE_TOUR=-4,
       MOVE_RETURN=-5, MOVE_SHOVE=-6, MOVE_PRIMA=-7, MOVE_LESSON=-8,
       MOVE_COUNTER=-9, MOVE_WALK=-10, MOVE_FROM_GS=-11 };
static StoryActor player(float x,float z,float dir,int role) {
    return (StoryActor){.x=x,.z=z,.dir=dir,.role=role};
}
static float turn(float from,float to,float dt) {
    float a=to-from;
    return from+atan2f(sinf(a),cosf(a))*fminf(1,dt*12);
}

static void walk(StoryActor *m,float x,float z,float units,float dt) {
    float dx=x-m->x,dz=z-m->z,d=sqrtf(dx*dx+dz*dz);
    if(d>.0001f) {
        m->dir=turn(m->dir,atan2f(dx,dz),dt);
        m->stride=fminf(1,m->stride+dt*9.f);
        m->phase+=d*units/(WALK_STEP*2.f);
        m->phase-=floorf(m->phase);
    } else m->stride=fmaxf(0,m->stride-7*dt);
    m->x=x;m->z=z;
}
static void face(Story *s) {
    float dir=atan2f(s->host.x-s->hero.x,s->host.z-s->hero.z);
    s->hero.dir=dir;s->host.dir=dir+PI;
}
static void move(Story *s,float speed,bool follow,int arrive) {
    s->speed=speed;s->leading=follow;s->arrive=arrive;
    s->length=s->next=0;s->elapsed=0;
}
static void to(Story *s,float x,float z) {
    assert(s->length<STORY_STOPS);
    s->path[s->length++]=(Waypoint){x,z};
}

static void enter(Adventure *a,Game *g,int room,float x,float z,float dir) {
    Story *s=&a->story;
    s->room=room;
    s->line=LINE_NONE;s->ask=ASK_NONE;
    a->notice=NULL;
    s->visitors=s->props=s->script=s->stage=0;
    s->jump=s->hop_height=s->wait=0;
    s->panel_x=s->panel_z=-1;
    a->mode=PLAY_ROOM;
    g->sfx=SFX_ENTER_DOOR;
    g->cue=island_interior_music(room,g);
    g->map=false;g->dialog=g->nearby=-1;
    g->mount=(Mount){0};
    g->guest=0;g->dratini=false;
    g->title_time=g->speed=g->stride=g->conversation=g->framing=0;
    g->npc_stride=g->wave_time=0;
    s->hero=player(x,z,dir,ACT_ORANGE);
    s->host=s->helper=(StoryActor){0};
    s->chair=(Chair){0};
    s->elapsed=s->badge=s->look=s->yaw=0;
    s->room_reveal=room==ROOM_HOME_2F && x==3?0:3;
    s->focus=s->length=s->preview=0;
    s->fade=.34f;
    s->door_lock=true;
    if(room==ROOM_HOME_1F)s->host=player(7,4,LEFT,ACT_MOM);
    if(room==ROOM_LAB) {
        s->host=player(2,4,DOWN,ACT_IVY);
        if(!a->starter) {
            move(s,-2.55f,false,LINE_IVY_INTRO);
            to(s,2,5);
        }
    }
    if(room==ROOM_LAB_B1) {
        if(!a->mission)s->host=player(3,2,LEFT,ACT_IVY);
        s->helper=player(6,4,LEFT,ACT_AIDE);
    }
    if(room==ROOM_NEIGHBOR)s->host=player(2,3,RIGHT,ACT_LASS);
    if(room==ROOM_IVY_HOUSE) {
        s->host=player(6,3,RIGHT,ACT_AIDE);
        s->helper=player(1,2,DOWN,ACT_AIDE);
    }
    if(dining_left(room)>=0)s->host.sit=1;
}
static int occupant(const Story *s,int x,int z);
#include "island_walk.inc"
#include "island_script.inc"

static void exit_door(Adventure *a,Game *g) {
    Story *s=&a->story;
    a->mode=PLAY_FIELD;
    s->fade=.33f;
    if(s->room==ROOM_HOME_1F && !s->wingull && !a->quick) {
        s->wingull=true;
        departure_start(g);
    } else {
        int i=s->room==ROOM_HOME_1F?30:s->room==ROOM_NEIGHBOR?31:s->room==ROOM_IVY_HOUSE?32:33;
        field_arrive(g,VALENCIA);
        g->x=spot_x(&spots[i]);g->z=spot_z(&spots[i])+2;
        g->yaw=.14f;g->dir=g->facing=0;
        g->cue=0;
    }
    g->sfx=SFX_EXIT_BUILDING;
    s->room=ROOM_OUTSIDE;
}
static void return_to_lab(Adventure *a,Game *g) {
    Story *s=&a->story;
    if(a->mode==PLAY_TOUR)field_open_pass(g,false);
    s->selecting=false;
    enter(a,g,ROOM_LAB,2,5,UP);
    s->focus=1;
    say(a,LINE_IVY_DIRECTIONS);
}
static void after_name(Adventure *a,Game *g) {
    if(a->mode==PLAY_LECTURE)say(a,LINE_IVY_SPEECH_3);
    else if(a->mode==PLAY_TOUR)say(a,LINE_TOUR_7);
    else return_to_lab(a,g);
}
static void begin_tour(Adventure *a,Game *g) {
    Story *s=&a->story;
    field_arrive(g,VALENCIA);
    field_open_pass(g,true);
    g->title_time=0;
    g->cue=MUSIC_TOUR;
    g->yaw=-.26f;g->tilt=.36f;
    a->mode=PLAY_TOUR;
    s->selecting=false;
    s->room=ROOM_OUTSIDE;s->fade=.35f;s->focus=1;
    s->hero=player(191.5f,148.75f,DOWN,ACT_ORANGE);
    s->host=player(191.5f,150.5f,UP,ACT_IVY);
    say(a,LINE_TOUR_1);
}
static void lesson(Adventure *a,Game *g,bool prima) {
    if(!prima) {
        uint16_t id=a->cross?BD_DRATINI_PARTNER:a->doll;
        if(!adventure_partner(a,g,id))return;
        party_set_item(party_at(&a->party,0),0);
    }
    duel_lesson(&a->duel,&a->pack,g,prima?"Prima":a->name,
                prima?NULL:party_peek(&a->party,0));
    adventure_remember(a,a->duel.guest);
    a->scatter=false;
    a->mode=PLAY_BATTLE;
    a->transition=22.f/30;
    g->cue=a->duel.song;g->sound=SILENT;
    g->title_time=0;
}
void story_resume(Adventure *a,Game *g) {
    Story *s=&a->story;
    a->mode=PLAY_TOUR;
    s->fade=.24f;
    if(a->duel.demo==DUEL_PRIMA) {
        g->cue=MUSIC_PRIMA_AFTER;
        move(s,4.1f,false,LINE_PRIMA_5);
        to(s,93.5f,145.3f);
    } else {
        party_set_item(party_at(&a->party,0),BAG_ORAN_BERRY);
        g->cue=MUSIC_TOUR;
        s->dragon=g->dratini=false;
        if(a->starter==BD_DRATINI_PARTNER) {face(s);say(a,LINE_TOUR_13);}
        else {
            move(s,4.3f,false,a->starter==BD_EEVEE_PARTNER?LINE_TOUR_6:LINE_TOUR_8);
            to(s,165.5f,187.5f);
        }
    }
}
static void keyboard(Story *s,bool nickname) {
    s->line=nickname?LINE_NICKNAME:LINE_IVY_SPEECH_2;
    s->ask=ASK_KEYBOARD;
    s->choice=0;
    s->naming=nickname;
    s->name[0]=0;
}
static void type_name(Adventure *a,Game *g,MenuInput key) {
    Story *s=&a->story;
    int n=(int)strlen(s->name),max=s->naming?10:7;
    int x=(s->choice%STORY_COLUMNS+key.x+STORY_COLUMNS)%STORY_COLUMNS;
    int y=(s->choice/STORY_COLUMNS+key.y+STORY_ROWS)%STORY_ROWS;
    s->choice=x+y*STORY_COLUMNS;
    if(key.back) {
        g->sfx=SFX_READ_TEXT_2;
        if(n)s->name[n-1]=0;
        else if(north_typed(a,g,false))return;
        else {
            s->ask=s->naming?ASK_YES:ASK_NAME;
            s->choice=s->naming?0:1;
        }
    } else if(key.start && n) {
        while(n && s->name[n-1]==' ')s->name[--n]=0;
        if(!n)return;
        g->sfx=SFX_READ_TEXT_2;
        if(north_typed(a,g,true))return;
        if(s->script==GIFT_NAME) {island_receive(a,g,s->name);return;}
        if(s->naming)party_set_nickname(party_at(&a->party,0),s->name);
        else memcpy(a->name,s->name,n+1);
        s->ask=ASK_NONE;s->line=LINE_NONE;
        after_name(a,g);
    } else if(key.ok && n<max) {
        char c=story_letter(s->choice);
        if(!n && c==' ')return;
        g->sfx=SFX_READ_TEXT_2;
        s->name[n]=c;s->name[n+1]=0;
        if(!n && s->choice<26)s->choice+=26;
    }
}

// Complete a script command only after the last page of its text. In
// particular, advancing through a gift never repeats a bag/party change.
static float chair_front(float sit);
static void answer(Adventure *a,Game *g,int choice) {
    Story *s=&a->story;
    LineId line=s->line;
    bool yes=choice==0;
    if(story_lookout(s))shore_bind(g);
    s->line=LINE_NONE;s->ask=ASK_NONE;
    g->sfx=SFX_READ_TEXT_2;
    if(line==LINE_COUNT) {
        island_answer(a,g,choice);
        if(!s->line && !s->ask && a->mode!=PLAY_BATTLE) {
            s->focus=0;
            if(a->mode==PLAY_FIELD)g->dialog=-1;
        }
        return;
    }
    switch(line) {
    case LINE_IVY_SPEECH_1:say(a,LINE_IVY_SPEECH_2);break;
    case LINE_IVY_SPEECH_2:
        if(!choice)keyboard(s,false);
        else {
            strcpy(a->name,story_text(LINE_NAME_NEW+choice));
            say(a,LINE_IVY_SPEECH_3);
        }
        break;
    case LINE_IVY_SPEECH_3:
        // If the player pages quickly, finish the practice catch before
        // presenting the same Ball and releasing Butterfree.
        s->display_time=s->ball_time<0?0:s->ball_time-IVY_TOSS_DURATION;
        say(a,LINE_IVY_SPEECH_4);
        break;
    case LINE_IVY_SPEECH_4:say(a,LINE_IVY_SPEECH_5);break;
    case LINE_IVY_SPEECH_5:say(a,LINE_IVY_SPEECH_6);break;
    case LINE_IVY_SPEECH_6:say(a,LINE_IVY_SPEECH_7);break;
    case LINE_IVY_SPEECH_7:
        a->mode=PLAY_FLYOVER;
        arrival_start(g);
        s->fade=.35f;
        break;
    case LINE_MOM_HELLO:say(a,LINE_MOM_DOLL);break;
    case LINE_MOM_DOLL:
        a->doll=choice?BD_EEVEE_PARTNER:BD_PIKACHU_PARTNER;
        a->mom=true;
        say(a,LINE_MOM_GOOD_LUCK);
        break;
    case LINE_MOM_GOOD_LUCK:
        g->cue=0;
        move(s,2.25f,false,MOVE_HOME);to(s,7.45f,4.57f);to(s,7-chair_front(0),4.57f);to(s,7-chair_front(0),4);
        break;
    case LINE_MOM_STARTER:case LINE_MOM_FIRST_BADGE:
        party_heal(&a->party);g->sfx=SFX_POTION;
        break;
    case LINE_CROSS_1:
        // Hold the last page while Cross notices Orange behind him.
        s->line=line;
        g->cross_turn=.001f;
        break;
    case LINE_CROSS_2: {
        // The northern edge of the spit is only two tiles deep. Keep
        // the landing in the shallows even after an approach by board.
        float landing=s->hero.z>165.0f?164.30f:165.58f;
        g->hop_x=fminf(s->hero.x,218.05f)-s->hero.x;
        g->hop_z=landing-s->hero.z;
        g->hop=1;
        move(s,-hypotf(g->hop_x,g->hop_z)/HOP_SECONDS,false,MOVE_SHOVE);
        to(s,s->hero.x+g->hop_x,landing);
        g->sound=STEP;
        break;
    }
    case LINE_IVY_INTRO:
        g->cue=MUSIC_TOUR;
        move(s,2.85f,true,LINE_IVY_CHOOSE);to(s,2,2);to(s,10,2);
        break;
    case LINE_IVY_CHOOSE:
        s->host.dir=DOWN;s->selecting=true;g->cue=MUSIC_LAB;
        break;
    case LINE_IVY_WALK_OFFER:
        if(yes)say(a,LINE_IVY_LETS_GO);
        else {move(s,-2.3f,false,MOVE_COUNTER);to(s,7.5f,s->hero.z);}
        break;
    case LINE_IVY_NOT_YET:move(s,-2.3f,false,MOVE_COUNTER);to(s,9,4);break;
    case LINE_IVY_LETS_GO:
        g->cue=MUSIC_TOUR;
        move(s,-3.1f,false,MOVE_WALK);to(s,6,2);to(s,9,2);
        break;
    case LINE_TAKE_CHARMANDER:case LINE_TAKE_SQUIRTLE:case LINE_TAKE_BULBASAUR:
        if(yes)say(a,LINE_IVY_APPROVE);
        else {s->preview=0;say(a,LINE_IVY_DECLINE);}
        break;
    case LINE_IVY_APPROVE:
        if(adventure_partner(a,g,s->preview)) {
            say(a,LINE_RECEIVED_STARTER);g->sfx=SFX_CAUGHT_MON;
        }
        break;
    case LINE_RECEIVED_STARTER:
        if(a->menu.skip_nicknames)after_name(a,g);
        else say(a,LINE_NICKNAME);
        break;
    case LINE_NICKNAME:case LINE_NICKNAME_PIKACHU:case LINE_NICKNAME_EEVEE:case LINE_NICKNAME_DRATINI:
        if(yes)keyboard(s,true);
        else if(s->script==GIFT_NAME)island_receive(a,g,NULL);
        else after_name(a,g);
        break;
    case LINE_TOUR_1:
        move(s,4.6f,true,LINE_TOUR_2);to(s,191.5f,153.5f);to(s,173.5f,153.5f);
        break;
    case LINE_TOUR_2:
        move(s,4.6f,true,LINE_TOUR_3);to(s,173.5f,162);to(s,169.5f,162);to(s,169.5f,173.5f);
        break;
    case LINE_TOUR_3:
        move(s,4.6f,true,a->cross?LINE_TOUR_9:LINE_TOUR_4);
        to(s,169.5f,177.5f);to(s,168.5f,177.5f);to(s,168.5f,183.5f);
        if(a->cross) {
            to(s,173.5f,183.5f);to(s,173.5f,197.5f);to(s,211.5f,197.5f);
        } else {to(s,165.5f,183.5f);to(s,165.5f,187.5f);}
        break;
    case LINE_TOUR_4:
        move(s,4.1f,false,LINE_TOUR_5);to(s,159.5f,187.5f);break;
    case LINE_TOUR_5:case LINE_TOUR_12:lesson(a,g,false);break;
    case LINE_TOUR_9:g->cry=BD_DRATINI;say(a,LINE_TOUR_10);break;
    case LINE_TOUR_10:
        s->dragon=true;
        move(s,4.6f,true,LINE_TOUR_11);
        to(s,211.5f,196.5f);to(s,207.5f,196.5f);
        to(s,207.5f,195.5f);to(s,195.5f,195.5f);
        break;
    case LINE_TOUR_11:face(s);say(a,LINE_TOUR_12);break;
    case LINE_TOUR_6:case LINE_TOUR_8:case LINE_TOUR_13:say(a,LINE_RECEIVED_ALT);g->sfx=SFX_CAUGHT_MON;break;
    case LINE_RECEIVED_ALT:
        if(a->menu.skip_nicknames) {after_name(a,g);break;}
        say(a,a->starter==BD_DRATINI_PARTNER?LINE_NICKNAME_DRATINI:
              a->starter==BD_PIKACHU_PARTNER?LINE_NICKNAME_PIKACHU:LINE_NICKNAME_EEVEE);
        break;
    case LINE_TOUR_7:return_to_lab(a,g);break;
    case LINE_IVY_DIRECTIONS:a->dex=true;g->sound=GOT;say(a,LINE_GOT_DEX);break;
    case LINE_GOT_DEX:say(a,LINE_IVY_RESEARCH);break;
    case LINE_IVY_RESEARCH:s->downstairs=true;g->sound=OPEN;say(a,LINE_IVY_ERRAND);break;
    case LINE_IVY_ERRAND:
        move(s,2.35f,true,MOVE_BASEMENT);to(s,0,4);to(s,0,5);break;
    case LINE_IVY_GS_BALL:s->hero.dir=UP;break;
    case LINE_IVY_TAKE_GS:move(s,-2.3f,false,MOVE_FROM_GS);to(s,2,2);break;
    case LINE_GOT_GS:say(a,LINE_STORED_GS);break;
    case LINE_STORED_GS:face(s);say(a,LINE_IVY_FAREWELL);break;
    case LINE_IVY_FAREWELL:
        move(s,2.65f,false,MOVE_LAB);to(s,3,4);to(s,0,4);to(s,0,5);break;
    case LINE_LAB_HEAL:if(yes)lab_heal(a,g);break;
    case LINE_LAB_LOG_1:if(yes)say(a,LINE_LAB_LOG_2);break;
    case LINE_LAB_LOG_2:case LINE_LAB_LOG_3:
        s->log=line+1;say(a,LINE_LAB_LOG_CONTINUE);break;
    case LINE_LAB_LOG_CONTINUE:if(yes)say(a,s->log);break;
    case LINE_BASEMENT_PC:if(yes)say(a,LINE_BASEMENT_EMAIL);break;
    case LINE_NEIGHBOR:
        if(bag_add(&a->bag,BAG_SEA_MAP,1)) {say(a,LINE_GOT_MAP);g->sound=GOT;}
        break;
    case LINE_GOT_MAP:say(a,LINE_STORED_MAP);break;
    case LINE_STORED_MAP:say(a,LINE_NEIGHBOR_AFTER);break;
    case LINE_FAITH:if(yes)island_edit(&g->clock);break;
    case LINE_HOPE:if(choice<3)say(a,LINE_HOPE_FORMS+choice);break;
    case LINE_HOPE_FORMS:case LINE_HOPE_ABILITIES:case LINE_HOPE_SPECIAL:say(a,LINE_HOPE);break;
    case LINE_PRIMA_1:
        if(bag_add(&a->bag,BAG_POKE_BALL,5)) {say(a,LINE_GOT_BALLS);g->sound=GOT;}
        break;
    case LINE_GOT_BALLS:say(a,LINE_STORED_BALLS);break;
    case LINE_STORED_BALLS:say(a,LINE_PRIMA_2);break;
    case LINE_PRIMA_2:say(a,LINE_PRIMA_3);break;
    case LINE_PRIMA_3:say(a,yes?LINE_PRIMA_4:LINE_PRIMA_6);break;
    case LINE_PRIMA_4:
        move(s,3.4f,false,MOVE_LESSON);to(s,93.5f,142);break;
    case LINE_PRIMA_5:say(a,LINE_PRIMA_6);break;
    case LINE_PRIMA_6:
        move(s,4.5f,false,MOVE_PRIMA);to(s,100.65f,145.4f);to(s,104.5f,145.4f);break;
    default:break;
    }
    if(s->line==LINE_NONE && s->ask==ASK_NONE && !s->length) {
        s->focus=0;
        if(a->mode==PLAY_FIELD)g->dialog=-1;
    }
}

bool story_printing(const Story *s) {
    return s->page[0][s->shown[0]] || s->page[1][s->shown[1]];
}

// Reveal glyphs within the pre-wrapped lines. The first button press
// finishes printing. Only the next press can accept a choice or turn a page.
static bool print_dialogue(Story *s,unsigned rate,bool skip,float dt) {
    if(!rate || !story_printing(s))return false;
    s->reveal+=dt*text_per_second(rate);
    for(int row=0;row<2;row++) {
        const char *p=s->page[row]+s->shown[row];
        while(*p && (skip || s->reveal>=1)) {
            advance(&p);
            if(!skip)s->reveal-=1;
        }
        s->shown[row]=(uint8_t)(p-s->page[row]);
        if(*p)break;
    }
    if(!story_printing(s))s->repeat=fmaxf(.19f,s->repeat);
    return true;
}

static void dialogue(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Story *s=&a->story;
    if(s->line==LINE_COUNT && s->wait>0) {island_wait(a,g,dt);return;}
    if(s->line==LINE_CROSS_1 && g->cross_turn>0) {
        g->cross_turn+=dt;
        if(g->cross_turn>=.92f) {
            g->gaze=g->cross_turn=0;
            face(s);
            say(a,LINE_CROSS_2);
        }
        return;
    }
    if(s->ask==ASK_KEYBOARD) {type_name(a,g,k);return;}
    s->repeat-=dt;
    if(print_dialogue(s,a->menu.text_rate,k.ok || k.back || c.fast,dt))return;
    if(s->repeat>0 && badge_page(s))return;
    if(s->text[s->offset] || !s->ask) {
        if(k.ok || k.back || (c.fast && s->repeat<=0)) {
            if(s->text[s->offset]) {story_page(s);g->sfx=SFX_READ_TEXT_2;}
            else answer(a,g,0);
        }
    } else {
        int count=s->ask==ASK_ISLAND?s->options:story_options(s->ask);
        int step=k.y?k.y:k.x;
        if(step)s->choice=(s->choice+step+count)%count;
        if(k.ok)answer(a,g,s->choice);
        else if(k.back && (s->ask==ASK_YES || s->ask==ASK_HOPE || s->ask==ASK_ISLAND))answer(a,g,count-1);
    }
}


static void arrive(Adventure *a,Game *g,int target) {
    Story *s=&a->story;
    s->length=s->next=0;
    s->elapsed=0;
    switch(target) {
    case MOVE_HOME:s->host.dir=LEFT;s->host.stride=0;s->focus=0;break;
    case MOVE_WALK:
        move(s,3.f,true,MOVE_TOUR);
        to(s,10,3);to(s,2,3);to(s,2,7);
        break;
    case MOVE_TOUR:begin_tour(a,g);break;
    case MOVE_COUNTER:s->focus=0;s->hero.dir=RIGHT;break;
    case MOVE_BASEMENT:
        enter(a,g,ROOM_LAB_B1,0,5,RIGHT);
        s->host=player(1,5,RIGHT,ACT_IVY);
        move(s,2.65f,true,LINE_IVY_GS_BALL);
        to(s,2,5);to(s,2,2);to(s,3,2);break;
    case MOVE_LAB:s->host=(StoryActor){0};s->focus=0;break;
    case MOVE_FROM_GS:s->hero.dir=UP;s->focus=0;break;
    case MOVE_SHOVE:
        g->hop=0;
        s->hero.dir=DOWN;
        move(s,5.45f,false,MOVE_RETURN);
        float pass=s->hero.z<165?165.5f:164.4f;
        to(s,219.5f,pass);to(s,216.25f,pass);
        to(s,211.5f,165.5f);to(s,209.5f,165.5f);
        to(s,209.5f,159.5f);to(s,207.5f,159.5f);
        break;
    case MOVE_LESSON:lesson(a,g,true);break;
    case MOVE_PRIMA:case MOVE_RETURN:
        if(target==MOVE_RETURN)a->cross=true;
        else a->prima=true;
        a->mode=PLAY_FIELD;
        g->cue=g->guest=0;
        g->npc_stride=g->speed=g->stride=g->framing=0;
        g->sailing=tile(g->x,g->z)=='~';
        g->guest_speaking=false;
        s->focus=0;
        break;
    default:
        s->focus=1;
        face(s);
        if(target==LINE_TOUR_9) {g->cue=0;s->host.dir=s->hero.dir=DOWN;}
        if(target==LINE_TOUR_11)s->host.dir=s->hero.dir=LEFT;
        if(target==LINE_MOM_HELLO || target==LINE_PRIMA_1)g->wave_time=1.84f;
        say(a,target);
    }
}

// Invert the forward ankle travel in tools/rig.py's sit_down clip.
// Stand at the front of the cushion and settle backward onto the seat.
static float seat_blend(float t) {
    t=fminf(1,fmaxf(t,0));
    return t*t*(3-2*t);
}
static float chair_front(float sit) {
    return .313f*(1-seat_blend((sit-.16f)/.70f));
}

static void route(Adventure *a,Game *g,float dt) {
    Story *s=&a->story;
    StoryActor *m=s->speed<0?&s->hero:&s->host;
    if(m->sit>0) {
        // Mom rises while Orange takes her last step off the carpet.
        // Then Mom walks around the chair back, clear of the handrail.
        if(s->arrive==LINE_MOM_HELLO) {
            StoryActor *h=&s->hero;
            if(h->z<4)walk(h,h->x,fminf(4,h->z+2.f*dt),INDOORS,dt);
            else {walk(h,h->x,h->z,INDOORS,dt);h->dir=turn(h->dir,LEFT,dt);}
        }
        m->sit=fmaxf(0,m->sit-2*dt);
        m->x=7-chair_front(m->sit);
        return;
    }
    Waypoint p=s->path[s->next];
    float x=p.x-m->x,z=p.z-m->z;
    float d=sqrtf(x*x+z*z),step=fabsf(s->speed)*dt;
    float units=s->room==ROOM_OUTSIDE?1:INDOORS;
    float r=d<=step?1:step/d;
    walk(m,d<=step?p.x:m->x+r*x,d<=step?p.z:m->z+r*z,units,dt);
    if(s->arrive==LINE_MOM_HELLO)s->hero.dir=turn(s->hero.dir,LEFT,dt);
    if(s->arrive==MOVE_HOME && s->next+1==s->length)m->dir=turn(m->dir,LEFT,dt);
    if(s->arrive==MOVE_SHOVE) {
        g->hop=fmaxf(0,g->hop-dt/HOP_SECONDS);
        m->dir=atan2f(s->host.x-m->x,s->host.z-m->z);
    }
    if(s->leading) {
        float gap=s->room==ROOM_OUTSIDE?1.85f:1;
        StoryActor *h=&s->hero;
        float dx=m->x-h->x,dz=m->z-h->z;
        float dist=sqrtf(dx*dx+dz*dz);
        float f=dist<=gap?0:fminf(step*1.34f,dist-gap)/dist;
        walk(h,h->x+dx*f,h->z+dz*f,units,dt);
    } else {
        StoryActor *other=m==&s->hero?&s->host:&s->hero;
        walk(other,other->x,other->z,units,dt);
        if(a->mode==PLAY_TOUR && s->arrive!=MOVE_SHOVE && s->arrive!=MOVE_RETURN)
            other->dir=turn(other->dir,atan2f(m->x-other->x,m->z-other->z),dt);
    }
    if(d<=step && ++s->next>=s->length) {
        // Restore exact tile centres at the end of an indoor follow.
        // Free movement within the room uses fractional coordinates.
        if(s->leading && s->room!=ROOM_OUTSIDE) {
            s->hero.x=roundf(s->hero.x);s->hero.z=roundf(s->hero.z);
            if(s->arrive==LINE_IVY_GS_BALL) {s->hero.x=2;s->hero.z=2;}
            if(s->arrive==LINE_IVY_CHOOSE) {s->hero.x=9;s->hero.z=2;}
        }
        arrive(a,g,s->arrive);
    }
}

// Object and background events in the six starting rooms.
static const uint16_t starters[3]={BD_BULBASAUR,BD_CHARMANDER,BD_SQUIRTLE};
static int occupant(const Story *s,int x,int z) {
    if(s->host.role && x==roundf(s->host.x) && z==roundf(s->host.z))return 1;
    if(s->helper.role && x==roundf(s->helper.x) && z==roundf(s->helper.z))return 2;
    for(int i=0;i<s->visitors;i++)if(x==roundf(s->visitor[i].x) && z==roundf(s->visitor[i].z))return 3+i;
    return 0;
}
// The appliance object numbers are also purchase bits in Curio Shop.
// Match their original downstairs positions before handling ordinary
// furniture. The fan sits on the solid dining table.
static int home_purchase(const Adventure *a,int x,int z) {
    for(int i=0;i<5;i++)
        if(home_appliances[i].x==x && home_appliances[i].z==z && curio_purchased(a,i+2))return i+2;
    return 0;
}
static int interaction(const Adventure *a,int x,int z) {
    const Story *s=&a->story;
    int hit=occupant(s,x,z);
    if(island_room(s->room)) {
        if(hit)return LINE_COUNT;
        if(island_prop(s,x,z) || island_bg(a,x,z))return LINE_COUNT+1;
        int t=indoor_collision(s->room,x,z);
        if(t>=IN_BOOKSHELF && t<=IN_PC_2F_SIGN)return LINE_COUNT+1;
        return LINE_NONE;
    }
    switch(s->room) {
    case ROOM_HOME_2F:
        if(z==1 && x==5)return LINE_HOME_BOOKS;
        if(z==0 && x==6)return LINE_NEIGHBOR_MAP;
        break;
    case ROOM_HOME_1F:
        if(hit)return !a->mom?LINE_MOM_HELLO:
                      (a->islands.flags&IS_CISSY)?LINE_MOM_FIRST_BADGE:
                      a->starter?LINE_MOM_STARTER:LINE_MOM_DEFAULT;
        if(home_purchase(a,x,z))return LINE_COUNT+1;
        if(z==1 && x>=0 && x<=2)return LINE_HOME_STOVE+x;
        if(z==1 && x==6)return LINE_HOME_TV;
        break;
    case ROOM_LAB:
        if(hit)return a->mission?LINE_IVY_AFTER_GS:LINE_IVY_CHOOSE;
        if(z==1) {
            if(x>=11 && x<=13) {
                static const int ball[]={LINE_TAKE_BULBASAUR,LINE_TAKE_CHARMANDER,LINE_TAKE_SQUIRTLE};
                if(!a->starter)return ball[x-11];
                return a->starter==starters[x-11]?LINE_NONE:LINE_OTHER_BALL;
            }
            if(x==2 || x==3)return a->starter?LINE_LAB_HEAL:LINE_LAB_NO_HEAL;
            if(x==4 || x==5)return LINE_LAB_TV;
            if(x==8 || x==9)return LINE_LAB_BOOKS;
            if(x==14)return LINE_LAB_TRASH;
        }
        if(z==5 && x==12)return LINE_LAB_POSTER;
        if(z==5 && x==14)return LINE_LAB_LOG_1;
        if(indoor_collision(s->room,x,z)==IN_COUNTER)return LINE_LAB_GYARADOS;
        break;
    case ROOM_LAB_B1:
        if(hit==1)return LINE_IVY_TAKE_GS;
        if(hit==2)return LINE_CHARITY;
        if(z==1 && x==2 && !a->mission)return LINE_GOT_GS;
        if(z==1 && (x==4 || x==5))return LINE_BASEMENT_TV;
        if(z==1 && x==0)return LINE_BASEMENT_PC;
        break;
    case ROOM_NEIGHBOR:
        if(hit)return bag_quantity(&a->bag,BAG_SEA_MAP)?LINE_NEIGHBOR_AFTER:LINE_NEIGHBOR;
        if(x==3 && z==3 && !bag_quantity(&a->bag,BAG_SEA_MAP))return LINE_NEIGHBOR_MAP;
        break;
    case ROOM_IVY_HOUSE:
        if(hit)return hit==1?LINE_HOPE:LINE_FAITH;
        if(z==1 && (x==4 || x==5))return LINE_HOME_BOOKS;
        break;
    }
    return LINE_NONE;
}
static int target_at(const Adventure *a,int *tx,int *tz) {
    const Story *s=&a->story;
    // From a dining chair A addresses the person sharing this table.
    // Ignore the map and other nearby scenery until we stand up.
    if(s->chair.state!=SEAT_FREE) {
        if(s->chair.state!=SEAT_REST)return LINE_NONE;
        float best=100;
        for(int i=1;i<=s->visitors+2;i++) {
            const StoryActor *m=i==1?&s->host:i==2?&s->helper:&s->visitor[i-3];
            if(m->sit<1 || !m->role)continue;
            float dist=hypotf(m->x-s->hero.x,m->z-s->hero.z);
            if(dist<=3.2f && dist<best) {*tx=roundf(m->x);*tz=roundf(m->z);best=dist;}
        }
        return best<100?interaction(a,*tx,*tz):LINE_NONE;
    }
    float fx=sinf(s->hero.dir),fz=cosf(s->hero.dir);
    int x=roundf(s->hero.x),z=roundf(s->hero.z),best=LINE_NONE;
    float score=10;
    for(int j=z-1;j<=z+1;j++)for(int i=x-1;i<=x+1;i++) {
        int id=interaction(a,i,j);
        if(!id)continue;
        float dx=i-s->hero.x,dz=j-s->hero.z;
        float d2=dx*dx+dz*dz,dot=dx*fx+dz*fz;
        if(d2>2.26f || dot<-.25f)continue;
        float next=d2-.6f*dot;
        if(next<score) {score=next;best=id;*tx=i;*tz=j;}
    }
    // The nurse, cashier and gate attendant can be addressed across
    // their counters. An intervening person remains a closer target.
    if(island_room(s->room)) {
        int a1=0,b1=0;
        if(fabsf(fx)>fabsf(fz))a1=fx>0?1:-1;
        else b1=fz>0?1:-1;
        int u=x+a1,v=z+b1;
        if(!indoor_walkable(s->room,u,v) && !occupant(s,u,v)) {
            if(occupant(s,u+a1,v+b1)) {
                *tx=u+a1;*tz=v+b1;
                return LINE_COUNT;
            }
        }
    }
    return best;
}
// The first three messages for each pair of binoculars are the day,
// evening and night observations. A look from the side stays indoors.
int story_lookout(const Story *s) {
    if(s->line!=LINE_COUNT || !s->talk_line)return 0;
    int base,area;
    switch(s->room) {
        case ROOM_ROUTE_51_GATE_2F:base=ISLE_TangeloJungleRoute51Gate2FBinocularsDayText;area=ROUTE52;break;
        case ROOM_ROUTE_52_GATE_2F:
            base=ISLE_TangeloJungleRoute52Gate2FBinocularsDayText;
            area=s->talk_line==base+2?MIKAN:THICKET;
            break;
        case ROOM_ROUTE_53_GATE_2F:base=ISLE_MikanIslandRoute53Gate2FBinocularsDayText;area=THICKET;break;
        default:return 0;
    }
    return (unsigned)(s->talk_line-base)<3?area:0;
}
int story_target(const Adventure *a) {
    int x=0,z=0;
    return target_at(a,&x,&z);
}
static void inspect(Adventure *a,Game *g) {
    Story *s=&a->story;
    int x=0,z=0;
    int id=target_at(a,&x,&z);
    if(!id)return;
    if(!s->hero.sit)s->hero.dir=atan2f(x-s->hero.x,z-s->hero.z);
    s->focus=occupant(s,x,z);
    if(s->focus) {
        StoryActor *who=resident_actor(s,s->focus);
        if(!who->sit)who->dir=s->hero.dir+PI;
        g->wave_time=1.84f;
    }
    g->sfx=SFX_READ_TEXT_2;
    if(island_room(s->room)) {island_inspect(a,g,x,z);return;}
    if(id==LINE_FAITH && (a->north.gear&(NORTH_PHONE|NORTH_FAITH))==NORTH_PHONE) {
        ask(a,ISLE_FaithOfferNumberText,N_FAITH);
        return;
    }
    if(s->room==ROOM_HOME_1F && id==LINE_COUNT+1) {
        s->object=home_purchase(a,x,z);
        caption(a,NULL,"Which PokÃ©mon will use this appliance?",HOME_APPLIANCE,false);
        s->options=0;
        for(int i=0;i<party_count(&a->party);i++) {
            char name[PARTY_NAME_SIZE];
            party_name(party_at(&a->party,i),name);
            option(s,name,i+1);
        }
        option(s,"Cancel",0);
        return;
    }
    if(id>=LINE_TAKE_CHARMANDER && id<=LINE_TAKE_BULBASAUR) {
        s->preview=starters[x-11];s->yaw=0;g->cry=s->preview;
    }
    if(id==LINE_LAB_GYARADOS)g->cry=130;
    if(id==LINE_GOT_GS) {
        if(!bag_add(&a->bag,BAG_GS_BALL_KEY,1))return;
        a->mission=true;g->sound=GOT;
    }
    if(id==LINE_MOM_HELLO)g->cue=MUSIC_MOM;
    say(a,id);
}
// Both stool pairs share the table's two rows. Start from clear floor
// and remember the approach point, so standing always returns to a
// walkable spot, even in the narrow space by the kitchen divider.
static bool chair_step(Story *s,Controls c,float dt) {
    Chair *chair=&s->chair;
    StoryActor *p=&s->hero;
    float len=hypotf(c.right,c.up);
    if(chair->state!=SEAT_FREE) {
        if(len<.27f)chair->released=true;
        if(chair->state==SEAT_REST &&
           (c.cancel || (len>.32f &&
            (chair->released || c.right*chair->dx-c.up*chair->dz<0))))
            chair->state=SEAT_LEAVE;
        bool leaving=chair->state==SEAT_LEAVE;
        chair->time=fminf(1,fmaxf(0,chair->time+dt*(leaving?-1.f:1.f)/.80f));
        // First sidestep onto the open floor between table and chair.
        // Reverse the same path only after both knees have straightened.
        float t=chair->time/.375f,side=chair->facing>0?1:-1;
        float sit=fminf(1,fmaxf(0,(chair->time-.375f)/.625f));
        float front=chair->x+side*chair_front(sit);
        float x=chair->from_x+(front-chair->from_x)*seat_blend(t*1.46f);
        float z=chair->from_z+(chair->z-chair->from_z)*seat_blend((t-.25f)/.75f);
        if(chair->facing==DOWN) {
            // The gate benches, settee and Center stools face the aisle.
            x=chair->from_x+(chair->x-chair->from_x)*seat_blend(t*1.46f);
            z=chair->from_z+(chair->z+chair_front(sit)-chair->from_z)*seat_blend((t-.25f)/.75f);
        } else if((chair->x-chair->from_x)*side>.28f) {
            // Come around the free end if approached from the chair back.
            float edge=chair->z+(chair->z==4?.54f:-.54f);
            float offset=seat_blend(t*3)*(1-seat_blend((t-.68f)/.32f));
            z+=(edge-z)*offset;
            x=chair->from_x+(front-chair->from_x)*seat_blend((t-.24f)/.52f);
        }
        p->dir=turn(p->dir,leaving && t<1?atan2f(-chair->dx,-chair->dz):chair->facing,dt);
        p->phase+=hypotf(x-p->x,z-p->z)*INDOORS/(2*WALK_STEP);
        p->stride=t<1?.52f*(1-fabsf(t*2-1)):0;
        p->x=x;p->z=z;p->sit=sit;
        if(chair->time>=1)chair->state=SEAT_REST;
        if(chair->time<=0) {
            *chair=(Chair){.blocked=true};
            p->sit=0;
        }
        return true;
    }
    if(len<.27f) {
        *chair=(Chair){0};
        return false;
    }
    int best=0,bx=0,bz=0,seat=0;
    float nearest=.72f*.72f;
    int cx=roundf(p->x),cz=roundf(p->z);
    for(int z=cz-1;z<=cz+1;z++)for(int x=cx-1;x<=cx+1;x++) {
        int facing=indoor_chair(s->room,x,z);
        if(!facing || occupant(s,x,z) || island_prop(s,x,z))continue;
        float u=x-p->x,v=z-p->z,d=u*u+v*v;
        if(!indoor_walkable(s->room,x,z)) {
            // The two Center couch cells are solid in the source. Settle
            // from the open east side only, never across an armrest.
            if(x || !clinic(s->room) || c.right>-.76f*len || fabsf(v)>.409f)continue;
            if(!best)nearest=.936f*.936f;
        }
        if(d>nearest || u*c.right-v*c.up<.68f*len*sqrtf(d))continue;
        nearest=d;best=1+z*indoor_width(s->room)+x;
        bx=x;bz=z;seat=facing;
    }
    if(!best) {
        chair->press=0;
        chair->target=0;
        chair->blocked=false;
        return false;
    }
    if(chair->target!=best)chair->press=0;
    chair->target=best;
    if(chair->blocked)return true;
    walk(p,p->x,p->z,INDOORS,dt);
    chair->press+=dt;
    if(chair->press>=.19f) {
        chair->from_x=p->x;chair->from_z=p->z;
        chair->x=bx;chair->z=bz;
        chair->facing=seat==2?DOWN:seat==1?RIGHT:LEFT;
        chair->dx=c.right/len;chair->dz=-c.up/len;
        chair->state=SEAT_ENTER;
    }
    return true;
}

#include "radio_walk.inc"

static bool open_space(const Adventure *a,float x,float z) {
    const Story *s=&a->story;
    // Apply physical collision even for a very light or glancing push.
    int cx=roundf(x),cz=roundf(z);
    if(indoor_chair(s->room,cx,cz)) {
        float u=x-cx,v=z-cz;
        if(u*u+v*v<.22f)return false;
    }
    const float r=.19f;
    for(int j=floorf(z+.5f-r);j<=floorf(z+.5f+r);j++)
        for(int i=floorf(x+.5f-r);i<=floorf(x+.5f+r);i++)
            if(!indoor_walkable(s->room,i,j) || occupant(s,i,j) || island_prop(s,i,j) ||
               (s->room==ROOM_HOME_1F && home_purchase(a,i,j)) ||
               (s->room==ROOM_RADIO_LOBBY && i==11 && j==10 && !(radio_layout(a)&RADIO_STAIRS)) ||
               (s->room==ROOM_CURIO_SHOP && i==9 && j>=8 && !curio_purchased(a,9)))return false;
    return true;
}
static void inside(Adventure *a,Game *g,Controls c,float dt) {
    Story *s=&a->story;
    if(island_room(s->room)) {
        if(radio_spin(s,g,dt))return;
        bool landing=s->jump>0;
        if(gym_jump(s,g,dt))return;
        if(s->period!=island_period(&g->clock) && s->chair.state==SEAT_FREE)island_cast(a,g);
        if(island_indoor_step(a,g,dt))return;
        // Morgan and Logan watch intermediate pads. Continue uninterrupted
        // when the landing has no live challenge, or after the battle ends.
        if(landing && gym_jump(s,g,0))return;
    }
    if(c.reset) {records_open(a,g);return;}
    if(c.start) {start_open(a,g);return;}
    if(c.shortcut && s->chair.state==SEAT_FREE) {registered_use(a,g);return;}
    if(c.team || c.bag) {
        pack_open(&a->pack,NULL,c.bag || !a->party.count);
        g->sound=OPEN;
        return;
    }
    if(s->chair.state!=SEAT_FREE) {
        if(s->chair.state==SEAT_REST && c.action)inspect(a,g);
        else chair_step(s,c,dt);
        return;
    }
    if(c.action) {s->chair.press=0;inspect(a,g);return;}
    if(chair_step(s,c,dt))return;
    // Keep the house axes identical to the movement grid. Only the first
    // arrival has an establishing shot, which settles early on movement.
    if(s->room==ROOM_HOME_2F && s->room_reveal<3)
        s->room_reveal=fminf(3,s->room_reveal+dt*(c.right || c.up?4:1));
    StoryActor *p=&s->hero;
    float len=hypotf(c.right,c.up),x=p->x,z=p->z,dir=p->dir;
    if(len>STICK_CENTER) {
        float speed=fminf(1,(len-STICK_CENTER)/(.9f-STICK_CENTER))*4.55f;
        if(len<.56f)speed=fminf(2.f,speed);
        float delta=speed*dt/len;
        dir=atan2f(c.right,-c.up);
        if(open_space(a,x+c.right*delta,z))x+=c.right*delta;
        if(open_space(a,x,z-c.up*delta))z-=c.up*delta;
    }
    walk(p,x,z,INDOORS,dt);
    if(len>STICK_CENTER)p->dir=turn(p->dir,dir,dt);
    int u=roundf(x),v=roundf(z);
    const IndoorWarp *warp=indoor_warp(s->room,u,v);
    if(island_room(s->room)) {
        // A teleport pad on the southern edge is still a pad. It stays
        // latched after arrival until we step off, even on stick release.
        if(!warp || (len<STICK_CENTER && (warp->target==ROOM_OUTSIDE ||
           (v==indoor_height(s->room)-1 && indoor_collision(s->room,u,v)!=IN_WARP_PANEL))))
            s->door_lock=false;
        if(!s->door_lock && island_warp(a,g,warp,c))return;
        if(s->room==ROOM_RADIO_B1)radio_spin(s,g,0);
        else gym_jump(s,g,0);
        return;
    }
    if(!warp)s->door_lock=false;
    if(s->room==ROOM_HOME_1F && !a->mom && v>=4 && u>=10) {
        g->cue=MUSIC_MOM;s->focus=1;p->dir=LEFT;
        move(s,2.6f,false,LINE_MOM_HELLO);
        to(s,7-chair_front(0),4.57f);to(s,7.45f,4.57f);to(s,u-1.42f,4);return;
    }
    if(s->room==ROOM_LAB && s->selecting && !a->starter) {
        if(u<=6 && (v==2 || v==3)) {say(a,LINE_IVY_WALK_OFFER);return;}
        if(v>=5 && u==9) {say(a,LINE_IVY_NOT_YET);return;}
    }
    if(s->room==ROOM_LAB_B1 && !a->mission && (v>2 || u<2)) {
        say(a,LINE_IVY_TAKE_GS);return;
    }
    if(!warp || s->door_lock)return;
    switch(warp->target) {
    case ROOM_OUTSIDE:if(c.up<-.16f && z>=v-.07f)exit_door(a,g);break;
    case ROOM_HOME_1F:
        // Land on tile 11, slightly inboard so the descent follows the
        // carpet instead of brushing the handrail on the east wall.
        enter(a,g,ROOM_HOME_1F,10.78f,0,DOWN);
        break;
    case ROOM_HOME_2F:enter(a,g,ROOM_HOME_2F,7,0,DOWN);break;
    case ROOM_LAB_B1:if(s->downstairs)enter(a,g,ROOM_LAB_B1,0,5,UP);break;
    case ROOM_LAB:enter(a,g,ROOM_LAB,0,5,RIGHT);break;
    }
}


static void cast_guest(Game *g,const StoryActor *m,bool speaking) {
    g->guest=m->role;g->guest_x=m->x;g->guest_z=m->z;
    g->guest_dir=m->dir;g->guest_speaking=speaking;
    g->npc_stride=m->stride;g->npc_phase=m->phase;
}
static float cross_ease(float t,float start,float end) {
    float u=fminf(1,fmaxf(0,(t-start)/(end-start)));
    return u*u*(3-2*u);
}
static void outdoors(Story *s,Game *g,float dt) {
    cast_guest(g,&s->host,s->line && story_speaker(s->line));
    g->x=s->hero.x;g->z=s->hero.z;
    g->dir=g->facing=s->hero.dir;
    g->phase=s->hero.phase*(2*PI);g->stride=s->hero.stride;
    g->gait=0;g->speed=g->stride*WALK_SPEED;
    g->dratini=s->dragon;
    float x=s->host.x-g->x,z=s->host.z-g->z;
    float distance=hypotf(x,z);
    bool prima=s->host.role==ACT_PRIMA,cross=s->host.role==ACT_CROSS;
    float close=s->line && distance<(prima?5.9f:3.4f)?1:0;
    g->conversation+=(close-g->conversation)*fminf(1,dt*4);
    float pair=s->host.role==ACT_IVY && !s->dragon?1:0;
    // As Ivy leaves the trail, swing toward the grass so the reaction
    // reads over her shoulder and the trees stay behind Orange.
    float grass=pair*fminf(1,fmaxf(0,(distance-2.1f)/3.6f));
    g->talk_x=x*.5f;g->talk_z=z*.5f;
    g->framing+=(pair+.77f*grass-g->framing)*fminf(1,dt*6);
    g->talk_turn=0;
    float bearing=prima?.96f:s->dragon?.46f:fabsf(z)>fabsf(x)?.89f:.20f;
    // Cross starts turned toward the sea. As he faces Orange, arc to
    // her shoulder on the same side of their line of sight.
    if(cross) {
        float t=g->cross_turn;
        bearing=s->line==LINE_CROSS_2 || t>.42f?atan2f(x,z)-2.42f:.42f;
        if(t>0) {
            // Eyes, head, shoulders and finally a small pivot step. The
            // facing wraps through the camera side of the spit.
            float pivot=cross_ease(t,.38f,.91f);
            float end=atan2f(-x,-z);
            g->guest_dir=RIGHT+(end-RIGHT)*pivot;
            g->guest_speaking=false;
            g->npc_stride=.34f*sinf(PI*pivot);
            g->npc_phase=pivot;
            g->gaze=cross_ease(t,.07f,.35f)*(1-cross_ease(t,.54f,.88f));
        }
    }
    bearing+=(-.67f-bearing)*grass;
    g->yaw=turn(g->yaw,bearing,dt*(.17f+.12f*grass));
    g->tilt+=(.40f-.11f*grass-g->tilt)*fminf(1,dt*3);
    float pull=s->dragon?8.2f:close?5.75f:fminf(11.f,7.75f+distance*.32f)-1.67f*grass;
    if(close && cross)pull=4.72f;
    if(close && prima)pull=fmaxf(5.85f,distance*1.44f+.9f);
    g->distance+=(pull-g->distance)*fminf(1,dt*4.f);
}
static void meet(Adventure *a,Game *g,int who) {
    Story *s=&a->story;
    a->mode=PLAY_TOUR;
    s->room=ROOM_OUTSIDE;
    s->hero=player(g->x,g->z,g->facing,ACT_ORANGE);
    s->focus=1;
    g->nearby=g->dialog=-1;
    g->title_time=g->speed=g->stride=g->long_idle_mix=g->still_time=0;
    g->spin=(Spin){0};g->ride=g->bank=0;
    g->sailing=false;
    if(who==ACT_CROSS) {
        g->cross_turn=g->gaze=0;
        s->host=player(219.5f,165.5f,RIGHT,who);
        s->hero.dir=atan2f(s->host.x-g->x,s->host.z-g->z);
        say(a,LINE_CROSS_1);
    } else {
        g->cue=MUSIC_PRIMA;
        s->host=player(93.5f,141.5f,DOWN,who);
        move(s,3.65f,false,LINE_PRIMA_1);to(s,93.5f,145.5f);
    }
    outdoors(s,g,0);
}
static bool near_cross(const Game *g) {
    return hypotf(g->x-219.5f,g->z-165.5f)<2.02f;
}
// An A press may enter range during this same movement tick. Both paths
// need to dispatch the same door, never the generic spot description.
static bool field_door(Adventure *a,Game *g,int i) {
    if((unsigned)i>=(unsigned)spot_count || spots[i].type!=DOOR)return false;
    g->dialog=-1;
    if(field_district) {
        island_door(a,g,i);
        return true;
    }
    if(i==36 || i==37) {
        island_enter(a,g,ROOM_HANGAR,i==36?1:3);
        return true;
    }
    if(i>=30 && i<=34) {
        int room=i==30?ROOM_HOME_1F:i==31?ROOM_NEIGHBOR:i==32?ROOM_IVY_HOUSE:ROOM_LAB;
        // Keep quick play's recovery at the front door while letting
        // playtesters visit the house and talk to Mom in either mode.
        if(room==ROOM_HOME_1F && a->quick)party_heal(&a->party);
        enter(a,g,room,room==ROOM_IVY_HOUSE?4:2,7,UP);
        return true;
    }
    return false;
}

bool story_field(Adventure *a,Game *g,Controls c,MenuInput key,float dt) {
    Story *s=&a->story;
    if(g->climb) {
        if(g->sailing)cascade_step(s,g,dt);
        else climb_step(s,g,dt);
        return true;
    }
    if(s->line) {
        if(g->dialog>=0)update(g,(Controls){0},dt);
        else g->time+=dt;
        if(g->direction==CUT_POOL_LEAVE && g->dialog>=0) {
            float t=g->shot_time,delta=s->jump_x-s->jump_from_x;
            float u=cross_ease(t,0,.52f);
            g->x=s->jump_from_x+delta*u;
            if(t<.52f && delta) {
                g->dir=delta>0?RIGHT:LEFT;
                g->stride=fminf(1,7.3f*u*(1-u));
                g->phase=4.1f*fabsf(delta)*u;
            } else {
                g->stride=0;
                float x=spot_x(spots+g->dialog),z=spot_z(spots+g->dialog);
                g->dir=atan2f(x+(81.5f-x)*cross_ease(t,1.15f,2.38f)-g->x,
                              z+4*cross_ease(t,.58f,1.19f)-12*cross_ease(t,2.35f,3.88f)-g->z);
            }
        } else if(g->direction==CUT_GLANCE) {
            float t=g->cross_turn=g->shot_time;
            g->gaze=cross_ease(t,.07f,.35f)*(1-cross_ease(t,.54f,.88f));
        }
        dialogue(a,g,c,key,dt);
        if(!s->line)s->field_pick=0;
        return true;
    }
    g->guest=0;g->npc_stride=0;
    if(field_district && (s->period!=island_period(&g->clock) || s->interact_area!=g->area)) {
        island_flags(a,g);
    }
    if(field_district)g->guest=0;
    else if(!a->quick && !a->cross && !a->starter && g->x>190) {
        StoryActor m=player(219.5f,165.5f,RIGHT,ACT_CROSS);
        cast_guest(g,&m,false);
    } else if(!a->prima && a->mission && g->x<123) {
        StoryActor m=player(93.5f,141.5f,DOWN,ACT_PRIMA);
        cast_guest(g,&m,false);
    }
    if(g->clock.editing || g->dialog>=0 || g->hop || ice_moving(g))return false;
    if(g->map) {
        if(c.action && !a->quick && g->selection!=VALENCIA) {
            if(!a->starter)a->notice="Meet Professor Ivy before leaving Valencia.";
            else if(!a->prima && g->selection!=ROUTE)a->notice="Follow Route 49 west first.";
            else if(!bag_quantity(&a->bag,BAG_SEA_MAP))a->notice="Your neighbor has a map for you.";
            return a->notice!=NULL;
        }
        return false;
    }
    if(c.action && (dig_prompt(a,g) || tree_prompt(a,g)))return true;
    if(field_district)return island_field_input(a,g,c,dt);
    if(!c.action)return false;
    if(g->guest==ACT_CROSS && near_cross(g)) {meet(a,g,ACT_CROSS);g->sfx=SFX_READ_TEXT_2;return true;}
    if(g->guest==ACT_PRIMA && hypotf(g->x-93.5f,g->z-141.5f)<2) {
        meet(a,g,ACT_PRIMA);g->sfx=SFX_READ_TEXT_2;return true;
    }
    int i=g->nearby;
    if(i<0)return false;
    if(field_door(a,g,i))return true;
    return false;
}

bool story_crossing(Adventure *a,Game *g,float old_x,float old_z) {
    if(field_door(a,g,g->dialog))return true;
    if(field_district) {
        if(g->crossing || g->map)return false;
        return island_field_pass(a,g,old_x,old_z);
    }
    if(g->crossing)return false;
    static const LineId field_text[]={
        LINE_SIGN_HOME,LINE_SIGN_IVY,LINE_SIGN_LAB,LINE_SIGN_VALENCIA,LINE_SIGN_ROUTE,
        LINE_SIGN_TIPS,LINE_YOUNGSTER,LINE_FISHER,LINE_LASS,LINE_GATE_HELLO,LINE_NORTH_LASS
    };
    if(g->dialog>=0 && g->dialog<(int)(sizeof(field_text)/sizeof(*field_text))) {
        say(a,field_text[g->dialog]);return true;
    }
    if(a->quick || g->map || g->clock.editing || g->hop || g->dialog>=0)return false;
    if(!a->starter && (g->x<125.5f || g->z<ROUTE_Z)) {
        g->x=old_x;g->z=old_z;
        g->x=fmaxf(g->x,126.15f);
        g->z=fmaxf(g->z,ROUTE_Z+.3f);
        g->sailing=tile(g->x,g->z)=='~';g->title_time=0;
        g->area=area_at(g->x,g->z);field_visit(&g->visited,g->area);g->speed=g->stride=0;
        say(a,LINE_GATE_BLOCKED);
        return true;
    }
    // Cover the whole width of the converted trail. Analog movement can
    // pass between the tile centres used by the original coord_event.
    if(a->mission && !a->prima && g->x<95.1f && g->z>143.6f && g->z<151.5f && !g->sailing) {
        meet(a,g,ACT_PRIMA);
        return true;
    }
    if(a->mission && !a->prima && (g->x<91 || g->z<ROUTE_Z)) {
        g->x=fmaxf(old_x,91.24f);g->z=fmaxf(old_z,ROUTE_Z+.3f);
        g->sailing=tile(g->x,g->z)=='~';g->title_time=g->speed=g->stride=0;
        g->area=area_at(g->x,g->z);field_visit(&g->visited,g->area);
        a->notice="Someone is waiting on the west trail.";
        return true;
    }
    return false;
}
#include "lesson.inc"

bool story_indoor_gift(const Adventure *a,int room) {
    unsigned index=room==ROOM_TANGELO_SOUTH_HOUSE?0:room==ROOM_JUNGLE_HOUSE?1:
                   room==ROOM_THICKET_HOUSE?2:7;
    return (a->island_gifts>>index)&1;
}

void story_open(Adventure *a,Game *g) {
    a->mode=PLAY_TITLE;
    g->cue=MUSIC_LAB;
    g->title_time=0;
    a->story=(Story){.room=ROOM_OUTSIDE};
}
void story_update(Adventure *a,Game *g,Controls c,MenuInput key,float dt) {
    Story *s=&a->story;
    s->elapsed+=dt;
    g->time+=dt;
    g->wave_time=fmaxf(0,g->wave_time-dt);
    if(a->mode==PLAY_TITLE) {
        if(key.z) {
            field_arrive(g,VALENCIA);adventure_quick(a,g);
            // Only the title's Z shortcut starts with the travel kit.
            // Tangelo still supplies the story's Lapras and HM03.
            adventure_gift(a,g,BD_LAPRAS_PARTNER);
            if(!adventure_gift(a,g,BD_PIDGEOT)) {
                party_set_item(&a->party.slot[a->party.count-1],BD_PIDGEOTITE);
                bag_add(&a->bag,BAG_MEGA_CHARM,1);
            }
            bag_add(&a->bag,BAG_SKATEBOARD,1);
            bag_add(&a->bag,BAG_BAMBOO_ROD,1);
            adventure_test_hms(&a->bag);
            s->downstairs=true;
            s->wingull=true;
        } else if(key.start || key.ok) {
            g->sound=OPEN;
            begin_lesson(a,g);
        }
        return;
    }
    if(a->mode==PLAY_CLOCK) {clock_step(a,g,key,dt);return;}
    if(a->mode==PLAY_LECTURE) {
        lecture_step(s,g,dt);
        if(s->line==LINE_IVY_SPEECH_4 && s->display_time<IVY_REVEAL)return;
    }
    if(a->mode==PLAY_FLYOVER) {
        if(arrival_update(g,dt) || key.start) {
            g->flight=(RoofFlight){0};
            g->costume=0;
            enter(a,g,ROOM_HOME_2F,3,3,DOWN);
            g->sfx=SFX_NONE;
        }
        return;
    }
    if(a->mode==PLAY_ROOM && g->clock.editing) {
        if(key.back || key.ok || key.start) {island_finish(&g->clock,key.ok);g->sfx=SFX_READ_TEXT_2;}
        else if(c.reset) {g->clock.preview=-1;g->clock.held=0;}
        else island_adjust(&g->clock,c.phase_step,c.hour_step,c.minute_step,dt);
        return;
    }
    if(s->room==ROOM_HOME_1F && !s->length && s->arrive==MOVE_HOME && s->host.sit<1) {
        s->host.sit=fminf(1,s->host.sit+2*dt);
        s->host.x=7-chair_front(s->host.sit);
    }
    if(s->length)route(a,g,dt);
    else if(s->line || s->ask) {
        walk(&s->hero,s->hero.x,s->hero.z,1,dt);
        walk(&s->host,s->host.x,s->host.z,1,dt);
        if(s->preview)s->yaw+=c.orbit*dt*2.35f;
        dialogue(a,g,c,key,dt);
    } else if(a->mode==PLAY_ROOM) {
        walk(&s->host,s->host.x,s->host.z,1,dt);
        inside(a,g,c,dt);
    }
    if(a->mode==PLAY_TOUR)outdoors(s,g,dt);
    // Hold the dialogue shot behind the trainer wipe.
    if(a->mode==PLAY_BATTLE && a->transition>0)return;
    float talk=(s->line && s->focus && !s->length)?1:0;
    s->look+=(talk-s->look)*fminf(1,dt*5);
    // Advance only on this actual handoff. Retrying the TM with a full
    // pocket never replays the badge.
    if(s->room==ROOM_MIKAN_GYM && s->line==LINE_COUNT &&
       s->talk_line==ISLE_PlayerReceivedCoralEyeBadgeText)
        s->badge=fminf(1,s->badge+dt*1.19f);
    else if(s->badge>0)s->badge=fmaxf(0,s->badge-dt*2.06f);
}
