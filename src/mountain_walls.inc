// The climbing lanes and the flat benches on either side are shared by
// the walking and flying maps. Build the exposed south faces between
// those edges. A broken return at either end sinks into the same grade.
#pragma GCC push_options
#pragma GCC optimize ("Os")
typedef struct {
    uint8_t left,right,toe,run;
} MountainFace;

static const MountainFace navel_faces[]={
    // The upper flight, then the two long traverses. Keep the cable,
    // handholds, stairs and the entrances free over their full width.
    {153,161,80,2},{161,168,80,2},{170,175,80,2},{176,186,80,2},
    {144,151,84,2},{151,156,84,2},{158,167,84,2},{168,175,84,2},{175,183,84,2},
    {143,152,88,2},{154,159,88,2},{159,164,88,2},{166,174,88,2},{174,181,88,2},
    {138,140,92,2},{142,149,92,2},{158,165,92,2},{166,171,92,2},{174,177,92,2},
    {149,152,96,2},{154,158,96,2},
    // Twin flights on the far side of the summit.
    {180,184,120,2},{186,191,120,2},{177,184,124,2},{186,193,124,2},
};
// The footpaths on the two outer flanks run north/south. These use
// distance along Z for the span and X for the toe. On the east side
// the crown rises unevenly to meet the line of trees above the path.
static const MountainFace west_flank[]={
    {63,72,136,2},{72,81,136,2},{81,90,136,2},
};
static const MountainFace east_flank[]={
    {68,73,196,2},{73,82,196,2},{82,90,196,2},{90,99,196,2},
    {99,108,196,2},{108,116,196,2},{116,123,196,2},
};
enum {
    WEST_FACE=sizeof(navel_faces)/sizeof(*navel_faces),
    EAST_FACE=WEST_FACE+sizeof(west_flank)/sizeof(*west_flank)
};
_Static_assert(EAST_FACE+sizeof(east_flank)/sizeof(*east_flank)==SNOW_FACES,"Navel faces");
static const MountainFace fukuhara_faces[]={
    {159,165,100,2},{168,171,100,6},{175,180,100,6},
    {162,168,88,4},{170,175,88,4},{175,181,88,4},
    {118,124,92,3},{117,120,94,2},{122,125,94,2},
};
static const MountainFace east_faces[]={
    {45,53,120,2},{45,48,122,2},{50,55,122,2},
};

// A narrow skirt of needles is visible below each tier of snow. Plant
// these young firs on the new projecting stone, clear of the upper path.
static void mountain_fir(Pt root,unsigned h,float k) {
    if(leaf_in_lens(root,k,2.7f*k))return;
    float x=root.x,y=root.y-.09f,z=root.z;
    float r=.087f*k;
    tex(FIR_LINE,56,1,8,24,P(x-r,y+.69f*k,z),P(x+r,y+.69f*k,z),
        P(x+r,y,z),P(x-r,y,z),0xffffff,0x697982);
    for(int i=0;i<3;i++) {
        float w=(.78f-.158f*i)*k,lo=y+(.36f+.463f*i)*k;
        float lean=((int)(h&7)-3)*.026f;
        Pt tip=P(x+lean*(1+i),y+(1.64f+.463f*i)*k,z-.12f);
        Pt last=P(x,lo,z);
        for(int j=0;j<=4;j++) {
            int n=(2*j+i)&7;
            Pt p=P(x+w*dx[n],lo+.053f*((h>>(2*n))&3),z+w*dz[n]);
            if(j) {
                T3DVertPacked *q=next_quad(FIR_LINE);
                Color c=shade(0xedffff,(unsigned[]){244,201,218,255}[j-1]);
                put_corner(q,0,tip,0xffffff,44*32,32);
                put_corner(q,1,p,c,54*32,27*32);
                put_corner(q,2,tip,0xffffff,44*32,32);
                put_corner(q,3,last,c,33*32,27*32);
            }
            last=p;
        }
    }
}

// Use matching vertices on both sides of every flute. The short back
// cut under the lip stays dark, even at noon. Broad planes of ice catch
// the light at differing angles on either side of that cut.
static void mountain_panel(Pt anchor,Pt a,Pt b,Pt c,Pt d,Color hi,Color lo,
                           bool ice,int row,unsigned bits) {
    if(ice) {
        int v=row==0?0:row==1?5:9;
        frost_tex(33+(bits&7),v,22,row==0?6:row==1?5:22,a,b,c,d,hi,lo);
    } else {
        if(field_district==DIST_FUKUHARA_PAST) {
            hi=color_mix(hi,0x91a34e,91);lo=color_mix(lo,0x394535,82);
        }
        rock_course(anchor,a,b,c,d,hi,lo,2);
    }
}

