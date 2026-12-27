// Shared house furniture. All dimensions use the room movement grid.
// Small turned shapes share the same six-sided profile and seam. A single
// index loop gives a jar, a deep serving bowl or a berry with a shaded rim.
#pragma GCC push_options
#pragma GCC optimize ("Os")
static void crock(float x,float z,float y,float r,float h,float foot,float lip,Color glaze,Color top) {
    static const int8_t ring[][2]={{10,0},{5,9},{-5,9},{-10,0},{-5,-9},{5,-9}};
    if(count+19>BATCH)submit();
    float u=room_x(x),v=room_z(z);
    int k=count;
    for(int i=0;i<6;i++) {
        float a=r*.1f*ring[i][0],b=r*.1f*ring[i][1];
        int sun=(int[]){219,192,167,222,238,255}[i];
        vertex(P(u+foot*a,y,v+foot*b),shade(glaze,sun*3/5));
        vertex(P(u+a,y+h*.634f,v+b),shade(glaze,sun));
        vertex(P(u+lip*a,y+h,v+lip*b),color_mix(glaze,0xfffae0,i>3?92:52));
    }
    vertex(P(u,y+h+.012f,v),top);
    for(int i=0;i<6;i++) {
        int a=k+3*i,b=k+3*((i+1)%6);
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+2,b+2,k+18);
    }
}
// Keep the small facets for the lowered conversation lens. A turned
// handle spans only one or two pixels in the wide overhead view.
static bool near_furniture(float x,float z) {
    float a=room_x(x)-eye_x,b=room_z(z)-eye_z;
    return a*a+b*b+(eye_y-1)*(eye_y-1)<64;
}
// Cut corners and a rounded, piped edge. Each pair of neighbouring
// panels shares the same three vertices, even on the pillow close-up.
static void cushion(float x,float z,float y,float w,float d,float h,Color cloth) {
    if(count+25>BATCH)submit();
    int k=count;
    float u=room_x(x),v=room_z(z),a=w*CELL*.5f,b=d*CELL*.5f;
    float fold=fminf(a,b)*.28f;
    Color sun=color_mix(cloth,0xfff8df,83);
    for(int i=0;i<8;i++) {
        float rx=(i&2)?a:a-fold,rz=(i&2)?b-fold:b;
        if(i<1 || i>4)rx=-rx;
        if(i<3 || i>6)rz=-rz;
        vertex(P(u+rx*.91f,y,v+rz*.91f),shade(cloth,161));
        vertex(P(u+rx,y+h*.55f,v+rz),shade(cloth,i>3?223:199));
        vertex(P(u+rx*.82f,y+h*.91f,v+rz*.82f),i==5 || i==6?sun:cloth);
    }
    vertex(P(u,y+h,v),sun);
    for(int i=0;i<8;i++) {
        int a=k+3*i,b=k+3*((i+1)&7);
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+2,b+2,k+24);
    }
}

// Three shared corners per level form the two visible sides of a leg
// and its darker shoe. The foot sits directly on the contact mark.
static void joinery(float x,float z,float h,float width,Color wood) {
    float a=room_x(x),b=room_z(z);
    float u=eye_x<a?-width:width,v=eye_z<b?-width:width;
    float foot=fminf(h*.28f,.105f);
    if(count+12>BATCH)submit();
    int k=count;
    for(int j=0;j<4;j++) {
        float r=j==3?1.f:j==2?.67f:.73f;
        float y=j==3?h:j==2?foot+.018f:j==1?foot:0;
        Color c=j==3?wood:j==2?shade(wood,195):j?0x884129:0x4b2a24;
        vertex(P(a-u*r,y,b+v*r),c);
        vertex(P(a+u*r,y,b+v*r),shade(c,207));
        vertex(P(a+u*r,y,b-v*r),shade(c,166));
    }
    for(int j=0;j<3;j++)for(int i=k+3*j;i<k+3*j+2;i++) {
        face(i,i+1,i+4);face(i,i+4,i+3);
    }
}

