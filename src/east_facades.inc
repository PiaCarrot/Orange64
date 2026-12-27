// IslandWalker eastern exteriors. Geometry is built once on the host, in
// the same local coordinates as island_facades.inc. A single local packet
// serves both cable stations, both short row houses and both full cottages.

static void coast_pane(float x,float y,float w,float h,int pairs,Ink frame,Ink sill) {
    float l=x-.5f*w,r=x+.5f*w;
    paint(l-.09f,r+.09f,y-.12f,y+h+.12f,.043f,frame,mix_rgb(frame,0x243349,121));
    panel(LANTERN,UVS(32,0,pairs==2?32:16,23),l,r,y,y+h,.087f,0xe8ffff,0xffeed0);
    cap(l-.14f,r+.14f,y-.048f,0,.224f,sill,0xfff6dc);
    paint(l-.14f,r+.14f,y-.154f,y-.048f,.224f,sill,frame);
}

static void coast_shell(float e,Ink wall,Ink trim,float radius,bool shop,bool open) {
    float w=site->w,c=site->entry,l=c-radius,r=c+radius;
    for(int j=FRONT;j<=RIGHT;j++) {
        side=j;
        bool front=j==FRONT;
        float span=j>=LEFT?site->d:w;
        int shade=front?0:j==LEFT?40:63;
        Ink hi=mix_rgb(wall,0x503653,53+shade),lo=mix_rgb(wall,0x694d52,shade);
        // The window ledges and header project out into the eave shadow.
        // Break the masonry at the jambs, with a physical door recess.
        float foot=.432f,head=shop?2.634f:2.487f;
        for(int k=0;k<=front;k++) {
            float a=k?r:0,b=front && !k?l:span;
            panel(MASONRY,UVS(0,0,16,32),a,b,foot,e,0,hi,lo);
            paint(a,b,-.241f,foot,0,0x8c7471,0x45475a);
        }
        paint(0,span,e-.31f,e,.082f,trim,mix_rgb(trim,0x341e42,105));
        for(int k=0;k<2;k++) {
            float a=k?span-.19f:0;
            paint(a,a+.19f,.287f,e,.042f,0x583e48,trim);
        }
        if(front) {
            panel(MASONRY,UVS(0,0,16,8),l,r,head,e,0,hi,lo);
            if(shop)storefront_door(l,r,head);
            else if(open)passage(l,r,head,true);
            else {
                returns(l,r,-.14f,head,-.156f,0,0x2e273a,0x956345);
                cap(l,r,head,-.156f,.007f,0x402944,0x633844);
                cap(l,r,.104f,-.156f,.263f,0x653e31,0xffd6a3);
                paint(l,r,-.241f,.104f,.263f,0xa66945,0x543b34);
                panel(CLAPBOARD,UVS(0,0,32,32),l,r,.104f,head,-.156f,0x9e6148,0xffdfac);
                for(int i=-1;i<=1;i+=2)
                    paint(c+.146f*i-.053f,c+.146f*i+.053f,1.087f,1.27f,-.096f,0xffeb86,0xc07430);
            }
            paint(l-.172f,r+.172f,head,head+.125f,.114f,0xffedc6,trim);
        } else {
            int n=(j==BACK && span>=6)?2:1;
            for(int k=0;k<n;k++)
                coast_pane((k+.5f)*span/n,1.16f,span<3?.898f:1.81f,1.18f,
                           span<3?1:2,trim,0xf6d9b9);
        }
    }
    side=FRONT;
}

