// Additional coast houses. These parts are baked into immutable packets
// by the host, and all use the same field coordinates as island_facades.
// Keep the ridge shared by both roof faces so it is watertight from Fly.
static void seam_roof(float e,float peak,Ink enamel,Ink rim) {
    const float l=-.33f,r=site->w+.33f,b=-site->d-.33f,f=.33f;
    float mid=-site->d*.5f;
    side=ALL;
    for(int i=0;i<2;i++) {
        float z=i?b:f;
        Ink sun=i?mix_rgb(enamel,0x191437,45):enamel;
        quad(DISTRICT_SIGNS,UVS(32,24,32,8),P(l,peak,mid),P(r,peak,mid),
            P(r,e+.16f,z),P(l,e+.16f,z),sun,mix_rgb(sun,0x662d22,41));
        band(l,e-.065f,r,e+.16f,z,rim,mix_rgb(rim,0x4c252b,122));
    }
    for(int i=0;i<2;i++) {
        float x=i?r:l;
        V a=P(x,e+.16f,b),c=P(x,e+.16f,f),p=P(x,peak,mid);
        color(a,p,c,c,0x6e3b36,0xf1bf79);
        color(P(x,e-.065f,b),P(x,e-.065f,f),c,a,0x663732,0xb15d36);
        x+=i?.021f:-.021f;
        for(int j=0;j<2;j++) {
            float z=j?b:f;
            color(P(x,peak,mid),P(x,e+.16f,z),P(x,e-.052f,z),P(x,peak-.24f,mid),
                rim,mix_rgb(rim,0x633035,80));
        }
    }
    color(P(l,e-.065f,b),P(r,e-.065f,b),P(r,e-.065f,f),P(l,e-.065f,f),0x533138,0x89613b);
}

// Mandarin's mint roofs contrast with the plum thatch back in Valencia.
// Weather-worn timbers cover the abandoned house's unlit upper pane.
static void island_cottage(float e,float peak,bool derelict,bool ranger) {
    float center=site->entry,w=site->w;
    Ink wall=derelict?0xcab792:0xffedaf;
    for(int s=FRONT;s<=RIGHT;s++)
        walls(STUCCO,s,e,center,s==FRONT?.811f:0,2.44f,wall,3,0);
    side=FRONT;
    float x=w-1.61f;
    notice(x,1.224f,1.84f,1.08f,.123f,derelict?CLAPBOARD:GLASS,
        derelict?UVS(0,0,32,32):UVS(16,0,16,12),0x8a4a2a);
    beam(x-1.022f,x+1.022f,1.06f,.164f,0,.284f,0xffdd8b,0xc88740,0x693532);
    if(derelict) {
        // No one lives here. Tint the dust-darkened panes at the door
        // and all the side windows so they stay dim in the evening.
        for(int i=0;i<total;i++)if(parts[i].mat==GLASS) {
            parts[i].mat=DETAIL;
            for(int j=0;j<4;j++)parts[i].vertex[j].shade=0x786c7a;
        }
        for(int j=0;j<2;j++) {
            float l=x-1.09f,r=x+1.09f,b=1.3f+j*.735f,h=2.04f-j*.726f,d=.18f+j*.04f;
            quad(REED,UVS(0,2,48,9),P(l,b+.2f,d),P(r,h+.2f,d),P(r,h,d),P(l,b,d),0xa46b42,0x764630);
        }
        panel(HEDGE,UVS(2,0,27,27),.14f,.846f,.198f,2.33f,.103f,0x799151,0x445230);
    }
    if(ranger) {
        notice(1.174f,1.239f,1.279f,1.342f,.161f,DISTRICT_SIGNS,UVS(48,0,16,16),0x704631);
        tiled_roof(e,peak,0xf2b456,0x7a5338,false);
    } else seam_roof(e,peak,derelict?0x6b915e:0x5cd88b,derelict?0x70644b:0x318975);
}

