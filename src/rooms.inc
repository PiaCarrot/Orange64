// Perspective interiors. A tile centre maps to the event coordinates of
// the .blk map. Use the original wall and object art for the visible faces,
// plus solid depth, trim and contact shadows. The camera looks north.
#include "house_stairs.h"
#include "clinic.h"
#define CELL 1.28f
static float room_x(float x) {return origin_x+x*CELL;}
static float room_z(float z) {return origin_z+z*CELL;}
// The widest indoor lens has a vertical field of view of 44 degrees.
// Use the current shot, including the dialogue pan, to reject whole
// objects before building vertices or bringing a model in from ROM.
static __attribute__((noinline)) bool room_visible(float x,float z,float y,float radius) {
    return in_frustum(room_x(x),y,room_z(z),radius,.405f);
}
static void room_surface(int mat,Pt a,Pt b,Pt c,Pt d,Color high,Color low) {
    IndoorTexture t=indoor_tex[mat];
    tex(INDOOR_BASE+t.page,t.u,t.v,t.w,t.h,a,b,c,d,high,low);
}
static void top_tile(int mat,float x,float z,float y,float w,float d,Color tone) {
    float u=room_x(x-w*.5f),v=room_z(z-d*.5f),r=u+CELL*w,f=v+CELL*d;
    room_surface(mat,P(u,y,v),P(r,y,v),P(r,y,f),P(u,y,f),tone,tone);
}
static void front_tile(int mat,float x,float z,float y,float w,float h,Color tone) {
    float l=room_x(x-w*.5f),r=l+CELL*w,f=room_z(z);
    room_surface(mat,P(l,y+h,f),P(r,y+h,f),P(r,y,f),P(l,y,f),tone,shade(tone,230));
}
static void cuboid(float x,float z,float y,float w,float d,float h,Color tone) {
    box(room_x(x-w*.5f),y,room_z(z-d*.5f),w*CELL,h,d*CELL,tone);
}
// Opaque book fronts replace the front polygon itself. No extra plane,
// offset or hidden geometry behind the texture when viewed edge-on.
static void bindings(int mat,float x,float z,float y,float w,float d,float h,Color tone) {
    float side=eye_x>x+w*.5f?x+w:x;
    float f=z+d,top=y+h;
    floor_rect(x,top,z,w,d,tone);
    gradient(P(side,top,z),P(side,top,f),P(side,y,f),P(side,y,z),
             shade(tone,213),shade(tone,142));
    if(eye_z<z+d*.5f) {
        wall(x,y,z,w,h,shade(tone,192));
    } else {
        IndoorTexture t=indoor_tex[mat];
        // The GBC bookcases include a top surface already supplied above.
        int crop=mat==IT_BOOKCASE || mat==IT_LAB_BOOKCASE?6:0;
        tex(INDOOR_BASE+t.page,t.u,t.v+crop,t.w,t.h-crop,
            P(x,top,f),P(x+w,top,f),P(x+w,y,f),P(x,y,f),0xffffff,0xe7d9d5);
    }
}
static void fixture(int mat,float x,float z,float w,float d,float height,Color tone) {
    // The fixed cabinets and planters fit inside a two-unit sphere.
    if(!room_visible(x,z,height*.5f,2.f))return;
    float front=z+d*.5f;
    if(mat==IT_LOFT_BOOKCASE || mat==IT_LAB_BOOKCASE || mat==IT_BOOKCASE) {
        float u=room_x(x-w*.5f),v=room_z(z-d*.5f);
        floor_rect(u-.025f,.015f,v,w*CELL+.05f,d*CELL+.081f,shade(tone,102));
        bindings(mat,u,v,0,w*CELL,d*CELL,height,tone);
        return;
    }
    cuboid(x,z+.035f,.003f,w+.05f,d+.065f,.011f,shade(tone,98));
    cuboid(x,z,0,w,d,height,tone);
    front_tile(mat,x,front+.016f,0,w,height,0xffffff);
    cuboid(x,z,height,w+.032f,d+.04f,.055f,color_mix(tone,0xfff6de,77));
}
#include "furniture.inc"

