// The terminal, dispatch office, curved airship shed and service wing
// share a single contiguous foundation. The door threshold is at Z=0.
#define AIR_PANE UVS(0,0,64,12)
#define AIR_PANEL UVS(28,12,12,10)
#define AIR_VENT UVS(0,12,28,10)
static void air_side(int material,UV uv,float x,float z0,float z1,float base,float top,Ink hi,Ink lo) {
    quad(material,uv,P(x,top,z0),P(x,top,z1),P(x,base,z1),P(x,base,z0),hi,lo);
}

static void terminal(void) {
    // Three long ribbons of blue windows separated by pale floor bands.
    for(int level=0;level<3;level++) {
        float y=level*1.57f,l=y+.43f,h=y+1.24f;
        for(int j=0;j<2;j++) {
            float z=j?-8:0;
            face(HANGAR_TRIM,AIR_PANEL,0,y,9,l,z,0xfffdfa,0xd6ddea);
            face(HANGAR_TRIM,AIR_PANEL,0,h,9,y+1.57f,z,0xdedff2,0xfcfdff);
            for(int k=0;k<2;k++) {
                float a=k*4.28f+.33f;
                face(HANGAR_GLASS,AIR_PANE,a,l,a+4.06f,h,z,0xb7d2e4,0xfffefa);
            }
            band(0,l,.33f,h,z,0xb6bed8,0xe5ecfc);
            band(4.39f,l,4.61f,h,z,0xb6bed8,0xe5ecfc);
            band(8.67f,l,9,h,z,0xb6bed8,0xe5ecfc);
        }
        air_side(HANGAR_TRIM,AIR_PANEL,0,-8,0,y,l,0xc6cce2,0x9baac6);
        air_side(HANGAR_TRIM,AIR_PANEL,0,-8,0,h,y+1.57f,0xacb7ce,0xcbd6f2);
        air_side(HANGAR_GLASS,AIR_PANE,0,-7.6f,-.4f,l,h,0x7689a8,0xb5d3e7);
        air_side(SOLID,WHOLE,0,-.4f,0,l,h,0x94a4c3,0xc0cfe6);
        air_side(SOLID,WHOLE,0,-8,-7.6f,l,h,0x94a4c3,0xc0cfe6);
    }
    strip(0,9,0,-8,-.18f,0,0x92a3bf,0x414f75);
    terrace(0,9,0,-8,4.86f);
    // A roof hatch and two louvered housings.
    for(int i=0;i<2;i++) {
        float x=1.08f+3.67f*i,z=-1.7f-2.18f*i;
        strip(x,x+2.51f,z,-1.48f+z,4.86f,5.24f,0xe6ebf0,0x808db1);
        ledge(x,x+2.51f,z,z-1.48f,5.24f,0xfff9ee);
        face(HANGAR_TRIM,AIR_VENT,x+.19f,4.91f,x+2.32f,5.19f,z+.042f,0xe3e9fa,0xb0b9cf);
    }
    // Set the glazed entrance inside the gap in the front wall.
    band(9,-.16f,9.4f,2.72f,0,0x8c9cbd,0xe7eced);
    band(11.6f,-.16f,12,2.72f,0,0x8c9cbd,0xe7eced);
    for(int i=0;i<2;i++) {
        float a=i?11.6f:9.4f;
        air_side(SOLID,WHOLE,a,-.4f,0,0,2.72f,0x363b5a,0x839abe);
    }
    face(IVY_BLUE,UVS(0,0,24,32),9.4f,.09f,11.6f,2.72f,-.4f,0x788095,0xfefefe);
    beam(9.27f,11.73f,-.17f,.26f,-.4f,.82f,0xe9ecf0,0x8896af,0x576483);
    beam(8.89f,12.11f,2.72f,.16f,0,.83f,0xe9eff9,0x6883aa,0x223c61);
    ledge(9.4f,11.6f,.82f,-.4f,2.72f,0x41486a);
    face(HANGAR_TRIM,UVS(0,22,64,10),9,2.88f,12,3.54f,0,0xffffff,0xedf4ff);
    face(HANGAR_GLASS,AIR_PANE,9,3.54f,12,4.45f,0,0x7f92aa,0xffffff);
    band(9,4.45f,12,4.74f,0,0xd8deec,0xb7bed0);
    band(9,-.18f,12,4.74f,-8,0xbac6d5,0x7785a4);
    ledge(9,12,0,-8,4.74f,0xe0e5f3);
    // Raised lookout with a blue wraparound windscreen.
    strip(9.24f,11.72f,-1.2f,-4.24f,4.74f,5.28f,0xe7eaf1,0x8a96b2);
    for(int j=0;j<2;j++) {
        face(HANGAR_GLASS,UVS(0,0,40,12),9.24f,5.28f,11.72f,6.21f,j?-4.24f:-1.2f,0x7f95ad,0xffffff);
        air_side(HANGAR_GLASS,UVS(0,0,48,12),j?9.24f:11.72f,-4.24f,-1.2f,5.28f,6.21f,0x7a89a4,0xcacee8);
    }
    terrace(9.04f,11.92f,-1.05f,-4.39f,6.36f);
}