// A roof built from two independent snow planes over a timber truss.
// The rolled edge breaks up against the blue sky, with icicles only on
// the exposed part of the eave, clear of the moving door and sign.
static void alpine_roof(float e,float peak,Ink trim,bool frosted) {
    side=ALL;
    float w=site->w,l=-.42f,r=w+.42f,mid=site->d*-.5f;
    for(int k=0;k<2;k++) {
        float z=k?-site->d-.46f:.46f,s=k?-1:1;
        Ink light=k?0xc6deef:0xf7ffff,shadow=k?0x869fc9:0xc9eafe;
        color(P(l,peak,mid),P(r,peak,mid),P(r,e+.476f,z-s*.129f),P(l,e+.476f,z-s*.129f),
              light,shadow);
        color(P(l,e+.476f,z-s*.129f),P(r,e+.476f,z-s*.129f),P(r,e+.363f,z),P(l,e+.363f,z),
              0xfaffff,light);
        band(l,e+.173f,r,e+.363f,z,light,0x96bcdc);
        band(l,e-.066f,r,e+.173f,z,trim,mix_rgb(trim,0x38263f,98));
        if(frosted)for(int i=0;i<4;i++) {
            float x=i<2?l+.395f+i*.36f:r-.47f-(i-2)*.25f;
            V p=P(x,e-.066f-(i%3)*.096f,z+s*.032f);
            color(P(x-.066f,e+.223f,p.z),P(x+.076f,e+.223f,p.z),p,p,0xf5ffff,0x8cbddd);
        }
    }
    for(int k=0;k<2;k++) {
        float x=k?r:l,z=-site->d-.46f;
        V top=P(x,peak,mid);
        color(top,top,P(x,e-.066f,.46f),P(x,e-.066f,z),0x483546,trim);
        x+=k?.022f:-.022f;
        for(int j=0;j<2;j++) {
            float b=j?z:.46f;
            color(P(x,peak,mid),P(x,e+.363f,b),P(x,e+.068f,b),P(x,peak-.384f,mid),
                  0xe5f5ff,0x88accf);
        }
    }
    color(P(l,e-.066f,-site->d-.46f),P(r,e-.066f,-site->d-.46f),
          P(r,e-.066f,.46f),P(l,e-.066f,.46f),0x472b32,0x874436);
}

static void coast_shop(float e,float peak,bool center,bool snow) {
    Ink red=0xeb4141,blue=0x228cc8;
    Ink trim=center?0x9e3544:0x1e5784,painted=center?red:blue;
    float door=site->entry,w=site->w;
    coast_shell(e,center?0xffdfde:0xfff8d9,trim,.905f,true,false);
    float badge=snow?5.003f:5.486f;
    notice(badge,1.17f,snow?2.921f:2.417f,1.276f,.19f,SIGNS,UVS(center?0:26,0,26,16),trim);
    if(!snow)coast_pane(.95f,1.201f,1.011f,1.221f,1,trim,0xffedd4);
    float l=door-1.243f,r=door+1.243f;
    color(P(l,2.918f,0),P(r,2.918f,0),P(r,2.684f,.902f),P(l,2.684f,.902f),
          snow?0xd8eeff:painted,snow?0xf5ffff:trim);
    paint(l,r,2.544f,2.684f,.902f,0xffeed5,trim);
    tiled_roof(e,peak,painted,trim,false);
    if(snow) {
        // Leave the glazed red and blue roof slopes readable from town.
        // Snow accumulates on the level ridge and over the sill instead.
        color(P(.698f,peak+.119f,.698f-site->d),P(w-.698f,peak+.119f,.698f-site->d),
              P(w-.698f,peak+.119f,-.698f),P(.698f,peak+.119f,-.698f),0xc5e4fb,0xf9ffff);
        for(int i=0;i<2;i++) {
            float z=i?.698f-site->d:-.698f;
            band(.698f,peak-.134f,w-.698f,peak+.119f,z,0xf4ffff,0x9cc7eb);
            float x=i?w-.698f:.698f;
            color(P(x,peak+.119f,-.698f),P(x,peak+.119f,.698f-site->d),
                  P(x,peak-.134f,.698f-site->d),P(x,peak-.134f,-.698f),0xf4ffff,0x9cc7eb);
            // Pillow of snow spilling over each outer corner of the
            // glazed roof. The sign and a center run of tiles stay clear.
            float edge=i?w+.428f:-.428f,inner=i?w-.026f:.026f;
            float m=i?w-2.567f:2.567f;
            color(P(inner,e+.799f,-.019f),P(m,e+.589f,.169f),
                  P(m,e+.313f,.438f),P(edge,e+.313f,.438f),0xefffff,0xc4e3ff);
            color(P(inner,e+.804f,-.019f),P(inner,e+.814f,-site->d+.019f),
                  P(edge,e+.313f,-site->d-.438f),P(edge,e+.313f,.438f),0xd1e6f8,0xefffff);
            band(fminf(edge,m),e+.104f,fmaxf(edge,m),e+.314f,.438f,0xf3ffff,0x94bbd8);
            color(P(edge,e+.314f,.438f),P(edge,e+.314f,-site->d-.438f),
                  P(edge,e+.104f,-site->d-.438f),P(edge,e+.104f,.438f),0xe2f6ff,0x87b0d0);
            color(P(m,e+.589f,.169f),P(m,e+.313f,.438f),
                  P(m,e+.108f,.438f),P(m,e+.429f,.169f),0xe6f8ff,0x9cc4dd);
            // A second drift breaks the line of the ridge on the façade.
            float a=i?w-1.639f:1.639f;
            color(P(.698f,peak+.119f,-.698f),P(w-.698f,peak+.119f,-.698f),
                  P(a+.651f,peak-.229f,-.437f),P(a-.516f,peak-.318f,-.354f),
                  0xfaffff,0xd4efff);
        }
    }
    float x=w*.5f;
    V a=P(x-.793f,peak+.107f,-.396f),b=P(x+.793f,peak+.107f,-.396f);
    V c=P(x+.793f,e+.264f,.682f),d=P(x-.793f,e+.264f,.682f);
    quad(SIGNS,UVS(center?0:16,16,16,16),a,b,c,d,0xffffff,0xffe9da);
    color(a,d,P(d.x,e+.271f,.321f),a,painted,trim);
    color(b,c,P(c.x,e+.271f,.321f),b,painted,trim);
}

