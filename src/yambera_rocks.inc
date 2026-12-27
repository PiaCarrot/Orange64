// The narrow switchbacks on the north bank are a single GBC square
// wide. Use the gameplay triangles at each landing and on each tread.
// The same limestone as Sunburst wraps around the sides and the brow.
static Pt yam_crag_vertex(int x,int z) {
    float u=2*x,v=2*z,h=yam_height(u,v);
    // Break the skyline only beyond the path and its retaining walls.
    // Leave the joints with the larger ground quads exactly in place.
    if(z<15 && x>24 && h>12.7f) {
        unsigned s=yam_hash(x,z);
        u+=((int)(s&15)-7)*.055f;
        v+=((int)((s>>6)&15)-7)*.063f;
    }
    return P(u,h,v);
}

static void yam_stone(Pt a,Pt b,Pt c,Pt d,bool tread) {
    float h=(a.y+b.y+c.y+d.y)*.25f;
    float east=(a.y+d.y-b.y-c.y)*.5f,south=(a.y+b.y-c.y-d.y)*.5f;
    bool face=fabsf(east)+fabsf(south)>2.7f;
    int sun=(int)(207.f+(south*3.5f-east*7.f)/fmaxf(1,.5f*fabsf(east)+.23f*fabsf(south)));
    Color stone=tread?0xfff9ea:shade(face?0xf5e5d4:0xd8d3aa,sun);
    Pt corners[]={b,c,a,d};
    T3DVertPacked *v=yam_vertices(YAM_PAGES);
    for(int k=0;k<4;k++) {
        Pt p=corners[k];
        float u=p.x-60.f,w=p.z-60.f;
        float s=face && fabsf(east)>fabsf(south)?w+.22f*u:u+.22f*w;
        float t=face?.09f*w-.77f*p.y:w*.93f-.18f*p.y;
        int lum=tread?(k&1?255:230):(int)fmaxf(118,fminf(255,225+(p.y-h)*14.f));
        put_corner(v,k,p,shade(stone,lum),(int)(s*200),(int)(t*240));
    }
}

static void yam_crag(int x,int z) {
    Pt a=yam_crag_vertex(x,z),b=yam_crag_vertex(x+1,z);
    Pt c=yam_crag_vertex(x+1,z+1),d=yam_crag_vertex(x,z+1);
    yam_stone(a,b,c,d,yam_trail(x,z));
}

// Small chipped lips project from the cliff. The six alternating
// handholds mark the climb even before the action prompt appears.
static void yam_lip(float x,float z,float w,float reach,bool hold,unsigned pick) {
    float h=yam_height(x,z),depth=hold?.24f:.54f;
    Pt a=P(x-w,h-.09f,z-.23f),b=P(x+w,h+.03f,z-.23f);
    Pt c=P(x+w*.62f,h-.025f,z+reach*.79f),d=P(x-w*.68f,h+.02f,z+reach);
    Pt e=P(c.x-.07f,c.y-depth,c.z-.08f),f=P(d.x+.11f,d.y-depth*1.2f,d.z-.04f);
    rock_course(a,a,b,c,d,0xfff3d3,hold?0xfff4cf:0xffdaac,2);
    rock_course(a,d,c,e,f,hold?0xd5ad8b:0xba8b71,0x83685a,2);
    rock_course(a,a,d,f,a,0xcdb799,0x776258,4);
    rock_course(a,c,b,b,e,0xd5a385,0x776258,0);
    rock_course(a,e,f,a,b,0x816353,0x755d51,2);
    if(!hold && (pick&1))hanging_patch(d,c,2,pick,.81f+.15f*(pick&7),true);
}
static void yam_bake_spurs(void) {
    for(unsigned i=0;i<YAM_SPURS;i++) {
        const SeaShelf *s=yam_spurs+i;
        float x=s->x,z=s->z,y=yam_height(x,z),h=s->height*.25f;
        yam_cluster(x,y+h*.5f,z,s->width*.25f+h*.59f+1.4f);
        T3DVertPacked *first=yam_vertices(YAM_PAGES);
        for(int j=1;j<16;j++)yam_vertices(YAM_PAGES);
        shelf_shape(s,i,P(x,y,z),yam_height,first,yam_geo->rim[i]);
    }
}
static void yam_mountains(void) {
    // The southernmost sprig is at z=30, with a 59-unit draw range.
    if(eye_z>96 || !air_visible(80,8,16,47,76))return;
    for(unsigned i=0;i<YAM_SPURS;i++) {
        Pt *rim=yam_geo->rim[i];
        Pt t=rim[2];
        if(air_visible(t.x,t.y,t.z,3.86f,40))
            shelf_plants(yam_spurs+i,i,rim,yam_sq(t.x-eye_x,t.z-eye_z),NULL);
    }
    if(air_visible(65,6,11,4.8f,42)) {
        for(int i=0;i<6;i++)
            yam_lip(65+(i&1?.38f:-.38f),11.79f-i*.313f,.406f,.29f,true,i);
    }
    static const uint8_t shelves[][2]={
        {59,10},{62,10},{68,10},{71,10},{77,14},{80,14},{83,14},{87,14},
        {93,18},{96,18},{99,18},{105,22},{107,30}
    };
    for(unsigned i=0;i<sizeof(shelves)/sizeof(*shelves);i++) {
        float x=shelves[i][0],z=shelves[i][1],h=yam_height(x,z);
        if(!air_visible(x,h,z,4,43))continue;
        unsigned pick=yam_hash(x,z);
        float s=.89f+.083f*(pick&7);
        yam_lip(x,z,s,.27f+.05f*((pick>>3)&3),false,pick);
        if((pick&6)==2)cliff_growth(P(x+.21f,h-.17f,z+.16f),2,.66f,pick,true);
    }
    static const uint8_t clumps[][2]={
        {50,8},{57,7},{62,6},{70,5},{72,6},{79,10},{83,10},{88,8},
        {95,13},{98,11},{104,13},{106,14},{109,18},{110,23},{112,25},{114,30}
    };
    for(unsigned i=0;i<sizeof(clumps)/sizeof(*clumps);i++) {
        float x=clumps[i][0],z=clumps[i][1];
        float h=yam_height(x,z);
        if(!air_visible(x,h+1,z,3.9f,59) ||
           leaf_in_lens(P(x,h,z),2.45f,2.4f))continue;
        unsigned pick=yam_hash(x,z);
        float size=1.52f+.11f*((pick>>3)&7);
        cliff_growth(P(x,h-.15f,z),2,size,pick,yam_sq(x-eye_x,z-eye_z)<23*23);
    }
}
