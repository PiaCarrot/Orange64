// All fronts face the street. Use shared joinery across the village but
// keep the shape, foundation and roof line of each landmark distinct.
static void yam_gable(float x,float y,float z,float w,float h,float depth,int side,bool dormer) {
    float a=x-w,b=x+w,n=z-depth,s=z;
    Pt peak=P(x,y+h,s),rear=P(x,y+h,n);
    float overhang=dormer?.063f:.17f;
    if(eye_x>x-w*.9f || eye_y>y)
        yam_face(4,side,peak,rear,P(b,y,n),P(b,y,s),0xfff0e7,0xd69e97);
    if(eye_x<x+w*.9f || eye_y>y)
        yam_face(4,side,rear,peak,P(a,y,s),P(a,y,n),0xfffffe,0xe8c1b2);
    for(int i=0;i<2;i++) {
        float f=i?s-.07f:n+.07f;
        if((i && eye_z<n) || (!i && eye_z>s))continue;
        Pt l=P(a,y,f),r=P(b,y,f),t=P(x,y+h,f);
        // Map the centre of the loft texture to the peak rather than
        // shearing the window as the gable narrows.
        T3DVertPacked *v=next_quad(YAM_BASE+14);
        put_corner(v,0,t,0xf5dfc7,16*32,8);
        put_corner(v,1,r,0xf8e1cd,31*32,31*32);
        put_corner(v,2,t,0xf5dfc7,16*32,8);
        put_corner(v,3,l,0xf8e1cd,8,31*32);
        float o=i?s:n;
        for(int k=-1;k<=1;k+=2) {
            float u=x+k*w;
            quad(P(x,y+h+.035f,o),P(u,y+.035f,o),
                 P(u,y-overhang,o),P(x,y+h-overhang,o),0x4c2a23);
        }
    }
    if(!dormer && eye_z>z && yam_sq(x-eye_x,z-eye_z)<37*37) {
        float m=z+.034f;
        wall(x-.082f,y,m,.164f,h-.06f,0x573127);
        wall(x-w*.67f,y+h*.301f,m,1.34f*w,.14f,0x523124);
        for(int k=-1;k<=1;k+=2) {
            float u=x+k*w*.49f;
            wall(u-.06f,y,m,.12f,h*.51f,0x65382a);
        }
        yam_front(light.lamps>68?2:1,32,x-.28f*w,y+.035f,z+.06f,w*.56f,.594f*h,0xffefd9);
    }
    // At this distance the edge trims are narrower than a pixel.
    if(yam_sq(x-eye_x,z-eye_z)>42*42)return;
    box(a,y-.15f,n,2*w,.15f,depth,0x482c25);
    if(!dormer)box(x-.129f,y+h-.04f,n-.06f,.258f,.17f,depth+.12f,side?0x7d2d27:0x9d4b2d);
}
static void yam_house(const YamSpot *s,int id,float d2) {
    float x=s->x,z=s->z,y=yam_height(x,z);
    bool clinic=s->kind==YAM_CLINIC,mart=s->kind==YAM_MART;
    bool emily=id==YAM_EMILY,ralph=id==YAM_RALPH;
    bool rich=d2<26*26;
    bool varied=emily || id==7 || id==9;
    int upper=light.lamps>68?2:1;
    float w=3.83f,a=x-w,b=x+w,roof=emily?8.87f:clinic?7.18f:ralph?6.86f:mart?5.47f:
        5.35f+(id%3)*.64f;
    float depth=(id==3 || id==4 || id==5 || id==9)?7.85f:id==10?7.92f:14.96f;
    float n=z-depth,f=z-.08f,ground=emily?2.58f:ralph?2.08f:clinic?.86f:.63f;
    float side=eye_x>=x?b:a;
    float face=eye_z<z-depth*.5f?n:f;
    int stories=emily || clinic?3:2;
    int tone=varied || clinic?0:32;
    Color tint=ralph?0xffd2bd:mart?0xe6eced:0xfffaf1;
    // Side foundations follow the grade down to the path. A darker sill
    // gives both adjoining houses a legible bottom edge at long distance.
    if(eye_x>b || eye_x<a)
        yam_face(3,tone,P(side,y+ground,n),P(side,y+ground,f),P(side,y-.25f,f),
                 P(side,y-.25f,n),0xb6a5a3,0x88797d);
    yam_front(3,tone,a,y-.35f,face,w*2,ground+.35f,ralph?0xd49475:0xe8d9cc);
    float ht=(roof-ground)/stories;
    for(int j=0;j<stories;j++) {
        float h=y+ground+j*ht;
        if(eye_x>b || eye_x<a) {
            int spans=rich?(depth>10?4:3):2;
            for(int k=0;k<spans;k++) {
                float z0=n+(f-n)*k/spans,z1=n+(f-n)*(k+1)/spans;
                yam_face(upper,(k&1)*32,P(side,h+ht,z0),P(side,h+ht,z1),
                         P(side,h,z1),P(side,h,z0),0xc5b6a7,0xded1c6);
            }
        }
        int bays=clinic?3:rich || emily || ralph?3:2;
        for(int k=0;k<bays;k++) {
            bool glazed=upper==1 && ((clinic && k==1) || (mart && !j));
            yam_front(glazed?15:upper,glazed?0:((j+k+id)&1)*32,a+2*w*k/bays,h,
                      face,2*w/bays,ht,tint);
        }
    }
    int tile=ralph || id==7 || id==5 || clinic?32:0;
    float e=y+roof;
    if(varied || clinic) {
        // Long, cross-gabled roof. Loft dormers break up its front slope.
        float m=z-fminf(5.7f,depth*.5f);
        float rise=emily?2.88f:2.36f;
        float u=a-.18f,v=b+.18f;
        yam_face(4,tile,P(u,e+rise,m),P(v,e+rise,m),P(v,e,z+.44f),P(u,e,z+.44f),0xfff4e0,0xefa78e);
        yam_face(4,tile,P(u,e+rise,m),P(v,e+rise,m),P(v,e,n-.49f),P(u,e,n-.49f),0xebc1b2,0xac8b84);
        for(int k=0;k<2;k++) {
            float q=k?u:v;
            tri(P(q,e,n-.49f),P(q,e+rise,m),P(q,e,z+.44f),0x734c39);
        }
        if(d2<=42*42) {
            box(u,e-.22f,n-.49f,v-u,.21f,depth+.93f,0x593025);
            box(u-.02f,e+rise-.07f,m-.12f,v-u+.04f,.18f,.24f,0x954432);
        }
        yam_gable(x,e+.04f,z+.56f,clinic?2.1f:1.45f,clinic?2.83f:2.1f,4.55f,tile,true);
        if(rich)for(int side=-1;side<=1;side+=2)
            yam_gable(x+2.81f*side,e+.08f,z+.17f,.74f,1.17f,2.68f,tile,true);
    } else yam_gable(x,e,z+.32f,4.04f,ralph?3.8f:2.8f,depth+.63f,tile,false);
    if(d2<38*38) {
        float u=x+(ralph?1.49f:-2.38f);
        box(u,e+.21f,n+1.65f,.77f,3.13f,.82f,0x8d4a35);
        box(u-.1f,e+3.32f,n+1.55f,.97f,.23f,1.02f,0xbf8158);
        if(eye_z>=f) {
            // Projecting beams and timber sills throw real shadows across
            // the cream infill. Narrow joists outline the two corners.
            if(rich) {
                for(int s=-1;s<=1;s+=2)
                    box(x+s*(w-.098f)-.087f,y+ground-.04f,z-.17f,.174f,roof-ground,.19f,0x542d25);
                for(int k=0;k<stories;k++)
                    box(a-.065f,y+ground+k*ht-.063f,z-.16f,2*w+.13f,.145f,.263f,0x643a28);
            }
            yam_front(5,ralph || clinic?32:0,x-1.41f,y,z,2.82f,3.04f,0xffffff);
            box(x-1.04f,y+.005f,z-.15f,2.08f,.116f,.5f,0xbb9b81);
            if(clinic || mart) {
                Color cap=clinic?0xc63546:0x28799c;
                box(a,y+2.91f,z-.13f,2*w,.54f,.59f,cap);
                box(a,y+2.98f,z+.46f,2*w,.104f,.04f,0xffead3);
                box(x-1.81f,y+2.8f,z+.15f,3.62f,.19f,.76f,0x613330);
                yam_front(13,clinic?0:32,x-.78f,y+2.89f,z+.62f,1.56f,1.56f,0xffffff);
                if(rich)for(int s=-1;s<=1;s+=2) {
                    float post=x+s*1.58f;
                    box(post-.085f,y,z+.54f,.17f,2.91f,.17f,0x46242a);
                    box(post-.22f,y+.03f,z+.41f,.44f,.82f,.44f,0xc4ada0);
                }
            } else if(rich) {
                for(int s=-1;s<=1;s+=2) {
                    float u=x+2.61f*s;
                    if(ground>1.74f)
                        yam_front(upper,32,u-.91f,y+.39f,z,1.82f,1.72f,0xffe7cd);
                    box(u-.74f,y+.13f,z-.05f,1.48f,.49f,.48f,0x884225);
                    yam_sprays(u,z+.2f,true,1.27f);
                }
            }
        }
    }
}

