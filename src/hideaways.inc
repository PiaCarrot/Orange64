// Both secret landings share a small walkable clearing. Use the battle
// camera's sand, grass, palms and reef stone at their ordinary field scale.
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
static void sky_orange(float x,float z,float k) {
    // A big navel orange with a folded pair of leaves. Hide the sparkle
    // as Orange reaches for it so the hand and the fruit stay readable.
    float y=.36f+.033f*wave_sin(4.1f*clock_s);
    float w=.34f*k;
    disc(x,.023f,z,w*.86f,w*.74f,0x79501e);
    float h=y+w*.65f;
    ripe_berry(P(x,y,z),w,0xff7306);
    for(int i=-1;i<=1;i+=2) {
        Pt a=P(x,h,z),b=P(x+i*w*.54f,h+w*.50f,z-w*.24f);
        Pt c=P(x+i*w*1.26f,h+w*.52f,z+w*.19f),d=P(x+i*w*.49f,h+w*.22f,z+w*.24f);
        tri(a,b,c,0x8dea28);tri(a,c,d,0x368724);
    }
    if(k<.94f)return;
    for(int j=0;j<2;j++) {
        float f=weather_phase(10+clock_s*.74f+j*.5f);
        float r=4*f*(1-f)*.156f;
        float u=x+(j?-.41f:.48f),v=y+.18f+f*.548f;
        for(int i=0;i<8;i+=2) {
            int t=(i+1)&7,s=(i+7)&7;
            tri(P(u+dx[i]*r,v+dz[i]*1.43f*r,z),P(u+dx[t]*.24f*r,v+dz[t]*.24f*r,z),
                P(u+dx[s]*.24f*r,v+dz[s]*.24f*r,z),0xffffcd);
        }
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
static void secret_frame(const Game *g,surface_t *surface,Pt *feet,Pt *rider) {
    const Mount *m=&g->mount;
    bool beach=m->kind==RIDE_COVE;
    begin_stage(g,surface,P(m->dx*.68f,.95f,m->dz*.72f),0,beach?.322f:.459f,10.33f,54,true);
    travel_fog(light.fog,16,46);
    if(beach)hangar_cove();else canopy_grove();
    landing_ground(beach);
    *feet=P(origin_x-2,0,origin_z+2.5f);
    *rider=P(origin_x+m->dx,0,origin_z+m->dz);
    Color shadow=beach?0xb19a79:0x4f8225;
    disc(feet->x,.024f,feet->z,.92f,.51f,shadow);
    disc(rider->x,.032f,rider->z,.414f,.283f,shadow);
    float orange=!(m->fruit&(beach?1:2))?1:fminf(1,fmaxf(0,(m->alert-2.24f)*9.f));
    if(orange>0)sky_orange(origin_x+2,origin_z-2,orange);
}
