// The two Navel stations share NavelCableStation.ablk. The view through
// the gantry looks uphill from the lower station and out to sea at the top.
static void station_peak(float x,float z,float y,float w,float h,Color c,bool snow) {
    Pt peak=P(x,y+h,z);
    Pt left=P(x-w,y,z),right=P(x+w,y,z),fold=P(x-w*.22f,y,z+.16f);
    tri(left,peak,fold,shade(c,189));
    tri(fold,peak,right,c);
    if(!snow)return;
    peak.z+=.031f;
    Pt a=P(x-w*.32f,y+.68f*h,z+.033f),b=P(x+w*.29f,y+.71f*h,z+.033f);
    Pt tip=P(x-w*.087f,y+.55f*h,z+.102f);
    tri(a,peak,tip,0xc4dbe8);tri(tip,peak,b,0xfff8ed);
}

static void station_window(bool upper,int period) {
    if(!room_visible(6,0,2.14f,9.42f))return;
    static const Color top[]={0x80b8dd,0x5398e1,0x172751,0x9b6590};
    static const Color rim[]={0xffedd1,0xdff9ff,0x627da7,0xffbe7c};
    float x=room_x(-.5f),r=room_x(12.5f),z=room_z(-.31f);
    gradient(P(x,5.55f,z),P(r,5.55f,z),P(r,.22f,z),P(x,.22f,z),top[period],rim[period]);
    // Two ridgelines sit behind the window posts. The foreground snow
    // stays below the sill at the upper station, opening up the horizon.
    for(int i=0;i<5;i++) {
        float u=room_x(.76f+i*2.637f);
        float h=upper?.67f+.38f*(i&1):2.11f+1.05f*(i&1);
        station_peak(u,z+.23f+i*.047f,1.51f,2.15f,h,
                     color_mix(0x6894b9,rim[period],88),!upper);
    }
    for(int i=0;i<6;i++) {
        float u=room_x(.36f+i*2.249f);
        station_peak(u,z+.67f+i*.054f,.705f,1.67f,1.26f+.43f*((i+1)%3),
                     color_mix(upper?0x446991:0x36695e,top[period],61),upper);
    }
    if(upper) {
        float v=z+.58f;
        gradient(P(x,1.65f,v),P(r,1.65f,v),P(r,.42f,v),P(x,.42f,v),
                 color_mix(rim[period],0x379fd2,106),0x286695);
    }
    // Three steel uprights at the original sheave positions.
    cuboid(6,.53f,0,13,.26f,.94f,0x40566c);
    cuboid(6,.58f,.91f,13,.35f,.122f,0xd8e4e7);
    cuboid(6,.54f,5.10f,13,.42f,.44f,0x384e68);
    for(int i=0;i<5;i++) {
        float u=i==0?-.42f:i==4?12.42f:1+5*(i-1);
        cuboid(u,.57f,0,.23f,.38f,5.41f,0x495e72);
        cuboid(u,.775f,1.02f,.104f,.067f,4.28f,0xb3c2d3);
    }
    for(int s=-1;s<=1;s+=2) {
        float u=6+2.5f*s;
        cuboid(u,.86f,4.88f,2.936f,.168f,.205f,0x182f45);
        wall(room_x(u-1.31f),4.91f,room_z(.97f),2.62f*CELL,.105f,0xfff2bb);
    }
}

static void station_glass(float x,float z,float y,float w,float h) {
    float u=room_x(x-w*.5f),r=room_x(x+w*.5f),v=room_z(z);
    gradient(P(u,y+h,v),P(r,y+h,v),P(r,y,v),P(u,y,v),0xc5edff,0x4e80a9);
    v+=.016f;
    quad(P(r-.16f,y+h,v),P(r-.062f,y+h,v),P(u+.148f,y,v),P(u+.058f,y,v),0xe1faff);
}

