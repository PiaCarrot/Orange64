// A wave is a row of cross sections that travel from the user's feet to
// the opposing bench. Clip against the same Z buffer as the four bodies.
// Both water pages are already resident in the field atlas.
static void water_material(bool whirl) {
    submit();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    rdpq_mode_filter(FILTER_BILINEAR);
    if(!whirl)bind_ocean();
    else {
        light_ink(light.water,light.reflection);
        light_texture(true);
        rdpq_texparms_t sample={.s={.repeats=REPEAT_INFINITE}};
        atlas_upload(VORTEX,&sample);
    }
}
static void water_material_end(void) {
    submit();
    atlas_end();
    light_ink(light.stone,light.ambient);
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}
// Share each profile with its two adjacent strips. Each batch starts
// at vertex zero and repeats only its boundary with the previous batch.
static void water_strips(int rows,int n) {
    assert(count==(rows+1)*n && count<=BATCH);
    for(int row=0;row<rows;row++)for(int i=0;i<n-1;i++) {
        int a=row*n+i;
        face(a,a+n,a+1);
        face(a+1,a+n,a+n+1);
    }
    submit();
}
static void breaker(const Duel *d,float t) {
    const MoveFx *f=&d->fx;
    bool mud=f->move==BD_MUDDY_WATER;
    float force=ease(t,0,.24f)*(1-ease(t,.70f,.96f));
    if(force<.02f)return;
    float ax,az,bx,bz;
    duel_position(d,f->actor,&ax,&az);
    duel_position(d,f->actor^1,&bx,&bz);
    if(d->battle.doubles) {
        // One joined wave reaches both opponents even on the outer lane.
        float x,z;
        duel_position(d,f->actor^3,&x,&z);
        bx=(bx+x)*.5f;bz=(bz+z)*.5f;
    }
    float length=sqrtf((bx-ax)*(bx-ax)+(bz-az)*(bz-az));
    float ux=(bx-ax)/length,uz=(bz-az)/length;
    float advance=(t-.19f)/.59f;
    float x=origin_x+ax+advance*(bx-ax),z=origin_z+az+advance*(bz-az);
    float width=(d->battle.doubles?3.64f:3.13f)*(.24f+.76f*ease(t,0,.35f));
    enum { STEPS=14 };
    Pt peak[STEPS+1];
    float swell[STEPS+1];
    for(int i=0;i<=STEPS;i++) {
        float u=i*(2.f/STEPS)-1;
        float a=.091f*sinf(i*1.64f+24*t)+.12f*sinf(i*.7f-17*t);
        float bend=-.87f*u*u+.72f*a;
        float h=force*(1.21f+a+.185f*sinf(4.7f*u+8*t))*(1-.96f*u*u);
        peak[i]=P(x+uz*width*u+ux*bend,h+.039f,z-ux*width*u+uz*bend);
        swell[i]=h;
    }
    // Trailing pool, back of the wave, overhanging lip and broken front.
    static const float span[]={-1.28f,-.59f,-.23f,.11f,.295f,.061f,.21f,.74f};
    static const float rise[]={0,.17f,.67f,1,.87f,.62f,.19f,0};
    static const Color sea[]={0xddffff,0x50c4f4,0x1ca5e5,0xffffff,0xd4ffff,0x3070cf,0x56e4ff,0xecffff};
    static const Color silt[]={0xffa43e,0xe26a23,0xff8b36,0xffce77,0xffb855,0xa04317,0xf56d20,0xffb845};
    water_material(false);
    _Static_assert(4*(STEPS+1)<=BATCH,"Wave strip exceeds the vertex cache");
    for(int base=0;base<7;base+=3) {
        int end=base+3<7?base+3:7;
        for(int k=base;k<=end;k++) {
            int v=(int)(281*k-t*2380);
            for(int i=0;i<=STEPS;i++) {
                float u=span[k]*(.05f+swell[i]);
                Pt a=peak[i];
                a.x+=u*ux;a.z+=u*uz;a.y=.039f+rise[k]*swell[i];
                uv_point(a,476*i,v,mud?silt[k]:sea[k]);
            }
        }
        water_strips(end-base,STEPS+1);
    }
    water_material_end();
    Color crest=mud?0xffdc9a:0xffffff,body=mud?0xb65d25:0x5feafa;
    // Keep the original foam silhouette, winding and diagonal. Both
    // sides of the curl share a crest and each span shares its ends.
    for(int i=0;i<=STEPS;i++) {
        float h=swell[i],a=.17f*h;
        peak[i].x+=ux*a;peak[i].z+=uz*a;
        Pt p=peak[i];
        int top=count;
        vertex(p,crest);
        for(int j=1;j<=2;j++) {
            float l=(j==1?-.51f:.193f)*h;
            float y=j==1?.29f:.27f;
            float r=.032f*((i+2*j-3)&3);
            vertex(P(p.x+ux*l,p.y-(y+r)*h,p.z+uz*l),body);
            if(i) {
                face(top-3,top,top+j);
                face(top-3,top+j,top-3+j);
            }
        }
    }
    for(int i=1;i<STEPS;i++) {
        Pt right=peak[i];
        float k=swell[i];
        // Stagger the spray so a crest that passes a short Pokémon can
        // still be read against the sky and the far end of the stage.
        float p=unit_cycle(t*4.5f+i*.38197f);
        float distance=p*.51f*k;
        float size=(.045f+.019f*(i%3))*k;
        glint(P(right.x+ux*distance,right.y+p*(1-p)*1.48f*k,right.z+uz*distance),
              size*(1-p*p),.62f,crest);
        if(i%3==1)glint(P(right.x-ux*.6f*k,right.y*.77f,right.z-uz*.6f*k),.093f*k,.23f,crest);
    }
}

