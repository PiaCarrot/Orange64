// Tangelo, Mikan and their connecting routes use the same wall collision
// for a handrail, a shop counter, the face of a building and a mountain.
// Keep collision intact. Use the actual block and quadrant for scenery.
#include "town_art.inc"

enum YardKind {
    YARD_LEDGE, YARD_RAIL, YARD_LOGS, YARD_WARES, YARD_TUB, YARD_BEAM,
    YARD_ROCK, YARD_GRANITE, YARD_HEDGE, YARD_CRATE, YARD_BARREL
};
static inline bool town_map(void) {
    return field_district>=DIST_TANGELO && !cavern_district(field_district);
}
static enum YardKind yard_kind(int b) {
    if(field_district==DIST_NAVEL && b==0x90)return YARD_TUB;
    // Pinkan uses Kinnow's tileset. In particular 0x86 is a rail
    // there, while the same block in Sunburst holds blue glassware.
    if(field_district==DIST_PINKAN) {
        switch(b) {
            case 0x7c:case 0x86:case 0x84:return YARD_RAIL;
            case 0x87:case 0x8c:case 0x8e:case 0x92:return YARD_TUB;
            case 0x60:return YARD_ROCK;
            case 0x61:return YARD_GRANITE;
            default:return YARD_LEDGE;
        }
    }
    if(field_district==DIST_SUNBURST) {
        switch(b) {
            case 0x37:case 0x41:case 0x86:case 0xce:case 0xd1:case 0xd2:case 0xf5:case 0xf7:
                return YARD_CRATE;
            case 0x3b:case 0xd3:case 0xde:case 0xdf:return YARD_BARREL;
            case 0xdb:case 0xdc:return YARD_TUB;
            case 0xba:return YARD_RAIL;
            case 0xb8:return YARD_LEDGE;
        }
    }
    if(field_district==DIST_MANDARIN) {
        switch(b) {
            case 0x8d:case 0xe4:case 0xe6:return YARD_TUB;
            case 0xe8:case 0xea:case 0xed:case 0xb8:return YARD_LEDGE;
        }
    }
    const bool mikan=field_district==DIST_MIKAN || field_district==DIST_THICKET;
    switch(b) {
        case 0x3d:case 0x44:case 0x45:case 0x46:case 0x47:case 0x48:
        case 0x49:case 0x4a:case 0x4c:case 0x4d:case 0x4e:case 0xb4:case 0xb8:
            return YARD_RAIL;
        case 0x5b:case 0x6b:case 0x73:return mikan?YARD_RAIL:YARD_LEDGE;
        case 0x6f:return mikan?YARD_LOGS:YARD_LEDGE;
        case 0xe1:return YARD_LOGS;
        case 0x40:case 0x41:return YARD_WARES;
        case 0x80:case 0x82:case 0x88:case 0x8a:return YARD_HEDGE;
        case 0x7f:case 0x83:case 0x87:case 0x8c:case 0x8e:case 0x8f:
        case 0x92:case 0x93:case 0xc4:case 0xc5:case 0xe0:case 0xe8:case 0xea:
        case 0xed:return YARD_TUB;
        case 0xdb:case 0xdc:return field_district==DIST_THICKET?YARD_TUB:YARD_BEAM;
        case 0xd4:return mikan?YARD_ROCK:YARD_TUB;
        case 0x60:case 0x77:case 0xc7:case 0xdf:return YARD_ROCK;
        case 0x61:return YARD_GRANITE;
        default:return YARD_LEDGE;
    }
}
static float yard_cover(int b) {
    static const float heights[]={0,.94f,1.03f,2.1f,.68f,.9f,1.08f,2.05f,1.06f,.94f,.98f};
    if((field_district==DIST_SUNBURST || field_district==DIST_GRAPEFRUITS ||
        field_district==DIST_MORO) && b==0x40)return 3.24f;
    return heights[yard_kind(b)];
}
static void yard_palette(bool reserve) {
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut((uint16_t*)yard_color,0,256);
    const uint8_t *sheet=reserve?yard_reserve:yard_texels;
    surface_t img=surface_make_linear((void*)sheet,FMT_CI8,64,32);
    rdpq_tex_upload(TILE0,&img,NULL);
}

static void yard_material(void) {
    yard_palette(field_district==DIST_PINKAN);
}

