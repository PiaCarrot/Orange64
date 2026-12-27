// Northern interiors. The greenhouse and academy use existing lab fittings.
// The workshop, Curio Shop and maniac share wood trim with the radio bank.
static void millsweet_scope(float u) {
    // A bench microscope between the data terminals. A tilted
    // eyepiece, brass focus knob and black slide table.
    fitted(u,.785f,.911f,1.123f,.812f,.124f,.159f,0x415972);
    cuboid(u+.325f,.685f,.995f,.205f,.239f,.939f,0x7796aa);
    fitted(u-.103f,.84f,1.249f,.783f,.557f,.098f,.059f,0x22354b);
    cuboid(u-.133f,.933f,1.351f,.355f,.13f,.043f,0x80edea);
    cuboid(u+.083f,.695f,1.805f,.638f,.261f,.238f,0xd6e9ef);
    float x=room_x(u-.23f),z=room_z(.812f);
    for(int j=0;j<6;j++) {
        int a=(j*4+1)/3,b=(((j+1)*4+1)/3)&7;
        gradient(P(x+dx[a]*.176f+.244f,2.252f,z+dz[a]*.176f),
                 P(x+dx[b]*.176f+.244f,2.252f,z+dz[b]*.176f),
                 P(x+dx[b]*.149f,1.572f,z+dz[b]*.149f),
                 P(x+dx[a]*.149f,1.572f,z+dz[a]*.149f),
                 j<3?0xf6f5e7:0x829cab,0x467394);
    }
    crock(u-.029f,.812f,2.206f,.186f,.137f,1,1,0x183048,0x293c56);
    crock(u-.232f,.812f,1.435f,.119f,.169f,.647f,1,0x2a3b57,0x567891);
    gem(room_x(u+.324f),1.796f,room_z(.872f),.193f,.214f,.158f,0xf6ad4c);
    lab_reagent(u-.739f,.586f,.916f,.536f,0x47a5bc);
}