static void houseplant(float x,float z) {
    float u=room_x(x),v=room_z(z);
    if(!in_view(u,1.15f,v,1.92f) || (cam_dist<7 && v>focus_z+1.f))return;
    disc(u,.023f,v,.62f,.51f,0x715735);
    cuboid(x,z,0,.54f,.54f,.61f,0xb16345);
    cuboid(x,z,.52f,.65f,.65f,.16f,0xe99a64);
    cuboid(x,z,.67f,.54f,.54f,.015f,0x4f3129);
    cuboid(x,z,.67f,.12f,.12f,1.12f,0x977138);
    for(int i=0;i<9;i++) {
        float a=i*2.4f+z,s=sinf(a),c=cosf(a),h=1.67f+.08f*(i%4);
        float r=i<5?.81f:.62f;
        Pt lo=P(u+.42f*c-.23f*s,h+.15f,v+.42f*s+.23f*c);
        Pt hi=P(u+.42f*c+.23f*s,h+.15f,v+.42f*s-.23f*c);
        Pt tip=P(u+r*c,h-.41f+.16f*(i%5),v+r*s);
        Color leaf=i%3?0x8eb435:0x3a963e;
        tri(P(u,1.54f,v),lo,hi,leaf);
        tri(lo,tip,hi,shade(leaf,202));
    }
}
static void oak_hand_rail(float x) {
    // Two sloping faces and a highlight on the top edge of the banister.
    const float h=.885f,top=h+HOUSE_STEPS*STAIR_RISE;
    float a=room_x(x-.052f),b=room_x(x+.052f);
    float foot=room_z(STAIR_FOOT),back=room_z(.5f);
    for(int i=0;i<=HOUSE_STEPS;i+=2) {
        float z=STAIR_FOOT-i*STAIR_RUN,y=i*STAIR_RISE;
        cuboid(x,z,y,.104f,.103f,h+.106f,0x8d492c);
        cuboid(x,z,y+h+.077f,.142f,.145f,.086f,0xf0ad53);
    }
    quad(P(a,h,foot),P(a,top,back),P(b,top,back),P(b,h,foot),0xffc870);
    for(int j=0;j<2;j++) {
        float u=j?b:a;
        gradient(P(u,h,foot),P(u,top,back),P(u,top-.099f,back),P(u,h-.099f,foot),
                 0xbe6d36,0x733623);
    }
}
static void carpet_stairs(void) {
    float a=room_x(9.5f),b=room_x(11.5f),top=HOUSE_STEPS*STAIR_RISE;
    top_tile(IT_CARPET_TREAD,10.5f,0,top,2,1,0xe4d5cc);
    for(int i=0;i<HOUSE_STEPS;i++) {
        float near=room_z(STAIR_FOOT-i*STAIR_RUN),far=near-STAIR_RUN*CELL;
        float y=(i+1)*STAIR_RISE;
        room_surface(IT_CARPET_TREAD,P(a,y,far),P(b,y,far),P(b,y,near),P(a,y,near),
                     0xdad6da,0xffffff);
        room_surface(IT_CARPET_RISER,P(a,y,near),P(b,y,near),
                     P(b,y-STAIR_RISE,near),P(a,y-STAIR_RISE,near),0xffefe2,0xe4dada);
    }
    oak_hand_rail(9.573f);
    oak_hand_rail(11.424f);
}
static void house_boards(bool loft) {
    // Use the same source grain and staggered joints on both floors.
    int rows=loft?10:14;
    for(int j=0;j<rows;j++) {
        float z=.75f+.50f*j;
        // The kitchen retains the checkerboard on the left. The runner
        // and its treads occupy the full eastern alcove on the right.
        float u=loft || j>=6?-.5f:2.5f;
        float end_x=loft?7.5f:j<6?9.5f:11.5f;
        for(int i=0;u<end_x-.01f;i++) {
            float end=fminf(end_x,u+((j&1)&&!i?1.08f:2.f));
            Color tint=(Color[]){0xfff3e2,0xfff9ff,0xf5e2d7,0xfbe8d3}[(i*3+j)%4];
            if(j==0 || j==rows-1)tint=shade(tint,214);
            float a=room_x(u),b=room_x(end),c=room_z(z-.25f),d=room_z(z+.25f);
            room_surface(IT_WOOD_FLOOR,P(a,0,d),P(a,0,c),P(b,0,c),P(b,0,d),tint,tint);
            u=end;
        }
    }
}
static void divider(float x,float z,float d) {
    cuboid(x,z,0,1,d,1.45f,0x835532);
    front_tile(IT_COTTAGE_WALL,x,z+d*.5f+.01f,0,1,1.45f,0xffedd4);
    cuboid(x,z,1.45f,1.046f,d+.04f,.115f,0xe4b36b);
}
static void home_details(const Adventure *a) {
    const Story *s=&a->story;
    bool home=s->room==ROOM_HOME_1F;
    if(s->room==ROOM_NEIGHBOR || s->room==ROOM_CISSYS_HOUSE) {
        dresser(2);
        tv_stand(3);
        fixture(IT_LOFT_BOOKCASE,5,1,1,.78f,2.14f,0xc29854);
        table(3.5f,3.5f,1.88f,1.75f);
        if(s->room==ROOM_NEIGHBOR && !bag_quantity(&a->bag,BAG_SEA_MAP))top_tile(IT_SEA_MAP,3,3,.926f,.88f,.8f,0xfff6d6);
    } else {
        kitchen(home);
        divider(3,1.96f,2.93f);
        fixture(IT_LOFT_BOOKCASE,home?5:4,1,.97f,.79f,2.10f,0xc29854);
        if(!home)fixture(IT_LOFT_BOOKCASE,5,1,.97f,.79f,2.1f,0xb88944);
        tv_stand(home?6:7);
        dresser(home?7:8);
        if(home) {divider(9,1.96f,2.93f);carpet_stairs();}
        else {
            dresser(6);
            fixture(IT_LOFT_BOOKCASE,9,1,1,.75f,2.17f,0xc69453);
        }
        table(home?5.5f:7.5f,3.5f,1.9f,1.76f);
    }
    household(s->room);
    houseplant(0,6.55f);houseplant(indoor_width(s->room)-1,6.55f);
}

#include "window.inc"

