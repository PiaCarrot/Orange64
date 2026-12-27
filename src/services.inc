// Community spaces share one CI4 page set. Rounded counters, cushions and
// tank covers use a clipped rectangle. The two rims share 16 vertices.
static void fitted(float x,float z,float y,float w,float d,float h,float cut,Color color) {
    float l=room_x(x-w*.5f),r=l+w*CELL,b=room_z(z-d*.5f),f=b+d*CELL;
    float c=cut*CELL;
    const float u[]={l+c,r-c,r,r,r-c,l+c,l,l};
    const float v[]={b,b,b+c,f-c,f,f,f-c,b+c};
    static const uint8_t light[]={203,237,234,221,252,255,229,212};
    if(count+16>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        vertex(P(u[i],y+h,v[i]),shade(color,light[i]));
        vertex(P(u[i],y,v[i]),shade(color,light[i]*5/8));
    }
    for(int i=1;i<7;i++)face(k,k+i*2,k+2+i*2);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        if((v[j]-v[i])*(eye_x-u[i])<(u[j]-u[i])*(eye_z-v[i]))continue;
        int a=k+2*i,b=k+2*j;
        face(a,b,b+1);face(a,b+1,a+1);
    }
}

// Sit under the wall art, leaving the conversation lens room to look
// across the couch. The wall facing away from the camera is cut away.
static void side_print(int side,int mat,float z,float y,float w,float h) {
    float edge=side<0?-.5f:9.5f;
    if(side*(eye_x-room_x(edge))>=0 || !room_visible(edge,z,y+h*.5f,w))return;
    float x=room_x(edge-.129f*side);
    float b=room_z(z-side*w*.5f),f=room_z(z+side*w*.5f);
    cuboid(edge-.048f*side,z,y-.079f,.111f,w+.144f,h+.158f,0x684946);
    room_surface(mat,P(x,y+h,b),P(x,y+h,f),P(x,y,f),P(x,y,b),0xfffffb,0xfff2c1);
}

// Soft padding rolls over the seam. The lower and upper rings pull in,
// with the top shifted toward the rear for a gently reclining backrest.
static void upholstery(float x,float z,float y,float w,float d,float h,
                       float lean_x,float lean_z,Color cloth) {
    static const int8_t rim[][2]={{-6,-10},{6,-10},{10,-6},{10,6},{6,10},{-6,10},{-10,6},{-10,-6}};
    static const uint8_t sun[]={185,161,173,212,228,245,224,204};
    float u=room_x(x),v=room_z(z);
    lean_x*=CELL;lean_z*=CELL;
    float ex=u-eye_x,ez=v-eye_z;
    bool far=cam_dist>=9 || ex*ex+ez*ez>42;
    if(count+25>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float a=rim[i][0]*w*CELL*.05f,b=rim[i][1]*d*CELL*.05f;
        vertex(P(u+.85f*a,y,v+.85f*b),shade(cloth,sun[i]*5/9));
        if(!far)vertex(P(u+a+lean_x*.56f,y+h*.56f,v+b+lean_z*.56f),shade(cloth,sun[i]));
        vertex(P(u+.84f*a+lean_x,y+h*.89f,v+.84f*b+lean_z),color_mix(cloth,0xffedd3,56));
    }
    vertex(P(u+lean_x,y+h,v+lean_z),color_mix(cloth,0xfff1d1,96));
    for(int i=0;i<8;i++) {
        if(far) {
            int j=(i+1)&7,a=k+i*2,b=k+j*2;
            if((rim[j][1]-rim[i][1])*d*ex<=(rim[j][0]-rim[i][0])*w*ez) {
                face(a,b,b+1);face(a,b+1,a+1);
            }
            face(a+1,b+1,k+16);
            continue;
        }
        int a=k+3*i,b=k+3*((i+1)&7);
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+2,b+2,k+24);
    }
}

static void center_sofa(void) {
    if(!room_visible(0,6.5f,.6f,1.83f))return;
    // Keep the original facing, knee clearance and .442 seat height.
    island_spot(-.073f,6.5f,.51f,1.237f,0x98534e);
    fitted(-.105f,6.5f,0,.648f,1.811f,.162f,.093f,0x663433);
    fitted(-.106f,6.5f,.148f,.735f,1.941f,.149f,.111f,0xa53648);
    fitted(-.393f,6.5f,.205f,.174f,1.913f,.694f,.082f,0xb53848);
    for(int sign=-1;sign<=1;sign+=2) {
        float z=6.5f+sign*.443f;
        upholstery(-.047f,z,.258f,.499f,.907f,.184f,0,0,0xec6356);
        upholstery(-.261f,z,.377f,.218f,.895f,.558f,-.069f,0,0xdb4e4a);
        float end=6.5f+sign*.91f;
        fitted(-.098f,end,.193f,.663f,.139f,.307f,.058f,0xa83343);
        upholstery(-.098f,end,.465f,.715f,.182f,.19f,0,0,0xef7561);
        if(cam_dist<9) {
            // Recessed upholstery buttons, clear of either pose.
            for(int i=-1;i<=1;i+=2) {
                float u=room_x(-.178f),v=room_z(z+i*.183f);
                quad(P(u,.705f,v),P(u,.668f,v+.043f),
                     P(u,.633f,v),P(u,.668f,v-.043f),0xb2363c);
            }
        }
    }
}

static void lounge_seat(float x,float z,bool side,Color color) {
    if(!room_visible(x,z,.45f,1.08f))return;
    float w=side?.462f:.698f,d=side?.698f:.462f;
    island_spot(x,z,w*.793f,d*.793f,0x99584d);
    fitted(x,z,0,w-.094f,d-.094f,.132f,.084f,0x653839);
    fitted(x,z,.114f,w,d,.162f,.095f,0xab6547);
    upholstery(x,z,.246f,w+.039f,d+.039f,.204f,0,0,color);
    if(side)upholstery(x-.256f,z,.204f,.154f,.659f,.558f,-.049f,0,color);
    else upholstery(x,z-.256f,.204f,.659f,.154f,.558f,0,-.049f,color);
}