static void millsweet_lab(const Adventure *a,float time) {
    island_shell(ROOM_MILLSWEET_LAB,IT_LAB_FLOOR,IT_RESEARCH_WALL,0,0,12,10,0x4d7e9d);
    for(int j=0;j<5;j++) {
        cuboid(.52f+2*j,.695f,2.53f,1.551f,.364f,.106f,0x577891);
        cuboid(.52f+2*j,.833f,2.585f,1.417f,.159f,.073f,0xbbffff);
    }
    for(int i=0;i<5;i++) {
        float u=.5f+i*2;
        if(!room_visible(u,.555f,1.219f,2.42f))continue;
        if(i==2 || i==3) {
            lab_case(u,1.421f,false);
        } else {
            lab_counter(u,.55f,1.949f,1.794f,.906f,2,0x3b7387);
            if(i==1)millsweet_scope(u);
            else lab_computer(u,1.399f,.914f,true,i?0x81efba:0xffc86d);
        }
    }
    if(room_visible(10.5f,1.548f,1.425f,2.58f)) {
        // The light on the incubator tracks the Magikarp's pattern family.
        static const Color sample[]={0xf49343,0xff8db5,0xb9bacc,0xba7ac5,0xffc16b,
                                     0xb77a57,0xce6540,0x42434e,0x588df2,0xa285ff};
        unsigned form=a->north.tank[PM_FORM]&PARTY_FORM_MASK;
        int index=form<9?0:form<24?1+(form-9)/3:6+(form-24)/2;
        sample_tank(10.5f,1.548f,time,false,(a->story.props&(1u<<4))?sample[index%10]:0x384968);
    }
    for(int i=0;i<2;i++) {
        float bench=.5f+i*10;
        if(room_visible(bench,4.5f,.859f,2.212f)) {
            lab_counter(bench,4.5f,1.94f,1.91f,.995f,2,0x4a789d);
            float pad=bench+(i?.404f:-.404f);
            cuboid(pad,4.688f,.998f,.746f,.964f,.049f,0x446587);
            top_tile(IT_NOTES,pad,4.688f,1.064f,.651f,.827f,0xffffff);
            lab_reagent(bench,3.908f,.997f,.568f,0xeb986b);
            lab_reagent(bench+.431f,3.994f,.997f,.476f,0x6fcdc6);
            island_ledger(bench+(i?-.428f:.428f),4.765f,1.008f);
        }
        lab_bed(i?9:2,4.5f,.706f);
        float mid=i?9.5f:1.5f;
        if(!room_visible(mid,8.6f,.538f,3.36f))continue;
        cuboid(mid,8.5f,.014f,3.974f,1.981f,.358f,0x407fb1);
        for(int j=-1;j<=1;j+=2) {
            cuboid(mid+j*1.872f,8.46f,.371f,.242f,1.975f,.163f,0xb1d2e1);
            top_tile(IT_POOL_WATER,mid+j*.87f,8.589f,.391f,1.767f,1.756f,0x65a2ff);
            top_tile(IT_WATER_A+((int)(time*3+i+j+4)&3),mid+j*.87f,8.589f,.414f,1.773f,1.759f,0x7fdfff);
        }
        cuboid(mid,7.656f,.371f,3.514f,.29f,.159f,0xd3e8f1);
        cuboid(mid,9.483f,.214f,3.934f,.108f,.082f,0x98feff);
    }
    top_tile(IT_LAB_RUG,5.5f,9,.031f,2,.989f,0xffffff);
}
// The window in the source fire tile sits just over halfway up. Project
// the brick arch out from its edge, with a warm return down to the grate.
static void kiln_mouth(float x,Color hot) {
    float u=room_x(x),v=room_z(4.126f);
    fitted(x,3.954f,.238f,1.647f,.367f,1.341f,.086f,0x8d4931);
    // Crop out the square brickwork. Only fire and dark mortar should
    // be visible between the inner edges of the raised voussoirs.
    IndoorTexture art=indoor_tex[IT_GL_FIRE];
    float screen=room_z(4.159f);
    tex(INDOOR_BASE+art.page,art.u+4,art.v+5,24,24,
        P(u-.782f,1.604f,screen),P(u+.782f,1.604f,screen),
        P(u+.782f,.333f,screen),P(u-.782f,.333f,screen),hot,hot);
    static const int8_t arc[]={100,92,71,38,0,-38,-71,-92,-100};
    float center=.968f;
    if(count+36>BATCH)submit();
    int k=count;
    for(int i=0;i<9;i++) {
        float a=arc[i]*.01f,b=arc[i>4?i-4:4-i]*.01f;
        float h=center+b*.999f;
        vertex(P(u+a*1.085f,h,v-.215f),0x6b3835);
        vertex(P(u+a*1.085f,h,v+.214f),i&1?0x985039:0xdf955d);
        vertex(P(u+a*.714f,center+b*.634f,v+.221f),0xffc581);
        vertex(P(u+a*.628f,center+b*.495f,v+.059f),shade(hot,203));
        if(i)for(int j=0;j<3;j++) {
            int e=k+i*4+j;
            face(e-4,e,e+1);face(e-4,e+1,e-3);
        }
    }
    for(int j=0;j<8;j++) {
        float a=arc[j]*.01f,b=arc[j>4?j-4:4-j]*.01f;
        float r=arc[j+1]*.01f,t=arc[j>3?j-3:3-j]*.01f;
        float m=(a+r)*.5f,n=(b+t)*.5f;
        float l=u+m*.713f,q=u+m*1.082f,y=center+n*.635f,h=center+n*.995f;
        float side=v+.244f;
        quad(P(l-.017f*n,y+.016f*m,side),P(q-.023f*n,h+.023f*m,side),
             P(q+.023f*n,h-.023f*m,side),P(l+.017f*n,y-.016f*m,side),0x8f4b32);
    }
    for(int s=-1;s<=1;s+=2) {
        float a=x+s*.697f;
        fitted(a,4.114f,.265f,.302f,.367f,.719f,.046f,0xa04f33);
        fitted(a,4.117f,.901f,.336f,.409f,.127f,.039f,0xffab57);
        cuboid(x+s*.532f,4.211f,.363f,.063f,.101f,.586f,shade(hot,221));
    }
    fitted(x,4.271f,.209f,1.875f,.422f,.151f,.119f,0x673c31);
    float front=room_z(4.453f);
    gradient(P(u-.723f,.375f,v+.09f),P(u+.723f,.375f,v+.09f),
             P(u+.927f,.375f,front),P(u-.927f,.375f,front),hot,0xbd5b2a);
    for(int j=-2;j<=2;j++)
        cuboid(x+j*.178f,4.26f,.339f,.04f,.049f,.262f,0x542d2b);
    cuboid(x,4.259f,.519f,.871f,.075f,.069f,0xac5530);
}