static void pottery(float x,float z,float y,Color paint) {
    float u=room_x(x),v=room_z(z);
    disc(u+.018f,y+.004f,v+.021f,.226f,.208f,0x86532f);
    disc(u,y+.016f,v,.219f,.198f,0xffebb3);
    if(!near_furniture(x,z)) {
        crock(x,z,y+.019f,.17f,.211f,.68f,.967f,paint,0x753628);
        cuboid(x+.161f,z,y+.066f,.068f,.069f,.131f,paint);
        return;
    }
    if(count+33>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float a=dx[i],b=dz[i];
        vertex(P(u+.11f*a,y+.017f,v+.11f*b),shade(paint,151));
        vertex(P(u+.16f*a,y+.16f,v+.16f*b),shade(paint,i<3?245:211));
        vertex(P(u+.165f*a,y+.235f,v+.165f*b),color_mix(paint,0xfff6d5,72));
        vertex(P(u+.131f*a,y+.241f,v+.131f*b),0xfff0c9);
    }
    vertex(P(u,y+.192f,v),0x69321f);
    for(int i=0;i<8;i++) {
        int a=k+4*i,b=k+4*((i+1)&7);
        for(int j=0;j<3;j++) {
            face(a+j,b+j,b+j+1);face(a+j,b+j+1,a+j+1);
        }
        face(a+3,b+3,k+32);
    }
    disc(u,y+.229f,v,.121f,.121f,0x803d22);
    // The little bent handle projects beyond the cup on both sides
    // of the table without reaching the conversation sight line.
    float dir=x-floorf(x)>.5f?1:-1;
    cuboid(x+dir*.161f,z,y+.065f,.051f,.048f,.137f,paint);
    for(int i=0;i<2;i++)cuboid(x+dir*.137f,z,y+.06f+.111f*i,.087f,.048f,.036f,paint);
}
static void flower_stem(float x,float z,float y,float size,Color tone) {
    float u=room_x(x),v=room_z(z);
    Pt stem=P(u,y,v);
    for(int i=0;i<5;i++) {
        float a=i*2.49f,c=cosf(a)*size,s=sinf(a)*size;
        float h=y+size*(.95f+.12f*i);
        Pt l=P(u+c*.58f+s*.35f,h,v+s*.58f-c*.35f);
        Pt r=P(u+c*.58f-s*.35f,h,v+s*.58f+c*.35f);
        tri(stem,l,r,0x418e44);
        tri(l,P(u+c*1.35f,h-size*.15f,v+s*1.35f),r,i&1?0xb5d956:0x7ac64a);
    }
    // Two petals and a gold centre are visible from the standing camera.
    u-=size*.10f;y+=size*1.31f;
    for(int i=0;i<4;i++) {
        float a=i*1.57079633f,c=cosf(a)*size,s=sinf(a)*size;
        tri(P(u,y,v),P(u+c*.72f+s*.43f,y+size*.44f,v+s*.72f-c*.43f),
            P(u+c*.72f-s*.43f,y+size*.44f,v+s*.72f+c*.43f),tone);
    }
    disc(u,y+.408f*size,v,size*.29f,size*.29f,0xffd342);
}
static void indoor_flowers(float x,float z,float y,Color tone) {
    if(!room_visible(x,z,y+.39f,.94f))return;
    crock(x,z,y,.259f,.314f,.69f,.973f,0xd86e43,0x603832);
    flower_stem(x,z,y+.24f,.341f,tone);
}

// Wall clocks show the same island minute as the pause menu. The casing,
// dial and bevel share two octagonal rings; only the hands need an offset.
static void wall_clock(float x,float z,float y,Color rim) {
    if(!room_visible(x,z,y,.71f))return;
    float u=room_x(x),v=room_z(z);
    if(count+16>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        vertex(P(u+.523f*dx[i],y+.523f*dz[i],v),shade(rim,i<5?247:163));
        vertex(P(u+.422f*dx[i],y+.422f*dz[i],v+.067f),0xffefc9);
    }
    for(int i=0;i<8;i++) {
        int a=k+i*2,b=k+((i+1)&7)*2;
        face(a,b,b+1);face(a,b+1,a+1);
        if(i>0 && i<7)face(k+1,a+1,b+1);
    }
    int minutes=island_seconds(&game->clock)/60;
    for(int i=0;i<2;i++) {
        float a=i?(minutes%60)*.104719755f:(minutes%720)*.008726646f;
        float s=sinf(a),c=cosf(a),r=i?.354f:.253f;
        float f=v+.097f+.023f*i;
        quad(P(u-.045f*c,y+.045f*s,f),P(u+.045f*c,y-.045f*s,f),
             P(u+r*s+.028f*c,y+r*c-.028f*s,f),P(u+r*s-.028f*c,y+r*c+.028f*s,f),
             i?0x426180:0x623933);
    }
    wall(u-.061f,y-.061f,v+.15f,.122f,.122f,0xe3533b);
}