// A room is normally a cutaway. When the shot looks along the settee
// from inside, the entrance wall is behind the actual seated pair.
static void center_return(void) {
    if(sn<.8f || eye_z>=room_z(7.494f) || focus_z<room_z(5.1f) || focus_x>room_x(1.5f))return;
    for(int x=0;x<5;x++) {
        if(x==2 || x==3)continue;
        panel_face(IT_IS_CLINIC_WALL,x,7.5f,0,1,3.9f);
    }
    panel_face(IT_IS_LINK_DOOR,2.5f,7.5f,0,2,2.79f);
    cuboid(2.5f,7.5f,2.79f,2.02f,.174f,1.097f,0xb63241);
    cuboid(.5f,7.5f,0,2.01f,.134f,.173f,0xba3247);
    cuboid(.5f,7.5f,2.86f,2.01f,.146f,.107f,0xba3247);
    cuboid(1.448f,7.5f,0,.168f,.21f,3.887f,0xba3247);
}

// An open guest book with a curved spine, turned-up paper edges and a
// ribbon. Place the writing on the paper's slope.
static void center_album(float x,float z,float y) {
    cuboid(x,z,y,.821f,.487f,.039f,0x713745);
    float v=room_z(z-.219f),f=room_z(z+.219f),u=room_x(x);
    for(int s=-1;s<=1;s+=2) {
        float m=u+s*.166f,r=u+s*.483f;
        float a=y+.064f,b=y+.118f,c=y+.089f;
        gradient(P(u,a,v),P(m,b,v),P(m,b,f),P(u,a,f),0xe7bb83,0xffefbb);
        gradient(P(m,b,v),P(r,c,v),P(r,c,f),P(m,b,f),0xfff2cc,0xffdfa6);
        quad(P(u,a,f),P(m,b,f),P(m,y+.039f,f),P(u,y+.039f,f),0xbf845b);
        quad(P(m,b,f),P(r,c,f),P(r,y+.039f,f),P(m,y+.039f,f),0xdeac74);
        quad(P(r,c,v),P(r,c,f),P(r,y+.039f,f),P(r,y+.039f,v),0xc3865b);
        for(int j=0;j<4;j++) {
            float end=j==3?.295f:.419f,p=v+.083f+.089f*j;
            float right=b+.021f-(end-.166f)*.0915f;
            quad(P(m,b+.021f,p),P(u+s*end,right,p),
                 P(u+s*end,right,p+.023f),P(m,b+.021f,p+.023f),j?0x976851:0x247c82);
        }
    }
    floor_rect(u-.019f,y+.083f,v,.038f,f-v+.071f,0xd14533);
}

static void center_bouquet(float x,float z,float y,Color petals) {
    crock(x,z,y,.208f,.242f,.653f,.71f,0x199796,0x195657);
    crock(x,z,y+.221f,.165f,.074f,.793f,.927f,0xffdfa7,0x495a36);
    Pt root=P(room_x(x),y+.268f,room_z(z));
    for(int s=-1;s<=1;s++) {
        float u=root.x+s*.145f,v=root.z+(s?.048f:-.071f);
        float h=y+(s?.482f:.616f);
        quad(root,P(root.x+.027f,root.y,root.z),P(u+.023f,h,v),P(u,h,v),0x39733a);
        Pt tip=P(u,h,v);
        if(s) {
            Pt leaf=P(u+s*.175f,h-.067f,v+.013f);
            tri(root,leaf,P(u,h-.082f,v+.111f),0x48823b);
            tri(root,leaf,P(u,h-.082f,v-.093f),0x89bd46);
        }
        if(count>BATCH-9)submit();
        int k=count;
        vertex(tip,0xffb327);
        for(int j=0;j<8;j++) {
            float width=(j&1)?.077f:.136f;
            vertex(P(u+dx[j]*width,h+((j&1)?.031f:.096f),v+dz[j]*width),
                   j&1?petals:color_mix(petals,0xfff8d3,153));
            face(k,k+1+j,k+1+((j+1)&7));
        }
    }
}

static void center_waiting(int room) {
    center_return();
    center_sofa();
    side_print(-1,IT_IS_TV,5.83f,1.572f,2.023f,1.132f);
    side_print(1,IT_IS_NAV_CHART,3.731f,1.631f,1.959f,1.137f);
    // The woven conversation area stops at the aisle. Keep the cushion
    // shadows and all four seated poses above it.
    if(room_visible(8,6,0,2.79f))
        bound_mat(IT_IS_ROSE_RUG,8,6,.018f,2.914f,2.868f,0xffefe0);
    for(int i=0;i<2;i++) {
        lounge_seat(8+i,5,false,0xd9504a);
        lounge_seat(7,6+i,true,0xd9504a);
    }
    if(!room_visible(8.5f,6.5f,.65f,2.2f))return;
    island_spot(8.5f,6.5f,1.062f,.897f,0x995749);
    fitted(8.5f,6.5f,.014f,1.204f,1.117f,.117f,.209f,0x6d3633);
    crock(8.5f,6.5f,.115f,.597f,.582f,1,.61f,0x9c5343,0xc88952);
    fitted(8.5f,6.5f,.645f,1.55f,1.451f,.129f,.223f,0x864735);
    fitted(8.5f,6.5f,.759f,1.643f,1.547f,.112f,.247f,0xe3a456);
    fitted(8.5f,6.5f,.862f,1.573f,1.479f,.049f,.237f,0xffebbf);
    if(room==ROOM_ROUTE_52_CENTER)
        top_tile(IT_IS_NAV_CHART,8.39f,6.651f,.936f,1.107f,.617f,0xffffff);
    else center_album(8.327f,6.648f,.911f);
    center_bouquet(8.949f,6.123f,.911f,room==ROOM_KINNOW_CENTER?0xffb223:room==ROOM_NAVEL_CENTER?0xb4eefe:
                   room==ROOM_FUKUHARA_CENTER?0xffa030:0xf36061);
}