// A low eave, canvas valance and two solid brackets give every market
// shop the same profile. The awning fits behind the original warp cells.
static void workshop_canopy(float e,bool amber) {
    float left=-.072f,right=site->w+.072f,high=e-.043f,low=e-.477f;
    Ink trim=amber?0xa74c30:0x245b63;
    UV fabric=UVS(32,amber?20:16,32,4);
    side=FRONT;
    for(int i=0;i<2;i++) {
        float a=i?site->w*.5f:left,b=i?right:site->w*.5f;
        quad(DISTRICT_SIGNS,fabric,P(a,high,.024f),P(b,high,.024f),
            P(b,low,.968f),P(a,low,.968f),0xffdeac,0xfff9e2);
        panel(DISTRICT_SIGNS,fabric,a,b,low-.279f,low,.968f,0xffe1c0,0xb68870);
        float u=i?right:left;
        color(P(u,high,.024f),P(u,low,.968f),P(u,low-.281f,.968f),P(u,high-.08f,.024f),trim,0x70322a);
        float x=i?right-.364f:left+.364f;
        color(P(x,low-.53f,0),P(x,low+.034f,.842f),P(x,low+.034f,.614f),P(x,low-.28f,0),
            0x824630,0xae7640);
    }
    paint(left,right,low-.309f,low-.269f,.973f,trim,0x5a3b30);
}

// All faces of the furnace and the relay mast stay present when the
// near walls of the building are culled, including the four roof views.
static void roof_box(float l,float r,float b,float f,float y,float h,Ink top,Ink tone) {
    side=ALL;
    V corners[4]={P(l,h,f),P(r,h,f),P(r,h,b),P(l,h,b)};
    for(int i=0;i<4;i++) {
        V a=corners[i],p=corners[(i+1)&3];
        Ink c=mix_rgb(tone,0x301d38,(unsigned[]){0,57,82,33}[i]);
        color(a,p,P(p.x,y,p.z),P(a.x,y,a.z),c,mix_rgb(c,0x382334,58));
    }
    color(corners[3],corners[2],corners[1],corners[0],top,mix_rgb(top,0x7e4742,32));
}

static void workshop(float e,float peak) {
    bool curio=site->style==CURIO_STYLE,lab=site->style==FISH_LAB_STYLE;
    bool glass=site->style==GLASS_STYLE;
    float w=site->w;
    int mat=curio?STUCCO:REED;
    Ink tone=curio?0xffedb5:glass?0xffcf83:0xf8c47e;
    for(int s=FRONT;s<=RIGHT;s++)
        walls(mat,s,e,site->entry,s==FRONT?.889f:0,2.527f,tone,2,0);
    side=FRONT;
    if(curio) {
        for(int j=0;j<2;j++) {
            float x=j?6.795f:1.632f;
            notice(x,.842f,j?3.235f:2.14f,1.62f,.128f,LANTERN,UVS(32,0,32,24),0x97532e);
            panel(DISTRICT_SIGNS,UVS(j?32:16,0,16,16),x-.441f,x+.441f,1.02f,1.903f,.18f,
                  0xffefd8,0xf7dbc3);
            beam(x-.958f,x+.958f,.68f,.158f,0,.225f,0xffcf78,0xb86433,0x694532);
        }
    } else {
        // Slats frame an illuminated display. The lab shares these
        // windows with its adjoining Magikarp hut.
        notice(w-1.594f,1.012f,1.885f,1.47f,.143f,LANTERN,UVS(32,0,32,23),0x704824);
        beam(w-2.654f,w-.539f,.838f,.166f,0,.27f,0xffe4a2,0xaa6b39,0x6d392e);
        if(lab) {
            notice(4.433f,1.012f,1.968f,1.47f,.143f,LANTERN,UVS(32,0,32,23),0x73482a);
            beam(3.36f,5.505f,.838f,.166f,0,.27f,0xffe4a2,0xaa6b39,0x6d392e);
        }
        if(glass || lab) {
            float u=glass?3.742f:5.905f;
            notice(u,1.2f,1.113f,1.298f,.208f,DISTRICT_SIGNS,UVS(glass?32:16,0,16,16),0x774533);
        } else {
            panel(CLAPBOARD,UVS(0,0,16,32),.469f,1.777f,.54f,2.53f,.067f,0xffddac,0xde994a);
        }
    }
    workshop_canopy(e,glass || curio);
    if(glass) {
        seam_roof(e,peak-1.358f,0xff9c3d,0xb84b29);
        roof_box(1.036f,2.134f,-3.7f,-2.61f,e+.314f,peak-.348f,0x835039,0xb46b42);
        roof_box(.943f,2.248f,-3.8f,-2.504f,peak-.464f,peak,0xffc459,0x7d392a);
        cap(1.128f,2.071f,peak+.017f,-3.59f,-2.706f,0x281928,0x4e322b);
        band(1.109f,peak-.236f,2.063f,peak-.122f,-2.468f,0xfca466,0xd36444);
    } else if(curio) {
        seam_roof(e,peak,0xff9939,0xab4d25);
        side=ALL;
        V a=P(2.036f,e+1.439f,-.93f),b=P(6.034f,e+1.439f,-.93f);
        V c=P(6.034f,e-.15f,.451f),d=P(2.036f,e-.15f,.451f);
        quad(DISTRICT_SIGNS,UVS(0,16,32,16),a,b,c,d,0xffffff,0xffe5b6);
        color(a,d,P(a.x,e,-1),a,0xae592a,0x713b30);
        color(b,c,P(b.x,e,-1),b,0xae592a,0x713b30);
        band(d.x,e-.287f,c.x,e-.15f,d.z,0x752d25,0x582229);
    } else {
        seam_roof(e,peak,0xeab369,0x914529);
        if(lab) {
            // A broad skylight over Quackenpoker's two specimen tanks.
            side=ALL;
            quad(HANGAR_GLASS,UVS(1,0,54,24),P(4.277f,peak-.148f,-2.487f),P(7.72f,peak-.148f,-2.487f),
                  P(7.72f,e+.645f,-.372f),P(4.277f,e+.645f,-.372f),0x99c9eb,0xebfff2);
        }
    }
}

