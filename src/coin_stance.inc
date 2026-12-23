// Gholdengo's compact base rig occupies joints 0..10. Its coin stacks
// follow as four contiguous chains of four, in coin_model.LOCKS order.
enum { COIN_BASE=11, COIN_JOINTS=27 };

static void coin_tint(Actor *actor) {
    Model *m=actor->model;
    if(m->bones!=COIN_JOINTS)return;
    // The reflected gold page needs no UVs. Bake its belt and pouch
    // shadows from the S channel once and leave joint tags untouched.
    for(int pass=0;pass<2;pass++) {
        Batch *b=pass?at(m,m->geometry):actor->prefix;
        for(;b->vertices && b->material==0;b=next_batch(b)) {
            T3DVertPacked *v=(T3DVertPacked *)b->v;
            for(unsigned i=0;i<b->vertices;i++) {
                unsigned depth=t3d_vertbuffer_get_uv(v,i)[0];
                if(!depth || depth>160)continue;
                uint8_t *rgb=t3d_vertbuffer_get_rgba(v,i);
                rgb[0]=255-depth/2;
                rgb[1]=255-depth;
                rgb[2]=255-depth-depth/3;
            }
            data_cache_hit_writeback(v,b->vertices*16);
        }
    }
}

void monsters_coin_wind(float speed) {
    ride_axis.speed=fminf(1.f,fmaxf(0.f,speed));
}

static void coin_joint(int first,int last,int axis,float height_a,float height_b,float angle) {
    int a=(axis+1)%3,b=(axis+2)%3;
    float x=height_a*POSE_ONE,y=height_b*POSE_ONE;
    float c=cosf(angle),s=sinf(angle);
    for(int k=first;k<=last;k++)for(int j=0;j<4;j++) {
        float u=keys[k][a][j]-(j==3?x:0);
        float v=keys[k][b][j]-(j==3?y:0);
        keys[k][a][j]=c*u-s*v+(j==3?x:0);
        keys[k][b][j]=s*u+c*v+(j==3?y:0);
    }
}

// Bind centers of the first and third rings, in packed model units.
// Only these two hinges take wind. The full chains still play their
// authored stagger during idle, attacks, damage and collapse.
static const float coin_bind[4][2][3]={
    {{-.00506f,.80771f,-.01463f},{ .01685f,.90454f,-.03520f}},
    {{-.03151f,.80557f,-.01451f},{-.05341f,.89807f,-.02527f}},
    {{ .02138f,.80985f,-.01476f},{ .08903f,.86955f,-.01208f}},
    {{-.05795f,.80344f,-.01438f},{-.12559f,.86776f,-.00195f}}
};

static inline void coin_anchor(float p[3],int joint,const float bind[3]) {
    for(int j=0;j<3;j++) {
        const int16_t *r=keys[joint][j];
        p[j]=(r[0]*bind[0]+r[1]*bind[1]+r[2]*bind[2]+r[3])*(1.f/POSE_ONE);
    }
}

static void coin_stance(float t) {
    float sway=.061f*sinf(t*4.28f)+.38f*ride_axis.sr;
    coin_joint(3,3,2,.081f,.453f,.54f+sway);
    coin_joint(4,5,2,-.081f,.453f,-.75f+sway);
    // Lead foot and hand point into the swell. Keep the eyes looking
    // along the board while the waist, pouch and feet turn side-on.
    float look=1.10f+.05f*sinf(2.38f*t)-.32f*ride_axis.sr;
    coin_joint(2,2,1,.017f,-.02f,look);
    coin_joint(COIN_BASE,COIN_JOINTS-1,1,.017f,-.02f,look);
    coin_joint(1,5,2,0,.382f,-.084f+sway);
    coin_joint(COIN_BASE,COIN_JOINTS-1,2,0,.382f,-.084f+sway);
    coin_joint(0,COIN_JOINTS-1,1,0,0,-1.22f);

    // The base animation includes the idle wave. Bend each stack around
    // its own moving root, then let the tip catch up a little later.
    float speed=ride_axis.speed;
    for(int i=0;i<4;i++) {
        int first=COIN_BASE+4*i;
        float sign=i&1?-1.f:1.f,wide=i<2?0.f:1.f;
        float phase=t*6.3f+1.4f*i;
        float root[3];
        coin_anchor(root,2,coin_bind[i][0]);
        float twist=sign*(.08f+wide*.07f+speed*(.30f-wide*.215f))+ride_axis.sr;
        float lift=(.08f+.07f*speed)*sinf(phase);
        float tilt=lift-.07f-speed*(.55f-.22f*wide);
        coin_joint(first,first+3,1,root[2],root[0],twist);
        coin_joint(first,first+3,0,root[1],root[2],tilt);
        // The third ring is shared. Flex the remaining two links about
        // that exact animated center so the cap lags as speed changes.
        coin_anchor(root,first+1,coin_bind[i][1]);
        float ripple=(.15f+.12f*speed)*sinf(phase-1.32f);
        coin_joint(first+2,first+3,0,root[1],root[2],ripple-speed*(wide?.025f:.17f));
    }
}
