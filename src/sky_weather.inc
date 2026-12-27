// Field weather only. All weather textures fit in one TMEM load. The sky
// uses fixed celestial bearings. Nearby flecks occupy ground-aligned cells,
// so turning Orange around doesn't drag them along with the camera.
#include "weather_art.inc"

#define WX_COMPACT __attribute__((noinline,optimize("Os")))
static uint16_t wet_inks[256] __attribute__((aligned(16)));
static Color weather_tint;
static int weather_lift;

// Use one palette pass even when a storm or starfall overlays the moon.
// Preserve any lightning lift from weather_light().
static WX_COMPACT void moon_light(bool cave) {
    if(!sky_weather)weather_lift=0;
    weather_tint=cave?0xffae73:0xff9db8;
    if(cave)return;
    full_daylight=false;
    light.horizon=color_mix(light.horizon,0xb13950,176);
    light.fog=color_mix(light.fog,0x8f3156,153);
    light.sky=color_mix(light.sky,0x581936,181);
    light.zenith=color_mix(light.zenith,0x290f32,183);
    light.cloud=color_mix(light.cloud,0xaf4968,174);
    light.moon=0xff7958;
    light.ambient=color_mix(light.ambient,0x4c0e27,165);
    light.actor=color_mix(light.actor,0xffb6ad,117);
    light.water=color_mix(light.water,0x963480,168);
    light.reflection=color_mix(light.reflection,0x491747,186);
}

static WX_COMPACT uint16_t *weather_ground(void) {
    uint16_t *src=light_palette();
    if(weather_tint==0xffffff && !weather_lift)return src;
    int r=(weather_tint>>16)+1,g=((weather_tint>>8)&255)+1,b=(weather_tint&255)+1;
    for(int i=0;i<256;i++) {
        unsigned c=src[i];
        int a=((c>>11)*r>>8)+weather_lift;
        int m=(((c>>6)&31)*g>>8)+weather_lift;
        int l=(((c>>1)&31)*b>>8)+weather_lift;
        wet_inks[i]=((a<32?a:31)<<11)|((m<32?m:31)<<6)|((l<32?l:31)<<1)|(c&1);
    }
    data_cache_hit_writeback(wet_inks,sizeof(wet_inks));
    return wet_inks;
}

// Apply the transient grade to a copy of the active time palette. Leave
// the clock's transition and its two source palettes untouched.
static WX_COMPACT void weather_light(void) {
    const FieldWeather *w=sky_weather;
    int k=(int)(w->strength*256);
    weather_tint=0xffffff;
    weather_lift=0;
    if(w->visible==SKY_STARFALL) {
        light.horizon=color_mix(light.horizon,0x3b86aa,k*3/4);
        light.sky=color_mix(light.sky,0x11244a,k);
        light.zenith=color_mix(light.zenith,0x061331,k);
        light.fog=color_mix(light.fog,0x327291,k/2);
        light.cloud=color_mix(light.cloud,0x355a88,k/2);
        light.reflection=color_mix(light.reflection,0x062133,k*2/3);
        return;
    }
    if(w->visible==SKY_SNOW)return;
    bool sun=w->visible==SKY_SUN;
    bool sand=w->visible==SKY_SAND;
    bool fog=w->visible==SKY_FOG;
    bool storm=w->visible==SKY_STORM;
    if(sun) {
        float pulse=.5f+.5f*wave_sin(w->age*3.14159f);
        k=(int)(k*(.46f+.54f*pulse));
        light.horizon=color_mix(light.horizon,0xffe1a1,k/2);
        light.sky=color_mix(light.sky,0xffeac0,k/4);
        light.fog=color_mix(light.fog,0xffe29c,k/3);
        light.ambient=color_mix(light.ambient,0x371c00,k/2);
        light.leaf_shade=color_mix(light.leaf_shade,0x492309,k/2);
        weather_lift=k/83;
        full_daylight=false;
        return;
    }
    unsigned value=256-light.stars*3/5;
    Color haze=shade(sand?0xe0b06a:fog?0xb2c6d2:storm?0x748da3:0x89a7b7,value);
    Color high=shade(sand?0x90714a:fog?0x8ba4b3:storm?0x263554:0x4a6686,value);
    Color tint=sand?0xffd193:fog?0xd1deec:storm?0x889ec6:0x9cb6d4;
    if(storm) {
        // The original storm waits at least eight seconds between pulses.
        // Keep the flash in the clouds and let it decay over half a second.
        float t=w->age-(int)(w->age/11.7f)*11.7f-8.8f;
        if(t>0 && t<.5f) {
            int flash=(int)(209*ease(t,0,.09f)*(1-ease(t,.09f,.50f)));
            high=color_mix(high,0xe4f3ff,flash);
            haze=color_mix(haze,0xe5efff,flash/2);
        }
    }
    light.horizon=color_mix(light.horizon,haze,k);
    light.fog=color_mix(light.fog,haze,k);
    light.ridge_base=color_mix(light.ridge_base,haze,k);
    light.ridge=color_mix(light.ridge,haze,fog?k:k/2);
    light.ridge_shade=color_mix(light.ridge_shade,haze,fog?k:k/2);
    light.zenith=color_mix(light.zenith,high,k);
    light.sky=color_mix(light.sky,color_mix(high,haze,61),k);
    light.cloud=color_mix(light.cloud,haze,k);
    light.cloud_low=color_mix(light.cloud_low,high,k);
    light.stars=light.stars*(256-k)>>8;
    light.sunset=light.sunset*(256-k)>>8;
    light.sunrise=light.sunrise*(256-k)>>8;
    light.moon=light.moon*(256-k)>>8;
    weather_tint=color_mix(0xffffff,tint,k);
    light.stone=color_mix(light.stone,tint,value*k>>8);
    light.leaf=color_mix(light.leaf,tint,value*k>>8);
    light.water=color_mix(light.water,high,k/2);
    light.actor=color_mix(light.actor,tint,value*k>>9);
    full_daylight=false;
}

