// Sculpted sectors in the eastern districts. Use a larger clip radius
// at high rims, where a vertex sampled on the water side can be well
// below the top-most part of the same eight-unit mesh.
static inline bool eastern_ridge(int x,int z) {
    switch(field_district) {
        case DIST_FUKUHARA:return x>=104 || (x>=24 && x<56 && z>=96 && z<136);
        case DIST_KINNOW:return x<88 && z>=96;
        case DIST_ROUTE57:return z<88;
        case DIST_GRAPEFRUITS:return true;
        case DIST_NAVEL:return x>=120;
        case DIST_MORO:return z<80 || (x<112 && z>=112 && z<144);
        case DIST_FUKUHARA_PAST:return true;
        default:return false;
    }
}

// The cliff is already cut from the ground on these cells. Preserve
// free-standing boulders, gate fittings and the separate cave walls.
static bool eastern_wall(int x,int z) {
    int b=block_at(x,z);
    switch(field_district) {
        case DIST_FUKUHARA:
            return b!=0x61;
        case DIST_KINNOW:
            return x<90 && b!=0x61;
        case DIST_ROUTE57:
            return false;
        case DIST_GRAPEFRUITS:
            return b!=0x61 && b!=0x40 && b!=0x8c && b!=0x8e;
        case DIST_NAVEL:
            return x>=128 && ((b>=0x54 && b<=0x5e) || b==0x67 ||
                 (b>=0x70 && b<=0x77) || b==0xc0 || b==0xce || b==0xcf ||
                 (b>=0xd0 && b<=0xd7) || b==0xba || b==0xbb || b==0xbf);
        case DIST_MORO:
            return (z<72 && b!=0x61) || (z==128 && x>=68 && x<100) ||
                (z==130 && x>=84 && x<94);
        case DIST_FUKUHARA_PAST:
            return x<76 && z<80;
        default:return false;
    }
}

static inline bool eastern_grip(int x,int z) {
    if(field_district==DIST_FUKUHARA)return x==166 && z>=94 && z<=98;
    return field_district==DIST_NAVEL &&
           ((z==90 && (x==140 || x==172)) || (x==152 && z==86) || (x==156 && z==82));
}

// Two-pace stairways in the source maps. The low edge faces south.
// These tests refer to the metatile and quadrant, not the camera direction.
static bool terrace_stair(int x,int z) {
    if(!(z&2))return false;
    int b=block_at(x,z);
    if(field_district==DIST_CRYSTAL)
        return x&2?b==0x5c:b==0x0f || b==0x13 || b==0x5b;
    if(field_district==DIST_FUKUHARA)return x==34 && z==122;
    if(field_district==DIST_FUKUHARA_CAVE)return !(x&2) && b==0x92;
    if(field_district>=DIST_KINNOW && field_district<=DIST_MORO)
        return !(x&2) && (b==0x67 || b==0x6b);
    return field_district==DIST_PINKAN && x>=124 && !(x&2) && (b==0x67 || b==0x6b);
}

static bool vault_rim(int x,int z) {
    return field_district==DIST_CRYSTAL &&
           (((x==170 || x==180) && z>=166 && z<180) ||
            ((x==174 || x==176) && z==166));
}

// A wall between two levels is the exposed side of the higher floor.
// Cover its slope with a chipped cap. Keep full columns at tunnel walls.
static bool terrace_bank(int x,int z) {
    if(vault_rim(x,z))return true;
    if(field_district==DIST_CRYSTAL) {
        if(z<36 && x>=144)return false; // upper waterfall basin
        int b=block_at(x,z);
        // The repeated border and the two blocked quadrants behind the
        // B1F ladder (46) drop into unused terrain. Keep them solid so
        // the landing has a continuous back wall for the ladder braces.
        if(b==255 || b==0x46 || b==0x4b || b==0x4c || b==0x4d || b==0x50 || b==0x51)return false;
    } else if(field_district!=DIST_PINKAN || x<124)return false;
    float a=ground_corner(x,z,0),b=ground_corner(x,z,1);
    float c=ground_corner(x,z,2),d=ground_corner(x,z,3);
    float lo=fminf(fminf(a,b),fminf(c,d)),hi=fmaxf(fmaxf(a,b),fmaxf(c,d));
    return hi-lo>.88f;
}

