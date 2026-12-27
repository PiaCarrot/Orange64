// Open an existing script from Pokémon > Field. Validate before changing
// the world, then skip only the question that the player just answered.
const char *story_field_move(Adventure *a,Game *g,int slot,uint16_t move) {
    static const char here[]="Can't use that here.";
    Story *s=&a->story;
    if(a->mode!=PLAY_FIELD || !move || g->dialog>=0 || g->hop || g->climb ||
       s->line || g->gathering || g->strength.moving || ice_moving(g) ||
       g->mount.kind==RIDE_DIVE || g->mount.kind==RIDE_FLY)return here;
    s->field_pick=0;
    const PartyMon *mon=party_peek(&a->party,slot);
    uint16_t choices[BAG_FIELD_MOVES];
    int count=bag_field_moves(&a->bag,mon,party_count(&a->party)>1,choices);
    int k=0;
    while(k<count && choices[k]!=move)k++;
    if(k==count)return here;

    int i=g->nearby;
    int target=i>=0 && i<spot_count && !collected(g,i) &&
               !field_spot_hidden(g,i)?spots[i].type:-1;
    int action=END_ISLE;
    switch(move) {
    case BD_CUT:
        if(target!=TREE)return "Face a tree that can be cut.";
        action=TREE_ASK;
        break;
    case BD_STRENGTH:
        if(g->sailing || target!=BOULDER)return "Stand beside a movable boulder.";
        if(g->strength.ready)return "Strength is already in use.";
        action=POWER_ASK;
        break;
    case BD_ROCK_SMASH:
        if(target!=SMASH)return "Face a cracked rock.";
        action=ROCK_ASK;
        break;
    case BD_HEADBUTT:
        if(!facing_headbutt_tree(g))return "Face a tree that can be shaken.";
        action=ROCK_ASK;
        break;
    case BD_ROCK_CLIMB:
        if(!facing_climb(g) || !climb_user(a,g))return "Face a rocky wall you can climb.";
        action=CLIMB_ASK;
        break;
    case BD_WATERFALL:
        if(!facing_waterfall(g))return "Surf to the foot of a waterfall.";
        action=FALL_ASK;
        break;
    case BD_WHIRLPOOL:
        if(target!=WHIRLPOOL)return "Face a whirlpool.";
        action=WHIRL_ASK;
        break;
    case BD_DEFOG:
        // Only Altering Cave has IN_FOG in this part of the world.
        // Let the existing weather fade drain the mist while walking.
        if(g->area!=ALTERING_CAVE || g->weather.defogged ||
           (g->weather.choice?g->weather.choice:g->weather.automatic)!=SKY_FOG)
            return "There's no fog to clear.";
        g->weather.defogged=true;
        g->weather.automatic=g->weather.choice=SKY_AUTO;
        break;
    case BD_FLASH:
        // No current map has DARKNESS_PALSET. A night palette alone
        // does not enable the move, even inside a cave.
        return "It isn't dark enough here.";
    default:return here;
    }

    g->spin=(Spin){0};
    g->speed=g->stride=g->title_time=g->long_idle_mix=g->still_time=0;
    if(move==BD_DEFOG) {
        g->sfx=SFX_RAZOR_WIND;
        caption(a,NULL,"The fog was cleared!",END_ISLE,false);
        return NULL;
    }
    s->field_pick=slot+1;
    if(move==BD_HEADBUTT)s->offer=0;
    else if(move==BD_WATERFALL)g->dir=g->facing=UP;
    else if(move!=BD_ROCK_CLIMB) {
        if(field_district)coast_face(g,i);
        else {
            g->dialog=i;
            g->dir=g->facing=atan2f(spot_x(spots+i)-g->x,spot_z(spots+i)-g->z);
        }
        s->offer=i+(move==BD_ROCK_SMASH);
    }
    island_plot_answer(a,g,action,true);
    return NULL;
}
