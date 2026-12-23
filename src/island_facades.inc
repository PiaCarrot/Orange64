// Valencia, Tangelo, Route 51/52, Mikan, Ranch and Thicket use two
// closely related outdoor tilesets. The dimensions are field units.
// All coordinates here are baked on the host by tools/house_bank.c.
static const Building *site;

// Local horizontal coordinate goes to the right as seen from outside
// that face. Positive depth is outward. This keeps the two road gates
// aligned to their actual pairs of warps on the *sides* of the hall.
static V port(float u,float y,float depth) {
    switch(side) {
        case BACK:return P(site->w-u,y,-site->d-depth);
        case LEFT:return P(-depth,y,u-site->d);
        case RIGHT:return P(site->w+depth,y,-u);
        default:return P(u,y,depth);
    }
}
static void panel(int mat,UV uv,float l,float r,float bottom,float top,float depth,Ink hi,Ink lo) {
    if(r<=l || top<=bottom)return;
    quad(mat,uv,port(l,top,depth),port(r,top,depth),port(r,bottom,depth),port(l,bottom,depth),hi,lo);
}
static void paint(float l,float r,float bottom,float top,float depth,Ink hi,Ink lo) {
    panel(SOLID,WHOLE,l,r,bottom,top,depth,hi,lo);
}
static void cap(float l,float r,float h,float a,float b,Ink high,Ink low) {
    color(port(l,h,a),port(r,h,a),port(r,h,b),port(l,h,b),high,low);
}
static void returns(float l,float r,float bottom,float top,float a,float b,Ink hi,Ink lo) {
    for(int i=0;i<2;i++) {
        float u=i?r:l;
        color(port(u,top,a),port(u,top,b),port(u,bottom,b),port(u,bottom,a),hi,lo);
    }
}
static void notice(float x,float y,float w,float h,float depth,int mat,UV uv,Ink frame) {
    float l=x-w*.5f,r=x+w*.5f;
    returns(l,r,y,y+h,-.014f,depth,frame,mix_rgb(frame,0x241c25,132));
    cap(l,r,y+h,-.014f,depth,0xffecbf,frame);
    panel(mat,uv,l,r,y,y+h,depth,0xffffff,0xf9eedf);
}
static void storefront_door(float l,float r,float top) {
    returns(l,r,.144f,top,-.25f,0,0x3f4e67,0xa3bec8);
    cap(l,r,.144f,-.25f,.302f,0x7d909b,0xf9eac4);
    paint(l,r,-.2f,.144f,.302f,0xb48865,0x765341);
    returns(l,r,-.2f,.144f,0,.302f,0x9d7455,0x6b4a37);
    panel(LANTERN,UVS(32,0,32,32),l,r,.145f,top,-.25f,0xcfe3ec,0xffffff);
    cap(l,r,top,-.25f,.02f,0x515e80,0x8b9a9e);
}
static void passage(float l,float r,float h,bool timbered) {
    float depth=timbered?-.425f:-.64f;
    returns(l,r,.083f,h,depth,0,0x603933,0xb18654);
    cap(l,r,h,depth,0,0x392c31,0x5f3931);
    paint(l,r,.08f,h,depth,0x0e1625,0x342537);
    float w=(r-l)*.165f;
    for(int i=0;i<2;i++) {
        float x=i?r-w:l;
        panel(CLAPBOARD,UVS(16*i,0,16,32),x,x+w,.083f,h,-.093f,0xae7e54,0xf9ddac);
    }
    cap(l,r,.081f,depth,.239f,0x453330,0xeac186);
    paint(l,r,-.2f,.078f,.239f,0xd69657,0x623d31);
    returns(l,r,-.2f,.078f,0,.239f,0x9e704e,0x4d312e);
}

