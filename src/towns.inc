// Tangelo, Mikan and their connecting routes use the same wall collision
// for a handrail, a shop counter, the face of a building and a mountain.
// Keep collision intact. Use the actual block and quadrant for scenery.
#include "town_art.inc"

enum YardKind {
    YARD_LEDGE, YARD_RAIL, YARD_LOGS, YARD_WARES, YARD_TUB, YARD_BEAM,
    YARD_ROCK, YARD_GRANITE, YARD_HEDGE
};
static inline bool town_map(void) {
    return field_district>=DIST_TANGELO && field_district<=DIST_THICKET;
}
static enum YardKind yard_kind(int b) {
    const bool mikan=field_district>=DIST_MIKAN;
    switch(b) {
        case 0x3d:case 0x44:case 0x45:case 0x46:case 0x47:case 0x48:
        case 0x49:case 0x4a:case 0x4c:case 0x4d:case 0x4e:case 0xb4:case 0xb8:
            return YARD_RAIL;
        case 0x5b:case 0x6b:case 0x73:return mikan?YARD_RAIL:YARD_LEDGE;
        case 0x6f:return mikan?YARD_LOGS:YARD_LEDGE;
        case 0xe1:return YARD_LOGS;
        case 0x40:case 0x41:return YARD_WARES;
        case 0x80:case 0x82:case 0x88:case 0x8a:return YARD_HEDGE;
        case 0x7f:case 0x83:case 0x87:case 0x8c:case 0x8e:case 0x8f:
        case 0x92:case 0x93:case 0xc4:case 0xc5:case 0xe0:case 0xe8:case 0xea:
        case 0xed:return YARD_TUB;
        case 0xdb:case 0xdc:return field_district==DIST_THICKET?YARD_TUB:YARD_BEAM;
        case 0xd4:return mikan?YARD_ROCK:YARD_TUB;
        case 0x60:case 0x77:case 0xc7:case 0xdf:return YARD_ROCK;
        case 0x61:return YARD_GRANITE;
        default:return YARD_LEDGE;
    }
}
static float yard_cover(int b) {
    static const float heights[]={0,.94f,1.03f,2.1f,.68f,.9f,1.08f,2.05f,1.06f};
    return heights[yard_kind(b)];
}
static void yard_material(void) {
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut((uint16_t*)yard_color,0,256);
    surface_t img=surface_make_linear((void*)yard_texels,FMT_CI8,64,32);
    rdpq_tex_upload(TILE0,&img,NULL);
}

