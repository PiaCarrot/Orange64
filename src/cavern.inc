// Cave walls share the ordinary ledge cache. The floor, jumps, warps and
// event rectangles stay on the original two-unit collision grid.
typedef struct {uint8_t x,z; int8_t nx,nz; uint8_t kind,height;} CavernLode;
#include "cavern_art.inc"
#include "cave_details.h"
#include "../build/cave_walls.inc"

// Some source walls are the blocked north edge of an otherwise empty
// square. Fill only the side that no entrance, ladder or jump reaches.
static bool cavern_fill(int x,int z) {
    if(field_district!=DIST_CAVE && field_district!=DIST_CRYSTAL &&
       field_district!=DIST_FUKUHARA_CAVE && field_district!=DIST_FUKUHARA_PAST)return false;
    int area=shore_area(field_district,x,z);
    if(area<0)return false;
    int first=cave_fill_start[area];
    const ShoreArea *a=shores+area;
    if(!first || (unsigned)(x-a->x)>=a->w || (unsigned)(z-a->z)>=a->d)return false;
    int bit=((z-a->z)/2)*(a->w/2)+(x-a->x)/2;
    return (cave_fill_bits[first-1+bit/8]>>(bit&7))&1;
}

// Every map in these two banks starts on a four-unit block boundary.
static int cave_shape(const uint8_t mask[256],int x,int z) {
    unsigned quad=(z&2)+((x&2)>>1);
    return (mask[block_at(x,z)]>>quad)&17;
}

static int cavern_outcrop(int x,int z) {
    if(field_district==DIST_MT_NAVEL)return cave_shape(ice_quadrants,x,z);
    if(field_district==DIST_FUKUHARA_CAVE || (field_district==DIST_FUKUHARA_PAST && x>=94 && z<92))
        return cave_shape(basalt_quadrants,x,z);
    return 0;
}

// Round the boulders that stop a slide without changing their footprint.
// Deeper in Fukuhara the same fan is wider and has a broken darker cap.
static void cavern_rock(int x,int z,int shape) {
    bool frost=field_district==DIST_MT_NAVEL;
    bool bed=frost && (shape&16),shale=!frost && (shape&16);
    unsigned bits=seed(x,z);
    float y=ground_y(x+1,z+1),h=bed?.47f:shale?1.51f+.069f*(bits&7):1.14f+.053f*(bits&7);
    Color base_ink=bed?0x104995:frost?0x17385e:shale?0x402132:0x582733;
    Color side_ink=bed?0x36bdff:frost?0xa2dcfc:shale?0x955133:0xcd8250;
    Color cap_ink=bed?0x84ffff:frost?0xf7ffff:shale?0xd07446:0xe49761;
    float ox=.041f*((int)((bits>>5)&7)-3),oz=.038f*((int)((bits>>8)&7)-3);
    Pt base[8],rim[8],peak=P(x+1+ox,y+h,z+1+oz);
    for(int i=0;i<8;i++) {
        int k=(i+(bits>>10))&7;
        float u=dx[k],v=dz[k];
        float r=(bed||shale?1.22f:1.02f)-.02f*((bits>>(i*2))&3);
        float a=r*(.60f+.035f*((bits>>(i+7))&7));
        base[i]=P(x+1+u*r,ground_y(x+1+u*r,z+1+v*r)-.133f,z+1+v*r);
        rim[i]=P(x+1+u*a+ox,y+h*(.58f+.024f*((bits>>(i+9))&7)),z+1+v*a+oz);
    }
    for(int i=0;i<8;i++) {
        int k=(i+1)&7;
        int l=199-(int)(30*dx[(i+(bits>>10))&7])+((bits>>i)&15);
        Color rim_ink=shade(side_ink,l);
        tex(14,i*8,11,9,20,rim[i],rim[k],base[k],base[i],rim_ink,base_ink);
        if(i&1)continue;
        int j=(i+2)&7;
        tex(14,i*8,0,16,13,peak,rim[i],rim[k],rim[j],
            shade(cap_ink,l+9),rim_ink);
    }
}

