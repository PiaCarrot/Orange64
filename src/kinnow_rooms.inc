// Kinnow's specialty stores use the island atlas. Distances on the shop
// floor are in tiles. The small hardware on each deck is in actor units.
typedef struct {float x,y,z;bool hanging;} DeckMount;
static Pt deck_point(DeckMount p,float along,float across,float lift) {
    if(p.hanging)return P(p.x+across,p.y+along,p.z+lift);
    return P(p.x+along,p.y+lift,p.z+across);
}
static void deck_band(DeckMount p,float a,float b,float half,float y,Color tone) {
    quad(deck_point(p,a,-half,y),deck_point(p,a,half,y),
         deck_point(p,b,half,y),deck_point(p,b,-half,y),tone);
}
static void board_truck(DeckMount p,float u) {
    deck_band(p,u-.192f,u+.192f,.144f,.017f,0x37455b);
    deck_band(p,u-.142f,u+.142f,.096f,.026f,0xaac6ce);
    // The wheels stand proud of the truck. Even from the shop entrance
    // all four light tyres should break the outline of the deck.
    if(p.hanging)box(p.x-.34f,p.y+u-.042f,p.z+.028f,.681f,.084f,.125f,0x8895b2);
    else box(p.x+u-.044f,p.y+.036f,p.z-.34f,.088f,.107f,.68f,0x8796ac);
    for(int sign=-1;sign<=1;sign+=2) {
        float edge=.421f*sign;
        if(count+16>BATCH)submit();
        int first=count;
        for(int i=0;i<8;i++) {
            float a=u+.139f*dx[i],y=.146f+.139f*dz[i];
            Color c=shade(0xffe3a3,i<4?255:172);
            vertex(deck_point(p,a,edge,y),c);
            vertex(deck_point(p,a,.253f*sign,y),shade(c,222));
        }
        for(int i=0;i<8;i++) {
            int a=first+2*i,b=first+2*((i+1)&7);
            face(a,b,b+1);face(a,b+1,a+1);
            if(i>0 && i<7)face(first,a,b);
        }
        edge+=.009f*sign;
        quad(deck_point(p,u-.043f,edge,.102f),deck_point(p,u+.043f,edge,.102f),
             deck_point(p,u+.043f,edge,.188f),deck_point(p,u-.043f,edge,.188f),0x425072);
    }
}

static void shop_skateboard(float x,float z,float y,bool hanging,Color tone) {
    if(!room_visible(x,z,y,1.41f))return;
    DeckMount p={room_x(x),y,room_z(z),hanging};
    // Steam-bent maple ends, with a contrasting laminate along each rim.
    static const float profile[][3]={
        {-1.18f,.125f,-.133f},{-1.063f,.277f,-.089f},{-.839f,.303f,0},
        {.839f,.303f,0},{1.063f,.277f,-.089f},{1.18f,.125f,-.133f}};
    if(count+24>BATCH)submit();
    int first=count;
    for(int i=0;i<6;i++) {
        float u=profile[i][0],r=profile[i][1],h=profile[i][2];
        Color coat=i==1 || i==4?color_mix(tone,0xffffcf,91):tone;
        for(int side=-1;side<=1;side+=2) {
            vertex(deck_point(p,u,r*side,h),side<0?coat:shade(coat,222));
            vertex(deck_point(p,u,r*side,h-.069f),side<0?0xe3b677:0x9a633d);
        }
        int k=first+4*i;
        if(i) {
            face(k-4,k-2,k);face(k,k-2,k+2);
            face(k-4,k,k+1);face(k-4,k+1,k-3);
            face(k-2,k+2,k+3);face(k-2,k+3,k-1);
        }
        if(!i || i==5) {face(k,k+1,k+2);face(k+1,k+2,k+3);}
    }
    for(int side=-1;side<=1;side+=2) {
        board_truck(p,.728f*side);
        deck_band(p,.388f*side,.448f*side,.303f,.012f,0xfff2bb);
    }
    // A two-tone sun at the centre of the deck.
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        tri(deck_point(p,0,0,.018f),deck_point(p,.223f*dx[i],.223f*dz[i],.018f),
            deck_point(p,.223f*dx[j],.223f*dz[j],.018f),i<4?0xffee99:0xf7843f);
    }
}

