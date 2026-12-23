#include "adventure.h"
#include "departure.h"
#include "encounter.h"
#include "challengers.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>

static uint32_t roll(Adventure *a) {
    uint32_t s=a->seed;
    s^=s<<13;
    s^=s>>17;
    s^=s<<5;
    return a->seed=s;
}
void adventure_remember(Adventure *a,uint16_t id) {
    dex_see(&a->book,id,false);
}
void adventure_init(Adventure *a,Game *g,uint32_t seed) {
    memset(a,0,sizeof(*a));
    a->female=true;
    a->seed=seed?seed:0x80ac4u;
    a->mode=PLAY_FIELD;
    g->roaming=false;g->shadows_taken=0;
    a->last_day=(g->clock.weekday+7)%7;
    a->last_area=g->area;
    a->trainer=roll(a);
    strcpy(a->name,"Orange");
    bag_init(&a->bag);
    party_init(&a->party);
    boxes_init(&a->boxes);
    rewards_init(&a->rewards);
    pack_init(&a->pack,&a->party,&a->bag);
    g->cue=0;
}
void adventure_free(Adventure *a) {
    boxes_free(&a->boxes);
}
static bool generate(Adventure *a,const Game *g,PartyMon *raw,uint16_t id,unsigned level) {
    if(!party_generate(raw,id,level,roll(a)))return false;
    party_owner(raw,a->name,a->trainer,a->female,island_period(&g->clock),encounter_landmark(g->area));
    return true;
}
bool adventure_partner(Adventure *a,const Game *g,uint16_t id) {
    PartyMon raw;
    if(a->starter || !generate(a,g,&raw,id,BD_STARTER_LEVEL))return false;
    party_set_item(&raw,BAG_ORAN_BERRY);
    if(!party_add(&a->party,&raw))return false;
    a->starter=id;
    dex_see(&a->book,id,true);
    return true;
}
int adventure_gift(Adventure *a,const Game *g,uint16_t id) {
    // GivePoke result 0 is a party member, 1 a PC delivery, 2 a failure.
    if(party_count(&a->party)>=PARTY_CAPACITY && !boxes_prepare(&a->boxes))return 2;
    PartyMon m;
    if(!generate(a,g,&m,id,5))return 2;
    if(bag_quantity(&a->bag,BAG_SHINY_CHARM)) {
        m.bytes[PM_PERSONALITY]&=~PARTY_SHINY;
        if((roll(a)>>16)<3u*BD_SHINY_NUMERATOR)m.bytes[PM_PERSONALITY]|=PARTY_SHINY;
    }
    party_set_item(&m,BAG_ORAN_BERRY);
    bool pc=party_count(&a->party)>=PARTY_CAPACITY;
    if(pc?!boxes_store(&a->boxes,&m):!party_add(&a->party,&m))return 2;
    dex_see(&a->book,id,true);
    return pc?1:0;
}
void adventure_quick(Adventure *a,Game *g) {
    if(a->quick || a->starter)return;
    a->quick=true;
    a->mode=PLAY_FIELD;
    a->mom=a->dex=a->mission=a->prima=true;
    g->cue=0;
    adventure_partner(a,g,BD_CHARMANDER);
    bag_add(&a->bag,BAG_POKE_BALL,5);
    bag_add(&a->bag,BAG_POTION,3);
    bag_add(&a->bag,BAG_SEA_MAP,1);
    g->title_time=LOCATION_SECONDS;
}
// Item returns first try both the Bag and PC in the battle core. If both
// are full, retain the actual indices until space opens in either inventory.
static bool recover(Adventure *a) {
    int left=0;
    for(int i=0;i<a->unclaimed_count;i++) {
        uint16_t id=a->unclaimed[i];
        if(!bag_add(&a->bag,id,1) && !bag_pc_add(&a->bag,id,1))a->unclaimed[left++]=id;
    }
    a->unclaimed_count=left;
    return !left;
}
static void capture_flags(Adventure *a) {
    Battle *b=&a->duel.battle;
    int side=b->mon[1].hp?1:3;
    // Repeat Ball calls GetBallBaseSpecies exactly once. For regional
    // Megas the immediate form has its own entry in the field Dex.
    b->caught_species=dex_known(&a->book,bd_parent_species(
        party_species(side==1?&b->wild:&b->wild_partner)),true);
}
enum { ENCOUNTER_HEADBUTT=1, ENCOUNTER_SMASH, ENCOUNTER_SCENT };
static bool encounter(Adventure *a,Game *g,uint16_t rod,uint8_t shadow,int special) {
    if(!a->party.count || g->hop || g->dialog>=0 || g->clock.editing)return false;
    bool sea=g->sailing || rod,scent=special==ENCOUNTER_SCENT;
    char t=ground_at(g->x,g->z);
    if((!special || scent) && !shadow && !sea && tile(g->x,g->z)!='g' && t!='a' &&
       !(scent && g->area==ALTERING_CAVE))return false;
    if(!recover(a)) {
        a->notice="Free some room in your Bag or PC first.";
        return false;
    }
    int period=island_period(&g->clock);
    PartyMon raw,ally={0};
    unsigned sky=field_weather(g);
    bool star=false;
    EncounterContext ctx={
        .shooting_stars=sky==SKY_STARFALL,.starfall=&star,
        .sandstorm=sky==SKY_SAND,.thunderstorm=sky==SKY_STORM,
        .party=&a->party,.bag=&a->bag,.area=g->area,.period=period,
        .water=sea,.lure=a->lure!=0,.repel=a->repel!=0,.shadow=shadow,
        .rod=rod,.fishing_chain=a->chain,.partner=a->partner_event?&ally:NULL,
        .swarm_block=a->islands.cave_block,.tree=special==ENCOUNTER_HEADBUTT,
        .rock=special==ENCOUNTER_SMASH,.sweet_scent=scent
    };
    if(!encounter_generate(&raw,&ctx,&a->seed))return false;
    int landmark=encounter_landmark(g->area);
    bool pair=party_species(&ally)!=0;
    party_owner(&raw,a->name,a->trainer,a->female,period,landmark);
    if(pair)party_owner(&ally,a->name,a->trainer,a->female,period,landmark);
    if(!duel_wild_pair(&a->duel,&a->pack,g,a->name,&raw,pair?&ally:NULL,roll(a)))return false;
    // The song carries straight through only for a replacement from
    // the starfall table. Ordinary wild rolls keep their own themes.
    if(star)a->duel.song=MUSIC_FALLING_STARS;
    progression_prepare(a);
    Battle *b=&a->duel.battle;
    b->location=landmark;
    b->trainer_id=a->trainer;
    b->trainer_id_known=true;
    b->fishing=rod!=0;
    b->surfing=g->sailing;
    b->environment=g->area==ALTERING_CAVE?BENV_CAVE:t=='h'?BENV_HOT_WATER:t=='p'?BENV_POND:
                   sea?BENV_WATER:shadow?BENV_SAND:BENV_TALL_GRASS;
    if(shadow) {
        Duel *d=&a->duel;
        d->ambush=shadow;
        const char *name=bd_species(party_species(&raw))->name;
        snprintf(d->line[0],sizeof(d->line[0]),"%s %s",name,sea?"attacked":"swooped");
        strcpy(d->line[1],sea?"from the depths!":"down from the sky!");
    }
    b->exp_share=a->exp_share && bag_quantity(&a->bag,BAG_EXP_SHARE);
    b->mega_key[0]=a->mega && bag_quantity(&a->bag,BAG_MEGA_CHARM);
    b->caught_count=dex_capture_count(&a->book);
    b->allow_box=a->party.count==PARTY_CAPACITY && boxes_prepare(&a->boxes);
    capture_flags(a);
    if(rod)a->chain=party_shiny(&raw)?0:a->chain+1;
    adventure_remember(a,party_species(&raw));
    if(pair)adventure_remember(a,party_species(&ally));
    a->mode=PLAY_BATTLE;
    a->pack.screen=PACK_CLOSED;
    g->map=false;
    g->cue=a->duel.song;
    a->scatter=b->mon[1].level>b->mon[0].level+3;
    a->transition=duel_field_seconds(a->scatter);
    g->speed=g->stride=g->title_time=g->long_idle_mix=g->still_time=0;
    g->sound=SILENT;
    g->sfx=0;
    g->spin=(Spin){0};
    a->steps=0;
    return true;
}
bool adventure_wild(Adventure *a,Game *g) {
    return encounter(a,g,0,SHADOW_NONE,0);
}
bool adventure_rock(Adventure *a,Game *g,bool tree) {
    return encounter(a,g,0,SHADOW_NONE,tree?ENCOUNTER_HEADBUTT:ENCOUNTER_SMASH);
}