// Town geometry is built once per cached sector, including all the
// shop goods. Keep the geometry builders compact on the base console.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static void yard_paint(Pt a,Pt b,Pt c,Pt d,Color hi,Color lo) {
    tex(0,33,0,6,2,a,b,c,d,hi,lo);
}
static void yard_post(float x,float z,float h,float w,Color tone) {
    float y=ground_y(x,z),l=x-w,r=x+w,b=z-w,f=z+w;
    Pt p[4]={P(l,y+h,b),P(r,y+h,b),P(r,y+h,f),P(l,y+h,f)};
    yard_paint(p[0],p[1],p[2],p[3],0xfff7da,0xffd7a2);
    for(int i=0;i<4;i++) {
        Pt a=p[i],d=p[(i+1)&3];
        Color c=shade(tone,(int[]){183,221,255,202}[i]);
        tex(0,32,0,8,16,a,d,P(d.x,y-.26f,d.z),P(a.x,y-.26f,a.z),c,shade(c,172));
    }
}
static void yard_beam(float x,float z,float u,float v,Color ink) {
    float y=ground_y(x,z),h=ground_y(u,v);
    float i=.054f*(v-z),j=-.054f*(u-x);
    Pt a=P(x,y+.929f,z),b=P(u,h+.929f,v);
    tex(0,0,0,32,16,a,b,P(u,h+.256f,v),P(x,y+.256f,z),ink,shade(ink,204));
    yard_paint(P(x-i,a.y,z-j),P(u-i,b.y,v-j),P(u+i,b.y,v+j),P(x+i,a.y,z+j),
               0xfff2d9,ink);
}
// Join all four possible neighbours, including the ranch corners. Each
// post and each pair of sloping rails belongs to just one source cell.
// Several composite blocks put fence posts along just one edge of
// their market display. Keep the adjoining straight and corner pieces
// connected without closing either public entrance.
static bool stall_rail(int b,int x) {
    return ((x&2)?(b==0xdf || b==0xf7):(b==0xd2 || b==0xd3 || b==0xf5));
}
static bool yard_fence(int x,int z) {
    int b=yard_wall(x,z);
    return b>=0 && (yard_kind(b)==YARD_RAIL || (field_district==DIST_SUNBURST && stall_rail(b,x)));
}
static void yard_rail(int x,int z) {
    bool wood=field_district==DIST_MIKAN && x<96;
    Color rail=wood?0xffe8af:0xf0ffff,post=wood?0xffe8bc:0xbbcbd9;
    float u=x+1,v=z+1;
    yard_post(u,v,1.148f,.159f,post);
    int near=0;
    for(int i=0;i<8;i+=2) {
        int a=2*dx[i],b=2*dz[i];
        if(!yard_fence(x+a,z+b))continue;
        if(i<4)yard_beam(u,v,u+a,v+b,rail);
        near|=1u<<(i/2);
    }
    if(!near) {
        // The outer gate wings and isolated gateposts are one cell long.
        for(int i=-1;i<=1;i+=2) {
            yard_beam(u,v,u+i*.836f,v,rail);
            yard_post(u+i*.836f,v,1.034f,.107f,post);
        }
    } else if(!(near&(near-1))) {
        // The last half-span finishes just short of an aisle or a door.
        float a=u+(near==4?.8f:near==1?-.8f:0);
        float b=v+(near==8?.8f:near==2?-.8f:0);
        yard_beam(u,v,a,b,rail);
        yard_post(a,b,1.013f,.120f,post);
    }
}

static void yard_crate(float x,float z,float top,float w,float d,Color tint,bool display) {
    float l=x-w,r=x+w,b=z-d,f=z+d;
    Pt a[4]={P(l,top,b),P(r,top,b),P(r,top,f),P(l,top,f)};
    if(display)tex(0,48,16,16,16,a[0],a[1],a[2],a[3],0xffbf5c,shade(tint,215));
    else yard_paint(a[0],a[1],a[2],a[3],0xffe5a0,0xf4b772);
    for(int i=0;i<4;i++) {
        Pt p=a[i],q=a[(i+1)&3];
        Color c=shade(tint,(int[]){193,215,255,193}[i]);
        float h=fminf(ground_y(p.x,p.z),ground_y(q.x,q.z))-.203f;
        tex(0,40,0,16,16,p,q,P(q.x,h,q.z),P(p.x,h,p.z),c,shade(c,186));
    }
}
// The tops carry dyed wares in the same rows as their source crates.
static void market_goods(int x,int z,int b,bool barrel) {
    if(stall_rail(b,x)) {yard_rail(x,z);return;}
    float u=x+1,v=z+1;
    float y=ground_y(u,v);
    if(barrel) {
        // Six staves, including the shaded back, with two dark bindings.
        Color tone=(z&2)?0x896b74:0xffbc68;
        float t=y+1.119f;
        Pt p[6];
        for(int i=0;i<6;i++) {
            float a=(float[]){-.5f,.5f,1,.5f,-.5f,-1}[i];
            float d=i<2?-.866f:i==2 || i==5?0:.866f;
            p[i]=P(u+a*.748f,t,v+d*.748f);
        }
        for(int i=0;i<6;i++) {
            Pt a=p[i],c=p[(i+1)%6];
            Color k=shade(tone,(int[]){184,190,224,255,206,177}[i]);
            tex(0,32,0,8,16,a,c,P(c.x,y-.078f,c.z),P(a.x,y-.078f,a.z),k,shade(k,180));
        }
        tex(0,32,5,8,5,p[0],p[1],p[2],p[5],tone,shade(tone,222));
        tex(0,32,5,8,5,p[5],p[2],p[3],p[4],tone,shade(tone,199));
        return;
    }
    Color dye=b==0x86?0x56cdff:b==0xd2 || b==0xf5?0xffbc49:
              b==0xd1 || ((b==0x41 || b==0x37) && (z&2))?0x84db4f:0xfb6868;
    float r=.824f,h=y+.768f;
    yard_crate(u,v,h,.882f,.89f,0xffd79f,false);
    tex(0,48,16,16,16,P(u-r,h+.296f,v-r),P(u+r,h+.296f,v-r),
        P(u+r,h+.022f,v+r),P(u-r,h+.022f,v+r),dye,shade(dye,199));
}

// Keep all the goods on the vendor side of the counter. These are part
// of the static town batches, so turning the camera never respawns them.
// Four cuts match the Stone Shop's Fire, Water, Leaf and Thunder Stones.
static void market_gem(float x,float y,float z,int n) {
    Color c=(Color[]){0xff4727,0x2fbaff,0x56e274,0xffcc21}[n];
    float h=n&1?.56f:.45f;
    Pt rim[4]={P(x-.326f,y+.15f,z),P(x,y+.183f,z-.338f),
               P(x+.326f,y+.15f,z),P(x,y+.17f,z+.341f)};
    Pt heart=P(x-.063f,y+h,z+.035f);
    for(int j=0;j<4;j++) {
        Pt a=rim[j],b=rim[(j+1)&3];
        // Two triangular facets, each with a different reflection.
        int t=(int[]){178,144,213,255}[j];
        Pt p=P(x,y-.052f,z);
        tex(0,57,0,6,2,a,heart,b,p,j==3?0xfff1cb:shade(c,t),shade(c,t/2));
    }
}

