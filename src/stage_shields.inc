// Translucent movable guards share the stage's vertex ring and depth buffer.
// Each point lives in units of actor radius, height and depth. Only the
// star highlights face the lens.
#include "guard_moves.h"
static bool shield_move(unsigned move) {return guard_move(move);}

typedef struct {
    Pt center;
    float w,h,r,ux,uz;
    float t,grow,alpha;
} Ward;

static Pt ward_pt(const Ward *s,float x,float y,float z) {
    x*=s->w;z*=s->r;
    return P(s->center.x+x*s->ux-z*s->uz,
             s->center.y+y*s->h,
             s->center.z+x*s->uz+z*s->ux);
}

static inline void ward_v(Pt p,Color color,float alpha) {
    vertex(p,color);
    *t3d_vertbuffer_get_color(vtx,cursor+count-1)=(color<<8)|(unsigned)alpha;
}
static void ward_quad(Pt a,Pt b,Pt c,Pt d,Color lo,Color hi,float base,float top) {
    if(count>BATCH-4)submit();
    face(count,count+1,count+2);face(count,count+2,count+3);
    ward_v(a,lo,base);ward_v(b,lo,base);ward_v(c,hi,top);ward_v(d,hi,top);
}
static void ward_star(const Ward *s,Pt p,float size,Color color) {
    float r=size*s->alpha*(.62f+.38f*s->h);
    if(r>.014f)glint(p,r,.22f,color);
}

// A narrow ribbon circles an ellipsoid, always behind the actor on its
// far pass. A tilt and changing latitude provide independent paths.
static void ward_orbit(const Ward *s,float angle,float scale,float tilt,float y,
                       float width,Color rim) {
    if(count>BATCH-18)submit();
    int start=count;
    float a=cosf(angle),b=sinf(angle);
    for(int i=0;i<=8;i++) {
        int j=i&7;
        float x=(a*dx[j]-b*dz[j])*scale,z=(b*dx[j]+a*dz[j])*scale;
        float h=y+x*tilt;
        float k=i*.125f;
        ward_v(ward_pt(s,x,h-width,z),rim,s->alpha*k*136);
        ward_v(ward_pt(s,x,h+width,z),0xfffffa,s->alpha*k*253);
        if(i) {
            int m=start+2*i;
            face(m-2,m,m-1);face(m-1,m,m+1);
        }
    }
    ward_star(s,ward_pt(s,a*scale,y+a*scale*tilt,b*scale),.136f,rim);
}

