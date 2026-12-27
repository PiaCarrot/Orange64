// The coast and the gym use the same trainer bit and post-battle path,
// whether Orange spoke to the trainer or stepped into their line of sight.
static void island_challenge(Adventure *a,Game *g,int code) {
    Story *s=&a->story;
    int area=challenger_area(code),obj=challenger_object(code);
    int room=area==ENCOUNTER_MIKAN_GYM?ROOM_MIKAN_GYM:ROOM_OUTSIDE;
    bool won=challenger_defeated(&a->islands,code);
    s->offer=code;
    g->speed=g->stride=0;
    // Both SeenByTrainerScript and TalkToTrainerScript play encountermusic
    // before the challenge. A rematch greeting keeps the area music.
    if(!won && code<=CH_ORDINARY)g->cue=MUSIC_ORANGE_ENCOUNTER;
    tell(a,island_trainer(area,room,obj,won?ISLE_AFTER:ISLE_SEEN),won?END_ISLE:START_DUEL);
}

static bool island_plot(Adventure *a,Game *g,int area,int room,int obj,bool bg) {
    Story *s=&a->story;
    unsigned f=a->islands.flags;
    if(room==ROOM_MIKAN_GYM && bg) {
        tell(a,f&IS_CISSY?ISLE_CissyBeatenSignText:ISLE_CissyUnbeatenSignText,END_ISLE);
        return true;
    }
    if(bg)return false;
    if(room==ROOM_MIKAN_GYM || room==ROOM_OUTSIDE) {
        int code=challenger_id(room==ROOM_MIKAN_GYM?ENCOUNTER_MIKAN_GYM:area,obj);
        if(code && code<=CH_ORDINARY) {
            island_challenge(a,g,code);
            return true;
        }
    }
    if(room==ROOM_OUTSIDE && area==TANGELO) {
        if(obj>=1 && obj<=2 && !(f&IS_ROCKETS)) {
            s->offer=obj;
            g->cry=BD_MARILL;
            tell(a,ISLE_TangeloMarillScriptText,MARILL_LEAD);
        } else if(obj>=3 && obj<=8 && !(f&IS_ROCKETS)) {
            g->cue=MUSIC_ROCKET_OVERTURE;
            s->offer=CH_GRUNT;
            tell(a,ISLE_TangeloRocketText1,ROCKET_GRUNT);
        } else if(obj==9 && (f&IS_TRACEY_CENTER) && !(f&IS_TRACEY_BATTLE)) {
            s->offer=CH_TRACEY;
            tell(a,ISLE_TraceyTangeloText1,TRACEY_FIGHT);
        } else if(obj==10 && (f&IS_TRACEY_CENTER) && !(f&IS_LAPRAS)) {
            s->offer=3;
            g->cry=BD_LAPRAS_PARTNER;
            ask(a,ISLE_LaprasText,GIVE_MON);
        } else return false;
        return true;
    }
    if(room==ROOM_TANGELO_CENTER && obj==5 && (f&IS_ROCKETS) && !(f&IS_TRACEY_CENTER)) {
        resident_actor(s,s->focus)->dir=UP;
        g->wave_time=0;
        tell(a,ISLE_TraceyTangeloCenterText1,TRACEY_INSIDE);
        return true;
    }
    if(room==ROOM_OUTSIDE && area==JUNGLE && obj>=6 && obj<=9 && !(f&IS_CROSS)) {
        g->cry=BD_ROCKRUFF;
        s->offer=CH_CROSS;
        island_motion(s,g,CUT_RIVAL,BUG_CRY,.64f);
        return true;
    }
    if(room==ROOM_MIKAN_GYM) {
        switch(obj) {
        case 1:tell(a,f&IS_CISSY?ISLE_MikanGymGuideWinText:ISLE_MikanGymGuideText,END_ISLE);break;
        case 2:tell(a,ISLE_MikanGymMaleGuardText,END_ISLE);break;
        case 3:tell(a,ISLE_MikanGymFemaleGuardText,END_ISLE);break;
        case 4: {
            // MikanGymCissyScript uses VAR_DEXCAUGHT. Only the Pikachu
            // and Eevee starter paths get the lower Oak Challenge target.
            bool partner=a->starter==BD_PIKACHU_PARTNER || a->starter==BD_EEVEE_PARTNER;
            if(f&IS_CISSY) {
                if(!(f&IS_TM_SCALD))tell(a,ISLE_CissyExplainTMText,TM_SCALD);
                else ask(a,ISLE_WaveRaceInvite_Invite,WAVE_RULES);
            } else if(a->menu.oak && dex_capture_count(&a->book)<(partner?107u:109u)) {
                tell(a,partner?ISLE_CissyOakChallengePikaOrEeveeText:ISLE_CissyOakChallengeText,END_ISLE);
            } else {
                s->offer=CH_CISSY;
                tell(a,ISLE_CissyBeforeBattleText,START_DUEL);
            }
            break;
        }
        case 15:
            if(f&IS_CISSY)tell(a,ISLE_MikanGymSentaText2,SENTA_LEAVE);
            else tell(a,ISLE_MikanGymSentaText1,END_ISLE);
            break;
        default:return false;
        }
        return true;
    }
    if(room==ROOM_CISSYS_HOUSE && obj==1) {
        static const IslandLine rank[]={ISLE_NONE,ISLE_SentaPracticeScript_BronzeText,
            ISLE_SentaPracticeScript_SilverText,ISLE_SentaPracticeScript_GoldText,
            ISLE_SentaPracticeScript_PerfectText};
        int medal=trials_medal(a->islands.best);
        if(!(f&IS_PRACTICE))tell(a,ISLE_SentaPostCissyText,SENTA_GAME);
        else if(medal)tell(a,rank[medal],SENTA_GAME);
        else ask(a,ISLE_SentaPracticeScript_InviteText,SENTA_RULES);
        return true;
    }
    return false;
}

