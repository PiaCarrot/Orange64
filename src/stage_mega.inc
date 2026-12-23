// Projected effects use the same 42-degree lens as the actor. All light
// and shards are shaded triangles in the existing ring. No framebuffer
// readback, new texture pages, or permanent second model are needed.
static Pt mega_point(float x,float y) {
    return screen_at(x,y,12.f,.383864f);
}
static void mega_layer(int alpha) {
    submit();
    rdpq_mode_zbuf(false,false);
    rdpq_mode_alphacompare(0);
    if(alpha>=255) {
        rdpq_mode_blender(0);
        rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    } else {
        rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
        rdpq_set_prim_color(RGBA32(255,255,255,alpha));
        rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,SHADE),(0,0,0,PRIM)));
    }
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
}
static void mega_face(Pt a,Pt b,Pt c,Color x,Color y,Color z) {
    if(count>BATCH-3)submit();
    face(count,count+1,count+2);
    vertex(a,x);vertex(b,y);vertex(c,z);
}
static void mega_star(float x,float y,float w,float h,Color rim) {
    Pt center=mega_point(x,y);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        float u=i&1?.28f:1,v=j&1?.28f:1;
        mega_face(center,mega_point(x+dx[i]*w*u,y+dz[i]*h*u),
                         mega_point(x+dx[j]*w*v,y+dz[j]*h*v),0xffffff,rim,rim);
    }
}
static bool mega_vista(float t) {
    return (t>=.33f && t<.89f) || (t>=1.31f && t<2.25f);
}
static float mega_window(float t,float a,float b,float c,float d) {
    return ease(t,a,b)*(1-ease(t,c,d));
}
static void mega_backdrop(float t,bool zenith) {
    float pulse=mega_window(t,.14f,.33f,.88f,1.03f);
    float storm=mega_window(t,1.10f,1.31f,2.25f,2.41f);
    float shade=mega_window(t,.20f,.43f,.85f,1.13f)+mega_window(t,1.1f,1.36f,2,2.16f);
    if(pulse>0 || storm>0) {
        rdpq_mode_push();
        mega_layer((int)(255*(pulse+storm)));
        Color edge=zenith?0x15223a:pulse>0?0xf689c6:0x540d31;
        Color middle=zenith?0x45ffe0:pulse>0?0xfff7fc:0xe04792;
        float start=t*(pulse>0?2.5f:-1.4f);
        Pt center=mega_point(160,120);
        Pt prev=mega_point(160+215*cosf(start),120+215*sinf(start));
        for(int i=0;i<36;i++) {
            float a=start+(i+1)*.17453293f;
            Pt next=mega_point(160+215*cosf(a),120+215*sinf(a));
            unsigned k=seed(i,68)&127;
            Color tint=color_mix(edge,middle,k);
            Color dark=color_mix(tint,zenith?0x07021e:0x50042b,55+(i%3)*29);
            mega_face(center,prev,next,middle,i%3?tint:dark,dark);
            prev=next;
        }
        submit();rdpq_mode_pop();
    }
    // Preserve cutout alpha while darkening each actual model, including
    // any moving wings. The light state is restored at the end of the shot.
    if(shade>.001f) {
        full_daylight=false;
        light.actor=color_mix(light.actor,0x080010,(unsigned)(shade*256));
        light.bounce=color_mix(light.bounce,zenith?0x021211:0x0c0310,(unsigned)(shade*256));
    }
}
// A branching bolt with a colored corona around a thin, hot core.
static void mega_arc(float sx,float sy,float ex,float ey,float size,int key,Color corona) {
    float vx=ex-sx,vy=ey-sy,length=sqrtf(vx*vx+vy*vy);
    if(length<3 || size<.2f)return;
    float nx=-vy/length,ny=vx/length;
    float x[12],y[12];
    for(int i=0;i<12;i++) {
        float p=i/11.f;
        float j=(int)(seed(i,key)&63)-31;
        j*=4*p*(1-p)*.0091f*fminf(56.f,length*.41f);
        x[i]=sx+vx*p+nx*j;y[i]=sy+vy*p+ny*j;
    }
    for(int layer=0;layer<2;layer++) {
        Pt a=mega_point(sx+nx*size,sy+ny*size),b=mega_point(sx-nx*size,sy-ny*size);
        for(int i=1;i<12;i++) {
            float r=size*(.6f+(int)(seed(i,key+11)&15)*.042f)*(1-i*.052f);
            Pt c=mega_point(x[i]+nx*r,y[i]+ny*r),d=mega_point(x[i]-nx*r,y[i]-ny*r);
            gradient(a,b,d,c,layer?0xffffff:corona,layer?0xffefff:color_mix(corona,0xffffff,113));
            a=c;b=d;
        }
        size*=.27f;
    }
}
static void mega_storm(float t,bool zenith,int side) {
    Color ink=zenith?0x42ebd4:0xff249a;
    float wave=mega_window(t,.014f,.23f,.64f,.82f);
    int key=(int)(t*22);
    int sign=(side&1)?-1:1;
    float x=160-sign*180*(1-ease(t,.01f,.23f)),y=119+18*sinf(7*t);
    mega_layer(97);
    mega_arc(160-sign*173,193,x,y,23*wave,key,ink);
    mega_layer(195);
    mega_arc(160-sign*173,193,x,y,12*wave,key,ink);
    int n=1+(int)(ease(t,.18f,.56f)*6);
    for(int j=0;j<n;j++) {
        float a=2.3f*j+t*1.5f;
        float radius=205*ease(t,.15f+j*.038f,.46f+j*.039f);
        mega_arc(160+radius*cosf(a),120+radius*sinf(a),x,y,
                 wave*(j&1?6:11),key*11+j,ink);
    }
    mega_layer(140);
    mega_star(x,y,54*wave,53*wave,ink);
    mega_layer(240);
    mega_star(x,y,29*wave,21*wave,zenith?0x9bffe1:0xfface7);
}
static void mega_ribbons(float t,float amount,bool zenith,bool behind) {
    // Two twisting elliptical strips. Change the painter's order at the
    // tangent so that the shell can occlude the far half of each orbit.
    Color flare=zenith?0x34fbee:0xfe0a8f,edge=zenith?0x417cea:0x7f3ebe;
    float gather=ease(t,1.16f,1.49f),burst=ease(t,1.88f,2.32f);
    float radius=48+45*gather+145*burst;
    mega_layer((int)(amount*(behind?201:170)));
    for(int i=0;i<3;i++) {
        float a=1.24f-i*1.093f+.82f*sinf(5*t+i)+2.42f*(1-gather);
        float ca=cosf(a),sa=sinf(a);
        Pt l={0},r={0},m={0};
        for(int j=0;j<=16;j++) {
            float b=(behind?3.14159265f:0)+j*.19634954f;
            float f=sinf(b),g=cosf(b);
            float k=.54f+.46f*sinf(b*2+i*2-17*t);
            float w=(3+k*6)*(1-.57f*ease(t,1.51f,1.97f));
            float u=g*radius,v=f*radius*(.22f+.13f*i);
            float x=160+ca*u-sa*v,y=120+sa*u+ca*v+78*(1-gather);
            Pt nl=mega_point(x-w*sa,y+w*ca),nr=mega_point(x+w*sa,y-w*ca);
            Pt nm=mega_point(x,y);
            if(j) {
                gradient(l,nl,nm,m,i==2?edge:flare,0xfffdff);
                gradient(m,nm,nr,r,0xf7feff,i==1?edge:flare);
            }
            l=nl;r=nr;m=nm;
        }
    }
}