static void skate_rack(void) {
    // Echo the deck's sunset over two long pinstripes behind the till.
    float u=room_x(.47f),v=room_z(.468f);
    wall(u,1.108f,v,CELL*3.06f,1.063f,0x173451);
    wall(u,1.171f,v+.012f,CELL*3.06f,.131f,0x16acae);
    wall(u,1.348f,v+.012f,CELL*3.06f,.069f,0x8ee0cc);
    for(int s=-1;s<=1;s+=2) {
        float x=room_x(2+s*.912f);
        for(int i=0;i<4;i++)
            tri(P(x,1.515f,v+.029f),P(x+.486f*dx[i],1.515f+.486f*dz[i],v+.029f),
                P(x+.486f*dx[i+1],1.515f+.486f*dz[i+1],v+.029f),i<2?0xffbb38:0xff6850);
        wall(x-.567f,1.595f,v+.045f,1.134f,.058f,0x173451);
    }
    const Color enamel[]={0x13c1c4,0xed5b62,0xfdd323,0x9166ee};
    // Four independent mounting bays. The recessed blue backboard and
    // horizontal hanging rails stay behind the trucks and rounded tails.
    cuboid(7,.788f,0,4.924f,.65f,3.121f,0x243f65);
    cuboid(7,1,.008f,4.968f,.946f,.322f,0x244661);
    cuboid(7,1,.296f,4.978f,.947f,.088f,0xe49f56);
    cuboid(7,.958f,3.01f,5,.873f,.177f,0x167f8c);
    cuboid(7,1.354f,2.99f,4.83f,.117f,.092f,0xffde83);
    for(int j=-1;j<=1;j++)
        cuboid(7,1.12f,1.61f+.712f*j,4.982f,.071f,.058f,0x67869b);
    for(int i=0;i<4;i++) {
        float x=5.194f+1.205f*i;
        shop_skateboard(x,1.298f,1.672f,true,enamel[i]);
        wall(room_x(x-.176f),.116f,room_z(1.488f),.35f*CELL,.109f,enamel[i]);
    }
    // At the low bench the board is upside down for a wheel change.
    fitted(7,4,.008f,2.98f,.993f,.106f,.119f,0x243752);
    fitted(7,4,.102f,2.852f,.914f,.473f,.085f,0x207e87);
    fitted(7,4,.566f,2.982f,.983f,.142f,.104f,0xf9b75b);
    for(int side=-1;side<=1;side+=2)cuboid(7+.48f*side,4,.704f,.163f,.44f,.243f,0x523e3d);
    shop_skateboard(7,4,1.006f,false,0xff7427);
    for(int i=0;i<3;i++)crock(8.219f,4.024f,.704f+.094f*i,.182f,.096f,.94f,.94f,
                               enamel[i],i==2?0x344762:0xffd381);
    for(int i=-2;i<=2;i++)wall(room_x(6.813f+i*.492f),.323f,room_z(4.464f),
                              .377f*CELL,.116f,i&1?0xffe5a7:0x6fe6d2);
}