// The Energy Guru keeps a row of vitamin jars. Across the aisle the
// survival supplies have narrow spray tops, the incense has flared lids.
static void market_bottle(float x,float y,float z,int kind,int n) {
    Color dye=(Color[]){0xf44746,0x49e5ff,0xffaa20,0x88ee51,0x55beff,0xe3cffb,
                        0xe05878,0x29c3ca,0x9b6ce9}[3*kind+n];
    float w=kind==2?.299f:kind?.188f:.234f;
    float t=y+(kind==2?.415f:kind?.663f:.576f)+(n&1)*.073f;
    float a=kind==2?.149f:kind?.124f:.218f;
    Pt top[4]={P(x-a,t,z-a),P(x+a,t,z-a),P(x+a,t,z+a),P(x-a,t,z+a)};
    for(int i=0;i<4;i++) {
        Pt p=top[i],q=top[(i+1)&3];
        float k=w/a;
        Color c=shade(dye,(int[]){184,208,255,224}[i]);
        tex(0,56,0,8,16,p,q,P(x+(q.x-x)*k,y,z+(q.z-z)*k),
            P(x+(p.x-x)*k,y,z+(p.z-z)*k),c,shade(c,209));
    }
    tex(0,57,0,6,2,top[0],top[1],top[2],top[3],0xfff1ca,0xc6945e);
    if(kind==0)return;
    float wing=kind==2?.276f:.169f;
    float h=kind==2?t+.211f:t+.154f;
    if(kind==2) {
        Pt p=P(x,h,z);
        for(int i=0;i<4;i++) {
            Pt q=P(x+wing*dx[i*2],t,z+wing*dz[i*2]);
            Pt r=P(x+wing*dx[(i*2+2)&7],t,z+wing*dz[(i*2+2)&7]);
            tex(0,57,0,6,2,p,p,r,q,0xffe495,i&1?0x633a26:0xbe7744);
        }
    } else {
        for(int i=0;i<2;i++) {
            float l=i?wing:0,d=i?0:wing;
            tex(0,57,0,6,2,P(x-l,h,z-d),P(x+l,h,z+d),P(x+l,t,z+d),P(x-l,t,z-d),
                0xf0f4fe,0x7695a0);
        }
    }
}

static void market_shelf(int x,int z,float y) {
    float h=y+.768f;
    yard_crate(x+2,z+3.089f,h,1.666f,.604f,0xf8c78f,false);
    if((x==120 || x==132) && (z==136 || z==144)) {
        // Four specialist stalls in SunburstIsland.asm. Acrylic
        // labels, stones and the tops of the jars share the same page.
        int shop=(x==132)+2*(z==144);
        Color cloth=(Color[]){0x476591,0x288874,0x3894c1,0x975395}[shop];
        tex(0,57,0,6,2,P(x+.427f,h+.027f,z+2.512f),P(x+3.573f,h+.027f,z+2.512f),
            P(x+3.573f,h+.027f,z+3.645f),P(x+.427f,h+.027f,z+3.645f),cloth,shade(cloth,144));
        for(int i=0;i<(shop?3:4);i++) {
            if(shop)market_bottle(x+1.037f+i*.958f,h+.025f,z+3.165f,shop-1,i);
            else market_gem(x+.869f+i*.754f,h+.025f,z+3.144f,i);
        }
        return;
    }
    if(x==116 && z==164) {
        // The herbalist stands to the west of this display.
        for(int i=0;i<3;i++) {
            float u=x+.982f+i*1.008f;
            Color c=i==1?0xc7f691:0x73e275;
            for(int k=0;k<2;k++) {
                float d=k?.43f:-.43f,t=h+(i==1?.935f:.742f);
                tex(0,0,16,16,16,P(u-.543f,t,z+3+d),P(u+.543f,t-.078f,z+3-d),
                    P(u+.44f,h,z+3-d),P(u-.44f,h,z+3+d),c,0x41763a);
            }
        }
        return;
    }
    for(int i=0;i<2;i++) {
        float u=x+.38f+i*1.62f;
        Color c=((x+z)/4+i)&1?0xb6ef6b:0xff7466;
        tex(0,48,16,16,16,P(u,y+1.109f,z+2.502f),P(u+1.605f,y+1.109f,z+2.502f),
            P(u+1.605f,y+.784f,z+3.634f),P(u,y+.784f,z+3.634f),c,shade(c,217));
    }
}

// Share the exact cloth, hems and end caps with the smaller aerial stands.
static void yard_canopy(float l,float r,float back,float front,float y,float z,int page) {
    float ridge=z+1.758f;
    for(int i=0;i<2;i++) {
        float a=l+i*1.846f,d=a+1.846f;
        Pt w=P(a,y+3.24f,ridge),u=P(d,y+3.24f,ridge);
        for(int k=0;k<2;k++) {
            float edge=k?front:back;
            Pt m=P(a,y+2.58f,edge),n=P(d,y+2.58f,edge);
            tex(page,32,16,16,10,w,u,n,m,k?0xffffff:0xb2b59f,k?0xffebb9:0x978e6e);
            tex(page,32,25,16,7,m,n,P(d,y+2.14f,edge),P(a,y+2.14f,edge),0xffe8cc,0xdbab92);
        }
    }
    for(int i=0;i<2;i++) {
        float u=i?r:l;
        tex(page,40,0,16,16,P(u,y+3.24f,ridge),P(u,y+3.24f,ridge),
            P(u,y+2.574f,front),P(u,y+2.574f,back),0xf5bf86,0xa85e46);
    }
}

