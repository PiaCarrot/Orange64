// Close cameras share field units, the RSP vertex ring and lighting.
// They leave the field viewport and the streamed terrain window intact.
static float lens_bank;
static void begin_stage(const Game *g,surface_t *surface,Pt target,
                        float bearing,float pitch,float distance,float fov,bool outdoor) {
    static T3DViewport stage;
    static bool initialized;
    if(!initialized) {stage=t3d_viewport_create();initialized=true;}
    game=g;clock_s=g->time;
    cs=cosf(bearing);sn=sinf(bearing);ct=cosf(pitch);st=sinf(pitch);
    cam_dist=distance;
    focus_x=target.x+origin_x;focus_z=target.z+origin_z;
    eye_x=focus_x+sn*ct*distance;
    eye_z=focus_z+cs*ct*distance;
    eye_y=target.y+st*distance;
    fm_vec3_t eye={{(eye_x-origin_x)*SCALE,eye_y*SCALE,(eye_z-origin_z)*SCALE}};
    fm_vec3_t at={{target.x*SCALE,target.y*SCALE,target.z*SCALE}};
    t3d_viewport_set_projection(&stage,T3D_DEG_TO_RAD(fov),SCALE*.3f,SCALE*112.f);
    // Only Wingull's point of view banks. Reset after the one viewport
    // so a skipped flight cannot tilt the next shot or a battle.
    fm_vec3_t up={{0,1,0}};
    if(lens_bank) {
        float s=sinf(lens_bank);
        up=(fm_vec3_t){{cs*s,cosf(lens_bank),-sn*s}};
        lens_bank=0;
    }
    t3d_viewport_look_at(&stage,&eye,&at,&up);
    rdpq_attach(surface,display_get_zbuf());
    t3d_frame_start();
    t3d_viewport_attach(&stage);
    rdpq_mode_antialias(AA_NONE);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    // Above the ordinary skyline the uppermost pixels can see past
    // the horizon dome. Continue its zenith all the way to the top.
    Color backdrop=g->mount.kind==RIDE_FLY && st<.31f?light.zenith:light.fog;
    t3d_screen_clear_color(outdoor?light_rgba(backdrop,255):RGBA32(34,44,72,255));
    t3d_screen_clear_depth();
    cursor=count=index_count=used=0;
    y_base=0;
    for(int i=0;i<PAGES;i++)first[i]=-1;
    rdpq_mode_zbuf(false,false);
    if(outdoor)skyline();
    rdpq_mode_zbuf(true,true);
    light_ink(light.stone,light.ambient);light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}

static void begin_models(void) {
    draw_materials();
    submit();
    // Give the skinning pass its own four sectors. The CPU can work on
    // poses while Tiny3D finishes reading the ground and props. No
    // mid-frame RDP fence or simultaneous reuse of the vertex ring.
    monsters_begin(overworld_borrow(2,STAGE_RING_BYTES),STAGE_RING_BYTES/16);
    monsters_eye(eye_x-origin_x,eye_y,eye_z-origin_z);
}