// Neutral bricks, reed boards or lime plaster wrap all sides right up
// to the recessed doors. The blue fenestration is cut into the masonry.
static void walls(int mat,int orientation,float height,float center,float half,
                  float head,Ink wall_tone,int door,int panes) {
    side=orientation;
    float w=side==LEFT || side==RIGHT?site->d:site->w;
    Ink dark=side==FRONT?0x60323e:side==LEFT?0x503344:0x432f3b;
    Ink hi=mix_rgb(wall_tone,dark,side==FRONT?83:118);
    Ink lo=mix_rgb(wall_tone,dark,side==FRONT?8:51);
    UV area=mat==MASONRY?UVS(0,0,16,32):mat==STUCCO?UVS(0,0,52,32):WHOLE;
    float lower=panes?height-.887f:height;
    float l=half>0?center-half:w-.128f,r=half>0?center+half:w-.128f;
    assert(l>=.128f && r<=w-.128f && head<=lower);
    if(half>0) {
        if(door==1)storefront_door(l,r,head);
        else if(door==3)doorway(l,r,false);
        else passage(l,r,head,door==2);
        panel(mat,area,l,r,head,lower,0,hi,lo);
    }
    for(int i=0;i<2;i++) {
        float a=i?r:.128f,b=i?w-.128f:l;
        if(b<=a)continue;
        panel(mat,area,a,b,.301f,lower,0,hi,lo);
        paint(a,b,-.214f,.301f,0,0xa87b53,0x50334a);
    }
    if(panes) {
        float step=(w-.256f)/panes;
        for(int i=0;i<panes;i++) {
            float a=.128f+step*i;
            panel(LANTERN,UVS(32,0,32,24),a,a+step,lower,height,0,0xa2b4c8,0xfff9d1);
        }
        paint(.128f,w-.128f,lower-.083f,lower+.021f,.036f,0x95644e,0x664533);
    }
    if(!panes && side!=FRONT && half==0) {
        // Set the shutters into a shadowed frame. A low cill catches
        // the late sunlight, leaving two pockets of warm light at dusk.
        int count=side==BACK && w>=6?2:1;
        for(int i=0;i<count;i++) {
            float x=w*(count==1?.5f:i?.745f:.255f),y=height*.4f;
            paint(x-.847f,x+.847f,y-.08f,y+.99f,.053f,0x673519,0xa3622a);
            panel(GLASS,UVS(16,0,16,12),x-.751f,x+.751f,y,y+.886f,.116f,0xdebd94,0xfff1d7);
            cap(x-.898f,x+.898f,y-.048f,0,.218f,0xb66429,0xffd582);
        }
        if(count==2)paint(w*.5f-.092f,w*.5f+.092f,.208f,height,.04f,0x5b3c38,0xbd7d43);
    }
    paint(0,.128f,-.214f,height,0,0x5b3c38,0xc58a4a);
    paint(w-.128f,w,-.214f,height,0,0x5b3c38,0xc58a4a);
}

static void tiled_roof(float e,float peak,Ink top,Ink rim,bool striped) {
    side=ALL;
    float w=site->w,d=site->d;
    const float extent[3]={-.338f,-.394f,.758f};
    const float rise[3]={0,.284f,peak-e};
    V q[3][4];
    for(int j=0;j<3;j++) {
        float u=extent[j],y=e+rise[j];
        q[j][0]=P(u,y,-u);q[j][1]=P(w-u,y,-u);
        q[j][2]=P(w-u,y,u-d);q[j][3]=P(u,y,u-d);
    }
    int mat=striped?CLAPBOARD:CERAMIC;
    UV swatch=striped?UVS(32,0,32,16):WHOLE;
    for(int j=0;j<4;j++) {
        int k=(j+1)&3;
        Ink shade=mix_rgb(top,0x2e1e42,j==0?6:j==2?61:43);
        quad(mat,swatch,q[2][j],q[2][k],q[1][k],q[1][j],shade,mix_rgb(shade,0x432536,61));
        color(q[1][j],q[1][k],q[0][k],q[0][j],rim,mix_rgb(rim,0x5a3341,109));
    }
    quad(mat,swatch,q[2][3],q[2][2],q[2][1],q[2][0],top,top);
    color(q[0][3],q[0][2],q[0][1],q[0][0],0x735249,0x704037);
}

