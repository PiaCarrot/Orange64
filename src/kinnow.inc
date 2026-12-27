// Kinnow Island. The skyline is built from the same lots as the footpath
// grid. Moving the view never moves a facade or a door.
#include "boutique.h"
#pragma GCC push_options
#pragma GCC optimize ("Os")

// Wall bands repeat all six fixed-point endpoints. Quantize them once,
// keeping the three quads in box() order, including the top on tall lots.
static inline __attribute__((always_inline)) void city_pair(T3DVertPacked *p,
        int x,int y,int z,int u,int v,int w,Color c) {
    p->posA[0]=x;p->posA[1]=y;p->posA[2]=z;
    p->posB[0]=u;p->posB[1]=v;p->posB[2]=w;
    p->rgbaA=p->rgbaB=(c<<8)|255;
}
static __attribute__((optimize("O2"))) void city_box(float x,float y,float z,float w,float h,float d,Color c) {
    if(count>BATCH-12 || index_count || (count && !city_runs))submit();
    int a=(int)((x-origin_x)*SCALE+32768.5f)-32768;
    int b=(int)((x+w-origin_x)*SCALE+32768.5f)-32768;
    int l=(int)((y+y_base)*SCALE+32768.5f)-32768;
    int t=(int)((y+h+y_base)*SCALE+32768.5f)-32768;
    int u=(int)((z-origin_z)*SCALE+32768.5f)-32768;
    int v=(int)((z+d-origin_z)*SCALE+32768.5f)-32768;
    int f=eye_z>z+d*.5f?v:u,s=eye_x>x+w*.5f?b:a;
    T3DVertPacked *p=vtx+(cursor+count)/2;
    city_pair(p,  a,t,u,b,t,u,c);city_pair(p+1,b,t,v,a,t,v,c);
    city_pair(p+2,a,l,f,b,l,f,shade(c,224));city_pair(p+3,b,t,f,a,t,f,shade(c,224));
    city_pair(p+4,s,l,u,s,l,v,shade(c,177));city_pair(p+5,s,t,v,s,t,u,shade(c,177));
    city_runs++;
    count+=12;
}

static bool city_contains(const CityLot *b,float x,float z,float r) {
    return x>b->x-r && x<b->x+b->w+r && z>b->z-r && z<b->z+b->d+r;
}

// Keep storefronts in view from the opposite curb. Shorten the arm
// first. Only tilt above Orange when even the close lens won't fit.
// lead, like the field camera's, tapers out as the view goes vertical.
static float city_lens(const Game *g,float pitch,float lead) {
    static float last_arm,last_pitch,last_x,last_z,stamp;
    float stop=cam_dist;
    float k=fabsf(sn)<.0001f?10000:1/sn,l=fabsf(cs)<.0001f?10000:1/cs;
    for(unsigned i=0;i<sizeof(city_lots)/sizeof(*city_lots);i++) {
        const CityLot *b=&city_lots[i];
        float ox=g->x-b->x,oz=g->z-b->z;
        if(ox>stop+b->w+1 || oz>stop+b->d+1 || ox< -stop-1 || oz< -stop-1)continue;
        float a=(-ox-.18f)*k,c=(b->w-ox+.18f)*k;
        float d=(-oz-.18f)*l,e=(b->d-oz+.18f)*l;
        float first=fmaxf(fminf(a,c),fminf(d,e));
        float last=fminf(fmaxf(a,c),fmaxf(d,e));
        if(last>0 && first>=0 && last>first && first<stop)stop=first;
    }
    float dt=g->time-stamp;
    bool follow=dt>0 && dt<.25f && fabsf(g->x-last_x)+fabsf(g->z-last_z)<2.5f;
    float limit=fmaxf(.32f,stop-.22f);
    float cp=cosf(pitch);
    float arm=fminf(cam_dist,fmaxf(CLOSE_DISTANCE,(limit+lead*fminf(1,cp*1.6f))/cp));
    if(follow && arm>last_arm)arm=last_arm+(arm-last_arm)*fminf(1,dt*5);
    cam_dist=arm;
    float radius=arm-1.6f*lead;
    float max_cos=limit>=radius*.625f?(limit+lead)/arm:limit/fmaxf(.01f,radius);
    if(max_cos<cp)pitch=fminf(1.46f,acosf(max_cos));
    if(follow && pitch<last_pitch)pitch=last_pitch+(pitch-last_pitch)*fminf(1,dt*6);
    last_arm=arm;last_pitch=pitch;last_x=g->x;last_z=g->z;stamp=g->time;
    return pitch;
}