// A chunky, sloping housing for the PC, pulse display and till. The inset
// meets the bottom of the glass, with a shaded lip along the upper edge.
static void service_monitor(float x,float z,float y,float w,float d,float h,Color shell,int mat) {
    fitted(x,z,y,w,d,h,.089f,shell);
    float u=room_x(x),v=room_z(z+d*.5f);
    float r=w*CELL*.39f,t=y+.908f*h,b=y+.102f*h;
    float near=v+.084f,far=v+.019f;
    Pt a=P(u-r,t,far),p=P(u+r,t,far),c=P(u+r,b,near),s=P(u-r,b,near);
    quad(a,p,P(u+r,t,v),P(u-r,t,v),0x9daab0);
    quad(a,s,P(u-r,b,v),P(u-r,t,v),0x1f354b);
    quad(p,c,P(u+r,b,v),P(u+r,t,v),0x1f354b);
    gradient(s,c,P(u+r,b-.036f,v),P(u-r,b-.036f,v),0x8aa6b5,0x334b61);
    if(mat==IT_IS_TERMINAL) {
        IndoorTexture page=indoor_tex[mat];
        tex(INDOOR_BASE+page.page,page.u,page.v,16,13,a,p,c,s,0xc2fff5,0x6cadc6);
    } else if(mat>=0)room_surface(mat,a,p,c,s,0xfffefa,0x93dce2);
    else {
        gradient(a,p,c,s,0x132942,0x00675a);
        for(int i=0;i<4;i++)
            wall(u+.174f-.087f*i,b+.089f,near-.007f,.046f,.067f,i?0x89ffd5:0xffd864);
    }
    if(cam_dist<7 && mat>=0) {
        // A standby light in the strip above the glass.
        wall(u+r-.109f,t+.004f,v+.009f,.071f,h*.059f,0x81ff9b);
    }
}

static void center_computer(float time) {
    if(!room_visible(6,1,1.11f,1.71f))return;
    island_spot(6,1,.622f,.591f,0x935656);
    fitted(6,.972f,.008f,.848f,.753f,.163f,.099f,0x344359);
    fitted(6,.924f,.15f,.746f,.651f,.715f,.098f,0x327984);
    fitted(6,.981f,.837f,.881f,.936f,.134f,.143f,0xf4d49a);
    fitted(6,.917f,.953f,.686f,.477f,.117f,.073f,0x263b5c);
    service_monitor(6,.847f,1.055f,.854f,.664f,.878f,0xf1d9ab,IT_IS_TERMINAL);
    IndoorTexture t=indoor_tex[IT_IS_TERMINAL];
    float l=room_x(5.677f),r=room_x(6.323f),v=room_z(1.276f);
    // A wedge keyboard and a ticket slot recessed into the pedestal.
    float f=room_z(1.354f),b=room_z(1.104f);
    tex(INDOOR_BASE+t.page,t.u,t.v+14,16,8,P(l,1.041f,b),P(r,1.041f,b),
        P(r,.995f,f),P(l,.995f,f),0xe8edfe,0xb8d4eb);
    for(int i=0;i<2;i++) {
        float x=i?l:r;
        quad(P(x,1.041f,b),P(x,.995f,f),P(x,.965f,f),P(x,.965f,b),0x4c6468);
    }
    wall(l,.966f,f,r-l,.031f,0x3a5964);
    tex(INDOOR_BASE+t.page,t.u,t.v+23,16,9,P(l,.786f,v),P(r,.786f,v),
        P(r,.245f,v),P(l,.245f,v),0xfff5e2,0xccd7cf);
    for(int i=0;i<3;i++)floor_rect(l+.101f,1.946f,room_z(.681f+.069f*i),.587f,.038f,0x9b7050);
    if((int)(time*2)&1)wall(room_x(5.766f),1.303f,room_z(1.251f),.152f,.039f,0x8ffff5);
}

static void center_pod(float time,int frame,int count) {
    if(!room_visible(1.39f,.8f,1.24f,2.61f))return;
    int loaded=clinic_balls(frame,count);
    bool lit=clinic_bright(frame,count);
    fitted(1.36f,.861f,.003f,1.81f,1.117f,.183f,.188f,0x28394f);
    fitted(1.36f,.861f,.163f,1.737f,1.134f,1.659f,.223f,0x367b88);
    panel_face(IT_IS_RESTORE,1.36f,1.452f,.273f,1.281f,1.384f);
    fitted(1.36f,.861f,1.785f,1.86f,1.187f,.19f,.206f,0xfff0cd);
    fitted(1.36f,.861f,1.963f,1.886f,1.21f,.246f,.189f,lit?0xff8359:0xdb4144);
    fitted(1.36f,.861f,2.191f,1.751f,1.125f,.088f,.167f,0x293f57);
    fitted(1.36f,.861f,2.258f,1.562f,1.025f,.041f,.167f,lit?0xffed87:0x8cd7d9);
    // Six treatment wells, a status strip and a pair of rounded handrails.
    service_monitor(1.36f,.283f,2.247f,1.048f,.201f,.357f,0x24344f,IT_IS_PULSE);
    for(int s=-1;s<=1;s+=2) {
        float x=1.36f+s*.723f;
        upholstery(x,.892f,2.227f,.174f,.824f,.183f,0,0,0xf9f3d9);
    }
    wall(room_x(.617f),1.986f,room_z(1.485f),1.482f*CELL,.182f,0x442844);
    for(int j=0;j<6;j++) {
        bool on=loaded?j<loaded:((unsigned)(time*6)+j)%8==0;
        wall(room_x(.659f+j*.247f),2.017f,room_z(1.498f),.168f*CELL,.112f,
             on?(lit?0xffffc7:0x4feeee):0x913e4b);
        float x=room_x(1.36f-.273f+.546f*(j%2)),v=room_z(.57f+.322f*(j/2));
        disc(x,2.311f,v,.198f,.184f,lit?0xffba41:0x316483);
        if(frame && j>=loaded)disc(x,2.328f,v,.145f,.135f,lit?0xffeb82:0x253963);
    }
    clinic_tray(1.36f,.892f,2.32f,loaded,lit);
}

