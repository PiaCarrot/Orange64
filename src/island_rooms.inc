// Rooms beyond Valencia. Positions are in movement tiles, object heights
// in actor units. Use the original plan for collision and portal positions.
// Keeping these builder calls out of the -O3 field loop saves resident code.
#pragma GCC push_options
#pragma GCC optimize ("Os")

static bool island_bank(int room) {
    return room>=ROOM_POKECENTER_2F && room!=ROOM_RANCH_HOUSE && room!=ROOM_CISSYS_HOUSE;
}
static bool gate_top(int room) {
    return room==ROOM_ROUTE_51_GATE_2F || room==ROOM_ROUTE_52_GATE_2F || room==ROOM_ROUTE_53_GATE_2F;
}
static bool island_gate(int room) {
    return (room>=ROOM_ROUTE_51_GATE && room<=ROOM_ROUTE_52_GATE_2F) ||
           room==ROOM_ROUTE_53_GATE || room==ROOM_ROUTE_53_GATE_2F || east_gate(room);
}
static bool clinic(int room) {return pokemon_center(room);}
static bool island_mart(int room) {return pokemon_mart(room);}

static void panel_face(int mat,float x,float z,float y,float w,float h) {
    front_tile(mat,x,z,y,w,h,0xffffff);
}
static void island_spot(float x,float z,float rx,float rz,Color color) {
    disc(room_x(x),.028f,room_z(z),rx,rz,color);
}
static void island_carpet(float x,float z,bool blue) {
    bound_mat(blue?IT_IS_SKY_RUG:IT_IS_ROSE_RUG,x,z,.029f,2,.96f,
              blue?0xf1f8ff:0xffe1d1);
}
// Repeat a runner in square sections. Turning the UVs for a long hall
// keeps the piping along its edges and the weave at the same scale.
static void runner(float x,float z,int n,bool across,Color dye) {
    dye=color_mix(dye,0xfff0de,121);
    for(int k=1-n;k<n;k+=2) {
        if(across)top_tile(IT_IS_ROSE_RUG,x+k,z,.023f,2,2,dye);
        else {
            float l=room_x(x-1),r=room_x(x+1),a=room_z(z+k-1),b=room_z(z+k+1);
            room_surface(IT_IS_ROSE_RUG,P(l,.023f,a),P(l,.023f,b),P(r,.023f,b),P(r,.023f,a),dye,dye);
        }
    }
}

static void island_riser(float x,float z,bool up) {
    if(!room_visible(x,z,1.31f,2.14f))return;
    cuboid(x,z-.38f,0,1,.105f,2.95f,0x20253b);
    cuboid(x,z-.228f,2.754f,1.045f,.436f,.129f,0x40546c);
    wall(room_x(x-.392f),2.772f,room_z(z+.012f),.784f*CELL,.064f,0xffdf92);
    for(int s=-1;s<=1;s+=2) {
        cuboid(x+.48f*s,z-.24f,0,.072f,.43f,2.76f,0x40546c);
        cuboid(x+.48f*s,z-.017f,0,.064f,.03f,2.72f,0xb9c9cb);
    }
    for(int i=0;i<5;i++) {
        float depth=.17f+i*.19f;
        float h=(up?5-i:i+1)*.104f;
        cuboid(x,z+depth-.49f,0,.92f,.188f,h,0x515779);
        cuboid(x,z+depth-.49f,h,.92f,.196f,.046f,0xdcd4be);
    }
    panel_face(up?IT_IS_STAIRS:IT_IS_ARROW,x,z,1.92f,.68f,.89f);
}
static void island_exit(float x,float z,float w) {
    if(!room_visible(x,z,1.48f,2.38f))return;
    cuboid(x,z,0,w,.1f,2.68f,0x263247);
    panel_face(IT_IS_LINK_DOOR,x,z+.076f,0,w,2.68f);
    cuboid(x,z+.06f,2.67f,w,.17f,.128f,0xf2eccf);
}

// A side and the rear wall share a top, picture rail and cap, including
// along the low camera's ceiling. Cut away only the wall facing the lens.
#define PANEL_TOP 3.9f
#define RAIL_Y 2.86f
#define CAP_Y 3.84f
static void island_side(int mat,float x,float rear,float front,int side,Color trim) {
    float d=front-rear;
    if(d<.05f)return;
    float u=room_x(x);
    if(side*(eye_x-u)<0) {
        for(float k=rear;k<front;k+=2) {
            float end=fminf(front,k+2);
            if(!room_visible(x,(k+end)*.5f,1.72f,2.61f))continue;
            float a=room_z(k),b=room_z(end);
            room_surface(mat,P(u,PANEL_TOP,a),P(u,PANEL_TOP,b),P(u,0,b),P(u,0,a),0xeee4da,0xb8a89f);
        }
        cuboid(x,(front+rear)*.5f,RAIL_Y,.096f,d,.11f,trim);
        cuboid(x,(front+rear)*.5f,CAP_Y,.108f,d,.13f,trim);
        // Finish the exposed end grain beside a doorway or cutaway.
        cuboid(x,front-.04f,.16f,.109f,.081f,CAP_Y-.16f,shade(trim,198));
    }
    cuboid(x,(front+rear)*.5f,0,.12f,d,.19f,trim);
}

// Clip the material at an opening instead of scaling the whole wall into
// the sill or lintel. This keeps the horizontal bands level across a room.
static void wall_panel(int mat,float x,float z,float y,float top) {
    IndoorTexture t=indoor_tex[mat];
    int v=(int)((PANEL_TOP-top)*t.h/PANEL_TOP+.5f);
    int end=(int)((PANEL_TOP-y)*t.h/PANEL_TOP+.5f);
    float l=room_x(x-.5f),r=room_x(x+.5f),f=room_z(z);
    tex(INDOOR_BASE+t.page,t.u,t.v+v,t.w,end-v,
        P(l,top,f),P(r,top,f),P(r,y,f),P(l,y,f),
        color_mix(0xe5e5e5,0xffffff,(unsigned)(top*65)),color_mix(0xe5e5e5,0xffffff,(unsigned)(y*65)));
}

// The upper-floor binoculars face a jungle on 51 and the Mikan bamboo
// on 52/53. The little barn windows overlook the same island's pasture.
// Extend the backdrop just behind each aperture so that the trees and
// distant roof move past the frame as the camera tracks a conversation.
static void grove_window(int r,float x,float z,float y,float w,float h) {
    bool barn=r==ROOM_RANCH_BARN,jungle=r==ROOM_ROUTE_51_GATE_2F;
    if(!room_visible(x,z,y+h*.5f,w*.74f+1))return;
    float u=room_x(x-w*.5f),v=room_z(z),right=u+w*CELL;
    Color tree=color_mix(light.ridge,0x4d9454,148);
    float ridge=y+h*.578f;
    gradient(P(u,y+h,v),P(right,y+h,v),P(right,ridge,v),P(u,ridge,v),
             light.sky,light.horizon);
    gradient(P(u,ridge,v),P(right,ridge,v),P(right,y,v),P(u,y,v),
             tree,barn?0xc6dc57:0x3a7b37);
    float unit=w*CELL*.25f;
    for(int i=0;i<4;i++) {
        float a=u+i*unit,b=a+unit,t=ridge+((i+r)%3+1)*h*.099f;
        tri(P(a,ridge,v+.024f),P(b,ridge,v+.024f),P(a+unit*.59f,t,v+.024f),tree);
    }
    if(!barn) {
        float a=u+unit*(jungle?2.14f:1.21f),b=a+.726f,v0=v+.053f;
        wall(a,ridge-.427f,v0,.726f,.422f,0xffe9c6);
        quad(P(a+.119f,ridge+.22f,v0),P(b-.119f,ridge+.22f,v0),
             P(b+.109f,ridge-.036f,v0),P(a-.109f,ridge-.036f,v0),jungle?0xfa4653:0xcd7835);
        wall(a+.166f,ridge-.27f,v+.079f,.391f,.156f,light.stars?0xffdd66:0x5498b6);
    }
    for(int j=0;j<3;j++) {
        float a=u+unit*1.25f*j,b=a+unit*1.5f;
        float t=y+h*(barn?.52f:j==1?.394f:.711f);
        tex(TROPICAL,32,0,32,32,P(a,t,v+.1f),P(b,t,v+.1f),
            P(b,y,v+.1f),P(a,y,v+.1f),light.leaf,0x4e8947);
    }
    vista_frame(x,z+.085f,y,w,h,barn?2:4);
}

static void island_shell(int r,int tile,int material,int left,int north,int w,int d,Color trim) {
    float u=left+(w-1)*.5f,z0=north-.48f,l=left-.5f,edge=left+w-.5f;
    if(material==IT_IS_TIMBER || shop_counter(r) || r==ROOM_RANCH_BARN)z0=.427f;
    float end=north+d-.5f;
    island_floor(r,tile,left,north,w,d,trim);
    bool lookout=gate_top(r);
    bool windows=material==IT_IS_TIMBER;
    for(int x=left;x<left+w;x++) {
        if(!room_visible(x,z0,1.76f,2.93f))continue;
        if(lookout && x>=4 && x<=7) {
            wall_panel(material,x,z0,0,.88f);
            wall_panel(material,x,z0,2.93f,PANEL_TOP);
            continue;
        }
        if(r==ROOM_RANCH_BARN && x%3) {
            // Broad open windows between structural posts.
            wall_panel(material,x,z0,0,1.32f);
            wall_panel(material,x,z0,2.644f,PANEL_TOP);
            continue;
        }
        if(r==ROOM_HANGAR && x>=5)continue; // Full-height dock windows.
        // The doors and stair boxes are shallow fixtures in front of this
        // plane. Keep a continuous wall behind their reveals and headers.
        if(windows && (x==left || x==left+w-1)) {
            wall_panel(material,x,z0,0,1.23f);
            wall_panel(material,x,z0,2.55f,PANEL_TOP);
            vista(x,z0+.023f,1.23f,1,1.32f,2);
        } else panel_face(material,x,z0,0,1,PANEL_TOP);
    }
    if(lookout)grove_window(r,5.5f,z0+.022f,.88f,4,2.05f);
    cuboid(u,z0,CAP_Y,w+.1f,.16f,.13f,trim);
    cuboid(u,z0,RAIL_Y,w+.09f,.146f,.11f,trim);
    cuboid(u,z0,.008f,w,.124f,.115f,trim);
    if(eye_y<3.81f)floor_rect(room_x(l-.5f),3.85f,room_z(z0-.5f),(w+1)*CELL,(d+1)*CELL,0xf0dbb4);
    for(int s=-1;s<=1;s+=2) {
        float x=s<0?l:edge;
        bool exit=(r==ROOM_ROUTE_51_GATE || r==ROOM_ROUTE_53_GATE || (east_gate(r) && !north_gate(r)) || (r==ROOM_RANCH_BARN && s>0));
        island_side(material,x,z0,exit?5.5f:end,s,trim);
        if(exit) {
            if(r==ROOM_RANCH_BARN)island_side(material,x,7.5f,end,s,trim);
            else {
                // End the wall at the opening. From the player camera a
                // full-height corner would cover the southern warp tile.
                float mid=(7.5f+end)*.5f;
                cuboid(x,mid,0,.136f,end-7.5f,.473f,trim);
                cuboid(x,mid,.473f,.178f,end-7.5f,.072f,0xf1ad6e);
            }
        }
        cuboid(x,z0,0,.118f,.15f,CAP_Y,trim);
    }
}
#undef PANEL_TOP
#undef RAIL_Y
#undef CAP_Y