// Settle the actual wallet/coin deposits exactly once, while the
// victory scene can still show them. Losses stay in the blackout path.
static void settle_duel(Adventure *a,Game *g) {
    Duel *d=&a->duel;
    Battle *b=&d->battle;
    if(d->practice || d->demo)return;
    if(b->result==BATTLE_LOST)return;
    if(d->challenger) {
        d->prize=challenger_finish(a,g,d->challenger,&a->islands.wins,!!(a->islands.flags&IS_CISSY));
        if(b->result==BATTLE_WON)island_defeat_text(a,d->challenger);
    } else {
        unsigned index=0;
        if(b->trainer)while(index<trainer_count() && trainer_at(index)!=d->trainer)index++;
        d->prize=rewards_win(&a->rewards,b,index);
    }
}

static void finish_duel(Adventure *a,Game *g) {
    if(a->duel.demo) {story_resume(a,g);return;}
    if(a->duel.practice) {practice_finish(a,g);return;}
    a->mode=PLAY_FIELD;
    a->care.poison=0;
    g->cue=0;
    g->sound=SILENT;
    Battle *b=&a->duel.battle;
    for(int i=0;i<b->overflow_count;i++)a->unclaimed[a->unclaimed_count++]=b->overflow_item[i];
    unsigned badges=!!(a->islands.flags&IS_CISSY);
    unsigned code=a->duel.challenger;
    if(code) {
        if(b->result==BATTLE_LOST) {
            unsigned money=a->rewards.money;
            challenger_finish(a,g,code,&a->islands.wins,badges);
            if(!challenger_can_lose(code)) {
                island_blackout(a,g,money-a->rewards.money);
                return;
            }
        }
        island_after_duel(a,g,code);
    } else if(b->result==BATTLE_LOST) {
        island_blackout(a,g,rewards_whiteout(&a->rewards,&a->party,badges));
        return;
    }
    if(a->partner_event && b->result!=BATTLE_WON && b->result!=BATTLE_CAUGHT)party_heal(&a->party);
    if(a->unclaimed_count)a->notice="Your returned items are waiting for space.";
    progression_after(a,g);
}

