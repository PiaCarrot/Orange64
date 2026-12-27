#include "duel.h"
#include "story.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

// Turn simulation remains deterministic. These timers only present
// completed events. Pausing in a menu never consumes another RNG draw.
const PartyMon *duel_member(const Duel *d,int side) {
    const Battle *b=&d->battle;
    if((unsigned)side>=4 || d->demo || b->index[side]==BATTLE_NO_SLOT)return NULL;
    if(side==2 && b->guest_class)return &b->wild_partner;
    if(!(side&1))return b->party?party_peek(b->party,b->index[side]):NULL;
    if(b->enemy)return party_peek(b->enemy,b->index[side]);
    return side==1?&b->wild:&b->wild_partner;
}
uint16_t duel_species(const Duel *d,int side) {
    if((unsigned)side>=4)return 0;
    if(d->demo)return side==1?d->guest:0;
    const Battle *b=&d->battle;
    if(b->index[side]==BATTLE_NO_SLOT)return 0;
    if(b->phase==BATTLE_EVENT && b->event.kind==BE_MEGA && side==b->event.side &&
       d->elapsed<MEGA_REVEAL && d->previous[side])return d->previous[side];
    return b->effect[side].illusion?b->effect[side].illusion:b->mon[side].species;
}
const PartyMon *duel_appearance(const Duel *d,int side) {
    if((unsigned)side>=4)return NULL;
    const Battle *b=&d->battle;
    if(b->effect[side].illusion) {
        const Party *p=(side&1)?b->enemy:b->party;
        if(p)return party_peek(p,b->effect[side].illusion_slot);
    }
    return duel_member(d,side);
}
bool duel_shiny(const Duel *d,int side) {
    if(d->demo)return side==1 && d->guest_shiny;
    return battle_shiny(&d->battle,side);
}
#include "duel_size.inc"

static float ease_out(float t) {return 1-(1-t)*(1-t);}
static float smooth01(float t) {return t*t*(3-2*t);}
static float clamp01(float t) {return t<0?0:t>1?1:t;}
#include "duel_travel.inc"

// Role five already plants the mother's feet and animates the child's
// limbs. Move the child's root through the gap the recorded clip cannot
// know about. Its native center is (.21,.26,.54) at rest and
// (.19,.36,.78) on the contact frame, in units of the packed rig.
bool duel_child(const Duel *d,ChildLeap *leap) {
    const Battle *b=&d->battle;
    int a=d->attacker,v=b->event.side;
    if(b->phase!=BATTLE_EVENT || b->event.kind!=BE_DAMAGE || a>=4 || v>=4 ||
       a==v || d->motion[a]!=AN_EXTRA || !b->event.amount ||
       duel_species(d,a)!=BD_KANGASKHAN_MEGA)return false;
    if(!leap)return true;
    float ax,az,vx,vz;
    duel_position(d,a,&ax,&az);
    duel_position(d,v,&vx,&vz);
    float dx=vx-ax,dz=vz-az;
    float span=sqrtf(dx*dx+dz*dz);
    if(span<.01f)return false;
    dx/=span;dz/=span;
    float h=duel_size(BD_KANGASKHAN_MEGA).height;
    DuelSize target=duel_size(duel_species(d,v));
    float t=d->elapsed,hit=d->start[v];
    float out=clamp01((t-.037f)/(hit-.037f));
    float back=clamp01((t-hit-.036f)/.455f);
    float travel=smooth01(out)*(1-smooth01(back));
    float jump=4*(.82f*out*(1-out)+.66f*back*(1-back));
    float rim=fminf(.30f*span,.74f*target.height*target.shadow);
    float y=fmaxf(.323f*h,(target.center+target.lift+.105f)*target.height);
    float reach=span-rim-(.78f+.13f)*h;
    leap->shift[0]=travel*(reach*dx-.19f*h*dz);
    leap->shift[1]=jump+travel*(y-.36f*h);
    leap->shift[2]=travel*(reach*dz+.19f*h*dx);
    leap->yaw=atan2f(dx,dz);
    float along=h*(.54f+.24f*travel),across=h*(.21f-.02f*travel);
    leap->x=ax+along*dx+across*dz+leap->shift[0];
    leap->z=az+along*dz-across*dx+leap->shift[2];
    leap->radius=h*(.157f-.063f*jump);
    leap->contact[0]=vx-rim*dx;
    leap->contact[1]=fminf(y,target.top*.70f);
    leap->contact[2]=vz-rim*dz;
    return true;
}

static Lens bond_shot(const Duel *d) {
    // Align the screen with the two marks, including the diagonal
    // lanes in doubles. Preserve the player's left-to-right direction.
    int a=d->attacker,v=d->battle.event.side;
    float x,z,u,w;
    duel_position(d,a,&x,&z);
    duel_position(d,v,&u,&w);
    float dx=u-x,dz=w-z,sign=a&1?-1.f:1.f;
    float span=sqrtf(dx*dx+dz*dz);
    DuelSize first=duel_size(duel_species(d,a)),second=duel_size(duel_species(d,v));
    float track=approach(d->elapsed,.02f,.46f)*(1-approach(d->elapsed,.64f,1.24f));
    float distance=fmaxf(2.77f*fmaxf(first.top,second.top),
        1.17f*(span+first.height*.48f+second.height*second.shadow+1.15f))+.36f*track;
    float center=.50f+.079f*track;
    return (Lens){x+dx*center,distance*(d->battle.doubles?.084f:.112f),z+dz*center,
                  atan2f(-sign*dz,sign*dx),.143f,distance};
}

// The recoil clip on the cartridge includes falls, flailing and the
// push back onto the feet. Translate the root *during* that fall, hold
// the landing through recovery, then plant two shorter returning steps.
// A knockout never walks back to the baseline before collapsing.
void duel_knockback(const Duel *d,int side,float *x,float *y,float *z) {
    const Battle *b=&d->battle;
    if(b->phase!=BATTLE_EVENT || (unsigned)side>=4)return;
    if(b->event.kind!=BE_DAMAGE || b->event.side!=side) {
        *x+=d->fallen_x[side];*z+=d->fallen_z[side];
        return;
    }
    float t=d->elapsed-d->start[side];
    if(t<=0 || !b->event.amount)return;
    const BattleMon *m=&b->mon[side];
    float a,c,u,v;
    int source=d->attacker;
    if(source==side || source>=4)source=side^1;
    duel_position(d,side,&a,&c);
    duel_position(d,source,&u,&v);
    float dx=a-u,dz=c-v;
    if(dx*dx+dz*dz<.0001f)return;
    float fraction=clamp01(b->event.amount/(float)(m->max_hp?m->max_hp:1));
    float push=(.63f+.54f*sqrtf(fraction)+(b->event.critical?.31f:0))*(b->doubles?.82f:1);
    if((side&1)==(source&1))push*=.63f;
    float slide=ease_out(clamp01(t/.295f));
    if(m->hp) {
        float recover=clamp01((t-.635f)/.42f);
        float step=fabsf(sinf(recover*6.2831853f));
        const BdSpecies *sp=bd_species(m->species);
        bool air=sp && (sp->type[0]==BD_FLYING || sp->type[1]==BD_FLYING || m->ability==BD_LEVITATE);
        // The two planted contacts move less than the swinging stride.
        // Flying creatures bank back in one arc.
        if(air) {
            slide*=1-smooth01(recover);
            *y+=sinf(recover*3.141593f)*.17f;
        } else {
            float walk=recover-sinf(recover*12.56637f)*.041f;
            slide*=1-walk;
            *y+=step*(.121f-.041f*recover);
        }
    }
    float k=slide*push/sqrtf(dx*dx+dz*dz);
    *x+=dx*k;*z+=dz*k;
}
float duel_launch(const Duel *d) {
    return d->incoming?DUEL_TEAM_LAND:duel_full_draw(d)?DUEL_SWAP_LAND:DUEL_RELEASE+DUEL_FIRST_ARC;
}
// The music and victory tests use the original class even if a trainer
// sends out a different team. A tournament partner changes the opening
// cue but the first trainer still owns the victory music.
enum { GYM_WIN=128 };
_Static_assert((int)MUSIC_COUNT<(int)GYM_WIN,"Packed gym victory bit");
#include "trainer_themes.inc"

unsigned duel_trainer_music(const Trainer *tr,bool victory) {
    unsigned id=tr->class_id;
    unsigned entry=trainer_theme[id<sizeof(trainer_theme)?id:0];
    if(victory)return (entry&GYM_WIN)?MUSIC_GYM_VICTORY:MUSIC_TRAINER_VICTORY;
    if(tr->tournament) {
        if(tr->doubles && id==MUSIC_CLASS_BLUE)return MUSIC_LEGENDS_BATTLE;
        if(id!=MUSIC_CLASS_BLUE)return MUSIC_WORLD_TOURNAMENT_FINAL;
    }
    return entry&~GYM_WIN;
}