// Chair depth follows the same shin clearance as the cottage furniture.
// Positive and negative side face across a table. Zero faces the aisle.
static void island_stool(float x,float z,int side,Color tone) {
    if(!room_visible(x,z,.27f,.91f))return;
    float w=side?.456f:.61f,d=side?.575f:.456f;
    x-=side*.029f;
    if(!side)z-=.029f;
    island_spot(x,z,.56f*w+.09f,.54f*d+.09f,0x845946);
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2)
        joinery(x+i*w*.316f,z+j*d*.318f,.278f,.057f,0x975735);
    cuboid(x,z,.249f,w,d,.062f,0x99502d);
    cushion(x,z,.306f,w+.022f,d+.023f,.14f,tone);
}
static void island_seat(float x,float z,Color tone) {
    island_stool(x,z,0,tone);
}
static void island_counter(float x,float z,float w,float d,Color tone) {
    if(!room_visible(x,z,.6f,(w+d)*.66f+.66f))return;
    cuboid(x,z,.014f,w+.053f,d+.059f,.017f,shade(tone,114));
    cuboid(x,z,.025f,w-.078f,d-.087f,.81f,tone);
    cuboid(x,z,.796f,w,d,.105f,color_mix(tone,0xffeccc,136));
    cuboid(x,z,.898f,w+.043f,d+.038f,.099f,0xffeed4);
}
static void island_bench(float x,float z,float w,float d) {
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2)
        cuboid(x+i*(w*.5f-.18f),z+j*(d*.5f-.18f),0,.145f,.145f,.72f,0x89512d);
    cuboid(x,z,.64f,w-.13f,d-.18f,.136f,0x7f4828);
    cuboid(x,z,.766f,w,d,.112f,0xc27a43);
    top_tile(IT_IS_KOA,x,z,.901f,w+.012f,d+.012f,0xfff4da);
}
static void island_ledger(float x,float z,float y) {
    cuboid(x,z,y,.81f,.52f,.047f,0x96363c);
    for(int j=-1;j<=1;j+=2) {
        float u=x+.18f*j;
        cuboid(u,z,y+.041f,.342f,.456f,.042f,0xffefbc);
        for(int k=0;k<4;k++)
            floor_rect(room_x(u-.109f),y+.101f,room_z(z-.148f+.069f*k),k==3?.186f:.282f,.024f,0x705664);
    }
}
static void picked_fruit(float x,float z,float y,float r,Color tone) {
    crock(x,z,y,r,1.67f*r,.36f,.49f,tone,0xffe886);
    float u=room_x(x),v=room_z(z),h=y+r*1.51f;
    Pt tip=P(u-r*.81f,h+r*.70f,v+.41f*r);
    tri(P(u,h,v),P(u-r*.68f,h+r*.22f,v-r*.53f),tip,0x52973e);
    tri(P(u,h,v),tip,P(u+r*.92f,h+r*.55f,v+r*.28f),0x95d14e);
}
static void island_berries(float x,float z,float y) {
    if(!room_visible(x,z,y+.27f,1.16f))return;
    // The bowl and fruit share vertices around each ring. Three fruits
    // sit on the rim and a fourth fills the dip when seen from above.
    crock(x,z,y,.544f,.182f,.62f,1.06f,0xd38242,0x90442f);
    picked_fruit(x-.21f,z+.132f,y+.119f,.19f,0xec3c38);
    picked_fruit(x+.129f,z+.179f,y+.119f,.215f,0xffad2a);
    picked_fruit(x+.027f,z-.148f,y+.133f,.228f,0x8e66e7);
    picked_fruit(x-.023f,z+.02f,y+.343f,.174f,0xe75286);
}
static void island_telescope(float x,float z,float y);
static void mikan_wall(int r) {
    // Noticeboard above the little writing desk. The two-panel slatted
    // screen in the source hangs above the opposite side of the tatami.
    const bool aria=r==ROOM_ARIAS_HOUSE || r==ROOM_PINKAN_HOUSE;
    float board=aria?4.51f:1.29f;
    if(room_visible(board,.55f,2.09f,1.56f)) {
        cuboid(board,.54f,1.523f,1.441f,.11f,1.007f,0x683b27);
        panel_face(IT_IS_KOA,board,.61f,1.604f,1.298f,.851f);
        for(int i=-1;i<=1;i++) {
            float p=board+i*.382f;
            float y=1.77f+(i==0?.11f:0);
            wall(room_x(p-.156f),y,room_z(.651f),CELL*.312f,.453f,i==1?0xffcab1:0xffefd1);
            wall(room_x(p-.042f),y+.39f,room_z(.686f),CELL*.084f,.068f,i==0?0x4296c4:0xad4031);
            for(int j=0;j<2;j++)
                wall(room_x(p-.102f),y+.14f+j*.11f,room_z(.682f),CELL*.205f,.033f,0xb97f51);
        }
    }
    float u=aria?1.975f:5.395f;
    if(room_visible(u,.55f,2.02f,1.73f)) {
        cuboid(u,.516f,1.437f,1.796f,.105f,1.221f,0x633d2d);
        if(r==ROOM_MIKAN_HOUSE || r==ROOM_JUNGLE_HOUSE || aria) {
            panel_face(aria?IT_IS_STARS:IT_IS_RODS,u,.59f,1.552f,1.638f,1.001f);
            if(r==ROOM_ARIAS_HOUSE) {
                // Luna's owner is writing about stars and meteor showers.
                // Put her telescope beside the matching constellation chart.
                island_telescope(2,1,1.116f);
            }
        } else {
            for(int i=0;i<5;i++)
                wall(room_x(u-.831f),1.535f+i*.204f,room_z(.601f),CELL*1.661f,.131f,0xddab67);
            cuboid(u,.636f,1.494f,.098f,.085f,1.141f,0x8b4f29);
        }
        cuboid(u,.663f,1.436f,1.86f,.42f,.089f,0x93522d);
        if(r==ROOM_THICKET_HOUSE) {
            // The woman who takes care of Chikorita grows flowers here.
            for(int j=-1;j<=1;j++)
                indoor_flowers(u+.554f*j,.703f,1.534f,j?0xff9675:0xffe67a);
        }
        if(r==ROOM_BERRY_MASTER_HOUSE) {
            for(int i=-1;i<=1;i++) {
                float tx=u+i*.54f;
                cuboid(tx,.716f,1.531f,.351f,.313f,.316f,
                       (Color[]){0xdf5843,0x749738,0xad5075}[i+1]);
                cuboid(tx,.714f,1.84f,.364f,.348f,.074f,0xf4ce74);
                wall(room_x(tx-.082f),1.632f,room_z(.904f),.211f,.126f,0xffe8ab);
            }
        }
    }
}

// The upstairs counters and the pads inside use the same service colors.
static Color link_color(int i) {
    return i==0?0x259e9d:i==1?0xdb5e48:0x73529c;
}
#include "services.inc"
static void island_clinic(int r,float time,int frame,int count) {
    bool upper=r==ROOM_POKECENTER_2F;
    island_shell(r,IT_IS_CLINIC_TILE,upper?IT_IS_STEEL:IT_IS_CLINIC_WALL,0,0,
                 upper?16:10,8,upper?0x4871a4:0xc54a47);
    if(upper) {
        for(int i=0;i<3;i++) {
            float x=5+4*i;
            if(!room_visible(x,1.58f,1.15f,3.4f))continue;
            Color stripe=link_color(i);
            island_exit(x,-.48f,1);
            cuboid(x,-.381f,2.865f,2.97f,.164f,.52f,stripe);
            wall(room_x(x-.49f),3.021f,room_z(-.277f),1.254f,.157f,0xe5fff6);
            panel_face(i==2?IT_IS_CLOCK:i?IT_IS_LINK_COLOSSEUM:IT_IS_LINK_TRADE_CENTER,
                       x-1,-.446f,1.52f,.89f,1.16f);
            // The retired third booth has a walkable threshold (13,2)
            // and no warp. Keep its machine behind the threshold.
            for(int side=-1;side<=1;side+=2) {
                float u=x+side*.957f;
                fitted(u,2,0,.918f,.772f,.159f,.133f,0x233655);
                fitted(u,2,.149f,.955f,.818f,.584f,.126f,stripe);
                fitted(u,2,.718f,.953f,.835f,.12f,.114f,0xa35b37);
                fitted(u,2,.822f,.979f,.884f,.162f,.125f,0xffe0a8);
                wall(room_x(u-.309f),.419f,room_z(2.431f),.618f*CELL,.084f,0xfff1cf);
                if(side>0) {
                    fitted(u,2,.975f,.562f,.428f,.116f,.07f,0x244669);
                    top_tile(IT_IS_TILL,u,2,1.109f,.452f,.342f,0xaad5ff);
                }
            }
            if(i==2)fixture(IT_IS_LINK_MACHINE,x,1,.96f,.87f,1.38f,0x415d82);
            // Frosted privacy screens are let into the short cabinets,
            // with a timber cap and stiles tied into the counter runs.
            fitted(x-2,1.53f,.009f,.661f,3.825f,.183f,.11f,0x24374b);
            fitted(x-2,1.53f,.178f,.604f,3.798f,.661f,.119f,0x475f74);
            fitted(x-2,1.53f,.824f,.669f,3.849f,.159f,.122f,0xd69050);
            fitted(x-2,1.53f,.968f,.19f,3.599f,.857f,.072f,0x9fe4e3);
            for(int j=-1;j<=1;j+=2)
                fitted(x-2,1.53f+j*1.734f,.931f,.376f,.327f,1.012f,.098f,stripe);
            fitted(x-2,1.53f,1.789f,.406f,3.804f,.156f,.101f,stripe);
            fitted(x-2,1.53f,1.933f,.438f,3.847f,.069f,.092f,0xffdfa4);
            if(i==1)service_monitor(x-2,3.382f,.986f,.663f,.269f,.791f,0x324361,IT_IS_TERMINAL);
            if(i<2)for(int k=0;k<3;k++)lounge_seat(6+4*i+k,6,false,k==1?0xf7b24a:0xdf6942);
        }
        fitted(.5f,2,0,1.863f,.82f,.759f,.137f,0x3c6681);
        fitted(.5f,2,.743f,1.948f,.931f,.214f,.162f,0xffdea1);
        fitted(2,2,0,.742f,.661f,.925f,.109f,0x35677c);
        service_monitor(2,2,.899f,.832f,.698f,.795f,0xffcd8c,IT_IS_TERMINAL);
        service_clock(1,-.387f,2.159f,0x4871a4);
        // The 2F descent is a hatch in the lower left, not a north stair.
        floor_rect(room_x(-.45f),.016f,room_z(6.54f),.9f*CELL,.94f*CELL,0x222941);
        for(int i=0;i<4;i++)
            floor_rect(room_x(-.42f),.035f,room_z(6.56f+.211f*i),.84f*CELL,.155f*CELL,
                       shade(0xd6e8ea,248-49*i));
        for(int i=0;i<2;i++)cuboid((i?1:-1)*.45f,7,.02f,.073f,.97f,.23f,0xa84346);
        return;
    }
    center_lobby(r,time,frame,count);
}
static void island_link_room(int r) {
    bool battle=r==ROOM_COLOSSEUM;
    Color stripe=link_color(r-ROOM_TRADE_CENTER);
    island_shell(r,IT_IS_LINK_TILE,IT_IS_STEEL,0,0,10,8,stripe);
    for(int s=-1;s<=1;s+=2) {
        float u=4.5f+s*2.81f;
        cuboid(u,-.28f,1.483f,3.53f,.218f,.68f,0x40516f);
        cuboid(u,-.16f,1.604f,3.53f,.037f,.426f,stripe);
        wall(room_x(u-1.46f),1.72f,room_z(-.115f),3.74f,.179f,0xebfffa);
    }
    cuboid(4.5f,-.316f,.724f,1.94f,.238f,2.464f,0x233548);
    int sign=battle?IT_IS_LINK_COLOSSEUM:r==ROOM_TIME_CAPSULE?IT_IS_CLOCK:IT_IS_LINK_TRADE_CENTER;
    panel_face(sign,4.5f,-.172f,.833f,1.736f,2.24f);
    float x=room_x(4.5f),z=room_z(3.74f);
    // A separate border ring keeps the two RDP depths from fighting.
    disc(x,.036f,z,3.655f,3.165f,color_mix(0xfcf8e9,stripe,41));
    for(int k=0;k<8;k++) {
        int j=(k+1)&7;
        quad(P(x+dx[k]*3.81f,.036f,z+dz[k]*3.32f),P(x+dx[j]*3.81f,.036f,z+dz[j]*3.32f),
             P(x+dx[j]*3.655f,.036f,z+dz[j]*3.165f),P(x+dx[k]*3.655f,.036f,z+dz[k]*3.165f),stripe);
    }
    // Match the two player pads to the console, clear of the exit mat.
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*2.094f,v=room_z(4);
        disc(u,.068f,v,.797f,.749f,stripe);
        if(r==ROOM_TIME_CAPSULE) {
            for(int j=-1;j<=1;j+=2)
                tri(P(u,.099f,v),P(u-.34f,.099f,v+j*.393f),P(u+.34f,.099f,v+j*.393f),0xffedb7);
        } else {
            disc(u,.098f,v,.608f,.558f,color_mix(stripe,0xfff9da,145));
            disc(u,.128f,v,.509f,.459f,shade(stripe,189));
        }
    }
    floor_rect(x-1.304f,.068f,room_z(3.531f),2.608f,1.361f,shade(stripe,154));
    cuboid(4.5f,4,.02f,1.845f,.915f,.91f,0x364465);
    panel_face(IT_IS_LINK_MACHINE,4.5f,4.48f,.069f,1.79f,.811f);
    top_tile(IT_IS_LINK_MACHINE,4.5f,4,.953f,1.81f,.911f,0xffffff);
    if(battle) {
        // Flat console leaves the player visible on its far side.
        cuboid(4.5f,3,.02f,1.677f,.861f,1.003f,0x283553);
        cuboid(4.5f,3,1.023f,1.713f,.894f,.093f,stripe);
        top_tile(sign,4.5f,3,1.152f,.837f,.824f,0xffffff);
    }
    if(r!=ROOM_TIME_CAPSULE)island_carpet(4.5f,7,false);
}

