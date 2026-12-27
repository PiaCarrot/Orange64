// Mandarin North, Raticate Radio and Millsweet share IslandWalker's
// dialogue bank. Action numbers are separate from bank handles so page
// turns and changes of speaker never run a script command twice.
enum {
    N_MET=1,N_STAIRS=2,N_OVERHEARD=4,N_VACATED=8,
    N_CROSS=16,N_GRANNY=32,N_EXPOSED=64,N_ZORUA=128,
    N_CUT=1,N_DEX=NORTH_JUMP_DEX,N_INCUBATOR=4,N_ANGLER=8,N_NORMAL_FISHING=16,N_INTRO_SHINY=32,
};
#include "north_actions.h"
_Static_assert((int)N_NORTH_STOP<(int)NORTH_CODE_PROMPT,"island action range");
static void keyboard(Story *s,bool nickname);
static void coast_face(Game *g,int i);
static int north_bit(int code) {return code-NORTH_AGENT;}
static bool north_won(const NorthStory *n,int code) {
    unsigned bit=north_bit(code);
    return bit<14 && ((n->wins[bit/8]>>(bit%8))&1);
}
static void north_win(NorthStory *n,int code) {
    unsigned bit=north_bit(code);
    assert(bit<14);
    n->wins[bit/8]|=1u<<(bit%8);
}
static unsigned north_growth(const NorthStory *n) {
    return n->growth[0]<<16 | n->growth[1]<<8 | n->growth[2];
}
static bool north_occupied(const NorthStory *n) {return n->tank[0]!=0;}
bool north_valid(const NorthStory *n) {
    if(!n || (n->wins[1]&0xc0) || (n->jobs&0xc0) || (n->items&0xe0) ||
       (n->awards&0x80) || (n->gear&0x80) || (n->best && n->best<12) || n->best>105 || n->rival[7])return false;
    for(int i=0;i<4;i++)if(n->caught[i]&~n->seen[i])return false;
    for(int i=0;n->rival[i];i++)if(n->rival[i]<' ' || n->rival[i]>'~')return false;
    if(north_occupied(n)) {
        PartyMon m;
        if(!boxes_decode(&m,n->tank) || party_is_egg(&m) || party_species(&m)!=BD_MAGIKARP ||
           north_growth(n)>bd_xp(BD_MAGIKARP,BD_LEVEL_CAP))return false;
        const uint8_t *exp=m.bytes+PM_EXP;
        if(north_growth(n)<(unsigned)(exp[0]<<16 | exp[1]<<8 | exp[2]))return false;
    } else if(north_growth(n) || memcmp(n->tank,(uint8_t[BOX_RECORD_SIZE]){0},BOX_RECORD_SIZE))return false;
    return true;
}
const char *north_code(const Adventure *a) {
    // engine/events/specials.asm, InitName fallback when no code was typed.
    return a->north.rival[0]?a->north.rival:a->female?"004":"145";
}
bool north_granny_helped(const Adventure *a) {return (a->north.events&N_GRANNY)!=0;}
unsigned radio_layout(const Adventure *a) {
    const NorthStory *n=&a->north;
    return ((n->events&N_STAIRS)?RADIO_STAIRS:0) |
           (north_won(n,NORTH_CASSIDY)?RADIO_PANEL:0) |
           ((n->events&N_VACATED)?RADIO_EMPTY:0) |
           (north_won(n,NORTH_PAIR)?RADIO_GRIMER_MOVED:0) |
           ((n->events&(N_EXPOSED|N_ZORUA))==N_EXPOSED?RADIO_ZORUA:0);
}
bool north_hidden(const Adventure *a,int area,int room,int obj) {
    const NorthStory *n=&a->north;
    unsigned e=n->events;
    switch(room) {
    case ROOM_OUTSIDE:
        if(area==ROUTE53)return obj>=1 && obj<=4 && (a->islands.flags&IS_CISSY);
        if(area!=MANDARIN)return false;
        if(obj==1)return (e&(N_MET|N_VACATED))!=0;
        if(obj==3)return e&N_GRANNY;
        if(obj==4)return true; // Cross is moved to the door during his exit.
        return obj>=7 && obj<=10 && !(e&N_VACATED);
    case ROOM_CUT_MASTER_HOUSE:
        return (obj==2 && !(e&N_VACATED)) || (obj==3 && (e&N_CROSS));
    case ROOM_ABANDONED_HOUSE:return obj==1 && !(radio_layout(a)&RADIO_ZORUA);
    case ROOM_RADIO_LOBBY:
        if(obj==1)return north_won(n,NORTH_AGENT) || (e&N_VACATED);
        return obj==2 && (e&N_STAIRS);
    case ROOM_RADIO_B1:
        if(obj>=10 && obj<=12)return n->items&(1u<<(obj-10));
        if(e&N_VACATED)return true;
        if(obj==13)return north_won(n,NORTH_BUTCH);
        if(obj==14)return north_won(n,NORTH_CASSIDY);
        if(obj==15)return north_won(n,NORTH_LOOKER) && a->story.script!=N_HEAL_OFFER;
        break;
    case ROOM_RADIO_B2:
        if(e&N_VACATED)return true;
        if(obj==1 || obj==2 || obj==7)return north_won(n,NORTH_PAIR);
        if(obj>=3 && obj<=6)return a->story.script>=N_PROTOGEAR && a->story.script<=N_EMPTY;
        break;
    case ROOM_MILLSWEET_LAB:return obj==4 && !north_occupied(n);
    }
    return false;
}
static StoryActor *north_actor(Story *s,int id) {
    // A gone trainer leaves no hole in the compact render array.
    for(unsigned i=0;i<IS_COUNT(s->source);i++)if(s->source[i]==id)return resident_actor(s,i+1);
    return NULL;
}
static void north_face(Story *s,int id) {
    StoryActor *r=north_actor(s,id);
    if(!r)return;
    for(unsigned i=0;i<IS_COUNT(s->source);i++)if(s->source[i]==id)s->focus=i+1;
    s->hero.dir=atan2f(r->x-s->hero.x,r->z-s->hero.z);
    r->dir=s->hero.dir+PI;
    s->hero.stride=r->stride=0;
}
static void north_pause(Story *s,Game *g,int next,float duration) {
    island_motion(s,g,CUT_FREE,next,duration);
    s->elapsed=0;s->stage=(uint16_t)(duration*1000.f+.5f);
}
static bool north_healthy(const Party *party,int except) {
    for(int i=0;i<party_count(party);i++) {
        const PartyMon *m=party_peek(party,i);
        if(i!=except && !party_is_egg(m) && (m->bytes[PM_HP] || m->bytes[PM_HP+1]))return true;
    }
    return false;
}
static void north_choose(Adventure *a,const char *speaker,const char *prompt,int action) {
    Story *s=&a->story;
    if(prompt)caption(a,speaker,prompt,action,false);
    s->options=0;
    for(int i=0;i<party_count(&a->party);i++) {
        char nick[PARTY_NAME_SIZE];
        const PartyMon *m=party_peek(&a->party,i);
        party_name(m,nick);
        option(s,party_is_egg(m)?"Egg":nick,i);
    }
    option(s,"Cancel",PARTY_CAPACITY);
}
static void north_coded(Adventure *a,IslandLine line,int action) {
    passage(a,line,north_code(a),action,false);
}