// Carry the octagonal clock rim back to the wall. Without a casing the
// whole dial is visibly suspended when approached from the side.
static void service_clock(float x,float z,float y,Color rim) {
    if(!room_visible(x,z,y,.728f))return;
    if(count+16>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float a=room_x(x)+.519f*dx[i],b=y+.519f*dz[i];
        vertex(P(a,b,room_z(z-.153f)),shade(rim,118));
        vertex(P(a,b,room_z(z)),shade(rim,198));
    }
    for(int i=0;i<8;i++) {
        int a=k+i*2,b=k+((i+1)&7)*2;
        face(a,b,b+1);face(a,b+1,a+1);
    }
    wall_clock(x,z,y,rim);
}

static void center_desk(int room,float time,int frame,int count) {
    if(!room_visible(2.56f,1,1.72f,4.58f))return;
    // A single cream top bridges the blue and coral panels. Keep the
    // scanner to the right of the nurse and the two service cells clear.
    Color accent=room==ROOM_KINNOW_CENTER?0x1d929b:room==ROOM_NAVEL_CENTER?0x456e9c:room==ROOM_FUKUHARA_CENTER?0xad4735:
                 room==ROOM_ROUTE_52_CENTER?0x18968f:room==ROOM_MIKAN_CENTER?0xef773e:
                 room==ROOM_MANDARIN_CENTER?0xa83358:room==ROOM_SUNBURST_CENTER?0x4859aa:0xcc3747;
    // Oak kickboard, a continuous enamel fascia and a rolled cream top.
    // Legs and plinths sit on the ground instead of ending at the trim.
    fitted(2.5f,2,.002f,5.754f,.934f,.148f,.215f,0x693b32);
    fitted(2.5f,2,.126f,5.847f,.997f,.604f,.239f,accent);
    fitted(2.5f,2,.703f,5.871f,1.015f,.099f,.248f,0xe2a052);
    fitted(2.5f,2,.785f,5.982f,1.074f,.215f,.25f,0xfff2cd);
    for(int s=-1;s<=1;s+=2) {
        float x=room_x(2.5f+s*1.512f);
        float z=room_z(2.519f);
        wall(x-1.29f,.43f,z,2.58f,.061f,0xffd176);
        wall(x-1.092f,.315f,z,2.184f,.031f,0xffeebd);
    }
    float mark=room_x(2.5f);
    wall(mark-.293f,.342f,room_z(2.528f),.586f,.163f,0xfff7df);
    wall(mark-.084f,.187f,room_z(2.528f),.168f,.165f,0xfff7df);
    wall(mark-.084f,.498f,room_z(2.528f),.168f,.157f,0xfff7df);
    // The rear posts are fluted, with solid feet and a broad lit cornice.
    for(int j=0;j<2;j++) {
        float x=.181f+j*5.068f;
        fitted(x,-.166f,0,.437f,.548f,.31f,.083f,0x783a37);
        fitted(x,-.18f,.299f,.345f,.517f,2.835f,.068f,accent);
        wall(room_x(x-.074f),.429f,room_z(.093f),.148f*CELL,2.48f,0xffdfa2);
        fitted(x,-.16f,2.892f,.488f,.562f,.218f,.085f,0xf9cc91);
    }
    fitted(2.687f,-.093f,3.181f,5.918f,.619f,.289f,.176f,accent);
    fitted(2.687f,-.095f,3.069f,5.822f,.584f,.118f,.153f,0xffe69c);
    fitted(3.208f,-.246f,1.387f,3.18f,.416f,1.714f,.14f,0x7e3342);
    for(int j=-1;j<=1;j+=2) {
        float x=room_x(3.208f+1.051f*j);
        wall(x-.533f,2.379f,room_z(-.017f),1.066f,.062f,0xffb46a);
        wall(x-.386f,2.238f,room_z(-.017f),.772f,.043f,0xc97454);
    }
    // The round emblem projects from its backboard so it reads from
    // both sides of the counter during the pan into the nurse's closeup.
    static const float ring[12]={1,.866f,.5f,0,-.5f,-.866f,-1,-.866f,-.5f,0,.5f,.866f};
    float u=room_x(3.208f),v=room_z(.019f);
    for(int i=0;i<12;i++) {
        int j=(i+1)%12;
        Color c=i<6?0xff5445:0xfff6da;
        float ax=ring[i],ay=ring[(i+9)%12],bx=ring[j],by=ring[(j+9)%12];
        Pt a=P(u+ax*.547f,2.343f+ay*.547f,v);
        Pt b=P(u+bx*.547f,2.343f+by*.547f,v);
        tri(P(u,2.343f,v+.051f),a,b,c);
        quad(a,b,P(u+bx*.594f,2.343f+by*.594f,v-.036f),
             P(u+ax*.594f,2.343f+ay*.594f,v-.036f),0x392336);
    }
    wall(u-.571f,2.283f,v+.071f,1.142f,.121f,0x272943);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        tri(P(u,2.343f,v+.123f),P(u+dx[i]*.231f,2.343f+dz[i]*.231f,v+.081f),
            P(u+dx[j]*.231f,2.343f+dz[j]*.231f,v+.081f),0x292944);
        tri(P(u,2.343f,v+.164f),P(u+dx[i]*.141f,2.343f+dz[i]*.141f,v+.132f),
            P(u+dx[j]*.141f,2.343f+dz[j]*.141f,v+.132f),0xfffcdb);
    }
    center_pod(time,frame,count);
    fitted(4.416f,2.029f,1,.73f,.439f,.089f,.071f,0x35445a);
    service_monitor(4.416f,2,1.077f,.823f,.277f,.542f,0x40677b,IT_IS_PULSE);
    float sweep=((int)(time*9)%12)*.061f;
    wall(room_x(4.133f)+sweep,1.189f,room_z(2.211f),.04f,.249f,0xc2fff9);
    // Low intake slip at the unused end of the desk.
    if(room_visible(.5f,2,1,.82f)) {
        cuboid(.538f,2,1,.689f,.514f,.041f,0xa25b3c);
        cuboid(.538f,2,1.038f,.573f,.435f,.027f,0xffe2aa);
        cuboid(.538f,1.785f,1.058f,.287f,.084f,.038f,0x5c6d72);
        if(cam_dist<8)for(int j=0;j<3;j++)
            floor_rect(room_x(.323f),1.079f,room_z(1.923f+j*.091f),.431f,.026f,0x9c6b57);
    }
}