static void household(int room) {
    // Keep households with shared furniture distinct in close conversation.
    // The desk and cushions stay over occupied cells, clear of the seats.
    if(room==ROOM_HOME_1F) {
        bound_mat(IT_WOVEN_RUG,5.5f,3.5f,.017f,3.936f,2.497f,0xe7b4bf);
        // The south-east tabletop corner stays free for the delivered fan.
        pottery(5.032f,3.811f,.917f,0x70b5c1);
        pottery(5.961f,3.158f,.917f,0xff9f65);
        // Toast on a glazed breakfast plate, beside the left-hand cup.
        // The fan can still be delivered to the opposite corner.
        crock(5.021f,3.188f,.913f,.372f,.077f,.61f,1.04f,0x349994,0xfff6d9);
        cuboid(5.021f,3.184f,.996f,.292f,.279f,.058f,0xbc6232);
        cuboid(5.021f,3.184f,1.051f,.247f,.233f,.023f,0xffcb79);
        cuboid(5.046f,3.139f,1.073f,.091f,.084f,.034f,0xffeda4);
        indoor_flowers(7,.964f,1.067f,0xffac55);
        wall_clock(6,.548f,2.207f,0xb56a35);
    } else if(room==ROOM_NEIGHBOR) {
        bound_mat(IT_WOVEN_RUG,3.5f,3.5f,.017f,4.136f,2.474f,0xffe6cd);
        indoor_flowers(2,.947f,1.067f,0xff7c74);
        pottery(4.004f,3.831f,.917f,0x58bdd3);
        // A reading nook beside the bookcase. Keep the map tile clear.
        top_tile(IT_JOURNAL,4.069f,3.156f,.927f,.817f,.534f,0xffefd7);
    } else if(room==ROOM_IVY_HOUSE) {
        bound_mat(IT_WOVEN_RUG,7.5f,3.5f,.017f,4.28f,2.367f,0xd8f2ff);
        top_tile(IT_JOURNAL,7.33f,3.435f,.924f,1.12f,.756f,0xfffff6);
        indoor_flowers(6,.982f,1.083f,0xff88b4);
        pottery(8.11f,3.121f,.922f,0x75dfa8);
        // A pair of samples on the sideboard.
        crock(8.05f,1.07f,1.067f,.145f,.48f,.85f,.48f,0x71a8cd,0xc6f7ff);
        crock(7.827f,1.156f,1.067f,.114f,.35f,.85f,.41f,0xf29384,0xffe7a7);
    } else if(room==ROOM_RANCH_HOUSE) {
        bound_mat(IT_WOVEN_RUG,7.5f,3.5f,.017f,4.32f,2.58f,0xe4d584);
        top_tile(IT_JOURNAL,6,.93f,1.073f,.85f,.629f,0xfff5ce);
        crock(7.676f,3.328f,.912f,.214f,.454f,.921f,.637f,0xf9f4cd,0x6dafe2);
        pottery(7.136f,3.673f,.912f,0x70b480);
        pottery(7.878f,3.701f,.912f,0xee9769);
        indoor_flowers(8,1,1.067f,0xffda39);
    } else if(room==ROOM_CISSYS_HOUSE) {
        bound_mat(IT_WOVEN_RUG,3.5f,3.5f,.017f,4.17f,2.47f,0x7ed4ff);
        // Senta is proud of the Mikan Gym. Two banners bearing its
        // hot spring seal flank the television and the trophy.
        for(int j=0;j<2;j++)
            spring_crest(room_x(2+2*j),room_z(.568f),1.418f,.495f,1.278f);
        cuboid(2,1,1.067f,.479f,.414f,.092f,0x783b2c);
        crock(2,1,1.164f,.119f,.267f,1,.79f,0xd68b27,0xf8dc6c);
        crock(2,1,1.418f,.278f,.373f,.236f,1,0xffbe34,0x924628);
        top_tile(IT_SEA_MAP,3.224f,3.64f,.924f,.903f,.761f,0xfffaee);
        pottery(3.984f,3.36f,.912f,0x64beea);
    }
}
#pragma GCC pop_options

static void wood_trim(float x,float z,float y,float w,float d,float h) {
    cuboid(x,z,y,w,d,h,0x8d5437);
    cuboid(x,z,y+h-.026f,w+.018f,d+.018f,.037f,0xd9975a);
}

#pragma GCC push_options
#pragma GCC optimize ("Os")