// The signboard remains at eye level, as on blocks c4/83 and c5/7f.
// A separate enamel roof badge identifies the shop from the high lens.
static void service_building(float e,float peak,bool center) {
    Ink wall_tone=center?0xffcdcc:0xfff8d5;
    Ink top=center?0xff5b45:0x49badd,rim=center?0xffddc8:0xceeeed;
    Ink trim=center?0xe53741:0x1468b4;
    for(int s=FRONT;s<=RIGHT;s++) {
        bool main=s==FRONT;
        walls(MASONRY,s,e,site->entry,main?1.042f:0,2.654f,wall_tone,1,main?3:2);
    }
    side=FRONT;
    notice(4.994f,1.137f,2.946f,1.46f,.178f,SIGNS,UVS(center?0:26,0,26,16),trim);
    color(P(.637f,2.896f,0),P(3.363f,2.896f,0),P(3.363f,2.682f,.882f),
          P(.637f,2.682f,.882f),top,trim);
    paint(.637f,3.363f,2.567f,2.682f,.882f,rim,trim);
    for(int i=0;i<2;i++) {
        float x=.823f+i*2.354f;
        paint(x-.102f,x+.102f,-.151f,2.791f,.127f,rim,trim);
        returns(x-.102f,x+.102f,-.151f,2.791f,0,.129f,rim,trim);
    }
    tiled_roof(e,peak,top,rim,false);
    side=ALL;
    // The plaque rests on a sloped plinth, just proud of the tile plane.
    float x=3.503f;
    V a=P(x-.906f,peak+.145f,-.404f),b=P(x+.906f,peak+.145f,-.404f);
    V c=P(x+.906f,e+.254f,.713f),d=P(x-.906f,e+.254f,.713f);
    quad(SIGNS,UVS(center?0:16,16,16,16),a,b,c,d,0xffffff,0xffeadd);
    V l=P(x-.906f,e+.262f,.325f),r=P(x+.906f,e+.262f,.325f);
    color(a,d,l,a,rim,trim);color(b,c,r,b,rim,trim);
    color(d,c,r,l,rim,trim);
}

static void civic_gate(float e,float peak,bool east) {
    for(int s=FRONT;s<=RIGHT;s++) {
        bool entry=(s==LEFT || s==RIGHT)==east;
        float center=s==RIGHT?site->d-site->entry:site->entry;
        walls(MASONRY,s,e,center,entry?1.457f:0,2.739f,0xffedb0,0,2);
        if(entry) {
            float l=center-1.628f,r=center+1.628f;
            paint(l,r,2.763f,3.041f,.18f,0x9b5a30,0x552a36);
            cap(l,r,3.041f,0,.18f,0xf8cb67,0xb27732);
            for(int k=0;k<2;k++) {
                float x=k?r-.178f:l;
                paint(x,x+.172f,.01f,2.763f,.113f,0x955c31,0xdc942d);
            }
        }
    }
    tiled_roof(e,peak,0xf7c45b,0xffeaa9,false);
    side=ALL;
    float w=site->w,d=site->d;
    for(int i=0;i<2;i++) {
        float x=i?w-.86f:.86f;
        color(P(x,peak+.057f,-.79f),P(x+.11f,peak+.057f,-.79f),
              P(x+.11f,peak+.057f,.79f-d),P(x,peak+.057f,.79f-d),0xffdb8a,0xffedb6);
    }
}