typedef struct {Pt ring[5];} Shale;
// The ancient island and its cave share an atlas bank.
static bool eastern_cavern_at(int x,int z) {
    return field_district==DIST_FUKUHARA_CAVE || field_district==DIST_MT_NAVEL ||
           (field_district==DIST_FUKUHARA_PAST && x>=94 && z<92);
}
static bool eastern_cavern(void) {
    return field_district==DIST_FUKUHARA_CAVE || field_district==DIST_MT_NAVEL ||
           (field_district==DIST_FUKUHARA_PAST && game->area==FUKUHARA_2F_PAST);
}

// Hide an internal face only when the adjacent square actually draws a
// matching column. A sloping bank, jewel, ice bumper or cave-in can have
// exactly the same collision as a wall and leave its entire side exposed.
static bool cavern_solid(int x,int z) {
    if(!cliff(x,z))return cavern_fill(x,z);
    if(field_district==DIST_CRYSTAL)return !crystal_kind(x,z) && !terrace_bank(x,z);
    return !cavern_outcrop(x,z);
}

static Shale cavern_column(int x,int z) {
    unsigned bits=seed(x,z);
    Pt p=crest(x,z);
    float u=p.x-x,v=p.z-z;
    int area=shore_area(field_district,x,z);
    const ShoreArea *a=area<0?NULL:shores+area;
    bool edge=!a || x<=a->x || z<=a->z || x>=a->x+a->w || z>=a->z+a->d;
    float floor=ground_y(x,z),high=floor;
    float rise=p.y-floor;
    if(rise<2)rise=5.24f+.105f*((bits>>7)&15);
    // At a split floor there can be several heights at the same X/Z.
    // Sink the foot below the lowest and crown the highest, regardless
    // of which of the four neighbouring sectors built this column first.
    if(field_district==DIST_CRYSTAL)for(int k=0;k<4;k++) {
        float y=ground_corner(x-2*(k&1),z-(k&2),k);
        floor=fminf(floor,y);
        high=fmaxf(high,y);
    }
    // Hold the two jambs behind the bevel of the live doorway. A random
    // fold across that plane could clip the opening from an oblique view.
    for(int i=0;a && i<a->exits;i++) {
        const ShoreWarp *w=a->warps+i;
        if(w->side!='S' && w->side!='D')continue;
        int side=w->side=='S'?1:-1;
        int off=x-a->x-FIELD_UNIT(w->x);
        if(abs(off)==1 && z==a->z+FIELD_UNIT(w->z)+side) {
            u=off*.075f;
            v=side*.18f;
        }
    }
    float h=(edge?3.94f:1.83f)+rise*.35f;
    if(field_district==DIST_CRYSTAL && (edge || (x>=144 && z<=36)))h+=1.41f;
    if(eastern_cavern_at(x,z)) {
        // The old shore blocks are much taller than a caver. Give the
        // inner edges a distinct lip and let the outer walls reach the fog.
        h=(edge?4.42f:2.53f)+.048f*((bits>>9)&15)+.086f*rise;
    }
    h+=high-floor;
    float foot=.46f+.033f*(bits&7);
    float fold=.464f+.019f*((bits>>5)&7);
    return (Shale){{
        P(x+.035f*u,floor-.227f,z+.035f*v),
        P(x+.636f*u,floor+foot,z+.636f*v),
        P(x+.978f*u,floor+h*fold,z+.978f*v),
        P(x+.622f*u,floor+h*.874f,z+.622f*v),
        P(x+1.568f*u,floor+h,z+1.568f*v)
    }};
}