static void yam_church(float x,float z,float d2) {
    float y=yam_height(x,z),a=x-4.16f,b=x+4.16f,n=z-9.43f,f=z-.44f;
    float h=y+5.43f;
    float side=eye_x>x?b:a;
    yam_face(3,32,P(side,h,n),P(side,h,f),P(side,y-.17f,f),P(side,y-.17f,n),0xccac8b,0x9f805f);
    for(int k=0;k<2;k++) {
        float v=k?f:n;
        yam_front(3,32,a,y-.22f,v,b-a,5.65f,0xffefd0);
        tri(P(a,h,v),P(x,h+2.1f,v),P(b,h,v),0xf5c996);
    }
    for(int k=-1;k<=1;k+=2) {
        float u=x+k*4.43f;
        yam_face(4,0,P(x,h+2.22f,n-.2f),P(x,h+2.22f,f+.22f),
                 P(u,h,f+.22f),P(u,h,n-.2f),0xba865e,0x66442e);
        quad(P(x,h+2.25f,f+.23f),P(u,h,f+.23f),P(u,h-.2f,f+.23f),P(x,h+2.05f,f+.23f),0x794732);
    }
    box(x-2.53f,h-.18f,z-3.94f,5.06f,3.74f,3.92f,0xeabf8c);
    float tower=eye_z<z-1.86f?z-3.96f:z+.02f;
    tex(YAM_BASE+6,0,0,64,32,P(x-2.53f,h+3.56f,tower),P(x+2.53f,h+3.56f,tower),
        P(x+2.53f,h+.84f,tower),P(x-2.53f,h+.84f,tower),0xfff2da,0xfff1ce);
    // The ridge and the bridge look straight across the short walls.
    // Carry two of the three belfry arches around each visible corner.
    if(fabsf(eye_x-x)>2.53f) {
        float u=x+(eye_x>x?2.56f:-2.56f);
        tex(YAM_BASE+6,1,0,43,32,P(u,h+3.56f,z-3.95f),P(u,h+3.56f,z),
            P(u,h+.84f,z),P(u,h+.84f,z-3.95f),0xeac59d,0xdca876);
    }
    box(x-2.67f,h+.56f,z-4.06f,5.34f,.32f,4.31f,0x915431);
    float t=h+3.56f;
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*2.8f;
        yam_face(4,0,P(x,t+1.77f,z-4.2f),P(x,t+1.77f,z+.29f),P(u,t,z+.29f),P(u,t,z-4.2f),0xa76a4e,0x5f3522);
        tri(P(x,t+1.76f,tower),P(x,t,tower),P(u,t,tower),0xf6d49e);
        quad(P(x,t+1.85f,z+.3f),P(u,t+.09f,z+.3f),P(u,t-.19f,z+.3f),P(x,t+1.58f,z+.3f),0x73452b);
    }
    box(x-.086f,t+1.59f,z-.59f,.172f,1.86f,.17f,0x644435);
    box(x-.65f,t+2.72f,z-.59f,1.3f,.16f,.17f,0x644435);
    if(eye_z<f || d2>56*56)return;
    // Stepped hood mould around the red church doors.
    for(int k=0;k<10;k++) {
        float u=k*.31415926f,v=u+.31415926f,h=y+2.91f;
        float r=1.69f,R=2.18f;
        quad(P(x+cosf(u)*r,h+sinf(u)*r,z-.34f),P(x+cosf(v)*r,h+sinf(v)*r,z-.34f),
             P(x+cosf(v)*R,h+sinf(v)*R,z-.28f),P(x+cosf(u)*R,h+sinf(u)*R,z-.28f),
             k&1?0xd39767:0xe0ac7d);
    }
    yam_front(5,32,x-2.2f,y+.39f,z-.38f,4.4f,4.41f,0xfffff2);
    for(int j=0;j<4;j++)
        box(x-1.84f,y-.03f,z-.5f,3.68f,.18f*(4-j),.58f+j*.37f,0xf4e9d9);
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*3.2f;
        box(x+s*1.89f-.15f,y+.5f,z-.42f,.30f,2.52f,.18f,0xe7ad79);
        box(u-.82f,y-.04f,z-.44f,1.64f,.54f,.48f,0xbf824d);
        if(d2<27*27) {
            // Set both shrubs on the sill. The street in front is
            // a full walking lane and Tony waits on its eastern end.
            yam_crown(u,y+.68f,z-.39f,.81f,.92f,0xe2e68e,d2<19*19);
            yam_sprays(u,z+.13f,true,.69f);
        }
    }
}
static void yam_town_homes(void) {
    for(int i=1;i<YAM_LANDMARKS;i++) {
        const YamSpot *s=yam_spots+i;
        if(i>10 && s->kind!=YAM_SIGN && s->kind!=YAM_CAVE)continue;
        float x=s->x,z=s->z,h=yam_height(x,z);
        if(i<=10) {
            if(!air_visible(x,h+4,z-4,9.5f,69))continue;
            float d=yam_sq(x-eye_x,z-eye_z);
            if(s->kind==YAM_CHURCH)yam_church(x,z,d);
            else yam_house(s,i,d);
        } else if(s->kind==YAM_SIGN && air_visible(x,h+1,z,1.3f,34)) {
            box(x-.088f,h-.06f,z-.1f,.176f,1.56f,.19f,0x70442c);
            box(x-.73f,h+.79f,z-.15f,1.46f,.8f,.27f,0x683426);
            wall(x-.64f,h+.88f,z+.13f,1.28f,.61f,0xffd895);
            for(int k=0;k<3;k++)wall(x-.5f,h+1.03f+.14f*k,z+.144f,k==1?.72f:.92f,.05f,0x87452a);
        } else if(s->kind==YAM_CAVE && air_visible(x,h+2,z,5,48)) {
            // Cut a deep, curved mouth into the foot of the escarpment.
            for(int q=0;q<8;q++) {
                float u=q*.39269908f,v=u+.39269908f;
                Pt l=P(x+1.64f*cosf(u),h+.7f+2.39f*sinf(u),z+.16f);
                Pt r=P(x+1.64f*cosf(v),h+.7f+2.39f*sinf(v),z+.16f);
                tri(P(x,h-.02f,z+.17f),l,r,0x251c28);
                quad(l,r,P(x+2.47f*cosf(v),h+.64f+3.28f*sinf(v),z-.52f),
                     P(x+2.47f*cosf(u),h+.64f+3.28f*sinf(u),z-.52f),q&1?0x87644e:0x9b7c58);
            }
            wall(x-1.64f,h,z+.18f,3.28f,.78f,0x251c28);
        }
    }
}
// Cut single boards out of the existing timber page. Its painted one-pixel
// end joints are too wide at these lengths, so leave a narrow reveal between
// cuts instead. The same rows carry on under the conversation camera.
static void yam_boards(float w,float d,bool rose) {
    Color stain=rose?0xffefdc:0xf8f1ed;
    float end=w-.48f;
    floor_rect(.42f,-.031f,.42f,w-.84f,d-.84f,0x956241);
    for(int row=0;row*.8f<d-.96f;row++) {
        float z=.48f+.8f*row,v=fminf(d-.48f,z+.8f);
        if(!in_view(w*.5f,0,z,w*.51f))continue;
        float x=.48f;
        for(int i=0;x<end;i++) {
            unsigned h=yam_hash(row+1,i+(rose?0:4));
            float b=x+(i?4.38f:1.36f)+(h&15)*.17f;
            if(b>end-1.41f)b=end;
            if(in_view((x+b)*.5f,0,z+.4f,(b-x)*.5f+.44f)) {
                int line=(h>>6)&7;
                int u=(line&1)?8:((h>>9)&16);
                Color paint=shade(stain,228+((h>>10)&15));
                float edge=b<end?b-.049f:b;
                tex(YAM_BASE+12,u,line*4,15,3,P(x,0,z),P(edge,0,z),P(edge,0,v-.051f),P(x,0,v-.051f),
                    paint,shade(paint,242));
            }
            x=b;
        }
    }
    // Walnut frame and a narrow maple stringer follow all four walls.
    for(int side=0;side<2;side++) {
        float u=side?(w-.48f):0,v=side?(d-.48f):0;
        float strip=side?.08f:.33f;
        floor_rect(u,0,0,.48f,d,0x885632);
        floor_rect(.48f,0,v,w-.96f,.48f,0x885632);
        floor_rect(u+strip,.014f,.33f,.07f,d-.66f,0xe4a966);
        floor_rect(.33f,.014f,v+strip,w-.66f,.07f,0xe4a966);
    }
}