static void yard_paint(Pt a,Pt b,Pt c,Pt d,Color hi,Color lo) {
    tex(0,33,0,6,2,a,b,c,d,hi,lo);
}
static void yard_post(float x,float z,float h,float w,Color tone) {
    float y=ground_y(x,z),l=x-w,r=x+w,b=z-w,f=z+w;
    Pt p[4]={P(l,y+h,b),P(r,y+h,b),P(r,y+h,f),P(l,y+h,f)};
    yard_paint(p[0],p[1],p[2],p[3],0xfff7da,0xffd7a2);
    for(int i=0;i<4;i++) {
        Pt a=p[i],d=p[(i+1)&3];
        Color c=shade(tone,(int[]){183,221,255,202}[i]);
        tex(0,32,0,8,16,a,d,P(d.x,y-.26f,d.z),P(a.x,y-.26f,a.z),c,shade(c,172));
    }
}
static void yard_beam(float x,float z,float u,float v,Color ink) {
    float y=ground_y(x,z),h=ground_y(u,v);
    float i=.054f*(v-z),j=-.054f*(u-x);
    Pt a=P(x,y+.929f,z),b=P(u,h+.929f,v);
    tex(0,0,0,32,16,a,b,P(u,h+.256f,v),P(x,y+.256f,z),ink,shade(ink,204));
    yard_paint(P(x-i,a.y,z-j),P(u-i,b.y,v-j),P(u+i,b.y,v+j),P(x+i,a.y,z+j),
               0xfff2d9,ink);
}
// Join all four possible neighbours, including the ranch corners. Each
// post and each pair of sloping rails belongs to just one source cell.
static bool yard_fence(int x,int z) {
    int b=yard_wall(x,z);
    return b>=0 && yard_kind(b)==YARD_RAIL;
}
static void yard_rail(int x,int z) {
    bool wood=field_district==DIST_MIKAN && x<96;
    Color rail=wood?0xffe8af:0xf0ffff,post=wood?0xffe8bc:0xbbcbd9;
    float u=x+1,v=z+1;
    yard_post(u,v,1.148f,.159f,post);
    int near=0;
    for(int i=0;i<8;i+=2) {
        int a=2*dx[i],b=2*dz[i];
        if(!yard_fence(x+a,z+b))continue;
        if(i<4)yard_beam(u,v,u+a,v+b,rail);
        near|=1u<<(i/2);
    }
    if(!near) {
        // The outer gate wings and isolated gateposts are one cell long.
        for(int i=-1;i<=1;i+=2) {
            yard_beam(u,v,u+i*.836f,v,rail);
            yard_post(u+i*.836f,v,1.034f,.107f,post);
        }
    } else if(!(near&(near-1))) {
        // The last half-span finishes just short of an aisle or a door.
        float a=u+(near==4?.8f:near==1?-.8f:0);
        float b=v+(near==8?.8f:near==2?-.8f:0);
        yard_beam(u,v,a,b,rail);
        yard_post(a,b,1.013f,.120f,post);
    }
}

static void yard_crate(float x,float z,float top,float w,float d,Color tint,bool display) {
    float l=x-w,r=x+w,b=z-d,f=z+d;
    Pt a[4]={P(l,top,b),P(r,top,b),P(r,top,f),P(l,top,f)};
    if(display)tex(0,48,16,16,16,a[0],a[1],a[2],a[3],0xffffff,tint);
    else yard_paint(a[0],a[1],a[2],a[3],0xffe5a0,0xf4b772);
    for(int i=0;i<4;i++) {
        Pt p=a[i],q=a[(i+1)&3];
        Color c=shade(tint,(int[]){193,215,255,193}[i]);
        float h=fminf(ground_y(p.x,p.z),ground_y(q.x,q.z))-.203f;
        tex(0,40,0,24,16,p,q,P(q.x,h,q.z),P(p.x,h,p.z),c,shade(c,186));
    }
}
// Two red-striped stalls on the same exact quadrants as the handheld.
// Tangelo has two extra bushel baskets, Mikan sits beside a woven lodge.
static void yard_vendor(int x,int z,int b) {
    if(b==0x41) {
        yard_crate(x+.79f,z+1,ground_y(x+1,z+1)+.472f,.74f,.895f,
                   (z&2)?0xffdbae:0xb5de98,true);
        return;
    }
    if((x|z)&2)return;
    float y=ground_y(x+2,z+2);
    float l=x+.154f,r=x+3.846f;
    float back=z+.116f,front=z+3.884f;
    for(int i=0;i<4;i++) {
        float u=i&1?r-.156f:l+.156f,v=i&2?front-.408f:back+.324f;
        yard_post(u,v,y+2.56f-ground_y(u,v),.102f,0xf8cb9e);
    }
    yard_crate(x+2,z+1.386f,y+.915f,1.725f,1.126f,0xf7b783,false);
    // A pair of baskets and a second row of limes are visible from
    // the back of the stall, leaving room for the open central counter.
    for(int i=0;i<2;i++) {
        float l=x+.31f+i*2.21f;
        Color c=i?0xeaffad:0xffc772;
        tex(0,48,16,16,16,P(l,y+.933f,z+.448f),P(l+1.168f,y+.933f,z+.448f),
             P(l+1.168f,y+.933f,z+1.662f),P(l,y+.933f,z+1.662f),c,0xe5c490);
    }
    for(int i=0;i<3;i++) {
        Color c=(Color[]){0xffcb90,0xfff5cf,0xe5cb92}[i];
        float k=x+.959f+1.042f*i;
        yard_crate(k,z+3.059f,y+.858f,.516f,.549f,c,true);
        tex(0,49,17,14,12,P(k-.52f,y+1.133f,z+2.471f),P(k+.52f,y+1.133f,z+2.471f),
            P(k+.52f,y+.86f,z+3.456f),P(k-.52f,y+.86f,z+3.456f),c,0xfff5c0);
    }
    float ridge=z+1.758f;
    for(int i=0;i<2;i++) {
        float a=l+i*1.846f,d=a+1.846f;
        Pt w=P(a,y+3.24f,ridge),u=P(d,y+3.24f,ridge);
        for(int k=0;k<2;k++) {
            float edge=k?front:back;
            Pt m=P(a,y+2.58f,edge),n=P(d,y+2.58f,edge);
            tex(0,32,16,16,10,w,u,n,m,k?0xffffff:0xb2b59f,k?0xffebb9:0x978e6e);
            tex(0,32,25,16,7,m,n,P(d,y+2.14f,edge),P(a,y+2.14f,edge),0xffe8cc,0xdbab92);
        }
    }
    for(int i=0;i<2;i++) {
        float u=i?r:l;
        tex(0,40,0,24,16,P(u,y+3.24f,ridge),P(u,y+3.24f,ridge),
            P(u,y+2.574f,front),P(u,y+2.574f,back),0xf5bf86,0xa85e46);
    }
}

