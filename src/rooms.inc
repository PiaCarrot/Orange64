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
// Shared clipped rims for furniture and fitted fixtures.
static void fitted(float x,float z,float y,float w,float d,float h,float cut,Color color);
#include "flooring.inc"
#include "furniture.inc"

// Fanned palm fronds and a striped ceramic pot fit in a single blocked
// tile. A second crown adds height under the reception canopy.
static void potted_palm(float x,float z,Color glaze) {
    if(!room_visible(x,z,.79f,1.432f) || (cam_dist<7 && room_z(z)>focus_z+.9f))return;
    float u=room_x(x),v=room_z(z);
    disc(u,.028f,v,.601f,.494f,0x734e45);
    crock(x,z,.03f,.391f,.524f,.681f,.946f,glaze,0x6c3f25);
    crock(x,z,.478f,.421f,.108f,.952f,.995f,0xffe2ac,0x573827);
    cuboid(x,z,.554f,.078f,.079f,.927f,0x7f5532);
    for(int i=0;i<10;i++) {
        float a=i*2.40f+z,s=sinf(a),c=cosf(a);
        float h=.918f+(i%3)*.171f+(i>4?.315f:0);
        float m=i<5?.696f:.527f;
        Pt root=P(u,h-.089f,v),tip=P(u+m*c,h-.192f,v+m*s);
        Pt spine=P(u+.321f*c,h+.21f,v+.321f*s);
        if(count+5>BATCH)submit();
        int k=count;
        vertex(root,0x306432);
        vertex(spine,i<5?0x77bd4e:0xb3e165);
        vertex(tip,i<5?0x27683e:0x68a532);
        for(int side=-1;side<=1;side+=2) {
            int edge=count;
            vertex(P(spine.x+.196f*s*side,h+.101f,spine.z-.196f*c*side),
                   side<0?0x327a47:0x8ac346);
            face(k,k+1,edge);
            face(k+1,k+2,edge);
        }
    }
}
static void houseplant(float x,float z) {
    potted_palm(x,z,0xd78147);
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
static void divider(float x,float z,float d) {
    if(!room_visible(x,z,.816f,d*.83f+1))return;
    cuboid(x,z,0,.989f,d-.023f,1.43f,0x7c482e);
    front_tile(IT_COTTAGE_WALL,x,z+d*.5f+.01f,0,1,1.45f,0xffedd4);
    // Split the long kitchen-facing side into two inset panels.
    float side=x+(eye_x>room_x(x)?.496f:-.496f);
    for(int i=0;i<2;i++) {
        float v=z+(i-.5f)*d*.5f;
        cuboid(side,v,.207f,.026f,d*.5f-.12f,1.108f,0xc88244);
        cuboid(side,v,.255f,.041f,d*.5f-.201f,1.004f,0xa76036);
    }
    cuboid(x,z,.034f,1.014f,d+.026f,.123f,0x583428);
    cuboid(x,z,1.349f,1.039f,d+.019f,.118f,0x9c5933);
    cuboid(x,z,1.451f,1.066f,d+.069f,.112f,0xe4b36b);
    top_tile(IT_KOA,x,z,1.582f,1.026f,d+.019f,0xffedce);
    for(int i=-1;i<=1;i+=2)
        cuboid(x+.464f*i,z+d*.5f,.016f,.095f,.097f,1.438f,0x8a4629);
}
// Shared by the sales floor and the delivered set. The original face
// supplies the control marks behind the raised handles, oven and porthole.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static void funky_appliance(int index,float x,float z,float y) {
    if(index==3) {table_fan(x,z,y);return;}
    bool fridge=index==2,mower=index==4;
    float h=fridge?1.935f:mower?.433f:.887f;
    Color color=(Color[]){0xff934e,0xffefd8,0x8ad9df,0,0x76c766}[index];
    if(mower) {
        for(int k=-1;k<=1;k+=2) {
            float u=x+.341f*k;
            for(int j=-1;j<=1;j+=2)
                fitted(u,z+j*.218f,y,.178f,.266f,.252f,.053f,0x343042);
            cuboid(x+.278f*k,z-.317f,y+.129f,.056f,.055f,.712f,0x597189);
        }
        cuboid(x,z-.314f,y+.804f,.623f,.084f,.106f,0xe14c33);
        y+=.132f;
    } else fitted(x,z,y,.768f,.596f,.142f,.068f,0x344259);
    float base=mower?y:y+.082f;
    fitted(x,z,base,.842f,.662f,y+h-base,.076f,color);
    front_tile(IT_GL_OVEN+index,x,z+.343f,base,.709f,y+h-base,0xffffff);
    fitted(x,z,y+h-.026f,.855f,.675f,.069f,.078f,color_mix(color,0xffffdb,85));
    if(fridge) {
        fitted(x,z,y+1.279f,.853f,.681f,.044f,.078f,0x3b6a80);
        for(int j=0;j<2;j++)
            cuboid(x-.219f,z+.389f,y+.568f+j*.477f,.056f,.118f,.069f,0x365379);
        cuboid(x-.219f,z+.437f,y+.549f,.074f,.071f,.584f,0xfff1cb);
    } else if(!index) {
        cuboid(x,z+.392f,y+.584f,.508f,.108f,.063f,0xffdf9a);
        for(int j=-1;j<=1;j+=2)
            disc(room_x(x+j*.178f),y+h+.056f,room_z(z),.181f,.182f,0x344154);
    } else if(index==1) {
        // The opening is recessed in a silver hoop. The centre catches
        // a reflection above the opaque blue of the washing drum.
        float u=room_x(x),v=room_z(z+.357f),cy=y+.407f;
        if(count+25>BATCH)submit();
        int k=count;
        for(int i=0;i<8;i++) {
            float a=dx[i],b=dz[i];
            vertex(P(u+.299f*a,cy+.299f*b,v),0x394062);
            vertex(P(u+.262f*a,cy+.262f*b,v+.091f),b>0?0xfcf9db:0x7b99b6);
            vertex(P(u+.213f*a,cy+.213f*b,v+.086f),b>0?0x212d51:0x507ea6);
        }
        vertex(P(u-.085f,cy+.071f,v+.107f),0x76ddef);
        for(int i=0;i<8;i++) {
            int a=k+i*3,b=k+((i+1)&7)*3;
            face(a,b,b+1);face(a,b+1,a+1);
            face(a+1,b+1,b+2);face(a+1,b+2,a+2);
            face(a+2,b+2,k+24);
        }
    } else fitted(x,z,y+h+.026f,.448f,.387f,.084f,.079f,0x356846);
}
#pragma GCC pop_options