#include "north_duels.inc"
#include "north_names.inc"
#include "north_millsweet.inc"
#include "north_pond.inc"
#include "north_motion.inc"
#include "north_radio.inc"
#include "north_mandarin.inc"

static bool north_job(Adventure *a,Game *g,int area,int room,int obj,bool bg) {
    if(room==ROOM_RADIO_LOBBY || room==ROOM_RADIO_B1 || room==ROOM_RADIO_B2)
        return radio_talk(a,g,room,obj,bg);
    if(room==ROOM_NAME_RATER_HOUSE && !bg && (obj==1 || obj==2)) {
        north_tutor(a,obj);
        return true;
    }
    if(room==ROOM_MILLSWEET_LAB || room==ROOM_MAGIKARP_HOUSE)
        return millsweet_talk(a,g,room,obj,bg);
    return mandarin_talk(a,g,area,room,obj,bg);
}
static bool north_answer(Adventure *a,Game *g,int action,int choice) {
    if(action<N_JENNY || action>=N_NORTH_STOP)return false;
    if(action<N_OPEN)mandarin_answer(a,g,action,choice);
    else if(action<N_NICK_OFFER)radio_answer(a,g,action,choice);
    else if(action<N_DEX_GIVE)north_tutor_answer(a,g,action,choice);
    else millsweet_answer(a,g,action,choice);
    return true;
}