static void letter_face(float x,float z,float y,float w,Color paper) {
    float u=room_x(x),v=room_z(z),r=w*CELL*.5f,h=w*.809f;
    wall(u-r,y,v,r*2,h,paper);
    tri(P(u-r,y+h,v+.013f),P(u+r,y+h,v+.013f),
        P(u,y+.223f*h,v+.013f),shade(paper,163));
    tri(P(u-r,y+h,v+.026f),P(u+r,y+h,v+.026f),
        P(u,y+.398f*h,v+.026f),color_mix(paper,0xfff2bf,128));
    wall(u+.55f*r,y+.632f*h,v+.039f,.317f*r,.265f*h,0xe25447);
}
static void mail_cubbies(void) {
    const Color papers[]={0xffc55c,0xbce8ff,0xffac9e,0xe8f9c6,0xffecd6};
    cuboid(2,.795f,0,4.998f,.687f,2.677f,0x774837);
    cuboid(2,1.033f,.024f,4.997f,.838f,.545f,0x9f5842);
    cuboid(2,.926f,2.677f,4.998f,.918f,.136f,0xffc472);
    // Three rows of letter slots with brass tabs at the lip.
    for(int j=0;j<4;j++)cuboid(2,1.218f,.529f+j*.708f,4.958f,.444f,.088f,0xdda15b);
    for(int i=0;i<6;i++)cuboid(-.394f+.958f*i,1.249f,.562f,.096f,.364f,2.078f,0xb87037);
    for(int i=0;i<5;i++)for(int j=0;j<3;j++) {
        float x=.085f+.958f*i,y=.609f+.708f*j;
        if(!room_visible(x,1,y,.936f))continue;
        wall(room_x(x-.389f),y,room_z(1.158f),.777f*CELL,.614f,0x583535);
        if((i+3*j)%4)letter_face(x,1.351f,y+.014f,.591f,papers[(i+2*j)%5]);
        wall(room_x(x-.126f),y-.083f,room_z(1.46f),.252f*CELL,.071f,0xffe798);
    }
    for(int j=0;j<5;j++) {
        float x=.094f+j*.952f;
        cuboid(x,1.461f,.091f,.846f,.064f,.366f,0xd18448);
        cuboid(x,1.503f,.273f,.236f,.074f,.063f,0xffc875);
    }
    // Stationery samples face the entrance. Keep the display below a
    // seated customer's eye line so the far aisle stays readable.
    fitted(2,4,.008f,2.924f,.961f,.109f,.081f,0x6d4037);
    cuboid(2,4,.099f,2.791f,.867f,.546f,0xc48451);
    fitted(2,4,.623f,2.978f,.953f,.116f,.094f,0xffde9b);
    for(int i=0;i<3;i++) {
        float x=1.054f+i*.946f;
        letter_face(x,4.454f,.149f,.526f,papers[4-i]);
        cuboid(x,3.912f,.73f,.86f,.579f,.388f,0x884e35);
        letter_face(x,4.225f,.744f,.668f,papers[i]);
        cuboid(x,4.284f,.727f,.879f,.084f,.092f,0x995632);
    }
}

static void mail_writing(void) {
    island_bench(6.5f,6,1.978f,.968f);
    for(int i=0;i<2;i++)island_seat(6+i,5,0x41a4a0);
    island_ledger(6.069f,5.982f,.91f);
    cuboid(6.934f,6.071f,.91f,.608f,.454f,.041f,0xffedc7);
    for(int i=0;i<2;i++)
        floor_rect(room_x(6.782f),.959f,room_z(5.97f+i*.081f),.342f,.034f,0x426683);
    crock(7.258f,5.787f,.91f,.128f,.178f,.724f,.575f,0x225283,0x253858);
    float u=room_x(7.258f),v=room_z(5.787f);
    tri(P(u,1.079f,v),P(u+.03f,1.425f,v),P(u+.286f,1.685f,v),0x458cad);
    tri(P(u,1.079f,v),P(u+.286f,1.685f,v),P(u+.219f,1.298f,v),0xfadcb6);
    // Fluted pillar box with a projecting cap and a winged mail slot.
    island_spot(9,5,.627f,.552f,0x744136);
    crock(9,5,.03f,.541f,.193f,.881f,.909f,0x76283b,0x913947);
    crock(9,5,.184f,.442f,1.165f,1,1,0xe64642,0xb5283a);
    crock(9,5,1.314f,.518f,.151f,1,.876f,0xc72f34,0xf95a44);
    gem(room_x(9),1.458f,room_z(5),.458f,.221f,.451f,0xff6543);
    wall(room_x(8.78f),.934f,room_z(5.332f),.44f*CELL,.194f,0xfac257);
    wall(room_x(8.833f),.984f,room_z(5.355f),.334f*CELL,.091f,0x541e39);
    letter_face(9,5.334f,.435f,.312f,0xffe6b7);
    for(int j=0;j<2;j++)wall(room_x(9.22f),1.098f-j*.073f,room_z(5.336f),
                             .194f-j*.072f,.049f,0xffd476);
}