static void yam_round_faces(int k) {
    for(int i=0;i<8;i++) {
        int a=k+i*3,b=k+((i+1)&7)*3;
        face(a,b,b+1);face(a,b+1,a+1);
        face(a+1,b+1,b+2);face(a+1,b+2,a+2);
        face(a+2,b+2,k+24);
    }
}

// A common turned profile for fired clay, glazed dishes and the desk lamp.
// The foot, shoulder and rim share their vertices on each of eight facets.
static void yam_vessel(float x,float y,float z,float r,float h,float foot,float rim,Color body,Color top) {
    if(count+25>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float u=dx[i]*r,v=dz[i]*r;
        vertex(P(x+u*foot,y,z+v*foot),shade(body,140));
        vertex(P(x+u,y+h*.55f,z+v),shade(body,i>3?199:249));
        vertex(P(x+u*rim,y+h,z+v*rim),color_mix(body,0xfff2cf,55));
    }
    vertex(P(x,y+h,z),top);
    yam_round_faces(k);
}

#pragma GCC push_options
#pragma GCC optimize ("Os")
static void yam_book(float x,float y,float z,float w,float d,Color binding) {
    box(x,y,z,w,.184f,d,binding);
    wall(x+.062f,y+.036f,z+d+.012f,w-.089f,.106f,0xffe6b3);
    floor_rect(x+.12f,y+.20f,z+.061f,.046f,d-.122f,0xf5c270);
    floor_rect(x+w*.4f,y+.20f,z+d*.309f,w*.393f,d*.173f,0xf5c270);
}

