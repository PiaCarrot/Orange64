// A hooked fish stays in Millsweet. The dock runs far enough up the bank
// for the trainer to step back during the throw and to return for a catch.
static bool on_pond(const Battle *b) {
    return game->area==MILLSWEET && b->environment==BENV_POND && b->fishing;
}

static void pond_pier(void) {
    float z=origin_z+DUEL_STAND_Z;
    float end=origin_x+DUEL_STAND_X+.79f;
    for(int i=0;i<31;i++) {
        float x=end-.43f*i;
        if(!in_frustum(x-.21f,0,z,1.16f,.385f))continue;
        Color c=i%4?0xffe5af:0xeab177;
        tex(8,0,22,46,10,P(x-.43f,0,z-.83f),P(x-.43f,0,z+.83f),
            P(x-.009f,0,z+.83f),P(x-.009f,0,z-.83f),c,shade(c,213));
        box(x-.433f,-.21f,z-.82f,.44f,.193f,1.64f,0x91552d);
        if(!(i%6))for(int j=-1;j<=1;j+=2) {
            float v=z+j*.83f;
            box(x-.22f,-.26f,v-.087f,.19f,.51f,.174f,0x975732);
            box(x-.23f,.24f,v-.097f,.21f,.047f,.194f,0xe5b274);
        }
    }
}

static void pond_banks(void) {
    clearing_init();
    runs=arena_pages=0;
    memset(head,0,sizeof(head));
    // Follow a gently irregular octagon around the battle camera.
    for(int i=0;i<32;i++) {
        int j=i>>2,k=(j+1)&7;
        float x=dx[j]*13.8f,z=dz[j]*13.8f;
        float u=(dx[k]-dx[j])*3.45f,v=(dz[k]-dz[j])*3.45f;
        x+=u*(i&3);z+=v*(i&3);
        if(!arena_prop(origin_x+x,1.12f,origin_z+z,4.97f))continue;
        unsigned h=seed(i,41);
        float a=.86f+.023f*(h&3),b=.86f+.023f*(seed((i+1)&31,41)&3);
        float l=origin_x+x*a,r=origin_x+(x+u)*b;
        float m=origin_z+z*a,n=origin_z+(z+v)*b;
        Pt p=P(l,.038f,m),q=P(r,.038f,n);
        tex(0,32,0,32,16,p,q,P(r-u*.05f,-.17f,n-v*.05f),P(l+u*.05f,-.17f,m+v*.05f),
            0xf9dca2,0x825e48);
        float px=origin_x+x,pz=origin_z+z;
        tex(0,0,0,16,16,P(px,.16f,pz),P(px+u,.16f,pz+v),q,p,0x5f905e,0xa7cd7c);
        // Two low tiers of forest like those behind the fishing dock.
        // A continuous, uneven thicket behind the reeds hides the sea horizon
        // even when the camera swings back towards the pier.
        unsigned next=seed((i+1)&31,41);
        Pt back=P(origin_x+x*1.18f,1.12f+.18f*(h>>3&7),origin_z+z*1.18f);
        Pt far=P(origin_x+(x+u)*1.18f,1.12f+.18f*(next>>3&7),origin_z+(z+v)*1.18f);
        tex(9,32,3,16,17,back,far,P(px+u,.16f,pz+v),P(px,.16f,pz),
            0x9ea991,0x439477);
        float wind=.11f+.095f*(h>>7&7);
        float sx=px+wind*u,sz=pz+wind*v;
        if(in_frustum(sx,1.12f,sz,2.6f,.385f))
            arena_shrub(i,sx,sz,1.35f+.168f*(h>>10&7),0x90af64);
        tuft(l+.29f*u,m+.29f*v,1.22f,.68f+.05f*(h>>14&7),0);
        if((h&3)==2)flowers(.63f*l+.37f*r,.63f*m+.37f*n);
        else if(!(h&1))tuft(l,m,.96f,.53f,0);
    }
    static const int8_t palms[][4]={
        {-11,5,37,6},{-7,11,40,5},{8,10,45,-8},{13,0,33,-6},
        {-7,-10,46,8},{8,-9,38,-7},{-10,-7,34,-5}
    };
    for(unsigned i=0;i<sizeof(palms)/sizeof(*palms);i++) {
        const int8_t *p=palms[i];
        arena_palm(i,origin_x+p[0]+.27f,origin_z+p[1],p[2]*.1f,p[3]*.1f);
    }
    pond_pier();
}