// The two kiosks flanking the Grapefruit Store have a board roof and
// striped blue valance. Their four posts stay on the solid 0x40 block,
// leaving the children at the counter and the aisle between them clear.
static void citrus_stall(int x,int z,float y,bool harbor) {
    float front=z+3.892f,back=z+.108f;
    yard_crate(x+2,z+3.049f,y+.947f,1.691f,.654f,0xf8be8a,false);
    for(int i=0;i<3;i++) {
        float u=x+1.009f+i*.99f,v=z+3.12f;
        if(harbor) {
            market_bottle(u,y+.948f,v,1,i);
            continue;
        }
        Color rind=(Color[]){0xff9941,0xffda42,0xa8e749}[(i+(x>=92))%3];
        Pt tip=P(u,y+1.481f,v);
        for(int j=0;j<6;j++) {
            float a=(float[]){.5f,1,.5f,-.5f,-1,-.5f}[j];
            float b=(float[]){1,.5f,-.5f,-1,-.5f,.5f}[j];
            float c=(float[]){-.866f,0,.866f,.866f,0,-.866f}[j];
            float d=(float[]){0,.866f,.866f,0,-.866f,-.866f}[j];
            Color light=shade(rind,(int[]){183,224,255,228,197,161}[j]);
            Pt p=P(u+a*.381f,y+1.196f,v+c*.381f),q=P(u+b*.381f,y+1.196f,v+d*.381f);
            yard_paint(tip,tip,q,p,color_mix(light,0xffed84,72),light);
            yard_paint(p,q,P(u+b*.308f,y+.94f,v+d*.308f),P(u+a*.308f,y+.94f,v+c*.308f),
                       light,shade(light,139));
        }
        yard_paint(P(u,y+1.481f,v),P(u+.164f,y+1.598f,v-.096f),P(u+.309f,y+1.623f,v),
                   P(u+.137f,y+1.541f,v+.087f),0x99c749,0x437247);
    }
    for(int i=0;i<4;i++) {
        float l=x+.135f+i*.9325f,r=l+.9325f;
        tex(0,40,0,16,16,P(l,y+3.218f,back),P(r,y+3.218f,back),
            P(r,y+2.842f,front),P(l,y+2.842f,front),0x8b5434,0xfcd182);
        for(int j=0;j<2;j++) {
            float a=l+j*.46625f,b=a+.46625f;
            Color tone=j?0xfff1d7:0x479bff;
            tex(0,57,0,6,2,P(a,y+2.842f,front),P(b,y+2.842f,front),
                P(b,y+2.328f,front),P(a,y+2.328f,front),tone,shade(tone,216));
        }
    }
    for(int i=0;i<2;i++) {
        float a=x+(i?3.865f:.135f);
        yard_paint(P(a,y+3.218f,back),P(a,y+2.842f,front),P(a,y+2.499f,front),P(a,y+2.499f,back),
                   0xd39a5f,0x75412f);
    }
}

// Two red-striped stalls on the same exact quadrants as the handheld.
// Tangelo has two extra bushel baskets, Mikan sits beside a woven lodge.
static void yard_vendor(int x,int z,int b) {
    if(b==0x41) {
        yard_crate(x+.79f,z+1,ground_y(x+1,z+1)+.472f,.74f,.895f,
                   (z&2)?0xff9a3e:0x98df49,true);
        return;
    }
    if((x|z)&2)return;
    float y=ground_y(x+2,z+2);
    float l=x+.154f,r=x+3.846f;
    float back=z+.116f,front=z+3.884f;
    for(int i=0;i<4;i++) {
        float u=i&1?r-.156f:l+.156f,v=i&2?front-.408f:back+.324f;
        yard_post(u,v,y+2.56f-ground_y(u,v),.102f,0xf8cb9e);
    }
    yard_crate(x+2,z+1.386f,y+.915f,1.725f,1.126f,0xf7b783,false);
    if(field_district==DIST_GRAPEFRUITS || field_district==DIST_MORO) {
        citrus_stall(x,z,y,field_district==DIST_MORO);
        return;
    }
    // The compact Sunburst stalls share a single split display. Whole
    // rows are commonly visible together from the dock and the beach.
    if(field_district>=DIST_SUNBURST) {
        market_shelf(x,z,y);
    } else {
        // A pair of baskets and a second row of limes are visible from
        // the back of the stall, leaving room for the open central counter.
        for(int i=0;i<2;i++) {
            float l=x+.31f+i*2.21f;
            Color c=i?0xdef84f:0xff9a31;
            tex(0,48,16,16,16,P(l,y+.933f,z+.448f),P(l+1.168f,y+.933f,z+.448f),
                 P(l+1.168f,y+.933f,z+1.662f),P(l,y+.933f,z+1.662f),c,0xe5c490);
        }
        for(int i=0;i<3;i++) {
            Color c=(Color[]){0xffa344,0xffed71,0xf5a447}[i];
            float k=x+.959f+1.042f*i;
            yard_crate(k,z+3.059f,y+.858f,.516f,.549f,c,true);
            tex(0,49,17,14,12,P(k-.52f,y+1.133f,z+2.471f),P(k+.52f,y+1.133f,z+2.471f),
                P(k+.52f,y+.86f,z+3.456f),P(k-.52f,y+.86f,z+3.456f),c,shade(c,203));
        }
    }
    yard_canopy(l,r,back,front,y,z,0);
}