// The dome turns in a series of courses before narrowing to a copper
// flue. Both metals pick up a little of the glow from the fire door.
static void kiln_stack(float x,Color hot) {
    static const struct {float y,r;Color tone;} profile[]={
        {1.626f,2.258f,0x683736},{1.794f,2.302f,0x92432c},
        {1.849f,2.281f,0xf4a258},{1.888f,2.126f,0x953f2f},
        {2.249f,1.831f,0xcc7346},{2.557f,1.222f,0xf1a05d},
        {2.691f,.658f,0xd8895c}
    };
    float u=room_x(x),v=room_z(2.953f);
    if(count+56>BATCH)submit();
    int k=count;
    for(int j=0;j<7;j++)for(int i=0;i<8;i++) {
        float r=profile[j].r;
        Color c=shade(profile[j].tone,211-42*dx[i]);
        if(i==2 && j==1)c=color_mix(c,hot,71);
        vertex(P(u+dx[i]*r,profile[j].y,v+dz[i]*r*.723f),c);
        if(j) {
            int a=k+j*8+i,b=k+j*8+((i+1)&7);
            face(a-8,b-8,b);face(a-8,b,a);
        }
    }
    fitted(x,2.953f,2.543f,1.225f,1.054f,.234f,.314f,0x5f3632);
    fitted(x,2.953f,2.742f,1.138f,1.007f,.138f,.29f,0xef9751);
    fitted(x,2.953f,2.842f,.929f,.856f,1.259f,.239f,0xa85237);
    front_tile(IT_GL_COPPER,x,3.394f,2.863f,.468f,1.221f,0xffda96);
    for(int j=0;j<2;j++)
        fitted(x,2.953f,3.432f+.605f*j,.994f,.903f,.117f,.243f,0x533840);
    fitted(x,2.953f,4.138f,.787f,.716f,.035f,.188f,0x271e29);
}

static void workshop_kiln(float x,float time) {
    Color hot=color_mix(0xff974f,0xfffcca,(int)(135+72*sinf(time*7)+40*sinf(time*22)));
    fitted(x,3.118f,0,4.286f,2.632f,.157f,.506f,0x473740);
    fitted(x,3.118f,.127f,4.342f,2.68f,.136f,.568f,0x8c6870);
    float u=room_x(x);
    fitted(x,2.953f,.218f,3.359f,2.178f,1.472f,.797f,0x945242);
    fitted(x,2.953f,.243f,3.48f,2.283f,.231f,.849f,0x583844);
    for(int s=-1;s<=1;s+=2) {
        float a=u+s*2.169f,b=u+s*1.115f;
        IndoorTexture t=indoor_tex[IT_GL_BRICK];
        tex(INDOOR_BASE+t.page,t.u,t.v,t.w,15,
            P(a,1.681f,room_z(3.27f)),P(b,1.681f,room_z(4.057f)),
            P(b,.457f,room_z(4.057f)),P(a,.457f,room_z(3.27f)),
            0xffdbb3,0x995647);
    }
    kiln_stack(x,hot);
    kiln_mouth(x,hot);
    // Upright blowpipes pass through the two oak jaws of a steel stand.
    float rack=x+2.63f;
    fitted(rack,3.59f,0,1.097f,1.133f,.154f,.133f,0x543640);
    for(int s=-1;s<=1;s+=2)
        cuboid(rack+.437f*s,3.62f,.103f,.109f,.28f,.963f,0x814c31);
    for(int j=0;j<2;j++)
        fitted(rack,3.62f,.203f+.71f*j,1.079f,.334f,.156f,.067f,0xcb7947);
    for(int j=-1;j<=1;j++) {
        float a=rack+.242f*j;
        float h=j==1?1.193f:j==0?1.818f:1.553f;
        cuboid(a,3.62f,.09f,.064f,.071f,h,0x52667a);
        crock(a,3.62f,h-.074f,.092f,.249f,.638f,.919f,0xf5b050,0x2d2936);
    }
}