static void city_facing(int tile,float x,float z,float u,float v,
                        float base,float top,int w,int h,Color hi,Color low) {
    tex(CITY_BASE+tile,0,0,w,h,P(x,top,z),P(u,top,v),P(u,base,v),P(x,base,z),hi,low);
}
static void city_windows(int style,float x,float z,float w,float d,float y,float h) {
    int rows=32*(int)fmaxf(1,floorf(.5f+h*.2f));
    int cols=w>9?96:w<5?32:64;
    if(eye_z>z+d-.01f)city_facing(style,x,z+d,x+w,z+d,y,y+h,cols,rows,0xfffff7,0xb4c7d7);
    if(eye_z<z+.01f)city_facing(style,x+w,z,x,z,y,y+h,cols,rows,0xd4e9fc,0xa2b8cf);
    if(eye_x<x+.01f)city_facing(style,x,z,x,z+d,y,y+h,d>5?64:32,rows,0xb4d3ed,0x788aa9);
    if(eye_x>x+w-.01f)city_facing(style,x+w,z+d,x+w,z,y,y+h,d>5?64:32,rows,0xe4ecf6,0x8eabc4);
    if(eye_y>=y+h)floor_rect(x,y+h,z,w,d,0x869bb6);
}

static void city_corner(float x,float z,float w,float d,float base,float h,bool near) {
    // Recessed ground-floor arcade, framed corners and a lobby under
    // the shade of the first-storey overhang.
    city_windows(4,x+.07f,z+.06f,w-.14f,d-.12f,base,h);
    if(!near)return;
    city_box(x,base,z,w,.31f,d,0x8290a1);
    for(int s=0;s<2;s++) {
        float u=x+s*(w-.34f);
        for(int j=0;j<2;j++)city_box(u,base,z+j*(d-.36f),.34f,h,.36f,0xe1e4db);
    }
    for(float a=x+2.35f;a<x+w-1;a+=2.35f) {
        if(eye_z>z+d)city_box(a,base,z+d-.2f,.17f,h,.2f,0xd3e1dd);
        if(eye_z<z)city_box(a,base,z,.17f,h,.2f,0xd3e1dd);
    }
}
static void city_office(const CityLot *b,float d2) {
    int style=b->style;
    float x=b->x,z=b->z,w=b->w,d=b->d;
    float h=b->h,top=1+h;
    Color trim=city_trim[style],stone=(style&1)?0xf7e3d4:0xe3eef0;
    bool close=d2<27*27;
    city_corner(x,z,w,d,1,2.85f,close);
    city_box(x-.13f,3.79f,z-.13f,w+.26f,.39f,d+.26f,trim);
    float y=4.18f;
    if(h>15) {
        // Tall towers step back above the podium. Mechanical rooms,
        // striped shafts and differing setbacks break up the roofline.
        float sill=style==2?7.15f:9.4f;
        city_windows((style+1)%4,x,z,w,d,y,sill-y);
        city_box(x-.08f,sill,z-.08f,w+.16f,.32f,d+.16f,stone);
        y=sill+.32f;
        float setback=style&1?.26f:.53f;
        x+=setback;z+=setback;w-=setback*2;d-=setback*2;
    }
    city_windows(style,x,z,w,d,y,top-y-.44f);
    if(close && style!=2) {
        float sx=x+(eye_x>x+w*.5f?w-.18f:-.04f);
        float sz=z+(eye_z>z+d*.5f?d-.18f:-.04f);
        city_box(sx,y,sz,.23f,top-y,.23f,stone);
    }
    city_box(x-.08f,top-.44f,z-.08f,w+.16f,.44f,d+.16f,style==2?trim:stone);
    if(top>14) {
        city_box(x+w*.16f,top,z+d*.28f,w*.62f,1.06f,d*.48f,stone);
        city_box(x+w*.15f,top+.87f,z+d*.26f,w*.64f,.24f,d*.52f,trim);
        if((b->x&4) || h>24) {
            float u=x+.65f*w,v=z+.52f*d;
            city_box(u,top+1,v,.11f,3.1f,.11f,0x526275);
            city_box(u-.04f,top+3.85f,v-.04f,.19f,.24f,.19f,0xff5a34);
        }
    }
}