// A planting bed fills the blocked half of the original wall block.
// Leave the neighbouring door apron wholly open, at its source position.
static void yard_flower(int x,int z,int b,bool hedge) {
    if((x&2) && yard_wall(x-2,z)==b)return;
    bool pair=!(x&2) && yard_wall(x+2,z)==b;
    float l=x+.184f,r=x+(pair?3.816f:1.816f),u=(l+r)*.5f;
    bool clinic=b==0xc5 || b==0x7f,mart=b==0x83 || (b==0xc4 && (far_walls?yard_wall(x+4,z):block_at(x+4,z))==0x83);
    Color paint=clinic?0xffc6bc:mart?0x99dcff:hedge?0xbb8966:0xf8ac78;
    float h=hedge?.271f:clinic||mart?.507f:.388f;
    float v=z+(hedge?1.158f:.695f);
    float y=ground_y(u,v)+h;
    float depth=hedge?.648f:.561f;
    Pt rim[]={P(l,y,v-depth),P(r,y,v-depth),P(r,y,v+depth),P(l,y,v+depth)};
    yard_paint(rim[0],rim[1],rim[2],rim[3],0x3b482f,0x684632);
    for(int i=0;i<4;i++) {
        Pt a=rim[i],d=rim[(i+1)&3];
        Color c=shade(paint,(int[]){198,206,255,188}[i]);
        float k=fminf(ground_y(a.x,a.z),ground_y(d.x,d.z))-.17f;
        tex(0,40,0,24,16,a,d,P((d.x-u)*.946f+u,k,(d.z-v)*.84f+v),
            P((a.x-u)*.946f+u,k,(a.z-v)*.84f+v),c,shade(c,181));
    }
    float tall=y+(hedge?.971f:.609f),w=pair?1.859f:.856f;
    int a=hedge?0:clinic?16:mart?0:(seed(x,z)&16),len=pair?32:16;
    if(pair)a=0;
    Color petals=hedge?0x97ffa2:0xffffff;
    tex(0,a,16,len,16,P(u-w,tall,v+.478f),P(u+w,tall,v+.478f),
        P(u+w,y-.039f,v+.276f),P(u-w,y-.039f,v+.276f),petals,0x92ca73);
    tex(0,a,16,len,16,P(u+w,tall-.024f,v-.336f),P(u-w,tall+.035f,v-.336f),
        P(u-w,y-.038f,v+.119f),P(u+w,y-.038f,v+.119f),petals,0x89ba77);
    tex(0,a,16,len,16,P(u-w,tall-.146f,v-.348f),P(u+w,tall-.083f,v-.348f),
        P(u+w,tall-.188f,v+.413f),P(u-w,tall-.086f,v+.416f),petals,0xcdea9e);
}