static void kinnow_shop(int room) {
    bool mail=room==ROOM_KINNOW_MAIL;
    float x=mail?7:2;
    Color trim=mail?0xa83639:0x117d85,edge=mail?0xffc376:0xff9944;
    island_shell(room,mail?IT_IS_PARQUET:IT_IS_DECK,mail?IT_IS_TIMBER:IT_IS_STEEL,
                 0,0,10,8,trim);
    island_carpet(mail?3.5f:4.5f,7,!mail);
    side_print(mail?-1:1,IT_IS_NAV_CHART,3.098f,1.764f,1.778f,1.16f);
    for(int i=0;i<2;i++) {
        float end=x+(i?2:-2);
        // A column of storage lockers closes each side of the desk.
        fixture(mail?IT_IS_BOOKS:IT_IS_MARKET_STOCK,end,1,.938f,.955f,2.064f,trim);
        fitted(end,2,0,.976f,.989f,.984f,.096f,trim);
        fitted(end,2,.976f,.986f,.985f,.139f,.103f,edge);
        if(i==(mail?1:0))indoor_flowers(end,2,1.116f,edge);
        else {
            for(int j=0;j<3;j++)cuboid(end,2,1.114f+.166f*j,.63f,.638f,.157f,
                                      j==1?0xffca67:0xef8157);
            cuboid(end,2,1.58f,.111f,.661f,.065f,0xf6ecd2);
        }
        potted_palm(i?9:0,7,trim);
    }
    island_counter(x,2,3,.956f,trim);
    wall(room_x(x-1.481f),.223f,room_z(2.496f),2.96f*CELL,.082f,edge);
    cuboid(x-.926f,1.963f,1,.626f,.518f,.137f,0x415978);
    top_tile(IT_IS_TILL,x-.926f,1.979f,1.15f,.603f,.494f,0xffffff);
    cuboid(x-.926f,1.726f,1.136f,.56f,.125f,.276f,0x355370);
    wall(room_x(x-1.16f),1.206f,room_z(1.805f),.46f*CELL,.11f,0x85ffff);
    float back=.571f;
    wall_clock(x,back,3.057f,trim);
    for(int s=-1;s<=1;s+=2) {
        cuboid(x+s*1.02f,back,2.967f,1.111f,.093f,.211f,trim);
        wall(room_x(x+s*1.02f-.488f),3.02f,room_z(back+.057f),.976f*CELL,.091f,edge);
    }
    if(mail) {
        letter_face(x,2.503f,.329f,.525f,0xfff7e6);
        mail_cubbies();
        mail_writing();
    } else {
        for(int i=0;i<10;i++)for(int j=0;j<2;j++)
            wall(room_x(.531f+i*.294f),.354f+j*.201f,room_z(2.501f),.294f*CELL,.201f,
                 (i+j)&1?0xffefba:0x183254);
        skate_rack();
    }
}

static void kinnow_market(void) {
    // The original city lot is a full aisle wider than the island Marts.
    island_shell(ROOM_KINNOW_MART,IT_IS_MARKET_TILE,IT_IS_STEEL,0,0,12,8,0x207d99);
    side_print(-1,IT_IS_NAV_CHART,2.873f,1.587f,1.974f,1.203f);
    island_carpet(3.5f,7,true);
    mart_coldcase();
    mart_checkout();
    mart_supplies(4.5f,ROOM_KINNOW_MART,false);
    mart_supplies(7.5f,ROOM_KINNOW_MART,true);
    for(int x=0;x<12;x+=11)potted_palm(x,7,0x2094a1);
    if(!room_visible(10.5f,3,1.168f,4.17f))return;
    mart_shelf(10,2);
    panel_face(IT_IS_NAV_CHART,10.5f,.541f,2.393f,1.612f,1.154f);
    mart_display(10.5f,0xb57123,false);
    for(int i=0;i<3;i++) {
        float x=9.962f+.538f*i;
        if(room_visible(x,4.087f,1.287f,.556f)) {
            fitted(x,4.087f,1.076f,.449f,.615f,.341f,.043f,0xc27639);
            cuboid(x,4.087f,1.405f,.111f,.62f,.031f,0xffdfa3);
            wall(room_x(x-.057f),1.091f,room_z(4.408f),.114f*CELL,.336f,0xffde9c);
            floor_rect(room_x(x-.186f),1.433f,room_z(4.087f),.121f,.184f,0xffefa7);
            wall(room_x(x+.092f),1.255f,room_z(4.407f),.108f,.102f,0xffe1a9);
        }
        if(room_visible(x,4.952f,.895f,.405f))
            mart_jar(x,4.952f,.697f,i==1?0x4487bf:0x1a948b,0xffc943,false);
    }
}