static FieldPartner field_partner(const PartyMon *p) {
    return (FieldPartner){party_species(p),p->bytes[PM_FORM],party_shiny(p)};
}

// Delay collision changes until the partner's strike. Use the ordinary
// script timer so holding A cannot skip the hit or retrigger the prompt.
static void field_strike(Story *s,Game *g,const PartyMon *p,int i,int kind) {
    g->assist=(FieldAssist){.user=field_partner(p),.kind=kind,.area=g->area,
        .object=i,.start=g->time,.contact=g->time+ASSIST_STRIKE,.yaw=g->yaw,
        .bearing=atan2f(spot_x(spots+i)-g->x,spot_z(spots+i)-g->z)};
    island_motion(s,g,CUT_FREE,kind==ASSIST_CUT?TREE_HIT:SMASH_HIT,ASSIST_STRIKE);
}
#include "rock_climb.inc"
#include "cascades.inc"
#include "dig_spots.inc"

// Even the rental team can demonstrate Cut. Retain the existing quick
// exploration interaction only if that team cannot use the move.
static bool tree_prompt(Adventure *a,Game *g) {
    int i=g->nearby;
    if(i<0 || i>=spot_count || spots[i].type!=TREE || collected(g,i))return false;
    int user=bag_field_user(&a->bag,&a->party,BD_CUT);
    if(a->quick && user<0)return false;
    const Spot *p=&spots[i];
    g->speed=g->stride=g->title_time=0;
    g->spin=(Spin){0};
    g->dir=g->facing=atan2f(spot_x(p)-g->x,spot_z(p)-g->z);
    g->dialog=i;g->sfx=SFX_READ_TEXT_2;
    a->story.offer=i;
    if(user<0)
        tell(a,ISLE_CanCutText,END_ISLE);
    else ask(a,ISLE_AskCutText,TREE_ASK);
    return true;
}
static void island_plot_answer(Adventure *a,Game *g,int action,bool yes) {
    Story *s=&a->story;
    Islands *m=&a->islands;
    switch(action) {
    case USE_DIG:case DIG_IN:case DIG_REVEAL:dig_answer(a,g,action,yes);break;
    case FALL_ASK:case FALL_START:waterfall_answer(a,g,action,yes);break;
    case CLIMB_ASK:case CLIMB_START:climb_answer(a,g,action,yes);break;
    case MARILL_LEAD:
        if(s->offer!=m->marill+1 || m->marill>=2)break;
        island_motion(s,g,CUT_MARILL_RUN,MARILL_ARRIVES,m->marill?1.58f:.98f);
        g->sfx=SFX_JUMP_OVER_LEDGE;
        break;
    case MARILL_ARRIVES:
        if(s->offer==m->marill+1 && m->marill<2)m->marill++;
        island_flags(a,g);
        break;
    case ROCKET_GRUNT:
        island_motion(s,g,CUT_SHOVE,ROCKET_MEET,.83f);
        g->sfx=SFX_TACKLE;
        break;
    case ROCKET_MEET:
        g->dialog=shore_find(TANGELO,LOCAL,5);
        tell(a,ISLE_TangeloRocketText2,START_DUEL);
        break;
    case START_DUEL:
        if(!challenger_begin(a,g,s->offer)) {
            g->dialog=-1;
            g->cue=a->mode==PLAY_ROOM?island_interior_music(s->room,g):0;
            island_flags(a,g);
            caption(a,NULL,"You need a Pokémon that can battle.",END_ISLE,false);
        }
        break;
    case ROCKET_FLEE:tell(a,ISLE_TangeloRocketText3,ROCKET_ESCAPE);break;
    case ROCKET_ESCAPE:
        island_motion(s,g,CUT_SCRAM,RUN_CLEAR,1.34f);
        break;
    case RUN_CLEAR:
        for(int i=4;i<=6;i++)hide_person(g,TANGELO,i);
        g->dialog=shore_find(TANGELO,LOCAL,7);
        g->cue=0;
        island_motion(s,g,CUT_RESCUE,RESCUE_STEP,.85f);
        break;
    case RESCUE_STEP:
        tell(a,ISLE_TangeloTraceyText1,ROCKET_DONE);
        break;
    case ROCKET_DONE:
        m->flags|=IS_ROCKETS;
        island_flags(a,g);
        break;
    case TRACEY_INSIDE:indoor_surprise(s,g,TRACEY_TURN);break;
    case TRACEY_EXITS:indoor_depart(s,g,TRACEY_GONE);break;
    case TRACEY_FIGHT:
        g->cue=MUSIC_TRACEY_ENCOUNTER;
        tell(a,ISLE_TraceyTangeloText2,START_DUEL);
        break;
    case TRACEY_AFTER:tell(a,ISLE_TraceyTangeloText3,TRACEY_DONE);break;
    case TRACEY_DONE: {
        // The original steps right to let Tracey out. From the water side
        // or the other side of the path, Orange can simply watch him go.
        float x=spot_x(spots+g->dialog);
        s->jump_from_x=s->jump_x=g->x;
        if(g->z>spot_z(spots+g->dialog) && fabsf(g->x-x)<1.12f) {
            float to=field_sidestep(g,2.f);
            if(to-x<1 && x-g->x>.1f)to=field_sidestep(g,-1.42f);
            if(fabsf(to-g->x)>.38f)s->jump_x=to;
        }
        island_motion(s,g,CUT_POOL_LEAVE,TRACEY_WALK,3.88f);
        break;
    }
    case TRACEY_WALK:
        g->x=s->jump_x;g->speed=g->stride=0;
        party_heal(&a->party);a->care.poison=0;
        g->cue=0;
        m->flags|=IS_TRACEY_BATTLE;
        island_flags(a,g);
        break;
    case BUG_CRY:
        g->cry=BD_CATERPIE;
        island_motion(s,g,CUT_RIVAL,BUG_SHOVE,.55f);
        break;
    case BUG_SHOVE:
        g->sfx=SFX_TACKLE;
        island_motion(s,g,CUT_SCARE,BUG_CALL,.61f);
        break;
    case BUG_CALL:
        g->dialog=shore_find(JUNGLE,LOCAL,7);
        tell(a,ISLE_TangeloJungleCaterpieText,BUG_RETREAT);
        break;
    case BUG_RETREAT:
        hide_person(g,JUNGLE,9);
        island_motion(s,g,CUT_RETREAT,CROSS_TURN,.78f);
        break;
    case CROSS_TURN:
        hide_person(g,JUNGLE,7);
        g->sfx=SFX_ENTER_DOOR;
        g->dialog=shore_find(JUNGLE,LOCAL,6);
        island_motion(s,g,CUT_GLANCE,CROSS_NOTICE,.99f);
        break;
    case CROSS_NOTICE:
        g->gaze=g->cross_turn=0;
        g->direction=CUT_REPLY;g->shot_time=0;
        g->cue=MUSIC_CROSS_ENCOUNTER;
        tell(a,a->starter==BD_DRATINI_PARTNER?ISLE_TangeloCrossDratiniText:ISLE_TangeloCrossEncounterText,START_DUEL);
        break;
    case CROSS_LOST:
        tell(a,a->duel.battle.result==BATTLE_WON?
             ISLE_TangeloJungleCrossText_HeLost:ISLE_TangeloJungleCrossText_HeWon,CROSS_EXIT);
        break;
    case CROSS_EXIT:
        island_motion(s,g,CUT_EXIT,a->duel.battle.result==BATTLE_WON?
                      CROSS_LEAVES:JENNY_ARRIVES,1.43f);
        break;
    case JENNY_ARRIVES:
        g->cue=0;g->sfx=SFX_ENTER_DOOR;
        hide_person(g,JUNGLE,6);
        g->dialog=shore_find(JUNGLE,LOCAL,10);
        island_motion(s,g,CUT_GATE,JENNY_STEP,.42f);
        break;
    case JENNY_STEP:
        if(g->dialog>=0)g->hidden&=~(UINT64_C(1)<<g->dialog);
        g->sfx=SFX_EXIT_BUILDING;
        island_motion(s,g,CUT_OFFICER,JENNY_HEAL,1.92f);
        break;
    case JENNY_HEAL:
        tell(a,ISLE_TangeloOfficerText,JENNY_GOODBYE);
        break;
    case JENNY_GOODBYE:
        g->cue=MUSIC_HEAL;g->replay_music=true;
        party_heal(&a->party);a->care.poison=0;
        s->line=LINE_COUNT;s->talk_line=0;s->script=JENNY_EXIT;
        s->wait=2.25f;
        break;
    case JENNY_EXIT:
        g->cue=0;
        tell(a,ISLE_TangeloOfficerKeepAtItText,CROSS_LEAVES);
        break;
    case CROSS_LEAVES:
        if(g->direction==CUT_OFFICER) {
            island_motion(s,g,CUT_EXIT,CROSS_LEAVES,1.43f);
            break;
        }
        if(a->duel.battle.result==BATTLE_WON) {
            party_heal(&a->party);a->care.poison=0;
        }
        g->cue=0;g->sfx=SFX_ENTER_DOOR;
        m->flags|=IS_CROSS;
        island_flags(a,g);
        break;
    case BADGE:
        m->flags|=IS_CISSY;
        g->sfx=SFX_GET_BADGE;
        tell(a,ISLE_PlayerReceivedCoralEyeBadgeText,CISSY_DONE);
        break;
    case CISSY_DONE:
        g->cue=MUSIC_GYM;
        tell(a,ISLE_CissyExplainTMText,TM_SCALD);
        break;
    case TM_SCALD:
        gift_taken(a,g,BAG_TM_SCALD,IS_TM_SCALD,CISSY_AFTER);
        if(m->flags&IS_TM_SCALD)g->sfx=SFX_GET_TM;
        else s->script=CISSY_AFTER; // .GotScald also runs after a full pocket
        break;
    case SENTA_LEAVE:indoor_depart(s,g,SENTA_GONE);break;
    case SENTA_GAME:
        m->flags|=IS_PRACTICE;
        ask(a,ISLE_SentaPracticeScript_InviteText,SENTA_RULES);
        break;
    case SENTA_RULES:
        if(yes)tell(a,ISLE_SentaPracticeScript_Rules,SENTA_PLAY);
        break;
    case SENTA_PLAY:trials_open(a,g);break;
    case WAVE_RULES:
        if(yes)tell(a,ISLE_WaveRaceInvite_Rules,WAVE_START);
        else tell(a,ISLE_CissyAfterBattleText,END_ISLE);
        break;
    case WAVE_START:trials_wave_open(a,g,m->wave_best);break;
    case TREE_ASK:
        if(yes) {
            int slot=field_slot(a,BD_CUT);
            if(slot<0)break;
            party_name(party_peek(&a->party,slot),s->name);
            passage(a,ISLE_UseCutText,s->name,TREE_CLEAR,false);
        }
        break;
    case TREE_CLEAR: {
        int slot=field_slot(a,BD_CUT);
        if(slot>=0 && g->dialog==s->offer && s->offer<spot_count && spots[s->offer].type==TREE)
            field_strike(s,g,party_peek(&a->party,slot),s->offer,ASSIST_CUT);
        break;
    }
    case TREE_HIT:
        if(g->dialog==s->offer && s->offer<spot_count && spots[s->offer].type==TREE) {
            g->assist.contact=g->time;
            field_clear_tree(g,s->offer);
            g->nearby=-1;
        }
        break;
    case WHIRL_ASK:case WHIRL_CLEAR: {
        int i=s->offer,slot=field_slot(a,BD_WHIRLPOOL);
        if(!yes || slot<0 || g->dialog!=i || i>=spot_count || spots[i].type!=WHIRLPOOL)break;
        if(action==WHIRL_ASK) {
            party_name(party_peek(&a->party,slot),s->name);
            passage(a,ISLE_UseWhirlpoolText,s->name,WHIRL_CLEAR,false);
            break;
        }
        g->taken|=UINT64_C(1)<<i;
        field_restore_obstacles(g);
        g->nearby=-1;g->effect=i;g->pickup_time=1.12f;
        g->sound=SPLASH;
        break;
    }
    case POWER_ASK:
        if(yes) {
            int slot=field_slot(a,BD_STRENGTH);
            if(slot<0)break;
            const PartyMon *p=party_peek(&a->party,slot);
            g->strength.user=field_partner(p);
            party_name(p,s->name);
            passage(a,ISLE_UseStrengthText,s->name,POWER_ACTIVE,false);
            g->sfx=SFX_STRENGTH;
        }
        break;
    case POWER_ACTIVE:
        g->strength.ready=true;
        tell(a,ISLE_BouldersMoveText,END_ISLE);
        break;
    case ROCK_ASK:
        if(yes) {
            bool tree=!s->offer;
            const PartyMon *p=party_peek(&a->party,field_slot(a,tree?BD_HEADBUTT:BD_ROCK_SMASH));
            if(!p)break;
            party_name(p,s->name);
            passage(a,tree?ISLE_UseHeadbuttText:ISLE_UseRockSmashText,s->name,ROCK_BREAK,false);
            if(tree)g->sfx=SFX_BUMP;
        }
        break;
    case ROCK_BREAK:
        if(s->offer) {
            const PartyMon *p=party_peek(&a->party,field_slot(a,BD_ROCK_SMASH));
            int i=s->offer-1;
            if(p && i==g->dialog && i<spot_count && spots[i].type==SMASH)
                field_strike(s,g,p,i,ASSIST_SMASH);
            break;
        }
        g->dialog=g->nearby=-1;
        if(!adventure_rock(a,g,true))tell(a,ISLE_HeadbuttNothingText,END_ISLE);
        break;
    case SMASH_HIT:
        g->assist.contact=g->time;
        g->taken|=UINT64_C(1)<<g->assist.object;
        g->sfx=SFX_PLATE_CRASH;
        g->nearby=-1;
        island_motion(s,g,CUT_FREE,SMASH_DONE,.67f);
        break;
    case SMASH_DONE:
        g->dialog=g->nearby=-1;
        adventure_rock(a,g,false);
        break;
    }
}

