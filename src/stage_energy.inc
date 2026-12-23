// All coordinates are on the same depth plane as the two actors. These
// small strips and fans use Gouraud colour, with no offscreen framebuffer.
static Pt line_point(Pt a,Pt b,float u) {
    return P(a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,a.z+(b.z-a.z)*u);
}
static Pt facing_point(Pt a,float u,float v,float depth) {
    float z=ct*depth-st*v;
    return P(a.x+cs*u+sn*z,a.y+ct*v+st*depth,a.z-sn*u+cs*z);
}
static void energy_core(Pt a,float r,Color center,Color edge) {
    if(r<.01f)return;
    if(count>BATCH-9)submit();
    int k=count;
    vertex(facing_point(a,0,0,r*.6f),center);
    for(int j=0;j<8;j++) {
        vertex(facing_point(a,dx[j]*r,dz[j]*r,0),edge);
        face(k,k+1+j,k+1+((j+1)&7));
    }
}
// The strip faces the camera but its endpoints stay attached to the two
// models. A bent or nearly vertical path can use the same bright centre.
static void energy_strip(Pt a,Pt b,float r,float s,Color core,Color rim) {
    float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
    float v=cs*x-sn*z,u=st*(sn*x+cs*z)-ct*y;
    float n=1.f/sqrtf(u*u+v*v+.0001f);
    u*=n;v*=n;
    for(int j=-1;j<=1;j+=2)
        gradient(facing_point(a,u*j*r,v*j*r,0),facing_point(b,u*j*s,v*j*s,0),b,a,rim,core);
}
// The ring can be tilted around its vertical axis to wrap a travelling
// jet. Use one shared edge per pair of triangles on the RSP.
static void hoop(Pt a,float r,float w,float tilt,Color color) {
    if(r<.014f || w<.003f)return;
    if(count>BATCH-16)submit();
    int base=count;
    float scale=sqrtf(1-tilt*tilt),inner=fmaxf(0,r-w);
    for(int i=0;i<8;i++) {
        float u=dx[i]*scale,v=dz[i],f=tilt*dx[i];
        vertex(facing_point(a,u*r,v*r,f*r),color);
        vertex(facing_point(a,u*inner,v*inner,f*inner),i>3?color:0xffffff);
        int k=base+i*2,next=base+(((i+1)&7)*2);
        face(k,next,k+1);face(next,next+1,k+1);
    }
}
static void burst_drops(Pt where,float p,float power,Color color,bool steam) {
    if(p<=0 || p>=1)return;
    for(int i=0;i<9;i++) {
        unsigned h=seed(i,212);
        float r=(.29f+.76f*p)*power;
        float x=dx[i&7]*r,z=dz[i&7]*r;
        float y=p*((h&15)*.091f+(steam?.83f:.22f)-p*1.3f)*power;
        Pt c=P(where.x+x,where.y+y,where.z+z);
        float s=power*(.097f+.023f*(h>>6&3))*(1-p*p);
        if(steam)energy_core(c,1.5f*s,0xffffff,color);
        else glint(c,s,i%3?.66f:.23f,color);
    }
}
static void cinder(Pt a,float r,float phase,bool dragon) {
    if(r<.014f)return;
    float lean=.58f*sinf(phase);
    Color red=dragon?0x9322d0:0xfa3612,yellow=dragon?0xfd99ff:0xffd419;
    Pt tail=facing_point(a,r*lean,r*2.17f,0);
    tri(facing_point(a,-r*.94f,0,0),facing_point(a,r*.69f,0,0),tail,red);
    energy_core(a,r,yellow,red);
    Pt core=facing_point(a,0,-r*.19f,r*.65f);
    tri(facing_point(core,-.52f*r,-r*.26f,0),facing_point(core,.46f*r,0,0),
        facing_point(core,-lean*.61f*r,1.48f*r,0),yellow);
    energy_core(core,r*.56f,0xfffee9,yellow);
}
static void fire_stream(Pt a,Pt b,float t,float hit,int move) {
    bool blast=move==BD_FIRE_BLAST,spin=move==BD_FIRE_SPIN,dragon=move==BD_DRAGONBREATH;
    bool small=move==BD_EMBER;
    if(blast || spin) {
        float flight=ease(t,.03f,hit*.61f);
        Pt orb=line_point(a,b,flight);
        float strength=ease(t,0,.10f)*(1-ease(t,hit,1));
        cinder(orb,(blast?.32f:.196f)*strength,t*27,false);
        if(t<hit*.5f)return;
        float spread=ease(t,hit*.5f,hit*.89f);
        if(spin) {
            for(int j=0;j<11;j++) {
                float phase=18.3f*t+j*1.061f;
                float r=(.63f+.092f*sinf(phase*3))*spread;
                Pt p=P(b.x+cosf(phase)*r,b.y+j*.076f-.33f,b.z+sinf(phase)*r);
                cinder(p,.149f*strength,phase,false);
            }
        } else {
            // The five prongs unfold above the target in the original
            // Fire Blast silhouette, from the junction out to the tips.
            static const float shape[][2]={{0,1.08f},{-.97f,.16f},{.97f,.16f},{-.69f,-.70f},{.69f,-.70f}};
            Pt hub=facing_point(b,0,.19f,.37f);
            for(int j=0;j<5;j++) {
                Pt p=facing_point(hub,shape[j][0]*spread,shape[j][1]*spread,0);
                energy_strip(hub,p,.177f*strength,.14f*strength,0xffd728,0xf42700);
                cinder(p,.17f*strength,t*21+j,false);
                cinder(line_point(hub,p,.56f),.118f*strength,t*21-j,false);
            }
        }
        return;
    }
    if(small) {
        for(int j=0;j<5;j++) {
            float u=(t-.064f*j)*1.57f;
            if(u<=0 || u>1.03f)continue;
            Pt p=line_point(a,b,u);
            float k=(1-u)*u;
            p.y+=k*(.84f+.63f*sinf(j*2.57f));
            p.x+=k*.72f*cosf(j*2.57f);
            cinder(p,.119f+.047f*sinf(3.14f*u),t*25+j,false);
        }
    } else {
        float start=ease(t,hit-.18f,hit+.06f),end=ease(t,.025f,.37f);
        Color rim=dragon?0xb735fa:0xef2314;
        if(end>start) {
            Pt prev=line_point(a,b,start);
            float width=.038f;
            for(int i=1;i<=8;i++) {
                float u=start+(end-start)*i*.125f;
                float wave=sinf(8.31f*u-17.5f*t);
                float size=(.051f+.15f*u+.025f*wave)*(end-start);
                Pt curr=line_point(a,b,u);
                curr.y+=wave*.092f;
                curr.x+=cosf(10*u-16*t)*.073f;
                energy_strip(prev,curr,width,size,dragon?0xffc9fa:0xffe452,rim);
                cinder(curr,size*1.04f,18*t+i,dragon);
                prev=curr;width=size;
            }
            for(int i=0;i<7;i++) {
                float u=unit_cycle(t*3.5f+i*.37f);
                Pt p=line_point(a,b,start+(end-start)*u);
                p.y+=u*(.12f+.089f*(i&3));
                glint(p,.058f,.48f,rim);
            }
        }
    }
    float fade=ease(t,.32f,.59f)*(1-ease(t,hit,1));
    if(fade>0)for(int j=0;j<5;j++) {
        int k=(j*3)&7;
        float r=(small?.27f:.46f)*fade;
        Pt p=P(b.x+r*dx[k],b.y+.20f*sinf(j+14*t),b.z+r*dz[k]);
        cinder(p,(small?.114f:.214f)*fade,j+21*t,dragon);
    }
}