// Side is -1 on the west flank, +1 on the east and 0 facing south.
// Work in the plane of the cliff until the vertices are ready to draw.
static void mountain_face(const MountainFace *f,bool ice,int side,int index) {
    int length=f->right-f->left;
    float z=f->toe,run=f->run,cx=(f->left+f->right)*.5f;
    float u=cx-(side?eye_z:eye_x),v=z-(side?eye_x:eye_z),d2=u*u+v*v;
    // From above, only the rim and the little trees break the skyline.
    // Cull anything hidden by the back of the grade before it can cross
    // a climber between this landing and the next.
    bool front=side ? -side*v>=.2f : -v>=.2f;
    float offset=side?side*(game->x-z):game->z-z;
    if(d2>34*34 || (!front && offset>=-run-.3f))return;
    float low=side?ground_y(z,cx):ground_y(cx,z);
    float high=side?ground_y(z-side*run,cx):ground_y(cx,z-run);
    float radius=.51f*sqrtf(length*length+run*run+(high-low)*(high-low))+.79f;
    if(!in_view(side?z-side*.5f*run:cx,(high+low)*.5f,side?cx:z-.5f*run,radius))return;
    Pt anchor=P(side?z:cx,low,side?cx:z);
    unsigned key=seed(f->left,f->toe);
    bool near=front && d2<12*12+(int)(key&31);
    int steps=length>8?6:4;
    Pt tree={0},p[6];
    SnowFace *cache=ice && summit?summit->face+index:NULL;
    int level=near?0:front?1:2;
    T3DVertPacked *end=NULL;
    if(cache) {
        T3DVertPacked *first=near?cache->close:front?cache->front:cache->back;
        int capacity=near?36:front?9:6;
        end=first+2*capacity;
        if(cache->count[level]) {
            snow_draw(end,cache->count[level]);
            tree=cache->root;
            goto trees;
        }
        snow_begin(first,capacity);
    }
    for(int i=0;i<=steps;i+=near?1:2) {
        bool end=i==0 || i==steps;
        unsigned h=seed(f->left+13*i,f->toe+5*i);
        float shift=end?0:((int)(h&15)-7)*.022f;
        float x=f->left+length*((float)i/steps)+shift;
        float y=side?ground_y(z,x):ground_y(x,z);
        float top=side?ground_y(z-side*run,x):ground_y(x,z-run);
        float rise=fmaxf(.42f,top-y);
        float joint=.17f+.016f*((h>>4)&15);
        float face=.28f+.032f*((h>>8)&15);
        if(run>4)face*=.53f;
        if(!ice && z==100 && run==2)face*=.77f;
        if(length<=2)face*=.73f;
        float ridge=.125f+.033f*((h>>14)&7);
        float over=.08f+.013f*((h>>17)&15);
        float tilt=((int)((h>>21)&15)-7)*(length<=2?.009f:.027f);
        float rim=z-run*(1-face*.79f);
        float knee=z-run*joint*(1-face*.69f);
        float peak=top+.029f+.038f*((h>>25)&7)-((h&0x6000)?0:.28f);
        Pt q[]={
            P(x,y-.12f,z+.061f),
            P(x-tilt,y+rise*joint,knee),
            P(x+tilt,peak-ridge-.235f,rim-.084f),
            P(x+tilt,peak-ridge,rim+over),
            P(x+tilt*.65f,peak,rim+.07f),
            P(x,top-.08f,z-run-.072f)
        };
        if(end)for(int k=0;k<5;k++) {
            float t=(q[k].y-y)/rise;
            q[k].z=z-run*fminf(1,fmaxf(0,t))-.27f;
            q[k].y-=.24f;
        }
        if(side)for(int k=0;k<6;k++)q[k]=P(z+side*(q[k].z-z),q[k].y,q[k].x);
        if(i) {
            float ux=q[3].x-p[3].x,uz=q[3].z-p[3].z;
            float slope=side?-side*ux/uz:uz/ux;
            unsigned sun=213+(int)fmaxf(-49,fminf(42,slope*91));
            Color wall=shade(ice?0xc5edff:0xffeac9,sun);
            Color toe=shade(ice?0x6c96bf:0xac806d,sun);
            Color shadow=ice?0x3e638e:0x654746;
            Color lip=ice?0xf8ffff:0xf8dca8;
            Color rim_ink=ice?0xa8d6f9:0xbca587;
            int bottom=near?1:0;
            Pt a=p[bottom],b=q[bottom];
            if(near) {
                mountain_panel(anchor,a,b,q[0],p[0],wall,toe,ice,2,h);
                if(!ice && (run>=4 || high-low>4)) {
                    // A second joint, tipped out of the sand, breaks the
                    // taller faces below the wooded Fukuhara saddle.
                    a.y+=.18f;b.y+=.18f;a.z-=.48f;b.z-=.48f;
                    rock_course(anchor,a,b,q[1],p[1],0x9d795e,lip,2);
                }
            }
            if(front)mountain_panel(anchor,p[2],q[2],b,a,wall,
                           near?shade(wall,ice?212:158):toe,ice,2,h>>5);
            if(near)mountain_panel(anchor,p[3],q[3],q[2],p[2],shadow,toe,ice,2,h>>10);
            int edge=near?3:2;
            mountain_panel(anchor,p[4],q[4],q[edge],p[edge],lip,rim_ink,ice,1,h>>15);
            mountain_panel(anchor,p[5],q[5],q[4],p[4],rim_ink,lip,ice,0,h>>18);
            if(!end && i==2) {
                if(ice) {
                    if(near && (key&6)!=4)frost_fringe(p[3],q[3],2-2*side,key,1.16f);
                    tree=q[4];
                } else if(near && !leaf_in_lens(q[4],1.16f,1.8f)) {
                    if(key&2)cliff_growth(q[4],2,.83f,h,true);
                    hanging_patch(p[3],q[3],2,h,1.63f,true);
                }
            }
        }
        memcpy(p,q,sizeof(p));
    }
    if(cache) {
        cache->count[level]=snow_end(end);
        cache->root=tree;
    }
trees:
    // The anchor at column two is shared by all three levels. Its
    // tree still turns to face the camera and recedes from the lens.
    if(ice && !side && (((key&3)==1 && z!=96 && z!=80) || f->left==159 || f->left==142)) {
        unsigned h=seed(f->left+26,f->toe+10);
        float k=.83f+.048f*((h>>8)&7);
        if(d2<14*14)mountain_fir(tree,h,k);
        else if(!leaf_in_lens(tree,k,2.7f*k))
            fir_silhouette(tree.x,tree.y,tree.z,k*.43f,h&1);
    }
}

