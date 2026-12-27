// The field mount shares the reduced rig and ROM pose schedule with battle.
// For each skeleton, select an airborne loop or an extended-wing key. The
// final 27 poses of several PBR rigs are actual flying strides. The older
// Stadium birds sometimes spread their wings only partway into an attack.
// Use that pose as a bind pose without playing the attack or its expression.
// The joint, bone count, contact offset (hundredths of model height) and
// facing basis (signed normalized bytes) refer to the packed field models.
// Paired grips track moving feet separately from the torso orientation.
typedef struct {
    uint16_t species,first;
    uint8_t frames,root,bones,left,right;
    int8_t up,forward,basis[9];
} FlightRig;

static const FlightRig flight_rigs[]={
    {BD_CHARIZARD_MEGA_X,    0, 1, 0,24, 0, 0, 33, 17,{ 127,   0,   0,   0,  93, -87,   0,  87,  93}},
    {BD_CHARIZARD_MEGA_Y,    0, 1, 0,18, 0, 0, 30, 21,{ 127,   0,   0,   0, 103, -75,   0,  75, 103}},
    {BD_PIDGEOT_MEGA,        0, 1, 0,14, 0, 0, 18, 19,{ 127,   0,   0,   0,  65,-109,   0, 109,  65}},
    {BD_AERODACTYL_MEGA,     0, 1, 0,18, 0, 0, 40, 16,{ 127,   0,   0,   0, 108, -66,   0,  66, 108}},
    {BD_DRAGONITE_MEGA,      0, 1, 0,24, 0, 0, 36, 28,{ 127,   0,   0,   0,  70,-106,   0, 106,  70}},
    {BD_SKARMORY_MEGA,       0, 1, 0,14, 0, 0, 44, 16,{ 127,   0,   0,   0, 112, -60,   0,  60, 112}},
    {BD_ALTARIA_MEGA,        0, 1, 0,19, 0, 0, 67, 13,{ 127,   0,   0,   0, 123, -31,   0,  31, 123}},
    {BD_LATIAS_MEGA,         0, 1, 0,13, 0, 0, 56,  0,{ 127,   0,   0,   0, 125, -20,   0,  20, 125}},
    {BD_LATIOS_MEGA,         0, 1, 0,13, 0, 0, 56,  0,{ 127,   0,   0,   0, 125, -20,   0,  20, 125}},
    {BD_CHARIZARD,           0,60, 5,31, 0, 0, 18,  0,{   0,   0, 127,  92, -87,   0,  87,  92,   0}},
    {BD_PIDGEY,             10, 1, 0,46,37,42, -3, -2,{ 127,   0,   0,   0, 126, -15,   0,  15, 126}},
    {BD_PIDGEOTTO,          10, 1, 0,60, 0, 0,  8, -2,{ 127,   0,   0,   0, 124, -25,   0,  25, 124}},
    {BD_PIDGEOT,            10, 1, 0,63, 0, 0,  8, -2,{ 127,   0,   0,   0, 124, -25,   0,  25, 124}},
    {BD_SPEAROW,             0,77, 0,51,38,45, -5,  1,{ 127,  -8,   4,   9, 120, -39,  -2,  39, 121}},
    {BD_FEAROW,             20, 1, 0,45, 0, 0,  6, -3,{ 125,   7,  22,   9,  99, -79, -21,  79,  97}},
    {BD_ZUBAT,               0,30, 0,18, 8,11, -2, -1,{ 127,   0,   0,   0, 102, -76,   0,  76, 102}},
    {BD_GOLBAT,             54, 1, 0,45, 0, 0,-49,  6,{ 127,  -4,   4,   4, 125,  22,  -4, -22, 125}},
    {BD_DODUO,               0,45, 0,45, 0, 0, 16, -5,{ 127,   0,   0,   0, 125, -21,   0,  21, 125}},
    {BD_DODRIO,              0, 1, 0,62, 0, 0, 16, -5,{ 127,   0,   0,   0, 124, -28,   0,  28, 124}},
    {BD_AERODACTYL,          0,38, 0,43, 0, 0,  8, -3,{ 127,   0,   0,   0, 125,  23,   0, -23, 125}},
    {BD_ARTICUNO,            0,60, 0,36, 0, 0, 10, -1,{   0,   0, 127,  97, -82,   0,  82,  97,   0}},
    {BD_ZAPDOS,              0,59, 0,44, 0, 0, 12, -1,{ 127,   0,   0,   0, 123, -33,   0,  33, 123}},
    {BD_MOLTRES,             0,60, 0,33, 0, 0,  9, -1,{   0,   0, 127,  97, -82,   0,  82,  97,   0}},
    {BD_DRAGONITE,           0,59,12,30, 0, 0, 16, -2,{ 127,   0,   0,   0,  74,-103,   0, 103,  74}},
    {BD_HOOTHOOT,          184, 1, 0,32, 0, 0,-19,-10,{ 127,   0,   0,   0, 112, -59,   0,  59, 112}},
    {BD_NOCTOWL,            76, 1, 0,42, 0, 0,-22,  7,{ 127,  -5,  -3,   0,  66,-109,   6, 108,  66}},
    {BD_CROBAT,              0,39, 0,43, 1, 4, -3, -1,{ 127,   0,   0,   0, 123,  30,   0, -30, 123}},
    {BD_TOGETIC,             0,30, 0,31, 4, 8, -3,  1,{ 127,   0,   0,   0, 126,  12,   0, -12, 126}},
    {BD_XATU,               82, 1, 0,32, 0, 0,-31, -6,{ 127,   0,   0,   0, 124, -28,   0,  28, 124}},
    {BD_MURKROW,            46, 1, 0,34, 0, 0,-32, -5,{   0,   0, 127,-123, -32,   0,  32,-123,   0}},
    {BD_DELIBIRD,            0,60, 0,26,22,25, -2,  6,{   0, -49, 117,-126,  14,   6, -15,-117, -48}},
    {BD_SKARMORY,          109, 1, 0,70, 0, 0, 15,  0,{   0,   0, 127,  98, -81,   0,  81,  98,   0}},
    {BD_LUGIA,               0,59, 0,58, 0, 0,  8,  2,{ 127,   0,   0,   0, 120, -43,   0,  43, 120}},
    {BD_HO_OH,               0,39, 0,59, 0, 0,  9,  0,{ 118, -25,  39,  13, 121,  37, -44, -30, 115}},
    {BD_WINGULL,            22, 1, 0, 8, 0, 0, -8,-25,{ 127,   0,   0,   0, 127,   6,   0,  -6, 127}},
    {BD_PELIPPER,          183,27, 0,40, 3, 4, -3,  0,{ 127,   1,  -1,  -1, 115, -54,   1,  54, 115}},
    {BD_VIBRAVA,           258,27, 0,36, 6,14, -1,  0,{ 127,   0,   0,   0, 125,  22,   0, -22, 125}},
    {BD_FLYGON,            182,27, 0,40, 0, 0,  6, -6,{ 124,  -5, -25, -24,  23,-123,   9, 125,  22}},
    {BD_SWABLU,            182,27, 0,54, 9,18, -3,  0,{ 127,  -9,   3,   9, 116, -50,   0,  50, 117}},
    {BD_ALTARIA,           183,27, 0,54, 0, 0, 10,  4,{ 127,   6,  -8, -10, 106, -70,   4,  70, 106}},
    {BD_TROPIUS,           203,27, 0,40, 0, 0,  8,-18,{ 127,   8,  -2,  -7, 106, -69,  -3,  69, 107}},
    {BD_LATIAS,              0,59, 0,31, 0, 0, 13,-11,{ 127,   0,   0,   0, 123, -30,   0,  30, 123}},
    {BD_LATIOS,              0,59, 0,35, 0, 0, 12,-11,{ 127,   0,   0,   0, 123, -30,   0,  30, 123}},
    {BD_HONCHKROW,           0, 1, 0,40, 0, 0,-35,  2,{ 127,   0,   0,   0, 127,   0,   0,   0, 127}},
    {BD_CHATOT,            227,27, 0,54, 5,31, -2,  0,{ 126, -19,   4,  19, 125,  -9,  -2,   9, 127}},
    {BD_TOGEKISS,            0,100, 0,40, 0, 0, 18,-10,{ 127,   0,   0,   0, 127,   0,   0,   0, 127}},
    {BD_PIKIPEK,             0,68, 0,18,15,17, -1, -3,{ 127,   0,   0,   0, 127,   0,   0,   0, 127}},
    {BD_TRUMBEAK,            0,68, 0,18,15,17, -2, -4,{ 127,   0,   0,   0, 127,   0,   0,   0, 127}},
    {BD_TOUCANNON,           0,78, 0,18,13,15, -1,  0,{ 127,   0,   0,   0, 127,   0,   0,   0, 127}},
    {BD_FLAPPLE,             0,70, 0,19, 0, 0,-14, -8,{ 127,   0,   0,   0, 127,   0,   0,   0, 127}},
    {BD_MEW,                 0,69, 0,32,15,20, -1,  2,{ 127,   0,   0,   0, 124,  26,   0, -26, 124}},
    {BD_ARTICUNO_GALAR,      0,78, 0,20, 0, 0, 20,  3,{ 127,   0,   0,   0, 110, -64,   0,  64, 110}},
    {BD_ZAPDOS_GALAR,        0,70, 0,12, 0, 0, 58, 12,{ 127,   0,   0,   0, 116, -52,   0,  52, 116}},
    {BD_MOLTRES_GALAR,       0,78, 0,18, 0, 0, 19, -1,{ 127,   0,   0,   0, 122, -35,   0,  35, 122}},
};

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize("Os")
#endif