static void station_car(float doors,bool upper) {
    if(!room_visible(6,2.39f,2.26f,3.95f))return;
    // The passenger entrance is a real opening. The two leaves slide in
    // front of the side panels as the attendant steps aside at (5,4).
    cuboid(6,2.34f,0,2.86f,2.14f,.154f,0x273143);
    cuboid(6,1.43f,.13f,2.79f,.16f,2.64f,0x38233b);
    cuboid(6,1.795f,.16f,2.62f,.59f,.362f,0x8d486d);
    cuboid(6,1.684f,.50f,2.62f,.168f,.695f,0xa96282);
    fitted(6,2.36f,2.65f,3.014f,2.267f,.207f,.215f,0xffb3c2);
    fitted(6,2.36f,2.844f,2.769f,2.024f,.144f,.187f,0xb74c71);
    for(int s=-1;s<=1;s+=2) {
        fitted(6+s*.826f,2.36f,2.973f,.581f,1.287f,.096f,.107f,0x621e4a);
        for(int i=0;i<4;i++)
            cuboid(6+s*.826f,1.919f+i*.296f,3.052f,.431f,.138f,.074f,0xe992aa);
    }
    cuboid(6,2.36f,2.961f,.202f,.232f,1.186f,0x2a374d);
    cuboid(6,2.36f,3.68f,1.58f,.49f,.395f,0xa7b8c7);
    for(int s=-1;s<=1;s+=2) {
        float x=6+1.36f*s;
        cuboid(x,2.347f,.14f,.164f,2.08f,2.55f,0xa05174);
        float u=room_x(x+.088f*s);
        gradient(P(u,2.535f,room_z(1.581f)),P(u,2.535f,room_z(3.17f)),
                 P(u,1.212f,room_z(3.17f)),P(u,1.212f,room_z(1.581f)),0xb8dff9,0x446683);
        x=6+1.016f*s;
        cuboid(x,3.212f,.136f,.821f,.334f,2.536f,0xb87399);
        cuboid(x,3.386f,1.042f,.815f,.024f,1.547f,0x402e47);
        station_glass(x,3.416f,1.135f,.648f,1.341f);
        x=6+s*(.304f+doors*.573f);
        cuboid(x,3.447f,.135f,.591f,.084f,2.487f,0x824462);
        front_tile(IT_IS_STEEL,x,3.499f,.196f,.536f,.741f,0xf28bae);
        station_glass(x,3.504f,1.032f,.462f,1.406f);
        cuboid(x-.207f*s,3.516f,.783f,.09f,.067f,.306f,0xffe7a4);
        // The two wheels sit directly on the bright haul rope.
        float a=room_x(6+.485f*s),v=room_z(2.63f);
        for(int j=0;j<8;j++) {
            int k=(j+1)&7;
            tri(P(a+dx[j]*.326f,4.11f+dz[j]*.326f,v),
                P(a+dx[k]*.326f,4.11f+dz[k]*.326f,v),P(a,4.11f,v+.084f),0x243145);
        }
        wall(a-.109f,4.001f,v+.09f,.218f,.218f,0xeeb65a);
        cuboid(6+1.017f*s,3.401f,.477f,.768f,.043f,.158f,0xffdd92);
        cuboid(6+1.269f*s,3.446f,.183f,.174f,.063f,.123f,0x472940);
    }
    // Opposite destinations are legible without a text billboard.
    float x=room_x(6),v=room_z(3.54f),h=upper?-.158f:.158f;
    cuboid(6,3.434f,2.567f,.82f,.158f,.404f,0x1d334a);
    for(int i=-1;i<=1;i+=2)
        tri(P(x,2.755f+h,v),P(x+i*.278f,2.755f-h*.54f,v),P(x,2.755f,v),0xffda69);
}