// Practice can audition the otherwise inaccessible scripted encounters.
// A regular grass or fishing encounter keeps the map's own selection.
unsigned duel_special_music(uint16_t id,unsigned fallback) {
    switch(id) {
    case BD_LATIAS:case BD_LATIOS:return MUSIC_LATI_BATTLE;
    case BD_ARTICUNO_GALAR:case BD_ZAPDOS_GALAR:case BD_MOLTRES_GALAR:
        return MUSIC_GALARIAN_BIRDS_BATTLE;
    case BD_SUICUNE:case BD_RAIKOU:case BD_ENTEI:return MUSIC_SUICUNE_BATTLE;
    case BD_HO_OH:return MUSIC_HO_OH_BATTLE;
    default:return fallback;
    }
}
static unsigned song(const Game *g,Party *p,int level) {
    int high=0;
    for(int i=0;i<party_count(p);i++) {
        int n=p->slot[i].bytes[PM_LEVEL];
        if(n>high)high=n;
    }
    if(level>=high+10)return MUSIC_BATTLE_HIGH;
    int period=island_period(&g->clock);
    return period==IW_NITE || period==IW_EVE?MUSIC_BATTLE_NIGHT:MUSIC_BATTLE;
}

static Lens waist_view(const Duel *d) {
    // Leave headroom for the crest of the scull during a switch.
    bool deep=d->battle.environment==BENV_UNDERWATER;
    return (Lens){DUEL_STAND_X,deep?1.47f:1.30f,DUEL_STAND_Z,3.12f,.049f,deep?2.54f:2.40f};
}
static const Lens intro_view={-.39f,1.02f,.96f,.045f,.147f,7.31f};
static Lens dolly(Lens a,Lens b,float seconds,float start,float end) {
    float u=fminf(1,fmaxf(0,(seconds-start)/(end-start)));
    u=u*u*(3-2*u);
#define TRACK(v) a.v+=(b.v-a.v)*u
    TRACK(x);TRACK(y);TRACK(z);TRACK(yaw);TRACK(pitch);TRACK(distance);
#undef TRACK
    return a;
}
#include "duel_pages.inc"
// Line up with the opponent's facing direction for the cry, then
// return to the existing camera before Orange raises the Ball.
static Lens wild_arrival_view(const Duel *d,float t) {
    Lens face=portrait_view(d,1,-.48f,.084f,1.88f);
    Lens wide=face;
    wide.distance*=1.68f;
    wide.pitch+=.038f;
    if(d->ambush) {
        // Leave room above the surf or below the flight path.
        wide.distance+=2.05f;
        wide.y+=d->ambush==SHADOW_SKY?.24f:.46f;
    }
    float beat=smooth01(clamp01((t-.55f)/.14f))*(1-smooth01(clamp01((t-.69f)/.19f)));
    face.distance*=1-.043f*beat;
    Lens shot=dolly(wide,face,t,0,d->ambush?.81f:.58f);
    return dolly(shot,intro_view,t,.94f,1.69f);
}
#include "duel_trainers.inc"
static void save_pose(Duel *d) {
    Battle *b=&d->battle;
    for(int i=0;i<4;i++) {
        d->old_hp[i]=b->mon[i].hp;
        d->old_xp[i]=b->mon[i].exp;
        d->previous[i]=b->effect[i].illusion?b->effect[i].illusion:b->mon[i].species;
    }
}
// Draw the real user for its own move, a bypassing hit and any event
// that changes its identity. An absorbed hit can already have spent
// the last substitute HP when its animation starts.
bool duel_substitute(const Duel *d,int side) {
    if((unsigned)side>=4 || !d->visible[side])return false;
    const Battle *b=&d->battle;
    const BattleEvent *e=&b->event;
    if(side==d->attacker && duel_child(d,NULL))return false;
    if(b->phase==BATTLE_EVENT && e->side==side) {
        if(e->kind==BE_EFFECT && e->doll) {
            if(e->doll==DOLL_BREAK)return d->elapsed<.44f;
            if(e->doll==DOLL_CREATE)return d->elapsed>=.16f;
            return true;
        }
        if(e->kind==BE_USED || e->kind==BE_DAMAGE || e->kind==BE_SEND ||
           e->kind==BE_RECALL || e->kind==BE_FAINT || e->kind==BE_MEGA ||
           e->kind==BE_RESIDUAL)return false;
    }
    return b->effect[side].substitute!=0;
}

static void use_move(Duel *d,BattleEvent e) {
    Battle *b=&d->battle;
    const BdMove *mv=bd_move(e.move);
    if(!mv)return;
    int actor=e.side;
    int dest=e.target<4?e.target:e.side^1;
    if(mv->target==BD_MOVE_TARGET_USER || mv->target==BD_MOVE_TARGET_USER_SIDE)dest=actor;
    else if(!b->mon[dest].species || !d->visible[dest])
        dest=d->visible[actor^1]?actor^1:actor^3;
    d->attacker=actor;
    // Secret Power has an empty source script. Borrow a short animation
    // from the same surroundings that choose its secondary effect.
    static const uint16_t secret[]={
        BD_SWIFT,BD_ROCK_THROW,BD_SAND_ATTACK,BD_WATER_PULSE,BD_ICE_BEAM,BD_EMBER,
        BD_MAGICAL_LEAF,BD_VINE_WHIP,BD_BUBBLEBEAM,BD_WATER_GUN,BD_MOONBLAST,
        BD_THUNDERSHOCK,BD_PSYBEAM,BD_SHADOW_BALL,BD_SCALD,BD_MUD_SLAP,BD_ROCK_THROW
    };
    _Static_assert(sizeof(secret)/sizeof(*secret)==BENV_ROCK+1,"Secret Power environments");
    uint16_t visual=e.move==BD_SECRET_POWER?secret[battle_environment(b)]:e.move;
    if(move_fx_start(&d->fx,visual,actor,dest,e.detail==1)) {
        d->duration=fmaxf(.67f,d->fx.seconds+.075f);
        if(d->fx.frames<2)d->duration=e.move==BD_NATURE_POWER?.94f:.41f;
        else if(!e.detail && actor!=dest && mv->category!=BD_STATUS) {
            float contact=d->fx.strike;
            // Give the callout time to read, then carry the animation into
            // the hit. The victim, sound and HP meter share the same frame.
            d->fx_offset=fminf(0,contact-.735f);
            d->duration=contact-d->fx_offset-.085f;
        }
    }
    int body=move_action(b->mon[actor].species,e.move);
    // Keep Mega Kangaskhan's child motion for a confirmed second hit.
    if(body==FX_EXTRA && b->mon[actor].species==BD_KANGASKHAN_MEGA)body=FX_AUTO;
    if(e.move==BD_AGILITY || e.move==BD_ROLE_PLAY || e.move==BD_NATURE_POWER)return;
    if(e.detail || e.move==BD_TAIL_WHIP || e.move==BD_SPLASH || e.move==BD_DOUBLE_TEAM ||
       e.move==BD_MINIMIZE || e.move==BD_TRANSFORM || e.move==BD_MEDITATE)return;
    if(body==FX_STILL)return;
    if(body==FX_AUTO && mv->category==BD_SPECIAL)body=FX_SECOND;
    if(body==FX_FIRST || body==FX_SECOND || body==FX_EXTRA || mv->category!=BD_STATUS) {
        d->motion[actor]=body==FX_EXTRA?AN_EXTRA:body==FX_SECOND?AN_CRIT:AN_ATTACK;
        d->start[actor]=fmaxf(0,fminf(.31f,d->duration*.38f-.30f));
        if(move_fx_mesh(&d->fx)==FX_TRAVEL && e.move!=BD_SEISMIC_TOSS)
            d->start[actor]=fmaxf(0,d->duration-.54f);
    } else {
        d->motion[actor]=e.move==BD_CHARM || e.move==BD_BABY_DOLL_EYES ||
            e.move==BD_LEER || e.move==BD_GROWL?AN_SWAY:AN_HOP;
    }
}
static Lens mega_camera(const Duel *d,unsigned subject) {
    float t=d->elapsed;
    // Orbit the partner from the trainer's side. Cut while
    // the shell fills the lens, then let the new form roar.
    bool after=t>=MEGA_REVEAL;
    float aim=subject&1?-.48f:2.45f;
    if(!(subject&1) && bd_base_species(duel_species(d,subject))==BD_CHARIZARD)
        aim=2.201f;
    float turn=after?-.34f+.56f*approach(t,2,3.52f):
                     .58f-.63f*approach(t,0,.9f)-.21f*approach(t,1.1f,1.53f);
    DuelSize s=duel_size(duel_species(d,subject));
    float pitch=after?-.076f+.164f*approach(t,2.54f,3.55f):
                       .11f-.173f*approach(t,0,.74f);
    Lens frame=portrait_view(d,subject,aim+turn,pitch,1.56f);
    if(after) {
        float close=approach(t,2,2.12f)*(1-approach(t,2.24f,2.72f));
        float settle=approach(t,3.08f,3.50f);
        float rest=fmaxf(frame.distance+.19f,s.top*2.28f+s.height*s.reach*.36f);
        float low=s.top*.386f-s.height*s.reach*.112f;
        frame.y=low+(s.top*.59f-low)*approach(t,2.02f,2.14f)*(1-settle);
        frame.distance=rest*(1-.37f*close+.039f*(1-settle));
    } else {
        float pull=approach(t,.04f,.64f);
        frame.distance*=.79f+.36f*pull-.14f*approach(t,1.04f,1.51f);
        frame.y=s.top*(.586f-.095f*pull);
    }
    return frame;
}
// CheckLastEnemyMon counts the entire party, not just the bench. Active
// health can be newer than the stored record during a double battle.
static bool last_opponent(const Battle *b,unsigned side) {
    unsigned other=side^2;
    if(!b->mon[side].hp || (b->index[other]!=BATTLE_NO_SLOT && b->mon[other].hp))return false;
    for(int i=0;i<party_count(b->enemy);i++) {
        if(i==b->index[side] || i==b->index[other])continue;
        const PartyMon *mon=party_peek(b->enemy,i);
        if(!party_is_egg(mon) && (mon->bytes[PM_HP] || mon->bytes[PM_HP+1]))return false;
    }
    return true;
}