static const FlightRig *flight_rig(const Actor *a) {
    if (!ride_axis.flying || !ride_axis.on || a!=active+2 || a->storage!=FIELD_RIG || a->action)
        return NULL;
    unsigned id=a->species==BD_DRAGONITE_PARTNER?BD_DRAGONITE:a->species;
    const Model *m=a->model;
    for(unsigned i=0;i<sizeof flight_rigs/sizeof flight_rigs[0];i++) {
        const FlightRig *r=flight_rigs+i;
        if (r->species==id && r->bones==m->bones && r->first+r->frames<=m->frames+m->action_frames)
            return r;
    }
    return NULL;
}

// Remove the original circling path, bob and bank from the mount's trunk.
// Align its back (or the center of the grips) to Orange, then allow the
// normal shared banking transform to rotate both about the same position.
// Use two orthogonalized axes so squash and stretch stay in the rig.
static void flight_basis(float v[3]) {
    float s=1.f/sqrtf(fmaxf(1.e-8f,v[0]*v[0]+v[1]*v[1]+v[2]*v[2]));
    v[0]*=s;v[1]*=s;v[2]*=s;
}

static void flight_cross(float *v,const float *a,const float *b) {
    v[0]=a[1]*b[2]-a[2]*b[1];
    v[1]=a[2]*b[0]-a[0]*b[2];
    v[2]=a[0]*b[1]-a[1]*b[0];
}