static void airship_bay(void) {
    // A barrel vault with a raised lip at each end. Each band runs the
    // length of the shed, so the corrugations meet across the curve.
    const float e=4.26f;
    V outer[11],inner[11];
    Ink shade[11]={0x9a5a72,0xb47b76,0xd09687,0xeeb593,0xffdaa9,0xfff6d7,
                   0xfffeed,0xffeaca,0xffc6a1,0xe89a79,0xb76d68};
    for(int i=0;i<=10;i++) {
        float a=i*.314159265f,c=cosf(a),s=sinf(a);
        outer[i]=P(15.5f-3.65f*c,e+2.44f*s,.23f);
        inner[i]=P(15.5f-3.5f*c,e+2.18f*s,0);
    }
    for(int i=0;i<10;i++) {
        V a=outer[i],b=outer[i+1],c=b,d=a;c.z=d.z=-8.23f;
        int y=(i*31+5)/10,t=((i+1)*31+5)/10;
        quad(HANGAR_ROOF,UVS(0,y,64,t-y+1),a,d,c,b,shade[i],shade[i+1]);
        for(int j=0;j<2;j++) {
            V p=inner[i],q=inner[i+1],r=j?d:a,s=j?c:b;
            p.z=q.z=j?-8:0;
            color(r,s,q,p,j?0xb3533b:0xff9659,0x853932);
            color(p,q,P(q.x,e,q.z),P(p.x,e,p.z),j?0x818aa5:0xc1cbe0,j?0xb7bcce:0xfff8e7);
        }
    }
    band(12,-.18f,19,e,-8,0xc3cbd8,0x7788a2);
    const float a=12.42f,b=18.58f;
    for(int j=0;j<2;j++) {
        float x=j?b:a;
        band(j?b:12,-.18f,j?19:a,e,0,0xc0c7dd,0x72839e);
        air_side(SOLID,WHOLE,x,-.26f,0,0,4,0x253650,0x8294b1);
    }
    face(HANGAR_DOORS,WHOLE,a,0,b,4,-.26f,0xc5ccdf,0xfffcec);
    band(a,4,b,e,0,0x94a5bf,0x405676);
    ledge(a,b,0,-.26f,4,0x293755);
    ledge(a,b,.26f,-.26f,.03f,0x92939d);
    air_side(HANGAR_TRIM,AIR_PANEL,19,-8,0,2.83f,e,0xa8a4bc,0x8798b1);
    air_side(HANGAR_TRIM,AIR_PANEL,19,-1,0,-.15f,2.83f,0xa5afc6,0x8192ad);
    // Low, set-back utility bay at the east end.
    face(HANGAR_TRIM,UVS(40,12,24,10),19,-.16f,22,2.75f,-1,0xc8d3e3,0xf3f4e9);
    face(HANGAR_TRIM,AIR_PANEL,19,-.16f,22,2.75f,-8,0x9cb1ca,0x74829e);
    air_side(HANGAR_TRIM,AIR_PANEL,22,-8,-1,-.16f,2.75f,0xbdcbe2,0x91a0ba);
    terrace(19,22,-1,-8,2.89f);
}

static void blimp_hangar(void) {
    side=ALL;
    terminal();
    airship_bay();
}
#undef AIR_PANE
#undef AIR_PANEL
#undef AIR_VENT
