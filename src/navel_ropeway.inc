// The blocked posts immediately east of the two cable huts are the
// supports. The line hangs on their western arms, clear of the walkway
// and the upper switchback. The ride script already eases its progress.
#pragma GCC push_options
#pragma GCC optimize ("Os")

static float navel_line_t(const Game *g) {
    return g->cable>0?g->cable:1.f+g->cable;
}

static Pt navel_span(Pt start,float rise,float t) {
    return P(start.x+12*t,start.y+rise*t-3.76f*t*(1-t),start.z-24*t);
}

static Pt navel_car_position(float t) {
    float lower=ground_y(169,99),upper=ground_y(181,75);
    return navel_span(P(167.13f,lower+6.504f,99),upper-lower,t);
}

// The cable runs one unit east for every two north. Local positive z
// points down the slope and positive x toward the support towers.
static Pt cable_local(Pt p,float x,float y,float z) {
    return P(p.x+.4472136f*(2*x-z),p.y+y,p.z+.4472136f*(x+2*z));
}

static float navel_ride_camera(const Game *g) {
    float t=navel_line_t(g),sweep=4*t*(1-t);
    Pt p=navel_car_position(t);
    // Swing west of the masts. On departure look up the switchbacks.
    // At the summit turn back toward the bay, leaving the snowy eaves
    // below the gondola. Reverse the same path for the downhill ride.
    float bay=ease(t,.014f,.787f);
    float bearing=-1.216f-2.323f*bay;
    float pitch=.238f+.197f*sweep+.187f*t;
    cs=cosf(bearing);sn=sinf(bearing);
    ct=cosf(pitch);st=sinf(pitch);
    cam_dist=10.728f+4.69f*sweep+2.39f*t;
    float lead=(g->cable>0?.827f:-.827f)*sweep;
    // Keep the car left of centre as the harbour comes into view.
    focus_x=p.x+.4472136f*lead+cs*1.305f*bay;
    focus_z=p.z-.8944272f*lead-sn*1.305f*bay;
    return p.y+.386f+.276f*lead;
}

static void cable_post(int upper) {
    float x=169+upper*12,z=99-upper*24,y=ground_y(x,z);
    if(!in_view(x-.747f,y+4.349f,z,5.374f))return;
    // Stone socket and galvanized mast with enamel warning bands.
    box(x-.439f,y-.163f,z-.439f,.878f,.832f,.878f,0x696279);
    box(x-.485f,y+.669f,z-.485f,.97f,.217f,.97f,0xbecfe1);
    box(x-.217f,y+.886f,z-.217f,.434f,7.945f,.434f,0x556481);
    for(int i=0;i<3;i++)
        box(x-.264f,y+.991f+i*.405f,z-.264f,.528f,.18f,.528f,0xf4b85c);
    box(x-.273f,y+5.867f,z-.273f,.546f,.326f,.546f,0xa5bfce);
    box(x-2.667f,y+8.616f,z-.334f,3.062f,.414f,.668f,0x754266);
    box(x-2.717f,y+9.03f,z-.379f,3.162f,.121f,.758f,0xc5e2fb);
    // The diagonal gussets span from the collar to the underside of
    // the arm. Neither enters the path of the suspended car.
    for(int s=-1;s<=1;s+=2) {
        float v=z+.229f*s;
        gradient(P(x-.206f,y+7.945f,v),P(x-.759f,y+8.64f,v),
                 P(x-.984f,y+8.64f,v),P(x-.206f,y+7.587f,v),0x9ca9bf,0x58677c);
        box(x-1.932f+s*.333f,y+8.691f,z-.435f,.18f,.519f,.87f,0x384460);
    }
    if(upper) {
        box(x-.502f,y+.884f,z-.502f,1.004f,.093f,1.004f,0xeaffff);
        box(x-2.733f,y+9.148f,z-.408f,3.211f,.133f,.816f,0xefffff);
    }
}

// Test one short pair of ropes against the line from the lens to an
// actor's chest. At close range a wire can fill half the screen. The
// margin grows from the width of the pair to the actor's silhouette.
static bool cable_across(Pt a,Pt b,Pt sight) {
    float inv=1.f/fmaxf(.01f,sight.x*sight.x+sight.y*sight.y+sight.z*sight.z);
    Pt d=P(b.x-a.x,b.y-a.y,b.z-a.z);
    a.x-=eye_x;a.y+=2.337f-eye_y;a.z-=eye_z;
    float start=(a.x*sight.x+a.y*sight.y+a.z*sight.z)*inv;
    float span=(d.x*sight.x+d.y*sight.y+d.z*sight.z)*inv;
    if((start<=0 && start+span<=0) || (start>=1 && start+span>=1))return false;
    a.x-=start*sight.x;a.y-=start*sight.y;a.z-=start*sight.z;
    d.x-=span*sight.x;d.y-=span*sight.y;d.z-=span*sight.z;
    float u=-(a.x*d.x+a.y*d.y+a.z*d.z)/fmaxf(.0001f,d.x*d.x+d.y*d.y+d.z*d.z);
    u=fmaxf(0,fminf(1,u));
    float depth=start+u*span;
    if(depth<0 || depth>1) {
        depth=fmaxf(0,fminf(1,depth));
        u=(depth-start)/span;
    }
    float x=a.x+u*d.x,y=a.y+u*d.y,z=a.z+u*d.z,r=.452f+1.11f*depth;
    return x*x+y*y+z*z<r*r;
}