static void pose_lock(const FlightRig *r,float anchor_y,float anchor_z) {
    float axis[3][3],rot[3][3],origin[3];
    for(int i=0;i<3;i++) {
        const int16_t *q=keys[r->root][i];
        origin[i]=r->left?.5f*(keys[r->left][i][3]+keys[r->right][i][3]):q[3];
        axis[0][i]=q[0];axis[1][i]=q[1];
    }
    flight_basis(axis[0]);
    flight_cross(axis[2],axis[0],axis[1]);
    flight_basis(axis[2]);
    flight_cross(axis[1],axis[2],axis[0]);
    for(int i=0;i<3;i++) {
        const int8_t *row=r->basis+3*i;
        for(int j=0;j<3;j++)
            rot[i][j]=(row[0]*axis[0][j]+row[1]*axis[1][j]+row[2]*axis[2][j])*(1.f/127);
    }
    float y=POSE_ONE*(anchor_y-.01f*r->up);
    float z=POSE_ONE*(anchor_z-.01f*r->forward);
    for(int k=0;k<r->bones;k++) {
        int16_t (*q)[4]=keys[k];
        for(int col=0;col<4;col++) {
            float a=q[0][col],b=q[1][col],c=q[2][col];
            if(col==3) {a-=origin[0];b-=origin[1];c-=origin[2];}
            q[0][col]=rot[0][0]*a+rot[0][1]*b+rot[0][2]*c;
            q[1][col]=rot[1][0]*a+rot[1][1]*b+rot[1][2]*c+(col==3?y:0.f);
            q[2][col]=rot[2][0]*a+rot[2][1]*b+rot[2][2]*c+(col==3?z:0.f);
        }
    }
}

static void flight_turn(int first,int count,int axis,float angle) {
    Hinge h={first,count,{0,0,0}};
    hinge(&h,axis,angle);
}