static void water_stream(Pt a,Pt b,float t,float hit,int move) {
    bool cannon=move==BD_HYDRO_CANNON,gun=move==BD_WATER_GUN,steam=move==BD_SCALD;
    bool bubbles=move==BD_BUBBLE || move==BD_BUBBLEBEAM;
    float strength=ease(t,0,.085f)*(1-ease(t,hit,1));
    if(bubbles) {
        int n=move==BD_BUBBLE?9:17;
        for(int i=0;i<n;i++) {
            float p=t*2.41f-i*(1.37f/n);
            if(p<0 || p>1.2f)continue;
            float u=fminf(p,1);
            Pt where=line_point(a,b,u);
            float size=(.092f+.032f*(i%4))*(1-ease(p,1,1.2f));
            where.x+=.26f*sinf(i*2.13f+t*7)*u;
            where.y+=.27f*sinf(t*11+i*4.2f)+u*.14f;
            hoop(where,size,.036f,0,0x21bdff);
            glint(facing_point(where,-.54f*size,.78f*size,.013f),.36f*size,.66f,0xcfffff);
        }
        return;
    }
    float begin=cannon?.29f:.02f;
    float head=ease(t,begin,begin+.28f);
    float tail=ease(t,hit-.21f,hit+.04f);
    float radius=(gun?.066f:cannon?.272f:steam?.121f:.182f)*strength;
    if(cannon && t<.35f) {
        energy_core(a,.36f*strength,0xffffff,0x266bff);
        hoop(a,.45f*strength,.053f,.45f*sinf(t*14),0x4ddfff);
    }
    if(head>tail) {
        Pt prev=line_point(a,b,tail);
        float width=radius;
        for(int i=1;i<=8;i++) {
            float u=tail+(head-tail)*(.125f*i);
            Pt p=line_point(a,b,u);
            p.y+=(gun?.99f:.44f)*u*(1-u);
            float phase=i*1.84f-t*51;
            float w=radius*(1.f+.16f*sinf(phase)+u*.21f);
            energy_strip(prev,p,width,w,0xffffff,steam?0x71d9fc:0x106eff);
            if(!gun && (i&1))hoop(p,1.54f*w,.049f, .84f,0x6efaff);
            prev=p;width=w;
        }
        for(int j=0;j<10;j++) {
            float u=unit_cycle(t*3.51f+j*.296f);
            Pt p=line_point(a,b,tail+(head-tail)*u);
            float angle=21*u-20*t;
            float size=radius*(1.3f+.72f*sinf(j*2.5f));
            Pt drop=facing_point(p,cosf(angle)*size,sinf(angle)*size+u*(1-u)*.69f,.085f);
            glint(drop,.051f*strength,.6f,0xa6fcff);
        }
    }
    if(t>.25f) {
        for(int j=0;j<2;j++)burst_drops(b,unit_cycle(t*3.1f+j*.52f),strength*(gun?.66f:.96f),steam?0xb9d6e9:0x47cfff,steam);
    }
}