// Freestanding fittings, including the Center's pole and beacon, can
// cross the lens or pass between the player and a street-level camera.
static bool city_pole_hidden(float x,float z,float top,float clearance) {
    x-=eye_x;z-=eye_z;
    if(x*x+z*z<clearance*clearance && eye_y<top+1.05f)return true;
    float along=-x*sn-z*cs;
    if(along<0 || along>cam_dist*ct || fabsf(x*cs-z*sn)>1.02f)return false;
    return (eye_y-top)*ct<along*st;
}

// The harbour Center has its own marker, modelled in the round so it
// can be seen over the roofline from every street that leads to the quay.
static void city_beacon(float x,float height,float z) {
    if(city_pole_hidden(x,z,height+1,1.62f))return;
    city_box(x-.12f,1,z-.12f,.24f,height-1,.24f,0x385570);
    city_box(x-.22f,3,z-.22f,.44f,height-3.94f,.44f,0xe45038);
    for(int k=0;k<4;k++)
        city_box(x-.232f,3.4f+k*.92f,z-.232f,.464f,.12f,.464f,0xffdf8a);
    static const float radius[]={0,.63f,.91f,1,1,.91f,.63f,0};
    static const float high[]={1,.8f,.43f,.095f,-.095f,-.43f,-.8f,-1};
    static const Color colors[]={0xff915c,0xfc4946,0xeb2725,0x16213c,0xfdf7e5,0xd0d8e5,0x8ea8c1,0x5c6e7f};
    for(int i=0;i<8;i++) {
        float ax=dx[i],az=dz[i],bx=dx[(i+1)&7],bz=dz[(i+1)&7];
        if((ax+bx)*(eye_x-x)+(az+bz)*(eye_z-z)<-5)continue;
        Pt a=P(x,height+1,z),b=a;
        for(int k=0;k<7;k++) {
            Pt c=P(x+radius[k+1]*bx,height+high[k+1],z+radius[k+1]*bz);
            Pt d=P(x+radius[k+1]*ax,height+high[k+1],z+radius[k+1]*az);
            gradient(a,b,c,d,colors[k],k==3?colors[k]:shade(colors[k],222));
            a=d;b=c;
        }
    }
    for(int s=-1;s<=1;s+=2) {
        if((eye_z-z)*s<=0)continue;
        for(int q=0;q<2;q++) {
            float r=q?.194f:.325f,v=z+s*(1.01f+.02f*q);
            for(int i=0;i<8;i++)tri(P(x,height,v),P(x+r*dx[i],height+r*dz[i],v),
                P(x+r*dx[(i+1)&7],height+r*dz[(i+1)&7],v),q?0xfffdf4:0x151633);
        }
    }
}
static void city_letter(float x,float y,float z) {
    wall(x-1.02f,y-.63f,z,2.04f,1.26f,0x763443);
    wall(x-.94f,y-.55f,z+.032f,1.88f,1.1f,0xffe5b2);
    tri(P(x-.94f,y+.56f,z+.055f),P(x+.94f,y+.56f,z+.055f),
        P(x,y-.25f,z+.056f),0xb77463);
    tri(P(x-.94f,y+.56f,z+.078f),P(x+.94f,y+.56f,z+.078f),
        P(x,y-.14f,z+.078f),0xfff8dc);
    wall(x-.14f,y-.19f,z+.093f,.28f,.25f,0xe63c42);
}
static void city_deck(float x,float y,float z) {
    Pt a=P(x-1.46f,y-.28f,z),b=P(x+1.46f,y+.28f,z);
    gradient(P(a.x,a.y+.3f,z),P(b.x,b.y+.3f,z),P(b.x,b.y-.22f,z),P(a.x,a.y-.22f,z),
             0xffdf68,0xff7933);
    for(int s=-1;s<=1;s+=2) {
        float u=x+s*1.35f;
        tri(P(u,y+s*.27f+.28f,z+.01f),P(u+s*.61f,y+s*.27f+.62f,z+.01f),
            P(u,y+s*.27f-.21f,z+.01f),0xffb141);
        city_box(x+s-.18f,y+s*.19f-.55f,z-.11f,.36f,.37f,.21f,0x223250);
        wall(x+s-.11f,y+s*.19f-.48f,z+.12f,.22f,.22f,0xffc35a);
    }
}

