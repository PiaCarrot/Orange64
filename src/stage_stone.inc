// Chunky, bevelled pieces of the coast. Each uses the field's basalt
// tile, with the orientation of the lit face changing as the piece rolls.
static void rolling_rock(Pt p,float radius,float spin,int id,bool old) {
    if(radius<.025f)return;
    float ca=cosf(spin),sa=sinf(spin);
    Pt rim[3][4];
    for(int i=0;i<4;i++) {
        unsigned k=seed(i,id);
        float u=(i==0 || i==3?-1:1)*(.67f+.028f*(k&7));
        float v=(i<2?-1:1)*(.62f+.036f*(k>>6&7));
        for(int j=0;j<3;j++) {
            float scale=j==1?1.f:.54f+.028f*(k>>(12+j)&7);
            float x=radius*u*scale,z=radius*v*scale;
            float y=radius*((j-1)*.855f+.031f*((int)(k>>(4*j)&7)-4));
            float r=x*ca-y*sa;
            rim[j][i]=P(p.x+.84f*r+.54f*z,p.y+x*sa+y*ca,p.z+.84f*z-.54f*r);
        }
    }
    Color light=old?0xf6d1ff:0xffead0,shadow=old?0x8353d4:0x80504e;
    for(int j=0;j<2;j++)for(int i=0;i<4;i++) {
        int n=(i+1)&3;
        float h=(j?ca:-ca)*.61f+sa*(i==1?1.f:i==3?-1.f:0);
        int intensity=(int)(152+59*h);
        Color col=color_mix(shadow,light,intensity);
        tex(BASALT,1+i*3,j*12,19,17,rim[j+1][i],rim[j+1][n],rim[j][n],rim[j][i],
            col,shade(col,186));
    }
    for(int j=0;j<3;j+=2) {
        Color c=color_mix(shadow,light,(int)(156+(j-1)*91*ca));
        tex(BASALT,1,3,28,22,rim[j][0],rim[j][1],rim[j][2],rim[j][3],c,shade(c,229));
    }
}

static void chips(Pt p,float progress,float radius,int tag,bool flame) {
    if(progress<=0 || progress>=1)return;
    float u=progress;
    for(int j=0;j<6;j++) {
        unsigned h=seed(tag,j);
        int k=(j+(h>>6&3))&7;
        float r=radius*(.36f+u*(1.12f+.131f*(h&7)));
        float y=p.y*(1-u)+radius*u*(1-u)*(3.75f+.60f*(h>>9&7))+.06f;
        float size=radius*(.14f+.029f*(h>>12&7))*(1-u*u);
        float x=p.x+r*dx[k],z=p.z+r*dz[k];
        if(j&1)glint(P(x,y,z),size,.64f,flame?0xff9521:0xbd9371);
        else {
            gem(x,y,z,size,size*1.72f,size,flame?0xff7120:0xd19967);
            gem(x,y,z,size,-size*.94f,size,flame?0xc83715:0x775043);
        }
    }
}

// Slide is a series of impacts. Tomb leaves a ring of boulders in place
// until it closes, then releases the target on the final rock.
static void falling_rocks(Pt p,float height,float t,float hit,int side,bool tomb) {
    int n=tomb?5:7;
    for(int i=0;i<n;i++) {
        unsigned h=seed(side*19+313,i);
        bool last=i==n-1;
        float arrival=hit-(n-1-i)*(tomb?.145f:.093f)-(side==3 && !last?.044f:0);
        float u=(t-arrival)*(tomb?4.7f:3.84f)+1;
        if(u<0 || (!tomb && u>1.76f))continue;
        int k=(3*i+side*2)&7;
        float r=last?.06f:(.253f+.038f*(h&7));
        if(tomb && !last)r=.61f;
        float size=last?.445f:.206f+.021f*(h>>6&7);
        float v=fminf(u,1);
        float bounce=fmaxf(0,u-1);
        float lift=tomb?0:1.19f*bounce*(.76f-bounce);
        float weight=tomb?1-ease(t,hit,1):1-ease(bounce,.09f,.76f);
        float drift=r+(tomb?0:bounce*.54f);
        float x=p.x+dx[k]*drift,z=p.z+dz[k]*drift;
        float base=(last?height*.45f:0)+.77f*size;
        float y=base*weight+(1-v*v)*3.19f+lift;
        disc(x,.0547f,z,size*.96f*v*weight,size*.73f*v*weight,0x5c553c);
        rolling_rock(P(x+(1-v)*.29f,y,z),size*weight,4.3f*(tomb?v:u)+i,i,false);
        if(bounce>0 && bounce<.8f)chips(P(x,base*.71f,z),bounce*1.25f,size,i,false);
    }
}

