// The logo and the Press A prompt share the camera's vertical travel.
static int opening_title_offset(float launch) {
    return (int)(163*ease(launch,.12f,1.88f)+.5f);
}
static void title_sky(float t) {
    static const struct {float slope;Color color;} band[]={
        {-.88f,0x0877b3},{-.055f,0x8de2ff},{.043f,0xfffbe0},{.207f,0x78d6ff},
        {.38f,0x41b0fa},{.67f,0xbbe6ff},{.92f,0xe6f7ff},{1.61f,0x298ddf}
    };
    ocean_solid(false);
    float z=eye_z-48;
    for(unsigned i=1;i<sizeof(band)/sizeof(*band);i++) {
        float a=eye_y+48*band[i].slope,b=eye_y+48*band[i-1].slope;
        gradient(P(eye_x-68,a,z),P(eye_x+68,a,z),P(eye_x+68,b,z),P(eye_x-68,b,z),
                 band[i].color,band[i-1].color);
    }
    {
        Pt sun=P(eye_x,eye_y+5.26f,eye_z-54);
        ocean_blend(false);
        ocean_fan(sun,30,27,0xffedac,193,0);
        ocean_fan(sun,13,12,0xfff6cc,255,0);
        ocean_fan(sun,6.5f,6.5f,0xfffffb,255,255);
        ocean_clouds(t,true);
        ocean_blend_end();
    }
}

static void title_island(int sign,float d,float shore,float width,float size,bool distant) {
    // Shape the headland in depth as well as height. The irregular line
    // of the inner sand spit catches the light between passing swells.
    static const uint8_t hills[]={0,5,13,12,17,23,21,29,35,31,35,27,25,18,23,15};
    for(int i=0;i<16;i++) {
        unsigned f=seed(i+21,sign);
        float u=i/15.f;
        float x=origin_x+sign*(shore+width*u),z=eye_z-d;
        int j=sign<0 || i<2?i:i+(i&1?-1:1);
        float bank=2.7f*u+.06f*(f&31),h=size*hills[j]/35.f;
        float edge=.15f+size*.031f+((f>>9)&15)*.013f;
        int k=count;
        Color summit=distant?0x60af96:0x75b657;
        Color slope=distant?0x388b86:0x247354;
        vertex(P(x,h+edge,z-1.8f),shade(summit,210+((f>>6)&31)));
        vertex(P(x,h*.34f+edge,z+bank),shade(slope,217+((f>>3)&31)));
        vertex(P(x,edge,z+bank+.71f),0xaac35a);
        vertex(P(x,-.31f,z+bank+1.77f),0xffdf8a);
        if(i)for(int j=0;j<3;j++) {
            int a=k+j;
            face(a,a+1,a-4);face(a+1,a-4,a-3);
        }
    }
    submit();
}

static void title_shores(float t) {
    ocean_solid(true);
    title_island(-1,52,7.9f,28,4.13f,true);
    title_island(1,58,9.74f,31,4.5f,true);
    title_island(-1,33,8.1f,14,3.22f,false);
    title_island(1,36,8.8f,16,3.51f,false);
    // Slim palms on the nearest coves stay clear of the lettering.
    for(int i=0;i<8;i++) {
        float x=origin_x+(i<4?-1:1)*(9.98f+1.74f*(i&3));
        float z=eye_z-(i<4?30:33)+.37f*dx[i];
        float h=1.78f+.54f*dz[(i+1)&7]+.23f*(i&3);
        float u=x+.61f*dx[(3*i+1)&7];
        gradient(P(u-.06f,h,z),P(u+.06f,h,z),P(x+.13f,.15f,z),P(x-.13f,.15f,z),0x426d36,0x68502e);
        for(int j=0;j<5;j++) {
            int q=(i+3*j)&7;
            float a=dx[q],b=dz[q];
            float w=.34f*wave_sin(t*1.6f+i+j);
            Pt p=P(u+a*.65f,h+.32f+.24f*w,z+b*.69f);
            Pt r=P(p.x+.17f*b,p.y-.17f,p.z-.17f*a);
            Color green=j&1?0x498a36:0x66b949;
            tri(P(u,h,z),p,r,green);
            tri(p,r,P(u+1.25f*a,h-.19f+w,z+1.29f*b),green);
        }
    }
}

