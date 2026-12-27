// PlayersHouse2F. Everything is tied to the original 8 x 6 collision
// grid. The first pan settles above the front of the room.
static void slats(float x,float z,float width,float depth,float height) {
    for(int j=0;j<3;j++) {
        float y=.16f+j*.273f;
        cuboid(x,z,y,width,depth,.249f,shade(0xc68552,j&1?221:241));
    }
    wood_trim(x,z,0,width+.022f,depth+.022f,.155f);
    wood_trim(x,z,.91f,width+.014f,depth+.014f,.113f);
    wood_trim(x,z,height-.19f,width+.027f,depth+.027f,.19f);
}
static void curtains(float x,float z,float w) {
    float y=1.106f,h=1.964f;
    vista(x,z,y,w,h,2);
    wood_trim(x,z+.011f,y-.117f,w+.35f,.25f,.104f);
    cuboid(x,z+.086f,y+h+.09f,w+.623f,.071f,.066f,0x563037);
    cuboid(x,z+.062f,2.206f,w,.058f,.053f,0xffc576);
    for(int s=-1;s<=1;s+=2) {
        float side=x+w*.5f*s;
        for(int k=0;k<4;k++) {
            float u=k*.093f-.167f;
            float top=room_x(side+s*(u-.041f)),waist=room_x(side+s*(u*.45f+.026f));
            float end=room_x(side+s*(u*.69f+.013f));
            float v=room_z(z+.11f+.054f*(k&1));
            Color color=k&1?0xe45f39:0xff964d;
            gradient(P(top,3.175f,v),P(top+.124f*s,3.175f,v),
                     P(waist+.065f*s,1.71f,v),P(waist,1.71f,v),color,shade(color,211));
            gradient(P(waist,1.72f,v),P(waist+.065f*s,1.72f,v),
                     P(end+.092f*s,1.16f,v),P(end,1.16f,v),shade(color,177),color);
        }
        cuboid(side+s*.033f,z+.126f,1.671f,.198f,.138f,.089f,0xffd572);
    }
}

static void loft_walls(void) {
    // The wall toward the lens is always open on this cutaway.
    const float height=4.32f;
    for(int i=0;i<2;i++) {
        float x=i?7.55f:-.55f;
        if(i?eye_x<room_x(x-.29f):eye_x>room_x(x+.29f)) {
            cuboid(x,2.97f,0,.121f,5.27f,height,0xffe0ac);
            slats(x+(i?-.066f:.066f),2.97f,.058f,5.26f,height);
            for(int j=0;j<4;j++) {
                float v=.49f+1.67f*j;
                cuboid(x+(i?-.062f:.062f),v,0,.109f,.104f,height,0x995536);
            }
        }
    }
    if(eye_z>room_z(.85f)) {
        window_wall(3,.37f,7.01f,.114f,height,.814f,1.864f,1.106f,1.964f,0xffe2b2);
        slats(3,.449f,7,.073f,height);
        for(int i=0;i<5;i++) {
            float x=(float[]){-.42f,1.976f,3.56f,5.51f,6.46f}[i];
            cuboid(x,.435f,0,.09f,.111f,height,0x9d5e39);
        }
        curtains(.814f,.504f,1.864f);
        cuboid(6,.514f,1.183f,.87f,.069f,1.15f,0x79402f);
        front_tile(IT_TOWN_MAP,6,.559f,1.242f,.798f,1.034f,0xffffff);
    }

}

static void loft_floor(void) {
    house_boards(ROOM_HOME_2F,8,6);
    floor_edge(0,6,8,0x714130);
    bound_mat(IT_WOVEN_RUG,2.26f,3.09f,.026f,2.44f,1.79f,0xf8faff);
}

static void loft_stairs(void) {
    // The opening continues into a shadowed stairwell. A short landing
    // projects into row 1 so it can be read at this elevation.
    float x=room_x(6.5f),back=room_z(-.516f);
    gradient(P(x,4.32f,back),P(x+CELL,4.32f,back),P(x+CELL,-.9f,back),P(x,-.9f,back),
             0x895538,0x2c1b31);
    cuboid(7.54f,0,-.87f,.121f,1.177f,5.19f,0xf6c183);
    cuboid(6.476f,-.016f,-.87f,.068f,1.02f,5.19f,0x794830);
    cuboid(7,.383f,2.28f,1,.182f,2.04f,0xffdba6);
    cuboid(7,.427f,2.21f,1.04f,.205f,.132f,0x8d5437);
    cuboid(7,.493f,2.31f,1,.092f,.04f,0xffbc63);
    top_tile(IT_CARPET_TREAD,7,.832f,.026f,1,.673f,0xfffffe);
    for(int i=0;i<5;i++) {
        float z=.403f-i*.194f;
        cuboid(7,z,-.212f-i*.066f,.996f,.195f,.18f,shade(0xc8844b,225-i*38));
    }
    for(int j=0;j<3;j++)cuboid(6.549f,.456f+.353f*j,0,.086f,.089f,.89f,0x803f20);
    wood_trim(6.55f,.821f,.858f,.118f,.886f,.085f);
    cuboid(7,1.18f,.024f,.98f,.04f,.035f,0xffce83);
}