static void next_event(Duel *d) {
    Battle *b=&d->battle;
    // experience.asm animates only active participants. A switched
    // teammate keeps its award and any level or learning prompts. The
    // shared awards get one party message after the last recipient.
    while(!d->demo && b->phase==BATTLE_EVENT && b->event.kind==BE_XP &&
          (b->event.detail || b->index[b->event.side]!=b->recipient)) {
        save_pose(d);
        battle_advance(b);
    }
    BattleEvent e=b->event;
    if(!d->serial)d->camera=intro_view;
    d->elapsed=0;
    duel_arrange(d);
    d->serial++;
    d->look=(BattleCamera){0};
    d->declining=d->choosing=d->aiming=d->mega=d->details=false;
    d->incoming=d->ordering=d->wide=false;
    d->order_time=0;
    d->fx=(MoveFx){0};
    d->fx_offset=0;
    d->line[0][0]=d->line[1][0]=0;
    memset(d->motion,0,sizeof(d->motion));
    memset(d->start,0,sizeof(d->start));
    d->duration=.9f;
    if(b->phase==BATTLE_DONE) {
        if(b->result==BATTLE_WON && !d->demo && !b->wild_mega)victory(d);
        d->finished=true;
        return;
    }
    if(b->phase==BATTLE_SWITCH_REQUIRED || b->phase==BATTLE_SHIFT_OFFER) {
        if(b->phase==BATTLE_SHIFT_OFFER || battle_can_choose(b,BATTLE_RUN,0)) {
            d->move=0;
            battle_text(b,d->line[0],d->line[1]);
        } else pack_open(d->pack,b,false);
        return;
    }
    if(b->phase==BATTLE_CHOICE) {
        if(!b->safari.active)d->command=b->boss_weakened?CMD_BAG:CMD_FIGHT;
        d->move=0;
        return;
    }
    if(b->phase==BATTLE_LEARN_REQUIRED) {
        d->move=0;
        battle_text(b,d->line[0],d->line[1]);
        return;
    }
    if(d->demo) {
        const BdSpecies *s=bd_species(d->guest);
        const char *name=s?s->name:"Bellsprout";
        if(e.kind==BE_APPEARED)snprintf(d->line[0],44,"Wild %s appeared!",name);
        if(e.kind==BE_CAUGHT)snprintf(d->line[0],44,"Gotcha! %s was caught!",name);
        if(e.kind==BE_SHAKE)strcpy(d->line[0],e.amount==1?"...":e.amount==2?"... ...":"... ... ...");
    } else battle_text(b,d->line[0],d->line[1]);
    if(e.kind==BE_THROW) {
        d->ball=e.item?e.item:BAG_POKE_BALL;
        const char *ball=bag_display_name(d->ball);
        snprintf(d->line[0],sizeof(d->line[0]),"%s threw a %s!",d->player,ball?ball:"Pok\x7f Ball");
        d->line[1][0]=0;
    }
    if(e.kind==BE_HEAL && e.item && !strncmp(d->line[0],"Orange ",7)) {
        const char *item=bag_display_name(e.item);
        if(item)snprintf(d->line[0],sizeof(d->line[0]),"%s used %s.",d->player,item);
    }
    unsigned side=e.side<4?e.side:0;
    if(e.kind==BE_SEND && side==2 && b->guest_class) {
        char nickname[PARTY_NAME_SIZE];
        party_name(&b->wild_partner,nickname);
        snprintf(d->line[0],sizeof(d->line[0]),"Yellow sent out %s!",nickname);
        d->line[1][0]=0;
    }
    if(d->trainer && (side&1) && (e.kind==BE_SEND || e.kind==BE_RECALL) &&
       !strncmp(d->line[0],"Trainer ",8)) {
        // In a tag battle the owner follows the party slot, including
        // after a forced switch. Preserve battle_text's Illusion nickname.
        const Trainer *tr=d->trainer;
        const char *name=tr->name,*pair=tr->split?strstr(name," & "):NULL;
        if(pair && b->index[side]>=tr->split) {name=pair+3;pair=NULL;}
        size_t n=pair?(size_t)(pair-name):strlen(name);
        size_t suffix=strlen(d->line[0]+7)+1;
        if(n+suffix<=sizeof(d->line[0])) {
            memmove(d->line[0]+n,d->line[0]+7,suffix);
            memcpy(d->line[0],name,n);
        }
    }
    switch(e.kind) {
        case BE_APPEARED:
            d->duration=side==3?1.04f:DUEL_ENTRANCE;
            if(d->trainer) {
                const Trainer *tr=d->trainer;
                const char *title=tr->title && !tr->partner_class && strcmp(tr->title,tr->name)?tr->title:"";
                snprintf(d->line[0],sizeof(d->line[0]),"%s%s%s",title,*title?" ":"",tr->name);
                strcpy(d->line[1],tr->partner_class || strstr(tr->name," & ")?
                       "want to battle!":"wants to battle!");
                d->duration=1.83f;
            } else d->visible[side]=true;
            if(duel_wild_intro(d))d->camera=wild_arrival_view(d,0);
            break;
        case BE_SEND:
            // ShowBattleTextEnemySentOut is called on a replacement only.
            // Finish the map's lastmonmsg before announcing the throw.
            if(d->trainer && (side&1) && d->sent && last_opponent(b,side)) {
                if(d->last_mon) {
                    d->last_mon->offset=0;
                    story_page(d->last_mon);
                    d->ordering=true;
                    d->camera=order_shot(d,side);
                    break;
                }
                unsigned id=duel_owner(d,side)==2?d->trainer->partner_class:d->trainer->class_id;
                if(id!=MUSIC_CLASS_CHAMPION && id!=MUSIC_CLASS_RED && id<sizeof(trainer_theme) &&
                   (trainer_theme[id]&GYM_WIN))d->song=MUSIC_DRAKE_BATTLE;
            }
            d->incoming=(side&1) || (side==2 && !d->slide);
            if(side==2)d->slide=1;
            if(d->incoming)d->camera=team_shot(d,side);
            else d->camera=duel_full_draw(d)?waist_view(d):intro_view;
            d->duration=d->incoming?DUEL_TEAM_END:duel_full_draw(d)?DUEL_SWAP_END:2.40f;
            d->visible[side]=true;
            d->fallen_x[side]=d->fallen_z[side]=0;
            d->old_hp[side]=b->mon[side].hp;
            d->old_xp[side]=b->mon[side].exp;
            break;
        case BE_RECALL:d->duration=DUEL_RECALL_END;break;
        case BE_USED:
            // Skip the attack cut without consuming the following damage,
            // multihit, EXP or faint events. The ordinary move text remains.
            if(d->skip_scene) {
                d->attacker=side;
                d->duration=.78f;
                break;
            }
            use_move(d,e);
            // A presentation beat only. Do not advance effects, HP, cues
            // or the next battle event while a trainer gives the order.
            d->ordering=!d->showcase && duel_owner(d,side)>=0 && !e.detail;
            if(d->ordering)d->camera=order_shot(d,side);
            break;
        case BE_MISS:case BE_IMMUNE:d->duration=.78f;break;
        case BE_DAMAGE:
            d->attacker=b->acting<4?b->acting:side^1;
            d->motion[side]=AN_HURT;
            d->start[side]=.085f;
            if(b->parental && b->hit_num==2 && side!=d->attacker &&
               b->mon[d->attacker].species==BD_KANGASKHAN_MEGA) {
                d->motion[d->attacker]=AN_EXTRA;
                d->start[side]=.33f;
            if(duel_child(d,NULL))d->camera=bond_shot(d);
            }
            d->duration=d->start[side]+(b->mon[side].hp?1.13f:.70f);
            break;
        case BE_MEGA: {
            char label[FORM_LABEL_SIZE];
            const BdSpecies *prev=bd_species(d->previous[side]);
            const char *name=prev?prev->name:"Partner";
            snprintf(d->line[0],sizeof(d->line[0]),"%s%s %s",side&1?b->trainer?"Enemy ":"Wild ":"",
                     name,e.amount==BD_MARSHADOW_ZENITH?"transformed":"Mega Evolved");
            snprintf(d->line[1],sizeof(d->line[1]),"into %s!",form_label(e.amount,label));
            d->duration=MEGA_SECONDS;
            d->camera=mega_camera(d,side);
            // Charizard braces its feet and calls with the upper body.
            if(e.amount!=BD_CHARIZARD_MEGA_X && e.amount!=BD_CHARIZARD_MEGA_Y) {
                d->motion[side]=AN_ATTACK;
                d->start[side]=MEGA_REVEAL+.05f;
            }
            break;
        }
        case BE_EFFECT:
            if(b->safari.active) {
                if(b->safari.angry)d->motion[side]=AN_HOP;
                else if(b->safari.eating)d->motion[side]=AN_SWAY;
                d->duration=1.22f;
            } else if(e.doll) {
                d->duration=e.doll==DOLL_HIT?.72f:1.05f;
                d->start[side]=.085f;
            }
            break;
        case BE_RESIDUAL:d->motion[side]=AN_HURT;break;
        case BE_FAINT:d->motion[side]=AN_FAINT;d->duration=1.55f;break;
        case BE_SAFARI_TOSS:
            d->duration=duel_cast_delay(d)+duel_safari_flight(d)+.57f;
            break;
        case BE_THROW:
            d->duration=duel_cast_delay(d)+(duel_deflect(d)?.95f:DUEL_BALL_REST);
            break;
        case BE_SHAKE:d->duration=.55f;break;
        case BE_BREAK_FREE:d->visible[side&1?side:1]=true;break;
        case BE_FLED:d->duration=.90f;break;
        case BE_CAUGHT:d->duration=1.42f;break;
        case BE_PARTY_XP:case BE_LEVEL:case BE_XP:d->duration=1.15f;break;
        default:break;
    }
}
static void battle_ready(Duel *d,const Game *g) {
    Battle *b=&d->battle;
    // InitOverworldBattleWeather. Seed after battle_begin clears the
    // previous field, before either side's entry abilities resolve.
    if(!b->safari.active && !b->tournament) {
        static const uint8_t sky_to_weather[SKY_WEATHERS]={
            [SKY_SUN]=BW_SUN, [SKY_RAIN]=BW_RAIN, [SKY_STORM]=BW_RAIN,
            [SKY_FOG]=BW_FOG, [SKY_SNOW]=BW_SNOW, [SKY_HAIL]=BW_HAIL, [SKY_SAND]=BW_SAND
        };
        unsigned sky=field_weather(g);
        b->weather=sky_to_weather[sky];
        b->weather_turns=b->weather?255:0;
        b->terrain=sky==SKY_STARFALL?BT_MISTY:sky==SKY_STORM?BT_ELECTRIC:BT_NONE;
        b->terrain_turns=b->terrain?255:0;
    }
    save_pose(d);
    d->song=d->trainer?duel_trainer_music(d->trainer,false):
        song(g,d->pack->party,b->mon[1].level);
    b->player_name=d->player;
    b->location=g->area==VALENCIA?1:2;
    b->period=island_period(&g->clock);
    b->night=b->period==IW_NITE;
    b->surfing=g->sailing;
    next_event(d);
}
bool duel_safari(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *wild,uint32_t seed) {
    *d=(Duel){.pack=p,.player=name};
    battle_init(&d->battle,p->party,p->bag,seed);
    if(!battle_begin_safari(&d->battle,wild,SAFARI_BALLS))return false;
    battle_ready(d,g);
    return true;
}
bool duel_wild_pair(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *wild,const PartyMon *ally,uint32_t seed) {
    *d=(Duel){.pack=p,.player=name};
    Battle *b=&d->battle;
    battle_init(b,p->party,p->bag,seed);
    if(!(ally?battle_begin_double(b,wild,ally):battle_begin(b,wild)))return false;
    battle_ready(d,g);
    return true;
}
bool duel_start(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *wild,uint32_t seed) {
    return duel_wild_pair(d,p,g,name,wild,NULL,seed);
}
bool duel_trainer(Duel *d,Pack *p,const Game *g,const char *name,const Trainer *tr,Party *enemy,uint32_t seed) {
    return duel_paired(d,p,g,name,tr,enemy,seed,NULL,0);
}
bool duel_paired(Duel *d,Pack *p,const Game *g,const char *name,const Trainer *tr,Party *enemy,
                 uint32_t seed,const PartyMon *ally,uint8_t guest_class) {
    *d=(Duel){.pack=p,.player=name,.trainer=tr};
    if(!tr || !enemy)return false;
    Battle *b=&d->battle;
    battle_init(b,p->party,p->bag,seed);
    b->trainer_split=tr->split;
    if(ally) {
        if(!tr->doubles || !tr->partner_class || !battle_begin_guest(b,enemy,ally,guest_class))return false;
    } else if(!battle_begin_trainer(b,enemy,tr->doubles))return false;
    b->trainer_class[0]=tr->class_id;
    b->trainer_class[1]=tr->partner_class;
    b->mega_key[1]=tr->mega;
    b->mega_mask[1]=tr->mega_mask;
    memcpy(b->trainer_items,tr->items,sizeof(tr->items));
    b->tournament=tr->tournament;
    battle_ready(d,g);
    return true;
}
// IslandWalker's two catch tutorials are scripted and do not consume
// party slots or inventory. HiddenStarter1 has already created the gift.
void duel_lesson(Duel *d,Pack *p,const Game *g,const char *name,const PartyMon *partner) {
    *d=(Duel){.pack=p,.player=name,.demo=partner?DUEL_PARTNER:DUEL_PRIMA,
        .guest=partner?party_species(partner):BD_BELLSPROUT_VALENCIA,.guest_shiny=partner && party_shiny(partner)};
    d->battle.phase=BATTLE_EVENT;
    d->battle.event.kind=BE_APPEARED;
    d->battle.event.side=1;
    d->song=song(g,p->party,5);
    next_event(d);
}
static void lesson(Duel *d) {
    Battle *b=&d->battle;
    BattleEvent *e=&b->event;
    if(e->kind==BE_APPEARED) e->kind=BE_THROW;
    else if(e->kind==BE_THROW) {e->kind=BE_SHAKE;e->amount=1;}
    else if(e->kind==BE_SHAKE) {if(++e->amount>3)e->kind=BE_CAUGHT;}
    else {b->result=BATTLE_CAUGHT;b->phase=BATTLE_DONE;}
}
static int catch_side(const Duel *d) {
    return d->demo || !d->battle.doubles || d->battle.mon[1].hp?1:3;
}
static void follow_through(Duel *d) {
    MoveFx previous=d->fx;
    float offset=duel_fx_time(d);
    next_event(d);
    if(!previous.data || d->fx.data || d->battle.phase!=BATTLE_EVENT)return;
    // A status, miss or immunity must never create the damage reaction.
    // Only let the end of the clip play over the actual next event.
    if(offset<previous.seconds || d->battle.event.kind==BE_DAMAGE) {
        d->fx=previous;
        d->fx_offset=offset;
    }
}