// The lens stops at the lot boundary. The shop fronts project into the
// sidewalk beyond it. Keep a little clearance around the lens itself, and
// test the sightline to Orange's head when looking down at the doorstep.
static bool city_overhang_visible(float m,float f,float half,float depth,float bottom) {
    float w=half+.28f,d=depth+.28f;
    if(eye_z<f+d && fabsf(eye_x-m)<w)return false;
    if(eye_y<=bottom)return true;
    float t=(bottom-3.f)/(eye_y-3.f);
    float x=game->x+(eye_x-game->x)*t,z=game->z+(eye_z-game->z)*t;
    return fabsf(x-m)>=w || z>=f+d || z<f-.28f;
}

// Tailor's forms in lit display bays. The dress gathers at the sash and
// flares over the stand. Keep both windows behind the door hardware.
static void city_outfit(float x,float f,Color cloth,Color trim) {
    float z=f+.09375f;
    wall(x-.04f,1.4f,z,.08f,1.86f,0xd79846);
    wall(x-.42f,1.4f,z,.84f,.08f,0xffdd82);
    wall(x-.12f,2.9f,z,.24f,.29f,0xf8d59d);
    for(int s=-1;s<=1;s+=2) {
        float w=s*.43f;
        gradient(P(x,3.05f,z),P(x+w,2.94f,z),P(x+1.5f*w,2.62f,z+.034f),
                 P(x+.9f*w,2.54f,z+.034f),cloth,shade(cloth,196));
        tri(P(x,2.47f,z),P(x+1.48f*w,1.82f,z),P(x,1.76f,z+.086f),shade(cloth,185));
    }
    gradient(P(x-.44f,3,z+.016f),P(x+.44f,3,z+.016f),
             P(x+.29f,2.46f,z+.07f),P(x-.29f,2.46f,z+.07f),cloth,shade(cloth,217));
    tri(P(x-.23f,3,z+.044f),P(x+.23f,3,z+.044f),P(x,2.74f,z+.082f),trim);
    gradient(P(x-.29f,2.43f,z+.07f),P(x+.29f,2.43f,z+.07f),
             P(x+.46f,1.77f,z+.1f),P(x-.46f,1.77f,z+.1f),shade(cloth,230),cloth);
    wall(x-.32f,2.39f,z+.105f,.64f,.12f,trim);
}

static void city_boutique(float m,float f,float d2) {
    if(eye_z<f || !in_view(m,3.7f,f,6))return;
    const Color teal=0x07585d,cream=0xfff8df,gold=0xffc451;
    bool near=d2<24*24;
    // Retain the tower, podium and arcade around the street-level shop.
    // Neither the threshold nor the inset glass takes up sidewalk space.
    city_box(m-4.68f,1,f-.03f,9.36f,2.79f,.09f,teal);
    city_box(m-1.25f,1,f+.04f,2.5f,2.75f,.09f,cream);
    wall(m-1.1f,1,f+.148f,2.2f,2.64f,0x163951);
    for(int s=-1;s<=1;s+=2) {
        float a=m+s*.53f-.49f,x=m+s*2.93f;
        gradient(P(a,3.54f,f+.17f),P(a+.98f,3.54f,f+.17f),
                 P(a+.98f,1.16f,f+.17f),P(a,1.16f,f+.17f),0x1b4056,0x67adbc);
        gradient(P(x-1.44f,3.6f,f+.08f),P(x+1.44f,3.6f,f+.08f),
                 P(x+1.44f,1.4f,f+.08f),P(x-1.44f,1.4f,f+.08f),0x112e42,0x41817f);
        if(near) {
            wall(a,3.05f,f+.19f,.98f,.07f,gold);
            wall(m+s*.18f-.045f,2,f+.21f,.09f,.61f,gold);
            wall(x-1.44f,3.47f,f+.1f,2.88f,.12f,cream);
            wall(x-1.44f,1.29f,f+.1f,2.88f,.11f,gold);
            city_outfit(x,f,s<0?0xff7799:0x57e5cf,s<0?0xffeac6:0xffc451);
        }
    }
    if(near) {
        floor_rect(m-1.13f,1.021f,f+.1f,2.26f,1.42f,gold);
        floor_rect(m-1.05f,1.038f,f+.1f,2.1f,1.34f,teal);
    }
    // Match the striped, scalloped sunshade over the fitting room.
    if(city_overhang_visible(m,f,4.68f,1.05f,3.64f)) {
        city_box(m-4.68f,3.84f,f,9.36f,.12f,1.04f,0x643c40);
        for(int j=0;j<13;j++) {
            float x=m-4.68f+.72f*j;
            Color c=j&1?cream:0xfa7555;
            gradient(P(x,4.46f,f+.05f),P(x+.72f,4.46f,f+.05f),
                     P(x+.72f,4,f+1.05f),P(x,4,f+1.05f),c,shade(c,223));
            wall(x,3.8f,f+1.05f,.72f,.2f,c);
            if(near)gradient(P(x,3.8f,f+1.05f),P(x+.72f,3.8f,f+1.05f),
                       P(x+.54f,3.64f,f+1.05f),P(x+.18f,3.64f,f+1.05f),c,shade(c,194));
        }
    }
    if(!city_overhang_visible(m,f,2.95f,.28f,4.46f))return;
    city_box(m-2.95f,4.46f,f-.06f,5.9f,2.49f,.3f,0x153644);
    city_facing(10,m-2.89f,f+.27f,m+2.89f,f+.27f,4.52f,6.89f,64,32,0xffffff,0xfff5de);
    if(!near)return;
    // A fluted tangerine and leaf sit above the enamel plaque.
    Pt core=P(m,7.28f,f+.51f);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        tri(core,P(m+.54f*dx[i],7.28f+.5f*dz[i],f+.13f),
                 P(m+.54f*dx[j],7.28f+.5f*dz[j],f+.13f),dz[i]+dz[j]>0?0xffac2c:0xe86824);
    }
    wall(m-.26f,7.42f,f+.48f,.16f,.1f,cream);
    quad(P(m,7.73f,f+.24f),P(m+.27f,8.05f,f+.14f),
         P(m+.77f,8.03f,f+.13f),P(m+.55f,7.73f,f+.24f),0x52cb83);
}