static bool island_indoor_step(Adventure *a,Game *g,float dt) {
    if(east_indoor(a,g) || north_indoor_step(a,g,dt))return true;
    (void)dt;
    Story *s=&a->story;
    if(s->room!=ROOM_MIKAN_GYM || s->door_lock || s->chair.state!=SEAT_FREE)return false;
    int x=roundf(s->hero.x),z=roundf(s->hero.z);
    int code=challenger_sight(ENCOUNTER_MIKAN_GYM,x,z,s->period,a->female,g->time,&a->islands);
    if(!code)return false;
    int obj=challenger_object(code);
    for(unsigned i=0;i<IS_COUNT(s->source);i++)if(s->source[i]==obj) {
        s->focus=i+1;
        StoryActor *r=resident_actor(s,s->focus);
        s->hero.dir=atan2f(r->x-s->hero.x,r->z-s->hero.z);
        s->hero.stride=0;
        r->dir=s->hero.dir+PI;
        island_talk(a,g,s->room,obj,false);
        return true;
    }
    return false;
}

static void coast_face(Game *g,int i) {
    if(i<0 || i>=spot_count)return;
    const Spot *p=spots+i;
    float dx=spot_x(p)-g->x,dz=spot_z(p)-g->z;
    g->dialog=i;
    g->speed=g->stride=0;
    g->spin=(Spin){0};
    g->dir=g->facing=atan2f(dx,dz);
    g->direction=CUT_FREE;g->shot_time=0;
    const ShoreEvent *e=shore_events+i;
    g->subject=(e->area==MANDARIN || e->area==ROUTE53)?0:e->index;
    if(e->area==TANGELO && (p->type==LOCAL || p->type==CREATURE)) {
        if(e->index<=2)g->direction=CUT_MARILL;
        else if(e->index<=8)g->direction=CUT_ROCKET;
        else if(e->index<=10)g->direction=CUT_POOL;
    }
    if(p->type==CREATURE && e->area==CRYSTAL_B1F && e->value==BD_ONIX_CRYSTAL)
        g->direction=CUT_ONIX;
    if(p->type!=LOCAL && !g->direction)return;
    g->wave_time=g->direction?0:1.84f;
    g->talk_x=dx*.5f;g->talk_z=dz*.5f;
    float delta=atan2f(-dx,-dz)-g->yaw;
    delta=atan2f(sinf(delta),cosf(delta));
    g->talk_turn=delta-copysignf(1.276f,delta);
}
static bool island_shadow(Adventure *a,Game *g,int i,float reach) {
    RouteShadow p;
    int kind=shore_shadow(g,i,&p);
    if(!kind || (kind==SHADOW_DEPTHS)!=g->sailing)return false;
    float dx=p.x-g->x,dz=p.z-g->z;
    return dx*dx+dz*dz<reach*reach &&
           adventure_ambush(a,g,kind,shadow_bit(shore_events[i].value));
}
static bool facing_headbutt_tree(const Game *g) {
    if(!field_district || (g->nearby>=0 && g->nearby<spot_count))return false;
    return forest(tile(g->x+1.45f*sinf(g->facing),g->z+1.45f*cosf(g->facing)));
}