static void whirling_water(Pt anchor,float height,float t) {
    float force=ease(t,.015f,.39f)*(1-ease(t,.77f,1));
    if(force<.01f)return;
    float turn=t*14.7f;
    float r=fminf(1.33f,.59f+.39f*height)*(.28f+.72f*force);
    float h=fminf(.83f,.08f+.46f*height)*force;
    float ca[17],sa[17],crest[17];
    for(int i=0;i<16;i++) {
        float a=i*.39269908f;
        ca[i]=cosf(a);sa[i]=sinf(a);
        crest[i]=h*(.72f+.25f*sinf(a*3-turn*1.42f)+.18f*sinf(a*2-turn));
    }
    ca[16]=ca[0];sa[16]=sa[0];crest[16]=crest[0];
    static const float width[]={1.31f,1,.87f,.76f,.69f,.39f,.11f};
    static const float rise[]={0,.34f,1,.90f,.46f,.16f,0};
    static const int v[]={0,3,7,11,15,23,31};
    static const Color tint[]={0xc6ffff,0x198fdf,0xffffff,0xd0ffff,0x72d6ff,0x3b91ee,0x2765ab};
    water_material(true);
    _Static_assert(3*17<=BATCH,"Whirlpool strip exceeds the vertex cache");
    int spin=(int)(turn*326);
    for(int base=0;base<6;base+=2) {
        for(int k=base;k<=base+2;k++) {
            float radius=r*width[k];
            for(int i=0;i<=16;i++) {
                uv_point(P(anchor.x+ca[i]*radius,.047f+rise[k]*crest[i],anchor.z+sa[i]*radius),
                    128*i-spin+v[k]*13,16+v[k]*32,tint[k]);
            }
        }
        water_strips(2,17);
    }
    water_material_end();
    // Short, tapered foam arcs skim around the funnel. The high side
    // rises past the target while the low side leaves its face visible.
    for(int j=0;j<3;j++) {
        float start=turn*.473333f+j*2.0943951f;
        Pt a=anchor,b=anchor;
        for(int k=0;k<=6;k++) {
            float u=k*(1.f/6);
            float angle=start-.88f+u*1.66f;
            float x=cosf(angle),z=sinf(angle);
            float radius=r*(1.12f-.25f*u);
            float high=.07f+h*(.41f+.23f*sinf(angle*3-turn*1.42f)+.67f*u);
            Pt c=P(anchor.x+radius*x,high,anchor.z+radius*z);
            Pt e=P(c.x-.064f*x,c.y-.16f*h*u,c.z-.064f*z);
            if(k)gradient(a,c,e,b,0xf3ffff,0x60dfff);
            a=c;b=e;
            if(k==6 || k==4) {
                float p=unit_cycle(4*t+.64f*j+.212f*k);
                glint(P(c.x+x*p*.36f,high+h*1.55f*p*(1-p),c.z+z*p*.36f),
                      .094f*h*(1-p*p),.50f,0xc8ffff);
            }
        }
    }
}