// A rotating, closed crystal shell. Alternate rings are offset by half
// a facet so a line of bright facets can climb smoothly over the dome.
static void ward_shell(const Ward *s,unsigned move) {
    bool poison=move==BD_BANEFUL_BUNKER,acid=move==BD_ACID_ARMOR;
    bool team=move==BD_SAFEGUARD,coat=move==BD_MAGIC_COAT;
    Color base=poison?0x7540b2:acid?0x239287:team?0x31cf80:coat?0x9349e8:0x008fcb;
    Color rim=poison?0xff93fd:acid?0xbeff5b:team?0xe6ffa3:coat?0xffd898:0x72fff1;
    float t=s->t,p=s->alpha,turn=t*(team?-2.4f:3.6f);
    float band=2.4f*t-1.12f;
    float swell=s->grow*(1.f+.033f*sinf(t*14.f));
    const int slices=10;
    if(count>BATCH-52)submit();
    int start=count;
    // One trig pair per shell, followed by a 36-degree recurrence.
    float u=cosf(turn),v=sinf(turn);
    for(int row=0;row<5;row++) {
        float y=(float[]){-.93f,-.53f,.05f,.62f,.936f}[row];
        float r=(float[]){.39f,.85f,1.f,.79f,.36f}[row];
        float a=u,b=v;
        if(row&1) {a=.95106f*u-.30902f*v;b=.30902f*u+.95106f*v;}
        float sweep=fmaxf(0,1-2.22f*fabsf(y-band));
        for(int j=0;j<slices;j++) {
            float view=(a*(sn*s->ux+cs*s->uz)+b*(cs*s->ux-sn*s->uz))*ct*r+st*y;
            float edge=1.f-fabsf(view);
            float gloss=edge*edge;
            float pulse=.55f*gloss+.42f*sweep;
            float density=29+gloss*112+sweep*50+(j&1)*11;
            Color c=color_mix(base,rim,(int)(253.f*pulse));
            if(j==3 && row>=2)c=color_mix(c,0xffffff,158);
            float z=y;
            if(acid)z+=.066f*(a-b)*row*.25f;
            ward_v(ward_pt(s,a*r*swell,z*swell,b*r*swell),c,p*density);
            int k=start+row*slices+j;
            if(row) {
                int q=k-(j==slices-1?slices-1:-1);
                if(row&1){face(k-slices,q-slices,k);face(k,q-slices,q);}
                else {face(k-slices,q-slices,q);face(k-slices,q,k);}
            }
            float x=.80902f*a-.58779f*b;
            b=.58779f*a+.80902f*b;a=x;
        }
    }
    ward_v(ward_pt(s,0,-swell,0),rim,83*p);
    ward_v(ward_pt(s,0,swell,0),0xf7fff7,115*p);
    for(int j=0;j<slices;j++) {
        int k=start+j,q=start+(j+1)%slices;
        face(k,q,start+50);face(k+40,q+40,start+51);
    }
    if(move==BD_PROTECT) {
        // Five interlocking six-sided plates follow the shell's equator.
        // The long edge glows as it rolls into view. Cull back plates so
        // the lines do not double up across empty parts of the shell.
        float a=u,b=v;
        for(int j=0;j<5;j++) {
            float fwd=a*(sn*s->ux+cs*s->uz)+b*(cs*s->ux-sn*s->uz);
            if(fwd>.01f) {
                if(count>BATCH-12)submit();
                int begin=count;
                for(int l=0;l<6;l++) {
                    float x=(float[]){.546f,.546f,0,-.546f,-.546f,0}[l];
                    float y=(float[]){-.278f,.278f,.555f,.278f,-.278f,-.555f}[l];
                    float r=x?.754f:.838f;
                    int k=count,m=begin+2*((l+1)%6);
                    float glow=p*fminf(1.f,2.6f*fwd);
                    ward_v(ward_pt(s,(a*r-b*x)*swell,y*swell,(b*r+a*x)*swell),0xd5fff6,178*glow);
                    x*=.91f;
                    ward_v(ward_pt(s,(a*r-b*x)*swell,.91f*y*swell,(b*r+a*x)*swell),rim,46*glow);
                    face(k,k+1,m);face(m,k+1,m+1);
                }
            }
            float next=.30902f*a-.95106f*b;
            b=.95106f*a+.30902f*b;a=next;
        }
    }
    if(poison) {
        // The spines extend out of the surface after it closes.
        float growth=ease(t,.18f,.42f)*(1-ease(t,.65f,.89f));
        float a=u,b=v;
        for(int j=0;j<slices;j++) {
            float h=(j&1?.26f:-.19f),r=swell*.93f;
            float peak=swell*(1.f+.31f*growth);
            if(count>BATCH-4)submit();
            int k=count;
            ward_v(ward_pt(s,r*a-.126f*b,h-.11f,r*b+.126f*a),base,200*p);
            ward_v(ward_pt(s,r*a+.126f*b,h-.11f,r*b-.126f*a),rim,216*p);
            ward_v(ward_pt(s,r*a,h+.166f,r*b),rim,169*p);
            ward_v(ward_pt(s,peak*a,h*1.62f,peak*b),0xd7ff92,248*p);
            face(k,k+2,k+3);face(k+1,k+3,k+2);face(k,k+1,k+3);
            float next=.80902f*a-.58779f*b;
            b=.58779f*a+.80902f*b;a=next;
        }
    } else {
        float y=coat?0:band*.77f;
        float r=swell*(1.042f-.55f*y*y);
        ward_orbit(s,t*8.75f,r,coat?.52f:.08f,y,.040f,rim);
        if(team || coat)ward_orbit(s,3.f-t*7.f,r,coat?-.52f:-.13f,-y,.031f,rim);
        ward_star(s,ward_pt(s,u*.81f*swell,.556f*swell,v*.81f*swell),.18f,rim);
    }
}