// The snow lip follows the planter sides. Each evergreen tuft has its
// own crown so the white cap stays attached even from the reverse view.
static void navel_planter(float l,float r,float z,float y,float depth,bool tall) {
    float h=y+.086f,f=z+depth+.034f,b=z-depth-.034f;
    Pt rim[]={P(l-.029f,h,b),P(r+.029f,h,b),P(r+.029f,h,f),P(l-.029f,h,f)};
    tex(0,57,0,6,2,rim[0],rim[1],rim[2],rim[3],0xa9d4f3,0xf4ffff);
    for(int i=0;i<4;i++) {
        Pt a=rim[i],d=rim[(i+1)&3];
        tex(0,57,0,6,2,a,d,P(d.x,h-.153f,d.z),P(a.x,h-.153f,a.z),0xe8fbff,0x9fbadd);
    }
    int n=r-l>2?3:2;
    float w=.492f*(r-l)/n;
    for(int j=0;j<n;j++) {
        float x=l+(r-l)*(j+.5f)/n;
        float rise=(tall?.831f:.599f)*(j==1?1:.82f);
        Pt p=P(x-.062f,h+rise,z-.016f);
        for(int i=0;i<4;i++) {
            int a=i*2,k=(i*2+2)&7;
            float u=x+dx[a]*w,v=z+dz[a]*depth;
            float d=x+dx[k]*w,e=z+dz[k]*depth;
            Pt lobe=P((u+x)*.5f,h+rise*.61f,(v+z)*.5f);
            Pt edge=P((d+x)*.5f,h+rise*.61f,(e+z)*.5f);
            tex(0,57,0,6,2,lobe,edge,P(d,h-.015f,e),P(u,h-.015f,v),
                (Color[]){0x85d7c8,0x73bea4,0x479a92,0x5fa692}[i],0x23545b);
            tex(0,57,0,6,2,p,p,edge,lobe,0xffffff,i==2?0xb7cfea:0xddf3ff);
        }
        // Small porcelain-white blossoms on the lower branches.
        float u=x+.123f,v=z+.702f*depth,t=h+rise*.316f;
        tex(0,57,0,6,2,P(u-.037f,t+.11f,v),P(u+.039f,t+.11f,v),
            P(u+.124f,t-.041f,v+.132f),P(u-.094f,t-.041f,v+.132f),0xffd984,0xfffbf3);
    }
}

// A planting bed fills the blocked half of the original wall block.
// Leave the neighbouring door apron wholly open, at its source position.
static void yard_flower(int x,int z,int b,bool hedge) {
    if((x&2) && yard_wall(x-2,z)==b)return;
    bool pair=!(x&2) && yard_wall(x+2,z)==b;
    float l=x+.184f,r=x+(pair?3.816f:1.816f),u=(l+r)*.5f;
    bool clinic=b==0xc5 || b==0x7f,mart=b==0x83 || (b==0xc4 && (far_walls?yard_wall(x+4,z):block_at(x+4,z))==0x83);
    bool cold=field_district==DIST_NAVEL && x>=128;
    Color paint=cold?(mart?0x77c4f5:clinic?0xde8d9e:0x9484ae):
                clinic?0xffc6bc:mart?0x99dcff:hedge?0xbb8966:0xf8ac78;
    float h=hedge?.271f:clinic||mart?.507f:.388f;
    float v=z+(hedge?1.158f:.695f);
    float y=ground_y(u,v)+h;
    float depth=hedge?.648f:.561f;
    Pt rim[]={P(l,y,v-depth),P(r,y,v-depth),P(r,y,v+depth),P(l,y,v+depth)};
    yard_paint(rim[0],rim[1],rim[2],rim[3],0x3b482f,0x684632);
    for(int i=0;i<4;i++) {
        Pt a=rim[i],d=rim[(i+1)&3];
        Color c=shade(paint,(int[]){198,206,255,188}[i]);
        float k=fminf(ground_y(a.x,a.z),ground_y(d.x,d.z))-.17f;
        tex(0,40,0,16,16,a,d,P((d.x-u)*.946f+u,k,(d.z-v)*.84f+v),
            P((a.x-u)*.946f+u,k,(a.z-v)*.84f+v),c,shade(c,181));
    }
    if(cold) {
        navel_planter(l,r,v,y,depth,hedge);
        return;
    }
    float tall=y+(hedge?.971f:.609f),w=pair?1.859f:.856f;
    int a=hedge?0:clinic?16:mart?0:(seed(x,z)&16),len=pair?32:16;
    if(pair)a=0;
    Color petals=hedge?0x97ffa2:0xffffff;
    tex(0,a,16,len,16,P(u-w,tall,v+.478f),P(u+w,tall,v+.478f),
        P(u+w,y-.039f,v+.276f),P(u-w,y-.039f,v+.276f),petals,0x92ca73);
    tex(0,a,16,len,16,P(u+w,tall-.024f,v-.336f),P(u-w,tall+.035f,v-.336f),
        P(u-w,y-.038f,v+.119f),P(u+w,y-.038f,v+.119f),petals,0x89ba77);
    tex(0,a,16,len,16,P(u-w,tall-.146f,v-.348f),P(u+w,tall-.083f,v-.348f),
        P(u+w,tall-.188f,v+.413f),P(u-w,tall-.086f,v+.416f),petals,0xcdea9e);
}

#pragma GCC pop_options

static void yard_landing(int x,int z) {
    float u=x+1,y=ground_y(x+1,z+.24f);
    // Finish the deck around the open middle pair of warp tiles.
    for(int i=0;i<3;i++) {
        float l=x+i*.666667f,r=l+.657f;
        tex(0,32,0,8,16,P(l,y+.091f,z),P(r,y+.091f,z),P(r,y+.091f,z+1.8f),
            P(l,y+.091f,z+1.8f),0xdeb682,0xffecb9);
    }
    yard_paint(P(x,y+.09f,z+1.8f),P(x+2,y+.09f,z+1.8f),
               P(x+2,y-.33f,z+1.8f),P(x,y-.33f,z+1.8f),0x985b3f,0x473336);
    yard_post(u,z+1.56f,.858f,.159f,0xe5caa2);
    yard_beam(x,z+1.56f,x+2,z+1.56f,0x88cbee);
}