// A stitched border, two petals and a small two-tone ball on the quilt.
// The colours and the desk decorations belong to the resident of the room.
static void yam_quilt(float x,float y,float z,float w,float d,Color dye) {
    Color edging=color_mix(dye,0xfff1c6,164);
    floor_rect(x,y,z,w,d,dye);
    for(int k=0;k<2;k++) {
        float u=x+.13f+(w-.34f)*k,v=z+.13f+(d-.34f)*k;
        floor_rect(u,y+.016f,z+.14f,.08f,d-.28f,edging);
        floor_rect(x+.14f,y+.016f,v,w-.28f,.08f,edging);
    }
    float r=fminf(w,d)*.30f,a=x+w*.5f,b=z+d*.5f;
    disc(a,y+.036f,b,r,r,0x6e3e3d);
    for(int k=0;k<8;k++) {
        int j=(k+1)&7;
        tri(P(a,y+.051f,b),P(a+dx[k]*r*.86f,y+.051f,b+dz[k]*r*.86f),
            P(a+dx[j]*r*.86f,y+.051f,b+dz[j]*r*.86f),k<4?0xffedc1:0xd5504b);
    }
    floor_rect(a-r,y+.067f,b-.067f,2*r,.134f,0x6e3e3d);
    disc(a,y+.079f,b,r*.36f,r*.36f,0x6e3e3d);
    disc(a,y+.096f,b,r*.213f,r*.213f,0xfff5cb);
}
static void yam_drapes(float x,float y,float w,Color fabric) {
    box(x-.22f,y+3.64f,.14f,w+.44f,.116f,.19f,0x673d2b);
    box(x-.12f,y-.14f,.12f,w+.24f,.15f,.36f,0x774129);
    for(int j=0;j<2;j++) {
        float u=x+(j?w:0),d=j?-1:1;
        for(int i=0;i<4;i++) {
            float a=i*.25f,b=a+.25f,s=i&1?.12f:.0f;
            float t=y+1.26f;
            Color base=i&1?shade(fabric,192):fabric;
            Pt l=P(u+a*d*.52f,t,.41f+s),r=P(u+b*d*.52f,t,.53f-s);
            gradient(P(u+a*d*1.12f,y+3.67f,.36f+s),P(u+b*d*1.12f,y+3.67f,.48f-s),
                     r,l,base,shade(base,213));
            gradient(l,r,P(u+b*d*.82f,y-.01f,.55f-s),P(u+a*d*.82f,y-.01f,.43f+s),
                     shade(base,174),base);
        }
        box(u+(j?-.58f:-.04f),y+1.16f,.41f,.62f,.14f,.2f,0xffc15b);
    }
}
static void yam_photo(float x,float y,bool rose) {
    // A little view of the valley in a wooden frame.
    box(x-1.18f,y-.17f,.04f,2.36f,1.64f,.11f,0x673421);
    wall(x-1.09f,y-.08f,.16f,2.18f,1.47f,0xffdfaa);
    wall(x-1.f,y,.18f,2,1.3f,rose?0xf8ad99:0x94d6ed);
    tri(P(x-1,y+.16f,.199f),P(x-.13f,y+1.15f,.199f),P(x+.68f,y+.16f,.199f),0x6677a8);
    tri(P(x-.36f,y+.87f,.214f),P(x-.13f,y+1.15f,.214f),P(x+.09f,y+.87f,.214f),0xffead8);
    tri(P(x-.46f,y+.15f,.228f),P(x+.38f,y+.87f,.228f),P(x+1,y+.15f,.228f),0x4d7544);
    wall(x-1,y,.24f,2,.31f,0x74af83);
    wall(x+.54f,y+.31f,.25f,.09f,.33f,0x76512f);
    gem(x+.58f,y+.72f,.282f,.25f,.32f,.052f,0xffadc3);
    gem(x+.58f,y+.72f,.282f,.25f,-.23f,.052f,0xd94d73);
}
static void yam_show(float x,bool upper) {
    // Leave the whole picture visible between the desk and the bookcase.
    float w=upper?1.36f:1.71f;
    floor_rect(x-w-.05f,.02f,1.8f,2*w+.1f,1.65f,0x805034);
    box(x-w+.13f,0,1.91f,2*w-.26f,.18f,1.33f,0x653421);
    box(x-w+.06f,.12f,1.85f,2*w-.12f,.85f,1.47f,0x854e32);
    box(x-w,.95f,1.83f,2*w,.14f,1.54f,0xd99d66);
    for(int k=-1;k<=1;k+=2) {
        float u=x+(k<0?.13f-w:.04f);
        wall(u,.19f,3.334f,w-.17f,.68f,0xce8949);
        wall(u+.055f,.245f,3.35f,w-.28f,.57f,0xa6643f);
        box(x+.29f*k-.082f,.46f,3.36f,.164f,.16f,.11f,0xeac46e);
        box(x+.86f*k-.15f,1.09f,2.22f,.3f,.10f,.55f,0x27232c);
    }
    box(x-1.15f,1.19f,1.92f,2.3f,1.42f,.58f,0x363344);
    box(x-1.30f,1.19f,2.41f,2.6f,1.46f,.43f,0x242634);
    wall(x-1.18f,1.27f,2.854f,2.14f,1.24f,0x77bddb);
    wall(x+1.08f,1.37f,2.864f,.09f,.11f,0x7fda6e);
    for(int i=0;i<4;i++)wall(x+1.04f,2.03f+.09f*i,2.87f,.16f,.03f,0x686371);
    // A loop on the screen. The ball hops over the hills behind it.
    tri(P(x-1.17f,1.6f,2.88f),P(x-.39f,2.25f,2.88f),P(x+.19f,1.6f,2.88f),0x4b868f);
    tri(P(x-.45f,1.6f,2.9f),P(x+.36f,2.19f,2.9f),P(x+.95f,1.6f,2.9f),0x79ac68);
    wall(x-1.18f,1.27f,2.92f,2.14f,.38f,0xa0ce44);
    float t=wave_sin(clock_s*2.66f);
    float u=x-.1f+.78f*wave_sin(clock_s*1.33f),v=1.65f+fabsf(t)*.57f;
    gem(u,v,2.97f,.163f,.169f,.027f,0xd8323c);
    gem(u,v,2.97f,.163f,-.169f,.027f,0xffffff);
    wall(u-.158f,v-.022f,3.01f,.316f,.044f,0x4b2d3d);
}
static void yam_shelves(float x,Color fabric) {
    static const Color bindings[]={0x983b46,0xe8ae57,0x39888d,0x738b4a,0x4a4371};
    if(!in_view(x+.95f,1.9f,1.46f,2.57f))return;
    bool far=yam_sq(x-eye_x,2.42f-eye_z)>13*13;
    floor_rect(x-.07f,.02f,.21f,2.04f,2.56f,0x875437);
    box(x,0,.32f,1.9f,3.87f,1.4f,0x562d20);
    for(int i=0;i<2;i++)box(x+i*1.72f,0,.24f,.18f,3.87f,2.34f,0x7d4a2c);
    box(x-.053f,3.85f,.18f,2,.133f,2.45f,0xbe8150);
    for(int i=0;i<4;i++) {
        float y=i*.95f+.15f;
        box(x,y-.15f,1.55f,1.9f,.15f,1.04f,0xaf683a);
        for(int j=0;j<(i==2?2:6);j++) {
            unsigned h=yam_hash(i,j);
            float u=x+.189f+.249f*j,f=2.404f+.023f*(h&3);
            float height=.525f+.026f*((h>>5)&7);
            box(u,y,1.72f,.222f,height,f-1.72f,bindings[(h>>2)%5]);
            if(!far)wall(u+.009f,y+height-.16f,f+.012f,.203f,.052f,0xffcb74);
        }
        if(i==2)for(int k=0;k<3;k++)
            yam_book(x+.743f+.035f*k,y+.19f*k,1.826f,.87f,.64f,k&1?0xc57931:fabric);
    }
}