static bool facing_water(const Game *g) {
    float dx=sinf(g->facing),dz=cosf(g->facing);
    for(float t=.75f;t<=2.75f;t+=.5f) {
        int x=g->x+t*dx,z=g->z+t*dz;
        char c=tile(x,z);
        if(c=='~')return !crosses_bluff(g->x,g->z,x,z);
        if(c!='.' && c!=',' && c!=':' && c!='g' && c!='-' && c!=' ')return false;
    }
    return false;
}
static void cast(Adventure *a,Game *g,uint16_t id) {
    if(!party_count(&a->party)) {a->pack.notice="You need a Pokémon first.";return;}
    if(id!=BAG_ITEMFINDER && encounter(a,g,id,SHADOW_NONE,0))return;
    a->chain=0;
    RewardFind find=rewards_fish(&a->bag,&a->party,id,&a->seed);
    if(find.status==REWARD_FOUND) {
        snprintf(a->report,sizeof(a->report),"Fished up %s!",bag_display_name(find.item));
        a->pack.notice=a->report;
        g->sfx=SFX_ITEM;
    } else a->pack.notice=find.status==REWARD_FULL?"No room in that pocket.":
                           find.status==REWARD_SNAPPED?"The line snapped!":"Not even a nibble...";
}

#include "ride.inc"