static void pool_gallery(void) {
    if(eye_z<room_z(10.5f)) {
        window_wall(11.5f,10.69f,8,.22f,3.37f,11.5f,7.56f,.76f,2.35f,0xacbfcd);
        cuboid(11.5f,10.45f,0,8,.14f,.26f,0x425766);
        vista(11.5f,10.53f,.76f,7.56f,2.35f,6);
    }
    for(int i=0;i<2;i++) {
        float x=i?15.5f:7.5f;
        if(i?eye_x>room_x(x):eye_x<room_x(x))continue;
        cuboid(x,(i?8:8.1f),0,.18f,5.20f,3.36f,0xc4d3e3);
        for(int j=0;j<5;j++) {
            float side=room_x(x+(i?-.12f:.12f)),v=room_z(5.55f+j);
            room_surface(IT_RESEARCH_WALL,P(side,3.25f,v),P(side,3.25f,v+CELL),
                         P(side,.05f,v+CELL),P(side,.05f,v),0xf2f5f8,0xb5c7d4);
        }
    }
}
#pragma GCC push_options
#pragma GCC optimize ("Os")
static void lab_bed(float x,float z,float h) {
    if(!room_visible(x,z,.713f,1.8f))return;
    cuboid(x,z,0,.86f,1.82f,h-.14f,0x6d989b);
    cuboid(x,z,h-.14f,.945f,1.927f,.157f,0xdbecd9);
    cuboid(x,z,h+.019f,.841f,1.802f,.041f,0x513e29);
    for(int i=-1;i<=1;i++)
        flower_stem(x+.076f*(i&1),z+i*.59f,h+.011f,i?.41f:.467f,
                    i==1?0xf49a2c:0xff6a70);
}
static void lab_console(bool basement) {
    if(!room_visible(5.82f,1,1.25f,3.8f))return;
    // The original radar face has a dark recessed glass square. Its
    // thin phosphor trace and lit server slots are independent of daylight.
    const float u=4.497f;
    cuboid(u,1.438f,.634f,.942f,.043f,.636f,0x183649);
    cuboid(u,1.467f,1.157f,.804f,.019f,.039f,0x33818e);
    static const int8_t samples[]={1,1,2,1,1,5,0,1,2,1,1};
    for(int i=0;i<10;i++) {
        float a=room_x(u-.414f+i*.082f),b=room_x(u-.332f+i*.082f);
        float v=room_z(1.482f),lo=.743f+samples[i]*.069f,hi=.743f+samples[i+1]*.069f;
        quad(P(a,lo,v),P(b,hi,v),P(b,hi+.04f,v),P(a,lo+.04f,v),basement?0xffb26c:0x92ffdc);
    }
    for(int i=0;i<2;i++) {
        for(int j=0;j<3;j++)
            cuboid(6+i,1.435f,.348f+j*.495f,.576f,.038f,.047f,(j==i)?0x85f9d7:0x788ab7);
        cuboid(6+i,1.465f,1.667f,.753f,.066f,.118f,0x304061);
        for(int t=0;t<4;t++)
            cuboid(5.742f+i+t*.168f,1.518f,1.685f,.085f,.024f,.078f,
                   (i+t)%3==0?0xffb957:0x90e6f7);
    }
}
#pragma GCC pop_options
static void clinic_tray(float x,float z,float y,int loaded,bool lit) {
    for(int j=0;j<loaded;j++) {
        float u=room_x(x-.273f+.546f*(j%2)),v=room_z(z-.322f+.322f*(j/2));
        disc(u,y+.011f,v,.156f,.15f,lit?0xffdb72:0xab5143);
        ball_model(u,y+.146f,v,.6f);
    }
}
static void lab_details(const Adventure *a) {
    const Story *s=&a->story;
    bool basement=s->room==ROOM_LAB_B1;
    fixture(IT_RADAR,4.5f,1,1.94f,.81f,1.95f,0x788789);
    for(int x=6;x<=7;x++)fixture(x==6?IT_SERVER:IT_SERVER_ALT,x,1,.97f,.81f,1.97f,0x708183);
    lab_console(basement);
    float u=basement?2:12;
    cuboid(u,1,.003f,3.07f,1.045f,.02f,0x5c6568);
    cuboid(u,1,0,3,.95f,.875f,0xa5bcc8);
    front_tile(IT_COUNTER_EDGE,u,1.492f,.016f,3,.83f,0xffffff);
    cuboid(u,1,.825f,3.1f,1.016f,.137f,0xd0dfde);
    top_tile(basement?IT_GS_COUNTER:IT_STARTER_COUNTER,u,1,.978f,3.04f,.987f,0xffffff);
    if(basement) {
        fixture(IT_BASEMENT_PC,0,1,.958f,.75f,1.42f,0x76989a);
        top_tile(IT_LADDER_UP,0,5,.04f,1,1,0xffffff);
        for(int i=0;i<2;i++)cuboid(-.34f+i*.59f,5,0,.073f,.065f,1.86f,0xb1bfca);
        for(int i=0;i<6;i++)cuboid(-.05f,5,.21f+.308f*i,.58f,.072f,.074f,0xa9afb6);
        top_tile(IT_PAPERS,.44f,3.23f,.03f,1.87f,1.5f,0xfff6fe);
        top_tile(IT_PAPERS,4.37f,4.72f,.03f,1.91f,1.43f,0xfaffff);
        top_tile(IT_NOTES,6.23f,2.67f,.021f,.61f,.61f,0xfff9df);
        if(!a->mission) {
            disc(room_x(2),.99f,room_z(1),.26f,.19f,0x282133);
            ball_spin(room_x(2),1.201f,room_z(1),.91f,BAG_GS_BALL,0);
        }
        return;
    }
    for(int i=0;i<3;i++) {
        uint16_t id=(uint16_t[]){BD_BULBASAUR,BD_CHARMANDER,BD_SQUIRTLE}[i];
        if(a->starter==id || !room_visible(11+i,1,1.1f,.41f))continue;
        float x=room_x(11+i);
        disc(x,.994f,room_z(1),.256f,.185f,0x2f2b88);
        ball_spin(x,1.19f,room_z(1),.89f,BAG_POKE_BALL,0);
    }
    for(int i=0;i<2;i++) {
        fixture(IT_LAB_BOOKCASE,8+i,1,.982f,.79f,2.05f,0xa38649);
        lab_bed(5*i,6.5f,.664f);
        lab_bed(8+7*i,8.5f,.711f);
    }
    fixture(IT_HEALER,.5f,1.4f,1.94f,1.5f,1.7f,0x879d92);
    if(s->clinic_frame) {
        int count=party_count(&a->party);
        bool lit=clinic_bright(s->clinic_frame,count);
        cuboid(.5f,1.4f,1.7f,1.65f,1.14f,.075f,lit?0xfffee9:0x97d9cc);
        clinic_tray(.5f,1.4f,1.775f,clinic_balls(s->clinic_frame,count),lit);
    }
    fixture(IT_LAB_PC,2.5f,1,1.91f,.86f,1.26f,0x829496);
    fixture(IT_BIN,14,1,.68f,.81f,.74f,0xb0c0b6);
    // The two blocked cells beneath Ivy form the return of the worktop.
    // Keep the front of the starter table and her approach clear.
    if(room_visible(6.5f,4,.7f,1.96f)) {
        cuboid(6.5f,4.044f,0,1.922f,.974f,.78f,0x8ea4b6);
        cuboid(6.5f,4.044f,.751f,2.f,1.05f,.104f,0xd1e9e9);
        cuboid(6.5f,4.044f,.842f,2.019f,1.062f,.066f,0x435571);
        top_tile(IT_JOURNAL,6.826f,4.059f,.928f,1.07f,.684f,0xfdfbff);
        for(int j=0;j<2;j++)
            crock(5.805f+j*.263f,4.133f,.92f,.127f,.357f+j*.124f,.812f,.402f,
                  j?0x65b0d1:0x94dc79,0xfaffed);
    }
    top_tile(s->downstairs?IT_LADDER_DOWN:IT_HATCH,0,5,.015f,1,1,0xffffff);
    for(int i=0;i<10;i++) {
        int x=i+6;
        if(!room_visible(x,5,.64f,1.23f))continue;
        if(x==9) {top_tile(IT_POOL_STAIRS,9,5,.022f,.98f,.96f,0xffffff);continue;}
        cuboid(x,5,0,1,.81f,1.22f,0x8c918e);
        front_tile(IT_RESEARCH_WALL,x,5.42f,0,1,1.16f,0xffffff);
        cuboid(x,5,1.22f,1,.86f,.061f,0x585571);
        if(x==12 || x==14)front_tile(IT_NOTES,x,5.45f,.23f,.638f,.76f,0xfaffed);
    }
    // Open pool. The counter collision lies on its stone surround.
    if(!room_visible(11.5f,9,.1f,3.3f) && s->line!=LINE_LAB_GYARADOS)return;
    if(s->line==LINE_LAB_GYARADOS)pool_gallery();
    cuboid(11.5f,9.05f,0,4,2.65f,.14f,0x6d868b);
    for(int j=0;j<4;j++) {
        top_tile(IT_POOL_EDGE,10+j,8,.162f,.997f,.975f,0xf8fafa);
        top_tile(IT_POOL_EDGE,10+j,10.24f,.16f,.997f,.47f,0xe3dedf);
        if(!j || j==3)top_tile(IT_POOL_EDGE,10+j,9.25f,.17f,.987f,1.51f,0xf7efe6);
    }
    for(int x=0;x<2;x++)for(int j=0;j<2;j++) {
        int phase=((int)(clock_s*4)+x+2*j)&3;
        top_tile(IT_WATER_A+phase,11+x,8.87f+.75f*j,.194f,1,.75f,0xd7f4ff);
    }
}
// Preserve the height of the trim where windows interrupt a wall.
static void wall_strip(int mat,int x,float y,float top) {
    IndoorTexture t=indoor_tex[mat];
    int v=(int)((2.85f-top)*32/2.85f+.5f);
    int h=(int)((2.85f-y)*32/2.85f+.5f)-v;
    float left=room_x(x-.5f),right=room_x(x+.5f),z=room_z(.486f);
    tex(INDOOR_BASE+t.page,t.u,t.v+v,t.w,h,
        P(left,top,z),P(right,top,z),P(right,y,z),P(left,y,z),0xffffff,0xf6efe3);
}