#pragma GCC push_options
#pragma GCC optimize ("Os")
static void loft_table(float x,float z,float y,float w,float d) {
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2) {
        float u=x+(w*.5f-.123f)*i,v=z+(d*.5f-.127f)*j;
        disc(room_x(u),.033f,room_z(v),.16f,.128f,0x69402c);
        joinery(u,v,y-.143f,.093f,0xb5723b);
    }
    cuboid(x,z,y-.262f,w-.142f,d-.164f,.152f,0x714128);
    float face=z+d*.5f-.065f;
    for(int i=-1;i<=1;i+=2)
        drawer_face(x+i*(w-.332f)*.25f,face,y-.271f,(w-.378f)*.5f,.156f,0xcc8143);
    cuboid(x,z,y-.119f,w-.037f,d-.038f,.076f,0xb26935);
    cuboid(x,z,y-.046f,w+.004f,d+.003f,.034f,0xffcb75);
    top_tile(IT_KOA,x,z,y,w,d,0xffefc9);
}

static void loft_equipment(void) {
    loft_table(2.50f,1.01f,.869f,1.888f,.817f);
    tube_set(2,.886f,.875f,true);
    // The notebook, clothbound books and lamp sit beside the keyboard.
    notebook(2.974f*CELL,1.179f*CELL,.878f);
    for(int j=0;j<5;j++) {
        float x=2.642f+.079f*j,h=.222f+.031f*((j*2)%5);
        Color c=(Color[]){0x3a8997,0xda6651,0xe7b434,0x576180,0x659157}[j];
        cuboid(x,.765f,.872f,.075f,.196f,h,c);
        wall(room_x(x-.023f),.875f+h*.753f,room_z(.872f),.059f,.023f,0xffe1a0);
    }
    crock(3.23f,.777f,.874f,.159f,.061f,1,.73f,0x367777,0x9dceb8);
    cuboid(3.25f,.78f,.928f,.058f,.054f,.442f,0xa97630);
    cuboid(3.201f,.788f,1.364f,.138f,.056f,.047f,0xb08645);
    crock(3.135f,.82f,1.19f,.204f,.217f,.986f,.378f,0x439e97,0xffdf88);
    disc(room_x(3.135f),1.195f,room_z(.82f),.201f,.201f,0xffce74);
    tv_stand(4);
    cabinet(5,.99f,.81f,2.23f,0xd4934e,true);
}

// A continuous cross section tucks over both sides of the mattress.
// The changing height at the top creates a folded cuff at the pillow
// and a rounded fall at the foot, even from the low introductory lens.
static void loft_duvet(bool pika) {
    static const float edge[]={4.057f,4.12f,4.196f,4.251f,4.297f,4.339f,4.844f,4.994f,5.078f,5.139f,5.302f,5.373f,5.42f};
    static const float crown[]={.714f,.809f,.822f,.791f,.725f,.741f,.749f,.74f,.744f,.747f,.737f,.719f,.677f};
    static const Color yarn[]={0xf1d39b,0xfff3d1,0xffe5bc,0xe99c6d,0xb64229,0xf56b37,
                               0xff8a3e,0xffdfa1,0xfff2d2,0xf16437,0xe15433,0xbf4532};
    for(int j=0;j<12;j++) {
        // One strip uses a pair of nine-point profiles.
        if(count+18>BATCH)submit();
        int start=count;
        Color dye=yarn[j];
        for(int end=0;end<2;end++) {
            float high=crown[j+end],z=room_z(edge[j+end]);
            for(int i=-4;i<=4;i++) {
                int k=i<0?-i:i;
                float u=(float[]){0,.289f,.407f,.471f,.484f}[k];
                float y=k==4?.368f:k==3?high-.109f:k==2?high-.033f:k?high-.011f:high;
                int tone=(int[]){255,248,235,202,154}[k];
                vertex(P(room_x(i<0?-u:u),y,z),shade(dye,tone));
            }
        }
        for(int i=start;i<start+8;i++) {
            face(i,i+1,i+10);face(i,i+10,i+9);
        }
    }
    if(pika)top_tile(IT_GL_QUILT,0,4.862f,.759f,.795f,.993f,0xffffff);
    float front=room_z(5.427f);
    gradient(P(room_x(-.467f),.678f,front),P(room_x(.467f),.678f,front),
             P(room_x(.472f),.36f,front+.014f),P(room_x(-.472f),.36f,front+.014f),0xdb5432,0xa3382b);
}

