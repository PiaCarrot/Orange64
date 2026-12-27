#include "adventure.h"
#include "departure.h"
#include "encounter.h"
#include "challengers.h"
#include "battle_ground.h"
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
    // Orange is the lead. Keep the trainer identity for saves and other builds.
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
    wardrobe_init(&a->wardrobe);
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
int adventure_named_gift(Adventure *a,const Game *g,uint16_t id,const char *nickname) {
    // GivePoke result 0 is a party member, 1 a PC delivery, 2 a failure.
    if(party_count(&a->party)>=PARTY_CAPACITY && !boxes_prepare(&a->boxes))return 2;
    PartyMon m;
    if(!generate(a,g,&m,id,5))return 2;
    if(bag_quantity(&a->bag,BAG_SHINY_CHARM)) {
        m.bytes[PM_PERSONALITY]&=~PARTY_SHINY;
        if((roll(a)>>16)<3u*BD_SHINY_NUMERATOR)m.bytes[PM_PERSONALITY]|=PARTY_SHINY;
    }
    party_set_item(&m,BAG_ORAN_BERRY);
    if(nickname && *nickname)party_set_nickname(&m,nickname);
    bool pc=party_count(&a->party)>=PARTY_CAPACITY;
    if(pc?!boxes_store(&a->boxes,&m):!party_add(&a->party,&m))return 2;
    dex_see(&a->book,id,true);
    return pc?1:0;
}
int adventure_gift(Adventure *a,const Game *g,uint16_t id) {
    return adventure_named_gift(a,g,id,NULL);
}
// Field Test and Battle Practice rentals share the same field moves.
// The story and bare adventure_quick fixtures receive no machines here.
void adventure_test_hms(Bag *bag) {
    static const uint16_t hms[]={
        BAG_HM_SURF,BAG_HM_FLY,BAG_HM_DIVE,BAG_HM_ROCK_CLIMB,
        BAG_HM_STRENGTH,BAG_HM_WATERFALL,BAG_HM_CUT,BAG_HM_ROCK_SMASH,BAG_HM_WHIRLPOOL
    };
    for(unsigned i=0;i<sizeof(hms)/sizeof(*hms);i++)bag_add(bag,hms[i],1);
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
    b->caught_species=dex_registered(&a->book,bd_parent_species(
        party_species(side==1?&b->wild:&b->wild_partner)),true);
}
enum { ENCOUNTER_HEADBUTT=1, ENCOUNTER_SMASH, ENCOUNTER_SCENT };
static bool start_encounter(Adventure *a,Game *g,uint16_t rod,uint8_t shadow,int special,
                            const PartyMon *caught) {
    if(!a->party.count || g->hop || g->dialog>=0 || g->clock.editing)return false;
    bool submerged=g->mount.kind==RIDE_DIVE && bd_dive_table(g->mount.place)>=0;
    int area=submerged?g->mount.place:g->area;
    bool sea=g->sailing || rod,scent=special==ENCOUNTER_SCENT;
    // BlockFukuharaEncounterBeforeBloodMoon applies to both walking and
    // Surf tables, including Sweet Scent. Outside the cave the island
    // keeps its ordinary encounters even before the Old Amber is taken.
    if(!caught && (!special || scent) && !rod && !shadow && !submerged &&
       fukuhara_cave(area) && !(a->islands.east&EAST_BLOOD_MOON))
        return false;
    char t=ground_at(g->x,g->z);
    if(!caught && (!special || scent) && !shadow && !sea && tile(g->x,g->z)!='g' && t!='a' &&
       !(scent && cave_area(g->area)))return false;
    if(!recover(a)) {
        a->notice="Free some room in your Bag or PC first.";
        return false;
    }
    int period=island_period(&g->clock);
    PartyMon raw,ally={0};
    unsigned sky=submerged?SKY_AUTO:field_weather(g);
    bool star=false;
    EncounterContext ctx={
        .shooting_stars=sky==SKY_STARFALL,.starfall=&star,
        .sandstorm=sky==SKY_SAND,.thunderstorm=sky==SKY_STORM,
        .party=&a->party,.bag=&a->bag,.area=area,.period=period,
        .submerged=submerged,.water=sea && !submerged,.lure=a->lure!=0,.repel=a->repel!=0,.shadow=shadow,
        .rod=rod,.fishing_chain=a->chain,.partner=a->partner_event?&ally:NULL,
        .swarm_block=g->area==PINKAN?a->islands.pinkan_block:a->islands.cave_block,
        .tree=special==ENCOUNTER_HEADBUTT,
        .rock=special==ENCOUNTER_SMASH,.sweet_scent=scent
    };
    if(caught)raw=*caught;
    else if(!encounter_generate(&raw,&ctx,&a->seed))return false;
    int landmark=submerged?encounter_dive_landmark():encounter_landmark(area);
    bool pair=party_species(&ally)!=0;
    north_observe(a,&raw,false);
    if(pair)north_observe(a,&ally,false);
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
    b->surfing=g->sailing && !submerged;
    if(submerged) {
        b->cave=false;
        b->weather=BW_CLEAR;b->terrain=BT_NONE;
        b->weather_turns=b->terrain_turns=0;
    }
    b->environment=submerged?BENV_UNDERWATER:rod && g->area==MILLSWEET?BENV_POND:
                   !sea && frozen_floor(g)?BENV_SNOW:cave_area(g->area)?BENV_CAVE:t=='h'?BENV_HOT_WATER:t=='p'?BENV_POND:
                   sea?BENV_WATER:shadow && area==ROUTE?BENV_SAND:BENV_TALL_GRASS;
    if(b->environment==BENV_SNOW && ice_cave(area))b->cave=true;
    if(shadow) {
        Duel *d=&a->duel;
        d->ambush=shadow;
        const char *name=bd_species(party_species(&raw))->name;
        snprintf(d->line[0],sizeof(d->line[0]),"%s %s",name,sea?"attacked":"swooped");
        strcpy(d->line[1],sea?"from the depths!":"down from the sky!");
    }
    b->exp_share=a->exp_share && bag_quantity(&a->bag,BAG_EXP_SHARE);
    b->mega_key[0]=bag_quantity(&a->bag,BAG_MEGA_CHARM);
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
static bool encounter(Adventure *a,Game *g,uint16_t rod,uint8_t shadow,int special) {
    return start_encounter(a,g,rod,shadow,special,NULL);
}
bool adventure_crystal(Adventure *a,Game *g) {
    if(g->area!=CRYSTAL_B1F || !(a->islands.east&EAST_BROCK) ||
       (a->islands.east&EAST_ONIX) || a->mode!=PLAY_FIELD || !a->party.count)return false;
    PartyMon onix;
    if(!party_generate(&onix,BD_ONIX_CRYSTAL,20,roll(a)))return false;
    g->dialog=-1;
    return a->crystal_event=start_encounter(a,g,0,SHADOW_NONE,0,&onix);
}
bool adventure_ancient(Adventure *a,Game *g) {
    if(a->mode!=PLAY_FIELD || g->area!=FUKUHARA_2F_PAST ||
       (a->islands.east&EAST_TRAVEL_COMPLETE))return false;
    PartyMon raw;
    if(!party_generate(&raw,BD_URSALUNA_BLOODMOON,70,roll(a)))return false;
    g->dialog=-1;
    if(!start_encounter(a,g,0,SHADOW_NONE,0,&raw))return false;
    a->duel.battle.fixed_trap=true;
    a->ancient_event=true;
    return true;
}
bool adventure_wild(Adventure *a,Game *g) {
    return encounter(a,g,0,SHADOW_NONE,0);
}
bool adventure_ambush(Adventure *a,Game *g,unsigned kind,unsigned bit) {
    if(!g->roaming || a->ambush || !bit || (g->shadows_taken&bit) ||
       kind!=(g->sailing?SHADOW_DEPTHS:SHADOW_SKY))return false;
    if(!recover(a)) {a->notice="Free some room in your Bag or PC first.";return true;}
    g->shadows_taken|=bit;
    g->nearby=-1;g->sfx=SFX_RAZOR_WIND;g->sound=SILENT;
    g->speed=g->stride=g->title_time=0;
    g->spin=(Spin){0};
    a->ambush=kind;
    a->ambush_time=1.10f;
    a->notice=kind==SHADOW_SKY?"Something attacked from the air!":
                              "Something attacked from the depths!";
    return true;
}
bool adventure_rock(Adventure *a,Game *g,bool tree) {
    if(!a->party.count || g->hop || g->dialog>=0 || g->clock.editing)return false;
    if(encounter(a,g,0,SHADOW_NONE,tree?ENCOUNTER_HEADBUTT:ENCOUNTER_SMASH) || a->notice)return true;
    // HeadbuttScript and SmashRockScript try the item table only if the
    // Pokémon roll failed. Repel suppresses battles but allows the find.
    int area=g->mount.kind==RIDE_DIVE?g->mount.place:g->area;
    RewardFind find=rewards_obstacle(&a->bag,&a->party,area,tree,&a->seed);
    if(find.status==REWARD_FOUND) {
        snprintf(a->report,sizeof(a->report),"Found %s!",bag_display_name(find.item));
        a->notice=a->report;
        g->sfx=SFX_ITEM;
    } else if(find.status==REWARD_FULL) {
        a->notice="No room in that pocket.";
        g->sfx=SFX_WRONG;
    } else return false;
    return true;
}

// Settle the actual wallet/coin deposits exactly once, while the
// victory scene can still show them. Losses stay in the blackout path.
static void settle_duel(Adventure *a,Game *g) {
    Duel *d=&a->duel;
    Battle *b=&d->battle;
    if(d->practice || d->demo)return;
    if(b->result==BATTLE_LOST)return;
    if(d->challenger) {
        d->prize=challenger_finish(a,g,d->challenger,&a->islands.wins,island_badges(&a->islands));
        if(b->result==BATTLE_WON)island_defeat_text(a,d->challenger);
    } else {
        unsigned index=0;
        if(b->trainer)while(index<trainer_count() && trainer_at(index)!=d->trainer)index++;
        d->prize=rewards_win(&a->rewards,b,index);
    }
}

static void finish_duel(Adventure *a,Game *g) {
    if(a->practice.active && a->practice.screen==TEST_GAMES) {
        practice_leave_field(a,g);
        return;
    }
    if(a->duel.demo) {story_resume(a,g);return;}
    if(a->duel.practice) {practice_finish(a,g);return;}
    a->mode=PLAY_FIELD;
    a->care.poison=0;
    g->cue=0;
    g->sound=SILENT;
    Battle *b=&a->duel.battle;
    for(int i=0;i<b->overflow_count;i++)a->unclaimed[a->unclaimed_count++]=b->overflow_item[i];
    unsigned badges=island_badges(&a->islands);
    unsigned code=a->duel.challenger;
    bool ancient=a->ancient_event;
    a->ancient_event=false;
    bool crystal=a->crystal_event;
    a->crystal_event=false;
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
    if(b->result==BATTLE_CAUGHT)north_record(a);
    if(ancient)island_ancient_return(a,g);
    if(crystal && (b->result==BATTLE_WON || b->result==BATTLE_CAUGHT))crystal_return(a,g);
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
static void reel_find(Adventure *a,Game *g,uint16_t id) {
    if(!party_count(&a->party)) {a->pack.notice="You need a Pokémon first.";return;}
    a->chain=0;
    RewardFind find=rewards_fish(&a->bag,&a->party,id,&a->seed);
    if(find.status==REWARD_FOUND) {
        snprintf(a->report,sizeof(a->report),"Fished up %s!",bag_display_name(find.item));
        a->pack.notice=a->report;
        g->sfx=SFX_ITEM;
    } else a->pack.notice=find.status==REWARD_FULL?"No room in that pocket.":
                           find.status==REWARD_SNAPPED?"The line snapped!":"Not even a nibble...";
}

#include "angling.inc"
static bool counted_step(Adventure *a,Game *g);
#include "ride.inc"

static void field_command(Adventure *a,Game *g) {
    Pack *p=&a->pack;
    int action=p->field_action;
    bool field=a->mode==PLAY_FIELD,cave=cave_area(g->area);
    if(action==PACK_ASSIST) {
        p->field_action=PACK_NO_FIELD;
        p->notice=story_field_move(a,g,p->mon,p->field_move);
        p->field_move=0;
        if(!p->notice) {
            p->screen=PACK_CLOSED;
            start_close(a,g);
        }
        return;
    }
    if(action>=PACK_SURF) {ride_request(a,g,action,p->mon);return;}
    if(a->partner_event && (action==PACK_DIG || action==PACK_TELEPORT)) {
        p->notice="You can't leave your partner behind.";
    } else if(action!=PACK_SCENT && (!field || (action==PACK_TELEPORT?cave:!cave) ||
              g->area==NAVEL_GYM || g->area==FUKUHARA_PAST)) {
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

static int use_spray(Adventure *a,uint16_t id,bool lure,int row) {
    if(!bag_remove_selected(&a->bag,id,row,1))return 0;
    int steps=(id==BAG_LURE || id==BAG_REPEL)?100:
              (id==BAG_MAX_LURE || id==BAG_MAX_REPEL)?250:200;
    a->lure=lure?steps:0;
    a->repel=lure?0:steps;
    return steps;
}
static void spray_expired(Adventure *a,bool lure) {
    // TryAutoRepel/TryAutoLure choose by duration, independent of bag order.
    static const uint16_t stock[2][3]={
        {BAG_MAX_REPEL,BAG_SUPER_REPEL,BAG_REPEL},
        {BAG_MAX_LURE,BAG_SUPER_LURE,BAG_LURE}
    };
    if(a->menu.auto_repel)
        for(int i=0;i<3;i++)if(use_spray(a,stock[lure][i],lure,-1))return;
    a->notice=lure?"The Lure wore off.":"Repel's effect wore off.";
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
    case BAG_FX_SHELL_BOX: {
        int count=bag_shells(p->bag);
        snprintf(a->report,sizeof(a->report),"You have %d Mysterious Shell%s.",count,count==1?"":"s");
        p->notice=a->report;
        return;
    }
    case BAG_FX_POKE_SCAN:case BAG_FX_BERRY_LOG:
        if(key_views_open(a,g,id))g->sfx=SFX_MENU;
        return;
    case BAG_FX_SKATEBOARD:
        use_skateboard(a,g);
        return;
    case BAG_FX_MEDAL_CASE:
        trials_case(a,trials_medal(a->islands.best));
        a->trials.race.best=a->islands.wave_best;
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
        int steps=use_spray(a,id,lure,p->pocket==it->pocket?p->row[p->pocket]:-1);
        if(!steps)return;
        pack_open(p,NULL,true);
        snprintf(a->report,sizeof(a->report),"Used %s for %d steps.",it->name,steps);
        p->notice=a->report;
        return;
    }
    case BAG_FX_ITEMFINDER:
        if(a->mode==PLAY_FIELD && g->mount.kind!=RIDE_DIVE && facing_water(g)) {reel_find(a,g,id);return;}
        if(itemfinder_ping(a,g)) {
            p->notice="There's a hidden item nearby!";
            g->sfx=SFX_SECOND_PART_OF_ITEMFINDER;
        } else p->notice="No hidden items nearby.";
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
    north_step(a);
    if(a->lure && !--a->lure) {spray_expired(a,true);return false;}
    if(a->repel && !--a->repel) {spray_expired(a,false);return false;}
    CareContext ctx={.name=a->name,.trainer=a->trainer,.female=a->female,
                     .period=island_period(&g->clock),.landmark=encounter_landmark(g->area)};
    CareStep step=care_step(&a->care,&a->party,&ctx);
    if(step.hatched) {north_record(a);progression_eggs(a,g,step.hatched);return false;}
    if(step.poison) {a->poison=.20f;g->sfx=SFX_POISON;}
    if(step.cured) {a->notice="The poison wore off!";return false;}
    return true;
}
#include "starfall.inc"
#include "start_menu.inc"

// Wait for a real inward camera movement. Give L+R time to form before
// making any sound, and latch until R is released (even if L comes up first).
static void zoom_feedback(Adventure *a,Game *g,float dt) {
    if(a->zoom_hold<0)return;
    a->zoom_hold+=dt;
    if(a->zoom_hold<.062f)return;
    a->zoom_hold=-1;
    if(a->menu.quiet_camera || a->zoom_cooldown>0 || g->sfx || g->overlay_sfx ||
       g->sound==OPEN || g->sound==PING || g->sound==GOT)return;
    g->overlay_sfx=SFX_CAMERA_CLOSE;
    a->zoom_cooldown=.36f;
}

static void field_update(Adventure *a,Game *g,Controls c,float dt) {
    if(ice_moving(g))c=(Controls){.orbit=c.orbit,.tilt=c.tilt};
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
    if(g->map && c.action && !a->quick && !field_visited(&g->visited,g->selection)) {
        a->notice="Visit this area first.";
        g->sfx=SFX_WRONG;
        return;
    }
    if(c.action && !g->map && g->dialog<0 && !g->clock.editing && g->nearby>=0 &&
       spots[g->nearby].type==SHELL && !bag_quantity(&a->bag,BAG_SHELL_BOX)) {
        a->notice="Mysterious shell! You need a Shell Box to collect it.";
        return;
    }
    bool walking=!g->map && !g->clock.editing && g->dialog<0 && !g->hop && !riding_circuit(g);
    if(c.shortcut && walking && !c.start && !g->climb && !g->gathering && !g->strength.moving &&
       !g->strength.brace && !g->crossing) {registered_use(a,g);return;}
    if(walking && !c.start && falling_drop(a,g,c.action && g->nearby<0,dt))return;
    if(ride_input(a,g,c))return;
    float x=g->x,z=g->z;
    uint64_t before=g->taken;
    bool riding=g->sailing && g->mount.kind==RIDE_SURF;
    // Match the input to the pose on screen, before advancing the jump.
    bool grab=c.action && !c.start && !g->map && !g->clock.editing &&
              g->dialog<0 && rail_orange_in_reach(g);
    bool opened=c.start && !g->map && g->dialog<0 && !g->clock.editing;
    float previous_distance=g->distance;
    update(g,c,dt);
    // The bamboo path and ice puzzles override the field lens while
    // the underlying distance still eases. Keep those R presses quiet.
    if(c.zoom<0 && (g->grove>0 || g->ice_view>0))a->zoom_hold=-1;
    else if(c.zoom<0 && walking && !opened && g->dialog<0 && !g->climb &&
            !g->crossing && g->distance<previous_distance)zoom_feedback(a,g,dt);
    if(opened && g->map)start_open(a,g);
    if(riding && !g->sailing && walking && !g->crossing && !g->hop &&
       !g->map && g->dialog<0 && g->mount.kind==RIDE_SURF && g->mount.blend>.25f) {
        dock_surf(g);
        return;
    }
    if(!g->map && !g->clock.editing)ride_field(a,g,dt);
    g->mount.skating=g->mount.kind==RIDE_BOARD && !g->map && !g->clock.editing && g->dialog<0;
    if(grab) {
        a->islands.east|=EAST_ORANGE_RAIL;
        g->mount.fruit=sky_oranges(&a->islands);
        g->mount.alert=RAIL_GRAB_SECONDS;
        g->sound=GOT;
    }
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
    if(!walking || g->dialog>=0 || g->map || g->hop || riding_circuit(g))return;
    float dx=g->x-x,dz=g->z-z;
    float distance=sqrtf(dx*dx+dz*dz);
    if(distance>SPAN*2)return;
    RouteShadow object;
    int kind=g->sailing?SHADOW_DEPTHS:SHADOW_SKY;
    if(route_shadow(g,kind,&object)) {
        float sx=g->x-object.x,sz=g->z-object.z;
        if(sx*sx+sz*sz<.87f*.87f && adventure_ambush(a,g,kind,kind))return;
    }
    a->steps+=distance;
    while(a->steps>=SPAN) {
        a->steps-=SPAN;
        if(!counted_step(a,g) || adventure_wild(a,g))return;
    }
}
uint16_t summary_cry(const Pack *p) {
    const PartyMon *m=party_peek(p->party,p->mon);
    return party_is_egg(m)?0:party_species(m);
}

void summary_controls(Pack *p,Game *g,Controls c,MenuInput *input,float dt) {
    if(c.team && !party_is_egg(party_peek(p->party,p->mon))) {
        p->detail=!p->detail;
        p->topic=0;
        g->sfx=SFX_MENU;
    }
    p->yaw+=dt*2.15f*c.orbit;
    if(input->ok) {
        g->cry=summary_cry(p);
        input->ok=false;
    }
}

#include "yambera.inc"

static void adventure_tick(Adventure *a,Game *g,Controls c,float dt) {
    g->replay_music=false;
    g->mount.skating=false;
    a->seconds+=dt;
    a->zoom_cooldown=fmaxf(0,a->zoom_cooldown-dt);
    if(c.shortcut || (c.rise && c.camera_hold))a->zoom_hold=-1;
    else if(c.zoom>=0)a->zoom_hold=0;
    if(a->mode==PLAY_YAMBERA || (a->mode==PLAY_TITLE && c.team)) {
        float previous_distance=a->yambera.distance;
        yam_update(a,g,c,dt);
        if(c.zoom<0 && a->mode==PLAY_YAMBERA && !a->yambera.room &&
           a->yambera.distance<previous_distance)zoom_feedback(a,g,dt);
        return;
    }
    if(a->mode!=PLAY_TITLE && !a->practice.active) {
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
    if(a->mode==PLAY_BOUTIQUE) {
        Boutique *b=&a->boutique;
        g->time+=dt;
        g->sfx=boutique_input(b,&a->wardrobe,&a->rewards.money,input);
        if(b->screen==BOUTIQUE_LEAVE) {
            a->mode=PLAY_FIELD;
            a->input=(MenuRepeat){0};
            g->x=KINNOW_BOUTIQUE_X;
            g->z=KINNOW_BOUTIQUE_Z+.55f;
            g->dir=g->facing=0;
            g->dialog=g->nearby=-1;
            g->speed=g->stride=0;
            return;
        }
        float turn=b->turn*.52359878f;
        b->angle+=remainderf(turn-b->angle,6.28318531f)*fminf(1,dt*15);
        b->angle=remainderf(b->angle,6.28318531f);
        return;
    }
    if(a->views.active) {key_views_update(a,g,c,input,dt);return;}
    if(a->mode==PLAY_FIELD) {
        if(on_excursion(g) && !a->notice) {excursion_update(a,g,c,dt);return;}
        if(g->fishing.rod || a->pond.phase) {
            fishing_step(a,g,c,dt);
            if(a->mode==PLAY_FIELD && !a->pond.phase && a->practice.active &&
               a->practice.screen==TEST_GAMES)practice_leave_field(a,g);
            return;
        }
        if(surf_launch(g,dt))return;
    }
    if(trials_update(a,g,c,input,dt)) {
        if(a->trials.racing && a->trials.race.best)a->islands.wave_best=a->trials.race.best;
        if(a->trials.best>a->islands.best)a->islands.best=a->trials.best;
        if(a->mode==PLAY_PRACTICE && a->practice.screen==TEST_GAMES && !a->trials.active) {
            a->trials=(Trials){0};
            g->sfx=SFX_READ_TEXT_2;
        }
        return;
    }
    if(mart_update(a,g,c,input,dt))return;
    if(a->mode==PLAY_TITLE && c.hour_step) {
        practice_enter(a,g);
        if(c.hour_step<0) {
            a->practice.screen=TEST_GAMES;
            g->cue=MUSIC_MIKAN_ISLAND;
        }
        return;
    }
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
    if(a->mode==PLAY_GROWTH) {progression_update(a,g,c,input,dt);return;}
    if(a->mode==PLAY_BATTLE && !a->duel.demo && !a->duel.practice)capture_flags(a);
    if(a->pack.screen!=PACK_CLOSED) {
        Pack *p=&a->pack;
        bool summary=p->screen==PACK_SUMMARY;
        int last=p->mon,pocket=p->pocket,screen=p->screen;
        if(summary)summary_controls(p,g,c,&input,dt);
        else if(p->screen==PACK_FIELD_MENU)p->yaw+=dt*2.15f*c.orbit;
        if((c.edit_time || c.team) && pack_arrange(p,c.edit_time)) {
            g->sfx=SFX_SWITCH_POCKETS;
            return;
        }
        if(input.ok || input.back || (p->notice && input.start))g->sfx=SFX_READ_TEXT_2;
        if(a->mode==PLAY_BATTLE)duel_update(&a->duel,input,dt);
        else {
            uint16_t registered=p->registered;
            p->level_cap=progression_cap(a);
            pack_update(p,&input);
            if(p->registered!=registered)g->sfx=SFX_CHOOSE_PC_OPTION;
            if(p->field_action) {field_command(a,g);return;}
            if(p->pending) {field_item(a,g,p->pending);return;}
            if(a->unclaimed_count)recover(a);
        }
        if(p->pocket!=pocket)g->sfx=SFX_SWITCH_POCKETS;
        if(screen==PACK_SWAP && input.ok && p->mon!=p->origin)g->sfx=SFX_SWITCH_POKEMON;
        if(screen==PACK_MOVE_ITEM && input.ok && p->screen==PACK_PARTY)g->sfx=SFX_SWITCH_POKEMON;
        if(p->screen==PACK_SUMMARY && (!summary || p->mon!=last))
            g->cry=summary_cry(p);
        if(p->screen==PACK_CLOSED && p->open_map) {
            p->open_map=false;
            if(a->mode==PLAY_ROOM)a->notice="Step outside to unfold the Sea Map.";
            else {g->selection=g->area;g->map=true;a->menu.page=START_MAP;}
        }
        if(input.start && !p->screen)start_close(a,g);
        return;
    }
    if(start_step(a,g,c,input,dt))return;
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

void adventure_update(Adventure *a,Game *g,Controls c,float dt) {
    // Sample the old screen too. A press can dismiss its own text or
    // leave battle before the mixer sees this frame.
    bool battling=a->mode==PLAY_BATTLE;
    bool text=a->menu.quiet_text && dialogue_active(a,g);
    if(battling)a->duel.skip_scene=a->menu.skip_scene && !a->duel.demo && !a->duel.showcase;
    adventure_tick(a,g,c,dt);
    if(a->menu.quiet_battle && (battling || a->mode==PLAY_BATTLE)) {
        g->cry=0;
        g->sound=SILENT;
        g->sfx=g->overlay_sfx=SFX_NONE;
    } else if(a->mode==PLAY_BATTLE && a->menu.low_hp_alert) {
        low_hp_warning(a,g,dt);
    }
    if(text || (a->menu.quiet_text && dialogue_active(a,g))) {
        if(g->sfx==SFX_READ_TEXT_2)g->sfx=SFX_NONE;
        if(g->sound==PING)g->sound=SILENT;
    }
}
#include "key_views.inc"