// Each strip shares its perimeter with the next. As cracks propagate,
// inset the triangles, then send the same pieces out on tumbling arcs.
static void mega_crystal(Pt a,Pt b,Pt c,int id,float t,float r,bool zenith) {
    Pt v[3]={a,b,c};
    Pt n=P((a.x+b.x+c.x)/3,(a.y+b.y+c.y)/3,(a.z+b.z+c.z)/3);
    if(n.z<-.005f)return;
    unsigned key=seed(id,204);
    float impact=1.62f+(key%3)*.12f;
    float open=ease(t,impact,impact+.046f);
    float jump=fmaxf(t-(1.944f+(key>>8&7)*.007f),0);
    float fade=ease(jump,.055f,.42f);
    float turn=jump*((int)(key>>16&31)-15),cs0=cosf(turn),sn0=sinf(turn);
    float shrink=(1-.087f*open-.23f*ease(t,1.88f,2.04f))*(1-fade);
    float distance=jump*(270+(key>>7&511));
    float u=n.x*(r+distance)+jump*((int)(key>>16&127)-64);
    float w=n.y*(r+distance)+jump*(691*jump-122);
    Color colors[3];
    Pt q[3];
    for(int i=0;i<3;i++) {
        float dx=(v[i].x-n.x)*shrink*r,dy=(v[i].y-n.y)*shrink*r;
        float x=160+u+dx*cs0-dy*sn0;
        float y=120+w+dy*cs0+dx*sn0;
        q[i]=mega_point(x,y);
        float l=.68f*n.z-.56f*n.y-.21f*n.x-.31f*v[i].y;
        Color base=zenith?0x142247:0x47213e;
        Color body=zenith?0x5bbdca:0xce9b8a;
        Color top=zenith?0xb2fff8:0xfff4ee;
        Color tone=color_mix(base,body,256*ease(l,-.18f,.72f));
        tone=color_mix(tone,top,256*ease(l,.64f,1.04f));
        if(v[i].z<.24f)tone=color_mix(tone,zenith?0x17f6da:0xffbbfa,143);
        colors[i]=color_mix(tone,0xffffff,256*fmaxf(fade,open*.46f));
    }
    mega_face(q[0],q[1],q[2],colors[0],colors[1],colors[2]);
}
static void mega_shell_3d(float t,bool zenith) {
    float breakage=ease(t,1.80f,2.05f);
    float r=(68+12*ease(t,1.51f,1.80f)+48*breakage)*ease(t,1.33f,1.52f);
    if(r<1)return;
    // A small bright core shows through the widening cracks.
    mega_layer(255);
    if(t<2.045f) {
        float k=r*.914f*(1-ease(t,1.978f,2.041f));
        Pt center=mega_point(160,120),prev=mega_point(160,120-k);
        for(int i=1;i<=18;i++) {
            float a=i*.34906585f;
            Pt next=mega_point(160+k*sinf(a),120-k*cosf(a));
            mega_face(center,prev,next,0xffffff,0xfff8fe,0xfff8fe);
            prev=next;
        }
    }
    Pt ring[2][11];
    float angle=.42f+(t-1.5f)*1.11f,tilt=t*.61f-.58f;
    float ct0=cosf(tilt),st0=sinf(tilt);
    for(int layer=0;layer<=6;layer++) {
        Pt *row=ring[layer&1],*last=ring[(layer&1)^1];
        for(int j=0;j<10;j++) {
            unsigned hash=seed(layer,j);
            float lat=(layer-3)*.5235988f;
            if(layer && layer<6)lat+=((int)(hash&31)-15)*.0085f;
            float a=angle+j*.6283185f+(layer&1)*.31f+((int)(hash>>5&31)-15)*.008f;
            float vertical=sinf(lat),x=cosf(lat)*sinf(a),z=cosf(lat)*cosf(a);
            row[j]=P(x*ct0-vertical*st0,vertical*ct0+x*st0,z);
        }
        row[10]=row[0];
        if(!layer)continue;
        for(int j=0;j<10;j++) {
            int k=layer*20+j*2;
            if(layer!=1)mega_crystal(last[j],last[j+1],row[j+!(layer&1)],k,t,r,zenith);
            if(layer!=6)mega_crystal(row[j],row[j+1],last[j+(layer&1)],k+1,t,r,zenith);
        }
    }
}
static void mega_prism(float t) {
    // Interlocking, tapered halves of the prism. The rotation makes
    // the thin edge turn into the full mark just before the cry settles.
    float k=mega_window(t,2.43f,2.69f,3.04f,3.27f);
    if(k<.01f)return;
    static const Color ramp[7]={0x5121a6,0xca36b3,0xff4863,0xffde19,0x94fa69,0x2bd0fd,0x5171ff};
    float x=160,y=63-38*k;
    float sx=k*(.27f+.73f*ease(t,2.50f,2.73f)),sy=k;
    mega_layer((int)(160*k));
    mega_star(x,y,49*k,29*k,0xd6f6ff);
    mega_star(x,y,23*k,31*k,0xffffff);
    mega_layer(255);
    // Draw a dark outer edge first so the warm and cool tips read on sky.
    for(int pass=0;pass<2;pass++)for(int i=0;i<2;i++) {
        float sign=i?-1:1;
        Pt l={0},r={0};
        Color old=0;
        for(int j=0;j<=12;j++) {
            float p=j/12.f,a=p*3.92699f-.81f;
            float u=sign*(cosf(a)*7.f-1.42f),v=sign*(p*19-14);
            float w=(sinf(3.14159f*p)*3.02f+.51f)+(pass?0:1.34f);
            Pt nl=mega_point(x+(u-w)*sx,y+v*sy),nr=mega_point(x+(u+w)*sx,y+v*sy);
            int index=(i?12-j:j);
            Color c=pass?ramp[index/2]:0x281444;
            if(j)gradient(l,r,nr,nl,old,c);
            old=c;l=nl;r=nr;
        }
    }
}
static void mega_burst(float t,bool zenith,int side) {
    if(t>=3.32f)return;
    rdpq_mode_push();
    if(t>.01f && t<.82f)mega_storm(t,zenith,side);
    float swirl=mega_window(t,1.10f,1.37f,2.07f,2.31f);
    if(swirl>.01f)mega_ribbons(t,swirl,zenith,true);
    if(t>=1.33f && t<2.42f)mega_shell_3d(t,zenith);
    if(swirl>.01f)mega_ribbons(t,swirl,zenith,false);
    float shine=mega_window(t,1.03f,1.21f,1.60f,1.86f)+mega_window(t,2.04f,2.12f,2.52f,3.17f);
    // Backlight the first wingbeat with a short white outward shock.
    float wave=mega_window(t,2.27f,2.42f,2.55f,2.92f);
    if(wave>0) {
        mega_layer((int)(154*wave));
        for(int i=0;i<22;i++) {
            unsigned k=seed(16,i);
            float a=i*.28559933f+t*.18f;
            float r=57+(k&31)+148*(t-2.27f);
            float u=cosf(a),v=sinf(a);
            float w=5+((k>>8)&15);
            mega_face(mega_point(160+u*r,120+v*r),
                      mega_point(160+u*219-v*w,120+v*219+u*w),
                      mega_point(160+u*219+v*w,120+v*219-u*w),
                      0xffffff,0xe7efff,0xfff7fd);
        }
    }
    if(shine>0) {
        mega_layer((int)(244*shine));
        for(int i=0;i<18;i++) {
            unsigned k=seed(37,i);
            float a=2.4f*i+.76f*t,r=(72+((k>>8)&63));
            if(t>=2)r*=.61f+(t-2)*.86f;
            float y=120+sinf(a)*r+(t<2?14:-46*(t-2));
            float size=shine*(4+3*sinf(16*t+i));
            mega_star(160+cosf(a)*r,y,size,1.38f*size,zenith?0x7bf6ed:i&1?0xafc6ff:0xffb7e8);
        }
    }
    if(!zenith)mega_prism(t);
    submit();rdpq_mode_pop();
}