#include "field_moves.inc"

static void enter_boutique(Adventure *a,Game *g) {
    a->mode=PLAY_BOUTIQUE;
    a->input=(MenuRepeat){0};
    boutique_open(&a->boutique);
    g->dialog=g->nearby=-1;
    g->stride=g->speed=0;
    g->mount.skating=false;
    g->sfx=SFX_ENTER_DOOR;
}

static bool island_field_input(Adventure *a,Game *g,Controls c,float dt) {
    (void)dt;
    if(!c.action)return false;
    if(boutique_door(g)) {enter_boutique(a,g);return true;}
    if(g->area==NAVEL_GYM && navel_gym_press(a,g))return true;
    if(facing_waterfall(g)) {waterfall_prompt(a,g);return true;}
    if(facing_climb(g)) {climb_prompt(a,g);return true;}
    int i=g->nearby;
    if(i<0 || i>=spot_count) {
        if(facing_headbutt_tree(g) && field_slot(a,BD_HEADBUTT)>=0) {
            a->story.offer=0;
            g->speed=g->stride=0;
            ask(a,ISLE_AskHeadbuttText,ROCK_ASK);
            return true;
        }
        return false;
    }
    const ShoreEvent *e=shore_events+i;
    switch(spots[i].type) {
    case DOOR:island_door(a,g,i);return true;
    case WHIRLPOOL:
        // HM05 opens the southern shortcut around Fukuhara and the
        // western cove on Route 59. Retain the earlier islands' controls.
        if(g->district<DIST_FUKUHARA)return false;
        coast_face(g,i);
        a->story.offer=i;
        if(bag_field_user(&a->bag,&a->party,BD_WHIRLPOOL)<0)
            tell(a,ISLE_MayPassWhirlpoolText,END_ISLE);
        else ask(a,ISLE_AskWhirlpoolText,WHIRL_ASK);
        return true;
    case BOULDER:
        if(g->strength.moving)return true;
        coast_face(g,i);
        if(g->strength.ready)tell(a,ISLE_BouldersMoveText,END_ISLE);
        else if(!g->sailing && bag_field_user(&a->bag,&a->party,BD_STRENGTH)>=0)
            ask(a,ISLE_AskStrengthText,POWER_ASK);
        else tell(a,ISLE_BouldersMayMoveText,END_ISLE);
        return true;
    case SMASH:
        coast_face(g,i);
        a->story.offer=i+1;
        if(field_slot(a,BD_ROCK_SMASH)>=0)ask(a,ISLE_AskRockSmashText,ROCK_ASK);
        else tell(a,ISLE_MaySmashText,END_ISLE);
        return true;
    case DEPTH:
        island_shadow(a,g,i,PICKUP_RANGE);
        return true;
    case LOCAL:case CREATURE:case SIGN:case MONUMENT:
        coast_face(g,i);
        if(spots[i].type==MONUMENT)g->direction=CUT_OUTCROP;
        if(spots[i].type==CREATURE)g->cry=e->value;
        island_talk(a,g,e->area,e->index,spots[i].type==SIGN);
        return true;
    default:return false;
    }
}
static bool island_field_pass(Adventure *a,Game *g,float old_x,float old_z) {
    if(g->hop || g->dialog>=0 || g->clock.editing || g->gathering || a->mode!=PLAY_FIELD ||
       (old_x==g->x && old_z==g->z) || !party_count(&a->party))return false;
    const ShoreArea *p=&shores[g->area];
    int x=((int)g->x-p->x)/SPAN,z=((int)g->z-p->z)/SPAN;
    float lip=cascade_lip(g->area);
    if(cascade_column(g) && g->z<lip && g->z>lip-.46f && g->z-old_z>.012f && cosf(g->dir)>.64f) {
        cascade_start(&a->story,g,cascade_column(g),false);
        return true;
    }
    // Only cross the threshold while walking into the shop. Running
    // sideways along the pavement or stepping out must not re-enter.
    if(boutique_door(g) && old_z>KINNOW_BOUTIQUE_Z && g->z<=KINNOW_BOUTIQUE_Z &&
       cosf(g->dir)<-.65f && fabsf(g->x-KINNOW_BOUTIQUE_X)<.94f) {
        enter_boutique(a,g);
        return true;
    }
    if(eastern_pass(a,g,x,z,old_x,old_z))return true;
    if(east_pass(a,g,x,z) || north_field_pass(a,g,old_x,old_z))return true;
    if(g->area==TANGELO && !(a->islands.flags&IS_ROCKETS)) {
        int stage=a->islands.marill;
        if((stage==0 && x==31 && (z==10 || z==11)) ||
           (stage==1 && (x==17 || x==21) && (z==16 || z==17)) ||
           (stage==2 && x==15 && (z==24 || z==25))) {
            int i=stage==2?shore_find(TANGELO,LOCAL,5):shore_find(TANGELO,CREATURE,stage+1);
            coast_face(g,i);
            island_talk(a,g,TANGELO,stage+1,false);
            return true;
        }
    }
    if(g->roaming)for(int i=0;i<spot_count;i++)
        if(spots[i].type==DEPTH && island_shadow(a,g,i,1.12f))return true;
    int code=challenger_watching(g,a->female,&a->islands);
    if(!code)return false;
    int obj=challenger_object(code);
    int i=shore_find(g->area,LOCAL,obj);
    if(i<0 || shore_hidden(g,i))return false;
    coast_face(g,i);
    island_talk(a,g,g->area,obj,false);
    return true;
}