static void alpine_house(float e,float peak,int kind) {
    bool gym=kind==ALPINE_GYM,lift=kind==ALPINE_STATION;
    Ink trim=gym?0x99405a:lift?0x754369:0x326c98;
    coast_shell(e,lift?0xffcc8e:0xe0eeff,trim,gym?1.64f:.898f,gym,true);
    float w=site->w;
    coast_pane(w-1.591f,1.114f,1.877f,1.252f,2,trim,0xe4faff);
    if(gym) {
        coast_pane(1.591f,1.114f,1.877f,1.252f,2,trim,0xe4faff);
        for(int i=0;i<2;i++) {
            float x=i?6.971f:3.029f;
            beam(x-.125f,x+.125f,-.214f,3.693f,0,.276f,0xeef8ff,0xce635d,0x732c41);
            beam(x-.231f,x+.231f,-.22f,.854f,0,.362f,0xe7f5ff,0x8f8799,0x525571);
        }
        beam(2.686f,7.314f,2.664f,.157f,0,.814f,0xf6ffff,0xc8e3ff,0x5a6889);
        beam(3.731f,6.269f,2.825f,1.228f,0,.327f,0xffedd6,0x863550,0x49314a);
        notice(5,2.913f,2.317f,1.053f,.448f,SIGNS,UVS(32,16,20,16),trim);
    } else if(lift) {
        // The station frame repeats the plum roof and glazed bands of
        // the actual gondola. Frost builds up on the shallow canopy.
        coast_pane(1.018f,1.114f,1.015f,1.252f,1,trim,0xe4faff);
        for(int k=0;k<2;k++) {
            float x=k?w-.42f:.42f;
            beam(x-.131f,x+.131f,-.186f,3.346f,0,.294f,0xd4ecff,0xaf7282,0x533951);
        }
        color(P(.057f,3.163f,0),P(w-.057f,3.163f,0),P(w-.057f,2.994f,.85f),P(.057f,2.994f,.85f),
              0xbbd8ef,0xffffff);
        paint(.057f,w-.057f,2.69f,2.994f,.85f,0xd087a1,0x764566);
        // Station lantern on either side of the entrance.
        for(int i=0;i<2;i++) {
            float x=i?4.148f:1.834f;
            notice(x,2.023f,.294f,.376f,.297f,LANTERN,UVS(16,0,16,23),trim);
        }
    }
    alpine_roof(e,peak,trim,gym || lift);
    // Project a separate dormer out of the snow. Its triangular return
    // and pair of ridges also identify the summit from a side camera.
    if(gym || lift) {
        float c=gym?5:4.804f,r=gym?1.734f:1.171f;
        float ridge=e+(gym?1.678f:1.436f);
        V top=P(c,ridge,.631f);
        color(top,top,P(c+r,e+.163f,.631f),P(c-r,e+.163f,.631f),0x472943,trim);
        for(int j=-1;j<=1;j+=2) {
            float x=c+j*r;
            color(P(c,ridge,-2.615f),top,P(x,e+.163f,.631f),P(x,e+.163f,-2.615f),
                  j>0?0xeafeff:0xcbe6ff,j>0?0xb2d3ef:0x8fb4d8);
            color(P(c,ridge,.677f),P(x,e+.163f,.677f),P(x,e-.031f,.677f),P(c,ridge-.194f,.677f),
                  0xffffff,0xbad9f1);
        }
        // The same pair of peaks appears on the moving cable car.
        color(P(c-.093f,e+.953f,.685f),P(c-.093f,e+.953f,.685f),
              P(c+.266f,e+.449f,.685f),P(c-.502f,e+.449f,.685f),0xffffff,0xcdebff);
        color(P(c+.259f,e+.757f,.696f),P(c+.259f,e+.757f,.696f),
              P(c+.572f,e+.449f,.696f),P(c-.037f,e+.449f,.696f),0xfff9e7,0xf7ab63);
    }
}

