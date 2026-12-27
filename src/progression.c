#include "adventure.h"
#include "encounter.h"
#include <string.h>
#include <assert.h>

static void prompt(Progression *p,int screen) {
    p->elapsed=0;
    p->choice=0;
    p->screen=screen;
}
static void begin_sequence(Progression *p,Game *g,int screen) {
    g->cue=MUSIC_EVOLUTION;
    prompt(p,screen);
}
static void setup(Adventure *a,const Game *g) {
    Progression *p=&a->growth;
    *p=(Progression){.back=a->mode,.restore_song=g->cue};
    // CheckEvolutionRain reads the actual map weather, never Rain Dance
    // or a pending clock preview. Buildings and Altering Cave are sheltered.
    unsigned sky=a->mode==PLAY_FIELD && !cave_area(g->area)?field_weather(g):SKY_AUTO;
    p->context=(GrowthContext){.bag=&a->bag,.coins=a->rewards.coins,
        .period=island_period(&g->clock),.landmark=encounter_landmark(g->area),
        .rain=sky==SKY_RAIN || sky==SKY_STORM,.inverse=a->menu.inverse};
}

const PartyMon *progression_member(const Adventure *a) {
    if(a->growth.boxed && a->growth.caught)return &a->duel.battle.wild;
    return party_peek(&a->party,a->growth.slot);
}

static void finish(Adventure *a,Game *g) {
    Progression *p=&a->growth;
    a->mode=p->back;
    g->cue=p->restore_song;
    if(p->victory) {
        care_after_win(&a->party,&a->seed);
        if(a->partner_event)party_heal(&a->party);
    }
    if(p->bag)pack_open(&a->pack,NULL,true);
}
static void offer(Adventure *a,Game *g);
static void advance_member(Adventure *a,Game *g);
static void named(Adventure *a,Game *g);

static void moves(Adventure *a,Game *g,unsigned from) {
    Progression *p=&a->growth;
    unsigned n=growth_moves(progression_member(a),from,p->evolved,p->moves,GROW_MAX_MOVES);
    assert(n<=GROW_MAX_MOVES);
    p->count=n;
    p->next=0;
    offer(a,g);
}

static void learn(Adventure *a,Game *g,int slot) {
    Progression *p=&a->growth;
    PartyMon *m=party_at(&a->party,p->slot);
    BattleMon mon;
    party_read(m,&mon);
    if(bd_hm_move(mon.move[slot]))return;
    uint16_t id=p->moves[p->next];
    mon.move[slot]=id;
    mon.pp[slot]=bd_move(id)->pp;
    party_write(m,&mon);
    party_reconcile(&a->party);
    prompt(p,GROW_LEARNED);
    g->sfx=SFX_ITEM;
}
static void offer(Adventure *a,Game *g) {
    Progression *p=&a->growth;
    if(p->next<p->count) {
        BattleMon m;
        party_read(progression_member(a),&m);
        for(int k=0;k<4;k++)if(!m.move[k]) {learn(a,g,k);return;}
        prompt(p,GROW_OFFER);
        return;
    }
    if(!p->evolved) {
        p->target=growth_evolution(&a->party,p->slot,&p->context);
        if(p->target) {
            p->source=party_species(progression_member(a));
            begin_sequence(p,g,GROW_LOOK);
            g->cry=p->source;
            return;
        }
    } else if(p->context.shedinja_added) {
        growth_sync_shedinja(&a->party,p->slot);
        dex_see(&a->book,BD_SHEDINJA,true);
        p->context.shedinja_added=false;
    }
    advance_member(a,g);
}
static int pop_slot(uint8_t *mask) {
    for(int i=0;i<PARTY_CAPACITY;i++)if(*mask&(1u<<i)) {
        *mask&=~(1u<<i);
        return i;
    }
    return 0;
}

static void advance_member(Adventure *a,Game *g) {
    Progression *p=&a->growth;
    if(p->hatching) {
        p->slot=pop_slot(&p->hatching);
        p->source=party_species(progression_member(a));
        p->target=p->source;
        begin_sequence(p,g,GROW_HATCH);
        return;
    }
    while(p->remaining) {
        p->slot=pop_slot(&p->remaining);
        p->context.critical_hits=a->duel.battle.critical_hits[p->slot];
        p->target=growth_evolution(&a->party,p->slot,&p->context);
        if(!p->target)continue;
        p->evolved=false;
        p->source=party_species(progression_member(a));
        begin_sequence(p,g,GROW_LOOK);
        g->cry=p->source;
        return;
    }
    finish(a,g);
}

uint8_t progression_cap(const Adventure *a) {
    return bag_level_cap(a->menu.level_limits,island_badges(&a->islands));
}
void progression_prepare(Adventure *a) {
    Battle *b=&a->duel.battle;
    b->shift_style=!a->menu.set_style;
    b->inverse=a->menu.inverse;
    b->level_cap=progression_cap(a);
    Progression *p=&a->growth;
    p->old_count=party_count(&a->party);
    for(int i=0;i<p->old_count;i++)p->level[i]=a->party.slot[i].bytes[PM_LEVEL];
}