static void yam_window(bool upper,Color fabric) {
    if(!in_view(3,2.67f,.96f,4))return;
    yam_front(light.lamps>60?2:1,0,1,1.15f,.06f,4.6f,4.15f,0xffffff);
    yam_drapes(1.2f,1.35f,4.2f,fabric);
    float w=upper?3.43f:4.69f;
    floor_rect(.36f,.017f,.18f,w+.16f,1.58f,0x825033);
    box(.54f,0,.25f,w-.22f,.24f,1.28f,0x633420);
    box(.46f,.17f,.19f,w-.06f,.69f,1.48f,0x925535);
    box(.43f,.86f,.12f,w,.17f,1.55f,0xdeaf73);
    for(int i=0;i<2;i++) {
        wall(.56f+i*w*.5f,.27f,1.69f,w*.5f-.26f,.49f,0xb77447);
        wall(.62f+i*w*.5f,.33f,1.709f,w*.5f-.38f,.37f,0x935333);
    }
    float x=1.45f;
    disc(x,1.05f,1,.51f,.45f,0x975735);
    yam_vessel(x,1.06f,1,.46f,.59f,.73f,1.06f,0xcb6437,0x623325);
    disc(x,1.663f,1,.396f,.396f,0x654229);
    for(int k=0;k<4;k++) {
        float u=x+dx[2*k]*.365f,v=1+dz[2*k]*.31f;
        float h=1.89f+.08f*k;
        gem(u,1.635f,v,.29f,h-1.57f,.28f,k&1?0x5d972b:0x448239);
        gem(u,h,v,.22f,.19f,.2f,k&1?0xffecd6:fabric);
        gem(u,h,v,.22f,-.13f,.2f,k&1?0xf8c875:shade(fabric,188));
        disc(u,h+.174f,v,.09f,.09f,0xffb435);
    }
}