// The bank's ground idle puts Magikarp on its side. In water, use
// the straight part of the stroke with the backbone held horizontal.
// Joint 17 carries the paired fins and the last seven joints of the
// spine. Delaying the tail beat keeps the nose close to the lure.
static void jump_swim(float seconds,float pull) {
    static const FlightRig fish={.bones=36,.basis={0,0,127, 0,-127,0, 127,0,0}};
    float t=seconds*7.4f;
    pose_lock(&fish,.48f+.026f*sinf(1.6f*t),.02f);
    flight_turn(0,36,2,-.084f*cosf(t)+pull*.22f*sinf(t*3));
    flight_turn(0,36,0,.016f-.056f*sinf(t)-pull*.31f);
    flight_turn(0,36,1,.078f*sinf(t));
    flight_turn(17,17,1,-.258f*sinf(t-.41f));
    flight_turn(27,7,1,.09f-.376f*sinf(t-1.f));
    flight_turn(7,5,0,.19f*cosf(t-.21f));
    flight_turn(12,5,0,.19f*cosf(t+.21f));
    // Gently cup the pectoral fins below the patterned flanks. The
    // two fins in this key start at different angles to the backbone.
    float sweep=.23f*cosf(t);
    flight_turn(1,3,1,.36f+sweep);
    flight_turn(4,3,1,.18f-sweep);
    float fan=-.69f+.16f*sinf(t+.29f);
    flight_turn(1,3,0,fan);
    flight_turn(4,3,0,fan-.13f);
}

// The Pidgeot family tucks its fan almost against the body during the
// hovering idle. Draw out the fan from the shoulder before twisting it.
static void flight_reach(int first,int count,float stretch) {
    float base=keys[first][0][3];
    for(int j=first;j<first+count;j++) {
        for(int k=0;k<3;k++)keys[j][0][k]*=stretch;
        keys[j][0][3]=base+stretch*(keys[j][0][3]-base);
    }
}

// Each of the two chains starts at a hip and includes every toe. Advance
// one thigh while the other drives down. The hocks fold during recovery,
// then the feet extend and flick back on the power stroke.
static void flight_kick(bool three,float t,float speed) {
    int n=three?9:11;
    float swing=sinf(t),lag=cosf(t);
    for(int i=0;i<2;i++) {
        int hip=(three?10:23)+n*i;
        float recovery=fmaxf(0.f,lag);
        flight_turn(hip,n,0,-.12f-(.71f+.27f*speed)*swing);
        flight_turn(hip+1,n-1,0,.21f+.93f*recovery+.18f*swing);
        flight_turn(hip+2,n-2,0,.36f-.38f*swing-.17f*lag);
        swing=-swing;lag=-lag;
    }
    if(!three) {
        flight_turn(1,11,0,.14f+.024f*swing);
        flight_turn(12,11,0,.14f-.024f*swing);
    } else {
        flight_turn(28,34,0,.18f+.035f*cosf(2*t));
        flight_turn(29,11,0,.052f*swing);
        flight_turn(51,11,0,-.052f*swing);
    }
}

static void flight_dragons(bool dragon,float t,float scale) {
    float beat=sinf(t)*scale,tip=sinf(t-.74f)*scale;
    // The folded ground pose points the tail skyward after pitching the
    // chest forward. Trail it behind the rider, flame socket included.
    flight_turn(1,4,0,(dragon?-.97f:-.42f)+.07f*tip);
    flight_turn(dragon?25:12,5,0,(dragon?-.74f:-.33f)+.034f*beat);
    for(int s=-1;s<=1;s+=2) {
        int leg=(dragon?5:25)+(s>0?3:0);
        flight_turn(leg,3,0,dragon?.06f:.245f);
        flight_turn(leg+2,1,0,.38f);
        int wing=dragon?(s>0?16:13):(s>0?22:18);
        if(dragon)flight_reach(wing,3,1.33f);
        else flight_turn(s<0?6:9,3,0,.42f);
        flight_turn(wing,3,2,s*((dragon?-.84f:-.46f)+(dragon?.65f:.47f)*beat));
        flight_turn(wing+1,2,2,s*.22f*tip);
        flight_turn(wing+2,1,2,s*(dragon?.06f:.36f)+s*.19f*tip);
    }
}

// The flight mesh shares joint zero with the breast, so tilt bird and
// wings together about the toes. Keep the glider bar steady under load.
static void crow_flight(float seconds) {
    static const Hinge perch={0,40,{0,-2867,164}};
    float beat=sinf(seconds*(6.2831853f/1.64f)-.78f);
    hinge(&perch,0,.38f+.052f*beat);
    flight_turn(2,1,0,-.10f+.12f*beat);
}