// Extend the summit of the outside wall beyond the map. The end points
// of adjacent pieces use the same position, including at a corner, where
// the two sides share a diagonal. No additional walkable cells are made.
static void ice_overburden(int x,int z,const Shale a[4]) {
    int area=shore_area(field_district,x,z);
    if(area<0)return;
    const ShoreArea *m=shores+area;
    int east=m->x+m->w,south=m->z+m->d;
    if(x!=m->x && x+2!=east && z!=m->z && z+2!=south)return;
    for(int i=0;i<4;i++) {
        if(!(i==0?z==m->z:i==1?x+2==east:i==2?z+2==south:x==m->x))continue;
        Pt p[2][3];
        for(int j=0;j<2;j++) {
            int k=(i+j)&3,u=x+((k==1 || k==2)?2:0),v=z+(k>=2?2:0);
            int du=(u==east)-(u==m->x),dv=(v==south)-(v==m->z);
            float h=.046f*(seed(u,v)&15);
            p[j][0]=a[k].ring[4];
            p[j][1]=P(u+du*2.4f,p[j][0].y+.19f-h,v+dv*2.4f);
            p[j][2]=P(u+du*8.1f,p[j][0].y-1.34f+h,v+dv*8.1f);
        }
        int u=(x+z)&31;
        tex(0,u,0,32,31,p[0][0],p[1][0],p[1][1],p[0][1],0x95d3ec,0x5d90bc);
        tex(0,u,0,32,31,p[0][1],p[1][1],p[1][2],p[0][2],0x5d90bc,0x163456);
    }
}

static void cavern_wall(int x,int z) {
    // The ice apron already extends across the repeated collision border.
    // A second rock cap here crossed the apron and shimmered on an orbit.
    if(field_district==DIST_MT_NAVEL && block_at(x,z)==255)return;
    int shape=cliff(x,z)?cavern_outcrop(x,z):0;
    if(shape) {cavern_rock(x,z,shape);return;}
    Shale a[4]={cavern_column(x,z),cavern_column(x+2,z),
                cavern_column(x+2,z+2),cavern_column(x,z+2)};
    static const int height[]={31,25,13,4,0};
    static const Color seams[][5]={
        {0x3f3551,0x977f9f,0x77698b,0xb0a2be,0x645d81},
        {0x50344c,0xc5816a,0x90575a,0xf8a17e,0x774859},
        {0x123851,0x4982a9,0x29597e,0x8cdef5,0x507da2},
        {0x361e2b,0xb86a44,0x813f34,0xe99c5e,0x764436},
        {0x133456,0x5895bf,0x3576a4,0xb5eaff,0xecfcff},
        {0x291322,0xb85a2b,0x7e2b19,0xffae43,0x713118}};
    bool blue=field_district==DIST_CRYSTAL;
    bool frost=field_district==DIST_MT_NAVEL;
    bool eastern=eastern_cavern_at(x,z);
    if(frost)ice_overburden(x,z,a);
    const Color *seam=seams[red_moon?5:eastern?3+frost:blue?1+(x>150 && z>140):0];
    // A cooler band at the waterline picks up the two falls. The top
    // of the same seam remains the warm stone from the source map.
    int splash=0;
    if(blue && x>=166 && x<=196 && z>=28 && z<=36) {
        int near=abs(abs(x+1-182)-8);
        splash=near<8?158-17*near:0;
    }
    for(int i=0;i<4;i++) {
        int nx=x+2*dx[(i*2+6)&7],nz=z+2*dz[(i*2+6)&7];
        if(cavern_solid(nx,nz))continue;
        int j=(i+1)&3;
        unsigned bits=seed(x+i,z-i);
        unsigned light=(unsigned[]){222,196,238,208}[i]+(bits&15);
        int u=(bits>>4)&31;
        for(int k=0;k<4;k++) {
            Color hi=shade(seam[k+1],light);
            Color lo=shade(seam[k],light);
            if(k==2)lo=shade(lo,frost?233:181);
            if(splash) {
                lo=color_mix(lo,0x4098bd,splash>>k);
                hi=color_mix(hi,0x7bc4d7,splash>>(k+1));
            }
            tex(14,u,height[k+1],32,1+height[k]-height[k+1],
                a[i].ring[k+1],a[j].ring[k+1],a[j].ring[k],a[i].ring[k],hi,lo);
        }
    }
    tex(0,(x^z)&31,3,32,27,a[0].ring[4],a[1].ring[4],a[2].ring[4],a[3].ring[4],
        frost?0x81c5e0:eastern?0x592f31:blue?shade(seam[1],105):0x322d50,
        frost?0xc7edff:eastern?0x96553e:blue?shade(seam[3],105):0x4a4269);
}

