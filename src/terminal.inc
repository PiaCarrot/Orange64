// Passenger hall on the Route 49 headland. No GBC room exists here.
// The deck, windows and counter reuse the resident island texture pages.
static void moored_blimp(float time) {
    // The steel rail separates the public floor from the dock. The gondola
    // and tail stay behind it even at the closest conversation angle.
    if(!room_visible(9,.75f,1.66f,5.82f))return;
    const float y=2.21f+.044f*sinf(time*1.7f),z=room_z(.664f);
    static const struct {float x,r;uint8_t light;} rings[]={
        {5.19f,.04f,166},{5.34f,.59f,197},{5.89f,1.05f,229},
        {6.80f,1.274f,253},{8.16f,1.31f,251},{9.78f,1.192f,237},
        {10.95f,.91f,218},{11.91f,.49f,199},{12.82f,.055f,145}
    };
    static const float up[]={1,.809f,.309f,.13f,-.154f,-.5f,-.866f,-1,-.707f,0,.707f,1};
    static const float side[]={0,.588f,.951f,.99f,.988f,.866f,.5f,0,-.707f,-1,-.707f,0};
    static const Color fabric[]={0xffc962,0xff8a30,0xffedb6,0x276395,0xfff1bf,0xdcb47e,0x916d60,
                                 0x876757,0xc99169,0xe57233,0xffad4c};
    for(int i=1;i<(int)(sizeof(rings)/sizeof(*rings));i++) {
        const float a=room_x(rings[i-1].x),b=room_x(rings[i].x);
        const float r=rings[i-1].r,s=rings[i].r;
        Pt l=P(a,y+r,z),h=P(b,y+s,z);
        for(int j=1;j<=11;j++) {
            Pt m=P(a,y+up[j]*r,z+side[j]*r),n=P(b,y+up[j]*s,z+side[j]*s);
            Color c=fabric[j-1];
            if(i==1 || i==8)c=0x384669;
            gradient(l,m,n,h,shade(c,rings[i-1].light),shade(c,rings[i].light));
            l=m;h=n;
        }
    }
    // A sun with swept brass wings over the blue band.
    const float center=room_x(8.16f),rim=z+1.333f;
    for(int k=-1;k<=1;k+=2) {
        float l=center+k*.367f;
        tri(P(l,y+.075f,rim),P(l+k*.911f,y+.13f,rim-.068f),P(l,y-.046f,rim),0xffc648);
        tri(P(l,y-.051f,rim),P(l+k*.705f,y-.041f,rim-.052f),P(l,y-.117f,rim),0xffed8e);
    }
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Pt a=P(center+dx[i]*.423f,y+dz[i]*.423f,rim);
        Pt b=P(center+dx[j]*.423f,y+dz[j]*.423f,rim);
        Pt c=P(center+dx[j]*.304f,y+dz[j]*.304f,rim+.023f);
        Pt d=P(center+dx[i]*.304f,y+dz[i]*.304f,rim+.023f);
        quad(a,b,c,d,0x204069);
        tri(c,d,P(center,y,rim+.066f),dz[i]>0?0xffe971:0xffae28);
    }
    // Tether the prow and tail to the mooring bollards.
    for(int i=0;i<2;i++) {
        float l=room_x(i?12.82f:5.19f),b=room_x(i?13.1f:4.86f);
        float h=i?y-.019f:y;
        quad(P(l-.03f,h,z),P(l+.03f,h,z),P(b+.03f,.045f,z+.18f),P(b-.03f,.045f,z+.18f),0x4b3e47);
        cuboid(i?13.1f:4.86f,.785f,0,.184f,.23f,.413f,0xdf772a);
    }
    // Swept horizontal and vertical fins.
    for(int k=-1;k<=1;k+=2) {
        Pt a=P(room_x(11.35f),y,z),b=P(room_x(12.34f),y+k*1.22f,z);
        Pt c=P(room_x(12.94f),y+k*1.22f,z),d=P(room_x(12.56f),y,z);
        gradient(a,b,c,d,0xe4552e,0xf59c3f);
        quad(a,P(b.x,y,z+k*1.24f),P(c.x,y,z+k*1.42f),d,0xfb7228);
    }
    float h=y-1.902f;
    cuboid(7.526f,.76f,h,1.84f,.893f,.68f,0x33476b);
    cuboid(7.51f,.76f,h+.025f,1.94f,.912f,.144f,0xff984a);
    for(int i=0;i<5;i++)
        wall(room_x(6.683f+.342f*i),h+.239f,room_z(1.225f),.358f,.286f,0x9eecf1);
    cuboid(7.54f,.76f,h+.571f,1.95f,.94f,.091f,0xfbc666);
    // A pair of ground chocks and the idling fan. A small lamp blinks
    // through the cabin glazing even on a night visit.
    for(int k=-1;k<=1;k+=2)cuboid(7.48f+.64f*k,.81f,0,.219f,.78f,.352f,0x45445b);
    cuboid(8.97f,.79f,h+.235f,.77f,.613f,.39f,0xbb672a);
    float u=room_x(9.26f),v=room_z(1.236f);
    for(int i=0;i<3;i++) {
        float t=time*3.5f+i*2.0943951f,a=cosf(t),b=sinf(t),q=h+.446f;
        tri(P(u,q,v),P(u+.459f*a+.071f*b,q+.459f*b-.071f*a,v),
            P(u+.358f*a-.105f*b,q+.358f*b+.105f*a,v),0x33425a);
    }
    wall(u-.067f,h+.39f,v+.028f,.134f,.134f,0xffcd65);
    wall(room_x(6.735f),h+.309f,room_z(1.239f),.154f,.103f,
         fmodf(time,2)<.27f?0xff5936:0x822e30);
}
#pragma GCC push_options
#pragma GCC optimize ("Os")
// A shared rail carries individual moulded seats. The cushions finish
// at the same height as the seated actors' pelvis in both waiting rooms.
static void transit_seats(float x,float z,int n,Color vinyl) {
    if(!room_visible(x,z,.54f,.71f*n+.58f))return;
    float back=z-.369f;
    cuboid(x,z-.046f,.266f,n-.196f,.229f,.092f,0x39495e);
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*(n*.5f-.354f);
        cuboid(u,z-.043f,.016f,.191f,.606f,.059f,0x3d526a);
        cuboid(u,z-.044f,.074f,.114f,.45f,.213f,0x87a2b0);
    }
    for(int i=0;i<n;i++) {
        float t=x+i-(n-1)*.5f;
        fitted(t,z-.032f,.341f,.874f,.588f,.104f,.094f,vinyl);
        fitted(t,back,.386f,.874f,.147f,.493f,.064f,vinyl);
        fitted(t,back,.833f,.877f,.153f,.071f,.058f,0xb3dbdb);
    }
    for(int i=0;i<=n;i++) {
        float t=x+(i-n*.5f)*.982f;
        cuboid(t,z-.208f,.318f,.072f,.076f,.299f,0x405470);
        cuboid(t,z-.077f,.578f,.085f,.447f,.07f,0xffdf9e);
    }
}