// Concentric rings follow each landing and break around the floating tail.
// The first impulse also throws up a short crown of droplets.
static void title_splash(float x,float z,float t,float phase,float size) {
    ocean_blend(true);
    for(int i=0;i<2;i++) {
        float a=weather_phase(phase+.5f*i);
        float r=size*(.44f+a*.96f),w=.14f*size*(1-a);
        if(count>BATCH-16)submit();
        int k=count;
        for(int j=0;j<8;j++) {
            float u=x+r*dx[j],v=z+r*dz[j];
            float y=ocean_swell(u,v,t)+.096f;
            sky_point(garden_point(u,y,v),0xffffff,235*(1-a));
            sky_point(garden_point(u+w*dx[j],y-.027f,v+w*dz[j]),0xa8ffff,120*(1-a));
            int p=k+2*j,q=k+2*((j+1)&7);
            face(p,p+1,q);face(p+1,q,q+1);
        }
    }
    float impulse=weather_phase(phase);
    if(impulse<.64f)for(int i=0;i<12;i++) {
        float a=impulse*1.5625f,force=4*a*(1-a);
        float r=size*(.34f+.81f*a);
        unsigned f=seed(61,i);
        float y=.14f+size*(.21f+.025f*(f&31))*force;
        float u=x+r*dx[i&7],v=z+r*dz[i&7];
        float w=force*.071f;
        if(count>BATCH-3)submit();
        int k=count;
        sky_point(garden_point(u-w,y,v),0x99faff,216);
        sky_point(garden_point(u+w,y,v),0xe0ffff,216);
        sky_point(garden_point(u,y+3*w,v),0xffffff,255);
        face(k,k+1,k+2);
    }
    ocean_blend_end();
}

static void opening_title(Game *g,surface_t *surface,float t,float launch) {
    float cycle=fmodf(t,12.8f),tilt=ease(launch,.12f,1.88f);
    bool show=launch<1.22f && (launch>=0 || (cycle>=2 && cycle<=10.9f));
    if(launch<1.22f)monster_load(2,BD_MARILL,false);
    else monster_load_field(2,BD_DRAGONITE,false);
    float pitch=.047f-.53f*tilt;
    float x=.18f*wave_sin(.48f*t),z=8.3f+.12f*wave_sin(.77f*t);
    float y=1.88f+.042f*wave_sin(t*1.18f);
    LightSet prior=light;
    bool daylight=full_daylight;
    full_daylight=true;
    arena_pages=0;
    begin_stage(g,surface,P(x,y-8*sinf(pitch),z-8*cosf(pitch)),0,pitch,8,46,false);
    clock_s=t;
    title_sky(t);
    if(tilt<1) {
        title_shores(t);
        ocean_surface(t,true);
    }
    begin_models();
    if(show) {
        float arrive=ease(cycle,2.16f,2.96f)-ease(cycle,9.83f,10.61f);
        float jump=ease(launch,0,.26f)-ease(launch,.26f,.78f);
        float phase=cycle*.83f+.32f;
        float hop=fmaxf(0,wave_sin(phase*6.283185f));
        float u=1.17f-.92f*ease(cycle,3,8)+.23f*wave_sin(cycle*1.11f);
        float v=1.39f+.38f*wave_sin(cycle*1.43f);
        float h=-1.8f+arrive*(1.38f+.35f*hop+.077f*wave_sin(t*2.9f));
        h+=jump*(.37f+1.29f*(1-arrive));
        float bank=.19f*wave_sin(phase*6.283185f-.74f);
        monsters_bank_rider(bank,.22f+.23f*wave_sin(phase*6.283185f-1.24f),.65f,0);
        monster_draw(2,u,h,v,-.71f+.34f*wave_sin(cycle*1.32f),1.51f,t*1.27f);
        if(arrive>0 || jump>0)title_splash(u,v,t,phase+.49f,.96f);
    }
    if(launch>=1.88f) {
        float leg=launch-2.79f;
        float u=-10.68f*leg;
        float v=-1.34f+1.34f*leg;
        float h=7.77f+.35f*wave_sin(5*leg);
        monsters_bank_rider(.18f*wave_sin(leg*3.64f),-.05f,1.14f,0);
        monsters_flight(.45f);
        monster_draw(2,u,h,v,-1.29f,3.22f,launch*.96f);
    }
    finish_display();
    light=prior;
    full_daylight=daylight;
}
