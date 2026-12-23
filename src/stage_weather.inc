// The sky and weather use the field lighting for the current hour.
// Do not write back into the RTC fade, the party or the battle RNG.
typedef struct {
    int weather, terrain;
    bool room;
    float burst;
} ArenaSky;

static ArenaSky arena_sky(const Duel *d) {
    const Battle *b=&d->battle;
    ArenaSky a={b->weather,b->terrain,b->trick_room!=0,0};
    // The field fills with moving particles as the user calls the storm.
    // Only a preview may carry the new sky beyond the animation itself.
    bool calling=b->event.kind==BE_USED && d->fx.data && move_fx_mesh(&d->fx)==FX_WEATHER;
    if(calling) {
        float u=d->elapsed/d->duration;
        a.burst=ease(u,.06f,.31f)*(1-ease(u,.66f,1));
        calling=u>.06f;
    }
    if(calling || (d->showcase && (b->event.kind!=BE_USED || d->elapsed>.38f*d->duration))) {
        switch(b->event.move) {
            case BD_RAIN_DANCE:a.weather=BW_RAIN;break;
            case BD_SUNNY_DAY:a.weather=BW_SUN;break;
            case BD_SANDSTORM:a.weather=BW_SAND;break;
            case BD_HAIL:a.weather=BW_HAIL;break;
            case BD_SNOWSCAPE:a.weather=BW_SNOW;break;
            case BD_MISTY_TERRAIN:a.terrain=BT_MISTY;break;
            case BD_ELECTRIC_TERRAIN:a.terrain=BT_ELECTRIC;break;
            case BD_GRASSY_TERRAIN:a.terrain=BT_GRASSY;break;
            case BD_PSYCHIC_TERRAIN:a.terrain=BT_PSYCHIC;break;
            case BD_TRICK_ROOM:a.room=true;break;
        }
    }
    return a;
}
static void sky_light(ArenaSky a) {
    if(!a.weather && !a.room)return;
    // Preserve the original hue of the light at night. Adjust the
    // background, material multipliers and reflected fill together.
    Color sky,filter,fill_color;
    int haze=124;
    switch(a.weather) {
    case BW_RAIN: sky=0x445876;filter=0x8aa3c5;fill_color=0x060e19;haze=158;break;
    case BW_SUN: sky=0xffe393;filter=0xffe6bd;fill_color=0x261402;haze=70;break;
    case BW_SAND: sky=0xd59d5e;filter=0xe2b67b;fill_color=0x321d08;haze=161;break;
    case BW_HAIL: sky=0x5b7a92;filter=0x94b0ce;fill_color=0x08121b;break;
    case BW_SNOW: sky=0xabbfd3;filter=0xa8bfde;fill_color=0x162534;break;
    case BW_FOG: sky=0xcad3db;filter=0x9ba6b0;fill_color=0x3e424b;haze=190;break;
    default: sky=0x775c96;filter=0xc6acd6;fill_color=0x190e22;break;
    }
    if(!full_daylight) {
        sky=color_mix(light.sky,sky,142);
        filter=color_mix(light.stone,filter,91);
        fill_color=color_mix(light.ambient,fill_color,138);
    }
    light.zenith=color_mix(light.zenith,sky,haze);
    light.sky=color_mix(light.sky,sky,haze);
    light.horizon=color_mix(light.horizon,sky,haze);
    light.fog=color_mix(light.fog,sky,haze);
    light.cloud=color_mix(light.cloud,sky,haze);
    light.cloud_low=color_mix(light.cloud_low,sky,haze);
    light.ridge=color_mix(light.ridge,sky,haze);
    light.ridge_base=color_mix(light.ridge_base,sky,haze);
    light.ridge_shade=color_mix(light.ridge_shade,sky,haze);
    if(a.weather!=BW_SUN) {
        light.stars=light.moon=light.sunrise=light.sunset=0;
    }
    light.stone=filter;light.ambient=fill_color;
    light.water=color_mix(light.water,filter,177);
    light.reflection=color_mix(light.reflection,fill_color,145);
    light.leaf=color_mix(light.leaf,filter,204);
    light.leaf_shade=color_mix(light.leaf_shade,fill_color,169);
    full_daylight=false;
}
static float unit_cycle(float f) {return f-floorf(f);}
// Project just one corner per flake. Its remaining corners lie on the
// same depth plane, so they use the camera's right and up vectors.
static inline Pt weather_offset(Pt p,float u,float v) {
    return P(p.x+cs*u-sn*st*v,p.y+ct*v,p.z-sn*u-cs*st*v);
}
static void falling_weather(int weather,float t,float burst) {
    if(weather==BW_CLEAR || weather==BW_FOG)return;
    int n=weather==BW_RAIN?54:weather==BW_SUN?11:38;
    for(int i=0;i<n;i++) {
        unsigned v=seed(248,i);
        float x=(v&1023)*.34375f-16, y=(v>>10&1023)*.265625f-16;
        float k=(v>>20&255)/255.f;
        float depth=3.6f+6.5f*k;
        float pixel=.0032f*depth;
        if(weather==BW_RAIN) {
            y=unit_cycle(y/272.f+t*(1.47f-.74f*k))*272-14;
            x+=.215f*(114-y);
            if(x< -1 || x>325 || y>241 || y< -17)continue;
            float h=(11.f-6*k+burst*5)*pixel;
            float w=(1.13f+.63f*burst)*pixel;
            Pt a=screen_at(x,y,depth,.384f),b=weather_offset(a,-.215f*h,-h);
            gradient(a,weather_offset(a,w,0),weather_offset(b,w,0),b,0x7eabc2,0xdffcff);
        } else if(weather==BW_SAND) {
            x=unit_cycle(x/352.f-t*(.54f-.28f*k))*352-15;
            y+=9*wave_sin(t*3.2f+i);
            if(x< -17 || x>321 || y>242 || y< -2)continue;
            float w=(9-7*k+burst*5)*pixel;
            Pt a=screen_at(x,y,depth,.384f);
            tri(a,weather_offset(a,w,pixel),weather_offset(a,w,-pixel),
                i&1?0xffdc97:0xb27342);
        } else if(weather==BW_SUN) {
            float u=unit_cycle(t*(.33f-.12f*k)+i*.714f);
            glint(screen_at(x,y+18-41*u,depth,.384f),(.055f+.055f*burst)*(1-k*.52f)*sinf(u*3.141593f),
                  .29f,0xffcf50);
        } else {
            bool snow=weather==BW_SNOW;
            y=unit_cycle(y/272.f+t*(snow?.28f-.14f*k:1.f-.49f*k))*272-14;
            x+=snow?13*wave_sin(i+t*2.4f):.09f*y;
            if(x< -6 || x>326 || y< -6 || y>246)continue;
            float r=((snow?2.55f:3.37f)-1.49f*k+1.59f*burst)*pixel;
            Pt a=screen_at(x,y,depth,.384f);
            if(snow && burst>.1f && i%5==1)glint(a,1.67f*r,.38f,0x99dbff);
            else gradient(weather_offset(a,0,r),weather_offset(a,r,0),weather_offset(a,0,-r),
                          weather_offset(a,-r,0),0xffffff,snow?0xe8f4ff:0x79bafa);
        }
    }
}
// A few foreground accents show the onset of a weather move. Persistent
// weather keeps just the cheaper depth bands above.
static void storm_front(int weather,float t,float base,float strength) {
    if(strength<.02f)return;
    if(weather==BW_SAND) {
        // Swirls round the feet, passing behind and in front of both teams.
        for(int k=0;k<3;k++) {
            float a=k*2.094395f+3.68f*t;
            float r=1.51f+.54f*k;
            // Adjacent wind segments share the edge and its shade. Turn the
            // radius vector by 1.42 / 7 radians for each step along the arc.
            float x=r*cosf(a),z=r*sinf(a);
            if(count>BATCH-16)submit();
            for(int j=0;j<=7;j++) {
                float f=j*(1.f/7);
                Pt p=P(origin_x+x,base+.065f+strength*f*(.5f+.29f*k),origin_z+z);
                int i=count;
                vertex(p,0xb06933);
                vertex(P(p.x,p.y+.14f*strength*(1-f),p.z),0xffdd9c);
                if(j) {
                    face(i-2,i,i+1);
                    face(i-2,i+1,i-1);
                }
                float next=x*.979494952f-z*.201468706f;
                z=z*.979494952f+x*.201468706f;
                x=next;
            }
        }
    } else if(weather==BW_HAIL || weather==BW_RAIN) {
        for(int i=0;i<12;i++) {
            unsigned v=seed(686,i);
            float x=origin_x+((int)(v&255)-128)*.026f,z=origin_z+((int)(v>>8&255)-128)*.020f;
            float f=unit_cycle(t*3+(v>>16&255)/256.f);
            float r=strength*(1-f)*.106f,y=base+.045f;
            if(weather==BW_HAIL) {
                Pt p=P(x+.24f*f,y+1.25f*f*(1-f),z);
                float w=r*.8f;
                gradient(P(p.x-w,p.y,p.z),P(p.x,p.y+w,p.z),P(p.x+w,p.y,p.z),P(p.x,p.y-w,p.z),
                         0xdfffff,0x75acf2);
            } else {
                tri(P(x,y,z),P(x-r,y+r,z),P(x+.27f*r,y+.32f*r,z),0xc7edff);
                tri(P(x,y,z),P(x+r*.62f,y+r*1.24f,z),P(x+r*.38f,y,z),0xffffff);
            }
        }
    } else if(weather==BW_SUN) {
        // Sun glint and flare travel along a line toward screen centre.
        for(int j=0;j<5;j++) {
            float x=41+55*j;
            glint(screen_at(x,37.f+j*34.f,4,.384f),strength*(j?.044f+.019f*(j&1):.36f),j?.74f:.2f,
                  j&1?0xffbc45:0xffef9c);
        }
    }
}
static void terrain_sparks(int terrain,float t,float base) {
    if(!terrain)return;
    static const Color ink[]={0,0xffdb28,0x8bed42,0xf7b3dd,0xd883fa};
    for(int i=0;i<26;i++) {
        unsigned v=seed(113,i+terrain*29);
        float x=origin_x+((int)(v&1023)-512)*.0089f;
        float z=origin_z+((int)(v>>10&1023)-596)*.0086f;
        float phase=unit_cycle((v>>20&255)*.004f+t*(.5f+(v>>28)*.03f));
        if(!in_frustum(x,.35f,z,.68f,.385f))continue;
        float wave=sinf(3.141593f*phase);
        Color c=ink[terrain];
        if(terrain==BT_ELECTRIC) {
            if(phase>.7f)continue;
            float r=.16f-.12f*phase;
            float y=base+.044f;
            tri(P(x-r*2,y,z+r),P(x+r*.4f,y,z-r*.6f),P(x,y,z+.3f*r),c);
            tri(P(x+r*2,y,z-r*1.1f),P(x-r*.4f,y,z+.8f*r),P(x,y,z-.45f*r),0xfffbac);
        } else if(terrain==BT_GRASSY) {
            float r=wave*.113f,y=base+.05f+wave*.47f;
            x+=.38f*phase;
            float tip=r*cosf(i+9*phase);
            gradient(P(x-r,y-tip,z),P(x,y+r*.51f,z+r),P(x+r,y+tip,z),
                     P(x,y-r*.51f,z-r),0xd6ff81,0x43b452);
        } else {
            float y=base+.04f+.59f*phase;
            glint(P(x+.2f*wave,y,z),wave*(terrain==BT_PSYCHIC?.085f:.063f),
                  terrain==BT_PSYCHIC?.28f:.75f,c);
        }
    }
}
static void room_grid(float t,float base) {
    // A receding lattice beyond the combatants. Keep the centre clear.
    for(int i=-4;i<=4;i++) {
        float x=origin_x+i*1.3f,z=origin_z+i*1.3f;
        float y=base+.045f;
        unsigned pulse=115+100*wave_sin(2.8f*t+i*.86f);
        Color ink=color_mix(0x8666bc,0xfedbff,pulse);
        floor_rect(x,y,origin_z-5.2f,.023f,10.4f,ink);
        floor_rect(origin_x-5.2f,y,z,10.4f,.023f,ink);
        if(i&1)glint(P(x,y,origin_z-3.9f),.069f,.38f,0xfab6ff);
    }
}
static void arena_conditions(ArenaSky sky,float t,bool sea) {
    if(!sky.terrain && !sky.weather && !sky.room)return;
    submit();
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    float base=sea?REEF_Y:0;
    if(sky.room)room_grid(t,base);
    terrain_sparks(sky.terrain,t,base);
    falling_weather(sky.weather,t,sky.burst);
    storm_front(sky.weather,t,base,sky.burst);
    submit();
    light_ink(light.stone,light.ambient);light_solid();
}