static void harbor_home(float e,float peak,bool low) {
    Ink trim=0x276998;
    coast_shell(e,0xfff5d7,trim,.809f,false,false);
    coast_pane(site->w-1.72f,1.161f,1.782f,1.212f,2,0x31618a,0xffcb9a);
    coast_pane(1.047f,1.161f,.928f,1.212f,1,0x31618a,0xffcb9a);
    // The sea-facing shutters rest beyond a terracotta flower box.
    float l=site->w-2.867f,r=site->w-.581f;
    beam(l,r,.727f,.243f,0,.372f,0xffd18a,0xc16038,0x86394c);
    panel(CLAPBOARD,UVS(32,16,32,16),l,r,.942f,1.263f,.298f,0xc8ed85,0xffd7bc);
    if(low)tiled_roof(e,peak,0x4daae8,trim,true);
    else seam_roof(e,peak,0x519ee2,trim);
}

static void fruit_store(float e,float peak) {
    coast_shell(e,0xffdd92,0x7a4936,1.058f,false,true);
    for(int i=0;i<2;i++) {
        float x=i?5.98f:.972f;
        coast_pane(x,1.131f,i?2.483f:1.037f,1.281f,i?2:1,0x7a4936,0xffe482);
    }
    workshop_canopy(e,false);
    notice(5.972f,1.365f,1.02f,1.02f,.177f,DISTRICT_SIGNS,UVS(48,0,16,16),0x6b4539);
    seam_roof(e,peak,0xdf9447,0x884611);
}

static void museum_slab(float a,float b,float back,float front,float y,float h,Ink cap_tone,Ink base) {
    V l=P(a,y+h,back),r=P(b,y+h,back),u=P(b,y+h,front),v=P(a,y+h,front);
    color(l,r,u,v,cap_tone,mix_rgb(cap_tone,0xf6cc9c,70));
    band(a,y,b,y+h,front,cap_tone,base);
    band(a,y,b,y+h,back,base,mix_rgb(base,0x402845,106));
    color(l,v,P(a,y,front),P(a,y,back),base,mix_rgb(base,0x543547,104));
    color(r,u,P(b,y,front),P(b,y,back),cap_tone,base);
}

static void museum_column(float x,float z,float base,float top) {
    museum_slab(x-.43f,x+.43f,z-.423f,z+.423f,base,.285f,0xffebcb,0xb48a72);
    museum_slab(x-.413f,x+.413f,z-.405f,z+.405f,top-.293f,.293f,0xffebce,0xb18164);
    float y=base+.285f,u=top-.293f;
    const float a[8]={.414f,1,1,.414f,-.414f,-1,-1,-.414f};
    const Ink tones[8]={0xcaa784,0xe3bd8d,0xffe2b5,0xfff1cc,0xe2be9c,0xbd977d,0xab816b,0xb78c71};
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        float b=a[(i+6)&7],c=a[(j+6)&7];
        color(P(x+a[i]*.286f,u,z+b*.286f),P(x+a[j]*.286f,u,z+c*.286f),
              P(x+a[j]*.342f,y,z+c*.342f),P(x+a[i]*.342f,y,z+b*.342f),
              mix_rgb(tones[i],0x905648,94),tones[i]);
    }
}