// The contrasting weaves meet edge to edge. Stacking full rectangles here
// makes the depth buffer alternate between the colours in a close view.
static void yam_binding(float x,float inset,float t,Color ink) {
    float z=5+inset,w=9.2f-2*inset,d=5.52f-2*inset;
    x+=inset;
    floor_rect(x,.05f,z,w,t,ink);
    floor_rect(x,.05f,z+d-t,w,t,ink);
    floor_rect(x,.05f,z+t,t,d-2*t,ink);
    floor_rect(x+w-t,.05f,z+t,t,d-2*t,ink);
}
static void yam_carpet(float x,Color fabric) {
    Color edge=shade(fabric,176),thread=0xf5cf96;
    yam_binding(x,-.055f,.055f,0x834632);
    yam_binding(x,0,.24f,fabric);
    yam_binding(x,.24f,.09f,edge);
    yam_binding(x,.33f,.11f,thread);
    floor_rect(x+.44f,.05f,5.44f,8.32f,4.64f,fabric);
    for(int k=0;k<4;k++) {
        float u=x+(k&1?8.82f:.38f),v=k&2?10.14f:5.38f;
        quad(P(u,.077f,v-.29f),P(u+.29f,.077f,v),P(u,.077f,v+.29f),P(u-.29f,.077f,v),thread);
        disc(u,.085f,v,.112f,.112f,edge);
    }
    for(int k=0;k<2;k++)if(in_view(x+9*k,.05f,7.76f,2.91f))for(int j=0;j<15;j++)
        floor_rect(x+(k?9.2f:-.14f),.073f,5.24f+j*.346f,.14f,.123f,thread);
}

// The tables keep the same usable floor space. A darker apron and separate
// shoes keep the legs readable when the lens comes down for a conversation.
static void yam_table(Color fabric) {
    if(!in_view(11.18f,1,8.18f,2.54f))return;
    for(int x=10;x<=12;x+=2)for(int z=7;z<=9;z+=2) {
        disc(x+.138f,.082f,z+.138f,.33f,.29f,shade(fabric,132));
        box(x,.09f,z,.29f,1.1f,.29f,0x88472b);
        box(x-.023f,.076f,z-.023f,.336f,.151f,.336f,0x66341f);
    }
    box(9.98f,.983f,6.98f,2.374f,.24f,2.374f,0x9f532c);
    box(9.68f,1.18f,6.68f,3,.137f,3,0x8c492d);
    box(9.62f,1.316f,6.62f,3.12f,.144f,3.12f,0xcb8954);
    floor_rect(9.86f,1.48f,6.86f,2.64f,2.64f,0xffedca);
    for(int j=0;j<2;j++)
        floor_rect(9.94f,1.492f,6.94f+j*2.413f,2.48f,.068f,fabric);
    disc(11.17f,1.501f,8.21f,.855f,.838f,0xc88a5f);
    yam_vessel(11.17f,1.51f,8.21f,.75f,.22f,.58f,1.11f,0xca6931,0xf6bf61);
    for(int i=0;i<4;i++) {
        float x=10.867f+(i%2)*.627f,z=7.9f+(i/2)*.6f;
        yam_vessel(x,1.687f,z,.313f,.565f,.46f,.47f,i&1?0xff9817:0xffb02e,0xffdb71);
        gem(x+.069f,2.249f,z,.14f,.075f,.104f,0x548625);
    }
    for(int k=-1;k<=1;k+=2) {
        float x=11.16f+k*.96f,z=8.12f+k*.85f;
        disc(x,1.503f,z,.289f,.256f,0xb47344);
        disc(x,1.52f,z,.264f,.245f,0xffd99b);
        yam_vessel(x,1.537f,z,.185f,.322f,.72f,1.02f,0xfef4d3,0xffefbf);
        disc(x,1.868f,z,.145f,.145f,0x71341e);
        box(x+.164f,1.624f,z-.045f,.12f,.154f,.093f,fabric);
    }
}

static void yam_counter(float x,float z,float d,int n) {
    float step=(d-.24f)/n;
    floor_rect(x-.14f,.017f,z-.04f,2.21f,d+.19f,0x7f462e);
    box(x+.08f,0,z+.08f,1.77f,.22f,d-.16f,0x573028);
    box(x,.19f,z,1.93f,1.06f,d,0x7d472c);
    box(x-.065f,1.24f,z-.04f,2.06f,.15f,d+.08f,0xe5a661);
    float side=eye_x>x+.96f?x+1.93f:x-.066f;
    for(int i=0;i<n;i++) {
        float a=z+.14f+i*step;
        box(side,.25f,a,.066f,.92f,step-.05f,0xb07542);
        box(side-.012f,.337f,a+.092f,.09f,.749f,step-.234f,0x995334);
        box(side-.068f,.895f,a+.24f,.198f,.142f,.142f,0xf8c563);
    }
    wall(x+.09f,.267f,z+d+.014f,1.75f,.864f,0xba733c);
    wall(x+.18f,.347f,z+d+.024f,1.57f,.704f,0x8c4e2d);
    box(x+.716f,.836f,z+d+.041f,.512f,.104f,.09f,0xf7c86c);
}

static void yam_kitchen(Color fabric) {
    if(in_view(18.98f,1,5.32f,3)) {
        yam_counter(18,2.85f,4.9f,2);
        for(int i=0;i<4;i++)
            yam_book(18.31f+i*.044f,1.405f+.19f*i,5.17f-.04f*i,1.01f,1.28f,i&1?fabric:0xcb7b33);
    }
    if(!in_view(7,1.3f,4,4.14f))return;
    yam_counter(6,.33f,7.32f,3);
    for(int j=0;j<3;j++) {
        float z=2.11f+j*2.05f;
        if(!in_view(6.94f,1.49f,z,.74f))continue;
        disc(6.94f,1.41f,z,.696f,.683f,0xad6838);
        yam_vessel(6.94f,1.427f,z,.601f,.103f,.7f,1.09f,0xfff3cd,0xfffced);
        disc(6.94f,1.544f,z,.501f,.501f,fabric);
        disc(6.94f,1.56f,z,.418f,.418f,0xfff8d9);
    }
    if(!in_view(6.94f,2.19f,2.11f,1.12f))return;
    // Enamel tea kettle with a raised bail, wooden grip and open spout.
    yam_vessel(6.94f,1.568f,2.11f,.529f,.73f,.67f,.61f,fabric,fabric);
    yam_vessel(6.94f,2.303f,2.11f,.371f,.109f,1,.74f,0xfde7b3,0xe5ac61);
    box(6.84f,2.41f,2.01f,.2f,.136f,.2f,0x58352a);
    for(int s=-1;s<=1;s+=2)
        box(6.878f,2,2.05f+s*.439f,.12f,.81f,.118f,0x60322b);
    box(6.842f,2.711f,1.604f,.196f,.158f,1.015f,0x85492c);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        gradient(P(6.214f+.135f*dx[i],2.325f,2.11f+.135f*dz[i]),
                 P(6.214f+.135f*dx[j],2.325f,2.11f+.135f*dz[j]),
                 P(6.593f+.191f*dx[j],1.9f,2.11f+.191f*dz[j]),
                 P(6.593f+.191f*dx[i],1.9f,2.11f+.191f*dz[i]),0xffdc82,0x9e593c);
    }
    disc(6.214f,2.332f,2.11f,.121f,.121f,0x684032);
}