static void island_telescope(float x,float z,float y) {
    float h=y+(y?.585f:1.22f);
    cuboid(x,z,y,.44f,.37f,.121f,0x37415b);
    cuboid(x,z,y+.1f,.17f,.19f,h-y-.054f,0xa8aebb);
    cuboid(x,z,h-.187f,.193f,.218f,.091f,0xe7af50);
    cuboid(x,z,h,.61f,.24f,.16f,0x51617a);
    for(int i=-1;i<=1;i+=2) {
        float u=x+.165f*i;
        cuboid(u,z-.022f,h+.119f,.261f,.54f,.272f,0x576375);
        cuboid(u,z-.274f,h+.07f,.317f,.239f,.386f,0xfad078);
        cuboid(u,z+.25f,h+.139f,.218f,.154f,.219f,0x233654);
        cuboid(u,z+.339f,h+.172f,.151f,.024f,.139f,0x63b3ce);
    }
}
// Enamel route plaques on both floors. Seven strokes suffice for the
// numbers, so they need no extra page in the 4-bit interior atlas.
static Color gate_enamel(int room) {
    switch(room) {
        case ROOM_ROUTE_56_GATE:return 0x1c7682;
        case ROOM_ROUTE_57_GATE:return 0x45804b;
        case ROOM_ROUTE_58_GATE:return 0x325588;
        case ROOM_ROUTE_59_GATE:return 0xa7493f;
        default:return 0x275981;
    }
}
static void gate_plaque(int r,bool north) {
    float u=north?3.522f:2.495f;
    if(!room_visible(u,1.71f,1.94f,1.57f))return;
    bool first=r==ROOM_ROUTE_51_GATE || r==ROOM_ROUTE_51_GATE_2F;
    bool last=r==ROOM_ROUTE_53_GATE || r==ROOM_ROUTE_53_GATE_2F;
    Color lacquer=first?0x167866:last?0x994130:gate_enamel(r);
    cuboid(u,1.614f,1.153f,1.351f,.171f,1.527f,0x764325);
    wall(room_x(u-.643f),1.226f,room_z(1.729f),1.646f,1.398f,0xffdd98);
    wall(room_x(u-.593f),1.286f,room_z(1.756f),1.517f,1.274f,lacquer);
    // Top, middle, bottom, upper left/right, lower left/right.
    static const uint8_t lines[7][4]={
        {0,6,4,1},{0,3,4,1},{0,0,4,1},{0,4,1,2},{3,4,1,2},{0,1,1,2},{3,1,1,2}
    };
    for(int i=0;i<2;i++) {
        float x=room_x(u)+(i?.127f:-.638f);
        if(i && first) {
            wall(x+.161f,1.396f,room_z(1.79f),.162f,1.036f,0xfff7d7);
            wall(x+.012f,2.131f,room_z(1.79f),.149f,.153f,0xfff7d7);
            continue;
        }
        unsigned mask=!i?0x4f:last?0x57:r==ROOM_ROUTE_56_GATE?0x6f:r==ROOM_ROUTE_57_GATE?0x51:
                       r==ROOM_ROUTE_58_GATE?0x7f:r==ROOM_ROUTE_59_GATE?0x5f:0x37;
        for(int j=0;j<7;j++)if(mask&(1u<<j)) {
            const uint8_t *a=lines[j];
            wall(x+a[0]*.128f,1.396f+a[1]*.148f,room_z(1.79f),a[2]*.128f,a[3]*.148f,0xfff7d7);
        }
    }
}
// The lookouts use floor-mounted binoculars. Both ends of each tube
// share the same tilted axis, from the brass hood to the rubber eyecup.
static void gate_binoculars(float x) {
    if(!room_visible(x,3,.84f,1.19f))return;
    island_spot(x,3,.48f,.374f,0x764830);
    crock(x,3,.009f,.393f,.183f,.997f,.60f,0x263755,0x916035);
    crock(x,3,.158f,.164f,.982f,1.18f,.89f,0x497288,0x24405b);
    crock(x,3,1.029f,.197f,.143f,.89f,.947f,0xf7ba54,0x684733);
    fitted(x,3,1.149f,.617f,.258f,.214f,.094f,0x314867);
    static const struct {float z,r;Color finish;} profile[]={
        {-.563f,.224f,0xffd878},{-.383f,.233f,0xe2a03d},
        {-.361f,.204f,0x335573},{.189f,.17f,0x6594ad},
        {.263f,.124f,0x303d50},{.413f,.158f,0x151d2e},
        {.459f,.092f,0x173056}
    };
    // Six facets at the overhead lens. Keep octagons at eye level.
    static const int8_t far_rim[][2]={{10,0},{5,9},{-5,9},{-10,0},{-5,-9},{5,-9}};
    int n=near_furniture(x,3)?8:6;
    for(int s=-1;s<=1;s+=2) {
        if(count+7*n+2>BATCH)submit();
        int k=count;
        float u=room_x(x)+s*.243f,v=room_z(3);
        for(int j=0;j<7;j++)for(int i=0;i<n;i++) {
            float z=profile[j].z,r=profile[j].r;
            float a=n==8?dx[i]:far_rim[i][0]*.1f,b=n==8?dz[i]:far_rim[i][1]*.1f;
            vertex(P(u+r*a,1.461f-.184f*z+r*b,v+z+.184f*r*b),
                   shade(profile[j].finish,204+48*b-12*a));
        }
        vertex(P(u,1.561f,v-.56f),0x126a92);
        vertex(P(u-.017f,1.393f,v+.466f),0x72d2ef);
        for(int i=0;i<n;i++) {
            int a=k+i,b=k+(i+1)%n;
            face(a,b,k+7*n);
            for(int j=0;j<6;j++,a+=n,b+=n) {
                face(a,b,b+n);face(a,b+n,a+n);
            }
            face(a,b,k+7*n+1);
        }
    }
}

static void gate_settee(float x,int side) {
    if(!room_visible(x,5,.579f,2.224f))return;
    float back=x+.375f*side;
    for(int s=-1;s<=1;s+=2) {
        float end=5+s*1.348f;
        fitted(x,end,0,.772f,.143f,.743f,.062f,0x8e4829);
        fitted(x,end,.708f,.81f,.165f,.076f,.073f,0xeaae61);
    }
    fitted(x,5,.182f,.854f,2.803f,.217f,.087f,0x85412a);
    fitted(back,5,.279f,.131f,2.792f,.778f,.06f,0x975d3a);
    for(int j=-1;j<=1;j++) {
        float z=5+.858f*j;
        upholstery(x-.102f*side,z,.348f,.663f,.851f,.168f,0,0,0x78b7dc);
        upholstery(x+.173f*side,z,.428f,.243f,.853f,.673f,.091f*side,0,0x32639a);
    }
}

// Brass slip and recessed print, with the frame seated against the wall.
static void gate_chart(float x,float w) {
    if(!room_visible(x,1.644f,2.06f,1.737f))return;
    fitted(x,1.592f,1.365f,w+.211f,.171f,1.382f,.081f,0x743a26);
    wall(room_x(x-(w+.082f)*.5f),1.449f,room_z(1.689f),(w+.082f)*CELL,1.23f,0xffca69);
    panel_face(IT_IS_NAV_CHART,x,1.708f,1.499f,w,1.127f);
    cuboid(x,1.682f,1.337f,w+.251f,.166f,.082f,0xbf7742);
}

