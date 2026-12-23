// Air currents occupy the same space as the moving models. Each tapered
// section has a hot edge and a soft lee side. Transparent faces test the
// existing depth buffer but never seal off the actor inside the vortex.
typedef struct { Color mist, edge, debris; } AirInk;
static AirInk wind_ink(unsigned move) {
    switch(move) {
        case BD_HEAT_WAVE:    return (AirInk){0xe43822,0xffdc6b,0xff7922};
        case BD_BLIZZARD:     return (AirInk){0x5994fa,0xffffff,0xceffff};
        case BD_ICY_WIND:     return (AirInk){0x318bd3,0xd7ffff,0x84e8fc};
        case BD_OMINOUS_WIND: return (AirInk){0x46208a,0xcd8aff,0x8d43d7};
        case BD_SILVER_WIND:  return (AirInk){0x7e96b7,0xfff9ef,0xd5edff};
        case BD_TWISTER:      return (AirInk){0x532ea4,0xc6bbff,0x93a8ee};
        case BD_HURRICANE:    return (AirInk){0x216182,0xc4f8ff,0x90cd46};
        case BD_AEROBLAST:    return (AirInk){0x5dc3ed,0xffffbd,0xe5feff};
        case BD_RAZOR_WIND:   return (AirInk){0x5b9da4,0xfff9ba,0xd4ef9b};
        case BD_AIR_SLASH:case BD_AIR_CUTTER:
                               return (AirInk){0x3471c9,0x97ffff,0xdfffff};
        case BD_TAILWIND:     return (AirInk){0x22a99c,0xbeffe0,0x62ef8d};
        default:              return (AirInk){0x6fbaba,0xe8fff9,0x8ad13d};
    }
}
static void air_begin(void) {
    submit();
    rdpq_mode_push();
    rdpq_set_mode_standard();
    rdpq_mode_antialias(AA_NONE);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_alphacompare(3);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}