static void orchard(float e,float peak) {
    for(int s=FRONT;s<=RIGHT;s++)
        walls(STUCCO,s,e,site->entry,s==FRONT?.833f:0,2.497f,0xffedbc,2,0);
    side=FRONT;
    notice(4.516f,1.215f,1.801f,1.176f,.143f,LANTERN,UVS(32,0,32,23),0xffce8b);
    for(int i=0;i<2;i++) {
        float x=.133f+i*3.83f,w=i?1.77f:.882f;
        panel(CLAPBOARD,UVS(32,16,32,16),x,x+w,.38f,.901f,.211f,0xfff8c7,0xbce48e);
        cap(x,x+w,.379f,.07f,.261f,0xf6a048,0xbd5a38);
    }
    tiled_roof(e,peak,0xfffeee,0xffddcf,true);
    side=ALL;
    // A low trellis tied into the roof at the top of the pink stripes.
    // The original Berry House has vines along its entire ridge.
    for(int j=0;j<3;j++) {
        float a=.514f+j*1.657f,b=a+1.657f;
        float y=peak+(j==1?.205f:.142f);
        quad(CLAPBOARD,UVS(32,16,32,16),P(a,y,-.643f),P(b,y,-.643f),
             P(b,peak-.46f,-.226f),P(a,peak-.46f,-.226f),0xffffdc,0xcdee93);
        quad(HEDGE,UVS(0,0,46,31),P(a,peak-.015f,-1.073f),P(b,peak-.015f,-1.073f),
             P(b,y,-.643f),P(a,y,-.643f),0x7fb735,0xc1df64);
    }
}

