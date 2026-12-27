#include "fishing.h"

// A flat cord always presents its width to the lens, even when looking
// down the line from behind Orange. Keep a single pixel at field distance.
static void silk(Pt a,Pt b,float thickness,Color ink) {
    float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    float ex=a.x-eye_x,ey=a.y-eye_y,ez=a.z-eye_z;
    float i=y*ez-z*ey,j=z*ex-x*ez,k=x*ey-y*ex;
    float w=thickness/sqrtf(fmaxf(.00001f,i*i+j*j+k*k));
    i*=w;j*=w;k*=w;
    quad(P(a.x+i,a.y+j,a.z+k),P(b.x+i,b.y+j,b.z+k),
         P(b.x-i,b.y-j,b.z-k),P(a.x-i,a.y-j,a.z-k),ink);
}

static Pt along_rod(Pt a,float s,float c,float length,float pitch) {
    float h=length*cosf(pitch);
    return P(a.x+s*h,a.y+length*sinf(pitch),a.z+c*h);
}

// Three-sided sections share end rings. The winding thread and ferrules
// are short sections in their own colors instead of decals.
static void rod_link(Pt a,Pt b,float s,float c,float pitch,float r,float t,Color color) {
    Pt q[3],p[3];
    float v=cosf(pitch),h=sinf(pitch);
    for(int j=0;j<3;j++) {
        float k=j==0?1.f:-.5f,w=j==0?0.f:j==1?.866f:-.866f;
        float x=w*c-k*h*s,z=-w*s-k*h*c,y=k*v;
        p[j]=P(a.x+x*r,a.y+y*r,a.z+z*r);
        q[j]=P(b.x+x*t,b.y+y*t,b.z+z*t);
    }
    for(int j=0;j<3;j++) {
        int k=(j+1)%3;
        gradient(p[j],p[k],q[k],q[j],shade(color,j==1?150:213),j==2?shade(color,199):color);
    }
}

static void cork(Pt p,float r) {
    // The top is bright vermilion. The stem stays above the water as the
    // weighted skirt dips below it.
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        Pt a=P(p.x+r*dx[i],p.y,p.z+r*dz[i]);
        Pt b=P(p.x+r*dx[j],p.y,p.z+r*dz[j]);
        Pt u=P(p.x+.81f*r*dx[i],p.y+.69f*r,p.z+.81f*r*dz[i]);
        Pt v=P(p.x+.81f*r*dx[j],p.y+.69f*r,p.z+.81f*r*dz[j]);
        tri(a,b,P(p.x,p.y-r*1.32f,p.z),shade(0xfff5cc,i<4?231:185));
        gradient(a,b,v,u,0xb42c28,i<4?0xff6933:0xe23413);
        tri(u,v,P(p.x,p.y+1.23f*r,p.z),i<4?0xff9c44:0xf76c32);
    }
    silk(P(p.x,p.y+r,p.z),P(p.x,p.y+1.96f*r,p.z),.018f,0xffffb8);
}