static void yard_landing(int x,int z) {
    float u=x+1,y=ground_y(x+1,z+.24f);
    // Finish the deck around the open middle pair of warp tiles.
    for(int i=0;i<3;i++) {
        float l=x+i*.666667f,r=l+.657f;
        tex(0,32,0,8,16,P(l,y+.091f,z),P(r,y+.091f,z),P(r,y+.091f,z+1.8f),
            P(l,y+.091f,z+1.8f),0xdeb682,0xffecb9);
    }
    yard_paint(P(x,y+.09f,z+1.8f),P(x+2,y+.09f,z+1.8f),
               P(x+2,y-.33f,z+1.8f),P(x,y-.33f,z+1.8f),0x985b3f,0x473336);
    yard_post(u,z+1.56f,.858f,.159f,0xe5caa2);
    yard_beam(x,z+1.56f,x+2,z+1.56f,0x88cbee);
}

static void yard_rock(int x,int z,bool large) {
    if(large && ((x|z)&2))return;
    unsigned key=seed(x,z);
    float r=large?1.843f:.92f;
    float u=x+(large?2:1),v=z+(large?2:1);
    float h=r*(.926f+.039f*(key&7)),y=ground_y(u,v);
    Pt foot[6],edge[6],top=P(u-.122f*r,y+h,v-.043f*r);
    // Cut the stones into six varied shoulders, with a colder base in
    // contact with the warm springs or sea. No lawn on isolated rocks.
    for(int i=0;i<6;i++) {
        float angle=i*1.04719755f+.057f*((key>>7)&7);
        float a=cosf(angle)*r,b=sinf(angle)*r;
        float width=.595f+((key>>(4*i))&7)*.046f;
        foot[i]=P(u+a*1.064f,ground_y(u+a,v+b)-.482f,v+b*1.064f);
        edge[i]=P(u+a*width,y+h*(.55f+.033f*((key>>(4*i+1))&7)),v+b*width);
    }
    for(int i=0;i<6;i++) {
        int j=(i+1)%6,s=((key+i*41)&31);
        Color tone=shade(0xbde0ff,(int[]){228,247,208,175,171,181}[i]);
        tex(14,s,12,31,19,edge[i],edge[j],foot[j],foot[i],tone,shade(tone,131));
        tex(14,s,9,31,17,top,top,edge[j],edge[i],0xe0f4ff,tone);
    }
}