// A dark inset follows the chamfered bezel. The glass stands forward in
// the middle, catching a cooler reflection along the top of the tube.
static void tube_face(float x,float z,float y,float w,float h,Color trim,bool pc) {
    float u=room_x(x),v=room_z(z),a=w*CELL*.5f,b=h*.5f;
    Color edge=pc?0x928175:0x1a1c36;
    Color glass=pc?0x2c424d:0x242150;
    if(count+25>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float sx=i<1 || i>4?-1:1,sy=i<3 || i>6?1:-1;
        float rx=sx*(a-((i&2)?0:.07f)),ry=sy*(b-((i&2)?.067f:0));
        vertex(P(u+rx,y+ry,v),shade(trim,sy>0?255:201));
        vertex(P(u+.922f*rx,y+.914f*ry,v+.041f),shade(edge,sy>0?176:240));
        vertex(P(u+.868f*rx,y+.852f*ry,v+.024f),sy>0?glass:pc?0x59838a:0x4656a2);
    }
    vertex(P(u,y,v+.059f),pc?0x384f61:0x2f396c);
    for(int i=0;i<8;i++) {
        int a=k+3*i,b=k+3*((i+1)&7);
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+2,b+2,k+24);
    }
    float l=u-a*.689f,t=y+b*.647f;
    quad(P(l,t,v+.047f),P(l+a*.927f,t,v+.074f),
         P(l+a*.817f,t-.027f,v+.074f),P(l-.022f,t-.031f,v+.047f),pc?0x8ebcc0:0x7784c4);
}

static void tube_set(float x,float z,float y,bool pc) {
    Color shell=pc?0xe8ddc1:0x454c70,edge=pc?0xab9e87:0x212340;
    float w=pc?.716f:.903f,d=pc?.498f:.61f,h=pc?.718f:.86f,front=z+d*.5f;
    cuboid(x,z,y,w-.11f,d-.08f,.065f,edge);
    cuboid(x,z-.057f,y+.145f,w-.188f,d+.073f,h-.21f,edge);
    cuboid(x,z+.02f,y+.058f,w-.071f,d-.104f,h-.09f,shell);
    cuboid(x,front-.09f,y+.074f,w,.18f,h-.066f,shell);
    tube_face(x,front+.013f,y+.52f*h+.076f,w-.057f,h-.196f,shell,pc);
    float v=room_z(front+.014f);
    if(!near_furniture(x,z)) {
        wall(room_x(x+w*.5f-.102f),y+.105f,v,.046f,.039f,0xff5f33);
        if(pc)cuboid(x,front+.126f,y,.556f,.209f,.063f,0xf7efdd);
        return;
    }
    for(int j=0;j<4;j++)
        wall(room_x(x-w*.5f+.066f),y+.083f+j*.021f,v,.221f,.012f,edge);
    for(int j=0;j<3;j++)
        cuboid(x+w*.5f-.083f-j*.062f,front+.007f,y+.105f,.04f,.026f,.038f,
               j==0?0xff6931:j==2?0xa1a6ba:edge);
    float sx=room_x(x)+(eye_x>room_x(x)?1:-1)*((w-.071f)*CELL*.5f+.009f);
    for(int j=0;j<3;j++) {
        float t=y+h-.139f-.047f*j,l=room_z(z-.128f);
        quad(P(sx,t,l),P(sx,t,l+.198f),P(sx,t-.02f,l+.198f),P(sx,t-.02f,l),edge);
    }
    if(!pc)return;
    // Group the keys into rows and leave clearance for the mouse.
    cuboid(x,front+.137f,y,.566f,.211f,.055f,0xb09a85);
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)
        cuboid(x-.174f+j*.181f,front+.075f+.056f*i,y+.054f,j==2?.125f:.158f,
               .048f,.034f,i==2 && j==2?0x5c9b9c:0xfff1d6);
    cuboid(x+.405f,front+.126f,y,.139f,.203f,.018f,0x527786);
    cushion(x+.405f,front+.125f,y+.018f,.096f,.143f,.078f,0xe5dcc7);
}

static void tv_stand(float x) {
    if(!room_visible(x,1,.83f,1.57f))return;
    floor_rect(room_x(x-.5f),.023f,room_z(.659f),1.277f,1.081f,0x593125);
    for(int i=-1;i<=1;i+=2) {
        cuboid(x+.381f*i,1,.001f,.108f,.659f,.122f,0x562d24);
        cuboid(x+.438f*i,1,.154f,.089f,.772f,.419f,0x97533a);
    }
    cuboid(x,.68f,.129f,.902f,.069f,.449f,0x452536);
    cuboid(x,1,.104f,.965f,.811f,.087f,0xb0693a);
    wood_trim(x,1,.549f,.991f,.826f,.105f);
    // The console rests inside the open bay. A deep cartridge slot
    // and a pair of controller ports are visible from the low camera.
    cuboid(x-.071f,1.157f,.191f,.523f,.422f,.104f,0x797686);
    cuboid(x-.071f,1.164f,.282f,.492f,.387f,.051f,0xe4d8c8);
    cuboid(x-.071f,1.11f,.329f,.287f,.061f,.039f,0x43374f);
    cuboid(x-.071f,1.105f,.354f,.236f,.061f,.091f,0x684c93);
    for(int j=-1;j<=1;j+=2) {
        wall(room_x(x-.128f+j*.126f),.215f,room_z(1.373f),.126f,.046f,0x30263c);
        cuboid(x+.293f,1.168f,.296f+.104f*j,.143f,.352f,.091f,j>0?0x478b9f:0xd77642);
    }
    tube_set(x,.982f,.665f,false);
}