static void structure(int r) {
    bool lab=r==ROOM_LAB || r==ROOM_LAB_B1;
    int w=indoor_width(r),d=indoor_height(r);
    int entry=r==ROOM_LAB_B1?-1:r==ROOM_IVY_HOUSE?4:2;
    Color varnish=lab?0x709399:0x7e4e33,trim=lab?0xb0cecd:0xd19655;
    // The lab's south end is a separate wing, with the pool visible
    // through the opening by the steps.
    if(r==ROOM_LAB) {
        cuboid(2.5f,3.5f,-.41f,6,8,.393f,varnish);
        cuboid(7,2.5f,-.41f,3,6,.393f,varnish);
        cuboid(12,4.5f,-.41f,7,10,.393f,varnish);
        cuboid(11.5f,10,-.41f,8,1,.393f,varnish);
        for(int j=8;j<=15;j++)top_tile(IT_POOL_FLOOR,j,10,0,1,1,0xe1edf4);
    } else if(r==ROOM_HOME_1F) {
        // A solid top just under the planks breaks through the floor at
        // quantized RDP depths. Only the cutaway edge needs a fascia.
        wall(room_x(-.5f),-.41f,room_z(d-.5f),w*CELL,.41f,varnish);
        house_boards(false);
    } else cuboid((w-1)*.5f,(d-1)*.5f,-.41f,w,d,.343f,varnish);
    for(int z=0;z<d;z++)for(int x=0;x<w;x++) {
        if(r==ROOM_HOME_1F && (x>=3 || z>=4))continue;
        if(!room_visible(x,z,0,1.f))continue;
        int floor=lab?IT_LAB_FLOOR:IT_WOOD_FLOOR;
        if(r==ROOM_LAB) {
            if((z==4 && x>=6 && x<=7) || (z>=6 && x>=6 && x<8) || (z>=8 && x<8))continue;
            if(z>=6 && x>=8)floor=IT_POOL_FLOOR;
        } else if((r==ROOM_HOME_1F || r==ROOM_IVY_HOUSE) && x<3 && z<4)floor=IT_TILE_FLOOR;
        Color tone=z==0?0xa3a7a8:z==1||x==0||x==w-1?0xe5d8cd:0xfff1db;
        if(lab)tone=z<2?0xb8cbdc:z<6?0xf3feff:0xe7f5ff;
        top_tile(floor,x,z,0,1,1,tone);
    }
    for(int x=0;x<w;x++) {
        if(!room_visible(x,.46f,2.16f,2.55f))continue;
        bool stairs=r==ROOM_HOME_1F && x>=w-2;
        if(stairs) {
            cuboid(x,-.535f,0,1,.116f,4.36f,x==w-1?0x432837:0xb77e53);
            if(x==w-2) {
                // The opening flares into the hall. Clear the character's
                // shoulder at the instant of the warp, even on a wide shot.
                cuboid(x-.17f,.389f,0,.66f,.162f,4.323f,0xedbb86);
                cuboid(x-.17f,.49f,2.51f,.66f,.091f,.086f,0x915334);
                cuboid(x+.127f,.43f,1.71f,.085f,.142f,2.61f,0x8d452c);
            }
            continue;
        }
        cuboid(x,.388f,2.825f,1,.162f,1.502f,lab?0xc2d5d3:0xffdba6);
        int mat=lab?IT_RESEARCH_WALL:IT_COTTAGE_WALL;
        if(lab?(r==ROOM_LAB && x%4==3):(x==1 || x==w-(r==ROOM_NEIGHBOR?2:3))) {
            float low=lab?1.14f:1.36f,high=lab?2.556f:2.385f;
            wall_strip(mat,x,0,low);
            wall_strip(mat,x,high,2.85f);
            vista(x,.51f,low,1,high-low,lab?3:2);
        } else wall_strip(mat,x,0,2.85f);
    }
    float span=w-(r==ROOM_HOME_1F?2:0);
    cuboid((span-1)*.5f,.42f,2.78f,span+.18f,.21f,.16f,trim);
    cuboid((span-1)*.5f,.49f,0,span,.11f,.165f,varnish);
    for(int i=0;i<2;i++) {
        float x=i?w-.49f:-.51f;
        cuboid(x,(d-1)*.5f,0,.116f,d,.38f,varnish);
        cuboid(x,(d-1)*.5f,.376f,.137f,d,.061f,trim);
        cuboid(x,.5f,0,.155f,.22f,2.83f,varnish);
        if(x<0?eye_x>room_x(x):eye_x<room_x(x)) {
            float side=room_x(x+(i?-.018f:.018f));
            for(int j=0;j<d;j++) {
                if(!room_visible(x,j,2.25f,2.25f))continue;
                float back=room_z(j-.5f),front=room_z(j+.5f);
                float h=4.32f;
                if(fabsf(eye_x-side)>.34f) {
                    room_surface(lab?IT_RESEARCH_WALL:IT_COTTAGE_WALL,P(side,2.85f,back),P(side,2.85f,front),
                                 P(side,.38f,front),P(side,.38f,back),0xe9dfd5,0xc6b39c);
                    quad(P(side,h,back),P(side,h,front),P(side,2.85f,front),P(side,2.85f,back),
                         lab?0xc2d5d3:0xffdba6);
                    cuboid(x,j,2.804f,.106f,1,.122f,trim);
                    cuboid(x,j,h,.106f,1,.066f,trim);
                }
            }
        }
    }
    // Near eye-level dialogue can see past the far wall. Cap its
    // edge without putting a ceiling between the camera and the actors.
    if(eye_y<4.16f)floor_rect(room_x(-.61f),4.29f,room_z(-.52f),(w+.2f)*CELL,(d+.12f)*CELL,
                               lab?0xe1eeee:0xffe6bc);
    if(entry>=0) {
        // Only the eastern pool wing continues past line seven.
        float z=r==ROOM_LAB?7:d-1;
        top_tile(lab?IT_LAB_RUG:IT_HOME_RUG,entry+.5f,z,.024f,1.99f,.99f,0xfff8ee);
        float u=room_x(entry+.5f),v=room_z(z);
        for(int i=-1;i<=1;i+=2)
            tri(P(u,.044f,v+.32f),P(u+.23f*i,.044f,v+.01f),P(u,.044f,v+.06f),0xffe9be);
    }
}


