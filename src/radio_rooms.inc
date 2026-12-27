// The broadcast studio and lower levels use a shared set of metal panels.
// Positions are in movement cells so the service panels, computer banks
// and spiral maze stay aligned to their original interaction tiles.
static bool radio_room(int r) {
    return r>=ROOM_RADIO_B1 && r<=ROOM_RADIO_LOBBY;
}
static void room_pickup(const Story *s,int object,int x,int z,float y,uint16_t item) {
    if((s->props&(1u<<object)) && room_visible(x,z,y+.26f,.43f)) {
        disc(room_x(x),y+.034f,room_z(z),.237f,.174f,0x403346);
        pickup_model(room_x(x),y+.262f,room_z(z),.96f,item);
    }
}
static void radio_terminal(float x,float z,float y) {
    cuboid(x,z-.164f,y,.539f,.344f,.136f,0x343b58);
    lab_display(x,z+.084f,y+.12f,.776f,.607f,0x6c8099,0x7bffad);
    lab_keys(x,z+.263f,y+.027f,.681f);
}
static void on_air(float x,float z,float y,float w) {
    fitted(x,z,y,w+.089f,.252f,w*.578f,.075f,0x25233c);
    panel_face(IT_RF_ON_AIR,x,z+.146f,y+.041f,w,w*.529f);
    for(int j=-1;j<=1;j+=2)
        cuboid(x+j*(w*.5f+.079f),z+.013f,y+.154f,.104f,.159f,w*.407f,0xff724c);
}

