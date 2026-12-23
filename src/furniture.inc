// Shared house furniture. All dimensions use the room movement grid.
// Small turned shapes share the same six-sided profile and seam. A single
// index loop gives a jar, a deep serving bowl or a berry with a shaded rim.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static void crock(float x,float z,float y,float r,float h,float foot,float lip,Color glaze,Color top) {
    static const int8_t ring[][2]={{10,0},{5,9},{-5,9},{-10,0},{-5,-9},{5,-9}};
    if(count+19>BATCH)submit();
    float u=room_x(x),v=room_z(z);
    int k=count;
    for(int i=0;i<6;i++) {
        float a=r*.1f*ring[i][0],b=r*.1f*ring[i][1];
        int sun=(int[]){219,192,167,222,238,255}[i];
        vertex(P(u+foot*a,y,v+foot*b),shade(glaze,sun*3/5));
        vertex(P(u+a,y+h*.634f,v+b),shade(glaze,sun));
        vertex(P(u+lip*a,y+h,v+lip*b),color_mix(glaze,0xfffae0,i>3?92:52));
    }
    vertex(P(u,y+h+.012f,v),top);
    for(int i=0;i<6;i++) {
        int a=k+3*i,b=k+3*((i+1)%6);
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+2,b+2,k+18);
    }
}
static void pottery(float x,float z,float y,Color paint) {
    crock(x,z,y,.175f,.211f,.666f,.94f,paint,0x765033);
    disc(room_x(x),y+.236f,room_z(z),.124f,.128f,0x743a22);
}
static void flower_stem(float x,float z,float y,float size,Color tone) {
    float u=room_x(x),v=room_z(z);
    Pt stem=P(u,y,v);
    for(int i=0;i<5;i++) {
        float a=i*2.49f,c=cosf(a)*size,s=sinf(a)*size;
        float h=y+size*(.95f+.12f*i);
        Pt l=P(u+c*.58f+s*.35f,h,v+s*.58f-c*.35f);
        Pt r=P(u+c*.58f-s*.35f,h,v+s*.58f+c*.35f);
        tri(stem,l,r,0x418e44);
        tri(l,P(u+c*1.35f,h-size*.15f,v+s*1.35f),r,i&1?0xb5d956:0x7ac64a);
    }
    // Two petals and a gold centre are visible from the standing camera.
    u-=size*.10f;y+=size*1.31f;
    for(int i=0;i<4;i++) {
        float a=i*1.57079633f,c=cosf(a)*size,s=sinf(a)*size;
        tri(P(u,y,v),P(u+c*.72f+s*.43f,y+size*.44f,v+s*.72f-c*.43f),
            P(u+c*.72f-s*.43f,y+size*.44f,v+s*.72f+c*.43f),tone);
    }
    disc(u,y+.408f*size,v,size*.29f,size*.29f,0xffd342);
}
static void indoor_flowers(float x,float z,float y,Color tone) {
    if(!room_visible(x,z,y+.39f,.94f))return;
    crock(x,z,y,.259f,.314f,.69f,.973f,0xd86e43,0x603832);
    flower_stem(x,z,y+.24f,.341f,tone);
}

static void household(int room) {
    // Keep households with shared furniture distinct in close conversation.
    // The desk and cushions stay over occupied cells, clear of the seats.
    if(room==ROOM_IVY_HOUSE) {
        top_tile(IT_WOVEN_RUG,7.5f,3.5f,.012f,4.28f,2.367f,0xd8f2ff);
        top_tile(IT_JOURNAL,7.33f,3.435f,.924f,1.12f,.756f,0xfffff6);
        indoor_flowers(6,.982f,1.083f,0xff88b4);
        pottery(8.11f,3.121f,.922f,0x75dfa8);
        // A pair of samples on the sideboard.
        crock(8.05f,1.07f,1.067f,.145f,.48f,.85f,.48f,0x71a8cd,0xc6f7ff);
        crock(7.827f,1.156f,1.067f,.114f,.35f,.85f,.41f,0xf29384,0xffe7a7);
    } else if(room==ROOM_RANCH_HOUSE) {
        top_tile(IT_WOVEN_RUG,7.5f,3.5f,.012f,4.32f,2.58f,0xe4d584);
        top_tile(IT_JOURNAL,6,.93f,1.073f,.85f,.629f,0xfff5ce);
        crock(7.676f,3.328f,.912f,.214f,.454f,.921f,.637f,0xf9f4cd,0x6dafe2);
        pottery(7.136f,3.673f,.912f,0x70b480);
        pottery(7.878f,3.701f,.912f,0xee9769);
        indoor_flowers(8,1,1.067f,0xffda39);
    } else if(room==ROOM_CISSYS_HOUSE) {
        top_tile(IT_WOVEN_RUG,3.5f,3.5f,.013f,4.17f,2.47f,0x7ed4ff);
        // Senta is proud of the Mikan Gym. Two banners bearing its
        // hot spring seal flank the television and the trophy.
        for(int j=0;j<2;j++)
            spring_crest(room_x(2+2*j),room_z(.568f),1.418f,.495f,1.278f);
        cuboid(2,1,1.067f,.479f,.414f,.092f,0x783b2c);
        crock(2,1,1.164f,.119f,.267f,1,.79f,0xd68b27,0xf8dc6c);
        crock(2,1,1.418f,.278f,.373f,.236f,1,0xffbe34,0x924628);
        top_tile(IT_SEA_MAP,3.224f,3.64f,.924f,.903f,.761f,0xfffaee);
        pottery(3.984f,3.36f,.912f,0x64beea);
    }
}
#pragma GCC pop_options