// On short internal runs both sides of an impassable edge are in use.
// Mark just the line between the two paths with a low double-sided rib.
// Private floor cuts already carry the full face of the higher gallery.
static bool cavern_rib_at(int x,int z) {
    return tile(x,z)=='u' && !cavern_fill(x,z) && !cliff(x,z-2) &&
           !cavern_fill(x,z-2) &&
           ground_corner(x,z,0)==ground_corner(x,z-2,2) &&
           ground_corner(x,z,1)==ground_corner(x,z-2,3);
}

static void cavern_rib(int x,int z) {
    if(!cavern_rib_at(x,z))return;
    Pt end[2][5];
    bool crystal=field_district==DIST_CRYSTAL;
    Color lip=crystal?0xfbaa80:0xed995c,flank=crystal?0x975662:0x9e4f34;
    for(int i=0;i<2;i++) {
        int u=x+2*i;
        unsigned bits=seed(u,z);
        float y=ground_corner(x,z,i),h=.81f+.023f*(bits&15);
        Pt *p=end[i];
        p[0]=P(u,y-.16f,z-.18f);
        p[1]=P(u,y+h*.69f,z-.113f);
        p[2]=P(u,y+h,z-.036f+.011f*((bits>>5)&7));
        p[3]=P(u,y+h*.79f,z+.126f);
        p[4]=P(u,y-.16f,z+.18f);
        if(!cavern_rib_at(x+(i?2:-2),z)) {
            tex(14,4,12,9,19,p[1],p[3],p[4],p[0],flank,0x372234);
            tex(14,4,3,9,10,p[2],p[2],p[3],p[1],lip,flank);
        }
    }
    Color c[]={0x372234,flank,lip,shade(flank,194),0x372234};
    for(int i=0;i<4;i++)tex(14,x&31,3+i*7,32,8,end[0][i],end[1][i],
                             end[1][i+1],end[0][i+1],c[i],c[i+1]);
}

static bool cavern_ladder_up(int area,int index) {
    return area==CRYSTAL_B1F || (area==FUKUHARA_B1F && index!=2) ||
           (area==FUKUHARA_B2F && index==1) || area==FUKUHARA_B3F ||
           area==NAVEL_B1F || (area==NAVEL_1F && index==4);
}