// One console for two operators. The platter turns under the pickup
// arm. Adjacent channel faders each ride in a separate recessed slot.
static void mixing_desk(void) {
    if(!room_visible(5.5f,6,1.39f,2.84f))return;
    fitted(5.5f,6,1.005f,3.935f,.887f,.124f,.067f,0x344057);
    for(int i=0;i<2;i++)radio_terminal(4+3*i,6,1.134f);
    float x=room_x(5.021f),z=room_z(6);
    disc(x,1.153f,z,.482f,.485f,0xb1c2bd);
    disc(x,1.184f,z,.412f,.42f,0x171934);
    disc(x,1.211f,z,.173f,.172f,0xfd694e);
    float a=clock_s*1.76f;
    disc(x+.246f*cosf(a),1.211f,z+.246f*sinf(a),.048f,.044f,0xffe694);
    cuboid(5.341f,5.936f,1.201f,.063f,.574f,.061f,0xc7d7df);
    cuboid(5.278f,6.16f,1.19f,.155f,.131f,.095f,0xe7b663);
    for(int j=0;j<5;j++) {
        float u=5.586f+j*.176f;
        floor_rect(room_x(u)-.038f,1.158f,room_z(5.825f),.076f,.64f,0x191b2c);
        cuboid(u,5.934f+.103f*((j*3)%4),1.163f,.144f,.092f,.079f,j?0xdedfd2:0xf57947);
        cuboid(u,5.704f,1.14f,.118f,.097f,.086f,j<3?0x81ebbc:0xe6ab52);
    }
}
// Hexagonal tank. The apparatus in the tower and Quackenpoker's blue
// incubator use the same profile with a cutaway on the camera side.
static void sample_tank(float x,float z,float t,bool radio,Color signal) {
    Color rim=radio?0x7fffa7:0x76ebff;
    Color base=radio?0x55576d:0x809cbd;
    crock(x,z,0,1.055f,.546f,.91f,.95f,base,rim);
    crock(x,z,.541f,.901f,.118f,1,1,rim,shade(rim,212));
    if(radio)front_tile(IT_RF_GLASS,x,z-.543f,.576f,1.221f,1.985f,rim);
    else {
        float a=room_x(x),b=room_z(z-.544f);
        gradient(P(a-.805f,2.534f,b),P(a+.805f,2.534f,b),
                 P(a+.805f,.57f,b),P(a-.805f,.57f,b),0x246590,0x60e5e6);
    }
    for(int i=-1;i<=1;i+=2) {
        float u=x+i*.634f;
        cuboid(u,z-.073f,.554f,.102f,.125f,1.861f,base);
        for(int j=0;j<2;j++)cuboid(u,z-.073f,.568f+j*1.65f,.147f,.177f,.177f,0x354861);
        cuboid(u,z-.002f,.553f,.051f,.042f,1.857f,rim);
        for(int j=0;j<3;j++) {
            float e=t*.492f+j*.39f+i*.084f;
            float y=.68f+1.69f*(e-floorf(e));
            gem(room_x(x+i*.461f+.071f*sinf(e*13)),y,room_z(z-.135f),.059f,.091f,.054f,0xf3ffff);
        }
    }
    crock(x,z-.215f,2.337f,.972f,.091f,.911f,1,rim,base);
    crock(x,z-.215f,2.419f,.998f,.141f,1,.824f,base,rim);
    crock(x,z-.215f,2.568f,.729f,.292f,1,.417f,shade(rim,198),0xe7ffff);
    cuboid(x,z+.701f,.112f,.513f,.105f,.346f,0x263047);
    cuboid(x,z+.768f,.207f,.38f,.043f,.161f,signal);
}
static void broadcast_lobby(unsigned layout) {
    // The alcove at the back and the employee aisle next to the
    // reception desk are both reachable from the left.
    island_shell(ROOM_RADIO_LOBBY,IT_RF_DECK,IT_RF_WALL,0,2,12,10,0x56637c);
    for(int i=0;i<=3;i++)fixture(i%3?IT_RF_RACK:IT_RF_SPEAKER,i,2,.968f,.76f,1.776f,0x545068);
    cuboid(5.5f,3.462f,0,4,3.995f,2.576f,0x53677c);
    for(int i=4;i<=6;i+=2)panel_face(IT_RF_WALL,i+.5f,5.484f,0,2,2.568f);
    on_air(5.5f,5.524f,1.397f,1.88f);
    island_counter(5.5f,6,3.962f,.899f,0x62768b);
    mixing_desk();
    island_counter(2,5.5f,.992f,4.028f,0xc53850);
    island_counter(5,8,6.974f,.979f,0xc53850);
    radio_terminal(2,8,1.02f);
    island_ledger(5,8,1.035f);
    for(int j=4;j<12;j+=2)houseplant(0,j+.49f);
    houseplant(5,10.54f);
    cuboid(9.5f,2.987f,0,4,3,2.342f,0x5c6a7e);
    for(int x=8;x<=10;x+=2)panel_face(IT_RF_WALL,x+.5f,4.508f,0,2,2.34f);
    cuboid(10.5f,7,0,2,5,1.423f,0x526077);
    cuboid(9,7.418f,0,1,3.856f,.71f,0x596c81);
    fixture(IT_RF_RACK,9,6.01f,.844f,.774f,1.316f,0x566b84);
    fixture(IT_RF_SPEAKER,9,8.453f,.845f,.874f,1.496f,0x293446);
    // Physical switch with a telltale, readable from the service path.
    bool open=layout&RADIO_STAIRS;
    cuboid(9,7,.711f,.765f,.774f,.301f,0x344557);
    crock(9,7,1.021f,.281f,open?.065f:.222f,1,1,0xe5ac3a,open?0x70ffbd:0xff4b31);
    if(open) {
        top_tile(IT_RF_STEPS,11,10,.028f,1,1,0xffffff);
        for(int i=-1;i<=1;i+=2)cuboid(11+.44f*i,10,.029f,.083f,.956f,.131f,0xffab3c);
    }
    cuboid(open?10:10.5f,10,0,open?1:2,1,.831f,0x536980);
    for(int i=0;i<2;i++) {
        panel_face(IT_RF_RAIL,10.5f,9.523f,.866f*i,2,.836f);
        top_tile(IT_RF_DUCT,10.5f,5.851f+i*2.353f,1.442f,1.949f,2.345f,0xa4acbf);
        top_tile(IT_RF_DUCT,4.5f+i*2,4.457f,2.604f,2,2,0xb9c8de);
    }
    // Raised stripe and radio badge on the visitor-facing counter.
    cuboid(5,8.512f,.197f,6.902f,.055f,.08f,0xf9694f);
    panel_face(IT_RF_MARK,5,8.531f,.246f,.454f,.518f);
    // Wood cheeks, brushed escutcheon and a visitor bell on the worktop.
    for(int i=-1;i<=1;i+=2)
        fitted(5+3.428f*i,8,1.002f,.127f,.943f,.09f,.041f,0x9a4747);
    crock(6.71f,8,1.015f,.231f,.084f,1,.938f,0x493040,0x3f3342);
    crock(6.71f,8,1.09f,.211f,.148f,1,.474f,0xf5b657,0xffedaf);
    cuboid(6.71f,8,1.238f,.081f,.076f,.075f,0xd4973c);
    island_carpet(2.5f,11,false);
}
static void radio_pedestal(float x,float z) {
    cuboid(x,z,0,.888f,.859f,.469f,0x282636);
    cuboid(x,z,.416f,.948f,.928f,.111f,0x7d7492);
    crock(x,z,.537f,.42f,.853f,1.12f,.82f,0x474663,0x494b67);
    crock(x,z,1.372f,.456f,.466f,.611f,.48f,0x716a83,0x373951);
    for(int i=-1;i<=1;i+=2) {
        float u=room_x(x+i*.204f);
        gem(u,1.706f,room_z(z),.137f,.462f,.196f,0x534d69);
        gem(room_x(x+i*.11f),1.57f,room_z(z+.274f),.061f,.073f,.038f,0xffdb82);
    }
    gem(room_x(x),1.65f,room_z(z+.286f),.082f,.139f,.045f,0xfd355e);
    cuboid(x,z+.442f,.153f,.304f,.042f,.11f,0xe73149);
}
static void radio_pad(int c,int x,int z,float time) {
    int material=IT_RF_DECK,k=0;
    Color tone=((x+z)&1)?0xe7efff:0xf4fcff;
    if(c>=IN_SPIN_UP && c<=IN_SPIN_RIGHT) {
        // The source contains one chevron per cell. Rotate UVs instead
        // of storing the four variants and keep a fixed direction.
        material=IT_RF_SPIN;
        k=(int[]){0,2,3,1}[c-IN_SPIN_UP];
        tone=0xffffff;
    } else if(c==IN_WARP_PANEL) {
        material=IT_RF_WARP;
        tone=color_mix(0xffbd60,0xffffff,128+(int)(127*sinf(time*4)));
        for(int i=-1;i<=1;i+=2) {
            float a=time*2+i*1.57f;
            gem(room_x(x+.32f*cosf(a)),.184f+.099f*sinf(a),room_z(z+.32f*sinf(a)),.052f,.145f,.052f,0xffff98);
        }
    } else if(c==IN_STOP_SPIN) {
        material=IT_RF_BRAKE;tone=0xffffff;
    } else if(c==IN_STAIRCASE) {
        material=IT_RF_STEPS;tone=0xffffff;
    }
    float l=room_x(x-.5f),f=room_z(z-.5f);
    Pt p[4]={P(l,0,f),P(l+CELL,0,f),P(l+CELL,0,f+CELL),P(l,0,f+CELL)};
    room_surface(material,p[k],p[(k+1)&3],p[(k+2)&3],p[(k+3)&3],tone,tone);
}