static void navel_ropes(const Game *g) {
    // Two catenary strips meet the trolley wheels at y = center + 2.341.
    // Facets have volume from above or below. Upper spans collect frost.
    Pt start=navel_car_position(0),end=navel_car_position(1);
    Pt a=start;
    bool walk=!g->cable,pair=walk && g->direction==CUT_EAST && g->subject;
    Pt hero={0},guest={0};
    if(walk)hero=P(g->x-eye_x,ground_y(g->x,g->z)+1.09f-eye_y,g->z-eye_z);
    if(pair)guest=P(g->guest_x-eye_x,ground_y(g->guest_x,g->guest_z)+1.09f-eye_y,g->guest_z-eye_z);
    for(int i=1;i<=12;i++) {
        float t=i*(1.f/12.f);
        Pt b=navel_span(start,end.y-start.y,t);
        if(!in_view(a.x+.5f,a.y+2.571f,a.z-1,1.941f) ||
           (walk && cable_across(a,b,hero)) || (pair && cable_across(a,b,guest))) {
            a=b;
            continue;
        }
        for(int k=-1;k<=1;k+=2) {
            float u=k*.362f;
            Color sun=i>8?0xe3f5ff:i>5?0xacc8e0:0x839099;
            Pt aa=cable_local(a,u-.043f,2.397f,0),bb=cable_local(b,u-.043f,2.397f,0);
            Pt cc=cable_local(b,u+.043f,2.397f,0),dd=cable_local(a,u+.043f,2.397f,0);
            Pt lo=cable_local(a,u,2.277f,0),hi=cable_local(b,u,2.277f,0);
            quad(aa,bb,cc,dd,sun);
            gradient(aa,bb,hi,lo,i>8?0x9fbad3:0x4e5a6c,0x29334b);
            gradient(dd,cc,hi,lo,0x677687,0x253044);
        }
        a=b;
    }
}

// The roof, glazed body and skirt share the same eight bevels. Every
// sheet has depth and the corner panes turn with the outline of the car.
static Pt cable_corner(Pt p,int i,float radius,float y) {
    static const signed char outline[8][2]={
        {-8,10},{8,10},{10,8},{10,-8},{8,-10},{-8,-10},{-10,-8},{-10,8}
    };
    return cable_local(p,outline[i][0]*radius*.101f,y,outline[i][1]*radius*.119f);
}

static void cable_ring(Pt p,float r,float lo,float s,float hi,Color light,Color dark) {
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        unsigned tone=(unsigned[]){248,229,211,191,199,224,252,245}[i];
        gradient(cable_corner(p,i,s,hi),cable_corner(p,j,s,hi),
                 cable_corner(p,j,r,lo),cable_corner(p,i,r,lo),
                 shade(light,tone),shade(dark,tone));
    }
}

static void trolley_wheel(Pt p,float v,float incline,float rotation) {
    float cy=2.546f-v*incline;
    // A central axle carries one grooved wheel on each cable. The outer
    // face has a warm brass hub and a short moving spoke.
    float a=.143f*cosf(rotation),b=.143f*sinf(rotation);
    for(int k=-1;k<=1;k+=2) {
        float x=k*.451f;
        Pt center=cable_local(p,x,cy,v);
        for(int j=0;j<8;j++) {
            int i=(j+1)&7;
            Pt l=cable_local(p,x,cy+.185f*dx[j],v+.185f*dz[j]);
            Pt r=cable_local(p,x,cy+.185f*dx[i],v+.185f*dz[i]);
            tri(center,l,r,0x22324b);
            if(!(j&1))
                tri(cable_local(p,x+.009f*k,cy,v),cable_local(p,x+.009f*k,cy+.081f*dx[j],v+.081f*dz[j]),
                    cable_local(p,x+.009f*k,cy+.081f*dx[(j+2)&7],v+.081f*dz[(j+2)&7]),0xf3c36c);
        }
        float u=x+.021f*k;
        tri(cable_local(p,u,cy,v),cable_local(p,u,cy+a-b*.214f,v+b+a*.214f),
            cable_local(p,u,cy+a+b*.214f,v+b-a*.214f),0xebad5f);
    }
}

