// Silhouettes that are too fine to read on the small particle pages.
// Use the arena depth buffer so the back half disappears behind a wing
// or body and the front half sweeps across it.
static Pt blade_anchor(Pt center,float size,float t,int i) {
    float a=8.86f*t+1.5707963f*i+.32f;
    float r=size*(.85f-.13f*ease(t,.62f,.96f));
    float u=r*cosf(a),z=r*sinf(a);
    // Turn in the floor plane. Only the faces of the blades follow the eye.
    return P(center.x+cs*u+sn*z,center.y+size*(-.34f+.33f*t+.061f*sinf(14*t+i)),center.z-sn*u+cs*z);
}
static float blade_extent(float size,float t) {
    return .90f*size*ease(t,.022f,.236f)*(1-ease(t,.79f,.984f));
}
static void blade_dance(Pt center,float size,float t) {
    float w=blade_extent(size,t);
    if(w<.055f)return;
    for(int i=0;i<4;i++) {
        Pt p=blade_anchor(center,size,t,i);
        Pt tip=facing_point(p,0,w,0);
        Pt left=facing_point(p,-.084f*w,.78f*w,0);
        Pt right=facing_point(p,.084f*w,.78f*w,0);
        Pt mid=facing_point(p,0,.78f*w,.018f*w);
        Pt base=facing_point(p,0,0,.018f*w);
        Pt l=facing_point(p,-.064f*w,0,0),r=facing_point(p,.064f*w,0,0);
        bool flash=sinf(26*t+i*1.65f)>.65f;
        gradient(l,left,mid,base,0x437aac,flash?0xffffff:0xbcf8ff);
        gradient(r,right,mid,base,flash?0xb0eeff:0x6ea5db,0xffffff);
        tri(left,mid,tip,0x99faff);tri(right,mid,tip,0xffffff);
        // Handle and curved brass crossguard.
        Pt heel=facing_point(p,0,-.232f*w,0);
        gradient(facing_point(p,-.04f*w,0,0),facing_point(heel,-.04f*w,0,0),
                 facing_point(heel,.04f*w,0,0),facing_point(p,.04f*w,0,0),0x172557,0x6777d2);
        for(int k=-1;k<=1;k+=2) {
            Pt edge=facing_point(p,.204f*w*k,.054f*w,.03f*w);
            gradient(facing_point(p,0,.052f*w,.03f*w),edge,facing_point(edge,0,-.066f*w,0),
                     facing_point(p,0,-.057f*w,.03f*w),0xfffba3,0xcb6414);
        }
        energy_core(heel,.056f*w,0xffed70,0xc07020);
        energy_core(facing_point(p,0,0,.048f*w),.08f*w,0xffd4f7,0xbb0b34);
        if(flash)glint(tip,w*.169f,.22f,0xffec8b);
    }
}

static void coil_around(Pt center,float size,float depth,float t,int move) {
    float fade=ease(t,.01f,.20f)*(1-ease(t,.82f,.999f));
    if(fade<.05f)return;
    float close=ease(t,.15f,.64f);
    float r=(.67f-.245f*close+.043f*sinf(t*28))*size;
    float turns=ease(t,.01f,.46f);
    float lift=1.02f-.31f*close;
    float phase=t*6.7f;
    bool vine=move==BD_CONSTRICT;
    Color rim=vine?0x428755:0x974638,shine=vine?0xa9ff81:0xffe49d;
    Pt prev_lo=center,prev_hi=center,prev_mid=center;
    for(int j=0;j<=24;j++) {
        float u=j*(1.f/24.f)*turns;
        float a=phase+u*15.708f;
        float x=r*cosf(a),z=1.15f*depth*sinf(a);
        float y=size*lift*(u-.44f);
        Pt p=P(center.x+cs*x+sn*z,center.y+y,center.z-sn*x+cs*z);
        float w=size*fade*(j==0 || j==24?.012f:.074f);
        Pt hi=facing_point(p,0,w,0),lo=facing_point(p,0,-w,0);
        Pt mid=facing_point(p,0,.17f*w,w*.51f);
        if(j) {
            gradient(prev_lo,lo,mid,prev_mid,rim,shine);
            gradient(prev_hi,hi,mid,prev_mid,vine?0x64b678:0xe29447,shine);
        }
        prev_hi=hi;prev_lo=lo;prev_mid=mid;
    }
}

static void thunder_fork(Pt center,float h,float t) {
    float strength=ease(t,.17f,.44f)*(1-ease(t,.80f,1));
    if(strength<.035f)return;
    int beat=(int)(t*13);
    float low=(1-strength)*4.f;
    float radius=fminf(.97f,.33f+.29f*h);
    Pt base=facing_point(center,0,.17f*h,radius*.34f);
    base.y+=low;
    Pt last=base;
    for(int i=1;i<=9;i++) {
        float side=((int)(seed(29*beat,i)&31)-16)*.027f;
        Pt next=facing_point(base,side,0,0);
        next.y+=i*.465f;
        float w=.145f*strength*(1.1f-.04f*i);
        bolt_ribbon(last,next,w,i&1?0xff9600:0xffdc13);
        if(i==3 || i==5) {
            float dir=(i==3?-1:1)*(beat&1?-1:1);
            Pt mid=facing_point(next,.54f*dir,-.49f,0);
            Pt end=facing_point(mid,.19f*dir,-.57f,.10f);
            bolt_ribbon(next,mid,.46f*w,0xffcf1e);
            bolt_ribbon(mid,end,.27f*w,0xffb42e);
        }
        last=next;
    }
    if(strength>.83f) {
        bolt_around(center,h+.46f,radius,beat,0,beat&1);
        bolt_around(center,h+.46f,radius,beat,1,!(beat&1));
        glint(base,.33f,.4f,0xffed48);
    }
}
