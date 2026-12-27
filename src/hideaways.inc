// The original two landings share a small walkable clearing.
static void landing_ground(bool beach) {
    Color center=beach?0xfff5e2:0xf8ffbb,edge=beach?0xc39c75:0x548e71;
    for(int j=-4;j<4;j++)for(int i=-4;i<4;i++) {
        Pt v[4];
        Color c[4];
        for(int k=0;k<4;k++) {
            int u=i+((k^k>>1)&1),w=j+(k>>1);
            float x=u*2.16f,z=w*2.16f,d=hypotf(x,z);
            unsigned h=seed(u+13,w+19);
            float rim=7.42f+.065f*((h>>8)&7);
            float y=beach?fmaxf(-1.9f,fminf(0,(rim-d)*1.39f)):fmaxf(0,(d-6.55f)*.16f);
            v[k]=P(origin_x+x,y,origin_z+z);
            c[k]=color_mix(center,edge,(int)(ride_ease((d-3.3f)*.196f)*212)+(h&31));
        }
        T3DVertPacked *s=next_quad(0);
        for(int k=0;k<4;k++) {
            int a=(int[]){1,2,0,3}[k];
            int u=(a==1 || a==2)^(i&1),w=(a>=2)^(j&1);
            put_corner(s,k,v[a],c[a],(beach?32+31*u:15*u)*32+8,(beach?31:15)*32*w+8);
        }
    }
}

static void hideaway_leaves(float x,float z,float height,int page,unsigned n) {
    float w=height*(page==TREELINE?.66f:page==CANE_LINE?.49f:1.16f);
    float sway=wave_sin(1.74f*clock_s+x+z)*height*.018f;
    int u=page==TROPICAL?32:32*(n&1);
    float a=cs*w,b=-sn*w;
    Color tint=n&2?0xfff8bb:0xd3f6c6;
    tex(page,u,0,32,32,P(x-a+sway,height,z-b),P(x+a+sway,height,z+b),
        P(x+a,-.22f,z+b),P(x-a,-.22f,z-b),tint,0x5a8168);
}
static void sky_orange(float x,float y,float z,float k,bool ground) {
    // A big navel orange with a folded pair of leaves. Hide the sparkle
    // as Orange reaches for it so the hand and the fruit stay readable.
    y+=.033f*wave_sin(4.1f*clock_s);
    float w=.34f*k;
    if(ground)disc(x,.023f,z,w*.86f,w*.74f,0x79501e);
    // A bright peel and a round silhouette stay visible against Pinkan's
    // canopy, including the unlit side seen from the high rail.
    if(count>BATCH-26)submit();
    int k0=count;
    vertex(P(x,y+.95f*w,z),0xffcd38);
    for(int j=0;j<3;j++) {
        float s=w*(j==1?1:.70f);
        for(int i=0;i<8;i++) {
            unsigned a=224+(int)(dz[i]*29);
            Color ink=j==0?0xffb012:j==1?0xff7000:0xed3c04;
            vertex(P(x+dx[i]*s,y+(.65f-j*.65f)*w,z+dz[i]*s),shade(ink,a));
        }
    }
    vertex(P(x,y-.89f*w,z),0xdd4905);
    for(int i=0;i<8;i++) {
        int a=k0+1+i,b=k0+1+((i+1)&7);
        face(k0,a,b);
        face(a,b,a+8);face(a+8,b,b+8);
        face(a+8,b+8,a+16);face(a+16,b+8,b+16);
        face(k0+25,b+16,a+16);
    }
    float h=y+w*.9f;
    for(int i=-1;i<=1;i+=2) {
        float l=i<0?.81f:1.16f,r=l*w*i;
        Pt a=P(x,h,z),b=P(x+cs*r*.52f,h+w*.66f*l,z-sn*r*.52f);
        Pt c=P(x+cs*r*1.16f,h+w*.53f*l,z-sn*r*1.16f);
        Pt d=P(x+cs*r*.58f+sn*w*.16f,h+w*.06f,z-sn*r*.58f+cs*w*.16f);
        tri(a,b,c,0xcbff35);tri(a,c,d,0x4bad0c);
    }
    crystal_flash(x+sn*.81f*w-cs*.38f*w,y+.44f*w,z+cs*.81f*w+sn*.38f*w,w*.198f);
    if(k<.94f)return;
    for(int j=0;j<2;j++) {
        float f=weather_phase(10+clock_s*.74f+j*.5f);
        float r=4*f*(1-f)*.156f;
        float offset=j?-.47f:.51f;
        crystal_flash(x+cs*offset,y+.18f+f*.548f,z-sn*offset,r*.88f);
    }
}