static void navel_cabin(const Game *g) {
    float t=navel_line_t(g);
    Pt p=navel_car_position(t);
    cable_ring(p,1.075f,-1.397f,1.199f,-1.224f,0x80395e,0x43273f);
    cable_ring(p,1.199f,-1.224f,1.21f,-.452f,0xd980a2,0x913b65);
    cable_ring(p,1.21f,-.452f,1.211f,-.361f,0xffdaa0,0xc87a57);
    cable_ring(p,1.211f,-.361f,1.162f,1.015f,0xa6dffa,0x284765);
    cable_ring(p,1.162f,1.015f,1.243f,1.185f,0xa75c83,0x612945);
    cable_ring(p,1.243f,1.185f,1.238f,1.325f,0xf6b6c5,0xc8668b);
    cable_ring(p,1.238f,1.325f,1.108f,1.432f,0xffeff4,0xdd93b0);
    for(int i=1;i<=6;i++)
        tri(cable_corner(p,0,1.108f,1.432f),cable_corner(p,i,1.108f,1.432f),
            cable_corner(p,i+1,1.108f,1.432f),0xffdee4);
    for(int k=-1;k<=1;k+=2) {
        // Four continuous tinted wraparound panes, edged in plum.
        for(int j=-1;j<=1;j++) {
            float a=.922f*j;
            gradient(cable_local(p,a-.048f,1.036f,k*1.403f),cable_local(p,a+.048f,1.036f,k*1.403f),
                     cable_local(p,a+.048f,-.371f,k*1.459f),cable_local(p,a-.048f,-.371f,k*1.459f),
                     0x804566,0x582c49);
        }
        for(int j=-1;j<=1;j+=2) {
            float a=.896f*j;
            gradient(cable_local(p,a,1.015f,k*1.416f),cable_local(p,a-.154f*j,1.015f,k*1.416f),
                     cable_local(p,a-.476f*j,.407f,k*1.435f),cable_local(p,a-.321f*j,.407f,k*1.435f),
                     0xd0e7f1,0x84b6d3);
        }
        // Twin sliding door leaves and vertical handles on the flanks.
        for(int j=-2;j<=2;j++) {
            float v=j*.555f,w=j?.048f:.035f;
            gradient(cable_local(p,k*1.19f,1.064f,v-w),cable_local(p,k*1.19f,1.064f,v+w),
                     cable_local(p,k*1.241f,-.416f,v+w),cable_local(p,k*1.241f,-.416f,v-w),
                     0xab648e,0x5b2e4c);
            if(j>=-1 && j<=1)quad(cable_local(p,k*1.247f,-.416f,v-w),cable_local(p,k*1.247f,-.416f,v+w),
                     cable_local(p,k*1.24f,-1.221f,v+w),cable_local(p,k*1.24f,-1.221f,v-w),0x733455);
        }
        for(int j=-1;j<=1;j+=2) {
            float v=.157f*j;
            gradient(cable_local(p,k*1.266f,-.212f,v-.034f),cable_local(p,k*1.266f,-.212f,v+.034f),
                     cable_local(p,k*1.266f,-.576f,v+.034f),cable_local(p,k*1.266f,-.576f,v-.034f),
                     0xffedb4,0xc17d39);
            float u=k*1.204f;
            gradient(cable_local(p,u,.849f,j*.06f),cable_local(p,u,.849f,j*.218f),
                     cable_local(p,k*1.221f,.432f,j*.425f),cable_local(p,k*1.221f,.432f,j*.282f),
                     0xd1edff,0x79a8c3);
        }
        float x=k*.271f;
        gradient(cable_local(p,x,2.351f,-.177f),cable_local(p,x,2.28f,.177f),
                 cable_local(p,x,1.422f,.41f),cable_local(p,x,1.422f,-.41f),0x364661,0x80859d);
        float u=k*.177f;
        gradient(cable_local(p,-.271f,2.286f,u),cable_local(p,.271f,2.286f,u),
                 cable_local(p,.271f,1.422f,k*.41f),cable_local(p,-.271f,1.422f,k*.41f),
                 0x2b344c,0x596682);
        // Snowy peaks on the two end panels echo the mountain station.
        float z=k*1.454f;
        tri(cable_local(p,-.467f,-1.043f,z),cable_local(p,-.093f,-.594f,z),
            cable_local(p,.272f,-1.043f,z),0xfff4d0);
        tri(cable_local(p,-.008f,-1.043f,z),cable_local(p,.248f,-.756f,z),
            cable_local(p,.492f,-1.043f,z),0xffdda1);
    }
    float grade=(ground_y(181,75)-ground_y(169,99)-3.76f*(1-2*t))*.0372678f;
    for(int k=-1;k<=1;k+=2) {
        float x=k*.296f;
        gradient(cable_local(p,x,2.62f+grade*.79f,-.79f),cable_local(p,x,2.62f-grade*.79f,.79f),
                 cable_local(p,x,2.256f-grade*.79f,.79f),cable_local(p,x,2.256f+grade*.79f,-.79f),
                 0x8191a1,0x22314d);
        trolley_wheel(p,k*.547f,grade,t*158.f);
    }
    quad(cable_local(p,-.296f,2.62f+grade*.79f,-.79f),cable_local(p,.296f,2.62f+grade*.79f,-.79f),
         cable_local(p,.296f,2.62f-grade*.79f,.79f),cable_local(p,-.296f,2.62f-grade*.79f,.79f),
         0xadcae3);
}

static void navel_ropeway(const Game *g) {
    if(!g->cable && !in_view(173,14,87,18.31f))return;
    cable_post(0);cable_post(1);
    navel_ropes(g);
    if(g->cable)navel_cabin(g);
}
#pragma GCC pop_options