// Cut faces alternate between a deep edge, a reflected strip of sky and
// the colour of the glass. No transparency pass or sorting is needed.
static void cut_glass(float x,float z,float y,Color hue) {
    if(count+56>BATCH)submit();
    float u=room_x(x),v=room_z(z);
    for(int i=0;i<8;i++) {
        int k=count,j=(i+1)&7;
        float a=dx[i],b=dz[i],c=dx[j],d=dz[j];
        Color rim=shade(hue,i&1?125:186);
        Color shine=color_mix(hue,0xfffbd4,i&1?84:169);
        vertex(P(u+.134f*a,y,v+.132f*b),rim);
        vertex(P(u+.134f*c,y,v+.132f*d),shade(rim,147));
        vertex(P(u+.309f*a,y+.226f,v+.271f*b),i&1?shine:hue);
        vertex(P(u+.309f*c,y+.226f,v+.271f*d),i&1?rim:shine);
        vertex(P(u+.224f*a,y+.394f,v+.215f*b),i==2?0xffffff:rim);
        vertex(P(u+.224f*c,y+.394f,v+.215f*d),i==2?0xbbffff:shine);
        vertex(P(u-.031f,y+.509f,v-.019f),i&1?0xfffbe5:shine);
        face(k,k+1,k+2);face(k+2,k+1,k+3);
        face(k+2,k+3,k+4);face(k+4,k+3,k+5);
        face(k+4,k+5,k+6);
    }
}

static void glass_trophy(int x,float z,Color tone) {
    crock(x,z,.918f,.263f,.143f,.931f,.772f,0xac5633,0xf9b544);
    cut_glass(x,z,1.053f,tone);
}

static void glass_bench(float x,float z) {
    if(!room_visible(x,z,.68f,1.73f))return;
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*.709f;
        fitted(u,z,0,.217f,.818f,.13f,.061f,0x6e3727);
        cuboid(u,z,.112f,.144f,.58f,.632f,0x98512d);
    }
    cuboid(x,z,.238f,1.452f,.146f,.125f,0x713c2a);
    cuboid(x,z,.553f,1.721f,.769f,.223f,0x834027);
    drawer_face(x,z+.386f,.577f,1.343f,.157f,0xc37337);
    fitted(x,z,.756f,1.924f,.905f,.143f,.051f,0xe8994a);
    top_tile(IT_IS_KOA,x,z,.914f,1.819f,.891f,0xffe9c1);
}

static void glass_crucible(float x,float z,float time) {
    if(!room_visible(x,z,.53f,1.034f))return;
    island_spot(x,z,.545f,.413f,0x674344);
    crock(x,z,0,.426f,.26f,1.043f,.694f,0x523037,0x513134);
    crock(x,z,.201f,.448f,.535f,.676f,1.009f,0xb95c33,0xec5536);
    Color glow=color_mix(0xff6627,0xffcd41,(int)(135+73*sinf(time*7.03f)));
    if(count+33>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float a=dx[i],b=dz[i];
        vertex(P(room_x(x)+a*.51f,.677f,room_z(z)+b*.51f),0x663337);
        vertex(P(room_x(x)+a*.512f,.845f,room_z(z)+b*.512f),0xf3a65f);
        vertex(P(room_x(x)+a*.388f,.856f,room_z(z)+b*.388f),0xffdaa1);
        vertex(P(room_x(x)+a*.334f,.775f,room_z(z)+b*.334f),0xf04518);
    }
    vertex(P(room_x(x),.796f,room_z(z)),glow);
    for(int i=0;i<8;i++) {
        int a=k+4*i,b=k+4*((i+1)&7);
        for(int j=0;j<3;j++) {
            face(a+j,b+j,b+j+1);face(a+j,b+j+1,a+j+1);
        }
        face(a+3,b+3,k+32);
    }
    for(int i=-1;i<=1;i+=2)
        fitted(x+.378f*i,z,.58f,.201f,.276f,.146f,.068f,0x39303a);
}