static void rod_draw(const Game *g,float x,float y,float z,float dir,Pt bait) {
    const CastLine *line=&g->fishing;
    RodPose pose=rod_pose(g);
    float h[3];
    actor_rod_grip(g,ACT_ORANGE,dir,x-origin_x,y,z-origin_z,h);
    Pt grip=P(origin_x+h[0],h[1],origin_z+h[2]);
    float s=sinf(dir),c=cosf(dir);
    Pt handle=along_rod(grip,s,c,-.286f,pose.pitch);
    Pt tip=along_rod(grip,s,c,.088f,pose.pitch);
    rod_link(handle,tip,s,c,pose.pitch,.049f,.041f,0x60382d);
    Pt axle=along_rod(grip,s,c,-.11f,pose.pitch);
    Pt rim=P(axle.x+c*.116f,axle.y-.028f,axle.z-s*.116f);
    rod_link(axle,rim,c,-s,0,.091f,.087f,0x476079);
    silk(axle,rim,.034f,0xffc75a);
    bool bamboo=line->rod==BAG_BAMBOO_ROD;
    float span=bamboo?.31f:line->rod==BAG_GOOD_ROD?.344f:.385f;
    Color shaft=bamboo?0xffce68:line->rod==BAG_GOOD_ROD?0x48beaa:0xef4c35;
    for(int i=0;i<6;i++) {
        float r=.041f-i*.0043f;
        float pitch=pose.pitch-pose.bend*.033f*i*(i+1);
        Pt joint=along_rod(tip,s,c,.055f,pitch);
        rod_link(tip,joint,s,c,pitch,r+.004f,r,0x3d2c39);
        tip=along_rod(joint,s,c,span-.055f,pitch);
        rod_link(joint,tip,s,c,pitch,r,r-.0043f,shaft);
    }
    Pt hanging=along_rod(tip,s,c,.064f+.20f*sinf(g->time*5.4f),.05f);
    hanging.y-=.44f;
    float flight=pose.air*(1-pose.back);
    if(line->pond)flight=line->time==0?0:1.f;
    bait.x=hanging.x+flight*(bait.x-hanging.x);
    bait.z=hanging.z+flight*(bait.z-hanging.z);
    bait.y=hanging.y+flight*(bait.y-hanging.y);
    if(!line->pond)bait.y+=4*flight*(1-flight)*(pose.back?.47f:1.17f);
    float sag=flight*(line->bite?.025f:line->pond?.123f:.172f);
    float radius=fmaxf(.0095f,cam_dist*.00175f);
    Pt last=tip;
    for(int j=1;j<=6;j++) {
        float t=j/6.f;
        Pt p=P(tip.x+t*(bait.x-tip.x),tip.y+t*(bait.y-tip.y)-4*sag*t*(1-t),tip.z+t*(bait.z-tip.z));
        silk(last,p,radius,line->bite?0xffffcb:0xd4fcf5);
        last=p;
    }
    cork(bait,line->pond?.096f:.114f);
}

// A shore trainer holds a resting cast independently of Orange. Do not
// borrow her line's hook timer or snap his rod up when she gets a bite.
static void angler_rod(const Game *g,const Character *a) {
    float x=a->x,z=a->z,dx=x-eye_x,dz=z-eye_z;
    float d2=dx*dx+dz*dz;
    if(d2>27*27)return;
    float s=sinf(a->dir),c=cosf(a->dir);
    float u=x+3.41f*s,v=z+3.41f*c;
    if(!wet(ground_at(u,v)))return;
    Pt grip;
    if(d2<16*16) {
        float h[3];
        actor_rod_grip(g,a->role,a->dir,x-origin_x,a->y,z-origin_z,h);
        grip=P(origin_x+h[0],h[1],origin_z+h[2]);
    } else grip=P(x+.49f*s-.147f*c,a->y+1.08f,z+.49f*c+.147f*s);
    float pitch=waiting_rod(g->time).pitch;
    Pt tip=along_rod(grip,s,c,1.914f,pitch);
    Pt handle=along_rod(grip,s,c,-.29f,pitch);
    if(d2>=16*16) {
        silk(handle,tip,.049f,0x8c4d35);
        return;
    }
    rod_link(handle,grip,s,c,pitch,.054f,.049f,0x4e342e);
    rod_link(grip,tip,s,c,pitch,.043f,.018f,0xf79939);
    Pt ring=along_rod(grip,s,c,.096f,pitch);
    rod_link(grip,ring,s,c,pitch,.055f,.052f,0x344454);
    Pt bait=P(u,.091f+.057f*sinf(g->time*3.71f+x),v);
    Pt mid=P((tip.x+u)*.5f,(tip.y+bait.y)*.5f-.19f,(tip.z+v)*.5f);
    silk(tip,mid,.014f,0xd8f6f4);silk(mid,bait,.014f,0xd8f6f4);
    cork(bait,.1f);
    ripple(u,v,.246f+.052f*sinf(g->time*4+x),.048f,0xe4ffff,0x24);
}

static void rod_field(const Game *g,const Character *a) {
    const CastLine *f=&g->fishing;
    float t=f->time-f->stop;
    float dip=f->bite?-.104f*sinf(16*fminf(.194f,t)):0;
    float v=.094f+dip+.036f*sinf(8*g->time);
    rod_draw(g,a->x,a->y,a->z,a->dir,P(f->x,v,f->z));
    if(f->time>.76f && t<.13f) {
        float radius=.272f+.057f*sinf(g->time*6);
        ripple(f->x,f->z,radius,.045f,0xdffffe,0x12);
    }
}