static void field_command(Adventure *a,Game *g) {
    Pack *p=&a->pack;
    int action=p->field_action;
    bool field=a->mode==PLAY_FIELD,cave=g->area==ALTERING_CAVE;
    if(action>=PACK_SURF) {ride_request(a,g,action,p->mon);return;}
    if(a->partner_event && (action==PACK_DIG || action==PACK_TELEPORT)) {
        p->notice="You can't leave your partner behind.";
    } else if(action!=PACK_SCENT && (!field || (action==PACK_TELEPORT?cave:!cave))) {
        p->notice="Can't use that here.";
    } else if(action==PACK_ROPE && !bag_remove_stack(&a->bag,p->pocket,p->row[p->pocket],1)) {
        p->notice="You don't have an Escape Rope.";
    } else {
        p->screen=PACK_CLOSED;
        g->map=false;
        if(field)g->nearby=-1;
        if(action==PACK_TELEPORT) {
            a->notice=a->islands.center?"Return to the last Pokémon Center.":"Return home.";
            a->story.wait=1; // pause 60 in TeleportScript
            return;
        }
        if(action==PACK_ROPE)
            snprintf(a->report,sizeof(a->report),"%s used an Escape Rope.",a->name);
        else {
            char name[PARTY_NAME_SIZE];
            party_name(party_peek(p->party,p->mon),name);
            snprintf(a->report,sizeof(a->report),"%s used %s!",name,action==PACK_DIG?"Dig":"Sweet Scent");
        }
        a->notice=a->report;
        return;
    }
    p->field_action=PACK_NO_FIELD;
}

// Pause movement until the text and the departure shutter have finished.
// Restarting a script or opening a second menu must never repeat the action.
static void field_resume(Adventure *a,Game *g,MenuInput input,float dt) {
    int action=a->pack.field_action;
    Story *s=&a->story;
    if(a->notice) {
        if(action==PACK_TELEPORT)s->wait=fmaxf(0,s->wait-dt);
        if(!(input.ok || input.back || input.start || (action==PACK_TELEPORT && !s->wait)))return;
        a->notice=NULL;
        if(action>=PACK_SURF) {launch_command(a,g,action);return;}
        if(action==PACK_SCENT) {
            a->pack.field_action=PACK_NO_FIELD;
            if(a->mode!=PLAY_FIELD || !encounter(a,g,0,SHADOW_NONE,ENCOUNTER_SCENT)) {
                if(!a->notice)a->notice="Looks like there's nothing here...";
                g->sfx=SFX_READ_TEXT_2;
            }
            return;
        }
        s->wait=.35f;
        g->sfx=SFX_WARP_TO;
        return;
    }
    s->wait=fmaxf(0,s->wait-dt);
    s->fade=.35f-s->wait;
    if(s->wait)return;
    a->pack.field_action=PACK_NO_FIELD;
    island_return(a,g,action==PACK_TELEPORT);
}

static void field_item(Adventure *a,Game *g,uint16_t id) {
    Pack *p=&a->pack;
    p->pending=0;
    const BagItem *it=bag_item(id);
    if(!it)return;
    switch(it->effect) {
    case BAG_FX_RARE_CANDY:case BAG_FX_EXP_CANDY:case BAG_FX_EVO_STONE:
        if(!progression_item(a,g,id))p->notice="It won't have any effect.";
        p->from_level=0;
        return;
    case BAG_FX_SKATEBOARD:
        use_skateboard(a,g);
        return;
    case BAG_FX_MEDAL_CASE:
        trials_case(a,trials_medal(a->islands.best));
        return;
    case BAG_FX_EXP_SHARE:
        a->exp_share=!a->exp_share;
        p->notice=a->exp_share?"Exp. Share is on.":"Exp. Share is off.";
        return;
    case BAG_FX_LURE:case BAG_FX_SUPER_LURE:case BAG_FX_MAX_LURE:
    case BAG_FX_REPEL:case BAG_FX_SUPER_REPEL:case BAG_FX_MAX_REPEL: {
        bool lure=id==BAG_LURE || id==BAG_SUPER_LURE || id==BAG_MAX_LURE;
        if(lure?a->lure:a->repel) {
            p->notice=lure?"The Lure is still in effect.":"The Repel is still in effect.";
            return;
        }
        if(!bag_remove(&a->bag,id,1))return;
        int steps=(id==BAG_LURE || id==BAG_REPEL)?100:
                  (id==BAG_MAX_LURE || id==BAG_MAX_REPEL)?250:200;
        a->lure=lure?steps:0;
        a->repel=lure?0:steps;
        pack_open(p,NULL,true);
        snprintf(a->report,sizeof(a->report),"Used %s for %d steps.",it->name,steps);
        p->notice=a->report;
        return;
    }
    case BAG_FX_ITEMFINDER:
        if(a->mode!=PLAY_FIELD)break;
        if(facing_water(g)) {cast(a,g,id);return;}
        for(int i=0;i<spot_count;i++)if((spots[i].type==DIG || dig_required(g,i)) && !collected(g,i)) {
            float x=spot_x(spots+i)-g->x,z=spot_z(spots+i)-g->z;
            if(fabsf(x)<10 && fabsf(z)<8) {
                p->notice="There's a hidden item nearby!";
                g->sfx=SFX_SECOND_PART_OF_ITEMFINDER;
                return;
            }
        }
        p->notice="No hidden items nearby.";
        return;
    case BAG_FX_BAMBOO_ROD:case BAG_FX_GOOD_ROD:case BAG_FX_SUPER_ROD:
        if(a->mode==PLAY_FIELD && !g->sailing && facing_water(g)) {cast(a,g,id);return;}
        p->notice=g->sailing?"Cast your line from shore.":"Face the water to cast your line.";
        return;
    default:break;
    }
    p->notice="You can't use that here.";
}