static void room_person(const Game *g,const StoryActor *who,bool speaks,bool other,float distance,float height,
                        const StoryActor *listener,float talk) {
    // Keep hips anchored. Turn the head toward the other seat, or toward
    // the visitor if they are standing at the side of the chair.
    float gaze=who->role?(who->dir<0?.21f:-.21f):0;
    if(who->sit && talk>0) {
        float angle=atan2f(listener->x-who->x,listener->z-who->z)-who->dir;
        float aim=atan2f(sinf(angle),cosf(angle));
        // When a visitor is directly behind a diner, look back over the
        // near shoulder. atan2 can otherwise choose either side of pi.
        if(fabsf(aim)>2.89f && fabsf(who->dir)>1)aim=-copysignf(1.84f,who->dir);
        gaze+=(fminf(1.84f,fmaxf(-1.84f,aim))-gaze)*talk;
    }
    Game pose={.time=g->time,.distance=distance,.seat=who->sit,
               .gaze=gaze,.dialog=-1,.wave_time=g->wave_time,.tilt=st,.yaw=atan2f(sn,cs),
               .other_mom=other,.stride=who->stride,.phase=who->phase*6.2831853f,
               .npc_stride=who->stride,.npc_phase=who->phase};
    // Look through a conversation towards the pool. Spectators at the
    // far end already have field LODs, even while Orange is in close-up.
    float x=room_x(who->x)-eye_x,z=room_z(who->z)-eye_z,y=eye_y-1;
    bool far=who->role && !speaks && !talk && x*x+y*y+z*z>12.5f*12.5f;
    actor_draw_step(&pose,who->role,who->x*CELL,height,who->z*CELL,who->dir,
                    speaks,distance>11 || far,far,0,false);
}
#include "island_rooms.inc"