// The geometry and its shadow stay fixed. Test the camera's sightline
// against the actual cuts, with a soft horizontal margin at each end.
// A broad overhead view also keeps both storeys of the vault in frame.
static float cavern_pitch(const Game *g,float pitch,float talk,float push,float floor_y) {
    float desired=g->area==CRYSTAL_TREASURE?.866f:.594f;
    float reach=fminf(17.f,cam_dist*cosf(pitch)+.6f);
    int x0=(int)g->x&~1,z0=(int)g->z&~1;
    float spread=fabsf(sn)+fabsf(cs);
    for(int z=z0-(int)(reach*.5f+1)*2;z<=z0+reach+2;z+=2)
        for(int x=x0-(int)(reach*.5f+1)*2;x<=x0+reach+2;x+=2) {
            if((unsigned)x>=WIDTH || (unsigned)z>=HEIGHT)continue;
            float dx=x+1-g->x,dz=z+1-g->z;
            float forward=dx*sn+dz*cs,off=fabsf(dx*cs-dz*sn);
            if(forward<.01f || forward>reach+1 || off>spread+.68f)continue;
            float h=ground_y(x+1,z+1);
            if(cavern_fill(x,z)) {
                // A newly enclosed edge can stand on the lower of two
                // private floors, directly behind a raised doorway.
                h=fmaxf(h,fmaxf(ground_corner(x,z-2,2),ground_corner(x,z-2,3)));
                h+=field_district==DIST_CRYSTAL || field_district==DIST_CAVE?4.34f:3.93f;
            } else if(cliff(x,z)) {
                if(field_district==DIST_CAVE)h+=4.34f;
                else if(field_district==DIST_CRYSTAL)h+=crystal_cover(x,z);
                else if(cavern_outcrop(x,z)) {
                    bool large=cavern_outcrop(x,z)&16;
                    h+=large?(field_district==DIST_MT_NAVEL?3.7f:1.94f):1.39f;
                } else {
                    // Compute the top on the near side without building
                    // or invalidating the geometry cache in the camera pass.
                    const ShoreArea *a=shores+g->area;
                    bool edge=x<=a->x || z<=a->z || x+2>=a->x+a->w || z+2>=a->z+a->d;
                    h+=edge?5.81f:3.93f;
                }
            }
            float rise=h-floor_y-.29f;
            if(rise<.23f)continue;
            float d=fmaxf(.36f,forward-spread+.05f);
            // If the camera is already in front of a wall it can't obscure
            // the player. Blend its influence out before it leaves the ray.
            float weight=(1-ease(off,spread-.14f,spread+.68f))*ease(forward,.07f,.84f);
            weight*=1-ease(forward,reach-1,reach+1);
            float need=fminf(1.448f,atan2f(rise,d));
            desired=fmaxf(desired,.57f+(need-.57f)*weight);
        }
    // Account for the actual plane of a tall ladder as well as the
    // lintel. A down ladder sits below Orange's sightline.
    const ShoreArea *area=shores+g->area;
    for(int i=0;i<area->exits;i++) {
        const ShoreWarp *w=area->warps+i;
        bool ladder=w->side=='l' && cavern_ladder_up(g->area,i+1);
        if(!ladder && w->side!='S' && w->side!='D')continue;
        float x=shore_x(g->area,w->x),z=shore_z(g->area,w->z);
        float u=x-g->x,v=z-g->z+(ladder?-.574f:w->side=='S'?.77f:-.77f);
        float d=u*sn+v*cs,off=fabsf(u*cs-v*sn);
        if(d<=0 || d>=reach || off>2.45f)continue;
        float wide=(ladder?.66f:1.32f)*fabsf(cs)+(ladder?.14f:.34f)*fabsf(sn);
        float weight=(1-ease(off,wide-.075f,wide+.85f))*ease(d,0,.45f);
        float h=ground_y(x,z)+(ladder?3.92f:2.51f)-floor_y;
        float angle=atan2f(h,fmaxf(.32f,d-.24f));
        desired=fmaxf(desired,.58f+(angle-.58f)*weight);
    }
    static float prev,last_x,last_z,last_time;
    static int last_area=-1;
    float dt=g->time-last_time;
    if(last_area==g->area && dt>0 && dt<.2f && fabsf(g->x-last_x)+fabsf(g->z-last_z)<2.5f)
        desired=prev+(desired-prev)*fminf(1,dt*(desired>prev?13.f:5.5f));
    prev=desired;last_x=g->x;last_z=g->z;last_area=g->area;last_time=g->time;
    if(eastern_cavern())return fmaxf(pitch,desired);
    if(g->area==CRYSTAL_B1F && g->direction==CUT_HOMECOMING && g->subject) {
        // The entrance to the landing is only four units across. Until
        // the lens is looking along it, lift the orbit over either wall.
        float crossing=fmaxf(ease(sn,.365f,.515f),ease(-sn,.445f,.615f));
        // An orbit from the near wall must stay high a little longer
        // while the focus moves off the player and onto the two speakers.
        float outward=sn*(g->x-shore_x(CRYSTAL_B1F,18)-1.5f);
        crossing=fmaxf(crossing,ease(outward,.12f,.34f)*(1-ease(talk,.73f,1)));
        pitch=fmaxf(pitch,.35f+crossing*ease(cs,-.82f,-.12f)*ease(talk,0,.26f));
    }
    return fmaxf(pitch,.35f+(desired-.35f)*(1-talk)*(1-push));
}

