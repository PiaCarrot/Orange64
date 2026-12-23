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
           room==ROOM_ROUTE_53_GATE || room==ROOM_ROUTE_53_GATE_2F;
}
static bool clinic(int room) {
    return room==ROOM_TANGELO_CENTER || room==ROOM_MIKAN_CENTER || room==ROOM_ROUTE_52_CENTER;
}
static bool island_mart(int room) {
    return room==ROOM_TANGELO_MART || room==ROOM_MIKAN_MART;
}

static void panel_face(int mat,float x,float z,float y,float w,float h) {
    front_tile(mat,x,z,y,w,h,0xffffff);
}
static void island_spot(float x,float z,float rx,float rz,Color color) {
    disc(room_x(x),.028f,room_z(z),rx,rz,color);
}
static void island_arrow(float x,float z,int sign) {
    float u=room_x(x),v=room_z(z);
    float y=.059f;
    for(int i=-1;i<=1;i+=2)
        if(sign)tri(P(u+.39f*sign,y,v),P(u+.05f*sign,y,v+.24f*i),P(u+.14f*sign,y,v),0xfff1ce);
        else tri(P(u,y,v+.39f),P(u+.23f*i,y,v+.05f),P(u,y,v+.14f),0xfff1ce);
}
static void island_carpet(float x,float z,bool blue) {
    top_tile(blue?IT_IS_SKY_RUG:IT_IS_ROSE_RUG,x,z,.029f,2,.96f,
             blue?0xf1f8ff:0xff8471);
    island_arrow(x,z,0);
}
// Repeat a runner in square sections. Turning the UVs for a long hall
// keeps the piping along its edges and the weave at the same scale.
static void runner(float x,float z,int n,bool across,Color dye) {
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
    cuboid(x,z,0,w,.1f,3.47f,0x263247);
    panel_face(IT_IS_LINK_DOOR,x,z+.076f,0,w,2.68f);
    cuboid(x,z+.06f,2.67f,w,.17f,.128f,0xf2eccf);
}

// All side walls terminate before a camera on the far side sees through
// them. Full-height walls are therefore possible even on the small rooms.
static void island_side(int mat,float x,float rear,float front,int side,Color trim) {
    float d=front-rear;
    if(d<.05f)return;
    float u=room_x(x);
    if(side*(eye_x-u)<0) {
        for(float k=rear;k<front;k+=2) {
            float end=fminf(front,k+2);
            if(!room_visible(x,(k+end)*.5f,1.72f,2.61f))continue;
            float a=room_z(k),b=room_z(end);
            room_surface(mat,P(u,3.66f,a),P(u,3.66f,b),P(u,0,b),P(u,0,a),0xd7d1ca,0xb0a69a);
        }
        cuboid(x,(front+rear)*.5f,2.68f,.096f,d,.098f,trim);
        cuboid(x,(front+rear)*.5f,3.64f,.108f,d,.089f,trim);
    }
    cuboid(x,(front+rear)*.5f,0,.12f,d,.19f,trim);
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
    if(material==IT_IS_TIMBER || island_mart(r) || r==ROOM_RANCH_BARN)z0=.427f;
    float end=north+d-.5f;
    // The checkered floor uses a single repeated 16x16 tile. All other
    // floors combine four movement cells per quad.
    int span=tile==IT_IS_LINK_TILE?1:2;
    float offset=.5f*(span-1);
    for(int z=north;z<north+d;z+=span)for(int x=left;x<left+w;x+=span) {
        float a=x+offset,b=z+offset;
        if(!room_visible(a,b,0,1.9f))continue;
        // A soft contact shadow under the back wall and a cooler edge
        // near the side walls. Adjacent tiles meet at the same value.
        float u=room_x(x-.5f),v=room_z(z-.5f),size=span*CELL;
        Color light=x<left+2 || x>=left+w-2?0xf6efe3:0xffffff;
        room_surface(tile,P(u,0,v),P(u+size,0,v),P(u+size,0,v+size),P(u,0,v+size),
                     z==north?0xb8a4a4:light,z+span==north+d?shade(light,231):light);
    }
    wall(room_x(l),-.37f,room_z(end),w*CELL,.37f,shade(trim,160));
    bool lookout=gate_top(r);
    bool windows=material==IT_IS_TIMBER;
    for(int x=left;x<left+w;x++) {
        if(!room_visible(x,z0,1.76f,2.93f))continue;
        if(lookout && x>=4 && x<=7)continue;
        if(r==ROOM_RANCH_BARN && x%3) {
            // Broad open windows between structural posts.
            panel_face(material,x,z0,0,1,1.32f);
            panel_face(material,x,z0,2.644f,1,1.256f);
            continue;
        }
        if(r==ROOM_HANGAR && x>=5)continue; // Full-height dock windows.
        if(r==ROOM_ROUTE_52_GATE && (x==5 || x==6))continue;
        if((clinic(r) && x==9) || (island_gate(r) && x==(r==ROOM_ROUTE_52_GATE?2:1)))continue;
        if(r==ROOM_POKECENTER_2F && (x==5 || x==9 || x==13))continue;
        if(windows && (x==left || x==left+w-1)) {
            panel_face(material,x,z0,0,1,1.23f);
            panel_face(material,x,z0,2.55f,1,1.35f);
            vista(x,z0+.023f,1.23f,1,1.32f,2);
        } else panel_face(material,x,z0,0,1,3.9f);
    }
    if(lookout) {
        panel_face(material,5.5f,z0,0,4,.88f);
        panel_face(material,5.5f,z0,2.93f,4,.97f);
        grove_window(r,5.5f,z0+.022f,.88f,4,2.05f);
    }
    cuboid(u,z0,3.84f,w+.1f,.16f,.13f,trim);
    cuboid(u,z0,2.86f,w+.09f,.146f,.11f,trim);
    cuboid(u,z0,.008f,w,.124f,.115f,trim);
    if(eye_y<3.81f)floor_rect(room_x(l-.5f),3.85f,room_z(z0-.5f),(w+1)*CELL,(d+1)*CELL,0xf0dbb4);
    for(int s=-1;s<=1;s+=2) {
        float x=s<0?l:edge;
        bool exit=(r==ROOM_ROUTE_51_GATE || r==ROOM_ROUTE_53_GATE || (r==ROOM_RANCH_BARN && s>0));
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
            island_arrow(x+(r==ROOM_RANCH_BARN?-.5f:.5f)*s,6.5f,s);
        }
        cuboid(x,z0,0,.118f,.15f,3.83f,trim);
    }
}