static void center_lobby(int room,float time,int frame,int count) {
    runner(2.5f,4.5f,3,false,0xffb9b1);
    island_riser(9,0,true);
    cuboid(9,-.338f,2.92f,1.089f,.182f,.958f,0x992341);
    cuboid(9,-.206f,3.037f,.94f,.139f,.056f,0xffce74);
    cuboid(7.393f,-.371f,1.335f,1.833f,.166f,1.381f,0x435679);
    panel_face(IT_IS_TV,7.393f,-.254f,1.429f,1.657f,1.191f);
    service_clock(7.39f,-.36f,3.351f,0xbb3646);
    if(room==ROOM_MIKAN_CENTER)panel_face(IT_IS_WATER_SEAL,6.135f,-.406f,2.072f,.528f,.655f);
    if(room==ROOM_KINNOW_CENTER)panel_face(IT_IS_NAV_CHART,6.132f,-.397f,2.062f,.576f,.701f);
    center_desk(room,time,frame,count);
    center_computer(time);
    for(int j=0;j<2;j++) {
        int x=j?5:0;
        top_tile(IT_IS_SKY_RUG,x,3,.018f,.94f,.957f,0xa3e9ed);
        potted_palm(x,3,0xed684b);
    }
    center_waiting(room);
}

// Shelves stop at the source aisle edges x=3,6,9. Low front tiers let
// the camera see a shopper on the far side of either display.
// A ticket rail slopes back to the lip. The three ticket positions line
// up with the goods on both levels, including Kinnow's extra aisle.
static void stock_labels(float x,float z,float y,Color stripe) {
    float l=room_x(x-.829f),r=room_x(x+.829f),f=room_z(z);
    gradient(P(l,y+.143f,f-.021f),P(r,y+.143f,f-.021f),
             P(r,y,f+.022f),P(l,y,f+.022f),stripe,shade(stripe,157));
    for(int j=-1;j<=1;j++) {
        float a=room_x(x+j*.546f);
        quad(P(a-.137f,y+.123f,f+.002f),P(a+.137f,y+.123f,f+.002f),
             P(a+.137f,y+.027f,f+.032f),P(a-.137f,y+.027f,f+.032f),0xffefc5);
        if(cam_dist<8)wall(a-.081f,y+.063f,f+.037f,.162f,.027f,0xa26b48);
    }
}

static void mart_display(float x,Color stripe,bool jars) {
    // A recessed lower stock bay and a raised rear deck. The shelves
    // are light maple with dark blue sides and enamel ticket rails.
    fitted(x,4.5f,0,1.874f,1.899f,.132f,.118f,0x1c3146);
    fitted(x,4.471f,.115f,1.922f,1.839f,.461f,.097f,0x2b5370);
    IndoorTexture t=indoor_tex[IT_IS_MARKET_STOCK];
    float l=room_x(x-.795f),r=room_x(x+.795f),v=room_z(5.405f);
    tex(INDOOR_BASE+t.page,t.u,t.v+(jars?0:20),t.w,10,P(l,.556f,v),P(r,.556f,v),
        P(r,.132f,v),P(l,.132f,v),0xe5dec3,0x809cb7);
    fitted(x,4.5f,.554f,1.971f,1.945f,.143f,.128f,0xf9d196);
    fitted(x,4.084f,.681f,1.84f,.948f,.298f,.107f,0x2e5369);
    fitted(x,4.084f,.945f,1.913f,.995f,.131f,.124f,0xffe0a8);
    // Padded liners sit inside the timber edging. The matte surface
    // behind each row keeps the orange coils distinct from the wood.
    floor_rect(room_x(x-.823f),.709f,room_z(4.667f),1.646f*CELL,.679f*CELL,
               jars?0x9ebfb0:0x739ca6);
    floor_rect(room_x(x-.823f),1.089f,room_z(3.709f),1.646f*CELL,.714f*CELL,
               jars?0x5c9189:0x497687);
    stock_labels(x,5.493f,.548f,stripe);
    stock_labels(x,4.602f,.926f,stripe);
    for(int s=-1;s<=1;s+=2) {
        float a=room_x(x+s*.884f);
        float b=room_z(4.497f);
        // Brass brackets ground the raised tier on the main deck.
        tri(P(a,.669f,b),P(a,1.014f,b),P(a,.669f,b+.411f),0xb46d32);
    }
}