static void yam_pillow(void) {
    // The welt projects beyond the rounded top of the pillow.
    static const int8_t rim[][2]={{-7,-10},{7,-10},{10,-7},{10,7},{7,10},{-7,10},{-10,7},{-10,-7}};
    if(count+25>BATCH)submit();
    int k=count;
    for(int i=0;i<8;i++) {
        float u=.044f*rim[i][0],v=.084f*rim[i][1];
        vertex(P(8.681f+u*.81f,.97f,9+v*.86f),0xc99f72);
        vertex(P(8.681f+u,1.116f,9+v),0xf2dcac);
        vertex(P(8.681f+u*.73f,1.277f,9+v*.77f),0xfff4d6);
    }
    vertex(P(8.681f,1.33f,9),0xfffefa);
    yam_round_faces(k);
}

static void yam_bed(Color fabric) {
    if(!in_view(10,.8f,9,2.57f))return;
    Color hem=color_mix(fabric,0xffecbd,104);
    floor_rect(7.92f,.079f,7.929f,4.18f,2.175f,shade(fabric,140));
    for(int s=0;s<2;s++) {
        float z=8.02f+s*1.758f;
        box(7.99f,.08f,z,.226f,1.46f,.226f,0x845035);
        box(7.947f,1.476f,z-.042f,.312f,.11f,.312f,0xe1a762);
        box(11.763f,.08f,z,.226f,.633f,.226f,0x734329);
    }
    box(8.02f,.516f,8.13f,.168f,.847f,1.742f,0xa76037);
    box(8,.494f,8.03f,4,.239f,1.931f,0xa96139);
    box(8.17f,.733f,8.034f,3.83f,.245f,1.937f,0xffedce);
    yam_pillow();
    // Ease the two side folds below the top panel. The darker lower hem
    // sits in front of the mattress, above the bed rails.
    for(int s=-1;s<=1;s+=2) {
        float z=9+s*.91f,b=9+s*1.036f;
        gradient(P(9.12f,1.14f,z),P(11.89f,1.14f,z),P(12,.981f,b),P(9.12f,.981f,b),fabric,shade(fabric,219));
        gradient(P(9.12f,.981f,b),P(12,.981f,b),P(12,.68f,b),P(9.12f,.68f,b),shade(fabric,219),shade(fabric,166));
        wall(9.12f,.729f,b+s*.012f,2.88f,.059f,hem);
    }
    gradient(P(11.89f,1.14f,8.09f),P(11.89f,1.14f,9.91f),P(12,.981f,10.036f),P(12,.981f,7.964f),fabric,shade(fabric,191));
    box(11.956f,.64f,7.964f,.064f,.341f,2.072f,shade(fabric,206));
    yam_quilt(9.12f,1.14f,8.09f,2.77f,1.82f,fabric);
    box(9.086f,.962f,7.951f,.303f,.227f,2.098f,hem);
    floor_rect(9.143f,1.205f,7.962f,.056f,2.075f,fabric);
}

static void yam_desk(Color fabric) {
    if(!in_view(5.58f,1.46f,2.31f,2.87f))return;
    // A writing table with a shallow pencil drawer over the knee hole.
    floor_rect(3.917f,.018f,.55f,3.315f,3.442f,0x8c5532);
    for(int i=0;i<2;i++) {
        float z=.794f+i*2.706f;
        box(4.078f,0,z,.205f,1.32f,.21f,0x875131);
        box(4.04f,0,z-.039f,.281f,.163f,.288f,0x64311f);
    }
    box(4.1f,1.02f,.7f,2.979f,.362f,3.064f,0x85502c);
    box(4.013f,1.345f,.62f,3.18f,.194f,3.3f,0xdca35f);
    box(6.127f,0,.74f,.938f,1.119f,3.025f,0x774127);
    wall(4.189f,1.065f,3.788f,1.821f,.239f,0xb57a41);
    box(4.906f,1.12f,3.794f,.39f,.093f,.101f,0xe7b668);
    for(int i=0;i<3;i++) {
        float y=.156f+i*.387f;
        wall(6.188f,y,3.794f,.805f,.341f,0xc17a3f);
        box(6.53f,y+.12f,3.811f,.129f,.118f,.087f,0xfbe087);
    }
    floor_rect(4.898f,1.554f,2.237f,.967f,1.141f,0x995836);
    floor_rect(4.867f,1.568f,2.183f,.967f,1.141f,0xfffae8);
    for(int i=0;i<3;i++)
        floor_rect(5.005f,1.58f,2.418f+i*.22f,.65f-i*.071f,.041f,0x875c4a);
    box(5.907f,1.539f,2.337f,.077f,.072f,.905f,0xbf4628);
    yam_book(6.177f,1.541f,2.074f,.826f,1.104f,0x8b3e35);
    yam_book(6.127f,1.735f,2.01f,.781f,1.076f,fabric);
    yam_vessel(4.739f,1.54f,1.526f,.35f,.118f,1,.46f,0x794228,0xc07e36);
    box(4.675f,1.656f,1.462f,.128f,.647f,.128f,0xffc468);
    disc(4.739f,2.237f,1.526f,.516f,.516f,0xffed8c);
    yam_vessel(4.739f,2.258f,1.526f,.418f,.552f,1.27f,.715f,fabric,0xffdb68);
    disc(4.739f,2.824f,1.526f,.214f,.214f,0xffefb2);
}

