#pragma GCC push_options
#pragma GCC optimize("Os")
#include "stage_water.inc"
#include "stage_stone.inc"
#include "stage_energy.inc"
#include "stage_nature.inc"
#include "stage_contact.inc"

// Let the 3D target occlude the far side of a strike. Contact timing
// comes from the original sprite script, not a second hit calculation.
static void bolt_ribbon(Pt a,Pt b,float w,Color edge) {
    // Parallel strips keep the white-hot core and the yellow rim in
    // the same plane without depending on a z-equality test.
    float ox=cs*w,oz=-sn*w;
    Pt l=P(a.x-ox,a.y,a.z-oz),r=P(a.x+ox,a.y,a.z+oz);
    Pt end_l=P(b.x-ox,b.y,b.z-oz),end_r=P(b.x+ox,b.y,b.z+oz);
    gradient(l,end_l,b,a,edge,0xfffadc);
    gradient(r,end_r,b,a,edge,0xffffef);
}
static void bolt_around(Pt center,float h,float r,unsigned phase,int arm,bool behind) {
    Pt last=center;
    int side=arm==0?-1:1;
    for(int j=0;j<=8;j++) {
        unsigned f=seed(phase*33+j,11+arm);
        float k=.125f*j;
        float w=r*(.18f+.15f*(f&3)+.58f*sinf(k*3.141593f));
        float x=side*w;
        float z=(behind?-.35f:.27f)*r+((int)(f>>4&7)-4)*.04f;
        Pt p=P(center.x+cs*x+sn*z,center.y+(1-k)*h,center.z-sn*x+cs*z);
        if(j)bolt_ribbon(last,p,.032f+.011f*(f>>9&3),j&1?0xffb100:0xffe728);
        last=p;
    }
    glint(last,.099f,.27f,0xffe122);
}
static void storm_bolt(const Duel *d,Pt center,float h,bool full) {
    float time=duel_fx_time(d);
    const uint8_t *frame=move_fx_frame(&d->fx,time);
    if(!frame)return;
    if(!frame[full?FX_BOLT_CORE:FX_OBJECTS])return;
    unsigned phase=(unsigned)(time*12);
    float r=fminf(.8f,fmaxf(.38f,h*.44f));
    center.y+=.044f;
    h=fminf(h+.31f,2.71f);
    bolt_around(center,h,r,phase,0,phase&1);
    bolt_around(center,h,r,phase,1,!(phase&1));
    if(!full)return;
    // A broken fork from the clouds follows the opening and final surge.
    float t=time/d->fx.seconds;
    if(t<.125f || (t>.30f && t<.68f))return;
    Pt end=P(center.x,center.y+h*.89f,center.z);
    for(int k=1;k<6;k++) {
        float dx=((int)(seed(k,phase)&31)-16)*.040f;
        Pt top=P(center.x+cs*dx,center.y+h*.89f+k*.58f,center.z-sn*dx);
        bolt_ribbon(end,top,.095f-.008f*k,0xffb931);
        end=top;
    }
    glint(P(center.x,center.y+h*.89f,center.z),.30f,.22f,0xffdf35);
}
#include "stage_shapes.inc"
#include "stage_wind.inc"
#include "stage_mind.inc"
#include "stage_shields.inc"
#include "stage_strikes.inc"
#include "stage_fields.inc"
#include "stage_charge.inc"
#include "stage_brawls.inc"
static void move_geometry(const Duel *d,const float x[4],const float y[4],const float z[4],const float h[4],const DuelSize dims[4],float source_height) {
    const MoveFx *f=&d->fx;
    float time=duel_fx_time(d);
    if(!f->data || f->target>=4 || time>=f->seconds || mind_move(f->move))return;
    if(time<0 && move_fx_mesh(f)!=FX_WIND)return;
    float t=time/f->seconds;
    int pos=f->target;
    Pt center=P(origin_x+x[pos],y[pos],origin_z+z[pos]);
    int actor=f->actor;
    Pt source=P(origin_x+x[actor],y[actor]+.69f*source_height,origin_z+z[actor]);
    float hit=f->strike/f->seconds;
    FxMesh mesh=move_fx_mesh(f);
    if(!f->charge && h[pos]>.02f) {
        float size=fminf(1.78f,.68f+h[pos]*.43f);
        Pt mid=center;
        mid.y+=h[pos]*(duel_substitute(d,pos)?.5f:monster_center_height(pos));
        switch(f->move) {
            case BD_SWORDS_DANCE:case BD_NO_RETREAT:blade_dance(mid,size,t);return;
            case BD_WRAP:case BD_COIL:case BD_BIND:case BD_CONSTRICT:case BD_WRING_OUT:
                coil_around(mid,size,fminf(1.37f,.094f+fmaxf(.34f,dims[pos].shadow*h[pos])),t,f->move);
                return;
            case BD_THUNDER:thunder_fork(center,h[pos],t);return;
            default:break;
        }
    }
    if(mesh>=FX_FLAME) {
        center.y+=(duel_substitute(d,pos)?.54f:monster_center_height(pos))*h[pos];
        float point[3];
        if(!duel_substitute(d,actor) && monster_launch_point(actor,point)) {
            source=P(origin_x+point[0],point[1],origin_z+point[2]);
        } else {
            float vx=center.x-source.x,vz=center.z-source.z;
            float reach=fminf(.245f,source_height*.275f/(.01f+sqrtf(vx*vx+vz*vz)));
            source.x+=reach*vx;source.z+=reach*vz;
        }
    }
    switch(mesh) {
        case FX_WIND:wind_scene(d,source,x,y,z,h,dims);return;
        case FX_FLAME:fire_stream(source,center,t,hit,f->move);return;
        case FX_SPRAY:water_stream(source,center,t,hit,f->move);return;
        case FX_BEAM:beam(source,center,t,hit,f->move);return;
        case FX_VINE:vine_whip(source,center,t,hit,f->move==BD_POWER_WHIP);return;
        case FX_ORB:energy_ball(source,center,t,hit,f->move);return;
        case FX_LEAVES:leaves(source,center,t,hit,f->move);return;
        case FX_BREAKER:breaker(d,t);return;
        case FX_WHIRL:whirling_water(center,h[pos],t);return;
        case FX_STONE:
            center.y+=.51f*h[pos];
            thrown_rock(source,center,t,hit,f->move);
            return;
        case FX_SPIRES:stone_edge(center,h[pos],t,hit,f->move==BD_EARTH_POWER);return;
        case FX_QUAKE:broken_ground(source,center,t,hit,f->move);return;
        case FX_FALL:
            for(int i=0;i<4;i++) {
                bool other=d->battle.doubles && f->move==BD_ROCK_SLIDE && (i&1)!=(actor&1);
                if(h[i]>.02f && (other || i==pos))
                    falling_rocks(P(origin_x+x[i],y[i],origin_z+z[i]),h[i],t,hit,i,f->move==BD_ROCK_TOMB);
            }
            return;
        default:break;
    }
    if(h[pos]<=.02f)return;
    if(f->move==BD_THUNDERBOLT || f->move==BD_THUNDERSHOCK)
        storm_bolt(d,center,h[pos],f->move==BD_THUNDERBOLT);
}
#pragma GCC pop_options
