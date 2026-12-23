// Trainers through Mikan. Object movement, placement and story transitions
// belong to the map. This module uses source-local coordinates throughout.
#include "challengers.h"
#include "adventure.h"
#include "island_text.h"
#include "trainers.h"
#include <math.h>

typedef struct { uint8_t area,first; } Group;
static const Group groups[]={
    {ROUTE50,1},{ROUTE51,5},{JUNGLE,8},{ROUTE52,13},{ENCOUNTER_MIKAN_GYM,20}
};
enum { GROUPS=sizeof(groups)/sizeof(*groups), GYM_FIRST=20 };
static const uint8_t special[ENCOUNTER_STORIES][2]={
    [ENCOUNTER_GRUNT]={TANGELO,5}, [ENCOUNTER_TRACEY]={TANGELO,9},
    [ENCOUNTER_CROSS]={JUNGLE,6}, [ENCOUNTER_CISSY]={ENCOUNTER_MIKAN_GYM,4}
};
static bool story(unsigned code) {return code>=CH_GRUNT && code<=CH_CISSY;}
static const Group *group(int area) {
    for(int i=0;i<GROUPS;i++)if(groups[i].area==area)return &groups[i];
    return NULL;
}
int challenger_area(unsigned code) {
    if(story(code))return special[code-CH_GRUNT][0];
    if(code && code<=CH_ORDINARY)
        for(int i=GROUPS-1;i>=0;i--)if(code>=groups[i].first)return groups[i].area;
    return -1;
}
const EncounterTrainer *challenger_row(unsigned code) {
    if(!code || code>CH_ORDINARY)return NULL;
    const Group *map=group(challenger_area(code));
    if(!map)return NULL;
    unsigned count;
    const EncounterTrainer *rows=encounter_trainers(map->area,&count);
    unsigned i=code-map->first;
    return rows && i<count?rows+i:NULL;
}
int challenger_object(unsigned code) {
    if(story(code))return special[code-CH_GRUNT][1];
    const EncounterTrainer *row=challenger_row(code);
    return row?row->object:0;
}
uint8_t challenger_id(int area,int object) {
    if(object<=0)return CH_NONE;
    const Group *map=group(area);
    if(map) {
        unsigned count;
        const EncounterTrainer *rows=encounter_trainers(area,&count);
        for(unsigned i=0;i<count;i++)if(rows[i].object==object)return map->first+i;
    }
    for(int i=0;i<ENCOUNTER_STORIES;i++)
        if(special[i][0]==area && special[i][1]==object)return CH_GRUNT+i;
    return CH_NONE;
}
bool challenger_defeated(uint32_t wins,unsigned code) {
    return code && code<=CH_ORDINARY && (wins&(1u<<(code-1)));
}
bool challenger_can_lose(unsigned code) {
    return code==CH_TRACEY || code==CH_CROSS;
}
bool challenger_visible(unsigned code,int period,bool female) {
    const EncounterTrainer *row=challenger_row(code);
    if(!row || (unsigned)period>=4 || !(row->periods&(1u<<period)))return false;
    return code<GYM_FIRST || (row->object<8)==female;
}

// A clock-derived sequence keeps the actor, collision and encounter checks
// on the same frame without consuming wild rolls or storing an NPC timer.
// Slow and fast spinners use the source's nonzero even sleep lengths.
// Pair complementary holds to permit random access after a menu or warp.
static uint32_t spin_seed(uint32_t key) {
    key^=key>>16;
    key*=0x7feb352du;
    key^=key>>15;
    return key;
}
int challenger_facing(unsigned code,float seconds) {
    const EncounterTrainer *r=challenger_row(code);
    if(!r)return 0;
    if(!r->spin)return r->facing;
    uint32_t frame=seconds>0 && seconds<70000000.f?(uint32_t)(seconds*60):0;
    if(r->spin==3) {
        // SPRITEMOVEDATA_SPINCLOCKWISE starts facing RIGHT.
        static const uint8_t clockwise[]={3,0,2,1};
        return clockwise[frame/32%4];
    }
    unsigned period=r->spin==1?256:64;
    uint32_t key=code*0x9e3779b9u+frame/period,random=spin_seed(key);
    unsigned first=2+2*((random>>8)%(period/2-1));
    // data/sprites/map_objects.asm initializes both random spinners
    // looking DOWN. Turn only once the first hold has elapsed.
    int dir=frame<period?0:random&3;
    if(frame%period<first)return dir;
    int next=(random>>2)&3;
    if(r->spin==1)return next;
    // RandomSpinFast turns away from its current facing. Avoid a repeat
    // across the two-hold boundary as well as within a pair.
    if(next==dir)next^=3;
    if(next==(int)(spin_seed(key+1)&3))next^=dir==(next^1)?2:1;
    return next;
}