// Sunburst's false lead. A run of granite nodules curls up to a
// pointed crest. The dark split beneath the brow is a seam in the rock.
static void onix_outcrop(float x,float z) {
    float y=ground_y(x,z);
    const float part[][4]={
        {-.14f,1.35f,.15f,.414f},{-.87f,.96f,.28f,.63f},
        {-1.13f,.05f,.43f,.80f},{-.76f,-.87f,.61f,.91f},
        {.08f,-.79f,1.37f,.74f},{.59f,.14f,1.91f,.961f},
    };
    for(int k=0;k<6;k++) {
        float u=x+part[k][0],v=z+part[k][1],h=y+part[k][2],r=part[k][3];
        Pt foot[6],edge[6];
        for(int i=0;i<6;i++) {
            float t=i*1.04719755f+(k==5?.095f:.61f*k);
            float a=cosf(t)*r,b=sinf(t)*r;
            foot[i]=P(u+a*.72f,h-.71f*r,v+b*.74f);
            edge[i]=P(u+a,h+.273f*r-.15f*a,v+b*.909f);
        }
        Pt top=P(u-.16f*r,h+.76f*r,v-.11f*r);
        for(int i=0;i<6;i++) {
            int j=(i+1)%6;
            Color c=shade(0xbac4ee,(int[]){225,199,144,183,215,239}[i]);
            tex(14,3,10,26,20,edge[i],edge[j],foot[j],foot[i],c,shade(c,118));
            tex(14,5,9,26,17,top,top,edge[j],edge[i],0xe4f1ff,c);
        }
    }
    Pt tip=P(x+.01f,y+3.72f,z-.09f);
    for(int i=0;i<8;i+=2) {
        int j=(i+2)%8;
        tex(14,2,9,18,21,tip,tip,P(x+.42f+.36f*dx[i],y+2.24f,z+.318f*dz[i]),
            P(x+.42f+.36f*dx[j],y+2.24f,z+.318f*dz[j]),0xe9f7ff,shade(0xb4d4e6,142+11*i));
    }
    Pt a=P(x+1.087f,y+2.096f,z+.899f),b=P(x+1.52f,y+1.835f,z+.398f);
    Pt c=P(x+1.014f,y+1.858f,z+.805f);
    tex(14,7,15,12,8,a,b,c,c,0x404558,0x777684);
}
static void yard_rock(int x,int z,bool large) {
    if(large && ((x|z)&2))return;
    if(field_district==DIST_SUNBURST && x==80 && z==188) {
        onix_outcrop(x+2,z+2);
        return;
    }
    unsigned key=seed(x,z);
    float r=large?1.843f:.92f;
    float u=x+(large?2:1),v=z+(large?2:1);
    float h=r*(.926f+.039f*(key&7)),y=ground_y(u,v);
    Pt foot[6],edge[6],top=P(u-.122f*r,y+h,v-.043f*r);
    // Cut the stones into six varied shoulders, with a colder base in
    // contact with the warm springs or sea. No lawn on isolated rocks.
    for(int i=0;i<6;i++) {
        float angle=i*1.04719755f+.057f*((key>>7)&7);
        float a=cosf(angle)*r,b=sinf(angle)*r;
        float width=.595f+((key>>(4*i))&7)*.046f;
        foot[i]=P(u+a*1.064f,ground_y(u+a,v+b)-.482f,v+b*1.064f);
        edge[i]=P(u+a*width,y+h*(.55f+.033f*((key>>(4*i+1))&7)),v+b*width);
    }
    for(int i=0;i<6;i++) {
        int j=(i+1)%6,s=((key+i*41)&31);
        Color tone=shade(0xbde0ff,(int[]){228,247,208,175,171,181}[i]);
        tex(14,s,12,31,19,edge[i],edge[j],foot[j],foot[i],tone,shade(tone,131));
        tex(14,s,9,31,17,top,top,edge[j],edge[i],0xe0f4ff,tone);
    }
}