static void beam(Pt a,Pt b,float t,float hit,int move) {
    Color rim=0xff3824,core=0xffffa1;
    float r=.102f,charge=.058f;
    bool pulse=false;
    switch(move) {
        case BD_HYPER_BEAM:r=.205f;break;
        case BD_SOLARBEAM:r=.17f;rim=0x62de17;core=0xfffee3;break;
        case BD_ICE_BEAM:r=.084f;rim=0x17adff;core=0xedffff;break;
        case BD_WATER_PULSE:pulse=true;rim=0x29a4fa;core=0xb6fbff;charge=.373f;break;
        case BD_DRAGON_PULSE:pulse=true;rim=0xcf55ff;core=0x8be3ff;break;
        case BD_DARK_PULSE:pulse=true;rim=0x431367;core=0x8127af;break;
        case BD_AURORA_BEAM:rim=0x78ebff;core=0xffffff;charge=.434f;break;
        case BD_SIGNAL_BEAM:rim=0xe53757;core=0xa7f9ac;break;
        case BD_FLASH_CANNON:rim=0x8ba2da;core=0xfaffff;r=.19f;charge=.31f;break;
        case BD_POWER_GEM:rim=0xef5d77;core=0xffffba;r=.138f;charge=.51f;break;
    }
    float strength=ease(t,0,.133f)*(1-ease(t,hit,1));
    float head=ease(t,charge,charge+.274f);
    float tail=ease(t,hit-.097f,1);
    if(t<hit) {
        energy_core(a,(.15f+r)*strength,core,rim);
        glint(facing_point(a,0,0,r+.17f),(.29f+.11f*sinf(36*t))*strength,.21f,core);
    }
    if(head<=tail)return;
    int sections=move==BD_ICE_BEAM?12:8;
    Pt prev=line_point(a,b,tail);
    float w=r;
    static const Color colors[]={0xff7976,0xffba32,0xfff59e,0x6cfaad,0x52e9ff,0x90a7fb,0xca68ec,0xf879bd};
    for(int i=1;i<=sections;i++) {
        float u=tail+(head-tail)*i/sections;
        Pt p=line_point(a,b,u);
        if(move==BD_ICE_BEAM) {
            int k=seed(i,(int)(t*17))&7;
            p.y+=.137f*dx[k];p.x+=.14f*dz[k];
            if(i%3==1)glint(facing_point(p,0,0,.106f),.144f,.29f,0x83ebff);
        }
        if(move==BD_AURORA_BEAM)rim=colors[(i+(int)(t*25))&7];
        if(move==BD_SIGNAL_BEAM)rim=(i+(int)(t*11))&1?0x4de931:0xe63761;
        float size=r*(.91f+.17f*sinf(i*1.71f-40*t))*strength;
        if(!pulse)energy_strip(prev,p,w,size,core,rim);
        prev=p;w=size;
    }
    if(move!=BD_ICE_BEAM)for(int j=0;j<(pulse?6:3);j++) {
        float u=unit_cycle(t*3.25f+j*(pulse?.16667f:.33333f));
        Pt p=line_point(a,b,tail+(head-tail)*u);
        float radius=pulse?.15f+.31f*u:r+.114f+.04f*sinf(t*31+u*8);
        hoop(p,radius*strength,(pulse?.085f:.044f)*strength,.77f,rim);
        if(pulse)energy_core(p,.118f*strength,core,rim);
    }
    if(head<1)glint(prev,.34f,.29f,core);
    else {
        if(move==BD_ICE_BEAM)for(int j=0;j<6;j++) {
            int k=j*3&7;
            float w=.54f*strength;
            Pt p=P(b.x+w*dx[k],b.y+.31f*sinf(j*2.36f),b.z+w*dz[k]);
            gem(p.x,p.y,p.z,w*.19f,w*.56f,w*.16f,0xc0f5ff);
            gem(p.x,p.y,p.z,w*.19f,-w*.47f,w*.16f,0x39aeef);
        }
        burst_drops(b,unit_cycle(t*4.2f),.87f*strength,rim,false);
        glint(facing_point(b,0,0,.27f),strength*(.29f+.19f*sinf(t*59)),.254f,core);
    }
}