static void city_store(const CityLot *b,float d2) {
    float x=b->x,z=b->z,w=b->w,d=b->d,m=x+w*.5f,f=z+d;
    Color trim=city_trim[b->style];
    bool center=b->style==CITY_CENTER,mail=b->style==CITY_MAIL;
    bool skate=b->style==CITY_SKATE,near=d2<29*29;
    city_corner(x,z,w,d,1,3.32f,near);
    // At the threshold the sign itself can fill the lens. Keep the
    // recessed ground floor in view when cutting away the upper storey.
    if(eye_z>f-1 && !city_overhang_visible(m,f,2.44f,.35f,4.57f))return;
    city_box(x-.1f,4.29f,z-.1f,w+.2f,.54f,d+.2f,trim);
    city_windows(mail?1:skate?2:0,x+.25f,z+.25f,w-.5f,d-.5f,4.82f,1.79f);
    city_box(x+.12f,6.61f,z+.12f,w-.24f,.36f,d-.24f,trim);
    city_box(x+1.32f,6.97f,z+1,w-2.64f,.48f,d-2.05f,0xffeed8);
    if(center && in_view(m+3.85f,6,f,5))city_beacon(m+3.85f,9.2f,f+.24f);
    if(eye_z<f-1)return;
    float r=mail?2.4f:2;
    city_box(m-r,1,f-.05f,2*r,3.4f,.22f,0xf6ede0);
    wall(m-1.28f,1,f+.204f,2.56f,3.1f,0x233859);
    for(int i=-1;i<=1;i+=2) {
        float a=m+i*.6f-.57f;
        gradient(P(a,3.87f,f+.24f),P(a+1.14f,3.87f,f+.24f),
                 P(a+1.14f,1,f+.24f),P(a,1,f+.24f),0x1c3955,0x6399aa);
        wall(a,2.15f,f+.265f,1.14f,.18f,0xffe4a7);
        wall(a,1.02f,f+.275f,1.14f,.22f,0x7998a7);
        if(near)city_box(m+i*1.55f-.16f,1,f+.14f,.32f,3.12f,.21f,trim);
    }
    // Cut away the canvas, frame and soffit together.
    if(city_overhang_visible(m,f,2.88f,1.26f,3.87f)) {
        city_box(m-2.85f,3.91f,f,5.7f,.23f,1.21f,0x3a4e61);
        for(int j=0;j<9;j++) {
            float a=m-2.88f+j*.64f;
            Color c=(j&1) && (mail||skate)?0xffedb5:trim;
            gradient(P(a,4.7f,f),P(a+.64f,4.7f,f),P(a+.64f,4.1f,f+1.26f),P(a,4.1f,f+1.26f),c,shade(c,228));
            wall(a,3.87f,f+1.26f,.64f,.23f,c);
        }
    }
    city_box(m-2.44f,4.57f,f-.31f,4.88f,1.8f,.49f,0x283d55);
    city_facing(5+b->style-CITY_CENTER,m-2.41f,f+.22f,m+2.41f,f+.22f,4.61f,6.32f,64,32,0xffffff,0xe1f7ff);
    if(near) {
        if(mail) {
            city_letter(m,6.95f,f+.21f);
            city_box(m+3.64f,1,f+.03f,.73f,1.45f,.52f,0xe03532);
            city_box(m+3.56f,2.42f,f,.89f,.19f,.61f,0xc02e24);
            wall(m+3.76f,2.16f,f+.59f,.5f,.12f,0x4d1e30);
        } else if(skate)city_deck(m,6.96f,f+.19f);
        else if(!center) {
            for(int i=0;i<3;i++)
                city_box(m-.84f+i*.6f,6.35f,f-.21f,.48f,.7f+i*.21f,.36f,i==1?0xffbf2d:0x3cadde);
        }
    }
}