static bool yard_edge(int x,int z) {
    int b=yard_wall(x,z);
    return b>=0 && yard_kind(b)==YARD_LEDGE;
}
// Reuse the rock tile at its usual scale over the tall Millsweet walls.
// Each pair of adjacent faces samples the same edge at every stratum.
static void yard_scarp(int x,int z,int b) {
    // Rock shelves in these island tilesets have visible stone tops.
    // Continue the same crest through neighbouring wall and canopy cells.
    Pt a[4]={crest(x,z),crest(x+2,z),crest(x+2,z+2),crest(x,z+2)};
    int u[4]={x,x+2,x+2,x},v[4]={z,z,z+2,z+2};
    bool glade=field_district==DIST_PINKAN && x>=124 && z>=100;
    bool leafy=(b>=0x70 && b<=0x7a) || b==0xc0 || b==0xc1 || b>=0xe8;
    for(int i=0;i<4;i++) {
        if(yard_edge(x+2*dx[(i*2+6)&7],z+2*dz[(i*2+6)&7]))continue;
        int j=(i+1)&3;
        Pt p=a[i],q=a[j];
        Pt l=P(u[i],ground_y(u[i],v[i])-.318f,v[i]);
        Pt r=P(u[j],ground_y(u[j],v[j])-.318f,v[j]);
        Pt m=P(p.x*.324f+l.x*.676f,p.y*.751f+l.y*.249f,p.z*.324f+l.z*.676f);
        Pt n=P(q.x*.324f+r.x*.676f,q.y*.751f+r.y*.249f,q.z*.324f+r.z*.676f);
        Color c=(Color[]){0x758ab9,0x9caeca,0xd8e3f5,0xc5d7f9}[i];
        unsigned s=seed(x+i,z)&31;
        if(glade) {
            // Use the grass fringe from the sea cliffs. The roots follow
            // the same two corners even on steep stretches of the path.
            tex(14,s,0,16,7,p,q,n,m,0xffffc3,shade(c,227));
            if((s&3)==1) {
                float ux=(q.z-p.z)*.095f,uz=(p.x-q.x)*.095f;
                Pt a=P(m.x+ux,m.y-.35f,m.z+uz),b=P(n.x+ux,n.y-.49f,n.z+uz);
                tex(TROPICAL,32,0,32,32,a,b,P(q.x,q.y+.058f,q.z),
                    P(p.x,p.y+.058f,p.z),0xb9d777,0x63854c);
            }
        } else tex(14,s,9,31,11,p,q,n,m,shade(c,215),c);
        tex(14,s,11,31,21,m,n,r,l,c,shade(c,140));
    }
    if(glade) {
        unsigned leaf=seed(x,z);
        int u=32+leaf%17,turn=(leaf>>11)&3;
        tex(0,u,16,16,16,a[turn],a[(turn+1)&3],a[(turn+2)&3],a[(turn+3)&3],
            0xeff9d2,0xc9e6bf);
        leafy=leaf%4==0;
    } else tex(14,(x^z)&31,9,31,22,a[0],a[1],a[2],a[3],0xb0c9ea,0xe4e4ef);
    if(leafy) {
        float top=(a[0].y+a[1].y+a[2].y+a[3].y)*.25f;
        tex(TROPICAL,32,0,32,32,P(x-.093f,top+1.064f,z+1.428f),P(x+2.12f,top+1.13f,z+.743f),
            P(x+2.033f,top-.408f,z+.743f),P(x+.097f,top-.401f,z+1.428f),0xefec9d,0x5a7861);
    }
}


// Isolated stone formations in the source are surrounded by solid wall
// tiles, with the northern rim blocked along the upper edge. A single
// outcrop closes the hollow centre and gives each face a weathered lip.
typedef struct {unsigned char x,z,w,d,h;} Outcrop;
static const Outcrop isolated_rocks[]={
    {180,128,12,8,33},    // Valencia
    {116,16,8,8,23},{128,16,8,8,26},  // behind Mikan Gym
    {88,36,8,8,28},{96,36,8,8,23},    // Ranch and Mikan
    {108,100,8,8,24},     // Thicket
    {124,82,8,6,21},{132,82,8,6,23},  // Cissy's house
};

static const Outcrop* outcrop(int x,int z) {
    int first=0,last=0;
    switch(field_district) {
        case DIST_VALENCIA:first=0;last=1;break;
        case DIST_MIKAN:first=1;last=5;break;
        case DIST_THICKET:first=5;last=8;break;
        default:return NULL;
    }
    for(int i=first;i<last;i++) {
        const Outcrop *r=isolated_rocks+i;
        if((unsigned)(x-r->x)<r->w && (unsigned)(z-r->z)<r->d)return r;
    }
    return NULL;
}

#pragma GCC push_options
#pragma GCC optimize ("Os")
static void basalt_boulder(float x,float z,float rx,float rz,float h,bool moss) {
    // Cut corners, exposed striations and shadow in the cracks. Vertices
    // at the foot extend under the ground so waves cannot reveal a join.
    static const int8_t xy[][2] = {
        {-9,-6},{-4,-10},{4,-10},{10,-7},{10,0},{9,8},{3,10},{-5,10},{-10,6},{-10,0}
    };
    enum { SIDES=sizeof(xy)/sizeof(xy[0]) };
    unsigned key=seed(x*9,z*9);
    float y=ground_y(x,z),peak=y+h;
    float shift=((int)((key>>8)&7)-3)*.052f;
    Pt foot[SIDES],ring[SIDES],edge[SIDES];
    for(int i=0;i<SIDES;i++) {
        unsigned n=seed(x*4+i,z*7);
        float a=xy[i][0]*rx*.1f,b=xy[i][1]*rz*.1f;
        float u=x+a,v=z+b;
        float low=ground_y(u,v);
        float r=.837f+.023f*(n&7),l=.476f+.028f*((n>>3)&7);
        foot[i]=P(u,fminf(y,low)-.58f,v);
        ring[i]=P(x+a*r,low+(peak-low)*(.187f+.041f*((n>>6)&7)),z+b*r);
        edge[i]=P(x+a*l+shift*rx,peak-h*(.149f+.038f*((n>>9)&7)),z+b*l);
    }
    Pt top=P(x+rx*shift,peak,z-rz*.092f);
    for(int i=0;i<SIDES;i++) {
        int j=(i+1)%SIDES;
        unsigned s=seed(x+i,z)&31;
        int sun=175+((s*5)&31)+((i>=4 && i<8)?36:0);
        Color side=shade(0xc5dbff,sun);
        Color crown=shade(0xd4e4ff,sun+12);
        tex(14,s,9,31,21,ring[i],ring[j],foot[j],foot[i],side,shade(side,139));
        tex(14,31-s,10,31,19,edge[i],edge[j],ring[j],ring[i],crown,shade(side,193));
        tex(14,s,12,21,16,top,top,edge[j],edge[i],0xd7deee,shade(crown,221));
        if(!moss || (s&3)==0)continue;
        Pt a=edge[i],b=edge[j];
        float w=.60f+.08f*(s&3);
        Pt d=P(a.x+(ring[i].x-a.x)*w,a.y+(ring[i].y-a.y)*w+.08f,a.z+(ring[i].z-a.z)*w);
        Pt c=P(b.x+(ring[j].x-b.x)*.4f,b.y+(ring[j].y-b.y)*.4f+.08f,b.z+(ring[j].z-b.z)*.4f);
        a.y+=.32f;b.y+=.308f;
        tex(TROPICAL,32,0,32,32,a,b,c,d,0xe7f47e,0x6b9948);
    }
}
static void basalt_cluster(const Outcrop *r) {
    float x=r->x+r->w*.5f,z=r->z+r->d*.5f;
    float w=r->w*.5f,d=r->d*.5f,h=r->h*.1f;
    basalt_boulder(x,z,w,d,h,true);
    int flip=seed(r->x,r->z)&1?1:-1;
    basalt_boulder(x+flip*w*.628f,z+d*.61f,w*.407f,d*.408f,h*.561f,false);
    if(r->w>=12)
        basalt_boulder(x-flip*w*.69f,z-d*.32f,w*.354f,d*.508f,h*.758f,true);
}
#pragma GCC pop_options

