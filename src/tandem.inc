// The deck, partner and rider use the same bank and pitch. The world
// position is the middle of the board, even when the player changes course.
// One stamped, beveled coin shared by all eighteen pieces on the
// rolling deck. Orient each piece separately so their gold highlights
// break up the two rows. Only their transforms have to move each frame.
enum { MINT_INDICES=8*3+18+4 };
static T3DVertPacked doubloon[11] __attribute__((aligned(16)));
static int16_t mint_strip[MINT_INDICES] __attribute__((aligned(16)));
static void coin_init(void) {
    int n=0;
    put_corner(doubloon,0,P(origin_x,0,origin_z),0xffec72,0,0);
    for(int i=0;i<8;i++) {
        int a=1+2*i;
        float x=origin_x+dx[i],z=origin_z+dz[i];
        put_corner(doubloon,a,P(x,0,z),i<3?0xfff1a3:0xffc32b,0,0);
        put_corner(doubloon,a+1,P(x,-1,z),i<4?0xd47811:0xae5814,0,0);
        mint_strip[n++]=i?0x8000:0;
        mint_strip[n++]=a;
        mint_strip[n++]=i==7?1:a+2;
    }
    for(int i=0;i<=8;i++) {
        int a=1+2*(i&7);
        mint_strip[n++]=a|(i?0:0x8000);
        mint_strip[n++]=a+1;
    }
    for(int i=0;i<4;i++) {
        float u=(i&1)?.44f:-.44f,v=(i&2)?.194f:-.194f;
        put_corner(doubloon,17+i,P(origin_x+u,.095f,origin_z+v),0xc97b11,0,0);
        mint_strip[n++]=(17+i)|(i?0:0x8000);
    }
    assert(n==MINT_INDICES);
    t3d_indexbuffer_convert(mint_strip,n);
    data_cache_hit_writeback(mint_strip,sizeof(mint_strip));
    data_cache_hit_writeback(doubloon,sizeof(doubloon));
}

static void coin_tile(BoardTilt t,float x,float y,float z,float r,float rim,int shift) {
    T3DMat4FP *m=scene_actor_vertices(4);
    t3d_mat4fp_identity(m);
    float c=r*dx[(8-shift)&7],s=r*dz[(8-shift)&7];
    Pt axes[]={deck(t,c,0,s),deck(t,0,rim,0),deck(t,-s,0,c)};
    for(int k=0;k<3;k++) {
        t3d_mat4fp_set_float(m,k,0,axes[k].x-ax);
        t3d_mat4fp_set_float(m,k,1,axes[k].y-ay);
        t3d_mat4fp_set_float(m,k,2,axes[k].z-az);
    }
    Pt p=deck(t,x,y,z);
    t3d_mat4fp_set_pos(m,(float[]){(p.x-origin_x)*SCALE,p.y*SCALE,(p.z-origin_z)*SCALE});
    data_cache_hit_writeback(m,sizeof(*m));
    t3d_matrix_set(m,true);
    t3d_vert_load(doubloon,0,22);
    t3d_tri_draw_strip_and_sync(mint_strip,MINT_INDICES);
}