static void city_gate(void) {
    // Open-ended arcade facing down the avenue to Route 57.
    if(!in_view(191,4,46,6))return;
    for(int k=0;k<2;k++) {
        float v=42+k*6;
        city_box(190,1,v,3,4.42f,2,0xe5dfc7);
        city_box(189.83f,1,v-.05f,3.28f,.46f,2.1f,0x546785);
        city_box(189.84f,3.12f,v-.05f,3.26f,.28f,2.1f,0x398879);
    }
    city_box(189.57f,5.35f,41.62f,3.9f,.83f,8.76f,0x235c65);
    city_box(189.93f,6.18f,41.95f,3.02f,.48f,8.1f,0x58ac94);
    gradient(P(192.6f,5.3f,44),P(192.6f,5.3f,48),P(192.6f,1,48),P(192.6f,1,44),
             0x12193a,0x466885);
    city_facing(9,189.52f,43.69f,189.52f,48.31f,4.72f,6.1f,64,32,0xfffff5,0xffebc7);
}

// The supports stand on the stone planter rims. The lanterns overhang
// the walk, leaving both the footway and the gangplank clear.
typedef struct { uint8_t x,z; int8_t sx,sz; } CityLamp;
static const CityLamp city_lamps[]={
    {131,91,1,-1},{141,91,-1,1},{129,65,1,-1},{141,65,-1,-1},
    {157,65,-1,-1},{175,65,-1,-1},{185,65,1,-1},{129,49,1,-1},
    {141,49,-1,-1},{165,49,1,-1},{185,49,1,-1},
    {153,83,-1,1},{161,83,-1,1},{169,83,1,1},{183,83,-1,1}
};
static Pt city_bulb(const CityLamp *l) {
    return P(l->x+1.46f*l->sx,4.79f,l->z+.77f*l->sz);
}
// Cull the entire arm as a unit when the camera passes through it.
// Also protect Orange's silhouette on long shots down the sidewalk.
// The lantern and the halo must use exactly the same cutaway.
static bool city_lamp_hidden(const CityLamp *l,Pt bulb) {
    return city_pole_hidden(bulb.x-.335f*l->sx,bulb.z,5.55f,2.28f);
}
static void city_lamp_posts(void) {
    for(unsigned i=0;i<sizeof(city_lamps)/sizeof(*city_lamps);i++) {
        const CityLamp *l=&city_lamps[i];
        Pt p=city_bulb(l);
        if(!in_view(p.x,3.3f,p.z,2.4f) || city_lamp_hidden(l,p))continue;
        float x=p.x-l->sx*.67f,z=p.z;
        float range=(eye_x-x)*(eye_x-x)+(eye_z-z)*(eye_z-z);
        if(range>38*38)continue;
        city_box(x-.066f,1.38f,z-.066f,.132f,3.82f,.132f,0x344364);
        city_box(fminf(x,p.x)-.085f,5.06f,z-.085f,.84f,.16f,.17f,0x304057);
        city_box(p.x-.20f,4.99f,z-.20f,.4f,.13f,.40f,0x245284);
        gem(p.x,p.y,p.z,.198f,.26f,.198f,light.lamps>88?0xffea92:0xfff6ce);
        if(range>18*18)continue;
        city_box(x-.115f,1.36f,z-.115f,.23f,.52f,.23f,0x293955);
        city_box(x-.135f,1.81f,z-.135f,.27f,.095f,.27f,0xefae5d);
        city_box(p.x-.14f,4.49f,z-.14f,.28f,.112f,.28f,0x193157);
    }
}