// The paired entry spans both south-facing warp tiles. The black tile
// grid, butter-yellow ribbon windows, red R and offset lattice follow
// the original Mandarin broadcast hall in blocks e4..ef.
static void relay(float u,float v,float floor,float peak) {
    side=ALL;
    roof_box(u-.889f,u+.889f,v-.889f,v+.889f,floor-.044f,floor+.347f,0xbbac97,0x625765);
    float top=peak-.978f;
    for(int k=0;k<4;k++) {
        int a=k<2?1:-1,b=(k+1)&2?1:-1;
        int c=(k==0 || k==2)?0:1;
        float dx=c?0:a*.053f,dz=c?b*.053f:0;
        V base=P(u+a*.71f,floor+.268f,v+b*.71f),tip=P(u+a*.143f,top,v+b*.143f);
        color(P(tip.x-dx,top,tip.z-dz),P(tip.x+dx,top,tip.z+dz),
              P(base.x+dx,base.y,base.z+dz),P(base.x-dx,base.y,base.z-dz),0xffc195,0xaa3a36);
        for(int j=0;j<3;j++) {
            float step=(top-floor-.273f)/3;
            float y=floor+.273f+step*j,r=.71f-j*.189f,t=r-.189f;
            float x1=a*(j&1?-1:1),z1=b*(j&1?-1:1);
            V p=c?P(u+a*r,y,v+z1*r):P(u+x1*r,y,v+b*r);
            V q=c?P(u+a*t,y+step,v-z1*t):P(u-x1*t,y+step,v+b*t);
            color(P(q.x,q.y+.048f,q.z),P(q.x,q.y-.069f,q.z),P(p.x,y-.05f,p.z),P(p.x,y+.07f,p.z),
                  0xf8d8be,0xa66562);
        }
    }
    roof_box(u-.215f,u+.215f,v-.215f,v+.215f,top-.061f,top+.213f,0xffe8c8,0xbd3c35);
    for(int j=0;j<2;j++) {
        float dx=j?.07f:0,dz=j?0:.07f;
        color(P(u-dx,peak,v-dz),P(u+dx,peak,v+dz),P(u+dx,top,v+dz),P(u-dx,top,v-dz),
            0xf7e4b6,0x603c4a);
    }
    roof_box(u-.12f,u+.12f,v-.12f,v+.12f,peak-.24f,peak,0xffcca5,0xff3037);
}