static void gold_deck(BoardTilt t) {
    // A broad sheet of fused coins curls up in a little stack at each
    // end. The riders share a continuous flat surface between the rolls.
    static const float profile[][3]={
        {-1.92f,.31f,.221f},{-1.81f,.44f,.083f},{-1.58f,.513f,0},
        {1.52f,.533f,0},{1.81f,.447f,.096f},{1.98f,.267f,.304f}
    };
    for(int i=0;i<5;i++) {
        const float *a=profile[i],*b=profile[i+1];
        float l=a[1],r=b[1],h=a[2],k=b[2],u=a[0],v=b[0];
        gradient(deck(t,-l,h,u),deck(t,l,h,u),deck(t,r,k,v),deck(t,-r,k,v),0xffdd5c,0xffbf23);
        quad(deck(t,-l,h-.087f,u),deck(t,l,h-.087f,u),deck(t,r,k-.087f,v),
             deck(t,-r,k-.087f,v),0xde9825);
        for(int j=-1;j<=1;j+=2) {
            gradient(deck(t,l*j,h,u),deck(t,r*j,k,v),deck(t,r*j,k-.087f,v),
                     deck(t,l*j,h-.087f,u),0xffed88,0xb76310);
            quad(deck(t,l*j,h,u),deck(t,r*j,k,v),deck(t,r*j*.884f,k+.01f,v),
                 deck(t,l*j*.884f,h+.01f,u),0xfff394);
        }
    }
    submit();
    t3d_matrix_push_pos(1);
    // Rows of coins, stacked with their edges showing above the rim.
    for(int j=-1;j<=1;j+=2) {
        float end=j==1?1.81f:-1.79f;
        for(int i=-1;i<=1;i++) {
            float x=i*.304f;
            float top=(i?.252f:.331f)+(j<0?-.069f:0);
            coin_tile(t,x,.115f,end,.181f,.164f,2*i+3);
            coin_tile(t,x,top,end,.186f,top-.115f,5+i);
        }
        for(int i=-1;i<=1;i++)coin_tile(t,.24f*j,.027f,.988f*i-.004f,.232f,.027f,2*i+j+4);
    }
    t3d_matrix_pop(1);
    for(int i=0;i<2;i++) {
        float p=clock_s*1.25f+i*.50f;
        p-=floorf(p);
        if(p>.36f)continue;
        float z=i?1.81f:-1.79f,y=.335f,sz=1.f-fabsf(p-.18f)*5.55f;
        float x=i?.24f:-.19f;
        for(int k=0;k<4;k++) {
            int j=k*2;
            float r=(k%2?.20f:.135f)*sz,h=.036f*sz;
            tri(deck(t,x+dx[j]*r,y+dz[j]*r,z),
                deck(t,x-dz[j]*h,y+dx[j]*h,z),deck(t,x+dz[j]*h,y-dx[j]*h,z),0xffffe7);
        }
    }
}

static void partner_deck(BoardTilt t) {
    // A wide, flat nose leaves enough deck for the second set of feet.
    const float x[]={.20f,.51f,.575f,.523f,.36f,.03f};
    const float z[]={-1.48f,-1.22f,.03f,1.01f,1.35f,1.55f};
    const float y[]={.076f,.0f,0,0,.056f,.183f};
    for(int j=-1;j<=1;j+=2) for(int i=0;i<5;i++) {
        int b=i+1;
        float l=x[i]*j,r=x[b]*j;
        quad(deck(t,l,y[i],z[i]),deck(t,r,y[b],z[b]),
             deck(t,r,y[b]-.128f,z[b]),deck(t,l,y[i]-.128f,z[i]),0xffedd2);
        const float stripe[]={0,.135f,.809f,1};
        for(int k=0;k<3;k++) {
            float a=stripe[k],d=stripe[k+1];
            Color c=k==0?0xfff8d8:k==1?0xffbd30:0xf6531b;
            quad(deck(t,l*a,y[i],z[i]),deck(t,r*a,y[b],z[b]),
                 deck(t,r*d,y[b],z[b]),deck(t,l*d,y[i],z[i]),c);
        }
    }
    for(int i=0;i<=5;i+=5)
        quad(deck(t,-x[i],y[i],z[i]),deck(t,x[i],y[i],z[i]),
             deck(t,x[i],y[i]-.128f,z[i]),deck(t,-x[i],y[i]-.128f,z[i]),0xf4481c);
}

static Pt tandem_board(Pt *feet,float dir,bool gold) {
    BoardTilt t=board_tilt(game);
    ax=feet->x;az=feet->z;ay=feet->y;ac=cosf(dir);as=sinf(dir);
    if(gold)gold_deck(t);else partner_deck(t);
    float lift=gold?.046f:.024f;
    *feet=deck(t,0,lift,gold?.702f:.69f);
    Pt stance=deck(t,0,lift,gold?-.841f:-.445f);
    if(game->climb)cascade_spray(.52f);
    else if(game->speed>.1f)for(int j=-1;j<=1;j+=2) {
        float sea=crystal_level(ax,az);
        float foam=game->ride*(.12f+.1f*wave_sin(11*clock_s+1.82f*j)+.35f*fmaxf(0,j*game->bank));
        gradient(local(j*.45f,-.063f,.69f),local(j*.66f,-.074f+foam*.40f,-.19f),
            local(j*(1.0f+foam),sea+.03f-ay,-1.74f),local(j*.44f,sea+.02f-ay,-1.09f),0xf5ffef,0x84dce9);
        tri(local(j*.56f,-.05f,-.12f),local(j*(.69f+foam),.051f+foam,-.51f),
            local(j*(.84f+foam),-.084f,-.9f),0xe6ffff);
    }
    return stance;
}