// Recessed shelves and short rows of actual spines. The two brass pulls
// sit below the lowest shelf. Other cabinets use the same drawer joinery.
static void drawer_face(float x,float z,float y,float w,float h,Color wood) {
    if(!near_furniture(x,z)) {
        float u=room_x(x),v=room_z(z+.042f),l=w*CELL*.5f;
        gradient(P(u-l,y+h,v),P(u+l,y+h,v),P(u+l,y,v),P(u-l,y,v),
                 wood,shade(wood,164));
        wall(u-.092f,y+h*.402f,v+.016f,.184f,.066f,0xffca64);
        return;
    }
    cuboid(x,z,y,w,.081f,h,wood);
    float u=room_x(x),v=room_z(z+.052f),l=w*CELL*.444f,t=y+h*.87f;
    gradient(P(u-l,t,v),P(u+l,t,v),P(u+l,y+.028f,v),P(u-l,y+.028f,v),
             shade(wood,222),shade(wood,182));
    float y0=y+h*.488f;
    wall(u-.107f,y0-.051f,v+.01f,.214f,.099f,0x6c3925);
    cuboid(x,z+.081f,y0-.023f,.132f,.077f,.064f,0xffce68);
}
static void cabinet(float x,float w,float d,float h,Color finish,bool books) {
    if(!room_visible(x,1,.5f*h,h*.54f+1))return;
    float front=1+d*.5f;
    floor_rect(room_x(x-w*.5f-.012f),.025f,room_z(1-d*.5f),w*CELL+.047f,d*CELL+.09f,0x532d24);
    cuboid(x,1,.014f,w-.109f,d-.083f,.106f,0x643529);
    cuboid(x,.944f,.109f,w-.062f,d-.18f,h-.206f,0x452431);
    for(int i=-1;i<=1;i+=2)cuboid(x+.5f*i*(w-.084f),1,.09f,.073f,d-.014f,h-.154f,finish);
    wood_trim(x,1,h-.106f,w,d,.092f);
    if(!books) {
        int drawers=h>1.5f?4:3;
        float step=(h-.213f)/drawers;
        for(int i=0;i<drawers;i++)
            drawer_face(x,front-.052f,.119f+i*step,w-.174f,step-.024f,finish);
        return;
    }
    for(int i=-1;i<=1;i+=2)
        drawer_face(x+i*(w-.146f)*.25f,front-.052f,.126f,(w-.19f)*.5f,.351f,finish);
    static const Color covers[]={0x387995,0xd95d35,0xcb963e,0x40725e,0x884561,0x2e426e,0xe1bd76};
    float step=(h-.603f)/3,bw=(w-.183f)/6;
    bool near=near_furniture(x,1);
    for(int j=0;j<3;j++) {
        float base=.505f+j*step;
        cuboid(x,1.026f,base,w-.09f,d-.028f,.065f,finish);
        int n=(int)x+j*2;
        // A pair of field guides lies flat on one shelf. The gap above
        // them shows the back of the case between the uprights.
        bool stack=n%3==0;
        for(int i=0;i<(stack?3:6);i++) {
            float u=x+(i-2.5f)*bw,v=front-.049f-((i+n)%3)*.015f;
            float height=step*(.49f+.079f*((i*3+n)%5));
            Color color=covers[(n+i)%7];
            if(!near) {
                wall(room_x(u-bw*.47f),base+.066f,room_z(v),bw*CELL*.94f,height,color);
                if(i%3!=1)continue;
            } else cuboid(u,v-.128f,base+.066f,bw-.008f,.259f,height,color);
            float at=(i+n)%3==0?.31f:.846f;
            wall(room_x(u-bw*.356f),base+height*at,room_z(v+.01f),
                 bw*.896f,.036f,i&1?0xfce4aa:0xffc856);
        }
        if(stack)for(int i=0;i<2;i++) {
            float u=x+.196f+.022f*i,y=base+.067f+.115f*i;
            cuboid(u,front-.187f,y,.346f,.267f,.114f,i?0x337b93:0x983531);
            if(near)wall(room_x(u-.128f),y+.024f,room_z(front-.045f),.332f,.061f,0xf1d39c);
        }
    }
}
static void dresser(float x) {
    cabinet(x,.974f,.77f,1.044f,0xe18946,false);
    top_tile(IT_KOA,x,1,1.052f,.96f,.76f,0xfff7d9);
}