static void glassblowers(const Story *s,float time) {
    int r=s->room;
    bool big=r==ROOM_MATEOS_HOUSE;
    int w=big?12:8;
    island_shell(r,IT_GL_STONE,IT_GL_BRICK,0,2,w,w-2,0x86482d);
    island_carpet((w-1)*.5f,w-1,true);
    if(room_visible(w/2,3.677f,2.057f,4.153f))workshop_kiln(w/2,time);
    int x=big?4:0,z=big?6:4;
    glass_crucible(x,z,time);
    for(int i=0;i<2;i++) {
        int u=i?w-1:0,f=big?(i?4:10):6;
        if(big || i) {
            if(!room_visible(u,f+.5f,.4f,1.479f))continue;
            crock(u,f,0,.431f,.673f,.83f,.91f,0xae693a,0x5f3535);
            crock(u,f+1,0,.446f,.741f,.87f,.85f,0x825342,0xc98351);
        }
    }
    if(big) {
        for(int j=4;j<=8;j+=2) {
            glass_bench(.5f,j);
            if(j!=4)glass_bench(10.5f,j);
        }
        for(int j=0;j<2;j++)glass_trophy(j,6,j?0x8bddea:0xaffeae);
        glass_trophy(11,8,0xffb6d6);
        cuboid(10.5f,10.5f,0,1.911f,1.884f,.143f,0x756789);
        top_tile(IT_IS_SKY_RUG,10.5f,10.5f,.17f,1.786f,1.792f,0xc4f4ff);
    } else {
        glass_bench(.5f,6);
        for(int j=0;j<2;j++) {
            if(r==ROOM_GLASSBLOWERS_HOUSE_1)room_pickup(s,2-j,j,6,.921f,BAG_NONE);
            else if(s->props&(1u<<(2-j)))glass_trophy(j,6,0xffd14f);
        }
    }
}
// Routed purple display furniture in town, aged cherry at the Route 55
// collectors' shop. The rear leg of the L tucks under the writing surface.
static void collector_counter(float x,float z,int bays,bool purple) {
    float w=bays-.047f;
    if(!room_visible(x,z,.633f,w*.65f+.96f))return;
    fitted(x,z,0,w-.217f,.781f,.156f,.113f,0x542e31);
    fitted(x,z,.133f,w-.122f,.845f,.633f,.114f,purple?0x50416e:0x97512f);
    fitted(x,z,.747f,w-.061f,.894f,.115f,.126f,0x864326);
    fitted(x,z,.843f,w,.932f,.068f,.138f,0xe5a350);
    fitted(x,z,.891f,w+.021f,.948f,.127f,.143f,0xffdf9c);
    for(int i=0;i<bays;i++) {
        float u=x+i-(bays-1)*.5f;
        float v=room_z(z+.447f);
        if(!room_visible(u,z+.352f,.463f,.952f))continue;
        Color c=purple?0x7757a7:0xc78043;
        float l=room_x(u-.396f),r=room_x(u+.396f);
        gradient(P(l,.685f,v),P(r,.685f,v),P(r,.212f,v),P(l,.212f,v),c,shade(c,157));
        wall(l+.059f,.607f,v+.018f,r-l-.118f,.027f,0xffc767);
    }
}
static void collector_case(float x) {
    if(!room_visible(x,.786f,1.23f,1.88f))return;
    fitted(x,.824f,0,.952f,1.202f,.154f,.063f,0x623232);
    cuboid(x,.81f,.134f,.958f,1.249f,2.113f,0x834028);
    panel_face(IT_IS_BOOKS,x,1.463f,.153f,.857f,2.083f);
    for(int i=0;i<2;i++)
        cuboid(x,1.459f,.835f+i*.673f,.945f,.127f,.069f,0xe0994b);
    fitted(x,.871f,2.215f,.989f,1.379f,.133f,.064f,0xd78b47);
    top_tile(IT_IS_KOA,x,.884f,2.364f,.859f,1.252f,0xda9564);
}

// Preserve the floor model's pillow clearance and the two source
// interaction tiles. The quilt folds down over the end of the mattress.
static void curio_bed(void) {
    if(!room_visible(9,8.5f,.49f,1.856f))return;
    for(int i=-1;i<=1;i+=2)
        fitted(9,8.5f+.766f*i,0,.886f,.188f,.331f,.082f,0x884033);
    fitted(9,7.621f,.222f,.949f,.145f,.673f,.063f,0x873c28);
    fitted(9,7.62f,.867f,.989f,.198f,.114f,.088f,0xe29648);
    fitted(9,8.524f,.196f,.971f,1.803f,.154f,.116f,0xad6432);
    upholstery(9,8.529f,.339f,.903f,1.622f,.251f,0,0,0xffefc9);
    upholstery(9,7.941f,.527f,.787f,.459f,.195f,0,-.035f,0xfff6db);
    static const float ys[]={.575f,.634f,.638f,.615f,.444f};
    static const float zs[]={8.091f,8.414f,8.879f,9.246f,9.443f};
    IndoorTexture t=indoor_tex[IT_GL_QUILT];
    float u=room_x(8.543f),v=room_x(9.457f);
    for(int i=0;i<4;i++) {
        float a=room_z(zs[i]),b=room_z(zs[i+1]);
        tex(INDOOR_BASE+t.page,t.u,t.v+4*i,t.w,4,P(u,ys[i],a),P(v,ys[i],a),
            P(v,ys[i+1],b),P(u,ys[i+1],b),0xffffff,i==3?0xe59b6a:0xfff4cf);
        for(int s=0;s<2;s++) {
            float x=s?u:v;
            gradient(P(x,ys[i],a),P(x,ys[i+1],b),P(x,.408f,b),P(x,.408f,a),0xfad237,0xe68a22);
        }
    }
}