static void indoor_view(const Game *g,const Adventure *a,surface_t *surface) {
    const Story *s=&a->story;
    int room=s->room;
    int w=indoor_width(room),d=indoor_height(room);
    StoryActor hero=s->hero;
    const StoryActor *actors[]={&hero,&s->host,&s->helper,&s->visitor[0],
                                &s->visitor[1],&s->visitor[2],&s->visitor[3],&s->visitor[4]};
    int count_people=3+(s->visitors>5?5:s->visitors);
    const StoryActor *host=actors[s->focus>0 && s->focus<count_people?s->focus:1];
    float talk=s->focus?s->look:0;
    // Keep the initial conversation angle as the speaker passes Orange,
    // then ease back to the room before the actor disappears at the door.
    bool departing=s->wait && !s->talk_line && host->stride>0;
    if(departing) {
        float t=fminf(1,s->elapsed*2);
        talk*=1-t*t*(3-2*t);
    }
    // Lock the small rooms to their own centre. In wider rooms slide
    // parallel to the wall only where the floor extends beyond the shot.
    bool lab=room==ROOM_LAB;
    float base=lab?11.22f:w==8 && d==6?11.55f:12.46f;
    float x=(w-1)*.5f,z=(d-1)*.5f+.48f;
    if(w>8)x=fmaxf(3.66f,fminf(w-4.66f,.84f*hero.x+.16f*x));
    if(lab) {
        // Follow the shorter western wing to its actual doorway. Ease
        // across the divider as the player heads to the pool steps.
        float south=4.962f+2.428f*ease(hero.x,5.2f,9.2f);
        z=fmaxf(2.914f,fminf(south,.86f*hero.z+.14f*z));
    }
    if(room==ROOM_HANGAR) {
        x=6.5f+.52f*(hero.x-6.5f);
        z=3.621f+.127f*(hero.z-4);
        base=13.24f;
    } else if(island_gate(room)) {
        z=fmaxf(5.09f,fminf(7.96f,.89f*hero.z+.11f*z));
        base=12.78f;
    } else if(room==ROOM_MIKAN_GYM) {
        z=fmaxf(3.61f,fminf(16.34f,hero.z-.15f));
        base=12.16f;
    }
    float range=hypotf(hero.x-host->x,hero.z-host->z);
    bool seated=host->sit>0 && talk>0;
    float close=seated?talk:fminf(1,fmaxf(0,(4-range)*.45f))*talk;
    float yaw=0;
    if(close>0) {
        x+=((hero.x+host->x)*.5f-x)*close;
        z+=((hero.z+host->z)*.5f-z)*close;
        // A table conversation is framed as a two-shot. From the
        // same side, look over the table so neither face is obscured.
        if(seated) {
            if(fabsf(hero.z-host->z)>fabsf(hero.x-host->x)*.84f) {
                // At the end of a bench look toward the inner wall. Keep
                // the cutaway side out of the background of the two-shot.
                bool end=host->x>w-1.55f || host->x<.55f;
                yaw=(end?copysignf(.921f,w*.5f-host->x):
                     host->dir<0?-1.15f:1.15f)*close;
            }
        } else if((departing?fabsf(cosf(hero.dir)):fabsf(hero.z-host->z))>.8f)yaw+=.88f*close;
    }
    float detail=seated?fminf(6.8f,4.46f+.61f*range):5.24f;
    float dist=base-(base-detail)*close;
    float pitch=.688f-(seated?.37f:.447f)*close;
    if(room==ROOM_MIKAN_GYM) {
        pitch+=.158f*(1-close);
        // Aim across the pool at the far cliff. On the inner walkway
        // a steeper shot separates two trainers standing in line.
        float side=(hero.x+host->x)*.5f-9.5f;
        if(close>0 && host->z>=14) {
            // Look across the pool from the entry deck. The opposite
            // angle points beyond the open side of the cutaway floor.
            bool guard=fabsf(side)>6;
            float rise=guard?.388f:.107f;
            pitch+=rise*close;
            if(yaw)yaw=copysignf((guard?.671f:.871f)*close,side);
            else if(host->z>17)yaw=.255f*close;
        } else if(close>0 && fabsf(side)>2.5f) {
            bool inner=yaw && fabsf(side)<6;
            float pan=inner?.805f:yaw?.57f:.395f;
            yaw=copysignf(pan*close,side);
            pitch+=(inner?.369f:.176f)*close;
            x=fminf(x,17.08f);
        }
    }
    if(seated && (host->x>w-1.55f || host->x<.55f))pitch+=.157f*close;
    if(island_mart(room) && close>0)pitch+=.15f*close;
    if(room==ROOM_ROUTE_52_GATE && close>0) {
        // Approach the officer from the aisle, away from the TV.
        yaw=-yaw;
        pitch+=.104f*close;
    } else if((room==ROOM_ROUTE_51_GATE || room==ROOM_ROUTE_53_GATE) &&
              close>0 && host->x>8 && host->z<4) {
        // Face into the booth. The open east exit and the other aisle
        // stay outside this two-shot, even with the scanner aide there.
        x-=.216f*close;
        yaw=.368f*close;
        pitch+=.166f*close;
    }
    if(room==ROOM_HANGAR) {
        pitch+=.122f*close;
        if(s->focus==2)yaw=-yaw;
    }
    float y=.805f+.1f*close;
    bool leader=room==ROOM_MIKAN_GYM && s->focus>0 && s->focus<count_people &&
                s->source[s->focus-1]==4;
    if(leader) {
        float push=ease(s->elapsed,.28f,2.68f)*close;
        x+=(host->x-x)*push*.48f;z+=(host->z-z)*push*.48f;
        y+=.21f*push;
        yaw-=.13f*push;
        pitch-=.065f*push;
        dist-=.91f*push;
    }
    if(room==ROOM_HOME_1F)y+=.348f*(1-close);
    if(s->line==LINE_LAB_GYARADOS) {
        x=.5f*(hero.x+11.5f);z=.5f*(hero.z+9.46f);
        yaw=atan2f(hero.x-11.5f,hero.z-9.46f)-1.11f;
        dist=6.15f;pitch=.345f;y=.717f;
    }
    if(s->clinic_frame) {
        float f=s->clinic_frame,left=clinic_end(party_count(&a->party))-f;
        if(lab) {f-=CLINIC_LOAD;left-=CLINIC_FACE;}
        float t=fminf(1,fminf(f,left)/(lab?25:35));
        t=t*t*(3-2*t);
        x+=((lab?1.09f:1.91f)-x)*t;
        z+=((lab?1.57f:.99f)-z)*t;
        y+=((lab?1.43f:1.98f)-y)*t;
        yaw+=(.16f-yaw)*t;pitch+=(.81f-pitch)*t;dist+=(4.22f-dist)*t;
    }
    begin_stage(g,surface,P(x*CELL,y,z*CELL),yaw,pitch,dist,44,false);
    // The largest radius over all 86 pool idle frames is 2.341 units.
    // Include the tail even when the head is outside the frame.
    bool gyarados=lab && room_visible(11.5f,9.46f,1.05f,2.46f);
    if(gyarados) {
        bool ok=monster_load(0,130,false);assert(ok);
        monster_play(0,MONSTER_IDLE,0);
    }
    if(island_bank(room))island_room(room,g->time,a);
    else {
        int template=room==ROOM_RANCH_HOUSE?ROOM_IVY_HOUSE:
                     room==ROOM_CISSYS_HOUSE?ROOM_NEIGHBOR:room;
        structure(template);
        if(room==ROOM_LAB || room==ROOM_LAB_B1)lab_details(a);
        else home_details(a);
    }
    unsigned pets=prepare_pets(a);
    if(!gyarados && !pets)monsters_unload();
    if(s->startled) {
        float high=2.08f+.16f*sinf(12.56637f*s->wait);
        cuboid(host->x,host->z,high,.075f,.075f,.092f,0xffcc34);
        cuboid(host->x,host->z,high+.156f,.084f,.084f,.289f,0xffcc34);
    }
    bool on_screen[8];
    for(int i=0;i<count_people;i++) {
        const StoryActor *m=actors[i];
        on_screen[i]=i==0 || (m->role && (island_bank(room)?
            cast_visible(room_x(m->x),0,room_z(m->z),.405f):
            room_visible(m->x,m->z,1,1.64f)));
        if(!on_screen[i])continue;
        if(island_bank(room) && m->sit>0)continue;
        Color shadow=room==ROOM_LAB || room==ROOM_LAB_B1?0x5d686b:0x70502b;
        if(room==ROOM_HOME_1F && m->x>9.5f && m->z<STAIR_FOOT) {
            int step=(int)((STAIR_FOOT-m->z)/STAIR_RUN);
            if(step>=HOUSE_STEPS)step=HOUSE_STEPS-1;
            float at=STAIR_FOOT-(step+.5f)*STAIR_RUN;
            if(m->z<.5f)at=m->z;
            disc(room_x(m->x),.022f+(step+1)*STAIR_RISE,room_z(at),.358f,.166f,0x252448);
        } else disc(room_x(m->x),room==ROOM_MIKAN_GYM?.05f:.042f,room_z(m->z),.45f,.31f,shadow);
    }
    if(gyarados) {
        float x=room_x(11.5f),z=room_z(9.35f);
        disc(x,.212f,z,.76f,.45f,0x2544a2);
        disc(x,.226f,z,.57f,.36f,0x283980);
    }
    begin_models();
    if(gyarados)monster_draw(0,11.5f*CELL,-.318f,9.46f*CELL,
                             atan2f(hero.x-11.5f,hero.z-9.46f)-.225f,2.76f,g->time);
    show_pets(pets,g->time);
    actors_begin();
    if(talk>.15f) {
        if(room==ROOM_HOME_1F) {
            actor_expression(ACT_MOM,FACE_SMILE);
            if(!s->length)actor_expression(ACT_ORANGE,FACE_SMILE);
        }
        if(lab && s->focus==1)actor_expression(ACT_IVY,s->selecting?FACE_SMILE:FACE_FOCUSED);
        if(leader)actor_expression(ACT_ORANGE,(a->islands.flags&IS_CISSY)?FACE_SMILE:FACE_FOCUSED);
    }
    for(int i=0;i<count_people;i++) {
        const StoryActor *m=actors[i];
        if(!on_screen[i])continue;
        bool speaks=i && i==s->focus && (story_speaker(s->line) || s->line==LINE_COUNT)
                    && !(s->wait && !s->talk_line);
        StoryActor model=*m;
        // Senta's home and the ranch borrow Valencia furniture. They still
        // use their own island residents, just like the rest of these rooms.
        if(i && room>=ROOM_POKECENTER_2F) {
            unsigned obj=s->source[i-1];
            int c=room==ROOM_MIKAN_GYM?challenger_id(ENCOUNTER_MIKAN_GYM,obj):0;
            if(c)model.role=shore_costume(c,m->role);
            else if(obj<16 && room_outfits[room][obj])
                model.role=actor_costume(room_outfits[room][obj]);
        }
        if(leader && i==s->focus && talk>.15f)
            actor_expression(model.role,(a->islands.flags&IS_CISSY)?FACE_SMILE:FACE_FOCUSED);
        room_person(g,&model,speaks,!a->female,dist,house_elevation(room,m->x,m->z)+(i?0:s->hop_height),
                    i?&hero:host,i && i!=s->focus?0:talk);
    }
    if(room==ROOM_MIKAN_GYM)bath_steam(SPRING_HALL,clock_s);
    finish_display();
}