// The first basement has a 40x40 footprint and large unconnected areas.
// Visit only cells around this camera, and leave solid, unexposed walls
// empty. Short cutaway covers protect sight lines across the puzzle.
enum { RADIO_CELLS=14 };
static void radio_basement(const Adventure *a,float time) {
    int r=a->story.room;
    unsigned layout=radio_layout(a);
    bool second=r==ROOM_RADIO_B2;
    int u=(int)((focus_x-origin_x)/CELL),v=(int)((focus_z-origin_z)/CELL);
    int width=indoor_width(r),d=indoor_height(r);
    int z0=v>RADIO_CELLS?v-RADIO_CELLS:0,z1=v+RADIO_CELLS+1<d?v+RADIO_CELLS+1:d;
    int x0=u>RADIO_CELLS?u-RADIO_CELLS:0,x1=u+RADIO_CELLS+1<width?u+RADIO_CELLS+1:width;
    // Trim the cutaway around the outside. Do not extend the playable
    // floor or cover a step: the low fascia lies entirely below deck.
    wall(room_x(-.5f),-.59f,room_z(d-.5f),width*CELL,.59f,0x242a40);
    for(int z=z0;z<z1;z++)for(int x=x0;x<x1;x++) {
        if(!room_visible(x,z,1,1.83f))continue;
        int c=radio_collision(r,x,z,layout);
        if(c==IN_FLOOR || (c>=IN_STAIRCASE && c<=IN_SPIN_RIGHT)) {
            radio_pad(c,x,z,time);
            continue;
        }
        if(second && x==6 && (z==2 || z==3))continue;
        if(c==IN_PERSIAN_STATUE) {
            if(z&1)radio_pedestal(x,z);
            continue;
        }
        if(second && z==11 && x==5) {radio_pedestal(x,z);continue;}
        bool machine=c==IN_SINISTER_MACHINE;
        bool back=indoor_walkable(r,x,z+1),front=indoor_walkable(r,x,z-1);
        if(!machine && !back && !front &&
           !indoor_walkable(r,x-1,z) && !indoor_walkable(r,x+1,z)) {
            // Deep cells belong to service ducts between rooms. They
            // recede below the catwalk, keeping the next wing legible.
            top_tile(IT_RF_RAIL,x,z,-.742f,1,1,0x42455c);
            continue;
        }
        float h=front?.52f:back?1.924f:.773f;
        int mat=front?IT_RF_RAIL:IT_RF_WALL;
        if(machine) {h=2.576f;mat=x%3?IT_RF_RACK:IT_RF_METER;}
        bool screen=!second && z==29 && (x==36 || x==37);
        if(screen)mat=(layout&RADIO_EMPTY)?IT_RF_WALL:x==37?IT_RF_MARK:IT_RF_TRACE;
        if(!second && ((z==34 && (x<22 || x==24 || x==25)) ||
                       (z==38 && (x==24 || x==25))))h=.883f;
        float left=room_x(x-.5f),rear=room_z(z-.5f);
        float side=eye_x<left+.5f*CELL?left:left+CELL;
        gradient(P(side,h,rear),P(side,h,rear+CELL),P(side,-.65f,rear+CELL),P(side,-.65f,rear),
                 0x647592,0x282c41);
        if(eye_z>rear+CELL*.5f) {
            front_tile(mat,x,z+.5f,0,1,h,back || machine?0xffffff:0x8892b0);
            if(!back)wall(left,-.742f,rear+CELL,CELL,.742f,0x272633);
        }
        else wall(left,0,rear,CELL,h,0x384659);
        top_tile(front || machine?IT_RF_DUCT:IT_RF_LID,x,z,h,1,1,back?0xc5d9ef:0x7894af);
        // The rope and TM sit on service ducts. Use the rendered cap height
        // so the balls stay visible while the ducts remain solid.
        if(!second && x==13 && z==35)room_pickup(&a->story,10,x,z,h,radio_item(0));
        if(!second && x==20 && z==36)room_pickup(&a->story,12,x,z,h,radio_item(2));
        if(back && !machine) {
            // A warm light over the junction, cool light on the rail.
            if(!((x+z)&3)) {
                cuboid(x,z+.523f,h-.28f,.42f,.088f,.167f,0x423947);
                cuboid(x,z+.57f,h-.244f,.288f,.062f,.091f,0xffdc76);
            }
        }
    }
    if(second) {
        if(room_visible(6,2.6f,1.47f,2.4f)) {
            // A raised coupling runs to the rear wall.
            cuboid(6,1.883f,0,1.251f,.847f,3.388f,0x313a51);
            panel_face(IT_RF_TRACE,6,2.353f,2.846f,1.174f,.496f);
            sample_tank(6,2.53f,time,true,0x8bffbf);
        }
    } else {
        // Some workstations face the aisle rather than the far wall.
        // Preserve the interaction cell even when the rear wall is tall.
        static const uint8_t pc[][2]={{7,35},{7,31},{4,31},{24,38},{24,34},{20,34},
                                       {36,19},{36,15},{34,29},{12,31}};
        for(unsigned i=0;i<sizeof(pc)/sizeof(pc[0]);i++) {
            int x=pc[i][0],z=pc[i][1];
            if(!room_visible(x,z,1.33f,1.63f))continue;
            bool desk=i>=3 && i<=5;
            bool rear=z==29;
            float y=desk?.907f:rear?1.96f:.803f;
            radio_terminal(x+(desk?.659f:0),z,y);
        }
        room_pickup(&a->story,11,8,2,0,radio_item(1));
    }
}