// Four rails form the lip of the sink. The lining slopes down from
// this rim to the drain inside the cabinet.
static void kitchen(bool fridge) {
    if(!room_visible(.975f,1,1,2.64f))return;
    floor_rect(room_x(-.494f),.022f,room_z(.581f),CELL*(fridge?2.998f:1.997f),1.226f,0x644133);
    for(int i=0;i<2;i++) {
        cuboid(i,1,0,.921f,.822f,.115f,i?0x603323:0x343849);
        float f=room_z(1.452f),a=room_x(i-.494f),b=room_x(i+.494f);
        room_surface(i?IT_SINK:IT_STOVE,P(a,.93f,f),P(b,.93f,f),P(b,.097f,f),P(a,.097f,f),
                     0xffffff,0xe7d7c9);
        float edge=eye_x>room_x(i)?b:a;
        gradient(P(edge,.942f,f),P(edge,.942f,f-1.141f),P(edge,.094f,f-1.141f),P(edge,.094f,f),
                 i?0xbb7847:0xb4bfc0,i?0x633f38:0x65747e);
        cuboid(i,.579f,.941f,.993f,.069f,.238f,0xf8ecd3);
    }
    cuboid(0,1.473f,.654f,.826f,.062f,.069f,0x344459);
    cuboid(0,1.503f,.693f,.812f,.053f,.047f,0xdfdbcc);
    cuboid(0,1.002f,.907f,1,.937f,.084f,0xfff3cc);
    bool close=near_furniture(1,1);
    if(!close)top_tile(IT_HOB,0,1.002f,1.005f,.993f,.923f,0xffffff);
    else {
        // Steel oven door, inset smoked glass and raised cabinet slats.
        cuboid(0,1.462f,.162f,.821f,.047f,.442f,0x94a9b1);
        float f=room_z(1.499f);
        gradient(P(room_x(-.372f),.559f,f),P(room_x(.372f),.559f,f),
                 P(room_x(.372f),.22f,f),P(room_x(-.372f),.22f,f),0x142239,0x425066);
        quad(P(room_x(-.241f),.518f,f+.012f),P(room_x(-.147f),.518f,f+.012f),
             P(room_x(-.307f),.273f,f+.012f),P(room_x(-.362f),.273f,f+.012f),0x51647b);
        for(int i=-1;i<=1;i+=2) {
            float cx=1+i*.241f;
            cuboid(cx,1.462f,.157f,.446f,.051f,.718f,0xcb8042);
            wall(room_x(cx-.177f),.236f,f,.354f*CELL,.415f,0x854327);
            for(int j=0;j<4;j++)
                cuboid(cx,1.507f,.26f+.103f*j,.339f,.051f,.061f,0xdd904e);
        }
    }
    if(close)for(int i=-1;i<=1;i+=2) {
        cuboid(.227f*i,1.476f,.765f,.077f,.071f,.089f,0x57667c);
        cuboid(.397f*i,1.476f,.765f,.077f,.071f,.089f,0x404e63);
        for(int j=-1;j<=1;j+=2) {
            float u=.248f*i,v=1.01f+.214f*j;
            disc(room_x(u),1.002f,room_z(v),.217f,.217f,0x45516a);
            disc(room_x(u),1.014f,room_z(v),.142f,.142f,0x8d9494);
            cuboid(u,v,1.018f,.359f,.048f,.043f,0x263449);
            cuboid(u,v,1.018f,.047f,.365f,.043f,0x263449);
        }
    }
    // A teal enamel saucepan and its fitted lid on the rear burner.
    crock(.24f,.793f,close?1.056f:1.007f,.268f,close?.233f:.282f,.84f,1,0x298a94,0x103b5b);
    crock(.24f,.793f,1.281f,.271f,.073f,1,.43f,0xbce0d0,0xd1f2d4);
    cuboid(.24f,.793f,1.351f,.105f,.083f,.062f,0x273b49);
    cuboid(-.056f,.793f,1.214f,.269f,.077f,.053f,0x31374b);

    cuboid(1,.664f,.919f,1,.229f,.089f,0xb6cccb);
    cuboid(1,1.405f,.919f,1,.134f,.092f,0xe1e6d8);
    cuboid(.566f,1.059f,.919f,.131f,.564f,.092f,0xd0dfda);
    cuboid(1.352f,1.059f,.919f,.296f,.564f,.092f,0xd0dfda);
    for(int i=0;i<5;i++)cuboid(1.353f,.855f+.097f*i,1.009f,.211f,.034f,.021f,0x87999c);
    float u=room_x(.918f),v=room_z(1.058f);
    floor_rect(u-.298f,.76f,v-.283f,.596f,.566f,0x84a3ad);
    for(int i=-1;i<=1;i+=2) {
        gradient(P(u-.371f,1.005f,v+.366f*i),P(u+.371f,1.005f,v+.366f*i),
                 P(u+.293f,.756f,v+.28f*i),P(u-.293f,.756f,v+.28f*i),0xc6dbd8,0x477182);
        gradient(P(u+.371f*i,1.005f,v-.366f),P(u+.371f*i,1.005f,v+.366f),
                 P(u+.293f*i,.756f,v+.28f),P(u+.293f*i,.756f,v-.28f),0x869fa8,0x384e65);
        cuboid(1+.071f*i,1.495f,.714f,.061f,.094f,.112f,0x634031);
    }
    disc(u,.775f,v,.074f,.074f,0x2f455c);
    cuboid(.914f,.686f,1.0f,.068f,.066f,.353f,0x69838c);
    cuboid(.914f,.823f,1.337f,.072f,.335f,.065f,0xfef7df);
    cuboid(.914f,.965f,1.232f,.073f,.064f,.139f,0xa4b8b5);
    for(int k=0;k<2;k++)
        cuboid(.747f+.33f*k,.708f,1.015f,.079f,.096f,.083f,k?0x4685b4:0xde5538);
    if(!fridge)return;
    cuboid(2,1,.006f,.932f,.811f,.104f,0x535556);
    bindings(IT_FRIDGE,room_x(1.522f),room_z(.54f),.091f,.956f*CELL,.92f*CELL,1.944f,0xe3e4ce);
    cuboid(2,1,2.024f,.96f,.918f,.048f,0xfff5da);
    cuboid(2,1.453f,1.359f,.946f,.052f,.037f,0x62757f);
    for(int i=0;i<2;i++) {
        float y=i?1.53f:.842f;
        cuboid(1.664f,1.475f,y,.063f,.069f,i?.257f:.419f,0x506471);
        cuboid(1.653f,1.502f,y+.016f,.041f,.044f,i?.241f:.399f,0xb4cac5);
    }
    if(close) {
        float f=room_z(1.473f);
        quad(P(room_x(1.872f),1.214f,f),P(room_x(2.224f),1.248f,f),
             P(room_x(2.247f),.832f,f+.016f),P(room_x(1.897f),.8f,f+.016f),0xffdc97);
        for(int i=0;i<3;i++)wall(room_x(1.944f),1.093f-i*.082f,f+.034f,
                                 i==2?.164f:.246f,.024f,0xbf7246);
    }
    cuboid(2.037f,1.487f,1.203f,.098f,.046f,.118f,0xe74023);
    cuboid(2.214f,1.473f,1.801f,.168f,.035f,.067f,0x579394);
}