static bool yard_edge(int x,int z) {
    int b=yard_wall(x,z);
    return b>=0 && yard_kind(b)==YARD_LEDGE;
}
static void yard_scarp(int x,int z,int b) {
    // Rock shelves in these island tilesets have visible stone tops.
    // Continue the same crest through neighbouring wall and canopy cells.
    Pt a[4]={crest(x,z),crest(x+2,z),crest(x+2,z+2),crest(x,z+2)};
    int u[4]={x,x+2,x+2,x},v[4]={z,z,z+2,z+2};
    bool leafy=(b>=0x70 && b<=0x7a) || b==0xc0 || b==0xc1 || b>=0xe8;
    for(int i=0;i<4;i++) {
        if(yard_edge(x+2*dx[(i*2+6)&7],z+2*dz[(i*2+6)&7]))continue;
        int j=(i+1)&3;
        Pt p=a[i],q=a[j];
        Pt l=P(u[i],ground_y(u[i],v[i])-.318f,v[i]);
        Pt r=P(u[j],ground_y(u[j],v[j])-.318f,v[j]);
        Pt m=P(p.x*.324f+l.x*.676f,p.y*.751f+l.y*.249f,p.z*.324f+l.z*.676f);
        Pt n=P(q.x*.324f+r.x*.676f,q.y*.751f+r.y*.249f,q.z*.324f+r.z*.676f);
        Color c=(Color[]){0x758ab9,0x9caeca,0xd8e3f5,0xc5d7f9}[i];
        unsigned s=seed(x+i,z)&31;
        tex(14,s,9,31,11,p,q,n,m,shade(c,215),c);
        tex(14,s,11,31,21,m,n,r,l,c,shade(c,140));
    }
    tex(14,(x^z)&31,9,31,22,a[0],a[1],a[2],a[3],0xb0c9ea,0xe4e4ef);
    if(leafy) {
        float top=(a[0].y+a[1].y+a[2].y+a[3].y)*.25f;
        tex(TROPICAL,32,0,32,32,P(x-.093f,top+1.064f,z+1.428f),P(x+2.12f,top+1.13f,z+.743f),
            P(x+2.033f,top-.408f,z+.743f),P(x+.097f,top-.401f,z+1.428f),0xefec9d,0x5a7861);
    }
}


// Isolated stone formations in the source are surrounded by solid wall
// tiles, with the northern rim blocked along the upper edge. A single
// outcrop closes the hollow centre and gives each face a weathered lip.
typedef struct {unsigned char x,z,w,d,h;} Outcrop;
static const Outcrop isolated_rocks[]={
    {180,128,12,8,33},    // Valencia
    {116,16,8,8,23},{128,16,8,8,26},  // behind Mikan Gym
    {88,36,8,8,28},{96,36,8,8,23},    // Ranch and Mikan
    {108,100,8,8,24},     // Thicket
    {124,82,8,6,21},{132,82,8,6,23},  // Cissy's house
};

static const Outcrop* outcrop(int x,int z) {
    int first=0,last=0;
    switch(field_district) {
        case DIST_VALENCIA:first=0;last=1;break;
        case DIST_MIKAN:first=1;last=5;break;
        case DIST_THICKET:first=5;last=8;break;
        default:return NULL;
    }
    for(int i=first;i<last;i++) {
        const Outcrop *r=isolated_rocks+i;
        if((unsigned)(x-r->x)<r->w && (unsigned)(z-r->z)<r->d)return r;
    }
    return NULL;
}