// Whiteouts return to the last Center that actually healed the party.
// Entering the Cable Club by another Center never changes that choice.
void island_blackout(Adventure *a,Game *g,unsigned lost) {
    Story *s=&a->story;
    int home=a->islands.last_heal;
    party_heal(&a->party);
    a->chain=a->care.poison=0;
    a->partner_event=false;
    s->focus=s->length=s->visitors=s->props=0;
    s->line=LINE_NONE;s->ask=ASK_NONE;
    s->room=ROOM_OUTSIDE;
    a->mode=PLAY_FIELD;
    int area=home==ROOM_MIKAN_CENTER?MIKAN:home==ROOM_TANGELO_CENTER?TANGELO:
             home==ROOM_ROUTE_52_CENTER?ROUTE52:home==ROOM_SUNBURST_CENTER?SUNBURST:
             home==ROOM_FUKUHARA_CENTER?FUKUHARA:home==ROOM_NAVEL_CENTER?NAVEL:
             home==ROOM_MANDARIN_CENTER?MANDARIN:home==ROOM_KINNOW_CENTER?KINNOW:VALENCIA;
    field_arrive(g,area);
    island_flags(a,g);
    if(area!=VALENCIA)island_enter(a,g,home,1);
    snprintf(a->report,sizeof(a->report),"Rested %s. Lost %u in the blackout.",
        area==VALENCIA?"at home":"at the Pokémon Center",lost);
    a->notice=a->report;
}