static float yam_pet_z(const Yambera *y) {
    // If Orange talks across the room, let the Nidoran step out from
    // behind its owner as the camera moves to the side.
    if(!y->speaker || y->speaker>=YAM_LANDMARKS || yam_spots[y->speaker].kind!=YAM_OWNER)
        return 13;
    return 13+.89f*y->focus*ease(13-y->z,.1f,1.6f);
}
static void yam_rooms(const Yambera *y) {
    bool upper=y->room==YAM_UPSTAIRS,rose=y->house==YAM_EMILY;
    float w=upper?16:24,d=upper?12:16;
    Color fabric=rose?0xda637e:0x3576a7;
    // Keep the front wall and the door handle clear of the lens even
    // when the camera swings through the doorway from the south.
    if(!upper && y->focus>0 && eye_z>d-1.f)d+=4;
    yam_boards(w,d,rose);
    for(int i=0;i<w;i+=4)
        yam_front(12,32,i,0,0,4,5.9f,rose?0xffe2e0:0xdaeafa);
    for(int s=0;s<2;s++) {
        float x=s*w;
        for(int j=0;j<d;j+=4)
            yam_face(12,32,P(x,5.9f,j),P(x,5.9f,j+4),P(x,0,j+4),P(x,0,j),0xbea18a,0xcdb0a1);
    }
    box(.04f,.01f,.01f,w-.08f,.2f,.17f,0x58382e);
    // A conversation can tip the lens high enough to see the ceiling.
    // Keep the roof open above the overhead walking camera.
    if(eye_y<5.74f) {
        floor_rect(0,5.91f,0,w,d,0x9c724f);
        for(int k=0;k<d;k+=4)box(0,5.6f,k,w,.31f,.23f,0x623929);
        for(int s=0;s<2;s++)box(s*(w-.22f),5.6f,0,.22f,.31f,d,0x68412b);
        // A camera beside the table sees the entrance wall as well.
        // Keep that wall open when looking in from outside the room.
        if(!upper && eye_z<d-1.f) {
            for(int i=0;i<w;i+=4)
                yam_front(12,32,i,0,d,4,5.9f,rose?0xffe2e0:0xdaeafa);
            box(0,.01f,d-.12f,w,.21f,.12f,0x58382e);
            box(0,1.91f,d-.12f,w,.11f,.12f,0x71452c);
            box(4.46f,0,d-.20f,3.08f,3.97f,.18f,0x59342a);
            box(4.67f,0,d-.23f,2.66f,3.74f,.08f,0x9d623b);
            for(int j=0;j<2;j++)
                box(4.92f,.34f+j*1.67f,d-.28f,2.16f,1.4f,.09f,0xb67a4c);
            gem(7.04f,1.86f,d-.31f,.13f,.19f,.16f,0xffce61);
        }
    }
    float center=upper?8.61f:13;
    if(in_view(upper?6.54f:9.54f,3.2f,.19f,1.58f))yam_photo(upper?6.54f:9.54f,2.53f,rose);
    if(!upper && in_view(16.11f,3.2f,.19f,1.58f))yam_photo(16.11f,2.53f,!rose);
    if(in_view(w-1,1.7f,1.24f,2.58f)) {
        // The staircase has a full side panel at the landing and a handrail.
        box(w-2.17f,0,.022f,.17f,3.34f,.21f,0x764327);
        box(w-2.17f,0,2.34f,.17f,1.29f,.17f,0x764327);
        quad(P(w-2.12f,3.46f,.09f),P(w-2.12f,1.39f,2.46f),
             P(w-2.12f,1.19f,2.46f),P(w-2.12f,3.26f,.09f),0x70412c);
        for(int j=1;j<=3;j++)box(w-2.15f,.09f,.14f+j*.54f,.123f,3.12f-.46f*j,.14f,0xad7446);
        for(int j=0;j<10;j++)box(w-2,0,j*.25f,2,.29f*(10-j),.25f,j&1?0x855439:0x9d6c4a);
    }
    for(int s=0;s<2;s++) {
        // Rails and wall panels finish the side visible across the room.
        float u=s?w-.12f:0;
        box(u,.014f,0,.12f,.22f,d,0x6d3926);
        box(u,1.91f,0,.12f,.109f,d,0x71452c);
        for(int k=0;k<d;k+=4)box(u,1.98f,k,.097f,3.86f,.09f,0xa87752);
    }
    yam_window(upper,fabric);
    if(in_view(center,1.33f,2.56f,2.46f))yam_show(center,upper);
    yam_shelves(upper?10:18,fabric);
    yam_carpet(upper?3.7f:8,fabric);
    if(!upper) {
        yam_table(fabric);
        yam_kitchen(fabric);
        if(in_view(15.45f,.1f,7.76f,2.14f))yam_quilt(14,.08f,6.3f,2.91f,2.92f,shade(fabric,208));
        floor_rect(4,.04f,14,4,2,0x983739);
        for(int j=0;j<2;j++)floor_rect(4,.06f,14.1f+j*1.7f,4,.127f,0xf7c45d);
    } else {
        yam_bed(fabric);
        yam_desk(fabric);
    }
    if(!upper && yam_at_home(y)) {
        disc(9,.04f,13,.55f,.48f,0x845038);
        disc(11,.04f,yam_pet_z(y),.39f,.28f,0x815135);
    }
    disc(y->x,.09f,y->z,.48f,.41f,0x70402e);
}
#pragma GCC pop_options