// A rolled Escape Rope with a bound lip and a dark hollow core.
// Share the entire ring instead of stacking three complete cylinders.
static void mart_rope(float x,float z,float y) {
    float u=room_x(x),v=room_z(z);
    if(count+33>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        int light=i<4?220:251;
        float a=dx[i],b=dz[i];
        vertex(P(u+a*.269f,y,v+b*.269f),shade(0xbd5e2a,light));
        vertex(P(u+a*.254f,y+.206f,v+b*.254f),shade(0xffb34e,light));
        vertex(P(u+a*.183f,y+.251f,v+b*.183f),0xffd174);
        vertex(P(u+a*.099f,y+.209f,v+b*.099f),0xb95525);
    }
    vertex(P(u,y+.066f,v),0x5e362a);
    for(int i=0;i<8;i++) {
        int a=k+4*i,b=k+4*((i+1)&7);
        for(int j=0;j<3;j++,a++,b++) {
            face(a,b,b+1);face(a,b+1,a+1);
        }
        face(a,b,k+32);
    }
    // The shadow in the twist follows the front three facets.
    if(cam_dist<9)for(int i=0;i<4;i++) {
        float a=u+dx[i]*.274f,b=v+dz[i]*.274f;
        float c=u+dx[i+1]*.274f,d=v+dz[i+1]*.274f;
        float r=y+.072f+i*.017f;
        quad(P(a,r,b),P(c,r+.017f,d),P(c,r+.044f,d),P(a,r+.027f,b),0x994629);
    }
    // A single folded red paper band over the coiled cord.
    gradient(P(u-.067f,y+.259f,v+.249f),P(u+.067f,y+.259f,v+.249f),
             P(u+.067f,y,v+.281f),P(u-.067f,y,v+.281f),0xff8358,0xb82f28);
    floor_rect(u-.067f,y+.259f,v+.101f,.134f,.149f,0xdb5041);
}

static void mart_jar(float x,float z,float y,Color paint,Color lid,bool medicine) {
    float u=room_x(x),v=room_z(z);
    float height=medicine?.336f:.254f,r=medicine?.233f:.207f;
    crock(x,z,y,r,height,.87f,.752f,paint,paint);
    float top=y+height;
    if(count>BATCH-12)submit();
    int k=count;
    for(int i=0;i<6;i++) {
        float a=(int[]){10,5,-5,-10,-5,5}[i]*.078f*r;
        float b=(int[]){0,9,9,0,-9,-9}[i]*.078f*r;
        vertex(P(u+a,top-.018f,v+b),shade(lid,i<3?161:193));
        vertex(P(u+a,top+.089f,v+b),lid);
    }
    for(int i=0;i<6;i++) {
        int a=k+i*2,b=k+((i+1)%6)*2;
        face(a,b,b+1);face(a,b+1,a+1);
        if(i>0 && i<5)face(k+1,a+1,b+1);
    }
    float l=v+.913f*r,h=y+height*.532f;
    if(medicine) {
        wall(u-.096f,h-.032f,l,.192f,.064f,0xffffe5);
        wall(u-.032f,h-.096f,l,.064f,.064f,0xffffe5);
        wall(u-.032f,h+.032f,l,.064f,.064f,0xffffe5);
    } else wall(u-.079f,h-.041f,l,.158f,.082f,0xfff0be);
}

static void mart_supplies(float x,int room,bool medicine) {
    if(!room_visible(x,4.5f,.682f,2.336f))return;
    mart_display(x,medicine?0x168d87:0xcf4739,medicine);
    bool front=room_visible(x,5,.951f,1.073f);
    // The upper tray holds each island's mail or climbing supplies.
    // The lower tray shows the actual local Ball selection and sprays.
    for(int j=-1;j<=1;j++) {
        float u=x+.546f*j;
        Color pack=medicine?(j<0?0x8661b4:j?0xc86132:0x168e82):
                   (room==ROOM_TANGELO_MART?0x318ab4:room==ROOM_MIKAN_MART?0xd9554c:0xd99346);
        if(medicine) {
            if(room_visible(u,4.021f,1.3f,.39f))mart_jar(u,4.021f,1.076f,pack,0xffefc9,true);
            if(!front || !room_visible(u,4.998f,1.02f,.479f))continue;
            crock(u,4.998f,.697f,.209f,.354f,.814f,.513f,pack,0xffffff);
            cuboid(u,4.998f,1.032f,.152f,.135f,.093f,0xffebba);
            cuboid(u-.037f,4.998f,1.101f,.274f,.139f,.097f,0x314767);
            cuboid(u-.137f,4.998f,1.043f,.052f,.074f,.081f,0xf0b43d);
            wall(room_x(u)-.076f,.835f,room_z(5.149f),.152f,.098f,0xe8f6e4);
            if(cam_dist<8) {
                float a=room_x(u),b=room_z(5.052f);
                quad(P(a-.111f,1.126f,b),P(a-.07f,1.126f,b),P(a-.116f,1.006f,b),
                     P(a-.137f,1.006f,b),0xf0d190);
                wall(a-.038f,.862f,room_z(5.162f),.076f,.042f,pack);
            }
        } else {
            float a=room_x(u),b=room_z(4.029f);
            if(room==ROOM_NAVEL_MART || room==ROOM_KINNOW_MART) {
                if(room_visible(u,4.029f,1.197f,.409f))mart_rope(u,4.029f,1.076f);
            } else {
                cuboid(u,4.029f,1.076f,.404f,.449f,.126f,pack);
                cuboid(u,4.029f,1.196f,.424f,.448f,.056f,0xffe9b7);
                tri(P(a-.251f,1.267f,b-.258f),P(a+.251f,1.267f,b-.258f),P(a,1.267f,b+.112f),pack);
                cuboid(u+.128f,4.128f,1.249f,.072f,.094f,.03f,0xf06051);
            }
            if(!front || !room_visible(u,4.998f,.906f,.324f))continue;
            int special=room==ROOM_TANGELO_MART?BAG_NET_BALL:
                        room==ROOM_MIKAN_MART?BAG_QUICK_BALL:
                        (room==ROOM_NAVEL_MART || room==ROOM_KINNOW_MART)?BAG_DUSK_BALL:BAG_NEST_BALL;
            bool great=room==ROOM_MANDARIN_MART || room==ROOM_NAVEL_MART || room==ROOM_KINNOW_MART;
            int type=j<0?(great?BAG_GREAT_BALL:BAG_HEAL_BALL):j?special:BAG_POKE_BALL;
            disc(a,.726f,room_z(4.998f),.233f,.221f,0x264a62);
            ball_spin(a,.911f,room_z(4.998f),.882f,type,0);
        }
    }
}