static void home_details(const Adventure *a) {
    const Story *s=&a->story;
    bool home=s->room==ROOM_HOME_1F;
    if(s->room==ROOM_NEIGHBOR || s->room==ROOM_CISSYS_HOUSE) {
        dresser(2);
        tv_stand(3);
        cabinet(5,.994f,.78f,2.14f,0xc98a45,true);
        table(3.5f,3.5f,1.88f,1.75f);
        if(s->room==ROOM_NEIGHBOR && !bag_quantity(&a->bag,BAG_SEA_MAP))top_tile(IT_SEA_MAP,3,3,.926f,.88f,.8f,0xfff6d6);
    } else {
        kitchen(home && !curio_purchased(a,4));
        divider(3,1.96f,2.93f);
        cabinet(home?5:4,.973f,.79f,2.1f,0xd99752,true);
        if(!home)cabinet(5,.973f,.79f,2.1f,0xb97a43,true);
        tv_stand(home?6:7);
        dresser(home?7:8);
        if(home) {divider(9,1.96f,2.93f);carpet_stairs();}
        else {
            dresser(6);
            cabinet(9,.983f,.75f,2.17f,0xd39653,true);
        }
        table(home?5.5f:7.5f,3.5f,1.9f,1.76f);
    }
    if(home)for(unsigned i=0;i<5;i++) {
        if(!curio_purchased(a,i+2))continue;
        float x=home_appliances[i].x,z=home_appliances[i].z;
        if(!room_visible(x,z,1,1.691f))continue;
        if(i==3)table_fan(x,z,.917f);
        else funky_appliance(i,x,z,0);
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
// Powder-coated cabinetry. Separate the recessed kick plate, enamel
// drawer fronts and projecting work surface even in the wide room view.
static void lab_counter(float x,float z,float w,float d,float top,int doors,Color edge) {
    float f=room_z(z+d*.5f-.031f);
    floor_rect(room_x(x-w*.5f),.017f,room_z(z-d*.5f),w*CELL,(d+.068f)*CELL,0x495865);
    cuboid(x,z,.019f,w-.217f,d-.119f,.153f,0x314253);
    cuboid(x,z,.137f,w-.078f,d-.103f,top-.237f,0x48637a);
    if(eye_z>f) {
        float step=(w-.271f)/doors;
        for(int j=0;j<doors;j++) {
            float u=room_x(x+(j-(doors-1)*.5f)*step),r=(step-.045f)*CELL*.5f;
            gradient(P(u-r,top-.173f,f),P(u+r,top-.173f,f),
                     P(u+r,.186f,f),P(u-r,.186f,f),0xc4dbe2,0x69859e);
            wall(u-.206f,top-.333f,f+.021f,.412f,.081f,0x2e4862);
        }
    }
    fitted(x,z,top-.146f,w,d,.146f,.094f,0xe0f3ef);
    wall(room_x(x-w*.5f+.087f),top-.141f,f+.059f,(w-.174f)*CELL,.068f,edge);
}

// Three rings make the return of a deep CRT case, a rounded lip and a
// recessed phosphor window. The screen is drawn on the innermost ring.
static void lab_display(float x,float z,float y,float w,float h,Color frame,Color trace) {
    float a=room_x(x),b=room_z(z);
    if(count+24>BATCH)submit();
    int k=count;
    static const int8_t sx[]={-8,8,10,10,8,-8,-10,-10};
    static const int8_t sy[]={10,10,7,-7,-10,-10,-7,7};
    for(int i=0;i<8;i++) {
        float u=w*CELL*.05f*sx[i],v=h*.05f*sy[i];
        vertex(P(a+u*.89f,y+h*.473f+v*.88f,b-w*.46f),shade(frame,i<2?176:99));
        vertex(P(a+u,y+h*.5f+v,b),shade(frame,i<3?255:i<6?181:228));
        vertex(P(a+u*.842f,y+h*.513f+v*.754f,b-.036f),i<3?0x173449:0x507485);
    }
    for(int i=0;i<8;i++) {
        int l=k+i*3,r=k+((i+1)&7)*3;
        face(l,r,r+1);face(l,r+1,l+1);
        face(l+1,r+1,r+2);face(l+1,r+2,l+2);
    }
    for(int i=1;i<7;i++)face(k+2,k+2+i*3,k+5+i*3);
    // A raised trace, a highlight and a small amber power key.
    float v=b+.015f;
    wall(a-w*.385f,y+h*.743f,v,w*.362f,.033f,0x7299ac);
    wall(a+w*.264f,y+h*.045f,b+.019f,w*.109f,.053f,0xffb25d);
    if(w<1.18f) {
        for(int i=0;i<4;i++) {
            float u=a-w*.389f;
            wall(u,y+h*(.281f+.117f*i),v,w*((i&1)?.414f:.588f),.048f,trace);
        }
        return;
    }
    static const int8_t sample[]={1,1,3,0,6,-1,2,1,1};
    for(int i=0;i<8;i++) {
        float l=a+w*(i-4)*.103f,r=l+w*.103f;
        float lo=y+h*(.42f+.051f*sample[i]),hi=y+h*(.42f+.051f*sample[i+1]);
        quad(P(l,lo,v),P(r,hi,v),P(r,hi+.069f,v),P(l,lo+.069f,v),trace);
    }
}

// Raked keyboard with a raised space bar and two banks of keys.
static void lab_keys(float x,float z,float y,float w) {
    cuboid(x,z,y,w,.312f,.05f,0x435572);
    for(int j=0;j<3;j++) {
        float h=y+.088f-j*.012f;
        float d=room_z(z-.092f+j*.088f);
        floor_rect(room_x(x-w*.425f),h,d-.032f,w*.78f,.066f,0xe4ebdc);
        floor_rect(room_x(x+w*.239f),h,d-.032f,w*.159f,.066f,j==2?0xf6a34c:0x9dc1d3);
    }
}

static void lab_computer(float x,float f,float y,bool wide,Color signal) {
    float u=x-(wide?.247f:0),w=wide?1.062f:.727f;
    cuboid(u,f-.532f,y,w*.79f,.41f,.148f,0x3e5365);
    lab_display(u,f-.343f,y+.107f,w,w*.89f,0xd9eee8,signal);
    lab_keys(u,f-.169f,y+.01f,w*.876f);
    if(!wide)return;
    // Removable media drive, low vent and read lamp.
    float t=x+.585f;
    fitted(t,f-.458f,y,.421f,.635f,.833f,.048f,0x8dabb9);
    for(int j=0;j<3;j++)
        wall(room_x(t-.144f),y+.197f+j*.2f,room_z(f-.127f),.368f,.067f,0x324159);
    wall(room_x(t+.021f),y+.375f,room_z(f-.107f),.141f,.079f,0xffb76b);
}

// Glass shoulders, pale stopper and a stripe of reflected light.
static void lab_reagent(float x,float z,float y,float h,Color c) {
    float r=.108f+h*.162f;
    disc(room_x(x),y+.013f,room_z(z),r+.041f,r,0x546b79);
    crock(x,z,y+.019f,r,h*.754f,.872f,.49f,c,0xddffff);
    cuboid(x,z,y+h*.758f,r*.838f,r*.838f,h*.224f,0xffe7be);
    wall(room_x(x)-r*.53f,y+h*.292f,room_z(z)+r*.93f,.047f,h*.24f,0xfff6c8);
}

// Open, recessed shelves frame the bound books and sample jars.
static void lab_case(float x,float front,bool books) {
    if(!room_visible(x,front-.39f,1.19f,2.12f))return;
    Color trim=books?0xaa663f:0x4a7e9e;
    float z=front-.38f;
    lab_counter(x,z,1.935f,.79f,.771f,2,trim);
    cuboid(x,z-.299f,.756f,1.859f,.163f,1.512f,0x29435a);
    for(int j=-1;j<=1;j+=2)
        cuboid(x+.887f*j,z,.763f,.116f,.712f,1.546f,trim);
    for(int j=0;j<2;j++) {
        float y=.778f+.739f*j;
        if(books || !j) {
            for(int i=0;i<5;i++) {
                float u=x-.631f+i*.313f;
                float h=.441f+.064f*((i+2*j)%4);
                static const Color cloth[]={0x318698,0xf58956,0x598397,0xdcc17e,0xbd5153,0x77b3af};
                float a=room_x(u),b=room_z(z+.263f);
                Color c=cloth[(i+j)%6];
                gradient(P(a-.185f,y+h,b),P(a+.185f,y+h,b),P(a+.185f,y,b),P(a-.185f,y,b),
                         c,shade(c,176));
                floor_rect(a-.185f,y+h,b-.318f,.37f,.318f,c);
                wall(a-.108f,y+h-.148f,b+.028f,.216f,.079f,0xffecb8);
            }
        } else {
            for(int i=0;i<4;i++) {
                static const Color bottle[]={0x72ebc1,0xff9964,0x57c4df,0xdbc0fc};
                int n=(i+(x>6?2:0))&3;
                lab_reagent(x-.607f+.398f*i,z+.077f,y,.393f+.079f*n,bottle[n]);
            }
        }
        fitted(x,z,y+.646f,1.917f,.754f,.093f,.059f,trim);
    }
    fitted(x,z,2.227f,1.96f,.807f,.123f,.068f,books?0xe5a965:0xe0f6ed);
    wall(room_x(x-.654f),2.186f,room_z(front+.012f),1.674f,.052f,0xffe6a9);
}

static void lab_bed(float x,float z,float h) {
    if(!room_visible(x,z,.713f,1.8f))return;
    floor_rect(room_x(x-.449f),.017f,room_z(z-.897f),1.154f,2.45f,0x52686c);
    cuboid(x,z,.012f,.787f,1.698f,h-.181f,0x4a8185);
    fitted(x,z,h-.183f,.934f,1.914f,.19f,.125f,0xd8edcf);
    floor_rect(room_x(x-.382f),h+.019f,room_z(z-.85f),.978f,2.178f,0x513e29);
    for(int j=0;j<3;j++) {
        float u=room_x(x)+.089f*(j-1),v=room_z(z)+(j-1)*.711f;
        float top=h+.47f+.123f*(j==1);
        if(count+23>BATCH)submit();
        int k=count;
        vertex(P(u,h+.041f,v),0x205842);
        for(int i=0;i<6;i++) {
            int n=((i*4+1)/3+j)&7;
            float a=dx[n]*.423f,b=dz[n]*.423f;
            vertex(P(u+a,top-.226f+(i&1)*.146f,v+b),i&1?0x71c669:0x96d464);
            vertex(P(u+.524f*a-b*.42f,top-.078f,v+.524f*b+a*.42f),0x489344);
            face(k,k+1+i*2,k+2+i*2);
        }
        // Fluted flower cup with a gold centre. Its lower point sits
        // between the leaves so no detached diamond shows in profile.
        Color petal=j==2?0xff9335:0xf65b68;
        vertex(P(u,top+.031f,v),0xffdf74);
        vertex(P(u,top-.194f,v),shade(petal,179));
        for(int i=0;i<8;i++) {
            float r=i&1?.218f:.312f;
            vertex(P(u+r*dx[i],top+(i&1?.035f:.146f),v+r*dz[i]),i&1?petal:0xffb781);
        }
        for(int i=0;i<8;i++) {
            int a=k+15+i,b=k+15+((i+1)&7);
            face(k+13,a,b);face(k+14,b,a);
        }
    }
}

static void lab_console(bool basement,bool gallery) {
    if(!room_visible(5.82f,1,1.25f,3.8f))return;
    // The return hides the cabinet plinths from the pool. Retain the
    // raised monitor and lit controls against their original GBC panels.
    if(gallery) {
        bindings(IT_RADAR,room_x(3.551f),room_z(.544f),0,1.898f*CELL,.773f*CELL,2.03f,0x688596);
        lab_display(4.5f,1.391f,.877f,1.278f,1.056f,0xb0cdd6,0x89ffd4);
        for(int i=0;i<2;i++) {
            bindings(i?IT_SERVER_ALT:IT_SERVER,room_x(5.527f+i),room_z(.544f),
                     0,.957f*CELL,.917f*CELL,2.211f,0x6585a3);
            wall(room_x(5.683f+i),1.397f,room_z(1.485f),.207f,.095f,0xfbb261);
        }
        return;
    }
    // A pulse monitor flanked by tuning wheels. Two tape servers keep
    // their original indicators and alternating bay order.
    if(room_visible(4.5f,1,1,1.858f)) {
        lab_counter(4.5f,1,1.95f,.957f,.77f,2,0x326f8a);
        fitted(4.5f,.893f,.769f,1.894f,.701f,1.264f,.123f,0x657f94);
        lab_display(4.5f,1.338f,.877f,1.278f,1.056f,0xb0cdd6,basement?0xffb66a:0x89ffd4);
        for(int i=-1;i<=1;i+=2) {
            for(int j=0;j<2;j++) {
                float a=room_x(4.5f+i*.762f),b=room_z(1.291f);
                float y=1.218f+.42f*j;
                for(int k=0;k<8;k++) {
                    int l=(k+1)&7;
                    tri(P(a+dx[k]*.156f,y+dz[k]*.156f,b),P(a+dx[l]*.156f,y+dz[l]*.156f,b),
                        P(a,y,b+.123f),k<4?0xb2cdd5:0x364960);
                }
            }
        }
    }
    for(int i=0;i<2;i++) {
        float x=6+i;
        if(!room_visible(x,1,1.12f,1.504f))continue;
        fitted(x,1,.014f,.968f,.913f,2.141f,.057f,0x405978);
        front_tile(i?IT_SERVER_ALT:IT_SERVER,x,1.474f,.14f,.838f,1.91f,0xffffff);
        for(int j=0;j<3;j++) {
            float y=.254f+j*.472f;
            cuboid(x,1.489f,y,.705f,.084f,.164f,0x88a5ae);
            wall(room_x(x-.31f),y+.043f,room_z(1.543f),.199f,.079f,
                 j==i?0x76ffce:0xfaaa63);
        }
        fitted(x,1,2.113f,.966f,.974f,.127f,.059f,0x9dbfc8);
    }
}

static void lab_healer(bool lit,int loaded) {
    if(!room_visible(.5f,1.4f,.953f,2.12f))return;
    fitted(.5f,1.426f,.009f,1.968f,1.543f,.022f,.193f,0x516371);
    fitted(.5f,1.405f,.024f,1.862f,1.406f,.216f,.184f,0x384e61);
    fitted(.5f,1.398f,.197f,1.908f,1.431f,1.209f,.161f,0x8ea9b8);
    front_tile(IT_HEALER,.5f,2.13f,.224f,1.507f,1.179f,0xffffff);
    // Recessed service hatch with a raised two-tone badge.
    fitted(.5f,2.128f,.428f,1.029f,.118f,.721f,.054f,0x354556);
    float a=room_x(.5f),b=room_z(2.205f);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        tri(P(a+.24f*dx[i],.773f+.24f*dz[i],b),P(a+.24f*dx[j],.773f+.24f*dz[j],b),
            P(a,.773f,b+.031f),i<4?0xfc5e57:0xfff5cf);
    }
    wall(a-.26f,.736f,b+.047f,.52f,.078f,0x252c48);
    wall(a-.068f,.706f,b+.068f,.136f,.134f,0xffefc7);
    fitted(.5f,1.4f,1.401f,1.953f,1.496f,.19f,.17f,0xcd514e);
    fitted(.5f,1.4f,1.577f,1.928f,1.48f,.12f,.18f,0xffeed5);
    fitted(.5f,1.4f,1.688f,1.658f,1.229f,.074f,.149f,0x45637a);
    fitted(.5f,1.4f,1.751f,1.431f,1.102f,.039f,.121f,lit?0xfff5b3:0x8ddfcf);
    for(int j=0;j<6;j++) {
        float u=room_x(.227f+.546f*(j%2)),v=room_z(1.078f+.322f*(j/2));
        disc(u,1.802f,v,.212f,.187f,j<loaded?0xffbf72:0x387781);
        disc(u,1.819f,v,.152f,.133f,j<loaded?0xb5394a:0x215162);
        cuboid(-.125f+j*.25f,2.162f,1.44f,.156f,.058f,.089f,
               lit?0xfff9ab:j<loaded?0xa1ffff:0x872b45);
    }
    for(int j=-1;j<=1;j+=2)
        fitted(.5f+j*.793f,1.389f,1.688f,.171f,.966f,.237f,.063f,0xfffbed);
    cuboid(.5f,.773f,1.701f,1.219f,.196f,.277f,0x376380);
    wall(room_x(.056f),1.806f,room_z(.887f),1.147f,.103f,lit?0xffbe36:0x92f3ce);
}

static void lab_dock(float x,float z,float y,Color rim) {
    float a=room_x(x),b=room_z(z);
    disc(a,y+.013f,b,.421f,.356f,0x35455d);
    crock(x,z,y+.017f,.343f,.118f,1,.826f,rim,0x2f425d);
    disc(a,y+.149f,b,.201f,.198f,0x263246);
    cuboid(x,z+.32f,y+.024f,.211f,.083f,.065f,rim);
}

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
    bool gallery=s->line==LINE_LAB_GYARADOS;
    lab_console(basement,gallery);
    float u=basement?2:12;
    if(room_visible(u,1,.667f,2.313f)) {
        lab_counter(u,1,2.986f,.973f,.959f,3,basement?0xb5814c:0x3966aa);
        top_tile(basement?IT_GS_COUNTER:IT_STARTER_COUNTER,u,1,.976f,2.817f,.862f,0xffffff);
    }
    if(basement) {
        lab_counter(0,1,.938f,.968f,.847f,1,0x50828f);
        lab_computer(0,1.457f,.852f,false,0xfab35d);
        top_tile(IT_LADDER_UP,0,5,.04f,1,1,0xffffff);
        for(int i=0;i<2;i++)cuboid(-.34f+i*.59f,5,0,.073f,.065f,1.86f,0xb1bfca);
        for(int i=0;i<6;i++)cuboid(-.05f,5,.21f+.308f*i,.58f,.072f,.074f,0xa9afb6);
        top_tile(IT_PAPERS,.44f,3.23f,.03f,1.87f,1.5f,0xfff6fe);
        top_tile(IT_PAPERS,4.37f,4.72f,.03f,1.91f,1.43f,0xfaffff);
        top_tile(IT_NOTES,6.23f,2.67f,.021f,.61f,.61f,0xfff9df);
        if(!a->mission) {
            lab_dock(2,1,.976f,0xf0b958);
            ball_spin(room_x(2),1.334f,room_z(1),.91f,BAG_GS_BALL,0);
        }
        return;
    }
    for(int i=0;i<3;i++) {
        uint16_t id=(uint16_t[]){BD_BULBASAUR,BD_CHARMANDER,BD_SQUIRTLE}[i];
        if(!room_visible(11+i,1,1.251f,.65f))continue;
        lab_dock(11+i,1,.976f,(Color[]){0x76dba2,0xfa8656,0x64caff}[i]);
        if(a->starter!=id)ball_spin(room_x(11+i),1.328f,room_z(1),.89f,BAG_POKE_BALL,0);
    }
    lab_case(8.5f,1.422f,true);
    for(int i=0;i<2;i++) {
        if(!gallery)lab_bed(5*i,6.5f,.664f);
        lab_bed(8+7*i,8.5f,.711f);
    }
    // The western wing is almost entirely screened by the gallery.
    if(gallery) {
        if(room_visible(.5f,1.4f,.953f,2.12f))
            bindings(IT_HEALER,room_x(-.457f),room_z(.656f),0,1.914f*CELL,
                     1.487f*CELL,1.847f,0x87a59a);
    } else {
        int party=party_count(&a->party);
        int loaded=clinic_balls(s->clinic_frame,party);
        bool lit=clinic_bright(s->clinic_frame,party);
        lab_healer(lit,loaded);
        if(loaded)clinic_tray(.5f,1.4f,1.834f,loaded,lit);
    }
    if(room_visible(2.5f,1,.87f,1.85f)) {
        if(gallery)cuboid(2.5f,1,0,1.92f,.865f,.852f,0x829496);
        else lab_counter(2.5f,1,1.937f,.934f,.852f,2,0x487f90);
        lab_computer(2.5f,1.431f,.86f,true,0x96efc2);
    }
    if(room_visible(14,1,.38f,.72f)) {
        crock(14,1,.017f,.401f,.688f,.717f,.944f,0x859da4,0x4c5a66);
        crock(14,1,.681f,.423f,.106f,1,1,0xcde6dd,0x394b5d);
    }
    // The two blocked cells beneath Ivy form the return of the worktop.
    // Keep the front of the starter table and her approach clear.
    if(!gallery && room_visible(6.5f,4,.7f,1.96f)) {
        lab_counter(6.5f,4.044f,1.976f,.948f,.893f,2,0x3b6685);
        cuboid(6.846f,4.074f,.898f,1.037f,.642f,.073f,0x80463d);
        top_tile(IT_JOURNAL,6.846f,4.074f,.987f,1.008f,.64f,0xfdfbff);
        lab_reagent(5.823f,4.166f,.896f,.489f,0x73dfac);
        lab_reagent(6.109f,3.912f,.896f,.626f,0x63aadb);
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
    // Behind the divider the two blocked columns between wings used to
    // expose the backdrop. Finish them as a low laboratory storage unit.
    if(!gallery && room_visible(6.5f,6.5f,.55f,2.15f)) {
        lab_counter(6.5f,6.468f,1.969f,2.035f,.839f,2,0x36868e);
        cuboid(6.933f,6.356f,.842f,.823f,.758f,.047f,0x446880);
        top_tile(IT_NOTES,6.933f,6.356f,.905f,.731f,.682f,0xf7fbff);
        fitted(6.002f,6.477f,.843f,.76f,1.456f,.091f,.077f,0x7fabbe);
        for(int j=0;j<3;j++)
            lab_reagent(5.901f+.24f*(j&1),6.014f+.465f*j,.944f,.668f-.109f*j,
                        j==1?0x389ed2:0x64cda1);
    }
    // Open pool. The counter collision lies on its stone surround.
    if(!gallery && !room_visible(11.5f,9,.1f,3.3f))return;
    if(gallery)pool_gallery();
    // Enamel coping rises above the water on all four sides. Keep its
    // inner lip below the staged creature's head and out of Orange's shot.
    fitted(11.5f,8.97f,.007f,3.986f,2.908f,.149f,.112f,0x317295);
    for(int i=0;i<2;i++) {
        float x=i?13:10;
        fitted(x,8.97f,.148f,.987f,2.889f,.198f,.103f,0xd0ebed);
        fitted(11.5f,i?10.214f:8.012f,.149f,1.996f,i?.412f:.961f,.196f,.064f,0xb4d6e7);
        // Warm grab rails sit over the blocked east and west returns.
        float u=x+(i?.138f:-.138f);
        for(int j=-1;j<=1;j+=2) {
            disc(room_x(u),.366f,room_z(9.23f+j*.4f),.141f,.134f,0x396282);
            cuboid(u,9.23f+j*.4f,.355f,.094f,.105f,.324f,0x7b96ac);
        }
        fitted(u,9.23f,.641f,.131f,.942f,.094f,.053f,0xf2ac40);
        cuboid(x+(i?-.387f:.387f),9.197f,.343f,.074f,1.538f,.047f,0x3182aa);
    }
    for(int x=0;x<2;x++)for(int j=0;j<2;j++) {
        int phase=((int)(clock_s*4)+x+2*j)&3;
        top_tile(IT_WATER_A+phase,11+x,8.87f+.75f*j,.194f,1,.75f,0xd7f4ff);
    }
}
#pragma GCC pop_options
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
    // Only the cutaway edges need a fascia. A solid top just under the
    // planks breaks through at quantized RDP depths and wastes fill.
    if(r==ROOM_LAB) {
        floor_edge(0,8,8,varnish);
        floor_edge(8,11,8,varnish);
        float x=room_x(7.5f),rear=room_z(7.5f),end=room_z(10.5f);
        quad(P(x,0,rear),P(x,0,end),P(x,-.41f,end),P(x,-.41f,rear),shade(varnish,190));
        RoomEdges e={0,1,16,11};
        paving(e,IT_LAB_FLOOR,0,1,8,8,0xf3fcff);
        paving(e,IT_LAB_FLOOR,8,1,16,6,0xf3fcff);
        paving(e,IT_POOL_FLOOR,8,6,16,11,0xe4f9ff);
    } else {
        floor_edge(0,d,w,varnish);
        if(!lab)house_boards(r,w,d);
        else paving((RoomEdges){0,1,w,d},IT_LAB_FLOOR,0,1,w,d,0xe8f5ff);
    }
    int right_window=w-(r==ROOM_NEIGHBOR?2:r==ROOM_HOME_1F?4:3);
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
        int mat=lab?IT_RESEARCH_WALL:IT_COTTAGE_WALL;
        if(lab?(r==ROOM_LAB && x%4==3):(x==1 || x==right_window)) {
            float low=lab?1.14f:1.36f,high=lab?2.556f:2.385f;
            wall_strip(mat,x,0,low);
            wall_strip(mat,x,high,2.85f);
            vista(x,.51f,low,1,high-low,lab?3:2);
        } else wall_strip(mat,x,0,2.85f);
    }
    float span=w-(r==ROOM_HOME_1F?2:0);
    float middle=(span-1)*.5f;
    float left=room_x(-.5f),right=room_x(span-.5f),v=room_z(.468f);
    gradient(P(left,4.32f,v),P(right,4.32f,v),P(right,2.82f,v),P(left,2.82f,v),
             lab?0x7799ae:0xb17d56,lab?0xd6eeef:0xffe6b4);
    cuboid(middle,.416f,4.238f,span+.12f,.192f,.136f,varnish);
    for(int x=1;x<span;x+=3) {
        if(lab) {
            cuboid(x,.517f,3.36f,1.641f,.175f,.198f,0x547189);
            wall(room_x(x-.717f),3.407f,room_z(.621f),1.434f*CELL,.111f,0xd7fffd);
        } else cuboid(x-.5f,.488f,2.873f,.098f,.118f,1.372f,varnish);
    }
    cuboid((span-1)*.5f,.42f,2.78f,span+.18f,.21f,.16f,trim);
    cuboid((span-1)*.5f,.49f,0,span,.11f,.165f,varnish);
    for(int i=0;i<2;i++) {
        float x=i?w-.49f:-.51f;
        int end=r==ROOM_LAB?(i?11:8):d;
        int start=r==ROOM_HOME_1F && i?0:1;
        float mid=(end+start-1)*.5f;
        cuboid(x,mid,0,.116f,end-start,.38f,varnish);
        cuboid(x,mid,.376f,.137f,end-start,.061f,trim);
        cuboid(x,.5f,0,.155f,.22f,4.32f,varnish);
        if(x<0?eye_x>room_x(x):eye_x<room_x(x)) {
            float side=room_x(x+(i?-.018f:.018f));
            if(fabsf(eye_x-side)<=.34f)continue;
            cuboid(x,mid,2.78f,.106f,end-start,.16f,trim);
            cuboid(x,mid,4.238f,.112f,end-start,.136f,varnish);
            for(int j=start;j<end;j++) {
                if(!room_visible(x,j,2.25f,2.25f))continue;
                float back=room_z(j-.5f),front=room_z(j+.5f);
                room_surface(lab?IT_RESEARCH_WALL:IT_COTTAGE_WALL,P(side,2.85f,back),P(side,2.85f,front),
                             P(side,0,front),P(side,0,back),0xe9dfd5,0xc6b39c);
                gradient(P(side,4.32f,back),P(side,4.32f,front),P(side,2.85f,front),P(side,2.85f,back),
                         lab?0x668399:0x9b6c4c,lab?0xbdd6dd:0xf7cf9a);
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
        bound_mat(lab?IT_LAB_RUG:IT_HOME_RUG,entry+.5f,z,.025f,1.99f,.99f,0xf5e9df);
    }
}


static void room_person(const Game *g,const StoryActor *who,bool speaks,bool other,float distance,float height,
                        const StoryActor *listener,float talk,float far_limit) {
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
    Game pose={.time=g->time,.distance=distance,.seat=who->sit,.conversation=talk,
               .gaze=gaze,.dialog=-1,.wave_time=g->wave_time,.tilt=st,.yaw=atan2f(sn,cs),
               .other_mom=other,.stride=who->stride,.phase=who->phase*6.2831853f,
               .npc_stride=who->stride,.npc_phase=who->phase};
    // Look through a conversation towards the pool. Spectators at the
    // far end already have field LODs, even while Orange is in close-up.
    float x=room_x(who->x)-eye_x,z=room_z(who->z)-eye_z,y=eye_y-1;
    bool far=who->role && !speaks && !talk && x*x+y*y+z*z>far_limit*far_limit;
    actor_draw_step(&pose,who->role,who->x*CELL,height,who->z*CELL,who->dir,
                    speaks,distance>11 || far,far,0,STANCE_GROUND);
}
#include "north_actions.h"
#include "island_rooms.inc"
#include "north_lens.inc"

// The opening conversation happens on the same four marks every time.
// Keep the crucible left of the actors and let the kiln light the wide shot.
static Lens workshop_lens(const Story *s,int count,int *speaker) {
    if(s->line!=LINE_COUNT)return (Lens){0};
    float push=ease(s->elapsed,.06f,2.49f);
    switch(s->talk_line) {
        case ISLE_MateosHouseBrockText1:
        case ISLE_MateosHouseBrockText1_Part2:
        case ISLE_MateosHouseBrockText2:
            if(s->talk_line==ISLE_MateosHouseBrockText1_Part2 ||
               (s->talk_line==ISLE_MateosHouseBrockText1 && s->page_number==1))
                *speaker=radio_slot(s,count,7);
            return (Lens){5.86f,1.03f,8.57f,.57f,.32f,5.48f};
        case ISLE_MateosHouseBrockText3:
        case ISLE_MateosHouseBrockText5:
        case ISLE_MateosHouseBrockText6:
        case ISLE_MateosHouseBrockText7:
            return (Lens){5.58f,1.15f,8.97f,-.49f,.199f,4.39f};
        case ISLE_MateosHouseBrockText4:
            return (Lens){5.98f,1.29f+.08f*push,8.03f,-1.22f+.05f*push,.19f,4.55f-.62f*push};
        case ISLE_MateosHouseBrockText8:
            return (Lens){5.66f,1.08f,8.61f,.51f,.31f,5.14f};
        default:return (Lens){0};
    }
}

static void indoor_view(const Game *g,const Adventure *a,surface_t *surface) {
    const Story *s=&a->story;
    int room=s->room;
    int w=indoor_width(room),d=indoor_height(room);
    StoryActor hero=s->hero;
    enum { ROOM_PEOPLE=3+sizeof(s->visitor)/sizeof(s->visitor[0]) };
    const StoryActor *actors[ROOM_PEOPLE]={&hero,&s->host,&s->helper};
    int count_people=3+s->visitors;
    assert(count_people<=ROOM_PEOPLE);
    for(int i=3;i<count_people;i++)actors[i]=&s->visitor[i-3];
    int focus=s->focus;
    // A closing input clears the controller's focus immediately. Follow
    // the last speaker only as the service-room lens pulls back out.
    if(!focus && s->look>.003f && s->object && !s->background &&
       (clinic(room) || shop_counter(room) || room==ROOM_POKECENTER_2F))
        for(int i=1;i<count_people;i++)if(s->source[i-1]==s->object) {focus=i;break;}
    const StoryActor *host=actors[focus>0 && focus<count_people?focus:1];
    float talk=focus?s->look:0;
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
    if(room==ROOM_KINNOW_MART) {
        x=5.5f+.432f*(hero.x-5.5f);
        z=3.92f;
        base=14.026f;
    } else if(clinic(room) || shop_counter(room)) {
        // A small parallel pan keeps the couch in view on entry without
        // dropping the south edge of the runner or losing the upstairs sign.
        x=4.5f+fmaxf(-.618f,fminf(.618f,(hero.x-4.5f)*.212f));
        z=3.951f;
        base=13.927f;
    } else if(room==ROOM_HANGAR) {
        x=6.5f+.52f*(hero.x-6.5f);
        z=3.621f+.127f*(hero.z-4);
        base=13.24f;
    } else if(cable_station(room)) {
        // Show the dock and the exit carpet together from the lobby.
        // Push north with the passenger while the attendant steps aside.
        x=6+.438f*(hero.x-6);
        z=7.226f+.196f*(hero.z-9);
        base=15.59f;
    } else if(island_gate(room)) {
        z=fmaxf(5.09f,fminf(7.96f,.89f*hero.z+.11f*z));
        base=12.78f;
    } else if(room==ROOM_MIKAN_GYM) {
        z=fmaxf(3.61f,fminf(16.34f,hero.z-.15f));
        base=12.16f;
    } else if(room==ROOM_RADIO_B1) {
        // Keep the whole arrow junction legible during automatic travel.
        x=fmaxf(3.5f,fminf(35.5f,hero.x));
        z=fmaxf(2.22f,fminf(36.68f,hero.z-.07f));
        base=14.33f;
    } else if(room>=ROOM_RADIO_B2 && d>=10) {
        base=room==ROOM_RADIO_B2?13.99f:13.28f;
        z=fmaxf(4.28f,fminf(d-3.23f,hero.z-.61f));
        if(room==ROOM_MATEOS_HOUSE || room==ROOM_RADIO_LOBBY)z=fmaxf(5,z);
    } else if(room==ROOM_GLASSBLOWERS_HOUSE_1 || room==ROOM_GLASSBLOWERS_HOUSE_2) {
        z=4.46f;base=11.19f;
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
    if(radio_room(room))pitch+=(room==ROOM_RADIO_B1?.278f:.147f)*(1-close)+.302f*close;
    else if(cable_station(room)) {
        if(host->x==6 && close>0)yaw=.637f*close;
        // Keep Orange visible beyond the ticket counter even if the
        // attendant is still standing on the near side of the gate.
        float behind=fminf(1,fmaxf(0,6.93f-hero.z))*(1-close);
        yaw+=.403f*behind;
        pitch+=.080f*close+.163f*behind;
    } else if(room>=ROOM_MILLSWEET_LAB && d>=10)pitch+=.107f+.086f*close;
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
    if(clinic(room) || shop_counter(room))pitch+=.053f*(1-close);
    if(clinic(room) && seated && host->x==0) {
        // Look in across the cushions. Separate the two profiles even
        // when both Sunburst passengers or the seated player are visible.
        bool both=hero.sit>0;
        bool south=hero.z>host->z+.43f;
        yaw=(both?1.51f:hero.x<.35f?1.076f:south?.087f:.545f)*close;
        pitch+=(both?-.16f:south?.144f:-.035f)*close;
        dist+=(both?-.287f:.112f)*close;
        if(!both && host->z>6.5f) {
            x+=.172f*close;
            z-=.188f*close;
            pitch+=.108f*close;
        }
    } else if(room==ROOM_KINNOW_CENTER && seated && host->x==8 && hero.sit>0) {
        // Keep the vase clear of the near seat. From the two side seats
        // look along the other diagonal to separate both profiles.
        yaw=(hero.x>host->x?-.505f:.294f)*close;
        pitch+=.104f*close;
    } else if(clinic(room) && close>0 && host->z<2) {
        yaw=.562f*close;
        pitch+=.048f*close;
    } else if(room==ROOM_POKECENTER_2F && close>0 && yaw) {
        // Stay inside the bay when asking a link attendant about a service.
        yaw=.58f*close;
        pitch+=.082f*close;
    } else if((room==ROOM_KINNOW_MAIL || room==ROOM_KINNOW_SKATE) && close>0) {
        if(host->z<2) {
            yaw=(room==ROOM_KINNOW_MAIL?-.59f:.59f)*close;
            pitch+=.08f*close;
        } else pitch+=.144f*close;
    } else if(island_mart(room) && close>0) {
        // Look over the low shelf if either participant is in a back aisle.
        pitch+=(host->x>4?.243f:.143f)*close;
        if(host->x>4 && yaw)yaw=.748f*close;
        if(host->x<2) {
            // The Buy / Sell prompt needs the right side of this shot.
            x+=(hero.x>2?.705f:.344f)*close;
            dist+=.33f*close;
            if(hero.x>2)yaw=.224f*close;
        }
    }
    if(north_gate(room) && close>0) {
        // Approach the officer from the aisle, away from the TV.
        yaw=-yaw;
        pitch+=.104f*close;
    } else if((room==ROOM_ROUTE_51_GATE || room==ROOM_ROUTE_53_GATE || east_gate(room)) &&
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
    if(clinic(room) && seated && host->x==0 && hero.sit>0)y-=.239f*close;
    if(room==ROOM_RADIO_B1 && close>0 && s->focus>0 && s->focus<count_people &&
       s->source[s->focus-1]==9) {
        // Namba works against the east console. Look down the clear aisle
        // on his west side, even when approached from the north or south.
        float dz=hero.z-host->z;
        float angle=dz>.55f?-.94f:dz<-.55f?-2.18f:-.49f;
        yaw=angle*close;
        pitch-=.107f*close;
        dist-=1.19f*close;
        y+=.215f*close;
        x+=.123f*(host->x-hero.x)*close;
        z+=.123f*(host->z-hero.z)*close;
    }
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
    int speaker=s->focus;
    bool studio=false;
    if(room==ROOM_MATEOS_HOUSE) {
        Lens shot=workshop_lens(s,count_people,&speaker);
        if(shot.distance>0) {
            float enter=ease(talk,0,1);
            x+=(shot.x-x)*enter;y+=(shot.y-y)*enter;z+=(shot.z-z)*enter;
            yaw+=(shot.yaw-yaw)*enter;pitch+=(shot.pitch-pitch)*enter;
            dist+=(shot.distance-dist)*enter;
        }
    } else if(room==ROOM_RADIO_B2) {
        Lens shot=radio_lens(s,actors,count_people,&speaker);
        if(shot.distance>0) {
            studio=true;
            x=shot.x;y=shot.y;z=shot.z;
            yaw=shot.yaw;pitch=shot.pitch;dist=shot.distance;
        }
    }
    // Swing out of the two-shot as Orange turns. This turn is visual only,
    // so her interaction direction and collision stay with the leader.
    float reach=0;
    if(room==ROOM_MIKAN_GYM && s->badge>0) {
        float turn=ease(s->badge,.034f,.62f);
        float show=ease(s->badge,.08f,.965f);
        reach=ease(s->badge,.36f,.91f);
        float angle=.875f;
        float delta=angle-hero.dir;
        hero.dir+=atan2f(sinf(delta),cosf(delta))*turn;
        float offset=.153f/CELL;
        x+=(hero.x-offset*cosf(angle)-x)*show;
        z+=(hero.z+offset*sinf(angle)-z)*show;
        y+=(1.329f-y)*show;
        yaw+=(angle-yaw)*show;
        pitch+=(.049f-pitch)*show;
        dist+=(2.174f-dist)*show;
    }
    begin_stage(g,surface,P(x*CELL,y,z*CELL),yaw,pitch,dist,44,false);
    if(studio)studio_shell();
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
        const StoryActor *alert=room==ROOM_RADIO_B2 && speaker>0 && speaker<count_people?actors[speaker]:host;
        cuboid(alert->x,alert->z,high,.075f,.075f,.092f,0xffcc34);
        cuboid(alert->x,alert->z,high+.156f,.084f,.084f,.289f,0xffcc34);
    }
    // Select before drawing shadows. A conversation looking down a long
    // corridor can frame more people than we have live matrix slots.
    bool on_screen[ROOM_PEOPLE]={true};
    int visible_people=1;
    for(int i=1;i<count_people;i++) {
        const StoryActor *m=actors[i];
        if(!m->role)continue;
        if(room==ROOM_RADIO_B1 && (abs((int)m->x-(int)x)>RADIO_CELLS ||
                                  abs((int)m->z-(int)z)>RADIO_CELLS))continue;
        on_screen[i]=island_bank(room)?cast_visible(room_x(m->x),0,room_z(m->z),.405f):
                                        room_visible(m->x,m->z,1,1.64f);
        visible_people+=on_screen[i];
    }
    while(visible_people>ACTOR_CAPACITY) {
        int omit=-1;
        float farthest=-1;
        for(int i=1;i<count_people;i++) {
            if(!on_screen[i] || i==speaker || i==s->focus)continue;
            float dx=actors[i]->x-x,dz=actors[i]->z-z;
            float d2=dx*dx+dz*dz;
            if(d2>farthest) {farthest=d2;omit=i;}
        }
        assert(omit>0);
        on_screen[omit]=false;
        visible_people--;
    }
    for(int i=0;i<count_people;i++) {
        const StoryActor *m=actors[i];
        if(!on_screen[i])continue;
        if(island_bank(room) && m->sit>0)continue;
        Color shadow=cable_station(room)?0x416680:radio_room(room)?0x293245:
                     room==ROOM_LAB || room==ROOM_LAB_B1 || room==ROOM_MILLSWEET_LAB?0x5d686b:0x70502b;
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
    show_pets(a,pets,g->time);
    actors_begin();
    if(talk>.15f) {
        if(room==ROOM_HOME_1F) {
            actor_expression(ACT_MOM,FACE_SMILE);
            if(!s->length)actor_expression(ACT_ORANGE,FACE_SMILE);
        }
        if(lab && s->focus==1)actor_expression(ACT_IVY,s->selecting?FACE_SMILE:FACE_FOCUSED);
        if(leader)actor_expression(ACT_ORANGE,(a->islands.flags&IS_CISSY)?FACE_WARM:FACE_FOCUSED);
    }
    if(reach>0)actor_badge(reach);
    // Keep spectators on the field mesh through the camera push. The
    // speaker, the player and anyone in the close two-shot stay detailed.
    float far_limit=clinic(room) || shop_counter(room)?8.34f:12.5f;
    for(int i=0;i<count_people;i++) {
        const StoryActor *m=actors[i];
        if(!on_screen[i])continue;
        bool speaks=i && i==speaker && (story_speaker(s->line) || s->line==LINE_COUNT)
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
        if(leader && i==s->focus && talk>.15f) {
            if(s->talk_line==ISLE_PlayerReceivedCoralEyeBadgeText)speaks=false;
            actor_expression(model.role,(a->islands.flags&IS_CISSY)?FACE_WARM:FACE_FOCUSED);
        }
        if(room==ROOM_RADIO_B2 && i)radio_reaction(s,s->source[i-1],&model,speaks);
        if(room==ROOM_MATEOS_HOUSE && s->line==LINE_COUNT) {
            if(speaks && s->talk_line==ISLE_MateosHouseBrockText1_Part2)
                actor_expression(model.role,FACE_SMILE);
            if(s->talk_line==ISLE_MateosHouseBrockText4) {
                if(i && s->source[i-1]==7)model.dir=-2.71f;
                if(!i)actor_expression(model.role,FACE_FOCUSED);
            }
        }
        room_person(g,&model,speaks,!a->female,dist,house_elevation(room,m->x,m->z)+(i?0:s->hop_height),
                    i?&hero:host,i && i!=focus?0:talk,far_limit);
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
    if(a->mode==PLAY_PRACTICE && a->practice.screen==TEST_GAMES) {
        if(a->practice.row==GAME_WAVE)wave_stage(g,a,surface);
        else if(a->practice.row==GAME_SHOOT)trials_stage(g,a,surface);
        else scene_pond(g,a,surface);
        return;
    }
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
    if(a->mode==PLAY_TITLE) {
        Game bay=*g;
        bay.x=189.3f;bay.z=146.5f;bay.costume=-1;
        bay.distance=17.2f;bay.yaw=-.42f+.32f*sinf(a->seconds*.107f);
        bay.tilt=-.216f;bay.title_time=0;
        draw_field(&bay,surface,FIELD_TITLE,0);
        return;
    }
    // The bedroom and classroom always use the Valencia bank, even if a
    // jump from a practice/test scene bypassed the field between them.
    int bank=0;
    if(a->mode==PLAY_ROOM || a->challenger) {
        int r=a->story.room;
        if(radio_room(r) || (r>=ROOM_MATEOS_HOUSE && r<=ROOM_CURIO_SHOP) ||
           r==ROOM_ROUTE_55_MANIACS_HOUSE)bank=2;
        else if(island_bank(r) && r!=ROOM_MILLSWEET_LAB)bank=1;
    }
    indoor_set_atlas(bank);
    light_update(g);
    bool prior=full_daylight;
    outside_daylight=prior;
    bool derelict=a->mode==PLAY_ROOM && a->story.room==ROOM_ABANDONED_HOUSE;
    LightSet prior_light=light;
    if(derelict) {
        light.stone=light.leaf=0x6873b5;
        light.leaf_shade=light.ambient=0x0d1029;
        light.actor=0xabb5e4;light.bounce=0x111127;
    }
    full_daylight=!derelict;
    if(a->mode==PLAY_CLOCK || a->mode==PLAY_LECTURE)lesson_view(g,a,surface);
    else if(a->story.preview)introduction(g,a,surface);
    else if(a->story.room==ROOM_HOME_2F)bedroom(g,a,surface);
    else indoor_view(g,a,surface);
    if(derelict)light=prior_light;
    full_daylight=prior;
}
#undef CELL