static void loft_bed(bool pika) {
    floor_rect(room_x(-.446f),.027f,room_z(3.566f),1.225f,2.387f,0x563122);
    cuboid(0,4.5f,.147f,.867f,1.797f,.219f,0x82482f);
    wood_trim(0,4.5f,.247f,.958f,1.857f,.136f);
    cushion(0,4.497f,.364f,.941f,1.832f,.316f,0xffebcc);
    for(int i=-1;i<=1;i+=2) {
        float x=i*.413f;
        cuboid(x,3.565f,0,.116f,.112f,1.096f,0xa66436);
        wood_trim(x,3.565f,1.041f,.146f,.14f,.094f);
        cuboid(x,5.399f,0,.113f,.111f,.532f,0x925029);
        wood_trim(x,5.399f,.469f,.131f,.139f,.069f);
        cuboid(i*.467f,4.465f,.123f,.028f,1.743f,.164f,0xb57338);
    }
    for(int i=-2;i<=2;i++)cuboid(i*.147f,3.565f,.314f,.121f,.059f,.724f,0xba7340);
    wood_trim(0,3.569f,.931f,.883f,.106f,.094f);
    wood_trim(0,5.426f,.156f,.917f,.087f,.239f);
    cushion(0,3.841f,.613f,.802f,.456f,.219f,0xffe9bb);
    loft_duvet(pika);
}
#pragma GCC pop_options

static void bedroom(const Game *g,const Adventure *a,surface_t *surface) {
    const Story *s=&a->story;
    const StoryActor *hero=&s->hero;
    // The incoming shot ends on a level, fixed view. The TV,
    // bedside walkway, table and stair landing stay on screen together.
    float reveal=1-ease(s->room_reveal,.08f,2.88f);
    float dist=11.61f-4.01f*reveal;
    float pitch=.691f-.424f*reveal;
    float yaw=.751f*reveal;
    float aim_x=3.5f-1.063f*reveal,aim_z=3.067f-.093f*reveal;
    float y=1.264f-.369f*reveal;
    bool tentacool=curio_purchased(a,7) && monster_load(0,BD_TENTACOOL,false);
    if(!tentacool)monsters_unload();
    begin_stage(g,surface,P(aim_x*CELL,y,aim_z*CELL),yaw,pitch,dist,44,false);
    loft_floor();
    loft_walls();
    loft_stairs();
    loft_equipment();
    loft_bed(curio_purchased(a,9));
    loft_table(4.5f,4,.854f,1.928f,.894f);
    // Keep the left side free for Mom's doll.
    notebook(4.94f*CELL,3.94f*CELL,.862f);
    solid_at(5.0f*CELL,4.238f*CELL,.862f,.521f,.167f,.044f,0x865441);
    for(int i=0;i<3;i++)
        solid_at(5.f*CELL,(4.201f+.036f*i)*CELL,.906f,.412f,.028f,.026f,
                 i==0?0xe35037:i==1?0xffde48:0x398a8a);
    if(a->prima && a->doll) {
        disc(room_x(4),.873f,room_z(4),.26f,.15f,0x7f4a2f);
        front_tile(a->doll==BD_EEVEE_PARTNER?IT_EEVEE_DOLL:IT_PIKACHU_DOLL,
                   4,4,.88f,.74f,.90f,0xffffff);
    }
    disc(room_x(hero->x),.044f,room_z(hero->z),.427f,.271f,0x614438);
    if(tentacool)disc(room_x(4.482f),.882f,room_z(4.056f),.217f,.14f,0x865344);
    begin_models();
    if(tentacool)monster_draw(0,4.482f*CELL,.887f,4.056f*CELL,-.37f,.666f,.72f);
    actors_begin();
    room_person(g,hero,false,false,dist,0,hero,0,12.5f);
    finish_display();
}