// Action faces stay normal to the opposing team. The iris, the metal boss
// and the edge are at separate depths, so an orbit reveals their relief.
static void ward_badge(const Ward *s,bool eye) {
    float t=s->t,a=s->alpha;
    float b=s->grow,x=b*(eye?1.05f:.82f);
    float y=b*(eye?.405f*(1.f-ease(t,.56f,.93f)):.85f);
    float z=.67f+.39f*ease(t,0,.41f);
    Color rim=eye?0x53f5ff:0xffb42a;
    if(count>BATCH-25)submit();
    int c=count;
    ward_v(ward_pt(s,0,0,z+.32f),eye?0xfbffff:0x6359e8,156*a);
    for(int i=0;i<8;i++) {
        float u=eye?dx[i]:(float[]){.94f,1.f,0,-1.f,-.94f,-.72f,0,.72f}[i];
        float v=eye?dz[i]:(float[]){.05f,.72f,1,.72f,.05f,-.53f,-1,-.53f}[i];
        if(eye && (i&1))v*=.81f;
        float edge=z-.15f*fabsf(u);
        int k=count,m=c+1+3*((i+1)&7);
        ward_v(ward_pt(s,u*x*.86f,v*y*.87f,edge+.11f),
               eye?0xb9fff2:i<4?0x253189:0x311359,eye?146*a:204*a);
        ward_v(ward_pt(s,u*x*.925f,v*y*.937f,edge+.14f),i<5?0xffffda:rim,251*a);
        ward_v(ward_pt(s,u*x,v*y,edge),rim,211*a);
        face(c,k,m);face(k,k+1,m);face(k+1,m,m+1);
        face(k+1,k+2,m+1);face(k+2,m+1,m+2);
    }
    if(eye) {
        // The pupil snaps open, then follows the eyelids shut.
        float w=.27f*fminf(x,y*3.f);
        if(count>BATCH-17)submit();
        int p=count;
        ward_v(ward_pt(s,0,0,z+.55f),0x99ffff,232*a);
        for(int i=0;i<8;i++) {
            int k=count,m=p+1+2*((i+1)&7);
            ward_v(ward_pt(s,w*dx[i]*.41f,.72f*y*dz[i],z+.42f),0x0a3258,249*a);
            ward_v(ward_pt(s,w*dx[i],.88f*y*dz[i],z+.37f),0x17cdda,222*a);
            face(p,k,m);face(k,k+1,m);face(k+1,m,m+1);
        }
        ward_star(s,ward_pt(s,w*.54f,.49f*y,z+.53f),.26f,0x9afffa);
    } else {
        // A raised four-pointed crest with a central jewel.
        if(count>BATCH-13)submit();
        int p=count;
        ward_v(ward_pt(s,0,0,z+.59f),0xfff7b2,248*a);
        for(int i=0;i<8;i++) {
            float r=(i&1)?.206f:.631f;
            ward_v(ward_pt(s,dx[i]*x*r,dz[i]*y*r,z+.32f),
                   i&1?0xff8d1c:0xfffada,254*a);
            face(p,p+1+i,p+1+((i+1)&7));
        }
        ward_quad(ward_pt(s,0,-.24f*y,z+.55f),ward_pt(s,.17f*x,0,z+.52f),
                  ward_pt(s,0,.24f*y,z+.55f),ward_pt(s,-.17f*x,0,z+.52f),
                  0x940e41,0xff6e98,254*a,254*a);
        ward_star(s,ward_pt(s,x*(1.4f*t-.69f),y*.77f,z+.15f),.168f,rim);
        ward_star(s,ward_pt(s,-.16f*x,.13f*y,z+.65f),.125f,0xffeeab);
    }
}