static void broadcast_hall(float e,float peak) {
    float w=site->w,d=site->d,c=site->entry,k=1.307f;
    for(int i=FRONT;i<=RIGHT;i++) {
        side=i;
        float width=i<=BACK?w:d;
        bool front=i==FRONT;
        if(front) {
            storefront_door(c-k,c+k,2.635f);
            paint(c-k,c+k,2.635f,2.874f,0,0x624457,0xbaa28a);
        }
        for(int j=0;j<(front?2:1);j++) {
            float a=j?c+k:0,b=front&&!j?c-k:width;
            paint(a,b,-.214f,.732f,0,0x887989,0x483449);
            int n=front?2:i==BACK?4:3;
            for(int t=0;t<n;t++)
                panel(LANTERN,UVS(16,0,16,19),a+(b-a)*t/n,a+(b-a)*(t+1)/n,
                      .732f,1.982f,0,0xfff0b8,0xffdc9c);
            paint(a,b,1.982f,2.873f,0,0x845676,0xb19490);
            paint(a,b,1.934f,2.074f,.085f,0x553043,0x392737);
        }
        panel(MASONRY,UVS(0,0,16,32),0,width,2.873f,e-.238f,0,0x654960,0x443446);
        paint(0,width,e-.24f,e,0,0xe6cbbb,0x998292);
        for(int j=0;j<2;j++) {
            float a=j?width-.525f:0;
            panel(DISTRICT_SIGNS,UVS(32,24,4,8),a,a+.525f,-.193f,e,.044f,
                0xafa0a1,0x66575d);
        }
    }
    side=FRONT;
    beam(c-2.18f,c+2.18f,2.602f,.232f,0,.985f,0xdec5b8,0xaf6965,0x59344c);
    notice(c,2.856f,2.074f,1.914f,.214f,DISTRICT_SIGNS,UVS(0,0,16,16),0xc6754e);
    cap(0,w,e,-d,0,0x7a6975,0x5c5063);
    float h=e+2.714f;
    roof_box(1.34f,w-1.34f,-d+1.114f,-1.203f,e-.034f,h,0x5e5763,0x655863);
    for(int i=FRONT;i<=RIGHT;i++) {
        // Setback walls are visible above the lower roof from more
        // than one direction. Leave their helper quads in ALL.
        int start=total;
        side=i;
        float a=i<=BACK?1.534f:1.41f,b=i<=BACK?w-1.534f:d-1.41f;
        float depth=i==FRONT?-1.149f:i==BACK?-1.064f:-1.29f;
        int n=i<=BACK?3:2;
        for(int j=0;j<n;j++)
            panel(LANTERN,UVS(16,0,16,19),a+(b-a)*j/n,a+(b-a)*(j+1)/n,e+.417f,e+1.494f,depth,
                  0xfdd490,0xfff8d6);
        paint(a-.092f,b+.092f,e+1.574f,h-.315f,depth,0xaf9497,0x7a636e);
        paint(a-.12f,b+.12f,h-.279f,h-.219f,depth,0x562735,0xd34646);
        for(int j=start;j<total;j++)parts[j].side=ALL;
    }
    relay(w-3.052f,-4.691f,h,peak);
}

static void pinkan_facade(const Building *s,float *eave,float *peak) {
    site=s;
    switch(s->style) {
        case CLOSED_STYLE:
            // The walled-up shop by the Mandarin square has two pairs
            // of windows, with no step, doorway or interaction.
            *eave=3.42f;*peak=5.526f;
            for(int k=FRONT;k<=RIGHT;k++)walls(STUCCO,k,*eave,0,0,0,0xffedaf,0,0);
            side=FRONT;
            for(int k=0;k<2;k++) {
                float u=1.885f+k*4.23f;
                notice(u,1.237f,2.032f,1.146f,.124f,GLASS,UVS(16,0,16,12),0x7e502a);
                beam(u-1.126f,u+1.126f,1.06f,.176f,0,.264f,0xf9d579,0xca8041,0x603138);
            }
            seam_roof(*eave,*peak,0x5cd88b,0x318975);
            break;
        case MANDARIN_HOME_STYLE:case RANGER_STYLE:case ABANDONED_STYLE:
            *eave=3.36f;*peak=5.017f;
            island_cottage(*eave,*peak,s->style==ABANDONED_STYLE,s->style==RANGER_STYLE);
            break;
        case FISH_LAB_STYLE:case LODGE_STYLE:case GLASS_STYLE:case CURIO_STYLE:
            *eave=3.457f;
            *peak=s->style==GLASS_STYLE?6.736f:5.378f;
            workshop(*eave,*peak);
            break;
        case RADIO_STYLE:
            *eave=4.998f;*peak=12.487f;broadcast_hall(*eave,*peak);
            break;
        default:assert(!"Unexpected workshop style");
    }
}