static inline void air_vert(Pt p,Color ink,int alpha) {
    vertex(p,ink);
    *t3d_vertbuffer_get_color(vtx,cursor+count-1)=(ink<<8)|alpha;
}
// A complete strip fits one RSP batch. Its inner seam carries the
// specular colour, while width and opacity taper independently.
static void air_edge(Pt a,Pt b,AirInk ink,int alpha,int section) {
    int k=count;
    air_vert(a,ink.mist,alpha>>4);
    air_vert(line_point(a,b,.81f),ink.edge,alpha);
    air_vert(b,0xffffff,alpha*3>>2);
    if(!section)return;
    for(int j=k;j<k+2;j++) {
        face(j-3,j-2,j);
        face(j,j-2,j+1);
    }
}
static void air_fleck(Pt p,float size,float phase,Color ink,bool leaf) {
    if(size<.013f)return;
    if(count>BATCH-5)submit();
    float u=cosf(phase)*size,v=sinf(phase)*size;
    float w=leaf?.42f:.53f;
    int k=count;
    vertex(P(p.x+u,p.y+v*.75f,p.z-v*.68f),color_mix(ink,0xffffd5,143));
    vertex(P(p.x+v*w,p.y-u*w,p.z+u*w*.72f),ink);
    vertex(P(p.x-u,p.y-v*.75f,p.z+v*.68f),color_mix(ink,0x251d32,116));
    vertex(P(p.x-v*w,p.y+u*w,p.z-u*w*.72f),color_mix(ink,0x212041,87));
    vertex(P(p.x,p.y+size*.24f,p.z+size*.32f),leaf?ink:0xf6ffff);
    for(int i=0;i<4;i++)face(k+i,k+((i+1)&3),k+4);
}
static void air_floor(Pt foot,float r,float spin,float fade,AirInk ink) {
    // Broken rings lift from the ground as the column forms.
    for(int lane=0;lane<3;lane++) {
        if(count>BATCH-24)submit();
        for(int j=0;j<8;j++) {
            float t=j*(1.f/7),a=spin+lane*2.0944f-1.81f*t;
            float x=cosf(a)*r,z=sinf(a)*r;
            float q=.7f+.24f*t,ht=.023f+.13f*t*t;
            Pt low=P(foot.x+x*q,foot.y+ht,foot.z+z*q);
            Pt high=P(foot.x+x*(q+.21f),foot.y+ht+.06f,foot.z+z*(q+.21f));
            air_edge(high,low,ink,(int)(fade*528*t*(1-t)),j);
        }
    }
}
static void air_column(Pt foot,float radius,float height,float t,float hit,float time,
                       AirInk ink,bool storm,bool water,bool sand) {
    float out=ease(t,hit+.025f,1);
    float wake=ease(t,storm?.14f:.035f,storm?.41f:.27f);
    float strength=wake*(1-out);
    if(strength<.015f)return;
    // The funnel opens upward. Its foot stays on the impact point,
    // while the crown whips off axis, then unravels after contact.
    float spin=time*(storm?13.3f:10.6f);
    float r=radius*(.62f+.51f*wake+.36f*out);
    float high=height*(.22f+.78f*wake);
    float xlean=.34f*sinf(time*5.2f),zlean=.24f*cosf(time*5.2f);
    foot.y+=out*out*high*.46f;
    air_floor(foot,r*1.33f,spin*1.27f,strength,ink);
    for(int j=0;j<(storm?6:5);j++) {
        int steps=j<3?19:11;
        if(count>BATCH-3*(steps+1))submit();
        float a=spin*(j<3?1:1.28f)+(j%3)*2.0944f;
        float start=j<3?0:(.08f+(j-3)*.27f);
        float sweep=j<3?1.f:.365f;
        float width=high*(j<3?.157f:.045f);
        for(int k=0;k<=steps;k++) {
            float u=(float)k/steps,level=start+u*sweep,puff=level*level;
            float theta=a-(storm?8.3f:10.8f)*level;
            float nx=cosf(theta),nz=sinf(theta);
            float radial=r*((storm?.46f:.27f)+.51f*level+.37f*puff+(j<3?0:.14f));
            float x=foot.x+xlean*puff,z=foot.z+zlean*puff;
            float y=foot.y+high*level;
            float shape=4*u*(1-u),w=width*(.24f+.76f*shape)*(.69f+level);
            Pt low=P(x+nx*radial,y,z+nz*radial);
            Pt highp=P(x+nx*(radial+w*.57f),y+w,z+nz*(radial+w*.57f));
            float gleam=.77f+.23f*(nx*sn+nz*cs);
            int alpha=(int)(strength*gleam*shape*(j<3?207:247));
            air_edge(highp,low,ink,alpha,k);
        }
    }
    for(int j=0;j<19;j++) {
        unsigned key=seed(j,71);
        float u=unit_cycle(time*(.52f+(key&7)*.033f)+(key>>9&255)/256.f);
        float a=spin*.95f+j*2.4f-u*2.54f;
        float q=(.77f+.58f*u+.23f*u*u)*r;
        float size=strength*(.067f+.013f*(key>>6&7))*fminf(1,7*u*(1-u));
        bool leaf=storm && !water && !sand && (j%3!=0);
        Color c=water?0x82e0ff:leaf?(j&1?ink.debris:0xf3c94c):sand?0xe4b895:storm?0xb28b6c:ink.debris;
        air_fleck(P(foot.x+q*cosf(a)+xlean*u*u,foot.y+.04f+u*high,foot.z+q*sinf(a)+zlean*u*u),
                  size,a*1.72f+j,c,leaf);
    }
}
// Cross sections follow the line between the animated emitter and the
// target. Each ribbon travels through the plane of the hit, then breaks up.
#include "stage_squall.inc"
static void air_jet(Pt src,Pt to,float r,float t,float hit,float time,
                    AirInk ink,unsigned move,bool water) {
    bool tail=move==BD_TAILWIND,blast=move==BD_AEROBLAST,storm=move==BD_HURRICANE;
    float dx=to.x-src.x,dz=to.z-src.z,inv=1.f/sqrtf(.001f+dx*dx+dz*dz);
    float sx=dz*inv,sz=-dx*inv;
    float end=storm?.53f:hit;
    float fade=ease(t,0,.16f)*(1-ease(t,storm?.49f:.81f,storm?.68f:1.f));
    if(fade<.016f)return;
    float front=1.20f*ease(t,.02f,end+.08f);
    float back=1.19f*ease(t,storm?.29f:tail?.41f:hit-.26f,storm?.73f:1.f);
    float spin=(blast?18.f:12.f)*time;
    int streams=tail?4:blast?6:storm?3:5;
    for(int j=0;j<streams;j++) {
        if(count>BATCH-36)submit();
        float offset=j*(6.2831853f/streams)+spin;
        float lead=fminf(1.42f,front*(j&1?.87f:1.04f));
        float trail=fmaxf(0,back-.087f*(j%3));
        for(int i=0;i<=11;i++) {
            float k=(float)i/11,u=trail+(lead-trail)*k;
            float theta=offset-u*(tail?3.1f:6.52f);
            float v=cosf(theta),w=sinf(theta);
            float shape=4*k*(1-k);
            float radius=r*(blast?.12f+.41f*u:tail?.85f:.14f+.7f*u);
            float width=r*shape*(blast?.30f:tail?.115f:.17f);
            Pt axis=line_point(src,to,u);
            axis.y+=tail?.21f*sinf(6.28f*u):0;
            Pt a=P(axis.x+sx*v*radius,axis.y+radius*w,axis.z+sz*v*radius);
            Pt b=P(a.x+sx*(v+.36f*w)*width,a.y+(w-.36f*v)*width,a.z+sz*(v+.36f*w)*width);
            air_edge(a,b,ink,(int)(fade*shape*(blast?247:215)),i);
        }
    }
    if(blast) {
        Pt a=line_point(src,to,back),b=line_point(src,to,front);
        energy_strip(a,b,.013f,fade*.19f,0xffffff,0x84dfff);
        glint(b,.28f*fade,.36f,ink.edge);
    }
    for(int j=0;j<19;j++) {
        unsigned key=seed(j,136);
        float step=unit_cycle(time*(.76f+(key&15)*.036f)+(key>>9&255)/256.f);
        float u=back+step*(front-back);
        float size=(.054f+(key>>6&7)*.009f)*fade*4*step*(1-step);
        float a=spin*.75f+j*2.4f-6.f*u;
        float q=r*(.18f+.8f*u+.017f*(key>>3&15));
        Pt p=line_point(src,to,u);
        float side=q*cosf(a);
        p.x+=sx*side;p.z+=sz*side;p.y+=q*sinf(a)+.09f;
        bool leaf=!water && tail;
        if(leaf)
            air_fleck(p,size,a*1.6f+j,leaf && j%4==0?0xffcb42:ink.debris,leaf);
        else glint(p,size,.26f,water?0xbbf5ff:ink.debris);
    }
}
// A curved blade has a broad centre, two pointed tips and a travelling
// highlight. The crosscut and single slash use different swing planes.
static void air_blades(Pt src,Pt to,float r,float t,float hit,AirInk ink,unsigned move) {
    int blades=move==BD_AIR_SLASH?1:move==BD_RAZOR_WIND?3:2;
    float x=to.x-src.x,z=to.z-src.z,inv=1.f/sqrtf(.001f+x*x+z*z);
    x*=inv;z*=inv;
    for(int i=0;i<blades;i++) {
        float delay=(blades-1-i)*.106f;
        float u=ease(t,.04f+.085f*i,hit-delay);
        float vanish=ease(t,hit-delay,1.f-.55f*delay);
        float glow=ease(t,.04f+.085f*i,.22f+.085f*i)*(1-vanish);
        if(glow<.015f)continue;
        float angle=(i&1?-.72f:.72f)+.53f*(u-.5f)+(i==2?1.24f:0);
        float side=sinf(angle),up=cosf(angle);
        Pt a=line_point(src,to,u+.103f*vanish);
        if(count>BATCH-45)submit();
        for(int j=0;j<=14;j++) {
            float k=j*(1.f/7)-1,p=1-k*k;
            float w=r*(.35f+.77f*u+.36f*vanish);
            float dx=(p-.78f)*w;
            Pt edge=P(a.x+x*dx+z*side*k*w,a.y+k*up*w,a.z+z*dx-x*side*k*w);
            float thick=w*p*(blades==1?.49f:.3f);
            air_edge(P(edge.x-thick*x,edge.y,edge.z-thick*z),edge,ink,(int)(248*p*glow),j);
        }
        glint(P(a.x+x*r*.17f,a.y,a.z+z*r*.17f),r*glow*.15f,.23f,ink.edge);
    }
}
static void wind_scene(const Duel *d,Pt src,const float x[4],const float y[4],
                       const float z[4],const float h[4],const DuelSize dims[4]) {
    const MoveFx *f=&d->fx;
    const BdMove *mv=bd_move(f->move);
    bool all=mv->target==BD_MOVE_TARGET_ALL_OTHERS;
    bool spread=d->battle.doubles && (all || mv->target==BD_MOVE_TARGET_BOTH_FOES);
    bool tail=f->move==BD_TAILWIND,storm=f->move==BD_HURRICANE;
    bool water=d->battle.surfing || d->battle.fishing || d->battle.environment==BENV_WATER;
    AirInk ink=wind_ink(f->move);
    // Give fast slashes some travel during the callout. Time zero
    // for sound and contact remains that of the original script.
    float pre=fmaxf(0,.61f-f->strike);
    float time=duel_fx_time(d)+pre,t=time/(f->seconds+pre);
    if(time<0)return;
    float hit=fmaxf(.36f,fminf(.88f,(f->strike+pre)/(f->seconds+pre)));
    bool sand=d->battle.environment==BENV_SAND;
    air_begin();
    for(int j=0;j<4;j++) {
        if(h[j]<.02f)continue;
        if(tail) {
            if((j&1)!=(f->actor&1))continue;
        } else if(spread?(j==f->actor || (!all && (j&1)==(f->actor&1))):j!=f->target)continue;
        float cy=h[j]*(duel_substitute(d,j)?.5f:monster_center_height(j));
        Pt p=P(origin_x+x[j],y[j],origin_z+z[j]);
        if(!tail && d->battle.phase==BATTLE_EVENT && d->battle.event.kind==BE_MISS) {
            // When the simulation confirms a miss, carry the column past
            // the mark without adding a hit flash or moving the defender.
            float drift=ease(d->elapsed,0,.39f);
            float sign=j&1?1.f:-1.f;
            p.x+=sign*1.88f*drift;p.z-=sign*1.23f*drift;
        }
        Pt to=P(p.x,p.y+cy,p.z);
        float r=fminf(1.53f,.44f+fmaxf(.33f,dims[j].shadow*h[j]));
        if(tail) {
            float sign=j&1?1:-1;
            Pt from=P(to.x+sign,to.y-.19f,to.z-2.2f*sign);
            to.x-=sign;to.z+=2.2f*sign;
            air_jet(from,to,r,t,hit,time,ink,f->move,water);
        } else if(storm || f->move==BD_TWISTER) {
            if(storm)air_jet(src,to,r,t,hit,time,ink,f->move,water);
            else p=line_point(P(src.x,p.y,src.z),p,ease(t,.04f,hit-.12f));
            p.y=.022f;
            float high=fminf(5.36f,fmaxf(2.85f,(storm?1.91f:1.19f)+h[j]*1.16f));
            air_column(p,r*(storm?1.01f:.88f),high,t,hit,time,ink,storm,water,d->battle.environment==BENV_SAND);
        } else if(f->move==BD_AIR_CUTTER || f->move==BD_AIR_SLASH || f->move==BD_RAZOR_WIND) {
            air_blades(src,to,r,t,hit,ink,f->move);
        } else {
            AirLine ray=air_line(src,to);
            switch(f->move) {
                case BD_WHIRLWIND:wind_front(ray,r,t,time,ink,water,sand);break;
                case BD_HEAT_WAVE:wind_heat(ray,r,t,hit,time,ink);break;
                case BD_ICY_WIND:case BD_BLIZZARD:
                    wind_flurry(ray,r,t,hit,time,ink,f->move==BD_BLIZZARD);break;
                case BD_AEROBLAST:air_jet(src,to,r,t,hit,time,ink,f->move,water);break;
                default:wind_stream(ray,r,t,hit,time,ink,f->move,water,sand);break;
            }
        }
    }
    submit();
    rdpq_mode_pop();
}
// Transient storm light stays separate from the battle weather and RTC.
static void squall_light(const Duel *d) {
    const MoveFx *f=&d->fx;
    if(!f->data || (f->move!=BD_HURRICANE && f->move!=BD_BLIZZARD &&
       f->move!=BD_OMINOUS_WIND && f->move!=BD_TWISTER))return;
    float t=duel_fx_time(d)/f->seconds;
    int m=(int)(146*ease(t,.01f,.35f)*(1-ease(t,.72f,1)));
    if(!m)return;
    Color sky=f->move==BD_OMINOUS_WIND?0x453566:f->move==BD_BLIZZARD?0x829ac1:0x254968;
    light.sky=color_mix(light.sky,sky,m);
    light.zenith=color_mix(light.zenith,sky,m);
    light.cloud=color_mix(light.cloud,sky,m);
    light.cloud_low=color_mix(light.cloud_low,sky,m);
    light.horizon=color_mix(light.horizon,sky,m);
    light.ridge=color_mix(light.ridge,sky,m);
    light.fog=color_mix(light.fog,sky,m);
    light.stone=color_mix(light.stone,0x7896bf,m);
    light.leaf=color_mix(light.leaf,0x85adbb,m);
    full_daylight=false;
}