static void terrace_steps(int x,int z) {
    float top=ground_corner(x,z,0),bottom=ground_corner(x,z,2);
    if(top-bottom<.6f)return;
    bool cave=field_district==DIST_CRYSTAL || field_district==DIST_FUKUHARA_CAVE;
    bool snow=field_district==DIST_NAVEL && x>=shores[NAVEL].x;
    bool icy=snow || (cave && z>=156 && x>=164);
    Color tread=snow?0xffffff:icy?0xa7dcf3:cave?0xf3c69a:0xf1dec0;
    Color edge=snow?0xa5d4ef:icy?0x426b99:cave?0x8f666c:0x866658;
    int steps=top-bottom>4?12:top-bottom>2?8:6;
    for(int k=0;k<steps;k++) {
        float back=z+2.f*k/steps,front=z+2.f*(k+1)/steps;
        float y=top-(top-bottom)*k/steps+.013f;
        float foot=y-(top-bottom)/steps;
        Color c=shade(tread,(k&1)?236:254);
        tex(14,(k&1)*12,3,32,6,P(x,y,back),P(x+2,y,back),P(x+2,y,front),P(x,y,front),
            shade(c,snow?227:191),c);
        tex(14,0,14,32,7,P(x,y,front),P(x+2,y,front),P(x+2,foot,front),P(x,foot,front),
            edge,shade(edge,148));
        if(cave) {
            // Close both ends down to the original ramp. The two diagonal
            // edges of each tread lie on that ramp, including at the turn
            // into the treasury where a stair has a vertical side face.
            for(int j=0;j<2;j++) {
                float u=x+j*2;
                tex(14,9,8,7,9,P(u,y,back),P(u,y,front),P(u,foot,front),
                    P(u,y-.027f,back),shade(tread,176),shade(edge,171));
            }
        }
        if(snow) {
            // A lip of powder over the dark, vertical ice. Keep the
            // walking height and all stair landings perfectly unchanged.
            float depth=.052f+.009f*(seed(x+k,z)&3);
            tex(14,12,1,32,5,P(x,y+.006f,front),P(x+2,y+.006f,front),
                P(x+2,y-depth,front+.028f),P(x,y-depth,front+.028f),0xffffff,0xd2f6ff);
        }
    }
    if(snow)for(int side=0;side<2;side++) {
        float l=x-.22f+side*2.12f,r=l+.32f;
        float rise=(top-bottom)/steps+.078f;
        Pt a=P(l,top+rise,z),b=P(r,top+rise,z);
        Pt c=P(r,bottom+rise,z+2),d=P(l,bottom+rise,z+2);
        tex(14,14,1,16,7,a,b,c,d,0xe3f6ff,0xffffff);
        tex(14,9,8,20,16,d,c,P(r,bottom,z+2),P(l,bottom,z+2),0xb8def5,0x7091bf);
        tex(14,8,8,24,14,a,d,P(l,bottom-.11f,z+2),P(l,top-.11f,z),0xaed5f3,0x637ea5);
        tex(14,8,8,24,14,c,b,P(r,top-.11f,z),P(r,bottom-.11f,z+2),0xaed5f3,0x637ea5);
    }
}

// The side-wall squares of the treasury belong to the rock face, not
// the upper floor. Shape the recess into the pit. Index its profile by
// the shared endpoint so two cached strips always meet at the same seam.
static void vault_profile(Pt *p,int x,int z,float top,float foot) {
    if(top==foot) {
        // At the high end of a stair the side face tapers to one vertex.
        for(int i=0;i<6;i++)p[i]=P(x,top,z);
        return;
    }
    unsigned s=seed(x,z);
    float dx=x==170?1:x==182?-1:0;
    float dz=z==180?-1:z==168?1:0;
    if(z==168 && x!=170 && x!=182)dz=0; // keep stair treads clear
    // Each blocked side square is two units wide. Terminate the talus
    // exactly on the collision line so there's no apparent path between
    // the outermost boulder and the wall. Keep the front lip shallow
    // where the two pickups rest against it.
    if(dx!=0) {
        float shoulder=.43f+.012f*(s&31);
        float flank=1.23f+.018f*((s>>5)&15);
        float h=.55f+.022f*((s>>12)&15);
        p[0]=P(x,top,z);
        p[1]=P(x+dx*shoulder,top-.086f,z+dz*.044f);
        p[2]=P(x+dx*(shoulder+.36f),top-.48f,z+dz*.116f);
        p[3]=P(x+dx*flank,foot+h+.48f,z+dz*.045f);
        p[4]=P(x+dx*1.931f,foot+h,z+dz*.097f);
        p[5]=P(x+dx*2.f,foot-.045f,z+dz*.17f);
        return;
    }
    float width=.42f+.015f*(s&31);
    float toe=.17f,edge=.045f;
    float drop=top-foot;
    float split=.36f+.012f*((s>>5)&15);
    p[0]=P(x,top,z);
    p[1]=P(x+dx*edge,top-.033f-.08f*width,z+dz*edge);
    p[2]=P(x+dx*edge*1.3f,top-drop*.15f,z+dz*edge*1.3f);
    p[3]=P(x+dx*edge*.93f,top-drop*split,z+dz*edge*.93f);
    p[4]=P(x+dx*toe*.58f,foot+drop*.18f,z+dz*toe*.58f);
    p[5]=P(x+dx*toe,foot-.045f,z+dz*toe);
}