// The artwork sits behind an actual lip on each tier. Give each run of
// shelves a single cap, with end stiles extending to the floor.
static void mart_shelf(int first,int slots) {
    float x=first+.5f*(slots-1);
    if(!room_visible(x,1,1.224f,.59f*slots+1.45f))return;
    float l=room_x(first-.466f),f=room_z(1.393f),width=(slots-.068f)*CELL;
    cuboid(x,.877f,.004f,slots-.029f,.813f,2.139f,0x364864);
    for(int i=0;i<slots;i++)
        front_tile(IT_IS_MARKET_STOCK,first+i,1.293f,.115f,.961f,1.971f,
                   (first+i)%2?0xffefcf:0xf1f5e4);
    for(int s=-1;s<=1;s+=2)
        cuboid(x+s*(slots*.5f-.05f),1.285f,0,.084f,.268f,2.193f,0xba6b39);
    for(int j=0;j<4;j++) {
        float y=.087f+j*.643f;
        floor_rect(l,y+.079f,f-.157f,width,.157f,0xffd799);
        wall(l,y,f,width,.083f,j?0xbe7946:0x603a35);
        if(j>0 && j<3)for(int i=0;i<slots;i++)
            wall(room_x(first+i-.129f),y+.012f,f+.019f,.293f,.053f,0xffebae);
    }
    fitted(x,.928f,2.064f,slots-.019f,.964f,.229f,.084f,0xf8ca81);
    wall(l,2.122f,f+.049f,width,.067f,0xaa6333);
}

static void mart_coldcase(void) {
    if(!room_visible(4.5f,1,1.256f,6.94f))return;
    mart_shelf(0,2);
    mart_shelf(3,1);
    mart_shelf(9,1);
    // Recess all five doors behind a common ice-blue frame. Alternating
    // reflections break up the long highlight in the glass.
    cuboid(6,.863f,0,5.012f,.901f,2.249f,0x1b3e53);
    cuboid(6,1.363f,.017f,5.045f,.172f,.157f,0x238986);
    IndoorTexture t=indoor_tex[IT_IS_MARKET_GLASS];
    for(int i=4;i<=8;i++) {
        if(!room_visible(i,1,1.374f,1.94f))continue;
        float u=room_x(i),v=room_z(1.341f);
        float w=(i%2?-.471f:.471f)*CELL;
        tex(INDOOR_BASE+t.page,t.u,t.v,t.w,t.h,P(u-w,2.188f,v),P(u+w,2.188f,v),
            P(u+w,.176f,v),P(u-w,.176f,v),i%2?0xc6f5ff:0xebfff6,0x87adba);
        cuboid(i+.478f,1.342f,.16f,.056f,.123f,2.092f,0x5e949a);
        // Thin metal shelf supports are visible through the glass.
        for(int j=0;j<2;j++)
            wall(u-.582f,.815f+j*.672f,v+.016f,1.164f,.036f,0xa0bfc6);
        // Paired pulls face the shared jamb and sit on metal saddles.
        float a=i+(i%2?-.378f:.378f);
        cuboid(a,1.397f,.886f,.051f,.164f,.632f,0xf5f2d6);
        for(int j=0;j<2;j++)
            wall(room_x(a)-.044f,.89f+j*.543f,room_z(1.487f),.088f,.077f,0x4d8a97);
        wall(u-.452f,.071f,room_z(1.462f),.904f,.046f,0x23505b);
    }
    fitted(6,.974f,2.211f,5.13f,1.062f,.269f,.116f,0xf6ecd2);
    wall(room_x(3.591f),2.29f,room_z(1.523f),4.818f*CELL,.089f,0x35a3a4);
    cuboid(6,1.332f,2.46f,4.86f,.2f,.136f,0x336781);
    for(int i=0;i<3;i++)
        wall(room_x(3.633f+i*1.602f),2.51f,room_z(1.453f),1.538f*CELL,.054f,
             i==1?0xffda62:0x73fcd9);
    service_clock(6,.561f,3.341f,0x278caa);
    for(int i=-1;i<=1;i+=2) {
        float x=6+1.521f*i;
        cuboid(x,.475f,3.255f,1.558f,.153f,.152f,0x18517d);
        wall(room_x(x-.724f),3.295f,room_z(.569f),1.448f*CELL,.073f,0x8fe9ec);
    }
}