static void finish_event(Duel *d) {
    Battle *b=&d->battle;
    BattleEvent e=b->event;
    if(e.side<4) {
        if(e.kind==BE_FAINT || e.kind==BE_RECALL)d->visible[e.side]=false;
        if(e.kind==BE_DAMAGE && !b->mon[e.side].hp) {
            float y=0;
            duel_knockback(d,e.side,&d->fallen_x[e.side],&y,&d->fallen_z[e.side]);
        }
    }
    if(e.kind==BE_FAINT && (e.side&1) && !d->demo && !b->wild_mega &&
       (b->index[e.side^2]==BATTLE_NO_SLOT || (b->fainted&(1u<<(e.side^2)))) &&
       !battle_remaining(b,true) && battle_remaining(b,false))victory(d);
    if(e.kind==BE_THROW && !duel_deflect(d))d->visible[catch_side(d)]=false;
    if(e.kind==BE_SEND && !(e.side&1))d->sent=true;
    if(e.kind==BE_SEND && d->incoming)d->camera=d->home;
    save_pose(d);
    if(d->demo)lesson(d);
    else battle_advance(b);
    if(e.kind==BE_USED)follow_through(d);
    else next_event(d);
}

static int scroll(int i,int dir,int n) {return n?(i+dir+n)%n:0;}
static int shift_target(unsigned mask,int current,int dir) {
    for(int i=0;i<4;i++) {
        current=scroll(current,dir,4);
        if(mask&(1u<<current))return current;
    }
    return 1;
}

