// A close shot uses the trainer's own rig, costume and expression atlas.
// Frame the head in bind-space units without changing the model's scale.
float actor_match_scale(int role) {
    const CoachAsset *a=kit(role);
    return a?a->scale*.01f:actor_scale[role];
}

static void versus_pose(Transform *p,const Game *g,int role) {
    float t=g->time,k=g->gaze,hit=g->open_palm;
    float breath=sinf(t*3.8f);
    if(!role) {
        // Orange brings the ball across her chest and sets her right
        // shoulder. The rendered ball follows the same palm as the throw.
        sample(p,MOTION_SEND_OUT,g->throw_ball/clips[MOTION_SEND_OUT].seconds,1);
        p[BONE_CHEST].q[1]+=.14f*k;
        p[BONE_HEAD].q[1]-=.11f*k;
        p[BONE_UPPER_ARM_R].q[0]-=.018f*k;
        p[BONE_UPPER_ARM_R].q[2]-=.022f*k;
        p[BONE_FOREARM_R].q[0]-=.023f*k;
        p[BONE_HEAD].q[0]+=.09f*(1-k)-.035f*hit;
        p[BONE_PONYTAIL].q[1]+=.23f*(1-k)-.13f*hit;
        p[BONE_PONYTAIL].q[0]+=.045f*breath;
    } else if(role==ACT_COUNT+COACH_CISSY) {
        // Cissy's folded arms are applied after this turn. She lifts
        // her chin, then tilts in to meet the player's gaze.
        sample(p,MOTION_BATTLE_GUARD,cycle(t,MOTION_BATTLE_GUARD),1);
        p[BONE_CHEST].q[1]-=.085f*k;
        p[BONE_HEAD].q[1]+=.19f*(1-k)+.045f;
        p[BONE_HEAD].q[0]+=.082f*(1-k)-.061f*k+.045f*hit;
        p[BONE_HEAD].q[2]+=.048f*k;
        p[BONE_PONYTAIL].q[1]+=.20f*(1-k)-.115f*hit;
    } else if(role==ACT_CROSS || role==ACT_COUNT+COACH_CROSS) {
        // Cross snaps his head first. His arm follows on the VS accent.
        sample(p,MOTION_BATTLE_ORDER,.07f+.10f*k+.18f*g->gesture,1);
        p[BONE_SPINE].q[0]+=.064f*k;
        p[BONE_HEAD].q[1]+=.225f*(1-k)+.045f;
        p[BONE_HEAD].q[0]+=.069f*k;
        p[BONE_HEAD].q[2]-=.066f*k;
        p[BONE_CHEST].q[1]-=.12f*hit;
        p[BONE_UPPER_ARM_R].q[0]-=.16f*g->gesture;
        p[BONE_UPPER_ARM_R].q[2]+=.053f*g->gesture;
    } else if(role>=ACT_COUNT+COACH_LORELEI && role<=ACT_COUNT+COACH_LORELEI+2) {
        sample(p,MOTION_HANDS_ON_HIPS,.21f+.18f*k,1);
        p[BONE_HEAD].q[1]+=.17f*(1-k);
        p[BONE_HEAD].q[2]-=.05f*k;
    } else {
        sample(p,MOTION_BATTLE_GUARD,cycle(t,MOTION_BATTLE_GUARD),1);
        sample(p,MOTION_BATTLE_ORDER,.11f+.19f*g->gesture,.9f*g->gesture);
        p[BONE_HEAD].q[1]+=.16f*(1-k);
        p[BONE_HEAD].q[0]+=.05f*hit;
    }
    p[BONE_SPINE].q[0]+=.012f*breath+.025f*hit;
    p[BONE_CHEST].p[1]+=.006f*breath;
}