// Chair depth follows the same shin clearance as the cottage furniture.
// Positive and negative side face across a table. Zero faces the aisle.
static void island_stool(float x,float z,int side,Color tone) {
    if(!room_visible(x,z,.27f,.91f))return;
    float w=side?.456f:.61f,d=side?.575f:.456f;
    x-=side*.029f;
    if(!side)z-=.029f;
    island_spot(x,z,.56f*w+.09f,.54f*d+.09f,0x845946);
    for(int k=-1;k<=1;k+=2)
        cuboid(x+k*w*.323f,z,0,.081f,d*.82f,.269f,0x72422b);
    cuboid(x,z,.257f,w,d,.062f,0xb46932);
    cuboid(x,z,.312f,w+.018f,d+.018f,.064f,shade(tone,179));
    cuboid(x,z,.368f,w,d,.073f,tone);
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
    const bool aria=r==ROOM_ARIAS_HOUSE;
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
            if(aria) {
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
                island_counter(u,2,1,.88f,0x495d88);
                wall(room_x(u-.458f),.419f,room_z(2.431f),1.17f,.307f,stripe);
                wall(room_x(u-.36f),.553f,room_z(2.454f),.914f,.063f,0xb7eced);
            }
            if(i==2)fixture(IT_IS_LINK_MACHINE,x,1,.96f,.87f,1.38f,0x415d82);
            cuboid(x-2,1.53f,.015f,.65f,3.79f,2.09f,0x3a548b);
            cuboid(x-2,1.53f,2.1f,.69f,3.86f,.107f,0xadcddc);
            cuboid(x-2,1.53f,2.207f,.468f,3.75f,.039f,stripe);
            if(i<2)for(int k=0;k<3;k++)island_seat(6+4*i+k,6,k==1?0xffda8b:0xdd8735);
        }
        panel_face(IT_IS_TERMINAL,7,3.441f,1.035f,.58f,.75f);
        island_counter(.5f,2,1.94f,.91f,0x5579ad);
        fixture(IT_IS_TERMINAL,2,2,.8f,.67f,1.62f,0x3e4b75);
        // The 2F descent is a hatch in the lower left, not a north stair.
        top_tile(IT_IS_ARROW,0,7,.022f,.94f,.92f,0xffdeb7);
        for(int i=0;i<2;i++)cuboid((i?1:-1)*.45f,7,.02f,.073f,.97f,.23f,0xa84346);
        return;
    }
    runner(2.5f,4.5f,3,false,0xff6a5b);
    island_arrow(2.5f,7,0);
    island_riser(9,0,true);
    cuboid(7.42f,-.37f,1.122f,1.71f,.159f,1.243f,0x5e6a83);
    panel_face(IT_IS_TV,7.42f,-.259f,1.246f,1.49f,.998f);
    // A shallow illuminated canopy draws a line from the healing
    // machine to the nurse. Keep the service counter open along x=2,3.
    Color trim=r==ROOM_ROUTE_52_CENTER?0x198d81:r==ROOM_MIKAN_CENTER?0xd86738:0xba3247;
    cuboid(3.5f,-.343f,1.543f,2.256f,.192f,1.444f,0xa8323e);
    panel_face(IT_IS_CENTER_SEAL,3.5f,-.222f,1.619f,1.004f,1.278f);
    cuboid(2.672f,-.068f,3.021f,5.876f,.731f,.221f,trim);
    cuboid(2.672f,.261f,3.017f,5.874f,.077f,.072f,0xffefb4);
    for(int j=0;j<2;j++) {
        float x=-.108f+j*5.564f;
        cuboid(x,-.092f,.084f,.168f,.356f,2.977f,trim);
        cuboid(x,.053f,.246f,.096f,.097f,2.551f,0xffeec9);
    }
    island_counter(2.5f,2,5.75f,.966f,0xd75658);
    for(int j=0;j<3;j++)
        panel_face(IT_IS_RED_COUNTER,.634f+1.87f*j,2.469f,.065f,1.86f,.746f);
    if(room_visible(1.39f,.8f,1.17f,2.61f)) {
        int loaded=clinic_balls(frame,count);
        bool lit=clinic_bright(frame,count);
        fixture(IT_IS_RESTORE,1.36f,.884f,1.81f,.97f,2.05f,0x9dabb7);
        cuboid(1.36f,.88f,2.08f,1.76f,.96f,.148f,lit?0xff8887:0xdc4049);
        cuboid(1.36f,.892f,2.229f,1.61f,.874f,.059f,lit?0xfffee9:0xffb995);
        // The six lamps light in sync with the machine's two-column tray.
        for(int j=0;j<6;j++)
            cuboid(.7f+j*.264f,1.384f,2.107f,.14f,.076f,.082f,
                   loaded?(j<loaded?(lit?0xfffbd5:0x7ff2e4):0x653847):
                   ((unsigned)(time*6)+j)%8==0?0xfffdd7:0x7ff2e4);
        clinic_tray(1.36f,.892f,2.288f,loaded,lit);
    }
    fixture(IT_IS_TERMINAL,6,1,.85f,.76f,1.79f,0x426595);
    cuboid(4.36f,1.91f,1,.68f,.254f,.41f,0x374363);
    panel_face(IT_IS_PULSE,4.36f,2.06f,1.038f,.589f,.342f);
    for(int j=0;j<2;j++) {
        int x=j?5:0;
        top_tile(IT_IS_SKY_RUG,x,3,.018f,.94f,.957f,0xa3e9ed);
        houseplant(x,3);
    }
    island_seat(8,5,0xfb745c);island_seat(9,5,0xfb745c);
    island_stool(7,6,1,0xfb745c);island_stool(7,7,1,0xfb745c);
    island_bench(8.57f,6.59f,1.62f,1.57f);
    island_ledger(8.53f,6.44f,.938f);
    indoor_flowers(9.04f,6.976f,.931f,0xff9586);
    if(r==ROOM_MIKAN_CENTER)
        panel_face(IT_IS_WATER_SEAL,6.185f,-.406f,2.061f,.572f,.706f);
    else if(r==ROOM_ROUTE_52_CENTER)
        top_tile(IT_IS_NAV_CHART,8.534f,6.978f,.929f,.719f,.393f,0xffedce);
    // Public terminal in the west corner faces the waiting bench.
    fixture(IT_IS_TERMINAL,0,7,.82f,.68f,1.32f,0x855765);
}
static void island_market(int r) {
    island_shell(r,IT_IS_MARKET_TILE,IT_IS_STEEL,0,0,10,8,0x325e9c);
    island_carpet(3.5f,7,true);
    for(int i=0;i<=9;i++) {
        if(i==2 || !room_visible(i,.91f,1.21f,1.71f))continue;
        bool cold=i>=4 && i<=8;
        fixture(cold?IT_IS_MARKET_GLASS:IT_IS_MARKET_STOCK,i,.88f,.992f,.805f,
                cold?2.246f:2.05f,0x4f6393);
    }
    // A lit rail over the coolers and inset trays keep the stock visible
    // from the south aisle even in a wide shot.
    cuboid(6,.936f,2.327f,5.136f,.969f,.221f,0x2b4985);
    cuboid(6,1.416f,2.369f,4.902f,.101f,.098f,0xc2fff1);
    cuboid(2,.538f,1.522f,1.17f,.18f,1.44f,0x24487a);
    panel_face(IT_IS_BASKET,2,.651f,1.595f,.982f,1.27f);
    island_counter(2,2.5f,.931f,3.94f,0x47699e);
    island_counter(.5f,4,1.93f,.938f,0x47699e);
    cuboid(2,2.07f,1,.622f,.467f,.34f,0x566687);
    panel_face(IT_IS_TILL,2,2.325f,1.013f,.538f,.316f);
    top_tile(IT_IS_TILL,2,2.07f,1.364f,.561f,.391f,0xffffff);
    for(int i=0;i<2;i++) {
        float x=4.5f+3*i;
        if(!room_visible(x,4.5f,.64f,2.3f))continue;
        island_counter(x,4.5f,1.9f,1.91f,0x263b65);
        panel_face(IT_IS_MARKET_STOCK,x,5.44f,.053f,1.759f,.746f);
        cuboid(x,4.24f,1,1.82f,.759f,.505f,0x677fbb);
        panel_face(IT_IS_MARKET_STOCK,x,4.644f,1,1.75f,.472f);
        cuboid(x,4.24f,1.462f,1.87f,.789f,.066f,0xaec4f4);
        top_tile(IT_IS_SKY_RUG,x,4.255f,1.554f,1.738f,.682f,0x939af2);
        cuboid(x,5.32f,1,1.769f,.116f,.111f,0x3e5783);
        for(int k=0;k<3;k++)
            wall(room_x(x-.733f+k*.566f),.79f,room_z(5.481f),.298f,.121f,0xffe6ad);
        if(i==(r==ROOM_MIKAN_MART))island_berries(x,5.024f,.997f);
        else for(int k=-1;k<=1;k++) {
            float u=x+.472f*k;
            Color label=k<0?0xe84957:k?0x4ba4d5:0xe8b544;
            crock(u,5.016f,1.011f,.215f,.347f,.891f,.672f,label,0xfcedbe);
            cuboid(u,5.016f,1.365f,.187f,.182f,.073f,0xfff6d8);
        }
    }
    for(int x=0;x<10;x+=9)houseplant(x,7);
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
    // The two positions beside the console are walkable. Inset arrows
    // lead into the Colosseum, opposite directions mark a trade.
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*2.094f,v=room_z(4);
        disc(u,.068f,v,.797f,.749f,stripe);
        for(int j=-1;j<=1;j+=2) {
            const float y=.099f;
            if(r==ROOM_TIME_CAPSULE) {
                tri(P(u,y,v),P(u-.34f,y,v+j*.393f),P(u+.34f,y,v+j*.393f),0xffedb7);
            } else {
                int d=battle?-s:s;
                tri(P(u+.39f*d,y,v),P(u-.12f*d,y,v+.39f*j),P(u+.02f*d,y,v),0xfffbca);
                if(j<0)floor_rect(u-.37f,y,v-.088f,.74f,.176f,0xfffbca);
            }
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
static void gate_plaque(int r,bool north) {
    float u=north?3.522f:2.495f;
    if(!room_visible(u,1.71f,1.94f,1.57f))return;
    bool first=r==ROOM_ROUTE_51_GATE || r==ROOM_ROUTE_51_GATE_2F;
    bool last=r==ROOM_ROUTE_53_GATE || r==ROOM_ROUTE_53_GATE_2F;
    Color lacquer=first?0x167866:last?0x994130:0x275981;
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
        unsigned mask=!i?0x4f:last?0x57:0x37;
        for(int j=0;j<7;j++)if(mask&(1u<<j)) {
            const uint8_t *a=lines[j];
            wall(x+a[0]*.128f,1.396f+a[1]*.148f,room_z(1.79f),a[2]*.128f,a[3]*.148f,0xfff7d7);
        }
    }
}
// Both source TV triggers belong to the same tropical news screen.
static void gate_television(float x,float z,float width) {
    cuboid(x,z-.17f,.823f,2.47f*width,.572f,1.865f*width,0x394453);
    cuboid(x,z+.111f,.917f,2.31f*width,.096f,1.641f*width,0x253040);
    panel_face(IT_IS_TV,x,z+.181f,.917f+.136f*width,2.103f*width,1.366f*width);
    cuboid(x+.894f*width,z+.138f,.855f,.211f,.053f,.058f,0xadff94);
    cuboid(x,z+.094f,.721f,2.68f*width,.353f,.126f,0xa56836);
    for(int i=-1;i<=1;i+=2) {
        float u=x+i*.633f*width;
        cuboid(u,z+.084f,.062f,1.249f*width,.318f,.668f,0x643627);
        panel_face(IT_IS_KOA,u,z+.265f,.115f,1.178f*width,.515f);
        wall(room_x(x+i*.22f*width-.052f),.325f,room_z(z+.293f),.133f,.119f,0xffc35e);
    }
}
static void island_gatehouse(int r) {
    bool north=r==ROOM_ROUTE_52_GATE,high=gate_top(r);
    island_shell(r,IT_IS_PARQUET,IT_IS_CABIN,north?2:1,2,north?8:10,north?10:8,0xa66036);
    island_riser(north?2:1,2,!high);
    gate_plaque(r,north);
    if(high) {
        cuboid(9,1.598f,1.374f,2.264f,.132f,1.29f,0x70472d);
        panel_face(IT_IS_NAV_CHART,9,1.691f,1.459f,2.123f,1.113f);
        for(int i=0;i<2;i++) {
            island_telescope(4+3*i,3,0);
            float x=1+9*i;
            // The blue padded benches follow the original blocked strips.
            cuboid(x,5,0,.853f,2.826f,.429f,0x744830);
            cuboid(x+(i?.349f:-.349f),5,.38f,.186f,2.839f,.588f,0x334e88);
            for(int j=-1;j<=1;j++)
                cuboid(x,5+.927f*j,.424f,.804f,.874f,.102f,0x6eabd7);
        }
        island_bench(5.5f,8.49f,3.839f,1.83f);
        for(int i=0;i<4;i++)island_seat(4+i,7,0xd99844);
        island_stool(3,8,1,0xd99844);island_stool(8,8,-1,0xd99844);
        island_berries(5.58f,8.55f,.938f);
        return;
    }
    if(north) {
        island_exit(5.5f,1.51f,2);
        runner(5.5f,6.5f,5,false,0xff866c);
        island_arrow(5.5f,11,0);
        island_counter(8.471f,4,1.88f,.927f,0xd39353);
        island_counter(8,3,.91f,1.04f,0xd39353);
        // A full-height partition here hides both squares at the desk.
        // Keep the TV at its two interaction tiles and the planting bed
        // behind it low enough to see the player's feet over it.
        cuboid(8.477f,6.609f,0,1.931f,2.098f,.26f,0x864a35);
        cuboid(8.477f,6.609f,.25f,1.971f,2.13f,.089f,0xe8a051);
        floor_rect(room_x(7.617f),.358f,room_z(5.654f),2.19f,2.421f,0x5b4937);
        for(int i=0;i<3;i++)for(int k=0;k<2;k++)
            flower_stem(8.046f+.841f*k,6.039f+.598f*i,.367f,.357f,(i+k)&1?0xff9475:0xffe97e);
        cuboid(8.477f,7.893f,.014f,1.91f,.537f,2.205f,0x966239);
        top_tile(IT_IS_KOA,8.477f,7.953f,2.252f,1.954f,.716f,0xd5ac92);
        gate_television(8.477f,8.151f,.712f);
        houseplant(2,10);houseplant(9,10);
    } else {
        runner(5.5f,6.5f,6,true,r==ROOM_ROUTE_51_GATE?0xff8066:0xff7075);
        island_counter(9,4,2.82f,.937f,0xd39451);
        island_counter(8,3,.909f,.984f,0xc38649);
        island_counter(10,3,.909f,.984f,0xc38649);
        island_counter(9,2,2.846f,.816f,0xc38649);
        // The TV partition leaves the officer's booth open.
        Color route=r==ROOM_ROUTE_51_GATE?0x277e73:0xb13e37;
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
        panel_face(IT_IS_NAV_CHART,9,1.605f,1.455f,1.904f,1.172f);
        wall(room_x(7.686f),.327f,room_z(4.459f),3.36f,.326f,route);
        gate_television(5.5f,4.468f,1);
        houseplant(1,9);houseplant(10,9);
        for(int x=4;x<=7;x++)island_seat(x,9,0xce8c3e);
    }
    island_ledger(8.577f,4,.998f);
    indoor_flowers(north?9.209f:10,north?4:3.441f,.999f,north?0xff8c85:0xffdc64);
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

static void island_beach_house(int r) {
    bool trad=r>=ROOM_JUNGLE_HOUSE,aria=r==ROOM_ARIAS_HOUSE;
    int floor=aria?IT_IS_TATAMI_SMALL:trad?IT_IS_TATAMI:IT_IS_PINK_WEAVE;
    island_shell(r,floor,IT_IS_TIMBER,0,0,8,8,0x9c6039);
    if(trad) {
        for(int i=0;i<4;i++)top_tile(IT_IS_DECK,.5f+2*i,6.5f,.012f,2,2,0xe9ccbc);
        cuboid(3.5f,5.496f,.012f,8,.073f,.052f,0xa4572a);
        for(int i=0;i<2;i++)
            cuboid((aria?6:4)+.235f*(2*i-1),6.235f,.018f,.254f,.353f,.113f,0x985636);
    }
    island_carpet(2.5f,7,trad && !aria);
    houseplant(0,6.61f);houseplant(7,6.61f);
    if(trad) {
        mikan_wall(r);
        int side=aria?1:0;
        fixture(IT_IS_DRESSER,side?1:7,1,.943f,.772f,1.848f,0xca8a4d);
        island_bench(side?4.5f:.5f,1,1.93f,.867f);
        island_ledger(side?4.57f:.62f,.95f,.936f);
        if(aria)fixture(IT_IS_DRESSER,2,1,.959f,.776f,1.056f,0xcb8645);
    } else if(r==ROOM_TANGELO_EAST_HOUSE) {
        fixture(IT_IS_DRESSER,2,1,.969f,.798f,.942f,0xc58547);
        for(int x=4;x<=5;x++)fixture(IT_IS_BOOKS,x,1,.979f,.797f,2.083f,0xb67743);
    } else {
        fixture(IT_IS_DRESSER,2,1,.969f,.795f,1.79f,0xc38748);
        fixture(IT_IS_DRESSER,4,1,.969f,.795f,1.79f,0xc38748);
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
        island_bench(2.5f,3,1.925f,.959f);
        island_seat(2,2,0x61bd94);
        return;
    }
    // Tea mat and the four sitting places remain passable source tiles.
    if(trad) {
        Color dye=aria?0xffa1d9:r==ROOM_THICKET_HOUSE?0xb7ffa4:0xf2f9ff;
        top_tile(aria?IT_IS_ROSE_RUG:IT_IS_SKY_RUG,3.5f,3.5f,.019f,
                 aria?4.16f:2.122f,2.294f,dye);
    }
    island_bench(3.5f,3.5f,trad && !aria?1.21f:1.885f,1.793f);
    for(int x=2;x<=5;x+=3)for(int z=3;z<=4;z++)
        island_stool(x,z,x==2?1:-1,aria?0xf7b8c1:trad?0xffdfac:r==ROOM_TANGELO_NORTH_HOUSE?0x60bfd0:
                        r==ROOM_TANGELO_WEST_HOUSE?0x8bd194:0xdb9c57);
    if(r==ROOM_JUNGLE_HOUSE) {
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

    if(r==ROOM_TANGELO_NORTH_HOUSE || r==ROOM_TANGELO_WEST_HOUSE)
        island_seat(7,1,0x50c59e);
}
static void barn_jug(float x,float z) {
    island_spot(x,z,.515f,.377f,0x7f532c);
    crock(x,z,.026f,.426f,.834f,.926f,.686f,0xbbc4c9,0x909ba6);
    crock(x,z,.856f,.326f,.093f,1,.87f,0xf5e8da,0xfff7e7);
    for(int s=-1;s<=1;s+=2)cuboid(x+.324f*s,z,.391f,.085f,.137f,.257f,0x656573);
}
static void barn_trough(int x,int z) {
    cuboid(x+.5f,z,0,1.979f,.745f,.557f,0x794229);
    cuboid(x+.5f,z,.536f,2,.812f,.094f,0xce8f42);
    top_tile(IT_IS_POOL,x+.5f,z,.651f,1.82f,.66f,0xbdeaff);
    panel_face(IT_IS_DECK,x+.5f,z+.382f,.039f,1.974f,.466f);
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
        top_tile(IT_IS_HAY,i?i==1?4.5f:8.5f:.5f,1.636f,.018f,1.875f,.489f,0xecc275);
    }
    barn_trough(8,3);barn_jug(2,1);barn_jug(2,6);barn_jug(8,4);barn_jug(9,4);
    for(int k=0;k<2;k++) {
        float x=k?7.53f:1.47f;
        top_tile(IT_IS_HAY,x,4.68f,.022f,3.985f,.621f,0xcf9f5a);
        for(int j=-2;j<=2;j++) {
            cuboid(x+.953f*j,5,0,.154f,.193f,.991f,0x9c5727);
            cuboid(x+.953f*j,5,.961f,.176f,.209f,.064f,0xffcc74);
        }
        for(int y=0;y<2;y++) {
            cuboid(x,5.078f,.239f+.426f*y,3.96f,.162f,.172f,0x833d25);
            cuboid(x,5.078f,.396f+.426f*y,3.96f,.167f,.043f,0xf8b260);
        }
    }
    top_tile(IT_IS_SKY_RUG,9,6.5f,.032f,.93f,2,0xfff6df);
    for(int k=0;k<4;k++) {
        float x=k<2?0:1,z=k==0?4:k<3?6:7;
        float h=k==0?.73f:k==1?1.349f:.684f;
        cuboid(x,z,.018f,.981f,.934f,h,0xca8c32);
        panel_face(IT_IS_HAY,x,z+.482f,.023f,.992f,h);
        top_tile(IT_IS_HAY,x,z,h+.038f,.985f,.953f,0xfff7d4);
    }
}

// Stepping stones, plank bridges and the two original warp pads. The
// coloured chevrons point in exactly the permitted jumping direction.
static void gym_stone(int x,int z,int col) {
    float u=room_x(x),v=room_z(z);
    bool hop=col>=IN_HOP_RIGHT && col<=IN_HOP_DOWN;
    bool raft=(x>=9 && x<=10 && z>=6 && z<=9) || (z>=10 && z<=11) ||
              (x==6 && z>=8) || (x>=12 && x<=14 && z==8);
    if(raft) {
        cuboid(x,z,-.307f,.992f,.995f,.281f,0x795031);
        top_tile(IT_IS_DECK,x,z,0,1,1,0xffe7a1);
    } else {
        // Keep the submerged support. One cutout supplies the lit rim
        // and inset face without several concentric fans per jump tile.
        cuboid(x,z,-.362f,.647f,.603f,.38f,0x404e6a);
        top_tile(IT_IS_STONE,x,z,.035f,.987f,.927f,0x98afcd);
    }
    if(!hop)return;
    float a=col==IN_HOP_LEFT?-1:col==IN_HOP_RIGHT?1:0;
    float b=col==IN_HOP_UP?-1:col==IN_HOP_DOWN?1:0;
    for(int k=-1;k<=1;k+=2)
        tri(P(u+.335f*a,.06f,v+.335f*b),
            P(u-.278f*a+.29f*b*k,.06f,v-.278f*b+.29f*a*k),
            P(u-.107f*a,.06f,v-.107f*b),0xffde64);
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
        reef_stack(0,0,u,v,.813f,.653f,.42f+.073f*(j%3),.414f*j,seed(j,99),1);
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
    for(int z=1;z<front;z++)for(int x=0;x<20;x++) {
        bool slate=z<=3 || z==16 || z==17;
        if(!(slate && !(x&1)?room_visible(x+.5f,z,0,1.53f):room_visible(x,z,.24f,1.17f)))continue;
        int col=indoor_collision(room,x,z);
        bool apron=z<=3 || (z>=16 && (z<=17 || (x>=5 && x<=14))) ||
                   (z>=12 && z<=15 && x>=6 && x<=13);
        if(apron) {
            if(slate) {
                if(!(x&1))heated_stone(x,z);
            } else top_tile(z>=18?IT_IS_DECK:IT_IS_BARN_TILE,x,z,0,1,1,z>=18?0xffefbd:0xffedde);
            if(z==3 || z==17 || z==19)panel_face(IT_IS_CLIFF,x,z+.5f,-.42f,1,.42f);
            if(col==IN_WARP_PANEL || (x==12 && z==18)) {
                top_tile(IT_IS_GATEWAY,x,z,.025f,.983f,.982f,0xffffff);
                disc(room_x(x),.043f,room_z(z),.173f+flow,.153f+flow,0xdafff4);
            }
        } else if(col!=IN_WALL)gym_stone(x,z,col);
        else if(x==0 || x==19 || z==13 || z==4 || (x==8 && z>4 && z<13) ||
                (x==11 && z>4 && z<13)) {
            // The pool partitions are obstacles. A bank of stones
            // distinguishes them from the actual walkable plank tiles.
            unsigned h=seed(x,z);
            y_base=-.25f;
            reef_stack(0,0,room_x(x),room_z(z),1,.917f,.686f+.032f*(h&7),
                       (h&31)*.19f,h,1);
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

#include "terminal.inc"
static void island_room(int room,float time,const Adventure *a) {
    if(clinic(room) || room==ROOM_POKECENTER_2F)
        island_clinic(room,time,a->story.clinic_frame,party_count(&a->party));
    else if(island_mart(room))island_market(room);
    else if(island_gate(room))island_gatehouse(room);
    else if(room==ROOM_MIKAN_GYM)island_gym(time);
    else if(room==ROOM_RANCH_BARN)island_barn();
    else if(room==ROOM_HANGAR)hangar_terminal(time);
    else if(room<=ROOM_TIME_CAPSULE)island_link_room(room);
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
} IslandPet;
static const IslandPet indoor_pets[]={
    {ROOM_TANGELO_SOUTH_HOUSE,2,3,0,BD_CYNDAQUIL,32,77,93},
    {ROOM_JUNGLE_HOUSE,7,5,0,BD_TOTODILE,-67,101,2},
    {ROOM_ARIAS_HOUSE,2,3,0,BD_CLEFAIRY,-7,82,45},
    {ROOM_THICKET_HOUSE,5,3,0,BD_CHIKORITA,44,93,45},
    {ROOM_ROUTE_52_CENTER,8,5,0,BD_CATERPIE,-22,62,45},
    {ROOM_RANCH_BARN,3,1,0,BD_MILTANK,13,172,0},
    {ROOM_RANCH_BARN,9,2,1,BD_MILTANK,-56,172,0},
    {ROOM_RANCH_BARN,0,3,2,BD_TAUROS,61,171,0},
    {ROOM_MIKAN_GYM,12,10,0,BD_SLOWPOKE,-73,62,-40},
    {ROOM_MIKAN_GYM,3,5,1,BD_SLOWPOKE,91,62,-40},
    {ROOM_MIKAN_GYM,1,9,2,BD_SLOWPOKE,119,62,-40},
    {ROOM_MIKAN_GYM,18,9,3,BD_SLOWPOKE,-96,62,-40},
};
static unsigned prepare_pets(const Adventure *a) {
    unsigned mask=0;
    int room=a->story.room;
    for(unsigned i=0;i<sizeof(indoor_pets)/sizeof(*indoor_pets);i++) {
        const IslandPet *p=indoor_pets+i;
        if(p->room!=room)continue;
        // Floating Slowpoke are only 0.62 units tall, starting just
        // below the water. Centre the culling sphere on the actual pose.
        if(room==ROOM_MIKAN_GYM) {
            if(!room_visible(p->x,p->z,-.09f,1.24f))continue;
        } else if(!room_visible(p->x,p->z,.76f,1.86f))continue;
        if((room==ROOM_TANGELO_SOUTH_HOUSE || room==ROOM_JUNGLE_HOUSE ||
            room==ROOM_THICKET_HOUSE) && story_indoor_gift(a,room))continue;
        if(!monster_load(p->slot,p->species,false))continue;
        mask|=1u<<i;
        monster_play(p->slot,MONSTER_IDLE,0);
        if(room==ROOM_MIKAN_GYM) {
            for(int j=0;j<2;j++)disc(room_x(p->x),-.306f+j*.021f,room_z(p->z),
                .756f-.155f*j,.493f-.106f*j,j?0x3785ac:0xb1f8ee);
        } else disc(room_x(p->x),p->y*.01f+.032f,room_z(p->z),p->height*.0046f,
                    p->height*.003f,room==ROOM_RANCH_BARN?0x794222:0x8a5637);
    }
    return mask;
}
static void show_pets(unsigned mask,float time) {
    for(unsigned i=0;mask;mask>>=1,i++)if(mask&1) {
        const IslandPet *p=indoor_pets+i;
        float y=p->y*.01f;
        if(p->room==ROOM_MIKAN_GYM)y+=sinf(time*2.147f+i)*.041f;
        monster_draw(p->slot,p->x*CELL,y,p->z*CELL,p->yaw*.017453293f,p->height*.01f,time+i*.43f);
    }
}
#pragma GCC pop_options