static void nautical_museum(float e,float peak) {
    // The source has two pairs of lamps under the side cornices, three
    // above the entrance and a staircase that continues down to the sea.
    // The public steps in the terrain end just south of this bottom tread.
    const float wall=-2.44f,w=18;
    const Ink ivory=0xffeeda,stone=0xb78f77;
    side=ALL;
    museum_slab(0,w,-11,wall,-.25f,1.016f,0xe5be94,0x876253);
    // The rear of the hall stands on the sea wall. Extend that foundation
    // below the public floor where the shoreline turns at the north edge.
    face(MASONRY,UVS(0,0,16,32),0,-3.766f,9,-.25f,-11,0xa98572,0x534752);
    face(MASONRY,UVS(0,0,16,32),9,-3.766f,18,-.25f,-11,0xa98572,0x534752);
    for(int j=0;j<2;j++) {
        float x=j?18:0;
        quad(MASONRY,UVS(0,0,16,32),P(x,-.25f,-11),P(x,-.25f,wall),
             P(x,-3.766f,wall),P(x,-3.766f,-11),0xa98572,0x534752);
    }
    for(int i=0;i<4;i++) {
        float a=i*4.5f;
        face(MASONRY,UVS(0,0,16,32),a,.766f,a+4.5f,e,wall,0xa74636,0xe6895b);
        face(MASONRY,UVS(0,0,16,32),a,.766f,a+4.5f,e,-11,0x8c4541,0xc66a46);
    }
    for(int i=0;i<2;i++) {
        float x=i?w:0;
        for(int k=0;k<2;k++) {
            float z=-11+4.28f*k;
            quad(MASONRY,UVS(0,0,16,32),P(x,e,z),P(x,e,z+4.28f),P(x,.766f,z+4.28f),P(x,.766f,z),
                 i?0x9b4842:0x874241,i?0xdf8359:0xd47c5b);
        }
        float a=i?13.67f:.21f;
        museum_slab(a,a+4.12f,-2.59f,-2.228f,.556f,.263f,ivory,stone);
        for(int j=0;j<2;j++) {
            float x=a+.425f+1.965f*j,r=x+1.313f;
            band(x-.12f,1.146f,r+.12f,3.689f,-2.379f,0x713b32,0x98452e);
            face(LANTERN,UVS(32,0,32,24),x,1.347f,r,3.322f,-2.294f,0xfffeeb,0xf3dfaf);
            band(x-.146f,1.139f,r+.146f,1.371f,-2.227f,ivory,stone);
            band(x-.145f,3.324f,r+.145f,3.55f,-2.229f,ivory,stone);
            color(P((x+r)*.5f,3.881f,-2.229f),P((x+r)*.5f,3.881f,-2.229f),
                  P(r+.185f,3.545f,-2.229f),P(x-.185f,3.545f,-2.229f),0xffebc3,0xd39d7b);
        }
    }
    side=BACK;
    for(int i=0;i<5;i++)coast_pane(2+i*3.5f,1.689f,1.927f,1.546f,2,0x74413f,ivory);
    for(int j=LEFT;j<=RIGHT;j++) {
        side=j;
        for(int i=0;i<2;i++)coast_pane((j==LEFT?2.2f:4.64f)+i*4,1.69f,1.91f,1.546f,2,0x74413f,ivory);
    }
    side=ALL;
    museum_slab(-.227f,18.227f,-11.229f,-2.107f,e-.29f,.462f,ivory,stone);
    // Copper-coloured hipped roof around a raised, glazed lantern.
    V base[4]={P(-.31f,e+.172f,-2.016f),P(18.31f,e+.172f,-2.016f),
               P(18.31f,e+.172f,-11.31f),P(-.31f,e+.172f,-11.31f)};
    V top[4]={P(4.711f,e+1.272f,-3.023f),P(13.289f,e+1.272f,-3.023f),
              P(13.289f,e+1.272f,-9.881f),P(4.711f,e+1.272f,-9.881f)};
    for(int i=0;i<4;i++) {
        int j=(i+1)&3;
        quad(CERAMIC,WHOLE,top[i],top[j],base[j],base[i],i?0xca5b3a:0xe2764f,0x9d4336);
    }
    museum_slab(4.711f,13.289f,-9.881f,-3.023f,e+1.256f,1.339f,0xb06350,0x663c45);
    for(int k=0;k<3;k++) {
        float x=6.467f+k*2.533f;
        face(LANTERN,UVS(32,0,32,23),x-.813f,e+1.363f,x+.813f,e+2.415f,-2.924f,0xfffdea,0xf9eee3);
    }
    museum_slab(4.433f,13.567f,-10.094f,-2.763f,e+2.511f,.355f,0xffedcc,0xbc8d74);
    museum_slab(4.826f,13.174f,-9.726f,-3.121f,e+2.866f,peak-e-2.866f,0xe9a275,0xaa533a);
    // Four stone columns support the pediment. Include the caps and
    // shafts from either side so the colonnade survives a wide orbit.
    museum_slab(4.57f,13.43f,-2.508f,-.611f,-.244f,1.071f,ivory,stone);
    for(int i=0;i<5;i++) {
        float y=i*.167f,z=.763f-i*.284f;
        band(5.731f,i?y:-.245f,12.269f,y+.167f,z,0xe4bf99,0xae856f);
        color(P(5.731f,y+.167f,z-.293f),P(12.269f,y+.167f,z-.293f),
              P(12.269f,y+.167f,z),P(5.731f,y+.167f,z),0xffefd3,ivory);
    }
    for(int k=0;k<2;k++) {
        float x=k?12.259f:4.751f;
        museum_slab(x,x+.99f,-.664f,.797f,-.22f,1.169f,0xf2c793,stone);
        museum_slab(x-.033f,x+1.023f,-.691f,.844f,.949f,.212f,ivory,stone);
        museum_column(k?12.537f:5.463f,-1.19f,.827f,e-.322f);
        museum_column(k?10.912f:7.088f,-1.19f,.827f,e-.322f);
    }
    band(7.569f,.818f,10.431f,3.984f,-2.395f,0x44243c,0x623743);
    face(CLAPBOARD,UVS(0,0,32,32),7.823f,.824f,10.177f,3.484f,-2.346f,0x864e45,0xe9965b);
    face(LANTERN,UVS(16,0,16,8),7.823f,3.484f,10.177f,3.888f,-2.344f,0xfdb870,0xfff3ac);
    for(int i=0;i<2;i++) {
        float x=i?9.132f:8.781f;
        band(x,1.862f,x+.087f,2.273f,-2.259f,0xffffa1,0xe4a43c);
    }
    museum_slab(4.423f,13.577f,-2.707f,-.12f,e-.322f,.545f,ivory,stone);
    V apex=P(9,e+1.743f,-.094f);
    color(apex,apex,P(13.65f,e+.218f,-.094f),P(4.35f,e+.218f,-.094f),0xfff0cf,0xe2b891);
    for(int i=0;i<2;i++) {
        float x=i?13.65f:4.35f;
        quad(CERAMIC,WHOLE,P(9,e+1.743f,-3.066f),apex,P(x,e+.218f,-.094f),
             P(x,e+.218f,-3.066f),0xe0794f,0xb34835);
        color(P(9,e+1.819f,-.057f),P(x,e+.294f,-.057f),
              P(x,e+.084f,-.057f),P(9,e+1.609f,-.057f),0xfff7e0,0xbd8a66);
    }
    // A small sloop in relief marks the Nautical Museum from the square.
    color(P(8.166f,e+.669f,0),P(9.834f,e+.669f,0),P(9.51f,e+.419f,0),P(8.49f,e+.419f,0),
          0x386580,0x263851);
    band(8.964f,e+.637f,9.033f,e+1.423f,.026f,0x5f514c,0x553832);
    color(P(8.91f,e+1.367f,0),P(8.91f,e+1.367f,0),P(8.91f,e+.753f,0),P(8.258f,e+.753f,0),
          0x5da1ba,0x285573);
    color(P(9.084f,e+1.263f,0),P(9.084f,e+1.263f,0),P(9.564f,e+.753f,0),P(9.084f,e+.753f,0),
          0xd85745,0x903846);
}