// A short camera-facing strip. Look from the camera along its forward
// vector and place two points on the same vertical line in screen space.
static Pt screen_at(float x,float y,float depth,float tangent) {
    float f=depth*tangent;
    float u=(x-160)*f/120,v=(120-y)*f/120;
    return P(eye_x-sn*(depth*ct+v*st)+u*cs,eye_y-depth*st+v*ct,
             eye_z-cs*(depth*ct+v*st)-u*sn);
}
static void speed_lines(float t) {
    float factor=1-ease(t,.48f,.91f);
    static const float lines[]={0,31,96,153,204,240};
    Color bright=color_mix(light.horizon,0xfff7af,150);
    Color c[]={light.ridge_shade,light.ridge,light.sky,bright,light.shore,light.deep};
    rdpq_mode_zbuf(false,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    for(int i=0;i<5;i++) {
        float lo=lines[i],hi=lines[i+1],w=320*factor;
        float x=i%2?320-w:0;
        gradient(screen_at(x,lo,18,.384f),screen_at(x+w,lo,18,.384f),
                 screen_at(x+w,hi,18,.384f),screen_at(x,hi,18,.384f),c[i],c[i+1]);
    }
    for(int i=0;i<36;i++) {
        unsigned hash=seed(i,13);
        float y=(hash&255),w=26+(hash>>16&127),h=(i%4?1:3);
        float u=fmodf((hash>>8&511)+t*(428+(hash&511)),520.f)-188;
        if(i&1)u=320-u-w;
        w*=factor;
        Color a=color_mix(i%3?light.cloud:0xffffce,light.sky,(hash&127));
        quad(screen_at(u,y,17,.384f),screen_at(u+w,y,17,.384f),
             screen_at(u+w,y+h,17,.384f),screen_at(u,y+h,17,.384f),a);
    }
    submit();
    rdpq_mode_zbuf(true,true);
    light_ink(light.stone,light.ambient);light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}

// Keep foreground foliage out of the line of sight when the battle
// camera cuts to the sideline or looks back toward Orange.
static inline bool arena_background(float x,float z) {
    return (x-focus_x)*sn+(z-focus_z)*cs<=.60f;
}
static void glint(Pt p,float radius,float inset,Color ink);
#include "stage_land.inc"
#include "stage_radio.inc"

static bool arena_prop(float x,float y,float z,float radius) {
    return arena_background(x,z) && in_frustum(x,y,z,radius,.385f);
}
#include "stage_snow.inc"
// Lower the same moving ocean used by the field just below the level
// combat plane. The flat tops of the reef stay aligned with planted feet.
#define REEF_Y (-.1171875f)
// A radial shadow lets the ripples in the water texture show through.
static void water_shadow(float x,float z,float radius) {
    submit();
    rdpq_mode_push();
    rdpq_mode_zbuf(true,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    const Color ink=0x081637;
    vertex(P(x,.017f,z),ink);
    *t3d_vertbuffer_get_color(vtx,cursor)=(ink<<8)|159;
    for(int i=0;i<8;i++) {
        vertex(P(x+1.23f*radius*dx[i],.017f,z+.96f*radius*dz[i]),ink);
        *t3d_vertbuffer_get_color(vtx,cursor+1+i)=ink<<8;
        face(0,i+1,1+((i+1)&7));
    }
    submit();
    rdpq_mode_pop();
}

static void battle_reef(float x,float z,float w,float d,int k) {
    Pt rim[8];
    for(int i=0;i<8;i++) {
        float scale=.91f+.015f*((seed(k+90,i)>>6)&7);
        rim[i]=P(x+w*scale*dx[i],0,z+d*scale*dz[i]);
    }
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        if((dx[i]+dx[j])*(eye_x-x)+(dz[i]+dz[j])*(eye_z-z)<-.8f)continue;
        int u=(i+k)&1;
        tex(BASALT,2+u*13,5,14,12,rim[i],rim[j],
            P(x+1.1f*w*dx[j],-.21f,z+1.1f*d*dz[j]),
            P(x+1.1f*w*dx[i],-.21f,z+1.1f*d*dz[i]),0x9392a7,0x2c617b);
    }
    Pt center=P(x,0,z);
    for(int i=0;i<8;i+=2)
        tex(BASALT,2+(i&2),2+((i&4)?13:0),22,14,center,rim[i],rim[i+1],rim[(i+2)&7],
            0xfff0cc,0xb8cccf);
    float r=1.18f+.066f*sinf(clock_s*1.7f+k*2);
    float y=REEF_Y+.03125f;
    tex(BASALT,32,0,32,32,P(x-r*w,y,z-r*d),P(x+r*w,y,z-r*d),
        P(x+r*w,y,z+r*d),P(x-r*w,y,z+r*d),0xf7ffff,0xadf9ff);
}
// The arena is inside the same rock chamber used on foot. Draw a
// sloping curtain through the far wall, then two down to the plunge pool.
// The spray is in world space so the camera can orbit behind either side.
static void lake_fall(float x,float z,float now,bool foam) {
    if(!arena_background(x,z) || !in_frustum(x,2.7f,z-1,4.85f,.385f))return;
    if(!foam) {
        static const float rear[]={6.1f,2.16f,1.02f,0};
        static const float rise[]={4.8f,4.8f,4.37f,0};
        static const float width[]={1.17f,1.17f,1.2f,1.48f};
        static const Color tint[]={0x28516f,0xdafaff,0x80daff,0xdcffff};
        int top=(int)(-fmodf(42*now,32.f)*32);
        if(count>BATCH-12)submit();
        for(int k=0;k<3;k++) {
            int base=top+(k==2?49:16)*32;
            for(int i=1;i>=-1;i-=2) {
                int u=(16+i*16)*32;
                uv_point(P(x+i*width[k],rise[k],z-rear[k]),u,top,tint[k]);
                uv_point(P(x+i*width[k+1],rise[k+1],z-rear[k+1]),u,base,tint[k+1]);
            }
            top=base;
        }
        return;
    }
    for(int i=0;i<10;i++) {
        float u=x-1.35f+.30f*i;
        float f=fmodf(now*(1.13f+.04f*(i%3))+i*.39f,1.f);
        float w=.24f+.06f*wave_sin(now*5+i);
        float y=.19f+.14f*f;
        float v=z+.69f+.19f*wave_sin(now*2.9f+i);
        gradient(P(u-w,y,z-.09f),P(u+w,y,z-.09f),P(u+w,.034f,v),P(u-w,.034f,v),
                 0xf9ffff,0x4788d0);
        if(i%2==0)glint(P(u,.07f+2.76f*f*(1-f),z+.8f*f),.085f*(1-f),.03f,0xcdffff);
    }
}

static void lake_water(float now,bool falls) {
    // Fade to indigo along the shore with two pools of reflected light.
    for(int i=-4;i<4;i++)for(int j=-4;j<4;j++) {
        float x=origin_x+4*i,z=origin_z+4*j;
        if(!in_frustum(x+2,0,z+2,3.f,.385f))continue;
        if(count>BATCH-4)submit();
        for(int n=0;n<4;n++) {
            int u=i+1-(n>>1),v=j+(n&1);
            Color ink=color_mix(0x4287d6,0x182752,(int)(ease(u*u+v*v,2,9)*220));
            if(falls && abs(u)==1 && v==-2)ink=0x91e4fe;
            uv_point(P(origin_x+4*u,0,origin_z+4*v),u*32*32,v*28*32,ink);
        }
    }
    if(falls)for(int i=-1;i<=1;i+=2)lake_fall(origin_x+i*4.5f,origin_z-8.2f,now,false);
}

#include "stage_pond.inc"

static void sea_arena(const Duel *d,int terrain) {
    const Battle *b=&d->battle;
    bool cave=b->environment==BENV_CAVE;
    bool falls=cave && game->area==CRYSTAL_B1F;
    bool pond=on_pond(b);
    submit();
    if(cave)cave_arena(terrain,d->clock,true);
    y_base=REEF_Y;
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    rdpq_mode_filter(FILTER_BILINEAR);
    bind_ocean();
    if(cave)lake_water(d->clock,falls);
    else for(int i=-3;i<3;i++)for(int j=-3;j<3;j++) {
        int x=origin_x+16*i,z=origin_z+16*j;
        if(in_frustum(x+8,0,z+8,11.5f,.385f))open_sea(x,z,16);
    }
    submit();
    atlas_end();
    light_ink(light.stone,light.ambient);light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    static const int8_t reef[][3]={
        {-7,-9,9},{-6,-10,4},{-5,-9,3},{1,-17,6},{3,-16,4},
        {8,-8,6},{9,-10,11},{7,-9,3},{-8,5,8},{-7,4,4},{4,13,7},{6,14,5}
    };
    if(falls)for(int i=-1;i<=1;i+=2)lake_fall(origin_x+i*4.5f,origin_z-8.2f,d->clock,true);
    if(!cave && !pond)for(unsigned i=0;i<sizeof(reef)/sizeof(*reef);i++) {
        float x=origin_x+reef[i][0],z=origin_z+reef[i][1],h=reef[i][2]*.17f;
        if(!arena_prop(x,.6f,z,2.20f))continue;
        basalt(x,z,.46f+.48f*h,.5f+.29f*h,h,i*1.2f,seed(i,45),true,1);
    }
    if(!cave && !pond)for(int j=0;j<34;j++) {
        unsigned h=seed(j,561);
        int x=origin_x-9+(int)((h>>2)%18),z=origin_z-15+(int)((h>>12)%22);
        if(in_frustum(x,0,z,1.2f,.385f))ocean(x,z,'~',(h&~7u)|1u);
    }
    y_base=0;
    if(pond)pond_banks();
    for(int i=0;i<(b->doubles?4:2);i++) {
        float x,z;
        duel_position(d,i,&x,&z);
        if(!in_frustum(origin_x+x,0,origin_z+z,2.35f,.385f))continue;
        if(duel_footing(duel_species(d,i))==DUEL_REEF) {
            float sign=i&1?-1:1;
            battle_reef(origin_x+x-.12f*sign,origin_z+z+.17f*sign,
                        b->doubles?.88f:1.55f,b->doubles?1.38f:1.53f,i);
        }
    }
}

static void battle_ground(int area,float bearing,int terrain,bool beach,const Duel *d) {
    if(radio_stage(d)) {radio_arena(terrain,d->clock);return;}
    if(haunted_stage(d)) {derelict_arena(terrain,d->clock);return;}
    int winter=winter_stage(area,d);
    if(winter) {winter_arena(winter,terrain,d->clock);return;}
    if(d->battle.environment==BENV_CAVE) {cave_arena(terrain,d->clock,false);return;}
    if(mikan_stage(d)) {pool_stage(d,terrain);return;}
    if(jungle_stage(d)) {jungle_arena(terrain);return;}
    float u=origin_x,v=origin_z;
    // A grassy headland with water beyond the clearing. Alternate UVs
    // along tile edges so the short-period grass does not expose seams.
    bool reverse=fabsf(bearing)>.57f || d->wide;
    prepare_clearing(beach,terrain,reverse);
    if(reverse) {
        // Only the reverse and side angles see the headland behind Orange.
        arena_palm(0,u+2.7f,v+10.8f,4.2f,-.7f);
        arena_palm(1,u-5.9f,v+11.3f,4.8f,.48f);
        arena_palm(2,u-9.9f,v+3.93f,4.4f,-.53f);
        arena_palm(3,u-8.9f,v-2.41f,3.8f,.71f);
        for(int i=0;i<29;i++) {
            float dx=i<13?6.2f-i*1.18f:-9.2f;
            float dz=i<13?11.25f:10.30f-(i-13)*1.08f;
            if(!arena_prop(u+dx,.42f,v+dz,2.66f))continue;
            unsigned h=seed(i,56);
            float s=(h&31)*.035f;
            float x=u+dx+.35f*s,z=v+dz-s;
            if(i%6!=3 && in_frustum(x,.70f,z,1.37f,.385f))
                arena_shrub(i,x,z,.70f+.77f*s,i%2?0x8fb25c:0xa4bc65);
            if(in_frustum(u+dx+1,.28f,v+dz-1.12f,1.11f,.385f))
                tuft(u+dx+1,v+dz-1.12f,.9f,.68f,h&32);
            if(i%3==1)flowers(u+.72f*dx,v+.81f*dz+.43f);
        }
    }
    // Push the side border beyond all occupied spots. In a close-up
    // a shrub can otherwise stand between the trainer and the lens.
    float east=5.5f,west=5.45f;
    for(int i=0;i<4;i++) {
        east=fmaxf(east,d->mark[i]+1.84f);
        west=fmaxf(west,1.84f-d->mark[i]);
    }
    if(d->trainer) {
        float x,z;
        duel_stand(d,d->trainer->partner_class?2:1,&x,&z);
        east=fmaxf(east,x+2.04f);
    }
    float rear=fminf(d->back,2.05f);
    // Framing vegetation and a low resting line for distant shore grass.
    arena_palm(4,u-5.3f,v-9.6f,4.35f,.58f);
    arena_palm(5,u+east+.65f,v-11.5f,3.3f,-.95f);
    if(area!=NORTH)arena_palm(6,u-6.2f,v-10.5f,3.3f,-.08f);
    for(int j=0;j<68;j++) {
        unsigned h=seed(j,area+19);
        float x=((int)(h&1023)-512)*.014f;
        float z=v-9.7f-rear+(float)(h>>16&31)*.085f;
        if(j>=37) {
            x=j&1?east+(h&15)*.15f:-west-(h&15)*.15f;
            z=v-6.8f+(j-37)*.254f;
        }
        if(beach && (fabsf(x)<3.4f || j%3))continue;
        if(!arena_prop(u+x,.36f,z,.82f))continue;
        float k=(float)(h>>12&7)*.06f;
        tuft(u+x,z,.6f+k,.32f+k,h%6?0:32);
    }
    for(int i=0;i<12;i++) {
        float side=i%2?1:-1;
        float x=u+side*((side>0?east:west)+.41f*(i%3));
        float z=v-4.8f-.51f*i;
        if(arena_prop(x,.6f,z,1.32f))arena_shrub(29+i,x,z,.83f+.08f*(i%4),0x8fb65b);
    }
    if(beach)return;
    if(arena_prop(u-west,.32f,v-1.31f,1.f))flowers(u-west,v-1.31f);
    if(arena_prop(u+east,.32f,v-.76f,1.f))flowers(u+east,v-.76f);
}
// Small, camera-facing glints at the Ball socket. Both sides of a
// switch share the same burst, with the motion reversed for the recall.
// No blended screen overlay, animated texture or extra heap allocation.
static void glint(Pt p,float radius,float inset,Color ink) {
    if(radius<.011f)return;
    if(count>BATCH-9)submit();
    int start=count;
    vertex(p,0xffffff);
    for(int j=0;j<8;j++) {
        float r=radius*((j&1)?inset:1);
        float u=dx[j]*r,v=dz[j]*r;
        vertex(P(p.x+cs*u-sn*st*v,p.y+ct*v,p.z-sn*u-cs*st*v),ink);
        face(start,start+j+1,start+1+((j+1)&7));
    }
}
#include "stage_weather.inc"
#include "stage_moves.inc"
#include "stage_particles.inc"
#include "stage_substitute.inc"
static void ball_flash(Pt center,float t,bool returning) {
    if(t<0 || t>=.64f)return;
    float f=returning?.64f-t:t;
    float radius=ease(f,0,.50f);
    float burst=ease(f,0,.10f)*(1-ease(f,.10f,.285f));
    // The glowing core briefly covers the handoff between the two meshes.
    glint(P(center.x+sn*.21f,center.y,center.z+cs*.21f),burst*.40f,1,0x67d4ff);
    glint(P(center.x+sn*.24f,center.y,center.z+cs*.24f),burst*.63f,.22f,0xe2ffff);
    for(int j=0;j<10;j++) {
        float phase=.027f*(j%5);
        float alpha=ease(f,phase,.16f+phase)*(1-ease(f,.255f+phase,.47f+phase));
        float a=j*2.4f+f*1.58f;
        float r=(.64f+.088f*(j%4))*radius;
        Pt p=P(center.x+r*cosf(a),center.y+radius*(.18f+(j*7%11)*.128f-.54f),center.z+r*sinf(a));
        glint(p,alpha*(.071f+.025f*(j%3)),.33f,j%3?0xd0faff:0xfff8ad);
    }
}

static void ball_light(float x,float z,float t,bool returning) {
    ball_flash(P(origin_x+x,.56f,origin_z+z),t,returning);
}

static void duel_motions(const Duel *d) {
    static unsigned serial;
    static float clock;
    static bool started[4],returned;
    if(serial!=d->serial || d->clock<clock) {
        for(int j=0;j<4;j++)started[j]=false;
        serial=d->serial;returned=false;
    }
    clock=d->clock;
    if(!returned && d->battle.phase==BATTLE_EVENT && d->battle.event.kind==BE_DAMAGE) {
        unsigned i=d->battle.event.side;
        if(i<4 && d->battle.mon[i].hp && d->elapsed>=d->start[i]+.635f) {
            monster_play(i,MONSTER_RETURN,d->clock);
            returned=true;
        }
    }
    for(int i=0;i<4;i++) {
        int motion=d->motion[i];
        if(started[i] || d->elapsed<d->start[i])continue;
        started[i]=true;
        if(motion>=AN_ATTACK && motion<=AN_EXTRA) {
            static const MonsterMotion actions[]={MONSTER_IDLE,MONSTER_ATTACK,MONSTER_CRITICAL,MONSTER_HIT,MONSTER_FAINT,MONSTER_EXTRA};
            monster_play(i,actions[motion],d->clock);
        } else if(d->battle.phase==BATTLE_EVENT && (d->battle.event.kind==BE_APPEARED ||
                   (i==d->battle.event.side && d->battle.event.kind==BE_SEND)))monster_play(i,MONSTER_IDLE,d->clock);
    }
}
#include "versus_stage.inc"
#include "rival_view.inc"
#include "stage_deep.inc"
#include "stage_trainers.inc"
#include "stage_safari.inc"
#include "stage_mega.inc"
void scene_duel(const Game *g,Duel *d,surface_t *surface) {
    d->layered=false;
    const Battle *b=&d->battle;
    bool event=b->phase==BATTLE_EVENT;
    BattleEventKind kind=event?b->event.kind:BE_NONE;
    float t=d->elapsed;
    bool deep=b->environment==BENV_UNDERWATER;
    bool sea=b->surfing || b->fishing || b->environment==BENV_WATER;
    bool beach=b->environment==BENV_SAND;
    int winter=winter_stage(g->area,d);
    bool cave=b->environment==BENV_CAVE || winter==WINTER_ICE;
    bool gym=mikan_stage(d);
    bool studio=radio_stage(d) || haunted_stage(d);
    bool jungle=!sea && jungle_stage(d);
    Color penumbra=deep?0x418e90:studio?0x29304c:cave?0x1d132c:gym?0x828b8c:sea?0x635c62:jungle?0x38653e:beach?0xc99362:0x51864c;
    Color shadow=deep?0x205f70:studio?0x151f37:cave?0x0d0618:gym?0x5b6474:sea?0x494555:jungle?0x244d32:beach?0xb27e54:0x406f47;
    if(winter) {
        shadow=winter_shadow(winter);
        penumbra=color_mix(shadow,winter==WINTER_PASS?0xe5ffff:0x8cd6fa,105);
    }
    bool result=d->ending && d->trainer && b->result==BATTLE_WON;
    bool entry=result || (kind==BE_APPEARED && b->event.side!=3);
    bool reveal=kind==BE_SEND;
    bool wild=duel_wild_intro(d);
    bool slide=entry && !wild && !result;
    float progress=entry && !result?ease(t,0,DUEL_SLIDE):1;
    bool tutorial=d->demo && kind==BE_THROW;
    bool toss=kind==BE_SAFARI_TOSS;
    bool capture=toss || (kind==BE_THROW && !d->demo);
    float cast=t-duel_cast_delay(d);
    int side=b->event.side<4?b->event.side:0;
    if(d->ordering) {trainer_order(g,d,surface,sea,beach,side);return;}
    int held=d->demo || !b->doubles || b->mon[1].hp?1:3;
    bool first=reveal && !duel_full_draw(d) && !d->incoming;
    bool swap=reveal && duel_full_draw(d) && !d->incoming;
    float action=swap?t-DUEL_SWAP_WINDUP:t;
    float throw_time=duel_throw_time(entry,action);
    if(entry && (b->safari.active || d->trainer))throw_time=-1;
    float retreat=(first||tutorial)?ease(t,.64f,1.21f):0;
    bool trainer=entry || (capture && cast<.56f) || ((first||tutorial) && retreat<1) || (swap && t<DUEL_SWAP_LAND+.93f);
    // The wild close-up starts between both sides. Orange is already
    // standing at her mark when the camera clears her shoulder.
    if(result || (wild && t<1.22f) || (entry && d->trainer && t>1.45f))trainer=false;
    int outgoing=reveal?side:0;
    const float stand_x=DUEL_STAND_X,stand_z=DUEL_STAND_Z;
    float tx=stand_x+(slide?5.12f*(1-progress):0)-2.72f*retreat;
    float tz=stand_z-.13f*ease(throw_time,2.03f,2.32f);
    float dir=3.55f-1.28f*ease(throw_time,.76f,1.48f)+.27f*ease(throw_time,1.88f,2.32f);
    if(slide && b->guest_class) {
        tx=paired_entry(progress);
        dir-=.92f*ease(progress,.47f,.96f);
    }
    if(entry && b->safari.active) {
        float mx,mz;
        duel_stand(d,0,&tx,&tz);
        duel_position(d,held,&mx,&mz);
        dir=atan2f(mx-tx,mz-tz);
        tx+=6.35f*(1-progress);
    }
    if(swap)dir=2.86f-.33f*ease(throw_time,1.42f,2.3f);
    if(capture) {
        float mx,mz;
        duel_stand(d,0,&tx,&tz);
        duel_position(d,held,&mx,&mz);
        dir=atan2f(mx-tx,mz-tz);
        throw_time=DUEL_COCK+DUEL_RELEASE+cast;
    }
    float x[4],z[4],y[4]={0},yaw[4]={2.45f,-.48f,2.45f,-.48f};
    DuelSize body[4]={0};
    float h[4]={0},squash[4]={0};
    bool doll[4]={false};
    for(int i=0;i<4;i++)duel_position(d,i,&x[i],&z[i]);
    Lens cam=d->camera;
    if(entry) {
        if(d->ambush==SHADOW_SKY) {
            float fly=1-progress;
            float dxp=-4.18f*fly,dzp=-2.62f*fly,drop=3.33f*fly*fly;
            x[1]+=dxp;z[1]+=dzp;y[1]+=drop;
            // Track most of the dive. Leave enough travel in the frame
            // for the bird to cross the beach before it reaches its mark.
            if(wild) {
                cam.x+=.81f*dxp;
                cam.z+=.81f*dzp;
                cam.y+=.81f*drop;
            }
        } else if(d->ambush==SHADOW_DEPTHS) {
            y[1]+=-1.95f*(1-progress)+1.25f*sinf(progress*3.141593f);
        } else if(slide)x[1]-=9.6f*(1-progress);
    }
    DuelFooting footing[4]={0};
    for(int i=0;i<4;i++) {
        uint16_t id=duel_species(d,i);
        if(!id || !d->visible[i])continue;
        if(sea || deep)footing[i]=duel_footing(id);
        if(reveal && d->incoming && i!=side)continue;
        if(capture && i!=held)continue;
        const PartyMon *appearance=duel_appearance(d,i);
        bool ok=monster_load_form(i,id,duel_shiny(d,i),appearance?appearance->bytes[PM_FORM]:0);
        assertf(ok,"Cannot load monster %d for battle",id);
        if(!(i&1) && bd_base_species(id)==BD_CHARIZARD)yaw[i]=2.201f;
        body[i]=duel_size(id);
        h[i]=body[i].height;
        if(d->motion[i]==AN_HOP)y[i]+=.19f*fabsf(sinf(t*7.14f));
        if(d->motion[i]==AN_SWAY)yaw[i]+=.50f*sinf(t*14.28f)*sinf(t*3.57f);
        if(d->fx.data) {
            FxPose pose=move_fx_pose(&d->fx,i,duel_fx_time(d));
            h[i]*=pose.scale;
            x[i]+=pose.x;y[i]+=pose.y;z[i]+=pose.z;yaw[i]+=pose.angle;
        }
        const BattleEffects *effect=&b->effect[i];
        if(effect->charging && (kind!=BE_USED || side!=i) &&
           (effect->last_move==BD_FLY || effect->last_move==BD_DIG ||
            effect->last_move==BD_DIVE || effect->last_move==BD_BOUNCE))h[i]=0;
        if(deep && footing[i]!=DUEL_REEF)y[i]+=.22f+.113f*wave_sin(1.85f*d->clock+2.3f*i);
        if(sea && footing[i]==DUEL_HOVER)y[i]+=.087f;
        if(sea && footing[i]==DUEL_SWIM) {
            y[i]+=-.062f+.055f*sinf(d->clock*2.55f+2.3f*i);
            // Use the final scaled height on the way in and out.
            if(bd_base_species(id)==BD_GYARADOS)body[i].lift-=.31f;
            else if(id==BD_ONIX_CRYSTAL)body[i].lift-=.072f;
        }
        doll[i]=duel_substitute(d,i);
        if(doll[i]) {
            h[i]=1.02f;
            body[i]=(DuelSize){.center=.50f,.shadow=.46f};
            if(kind==BE_EFFECT && side==i && b->event.doll) {
                if(b->event.doll==DOLL_CREATE) {
                    float fall=ease(t,.16f,.48f);
                    h[i]*=.25f+.75f*ease(t,.16f,.35f);
                    y[i]+=.41f*(1-fall);
                    squash[i]=ease(t,.43f,.51f)*(1-ease(t,.51f,.68f))*.48f;
                } else {
                    float k=ease(t,.085f,.19f)*(1-ease(t,.19f,.54f));
                    x[i]+=(i&1?.22f:-.22f)*k;
                    z[i]+=(i&1?-.28f:.28f)*k;
                    squash[i]=k*.62f;
                    if(b->event.doll==DOLL_BREAK)h[i]*=1-ease(t,.28f,.46f);
                }
            }
        }
        duel_knockback(d,i,&x[i],&y[i],&z[i]);
        if(kind==BE_DAMAGE && side==i && b->mon[i].hp) {
            float walk=ease(t-d->start[i],.635f,1.055f);
            yaw[i]+=.19f*sinf(walk*6.2831853f);
        }
    }
    duel_attack(d,x,y,z,yaw,h);
    ChildLeap leap={0};
    bool bond=duel_child(d,&leap);
    if(bond) {
        yaw[d->attacker]=leap.yaw;
        yaw[side]=leap.yaw+3.14159265f;
        // The active diagonal can run through the other two lanes.
        for(int i=0;i<4;i++)if(i!=side && i!=d->attacker)h[i]=0;
    }
    duel_motions(d);
    if(kind==BE_RECALL) {
        float retract=ease(t,.09f,.55f);
        y[side]+=.56f*retract;
        h[side]*=1-retract;
    }
    if(reveal)h[side]*=ease(t,duel_launch(d)-.027f,duel_launch(d)+.25f);
    if(kind==BE_THROW && !duel_deflect(d)) {
        float pull=ease(cast,.36f,.57f);
        h[held]*=1-pull;
        y[held]+=.55f*pull;
    }
    if(toss && b->event.detail==BATTLE_ROCK) {
        float age=cast-duel_safari_flight(d);
        float push=ease(age,0,.105f)*(1-ease(age,.14f,.53f));
        x[held]+=.096f*push;z[held]-=.175f*push;
        y[held]+=.091f*4*push*(1-push);
        yaw[held]+=.167f*push;
    }
    if(b->safari.active && kind==BE_FLED && side==held) {
        float k=ease(t,.09f,.89f);
        x[held]+=5.56f*k;z[held]-=3.21f*k;
        yaw[held]+=2.61f*ease(t,.01f,.24f);
        y[held]+=.081f*fabsf(sinf(19*t))*ease(t,.14f,.32f);
    }
    if(kind==BE_BREAK_FREE)h[held]*=ease(t,0,.22f);
    if(kind==BE_FAINT)h[side]*=1-ease(t,1.26f,1.54f);
    bool mega=kind==BE_MEGA;
    bool zenith=mega && b->event.amount==BD_MARSHADOW_ZENITH;
    if(mega && t<MEGA_REVEAL) {
        float coil=ease(t,1.29f,1.54f);
        y[side]+=body[side].top*.49f*coil;
        h[side]*=1-coil;
    }
    for(int i=0;i<4;i++)y[i]+=body[i].lift*h[i];
    int thrower=d->demo==DUEL_PRIMA?ACT_PRIMA:ACT_ORANGE;
    Game posed={.time=d->clock,.underwater=deep,.challenge=true,.distance=3,.dialog=-1,.throw_ball=throw_time};
    float release_pos[3]={0};
    bool projectile=(first||swap||tutorial) && action>=DUEL_RELEASE;
    float arc=swap?DUEL_SWAP_ARC:DUEL_FIRST_ARC;
    float u=fminf(1,fmaxf(0,(action-DUEL_RELEASE)/arc));
    if(capture && cast>=0 && cast<.51f) {
        Game release=posed;
        release.throw_ball=DUEL_COCK+DUEL_RELEASE;
        if(deep)release.time-=cast;
        actor_throw_grip(&release,ACT_ORANGE,dir,tx,tz,release_pos);
    }
    if(projectile && u<1) {
        Game release=posed;
        release.throw_ball=DUEL_COCK+DUEL_RELEASE;
        if(deep)release.time-=action-DUEL_RELEASE;
        actor_throw_grip(&release,thrower,swap?2.53f:2.54f,stand_x,stand_z-.13f,release_pos);
    }
    Pt travel=P(release_pos[0]*(1-u)+x[outgoing]*u,
                release_pos[1]*(1-u)+.51f*u+u*(1-u)*3.16f,
                release_pos[2]*(1-u)+z[outgoing]*u);
    int focus=kind==BE_USED?gesture_camera(d,&cam,body):-1;
    if(swap && projectile && u<1) {
        float follow=ease(u,0,.33f)*(1-ease(u,.78f,1));
        cam.x+=(travel.x-cam.x)*follow;
        cam.z+=(travel.z-cam.z)*follow;
        cam.y+=(travel.y-cam.y)*follow;
    }
    float tangent=1.f/312.611f;
    FxPoint shake=move_fx_shake(&d->fx,duel_fx_time(d));
    float slide_x=shake.x*tangent*cam.distance;
    cam.x+=cosf(cam.yaw)*slide_x;cam.z-=sinf(cam.yaw)*slide_x;
    cam.y+=shake.y*tangent*cam.distance;
    if(kind==BE_DAMAGE && b->event.critical) {
        float beat=t-d->start[side]+.085f;
        float wave=ease(beat,.03f,.08f)*(1-ease(beat,.10f,.33f));
        cam.y+=sinf(beat*64)*.052f*wave;
    }
    light_update(g);
    LightSet day=light;
    bool noon=full_daylight;
    ArenaSky sky=arena_sky(d);
    // Starfall is local scenery. A move may replace Misty Terrain without
    // turning off the sky. An actual storm still covers the stars.
    FieldWeather night={.age=g->weather.age+d->clock,.visible=SKY_STARFALL,.strength=1};
    sky_battle=!deep && !cave && !gym && winter!=WINTER_GYM && !studio && !b->tournament && !b->safari.active &&
               !sky.weather && field_starfall(g);
    if(sky_battle) {
        sky_weather=&night;
        weather_light();
        if(light.stars<196)light.stars=196;
        full_daylight=false;
    }
    if(winter)winter_light(winter);
    else if(cave)chamber_light();
    if(gym || studio)full_daylight=true;
    if(haunted_stage(d))derelict_light();
    sky_light(sky);
    squall_light(d);
    if(jungle)canopy_light();
    if(deep)trench_light();
    begin_stage(g,surface,P(cam.x,cam.y,cam.z),cam.yaw,cam.pitch,cam.distance,42,!deep && !cave && !gym && !jungle && !studio);
    // Project the actual camera-space centers after movement and recoil.
    for(int i=0;i<4;i++) {
        float dx=x[i]-cam.x,dy=y[i]+h[i]*body[i].center-cam.y,dz=z[i]-cam.z;
        float ahead=sn*dx+cs*dz;
        float depth=fmaxf(.4f,cam.distance-ct*ahead-st*dy);
        float scale=1/(depth*tangent);
        d->anchor[i]=(FxPoint){(int)(160.5f+scale*(cs*dx-sn*dz)),
                                (int)(120.5f+scale*(st*ahead-ct*dy))};
    }
    // Do not let a nearer battler fill the lens when orbiting a
    // teammate or a trainer. Keep off-axis actors and their poses.
    if(d->look.held || d->look.focus || d->look.returning) {
        for(int i=0;i<4;i++)if(h[i]>.02f && i+1!=d->look.focus) {
            float dx=x[i]-cam.x,dz=z[i]-cam.z;
            float ahead=sn*dx+cs*dz;
            float depth=cam.distance-ct*ahead-st*(y[i]+h[i]*body[i].center-cam.y);
            float radius=fminf(1.76f,h[i]*fmaxf(.40f,body[i].shadow));
            // A submerged swimmer can fan its fins across Orange's
            // kicking feet well outside its shadow. Keep her silhouette
            // clear in the inspection shot, including the near 3/4 view.
            if(deep && d->look.focus==LOOK_TRAINER)
                radius=fminf(2.25f,fmaxf(radius,h[i]*body[i].reach)+.46f);
            if(depth<.43f || (ahead>.13f && fabsf(cs*dx-sn*dz)<radius &&
               (d->look.focus || depth<radius*1.5f)))h[i]=0;
        }
    }
    float source_height=d->fx.data?h[d->fx.actor]:0;
    if(focus>=0) {
        // Only the featured rig and its echoes should cross this sightline.
        for(int i=0;i<4;i++)if(i!=focus && h[i]>.02f) {
            if(guard_team(d->fx.move) && i==(focus^2))continue;
            float dx=x[i]-x[focus],dz=z[i]-z[focus];
            if(sn*dx+cs*dz>-.6f)h[i]=0;
        }
    }
    if(!bond && (kind==BE_MEGA || kind==BE_DAMAGE || kind==BE_FAINT)) {
        // A teammate between the camera and its subject can fill the
        // entire picture in doubles. Keep everyone behind the focal plane.
        for(int i=0;i<4;i++)if(i!=side && h[i]>0) {
            float dx=x[i]-x[side],dz=z[i]-z[side];
            float depth=sn*dx+cs*dz;
            bool close=d->fx.data && d->fx.actor==i && move_fx_mesh(&d->fx)==FX_TRAVEL;
            float clearance=(close?.45f:1.5f)+depth*.15f;
            if(kind==BE_MEGA || (b->doubles && (i&1)==(side&1)) ||
               (depth>.22f && fabsf(cs*dx-sn*dz)<clearance))h[i]=0;
        }
    }
    if((!mega || !mega_vista(t)) && (!slide || t>.48f)) {
        if(deep)trench_arena(d->clock);
        else if(sea) {
            sea_arena(d,sky.terrain);
            if(trainer && (!entry || t>.60f)) {
                if(b->surfing)surfboard(origin_x+tx,-.011f,origin_z+tz,2.69f);
                else if(!on_pond(b))battle_reef(origin_x+tx,origin_z+tz,1.53f,1.06f,7);
            }
        } else battle_ground(g->area,cam.yaw,sky.terrain,beach,d);
    }
    if(slide && t<.91f)speed_lines(t);
    // Keep limbs, head, and the raised Ball together throughout the
    // trainer slide. A switch uses the same two palm sockets in reverse view.
    uint16_t shell=b->safari.active?BAG_SAFARI_BALL:capture?d->ball:d->demo?BAG_POKE_BALL:party_ball(duel_member(d,outgoing));
    if(trainer && throw_time>=.57f && throw_time<DUEL_COCK+DUEL_RELEASE) {
        float hand[3];
        actor_throw_grip(&posed,thrower,dir,tx,tz,hand);
        float size=(.175f+.328f*ease(throw_time,1.36f,1.55f)-.042f*ease(throw_time,1.55f,1.70f))
                   *ease(throw_time,.57f,.67f);
        if(toss)safari_prop(P(hand[0]+origin_x,hand[1],hand[2]+origin_z),
                             b->event.detail==BATTLE_BAIT,size/.46f,0);
        else ball_spin(hand[0]+origin_x,hand[1],hand[2]+origin_z,size,shell,0);
    }
    if((first || swap) && projectile && u<1) {
        ball_spin(origin_x+travel.x,travel.y,origin_z+travel.z,.46f*(1-ease(u,.93f,1)),shell,
                  u*(first?9.424778f:12.56637f));
    }
    if(trainer && (!entry || t>.60f)) {
        if(deep)water_shadow(origin_x+tx,origin_z+tz,.51f);
        else disc(origin_x+tx,.008f,origin_z+tz,.41f,.28f,
                  winter?shadow:studio?0x151f37:cave?0x180e23:gym?0x755138:sea?0x6f665b:jungle?0x315d3c:0x507c3d);
    }
    if((kind==BE_THROW && cast>=0) || kind==BE_SHAKE || kind==BE_CAUGHT) {
        float offset=cast;
        float u=kind==BE_THROW?ease(offset,0,.50f):1;
        float v=kind==BE_THROW?ease(offset,.56f,.90f):1;
        float rock=kind==BE_SHAKE?sinf(t*11.42f)*(1-.45f*ease(t,.24f,.55f)):0;
        float hx=release_pos[0],hy=release_pos[1],hz=release_pos[2];
        float by=hy+(.70f-hy)*u+.78f*sinf(u*3.14159f)-.54f*v;
        if(kind==BE_THROW && offset>.90f) {
            float beat=(offset-.90f)/DUEL_BOUNCE_STEP;
            if(beat<3) {
                int n=(int)beat;
                float f=beat-n;
                by+=4*f*(1-f)*(.335f/(1+n*1.53f));
            }
        }
        float spin=kind==BE_THROW?12.56637f*fminf(1,offset/.43f):.52f*rock;
        float open=kind==BE_THROW?ease(offset,.33f,.44f)*(1-ease(offset,.51f,.59f)):0;
        Pt socket=P(origin_x+x[held],.68f,origin_z+z[held]);
        bool deflect=kind==BE_THROW && duel_deflect(d);
        if(kind==BE_THROW && !deflect)ball_flash(socket,offset+.036f,true);
        float bx=origin_x+hx+(x[held]-hx)*u+cs*.09f*rock;
        float bz=origin_z+hz+(z[held]-hz)*u-sn*.09f*rock;
        if(deflect) {
            float hit=ease(cast,.36f,.94f);
            bx-=hit*3.89f;by+=hit*(5.11f-hit*4.98f);bz+=hit*.96f;
            spin+=hit*12.56f;open=0;
        }
        ball_shell(bx,by+.019f*fabsf(rock),bz,.95f-.49f*(1-u),
                   d->ball?d->ball:BAG_POKE_BALL,spin,open);
        if(deep)water_shadow(origin_x+x[held],origin_z+z[held],.23f);
        else disc(origin_x+x[held],.012f,origin_z+z[held],.22f,.165f,
                  winter?shadow:studio?0x151f37:cave?0x180e23:sea?0x337e92:0x528848);
        if(kind==BE_CAUGHT && t<.79f) {
            // Three small glints emerge from the clasp and fall away.
            for(int i=-1;i<=1;i++) {
                float p=ease(t,i?.134f:.086f,i?.70f:.78f),arc=4*p*(1-p);
                float dx=i*.72f*p;
                Pt point=P(socket.x+cs*dx+sn*.24f,.22f+arc*(i?.47f:.76f),socket.z-sn*dx+cs*.24f);
                glint(point,.138f*arc,.32f,b->critical_capture?0xff9b30:0xffda3e);
            }
        }
    }
    if(toss) {
        float mx,mz;
        duel_position(d,held,&mx,&mz);
        safari_cast(d,release_pos,mx,mz,body[held]);
    }
    TrainerPose line[4]={0};
    arrange_trainers(line,d,entry,progress,trainer,sea,shell);
    if(kind==BE_RECALL)ball_light(x[side],z[side],t,true);
    if(reveal)ball_light(x[side],z[side],t-duel_launch(d)+.055f,false);
    if(kind==BE_BREAK_FREE) {
        if(t<.18f)ball_shell(origin_x+x[held],.16f+.22f*ease(t,0,.18f),origin_z+z[held],
            .95f*(1-ease(t,.045f,.18f)),d->ball,0,ease(t,0,.08f));
        ball_light(x[held],z[held],t,false);
    }
    if(kind==BE_EFFECT && b->event.doll) {
        Pt center=P(origin_x+x[side],y[side]+.53f,origin_z+z[side]);
        if(b->event.doll==DOLL_CREATE)ball_flash(center,t-.06f,false);
        else {
            float hit=ease(t,.085f,.14f)*(1-ease(t,.14f,.28f));
            glint(P(center.x+sn*.45f,center.y,center.z+cs*.45f),.46f*hit,.34f,0xffdf7e);
            if(b->event.doll==DOLL_BREAK)ball_flash(center,t-.33f,false);
        }
    }
    if(entry && d->ambush==SHADOW_DEPTHS && t>.19f && t<1.28f) {
        float u=(t-.19f)/1.09f;
        float radius=.29f+u*1.32f;
        ripple(origin_x+x[1],origin_z+z[1],radius,.146f*(1-u),0xe8ffff,0x21);
        for(int i=0;i<8;i++) {
            float r=radius*(i&1?.87f:1.1f);
            float high=u*(1-u)*(i&1?3.54f:2.45f);
            glint(P(origin_x+x[1]+dx[i]*r,.11f+high,origin_z+z[1]+dz[i]*r),
                     .136f*(1-u),.66f,0x98f3ff);
        }
    }
    if(kind==BE_DAMAGE && b->event.amount) {
        float passed=t-d->start[side];
        float impact=ease(passed,0,.05f)*(1-ease(passed,.05f,.22f));
        float width=b->event.critical?.98f:.57f;
        float near=fmaxf(.30f,h[side]*body[side].shadow);
        Pt spark=bond?P(origin_x+leap.contact[0]+sn*.32f,leap.contact[1],origin_z+leap.contact[2]+cs*.32f):
            P(origin_x+x[side]+sn*near,y[side]+h[side]*body[side].center,origin_z+z[side]+cs*near);
        if(bond || !brawl_move(b->event.move))
            glint(spark,impact*width,.31f,b->event.critical?0xff892a:0xffeb88);
        // Dust trails follow the actual horizontal impact, then settle at
        // the landing spot. Shorter puffs mark the first returning foot.
        for(int j=0;j<6;j++) {
            float p=(passed-.06f-.044f*j)*3.22f;
            if(p<=0 || p>=1)continue;
            float a=j*2.4f,r=.25f+.32f*p;
            Pt pt=P(origin_x+x[side]+cosf(a)*r,.04f+p*.19f,origin_z+z[side]+sinf(a)*r);
            glint(pt,sinf(p*3.141593f)*.077f,.84f,sea?0xc8f9ff:0xcaa059);
        }
    }
    if(!slide || t>.62f) {
        for(int i=0;i<4;i++) if(h[i]>.05f) {
            // The shadow contracts at altitude and disappears beneath
            // the floor. A moving wake marks a dive separately.
            bool moving=d->fx.data && (d->fx.actor==i || d->fx.target==i) &&
                        move_fx_mesh(&d->fx)==FX_TRAVEL;
            float scale=moving?1-.78f*ease(y[i],.22f,3.55f):1;
            if(moving && (y[i]<-.36f || y[i]>4.4f))continue;
            float w=body[i].shadow*h[i]*scale;
            if(deep)water_shadow(origin_x+x[i],origin_z+z[i],w);
            else if(sea && footing[i]!=DUEL_REEF) {
                y_base=REEF_Y;
                if(cave)w*=.73f;
                water_shadow(origin_x+x[i],origin_z+z[i],w);
                if(footing[i]==DUEL_SWIM)
                    ripple(origin_x+x[i],origin_z+z[i],w+.065f*sinf(3*d->clock+i),.066f,0xf0ffff,0x24);
                y_base=0;
            } else {
                disc(origin_x+x[i],.009f,origin_z+z[i],w,.71f*w,penumbra);
                disc(origin_x+x[i],.018f,origin_z+z[i],w*.72f,.51f*w,shadow);
            }
        }
    }
    if(bond) {
        float w=leap.radius;
        disc(origin_x+leap.x,.014f,origin_z+leap.z,w,.73f*w,penumbra);
        disc(origin_x+leap.x,.019f,origin_z+leap.z,w*.68f,.51f*w,shadow);
    }
    for(int i=0;i<4;i++)if(doll[i] && h[i]>.02f)
        doll_model(P(origin_x+x[i],y[i],origin_z+z[i]),yaw[i],h[i],squash[i]);
    FxMesh mesh=d->fx.data?move_fx_mesh(&d->fx):FX_PARTICLES;
    bool projectile_fx=mesh>=FX_FLAME;
    if(mesh==FX_TRAVEL)contact_effect(d,x,y,z,h,sea);
    else if(d->fx.data && !projectile_fx)move_geometry(d,x,y,z,h,body,source_height);
    if((!slide || t>.90f) && kind!=BE_MEGA) {
        arena_conditions(sky,d->clock,sea);
        if(sky_battle) {submit();weather_particles();}
    }
    sky_battle=false;sky_weather=NULL;
    begin_models();
    if(mega) {
        mega_backdrop(t,zenith);
        if(t>MEGA_REVEAL && t<MEGA_HOLD)
            monsters_reveal(mega_window(t,2.01f,2.24f,2.32f,2.52f),
                            mega_window(t,2.34f,2.54f,2.87f,3.31f),
                            mega_window(t,2.34f,2.51f,2.75f,3.25f));
    }
    monsters_formation(1);
    bool live=d->fx.data && !d->fx.charge && duel_fx_time(d)>=0 && duel_fx_time(d)<d->fx.seconds;
    if(live)actor_gesture(d,x,y,z,yaw,h,doll);
    for(int j=3;j>=0;j--)if(h[j]>.02f && !doll[j]) {
        if(live && d->fx.move==BD_SPLASH && d->fx.actor==j)
            splash_body(d,j,x[j],y[j],z[j],yaw[j],h[j]);
        else if(bond && j==d->attacker)
            monster_draw_pair(j,x[j],y[j],z[j],yaw[j],h[j],d->clock,leap.shift);
        else {
            if(deep || sea || b->environment==BENV_POND)monster_swim(j,0);
            monster_draw(j,x[j],y[j],z[j],yaw[j],h[j],d->clock);
        }
    }
    if(projectile_fx) {
        // The emitting joint is available once the body matrices have
        // been posed. Opaque effects share the actors' depth buffer.
        light_ink(light.stone,light.ambient);
        light_solid();
        rdpq_mode_alphacompare(0);
        t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
        move_geometry(d,x,y,z,h,body,source_height);
        submit();
    }
    actors_begin();
    if(trainer)actor_draw(&posed,thrower,tx,0,tz,dir,false,false);
    for(int i=0;i<4;i++)if(line[i].visible)draw_trainer(d,&line[i]);
    if(gym && !mega && (!slide || t>.9f))bath_steam(SPRING_ARENA,d->clock);
    if(d->fx.data && d->fx.charge && mesh!=FX_TRAVEL) {
        gather_charge(d,x,y,z,h,body);
        d->layered=true;
    } else if(live && mesh==FX_WIND)d->layered=true;
    else if((live && mind_move(d->fx.move)) || (!live && mind_echo(&b->event))) {
        submit();
        mind_scene(d,x,y,z,h,body);
        d->layered=true;
    } else if(live && field_move(d->fx.move)) {
        submit();
        field_scene(d,x,y,z,h,body);
        d->layered=true;
    } else if(live && shield_move(d->fx.move)) {
        submit();
        shield_scene(d,x,y,z,h,body);
        d->layered=true;
    } else if((live && brawl_move(d->fx.move)) ||
              (!live && kind==BE_DAMAGE && brawl_move(b->event.move) && !b->parental)) {
        submit();
        brawl_scene(d,x,y,z,h,body);
        d->layered=true;
    } else if((live && strike_move(d->fx.move)) || (!live && kind==BE_DAMAGE &&
              b->event.move==BD_FURY_SWIPES && b->hit_num>1 && !b->parental)) {
        submit();
        strike_scene(d,x,y,z,h,body);
        d->layered=true;
    } else if(live)d->layered=particles(d,mesh,x,y,z,h,body,doll);
    if(mega)mega_burst(t,zenith,side);
    if(wild && t<.74f)wild_arrival(t);
    finish_display();
    light=day;full_daylight=noon;
}