static void mart_cashwrap(void) {
    // One continuous oak top and two connected arms. The cut corner next
    // to the clerk is concave, so split the cap between vertices 4 and 10.
    static const int16_t x[]={167,231,248,248,227,-27,-48,-48,-29,137,152,152};
    static const int16_t z[]={52,52,69,427,448,448,427,369,352,352,337,68};
    if(count+60>BATCH)submit();
    int k=count;
    for(int i=0;i<12;i++) {
        float a=room_x(x[i]*.01f),b=room_z(z[i]*.01f);
        vertex(P(a,.004f,b),0x172f4d);
        vertex(P(a,.699f,b),0x357297);
        vertex(P(a,.763f,b),0x14405a);
        vertex(P(a,.817f,b),0xb9753b);
        vertex(P(a,.965f,b),0xffe2a9);
    }
    for(int i=0;i<12;i++) {
        int j=(i+1)%12;
        float a=room_x(x[i]*.01f),b=room_z(z[i]*.01f);
        if((z[j]-z[i])*(eye_x-a)<(x[j]-x[i])*(eye_z-b))continue;
        for(int n=0;n<4;n++) {
            int l=k+5*i+n,r=k+5*j+n;
            face(l,r,r+1);face(l,r+1,l+1);
        }
    }
    k+=4;
    for(int i=5;i<10;i++)face(k+20,k+5*i,k+5*(i+1));
    for(int i=11;i<16;i++)face(k+50,k+5*(i%12),k+5*((i+1)%12));
}

static void mart_checkout(void) {
    if(!room_visible(1,2.5f,1.452f,3.52f))return;
    mart_cashwrap();
    // A recessed crest, the service stripe and a brass foot rail.
    panel_face(IT_IS_BASKET,1,4.498f,.217f,.546f,.43f);
    for(int i=-1;i<=1;i+=2) {
        float u=room_x(1+.884f*i);
        wall(u-.467f,.418f,room_z(4.497f),.934f,.064f,0x98d6ce);
        wall(u-.351f,.317f,room_z(4.497f),.702f,.043f,0x59abbd);
    }
    wall(room_x(-.233f),.082f,room_z(4.497f),2.466f*CELL,.072f,0xbd803e);
    for(int j=0;j<2;j++) {
        float x=room_x(2.495f),y=j?.645f:.128f,b=room_z(.729f),f=room_z(4.231f);
        quad(P(x,y,b),P(x,y,f),P(x,y+.066f,f),P(x,y+.066f,b),j?0x98dbcf:0xb7783f);
    }
    // The shop sign bolts to the rear wall between the two endcaps.
    fitted(2,.538f,1.994f,1.05f,.243f,1.346f,.103f,0xd08139);
    panel_face(IT_IS_BASKET,2,.682f,2.062f,.918f,1.182f);
    if(room_visible(2,2.528f,1.24f,.875f)) {
        fitted(2,2.528f,.965f,.759f,.714f,.167f,.078f,0x425064);
        top_tile(IT_IS_TILL,2,2.664f,1.148f,.631f,.353f,0xfaf7e8);
        service_monitor(2,2.305f,1.113f,.673f,.225f,.297f,0x203b55,-1);
        cuboid(1.84f,2.361f,1.407f,.177f,.032f,.083f,0xfff7c6);
        cuboid(2,2.878f,1.011f,.306f,.041f,.056f,0x17293d);
        wall(room_x(1.904f),1.029f,room_z(2.913f),.192f*CELL,.023f,0x75d3c9);
    }
    fitted(2,3.553f,.965f,.586f,.636f,.045f,.051f,0x70462e);
    top_tile(IT_IS_GATEWAY,2,3.553f,1.024f,.485f,.527f,0xaaaec4);
    if(!room_visible(.101f,4,1.176f,.776f))return;
    // A flared shopping basket. The rolled rim turns back inside the
    // opening, clear of the two handles folded across it.
    static const int8_t corners[][2]={{-8,-10},{8,-10},{10,-7},{10,7},{8,10},{-8,10},{-10,7},{-10,-7}};
    static const struct {float radius,y;Color tone;} course[]={
        {.77f,.965f,0x8d4626},{.876f,1.114f,0xe79a45},{.896f,1.137f,0x116971},
        {.962f,1.217f,0x40ad9a},{1,1.317f,0xffaf36},{.87f,1.317f,0xffd482},
        {.742f,1.091f,0x813f23}
    };
    float u=room_x(.101f),v=room_z(4);
    if(count+56>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float a=corners[i][0]*.044f,b=corners[i][1]*.036f;
        for(int j=0;j<7;j++) {
            float r=course[j].radius;
            vertex(P(u+r*a,course[j].y,v+r*b),shade(course[j].tone,i<4?219:255));
        }
    }
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        bool front=(corners[j][1]-corners[i][1])*.036f*(eye_x-u)>=
                   (corners[j][0]-corners[i][0])*.044f*(eye_z-v);
        for(int n=front?0:4;n<6;n++) {
            int l=k+7*i+n,r=k+7*j+n;
            face(l,r,r+1);face(l,r+1,l+1);
        }
        if(i>0 && i<7)face(k+6,k+7*i+6,k+7*j+6);
    }
    for(int i=-1;i<=1;i+=2) {
        float a=v+.334f*i,b=v+.088f*i;
        floor_rect(u-.364f,1.359f,b-.026f,.728f,.052f,0x273951);
        for(int j=-1;j<=1;j+=2) {
            float l=u+j*.35f;
            quad(P(l-.025f,1.311f,a),P(l+.025f,1.311f,a),P(l+.025f,1.359f,b),
                 P(l-.025f,1.359f,b),0x415365);
        }
    }
}

static void island_market(int room) {
    island_shell(room,IT_IS_MARKET_TILE,IT_IS_STEEL,0,0,10,8,0x325e9c);
    side_print(-1,IT_IS_NAV_CHART,2.873f,1.587f,1.974f,1.203f);
    side_print(1,IT_IS_TV,3.724f,1.493f,2.439f,1.401f);
    island_carpet(3.5f,7,true);
    mart_coldcase();
    mart_checkout();
    mart_supplies(4.5f,room,false);
    mart_supplies(7.5f,room,true);
    for(int x=0;x<10;x+=9)potted_palm(x,7,0x5299c5);
}