// The battle script speaks the trainer's defeated line before paying out.
// Keep the continuation (badge, pursuit, etc.) for the map after the fade.
void island_defeat_text(Adventure *a,int code) {
    if(north_defeat_text(a,code))return;
    int area=challenger_area(code),obj=challenger_object(code);
    if(code==CH_DANNY)tell(a,ISLE_NavelGymDanny_Beaten,NAVEL_BADGE);
    else if(code==CH_FUKUHARA_TRACEY)tell(a,ISLE_FukuharaTraceyWinText,FUKU_AFTER);
    else if(code==CH_NAVEL_CROSS)tell(a,ISLE_MtNavelCrossEncounter_Defeated,MT_FAREWELL);
    else if(code==CH_BROCK)tell(a,ISLE_CrystalCaveB1FBrockWinText,E_BROCK);
    else if(code==CH_PRIMA)tell(a,ISLE_Route55LoreleiWinText,E_PRIZE);
    else if(code==CH_GRUNT)tell(a,ISLE_TangeloRocketWinText,ROCKET_FLEE);
    else if(code==CH_TRACEY)tell(a,ISLE_TangeloTraceyWinText,TRACEY_AFTER);
    else if(code==CH_CROSS)tell(a,ISLE_TangeloJungleCrossWinText,CROSS_LOST);
    else if(code==CH_CISSY) {
        tell(a,ISLE_CissyBeatenText,BADGE);
        // The GBC splits the concession and badge name into paragraphs.
        // Flow them together on page two to avoid a lone "Badge." page.
        char *last=strrchr(a->story.text,'\n');
        if(last && last>=a->story.text+a->story.offset)*last=' ';
    }
    else {
        int room=area==ENCOUNTER_MIKAN_GYM?ROOM_MIKAN_GYM:ROOM_OUTSIDE;
        tell(a,island_trainer(area,room,obj,ISLE_BEATEN),END_ISLE);
    }
    a->duel.reply=&a->story;
}
bool island_defeat_next(Story *s,const char *player) {
    if(s->text[s->offset]) {story_page(s);return true;}
    IslandLine next=s->talk_line?island_next(s->talk_line):ISLE_NONE;
    if(next && island_read(next,s->text,sizeof(s->text),s->speaker,player,s->extra)) {
        island_show(s,next,s->script,false);
        return true;
    }
    s->line=LINE_NONE;
    s->talk_line=0;
    return false;
}

