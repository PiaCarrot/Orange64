// This is a free climb, so motion is keyed to the distance between
// grips. Stopping holds the same foothold. Descending reverses the reach.
static void gym_bend(Transform *joint,float radians,float mix) {
    float half=radians*.5f;
    joint->q[0]+=(sinf(half)-joint->q[0])*mix;
    joint->q[3]+=(cosf(half)-joint->q[3])*mix;
}

static void navel_gym_pose(Transform *p,const Game *g) {
    sample(p,MOTION_IDLE,cycle(g->time,MOTION_IDLE),1);
    int x=((int)g->x-shores[NAVEL_GYM].x)/SPAN;
    int z=((int)g->z-shores[NAVEL_GYM].z)/SPAN;
    for(int j=0;j<GYM_ROUTES;j++) {
        const uint8_t *r=navel_routes[j];
        if(r[0]!=x || z<r[1] || z>=r[1]+r[2])continue;
        float at=g->z-shore_z(NAVEL_GYM,r[1])+1;
        float k=fminf(1,1.86f*fminf(at,SPAN*r[2]-at));
        k=k*k*(3-2*k);
        // Three alternating holds per square on the wall. At the two
        // staggered decks, the same rise spans three or five squares.
        float beat=at*4.712389f;
        float weight=cosf(beat),swing=sinf(beat);
        float lean=.79f+.104f*((int)r[2]-4);
        p[BONE_ROOT].p[0]+=.037f*weight*k;
        p[BONE_ROOT].p[1]-=(.048f-.037f*swing*swing)*k;
        p[BONE_ROOT].p[2]-=.077f*k;
        gym_bend(p+BONE_SPINE,.61f*lean,k);
        gym_bend(p+BONE_CHEST,.39f*lean,k);
        gym_bend(p+BONE_NECK,-.35f*lean,k);
        gym_bend(p+BONE_HEAD,-.77f*lean,k);
        p[BONE_SPINE].q[1]+=.071f*swing*k;
        for(int i=0;i<2;i++) {
            int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
            int leg=i?BONE_THIGH_R:BONE_THIGH_L;
            float side=i?1:-1;
            float reach=.5f+.5f*side*weight;
            float lift=fmaxf(0,side*swing);
            p[i?BONE_SHOULDER_L:BONE_SHOULDER_R].p[1]+=.056f*k*reach;
            gym_bend(p+arm,-lean-.57f-.76f*reach+.16f*lift,k);
            p[arm].q[2]+=.086f*k*side;
            gym_bend(p+arm+1,-.96f+.61f*reach-.29f*lift,k);
            gym_bend(p+leg,-.36f-.87f*reach-.14f*lift,k);
            gym_bend(p+leg+1,.84f+.85f*reach+.24f*lift,k);
            gym_bend(p+leg+2,-.94f,k);
            p[leg].q[2]-=.103f*side*k;
        }
        return;
    }
}