// The writing surface spans both service squares. The narrower returns
// meet underneath its bullnose, keeping the officer's tile completely open.
static void gate_desk(bool north,Color route) {
    float x=north?8.487f:9,w=north?1.924f:2.873f;
    if(!room_visible(x,3,.68f,2.84f))return;
    for(int i=0;i<(north?1:3);i++) {
        float u=i==2?9:8+2*i,z=i==2?2:3;
        float a=i==2?2.837f:.892f,d=i==2?.94f:1.087f;
        fitted(u,z,0,a-.113f,d,.217f,.07f,0x643c2e);
        fitted(u,z,.148f,a-.042f,d,.634f,.073f,0x986039);
        fitted(u,z,.752f,a,d,.108f,.079f,0xe4a053);
        fitted(u,z,.844f,a+.017f,d+.042f,.091f,.094f,0xffdda4);
    }
    fitted(x,4,0,w-.239f,.757f,.186f,.103f,0x643927);
    fitted(x,4,.15f,w-.117f,.853f,.124f,.119f,0xa65a27);
    fitted(x,4,.253f,w-.164f,.824f,.497f,.111f,route);
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*(.5f*w-.153f);
        fitted(u,4,.188f,.197f,.876f,.59f,.084f,0xbe7739);
        cuboid(u,4.433f,.312f,.071f,.038f,.389f,0xffc95c);
    }
    // At north/south gates the return faces the person at the counter.
    if(north) {
        fitted(7.603f,3.462f,.148f,.154f,1.704f,.668f,.06f,0xb96832);
        fitted(7.556f,3.462f,.256f,.092f,1.566f,.493f,.039f,route);
        cuboid(7.536f,3.462f,.238f,.058f,.072f,.521f,0xe49c43);
    }
    fitted(x,4,.715f,w-.091f,.886f,.112f,.113f,0x914728);
    fitted(x,4,.806f,w,.928f,.113f,.156f,0xe7923c);
    fitted(x,4,.904f,w+.013f,.948f,.097f,.154f,0xffebbe);
    // Brass service bell, open register and the island's fresh flowers.
    float bell=north?7.96f:9.518f;
    fitted(bell,4,1.001f,.304f,.304f,.073f,.091f,0x63323c);
    // Roll the brass skirt back to the crown and the narrow plunger.
    static const struct {float y,r;Color metal;} dome[]={
        {1.069f,.134f,0xc7611e},{1.098f,.17f,0xffe473},
        {1.196f,.124f,0xffc234},{1.224f,.027f,0xfff5a9}
    };
    if(count+32>BATCH)submit();
    int k=count;
    for(int j=0;j<4;j++)for(int i=0;i<8;i++) {
        vertex(P(room_x(bell)+dome[j].r*dx[i],dome[j].y,room_z(4)+dome[j].r*dz[i]),
               i==3 && j>0?0xffffd6:shade(dome[j].metal,i==1?172:242));
        if(j) {
            int a=k+8*j+i,b=k+8*j+((i+1)&7);
            face(a,b,b-8);face(a,b-8,a-8);
        }
    }
    cuboid(bell,4,1.21f,.047f,.047f,.089f,0x77472b);
    cuboid(bell,4,1.279f,.081f,.081f,.034f,0xffcb57);
    center_album(8.571f,4,1.001f);
    center_bouquet(north?9.198f:10,north?4:3.24f,north?1.001f:.935f,
                   north?0xff7e61:0xffc63b);
}

// Both source TV triggers belong to the same tropical news screen.
static void gate_television(float x,float z,float width) {
    if(!room_visible(x,z,1.35f,2.321f))return;
    fitted(x,z+.052f,0,2.47f*width,.414f,.129f,.063f,0x5f3426);
    fitted(x,z+.069f,.103f,2.576f*width,.398f,.562f,.061f,0x84462e);
    for(int i=-1;i<=1;i+=2)
        drawer_face(x+i*.589f*width,z+.268f,.169f,1.127f*width,.421f,0xd98e4a);
    fitted(x,z+.099f,.635f,2.682f*width,.523f,.133f,.093f,0xd28544);
    fitted(x,z+.072f,.752f,2.404f*width,.363f,1.841f*width,.089f,0x344561);
    tube_face(x,z+.258f,.787f+.944f*width,2.316f*width,1.669f*width,0x546b81,false);
    panel_face(IT_IS_TV,x,z+.324f,.787f+.258f*width,1.98f*width,1.367f*width);
    wall(room_x(x+.791f*width),.775f,room_z(z+.278f),.142f,.048f,0xa4ff86);
}
// NSGateSingleFloor and EWGateSingleFloor have stools where their
// two-storey counterparts have the stairs. Match both sides of each
// two-cell door. The short sill at the south edge leaves a clear aisle.
static void coast_gate(int r,bool north) {
    Color enamel=gate_enamel(r);
    if(north) {
        for(int z=6;z<=8;z++)island_stool(2,z,1,0xedb455);
        island_stool(8,10,-1,0xedb455);
        for(int s=-1;s<=1;s+=2) {
            float u=5.5f+2.5f*s;
            cuboid(u,11,0,3,.996f,.104f,0x805133);
            top_tile(IT_IS_DECK,u,11,.114f,3,.991f,0xeebf83);
            cuboid(u,10.58f,.104f,3,.143f,.078f,enamel);
            cuboid(5.5f+s,1.655f,0,.111f,.191f,2.785f,enamel);
        }
        cuboid(5.5f,1.655f,2.788f,2.175f,.196f,.194f,enamel);
        crock(3,2,0,.422f,.487f,.67f,.957f,0xc36937,0x543720);
        flower_stem(3,2,.415f,.471f,0xffbd57);
    } else {
        for(int z=3;z<=4;z++)island_stool(3,z,-1,0xedb455);
        fitted(2.5f,2,0,1.68f,.624f,.78f,.099f,0x874932);
        drawer_face(2.5f,2.31f,.13f,1.462f,.514f,0xc57641);
        fitted(2.5f,2,.744f,1.879f,.806f,.142f,.138f,0xeaaa55);
        center_album(2.861f,2,.886f);
        center_bouquet(1.984f,2,.886f,0xffa56d);
    }
}
static void island_gatehouse(int r) {
    bool north=north_gate(r),high=gate_top(r);
    island_shell(r,IT_IS_PARQUET,IT_IS_CABIN,north?2:1,2,north?8:10,north?10:8,0xa66036);
    if(!east_gate(r))island_riser(north?2:1,2,!high);
    else coast_gate(r,north);
    gate_plaque(r,north);
    if(high) {
        gate_chart(9,2.059f);
        for(int i=0;i<2;i++) {
            gate_binoculars(4+3*i);
            gate_settee(1+9*i,2*i-1);
        }
        dining_frame(5.5f,8.49f,3.839f,1.83f,false);
        top_tile(IT_IS_KOA,5.5f,8.49f,.903f,3.839f,1.83f,0xfff4da);
        for(int i=0;i<4;i++)island_seat(4+i,7,0xd99844);
        island_stool(3,8,1,0xd99844);island_stool(8,8,-1,0xd99844);
        island_berries(5.58f,8.55f,.905f);
        return;
    }
    if(north) {
        island_exit(5.5f,1.51f,2);
        wall_clock(5.5f,east_gate(r)?1.783f:1.628f,3.36f,gate_enamel(r));
        runner(5.5f,6.5f,5,false,0xff866c);
        gate_chart(8.473f,1.677f);
        gate_desk(true,gate_enamel(r));
        // A full-height partition here hides both squares at the desk.
        // Keep the TV at its two interaction tiles and the planting bed
        // behind it low enough to see the player's feet over it.
        fitted(8.477f,6.609f,0,1.819f,1.994f,.218f,.133f,0x85442b);
        fitted(8.477f,6.609f,.172f,1.912f,2.082f,.095f,.147f,0xdf9652);
        fitted(8.477f,6.609f,.242f,1.708f,1.919f,.041f,.073f,0x593427);
        // Low, arching leaves fill the trough without hiding the walkable
        // space between it and the counter. Each blade folds at the vein.
        for(int i=0;i<4;i++) {
            float x=8.063f+.803f*(i&1),z=5.985f+.924f*(i/2);
            float u=room_x(x),v=room_z(z);
            disc(u,.294f,v,.451f,.429f,0x3d3720);
            for(int j=0;j<5;j++) {
                int p=(i+j*3)&7;
                float a=dx[p],b=dz[p],h=.482f+.061f*(j%3);
                float reach=j==1?.708f:.579f;
                Pt base=P(u,.285f,v),rib=P(u+.312f*a,h,v+.312f*b);
                Pt end=P(u+reach*a,h-.117f,v+reach*b);
                if(count+5>BATCH)submit();
                int k=count;
                vertex(base,0x1d4927);vertex(rib,j&1?0x92c944:0x6abc4c);
                vertex(end,0x317637);
                for(int s=-1;s<=1;s+=2) {
                    int edge=count;
                    vertex(P(rib.x+s*.128f*b,h-.061f,rib.z-s*.128f*a),
                           s<0?0x2b6832:0x52943d);
                    face(k,k+1,edge);face(k+1,k+2,edge);
                }
            }
            flower_stem(x,z,.273f,.348f+i*.027f,i==0 || i==3?0xffb785:0xffdb79);
        }
        fitted(8.477f,7.893f,0,1.841f,.537f,2.141f,.096f,0x804627);
        fitted(8.477f,7.953f,2.085f,1.954f,.716f,.154f,.087f,0xd98d51);
        top_tile(IT_IS_KOA,8.477f,7.953f,2.252f,1.779f,.713f,0xeeb78b);
        gate_television(8.477f,8.151f,.712f);
        houseplant(2,10);houseplant(9,10);
    } else {
        runner(5.5f,6.5f,6,true,r==ROOM_ROUTE_51_GATE?0xff8066:0xff7075);
        // Both ends of the runner extend a full tile beyond the hall.
        // Give each side exit a sill beneath the carpet, including 51/53.
        for(int s=-1;s<=1;s+=2) {
            float x=5.5f+s*5.5f;
            cuboid(x,6.5f,-.37f,1,2,.37f,0x834927);
            for(int k=-1;k<=1;k+=2)
                cuboid(x,6.5f+k*.958f,.018f,1,.082f,.084f,0xeeb969);
        }
        // The TV partition leaves the officer's booth open.
        Color route=east_gate(r)?gate_enamel(r):r==ROOM_ROUTE_51_GATE?0x277e73:0xb13e37;
        cuboid(5.5f,3.964f,0,3.919f,.998f,2.737f,0x845530);
        panel_face(IT_IS_CABIN,5.5f,4.493f,.01f,3.919f,2.741f);
        top_tile(IT_IS_DECK,5.5f,3.964f,2.76f,4.027f,1.107f,0xe3c9af);
        cuboid(5.5f,4.481f,2.624f,4.092f,.152f,.171f,route);
        for(int k=-1;k<=1;k+=2) {
            float x=5.5f+1.864f*k;
            cuboid(x,4.547f,.021f,.126f,.192f,2.623f,0x844029);
            cuboid(x,4.547f,2.384f,.19f,.215f,.137f,0xffc965);
        }
        cuboid(5.5f,2.476f,0,3.902f,2.01f,2.652f,0x774931);
        top_tile(IT_IS_DECK,5.5f,2.476f,2.671f,3.898f,2.012f,0xaa8479);
        if(eye_x>room_x(7.5f)) {
            float wall=room_x(7.481f),rear=room_z(1.51f),front=room_z(4.449f);
            room_surface(IT_IS_CABIN,P(wall,2.654f,rear),P(wall,2.654f,front),
                         P(wall,0,front),P(wall,0,rear),0xd7cec3,0xa99386);
        }
        gate_chart(9,1.952f);
        gate_desk(false,route);
        gate_television(5.5f,4.468f,1);
        houseplant(1,9);houseplant(10,9);
        for(int x=4;x<=7;x++)island_seat(x,9,0xce8c3e);
    }
}