void island_after_duel(Adventure *a,Game *g,int code) {
    if(north_after_duel(a,g,code))return;
    Story *s=&a->story;
    bool win=a->duel.battle.result==BATTLE_WON;
    bool gym=challenger_area(code)==ENCOUNTER_MIKAN_GYM;
    int area=challenger_area(code),obj=challenger_object(code);
    a->mode=gym?PLAY_ROOM:PLAY_FIELD;
    s->room=gym?ROOM_MIKAN_GYM:ROOM_OUTSIDE;
    g->cue=gym?MUSIC_GYM:0;
    g->dialog=-1;
    if(!gym)coast_face(g,shore_find(area,LOCAL,obj));
    if(code==CH_DANNY)g->cue=MUSIC_GYM_VICTORY;
    else if(code==CH_FUKUHARA_TRACEY) {
        eastern_guest(g,1,17,5,LEFT);
        g->cue=MUSIC_TRACEY_ENCOUNTER;
    } else if(code==CH_NAVEL_CROSS) {
        eastern_guest(g,1,s->values[0],30,DOWN);
        g->cue=MUSIC_CROSS_ENCOUNTER;
    }
    else if(code==CH_PRIMA) {
        east_enter(g,12,CUT_PRIMA);
        g->dir=g->facing=DOWN;g->shot_time=PRIMA_ARRIVAL;
    } else if(code==CH_BROCK) {
        g->direction=CUT_HOMECOMING;g->subject=1;
    } else if(code==CH_GRUNT) {
        g->cue=MUSIC_ROCKET_OVERTURE;
        g->direction=CUT_SHOVE;g->shot_time=1.35f;
    } else if(code==CH_TRACEY) {
        g->cue=MUSIC_TRACEY_ENCOUNTER;
        if(!win)tell(a,ISLE_TangeloTraceyLossText,TRACEY_AFTER);
    } else if(code==CH_CROSS) {
        g->cue=MUSIC_CROSS_ENCOUNTER;
        hide_person(g,JUNGLE,8);
        g->direction=CUT_REPLY;g->shot_time=0;
        g->dialog=shore_find(JUNGLE,LOCAL,6);
        if(!win)tell(a,ISLE_TangeloJungleCrossLossText,CROSS_LOST);
    } else if(code==CH_CISSY) {
        g->cue=MUSIC_GYM_VICTORY;
        for(unsigned i=0;i<IS_COUNT(s->source);i++)if(s->source[i]==obj)s->focus=i+1;
    } else g->dialog=-1;
    if(win)island_answer(a,g,0);
}
