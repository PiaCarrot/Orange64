// Leaves, whips and charged projectiles use the same projected endpoints
// as the elemental attacks. Make the long wind-ups visible from either side.
static void vine_whip(Pt a,Pt b,float t,float hit,bool big) {
    float reach=ease(t,0,hit)*(1-ease(t,hit,1));
    int vines=big?3:2;
    for(int j=0;j<vines;j++) {
        Pt prev=a;
        float direction=j?1.f:-1.f;
        float width=big?.11f:.068f;
        for(int i=1;i<=11;i++) {
            float u=i*(1.f/11);
            Pt p=line_point(a,b,u*reach);
            float arch=sinf(u*3.141593f);
            float sway=direction*(.17f+.81f*sinf(5.73f*t+u*.87f))*arch;
            float lift=(j==2?-.61f:.84f)*(1.f-.62f*reach)*arch;
            float tip=.84f*sinf(3.141593f*(t-hit))*u*reach;
            p.x+=cs*sway;p.z-=sn*sway;
            p.y+=lift-tip+.21f*sinf(u*7.33f-10*t)*arch;
            float w=(big?.123f:.075f)*(1-u*.67f);
            energy_strip(prev,p,width,w,0xceff66,0x14752e);
            width=w;
            prev=p;
        }
        if(reach>.89f)glint(prev,(big?.226f:.148f)*reach,.24f,0xf4ffd1);
    }
}

static void energy_ball(Pt a,Pt b,float t,float hit,int move) {
    bool bomb=move==BD_SEED_BOMB || move==BD_SLUDGE_BOMB;
    Color shade=0x0d49ed,core=0xaaffff,rim=0xffac4b;
    switch(move) {
        case BD_SHADOW_BALL:shade=0x361468;core=0x150e27;rim=0xbd6dff;break;
        case BD_ENERGY_BALL:shade=0x06b74a;core=0xfffea6;rim=0xbfff4e;break;
        case BD_SLUDGE_BOMB:shade=0x6a2887;core=0xbe408d;rim=0xe898ff;break;
        case BD_MOONBLAST:shade=0x9350f3;core=0xf9fdff;rim=0xff95de;break;
        case BD_MIST_BALL:shade=0x88ccd6;core=0xfff7ff;rim=0xfe95f3;break;
        case BD_SEED_BOMB:shade=0x664433;core=0xc98d48;rim=0xabeb72;break;
    }
    float gather=bomb?.08f:hit*.55f;
    float radius=(bomb?.217f:.36f)*ease(t,0,gather)*(1-ease(t,hit,1));
    float u=ease(t,gather,hit);
    Pt p=line_point(a,b,u);
    if(bomb)p.y+=u*(1-u)*3.37f;
    energy_core(p,radius,core,shade);
    if(!bomb) {
        float angle=22.7f*t;
        hoop(p,radius*1.12f,radius*.117f,.73f*sinf(angle),rim);
        hoop(p,radius*1.23f,radius*.134f,.95f*cosf(angle),shade);
        // The leading highlights wrap around the back of the orb.
        for(int i=0;i<4;i++) {
            float rot=angle+i*1.5707963f;
            float w=radius*(1.5f+2.21f*(1-ease(t,0,gather)));
            Pt end=facing_point(p,w*cosf(rot),w*sinf(rot),.31f*cosf(i*2.1f+angle));
            glint(end,.09f,.23f,rim);
        }
    }
    if(t>gather && t<hit)for(int j=1;j<=4;j++) {
        float v=fmaxf(0,u-.062f*j);
        Pt q=line_point(a,b,v);
        if(bomb)q.y+=3.37f*v*(1-v);
        q.x+=.062f*sinf(j*5.72f+t*9);
        q.z+=.113f*cosf(j*4.74f+t*11);
        energy_core(q,radius*(.69f-.13f*j),core,shade);
    }
    if(t>=hit) {
        float k=(t-hit)/(1-hit);
        hoop(p,k*.97f,.15f*(1-k),.24f,rim);
        burst_drops(p,k,.86f,rim,false);
    }
}
static void blade_leaf(Pt p,float radius,float angle,bool magic) {
    if(radius<.01f)return;
    float x=radius*cosf(angle),y=radius*sinf(angle);
    Pt head=facing_point(p,x,y,0),tail=facing_point(p,-x,-y,0);
    Pt a=facing_point(p,y*.44f,-x*.44f,radius*.21f);
    Pt b=facing_point(p,-y*.36f,x*.36f,-radius*.21f);
    tri(head,tail,a,magic?0xff9adb:0x1f9554);
    tri(head,tail,b,magic?0x9edaff:0xc4fa4f);
}
static void leaves(Pt a,Pt b,float t,float hit,int move) {
    bool storm=move==BD_LEAF_STORM,magic=move==BD_MAGICAL_LEAF;
    float strength=ease(t,0,.11f)*(1-ease(t,hit,1));
    int n=storm?25:magic?11:15;
    for(int i=0;i<n;i++) {
        float start=i*(hit*.54f/n);
        float u=ease(t,start+.10f,start+.42f);
        float angle=t*21+i*2.4f;
        float width=.52f+.16f*cosf(i*4.1f);
        float radius=(u<1?.18f:.12f)*strength;
        Pt p=line_point(a,b,u);
        if(storm) {
            float v=unit_cycle(i*.17f+t*2.05f);
            float r=width*(.52f+v);
            p.y+=v*1.34f-.45f;
            p.x+=r*cosf(angle);p.z+=r*sinf(angle);
        } else {
            p=facing_point(p,width*cosf(angle)*.81f,width*sinf(angle),.43f*cosf(i*7));
            if(magic && !(i&1))glint(p,radius*.65f,.32f,0xefe8ff);
        }
        blade_leaf(p,radius,angle*1.38f,magic);
    }
}