static void vault_face(int x,int z,int u,int v,float h,float k,float l,float m) {
    Pt a[6],b[6];
    vault_profile(a,x,z,h,l);
    vault_profile(b,u,v,k,m);
    static const Color strata[]={0x82c3d9,0x72adca,0x356598,0x5186ae,0x325c82,0x182e52};
    static const int line[]={0,3,9,17,26,31};
    unsigned s=seed(x,z),light=225+(s&31);
    for(int q=0;q<5;q++) {
        Color hi=shade(strata[q],light),lo=shade(strata[q+1],light);
        if(q==2)hi=shade(hi,155);
        tex(14,(s>>6)&31,line[q],32,1+line[q+1]-line[q],a[q],b[q],b[q+1],a[q+1],hi,lo);
    }
}

// Put a separate strip of stone between the upper lip and the lower
// floor. Each edge has a single owner, even at sector and texture seams.
// Every segment sharing a corner must meet at exactly the same points,
// including the inside bends. Use the four incident floors to point the
// toe into the lower level. Stop the bevel at stairs and triple junctions.
static void cliff_section(Pt *p,int x,int z,float high,float low,bool cave) {
    float drop=high-low;
    float ax=0,az=0;
    if(drop>.25f) {
        unsigned mask=0;
        for(int k=0;k<4;k++) {
            float h=ground_corner(x-2*(k&1),z-(k&2),k);
            if(h==high)mask|=1u<<k;
            else if(h!=low) {mask=0;break;}
        }
        ax=!!(mask&2)+!!(mask&8)-!!(mask&1)-!!(mask&4);
        az=!!(mask&4)+!!(mask&8)-!!(mask&1)-!!(mask&2);
    }
    unsigned bits=seed(x,z);
    float spread=cave?.065f:low<.25f?.337f:.102f;
    float w=spread*(.69f+.018f*(bits&31));
    ax*=w;az*=w;
    float rim=fminf(drop*.16f,.13f+.006f*((bits>>5)&15));
    float mid=.37f+.009f*((bits>>11)&15);
    p[0]=P(x,high,z);
    p[1]=P(x+ax*.29f,high-rim*.36f,z+az*.29f);
    p[2]=P(x+ax*.35f,high-rim,z+az*.35f);
    p[3]=P(x+ax*.17f,high-drop*mid,z+az*.17f);
    p[4]=P(x+ax*.6f,low+drop*.16f,z+az*.6f);
    p[5]=P(x+ax,low-.035f,z+az);
}

static void cliff_panel(int x,int z,int u,int v,float h,float k,float l,float m,bool cave) {
    Pt a[6],b[6];
    cliff_section(a,x,z,h,l,cave);
    cliff_section(b,u,v,k,m,cave);
    static const Color strata[][6]={
        {0xb9d56e,0x67a351,0x7c7957,0xe7c196,0xc59575,0x856b6a},
        {0xe3af90,0xc28a78,0x97586a,0xb36f69,0x925f5c,0x492e48},
        {0xf9ffff,0xb7def2,0x7194bf,0x9bbad4,0x6090b2,0x374e79}
    };
    static const int uv[]={0,2,5,15,25,31};
    unsigned t=(x+z)*8&31;
    int kind=field_district==DIST_NAVEL?2:cave;
    for(int q=0;q<5;q++) {
        Color hi=strata[kind][q],lo=strata[kind][q+1];
        if(q==3)hi=shade(hi,201);
        tex(14,t,uv[q],17,uv[q+1]-uv[q]+1,a[q],b[q],b[q+1],a[q+1],hi,lo);
    }
}

static void terrace_drop(int x,int z,int side) {
    static const int du[]={0,2,0,-2},dv[]={-2,0,2,0};
    static const int order[]={0,1,3,2,0};
    int i=x+du[side],j=z+dv[side];
    if((unsigned)i>=WIDTH || (unsigned)j>=HEIGHT)return;
    if(!ground_cut(x,z) && !ground_cut(i,j))return;
    int a=order[side],b=order[side+1],cross=side&1?1:2;
    float h=ground_corner(x,z,a),k=ground_corner(x,z,b);
    float l=ground_corner(i,j,a^cross),m=ground_corner(i,j,b^cross);
    if(h<=l && k<=m)return;
    bool cave=field_district==DIST_CRYSTAL,blue=cave && x>=164 && z>=156;
    float ax=x+2*(a&1),az=z+(a&2),bx=x+2*(b&1),bz=z+(b&2);
    if(blue) {
        vault_face(ax,az,bx,bz,h,k,l,m);
        return;
    }
    cliff_panel(ax,az,bx,bz,h,k,l,m,cave);
}

static void terrace_tile(int x,int z) {
    if(terrace_stair(x,z))terrace_steps(x,z);
    for(int i=0;i<4;i++)terrace_drop(x,z,i);
}

static void terrace_cap(int x,int z) {
    bool cave=field_district==DIST_CRYSTAL;
    bool blue=cave && x>=164 && z>=156;
    Pt p[4];
    for(int i=0;i<4;i++)p[i]=P(x+2*(i&1),ground_corner(x,z,i)+.029f,z+(i&2));
    Color a=blue?0x80b4d5:cave?0xd49477:0xe5b992;
    Color b=blue?0x4986b1:cave?0x88515d:0x986d62;
    tex(14,seed(x,z)&31,0,32,32,p[0],p[1],p[3],p[2],a,b);
}