static void weather_visibility(void) {
    int style=sky_weather->visible;
    int cut=style==SKY_FOG?42:style==SKY_SAND?32:style==SKY_STORM?23:
            style==SKY_RAIN || style==SKY_HAIL?15:0;
    if(!cut)return;
    float distance=cut*sky_weather->strength;
    float air=(field_limit-FAR_DRAW)*(1.f-sky_weather->strength);
    t3d_fog_set_range(SCALE*(16.f+.25f*air-distance*.30f),SCALE*(64.f+air-distance));
}

static void weather_texture(bool depth) {
    rdpq_mode_alphacompare(5);
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_mode_combiner(RDPQ_COMBINER1((PRIM,SHADE,TEX0,SHADE),(TEX0,0,SHADE,0)));
    rdpq_set_prim_color(RGBA32(255,255,255,255));
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT|
                            (depth?T3D_FLAG_DEPTH:0));
    surface_t tile=surface_make_linear((void*)weather_art,FMT_I4,64,128);
    rdpq_tex_upload(TILE0,&tile,NULL);
}

static inline void weather_point(Pt p,int u,int v,Color c,int alpha) {
    int16_t *uv=t3d_vertbuffer_get_uv(vtx,cursor+count);
    uv[0]=u*32+8;uv[1]=v*32+8;
    sky_point(p,c,alpha);
}

// Upper and lower centers, world-space half-width and two vertex colors.
static __attribute__((noinline)) void weather_quad(Pt a,Pt b,float du,float dv,int u,int v,int r,int h,
                         Color top,Color bottom,int opacity) {
    if(opacity<5)return;
    if(count>BATCH-4)submit();
    weather_point(P(a.x+du,a.y,a.z+dv),r,v,top,opacity);
    weather_point(P(b.x+du,b.y,b.z+dv),r,h,bottom,opacity);
    weather_point(P(a.x-du,a.y,a.z-dv),u,v,top,opacity);
    weather_point(P(b.x-du,b.y,b.z-dv),u,h,bottom,opacity);
}

static inline float weather_phase(float t) {return t-(int)t;}