static void hangar_cove(void) {
    // The little shelf is tucked behind the airfield, facing out to sea.
    // Keep a break between the two rocks framing the distant headland.
    float x=origin_x,z=origin_z;
    travel_ocean(0,0,-.60f);
    runs=0;memset(head,0,sizeof(head));
    StagePalm *p=overworld_borrow(0,sizeof(StagePalm)*4);
    for(int i=0;i<4;i++) {
        float u=x+(float[]){-4.74f,6.51f,-7.49f,7.04f}[i];
        float v=z+(float[]){-4.53f,-.64f,1.51f,2.95f}[i];
        bake_stage_palm(p+i,u,v,(float[]){4.13f,4.42f,5.74f,5.18f}[i],(float[]){1.03f,-1.52f,-.18f,.35f}[i]);
        queue_span(7,p[i].bark,6);
        queue_span(12,p[i].leaf,16);
    }
    for(int j=0;j<16;j++) {
        unsigned n=seed(j+119,182);
        float u=x+((n&1)?1:-1)*(4.81f+.64f*j);
        float v=z-10.1f-.63f*((n>>5)&15);
        float w=1.10f+.15f*(n>>1&7);
        y_base=-.60f;
        basalt(u,v,w,w*.72f,.54f+w*.72f,j*1.17f,n,true,1);
        y_base=0;
    }
    for(int j=-1;j<2;j+=2)for(int i=-3;i<=5;i++) {
        float v=z+i*1.15f;
        float u=x+j*(7.13f+.66f*wave_sin(1.04f*i+.71f*j));
        unsigned n=seed(34+j,i+115);
        basalt(u,v,1.16f,1.26f,1.23f+.24f*(n&15),i*.67f,n,false,1);
        hideaway_leaves(u-j*(.48f+(n&7)*.072f),v,.97f+(n&7)*.114f,TROPICAL,n);
        if(n&8)tuft(u-j*1.2f,v+.5f,.83f,.68f,32);
    }
    for(int j=0;j<21;j++) {
        unsigned n=seed(136,22+j);
        float u=x+(j-10)*.56f,v=z-6.93f+.17f*(n&7);
        if(fabsf(u-x)<3.17f)continue;
        if(n&4)hideaway_leaves(u,v,.84f+.114f*(n&7),TROPICAL,n);
        else tuft(u,v,.74f,.49f+.08f*(n&3),n&8?32:0);
    }
}
static void canopy_grove(void) {
    for(int i=-5;i<=5;i++) {
        float x=origin_x+3.6f*i,z=origin_z-11.36f+2.62f*wave_sin(i*1.47f);
        gradient(P(x-1.9f,4.8f,z),P(x+1.9f,4.8f,z),P(x+1.9f,-1,z),P(x-1.9f,-1,z),
            0x386956,0x194f40);
    }
    for(int ring=0;ring<4;ring++)for(int i=0;i<36;i++) {
        unsigned n=seed(i+24,ring+855);
        float a=i*.17453293f+.085f*ring,r=6.46f+ring*2.14f+(n&7)*.086f;
        float x=origin_x+r*sinf(a),z=origin_z-r*cosf(a);
        if(z>origin_z+4.32f && fabsf(x-origin_x)<5.72f)continue;
        if(!air_visible(x,3,z,5,32))continue;
        if(!ring) {
            hideaway_leaves(x,z,.98f+.16f*(n&7),TROPICAL,n);
            if(n&8)tuft(x,z-.54f,.85f,.69f,32);
            if(n&16)tuft(x-.45f,z+.16f,.75f,.84f,0);
        } else {
            hideaway_leaves(x,z,(n&7)*.37f+4.0f+ring*1.29f,
                            (ring==1 && (n&3))?CANE_LINE:TREELINE,n);
        }
    }
    for(int j=0;j<32;j++) {
        unsigned n=seed(247,j);
        float a=j*.19634954f,r=4.24f+.231f*(n&7);
        float x=origin_x+sinf(a)*r,z=origin_z+cosf(a)*r;
        tuft(x,z,.65f,.53f+.025f*(n&7),n&8?32:0);
    }
}