static void cavern_material(void) {
    rdpq_mode_tlut(TLUT_NONE);
    surface_t grain=surface_make_linear((void*)cavern_ink,FMT_I8,64,32);
    rdpq_tex_upload(TILE0,&grain,NULL);
}

static void cavern_prism(float x,float y,float z,float h,float r,float tx,float tz,
                         int kind,unsigned glint) {
    static const Color foot[]={0x18506e,0x553372};
    static const Color flank[][4]={{0x207eac,0x41b6cc,0x88f0eb,0x3ab9ea},
                                    {0x7955be,0xa779da,0xe399ef,0xb560b1}};
    if(count>BATCH-9 || index_count>6*BATCH-36)submit();
    int k=count;
    for(int j=0;j<4;j++) {
        int a=2*j;
        vertex(P(x+dx[a]*r,y-.124f,z+dz[a]*r),foot[kind]);
        Color c=flank[kind][j];
        if(j==2)c=color_mix(c,0xffffff,glint);
        vertex(P(x+dx[a]*r*.83f+tx*.71f,y+h*(j==1?.79f:.70f),z+dz[a]*r*.83f+tz*.71f),c);
        int b=k+a,d=k+((a+2)&7);
        face(b,d,b+1);face(b+1,d,d+1);face(b+1,d+1,k+8);
    }
    vertex(P(x+tx,y+h,z+tz),kind?0xffe7ff:0xe8ffff);
}

// The opening is two-sided stone. Only the view looking out to sea is
// directional. The side returns keep their depth in a reverse shot.
static void cave_portal(float x,float y,float z,int s,bool sea,bool blue) {
    bool buried=game->area==FUKUHARA_PAST || game->area==FUKUHARA_2F_PAST;
    const Color stone=buried?0x66563f:blue?0x749dcc:sea?0x996e72:0xac7867;
    const Color worn=buried?0x998758:blue?0xaddbdf:sea?0xebbc89:0xe1ab7d;
    const Color shade_rock=buried?0x1e2025:blue?0x233b5a:0x422d45;
    for(int i=0;i<3;i++) {
        float back=z+s*(.897f-i*.586f),front=back-s*.584f;
        float h=y+.139f-.052f*i;
        float r=.86f+.057f*i;
        // Worn, splayed flags. Break the joints on alternating sides.
        float seam=x+(i==1?.34f:-.21f)+.063f*i;
        for(int j=0;j<2;j++) {
            float l=j?seam+.012f:x-r,rgt=j?x+r:seam-.012f;
            float p=front-s*(.021f+.021f*j),q=front+s*(.022f-.045f*j);
            Pt a=P(l,h,back),b=P(rgt,h,back),c=P(rgt+.031f,h,q),d=P(l-.017f,h,p);
            Color light=shade(worn,240-25*j-12*i);
            gradient(a,b,c,d,shade(stone,176),light);
            gradient(d,c,P(c.x,h-.113f,q),P(d.x,h-.113f,p),stone,shade_rock);
        }
    }
    // Each station along the arch has an inner edge, a hewn bevel and
    // an outer edge. Neighbouring stones meet on the same section.
    static const float opening[8][2]={{-.976f,-.061f},{-.955f,1.16f},
        {-.908f,1.835f},{-.461f,2.294f},{.487f,2.309f},
        {.903f,1.81f},{.966f,.859f},{.975f,-.061f}};
    static const float outer[8][2]={{-1.57f,-.104f},{-1.36f,1.057f},
        {-1.273f,2.057f},{-.622f,2.697f},{.552f,2.743f},
        {1.312f,1.919f},{1.419f,.94f},{1.606f,-.112f}};
    Pt p[5];
    for(int i=0;i<8;i++) {
        float u=opening[i][0],v=opening[i][1],r=outer[i][0],t=outer[i][1];
        float d=z+s*(.592f+.042f*(i%3)),edge=z+.896f*s;
        Pt q[]={P(x+u,y+v,edge),P(x+u,y+v,d),P(x+u*.76f+r*.24f,y+v*.75f+t*.25f,d-.094f*s),
                P(x+r,y+t,d+.093f*s),P(x+r*.97f,y+t-.045f,edge+.165f*s)};
        if(i) {
            Color c=shade(stone,213+((i*27)%43));
            gradient(p[0],q[0],q[1],p[1],shade_rock,shade(c,169));
            gradient(p[1],q[1],q[2],p[2],c,worn);
            gradient(p[2],q[2],q[3],p[3],i==4?worn:shade(c,230),c);
            gradient(p[3],q[3],q[4],p[4],c,shade(c,145));
            gradient(p[4],q[4],q[0],p[0],c,shade_rock);
        }
        memcpy(p,q,sizeof(p));
    }
    if(blue) {
        for(int i=-1;i<=1;i+=2)
            cavern_prism(x+i*1.268f,y,z+.381f*s,.59f,.205f,.045f*i,-.072f*s,0,55);
    }
}