static WX_COMPACT void starfall_sky(float strength) {
    float time=sky_weather->age;
    weather_texture(false);
    rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,SHADE),(TEX0,0,SHADE,0)));
    // Long, soft folds in the upper sky. The lower edge ripples slowly.
    for(int i=0;i<SKY_SIDES;i+=2) {
        const SkyEdge *e=&sky_ring[i];
        float a=e->x/84,b=e->z/84;
        if(a*sn+b*cs<.31f)continue;
        float drift=10*wave_sin(time*.127f+i*7.2f);
        float x=eye_x-e->x+b*drift,z=eye_z-e->z-a*drift;
        float low=eye_y+(sky_battle?-2.8f:2.4f)+3*wave_sin(time*.34f+i);
        float span=(sky_battle?29:42)+6*wave_sin(time*.174f+i*.41f);
        float width=(i&2?-1:1)*55.f;
        Color coral=(i%3==1)?0xb47af8:0xff6187;
        Color aqua=(i%3==1)?0x17ccf4:0x34f2a1;
        int alpha=(int)((224+22*wave_sin(.57f*time+i))*strength);
        Pt p=P(x,low+span,z);
        Pt q=P(x,low+span*.67f,z);
        Pt r=P(x,low+span*.46f,z);
        Pt s=P(x,low,z);
        Color blush=color_mix(coral,0xffdfda,60);
        weather_quad(p,q,b*width,-a*width,0,0,63,21,coral,blush,alpha);
        weather_quad(q,r,b*width,-a*width,0,21,63,34,blush,aqua,alpha);
        weather_quad(r,s,b*width,-a*width,0,34,63,63,aqua,0xeafaaf,alpha);
    }
    submit();
    // Use a white-hot core, two asymmetric luminous tails and a small
    // lean. Each track is fixed to the sky even with the camera in orbit.
    rdpq_mode_combiner(RDPQ_COMBINER1((PRIM,SHADE,TEX0,SHADE),(TEX0,0,SHADE,0)));
    static const Color hues[]={0xffce59,0x5dacff,0x86e9ff,0xffe5ab,0xb8b1ff};
    for(int i=0;i<SKY_SIDES;i++) {
        const SkyEdge *a=&sky_ring[i],*b=&sky_ring[(i+1)%SKY_SIDES];
        if((a->x+b->x)*sn+(a->z+b->z)*cs<100.f)continue;
        for(int j=0;j<9;j++) {
            unsigned bits=seed(90+i,83+j);
            float t=weather_phase(time*(.139f+(bits&63)*.0018f)+((bits>>8)&255)/256.f);
            float u=(j+.11f+((bits>>16)&63)*.012f)/9;
            float x=a->x+(b->x-a->x)*u,z=a->z+(b->z-a->z)*u;
            float d=x*sn+z*cs;
            if(d<64)continue;
            float y=40+((bits>>23)&15)*.73f-t*44;
            if(sky_battle)y=y*.67f-1.8f;
            if(y*(ct+st*VIEW_TAN)>d*(ct*VIEW_TAN-st)+5)continue;
            float len=12+((bits>>26)&31)*.43f;
            float slope=len*(.1f+((bits>>8)&7)*.014f);
            float width=.173f*len;
            float xx=eye_x-x,zz=eye_z-z;
            Pt p=P(xx-z/84*slope,eye_y+y+.84f*len,zz+x/84*slope);
            Pt q=P(xx,eye_y+y-.16f*len,zz);
            int alpha=(int)(strength*(162+(bits%94))*ease(t,0,.1f)*
                            (1-ease(t,.69f-(bits&3)*.064f,.96f-(bits&3)*.054f)));
            Color hue=hues[(bits>>17)%5];
            int l=(bits&1)?24:0;
            weather_quad(p,q,z/84*width,-x/84*width,l,64,l+23,127,hue,hue,alpha);
        }
    }
    submit();
}