// Mega rigs use model-space bind positions. Fold them *before* the
// per-species bank so the hinges remain in the original skinning frame.
// The long crests trail to one side of the rider instead of across her.
static void mega_flight(const FlightRig *r,float t,float speed) {
    float phase=t*(r->species==BD_PIDGEOT_MEGA?10.32f:7.43f);
    float beat=sinf(phase)*(1-.59f*speed),tip=sinf(phase-.85f);
    for(int side=0;side<2;side++) {
        int s=side?-1:1;
        switch(r->species) {
        case BD_CHARIZARD_MEGA_X:case BD_CHARIZARD_MEGA_Y: {
            bool blue=r->species==BD_CHARIZARD_MEGA_X;
            const Hinge *h=blue?call_502:call_503;
            hinge(h+4+side,2,s*(-.39f+.61f*beat));
            hinge(h+4+side,1,s*(.12f+.15f*speed-.06f*tip));
            hinge(h+6+side,0,.48f);
            if(side)break;
            hinge(h+1,0,-.34f+.024f*beat);
            hinge(h+2,0,-.34f);
            Hinge tail={blue?21:11,3,{0,blue?1290:2200,blue?-1610:-640}};
            hinge(&tail,0,(blue?-.66f:-.92f)+.073f*tip);
            hinge(&tail,1,.39f+.12f*sinf(t*3.42f));
            break;
        }
        case BD_PIDGEOT_MEGA: {
            Hinge wing={side?9:7,2,{s*702,2340,68}};
            hinge(&wing,2,s*(-1.04f+.25f*beat));
            hinge(&wing,1,s*(.28f+.55f*beat+.09f*speed));
            if(side)break;
            Hinge head={2,5,{0,2770,695}},plume={5,2,{0,3490,-945}};
            hinge(&head,0,-.78f+.051f*beat);
            hinge(&plume,1,.62f+.094f*tip);
            hinge(&plume,0,-.27f+.085f*sinf(t*5.7f));
            break;
        }
        case BD_AERODACTYL_MEGA: {
            Hinge wing={side?8:5,3,{s*567,3702,426}};
            hinge(&wing,2,s*(-.21f+.49f*beat));
            hinge(&wing,1,s*(.32f+.27f*beat));
            if(!side) {
                Hinge head={2,3,{0,3670,1447}};
                hinge(&head,0,-.46f+.04f*tip);
            }
            break;
        }
        case BD_DRAGONITE_MEGA: {
            Hinge plume={side?9:5,4,{s*506,6812,288}};
            hinge(&plume,2,s*(.32f+.57f*beat));
            hinge(&plume,1,s*(.35f+.23f*beat));
            if(side)break;
            Hinge head={2,11,{0,5289,506}},tail={21,3,{0,1702,-1660}};
            hinge(&head,0,-.73f+.034f*beat);
            hinge(&tail,1,1.26f+.078f*tip);
            hinge(&tail,0,-1.14f+.095f*beat);
            break;
        }
        case BD_SKARMORY_MEGA: {
            // Part of the steel fan shares the keel. Keep its span rigid.
            if(!side) {
                Hinge neck={2,3,{0,3332,684}};
                hinge(&neck,0,-.42f+.044f*beat);
            }
            break;
        }
        case BD_ALTARIA_MEGA: {
            Hinge wing={side?8:5,3,{s*774,1956,-42}};
            hinge(&wing,2,s*(.19f+.58f*beat));
            break;
        }
        default:break; // The Eon pair glide on fixed wings.
        }
    }
}