static void cavern_exit(int area,int index) {
    const ShoreWarp *warp=shore_exit(area,index);
    if(!warp)return;
    float x=shore_x(area,warp->x),z=shore_z(area,warp->z);
    if(!visible(x,z,2.9f))return;
    float y=ground_y(x,z)+.013f;
    unsigned dusk=light.stars;
    bool frost=field_district==DIST_MT_NAVEL;
    cave_portal(x,y,z,1,true,frost);
    if(eye_z>z+.876f)return;
    float edge=z+.876f,top=y+1.82f;
    float horizon=y+1.22f,shore=y+.79f;
    Color sun=color_mix(0xffffde,0xc6cce3,dusk);
    Color water=color_mix(frost?0xdafbff:0x9bd8d4,0x7786c9,dusk);
    // Several planes imply a small sliver of the outside shoreline.
    gradient(P(x-.976f,shore,edge),P(x+.976f,shore,edge),
             P(x+.976f,y,edge),P(x-.976f,y,edge),sun,frost?0x9dd3eb:0xffca83);
    gradient(P(x-.976f,horizon,edge),P(x+.976f,horizon,edge),
             P(x+.976f,shore,edge),P(x-.976f,shore,edge),water,sun);
    gradient(P(x-.976f,top,edge),P(x+.976f,top,edge),
             P(x+.976f,horizon,edge),P(x-.976f,horizon,edge),light.sky,sun);
    gradient(P(x-.526f,top+.495f,edge),P(x+.526f,top+.495f,edge),
             P(x+.976f,top,edge),P(x-.976f,top,edge),light.sky,light.sky);
    // A strip of sea and distant headlands, tinted by the outdoor
    // clock. Keep this entirely inside the recess of the opening.
    Color shore_ink=color_mix(0x6c9a91,0x4e4b87,dusk);
    float waterline=edge-.039f;
    if(frost) {
        // At both mountain exits the horizon is snow above the blue inlet.
        Color peak=color_mix(0xeefaff,0x9eb3de,dusk);
        Color shadow=color_mix(0x658eb9,0x464b87,dusk);
        for(int i=0;i<3;i++) {
            float u=x-.55f+.54f*i,p=waterline-.017f*i;
            Pt a=P(u+.034f,horizon+(i==1?.78f:.48f),p),b=P(u-.11f,horizon,p);
            tri(P(u-.42f,horizon,p),b,a,peak);
            tri(b,P(u+.41f,horizon,p),a,shadow);
        }
        return;
    }
    tri(P(x-.931f,horizon,waterline),P(x+.219f,horizon,waterline),
        P(x-.381f,horizon+.345f,waterline),shore_ink);
    tri(P(x-.946f,horizon,waterline),P(x-.446f,horizon,waterline),
        P(x-.808f,horizon+.181f,waterline),shade(shore_ink,227));
    // A bent palm on the sunlit apron. Its leaf clusters share one tip.
    float stem=edge-.085f;
    Pt crown=P(x+.425f,top,stem);
    Color shade_leaf=color_mix(0x537f69,0x2b395a,dusk);
    gradient(P(x+.385f,top,stem),P(x+.468f,top,stem),
             P(x+.818f,shore,stem),P(x+.688f,shore,stem),0x624458,0x876042);
    for(int i=0;i<5;i++) {
        static const float tip[5][2]={{-.656f,-.165f},{-.4f,-.4f},{-.24f,.253f},{.398f,.15f},{.462f,-.256f}};
        float a=tip[i][0],b=tip[i][1];
        tri(crown,P(crown.x+a*.646f,top+(.109f+b*.75f),stem),
            P(crown.x+a,top+b,stem),shade(shade_leaf,224+(i%3)*14));
    }
}