static WX_COMPACT void weather_particles(void) {
    const FieldWeather *w=sky_weather;
    const int style=w->visible;
    if(!style || style==SKY_SUN)return;
    const bool stars=style==SKY_STARFALL,fog=style==SKY_FOG,sand=style==SKY_SAND;
    const bool rain=style==SKY_RAIN || style==SKY_STORM;
    float velocity=stars?.26f:fog?.127f:sand?.64f:rain?1.56f:style==SKY_HAIL?1.2f:.32f;
    bool cavern=!sky_battle && field_district==DIST_CAVE && fog;
    float gap=stars?(sky_battle?3.7f:4.2f):fog?(cavern?5.f:7.f):1.51f;
    int n=stars || fog?3:6;
    float distant=stars || fog?0:ease(cam_dist,10,16);
    int cx=(int)(focus_x/gap),cz=(int)(focus_z/gap);
    float time=w->age;
    float floor=sky_battle?0:field_height(game->x,game->z);
    rdpq_mode_push();
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_zbuf(true,false);
    weather_texture(true);
    if(fog)rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,SHADE),(TEX0,0,SHADE,0)));
    for(int i=cx-n;i<=cx+n;i++)for(int j=cz-n;j<=cz+n;j++) {
        unsigned r=seed(i+849,j+514);
        if(distant==1 && (r&1))continue;
        float t=weather_phase(time*velocity*(.88f+(r&31)*.008f)+((r>>6)&1023)/1024.f);
        float x=gap*(i+((r>>16)&255)/256.f);
        float z=gap*(j+((r>>24)&255)/256.f);
        float y=floor+(1-t)*(stars?(sky_battle?5.55f:7.7f):7.f)+.05f;
        if(sand || fog) {
            x+=gap*(.5f-t)*(fog?1.9f:3);
            y=floor+.32f+(r&31)*(fog?.061f:.144f);
        } else if(!stars)x+=(.5f-fminf(t,.9f))*(rain?2.15f:.75f);
        if(!in_view(x,y,z,fog?4:stars?1.6f:.63f))continue;
        float d=(eye_x-x)*sn+(eye_z-z)*cs;
        float depth=d*ct-(y-eye_y)*st;
        if(depth<1.65f)continue;
        float close=ease(depth,1.65f,4.1f);
        float edge=fmaxf(fabsf(x-focus_x),fabsf(z-focus_z))/gap;
        float alpha=w->strength*close*ease(t,0,.15f)*(1-ease(edge,n-1.1f,n));
        if(r&1)alpha*=1-distant;
        Pt top=P(x,y,z),bot=top;
        Color c=0xffffff;
        float width=.05f;
        int u=56,v=112,rgt=63,low=119;
        if(stars) {
            alpha*=1-ease(t,.71f,.95f);
            c=(r&2)?0xffc340:0x63c5ff;
            width=.14f+(r&7)*.013f;
            // As in the field animation's small/medium/large/medium
            // sequence, flash the four-point head on an independent phase.
            float twinkle=1-fabsf(weather_phase(time*.51f+(r&63)/64.f)*2-1);
            float d=width*(.46f+.53f*twinkle);
            Pt a=P(x-sn*st*d,y+ct*d,z-cs*st*d);
            Pt b=P(x+sn*st*d,y-ct*d,z+cs*st*d);
            weather_quad(a,b,cs*d,-sn*d,48,64,63,79,c,c,(int)(alpha*(95+160*twinkle)));
            top.y+=1.2f;top.x-=.12f;
            bot.y-=.22f;
            u=(r&1)?24:0;v=64;rgt=u+23;low=127;
            alpha*=.8f;
        } else if(fog) {
            c=cavern?((r&4)?0xc1bfef:0x7eabbc):light.fog;
            alpha*=(cavern?.50f:.27f)*(1-ease(t,.74f,1));
            width=cavern?5.8f:5.5f;
            top.y+=1.8f;bot.y-=1.8f;
            if(cavern) {
                // Keep the feathered lower edge just above the stone so
                // the floor doesn't cut a straight line through the mist.
                bot.y=floor+.12f+(r&7)*.103f;
                top.y=bot.y+2.8f+((r>>8)&7)*.38f;
                alpha*=.30f+.70f*ease(depth,cam_dist-1,cam_dist+3);
            }
            u=48;v=80;low=103;
        } else if(rain) {
            if(t>.90f) {
                float a=(t-.90f)*10;
                width=.06f+.165f*a;
                float level=field_height(x,z)+.03f;
                top.y=level+.45f*width;
                bot.y=level-.21f*width;
                v=104;low=111;
                alpha*=(1-a)*.68f;
            } else {
                c=0x77afff;
                width=.043f;
                y-=.7f*t;
                top.y=y+.52f;top.x+=.16f;bot.y=y;
                u=48;v=104;rgt=55;low=127;
                alpha*=.55f;
            }
        } else if(sand) {
            width=.139f;
            top.y+=.034f;bot.y-=.034f;
            c=0xf3b349;
            alpha*=.52f*(1-ease(t,.76f,1));
        } else {
            width=.063f+(r&3)*.014f;
            if(style==SKY_HAIL) {
                if(t>.76f) {
                    float a=(t-.76f)/.24f;
                    y=field_height(x,z)+.08f+1.9f*a*(1-a);
                } else y-=2.15f*t;
                c=0x72b5e9;
            } else {
                float sway=.4f*wave_sin(t*6+(r&7));
                top.x+=sway;bot.x+=sway;
            }
            top.y=y+width;bot.y=y-width;
            alpha*=.91f*(1-ease(t,.9f,1));
        }
        weather_quad(top,bot,cs*width,-sn*width,u,v,rgt,low,c,c,(int)(255*alpha));
    }
    submit();
    rdpq_mode_pop();
}
#undef WX_COMPACT