// Follow the same occupied cells and dynamic objects as field collision.
// Do this only for a candidate already in a narrow, forward-facing lane.
static bool unobstructed(const Game *g,int actor,float dx,float dz) {
    float x=spot_x(spots+actor),z=spot_z(spots+actor);
    int steps=1+(int)(3.f*(fabsf(dx)+fabsf(dz)));
    for(int i=1;i<steps;i++) {
        float u=(float)i/steps;
        if(solid(tile(x+dx*u,z+dz*u)))return false;
    }
    float length=dx*dx+dz*dz;
    for(int i=0;i<spot_count;i++) {
        const Spot *s=spots+i;
        if(i==actor || (s->type!=LOCAL && s->type!=CREATURE && s->type!=SMASH) ||
           shore_hidden(g,i) || collected(g,i))continue;
        float u=spot_x(s)-x,v=spot_z(s)-z;
        float along=u*dx+v*dz,cross=u*dz-v*dx;
        if(along>0 && along<length && cross*cross<.36f*length)return false;
    }
    return true;
}

static uint8_t sight(const Game *g,int area,float x,float z,int period,bool female,float time,uint32_t wins) {
    const Group *map=group(area);
    if(!map || (unsigned)period>=4 || x<0 || z<0 || x>255 || z>255)return CH_NONE;
    unsigned count;
    const EncounterTrainer *rows=encounter_trainers(area,&count);
    // home/trainers.asm checks object order, not nearest distance.
    // CheckTrainerRun on GBC could rotate an unseen spinner instantly.
    // The N64 stick runs automatically, so only a visible turn counts.
    for(unsigned i=0;i<count;i++) {
        const EncounterTrainer *r=rows+i;
        unsigned code=map->first+i;
        if(!r->sight || challenger_defeated(wins,code) ||
           !challenger_visible(code,period,female))continue;
        float dx=x-r->x,dz=z-r->y;
        int actor=-1;
        if(g) {
            float range=SPAN*r->sight+1.f;
            if(fabsf(x-shore_x(area,r->x))>range || fabsf(z-shore_z(area,r->y))>range)continue;
            actor=shore_find(area,LOCAL,r->object);
            if(actor<0 || shore_hidden(g,actor))continue;
            dx=x-spot_x(spots+actor);
            dz=z-spot_z(spots+actor);
        }
        int dir=challenger_facing(code,time);
        float front=dir<2?dz:dx,side=dir<2?dx:dz;
        if(dir==1 || dir==2)front=-front;
        // A 3D actor is centered half a field unit off the source grid.
        // Allow enough width for the centered source path, while leaving
        // the edge of the two-unit tile available to sneak around.
        if(front<.4f || front>(g?SPAN*r->sight+.25f:r->sight) || fabsf(side)>.59f)continue;
        if(!g || unobstructed(g,actor,dx,dz))return code;
    }
    return CH_NONE;
}
uint8_t challenger_sight(int area,int x,int y,int period,bool female,float seconds,uint32_t wins) {
    return sight(NULL,area,x,y,period,female,seconds,wins);
}
uint8_t challenger_watching(const Game *g,bool female,uint32_t wins) {
    if(!g || (unsigned)g->area>=AREAS)return CH_NONE;
    return sight(g,g->area,g->x,g->z,island_period(&g->clock),female,g->trainer_time,wins);
}