static void cavern_minerals(void) {
    // New exposed faces along the old north-edge collisions. Keep these
    // chips small enough to fit in the wall's foot without a floor pool.
    static const CavernLode chips[]={
        {95,96,0,-1,0,10},{105,96,0,-1,1,8},{101,120,0,-1,0,9},
        {131,120,0,-1,1,10},{137,120,0,-1,0,7},{114,132,0,-1,0,9}
    };
    enum { LODES=sizeof(cavern_lodes)/sizeof(*cavern_lodes) };
    y_base=0;
    submit();
    light_ink(0xfff9ff,0x120b20);
    light_solid();
    cavern_exit(ALTERING_CAVE,1);
    for(unsigned j=0;j<LODES+sizeof(chips)/sizeof(*chips);j++) {
        const CavernLode *p=j<LODES?cavern_lodes+j:chips+(j-LODES);
        float x=p->x,z=p->z,rx=eye_x-x,rz=eye_z-z;
        float d=rx*rx+rz*rz;
        if(d>23*23 || !in_view(x,.94f,z,1.24f))continue;
        float ny=p->nz,nx=p->nx;
        if(rx*nx+rz*ny<-2.2f)continue;
        if(cavern_fill(x+.5f*nx,z+.5f*ny))continue;
        float h=p->height*.107f*(1-ease(d,18*18,23*23));
        if(h<.12f)continue;
        float y=ground_y(x,z)-.07f;
        float a=wave_sin(clock_s*2.844f+j*4.11f);
        int glow=(int)(ease(a,.71f,.99f)*245);
        cavern_prism(x,y,z,h,.271f,.23f*nx,.23f*ny,p->kind,glow);
        if(d<18*18)for(int i=-1;i<=1;i+=2) {
            float blend=1-ease(d,15*15,18*18);
            float u=x+i*ny*.314f+.08f*nx,v=z-i*nx*.314f+.08f*ny;
            cavern_prism(u,y,v,h*(i==1?.699f:.534f)*blend,.176f*blend,
                         .213f*nx+i*ny*.146f,.213f*ny-i*nx*.146f,p->kind,glow/2);
        }
        if(glow>128 && d<14*14) {
            float r=.173f*(glow-128)/127.f;
            float u=x+.355f*nx+sn*.082f,v=z+.355f*ny+cs*.082f;
            float m=y+h*.91f;
            for(int i=0;i<2;i++) {
                float w=i?r:r*.239f,k=i?r*.205f:r*1.334f;
                quad(P(u,m+k,v),P(u+w*cs,m,v-w*sn),P(u,m-k,v),P(u-w*cs,m,v+w*sn),0xfffffa);
            }
        }
    }
    submit();
    light_ink(light.stone,light.ambient);
}