// The low shoulder fans into the landing. Its broken outer edge lies
// within the last blocked square, short of both the stair and the path.
static void mountain_shoulder(Pt gate,int side,unsigned h) {
    static const float profile[][3]={
        {1.17f,-.23f,-.48f},{1.69f,.51f,.21f},{2.24f,1.12f,.32f},
        {2.86f,.79f,.33f},{3.74f,-.18f,-.17f}
    };
    Pt p[4];
    float height=.82f+.041f*(h&7);
    for(int j=0;j<5;j++) {
        float x=gate.x+side*profile[j][0],y=gate.y+profile[j][1]*height;
        float z=gate.z+profile[j][2]+.019f*((h>>(j*3))&7);
        Pt q[]={P(x,gate.y-.26f,z),P(x-side*.034f,y-.23f,z-.06f),
                P(x-side*.14f,y,z-.23f),P(x-side*.17f,y-.34f,gate.z-.84f)};
        if(j) {
            int sun=(side>0)==(j<=2)?243:194;
            Color rock=shade(0xeab894,sun);
            rock_course(gate,p[1],q[1],q[0],p[0],rock,shade(rock,154),2);
            rock_course(gate,p[2],q[2],q[1],p[1],0xffdfab,rock,2);
            rock_course(gate,p[3],q[3],q[2],p[2],0xd4b98e,0xffdfab,2);
            if(j==2 && ((h&4) || gate.x==173) && !leaf_in_lens(q[2],.74f,.92f))
                cliff_growth(q[2],2,.67f,h,true);
        }
        memcpy(p,q,sizeof(p));
    }
}