static bool collect(Adventure *a,int i) {
    if(shore_events && spots[i].type!=SHELL)return bag_add(&a->bag,shore_events[i].value,1);
    if(spots[i].type!=BERRY)return bag_collect(&a->bag,spots[i].label);
    unsigned tree=REWARD_ROUTE_49_1;
    for(int j=0;j<i;j++)tree+=spots[j].type==BERRY;
    return rewards_fruit(&a->rewards,&a->bag,tree).status==REWARD_FOUND;
}

void adventure_days(Adventure *a,Game *g,unsigned days) {
    if(!days)return;
    care_days(&a->party,days);
    rewards_day(&a->rewards);
    shore_day(g);
}

static void calendar(Adventure *a,Game *g) {
    int day=(g->clock.weekday+7)%7;
    if(day!=a->last_day) {
        if(a->mode!=PLAY_TITLE && a->mode!=PLAY_CLOCK && a->mode!=PLAY_LECTURE && (!a->practice.active || a->practice.field_test)) {
            adventure_days(a,g,(day-a->last_day+7)%7);
        }
        a->last_day=day;
    }
    if(g->area!=a->last_area) {a->last_area=g->area;a->chain=0;g->shadows_taken=0;}
}

static bool counted_step(Adventure *a,Game *g) {
    if(a->repel && !--a->repel) {a->notice="Repel's effect wore off.";return false;}
    if(a->lure && !--a->lure) {a->notice="The Lure wore off.";return false;}
    CareContext ctx={.name=a->name,.trainer=a->trainer,.female=a->female,
                     .period=island_period(&g->clock),.landmark=encounter_landmark(g->area)};
    CareStep step=care_step(&a->care,&a->party,&ctx);
    if(step.hatched) {progression_eggs(a,g,step.hatched);return false;}
    if(step.poison) {a->poison=.20f;g->sfx=SFX_POISON;}
    if(step.cured) {a->notice="The poison wore off!";return false;}
    return true;
}
#include "starfall.inc"