// Glass is a single beveled slab covering the allies' actual span. It
// extrudes outward from its center, then a highlight slides along its rim.
static void ward_glass(const Ward *s,unsigned move) {
    bool barrier=move==BD_BARRIER,pink=move==BD_LIGHT_SCREEN;
    Color tint=pink?0xe54e96:barrier?0x4453d2:0x627ee0;
    Color edge=pink?0xffdb90:barrier?0x68bfff:0xa8f6ff;
    float t=s->t,a=s->alpha,u=s->grow;
    float header=.17f+.71f*ease(t,0,.26f);
    float base=-.88f*s->grow,cap=barrier?base+header*2:header;
    float z=.67f+.36f*ease(t,.07f,.44f);
    // Small folds at the sides and corners read through a strong angle.
    if(count>BATCH-25)submit();
    int c=count;
    ward_v(ward_pt(s,0,(base+cap)*.5f,z+.155f),tint,(pink?59:43)*a);
    for(int i=0;i<8;i++) {
        float x=(float[]){.885f,1,1,.885f,-.885f,-1,-1,-.885f}[i];
        float h=(float[]){0,.099f,.905f,1,1,.905f,.099f,0}[i];
        float y=base+h*(cap-base);
        float d=z-.128f*fabsf(x);
        int k=count,m=c+1+3*((i+1)&7);
        ward_v(ward_pt(s,x*u*.944f,y*.94f,d+.065f),h>.5f?edge:tint,111*a);
        ward_v(ward_pt(s,x*u*.963f,y*.966f,d+.10f),0xfffef7,219*a);
        ward_v(ward_pt(s,x*u,y,d),edge,211*a);
        face(c,k,m);face(k,k+1,m);face(k+1,m,m+1);
        face(k+1,k+2,m+1);face(k+2,m+1,m+2);
    }
    if(barrier) {
        for(int j=1;j<4;j++) {
            float y=base+(cap-base)*j*.25f;
            ward_quad(ward_pt(s,-u*.94f,y,z),ward_pt(s,u*.94f,y,z),
                      ward_pt(s,u*.94f,y+.065f,z),ward_pt(s,-u*.94f,y+.065f,z),
                      0xffffff,edge,183*a,55*a);
        }
    } else {
        // Two strips with a common hot center. Fade at the frame edge.
        float sweep=.98f-2*ease(t,.11f,.88f);
        float x=u*sweep,dx=u*.218f*(1.f-sweep*sweep);
        float y=cap*.93f,b=base*.93f;
        Pt lo=ward_pt(s,x-dx,b,z+.079f),hi=ward_pt(s,x+dx,y,z+.079f);
        for(int j=-1;j<=1;j+=2) {
            float step=j*dx*(j==-1?1.49f:.33f);
            ward_quad(lo,hi,ward_pt(s,x+dx+step,y,z+.078f),
                      ward_pt(s,x-dx+step,b,z+.078f),0xffffff,edge,152*a,0);
        }
        ward_star(s,hi,.192f,edge);
        if(pink)ward_star(s,lo,.115f,edge);
    }
    ward_star(s,ward_pt(s,-u*.861f,cap,z),.121f,edge);
}

// As the outer plates meet they catch a hard streak of light. Shelter
// raises pointed ridges, while Harden and Iron Defense close from above.
static void ward_armor(const Ward *s,unsigned move) {
    bool shelter=move==BD_SHELTER,iron=move==BD_IRON_DEFENSE;
    Color base=shelter?0x676290:iron?0x43609d:0x879cbc;
    Color rim=shelter?0xe2a267:iron?0xa3e1ff:0xffebaa;
    float t=s->t,p=s->alpha;
    float spin=ease(t,0,.64f)*(iron?1.6f:-1.35f);
    float a=cosf(spin),b=sinf(spin);
    for(int j=0;j<8;j++) {
        float x=a*dx[j]-b*dz[j],z=b*dx[j]+a*dz[j];
        float open=ease(t,(j&1)?.16f:0,(j&1)?.38f:.30f)*(1-ease(t,.74f,1.f));
        if(open<.04f)continue;
        float peak=(j&1)?.79f:1.01f;
        float top=shelter?peak*open-(1-open):peak;
        float foot=shelter?-.94f:top-open*(top+.94f);
        float r=s->grow*(1.09f-.16f*open);
        if(count>BATCH-7)submit();
        int c=count;
        ward_v(ward_pt(s,r*.7f*x,foot,r*.7f*z),base,p*98);
        for(int m=-1;m<=1;m+=2) {
            float u=r*x-m*.335f*z,v=r*z+m*.335f*x;
            ward_v(ward_pt(s,u,foot*.72f+top*.28f,v),m<0?base:rim,p*111);
            ward_v(ward_pt(s,u,top*.69f+foot*.31f,v),m<0?rim:0xffffff,p*153);
        }
        ward_v(ward_pt(s,r*.65f*x,top,r*.65f*z),rim,p*168);
        ward_v(ward_pt(s,r*1.06f*x,foot*.43f+top*.57f,r*1.06f*z),0xffffff,p*216);
        face(c,c+1,c+6);face(c,c+6,c+3);
        face(c+1,c+2,c+6);face(c+3,c+6,c+4);
        face(c+2,c+5,c+6);face(c+4,c+6,c+5);
    }
    ward_orbit(s,-t*10.f,1.077f*s->grow,iron?.11f:0,(shelter?1:-1)*(t*1.64f-.78f),.043f,rim);
}