static void city_lights(void) {
    begin_pools();
    for(unsigned i=0;i<sizeof(city_lamps)/sizeof(*city_lamps);i++) {
        const CityLamp *l=&city_lamps[i];
        Pt p=city_bulb(l);
        if(!in_view(p.x,3.4f,p.z,4.4f) || city_lamp_hidden(l,p))continue;
        float dist=(eye_x-p.x)*(eye_x-p.x)+(eye_z-p.z)*(eye_z-p.z);
        float level=light.lamps*(1-ease(dist,25*25,38*38))/255.f;
        if(level<=0)continue;
        float x=p.x+sn*ct*.32f,y=p.y+st*.32f,z=p.z+cs*ct*.32f;
        light_pool(x,y,z,.96f,95*level,false,0xffdc68,0xff8f22);
        light_pool(x,y,z,.26f,250*level,false,0xffffed,0xffec9e);
        // Pools are on the level concrete. Fade out before the far tiles
        // where the less precise ground strip might intersect them.
        if(dist<21*21)light_pool(p.x,1.045f,p.z,2.39f,76*level*(1-ease(dist,16*16,21*21)),
                                 true,0xffce78,0xffb565);
    }
    end_pools();
}

static void kinnow_street(void) {
    if(field_district!=DIST_KINNOW || !in_view(138,10,54,76))return;
    for(unsigned i=0;i<sizeof(city_hills)/sizeof(*city_hills);i++) {
        const CityLot *b=city_hills+i;
        float x=b->x+b->w*.5f,z=b->z+b->d*.5f;
        if(in_view(x,1+b->h*.5f,z,.5f*b->h+5))
            city_office(b,(eye_x-x)*(eye_x-x)+(eye_z-z)*(eye_z-z));
    }
    for(unsigned i=0;i<sizeof(city_lots)/sizeof(*city_lots);i++) {
        const CityLot *b=&city_lots[i];
        float x=b->x+b->w*.5f,z=b->z+b->d*.5f;
        float r=.5f*(b->h+fmaxf(b->w,b->d))+2;
        if(!in_view(x,1+b->h*.5f,z,r))continue;
        if(eye_y<b->h+1.18f && city_contains(b,eye_x,eye_z,.11f))continue;
        float d2=(eye_x-x)*(eye_x-x)+(eye_z-z)*(eye_z-z);
        if(b->style>=CITY_CENTER)city_store(b,d2);
        else {
            city_office(b,d2);
            if(x==KINNOW_BOUTIQUE_X && b->z+b->d+1==KINNOW_BOUTIQUE_Z)
                city_boutique(x,b->z+b->d,d2);
        }
    }
    city_gate();
    city_lamp_posts();
    for(unsigned i=0;i<sizeof(city_palms)/sizeof(*city_palms);i++) {
        int x=city_palms[i][0],z=city_palms[i][1];
        if(!in_view(x,1.3f,z,1.5f))continue;
        float foot=x==189 && z==81?.1f:1.f;
        city_box(x-1,foot,z-1,2,1.27f-foot,2,0x9faac1);
        city_box(x-.99f,1.27f,z-.99f,1.98f,.14f,1.98f,0xfff3d8);
        floor_rect(x-.83f,1.43f,z-.83f,1.66f,1.66f,0x659843);
        if(visible(x,z,2) && (x-eye_x)*(x-eye_x)+(z-eye_z)*(z-eye_z)<18*18) {
            for(int j=0;j<7;j++) {
                float u=x+.64f*dx[j],v=z+.64f*dz[j];
                gem(u,1.43f,v,.29f,.34f,.26f,j%2?0x66be44:0x208266);
                if(j%2)gem(u,1.72f,v,.16f,.14f,.13f,i%3?0xff7146:0xffdc57);
            }
        }
    }
    for(int z=86;z<104;z+=3)if(in_view(150,.5f,z+1.5f,2)) {
        gradient(P(150,1,z+3),P(150,1,z),P(150,-.1f,z),P(150,-.1f,z+3),0xc6cdd1,0x486781);
        city_box(149.82f,.09f,z,.24f,.92f,.16f,0x6f8191);
    }
}
#pragma GCC pop_options