static void field_update(Adventure *a,Game *g,Controls c,float dt) {
    if(g->map && c.reset) {records_open(a,g);return;}
    if(g->map && (c.team || c.bag)) {
        pack_open(&a->pack,NULL,c.bag);
        g->sound=OPEN;
        return;
    }
    if(g->map && c.action && !a->party.count && g->selection!=VALENCIA) {
        a->notice="Meet Professor Ivy before leaving Valencia.";
        return;
    }
    if(c.action && !g->map && g->dialog<0 && !g->clock.editing && g->nearby>=0 &&
       spots[g->nearby].type==SHELL && !bag_quantity(&a->bag,BAG_SHELL_BOX)) {
        a->notice="Mysterious shell! You need a Shell Box to collect it.";
        return;
    }
    bool walking=!g->map && !g->clock.editing && g->dialog<0 && !g->hop;
    if(walking && !c.start && falling_drop(a,g,c.action && g->nearby<0,dt))return;
    if(ride_input(a,g,c))return;
    float x=g->x,z=g->z;
    uint64_t before=g->taken;
    bool riding=g->sailing && g->mount.kind==RIDE_SURF;
    update(g,c,dt);
    if(riding && !g->sailing && walking && !g->crossing && !g->hop &&
       !g->map && g->dialog<0 && g->mount.kind==RIDE_SURF && g->mount.blend>.25f) {
        dock_surf(g);
        return;
    }
    if(!g->map && !g->clock.editing)ride_field(a,g,dt);
    if(g->crossing) {island_flags(a,g);return;}
    if(g->taken!=before) {
        int i=g->dialog;
        if(i>=0 && spots[i].type>=SHELL && spots[i].type<=DIG && !collect(a,i)) {
            g->taken=before;
            g->found--;
            g->gathering=false;
            g->effect=g->dialog=-1;
            a->notice=spots[i].type==SHELL?"Your Shell Box is full!":"No room in that pocket.";
            g->sound=SILENT;
        } else if(i>=0 && spots[i].type==BERRY) {
            // FruitTreeScript calls berrysound only after giveitem succeeds.
            g->sound=SILENT;
            g->sfx=SFX_BERRY_FANFARE;
        }
    }
    if(story_crossing(a,g,x,z))return;
    if(!walking || g->dialog>=0 || g->map || g->hop)return;
    float dx=g->x-x,dz=g->z-z;
    float distance=sqrtf(dx*dx+dz*dz);
    if(distance>SPAN*2)return;
    RouteShadow object;
    int kind=g->sailing?SHADOW_DEPTHS:SHADOW_SKY;
    if(route_shadow(g,kind,&object)) {
        float sx=g->x-object.x,sz=g->z-object.z;
        if(sx*sx+sz*sz<.87f*.87f) {
            if(!recover(a)) {a->notice="Free some room in your Bag or PC first.";return;}
            g->shadows_taken|=kind;
            g->sfx=SFX_RAZOR_WIND;
            g->sound=SILENT;
            g->speed=g->stride=g->title_time=0;
            g->spin=(Spin){0};
            a->ambush=kind;
            a->ambush_time=1.10f;
            a->notice=kind==SHADOW_SKY?"Something attacked from the air!":
                                      "Something attacked from the depths!";
            return;
        }
    }
    a->steps+=distance;
    while(a->steps>=SPAN) {
        a->steps-=SPAN;
        if(!counted_step(a,g) || adventure_wild(a,g))return;
    }
}
static uint16_t summary_cry(const Pack *p) {
    const PartyMon *m=party_peek(p->party,p->mon);
    return party_is_egg(m)?0:party_species(m);
}