static void after_registration(Adventure *a,Game *g) {
    if(a->menu.skip_nicknames)named(a,g);
    else prompt(&a->growth,GROW_NAME);
}

void progression_after(Adventure *a,Game *g) {
    Battle *b=&a->duel.battle;
    if((b->result!=BATTLE_WON && b->result!=BATTLE_CAUGHT) || b->tournament)return;
    Progression *p=&a->growth;
    uint8_t mask=0;
    for(int i=0;i<p->old_count;i++) {
        const PartyMon *m=party_peek(&a->party,i);
        if(m && (m->bytes[PM_LEVEL]>p->level[i] ||
            (party_species(m)==BD_FARFETCH_D_GALAR && b->critical_hits[i]>=3)))
            mask|=1u<<i;
    }
    setup(a,g);
    p->remaining=mask;
    p->victory=true;
    a->mode=PLAY_GROWTH;
    if(b->result==BATTLE_CAUGHT) {
        // The pre-reserved PC page is not mutated until the name is
        // chosen. The battle's record stays alive throughout the prompt.
        p->slot=party_count(&a->party)-1;
        p->caught=true;
        p->boxed=b->boxed;
        p->source=party_species(progression_member(a));
        // CheckCaughtMon precedes SetSeenAndCaughtMon. The shared family
        // row may already exist even on the first catch of this exact form.
        bool entry=a->dex && !dex_registered(&a->book,p->source,true);
        p->new_form=entry && dex_known(&a->book,bd_base_species(p->source),true);
        dex_see(&a->book,p->source,true);
        if(entry) {
            prompt(p,GROW_ENTRY);
            g->cry=p->source;
        } else after_registration(a,g);
    } else advance_member(a,g);
}

bool progression_item(Adventure *a,Game *g,uint16_t id) {
    const BagItem *it=bag_item(id);
    const int slot=a->pack.mon;
    PartyMon *m=party_at(&a->party,slot);
    if(!it || !m)return false;
    setup(a,g);
    Progression *p=&a->growth;
    p->slot=slot;
    p->source=party_species(m);
    p->bag=true;
    if(it->effect==BAG_FX_EVO_STONE) {
        p->context.item=id;
        if(a->pack.pocket==it->pocket && pack_item(&a->pack)==id)
            p->context.item_row=a->pack.row[it->pocket]+1;
        p->target=growth_evolution(&a->party,slot,&p->context);
        if(!p->target || !bag_quantity(&a->bag,id))return false;
        begin_sequence(p,g,GROW_LOOK);
        g->cry=p->source;
    } else {
        if(!a->pack.from_level || a->pack.from_level>=m->bytes[PM_LEVEL])return false;
        p->level[slot]=a->pack.from_level;
        care_level_up(m,p->context.landmark);
        prompt(p,GROW_LEVEL);
        g->sfx=SFX_LEVEL_UP;
    }
    a->mode=PLAY_GROWTH;
    a->pack.screen=PACK_CLOSED;
    return true;
}

void progression_eggs(Adventure *a,Game *g,uint8_t hatched) {
    if(!hatched)return;
    setup(a,g);
    a->growth.hatching=hatched;
    a->mode=PLAY_GROWTH;
    advance_member(a,g);
}

static void evolve(Adventure *a,Game *g) {
    Progression *p=&a->growth;
    PartyMon *m=party_at(&a->party,p->slot);
    PartyMon before;
    // Compare in the original character set including ten-letter names.
    party_set_nickname(&before,bd_species(p->source)->name);
    bool species_name=!memcmp(before.nickname,m->nickname,PARTY_NAME_SIZE);
    if(p->source==BD_NIDORAN_F || p->source==BD_NIDORAN_M)
        species_name=!memcmp(before.nickname,m->nickname,7) &&
                     m->nickname[7]==(p->source==BD_NIDORAN_M?0xef:0xf5);
    if(!growth_apply(&a->party,p->slot,p->target,&p->context)) {
        prompt(p,GROW_STOPPED);
        return;
    }
    if(species_name)party_set_nickname(m,bd_species(p->target)->name);
    a->rewards.coins=p->context.coins;
    p->evolved=true;
    dex_see(&a->book,p->target,true);
    prompt(p,GROW_RESULT);
    g->cry=p->target;
}

static void named(Adventure *a,Game *g) {
    Progression *p=&a->growth;
    PartyMon *m=p->caught && p->boxed?&a->duel.battle.wild:party_at(&a->party,p->slot);
    if(p->name[0])party_set_nickname(m,p->name);
    if(p->boxed) {
        // b->allow_box is only set after a successful boxes_prepare.
        if(!boxes_store(&a->boxes,m)) {
            a->notice="No space in the PC.";
            return;
        }
        prompt(p,GROW_BOXED);
        g->sfx=SFX_SWITCH_POKEMON;
    } else advance_member(a,g);
}