static void thrown_rock(Pt a,Pt b,float t,float hit,int move) {
    bool old=move==BD_ANCIENTPOWER,big=move==BD_ROCK_WRECKER;
    int n=old?3:move==BD_ROCK_BLAST?2:1;
    for(int j=0;j<n;j++) {
        float contact=hit+(old?(j-2)*.107f:j*.29f);
        float begin=old?.20f+j*.06f:big?.46f:j*.29f;
        float u=fmaxf(0,(t-begin)/(contact-begin));
        float radius=(big?.55f:n==1?.362f:.207f)*ease(t,j*.04f,begin+.12f);
        if(u<1) {
            float arc=4*u*(1-u)*(big?.35f:old?.42f:n==2?.31f:.68f);
            float spread=old?(j-1)*(.88f-.8f*u):0;
            Pt p=P(a.x+(b.x-a.x)*u+cs*spread,a.y+(b.y-a.y)*u+arc,a.z+(b.z-a.z)*u-sn*spread);
            if(big || old)p.y+=.44f*(1-u);
            rolling_rock(p,radius,7*t+j*2.42f,j,old);
            if(old || big)glint(P(p.x+sn*radius,p.y,p.z+cs*radius),radius*.77f,.235f,old?0xd780ff:0xffd489);
        } else chips(b,(t-contact)*4.52f,radius,j,false);
    }
}

static void stone_spike(float x,float z,float w,float h,float lean_x,float lean_z,bool fire) {
    if(h<.025f)return;
    Pt tip=P(x+lean_x,h,z+lean_z);
    Color top=fire?0xfff692:0xf4eacc;
    static const Color earth[]={0xac7053,0x825b53,0x633740,0xae795a};
    for(int i=0;i<4;i++) {
        int k=2*i,l=(k+2)&7;
        Pt a=P(x+w*dx[k],.039f,z+w*dz[k]),b=P(x+w*dx[l],.039f,z+w*dz[l]);
        if(count>BATCH-3)submit();
        face(count,count+1,count+2);
        vertex(a,fire?0xc12019:earth[i]);vertex(b,fire?0xff9121:earth[i]);
        vertex(tip,shade(top,i==0?251:i==1?201:i==2?160:224));
    }
}
static void stone_edge(Pt p,float height,float t,float hit,bool fire) {
    for(int i=0;i<8;i++) {
        int k=(3*i)&7;
        float start=fire?(i%3)*.27f:i*.076f;
        float growth=ease(t,start,start+.104f)*(1-ease(t,fire?start+.18f:hit,fire?start+.42f:1));
        if(growth<.02f)continue;
        float r=(.62f+.15f*height)*(fire?.81f:1);
        float h=(.46f+.65f*height+.34f*(i%3))*growth;
        // Leave the face visible inside the ring even on the reaction cut.
        h*=1-.82f*ease(dx[k]*sn+dz[k]*cs,.24f,.93f);
        float x=p.x+dx[k]*r,z=p.z+dz[k]*r;
        float lean=fire?.13f*growth:-.28f*growth;
        stone_spike(x,z,(fire?.24f:.32f)*growth,h,dx[k]*lean,dz[k]*lean,fire);
        if(i%2==0)chips(P(x,.09f,z),(t-start)*4.13f,.23f,i,fire);
    }
}
static void broken_ground(Pt a,Pt target,float t,float hit,int move) {
    bool fissure=move==BD_FISSURE;
    // Chasms open in order from the stamping foot toward the other side.
    float vx=target.x-a.x,vz=target.z-a.z;
    float dist=sqrtf(vx*vx+vz*vz);
    if(dist<.01f)return;
    float ux=vx/dist,uz=vz/dist;
    int lanes=fissure?1:3;
    for(int n=0;n<lanes;n++) {
        Pt l=P(a.x,.047f,a.z),r=l;
        float m=n==0?0:n==1?1:-1;
        for(int j=1;j<=10;j++) {
            unsigned key=seed(j,n);
            float step=j*.126f;
            float u=t-(hit-.24f)*step-.11f;
            if(u<=0)break;
            float force=ease(u,0,.14f)*(1-ease(t,.77f,1));
            float drift=.19f*((int)(key&3)-1)+m*step*1.68f;
            float w=(fissure?.37f:.083f)*force;
            float x=a.x+step*vx+uz*drift,z=a.z+step*vz-ux*drift;
            Pt left=P(x-uz*w,.047f,z+ux*w),right=P(x+uz*w,.047f,z-ux*w);
            quad(l,r,right,left,0x562e28);
            l=left;r=right;
            if(u>.41f)continue;
            float piece=(fissure?.315f:.20f)*sinf(u*7.66f);
            stone_spike(x+uz*w*1.45f,z-ux*w*1.45f,piece,1.64f*piece,ux*piece,uz*piece,false);
            if(!(j%3) && u<.28f)chips(P(x,.072f,z),u*3.57f,.185f,j+n,false);
        }
    }
}