// A lacquered shop mascot sits in the one-cell gap between bookcases.
// All dimensions below use the same world units as the shelf heights.
static void doll_bead(Pt c,float w,float h,float d,Color glaze) {
    if(count+18>BATCH)submit();
    int k=count;
    vertex(P(c.x,c.y-h,c.z),shade(glaze,123));
    vertex(P(c.x,c.y+h,c.z),color_mix(glaze,0xfffce7,63));
    for(int i=0;i<8;i++) {
        int sun=210+34*dz[i]-23*dx[i];
        float x=w*dx[i],z=d*dz[i];
        vertex(P(c.x+x,c.y-h*.38f,c.z+z),shade(glaze,sun*7/8));
        vertex(P(c.x+x*.965f,c.y+h*.53f,c.z+z*.965f),shade(glaze,sun));
        int a=k+2+i*2,b=k+2+((i+1)&7)*2;
        face(k,a,b);
        face(a,b,b+1);face(a,b+1,a+1);
        face(k+1,a+1,b+1);
    }
}

static void lucky_cat(void) {
    if(!room_visible(8,1.049f,1.25f,1.61f))return;
    const Color ink=0x291d30,silk=0xe34c74,cream=0xffeba9,gold=0xffc632;
    float x=room_x(8),z=room_z(1.075f);
    fitted(8,1.024f,0,.956f,.892f,.163f,.121f,0x552232);
    fitted(8,1.024f,.157f,.942f,.871f,.061f,.11f,0xffc44c);
    fitted(8,1.024f,.214f,.955f,.893f,.096f,.120f,0xae2638);
    doll_bead(P(x,.39f,z),.544f,.158f,.451f,0xd03034);
    // Overlapping kimono lapels, obi, and long flowered sleeves.
    crock(8,1.074f,.415f,.324f,.698f,1.19f,.831f,0xd83c55,0xffedbf);
    crock(8,1.074f,.635f,.349f,.243f,1,1,0x492549,0xb62742);
    crock(8,1.074f,.721f,.361f,.049f,1,1,gold,0xac5d1e);
    for(int s=-1;s<=1;s+=2) {
        float a=x+s*.397f;
        doll_bead(P(a,.846f,z),.163f,.478f,.245f,silk);
        doll_bead(P(a,.659f,z+.226f),.129f,.132f,.039f,0xffbac3);
        doll_bead(P(a,.662f,z+.270f),.046f,.041f,.022f,gold);
        gradient(P(x+.117f*s,1.24f,z+.236f),P(x+.257f*s,1.18f,z+.188f),
                 P(x-.067f*s,.852f,z+.349f),P(x-.157f*s,.881f,z+.334f),0xffedf1,0xff9ba3);
        doll_bead(P(x+s*.179f,.517f,z+.290f),.127f,.086f,.103f,cream);
    }
    doll_bead(P(x,1.089f,z+.312f),.111f,.119f,.067f,gold);
    // A raised paw, the opposite paw on the sash.
    doll_bead(P(x-.489f,1.193f,z+.199f),.128f,.297f,.155f,0xfc98ab);
    doll_bead(P(x-.491f,1.453f,z+.235f),.119f,.142f,.123f,cream);
    doll_bead(P(x+.336f,.986f,z+.229f),.139f,.120f,.134f,cream);
    // The dark swept sides cradle the ears. A gold pin passes through
    // the high roll. Leave the oval coin clear of both side rolls.
    doll_bead(P(x,1.757f,z-.102f),.531f,.427f,.322f,ink);
    doll_bead(P(x,2.094f,z-.058f),.335f,.22f,.209f,ink);
    doll_bead(P(x,2.037f,z+.026f),.155f,.127f,.154f,0xcf3442);
    gradient(P(x-.425f,2.116f,z+.02f),P(x+.490f,2.223f,z+.093f),
             P(x+.485f,2.188f,z+.095f),P(x-.425f,2.089f,z+.022f),0xfce37c,0xd38531);
    doll_bead(P(x+.457f,2.193f,z+.092f),.092f,.089f,.099f,0xed2359);
    doll_bead(P(x,1.527f,z+.03f),.431f,.389f,.347f,cream);
    for(int s=-1;s<=1;s+=2) {
        float a=x+s*.412f;
        doll_bead(P(a,1.806f,z-.008f),.182f,.246f,.247f,ink);
        tri(P(x+s*.177f,1.753f,z+.245f),P(x+s*.412f,2.038f,z+.225f),
            P(x+s*.464f,1.589f,z+.232f),ink);
        tri(P(x+s*.232f,1.731f,z+.257f),P(x+s*.391f,1.935f,z+.238f),
            P(x+s*.414f,1.663f,z+.247f),0xf37976);
        // Closed, upturned eyes on the curved cheeks.
        gradient(P(x+s*.072f,1.517f,z+.369f),P(x+s*.162f,1.621f,z+.336f),
                 P(x+s*.162f,1.562f,z+.336f),P(x+s*.072f,1.493f,z+.368f),ink,ink);
        tri(P(x+s*.162f,1.621f,z+.336f),P(x+s*.268f,1.511f,z+.284f),
            P(x+s*.162f,1.555f,z+.336f),ink);
        doll_bead(P(x+s*.246f,1.44f,z+.285f),.075f,.048f,.025f,0xff907b);
        for(int i=-1;i<=1;i+=2)
            tri(P(x+s*.295f,1.483f,z+.261f),P(x+s*.584f,1.466f+i*.139f,z+.28f),
                P(x+s*.302f,1.426f,z+.256f),0x572e24);
    }
    tri(P(x-.098f,1.453f,z+.396f),P(x+.098f,1.453f,z+.396f),
        P(x,1.34f,z+.384f),0x862238);
    tri(P(x-.057f,1.411f,z+.397f),P(x+.057f,1.411f,z+.397f),
        P(x,1.34f,z+.389f),0xfa5c62);
    doll_bead(P(x,1.844f,z+.278f),.118f,.228f,.081f,0xb6691b);
    doll_bead(P(x,1.859f,z+.316f),.094f,.198f,.071f,gold);
    tri(P(x-.050f,1.937f,z+.385f),P(x-.020f,1.949f,z+.390f),
        P(x-.046f,1.821f,z+.386f),0xfff6c3);
}