void adventure_update(Adventure *a,Game *g,Controls c,float dt) {
    g->replay_music=false;
    a->seconds+=dt;
    if(a->mode!=PLAY_TITLE && a->mode!=PLAY_TIMELINE && !a->practice.active) {
        a->play_fraction+=dt;
        if(a->play_fraction>=1) {
            unsigned n=(unsigned)a->play_fraction;
            a->play_fraction-=n;
            if(a->played<=UINT32_MAX-n)a->played+=n;
        }
    }
    calendar(a,g);
    g->roaming=a->mode==PLAY_FIELD && a->party.count && !a->partner_event;
    g->shore_lock=!a->quick;
    a->poison=fmaxf(0,a->poison-dt);
    a->story.fade=fmaxf(0,a->story.fade-dt);
    g->cry=0;
    g->sfx=g->overlay_sfx=SFX_NONE;
    g->sound=SILENT;
    bool controls=a->mode==PLAY_BATTLE && a->pack.screen==PACK_CLOSED &&
                  a->duel.battle.phase==BATTLE_CHOICE;
    MenuInput input=menu_keys(&a->input,c.right,c.up,controls?0:c.hour_step,c.action,c.cancel,c.start,c.reset,dt);
    input.more=c.toggle_music;
    if(a->mode==PLAY_FIELD) {
        if(on_excursion(g)) {excursion_update(a,g,c,dt);return;}
        if(surf_launch(g,dt))return;
    }
    if(trials_update(a,g,c,input,dt)) {
        if(a->trials.best>a->islands.best)a->islands.best=a->trials.best;
        return;
    }
    if(mart_update(a,g,c,input,dt))return;
    if(a->mode==PLAY_TITLE && c.hour_step>0) {practice_enter(a,g);return;}
    if(g->flight.active && !g->flight.landing) {departure_update(g,dt);return;}
    if(a->transition>0) {
        a->transition=fmaxf(0,a->transition-dt);
        if(!a->transition && a->challenger) {
            // The field is fully covered now, so release the dialogue shot.
            g->dialog=-1;
            a->story.focus=0;
        }
        return;
    }
    if(a->ambush) {
        a->ambush_time-=dt;
        if(a->ambush_time<=0 || (a->ambush_time<.75f && (input.ok || input.back))) {
            unsigned shadow=a->ambush;
            a->ambush=0;a->notice=NULL;
            encounter(a,g,0,shadow,0);
        }
        return;
    }
    if(a->pack.field_action) {field_resume(a,g,input,dt);return;}
    if(a->notice) {
        if(input.ok || input.back || input.start) {a->notice=NULL;g->sfx=SFX_READ_TEXT_2;}
        return;
    }
    if(a->mode==PLAY_PRACTICE) {practice_update(a,g,c,input,dt);return;}
    if(a->mode==PLAY_RECORDS) {records_update(a,g,c,input,dt);return;}
    if(a->mode==PLAY_GROWTH) {progression_update(a,g,input,dt);return;}
    if(a->mode==PLAY_BATTLE && !a->duel.demo && !a->duel.practice)capture_flags(a);
    if(a->pack.screen!=PACK_CLOSED) {
        Pack *p=&a->pack;
        bool summary=p->screen==PACK_SUMMARY;
        int last=p->mon,pocket=p->pocket,screen=p->screen;
        if(summary) {
            if(c.team && !party_is_egg(party_peek(p->party,p->mon))) {
                p->detail=!p->detail;
                p->topic=0;
                g->sfx=SFX_MENU;
            }
            p->yaw+=dt*2.15f*c.orbit;
            if(input.ok) {
                g->cry=summary_cry(p);
                input.ok=false;
            }
        }
        if(input.ok || input.back || (p->notice && input.start))g->sfx=SFX_READ_TEXT_2;
        if(a->mode==PLAY_BATTLE)duel_update(&a->duel,input,dt);
        else {
            pack_update(p,input);
            if(p->field_action) {field_command(a,g);return;}
            if(p->pending) {field_item(a,g,p->pending);return;}
            if(a->unclaimed_count)recover(a);
        }
        if(p->pocket!=pocket)g->sfx=SFX_SWITCH_POCKETS;
        if(screen==PACK_SWAP && input.ok && p->mon!=p->origin)g->sfx=SFX_SWITCH_POKEMON;
        if(p->screen==PACK_SUMMARY && (!summary || p->mon!=last))
            g->cry=summary_cry(p);
        if(p->screen==PACK_CLOSED && p->open_map) {
            p->open_map=false;
            if(a->mode==PLAY_ROOM)a->notice="Step outside to unfold the Sea Map.";
            else {g->selection=g->area;g->map=true;}
        }
        if(input.start && !p->screen)g->map=false;
        return;
    }
    if(a->mode==PLAY_BATTLE) {
        g->time+=dt;
        Duel *d=&a->duel;
        bool viewing=duel_frame_input(d,c,&input,dt);
        bool details=!viewing && c.team && !d->battle.safari.active && d->battle.phase==BATTLE_CHOICE && !d->aiming && !d->forfeit;
        if(details)d->details=!d->details;
        duel_update(d,input,dt);
        if(d->finished && !d->ending)settle_duel(a,g);
        bool leave=d->finished && (d->demo || duel_close(d,input,dt));
        if(details)d->sfx=SFX_MENU;
        if(!d->demo)g->cue=d->song;
        g->cry=a->duel.cry;
        g->sfx=a->duel.sfx;
        g->overlay_sfx=d->overlay_sfx;
        if(!a->duel.demo && !a->duel.practice)
            for(int i=0;i<4;i++)if(a->duel.visible[i])adventure_remember(a,duel_species(&a->duel,i));
        if(leave)finish_duel(a,g);
    } else if(a->mode!=PLAY_FIELD)story_update(a,g,c,input,dt);
    else if(!story_field(a,g,c,input,dt)) {
        if(g->map && !c.prev && !c.next && !c.phase_step) {
            if(input.x)c.phase_step=input.x;
            else if(input.y>0)c.next=true;
            else if(input.y<0)c.prev=true;
        }
        field_update(a,g,c,dt);
    }
}