// The gym spans the paired doors at the end of the spring bridge. Bake
// the roof, paper screens and curtain into one model so that it costs no
// additional texture pages and uses the same fade as the other houses.
static void bathhouse(float e,float peak) {
    Ink red=0xc64729,cedar=0x783535;
    for(int s=FRONT;s<=RIGHT;s++) {
        side=s;
        float w=s==LEFT || s==RIGHT?6:10;
        int panels=w>6?3:2;
        paint(0,w,-.25f,.61f,0,0x986144,0x463741);
        paint(0,w,.61f,e,0,0x592931,0xad5634);
        for(int i=0;i<panels;i++) {
            if(s==FRONT && i==1)continue;
            float l=.187f+i*w/panels,r=-.187f+(i+1)*w/panels;
            panel(LANTERN,UVS(16,0,16,32),l,r,.725f,3.375f,.073f,
                  s==FRONT?0xffbf6e:0xe59c55,s==FRONT?0xfff3bb:0xffdb8e);
        }
        paint(0,w,3.435f,e,.053f,0xcd8e67,0xffedbb);
        paint(0,w,.546f,.766f,.104f,0xf89544,0x6d2923);
        cap(0,w,.766f,.013f,.172f,0x8b3530,0xffaf5e);
    }
    side=FRONT;
    // Split indigo noren. The white spring emblem is visible from the
    // far bank and the flanking panels carry Cissy's water seal.
    paint(3.34f,6.66f,-.188f,3.476f,.123f,0x16182a,0x492a30);
    panel(LANTERN,UVS(16,9,16,23),3.546f,6.454f,.113f,2.173f,.152f,0xcf824e,0xffc877);
    cap(3.085f,6.915f,.122f,.073f,.746f,0x844331,0xeeb775);
    paint(3.085f,6.915f,-.235f,.122f,.746f,0xac582f,0x5b2e25);
    for(int i=-1;i<=1;i++) {
        float x=5+1.041f*i;
        panel(SIGNS,UVS(52,i?0:16,12,16),x-.493f,x+.493f,i?1.913f:1.837f,3.38f,.444f,
              i?0x93b8da:0xfff9dd,0xffffff);
    }
    for(int k=-1;k<=1;k+=2) {
        float x=5+1.745f*k;
        beam(x-.163f,x+.163f,-.166f,3.945f,.026f,.583f,0xffcd79,red,cedar);
        paint(x-.169f,x+.169f,.087f,.609f,.624f,0x574144,0x282737);
        paint(x-.173f,x+.173f,.598f,.679f,.633f,0xffda79,0xcd772b);
        // A warm paper lantern hangs under each side of the entry gable.
        x+=k*.495f;
        paint(x-.045f,x+.045f,2.923f,3.808f,.607f,0x2d1b2a,0x703337);
        for(int i=-1;i<=1;i++) {
            float a=x+.115f*(2*i-1),b=a+.23f;
            float u=i==1?.869f:.65f,v=i==-1?.869f:.65f;
            if(!i)u=v=.869f;
            quad(LANTERN,UVS(18,3,2,15),port(a,2.991f,u),port(b,2.991f,v),
                 port(b,2.026f,v),port(a,2.026f,u),i?0xff6f34:0xffb045,i?0xf25423:0xff8626);
        }
        paint(x-.247f,x+.247f,2.942f,3.089f,.884f,0x674237,0x262338);
        paint(x-.239f,x+.239f,1.935f,2.081f,.884f,0x60433c,0x272137);
    }
    // Curved hip roof. The outer course rises at the four corners
    // while the inner crown falls more steeply to the fascia.
    side=ALL;
    V ridge[]={P(2.29f,peak,-2.864f),P(7.71f,peak,-2.864f),
               P(7.71f,peak,-3.136f),P(2.29f,peak,-3.136f)};
    V mid[]={P(.622f,e+.638f,-.622f),P(9.378f,e+.638f,-.622f),
             P(9.378f,e+.638f,-5.378f),P(.622f,e+.638f,-5.378f)};
    V edge[]={P(-.85f,e+.502f,.85f),P(10.85f,e+.502f,.85f),
              P(10.85f,e+.502f,-6.85f),P(-.85f,e+.502f,-6.85f)};
    for(int i=0;i<4;i++) {
        int j=(i+1)&3;
        Ink jade=i==0?0x66a9a6:0x47878c;
        quad(CERAMIC,WHOLE,ridge[i],ridge[j],mid[j],mid[i],jade,0x244358);
        V a=edge[i],b=edge[j],c=mid[i],d=mid[j];
        for(int k=0;k<3;k++) {
            float f=k==0?.19f:k==1?.81f:1;
            V u=P(a.x+(b.x-a.x)*f,k==2?b.y:e+.125f,a.z+(b.z-a.z)*f);
            V v=P(c.x+(d.x-c.x)*f,c.y,c.z+(d.z-c.z)*f);
            quad(CERAMIC,UVS(0,14,k==1?44:16,18),mid[i],v,u,edge[i],0x375e70,jade);
            color(edge[i],u,P(u.x,u.y-.262f,u.z),
                  P(edge[i].x,edge[i].y-.262f,edge[i].z),0xd68a46,0x4b2932);
            edge[i]=u;
            mid[i]=v;
        }
        edge[i]=a;
        mid[i]=c;
    }
    color(ridge[3],ridge[2],ridge[1],ridge[0],0x244458,0xfcbb69);
    color(P(-.85f,e-.171f,-6.85f),P(10.85f,e-.171f,-6.85f),
          P(10.85f,e-.171f,.85f),P(-.85f,e-.171f,.85f),0x51303a,0x6f3932);
    // Gabled porch projects far enough to cast a real shadow on the door.
    for(int k=-1;k<=1;k+=2) {
        float x=5+k*2.925f;
        color(P(5,5.318f,.878f),P(x,3.625f,.878f),P(x,3.34f,.878f),P(5,3.34f,.878f),
              0xf4b269,0x8e412d);
        quad(CERAMIC,UVS(0,0,36,16),P(5,5.49f,-.587f),P(5,5.49f,1.056f),
             P(x,3.816f,1.056f),P(x,3.816f,-.587f),0x326377,0x71afb1);
        color(P(5,5.49f,1.056f),P(x,3.816f,1.056f),P(x,3.529f,1.056f),P(5,5.223f,1.056f),
              0xffc777,0x713434);
    }
    face(SIGNS,UVS(32,16,20,16),3.884f,3.325f,6.116f,4.575f,.951f,0xffefcf,0xffffeb);
}

