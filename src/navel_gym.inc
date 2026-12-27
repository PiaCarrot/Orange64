// Danny's gym lives in the field so all forty climbing routes can share
// one camera, one collision grid and the ordinary trainer sight checks.
enum { NAVEL_BADGE=800, NAVEL_AVALANCHE, NAVEL_GIVE_TM, NAVEL_OFFER_RIDE };

static bool navel_gym_talk(Adventure *a,Game *g,int area,int room,int object,bool bg) {
    if(area!=NAVEL_GYM || room!=ROOM_OUTSIDE || bg)return false;
    unsigned flags=a->islands.east;
    if(object==1) {
        a->story.offer=CH_DANNY;
        if(!(flags&EAST_DANNY))tell(a,ISLE_NavelGymDanny_Challenge,START_DUEL);
        else if(!(flags&EAST_TM_AVALANCHE))tell(a,ISLE_NavelGymDanny_Avalanche,NAVEL_GIVE_TM);
        else tell(a,ISLE_NavelGymDanny_AfterText,END_ISLE);
    } else if(object==7) {
        tell(a,flags&EAST_DANNY?ISLE_NavelGymGuide_Congrats:ISLE_NavelGymGuide_Advice,END_ISLE);
    } else return false; // Kit, Mina, Clive, Roan and Eira use island_challenge.
    (void)g;
    return true;
}

static bool navel_gym_answer(Adventure *a,Game *g,int action) {
    switch(action) {
    case NAVEL_BADGE:
        a->islands.east|=EAST_DANNY;
        g->sfx=SFX_GET_BADGE;
        g->gym_badge=g->time+1;
        tell(a,ISLE_NavelGymDanny_Badge,NAVEL_AVALANCHE);
        break;
    case NAVEL_AVALANCHE:
        g->cue=0;
        g->gym_badge=-(g->time+1+navel_gym_presentation(g)/2.06f);
        tell(a,ISLE_NavelGymDanny_Avalanche,NAVEL_GIVE_TM);
        break;
    case NAVEL_GIVE_TM:
        // .Offer runs even if the pocket is full. Only the gift retries
        // when Danny is approached again, never his badge or his battle.
        if(a->islands.east&EAST_TM_AVALANCHE) {
            tell(a,ISLE_NavelGymDanny_AfterText,END_ISLE);
        } else if(bag_add(&a->bag,BAG_TM_AVALANCHE,1)) {
            a->islands.east|=EAST_TM_AVALANCHE;
            gift_text(a,g,BAG_TM_AVALANCHE,NAVEL_OFFER_RIDE);
            g->sfx=SFX_GET_TM;
        } else caption(a,NULL,"There's no room in that pocket.",NAVEL_OFFER_RIDE,false);
        break;
    case NAVEL_OFFER_RIDE:
        tell(a,ISLE_NavelGymDanny_Ride,END_ISLE);
        break;
    default:return false;
    }
    return true;
}

static bool navel_gym_press(Adventure *a,Game *g) {
    int which=navel_gym_target(g);
    if(!which)return false;
    g->speed=g->stride=g->still_time=g->long_idle_mix=g->title_time=0;
    g->spin=(Spin){0};
    if(which<0) {
        if(!(a->islands.east&EAST_DANNY)) {
            g->sfx=SFX_READ_TEXT_2;
            tell(a,ISLE_NavelGymCableCar_LockedText,END_ISLE);
            return true;
        }
        // A same-map warp. Preserve the puzzle and leave Danny's junior
        // trainers defeated, even those the player passed on the way up.
        g->x=shore_x(NAVEL_GYM,24);
        g->z=shore_z(NAVEL_GYM,38);
        g->dir=g->facing=DOWN;
        g->yaw=g->conversation=g->talk_turn=g->talk_x=g->talk_z=0;
        g->distance=DEFAULT_DISTANCE;
        g->tilt=DEFAULT_PITCH;
        g->nearby=g->dialog=-1;
        g->sfx=SFX_HIT_END_OF_EXP_BAR;
        return true;
    }
    const uint8_t *p=navel_pairs[which-1];
    unsigned mask=(1u<<p[2])|(1u<<p[3]);
    unsigned active=navel_gym_colors(g);
    if(!(active&mask) || (active&mask)==mask) {
        g->sfx=SFX_WRONG;
        tell(a,ISLE_NavelGymSwitch_LockedText,END_ISLE);
    } else {
        g->gym_colors=active^mask;
        g->gym_pair=mask;
        g->gym_time=g->time;
        navel_gym_restore(g);
        g->sfx=SFX_SWITCH_POCKETS;
    }
    return true;
}