// The hewn doorway stands in a wider recess. Five rings run from the
// dark jambs to a jagged border that turns back into the mountainside.
// The lip over each opening clears the two-unit passage and the next
// walking surface directly above it.
static void mountain_recess(int x,int z,bool ice) {
    float u=x-eye_x,v=z-eye_z;
    if(u*u+v*v>39*39 || eye_z<z+.2f)return;
    // Once inside the doorway only the original inner jamb is visible
    // from a side angle. Leave a clear view through the passage.
    if(game->z<z-.3f && game->z>z-1 && fabsf(game->x-x)<1) {
        float t=(z-.21f-game->z)/(eye_z-game->z);
        if(fabsf(game->x-x+t*(eye_x-game->x))>.74f)return;
    }
    float y=ground_y(x,z);
    if(!in_view(x,y+1.64f,z,4.77f))return;
    static const int16_t section[][4]={
        {-116,-16,-306,-25},{-111,105,-239,97},{-102,190,-212,243},
        {-54,240,-104,291},{29,246,61,300},{98,196,176,263},
        {111,119,221,151},{119,-15,307,-19}
    };
    Pt anchor=P(x,y,z),p[5];
    unsigned key=seed(x,z);
    for(unsigned i=0;i<8;i++) {
        unsigned h=seed(x+i+24,z);
        float a=section[i][0]*.01f,b=section[i][1]*.01f;
        float r=section[i][2]*.01f,t=section[i][3]*.01f;
        float depth=.009f*((h>>8)&15),lift=.012f*((h>>12)&15);
        if(!ice && t>0)t*=1.24f;
        float end=z-(ice?1.24f:3.22f);
        Pt q[]={
            P(x+a,y+b,z-.78f),
            P(x+a,y+b,z-.58f+depth),
            P(x+.79f*a+.21f*r,y+.79f*b+.21f*t,z-.46f+depth),
            P(x+r,y+t+lift,z-.63f+depth),
            P(x+r*.89f,y+t-.61f,end),
        };
        if(i) {
            Color dark=ice?0x24375d:0x4c3040;
            Color lip=ice?0xc9f4ff:0xf7d49b;
            Color light=ice?0xa8d6ff:0xe0bc93;
            Color face=shade(light,183+(h&63));
            bool roof=i>=3 && i<=5;
            mountain_panel(anchor,p[0],q[0],q[1],p[1],dark,shade(face,140),ice,2,h);
            mountain_panel(anchor,p[1],q[1],q[2],p[2],face,lip,ice,1,h>>6);
            mountain_panel(anchor,p[2],q[2],q[3],p[3],face,roof?lip:light,ice,2,h>>10);
            mountain_panel(anchor,p[4],q[4],q[3],p[3],face,
                           roof && ice?0xffffff:lip,ice,roof?0:2,h>>17);
            if((i==3 || i==5) && !leaf_in_lens(q[3],1.5f,1.9f)) {
                if(ice)frost_fringe(p[3],q[3],2,h,.88f);
                else {
                    hanging_patch(p[3],q[3],2,h,1.48f,false);
                    cliff_growth(i==3?p[3]:q[3],2,.64f,key,true);
                }
            }
        }
        memcpy(p,q,sizeof(p));
    }
    if(!ice && u*u+v*v<18*18) {
        mountain_shoulder(anchor,-1,key);
        mountain_shoulder(anchor,1,key>>8);
    }
}

static void mountain_walls(void) {
    const MountainFace *faces;
    unsigned count;
    bool ice=field_district==DIST_NAVEL;
    if(ice) {
        if(eye_x<93)return;
        faces=navel_faces;count=sizeof(navel_faces)/sizeof(*faces);
        if(eye_x<164)for(unsigned i=0;i<sizeof(west_flank)/sizeof(*west_flank);i++)
            mountain_face(west_flank+i,true,-1,WEST_FACE+i);
        if(eye_x>168)for(unsigned i=0;i<sizeof(east_flank)/sizeof(*east_flank);i++)
            mountain_face(east_flank+i,true,1,EAST_FACE+i);
        mountain_recess(153,95,true);
        mountain_recess(165,87,true);
    } else if(field_district==DIST_FUKUHARA) {
        if(eye_x<72)return;
        faces=fukuhara_faces;count=sizeof(fukuhara_faces)/sizeof(*faces);
        // The cliff ends in a second, lower shelf beside the handholds.
        static const SeaShelf toe={162,101,2,8,9};
        if(eye_z>100 && in_view(162,2,101,3.6f)) {
            Pt root=P(162,ground_y(162,101),101),rim[5];
            if(!leaf_in_lens(root,1.98f,2.4f)) {
                shelf_shape(&toe,0,root,ground_y,NULL,rim);
                cliff_growth(rim[2],2,.86f,seed(162,101),true);
                hanging_patch(rim[1],rim[2],2,seed(162,100),1.27f,true);
            }
        }
        mountain_recess(173,99,false);
        mountain_recess(169,87,false);
        mountain_recess(121,95,false);
    } else if(field_district==DIST_KINNOW) {
        if(eye_x>99)return;
        faces=east_faces;count=sizeof(east_faces)/sizeof(*faces);
        mountain_recess(49,123,false);
    } else if(field_district==DIST_FUKUHARA_PAST && game->area==FUKUHARA_PAST) {
        // The same stone in the time-slip clearing, overgrown up to the
        // threshold. The second chamber has no exterior walls.
        static const MountainFace clearing[]={{41,48,60,4},{50,58,60,4},{58,63,60,4}};
        faces=clearing;count=sizeof(clearing)/sizeof(*faces);
        mountain_recess(49,59,false);
    } else return;
    for(unsigned i=0;i<count;i++)mountain_face(faces+i,ice,0,i);
}
#pragma GCC pop_options