static void palm_lodge(float e,float peak) {
    int style=site->style;
    bool barn=style==BARN_STYLE,beach=style==BEACH_STYLE;
    float w=site->w,d=site->d;
    float half=barn?1.473f:.856f;
    float high=barn?2.903f:2.47f;
    float center=barn?d-site->entry:site->entry;
    int mat=beach?STUCCO:REED;
    if(!beach) {
        for(int s=FRONT;s<=RIGHT;s++) {
            bool entry=barn?s==RIGHT:s==FRONT;
            walls(mat,s,e,center,entry?half:0,high,0xffe4ac,2,0);
        }
        side=FRONT;
        if(barn) {
            // The south side has windows and a braced stall. Its only
            // entrance is on the east wall, in line with the ranch path.
            for(int i=0;i<2;i++)
                notice(1.43f+i*4.14f,1.22f,1.621f,1.181f,.14f,LANTERN,UVS(32,0,32,22),0x94502f);
            panel(CLAPBOARD,UVS(0,0,32,32),2.43f,4.57f,.05f,2.49f,.052f,0xffe5a4,0xf6deba);
            for(int i=0;i<2;i++) {
                float a=i?w-.11f:.11f,b=i?w-1.289f:1.289f;
                color(port(b,e,.105f),port(b+(i?.238f:-.238f),e,.105f),
                      port(a,e-.856f,.105f),port(a,e-1.061f,.105f),0x673135,0xb6773e);
            }
            side=RIGHT;
            panel(CLAPBOARD,UVS(0,0,32,32),center-half*.704f,center+half*.704f,.122f,high-.07f,
                  -.067f,0xffdfaa,0xf7d7af);
            paint(center-1.563f,center+1.563f,high,high+.183f,.099f,0xfbd794,0x98461a);
        } else {
            notice(w-1.598f,1.206f,1.89f,1.158f,.14f,LANTERN,UVS(32,0,32,24),0x994225);
            if(style==TRAD_STYLE)awning(w,e);
            else notice(2.019f,2.517f,.623f,.75f,.149f,SIGNS,UVS(52,0,12,16),0x478e95);
        }
    } else {
        for(int s=FRONT;s<=RIGHT;s++)walls(STUCCO,s,e,center,s==FRONT?half:0,2.44f,0xffefb4,3,0);
        side=FRONT;
        paint(.287f,1.085f,.418f,.514f,.052f,0xf2bf6f,0xaa672b);
        paint(2.944f,5.713f,.418f,.514f,.052f,0xf2bf6f,0xaa672b);
    }
    thatch(w,d,e,peak,!beach);
}