// The delivered fan rests on the dining table below Mom's face.
// Its open guard is shallow enough to see the curved blades edge-on.
static void table_fan(float x,float z,float y) {
    float u=room_x(x),v=room_z(z),h=y+.663f;
    crock(x,z,y,.315f,.084f,1,.793f,0xc9412b,0xf88753);
    cuboid(x,z+.144f,y+.08f,.105f,.061f,.036f,0xffef95);
    cuboid(x,z-.082f,y+.068f,.084f,.094f,.604f,0xcb452e);
    cuboid(x,z-.084f,h-.142f,.211f,.166f,.252f,0xb93d32);
    if(count+33>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float a=dx[i],b=dz[i];
        vertex(P(u+.369f*a,h+.369f*b,v-.077f),0xbb382d);
        vertex(P(u+.369f*a,h+.369f*b,v+.086f),b>0?0xffbd6c:0xe65332);
        vertex(P(u+.327f*a,h+.327f*b,v+.086f),0xffdec0);
        vertex(P(u+.091f*a,h+.091f*b,v+.169f),0xff9d59);
    }
    vertex(P(u,h,v+.203f),0xffd661);
    for(int i=0;i<8;i++) {
        int a=k+4*i,b=k+4*((i+1)&7);
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+3,b+3,k+32);
    }
    for(int i=0;i<8;i++) {
        float a=dx[i],b=dz[i];
        if(i&1) {
            Pt l=P(u+.262f*a+.15f*b,h+.262f*b-.15f*a,v);
            Pt r=P(u+.234f*a-.108f*b,h+.234f*b+.108f*a,v+.032f);
            quad(P(u+.031f*b,h-.031f*a,v),l,r,P(u-.084f*b,h+.084f*a,v+.035f),0xf05d26);
            tri(l,P(u+.33f*a,h+.33f*b,v-.015f),r,0xffaa45);
        }
        quad(P(u+.33f*a+.011f*b,h+.33f*b-.011f*a,v+.084f),
             P(u+.33f*a-.011f*b,h+.33f*b+.011f*a,v+.084f),
             P(u+.081f*a-.01f*b,h+.081f*b+.01f*a,v+.179f),
             P(u+.081f*a+.01f*b,h+.081f*b-.01f*a,v+.179f),0xffefd4);
    }
}