static void typing(Adventure *a,Game *g,MenuInput k) {
    Progression *p=&a->growth;
    unsigned n=strlen(p->name);
    int x=(p->choice%STORY_COLUMNS+k.x+STORY_COLUMNS)%STORY_COLUMNS;
    int y=(p->choice/STORY_COLUMNS+k.y+STORY_ROWS)%STORY_ROWS;
    p->choice=x+y*STORY_COLUMNS;
    if(k.back) {
        if(n)p->name[n-1]=0;
        else prompt(p,GROW_NAME);
    } else if(k.start && n) {
        while(n && p->name[n-1]==' ')p->name[--n]=0;
        if(n)named(a,g);
    } else if(k.ok && n<10) {
        char c=story_letter(p->choice);
        if(!n && c==' ')return;
        p->name[n]=c;
        p->name[n+1]=0;
        if(!n && p->choice<26)p->choice+=26;
    }
}

void progression_update(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Progression *p=&a->growth;
    float before=p->elapsed;
    p->elapsed+=dt;
    bool next=k.ok||k.back||k.start;
    bool answer=k.ok&&!p->choice;
    if(p->screen==GROW_NAME || p->screen==GROW_OFFER || p->screen==GROW_SKIP) {
        if(k.x || k.y)p->choice^=1;
        answer=k.ok&&!p->choice;
    }
    if(p->screen==GROW_ENTRY) {
        p->yaw+=dt*c.orbit*2.24f;
        if(next && p->elapsed>=.20f) {
            g->sfx=SFX_READ_TEXT_2;
            after_registration(a,g);
        } else if(k.z) {
            p->imperial=!p->imperial;
            g->sfx=SFX_CHANGE_DEX_MODE;
        } else if(c.team)g->cry=p->source;
        return;
    }
    if(next && p->screen!=GROW_CHANGE && p->screen!=GROW_EMERGE)g->sfx=SFX_READ_TEXT_2;
    switch(p->screen) {
    case GROW_LEVEL:
        if(next)moves(a,g,p->level[p->slot]);
        break;
    case GROW_LOOK:
        if(k.back && !p->context.item)prompt(p,GROW_STOPPED);
        else if(next || p->elapsed>=1.15f) {
            prompt(p,GROW_CHANGE);
            g->sfx=SFX_KINESIS;
        }
        break;
    case GROW_CHANGE:
        if(k.back && !p->context.item && p->elapsed<CHANGE_SECONDS-.36f) {
            prompt(p,GROW_STOPPED);
            g->sfx=SFX_BALL_POOF;
        } else if(p->elapsed>=CHANGE_SECONDS)evolve(a,g);
        else if(before<CHANGE_SECONDS-.53f && p->elapsed>=CHANGE_SECONDS-.53f)g->sfx=SFX_EVOLVED;
        break;
    case GROW_RESULT:
        if(next)moves(a,g,0);
        break;
    case GROW_STOPPED:if(next)advance_member(a,g);break;
    case GROW_OFFER:
        if(next)prompt(p,answer?GROW_FORGET:GROW_SKIP);
        break;
    case GROW_FORGET:
        if(k.y)p->choice=(p->choice+k.y+4)%4;
        if(k.back)prompt(p,GROW_SKIP);
        else if(k.ok)learn(a,g,p->choice);
        break;
    case GROW_SKIP:
        if(next) {
            if(answer) {p->next++;offer(a,g);}
            else prompt(p,GROW_OFFER);
        }
        break;
    case GROW_LEARNED:if(next) {p->next++;offer(a,g);}break;
    case GROW_HATCH:if(next) {prompt(p,GROW_EMERGE);g->sfx=SFX_EGG_CRACK;}break;
    case GROW_EMERGE:
        if(before<.68f && p->elapsed>=.68f)g->sfx=SFX_EGG_CRACK;
        if(before<1.48f && p->elapsed>=1.48f)g->sfx=SFX_EGG_HATCH;
        if(p->elapsed>=HATCH_SECONDS) {
            prompt(p,GROW_HATCHED);
            dex_see(&a->book,p->source,true);
            g->cry=p->source;
        }
        break;
    case GROW_HATCHED:
        if(next) {
            if(a->menu.skip_nicknames)advance_member(a,g);
            else prompt(p,GROW_NAME);
        }
        break;
    case GROW_NAME:
        if(next) {
            p->name[0]=0;
            if(answer)prompt(p,GROW_TYPING);
            else named(a,g);
        }
        break;
    case GROW_TYPING:typing(a,g,k);break;
    case GROW_BOXED:
        if(next) {p->caught=false;advance_member(a,g);}
        break;
    }
}