#pragma GCC push_options
#pragma GCC optimize ("Os")
static void basalt_boulder(float x,float z,float rx,float rz,float h,bool moss) {
    // Cut corners, exposed striations and shadow in the cracks. Vertices
    // at the foot extend under the ground so waves cannot reveal a join.
    static const int8_t xy[][2] = {
        {-9,-6},{-4,-10},{4,-10},{10,-7},{10,0},{9,8},{3,10},{-5,10},{-10,6},{-10,0}
    };
    enum { SIDES=sizeof(xy)/sizeof(xy[0]) };
    unsigned key=seed(x*9,z*9);
    float y=ground_y(x,z),peak=y+h;
    float shift=((int)((key>>8)&7)-3)*.052f;
    Pt foot[SIDES],ring[SIDES],edge[SIDES];
    for(int i=0;i<SIDES;i++) {
        unsigned n=seed(x*4+i,z*7);
        float a=xy[i][0]*rx*.1f,b=xy[i][1]*rz*.1f;
        float u=x+a,v=z+b;
        float low=ground_y(u,v);
        float r=.837f+.023f*(n&7),l=.476f+.028f*((n>>3)&7);
        foot[i]=P(u,fminf(y,low)-.58f,v);
        ring[i]=P(x+a*r,low+(peak-low)*(.187f+.041f*((n>>6)&7)),z+b*r);
        edge[i]=P(x+a*l+shift*rx,peak-h*(.149f+.038f*((n>>9)&7)),z+b*l);
    }
    Pt top=P(x+rx*shift,peak,z-rz*.092f);
    for(int i=0;i<SIDES;i++) {
        int j=(i+1)%SIDES;
        unsigned s=seed(x+i,z)&31;
        int sun=175+((s*5)&31)+((i>=4 && i<8)?36:0);
        Color side=shade(0xc5dbff,sun);
        Color crown=shade(0xd4e4ff,sun+12);
        tex(14,s,9,31,21,ring[i],ring[j],foot[j],foot[i],side,shade(side,139));
        tex(14,31-s,10,31,19,edge[i],edge[j],ring[j],ring[i],crown,shade(side,193));
        tex(14,s,12,21,16,top,top,edge[j],edge[i],0xd7deee,shade(crown,221));
        if(!moss || (s&3)==0)continue;
        Pt a=edge[i],b=edge[j];
        float w=.60f+.08f*(s&3);
        Pt d=P(a.x+(ring[i].x-a.x)*w,a.y+(ring[i].y-a.y)*w+.08f,a.z+(ring[i].z-a.z)*w);
        Pt c=P(b.x+(ring[j].x-b.x)*.4f,b.y+(ring[j].y-b.y)*.4f+.08f,b.z+(ring[j].z-b.z)*.4f);
        a.y+=.32f;b.y+=.308f;
        tex(TROPICAL,32,0,32,32,a,b,c,d,0xe7f47e,0x6b9948);
    }
}
static void basalt_cluster(const Outcrop *r) {
    float x=r->x+r->w*.5f,z=r->z+r->d*.5f;
    float w=r->w*.5f,d=r->d*.5f,h=r->h*.1f;
    basalt_boulder(x,z,w,d,h,true);
    int flip=seed(r->x,r->z)&1?1:-1;
    basalt_boulder(x+flip*w*.628f,z+d*.61f,w*.407f,d*.408f,h*.561f,false);
    if(r->w>=12)
        basalt_boulder(x-flip*w*.69f,z-d*.32f,w*.354f,d*.508f,h*.758f,true);
}
#pragma GCC pop_options

// Route 51's double basalt shelf and the three staircases on Route 50.
// Match every shoulder to the same collision sample used by Orange's feet.
// Shared edge midpoints break up the ruler-straight edge of the old blocks.
#pragma GCC push_options
#pragma GCC optimize ("Os")