static void wood_trim(float x,float z,float y,float w,float d,float h) {
    cuboid(x,z,y,w,d,h,0x8d5437);
    cuboid(x,z,y+h-.026f,w+.018f,d+.018f,.037f,0xd9975a);
}

static void tube_set(float x,float z,float y,bool pc) {
    Color shell=pc?0xe8ddc1:0x434767;
    Color edge=pc?0xb19e81:0x292946;
    float w=pc?.716f:.903f,d=pc?.498f:.61f,h=pc?.718f:.86f;
    float front=z+d*.5f;
    cuboid(x,z,y,w-.12f,d-.052f,.083f,edge);
    cuboid(x,z,y+.08f,w-.072f,d-.07f,h-.056f,shell);
    cuboid(x,z-.062f,y+.19f,w-.213f,d+.104f,h-.25f,edge);
    cuboid(x,front-.098f,y+.087f,w,.182f,h,shell);
    cuboid(x,front,y+.183f,w-.093f,.038f,h-.159f,edge);
    float a=room_x(x-.5f*(w-.174f)),b=room_x(x+.5f*(w-.174f)),v=room_z(front+.042f);
    gradient(P(a,y+h-.02f,v),P(b,y+h-.02f,v),P(b,y+.246f,v),P(a,y+.246f,v),
             pc?0x293744:0x231c4d,pc?0x53666d:0x4a5597);
    wall(a+.053f,y+h-.09f,v+.012f,(b-a)*.58f,.027f,pc?0x819da9:0x9f9adb);
    for(int j=0;j<4;j++)cuboid(x+w*.5f-.119f-j*.042f,front+.003f,y+.115f,.025f,.028f,.026f,
                                 j?edge:0xff5f3a);
    if(pc) {
        // Keyboard, spacebar, mouse and the original off-white CRT.
        cuboid(x,front+.12f,y,.518f,.184f,.047f,0xb19f93);
        for(int i=0;i<3;i++)cuboid(x,front+.072f+.042f*i,y+.049f,i==2?.322f:.46f,.032f,.032f,0xf1eed4);
        cuboid(x+.412f,front+.09f,y,.086f,.135f,.048f,0xf2ebd6);
    }
}

static void tv_stand(float x) {
    // Low cabinet. Leave the open shelf visible beneath the TV.
    cuboid(x,1,.014f,.997f,.811f,.143f,0x694636);
    for(int i=-1;i<=1;i+=2)cuboid(x+.447f*i,1,.128f,.093f,.796f,.456f,0x865849);
    cuboid(x,.686f,.146f,.956f,.075f,.466f,0x593c33);
    cuboid(x,1.19f,.145f,.496f,.317f,.134f,0xa9a0a3);
    cuboid(x,1.351f,.19f,.239f,.026f,.049f,0x433934);
    wood_trim(x,1,.548f,.991f,.826f,.104f);
    tube_set(x,.982f,.674f,false);
}