// Keep the walking disk level. Beyond it the strand slopes down into
// the surf and the bluff breaks into a rock face. Both end on the
// actual submerged edge of the headland seen from Fly.
static void glade_shore(bool pink,Opening center) {
    const CapeLanding *bank=&cape_landings[pink];
    float sea=bank->level*(-1.f/128)-.25f;
    travel_ocean(center.x,center.z,sea);
    Pt last[11];
    Color previous[9];
    for(int i=-bank->span;i<=bank->span;i++) {
        float u=i*2,x=origin_x+u;
        float toe=bank->edge[i+bank->span]*(1.f/128);
        float lip=fmaxf(-6.47f,toe+3.75f);
        float shoulder=ride_ease((fabsf(u)-6)*.21f);
        Pt line[11];
        Color t[9];
        for(int j=0;j<=8;j++) {
            unsigned n=seed(i+81,j+29);
            float v=10+(lip-10)*(j*.125f);
            float h=shoulder*(.23f+.054f*(n&7));
            line[j]=P(x,h,origin_z+v);
            float rim=ride_ease((u*u+v*v-12)*.019f);
            t[j]=color_mix(pink?0xffffbc:0xfff8dc,pink?0x659b76:0xd3ae7b,
                           (int)(rim*185)+(n>>4&31));
        }
        line[9]=P(x,pink?line[8].y-.15f:sea+.41f,origin_z+lip+(toe-lip)*(pink?.34f:.63f));
        line[10]=P(x,sea-.125f,origin_z+toe);
        if(i>-bank->span) {
            int a=pink?0:32,b=pink?15:63;
            for(int j=0;j<8;j++) {
                int l=(i&1?a:b)*32+8,r=(i&1?b:a)*32+8;
                int s=(j&1?b-a:0)*32+8,v=(j&1?0:b-a)*32+8;
                T3DVertPacked *q=next_quad(0);
                put_corner(q,0,line[j],t[j],r,s);
                put_corner(q,1,line[j+1],t[j+1],r,v);
                put_corner(q,2,last[j],previous[j],l,s);
                put_corner(q,3,last[j+1],previous[j+1],l,v);
            }
            tex(0,a,0,b-a+1,b-a+1,last[8],line[8],line[9],last[9],
                pink?0xa6bc73:0xfce1af,pink?0x688357:0xf4bd84);
            tex(pink?LIMESTONE:0,pink?0:32,0,32,32,last[9],line[9],line[10],last[10],
                pink?0xffceb0:0xf4bd84,pink?0x72516b:0xcf957e);
        }
        memcpy(last,line,sizeof(line));
        memcpy(previous,t,sizeof(t));
    }
}