// Place props on furniture or the back wall, clear of the source walking
// grid. The residents' conversations explain the objects around them.
static void tangelo_details(int r) {
    if(r==ROOM_TANGELO_NORTH_HOUSE) {
        // Jenny points out the islands. Red on the chart marks Tangelo.
        cuboid(5.535f,.529f,1.297f,2.09f,.114f,1.493f,0x69412b);
        panel_face(IT_IS_NAV_CHART,5.535f,.607f,1.381f,1.924f,1.322f);
        top_tile(IT_IS_SKY_RUG,3.5f,3.5f,.014f,4.36f,2.56f,0xcaf7ff);
        island_ledger(3.61f,3.32f,.927f);
        pottery(3.05f,3.994f,.931f,0x4588b1);
        // Folded field glasses with two shaded eyepieces.
        for(int k=0;k<2;k++) {
            cuboid(4.058f+.163f*k,3.76f,.926f,.132f,.337f,.176f,0x385365);
            cuboid(4.058f+.163f*k,3.925f,.936f,.148f,.081f,.144f,0x162133);
        }
        cuboid(4.147f,3.73f,1.009f,.306f,.121f,.061f,0x9abecd);
    } else if(r==ROOM_TANGELO_EAST_HOUSE) {
        // A silver cup, the Mikan crest and a closed Gym challenge book.
        cuboid(1.174f,.52f,1.439f,1.018f,.134f,1.316f,0x745035);
        panel_face(IT_IS_WATER_SEAL,1.174f,.612f,1.52f,.891f,1.155f);
        cuboid(2,1,1.001f,.46f,.424f,.122f,0x734635);
        crock(2,1,1.125f,.169f,.236f,1,.63f,0xf6cb62,0xb78131);
        crock(2,1,1.354f,.298f,.384f,.33f,1.05f,0xb4ccdb,0x466084);
        top_tile(IT_IS_ROSE_RUG,3.5f,3.5f,.015f,4.12f,2.38f,0xffe6bd);
        cuboid(3.8f,3.652f,.925f,.597f,.729f,.104f,0x703446);
        cuboid(3.826f,3.68f,.957f,.53f,.706f,.052f,0xffebba);
        top_tile(IT_IS_WATER_SEAL,3.8f,3.652f,1.049f,.29f,.29f,0xffffff);
        indoor_flowers(3.09f,3.15f,.921f,0xff7348);
    } else if(r==ROOM_TANGELO_WEST_HOUSE) {
        // Tea for Grampy. Keep the original chores book at (3,3).
        island_ledger(3,3,.937f);
        top_tile(IT_IS_SKY_RUG,3.895f,3.818f,.924f,.824f,.582f,0xffffbf);
        crock(3.955f,3.755f,.943f,.297f,.366f,.676f,.614f,0x287a70,0x214941);
        crock(3.955f,3.755f,1.313f,.185f,.101f,1,.286f,0x9cd8ae,0x1b7776);
        cuboid(3.764f,3.755f,1.167f,.188f,.108f,.123f,0x6cb69a);
        pottery(3.114f,3.984f,.934f,0x80bb8d);
        pottery(4.023f,3.066f,.934f,0xdb9169);
        indoor_flowers(4,1,1.857f,0xff9273);
    } else if(r==ROOM_TANGELO_SOUTH_HOUSE) {
        // Cyndaquil sits on a little woven mat on the low table.
        top_tile(IT_IS_ROSE_RUG,2.552f,3,.013f,3.449f,2.699f,0xffdab0);
        top_tile(IT_IS_ROSE_RUG,2.091f,3,.924f,.899f,.728f,0xffd88f);
        indoor_flowers(3.068f,3,.928f,0xffb127);
        cuboid(5.588f,.53f,1.422f,1.549f,.137f,1.165f,0x89512d);
        panel_face(IT_IS_TV,5.588f,.621f,1.507f,1.411f,.988f);
    }
}

// Small standing scallops on the sill. Each ridge folds back into the
// hinge, giving the two sides of a rib different colours.
static void shell_sample(float x,Color tone) {
    float u=room_x(x),v=room_z(.734f);
    Pt hinge=P(u,1.528f,v+.089f);
    for(int i=0;i<6;i++) {
        float a=(i-3)*.351f,b=a+.351f,m=a+.1755f;
        Pt l=P(u+.334f*sinf(a),1.53f+.384f*cosf(a),v);
        Pt r=P(u+.334f*sinf(b),1.53f+.384f*cosf(b),v);
        Pt ridge=P(u+.357f*sinf(m),1.53f+.421f*cosf(m),v+.059f);
        tri(hinge,l,ridge,shade(tone,194));
        tri(hinge,ridge,r,color_mix(tone,0xfff5d6,96));
    }
}

static void east_cottage(int r) {
    if(r==ROOM_SHELL_HOUSE) {
        for(int i=-1;i<=1;i++)shell_sample(5.395f+.53f*i,
                i<0?0xed755c:i?0x74c0cc:0xffc465);
        // A specimen of the same spiral shell found on the beach.
        // Its lowest point rests on velvet, clear of all four seats.
        const float scale=1.34f;
        cuboid(3.5f,3.343f,.915f,1.057f,1.017f,.077f,0x6f4330);
        cuboid(3.5f,3.343f,.989f,1.021f,.981f,.048f,0xe8ad59);
        top_tile(IT_IS_SKY_RUG,3.5f,3.343f,1.054f,.96f,.924f,0x8b9fc4);
        disc(room_x(3.5f),1.067f,room_z(3.348f),.438f,.318f,0x253954);
        conch(room_x(3.5f),1.072f+.004f*CONCH_LIFT*scale,room_z(3.343f),scale,true);
        island_ledger(3.5f,4.028f,.919f);
        indoor_flowers(7,1,1.874f,0xff9079);
    } else {
        // A copper kettle and two glazed cups after the descent.
        top_tile(IT_IS_ROSE_RUG,3.5f,3.253f,.918f,1.068f,.909f,0xffd999);
        crock(3.5f,3.256f,.948f,.388f,.426f,.81f,.567f,0xbe622e,0x975034);
        crock(3.5f,3.256f,1.371f,.252f,.084f,1,.589f,0xffb042,0x824637);
        for(int side=-1;side<=1;side+=2) {
            cuboid(3.5f+.206f*side,3.256f,1.295f,.051f,.069f,.347f,0x543431);
            pottery(3.5f+.281f*side,3.991f,.918f,side<0?0x4085ab:0x7bc5bc);
        }
        cuboid(3.5f,3.256f,1.632f,.463f,.081f,.102f,0x70412a);
        cuboid(3.799f,3.256f,1.18f,.232f,.129f,.144f,0xe48837);
        cuboid(3.879f,3.256f,1.303f,.122f,.119f,.093f,0xffb655);
        // A little model of the plum-coloured gondola on the shutter shelf.
        cuboid(5.39f,.731f,1.536f,.63f,.24f,.353f,0x903565);
        cuboid(5.39f,.731f,1.881f,.693f,.262f,.061f,0x4b3f59);
        for(int i=-1;i<=1;i++)
            wall(room_x(5.39f+.187f*i-.075f),1.689f,room_z(.868f),.15f*CELL,.156f,0xfff4d8);
        cuboid(5.39f,.731f,1.941f,.071f,.099f,.177f,0x3f4458);
        cuboid(5.39f,.731f,2.101f,.287f,.116f,.073f,0x614557);
        indoor_flowers(7,1,1.874f,0xd6f5ff);
    }
}

static void cottage_hobbies(int room);
static void cottage_table(float x,float z,float w,float d) {
    dining_frame(x,z,w,d,false);
    top_tile(IT_IS_KOA,x,z,.901f,w+.012f,d+.012f,0xfff4da);
}
// Slippers left on the board side, toes facing the raised straw mats.
// A low open heel, turned-up upper and cloth binding share the footbed.
static void house_slippers(float x,float z,Color cloth) {
    if(!room_visible(x,z,.09f,.79f))return;
    for(int side=-1;side<=1;side+=2) {
        float u=room_x(x+.172f*side),v=room_z(z+.039f*side);
        disc(u,.015f,v,.210f,.347f,0x734435);
        disc(u,.034f,v,.179f,.311f,0xf4cd89);
        disc(u,.042f,v,.143f,.286f,0xd19353);
        if(count+12>BATCH)submit();
        int k=count;
        for(int i=-1;i<=1;i++) {
            float y=i?.059f:.171f;
            vertex(P(u+i*.130f,.058f,v-.265f),shade(cloth,159));
            vertex(P(u+i*.164f,y,v-.134f),shade(cloth,i?217:253));
            vertex(P(u+i*.161f,y+.015f,v+.035f),i?cloth:color_mix(cloth,0xffffff,104));
            vertex(P(u+i*.160f,y+.008f,v+.067f),0xffe4c2);
        }
        for(int i=0;i<8;i++)if(i%4!=3) {
            face(k+i,k+i+1,k+i+4);
            face(k+i+4,k+i+1,k+i+5);
        }
    }
}

