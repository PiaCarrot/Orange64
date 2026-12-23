// A pressure front spreads into a broad cone. Each open section is a
// piece of the surface, with an independently moving crest rather than an
// entire repeated ring. The tail of each wave passes the victim's feet.
typedef struct {
    Pt from,to;
    float sx,sz;
} AirLine;
static AirLine air_line(Pt a,Pt b) {
    float dx=b.x-a.x,dz=b.z-a.z;
    float n=1.f/sqrtf(.001f+dx*dx+dz*dz);
    return (AirLine){a,b,dz*n,-dx*n};
}
static Pt air_at(AirLine ray,float along,float side,float height) {
    Pt p=line_point(ray.from,ray.to,along);
    p.x+=ray.sx*side;p.z+=ray.sz*side;p.y+=height;
    return p;
}
static void wind_front(AirLine ray,float r,float t,float time,AirInk ink,bool sea,bool sand) {
    float front=1.47f*ease(t,0,.65f);
    float fade=ease(t,.005f,.13f)*(1-ease(t,.78f,1));
    for(int lane=0;lane<8;lane++) {
        float u=unit_cycle(t*1.68f+lane*.38197f);
        float base=front*(.36f+.64f*u);
        float spread=(.13f+base*.87f)*r;
        float angle=lane*2.39996f+time*(lane&1?8:6.3f);
        float alpha=fade*u*(1-u)*765;
        if(count>BATCH-33)submit();
        for(int j=0;j<=10;j++) {
            float v=j*.1f,s=4*v*(1-v);
            float a=angle+2.18f*v,side=cosf(a),up=sinf(a);
            float along=base-.19f*(1-v);
            float lift=spread*(up+.19f);
            Pt high=air_at(ray,along,spread*side,lift);
            Pt low=air_at(ray,along-s*(.13f+.091f*u),.78f*spread*side,.81f*lift);
            air_edge(low,high,ink,(int)(alpha*s),j);
        }
    }
    // Flattened streaks cross the space between the two actors. The wake
    // makes their direction and the width of the cone apparent from above.
    for(int lane=0;lane<18;lane++) {
        float u=unit_cycle(time*1.54f+lane*.38197f)*front;
        float a=lane*2.4f+time*6.06f;
        float w=(.10f+u*.87f)*r;
        float width=w*cosf(a),height=w*(sinf(a)+.19f);
        Pt p=air_at(ray,u,width,height);
        if(lane%3==0) {
            float len=.14f+.053f*(lane&3);
            Pt q=air_at(ray,fmaxf(0,u-len),width*.92f,height-.053f);
            energy_strip(q,p,.002f,.019f*fade,0xd9ffef,0x529aaa);
        } else {
            bool leaf=!sand && !sea;
            Color color=sea?0xb0f4ff:sand?0xeac477:lane&1?0xadf048:0xffcf48;
            air_fleck(p,fade*(.057f+.019f*(lane&3)),time*14+lane*.94f,color,leaf);
        }
    }
    Pt foot=air_at(ray,fminf(.98f,front),0,0);
    foot.y=.019f;
    air_floor(foot,r*(.61f+.29f*front),time*12.f,fade,ink);
}
static void wind_flurry(AirLine ray,float r,float t,float hit,float time,AirInk ink,bool full) {
    float fade=ease(t,0,.15f)*(1-ease(t,.83f,1));
    float advance=ease(t,.01f,hit*.86f);
    // Curls of blowing powder, sheared near the ground. The slow layer
    // stays below the fast leading tips even as the moving lens turns.
    int lanes=full?9:4;
    for(int i=0;i<lanes;i++) {
        unsigned n=seed(i,94);
        float u=unit_cycle(time*(full?.84f:.97f)+i*.38f);
        float factor=fade*4*u*(1-u);
        float k=((int)(n&7)-3)*.18f;
        float side=((int)(n>>8&15)-7)*.14f;
        float lead=(.27f+1.19f*u)*advance;
        if(count>BATCH-27)submit();
        for(int j=0;j<=8;j++) {
            float v=.125f*j,curve=4*v*(1-v),along=fmaxf(0,lead-(1-v)*.77f);
            float a=6*v+i+time*4.5f;
            float w=along*(full?1.47f:.97f)*r;
            float lift=w*(k+.12f*sinf(a));
            Pt high=air_at(ray,along,w*(side+.25f*cosf(a)),lift);
            Pt low=high;
            low.y-=curve*(full?.39f:.24f);
            air_edge(low,high,ink,(int)(factor*curve*(full?117:161)),j);
        }
    }
    // Angular falling ice has a fixed leading bevel and a short trail
    // behind the point. Blizzard fans far past the normal hit area.
    for(int i=0;i<(full?55:26);i++) {
        unsigned k=seed(19,i);
        float u=unit_cycle(time*(1.1f+.071f*(k&15))+i*.38197f);
        float alpha=fade*4*u*(1-u);
        float q=u*1.67f*advance;
        float cone=r*(full?.42f+.93f*q:.18f+.63f*q);
        float side=cone*((int)(k>>8&127)-63)/62.f;
        float h=cone*((int)(k>>16&127)-57)/60.f+.37f*(1-u);
        Pt p=air_at(ray,q,side,h);
        if(p.y<=.025f)continue;
        float size=alpha*(.058f+(k>>24&7)*.015f);
        if(i%4==1)glint(p,size,.32f,0xbbf8ff);
        else if(i%3)air_fleck(p,size,11.f*time+i,ink.debris,false);
        else {
            Pt tail=air_at(ray,q-.14f*alpha,side*.9f,h+.13f);
            energy_strip(tail,p,0,size*.29f,0xffffff,0x76c6ff);
        }
    }
    if(full) {
        Pt p=ray.to;p.y=.012f;
        air_floor(p,r*(.74f+.54f*advance),-time*10,fade*advance,ink);
    }
}
// Rising, offset sheets carry heat from the ground. The moving air has
// high yellow edges and low red-orange troughs, with sparks that float up.
static void wind_heat(AirLine ray,float r,float t,float hit,float time,AirInk ink) {
    float advance=ease(t,.01f,hit*.87f);
    float fade=ease(t,0,.18f)*(1-ease(t,.78f,1));
    for(int i=0;i<9;i++) {
        float u=unit_cycle(time*.94f+i*.38197f),along=advance*(.02f+1.46f*u);
        float radius=r*(.13f+along*.97f);
        float lane=i*.86f+time*4.f;
        float lift=(.03f+1.51f*u)*(.61f+.22f*sinf(lane));
        if(count>BATCH-39)submit();
        for(int j=0;j<=12;j++) {
            float v=(j-6)*(1.f/6.f),s=1-v*v,h=lane+v*5.f;
            float width=v*radius;
            float q=along-.16f*v*v;
            Pt p=air_at(ray,q,width,0);
            p.y=p.y*(1-advance*.83f)+.37f*s+lift+radius*(.16f*sinf(h)-.21f*v*v);
            Pt low=air_at(ray,q-.16f*s,width*.91f,0);
            low.y=p.y-s*(.16f+.32f*along);
            air_edge(low,p,ink,(int)(s*fade*u*(1-u)*686),j);
        }
    }
    for(int i=0;i<32;i++) {
        unsigned k=seed(i,133);
        float u=unit_cycle((.74f+.025f*(k&15))*time+i*.382f);
        float along=(.068f+1.25f*u)*advance;
        float width=((int)(k>>4&31)-15)*.065f*r*along;
        Pt p=air_at(ray,along,width,0);
        p.y=p.y*(1-advance)+.04f+u*u*(.53f+.19f*(k>>12&15));
        Pt tail=air_at(ray,along-.083f,width*.9f,0);tail.y=fmaxf(.039f,p.y-.1f);
        float w=.146f*fade*u*(1-u);
        if(i%4)energy_strip(tail,p,.004f,w,0xffe982,0xeb3e04);
        else glint(p,w*2,.4f,0xffaf19);
    }
}
// Circling streamers surround the target at the end of a shorter gust.
// The Silver Wind scales catch the light as they roll. Ominous Wind has
// a lower, curving path with unfurling violet wisps above the ground.
static void wind_stream(AirLine ray,float r,float t,float hit,float time,AirInk ink,
                        unsigned move,bool water,bool sand) {
    bool night=move==BD_OMINOUS_WIND,silver=move==BD_SILVER_WIND;
    float fade=ease(t,.01f,.17f)*(1-ease(t,.8f,1));
    float u=ease(t,.02f,hit);
    float spin=time*(night?-6.f:9.4f);
    for(int lane=0;lane<(night?5:3);lane++) {
        float tip=fminf(1.35f,(1.15f-.049f*lane)*u);
        float end=tip*(.18f*lane+.6f*ease(t,hit-.23f,.99f));
        float phase=lane*2.39996f+spin;
        if(count>BATCH-45)submit();
        for(int j=0;j<=14;j++) {
            float v=j/14.f,along=end+(tip-end)*v;
            float wave=phase-(night?3.9f:silver?6.2f:4.9f)*along;
            float w=(.091f+.78f*along)*r;
            float dx=w*cosf(wave);
            float dy=w*sinf(wave)*(night?.53f:.85f);
            Pt p=air_at(ray,along,dx,dy);
            if(night)p.y=fmaxf(.08f,p.y-.58f*sinf(v*3.14159f));
            float k=4*v*(1-v);
            Pt q=air_at(ray,along-.083f*k,dx*.74f,dy);
            q.y=p.y-k*(night?.47f:.235f);
            air_edge(q,p,ink,(int)(212*k*fade),j);
        }
    }
    for(int i=0;i<(silver?29:17);i++) {
        float phase=unit_cycle(time*.92f+i*.38197f),along=phase*u;
        float a=i*2.4f+spin;
        float q=r*along;
        Pt p=air_at(ray,along+.12f*u,cosf(a)*q,sinf(a)*q+.13f);
        float scale=fade*4*phase*(1-phase);
        if(silver) {
            if(i%3)glint(p,scale*(.093f+.067f*sinf(i+time*19)),.24f,i&1?0xc9e8ff:0xfce8a6);
            else air_fleck(p,scale*.09f,spin+i,0xe8faff,false);
        } else if(night) {
            Pt tail=air_at(ray,along-.023f,cosf(a)*q-.04f,sinf(a)*q+.25f);
            energy_strip(tail,p,0,.11f*scale,0xe3a1ff,0x5c248e);
        } else air_fleck(p,.12f*scale,spin+i,water?0xcbfaff:sand?0xdfb465:i&1?0x87d030:0xdce34a,!water&&!sand);
    }
}