static void flight_pose(const FlightRig *r,float height,float seconds) {
    if(r->species>=BD_FIRST_MEGA_POKEMON)mega_flight(r,seconds,ride_axis.speed);
    pose_lock(r,ride_axis.height/height,ride_axis.forward/height);
    float speed=ride_axis.speed;
    if(r->species==BD_DODUO || r->species==BD_DODRIO) {
        flight_kick(r->species==BD_DODRIO,seconds*15.f,speed);
        return;
    }
    float a=1-.28f*speed;
    if(r->species==BD_CHARIZARD || r->species==BD_DRAGONITE) {
        bool dragon=r->species==BD_DRAGONITE;
        flight_dragons(dragon,seconds*(dragon?11.2f:7.8f),a);
        return;
    }
    float t=seconds*(r->species==BD_PIDGEY?18.3f:10.35f);
    float beat=sinf(t)*a,tip=sinf(t-.67f)*a;
    if(r->species==BD_HONCHKROW) {crow_flight(seconds);return;}
    for(int s=-1;s<=1;s+=2) {
        switch(r->species) {
            case BD_PIDGEY:case BD_PIDGEOT:case BD_PIDGEOTTO: {
                int root=(r->species==BD_PIDGEOT?29:r->species==BD_PIDGEY?12:26)+(s<0?11:0);
                flight_reach(root,11,r->species==BD_PIDGEY?1.26f:1.72f);
                flight_turn(root,11,2,s*(-.30f+.64f*beat));
                flight_turn(root+3,8,2,s*.18f*tip);
                break;
            }
            case BD_FEAROW:
                flight_turn(s>0?23:11,12,2,s*(.5f*beat+.16f*tip));
                break;
            case BD_ZAPDOS_GALAR: {
                Hinge thigh={s>0?8:10,2,{s*860,3694,235}};
                Hinge foot={s>0?9:11,1,{s*860,2347,433}};
                hinge(&thigh,0,.29f+s*.61f*beat);
                hinge(&foot,0,.16f+s*.4f*tip);
                break;
            }
            case BD_LUGIA:
                flight_turn(s<0?1:6,5,0,.81f);
                flight_turn(s<0?4:9,2,0,.45f-.08f*tip);
                break;
            case BD_ARTICUNO:case BD_MOLTRES: {
                int root=s<0?1:r->species==BD_ARTICUNO?4:18;
                int leg=r->species==BD_ARTICUNO?(s<0?14:22):(s<0?4:21);
                flight_turn(leg,r->species==BD_ARTICUNO?8:7,0,.68f+.09f*tip);
                flight_turn(root,3,2,s*(-.20f+.38f*beat));
                flight_turn(root+2,1,2,s*.19f*tip);
                break;
            }
            case BD_ARTICUNO_GALAR:case BD_MOLTRES_GALAR: {
                int hip=(r->species==BD_ARTICUNO_GALAR?10:11)+(s>0?2:0);
                // The packed frame origins are at ground level. Rotate
                // about the thigh sockets so they stay attached.
                Hinge leg=r->species==BD_ARTICUNO_GALAR?
                    (Hinge){hip,2,{s*303,1307,-189}}:(Hinge){hip,2,{s*303,1177,-36}};
                hinge(&leg,0,(r->species==BD_ARTICUNO_GALAR?.55f:1.14f)+.06f*tip);
                break;
            }
            case BD_WINGULL:
                flight_turn(s>0?1:3,2,2,s*.42f*beat);
                flight_turn(s>0?2:4,1,2,s*.23f*tip);
                break;
            case BD_GOLBAT:
                flight_turn(s>0?26:36,6,2,s*(-.58f+.6f*beat));
                break;
            case BD_HOOTHOOT:
                flight_reach(s>0?30:28,2,1.84f);
                flight_turn(s>0?30:28,2,2,s*(-.18f+.78f*beat));
                break;
            case BD_NOCTOWL:
                flight_turn(s>0?21:11,10,2,s*(-.24f+.60f*beat));
                flight_turn(s>0?23:13,6,2,s*.19f*tip);
                break;
            case BD_XATU:
                flight_turn(s>0?26:20,3,2,s*(-.53f+.68f*beat));
                flight_turn(s>0?28:22,1,2,s*.23f*tip);
                break;
            case BD_MURKROW:
                flight_turn(s>0?11:9,2,2,s*(-.19f+.66f*beat));
                break;
            case BD_DELIBIRD:
                flight_turn(s>0?11:8,3,2,s*(.58f+.63f*beat));
                break;
            case BD_SKARMORY:
                for(int n=0;n<4;n++)flight_turn((s>0?28:22)+12*n,6,2,s*(.49f*beat+.08f*tip));
                break;
            default:return;
        }
    }
    if(r->species==BD_MURKROW)flight_turn(13,9,0,1.05f+.06f*beat);
    if(r->species==BD_FEAROW)flight_turn(3,8,0,-.57f+.054f*beat);
    if(r->species==BD_PIDGEY)flight_turn(3,9,0,-.58f+.042f*beat);
    if(r->species==BD_PIDGEOT || r->species==BD_PIDGEOTTO) {
        flight_turn(r->species==BD_PIDGEOT?61:58,2,0,-1.25f+.084f*tip);
        int count=r->species==BD_PIDGEOT?27:24;
        flight_turn(2,count,0,-.71f+.03f*beat);
        // Sweep the long crest past Orange's shoulder on a downbeat.
        flight_turn(5,count-3,0,-.62f+.045f*beat);
        flight_turn(5,count-3,1,.53f+.07f*tip);
    }
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