static void east_facade(const Building *s,float *eave,float *peak) {
    site=s;
    switch(s->style) {
        case GROVE_STORE:
            *eave=3.614f;*peak=5.234f;fruit_store(*eave,*peak);break;
        case ALPINE_HOME:case ALPINE_STATION:case ALPINE_GYM:
            *eave=s->style==ALPINE_GYM?4.399f:s->style==ALPINE_STATION?3.571f:3.294f;
            *peak=*eave+(s->style==ALPINE_HOME?1.851f:2.161f);
            alpine_house(*eave,*peak,s->style);break;
        case ALPINE_CENTER:case ALPINE_MART:case MORO_CENTER:case MORO_MART:
            *eave=3.472f;*peak=4.982f;
            coast_shop(*eave,*peak,s->style==ALPINE_CENTER || s->style==MORO_CENTER,
                       s->style==ALPINE_CENTER || s->style==ALPINE_MART);break;
        case MORO_FLAT:case MORO_HOME:
            *eave=s->style==MORO_FLAT?3.052f:3.381f;
            *peak=*eave+(s->style==MORO_FLAT?.724f:1.516f);
            harbor_home(*eave,*peak,s->style==MORO_FLAT);break;
        case MORO_MUSEUM:
            *eave=4.553f;*peak=7.645f;nautical_museum(*eave,*peak);break;
        default:assert(0);
    }
}