static unsigned trainer_id(unsigned code,bool challenge) {
    if(story(code))return encounter_story(code-CH_GRUNT,challenge);
    const EncounterTrainer *row=challenger_row(code);
    return row?row->index:UINT8_MAX;
}
static uint32_t next_seed(uint32_t seed) {
    seed^=seed<<13;
    seed^=seed>>17;
    return seed^(seed<<5);
}
// InitBattleEnvironment resolves the player's collision, independent of
// the trainer's anchor. A puddle (',') is ordinary ground for this check.
static BattleEnvironment trainer_surface(const Game *g) {
    switch(ground_at(g->x,g->z)) {
    case '.':return BENV_GRASS;
    case 'g':return BENV_TALL_GRASS;
    case ':':return BENV_SAND;
    case 'r':return BENV_ROCK;
    case '~':return BENV_WATER;
    case 'h':return BENV_HOT_WATER;
    case 'p':return BENV_POND;
    default:return g->sailing?BENV_WATER:BENV_PLAIN;
    }
}
bool challenger_begin(Adventure *a,Game *g,unsigned code) {
    if(!a || !g || a->practice.active || a->mode==PLAY_BATTLE ||
       !code || code>CH_CISSY || challenger_defeated(a->islands.wins,code))return false;
    if(!story(code) && !challenger_visible(code,island_period(&g->clock),a->female))return false;
    bool challenge=(a->islands.flags&IS_CHALLENGE_MODE)!=0;
    unsigned id=trainer_id(code,challenge);
    const Trainer *tr=trainer_at(id);
    // The title's rental opponent is dormant while playing the story.
    Party *opponent=&a->practice.opponent;
    unsigned options=(challenge?TRAINER_MAX_IVS:0)|(a->mega?0:TRAINER_ORIGINAL_TIMELINE);
    uint32_t seed=next_seed(a->seed);
    if(!tr || !trainer_party_mode(id,opponent,seed,options))return false;
    seed=next_seed(seed);
    if(!duel_trainer(&a->duel,&a->pack,g,a->name,tr,opponent,seed))return false;
    a->seed=seed;
    a->challenger=a->duel.challenger=code;
    progression_prepare(a);
    if(code==CH_CISSY) {
        // Battle SEND already awards the leader's party friendship bonus.
        // Both MikanGym teams use lastmonmsg. Practice battles don't.
        Story *s=&a->story;
        if(island_read(ISLE_CissyLastMonText,s->text,sizeof(s->text),s->speaker,a->name,NULL))
            a->duel.last_mon=s;
    }
    Battle *b=&a->duel.battle;
    int area=challenger_area(code);
    b->trainer_id=a->trainer;
    b->trainer_id_known=true;
    b->location=encounter_landmark(area);
    b->exp_share=a->exp_share && bag_quantity(&a->bag,BAG_EXP_SHARE);
    b->mega_key[0]=a->mega && bag_quantity(&a->bag,BAG_MEGA_CHARM);
    if(!a->mega)b->mega_key[1]=false;
    if(area==ENCOUNTER_MIKAN_GYM) {
        // The room has no overworld weather, even on a stormy island.
        b->weather=BW_CLEAR;b->terrain=BT_NONE;
        b->weather_turns=b->terrain_turns=0;
        b->surfing=false;
        // MapBattleEnvironments overrides even the slate and deck tiles.
        b->environment=BENV_HOT_WATER;
    } else b->environment=trainer_surface(g);
    a->mode=PLAY_BATTLE;
    a->pack.screen=PACK_CLOSED;
    a->steps=0;
    a->scatter=b->mon[1].level>b->mon[0].level+3;
    a->transition=duel_transition_seconds(&a->duel,a->scatter);
    g->map=false;
    g->cue=a->duel.song;
    g->speed=g->stride=g->title_time=g->long_idle_mix=g->still_time=0;
    g->sound=SILENT;
    g->sfx=g->overlay_sfx=SFX_NONE;
    g->spin=(Spin){0};
    return true;
}

RewardPayout challenger_finish(Adventure *a,Game *g,unsigned code,uint32_t *wins,unsigned badges) {
    RewardPayout pay={0};
    if(!a || !g || !wins || !code || code!=a->challenger)return pay;
    Battle *b=&a->duel.battle;
    if(!b->trainer || b->phase!=BATTLE_DONE || !a->duel.trainer)return pay;
    bool challenge=(a->islands.flags&IS_CHALLENGE_MODE)!=0;
    unsigned id=trainer_id(code,challenge);
    if(a->duel.trainer!=trainer_at(id))return pay;
    a->challenger=CH_NONE;
    if(b->result==BATTLE_LOST) {
        if(!challenger_can_lose(code))rewards_whiteout(&a->rewards,&a->party,badges);
    } else if(b->result==BATTLE_WON) {
        if(code<=CH_ORDINARY)*wins|=1u<<(code-1);
        // MikanGym.asm sets all six junior trainer events after Cissy,
        // including the opposing route and any skipped battles.
        if(code==CH_CISSY)*wins|=0x3fu<<(GYM_FIRST-1);
        pay=rewards_win(&a->rewards,b,id);
    }
    return pay;
}