// The dining runner reaches the front of the apron and folds over the
// edge, finishing with an ochre woven stripe.
static void dining_frame(float x,float z,float w,float d,bool runner) {
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2) {
        float a=x+i*(w*.5f-.154f),b=z+j*(d*.5f-.155f);
        disc(room_x(a),.031f,room_z(b),.149f,.112f,0x694537);
        joinery(a,b,.697f,.092f,0xb26b37);
    }
    cuboid(x,z,.626f,w-.198f,d-.21f,.169f,0x84422b);
    cuboid(x,z,.754f,w-.034f,d-.037f,.083f,0xad683e);
    cuboid(x,z,.829f,w+.011f,d+.011f,.057f,0xf6bd6e);
    if(!runner)return;
    float v=room_z(z+d*.5f),u=room_x(x),r=w*CELL*.156f;
    gradient(P(u-r,.899f,v+.018f),P(u+r,.899f,v+.018f),
             P(u+r,.537f,v+.043f),P(u-r,.537f,v+.043f),0x328382,0x125159);
    wall(u-r,.588f,v+.053f,r*2,.041f,0xffd382);
    for(int i=-1;i<=1;i+=2)
        wall(u+r*i-.022f,.534f,v+.066f,.042f,.362f,0xffcb72);
    for(int j=-2;j<=2;j++)
        wall(u+r*j*.405f-.024f,.488f,v+.054f,.048f,.059f,0xffecb4);
}

static void table(float x,float z,float w,float d) {
    dining_frame(x,z,w,d,true);
    top_tile(IT_TABLE_TOP,x,z,.902f,w,d,0xfff9ea);
    for(int side=-1;side<=1;side+=2)for(int seat=-1;seat<=1;seat+=2) {
        float u=x+side*1.5f,v=z+.5f*seat;
        if(!room_visible(u,v,.477f,.913f))continue;
        disc(room_x(u),.028f,room_z(v),.422f,.368f,0x674b38);
        if(!near_furniture(u,v)) {
            for(int j=-1;j<=1;j+=2) {
                cuboid(u+.228f*side,v+.199f*j,0,.064f,.067f,.91f,0x8f502d);
                cuboid(u-.15f*side,v+.185f*j,0,.073f,.071f,.353f,0x92562c);
            }
            cuboid(u+.023f*side,v,.298f,.468f,.482f,.119f,0xe69c4c);
            cuboid(u+.234f*side,v,.774f,.094f,.522f,.133f,0xf6bd69);
            continue;
        }
        // Rear stiles rise from the floor to the crest rail.
        float rear=u+.235f*side;
        for(int i=-1;i<=1;i+=2) {
            cuboid(rear,v+i*.201f,0,.068f,.068f,.927f,0x894629);
            joinery(u-.155f*side,v+i*.19f,.366f,.055f,0xac663d);
        }
        cuboid(u+.028f*side,v,.318f,.457f,.476f,.061f,0x9c522c);
        cushion(u+.028f*side,v,.373f,.482f,.497f,.081f,0xf5b362);
        cuboid(rear,v,.652f,.053f,.468f,.051f,0x9e5534);
        cuboid(rear,v,.742f,.061f,.147f,.107f,0xc9753a);
        cuboid(rear,v,.808f,.081f,.515f,.101f,0xae5e2d);
        cuboid(rear,v,.903f,.091f,.551f,.046f,0xf6bd69);
    }
}
#pragma GCC pop_options
