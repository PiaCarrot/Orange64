// Stone shelves belong to the face of the escarpment. The toe stays in
// the blocked square. An undercut, a projecting lip and a small patch
// of vegetation give the upper edge depth when seen from the beach.
#pragma GCC push_options
#pragma GCC optimize ("Os")
typedef struct {
    uint8_t x,z,normal,width,height; // radius and rise in quarter units
} SeaShelf;

static const SeaShelf sunburst_shelves[]={
    // The outer spur at the market and the sand entrance.
    {128,171,4,12,17},{129,174,2, 7, 8},{141,168,6,15,14},
    {136,177,4,10,18},{132,180,6,12, 8},
    // The headland beside the barrels and the grassy cove.
    {128,183,4, 9,12},{124,188,4,12,20},{128,192,2,12,10},
    {135,188,2,11,14},{144,194,4,13,19},
    // Broken southern lip above the reef.
    {131,200,6,14,10},{138,200,6,12,18},
    {124,206,4,15,16},
};

// Each entry points out of the rock (0 east, 2 south, 4 west, 6 north).
// The anchor sits on the toe of the cliff, never on a walkable summit.
// A crest row runs at right angles to that normal, at two-unit intervals.
typedef uint8_t CrestRow[4];
static const CrestRow sunburst_rows[]={
    {150,172,4,2},{142,176,4,4},{142,182,2,2},
    {146,186,2,2},{150,188,4,5},{134,205,4,3},
    {146,204,6,7},{154,204,6,3},
    {138,170,2,2},{130,184,2,3},{144,186,2,1},
    {146,192,4,2},{134,202,6,2},{128,206,4,2}
};

static const SeaShelf cape_shelves[]={
    {148,43,4,10,16},{152,48,2,8,12},{154,52,2,7,13},
    {160,54,4,9,15},{160,59,4,12,12},{160,66,4,14,9},
    {164,54,4,12,11},{164,61,4,9,8},{161,48,2,12,15},
    {173,48,2,7,10},{172,56,0,13,11},{172,63,0,10,7},
    {176,68,0,15,12},{176,59,0,11,16},{176,53,0,8,13},
    {179,52,2,10,18},{182,44,0,12,16},
    {167,76,2,10,12},{172,76,2,9,8},{164,72,2,6,10}
};
static const CrestRow cape_rows[]={
    {159,36,2,4},{170,36,2,4},
    {150,45,4,2},{154,44,2,1},{178,43,2,1},
    {162,57,4,2},{162,63,4,1},{166,53,4,2},
    {170,57,0,2},{174,69,0,2},{174,55,0,2},
    {166,74,2,2},{173,74,2,1}
};
static const SeaShelf forest_shelves[]={
    {104,20,0,14,12},{100,28,2,13,11},{93,28,2,9,9},
    {88,32,0,12,10},{92,39,0,11,9},{89,44,2,9,10},
    {84,49,0,12,10},{84,56,0,12,11},{88,65,0,12,13},
    {88,72,0,13,14},{88,81,0,11,10},{88,87,0,10,8},
    {85,92,2,10,11},{80,96,0,10,9},{88,108,0,15,8}
};
static const CrestRow forest_rows[]={
    {92,26,2,5},{86,34,0,3},{90,42,0,2},
    {82,54,0,5},{86,70,0,5},{86,82,0,5},{83,90,2,2},{78,97,0,2}
};
static const SeaShelf home_shelves[]={
    {179,131,4,9,10},{184,136,2,11,12},{192,132,0,9,9},
    {176,169,4,12,10},{176,175,4,11,14},{180,180,2,10,10},
    {188,171,0,10,12},{148,175,0,10,9},{144,183,2,8,9},
    {140,184,2,9,13},{136,179,4,10,10}
};
static const CrestRow home_rows[]={
    {178,176,4,3},{178,178,2,3},{146,176,0,2},
    {138,182,2,2},{186,134,2,2}
};
static const SeaShelf route49_shelves[]={
    {96,131,4,9,11},{100,136,2,11,10},{106,134,0,7,9},
    {84,144,0,9,10},{80,148,2,11,12},{76,143,4,7,10},
    {74,156,2,11,13},{68,152,4,13,8},{80,153,0,7,10},
    {68,168,4,11,12},{72,172,2,10,12},{76,166,0,8,11},
    {96,168,4,10,12},{101,172,2,9,12},{104,167,0,9,10}
};
static const CrestRow route49_rows[]={
    {98,134,2,3},{78,146,2,2},{70,154,2,3},
    {72,170,2,2},{98,170,2,3},{98,168,4,2}
};
static const SeaShelf mandarin_shelves[]={
    {102,97,0,12,13},{102,103,0,13,18},{102,112,0,12,13},
    {110,95,4,11,10},{110,100,4,9,17},{110,106,4,14,14},
    {110,113,4,10,11},{117,118,2,11,10},{120,121,4,11,14},
    {120,126,4,11,18},{118,132,4,9,14},{123,140,2,12,13},
    {126,144,4,9,10},{132,152,2,12,14},
    {86,92,6,14,13},{97,92,6,13,17},{117,92,6,13,12},{127,92,6,12,10},
    {70,122,0,10,13},{74,116,0,9,9},{80,112,2,9,14},{69,138,2,9,11}
};
static const CrestRow mandarin_rows[]={
    {100,104,0,5},{100,116,0,4},{112,100,4,3},{112,106,4,3},
    {112,114,4,3},{122,125,4,4},{128,137,2,3},
    {96,94,6,5},{120,94,6,3},{76,110,2,3}
};
static const SeaShelf falls_shelves[]={
    {91,40,2,13,17},{95,40,2,9,24},{98,44,2,9,16},
    {102,44,2,7,11},{114,44,2,7,16},{118,44,2,9,22},
    {96,41,4,6,14},{98,40,2,7,12},{116,42,2,8,14}
};
static const CrestRow falls_rows[]={
    {90,36,2,3},{98,38,2,2},{115,36,2,3},{102,30,2,6},
    {99,40,2,2},{115,40,2,2}
};
static const SeaShelf cove_shelves[]={
    {31,35,0,12,15},{34,42,0,9,12},{38,44,6,13,17},
    {48,48,6,13,12},{56,48,6,11,17},{63,52,0,10,13},
    {57,59,0,9,14},{65,60,6,13,20},{71,63,0,9,11},
    {75,71,0,13,15},{71,76,2,12,14},{64,80,2,11,16},
    {58,84,2,13,17},{53,81,4,9,14},{46,79,0,9,16},
    {42,84,2,9,16},{36,88,2,12,13},{27,84,2,15,14}
};
static const CrestRow cove_rows[]={
    {30,39,0,4},{36,46,6,3},{58,50,6,7},{60,52,0,2},
    {68,62,6,4},{72,74,0,3},{54,82,2,6},{36,86,2,2},
    {44,80,0,3},{54,78,4,2},{22,82,2,5},{67,76,2,2}
};