static Pt shelf_point(int x,int z) {
    return P(x,ground_y(x,z)+.069f+(seed(x,z)&7)*.013f,z);
}
static Pt shelf_mid(Pt a,Pt b,bool climb) {
    float low=fminf(a.y,b.y),high=fmaxf(a.y,b.y);
    float r=high-low;
    float x=(a.x+b.x)*.5f,z=(a.z+b.z)*.5f;
    if((x==156 || x==158) && z==51)climb=true;
    unsigned mark=seed(x,z);
    float fleck=.016f*(mark&7);
    if(!climb) {
        // Break straight seams along the ledge, sharing the displacement
        // with the neighbouring cell so even a distant shoulder stays closed.
        float notch=((int)((mark>>8)&7)-3)*.027f;
        float nib=((int)((mark>>5)&7)-3)*.035f;
        x+=b.z==a.z?nib:notch;
        z+=b.x==a.x?nib:notch;
    }
    return P(x,(a.y+b.y)*.5f+fleck+r*(climb?.046f:.306f),z);
}
static void shelf_face(int x,int z,int edge_mask) {
    Pt p[]={shelf_point(x,z),shelf_point(x+2,z),shelf_point(x+2,z+2),shelf_point(x,z+2)};
    Pt m[4];
    bool climb=x==156 && z==50;
    bool basalt=x>=148;
    Color stone=basalt?0x9fbdee:0xd4e9ed;
    float h=0;
    for(int i=0;i<4;i++) {
        m[i]=shelf_mid(p[i],p[(i+1)&3],climb);
        h+=m[i].y;
    }
    Pt middle=P(x+1,h*.25f+(climb?.039f:.109f),z+1);
    // The contact strip and side wall close against walkable terrain.
    // The outer edges at the shore continue all the way to the sea.
    for(int i=0;i<4;i++) {
        int j=(i+1)&3;
        unsigned s=seed(x+i,z)&31;
        float d=(p[i].y-middle.y);
        float v=(m[i].y-middle.y);
        Color c=shade(stone,213+(s&31));
        // A short sunlit crown and a cooler shadow at the foot
        // separate the rock from the path on flat-lit days.
        float bright=fminf(255,233+d*39);
        float mid=fminf(255,227+v*32);
        tex(14,s,9,31,19,p[i],m[i],middle,m[(i+3)&3],
            shade(c,bright),shade(c,mid));
        int u=x+2*dx[(i*2+6)&7],w=z+2*dz[(i*2+6)&7];
        if(edge_mask<0?(cliff(u,w) && block_at(u,w)!=0x61):(edge_mask&(1<<i)))continue;
        bool water=edge_mask<0?wet(ground_at(u,w)):(edge_mask&(16<<i));
        float depth=water?1.1f:.35f;
        Pt a=p[i],b=p[j],q=m[i];
        // Each half shares its lip with the top. Avoid a bright triangle
        // of exposed ground where one of the side corners drops away.
        tex(14,s,17,20,12,a,q,P(q.x,q.y-depth,q.z),P(a.x,a.y-depth,a.z),stone,shade(stone,135));
        tex(14,s,17,20,12,q,b,P(b.x,b.y-depth,b.z),P(q.x,q.y-depth,q.z),stone,shade(stone,135));
    }
    if(!climb) {
        // A few ferns flow over the high side of the older coastal bank.
        // The climbable patch and the stairs need to read at a distance.
        unsigned mask=seed(x,z);
        if((mask&7)>(basalt?0:2))return;
        int top=0;
        for(int i=1;i<4;i++)if(p[i].y>p[top].y)top=i;
        int next=p[(top+1)&3].y>p[(top+3)&3].y?(top+1)&3:(top+3)&3;
        Pt a=p[top],b=p[next];
        if(fabsf(a.y-b.y)>.7f || a.y-middle.y<.13f)return;
        float dx=(x+1-(a.x+b.x)*.5f),dz=(z+1-(a.z+b.z)*.5f);
        Pt u=P(.79f*a.x+.21f*b.x+.34f*dx,a.y+.35f,.79f*a.z+.21f*b.z+.34f*dz);
        Pt v=P(.09f*a.x+.91f*b.x+.26f*dx,b.y+.41f,.09f*a.z+.91f*b.z+.26f*dz);
        tex(TROPICAL,32,0,32,32,u,v,P(v.x+.62f*dx,v.y-.88f,v.z+.62f*dz),
              P(u.x+.42f*dx,u.y-1.03f,u.z+.42f*dz),0xe0e896,0x4f7753);
        return;
    }
    // Six weathered footholds stand out against the shaded face. Leave
    // the rungs irregular so they read as natural climbing rock.
    for(int i=0;i<6;i++) {
        float u=x+(i&1?1.36f:.62f),v=z+.24f+i*.291f;
        float y=ground_y(u,v)+.316f,w=i%3==2?.26f:.195f;
        Pt a=P(u-w,y,v),b=P(u+w,y,v),c=P(u+w*.74f,y-.052f,v+.176f),d=P(u-w*.88f,y-.052f,v+.176f);
        tex(14,12,11,13,7,a,b,c,d,0xfff6c7,0xffc47a);
        tex(14,16,18,15,8,d,c,P(c.x,y-.241f,c.z),P(d.x,y-.241f,d.z),0xec874a,0x9b5645);
    }
}