static void island_beach_house(int r) {
    bool east=r==ROOM_SHELL_HOUSE || r==ROOM_NAVEL_HOUSE;
    bool trad=(r>=ROOM_JUNGLE_HOUSE && r<=ROOM_CISSYS_HOUSE) || r==ROOM_PINKAN_HOUSE || east;
    bool aria=r==ROOM_ARIAS_HOUSE || r==ROOM_PINKAN_HOUSE;
    int floor=aria?IT_IS_TATAMI_SMALL:trad?IT_IS_TATAMI:IT_IS_PINK_WEAVE;
    island_shell(r,floor,IT_IS_TIMBER,0,0,8,8,0x9c6039);
    if(trad)house_slippers(aria?6.f:4.f,6.233f,aria?0xc14c67:0x317592);
    island_carpet(2.5f,7,trad && !aria);
    houseplant(0,6.61f);houseplant(7,6.61f);
    if(trad) {
        mikan_wall(r);
        int side=aria?1:0;
        cabinet(side?1:7,.943f,.772f,1.848f,0xca8a4d,false);
        cottage_table(side?4.5f:.5f,1,1.93f,.867f);
        island_ledger(side?4.57f:.62f,.95f,.936f);
        if(aria)cabinet(2,.959f,.776f,1.056f,0xcb8645,false);
    } else if(r==ROOM_TANGELO_EAST_HOUSE || r==ROOM_MAGIKARP_HOUSE ||
              r==ROOM_NAME_RATER_HOUSE || r==ROOM_SUNBURST_HOUSE) {
        cabinet(2,.969f,.798f,.942f,0xc58547,false);
        for(int x=r==ROOM_MAGIKARP_HOUSE?5:4;x<=5;x++)cabinet(x,.979f,.797f,2.083f,0xb67743,true);
    } else {
        cabinet(2,.969f,.795f,1.79f,0xc38748,false);
        cabinet(4,.969f,.795f,1.79f,0xc38748,false);
    }
    tv_stand(3);
    if(!trad)tangelo_details(r);
    if(r==ROOM_TANGELO_SOUTH_HOUSE) {
        // Stripe-backed settee with cushions on the two occupied tiles.
        cuboid(5.5f,.858f,.047f,1.926f,.681f,.372f,0x6aaac7);
        cuboid(5.5f,.647f,.303f,1.912f,.262f,.779f,0xaddce2);
        for(int i=-1;i<=1;i+=2) {
            cuboid(5.5f+i*.843f,.895f,.371f,.219f,.738f,.289f,0xe5dacb);
            top_tile(IT_IS_ROSE_RUG,5.5f+i*.36f,.985f,.441f,.682f,.422f,0xfff6eb);
        }
        cottage_table(2.5f,3,1.925f,.959f);
        island_seat(2,2,0x61bd94);
        return;
    }
    // Tea mat and the four sitting places remain passable source tiles.
    if(trad) {
        Color dye=aria?0xffa1d9:r==ROOM_THICKET_HOUSE?0xb7ffa4:0xf2f9ff;
        top_tile(aria?IT_IS_ROSE_RUG:IT_IS_SKY_RUG,3.5f,3.5f,.019f,
                 aria?4.16f:2.122f,2.294f,dye);
    }
    cottage_table(3.5f,3.5f,trad && !aria?1.21f:1.885f,1.793f);
    for(int x=2;x<=5;x+=3)for(int z=3;z<=4;z++)
        island_stool(x,z,x==2?1:-1,aria?0xf7b8c1:trad?0xffdfac:r==ROOM_TANGELO_NORTH_HOUSE?0x60bfd0:
                        r==ROOM_TANGELO_WEST_HOUSE?0x8bd194:0xdb9c57);
    if(east)east_cottage(r);
    else if(r>=ROOM_ABANDONED_HOUSE)cottage_hobbies(r);
    else if(r==ROOM_JUNGLE_HOUSE) {
        // The fisherman has just hooked Totodile. Leave a bait crock
        // next to his reel rather than another decorative vase.
        crock(3.47f,3.19f,.925f,.282f,.391f,.75f,1,0x81b9ab,0x4a3330);
        crock(3.261f,3.821f,.925f,.161f,.108f,1,1,0xecc464,0x994830);
    } else if(r==ROOM_BERRY_MASTER_HOUSE) {
        island_berries(3.5f,3.5f,.918f);
        indoor_flowers(7,1,1.936f,0xff7583);
    } else if(r==ROOM_MIKAN_HOUSE || r==ROOM_THICKET_HOUSE || aria) {
        indoor_flowers(3.5f,3.27f,.924f,aria?0xf8ada8:r==ROOM_MIKAN_HOUSE?0x78d8ff:0xffbe56);
        pottery(3.204f,3.99f,.932f,aria?0xffd092:0x6ecbde);
    }

    if(indoor_chair(r,7,1))
        island_seat(7,1,0x50c59e);
}
static void barn_jug(float x,float z) {
    if(!room_visible(x,z,.57f,.92f))return;
    island_spot(x,z,.514f,.414f,0x80502b);
    // A galvanized milk can. Eight rings share a single vertex load,
    // from the rolled foot to the shoulder, neck and rolled lid.
    static const int8_t side[][2]={{10,4},{4,10},{-4,10},{-10,4},{-10,-4},{-4,-10},{4,-10},{10,-4}};
    static const uint8_t profile[][2]={{39,1},{42,8},{38,13},{38,62},{41,67},{26,81},{26,91},{33,96}};
    static const Color steel[]={0x40494e,0xd0d9db,0x606f7e,0xd2e5ea,0xf4f5e7,0x8d9eab,0x394a55,0xe1e7e4};
    static const uint8_t shine[]={191,234,255,158,175,204,225,161};
    float u=room_x(x),v=room_z(z);
    _Static_assert(BATCH>=64,"The milk can must fit a single vertex load");
    submit();
    for(int i=0;i<8;i++)for(int k=0;k<8;k++) {
        float r=profile[k][0]*.001f;
        vertex(P(u+side[i][0]*r,profile[k][1]*.01f,v+side[i][1]*r),shade(steel[k],shine[i]));
    }
    for(int i=0;i<8;i++) {
        int j=(i+1)&7,a=i*8,b=j*8;
        // The rolled foot and shoulder can still catch the eye over the
        // back of the can. The upright and undercut faces cannot.
        float facing=(side[i][0]+side[j][0])*(eye_x-u)+(side[i][1]+side[j][1])*(eye_z-v);
        for(int k=0;k<7;k++) {
            if(facing<=0 && eye_y>1 && k!=1 && k!=4)continue;
            face(a+k,b+k,b+k+1);
            face(a+k,b+k+1,a+k+1);
        }
    }
    for(int i=1;i<7;i++)face(7,8*i+7,8*i+15);
    disc(u,.98f,v,.257f,.257f,0x90a9b6);
    // The loop grips stay inside their tile, even on the paired cans.
    for(int s=-1;s<=1;s+=2) {
        float a=s>0?u+.354f:u-.57f;
        box(a,.376f,v-.056f,.216f,.062f,.112f,0x66767e);
        box(a,.657f,v-.056f,.216f,.069f,.112f,0xb1c3c5);
        box(u+s*.536f-.034f,.432f,v-.056f,.068f,.236f,.112f,0x66707b);
        box(u+s*.118f-.027f,.978f,v-.05f,.054f,.121f,.1f,0x485259);
    }
    box(u-.174f,1.067f,v-.055f,.348f,.084f,.11f,0x77482e);
    wall(u-.13f,.287f,v+.391f,.26f,.233f,0x366e87);
    wall(u-.094f,.321f,v+.406f,.188f,.165f,0xffedd1);
    // A blue drop on the enamel dairy stamp.
    quad(P(u,.467f,v+.422f),P(u+.052f,.385f,v+.422f),
         P(u,.351f,v+.422f),P(u-.052f,.385f,v+.422f),0x42819f);
}

static void barn_trough(int x,int z) {
    float m=x+.5f;
    if(!room_visible(m,z,.34f,1.48f))return;
    float u=room_x(m),v=room_z(z);
    floor_rect(u-1.263f,.012f,v-.51f,2.526f,1.061f,0x905224);
    // The water sits inside the four timber rails. Carry the plank
    // texture around the end grain visible from the side of the stall.
    float f=v+(eye_z>v?.449f:-.449f),e=u+(eye_x>u?1.176f:-1.176f);
    room_surface(IT_IS_DECK,P(u-1.176f,.546f,f),P(u+1.176f,.546f,f),
                 P(u+1.176f,.096f,f),P(u-1.176f,.096f,f),0xfff1c6,0xcb9978);
    room_surface(IT_IS_DECK,P(e,.546f,v-.449f),P(e,.546f,v+.449f),
                 P(e,.096f,v+.449f),P(e,.096f,v-.449f),0xe7aa77,0xb78363);
    for(int s=-1;s<=1;s+=2) {
        float b=m+s*.682f;
        cuboid(b,z,0,.197f,.772f,.153f,0x654027);
        cuboid(b,z,.111f,.106f,.737f,.447f,0x5a4940);
        cuboid(b,z+.385f,.359f,.062f,.048f,.077f,0xe9b16e);
        cuboid(m,z+s*.35f,.527f,1.97f,.102f,.161f,0xb37236);
        cuboid(m+s*.929f,z,.527f,.112f,.598f,.161f,0xcd934e);
        cuboid(b,z+.35f,.682f,.106f,.107f,.035f,0x816246);
    }
    top_tile(IT_IS_POOL,m,z,.572f,1.766f,.618f,0xa4e3de);
    floor_rect(u-.839f,.596f,v-.162f,.636f,.048f,0xbce6df);
    floor_rect(u-.499f,.594f,v-.082f,.544f,.037f,0xa6e0e1);
}

static void barn_straw(void) {
    // Tenths of a tile. Broken handfuls collect beside the racks and
    // troughs and around the stacked bales. Leave the main lane bare.
    static const int8_t spills[][2]={
        {-1,16},{3,15},{10,16}, {40,15},{44,16},{51,16}, {81,16},{89,15},
        {78,34},{84,35}, {4,43},{8,46},{17,47},{28,46},
        {61,47},{66,46},{77,47},{88,46}, {2,35},{6,38},{0,56},{8,55},{14,64},{16,71}
    };
    IndoorTexture t=indoor_tex[IT_IS_HAY];
    for(unsigned i=0;i<sizeof(spills)/sizeof(*spills);i++) {
        float x=spills[i][0]*.1f,z=spills[i][1]*.1f;
        if(!room_visible(x,z,.06f,.6f))continue;
        // A low ridge, two sloping sides and a few stalks projecting
        // past the cut ends. Only use the loose grain between the ropes.
        float u=room_x(x),v=room_z(z),r=i&2?.237f:.156f,a=i&1?.093f:-.071f;
        Pt l=P(u-r*.43f,.071f,v-a*.37f),b=P(u+r*.51f,i&4?.147f:.096f,v+a*.51f);
        Pt p=P(u-r-.139f,.016f,v-a-.073f),q=P(u+r+.128f,.017f,v+a-.176f);
        Pt w=P(u-r-.065f,.017f,v-a+.173f),e=P(u+r+.025f,.016f,v+a+.105f);
        tex(INDOOR_BASE+t.page,t.u+8,t.v,15,14,p,q,b,l,0xb87a33,0xfaca73);
        tex(INDOOR_BASE+t.page,t.u+8,t.v+14,15,14,l,b,e,w,0xffeca4,0xf1af57);
        tri(p,l,w,0xc9893c);
        tri(q,b,e,0xd59e53);
        for(int k=-1;k<=1;k++) {
            float d=u+k*.065f;
            tri(P(d,.113f,v),P(d+.048f,.093f,v),P(d+a*2.24f-k*.147f,.022f,v+.226f+k*.095f),
                k?0xffd066:0xac6126);
        }
    }
}

static void barn_bale(float x,float z,float y,float h) {
    float u=room_x(x),v=room_z(z),t=y+h;
    float edge=u+(eye_x>u?.61f:-.61f),f=v+(eye_z>v?.59f:-.59f);
    // Carry the cut straw around the end of the bale. The bindings
    // follow the same two positions as the twine on the face and top.
    room_surface(IT_IS_HAY,P(u-.61f,t,f),P(u+.61f,t,f),
                 P(u+.61f,y,f),P(u-.61f,y,f),0xffe59a,0xab6932);
    IndoorTexture straw=indoor_tex[IT_IS_HAY];
    tex(INDOOR_BASE+straw.page,straw.u+8,straw.v,15,32,P(edge,t,v-.59f),P(edge,t,v+.59f),
                 P(edge,y,v+.59f),P(edge,y,v-.59f),0xd49554,0x9e622a);
    top_tile(IT_IS_HAY,x,z,t,.957f,.928f,0xffecc2);
    for(int s=-1;s<=1;s+=2) {
        float a=u+s*.337f;
        box(a-.032f,t-.019f,v-.593f,.064f,.06f,1.186f,0xc78c4a);
        wall(a-.032f,y,f+.014f,.064f,h,0x925128);
        if(y<.25f)box(a-.053f,y+h*.46f,v+.594f,.106f,.093f,.061f,0xdfa454);
    }
}