// Enamel fronts, knobs, oven glass and steel surfaces share one CI4 page.
// Handles, the tap and the raised lip are the details that cast a silhouette.
static void kitchen(bool fridge) {
    for(int x=0;x<2;x++) {
        cuboid(x,1,.005f,.96f,.79f,.102f,x?0x633c27:0x354055);
        bindings(x?IT_SINK:IT_STOVE,room_x(x-.495f),room_z(.57f),.092f,
                 .99f*CELL,.879f*CELL,.814f,x?0xc68048:0xb5c1bb);
        cuboid(x,1.007f,.906f,1.f,.932f,.085f,x?0xc7d7cd:0xe7dfc2);
        top_tile(x?IT_BASIN:IT_HOB,x,1.007f,1.002f,.997f,.923f,0xffffff);
        cuboid(x,.569f,.972f,.995f,.067f,.182f,0xf8ecd3);
    }
    cuboid(0,1.473f,.672f,.814f,.049f,.057f,0x364759);
    cuboid(0,1.49f,.703f,.812f,.043f,.039f,0xb1c1c1);
    cuboid(.914f,.708f,1.0f,.068f,.066f,.305f,0x69838c);
    cuboid(.914f,.823f,1.295f,.067f,.285f,.053f,0xfef7df);
    cuboid(.914f,.941f,1.209f,.073f,.06f,.11f,0xa4b8b5);
    for(int k=0;k<2;k++)
        cuboid(.747f+.33f*k,.72f,1.015f,.079f,.096f,.079f,k?0x608aa5:0xc65335);
    if(!fridge)return;
    cuboid(2,1,.006f,.932f,.811f,.094f,0x535556);
    bindings(IT_FRIDGE,room_x(1.522f),room_z(.54f),.091f,.956f*CELL,.92f*CELL,1.944f,0xe3e4ce);
    cuboid(2,1,2.024f,.96f,.918f,.048f,0xfff5da);
    for(int i=0;i<2;i++) {
        float y=i?1.53f:.842f;
        cuboid(1.664f,1.475f,y,.063f,.069f,i?.257f:.419f,0x506471);
        cuboid(1.653f,1.502f,y+.016f,.041f,.044f,i?.241f:.399f,0xb4cac5);
    }
}

static void dresser(float x) {
    cuboid(x,1,.012f,.902f,.677f,.098f,0x72432b);
    bindings(IT_DRAWERS,room_x(x-.472f),room_z(.645f),.102f,.944f*CELL,.718f*CELL,.844f,0xce8749);
    wood_trim(x,1,.943f,.988f,.774f,.086f);
    top_tile(IT_KOA,x,1,1.052f,.979f,.767f,0xfff7d9);
}

static void table(float x,float z,float w,float d) {
    const float h=.87f;
    for(int side=-1;side<=1;side+=2) {
        for(int leg=-1;leg<=1;leg+=2) {
            float l=x+side*(w*.5f-.146f),r=z+leg*(d*.5f-.148f);
            disc(room_x(l),.017f,room_z(r),.162f,.124f,0x724c2c);
            cuboid(l,r,0,.117f,.117f,h-.1f,0x975730);
            cuboid(l,r,.061f,.125f,.125f,.052f,0x724129);
        }
        for(int seat=-1;seat<=1;seat+=2) {
            float u=x+side*1.5f,v=z+.5f*seat;
            disc(room_x(u),.018f,room_z(v),.422f,.368f,0x84633b);
            // The front edge ends behind the shin during the knee bend.
            for(int i=-1;i<=1;i+=2) {
                cuboid(u+.235f*side,v+i*.202f,0,.065f,.062f,.923f,0x8b4d2d);
                cuboid(u-.155f*side,v+i*.19f,0,.074f,.072f,.366f,0x9d5c37);
            }
            cuboid(u+.028f*side,v,.328f,.457f,.476f,.075f,0x98522e);
            cuboid(u+.028f*side,v,.399f,.467f,.489f,.036f,0xffbd73);
            top_tile(IT_CHAIR_SEAT,u+.028f*side,v,.446f,.461f,.481f,0xfff7e5);
            cuboid(u+.235f*side,v,.671f,.055f,.469f,.065f,0xb66a3d);
            cuboid(u+.235f*side,v,.788f,.075f,.5f,.114f,0xc77e41);
            cuboid(u+.235f*side,v,.899f,.083f,.531f,.044f,0xfac479);
        }
    }
    cuboid(x,z,h-.245f,w-.189f,d-.2f,.147f,0x854828);
    cuboid(x,z,h-.115f,w,d,.077f,0xb36d3c);
    cuboid(x,z,h-.038f,w+.009f,d+.011f,.058f,0xeeb46c);
    top_tile(IT_TABLE_TOP,x,z,h+.032f,w,d,0xfff9ea);
}
