// Optional seaward line at the outer fork. Progress along the track is
// independent of map tiles: the high return crosses over the outbound rail.
// The two gaps skip a span of steel, never the rider's trajectory.
static const float course_bends[][3]={
    {185,(RAIL_COAST+RAIL_LIP)/16.f,165}, {185,3.76f,166.6f}, {186.48f,3.16f,169.02f},
    {189.51f,2.33f,169.88f}, {194.2f,2.33f,169.76f}, // first gap
    {197.5f,2.55f,169.12f}, {200.49f,2.20f,166.24f}, {201.06f,1.46f,162.98f},
    {200.23f,.71f,159.45f}, {198.46f,.46f,156.60f}, {196.04f,.46f,154},
    {193.52f,.98f,151.33f}, {192.39f,2.16f,148.24f}, {192.91f,3.48f,144.65f},
    {194.72f,4.44f,141.58f}, {197.51f,4.96f,140.46f}, {200.27f,5.18f,141.64f},
    {201.60f,5.34f,144.66f}, {201.21f,5.61f,147.68f}, {198.31f,5.61f,151.56f}, // second gap
    {196.04f,5.57f,154}, {194.27f,4.69f,156.39f}, {193.03f,3.04f,159.74f},
    {191.40f,2.76f,162.94f}, {188.42f,3.18f,164.66f}, {185,(RAIL_COAST+RAIL_LIP)/16.f,165}
};
enum { COURSE_BENDS=sizeof(course_bends)/sizeof(*course_bends),COURSE_NODES=2*COURSE_BENDS-3 };

const RailCircuit *pinkan_circuit(void) {
    static RailNode nodes[COURSE_NODES];
    static RailCircuit line={.nodes=nodes};
    if(line.count)return &line;
    int j=0;
    for(int i=0;i<COURSE_BENDS;i++) {
        const float *a=course_bends[i];
        nodes[j++]=(RailNode){a[0],a[1],a[2],0};
        if(i==3 || i==18) {
            line.lip[i==18]=j-1;
            continue;
        }
        if(i+1==COURSE_BENDS)break;
        // Catmull-Rom midpoint for the bends. Both the camera and trucks
        // follow the very same chords drawn by the RSP.
        const float *b=course_bends[i+1],*prev=course_bends[i?i-1:i];
        const float *next=course_bends[i+2<COURSE_BENDS?i+2:i+1];
        float m[3];
        for(int n=0;n<3;n++)m[n]=(9*(a[n]+b[n])-prev[n]-next[n])*.0625f;
        nodes[j++]=(RailNode){m[0],m[1],m[2],0};
    }
    assert(j==COURSE_NODES);
    for(int k=1;k<j;k++) {
        RailNode *p=&nodes[k];
        float x=p->x-p[-1].x,y=p->y-p[-1].y,z=p->z-p[-1].z;
        p->at=p[-1].at+sqrtf(x*x+y*y+z*z);
    }
    line.count=j;
    return &line;
}

float next_rail_jump(float at) {
    const RailCircuit *c=pinkan_circuit();
    for(int i=0;i<2;i++) {
        float left=c->nodes[c->lip[i]].at-at;
        if(left>=0)return left;
    }
    return 1000;
}

static int course_segment(const RailCircuit *c,float at) {
    int a=0,b=c->count-1;
    while(b-a>1) {
        int k=(a+b)/2;
        if(at<c->nodes[k].at)b=k;
        else a=k;
    }
    return a;
}

static float course_yaw(const RailNode *p) {
    return atan2f(p[1].x-p->x,p[1].z-p->z);
}

static void run_circuit(Game *g,Controls in,float dt) {
    const RailCircuit *c=pinkan_circuit();
    Mount *m=&g->mount;
    const RailNode *last=&c->nodes[c->count-1];
    if(!m->circuit) {
        m->grinding=true;
        m->circuit=.001f;
        m->velocity=0;m->y=c->nodes[0].y;
        g->hop_x=g->hop_z=0;
        g->sound=STEP;
        g->spin=(Spin){0};
        g->speed=4.2f;
    }
    g->still_time=0;g->nearby=-1;g->sailing=false;
    // Coast, tuck downhill, or push the stick farther to build speed.
    float force=fminf(1,sqrtf(in.up*in.up+in.right*in.right));
    float speed=(7.66f+3.47f*force)*(1+m->velocity);
    g->speed+=(speed-g->speed)*fminf(1,dt*5.3f);
    float at=m->circuit+dt*g->speed;
    // A tap just before the lip should count even if B is up at takeoff.
    m->jump_buffer=in.cancel && !g->hop?.27f:fmaxf(0,m->jump_buffer-dt);
    for(int j=0;j<2;j++) {
        const RailNode *lip=&c->nodes[c->lip[j]];
        if(m->circuit>=lip[1].at)continue;
        if(g->hop || at>=lip->at) {
            if(!g->hop && !in.fast && !m->jump_buffer) {
                // Brake at the lip if the player missed the jump. The
                // main crossing never requires doing the extra course.
                at=lip->at;
                g->speed=0;
            } else {
                if(!g->hop) {
                    g->hop=1;
                    m->jump_buffer=0;
                    g->sfx=SFX_JUMP_OVER_LEDGE;
                }
                g->speed=(lip[1].at-lip->at)/.60f;
                g->hop=fmaxf(0,g->hop-dt/.60f);
                at=lip[1].at-(lip[1].at-lip->at)*g->hop;
                if(!g->hop)g->sound=STEP;
            }
        }
        break;
    }
    if(at>=last->at) {
        g->x=last->x;g->z=last->z;g->speed=0;
        g->dir=-1.5707963f;g->sound=STEP;
        m->circuit=m->pitch=m->y=m->velocity=m->jump_buffer=0;
        return;
    }
    float travel=at-m->circuit;
    m->circuit=at;
    int k=course_segment(c,at);
    const RailNode *p=c->nodes+k;
    float len=p[1].at-p->at;
    float f=(at-p->at)/len;
    g->x=p->x+(p[1].x-p->x)*f;
    g->z=p->z+(p[1].z-p->z)*f;
    float height=p->y+(p[1].y-p->y)*f;
    coast_board(m,m->y-height,travel,dt);
    m->y=height;
    // Lead with the nose but keep the middle of the deck over the rail.
    g->dir=course_yaw(p);
    float grade=(p->y-p[1].y)/len;
    if(k+2<c->count) {
        float turn=course_yaw(p+1)-g->dir;
        if(turn>3.141593f)turn-=6.2831853f;
        if(turn< -3.141593f)turn+=6.2831853f;
        g->dir+=turn*f;
        grade+=((p[1].y-p[2].y)/(p[2].at-p[1].at)-grade)*f*.5f;
    }
    m->pitch=grade;
}