static void barn_rail(float x) {
    if(!room_visible(x,5,.52f,2.68f))return;
    for(int j=-2;j<=2;j++) {
        float b=x+.953f*j;
        joinery(b,5,.958f,.122f,0xad6932);
        cuboid(b,5,.942f,.186f,.212f,.117f,0xd99648);
        if(j==-2 || j==2)cuboid(b,5,1.051f,.153f,.18f,.042f,0xeeab60);
    }
    IndoorTexture plank=indoor_tex[IT_IS_DECK];
    float front=room_z(5.159f),back=room_z(4.997f);
    float l=room_x(x-1.98f),r=room_x(x+1.98f);
    for(int k=0;k<2;k++) {
        float y=.239f+.426f*k;
        // The grain is the front face itself, including at the far rail.
        if(eye_z<back)wall(l,y,back,r-l,.172f,0x833d25);
        float edge=eye_x<l?l:r;
        quad(P(edge,y,back),P(edge,y,front),P(edge,y+.172f,front),P(edge,y+.172f,back),0x713a21);
        cuboid(x,5.078f,y+.162f,3.96f,.167f,.041f,0xd9934d);
        for(int i=0;i<2;i++) {
            float a=room_x(x-1.98f+1.98f*i),b=a+1.98f*CELL;
            tex(INDOOR_BASE+plank.page,plank.u+3,plank.v+8*(k*2+i),26,8,
                P(a,y+.166f,front),P(b,y+.166f,front),P(b,y,front),P(a,y,front),
                0xffdeaa,0xd3956c);
        }
        for(int j=-2;j<=2;j++)
            wall(room_x(x+.953f*j)-.031f,y+.058f,front+.024f,.062f,.067f,0x563422);
    }
}

static void island_barn(void) {
    island_shell(ROOM_RANCH_BARN,IT_IS_BARN_TILE,IT_IS_CABIN,0,0,10,8,0x94512a);
    for(int i=0;i<3;i++)barn_trough(i*4,1);
    for(int i=0;i<4;i++) {
        float x=i*3;
        cuboid(x,.54f,0,.18f,.255f,3.82f,0x70402c);
        cuboid(x,.59f,2.62f,.257f,.316f,.31f,0x9c643a);
    }
    for(int i=0;i<3;i++) {
        float x=1.5f+3*i;
        grove_window(ROOM_RANCH_BARN,x,.451f,1.32f,2,1.324f);
        cuboid(x,.596f,1.876f,2.032f,.077f,.088f,0x81492b);
    }
    barn_trough(8,3);barn_jug(2,1);barn_jug(2,6);barn_jug(8,4);barn_jug(9,4);
    barn_straw();
    barn_rail(1.47f);barn_rail(7.53f);
    top_tile(IT_IS_SKY_RUG,9,6.5f,.032f,.93f,2,0xfff6df);
    if(room_visible(0,4,.377f,1.013f))barn_bale(0,4,.018f,.704f);
    if(room_visible(.5f,6.5f,.7f,1.98f)) {
        barn_bale(0,6,.018f,.642f);
        barn_bale(.032f,6,.656f,.672f);
        barn_bale(1,6,.018f,.675f);
        barn_bale(1,7,.018f,.669f);
    }
}

// Surface material depends only on the bridge layout. Automatic jumps
// still use the original collision cells in gym_jump.
static void gym_stone(int x,int z) {
    bool raft=(x>=9 && x<=10 && z>=6 && z<=9) || (z>=10 && z<=11) ||
              (x==6 && z>=8) || (x>=12 && x<=14 && z==8);
    if(raft) {
        // Stand the planks in the water and end the fascia exactly at
        // deck height. Adjacent tiles share an edge, including on jumps.
        float u=room_x(x-.5f),v=room_z(z-.5f),edge=eye_x>room_x(x)?u+CELL:u;
        float f=eye_z>room_z(z)?v+CELL:v;
        gradient(P(u,0,f),P(u+CELL,0,f),P(u+CELL,-.37f,f),P(u,-.37f,f),0xad6639,0x443b41);
        gradient(P(edge,0,v),P(edge,0,v+CELL),P(edge,-.37f,v+CELL),P(edge,-.37f,v),
                 0x895235,0x303143);
        top_tile(IT_IS_DECK,x,z,0,1,1,0xffebae);
    } else {
        // Keep the submerged support. One cutout supplies the lit rim
        // and inset face without several concentric fans per jump tile.
        cuboid(x,z,-.362f,.647f,.603f,.38f,0x404e6a);
        top_tile(IT_IS_STONE,x,z,.035f,.987f,.927f,0x98afcd);
    }
}

// The far wall and the side aisles are cut away only when the camera
// is on the outside. Their facing is the same paper screen as the arena.
static void pool_walls(void) {
    for(int i=0;i<3;i++) {
        float x=i==1?19.5f:-.5f,z=i==1?.48f:i==2?19.48f:.48f;
        if(i && (i==1?eye_x>=room_x(x):eye_x<=room_x(x)))continue;
        float sx=i?0:4,sz=i==1?3.8f:i==2?-3.8f:0;
        for(int k=0;k<5;k++,x+=sx,z+=sz) {
            if(!room_visible(x+.5f*sx,z+.5f*sz,2.34f,3.94f))continue;
            bath_wall(room_x(x),room_z(z),sx*CELL,sz*CELL,i?(k&1):(k==1 || k==3));
        }
    }
}

static void heated_stone(int x,int z) {
    float u=room_x(x-.5f),v=room_z(z-.5f);
    tex(SPRING_INK,32,16,32,16,P(u,0,v),P(u+2*CELL,0,v),
        P(u+2*CELL,0,v+CELL),P(u,0,v+CELL),0xe9ecff,0xfff5f0);
}

// Two cypress washing troughs lead to the pool, with a short bamboo
// inlet and a signpost on the trainer-facing end of each partition.
static void bath_trough(int x,float time) {
    cuboid(x,16.98f,0,.815f,2.896f,.598f,0x82432f);
    top_tile(IT_IS_POOL,x,16.77f,.611f,.742f,2.315f,0xbbffde);
    for(int k=-1;k<=1;k+=2)
        cuboid(x+.389f*k,16.92f,.533f,.109f,2.754f,.186f,0xe9a55c);
    cuboid(x,15.617f,.562f,.825f,.127f,.144f,0xe0a15d);
    cuboid(x,15.825f,.581f,.118f,.146f,.856f,0x8fa337);
    cuboid(x,15.999f,1.326f,.109f,.497f,.111f,0xbdc63c);
    float u=room_x(x),v=room_z(16.237f);
    spring_fall(u,v,.043f,1.339f,.618f,time,0);
    disc(u,.624f,v,.162f+.037f*wave_sin(time*7),.097f,0xcdffeb);
    cuboid(x,18,0,.831f,.786f,1.557f,0x71362d);
    panel_face(IT_IS_WATER_SEAL,x,18.404f,.484f,.764f,.977f);
    cuboid(x,18,1.509f,.921f,.916f,.141f,0xfab964);
    top_tile(IT_IS_KOA,x,18,1.669f,.916f,.902f,0xffebc6);
    top_tile(IT_IS_WATER_SEAL,x,18,1.681f,.639f,.65f,0xffffff);
}

static void courtyard(float time) {
    // The palms and sandy margins still occupy the fenced courtyard
    // from the handheld. Keep its walkable vestibules clear at x=6,
    // z=14..15 and x=10..11, z=12.
    cuboid(9.5f,11.825f,-.391f,8,.329f,.878f,0x7c4f30);
    cuboid(9.5f,15.282f,0,8,.215f,.414f,0x804627);
    cuboid(9.5f,15.282f,.404f,8,.282f,.108f,0xffbd68);
    panel_face(IT_IS_DECK,9.5f,15.402f,.014f,7.968f,.36f);
    float x=room_x(9.5f),z=room_z(13.61f);
    disc(x,.059f,z,3.053f,1.56f,0x634433);
    disc(x,.081f,z,2.862f,1.472f,0xbd9162);
    // An inset of hot turquoise water ringed by warm tumbled stones.
    top_tile(IT_IS_POOL,9.5f,13.61f,.134f,3.518f,1.589f,0xb4ffcc);
    for(int j=0;j<16;j++) {
        float ca=dx[j&7],sa=dz[j&7];
        if(j>=8) {
            float a=ca*.92388f-sa*.38268f;
            sa=sa*.92388f+ca*.38268f;ca=a;
        }
        float u=x+ca*2.579f,v=z+sa*1.246f;
        reef_stack(reef_slot(),u,v,.813f,.653f,.42f+.073f*(j%3),.414f*j,seed(j,99));
    }
    for(int i=-1;i<=1;i+=2) {
        houseplant(9.5f+2.278f*i,13.329f);
        float side=9.5f+3.48f*i;
        cuboid(side,13.5f,0,.206f,4,.523f,0x7f5736);
        cuboid(side,13.5f,.518f,.26f,4,.138f,0xffc36b);
        float h=.178f+.014f*wave_sin(time*2.76f+i);
        disc(x+.97f*i,h,z,.435f,.13f,0x97e5c6);
        disc(x+.97f*i,h+.012f,z,.369f,.11f,0x37a7b0);
    }
}