static bool start_move(Duel *d,int target) {
    if(!battle_choose_target(&d->battle,BATTLE_MOVE,d->move,target,0,d->mega))return false;
    next_event(d);
    return true;
}
static void fight_choice(Duel *d,MenuInput key) {
    Battle *b=&d->battle;
    int s=b->chooser;
    if(d->forfeit) {
        if(key.back)d->forfeit=false;
        else if(key.ok) {b->result=BATTLE_FLED;b->phase=BATTLE_DONE;d->finished=true;}
        return;
    }
    if(d->details && key.back) {d->details=false;return;}
    if(d->practice && key.start) {d->forfeit=true;return;}
    if(b->safari.active) {
        static const BattleAction action[CMD_COUNT]={BATTLE_BALL,BATTLE_BAIT,BATTLE_ROCK,BATTLE_RUN};
        d->command=scroll(d->command,key.y?key.y:key.x,CMD_COUNT);
        if(key.ok && battle_choose(b,action[d->command],0))next_event(d);
        return;
    }
    if(key.z && !d->aiming && battle_can_mega(b,s)) {
        d->mega=!d->mega;
        d->sfx=SFX_SWITCH_POCKETS;
    }
    if(d->aiming) {
        if(key.back) {d->aiming=false;return;}
        if(key.x || key.y) {
            // Positions 0/2 are left/right near, 1/3 left/right far.
            int dest=d->target^(key.x?2:1);
            if(d->targets&(1u<<dest))d->target=dest;
            else d->target=shift_target(d->targets,d->target,key.x?key.x:key.y);
        }
        if(key.ok && !start_move(d,d->target))d->sfx=SFX_MENU;
        return;
    }
    if(d->choosing) {
        if(key.back) {d->choosing=false;return;}
        if(!key.ok && !key.x && !key.y)return;
        bool struggle=battle_must_struggle(b);
        int n=0;
        if(!struggle)while(n<4 && b->mon[s].move[n])n++;
        d->move=struggle?0:scroll(d->move,key.y?key.y:key.x,n);
        if(!key.ok)return;
        uint8_t mask=battle_target_mask(b,d->move);
        const BdMove *m=bd_move(struggle?BD_STRUGGLE:b->mon[s].move[d->move]);
        if(b->doubles && m && (mask&(mask-1)) &&
           (m->target==BD_MOVE_TARGET_SELECTED || m->target==BD_MOVE_TARGET_ALLY_OR_SELF ||
            m->target==BD_MOVE_TARGET_CURSE)) {
            d->details=false;
            d->aiming=true;
            d->targets=mask;
            d->target=(mask&(1u<<(s^1)))?(s^1):shift_target(mask,0,1);
        } else if(!start_move(d,-1))d->sfx=SFX_MENU;
        return;
    }
    if(b->boss_weakened)d->command=CMD_BAG+scroll(d->command-CMD_BAG,key.y?key.y:key.x,2);
    else d->command=scroll(d->command,key.y?key.y:key.x,CMD_COUNT);
    if(key.back) {
        if(battle_undo(b)) {next_event(d);return;}
        d->command=CMD_RUN;
    }
    if(!key.ok)return;
    switch(d->command) {
        case CMD_FIGHT:
            d->choosing=true;
            d->move=0;
            while(d->move<3 && !battle_can_choose(b,BATTLE_MOVE,d->move))d->move++;
            if(!b->mon[s].move[d->move])d->move=0;
            break;
        case CMD_TEAM:case CMD_BAG:pack_open(d->pack,b,d->command==CMD_BAG);break;
        case CMD_RUN:
            if(b->trainer && d->practice)d->forfeit=true;
            else if(battle_menu_run(b))next_event(d);
            else d->sfx=SFX_MENU;
            break;
    }
}
// Follow the acting side through contact. The home framing is shared by
// command selection and the entrance, independent of the field orbit.
static Lens safari_view(const Duel *d,int side) {
    Lens focus=portrait_view(d,side,.18f,.185f,3.42f);
    // Keep a gap between the berry at the feet and the dialogue box,
    // and leave room above the head for an angry hop.
    focus.distance*=1.18f;
    focus.y-=focus.distance*.019f;
    return focus;
}
#include "duel_camera.inc"
static void pan(Duel *d,float dt) {
    Lens *c=&d->camera;
    const Battle *b=&d->battle;
    Lens home=d->home;
    Lens target=home;
    if(d->look.held || d->look.focus) {
        follow_view(d,&d->look.goal,dt);
        return;
    }
    bool waiting=b->phase==BATTLE_CHOICE && !d->aiming && !d->choosing && !d->details && !d->forfeit;
    if(b->phase==BATTLE_CHOICE && d->choosing && !d->aiming && !d->details &&
       b->mon[b->chooser].move[3] && !d->forfeit && !battle_must_struggle(b)) {
        // Tilt down a little for the expanded menu. This lifts the far
        // feet clear of Move Info while keeping both teams in view.
        float span=home.distance-(b->doubles?1.27f:1.49f);
        float far=span+d->back+(b->doubles?3.59f:3.62f);
        float top=duel_size(duel_species(d,1)).top;
        if(b->doubles)top=fmaxf(top,duel_size(duel_species(d,3)).top);
        float tall=between((top/far-.10f)*10.f,0,1);
        target.pitch+=.034f;
        target.y-=.034f*1.4f+.016f*span;
        target.distance+=span*(.018f+tall*(b->doubles?.132f:.072f));
        if(!b->doubles) {
            target.yaw=-.078f;
            target.x=.021f*span;
        }
    }
    if(d->look.returning) {
        follow_view(d,&target,dt);
        if(d->elapsed>.53f || fabsf(c->yaw-target.yaw)<.015f)d->look.returning=false;
        return;
    }
    if(waiting && d->trainer && d->elapsed>5.f) {
        float t=fmodf(d->elapsed-5.f,16.f);
        if(t<5.33f) {
            d->wide=true;
            *c=sideline(d,t);
            return;
        }
    }
    if(d->wide) {*c=home;d->wide=false;}
    if(waiting && d->elapsed>5.f) {
        // A short, unhurried orbit between commands. The foreground stays
        // above the plates and targeting always returns to the main axis.
        float t=fmodf(d->elapsed-5.f,13.f);
        if(t<7.6f) {
            float s=sinf(.4133674f*t),u=s*s;
            float k=u*cosf(.4133674f*t);
            target.yaw=(b->doubles?.13f:.235f)*k;
            target.distance+=u*(b->doubles?.47f:.28f);
            target.pitch-=.038f*u;
            target.y+=.028f*u;
        }
    }
    if(b->phase==BATTLE_EVENT && b->event.kind==BE_DAMAGE) {
        if(duel_child(d,NULL)) {*c=bond_shot(d);return;}
        // Cut on contact. Hold this camera against the ground, not the
        // victim's root, so the skid and the return cover visible distance.
        int victim=b->event.side;
        if(d->fx.data && d->elapsed<d->start[victim])return;
        float x,z;
        duel_position(d,victim,&x,&z);
        float sign=victim&1?1.f:-1.f;
        Lens hit={x+.31f*sign,.47f,z-.16f*sign,
                  victim&1?-.32f:.24f,.21f,b->doubles?5.81f:5.51f};
        DuelSize hurt=duel_size(duel_species(d,victim));
        if(duel_species(d,victim)==BD_EXEGGUTOR_ALOLA)hurt.top=2.55f;
        hit.y=fmaxf(.34f,hurt.top*.38f);
        hit.distance=fmaxf(hit.distance,hurt.top*2.53f);
        // Keep a seam of room for long tails and the critical tumble.
        if(b->event.critical)hit.distance+=.54f;
        if(d->fx.data && move_fx_mesh(&d->fx)==FX_TRAVEL) {
            // Keep the attacker beside the impact point instead of
            // between the lens and the opponent during its recovery.
            int a=d->fx.actor;
            float ax,az;
            duel_position(d,a,&ax,&az);
            float dx=x-ax,dz=z-az,distance=hypotf(dx,dz);
            if(distance>.01f) {
                DuelSize lead=duel_size(duel_species(d,a));
                if(duel_species(d,a)==BD_EXEGGUTOR_ALOLA)lead.top=2.55f;
                float gap=attack_contact(lead,hurt,lead.height,hurt.height,distance);
                float track=.42f*gap-.14f-.22f*approach(d->elapsed,.13f,.52f);
                hit.x=x-dx*track/distance;
                hit.z=z-dz*track/distance;
                hit.yaw=atan2f(-dz*sign,dx*sign);
                float top=fmaxf(hurt.top,lead.top*.83f);
                hit.y=fmaxf(.44f,.46f*top);
                hit.distance=fmaxf(hit.distance+.42f,2.78f*top+.2f*gap);
            }
        }
        if(d->fx.data && move_fx_mesh(&d->fx)==FX_WIND) {
            float orbit=approach(d->elapsed,.04f,.79f);
            hit.yaw=(victim&1?.44f:.95f)+.29f*orbit;
            hit.distance+=.52f-.41f*orbit;
            hit.pitch=.121f+.055f*orbit;
            hit.y+=.29f-.12f*orbit;
        }
        if(d->fx.data && move_fx_mesh(&d->fx)==FX_BREAKER) {
            hit.yaw=victim&1?1.25f:.79f;
            hit.pitch=.28f;
        }
        *c=hit;
        return;
    }
    if(b->phase==BATTLE_EVENT) {
        if(b->event.kind==BE_APPEARED && b->event.side!=3) {
            if(duel_wild_intro(d)) {*c=wild_arrival_view(d,d->elapsed+dt);return;}
            if(d->trainer) {
                *c=dolly(intro_view,challenge_view(d),d->elapsed+dt,DUEL_SLIDE+.06f,1.75f);
                return;
            }
            if(!b->safari.active) {*c=intro_view;return;}
            Lens start=home;
            start.y+=.25f;
            start.distance*=.926f;
            start.pitch-=.079f;
            start.yaw=-.10f;
            *c=dolly(start,home,d->elapsed,DUEL_SLIDE+.08f,DUEL_ENTRANCE-.08f);
            return;
        }
        if(b->event.kind==BE_RECALL && !b->doubles && !b->event.side) {
            Lens close=portrait_view(d,0,.44f,.12f,2.64f);
            *c=dolly(home,close,d->elapsed,0,.48f);
            return;
        }
        if(b->event.kind==BE_SEND && d->incoming) {
            *c=team_shot(d,b->event.side);
            return;
        }
        if(b->event.kind==BE_SEND) {
            // Track the flight to its landing point. Give the partner its
            // own shot after it has emerged, then ease back for the menu.
            Lens close=portrait_view(d,b->event.side,.41f,.117f,2.44f);
            close.x-=.121f*close.y;close.z+=.145f*close.y;
            Lens flight={-.30f,.84f,.49f,.08f,.18f,5.81f};
            flight.x+=close.x*.42f;
            flight.y=fmaxf(flight.y,close.y*.93f);
            flight.distance=fmaxf(flight.distance,close.distance+1.7f);
            float t=d->elapsed;
            if(duel_full_draw(d)) {
                // Reverse angle during the draw, orbit with the throw, then
                // come back around the new partner on the same side.
                Lens hand={DUEL_STAND_X+.05f,1.44f,DUEL_STAND_Z-.23f,2.38f,.032f,2.56f};
                Lens arc={-1.12f,1.78f,2.65f,1.76f,.082f,2.12f};
                Lens portrait=portrait_view(d,b->event.side,1.64f,.145f,2.29f);
                if(b->environment==BENV_UNDERWATER)hand.y+=.16f;
                *c=dolly(waist_view(d),hand,t,.52f,DUEL_SWAP_THROW);
                *c=dolly(*c,arc,t,DUEL_SWAP_THROW-.12f,DUEL_SWAP_THROW+.43f);
                *c=dolly(*c,portrait,t,DUEL_SWAP_THROW+.39f,DUEL_SWAP_LAND+.19f);
                *c=dolly(*c,home,t,DUEL_SWAP_LAND+.80f,DUEL_SWAP_END+.04f);
            } else {
                *c=dolly(intro_view,flight,t,.61f,1.12f);
                *c=dolly(*c,close,t,1.19f,1.75f);
                *c=dolly(*c,home,t,1.96f,2.47f);
            }
            return;
        }
        if(b->event.kind==BE_THROW || b->event.kind==BE_SAFARI_TOSS) {
            if(d->demo && d->elapsed<DUEL_RELEASE) {*c=intro_view;return;}
            if(!d->demo) {
                int opponent=catch_side(d);
                float px,pz,mx,mz;
                duel_stand(d,0,&px,&pz);
                duel_position(d,opponent,&mx,&mz);
                float flight=d->elapsed-duel_cast_delay(d);
                // Keep the thrower's palm on the left, then follow the
                // action into the opposing lane until the Ball lands.
                Lens cast={px+.84f,1.26f,pz-.51f,-.129f,.088f,4.16f};
                Lens mid={(px+mx)*.50f,1.42f,(pz+mz)*.5f,-.041f,.086f,4.64f};
                Lens close={mx,.72f,mz,.18f,.148f,3.51f};
                float top=duel_size(duel_species(d,opponent)).top;
                if(b->event.kind==BE_SAFARI_TOSS) {
                    // The target stays on its feet. Keep its whole body
                    // in frame through the landing and the reaction.
                    float span=duel_safari_flight(d);
                    close=safari_view(d,opponent);
                    mid.y=fmaxf(1.1f,.72f+top*.33f);
                    *c=dolly(cast,mid,flight,-.12f,span*.55f);
                    *c=dolly(*c,close,flight,.27f*span,span+.09f);
                    return;
                }
                float phase=smooth01(clamp01((flight-.31f)/.43f));
                close.y+=(1-phase)*fmaxf(0,top*.42f-.69f);
                close.distance+=(1-phase)*fmaxf(0,top*2.06f-3.4f);
                *c=dolly(cast,mid,flight,-.08f,.28f);
                *c=dolly(*c,close,flight,.18f,.52f);
                return;
            }
        }
    }
    float strength=0,angle=0;
    unsigned subject=b->event.side<4?b->event.side:0;
    bool thrown=false;
    if(b->phase==BATTLE_EVENT) {
        switch(b->event.kind) {
            case BE_APPEARED:case BE_SEND:case BE_RECALL:
                strength=.52f;angle=(subject&1)?.12f:-.14f;break;
            case BE_MEGA:
                *c=mega_camera(d,subject);
                return;
            case BE_USED: {
                if(d->skip_scene)break;
                float p=clamp01(d->elapsed/d->duration);
                if(d->fx.data && d->fx.target!=d->fx.actor) {
                    // Both endpoints of a shot must stay visible. A small
                    // truck follows the effect across the projected stage.
                    float x,z,u,v;
                    duel_position(d,d->fx.actor,&x,&z);
                    duel_position(d,d->fx.target,&u,&v);
                    float k=.35f+.30f*smooth01(p);
                    target.x=.51f*(x+k*(u-x));target.z=.54f*(z+k*(v-z));
                    target.yaw=((b->turn&1)?.093f:-.076f)+.14f*(p-.5f);
                    target.pitch=.25f;
                    target.distance=b->doubles?7.02f:5.92f;
                    if(b->doubles) {
                        target.x=home.x+.14f*(x+k*(u-x));
                        target.yaw*=.42f;
                        target.z=home.z+.25f*target.z;
                        target.pitch=.274f;
                    }
                    FxMesh mesh=move_fx_mesh(&d->fx);
                    if(mesh>=FX_FLAME && !b->doubles) {
                        target.yaw=.28f+.29f*p;
                        target.distance=6.42f+.23f*p;
                        target.y=.47f;
                        target.pitch=.205f;
                    }
                    if(mesh==FX_TRAVEL) {
                        FxPath path=move_fx_path(d->fx.move);
                        float rel=d->elapsed-d->duration-.085f;
                        float follow=approach(rel,-.45f,0);
                        target.yaw=b->doubles?.32f:.57f+.24f*p;
                        target.pitch=b->doubles?.275f:.185f;
                        target.distance=(b->doubles?8.57f:7.40f)-1.14f*follow;
                        target.x=(x+u)*.5f+.24f*follow*(u-x);
                        target.z=(z+v)*.5f+.24f*follow*(v-z);
                        float high=fmaxf(fminf(3.7f,duel_size(duel_species(d,d->fx.actor)).top),
                                         fminf(3.7f,duel_size(duel_species(d,d->fx.target)).top));
                        target.y=fmaxf(.59f,.43f*high);
                        target.distance=fmaxf(target.distance,high*2.82f);
                        if(path==PATH_TOSS) {
                            float up=approach(rel,-1.43f,-.79f)*(1-approach(rel,-.60f,-.05f));
                            target.x+=.17f*up*(u-x);target.z+=.17f*up*(v-z);
                            target.y+=1.56f*up;
                            target.yaw+=.39f*up;
                            target.distance+=.37f*up;
                        } else if(path==PATH_FLY) {
                            float up=d->fx.charge?approach(p,0,.52f):1-approach(p,.42f,.96f);
                            target.y+=1.82f*up;
                            target.distance+=.86f*up;
                        } else if(path==PATH_LEAP || path==PATH_SOAR)
                            target.y+=.43f*approach(rel,-.66f,-.27f)*(1-follow);
                    }
                    if(mesh==FX_WIND) {
                        // Follow the leading edge but leave air above the target.
                        float follow=approach(p,.21f,.97f);
                        float lead=.5f+(b->doubles?.14f:.41f)*follow;
                        target.x=b->doubles?.16f*(u+x):x+lead*(u-x);
                        target.z=b->doubles?home.z:z+lead*(v-z);
                        target.yaw=(b->doubles?.36f:.68f)+.28f*follow;
                        target.distance=(b->doubles?8.62f:8.37f)-1.24f*follow;
                        if(!b->doubles && d->fx.actor&1)target.distance+=.32f;
                        target.pitch=(b->doubles?.29f:.21f)-.091f*follow;
                        target.y=.72f+.32f*follow;
                    }
                    if(mesh==FX_BREAKER) {
                        // Let the player see the crest curl in profile
                        // without covering the far side on the approach.
                        target.yaw=b->doubles?.45f:d->fx.actor&1?.53f+.17f*p:1.63f-.24f*p;
                        target.pitch=b->doubles?.33f:.245f;
                        target.distance=b->doubles?8.12f:7.22f;
                        target.y=.43f;
                    }
                    float extra=home.distance-(b->doubles?7.04f:6.42f);
                    if(extra>0) {
                        target.distance+=extra;
                        target.y+=extra*(b->doubles?.115f:.148f);
                    }
                    // A reverse-angle or impact cut has no intermediate
                    // pan. Begin a new projectile with both ends in view.
                    if(d->elapsed<=dt) {*c=target;return;}
                } else {strength=.56f;angle=(subject&1)?.23f:-.24f;}
                break;
            }
            case BE_EFFECT:
                if(b->safari.active) {
                    *c=safari_view(d,subject);
                    return;
                }
                if(b->event.doll) {strength=.81f;angle=subject&1?.12f:-.44f;}
                break;
            case BE_FAINT: strength=.91f;angle=(subject&1)?-.47f:.62f;break;
            case BE_HEAL:case BE_STATUS:case BE_LEVEL:
                strength=.6f;angle=(subject&1)?.22f:-.42f;break;
            case BE_THROW:
                strength=d->elapsed>duel_cast_delay(d)+.32f?.62f:0;subject=catch_side(d);angle=.16f;break;
            case BE_CAUGHT:case BE_SHAKE:case BE_BREAK_FREE:
                strength=.96f;subject=catch_side(d);angle=.39f;
                thrown=b->event.kind!=BE_BREAK_FREE;
                break;
            default:break;
        }
    }
    if(strength>0) {
        float x,z;
        duel_position(d,subject,&x,&z);
        if(b->event.kind==BE_FAINT) {
            float y=0;
            duel_knockback(d,subject,&x,&y,&z);
        }
        target.x=x*strength;
        target.z=z*strength;
        // Close shots follow the actor's midline. The low angle used to
        // clear the command plates would point below a resting Ball.
        Lens focus=portrait_view(d,subject,angle,.125f,3.27f);
        target.y=thrown?.25f:home.y+(focus.y-home.y)*strength;
        target.distance=thrown?2.72f:fmaxf(focus.distance,home.distance-2.25f*strength);
        target.yaw=angle;
        target.pitch+=(thrown?.19f:-.065f)*strength;
    }
    if(fabsf(c->yaw-target.yaw)>1.75f) {*c=target;return;}
    float k=1.f-expf(-dt*(strength>0?4.85f:7.1f));
#define PAN(v) c->v+=(target.v-c->v)*k
    PAN(x);PAN(y);PAN(z);PAN(yaw);PAN(pitch);PAN(distance);
#undef PAN
}
void duel_update(Duel *d,MenuInput key,float dt) {
    Battle *b=&d->battle;
    d->cry=0;
    d->sfx=d->overlay_sfx=SFX_NONE;
    if(d->finished)return;
    if(d->pack->screen!=PACK_CLOSED) {
        unsigned before=b->ready;
        int who=b->chooser;
        pack_update(d->pack,&key);
        // Canceling the optional party picker means staying in. The
        // required picker after a KO cannot close until a member is sent.
        if(d->pack->screen==PACK_CLOSED && b->phase==BATTLE_SHIFT_OFFER)
            battle_choose(b,BATTLE_SWITCH,-1);
        if(d->pack->screen==PACK_CLOSED && (b->phase!=BATTLE_CHOICE ||
            b->ready!=before || who!=b->chooser))next_event(d);
        return;
    }
    if(d->ordering) {
        d->order_time+=dt;
        d->clock+=dt;
        d->camera=order_shot(d,b->event.side);
        if(d->last_mon && b->event.kind==BE_SEND) {
            Story *s=d->last_mon;
            s->repeat-=dt;
            if(s->repeat<=0 && (key.ok || key.back)) {
                if(s->text[s->offset]) {
                    story_page(s);
                    d->sfx=SFX_READ_TEXT_2;
                } else {
                    d->last_mon=NULL;
                    next_event(d); // The same send event, with its full animation.
                }
            }
            return;
        }
        if(d->order_time>=DUEL_ORDER) {
            d->ordering=false;
            d->camera=d->home;
        }
        return;
    }
    if(b->phase==BATTLE_CHOICE && (key.x || key.y || key.ok || key.back ||
       key.z || key.more || key.start))d->elapsed=0;
    // After the speed lines clear, let all four trainers share a beat
    // before the push to the challengers. Advance the rigs throughout.
    // next_event clears the trainer pose timer before every send-out.
    if(b->guest_class && b->phase==BATTLE_EVENT && b->event.kind==BE_APPEARED &&
       d->order_time<DUEL_SETTLE) {
        float held=fminf(d->elapsed+dt-(DUEL_SLIDE+.08f),DUEL_SETTLE-d->order_time);
        if(held>0) {
            d->clock+=held;
            d->order_time+=held;
            dt-=held;
            if(dt<=0)return;
        }
    }
    bool mega_cut=b->phase==BATTLE_EVENT && b->event.kind==BE_MEGA;
    if(!mega_cut)pan(d,dt);
    d->clock+=dt;
    float before=d->elapsed;
    d->elapsed+=dt;
    if(mega_cut)d->camera=mega_camera(d,b->event.side);
    bool shift=b->phase==BATTLE_SHIFT_OFFER;
    if((b->phase==BATTLE_CHOICE || b->phase==BATTLE_LEARN_REQUIRED ||
        b->phase==BATTLE_SWITCH_REQUIRED || shift) && (key.ok || key.back))
        d->sfx=SFX_READ_TEXT_2;
    if(b->phase==BATTLE_CHOICE)fight_choice(d,key);
    else if(b->phase==BATTLE_SWITCH_REQUIRED || shift) {
        // AskUseNextPokemon and OfferSwitch default to Yes. B means No.
        d->move=scroll(d->move,key.y?key.y:key.x,2);
        if(key.back || (key.ok && d->move)) {
            if(battle_choose(b,shift?BATTLE_SWITCH:BATTLE_RUN,shift?-1:0))next_event(d);
        } else if(key.ok)pack_open(d->pack,b,false);
    } else if(b->phase==BATTLE_LEARN_REQUIRED) {
        if(d->declining) {
            if(key.back)d->declining=false;
            else if(key.ok && battle_choose(b,BATTLE_LEARN,-1))next_event(d);
        } else {
            d->move=scroll(d->move,key.y,4);
            if(key.back)d->declining=true;
            else if(key.ok && battle_choose(b,BATTLE_LEARN,d->move))next_event(d);
        }
    } else if(b->phase==BATTLE_EVENT) {
        BattleEventKind e=b->event.kind;
        if(e==BE_APPEARED && !b->trainer && before<.68f && d->elapsed>=.68f)
            d->cry=duel_species(d,b->event.side==3?3:1);
        // Trigger on the crossing, even when a slow frame skips past it.
        // The sound sits in the AI queue briefly before it reaches the
        // speakers. Let the initial pop clear before the species cry.
        if(d->fx.data) {
            uint8_t cue=move_fx_sound(&d->fx,duel_fx_time(d));
            if(cue==255)d->cry=duel_species(d,d->fx.actor);
            else d->sfx=cue;
        }
        if(e==BE_MEGA) {
            if(!before)d->sfx=SFX_MEGA_TRANSFORMATION;
            if(before<MEGA_CRY && d->elapsed>=MEGA_CRY)
                d->cry=duel_species(d,b->event.side);
        } else if(e==BE_SEND) {
            float toss=(d->incoming?DUEL_TEAM_THROW:duel_full_draw(d)?DUEL_SWAP_THROW:DUEL_RELEASE)-.077f;
            float land=duel_launch(d);
            if(before<toss && d->elapsed>=toss)d->sfx=SFX_THROW_BALL;
            if(before<land-.095f && d->elapsed>=land-.095f)d->sfx=SFX_BALL_POOF;
            if(before<land+.265f && d->elapsed>=land+.265f)d->cry=duel_species(d,b->event.side);
        } else if(e==BE_SAFARI_TOSS) {
            float toss=duel_cast_delay(d)-.077f;
            float hit=toss+duel_safari_flight(d);
            if(before<toss && d->elapsed>=toss)d->sfx=SFX_THROW_BALL;
            if(b->event.detail==BATTLE_ROCK && before<hit && d->elapsed>=hit)d->sfx=SFX_TACKLE;
        } else if(e==BE_THROW) {
            float delay=duel_cast_delay(d);
            float toss=delay-.077f;
            if(!d->demo && b->critical_capture && before<DUEL_CAST_READY-.077f &&
               d->elapsed>=DUEL_CAST_READY-.077f)d->sfx=SFX_RAZOR_WIND;
            if(before<toss && d->elapsed>=toss)d->sfx=SFX_THROW_BALL;
            float hit=delay+.30f;
            if(duel_deflect(d)) {
                if(before<hit && d->elapsed>=hit)d->sfx=SFX_DAMAGE;
            } else {
                if(before<hit && d->elapsed>=hit)d->sfx=SFX_BALL_POOF;
                if(before<hit+.268f && d->elapsed>=hit+.268f)d->sfx=SFX_CHANGE_DEX_MODE;
                if(before<hit+.515f && d->elapsed>=hit+.515f)d->sfx=SFX_BALL_BOUNCE;
            }
        } else if(e==BE_DAMAGE) {
            float hit=d->start[b->event.side]-.077f;
            if(b->event.amount && before<hit && d->elapsed>=hit) {
                int factor=b->event.detail;
                d->overlay_sfx=d->sfx;
                d->sfx=factor>10?SFX_SUPER_EFFECTIVE:factor<10?SFX_NOT_VERY_EFFECTIVE:SFX_DAMAGE;
            }
        } else if(e==BE_EFFECT && b->event.doll) {
            if(b->event.doll!=DOLL_CREATE && !before)d->sfx=SFX_DAMAGE;
            float pop=b->event.doll==DOLL_BREAK?.36f:.08f;
            if(b->event.doll!=DOLL_HIT && before<pop && d->elapsed>=pop)d->sfx=SFX_BALL_POOF;
        } else if(e==BE_FAINT) {
            if(!before)d->sfx=SFX_KINESIS;
            if(before<.96f && d->elapsed>=.96f)d->sfx=SFX_FAINT;
        } else if(!before) {
            if(e==BE_SHAKE)d->sfx=SFX_BALL_WOBBLE;
            if(e==BE_CAUGHT)d->sfx=SFX_CAUGHT_MON;
            if(e==BE_LEVEL)d->sfx=SFX_HIT_END_OF_EXP_BAR;
            if(e==BE_HEAL)d->sfx=SFX_POTION;
            if(e==BE_RECALL || e==BE_BREAK_FREE)d->sfx=SFX_BALL_POOF;
            if(e==BE_FLED && !b->event.move)d->sfx=SFX_RUN;
        }
        if(duel_page(d)) {
            // A press made while the camera or EXP meter settles must
            // not also dismiss the text on the first ready frame.
            d->elapsed=fminf(d->elapsed,d->duration);
            if(before>=d->duration && (key.ok || key.back)) {
                d->sfx=SFX_READ_TEXT_2;
                finish_event(d);
            }
            return;
        }
        bool wait=e==BE_MEGA || e==BE_USED || e==BE_APPEARED || e==BE_SEND || e==BE_DAMAGE || e==BE_FAINT ||
                  e==BE_SAFARI_TOSS || e==BE_THROW || e==BE_SHAKE || e==BE_RECALL || e==BE_FLED;
        bool advance=!wait && !(e==BE_EFFECT && b->event.doll) && key.ok && d->elapsed>=.32f;
        if(advance && d->elapsed<d->duration)d->sfx=SFX_READ_TEXT_2;
        if(d->elapsed>=d->duration || advance)finish_event(d);
    }
}
bool duel_mega_badge(const Duel *d,int side) {
    const Battle *b=&d->battle;
    if((unsigned)side>=(b->doubles?4u:2u))return false;
    unsigned team=side&1;
    // The glyph belongs to a live transformed party slot. An unused
    // Mega Stone or the team flag after switching cannot light it.
    return d->visible[side] && b->mon[side].hp && b->mega_used[team] &&
        b->index[side]<6 && b->index[side]==b->mega_slot[team] &&
        b->mon[side].species>=BD_FIRST_MEGA_POKEMON;
}
void duel_health(const Duel *d,int side,BattleMon *m) {
    *m=d->battle.mon[side];
    if(d->battle.phase!=BATTLE_EVENT)return;
    float x=(d->elapsed-d->start[side])/.43f;
    x=x<0?0:x>1?1:x;
    int hp=d->old_hp[side];
    m->hp=(int)(hp+(m->hp-hp)*x+.5f);
    if(!(side&1))m->exp=(uint32_t)(d->old_xp[side]+((int)m->exp-(int)d->old_xp[side])*x);
}