// Bake the same indexed crowns as the field directly into this frame's
// ring. A landing never owns a slot in the departure island's tree cache.
static void glade_trees(bool pink) {
    static const Tree roots[][4]={
        {{.x=-4.76f,.y=-.73f,.z=-9,.k=.91f},{.x=-9.64f,.z=3.03f,.k=1.16f},
         {.x=7.79f,.z=-2.81f,.k=1.12f},{.x=9.58f,.z=-5.27f,.k=1.21f}},
        {{.x=-7.28f,.z=-3.38f,.k=1.18f},{.x=-9.89f,.y=.27f,.z=1.7f,.k=1.12f},
         {.x=6.87f,.z=-5.33f,.k=1.10f},{.x=8.41f,.z=1.8f,.k=1.21f}}
    };
    unsigned grove=pink?GROVE_PINK:GROVE_WOOD;
    submit();
    light_texture(true);
    light_ink(light.leaf,light.leaf_shade);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    wood_material(grove);
    for(int i=0;i<4;i++) {
        Tree t=roots[pink][i];
        t.x+=origin_x;t.z+=origin_z;t.grove=grove;
        T3DVertPacked *mesh=scene_actor_vertices(32);
        bake_tree(&t,mesh);
        data_cache_hit_writeback(mesh,16*sizeof(*mesh));
        wood_geometry(mesh,grove);
    }
    travel_solid();
    if(!pink)return;
    // Pinkan fruit hangs in pairs on the low boughs. Use the actual
    // crown joints irrespective of the island the flight left from.
    for(int i=0;i<4;i++) {
        Tree t=roots[1][i];
        t.x+=origin_x;t.z+=origin_z;
        unsigned h=tree_seed(&t);
        float u=t.x+((int)((h>>8)&15)-7)*.052f;
        float v=t.z+((int)((h>>12)&15)-7)*.047f;
        Pt ring[3][6];
        crown_shape(ring,u,t.y,v,t.k,h);
        for(int j=0;j<6;j++) {
            Pt p=ring[2][j];
            if(p.z<v && fabsf(p.x-origin_x)>fabsf(u-origin_x))continue;
            p.x+=.051f*wave_sin(2.7f*clock_s+u+4*j);
            p.y-=.116f*t.k;
            ripe_berry(p,.248f*t.k,0xff408e);
            ripe_berry(P(p.x+.28f,p.y+.07f,p.z+.09f),.20f*t.k,0xff70aa);
        }
    }
}

static void sunburst_strand(void) {
    float x=origin_x,z=origin_z;
    runs=0;memset(head,0,sizeof(head));
    StagePalm *p=overworld_borrow(0,sizeof(StagePalm)*2);
    bake_stage_palm(p,x-6.93f,z-3.55f,4.68f,1.35f);
    bake_stage_palm(p+1,x+5.76f,z-6.42f,3.94f,-1.01f);
    for(int i=0;i<2;i++) {
        queue_span(7,p[i].bark,6);
        queue_span(12,p[i].leaf,16);
    }
    // Low reef fingers at the two bends. Keep a long view west from
    // the open sand, with the tide breaking between the black rocks.
    y_base=-2.25f;
    for(int i=0;i<13;i++) {
        unsigned h=seed(242,37+i);
        float u=(i&1?-1:1)*(5.18f+.64f*i);
        float v=-18.65f+.42f*i-.31f*(h&7);
        float r=.67f+.093f*(h>>4&7);
        basalt(x+u,z+v,r,r*.76f,.48f+.14f*(h>>7&7),.42f*i,h,true,1);
    }
    y_base=0;
    for(int i=0;i<7;i++) {
        unsigned n=seed(i,217);
        float u=x+(i&1?-1:1)*(6.8f+.09f*(n&7)),v=z-5.69f+1.2f*i;
        basalt(u,v,1.08f,.78f,.62f+.11f*(n&7),i*.9f,n,false,1);
        hideaway_leaves(u,v+.55f,1.25f+.09f*(n&7),TROPICAL,n);
        tuft(u+(i&1?.74f:-.74f),v,.85f,.57f,0);
    }
    // Five little ridges meet at the crown of each stranded sea star.
    for(int i=0;i<3;i++) {
        float u=x+(float[]){-3.82f,-4.37f,4.42f}[i],v=z+(float[]){-3.4f,-2.85f,.35f}[i];
        float radius=i==1?.235f:.36f;
        Pt a=P(u,.082f,v);
        for(int j=0;j<10;j++) {
            float angle=.62831853f*j+i;
            float b=angle+.62831853f;
            float r=radius*(j&1?.36f:1),s=radius*(j&1?1:.36f);
            tri(a,P(u+r*cosf(angle),.018f,v+r*sinf(angle)),P(u+s*cosf(b),.018f,v+s*sinf(b)),
                j&1?0xc95d55:0xff9370);
        }
    }
}