static void island_gym(float time) {
    const int room=ROOM_MIKAN_GYM;
    // The two pools sit below the slate floor. Water reflections drift in
    // world space while the ledges stay attached to their collision cells.
    float flow=.065f*wave_sin(time*1.48f);
    for(int z=4;z<20;z+=2)for(int x=0;x<20;x+=2) {
        if((z>=16 && (z==16 || (x>=6 && x<=12))) ||
           (z>=12 && x>=6 && x<=12) || !room_visible(x+.5f,z+.5f,0,2.046f))continue;
        top_tile(IT_IS_POOL,x+.5f+flow,z+.5f,-.331f,2,2,0xb3ffdc);
    }
    int front=(int)((eye_z-origin_z)/CELL+1.5f);
    if(front>20)front=20;
    paving((RoomEdges){5,18,15,20},PLANK_FLOOR,5,18,15,20,0xffdfb0);
    for(int z=1;z<front;z++)for(int x=0;x<20;x++) {
        bool slate=z<=3 || (z>=12 && z<=17);
        if(!(slate && !(x&1)?room_visible(x+.5f,z,0,1.53f):room_visible(x,z,.24f,1.17f)))continue;
        int col=indoor_collision(room,x,z);
        bool apron=z<=3 || (z>=16 && (z<=17 || (x>=5 && x<=14))) ||
                   (z>=12 && z<=15 && x>=6 && x<=13);
        if(apron) {
            if(slate) {
                if(!(x&1))heated_stone(x,z);
            }
            if(z==3 || z==17 || z==19)panel_face(IT_IS_CLIFF,x,z+.5f,-.42f,1,.42f);
            if(col==IN_WARP_PANEL || (x==12 && z==18)) {
                top_tile(IT_IS_GATEWAY,x,z,.025f,.983f,.982f,0xffffff);
                disc(room_x(x),.043f,room_z(z),.173f+flow,.153f+flow,0xdafff4);
            }
        } else if(col!=IN_WALL)gym_stone(x,z);
        else if(x==0 || x==19 || z==13 || z==4 || (x==8 && z>4 && z<13) ||
                (x==11 && z>4 && z<13)) {
            // The pool partitions are obstacles. A bank of stones
            // distinguishes them from the actual walkable plank tiles.
            unsigned h=seed(x,z);
            y_base=-.25f;
            reef_stack(reef_slot(),room_x(x),room_z(z),1,.917f,.686f+.032f*(h&7),
                       (h&31)*.19f,h);
            y_base=0;
        }
    }
    pool_walls();
    if(room_visible(9.5f,.5f,1.91f,6.84f)) {
        cuboid(9.5f,.57f,1.053f,1.823f,.12f,2.025f,0x203455);
        for(int j=-1;j<=1;j+=2) {
            float x=9.5f+2.63f*j;
            cuboid(x,.573f,.07f,.72f,.21f,3.71f,0x32577e);
            spring_fall(room_x(x),room_z(.783f),.418f,3.58f,.017f,time,j*7);
            spring_crest(room_x(9.5f+3.967f*j),room_z(.737f),.662f,.763f,1.73f);
            cuboid(x,.672f,3.594f,.853f,.35f,.148f,0xd18d47);
            disc(room_x(x),.032f,room_z(.866f),.645f+j*flow,.298f,0x75c7cb);
            disc(room_x(x),.046f,room_z(.81f),.505f-j*flow,.221f,0xdffef4);
            cuboid(9.5f+j*.853f,.701f,.945f,.093f,.109f,2.24f,0xffcb70);
        }
        cuboid(9.5f,.693f,.974f,1.82f,.105f,.107f,0xee9e4a);
        cuboid(9.5f,.693f,3.08f,1.82f,.105f,.11f,0xffdb83);
        top_tile(IT_IS_SKY_RUG,9.5f,1.037f,.023f,2.41f,.903f,0xa3fcff);
        panel_face(IT_IS_WATER_SEAL,9.5f,.645f,1.126f,1.48f,1.882f);
    }
    if(room_visible(9.5f,13.5f,1.04f,5.63f))courtyard(time);
    if(room_visible(9.5f,18,1,5.568f)) {
        island_carpet(9.5f,19,false);
        for(int i=6;i<=13;i+=7)if(room_visible(i,17,.83f,2.238f))bath_trough(i,time);
    }
}

#include "radio_rooms.inc"
#include "pinkan_rooms.inc"
#include "terminal.inc"
#include "navel_station.inc"
#include "kinnow_rooms.inc"
static void island_room(int room,float time,const Adventure *a) {
    if(clinic(room) || room==ROOM_POKECENTER_2F)
        island_clinic(room,time,a->story.clinic_frame,party_count(&a->party));
    else if(room==ROOM_KINNOW_SKATE || room==ROOM_KINNOW_MAIL)kinnow_shop(room);
    else if(room==ROOM_KINNOW_MART)kinnow_market();
    else if(island_mart(room))island_market(room);
    else if(island_gate(room))island_gatehouse(room);
    else if(room==ROOM_MIKAN_GYM)island_gym(time);
    else if(room==ROOM_RANCH_BARN)island_barn();
    else if(room==ROOM_HANGAR)hangar_terminal(time);
    else if(cable_station(room))navel_station(room,time,a);
    else if(room<=ROOM_TIME_CAPSULE)island_link_room(room);
    else if(room==ROOM_RADIO_LOBBY)broadcast_lobby(radio_layout(a));
    else if(radio_room(room))radio_basement(a,time);
    else if(room==ROOM_ABANDONED_HOUSE)derelict_cottage();
    else if(room==ROOM_MILLSWEET_LAB)millsweet_lab(a,time);
    else if(room>=ROOM_MATEOS_HOUSE && room<=ROOM_GLASSBLOWERS_HOUSE_2)glassblowers(&a->story,time);
    else if(room==ROOM_CURIO_SHOP || room==ROOM_ROUTE_55_MANIACS_HOUSE)curiosity_shop(a);
    else island_beach_house(room);
}


// Each simultaneously visible resident gets its own bounded pose slot.
// A single Miltank or Slowpoke mesh can then blink independently of its
// neighbour, and no field streaming cells beyond the normal stage are used.
typedef struct {
    uint8_t room,x,z,slot;
    uint16_t species;
    int8_t yaw;
    uint8_t height;
    int8_t y;
    uint8_t object;
} IslandPet;
static const IslandPet indoor_pets[]={
    {ROOM_TANGELO_SOUTH_HOUSE,2,3,0,BD_CYNDAQUIL,32,77,93,0},
    {ROOM_JUNGLE_HOUSE,7,5,0,BD_TOTODILE,-67,101,2,0},
    {ROOM_ARIAS_HOUSE,2,3,0,BD_CLEFAIRY,-7,82,45,0},
    {ROOM_THICKET_HOUSE,5,3,0,BD_CHIKORITA,44,93,45,0},
    {ROOM_ROUTE_52_CENTER,8,5,0,BD_CATERPIE,-22,62,45,0},
    {ROOM_RANCH_BARN,3,1,0,BD_MILTANK,13,172,0,0},
    {ROOM_RANCH_BARN,9,2,1,BD_MILTANK,-56,172,0,0},
    {ROOM_RANCH_BARN,0,3,2,BD_TAUROS,61,171,0,0},
    {ROOM_MIKAN_GYM,12,10,0,BD_SLOWPOKE,-73,62,-40,0},
    {ROOM_MIKAN_GYM,3,5,1,BD_SLOWPOKE,91,62,-40,0},
    {ROOM_MIKAN_GYM,1,9,2,BD_SLOWPOKE,119,62,-40,0},
    {ROOM_MIKAN_GYM,18,9,3,BD_SLOWPOKE,-96,62,-40,0},
    {ROOM_ABANDONED_HOUSE,7,1,0,BD_GROWLITHE,-46,103,0,1},
    {ROOM_CUT_MASTER_HOUSE,7,1,0,BD_FARFETCH_D,-42,88,45,2},
    // In profile beside Looker the muzzle, striped flank and curled tail
    // stay clear of his coat and the foreground trainer's bandanna.
    {ROOM_RADIO_B2,4,6,0,BD_GROWLITHE,-32,107,0,4},
    {ROOM_RADIO_B2,8,5,1,BD_VOLTORB,-31,86,1,5},
    {ROOM_RADIO_B2,5,7,2,BD_GRIMER,39,107,3,6},
    {ROOM_RADIO_B2,6,2,3,BD_DROWZEE,16,121,70,7},
    {ROOM_MILLSWEET_LAB,2,9,0,BD_MAGIKARP,111,78,40,2},
    {ROOM_MILLSWEET_LAB,9,9,1,BD_MAGIKARP,-72,78,40,3},
    {ROOM_MILLSWEET_LAB,10,1,2,BD_MAGIKARP,-61,94,78,4},
    {ROOM_MATEOS_HOUSE,11,6,0,BD_STARMIE,-27,83,92,1},
    {ROOM_MATEOS_HOUSE,0,4,1,BD_GEODUDE,30,57,92,2},
    {ROOM_MATEOS_HOUSE,0,8,2,BD_VOLTORB,27,69,92,3},
    {ROOM_MATEOS_HOUSE,10,10,3,BD_ONIX_CRYSTAL,-55,210,17,4},
    {ROOM_CURIO_SHOP,7,4,0,BD_TENTACOOL,-23,81,63,7},
};
_Static_assert(sizeof(indoor_pets)/sizeof(*indoor_pets)<=32,"indoor pet mask overflow");

static void placed_pet(const Adventure *a,const IslandPet *p,float *x,float *z) {
    *x=p->x;*z=p->z;
    if(p->room==ROOM_RADIO_B2) {
        if(p->species==BD_GRIMER && (radio_layout(a)&RADIO_GRIMER_MOVED)) {
            // Clear Looker's path before he reaches the second floor tile.
            *z-=a->story.script==N_SAVED?ease(a->story.elapsed,.08f,.39f):1;
        }
        if(p->species==BD_DROWZEE)*z+=.538f;
    } else if(p->species==BD_ONIX_CRYSTAL || (p->room==ROOM_MILLSWEET_LAB && p->object==4)) {
        *x+=.5f;*z+=.5f;
    }
}
static unsigned prepare_pets(const Adventure *a) {
    unsigned mask=0;
    int room=a->story.room;
    for(unsigned i=0;i<sizeof(indoor_pets)/sizeof(*indoor_pets);i++) {
        const IslandPet *p=indoor_pets+i;
        if(p->room!=room || (p->object && !(a->story.props&(1u<<p->object))))continue;
        float x,z;
        placed_pet(a,p,&x,&z);
        // Floating Slowpoke are only 0.62 units tall, starting just
        // below the water. Centre the culling sphere on the actual pose.
        if(room==ROOM_MIKAN_GYM) {
            if(!room_visible(p->x,p->z,-.09f,1.24f))continue;
        } else if(!room_visible(x,z,p->y*.01f+p->height*.005f,
                                p->species==BD_ONIX_CRYSTAL?3.8f:1.88f))continue;
        if((room==ROOM_TANGELO_SOUTH_HOUSE || room==ROOM_JUNGLE_HOUSE ||
            room==ROOM_THICKET_HOUSE) && story_indoor_gift(a,room))continue;
        int species=p->species;
        if(room==ROOM_ABANDONED_HOUSE && (radio_layout(a)&RADIO_ZORUA))species=BD_ZORUA;
        if(!monster_load(p->slot,species,false))continue;
        mask|=1u<<i;
        monster_play(p->slot,MONSTER_IDLE,0);
        if(room==ROOM_MIKAN_GYM) {
            for(int j=0;j<2;j++)disc(room_x(p->x),-.306f+j*.021f,room_z(p->z),
                .756f-.155f*j,.493f-.106f*j,j?0x3785ac:0xb1f8ee);
        } else disc(room_x(x),p->y*.01f+.022f,room_z(z),p->height*.0039f,p->height*.0022f,
                    room==ROOM_RANCH_BARN?0x794222:room==ROOM_RADIO_B2 ||
                    room==ROOM_MILLSWEET_LAB?0x324465:0x8a5637);
    }
    return mask;
}
static void show_pets(const Adventure *a,unsigned mask,float time) {
    for(unsigned i=0;mask;mask>>=1,i++)if(mask&1) {
        const IslandPet *p=indoor_pets+i;
        float y=p->y*.01f;
        if(p->room==ROOM_MIKAN_GYM)y+=sinf(time*2.147f+i)*.041f;
        float x,z;
        placed_pet(a,p,&x,&z);
        bool glass=p->room==ROOM_MATEOS_HOUSE;
        bool still=glass || p->room==ROOM_CURIO_SHOP;
        bool prior=full_daylight;
        Color key=light.actor,rim=light.bounce;
        if(glass) {
            full_daylight=false;
            light.actor=0x6abac9;
            light.bounce=0x285466;
        }
        if(p->room==ROOM_MILLSWEET_LAB && p->object==4) {
            full_daylight=false;
            light.actor=0xa3ccdc;
            light.bounce=0x184260;
        }
        monster_draw(p->slot,x*CELL,y,z*CELL,p->yaw*.017453293f,p->height*.01f,
                     still?.61f:time+i*.43f);
        full_daylight=prior;
        light.actor=key;light.bounce=rim;
    }
}
#pragma GCC pop_options