// The stored mouth occupies three paired blocks. Broken basalt faces
// surround a real inset arch with a dim, descending floor. The canopy
// terminates at the outer stony lip rather than floating across the hole.
static void cave_mouth(float peak) {
    side=ALL;
    float x=site->entry;
    const float width[]={-1.192f,-1.31f,-1.016f,-.514f,.346f,1.074f,1.342f,1.314f};
    const float high[]={-.204f,1.536f,2.322f,2.749f,2.861f,2.341f,1.594f,-.204f};
    const float left[]={.031f,.072f,.411f,2.071f,4.226f,6.388f,6.827f,6.988f};
    const float lip[]={-.208f,2.247f,3.269f,3.874f,3.76f,3.586f,2.081f,-.214f};
    const float rear[]={-.214f,1.38f,3.046f,3.694f,3.812f,2.897f,1.745f,-.212f};
    V mouth[8],inner[8],brow[8],edge[8],ridge[8],back[8];
    for(int i=0;i<8;i++) {
        mouth[i]=P(x+width[i],high[i],-.184f-.21f*(i%3));
        inner[i]=P(x+.79f*width[i],high[i]*.82f,-1.643f);
        edge[i]=P(left[i],lip[i],-.68f+.049f*i-.392f*(i&1));
        float t=.36f+.111f*(i%3);
        brow[i]=P((x+width[i])*(1-t)+left[i]*t,high[i]*(1-t)+lip[i]*t,
                  .176f+.149f*(i%3)+.081f*(i&1));
        ridge[i]=P(left[i]*.844f+.587f,(i==0||i==7)?-.219f:lip[i]+peak-4,-2.573f+.084f*i);
        back[i]=P(left[i]*.981f+.064f,rear[i],-3.99f+.24f*(i&1));
    }
    const V dim=P(x,1,-1.737f);
    const UV canopy=UVS(0,0,46,31);
    for(int i=0;i<7;i++) {
        V a=mouth[i],b=mouth[i+1],c=edge[i+1],d=edge[i];
        V v=brow[i],w=brow[i+1];
        UV rock=UVS((i&1)*4,0,28,32);
        quad(CAVE_ROCK,rock,c,d,v,w,i&1?0x8d886b:0x7e705b,i&1?0xab965e:0xc1ad79);
        quad(CAVE_ROCK,rock,w,v,a,b,i&1?0xae966e:0x8e7765,0x514153);
        quad(CAVE_ROCK,rock,a,b,inner[i+1],inner[i],0x56434e,0x121222);
        color(inner[i],inner[i+1],dim,dim,0x1d1822,0x06091b);
        V r=ridge[i],s=ridge[i+1];
        quad(HEDGE,canopy,r,s,c,d,0xb2dd53,0x458a3b);
        V l=back[i],t=back[i+1];
        quad(HEDGE,canopy,l,t,s,r,0x428231,0x8fb93d);
        V kl=P(l.x,l.y*.549f,l.z-.247f),kt=P(t.x,t.y*.549f,t.z-.247f);
        quad(HEDGE,canopy,l,t,kt,kl,i&1?0x7ba93a:0x70a13c,0x335e28);
        quad(CAVE_ROCK,rock,kl,kt,P(t.x,-.223f,t.z),P(l.x,-.223f,l.z),
             i&1?0x927953:0x6e6154,0x463e36);
    }
    // Seal the back of the passage below the vanishing point. The level
    // field may be visible through the arch if the floor extends below it.
    color(inner[7],inner[0],dim,dim,0x171226,0x06091b);
    color(P(x-1.26f,.034f,.078f),P(x+1.334f,.034f,.078f),
          P(x+.98f,.054f,-1.647f),P(x-.98f,.054f,-1.647f),0xb49961,0x161127);
    // Trailing leaves along the rocky ledge over the entrance.
    for(int i=1;i<=6;i++) {
        V v=brow[i],b=edge[i];
        float d=.442f+.108f*(i%3),h=.423f+.205f*(i&1);
        V f=P(v.x-d*.845f,v.y+.075f,v.z+.084f),g=P(v.x+d,v.y+.075f,v.z+.084f);
        V a=P(b.x-.394f,b.y+.07f,b.z),c=P(b.x+.392f,b.y+.07f,b.z);
        quad(HEDGE,canopy,a,c,g,f,0xabdf5e,0x4c902e);
        V tip=P(v.x+.09f,v.y-h,v.z+.108f);
        quad(HEDGE,canopy,f,g,tip,tip,0x6fb638,0x295724);
        tip.x-=d*.811f;tip.y+=.164f;
        color(f,P(v.x+.013f,v.y+.075f,v.z+.1f),tip,tip,0x8ab736,0x256128);
    }
}

static void island_facade(const Building *s,float *eave,float *peak) {
    site=s;
    switch(s->style) {
        case CENTER_STYLE:case MART_STYLE:
            *eave=3.948f;*peak=5.493f;service_building(*eave,*peak,s->style==CENTER_STYLE);break;
        case EW_GATE_STYLE:case NS_GATE_STYLE:
            *eave=4.16f;*peak=4.904f;civic_gate(*eave,*peak,s->style==EW_GATE_STYLE);break;
        case BERRY_STYLE:*eave=3.092f;*peak=4.746f;orchard(*eave,*peak);break;
        case CAVE_STYLE:*eave=3.117f;*peak=4.78f;cave_mouth(*peak);break;
        case GYM_STYLE:*eave=3.975f;*peak=6.738f;bathhouse(*eave,*peak);break;
        case BARN_STYLE:*eave=3.721f;*peak=5.965f;palm_lodge(*eave,*peak);break;
        case BEACH_STYLE:*eave=2.78f;*peak=4.008f;palm_lodge(*eave,*peak);break;
        case TRAD_STYLE:*eave=3.661f;*peak=5.575f;palm_lodge(*eave,*peak);break;
        case CISSY_STYLE:*eave=3.443f;*peak=5.703f;palm_lodge(*eave,*peak);break;
        default:assert(!"Unexpected house style");
    }
}