static void curiosity_shop(const Adventure *a) {
    const Story *s=&a->story;
    int r=s->room;
    bool large=r==ROOM_CURIO_SHOP;
    int w=large?10:8;
    bool delivered=large && curio_purchased(a,9);
    int mat=large?(delivered?CURIO_SOLD:IT_GL_SPECKLE):IT_IS_PARQUET;
    island_shell(r,mat,IT_GL_PAPER,0,0,w,w,large?0x563246:0x803f29);
    island_carpet(w*.5f-(large?.5f:1.5f),w-1,false);
    fitted(w-5,2.56f,0,.786f,2.004f,.191f,.099f,0x54343a);
    fitted(w-5,2.56f,.172f,.875f,2.069f,.646f,.111f,large?0x674685:0xa8643a);
    fitted(w-5,2.56f,.793f,.925f,2.101f,.149f,.129f,0xe8aa60);
    collector_counter((w-5)*.5f,4,w-4,large);
    for(int i=0;i<w;i++) {
        if(large?i<6 || i==8:i>1 && i<6)continue;
        collector_case(i);
    }
    center_album(large?3.936f:2.021f,4,1.018f);
    if(!large) {
        // Both collectors stand here. Keep their approach tiles free.
        collector_counter(6.5f,5,2,false);
        for(int i=0;i<4;i++) {
            float x=i<2?i+.013f:i+4;
            float z=i<2?4:5;
            fitted(x,z,1.018f,.683f,.598f,.084f,.142f,0x3c334a);
            fitted(x,z,1.084f,.596f,.524f,.054f,.113f,0xeaa047);
            cut_glass(x,z,1.136f,(Color[]){0xff6c52,0x38bbff,0x46df98,0xb969fa}[i]);
        }
        return;
    }
    lucky_cat();
    fitted(2,-.422f,1.309f,2.137f,.197f,1.274f,.085f,0x784231);
    panel_face(IT_GL_LABEL,2,-.309f,1.395f,1.987f,1.098f);
    for(int i=0;i<2;i++)houseplant(i*4,1);
    for(int i=0;i<7;i++) {
        int x=(int[]){0,7,9,9,0,7,1}[i],z=(int[]){6,6,4,6,8,4,8}[i];
        if(!room_visible(x,z,.906f,1.823f))continue;
        fitted(x,z,0,.836f,.806f,.129f,.139f,0x5b3330);
        fitted(x,z,.112f,.929f,.904f,.364f,.144f,0x684775);
        fitted(x,z,.454f,.971f,.926f,.082f,.107f,0xf6ae55);
        fitted(x,z,.514f,.989f,.951f,.105f,.108f,0x8670b6);
        panel_face(IT_GL_LABEL,x,z+.473f,.209f,.327f,.174f);
        if(i>=5 || !(s->props&(1u<<(i+2))))continue;
        funky_appliance(i,x,z,.619f);
    }
    room_pickup(s,8,1,8,.623f,BAG_NONE);
    if(!delivered)curio_bed();
}