static void terminal_luggage(float x,float z,float y,Color c,bool stacked) {
    if(!room_visible(x,z,y+.38f,.89f))return;
    if(y==0)island_spot(x,z,.571f,.41f,0x755845);
    fitted(x,z,y+.018f,.792f,.589f,.586f,.116f,c);
    for(int i=-1;i<=1;i+=2) {
        float u=x+i*.231f;
        cuboid(u,z,y+.051f,.072f,.61f,.574f,0xf6bb66);
        cuboid(u,z+.321f,y+.207f,.122f,.049f,.143f,0x744333);
        wall(room_x(u-.035f),y+.266f,room_z(z+.358f),.094f,.067f,0xffdf84);
    }
    if(stacked)return;
    // A real opening under the leather grip and a paper destination tag.
    for(int i=-1;i<=1;i+=2)cuboid(x+i*.128f,z,y+.59f,.059f,.079f,.157f,0x532c2e);
    cuboid(x,z,y+.713f,.286f,.086f,.061f,0x542c29);
    cuboid(x-.067f,z+.299f,y+.313f,.161f,.037f,.208f,0xfff3c6);
    wall(room_x(x-.128f),y+.364f,room_z(z+.334f),.153f,.048f,0xd25f43);
}

static void ticket_register(void) {
    // Cash drawer and raised receipt printer on the original till cell.
    fitted(1.231f,2,1.023f,.882f,.722f,.221f,.078f,0x465772);
    fitted(1.229f,1.896f,1.225f,.816f,.458f,.519f,.059f,0x8797a7);
    panel_face(IT_IS_TILL,1.229f,2.142f,1.273f,.713f,.402f);
    lab_keys(1.231f,2.236f,1.247f,.692f);
    cuboid(1.323f,1.811f,1.729f,.343f,.081f,.047f,0x283c59);
    cuboid(1.323f,1.81f,1.771f,.245f,.038f,.179f,0xfff2bf);
    wall(room_x(1.073f),1.09f,room_z(2.377f),.42f,.072f,0xffc667);
    // Brass desk bell with a dark rubber foot.
    crock(3.079f,2.13f,1.023f,.206f,.065f,.956f,1,0x343451,0x373442);
    crock(3.079f,2.13f,1.081f,.172f,.159f,1,.369f,0xe79732,0xffedab);
    cuboid(3.079f,2.13f,1.239f,.065f,.069f,.065f,0xffd575);
}
#pragma GCC pop_options
static void hangar_terminal(float time) {
    const Color beam=0x364b73;
    island_shell(ROOM_HANGAR,IT_IS_LINK_TILE,IT_IS_STEEL,0,0,14,8,beam);
    if(room_visible(9,1,2,6.26f)) {
        floor_rect(room_x(4.52f),.014f,room_z(-.363f),8.928f*CELL,2.8f*CELL,0x778798);
        vista(9,-.483f,.084f,9.07f,3.789f,6);
        disc(room_x(8.77f),.034f,room_z(.81f),4.88f,1.238f,0x4f5f74);
        moored_blimp(time);
        for(int k=0;k<=6;k++)cuboid(4.52f+k*1.48f,2.16f,0,.096f,.117f,1.05f,beam);
        cuboid(8.96f,2.157f,.941f,9,.14f,.115f,0xf5b644);
        cuboid(8.96f,2.157f,.39f,9,.084f,.071f,0xc5d3db);
        cuboid(8.96f,2.235f,.018f,9,.281f,.069f,0x2e4163);
        for(int i=0;i<18;i++)
            floor_rect(room_x(4.54f+.497f*i),.108f,room_z(2.147f),.322f,.239f,0xfad35d);
        cuboid(7.9f,2.214f,.53f,.812f,.103f,.362f,0xce8e34);
        wall(room_x(7.6f),.649f,room_z(2.281f),.788f,.111f,0x704029);
    }
    if(room_visible(2,1,1.52f,3.93f)) {
        // Ticket window and a mechanical arrivals board.
        cuboid(2.03f,-.282f,1.913f,3.958f,.18f,1.467f,beam);
        for(int i=0;i<3;i++) {
            float y=2.031f+.41f*i;
            wall(room_x(.21f),y,room_z(-.167f),4.673f,.325f,0x203241);
            for(int j=0;j<4;j++) {
                float x=room_x(.47f+j*.658f);
                wall(x,y+.109f,room_z(-.146f),.268f+.09f*((j+i)%3),.087f,0xffe094);
            }
            wall(room_x(3.32f),y+.079f,room_z(-.147f),.488f,.166f,i==2?0xff7a49:0x81e3ba);
        }
        fitted(2.52f,2,.012f,3.931f,.918f,.116f,.09f,0x2e3954);
        fitted(2.52f,2,.12f,3.876f,.831f,.741f,.109f,beam);
        cuboid(2.52f,2.422f,.401f,3.704f,.067f,.112f,0xf39a46);
        fitted(2.52f,2,.835f,3.958f,.972f,.163f,.105f,0xffe6b6);
        top_tile(IT_IS_KOA,2.52f,2,1.017f,3.778f,.824f,0xffdfac);
        ticket_register();
        island_ledger(3.89f,2.098f,1.028f);
        houseplant(0,2);
    }
    // Separate the check-in queue and service lane with contrasting
    // floor stripes. The two short mats mark the exits.
    for(int i=0;i<2;i++) {
        const float edge=i?room_x(9.483f):room_x(3.47f);
        floor_rect(edge,.018f,room_z(3.475f),.083f,CELL*3.049f,i?0xbc6046:0x556f8b);
        for(int k=0;k<5;k++)
            floor_rect(edge+(i?.088f:-.317f),.018f,room_z(3.48f+k*.65f),.313f,.082f,i?0xd08354:0x7591ac);
    }
    float left=room_x(3.77f),rear=room_z(4.215f);
    floor_rect(left,.015f,rear,4.94f*CELL,1.69f*CELL,0x3f617f);
    for(int i=0;i<2;i++)floor_rect(left,.024f,rear+(.091f+i*1.459f)*CELL,4.94f*CELL,.061f,0xe9c188);
    transit_seats(5.5f,5,4,0x42a6ac);
    terminal_luggage(8,5,0,0xd8513a,false);
    terminal_luggage(12,5,0,0x954839,false);
    terminal_luggage(13,5,0,0x477993,true);
    terminal_luggage(12.83f,5,.625f,0xe3993a,false);
    fixture(IT_IS_TERMINAL,13,3,.85f,.678f,1.628f,beam);
    island_carpet(2.5f,7,true);
    island_carpet(10.5f,7,false);
}