static Ward ward_actor(float x,float y,float z,float h,DuelSize d,int side,float t,unsigned move) {
    float half=fminf(1.88f,.154f+fmaxf(.335f,.568f*h));
    float radius=fmaxf(.46f,.16f+h*d.shadow*1.18f);
    float w=fminf(1.86f,fmaxf(half*.84f,radius));
    float grow=ease(t,0,.28f);
    float sign=side&1?1.f:-1.f;
    // The nose and jaw of broad actors can reach well past the feet.
    // A dome needs more depth than a flat screen at the same radius.
    bool flat=move==BD_KINGS_SHIELD || move==BD_DETECT || move==BD_LIGHT_SCREEN ||
              move==BD_REFLECT || move==BD_BARRIER;
    float extra=fminf(flat?.79f:.86f,fmaxf(0,h*d.reach-(flat?.82f:.73f)*w));
    float depth=w+(flat?.96f:1.08f)*extra;
    x-=sign*(flat?.14f:.245f)*extra;
    z+=sign*(flat?.28f:.46f)*extra;
    if(!flat)y-=.068f*extra;
    return (Ward){P(origin_x+x,y+half-.063f,origin_z+z),w+(flat?.51f:.54f)*extra,half,depth,
                  .879f*sign,.478f*sign,t,.36f+.64f*grow,
                  ease(t,0,.13f)*(1-ease(t,.745f,1.f))};
}
static void shield_scene(const Duel *d,const float x[4],const float y[4],const float z[4],
                         const float h[4],const DuelSize dims[4]) {
    const MoveFx *f=&d->fx;
    unsigned move=f->move,a=f->actor;
    if(a>=4 || h[a]<=.02f || f->seconds<=0)return;
    float t=duel_fx_time(d)/f->seconds;
    if(t<=0 || t>=1)return;
    Ward s=ward_actor(x[a],y[a],z[a],h[a],dims[a],a,t,move);
    unsigned b=a^2;
    bool team=guard_team(move) && d->battle.doubles && h[b]>.02f;
    submit();
    rdpq_mode_push();
    rdpq_set_mode_standard();
    rdpq_mode_antialias(AA_NONE);
    rdpq_mode_zbuf(true,false);
    rdpq_mode_alphacompare(0);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    t3d_state_set_drawflags(T3D_FLAG_DEPTH|T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    if(team) {
        Ward q=ward_actor(x[b],y[b],z[b],h[b],dims[b],b,t,move);
        if(move==BD_SAFEGUARD)ward_shell(&q,move);
        else {
            float vx=q.center.x-s.center.x,vz=q.center.z-s.center.z;
            float span=sqrtf(vx*vx+vz*vz);
            if(span>.01f) {
                float fwd=(a&1?1.f:-1.f)*(vx>=0?1.f:-1.f)/span;
                s.ux=vx*fwd;s.uz=vz*fwd;
                float k=.5f+.5f*(q.w-s.w)/span;
                s.center.x+=vx*k;s.center.z+=vz*k;
                s.w=.5f*(span+s.w+q.w);
            }
            s.center.y=fmaxf(s.center.y,q.center.y);
            s.r=fmaxf(s.r,q.r);s.h=fmaxf(s.h,q.h);
        }
    }
    switch(move) {
        case BD_DETECT:case BD_KINGS_SHIELD:
            ward_badge(&s,move==BD_DETECT);break;
        case BD_LIGHT_SCREEN:case BD_REFLECT:case BD_BARRIER:
            ward_glass(&s,move);break;
        case BD_SHELTER:case BD_HARDEN:case BD_IRON_DEFENSE:
            ward_armor(&s,move);break;
        case BD_DEFENSE_CURL:case BD_ENDURE:{
            bool curl=move==BD_DEFENSE_CURL;
            float r=curl?1.23f-.46f*s.grow:s.grow;
            Color edge=curl?0xffd557:0xff7344;
            for(int i=-1;i<2;i++) {
                float lift=curl?i*(.68f-.42f*s.grow):t*1.17f-.64f+i*.37f;
                ward_orbit(&s,t*(curl?15:-12)+i*2.0944f,r,i*.24f,lift,.077f,edge);
            }
            break;
        }
        default:ward_shell(&s,move);break;
    }
    submit();
    rdpq_mode_pop();
}