#pragma GCC push_options
#pragma GCC optimize ("Os")

static void rock_holds(int x,int z) {
    // Bed the backs of the grips in the actual rock slope. Vary the
    // broken rims, with a pale top and a dark seam under each lip.
    for(int i=0;i<6;i++) {
        unsigned s=seed(x+i,z);
        float u=x+(i&1?1.36f:.62f),v=z+.24f+i*.291f;
        float w=.224f+.010f*(s&7),t=.11f+.014f*((s>>4)&7);
        float y=ground_y(u,v)+.096f,front=v+t;
        float skew=.016f*(int)((s>>8)&7)-.056f;
        float foot=ground_y(u,front)-.11f;
        Pt a=P(u-w*1.18f,y+.034f,v-.16f),b=P(u+w,y-.026f,v-.16f);
        Pt c=P(u+w*.84f,y-.03f-skew,front),d=P(u-w*.78f,y-.052f+skew,front+.024f);
        Pt l=P(u-w*.68f,foot,front-.044f),r=P(u+w*.54f,foot,front-.018f);
        int q=s%13;
        tex(14,q,4,19,7,a,b,c,d,0xf4cc8e,0xfff8c4);
        tex(14,q,11,19,9,d,c,r,l,0xeaa16a,0x75402d);
        tex(14,q,10,7,9,a,d,l,P(a.x,foot,a.z),0xc98a55,0x885635);
        tex(14,q,10,7,9,c,b,P(b.x,foot,b.z),r,0xd7945a,0x805236);
    }
}

#pragma GCC pop_options

// Run the harbor border lengthwise down the gate path. The beds
// lower with the paving and overlap slightly across sector seams.
static void harbor_border(int x,int z) {
    float l=x+.21f,r=x+1.83f,b=z-.02f,f=z+2.02f;
    float y=ground_y(x+1,z+1)+.42f;
    Pt p[]={P(l,y,b),P(r,y,b),P(r,y,f),P(l,y,f)};
    yard_paint(p[0],p[1],p[2],p[3],0x465533,0x594235);
    for(int i=0;i<4;i++) {
        Pt a=p[i],d=p[(i+1)&3];
        tex(0,40,0,16,16,a,d,P(d.x,y-.79f,d.z),P(a.x,y-.79f,a.z),0xeaaa77,0x844b32);
    }
    float h=y+.76f+.043f*((z>>1)&3);
    int flower=z&2?0:16;
    tex(0,flower,16,16,16,P(r-.16f,h,f),P(r-.16f,h,b),
        P(r-.34f,y-.04f,b),P(r-.34f,y-.04f,f),0xffffff,0x8ccb6e);
    tex(0,flower,16,16,16,P(l+.14f,h,b),P(l+.14f,h,f),
        P(l+.38f,y-.04f,f),P(l+.38f,y-.04f,b),0xbef59e,0x89ba77);
    tex(0,flower,16,16,16,P(r-.13f,h-.13f,f),P(r-.13f,h-.13f,b),
        P(l+.13f,h-.18f,b),P(l+.13f,h-.18f,f),0xefeda9,0x88bc65);
}

static void town_block(int x,int z,int b) {
    // These solid cells carry the two actual cable pylons. Keep their
    // sockets clear of the default cliff geometry for wall quadrants.
    if(field_district==DIST_NAVEL &&
       ((x==168 && z==98) || (x==180 && z==74)))return;
    // On the harbor map these are the terraced beds behind the blue
    // cottage and beside the north gate. The same block numbers on
    // Route 59 belong to the coast. Keep the original collision outline.
    if(field_district==DIST_MORO && z>=shores[MORO].z) {
        if(b==0x76) {harbor_border(x,z);return;}
        if(b==0xeb || b==0x57 || b==0xba) {
            yard_flower(x,z,b,b==0xeb?!(z&2):!!(z&2));
            return;
        }
    }
    if(b==0x9b) {
        // Round off the junction of the two perpendicular one-way ledges.
        if((z&2)==0)basalt_boulder(x+1,z+2,1.04f,2.13f,.84f,true);
        return;
    }
    switch(yard_kind(b)) {
        case YARD_RAIL:yard_rail(x,z);break;
        case YARD_LOGS:
            for(int i=0;i<3;i++) {
                float u=.522f+i*.477f;
                yard_post(x+u,z+1,1.062f+.053f*(i&1),.22f,0xffda8a);
            }
            break;
        case YARD_WARES:yard_vendor(x,z,b);break;
        case YARD_CRATE:case YARD_BARREL:market_goods(x,z,b,yard_kind(b)==YARD_BARREL);break;
        case YARD_TUB:case YARD_HEDGE:yard_flower(x,z,b,yard_kind(b)==YARD_HEDGE);break;
        case YARD_BEAM:yard_landing(x,z);break;
        case YARD_ROCK:case YARD_GRANITE:yard_rock(x,z,b==0x61);break;
        case YARD_LEDGE:yard_scarp(x,z,b);break;
    }
}