static void pinkan_bluff(void) {
    // Broken limestone on the windward face, with narrow grassy tops.
    // Each buttress continues under the water even at the lowest view.
    for(int i=0;i<6;i++) {
        unsigned h=seed(i+537,21);
        float u=origin_x+(i&1?1:-1)*(6.13f+.97f*i);
        float v=origin_z-8.9f-.41f*(h&7);
        float width=1.89f+.17f*(h>>3&7);
        y_base=-3.75f;
        Pt foot[6],rim[6];
        rock_edges(u,v,width,2.83f,4.74f+i*.56f,cosf(i),sinf(i),h,1,foot,rim);
        for(int k=0;k<6;k++) {
            int j=(k+1)%6;
            tex(LIMESTONE,(h>>k)&31,0,32,32,rim[k],rim[j],foot[j],foot[k],
                k&1?0xffe0ac:0xd18d73,0x644e76);
            if(k==1 || k==2) {
                Pt a=rim[k],b=rim[j];a.z+=.048f;b.z+=.048f;
                tex(CLIFF_IVY,0,0,32,32,a,b,P(b.x,b.y-1.77f,b.z+.44f),
                    P(a.x,a.y-1.77f,a.z+.44f),0xfff6ba,0x83bf67);
            }
        }
        tex(0,0,0,16,16,rim[0],rim[1],rim[2],rim[3],0xcfff8f,0x89bc6c);
        tex(0,0,0,16,16,rim[3],rim[4],rim[5],rim[0],0x89bc6c,0xb6e87d);
        rock_spray(u,v,width,2.83f,i,h,cosf(i),sinf(i));
        y_base=0;
    }
    for(int i=0;i<24;i++) {
        unsigned h=seed(i,129);
        float angle=.26179939f*i;
        float u=origin_x+6.11f*sinf(angle),v=origin_z+6.11f*cosf(angle);
        if(v>origin_z+3.6f)continue;
        tuft(u,v,.62f,.44f+(h&7)*.051f,h&8?32:0);
        if(fabsf(u-origin_x)>4.62f) {
            flowers(u,v-.33f);
            hideaway_leaves(u+sinf(angle),v,.87f+.071f*(h&7),TROPICAL,h);
        }
    }
}

static void secret_frame(const Game *g,surface_t *surface,Pt *feet,Pt *rider) {
    const Mount *m=&g->mount;
    bool strand=m->place==SKY_SUNBURST,pink=m->place==SKY_PINKAN;
    bool beach=m->kind==RIDE_COVE || strand;
    const SkyClearing *stop=&clearings[m->place-AREAS];
    float pitch=strand?.284f:pink?.362f:beach?.322f:.459f;
    begin_stage(g,surface,P(m->dx*.68f,.95f,m->dz*.72f),0,pitch,10.33f,54,true);
    travel_fog(light.fog,16,46);
    if(strand || pink) {
        glade_shore(pink,stop->center);
        glade_trees(pink);
        if(pink)pinkan_bluff();else sunburst_strand();
    } else {
        if(beach)hangar_cove();else canopy_grove();
        landing_ground(beach);
    }
    *feet=P(origin_x-2,0,origin_z+2.5f);
    *rider=P(origin_x+m->dx,0,origin_z+m->dz);
    Color shadow=beach?0xb19a79:0x4f8225;
    disc(feet->x,.024f,feet->z,.92f,.51f,shadow);
    disc(rider->x,.032f,rider->z,.414f,.283f,shadow);
    float orange=!(m->fruit&stop->fruit)?1:fminf(1,fmaxf(0,(m->alert-2.24f)*9.f));
    if(orange>0)sky_orange(origin_x+2,.36f,origin_z-2,orange,true);
}