static void station_gate(int s,bool ready,float time) {
    float x=6+3.5f*s;
    if(!room_visible(x,5.46f,1.26f,4.29f))return;
    // Servicing trench and guardrail follow the solid quadrants on either
    // side of the center walkway, including the landing's extra width.
    cuboid(6+4*s,5.017f,0,4.932f,2.967f,.136f,0x263345);
    for(int i=0;i<10;i++) {
        float t=6+s*(1.83f+.484f*i);
        cuboid(t,5,.134f,.242f,2.86f,.044f,0x586c80);
    }
    x=6+4.013f*s;
    cuboid(x,6.34f,.05f,4.925f,.166f,.279f,0x637687);
    cuboid(x,6.262f,.96f,4.97f,.154f,.118f,0xd6e2e8);
    cuboid(x,6.262f,.594f,4.97f,.097f,.084f,0x748494);
    for(int i=0;i<5;i++) {
        float t=6+s*(1.64f+1.174f*i);
        cuboid(t,6.259f,.211f,.115f,.117f,.79f,0x4d5c71);
    }
    float u=6+1.529f*s;
    cuboid(u,4.91f,.949f,.126f,2.71f,.129f,0xe6c65f);
    cuboid(u,3.687f,.079f,.154f,.154f,.972f,0x374c65);
    // One turnstile on either side of tile (6,6). Keep the attendant's
    // entire route open, including the final turn beside the car door.
    x=6+s;
    fitted(x,5.496f,.018f,.842f,1.764f,.146f,.111f,0x33455e);
    fitted(x,5.496f,.154f,.791f,1.688f,.742f,.142f,0x6e829c);
    fitted(x,5.496f,.861f,.868f,1.842f,.131f,.124f,0xd3e4e7);
    cuboid(x,5.376f,.987f,.228f,1.476f,.049f,0x314362);
    // Recessed ticket return and the surface-mounted entry validator.
    cuboid(x,6.351f,.302f,.491f,.091f,.251f,0x253a57);
    wall(room_x(x-.155f),.403f,room_z(6.414f),.394f,.061f,0xf7c261);
    fitted(x,5.996f,1.017f,.567f,.537f,.153f,.092f,0x24354b);
    Color led=ready?0x60f5a4:fmodf(time,1.38f)<.95f?0xffb13f:0xb96626;
    fitted(x,5.968f,1.168f,.412f,.238f,.042f,.061f,led);
    wall(room_x(x-.243f),.749f,room_z(6.358f),.62f,.113f,led);
}

static void navel_station(int room,float time,const Adventure *a) {
    bool upper=room==ROOM_NAVEL_UPPER;
    bool ready=(a->islands.east&EAST_DANNY_GYM)!=0;
    const StoryActor *hero=&a->story.hero;
    float doors=ready?ease(6.41f-hero->z,.05f,1.33f):0;
    station_window(upper,island_period(&game->clock));
    for(int s=-1;s<=1;s+=2)island_side(IT_IS_STEEL,6+6.5f*s,.48f,11.5f,s,0x365273);
    // The last column of the 14 by 12 source is blank. The wall and
    // service cabinet sit at its inner edge, beyond the last floor tile.
    floor_rect(room_x(-.5f),0,room_z(.47f),13*CELL,6.03f*CELL,0x8d9baa);
    wall(room_x(-.5f),-.302f,room_z(11.5f),13*CELL,.302f,0x35465b);
    for(int z=7;z<12;z++)for(int x=0;x<=12;x++)
        if(room_visible(x,z,0,1.082f))
            top_tile(IT_IS_LINK_TILE,x,z,0,1,1,(x+z)&1?0xaddcfc:0x9bcaed);
    for(int z=5;z<=6;z++)top_tile(IT_IS_LINK_TILE,6,z,.012f,1,1,0xa0c4e1);
    floor_rect(room_x(-.5f),.014f,room_z(3.36f),13*CELL,.243f,0xf0ca52);
    floor_rect(room_x(4.51f),.016f,room_z(3.574f),2.98f*CELL,.133f,0x454554);
    for(int k=0;k<8;k++)floor_rect(room_x(4.593f+.37f*k),.027f,room_z(3.574f),.216f,.133f,0xf9d669);
    cuboid(6,2.36f,3.765f,13,.127f,.107f,0x343e52);
    cuboid(6,2.36f,4.33f,13,.078f,.072f,0x60738a);
    station_car(doors,upper);
    for(int i=-1;i<=1;i+=2)station_gate(i,ready,time);
    for(int x=0;x<2;x++)for(int z=0;z<2;z++)transit_seats(.5f+3*x,8+2*z,2,0x68a9bd);
    if(room_visible(12,8,1,2.675f)) {
        cuboid(12,8,0,.934f,2.956f,1.784f,0x51687f);
        cuboid(12,8,1.783f,.954f,2.983f,.143f,0xbacdd5);
        panel_face(IT_IS_TERMINAL,12,9.493f,.49f,.857f,1.126f);
        for(int i=0;i<4;i++)cuboid(11.517f,7+.637f*i,.981f,.033f,.439f,.476f,0x243e56);
    }
    island_carpet(6.5f,11,false);
}
