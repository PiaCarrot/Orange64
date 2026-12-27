// Temporary partners serve only this visit. There is no party, PC or
// inventory slot for them. Standing above the face also allows descent.
static bool yam_at_climb(const Yambera *y) {
    int i=(int)(y->x*.5f),j=(int)(y->z*.5f);
    return i==32 && (j==4 || j==6) && fabsf(y->z-11)<2.69f;
}
static int yam_bank_step(Yambera *y) {
    float a=sinf(y->facing),b=cosf(y->facing);
    int u=0,v=0;
    if(fabsf(a)>fabsf(b))u=a>0?1:-1;
    else v=b>0?1:-1;
    int i=(int)(y->x*.5f)+u,j=(int)(y->z*.5f)+v;
    char t=yam_tile(YAM_TOWN,i,j);
    if(y->sailing?t!='.' && t!='g' && t!='w':t!='~')return 0;
    // Boarding is from an open bank only. The rails run along both
    // long edges of the wood bridges, including the two shore corners.
    float x=i*2+1,z=j*2+1;
    float bank_x=y->sailing?x:y->x,bank_z=y->sailing?z:y->z;
    if((bank_x>=88 && bank_x<96 && bank_z>=40 && bank_z<44) ||
       (bank_x>=48 && bank_x<56 && bank_z>=100 && bank_z<104))return 0;
    if(fabsf(x-y->x)>2.63f || fabsf(z-y->z)>2.63f)return 0;
    // Leave the yellow TM in reach when landing directly beside it.
    if(y->sailing && i==29 && (j==42 || j==43) && !y->found)x-=.98f;
    bool was_sailing=y->sailing;
    y->sailing=!was_sailing;
    bool blocked=yam_solid(y,x,z);
    y->sailing=was_sailing;
    if(blocked)return 0;
    y->x1=x;y->z1=z;
    return y->sailing?YAM_DOCK:YAM_BOARD;
}
static bool yam_start_trip(Yambera *y,Game *g,int action) {
    if(action==YAM_WEST || action==YAM_EAST) {
        y->x1=yam_spots[action].x;y->z1=yam_spots[action].z;
    } else if(action==YAM_CLIMB) {
        if(!yam_at_climb(y) || y->sailing || y->room)return false;
        y->x1=65;y->z1=y->z>11?9:13;
        g->sfx=SFX_STRENGTH;
    } else if(action==YAM_DROP) {
        y->x1=y->x;y->z1=25;
        g->sfx=SFX_JUMP_OVER_LEDGE;
    } else if(action==YAM_BOARD || action==YAM_DOCK) {
        if(action!=yam_bank_step(y))return false;
        g->sfx=SFX_SURF_JUMP;
    } else return false;
    y->facing=action==YAM_CLIMB?3.14159265f:atan2f(y->x1-y->x,y->z1-y->z);
    y->trip=action;y->step=0;
    y->x0=y->x;y->z0=y->z;
    y->look=y->speaker=0;y->focus=0;
    g->stride=g->speed=g->gait=0;
    return true;
}

static void yam_trip(Yambera *y,Game *g,float dt) {
    bool cut=y->trip==YAM_WEST || y->trip==YAM_EAST;
    float span=cut?1.47f:y->trip==YAM_CLIMB?ASSIST_ASCENT:y->trip==YAM_DROP?.51f:.62f;
    y->step=fminf(1,y->step+dt/span);
    float t=y->step;
    if(cut) {
        unsigned flag=1u<<(y->trip-YAM_WEST);
        if(t>=.53f && !(y->cleared&flag)) {
            g->sfx=SFX_CUT;
            y->cleared|=flag;
        }
    } else if(y->trip==YAM_CLIMB) {
        float f=fmaxf(0,fminf(1,(t-.16f)/.79f));
        float k=f*f*(3-2*f);
        y->x=y->x0+(y->x1-y->x0)*k;
        y->z=y->z0+(y->z1-y->z0)*k;
        if(t==1)y->facing=y->z1>11?0:3.14159265f;
    } else {
        float k=t*t*(3-2*t);
        y->x=y->x0+(y->x1-y->x0)*k;
        y->z=y->z0+(y->z1-y->z0)*k;
        if(t==1 && y->trip!=YAM_DROP) {
            y->sailing=y->trip==YAM_BOARD;
            g->sound=SPLASH;g->sfx=SFX_SURF_LAND;
        }
    }
    if(t==1)y->trip=0;
}