// Entrances under the trees have no building footprint. Match the
// handrails and put a small gold arrow over both ends of the same track.
static void trail_gate(float x,float z,int dir) {
    // Looking away from the gate on arrival, its high crossbar would
    // sit between the lens and Orange across the full width of the frame.
    float hide=ease((eye_z-z)*dir,-1.82f,-.32f)*ease((z-focus_z)*dir,.27f,1.08f);
    float front=z-.12f*dir;
    float y=ground_y(x,z)+3.359f;
    for(int i=-1;i<=1;i+=2) {
        float p=x+2.064f*i;
        float root=ground_y(p,z)-.19f;
        box(p-.164f,root,z-.163f,.328f,y-root+.28f,.326f,0xb46330);
        box(p-.195f,y+.18f,z-.193f,.39f,.17f,.386f,0x634133);
        // Climbing vines hug the outside of the post.
        float side=p+i*.72f;
        tex(TROPICAL,32,0,32,32,P(side,y+.16f,front),P(p,y+.13f,front-.124f*dir),
            P(p,y-1.21f,front),P(side,y-1.42f,front-.21f*dir),0xf1eda5,0x639741);
        float a=p+i*.31f,b=x+1.94f*i*hide;
        tex(6,32,1,26,4,P(a,y-.106f,front),P(a,y+.172f,front),
            P(b,y+.483f,front),P(b,y+.179f,front),0xffefb0,0xffce8b);
        float u=x+i*(.87f+hide),v=x+i*2.69f;
        tex(TROPICAL,32,0,32,32,P(v,y+.39f,z),P(u,y+.66f,z),
            P(u,y-.235f,front),P(v,y-.439f,front),0xf0f982,0x568639);
    }
    if(hide>.92f)return;
    float f=front-.057f*dir;
    tex(6,32,1,12,10,P(x-.674f,y+.511f,f),P(x+.674f,y+.511f,f),
        P(x+.674f,y-.23f,f),P(x-.674f,y-.23f,f),0xad8642,0x74532d);
    f-=.035f*dir;
    for(int k=-1;k<=1;k+=2) {
        float a=x+k*.343f;
        gradient(P(a,y+.089f,f),P(x,y+.382f,f),P(x,y+.193f,f),P(a,y-.089f,f),
                   0xffffdb,0xffed91);
    }
    for(int k=-1;k<=1;k+=2) {
        float a=x+k*.757f,v=z-1.62f*dir,b=z-.99f*dir;
        float l=ground_y(a,v)+.068f,h=ground_y(x,b)+.068f;
        gradient(P(a,l,v),P(x,h,b),P(x,h,b-.307f*dir),P(a,l,v-.307f*dir),
                   0xffffdc,0xffdfa3);
    }
}
#pragma GCC pop_options

static void town_block(int x,int z,int b) {
    if(b==0x9b) {
        // Round off the junction of the two perpendicular one-way ledges.
        if((z&2)==0)basalt_boulder(x+1,z+2,1.04f,2.13f,.84f,true);
        return;
    }
    if(terrace(x,z) && yard_kind(b)==YARD_LEDGE) {shelf_face(x,z,-1);return;}
    switch(yard_kind(b)) {
        case YARD_RAIL:yard_rail(x,z);break;
        case YARD_LOGS:
            for(int i=0;i<3;i++) {
                float u=.522f+i*.477f;
                yard_post(x+u,z+1,1.062f+.053f*(i&1),.22f,0xffda8a);
            }
            break;
        case YARD_WARES:yard_vendor(x,z,b);break;
        case YARD_TUB:case YARD_HEDGE:yard_flower(x,z,b,yard_kind(b)==YARD_HEDGE);break;
        case YARD_BEAM:yard_landing(x,z);break;
        case YARD_ROCK:case YARD_GRANITE:yard_rock(x,z,b==0x61);break;
        case YARD_LEDGE:yard_scarp(x,z,b);break;
    }
}