// The move theater only drives the presentation clock. It borrows no
// battle turns and never consumes PP, HP, items or gameplay random rolls.
void duel_show_move(Duel *d,uint16_t move) {
    duel_show_move_from(d,move,0,1);
}
void duel_show_move_from(Duel *d,uint16_t move,unsigned actor,unsigned target) {
    Battle *b=&d->battle;
    unsigned actors=b->doubles?4:2;
    if(actor>=actors || target>=actors || !bd_move(move))return;
    d->showcase=true;
    d->visible[actor]=d->visible[target]=true;
    b->event=(BattleEvent){.kind=BE_USED,.side=actor,.target=target,.move=move,
                            .detail=move_fx_has_charge(move)};
    b->phase=BATTLE_EVENT;
    b->acting=actor;
    d->target=target;
    next_event(d);
    d->camera=d->home;
}
void duel_replay_move(Duel *d,float dt) {
    Battle *b=&d->battle;
    uint16_t move=b->event.move;
    d->sfx=d->overlay_sfx=SFX_NONE;d->cry=0;
    d->elapsed+=dt;
    d->clock+=dt;
    pan(d,dt);
    if(d->fx.data) {
        uint8_t cue=move_fx_sound(&d->fx,duel_fx_time(d));
        if(cue==255)d->cry=duel_species(d,b->acting);else d->sfx=cue;
    }
    if(b->event.kind==BE_USED) {
        if(d->elapsed>=d->duration) {
            if(b->event.detail==1) {
                b->event.detail=0;
                next_event(d);
                return;
            }
            const BdMove *mv=bd_move(move);
            bool strike=mv && mv->category!=BD_STATUS;
            if(move==BD_SUBSTITUTE) {
                b->event=(BattleEvent){.kind=BE_EFFECT,.side=b->acting,.move=move,.doll=DOLL_CREATE,
                                       .message="made a substitute!"};
            } else {
                b->event=(BattleEvent){.kind=strike?BE_DAMAGE:BE_NONE,.side=d->target,.move=move,
                                       .amount=1,.detail=10};
            }
            follow_through(d);
            if(strike) {
                d->overlay_sfx=d->sfx;
                d->sfx=SFX_DAMAGE;
            }
        }
    } else if(b->event.doll && d->elapsed-dt<.08f && d->elapsed>=.08f)d->sfx=SFX_BALL_POOF;
    else if(d->elapsed>=d->duration+.53f)duel_show_move_from(d,move,b->acting,d->target);
}