static void derelict_cottage(void) {
    // Rain and salt have faded the furniture. Leave an unbroken line of
    // sight between the displaced coffee tables and the north-east corner.
    island_shell(ROOM_ABANDONED_HOUSE,IT_IS_DUST,IT_IS_DERELICT,0,0,8,8,0x453d54);
    for(int side=0;side<2;side++) {
        float u=side?6.62f:.361f;
        panel_face(IT_IS_BROKEN_PANE,u,-.389f,1.194f,1.079f,1.467f);
        cuboid(u,-.297f,1.137f,1.215f,.174f,.108f,0xb2b3b6);
        if(side) {
            // Two weathered slats nailed over the eastern pane.
            float x=room_x(u),v=room_z(-.27f);
            for(int i=0;i<2;i++) {
                float t=1.372f+.614f*i;
                gradient(P(x-.777f,t,v),P(x+.78f,t+.261f,v),P(x+.78f,t+.454f,v),P(x-.777f,t+.19f,v),
                         0x613b3d,0x94624e);
            }
        }
    }
    fixture(IT_IS_DRESSER,0,1.49f,.927f,1.9f,1.741f,0x6a6878);
    island_carpet(2.5f,7,false);
    houseplant(0,6.43f);
    island_seat(5,3,0x878888);
    island_seat(3,4,0xb9a494);
    for(int i=0;i<2;i++) {
        float u=2.5f+2*i;
        island_bench(u,u,1.881f,1.865f);
        float x=room_x(u-.924f),z=room_z(u+.916f);
        tri(P(x,.934f,z),P(x+.718f,.934f,z),P(x,.934f,z-.502f),0xc5c0bf);
        for(int j=0;j<4;j++) {
            float h=room_x(1.04f+2*j+i*.29f),f=room_z(1.82f+i*3.29f+j*.144f);
            tri(P(h,.015f,f),P(h+.154f,.015f,f-.042f),P(h+.031f,.015f,f+.124f),0x655668);
        }
    }
    cuboid(7,7,0,.552f,.518f,.483f,0x916753);
    cuboid(6.724f,7,0,.169f,.646f,.594f,0xc68968);
    cuboid(6.643f,7,.07f,.092f,.419f,.402f,0x462929);
    for(int i=-1;i<=1;i++)
        gem(room_x(6.261f+i*.228f),.024f,room_z(7+i*.171f),.623f,.437f,.315f,i?0x5f8369:0x73985b);
}
// The cut master's, the book collector's and Pinkan's rooms share the
// cottages' dining plan, with a few signs of their owners' occupations.
static void cottage_hobbies(int room) {
    if(room==ROOM_PINKAN_HOUSE) {
        island_berries(3.5f,3.5f,.931f);
        indoor_flowers(2,1,1.173f,0xff7389);
    } else if(room==ROOM_CUT_MASTER_HOUSE) {
        top_tile(IT_IS_KOA,3.496f,3.521f,.927f,1.241f,.782f,0xdaa66e);
        for(int i=0;i<3;i++) {
            cuboid(3.521f,3.318f+i*.16f,.951f,.903f,.111f,.11f,0x87552c);
            cuboid(3.941f,3.318f+i*.16f,.951f,.141f,.117f,.119f,0xffdb9e);
        }
    } else if(room==ROOM_MANDARIN_HOUSE) {
        pottery(3.21f,3.866f,.931f,0x5db9b2);
        indoor_flowers(3.697f,3.338f,.931f,0xf9ce52);
    } else if(room==ROOM_SUNBURST_HOUSE) {
        for(int j=0;j<2;j++)glass_trophy(3+j,3.467f,j?0x8750e4:0x80dbe1);
    } else if(room==ROOM_MAGIKARP_HOUSE || room==ROOM_NAME_RATER_HOUSE) {
        island_ledger(3.571f,3.52f,.938f);
        pottery(2.943f,3.771f,.931f,0x479dc1);
        if(room==ROOM_MAGIKARP_HOUSE)panel_face(IT_IS_RODS,1,.562f,1.615f,1.426f,.899f);
        else indoor_flowers(2,1,1.041f,0xffb650);
    }
}