// Low outcrops around the first small island, above the western beach.
static const SeaShelf west_stack_shelves[]={
    {28,113,4,9,9},{28,120,4,7,8},{44,115,0,8,10},{48,123,0,8,7},
    {38,122,2,8,8},{45,128,2,8,7}
};
static const CrestRow west_stack_rows[]={
    {34,115,4,2},{39,119,2,2},{42,118,0,2}
};
// Fukuhara surrounds a low stone landing. The western tunnel and
// overland pass both lie behind it, separated by the long wooded ridge.
static const SeaShelf fukuhara_shelves[]={
    {116,87,4,10,12},{124,97,4,9,17},{120,103,4,11,13},
    {116,113,4,12,14},{116,120,4,9,10},{119,128,2,11,11},
    {130,136,2,13,13},{139,136,2,12,10},{145,136,2,10,13},{153,136,2,13,12},
    {158,130,0,11,11},{152,120,0,12,18},{156,113,0,10,14},
    {158,103,0,9,17},{153,116,2,10,11},
    {140,88,0,8,7},{133,104,2,9,8},{129,116,6,9,7},{134,122,2,8,7},
    {121,84,6,11,15},{127,84,6,10,17}
};
static const CrestRow fukuhara_rows[]={
    {122,105,4,2},{120,113,4,3},{120,122,4,2},
    {128,131,2,4},{141,131,2,6},{154,131,2,2},
    {154,113,0,2},{170,82,2,6},{162,82,2,3},
    {124,90,2,3},{141,89,0,3},{140,102,2,3},
    {147,110,0,3},{134,117,6,3},{136,122,2,3}
};
static const SeaShelf quay_shelves[]={
    // Leave the mouth of the tunnel and the foot of the climb clear.
    {179,94,2,10,13},{188,97,4,8,11},{192,100,2,9,14},
    {198,101,4,12,19},{200,109,4,14,16},{200,116,4,9,15},
    {196,122,4,8,14},{188,124,6,13,14},{184,129,4,11,14},
    {190,136,2,10,11},{199,136,2,15,12},{208,133,0,11,10},
    {200,84,4,10,9},{200,91,4,11,11},{184,84,0,8,8},
    {179,88,2,9,8},{174,70,6,13,12},{190,70,6,9,9}
};
static const CrestRow quay_rows[]={
    {188,132,2,4},{198,132,2,4},{203,105,4,4},{203,116,4,3},
    {202,84,4,4},{190,96,2,3},{175,94,2,3},
    {198,122,6,2},{189,128,4,2},{185,77,0,3}
};
static const SeaShelf east_cove_shelves[]={
    {36,104,6,11,13},{44,104,6,14,16},{50,104,6,8,13},
    {55,107,0,9,11},{56,116,0,12,10},{45,122,0,8,12},
    {45,128,0,11,13},{46,134,0,10,10},{45,140,0,12,12},
    {46,149,0,10,12},{39,154,2,13,15},{36,159,0,9,8}
};
static const CrestRow east_cove_rows[]={
    {42,131,0,4},{42,144,0,5},{41,151,2,2},
    {48,118,2,3},{51,112,0,3},{34,109,6,1}
};
static const SeaShelf east_stack_shelves[]={
    {64,172,4,8,8},{70,176,2,6,7},{77,176,2,8,8},{80,172,0,8,8}
};
static const CrestRow east_stack_rows[]={
    {69,169,6,2},{77,168,6,2},{65,171,4,1}
};
static const SeaShelf ovale_shelves[]={
    {96,53,0,11,11},{96,59,0,12,14},{100,49,0,10,9},
    {100,63,0,10,11},{101,68,2,8,8},{109,60,2,12,10},
    {120,41,4,12,10},{119,48,2,10,9},{124,52,2,10,12},
    {131,56,2,10,9},{131,78,2,10,9},{124,69,4,8,8},{96,73,0,10,7}
};
static const CrestRow ovale_rows[]={
    {93,61,0,5},{96,65,0,2},{107,57,2,3},
    {100,48,0,2},{122,49,2,3},{128,53,2,3},{123,66,2,3}
};
static const SeaShelf orchard_shelves[]={
    {108,93,4,10,9},{115,96,2,8,8},{117,104,2,11,9},
    {128,104,2,11,8},{138,84,2,6,7},{144,89,0,8,7},
    {146,75,0,9,8},{150,70,0,13,11},{140,66,6,13,14},
    {125,78,2,10,6},{132,80,2,12,8}
};
static const CrestRow orchard_rows[]={
    {120,74,2,4},{129,78,2,3},{145,72,0,2},
    {112,91,4,3},{116,99,2,3},{139,97,0,3}
};
static const SeaShelf fruit_stack_shelves[]={
    {156,98,4,8,12},{155,108,2,9,13},{156,113,4,10,13},
    {161,116,2,8,15},{170,116,2,10,11},{177,116,2,8,16},
    {180,113,0,11,16},{184,106,0,14,13},{180,98,0,11,12}
};
static const CrestRow fruit_stack_rows[]={
    {162,104,4,3},{173,105,0,2},{170,109,2,2}
};
static const SeaShelf fruit_span_shelves[]={
    {63,128,6,11,12},{73,128,6,10,13},{77,132,6,12,10},
    {84,131,4,8,11},{91,133,0,10,12},{89,140,2,10,11},
    {81,148,2,9,10},{55,144,2,12,11},{52,135,4,9,10},
    {108,136,4,10,10},{117,140,2,7,7}
};
static const CrestRow fruit_span_rows[]={
    {71,133,6,4},{52,138,4,2},{60,146,4,2},
    {83,145,2,2},{85,133,4,3},{116,138,2,1}
};
static const SeaShelf summit_shelves[]={
    // The summit and the lower lodge sit on separate snow shelves.
    // Outcrops stop to either side of each set of handholds.
    {136,75,4,10,8},{136,86,4,11,8},{144,67,4,10,13},
    {148,63,4,12,14},{156,60,6,12,15},{166,60,6,11,17},
    {180,60,6,13,14},{192,63,0,9,10},{196,85,0,12,13},
    {196,103,0,13,12},{196,116,0,10,10},{188,104,0,9,7},
    {176,106,4,12,13},{176,116,4,10,14},{180,89,4,9,14},
    {150,84,2,8,9},{172,88,2,10,8},
    {147,92,2,8,8},{188,120,2,9,8},{177,124,2,10,8}
};
_Static_assert(sizeof(summit_shelves)/sizeof(*summit_shelves)==SNOW_SHELVES,"Navel shelf cache");
static const CrestRow summit_rows[]={
    {152,65,6,3},{170,64,6,5},{184,67,6,4},{192,95,0,4},
    {194,116,0,4},{178,116,4,2},{135,121,6,2},
    {145,90,2,2},{169,86,2,3},{177,82,2,3},{157,78,2,3},{177,78,2,3}
};
static const SeaShelf inlet_shelves[]={
    {100,49,4,12,10},{104,55,4,10,11},{116,59,0,10,9},{121,48,2,9,9}
};
static const CrestRow inlet_rows[]={
    {104,49,4,2},{116,48,0,2},{112,58,0,3}
};
static const SeaShelf museum_shelves[]={
    {71,130,2,9,7},{78,130,2,10,7},{85,130,2,7,8},{96,130,2,11,7}
};
static const CrestRow museum_rows[]={
    {71,128,2,3},{95,128,2,2}
};
typedef struct {
    const SeaShelf *shelves;
    const CrestRow *rows;
    uint8_t district,x,z,radius,count,groups,tall;
} Formation;
#define FORM(name,region,x,z,r,h) { name##_shelves, name##_rows, DIST_##region, x,z,r, \
    sizeof(name##_shelves)/sizeof(SeaShelf),sizeof(name##_rows)/sizeof(CrestRow),h }
static const Formation formations[]={
    FORM(sunburst,SUNBURST,136,189,30,8),
    FORM(cove,PINKAN,47,61,43,8),
    FORM(home,VALENCIA,164,156,46,2),
    FORM(route49,VALENCIA,87,151,36,3),
    FORM(cape,TANGELO,166,56,32,2),
    FORM(forest,TANGELO,91,61,56,0),
    FORM(mandarin,MANDARIN,102,119,49,6),
    FORM(falls,MANDARIN,106,35,25,4),
    FORM(west_stack,FUKUHARA,38,118,19,1),
    FORM(fukuhara,FUKUHARA,143,107,42,6),
    FORM(quay,FUKUHARA,191,105,42,4),
    FORM(east_cove,KINNOW,46,131,36,3),
    FORM(east_stack,KINNOW,72,171,17,0),
    FORM(ovale,ROUTE57,111,61,36,2),
    FORM(orchard,GRAPEFRUITS,128,86,36,2),
    FORM(fruit_stack,GRAPEFRUITS,169,106,25,1),
    FORM(fruit_span,GRAPEFRUITS,85,138,40,2),
    FORM(summit,NAVEL,166,92,53,5),
    FORM(inlet,MORO,110,52,19,1),
    FORM(museum,MORO,83,129,20,0),
};
#undef FORM

static void fern_mesh(T3DVertPacked *end,Pt root,int n,float size,unsigned pick,bool close) {
    float a=dz[n],b=-dx[n],s=size*.84f;
    Color tint=(pick&1)?0xf4ffaf:0xe3fabe;
    // Ferns occupy two intersecting planes. Roots are buried in
    // the shelf, with the outermost leaves folding over the lip.
    for(int i=0;i<2;i++) {
        float l=s*(a+(i?.58f:-.32f)*dx[n]);
        float r=s*(b+(i?.58f:-.32f)*dz[n]);
        float u=root.x+i*.23f*a,v=root.z+i*.23f*b;
        float y=root.y+(i?.65f:1.04f)*size;
        quad_vertices(end?end-2*(i+1):next_quad(TROPICAL),32,0,32,32,P(u-l,y,v-r),P(u+l,y+.14f,v+r),
            P(u+l,root.y-.21f,v+r),P(u-l,root.y-.21f,v-r),tint,0x508568);
    }
    if(!close)return;
    for(int i=0;i<3;i++) {
        float w=size*(i==1?.43f:.31f),k=(i-1)*.48f*size;
        float x=root.x+k*a,z=root.z+k*b;
        float u=x+dx[n]*size*.49f+k*.83f*a,v=z+dz[n]*size*.49f+k*.83f*b;
        float y=root.y+size*(i==1?.18f:.41f);
        quad_vertices(end?end-2*(i+3):next_quad(TROPICAL),0,0,32,32,P(u-w*a,y,v-w*b),P(u+w*a,y,v+w*b),
            P(x+w*a,root.y-.15f,z+w*b),P(x-w*a,root.y-.15f,z-w*b),tint,0x739151);
    }
}

static void cliff_growth(Pt root,int n,float size,unsigned pick,bool close) {
    fern_mesh(NULL,root,n,size,pick,close);
}

static void rock_vertices(T3DVertPacked *q,Pt anchor,Pt l,Pt r,Pt b,Pt a,Color top,Color low,int n) {
    Pt points[]={r,b,l,a};
    for(int i=0;i<4;i++) {
        Pt p=points[i];
        float x=p.x-anchor.x,z=p.z-anchor.z;
        float s=x*(dz[n]+.55f*dx[n])+z*(-dx[n]+.55f*dz[n]);
        float t=.72f*(p.y-anchor.y)+.076f*z-.039f*x;
        put_corner(q,i,p,i&1?low:top,1024+(int)(s*173),880-(int)(t*225));
    }
}
static void rock_course(Pt anchor,Pt l,Pt r,Pt b,Pt a,Color top,Color low,int n) {
    rock_vertices(next_quad(LIMESTONE),anchor,l,r,b,a,top,low,n);
}

// A strand starts just above the outer lip. Angle it away from
// the rock to clear the battered face without touching the path.
static void vine_mesh(T3DVertPacked *limit,Pt l,Pt r,int n,unsigned pick,float length,bool tendril) {
    float vx=dx[n],vz=dz[n];
    float x=vx*.082f,z=vz*.082f;
    Pt a=P(l.x+x,l.y+.065f,l.z+z),b=P(r.x+x,r.y+.065f,r.z+z);
    float reach=.41f+.14f*length;
    Pt c=P(b.x+vx*reach,b.y-length,b.z+vz*reach);
    Pt d=P(a.x+vx*reach,a.y-length*.94f,a.z+vz*reach);
    Color sun=pick&32?0xf8ffdf:0xd5edab;
    quad_vertices(limit?limit-2:next_quad(CLIFF_IVY),pick%19,0,26,31,a,b,c,d,sun,0x93b391);
    if(!tendril)return;
    float t=.28f+.055f*(pick&7);
    float u=a.x+(b.x-a.x)*t,v=a.z+(b.z-a.z)*t,h=a.y+(b.y-a.y)*t;
    float span=.19f+.014f*((pick>>5)&7);
    float w=span*vz,e=-span*vx;
    float end=h-1.32f*length;
    float dx0=vx*reach+.28f*vz,dz0=vz*reach-.28f*vx;
    quad_vertices(limit?limit-4:next_quad(CLIFF_IVY),pick&4?46:55,0,9,32,P(u-w,h,v-e),P(u+w,h,v+e),
        P(u+w+dx0,end,v+e+dz0),P(u-w+dx0,end,v-e+dz0),sun,0xb4ca96);
}

static void hanging_patch(Pt l,Pt r,int n,unsigned pick,float length,bool tendril) {
    vine_mesh(NULL,l,r,n,pick,length,tendril);
}

// Project each shelf onto the camera ray. The relief grid alone misses
// the overhang. Ease in at the ends so an orbit skims the rock smoothly.
static float shelf_cover(const Formation *f,const Game *g,float floor_y,float reach) {
    float cover=0;
    for(unsigned i=0;i<f->count;i++) {
        const SeaShelf *s=&f->shelves[i];
        int n=s->normal;
        // The return faces have depth. A ray going past a corner can
        // hit them even when the main face is parallel to the lens.
        float x=s->x-g->x-.43f*dx[n],z=s->z-g->z-.43f*dz[n];
        float along=x*sn+z*cs;
        float width=.25f*s->width;
        if(along<=0 || along>=reach+width+1.8f)continue;
        float lateral=fabsf(x*cs-z*sn);
        float w=width*fabsf(sn*dx[n]+cs*dz[n])+.61f;
        if(lateral>=w+.72f)continue;
        float d=along-fminf(width*.60f,.69f*fabsf(sn*dz[n]-cs*dx[n])*lateral);
        float h=ground_y(s->x,s->z)-floor_y+.25f*s->height+.28f;
        if(h<=0)continue;
        float scale=(1-ease(lateral,w*.77f,w+.72f))*(1-ease(d,reach-.33f,reach+1.61f));
        cover=fmaxf(cover,scale*atan2f(h,fmaxf(.26f,d)));
    }
    return cover;
}

// Look through a clump only when it would cover the player. Leave the
// cliff, the silhouette behind the player and every collision edge fixed.
static bool leaf_in_lens(Pt p,float radius,float height) {
    float u=p.x-eye_x,v=p.z-eye_z;
    float along=-u*sn-v*cs,up=p.y-eye_y;
    float depth=along*ct-up*st;
    if(depth < -radius || depth>cam_dist+height*st)return false;
    if(fabsf(u*cs-v*sn)>radius+.51f)return false;
    float screen=along*st+up*ct;
    return fabsf(screen)<height*ct+radius*st+.94f;
}

// Thin shards under the snow caps. A narrow bright plane runs down
// one face of each taper and the other facet catches the blue sky.
static void frost_fringe(Pt l,Pt r,int n,unsigned pick,float size) {
    for(int j=0;j<3;j++) {
        float t=.19f+j*.32f;
        float x=l.x+(r.x-l.x)*t+.077f*dx[n];
        float z=l.z+(r.z-l.z)*t+.077f*dz[n];
        float y=l.y+(r.y-l.y)*t+.04f;
        float drop=size*(.32f+.076f*((pick>>(3*j))&7));
        float w=.085f+.008f*((pick>>(5*j))&7);
        float u=w*dz[n],v=-w*dx[n];
        Pt a=P(x-u,y,z-v),b=P(x+u,y,z+v),c=P(x+.11f*dx[n],y-.02f,z+.11f*dz[n]);
        Pt d=P(x+.19f*dx[n],y-drop,z+.19f*dz[n]);
        Pt tip=P(d.x+.019f*dz[n],d.y-.05f,d.z-.019f*dx[n]);
        frost_tex(37,14,6,17,a,c,d,tip,0xf0ffff,0x8abce7);
        frost_tex(43,14,6,17,c,b,tip,d,0xb6dbfa,0x477ab3);
    }
}

// The roots dip into seams and leave some stone visible between thickets.
static void crest_thickets(const Formation *f,int tx,int tz,unsigned index) {
    const CrestRow *rows=f->rows;
    for(unsigned i=0;i<f->groups;i++) {
        int n=rows[i][2];
        float vx=dx[n],vz=dz[n];
        for(int j=0;j<rows[i][3];j++,index++) {
            float x=rows[i][0]+2*j*vz+tx,z=rows[i][1]-2*j*vx+tz;
            if(!in_view(x,7,z,10))continue;
            CrestMesh *mesh=cliff_cache && !east_source && index<COAST_CRESTS?
                cliff_cache->crest+index:NULL;
            unsigned pick=seed(x-tx,z-tz);
            float y=mesh && mesh->ready?mesh->y:ground_y(x-tx,z-tz);
            float w=1.39f+.064f*(pick&7);
            float h=(i<f->tall?1.8f:.97f)+.113f*((pick>>8)&7);
            float r=x-eye_x,t=z-eye_z;
            if(r*r+t*t>58*58)continue;
            if(leaf_in_lens(P(x,y,z),w,h+.35f))continue;
            bool vine=(pick&3)!=1 && r*r+t*t<37*37;
            bool curl=!(pick&2);
            if(mesh && mesh->ready) {
                cached_quads(TREELINE,mesh->leaves+4,2);
                if(vine)cached_quads(CLIFF_IVY,mesh->vine+4,curl?2:1);
                continue;
            }
            Pt top=P(x-vx*.31f,y+h,z-vz*.31f);
            bool ice=f->district==DIST_NAVEL;
            Color sun=ice?0xd7f9ff:(pick&8)?0xf8ffc3:0xc2ff9d;
            // Fold the sides away from a central spine.
            for(int s=-1;s<=1;s+=2) {
                float a=s*w*vz-vx*.65f,b=-s*w*vx-vz*.65f;
                Pt l=P(top.x+a,top.y-.21f,top.z+b);
                Pt m=P(x+vx*.57f,y-.46f,z+vz*.57f);
                Pt e=P(m.x+a,y-.25f,m.z+b);
                int side=s>0?16:0;
                T3DVertPacked *quad=mesh?mesh->leaves+(s<0?2:0):next_quad(ice?FROST_LINE:TREELINE);
                quad_vertices(quad,side+(ice?0:32*(int)((pick>>9)&1)),0,16,ice?32:20,
                    s<0?l:top,s<0?top:l,s<0?m:e,s<0?e:m,sun,ice?0x9fcddb:0x568259);
            }
            if(mesh)cached_quads(TREELINE,mesh->leaves+4,2);
            if(vine || (mesh && (pick&3)!=1)) {
                Pt l=P(x-vz*w+.38f*vx,y+.34f,z+vx*w+.38f*vz);
                Pt b=P(x+vz*w+.38f*vx,y+.34f,z-vx*w+.38f*vz);
                if(ice)frost_fringe(l,b,n,pick,1.29f);
                else vine_mesh(mesh?mesh->vine+4:NULL,l,b,n,pick,1.7f+.14f*(pick&7),curl);
                if(mesh && vine)cached_quads(CLIFF_IVY,mesh->vine+4,curl?2:1);
            }
            if(mesh) {
                mesh->y=y;
                mesh->ready=true;
            }
        }
    }
}

// Four columns of rock, each with three side faces and a cap. A
// persistent destination lets the isolated valley cache a complete
// shelf. Streaming districts still use the normal texture queue.
static void shelf_shape(const SeaShelf *s,unsigned i,Pt toe,float (*surface)(float,float),
                        T3DVertPacked *dst,Pt rim[5]) {
    float x=toe.x,y=toe.y,z=toe.z,w=s->width*.25f,h=s->height*.25f;
    int n=s->normal;
    Pt band[4][5];
    unsigned pick=east_source?seed(s->x,s->z):seed(x,z);
    float up=(pick&8)?1:-1;
    // Allow one end to taper into the rock. Higher buttresses run
    // from the sand to the top, others have a deep notch midway up.
    bool spur=h>3.8f || i==8 || i==4;
    bool ice=!dst && (east_source?east_source->district:field_district)==DIST_NAVEL;
    float inset=spur?.053f:.37f;
    for(int j=0;j<5;j++) {
        float a=(float[]){-1,-.64f,.06f,.51f,1}[j];
        bool end=j==0 || j==4;
        float depth=end?2.33f:j==2?-.11f:.024f*((pick>>(j*4))&7);
        float peak=1.f-.37f*fabsf(a)+up*.24f*a+.035f*((pick>>(j*3))&7);
        float joint=.24f+.13f*up*a+.018f*((pick>>(j*6))&7);
        joint=fminf(peak-.24f,joint+.024f*((pick>>10)&7));
        for(int k=0;k<4;k++) {
            float t=(float[]){-.26f,h*joint,h*(joint+(spur?.19f:.096f)),h*peak}[k];
            float l=w*(a*(1-.073f*k)+up*.068f*k);
            float d=-depth-(float[]){-.05f,inset,spur?.19f:.086f,spur?.51f:.34f}[k];
            band[k][j]=P(x+dz[n]*l+dx[n]*d,y+t,z-dx[n]*l+dz[n]*d);
            if(end) {
                Pt *p=&band[k][j];
                p->y=fminf(p->y,surface(p->x,p->z)-.18f);
            }
        }
    }
    for(int j=0;j<4;j++) {
        Color hi=(Color[]){0xead6d6,0xfff9eb,0xf1e2d1,0xcfc8d0}[j];
        if(ice)hi=(Color[]){0x96ccfa,0xdbffff,0xabd8ff,0x83adf8}[j];
        Color mid=shade(hi,spur?223:204);
        for(int k=0;k<3;k++) {
            if(ice) {
                Color bright=k==2?hi:k==1?mid:0x83b1df;
                Color dim=k==2?mid:k==1?0x77a3cc:0x6587b3;
                frost_tex(33+((pick>>j)&7),18-k*7,22,12,band[k+1][j],
                    band[k+1][j+1],band[k][j+1],band[k][j],bright,dim);
                continue;
            }
            rock_vertices(dst?dst+8*j+2*k:next_quad(LIMESTONE),toe,band[k+1][j],band[k+1][j+1],band[k][j+1],band[k][j],
                k==2?hi:spur?mid:k==1?0xb49583:0x988780,
                k==2?mid:spur?shade(hi,k==1?205:187):k==1?0x74605c:mid,n);
        }
        Pt l=band[3][j],r=band[3][j+1];
        Pt a=P(l.x-1.24f*dx[n],l.y-.58f,l.z-1.24f*dz[n]);
        Pt b=P(r.x-1.24f*dx[n],r.y-.58f,r.z-1.24f*dz[n]);
        a.y=fminf(a.y,surface(a.x,a.z)-.17f);
        b.y=fminf(b.y,surface(b.x,b.z)-.17f);
        if(ice)frost_tex(37,1,25,8,a,b,r,l,0xbcdeff,0xf8ffff);
        else rock_vertices(dst?dst+8*j+6:next_quad(LIMESTONE),toe,a,b,r,l,0xcdb493,0xf0e4b6,n);
    }
    memcpy(rim,band[3],5*sizeof(Pt));
}
static void shelf_plants(const SeaShelf *s,unsigned i,const Pt rim[5],float dist,ShelfPlants *mesh) {
    int n=s->normal;
    unsigned pick=seed(s->x,s->z);
    float h=s->height*.25f;
    if(dist>=40*40 || i==2 || i==7 || i==9)return;
    int j=(pick&1)?1:2;
    float size=.87f+.091f*(pick&7);
    if(leaf_in_lens(rim[2],size*1.55f,2.23f))return;
    if((east_source?east_source->district:field_district)==DIST_NAVEL) {
        if(dist<28*28)frost_fringe(rim[1],rim[3],n,pick,fminf(1.77f,h*.76f));
        return;
    }
    float length=fminf(h*.68f,1.32f+.153f*((pick>>3)&7));
    if(mesh) {
        // The short strand stays when the curled tip is too distant.
        // Keep it separate so both views preserve the original draw order.
        if(!mesh->ready) {
            if(i%3!=2)fern_mesh(mesh->leaves+10,rim[2],n,size,pick,true);
            vine_mesh(mesh->vines+6,rim[j],rim[j+1],n,pick,length,true);
            if(i%3)vine_mesh(mesh->vines+2,rim[3-j],rim[4-j],n,pick>>8,length*.77f,false);
            mesh->ready=true;
        }
        if(i%3!=2)cached_quads(TROPICAL,mesh->leaves+10,dist<24*24?5:2);
        bool curl=dist<26*26;
        cached_quads(CLIFF_IVY,mesh->vines+6,curl?(i%3?3:2):1);
        if(!curl && i%3)cached_quads(CLIFF_IVY,mesh->vines+2,1);
        return;
    }
    if(i%3!=2)cliff_growth(rim[2],n,size,pick,dist<24*24);
    hanging_patch(rim[j],rim[j+1],n,pick,length,dist<26*26);
    if(i%3)hanging_patch(rim[3-j],rim[4-j],n,pick>>8,length*.77f,false);
}

static float shelf_ground(float x,float z) {
    return ground_y(x-coast_dx,z-coast_dz);
}
static void cliff_formation(const Formation *f,unsigned base,unsigned crest) {
    int tx=east_source?coast_dx:0,tz=east_source?coast_dz:0;
    if(!in_view(f->x+tx,6,f->z+tz,f->radius))return;
    crest_thickets(f,tx,tz,crest);
    for(unsigned i=0;i<f->count;i++) {
        const SeaShelf *s=f->shelves+i;
        // Preserve the small distant relief markers for Fly. On foot
        // these projecting wedges are part of the continuous flank.
        if(f->district==DIST_NAVEL && (s->x==136 || s->x==196))continue;
        float x=s->x+tx,z=s->z+tz,w=s->width*.25f,h=s->height*.25f;
        float u=x-eye_x,v=z-eye_z,dist=u*u+v*v;
        if(dist>54*54)continue;
        float y=ground_y(s->x,s->z);
        if(!in_view(x,y+h*.5f,z,w+h*.59f+1.4f))continue;
        if(summit && !east_source && f->shelves==summit_shelves) {
            ShelfMesh *slot=summit->shelf+i;
            if(!slot->ready) {
                snow_begin(slot->quads,16);
                shelf_shape(s,i,P(x,y,z),ground_y,NULL,slot->rim);
                int count=snow_end(slot->quads+32);
                assert(count==16);
                slot->ready=true;
            } else snow_draw(slot->quads+32,16);
            shelf_plants(s,i,slot->rim,dist,NULL);
        } else if(cliff_cache && !east_source && base+i<COAST_SHELVES) {
            ShelfMesh *slot=cliff_cache->shelf+base+i;
            if(!slot->ready) {
                shelf_shape(s,i,P(x,y,z),ground_y,slot->quads,slot->rim);
                // next_quad grows backwards within each material chunk.
                // Store that order once, leaving Yambera's forward mesh alone.
                for(int a=0;a<8;a++) {
                    T3DVertPacked tmp[2],*l=slot->quads+2*a,*r=slot->quads+2*(15-a);
                    memcpy(tmp,l,sizeof(tmp));
                    memcpy(l,r,sizeof(tmp));
                    memcpy(r,tmp,sizeof(tmp));
                }
                slot->ready=true;
            }
            cached_quads(LIMESTONE,slot->quads+32,16);
            shelf_plants(s,i,slot->rim,dist,cliff_cache->plants+base+i);
        } else {
            Pt rim[5];
            shelf_shape(s,i,P(x,y,z),east_source?shelf_ground:ground_y,NULL,rim);
            shelf_plants(s,i,rim,dist,NULL);
        }
    }
}
// Each slab starts just inside the grade and finishes in a broken lip.
// The same continuous slope under the treads carries the walk cycle.
static void stone_flight(int x,int z,float width) {
    float low=ground_y(x,z+4),high=ground_y(x,z);
    float rx=x+.5f*width-eye_x,rz=z+2-eye_z;
    if(rx*rx+rz*rz>44*44 || !in_view(x+.5f*width,low+1,z+2,4.4f))return;
    const int steps=8;
    for(int k=0;k<steps;k++) {
        unsigned pick=seed(x+k,z);
        float rise=(high-low)/steps;
        float y=high+.022f-k*rise;
        float back=z+.5f*k-.08f,front=z+.5f*k+.50f;
        float taper=(int)(pick&7)*.022f;
        float l=x+.05f-taper,r=x+width-.05f+((pick>>4)&7)*.016f;
        Pt a=P(l-.03f,y,back),b=P(r+.05f,y,back);
        Pt c=P(r,y,front+.033f-taper*.34f),d=P(l,y,front+taper*.32f);
        Pt e=P(l-.068f,y-rise-.076f,d.z+.04f),f=P(r+.049f,e.y,c.z+.044f);
        int s=(pick>>6)&23,t=(pick>>11)&19;
        Color sun=shade(0xfff5d7,225+(pick&29));
        tex(LIMESTONE,s,t,38,8,a,b,c,d,shade(sun,174),sun);
        tex(LIMESTONE,s,t+6,38,6,d,c,f,e,shade(sun,220),shade(sun,130));
        // Close the ends where weathering has worn one side away.
        tex(LIMESTONE,s,t,7,6,a,d,e,P(l,e.y,back),sun,0x95715c);
        tex(LIMESTONE,s,t,7,6,c,b,P(r,e.y,back),f,sun,0x95715c);
    }
}

// Continue the museum's sandstone plinth down to the plaza. The only
// walkable lane is the two-unit central stair. Both newels stand on the
// solid shoulders beside it, leaving the gate and its approach clear.
static void museum_flight(void) {
    if(!in_view(89,2.6f,130,4.3f))return;
    float high=ground_y(88,128),low=ground_y(88,132);
    float rise=(high-low)*.125f;
    for(int i=0;i<8;i++) {
        float back=128+i*.5f,front=back+.5f,y=high+.025f-rise*i;
        Color edge=i&1?0xf4d9b3:0xffe8c8;
        gradient(P(88,y,back),P(90,y,back),P(90,y,front),P(88,y,front),0xb38e76,edge);
        gradient(P(88,y,front),P(90,y,front),P(90,y-rise,front),P(88,y-rise,front),
                 0xd8af8c,0x916450);
        wall(88,y-.065f,front+.016f,2,.07f,edge);
    }
    for(int i=0;i<2;i++) {
        float x=i?90:87.64f,r=x+.36f;
        Pt a=P(x,high+.46f,128),b=P(r,high+.46f,128);
        Pt c=P(r,low+.46f,132),d=P(x,low+.46f,132);
        gradient(a,b,c,d,0xffedce,0xf2cd9e);
        gradient(a,d,P(x,low-.06f,132),P(x,high-.06f,128),0xeac49f,0xa1705b);
        gradient(c,b,P(r,high-.06f,128),P(r,low-.06f,132),0xeac49f,0xa1705b);
        box(x-.028f,low-.1f,131.6f,.416f,.89f,.42f,0xdba880);
        box(x-.076f,low+.79f,131.55f,.512f,.13f,.52f,0xffebc8);
        box(x+.042f,low+.92f,131.67f,.276f,.08f,.28f,0x8f6c41);
        gem(x+.18f,low+1,131.81f,.178f,.186f,.178f,0xffbb42);
    }
}

static void coastal_cliffs(void) {
    if(field_district==DIST_TANGELO) {
        stone_flight(88,24,2);
        stone_flight(84,40,2);
        stone_flight(80,88,2);
    } else if(field_district==DIST_MORO)museum_flight();
    unsigned base=0,crest=0;
    for(unsigned i=0;i<sizeof(formations)/sizeof(*formations);i++) {
        const Formation *f=formations+i;
        if(f->district!=field_district)continue;
        if(!base && land_room==WIDE_SLOTS && field_district!=DIST_NAVEL &&
           (!cliff_cache || cliff_district!=field_district)) {
            summit=NULL;
            cliff_cache=&geometry->field.cliffs;
            cliff_district=field_district;
            for(unsigned j=0;j<COAST_SHELVES;j++) {
                cliff_cache->shelf[j].ready=false;
                cliff_cache->plants[j].ready=false;
            }
            for(unsigned j=0;j<COAST_CRESTS;j++)cliff_cache->crest[j].ready=false;
        }
        cliff_formation(f,base,crest);
        base+=f->count;
        for(int k=0;k<f->groups;k++)crest+=f->rows[k][3];
    }
    if(long_view() && east_detail && east_in_range(east_detail) && overworld_ground(true)) {
        east_source=east_detail;
        coast_dx=east_dx(field_district,east_detail);
        coast_dz=east_dz(field_district,east_detail);
        east_terraces(east_detail);
        for(unsigned i=0;i<sizeof(formations)/sizeof(*formations);i++)
            if(formations[i].district==east_detail->district)cliff_formation(&formations[i],0,0);
        east_source=NULL;
        overworld_ground(false);
    }
}
#pragma GCC pop_options
