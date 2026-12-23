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
    house_boards(true);
    wall(room_x(-.5f),-.356f,room_z(5.5f),8*CELL,.356f,0x714130);
    top_tile(IT_WOVEN_RUG,2.26f,3.09f,.026f,2.44f,1.79f,0xf8faff);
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

static void loft_table(float x,float z,float y,float w,float d) {
    cuboid(x,z+.061f,.005f,w+.072f,d+.056f,.011f,0x6c502f);
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2) {
        float u=x+(w*.5f-.108f)*i,v=z+(d*.5f-.111f)*j;
        cuboid(u,v,.021f,.107f,.107f,y-.116f,0x9b6037);
        cuboid(u,v,.065f,.119f,.119f,.055f,0x593521);
    }
    cuboid(x,z,y-.239f,w-.145f,d-.11f,.146f,0x814628);
    cuboid(x,z,y-.117f,w,d,.066f,0xc17e43);
    cuboid(x,z,y-.051f,w+.025f,d+.024f,.051f,0xe6b360);
    cuboid(x,z,y,w-.072f,d-.054f,.006f,0xf1c580);
}

static void loft_equipment(void) {
    loft_table(2.50f,1.01f,.869f,1.888f,.817f);
    tube_set(2,.886f,.883f,true);
    notebook(room_x(2.974f)-origin_x,room_z(1.15f)-origin_z,.881f);
    volumes(3.57f,.93f,.885f,6,.873f);
    tv_stand(4);
    fixture(IT_LOFT_BOOKCASE,5,1,.99f,.81f,2.23f,0xf2c994);
}

static void loft_bed(void) {
    // The pillow and rolled edge of the duvet stand proud of the bed.
    cuboid(.027f,4.525f,.006f,1.021f,1.922f,.032f,0x543627);
    cuboid(0,4.52f,.081f,.904f,1.826f,.298f,0x8d5436);
    wood_trim(0,4.52f,.306f,.975f,1.902f,.118f);
    cuboid(0,4.52f,.418f,.939f,1.871f,.224f,0xf4dcb9);
    wood_trim(0,3.569f,.06f,.965f,.075f,.922f);
    for(int i=-1;i<=1;i+=2) {
        cuboid(i*.411f,3.588f,.12f,.111f,.108f,.953f,0xb27343);
        cuboid(i*.411f,3.588f,1.038f,.14f,.14f,.071f,0xf1c280);
    }
    cuboid(0,3.876f,.637f,.793f,.392f,.134f,0xffe5be);
    cuboid(0,3.875f,.757f,.708f,.328f,.069f,0xfff5dc);
    float a=room_x(-.392f),b=room_x(.392f);
    static const Color quilt[]={0xfdeac0,0xffcf88,0xed6d3d,0xff9a50,0xffedbe,0xe4673d};
    static const float seam[]={4.14f,4.29f,4.36f,5.01f,5.11f,5.21f,5.405f};
    for(int j=0;j<6;j++) {
        float v=room_z(seam[j]),t=room_z(seam[j+1]);
        float y=j?.719f:.775f;
        floor_rect(a,y,v,b-a,t-v,quilt[j]);
        for(int k=0;k<2;k++) {
            float p=k?b:a,r=room_x(k?.486f:-.486f);
            gradient(P(p,y,v),P(p,y,t),P(r,y-.081f,t),P(r,y-.081f,v),quilt[j],shade(quilt[j],215));
            gradient(P(r,y-.081f,v),P(r,y-.081f,t),P(r,.427f,t),P(r,.427f,v),shade(quilt[j],214),shade(quilt[j],157));
        }
    }
    cuboid(0,4.215f,.638f,.808f,.151f,.135f,0xffebd0);
    cuboid(0,5.405f,.421f,.971f,.065f,.296f,0xd96332);
    wood_trim(0,5.421f,.085f,.98f,.089f,.41f);
}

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
    monsters_unload();
    begin_stage(g,surface,P(aim_x*CELL,y,aim_z*CELL),yaw,pitch,dist,44,false);
    loft_floor();
    loft_walls();
    loft_stairs();
    loft_equipment();
    loft_bed();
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
    begin_models();
    actors_begin();
    room_person(g,hero,false,false,dist,0,hero,0);
    finish_display();
}