#include "classroom.inc"
#include "bedroom.inc"

// Starter examination keeps the monster clear of the choice list.
static void introduction(const Game *g,const Adventure *a,surface_t *surface) {
    const Story *s=&a->story;
    int species=s->preview;
    bool menu=(s->ask && !s->text[s->offset]);
    bool ok=monster_load(0,species,false);assert(ok);
    monster_play(0,MONSTER_IDLE,0);
    float shift=menu?(s->ask==ASK_KEYBOARD?.65f:.42f):0;
    begin_stage(g,surface,P(shift,.48f,0),0,.095f,2.92f,42,false);
    float x=origin_x,z=origin_z;
    Color sky=0x346698,horizon=0xb9f7ff;
    rdpq_mode_zbuf(false,false);
    gradient(P(x-7,5,z-4),P(x+7,5,z-4),P(x+7,-1.04f,z-4),P(x-7,-1.04f,z-4),sky,horizon);
    gradient(P(x-7,-1.04f,z-4),P(x+7,-1.04f,z-4),P(x+7,-5,z-4),P(x-7,-5,z-4),0x58c3ce,0x216288);
    for(int i=0;i<12;i++) {
        float u=x-5.4f+i*.91f;
        float height=.24f+(seed(i,7)%100)*.0052f;
        tri(P(u-.99f,-1.04f,z-4),P(u,-1.04f+height,z-4),P(u+.96f,-1.04f,z-4),0x86bdbd);
    }
    for(int i=0;i<29;i++) {
        float v=-1.08f-(seed(i,2)%100)*.015f;
        float u=x-5+fmodf(g->time*(.13f+i*.002f)+i*2.61f,10);
        wall(u,v,z-3.98f,.18f+(seed(i,23)&7)*.076f,.015f,0xa5e4e3);
    }
    disc(x,-.025f,z,1.42f,1.07f,0xbfefed);
    disc(x,-.015f,z,1.366f,1.04f,0x62c6cb);
    disc(x,0,z,1.32f,.964f,0x99d9db);
    disc(x,.012f,z,.432f,.241f,0x579ba8);
    submit();
    rdpq_mode_zbuf(true,true);
    begin_models();
    float h=species==BD_BULBASAUR?.89f:1.11f;
    monster_draw(0,0,.017f,0,.42f+s->yaw+.111f*sinf(g->time*1.09f),h,g->time);
    finish_display();
}
// Borrow the same renderer and packed scenery as an outdoor visit.
// All landing effects (visited bits, weather rolls, taken items, actors)
// belong to the view. The next real crossing primes its own terrain.
static void lookout_view(const Game *g,const Story *s,int area,surface_t *surface) {
    Game view=*g;
    field_arrive(&view,area);
    view.costume=-1;
    view.title_time=0;
    view.crossing=false;
    float drift=sinf(s->elapsed*.56f);
    float side=s->hero.x<5.5f?-1:1;
    if(area==ROUTE52) {
        view.x=116.4f;view.z=184.91f;view.distance=11.62f;
        view.yaw=-.43f+.065f*side;
        view.tilt=.041f;
    } else if(area==MIKAN) {
        view.x=118.25f;view.z=69;view.distance=16.4f;
        view.yaw=.02f+.24f*side;
        view.tilt=-.174f;
    } else if(s->room==ROOM_ROUTE_52_GATE_2F) {
        view.x=side<0?97.75f:131.12f;view.z=side<0?95.82f:99.67f;
        view.distance=16.67f;view.yaw=.182f*side;view.tilt=-.129f;
    } else if(side<0) {
        view.x=96;view.z=89.8f;view.distance=12.56f;
        view.yaw=.265f;view.tilt=.053f;
    } else {
        view.x=132.4f;view.z=94.86f;view.distance=12.09f;
        view.yaw=-.275f;view.tilt=.051f;
    }
    view.yaw+=.072f*drift;
    view.distance-=.64f*ease(s->elapsed,0,1.55f);
    if(scene_district!=field_district) {
        while(!scene_prime(&view))sound_service();
        sound_service();
    }
    draw_field(&view,surface,FIELD_LOOKOUT,0);
    // Keep the remote tiles for the rest of the observation. answer()
    // rebinds the gate before it can accept a step or save.
    game=g;
}
void scene_story(const Game *g,const Adventure *a,surface_t *surface) {
    int lookout=a->mode==PLAY_ROOM?story_lookout(&a->story):0;
    if(lookout) {
        lookout_view(g,&a->story,lookout,surface);
        return;
    }
    if(a->trials.active) {trials_stage(g,a,surface);return;}
    if(a->mode==PLAY_FLYOVER) {
        // The HUD covers every pixel on the first frame. Use that time
        // to restore the terrain slots that held the classroom assets.
        // Finish any remaining pages when the shutter starts to open.
        if(story_cover(&a->story)==120) {
            game=g;
            camera(g,10,0);
        } else scene_draw(g,surface);
        return;
    }
    if(a->mode==PLAY_TITLE || a->mode==PLAY_TIMELINE) {
        Game bay=*g;
        bay.x=189.3f;bay.z=146.5f;bay.costume=-1;
        bay.distance=17.2f;bay.yaw=-.42f+.32f*sinf(a->seconds*.107f);
        bay.tilt=-.216f;bay.title_time=0;
        draw_field(&bay,surface,a->mode==PLAY_TITLE?FIELD_TITLE:FIELD_HERO,0);
        return;
    }
    // The bedroom and classroom always use the Valencia bank, even if a
    // jump from a practice/test scene bypassed the field between them.
    indoor_set_atlas((a->mode==PLAY_ROOM || a->challenger) && island_bank(a->story.room));
    light_update(g);
    bool prior=full_daylight;
    outside_daylight=prior;
    full_daylight=true;
    if(a->mode==PLAY_CLOCK || a->mode==PLAY_LECTURE)lesson_view(g,a,surface);
    else if(a->story.preview)introduction(g,a,surface);
    else if(a->story.room==ROOM_HOME_2F)bedroom(g,a,surface);
    else indoor_view(g,a,surface);
    full_daylight=prior;
}
#undef CELL
