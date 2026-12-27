#include "reef.h"

// Project the submerged maps in four-unit cells.
// Sand, shoals and light wells stay anchored while the camera orbits.
__asm__(".pushsection .rodata\n.balign 16\nreef_maps:\n.incbin \"art/reef_tiles.i4\"\n.popsection");
extern const uint8_t reef_maps[4096];

static void sea_lace(int layer,float u,float v) {
    surface_t img=surface_make_linear((void *)(reef_maps+2048*layer),FMT_I4,64,64);
    rdpq_texparms_t parms={
        .s={.repeats=REPEAT_INFINITE,.translate=u},
        .t={.repeats=REPEAT_INFINITE,.translate=v}
    };
    atlas_end();
    rdpq_mode_alphacompare(0);
    rdpq_mode_filter(FILTER_BILINEAR);
    rdpq_tex_upload(TILE0,&img,&parms);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
}
// The inactive terrain window holds the complete 12 by 12 seabed.
// Build each visible page once. Both texture passes and all later
// camera angles reuse the same RSP positions and baked light wells.
typedef struct {
    T3DMat4FP shift;
    uint32_t magic;
    uint16_t ready[12][12];
    int place;
    T3DVertPacked page[144][13] __attribute__((aligned(16)));
} ReefSand;
_Static_assert(sizeof(ReefSand)<=STAGE_SIDE_BYTES,"sand cache");
static ReefSand *sand_cache(const Mount *m) {
    ReefSand *sand=overworld_borrow(0,sizeof(ReefSand));
    if(resident_ride!=RIDE_DIVE || sand->magic!=0x49575344 || sand->place!=m->place) {
        sand->magic=0x49575344;
        sand->place=m->place;
        memset(sand->ready,0,sizeof(sand->ready));
        t3d_mat4fp_identity(&sand->shift);
    }
    float delta[]={-m->x*SCALE,0,-m->z*SCALE};
    t3d_mat4fp_set_pos(&sand->shift,delta);
    data_cache_hit_writeback(&sand->shift,sizeof(sand->shift));
    return sand;
}
static void sand_page(T3DVertPacked *page,int i,int j,const Mount *m) {
    for(int k=0;k<25;k++) {
        int u=i*4+k%5,v=j*4+k/5;
        int x=u*2-48,z=v*2-48;
        int16_t height=reef_nodes[reef_sample(v)][reef_sample(u)];
        float glow=1-ride_ease(.42f+.14f*deep_edge(m->place,x,z));
        int l=(int)fmaxf(0,fminf(256,90+glow*139+(height/128.f+14.6f)*35));
        int16_t *pos=t3d_vertbuffer_get_pos(page,k),*uv=t3d_vertbuffer_get_uv(page,k);
        pos[0]=x*SCALE;pos[1]=height;pos[2]=z*SCALE;
        *t3d_vertbuffer_get_color(page,k)=(color_mix(0x208eac,0xfdfad3,l)<<8)|255;
        uv[0]=512*(k%5);uv[1]=512*(k/5);
    }
    data_cache_hit_writeback(page,26*16);
}
static void sea_sand(const Mount *m) {
    ReefSand *sand=sand_cache(m);
    T3DVertPacked *mesh[144];
    int n=0;
    float x0=origin_x-m->x-44,z0=origin_z-m->z-44;
    float pulse=m->clock;
    int a=(int)floorf(m->x*.125f);
    int b=(int)floorf(m->z*.125f);
    for(int j=b;j<b+12;j++)for(int i=a;i<a+12;i++) {
        if(!air_visible(x0+i*8,-14.6f,z0+j*8,6.58f,31))continue;
        int col=(i+36)%12,row=(j+36)%12;
        unsigned tag=1+(j+32)*64+(i+32);
        T3DVertPacked *page=sand->page[row*12+col];
        if(sand->ready[row][col]!=tag) {
            sand_page(page,i,j,m);
            sand->ready[row][col]=tag;
        }
        mesh[n++]=page;
    }
    t3d_matrix_push(&sand->shift);
    sea_lace(0,0,0);
    rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(0,0,0,1)));
    for(int i=0;i<n;i++) {
        t3d_vert_load(mesh[i],0,26);
        t3d_tri_draw_strip_and_sync(ground_strip,40);
    }
    // A separate, low-opacity pass uses exactly the same positions
    // and depth. The sun pattern drifts while the sand stands still.
    rdpq_mode_push();
    rdpq_mode_zbuf(true,false);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_set_prim_color(RGBA32(194,253,255,126));
    sea_lace(1,32+5*wave_sin(pulse*.64f),32+5*wave_sin(pulse*1.03f));
    rdpq_mode_combiner(RDPQ_COMBINER1((0,0,0,PRIM),(TEX0,0,PRIM,0)));
    for(int i=0;i<n;i++) {
        t3d_vert_load(mesh[i],0,26);
        t3d_tri_draw_strip_and_sync(ground_strip,40);
    }
    rdpq_mode_pop();
    t3d_matrix_pop(1);
    travel_solid();
}
static void sea_roof(const Mount *m) {
    // Keep the ceiling bright over every cell that allows resurfacing.
    float x0=origin_x-m->x,z0=origin_z-m->z;
    float phase=fmodf(m->clock*1.4f,32.f);
    bind_ocean();
    rdpq_mode_combiner(RDPQ_COMBINER1((TEX0,0,SHADE,0),(0,0,0,1)));
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    int ox=(int)floorf(m->x/12),oz=(int)floorf(m->z/12);
    for(int j=oz-4;j<oz+4;j++)for(int i=ox-4;i<ox+4;i++) {
        float x=x0+12*i,z=z0+12*j;
        if(!air_visible(x+6,0,z+6,9,38))continue;
        if(count>BATCH-4)submit();
        for(int k=0;k<4;k++) {
            int u=(i+(k<2))*12,v=(j+(k&1))*12;
            uv_point(P(x0+u,0,z0+v),128*u,128*v,m->place==CRYSTAL_B2F?0x243e70:0x347eaf);
        }
    }
    submit();
    sea_lace(1,32+phase,40+.2f*phase);
    rdpq_set_prim_color(RGBA32(255,255,236,255));
    rdpq_mode_combiner(RDPQ_COMBINER1((PRIM,SHADE,TEX0,SHADE),(0,0,0,1)));
    int ax=(int)floorf(m->x/4),az=(int)floorf(m->z/4);
    for(int b=az-10;b<=az+10;b++)for(int a=ax-10;a<=ax+10;a++) {
        if(dive_cell(m->place,a+deep_cx(m->place),b+deep_cz(m->place))!='j')continue;
        float u=x0+4*a,v=z0+4*b;
        if(!air_visible(u+2,0,v+2,3.2f,33))continue;
        if(count>BATCH-4)submit();
        for(int k=0;k<4;k++) {
            int i=a+(k<2),j=b+(k&1);
            float edge=deep_edge(m->place,4*i,4*j);
            int f=(int)(ride_ease(-edge*.26f)*202);
            uv_point(P(x0+4*i,-.039f,z0+4*j),512*i,512*j,color_mix(0x48bcce,0xd6fff5,f));
        }
    }
    travel_solid();
}

#include "reef_garden.inc"
#include "deep_stage.inc"

static void water_bubble(Pt p,float r,int alpha) {
    float x=p.x,y=p.y,z=p.z;
    if(!air_visible(x,y,z,r,23) || (x-eye_x)*(x-eye_x)+(z-eye_z)*(z-eye_z)<36*r*r)return;
    if(count>BATCH-13)submit();
    int k=count;
    sky_point(p,0x52aeec,alpha/4);
    for(int i=0;i<8;i++) {
        float h=r*dz[i],u=r*dx[i];
        sky_point(P(x+u*cs-h*st*sn,y+h*ct,z-u*sn-h*st*cs),
                  i<4?0xaefaff:0x85dbff,i==2 || i==6?alpha:alpha/2);
        face(k,k+i+1,k+1+((i+1)&7));
    }
    float b=.45f*r,d=-.39f*r;
    Pt a=P(x+cs*d-b*st*sn,y+b*ct,z-sn*d-b*st*cs);
    sky_point(P(a.x-.3f*r*cs,a.y,a.z+.3f*r*sn),0xeaffff,alpha);
    sky_point(P(a.x,a.y+.27f*r,a.z),0xffffff,alpha);
    sky_point(P(a.x+.32f*r*cs,a.y-.21f*r,a.z-.32f*r*sn),0xffffff,alpha);
    face(k+9,k+10,k+11);
}

// Field positions are measured down from the surface. In a battle,
// the origin is at the bottom of the reef and every bubble rises above it.
static void dive_bubble(Pt p,float r,int alpha) {
    if(p.y<=-.05f)water_bubble(p,r,alpha);
}
static void dive_glow(const Mount *m,const float lips[3]) {
    // The volume pass is depth tested against both swimmers, so the
    // curtain of light stays in the water when Orange passes through it.
    submit();
    rdpq_mode_push();
    rdpq_mode_zbuf(true,false);
    rdpq_mode_alphacompare(0);
    rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    float t=m->clock;
    for(int i=0;i<m->openings;i++) {
        float x=origin_x+m->opening[i].x-m->x,z=origin_z+m->opening[i].z-m->z;
        if(!air_visible(x,-7,z,9,31))continue;
        for(int j=0;j<7;j++) {
            float u=x+2.7f*dx[j]+wave_sin(t*.66f+j)*.16f;
            float v=z+2.7f*dz[j]+wave_sin(t*.42f+j)*.18f;
            float a=u-.85f+.24f*wave_sin(t*.99f+j*1.4f),b=v+1.01f;
            float w=.39f+.38f*(j%3),d=w*1.56f;
            if((u-eye_x)*(u-eye_x)+(v-eye_z)*(v-eye_z)<1)continue;
            if(count>BATCH-6)submit();
            int k=count;
            for(int h=-1;h<=1;h++) {
                int l=h?0:55+(int)(16*wave_sin(.83f*t+j*5.19f));
                sky_point(P(u+cs*w*h,-.073f,v-sn*w*h),0xcffffa,l);
                sky_point(P(a+cs*d*h,-14.2f,b-sn*d*h),0x80f1ed,l/10);
            }
            face(k,k+1,k+3);face(k,k+3,k+2);face(k+2,k+3,k+5);face(k+2,k+5,k+4);
        }
        for(int j=0;j<13;j++) {
            float f=weather_phase(2+t*(.091f+.011f*(j%4))+j*.393f);
            float a=dx[j&7]*(1.18f+.213f*j),b=dz[j&7]*(1.18f+.213f*j);
            dive_bubble(P(x+a+.22f*wave_sin(t+j),-14+14*f,z+b),.07f+.054f*(j%3),166);
        }
    }
    // A quiet cluster slips past the pursed lips, then a long pause.
    float pulse=dive_pulse(m);
    for(int j=0;j<4;j++) {
        float f=weather_phase(1+pulse-.046f*j);
        if(f>.58f)continue;
        float a=m->heading-.78f*m->portrait;
        float u=.092f*wave_sin(13*f+.69f*j)*fminf(1,8*f);
        float v=.042f+f*(1.15f-3.72f*game->ride);
        float x=origin_x+lips[0]+u*cosf(a)+v*sinf(a);
        float z=origin_z+lips[2]-u*sinf(a)+v*cosf(a);
        dive_bubble(P(x,lips[1]+4.29f*f*f,z),.022f+.006f*(j&1)+.073f*f,
                    (int)(224.f*(1-ride_ease((f-.36f)*4.55f))));
    }
    for(int i=0;i<10;i++) {
        float f=weather_phase(2+t*.46f+.235f*i+.126f*(i/4));
        float trail=.84f+f*(1.3f+game->ride*4.41f);
        float u=.44f*wave_sin(3*f+.31f*i)+.38f*(i%2?1:-1);
        float x=origin_x+cosf(m->heading)*u-sinf(m->heading)*trail;
        float z=origin_z-sinf(m->heading)*u-cosf(m->heading)*trail;
        float y=m->y+.41f+f*(3.08f+.43f*(i%4));
        dive_bubble(P(x,y,z),(.032f+.011f*(i%6))*(1+.3f*f),197);
    }
    submit();
    rdpq_mode_pop();
}

static void reef_frame(const Game *g,surface_t *surface,Pt *feet,Pt *rider,Saddle s,float lips[3]) {
    const Mount *m=&g->mount;
    *feet=P(origin_x,m->y-s.seat+.09f*wave_sin(2.54f*m->clock),origin_z);
    *rider=ride_seat(*feet,s,m->heading);
    actor_dive_lips(g,rider->x-origin_x,rider->y,rider->z-origin_z,lips);
    float close=ride_ease(m->portrait);
    float follow=1.f-fminf(1,fabsf(m->look));
    float pitch=(.205f+.64f*m->pitch-.089f*fabsf(m->look)+m->tilt+
                 (m->tow?.146f*follow:0))*(1-close)+.11f*close;
    float dist=(m->tow?6.27f:8.83f)*(1-close)+(1.95f+2.12f*m->tilt)*close;
    // Lapras's neck sits directly in front of her. Orbit the visible
    // cheek from here instead of passing the lens through its ear.
    bool lapras=m->species==BD_LAPRAS || m->species==BD_LAPRAS_PARTNER;
    float portrait=lapras?1.398f+.128f*m->look+.21f*m->tilt
                    :fminf(m->tow?2.63f:2.18f,2.038f+.49f*m->look);
    // Keep the small swimmer visible past Orange's shoulders even
    // during a straight tow. Restore symmetrical orbits on the C buttons.
    float trail=m->look+(m->tow?follow*(.52f-.135f*g->ride):0);
    float yaw=m->heading-3.14159265f+trail*(1-close)+portrait*close;
    float base=(m->y+.11f)*(1-close)+(lips[1]+.079f)*close;
    float u=lips[0]*close,v=lips[2]*close;
    bool grotto=m->place==CRYSTAL_B2F;
    // Move closer before the trailing camera crosses a bank. In a
    // one-cell tunnel, trade horizontal distance for a higher angle
    // to keep the full mount in view. Leave portraits at eye level.
    float ux=sinf(yaw),uz=cosf(yaw);
    float reach=dist*cosf(pitch);
    for(float r=.125f;r<=reach+.13f;r+=.25f) {
        if(deep_clear(m->place,m->x+u+ux*r,m->z+v+uz*r,.45f))continue;
        float space=fmaxf(.15f,r-.23f);
        dist=fminf(dist,fmaxf(4.29f,space/cosf(pitch)));
        if(space<dist*cosf(pitch)) {
            float desired=fminf(1.035f,acosf(space/dist));
            pitch+=fmaxf(0,desired-pitch)*(1-close);
        }
        break;
    }
    float cam_floor=reef_bottom(m->x+u+sinf(yaw)*cosf(pitch)*dist,m->z+v+cosf(yaw)*cosf(pitch)*dist)+1.42f;
    pitch=fminf(pitch,asinf(fmaxf(-.96f,fminf(.96f,(-.37f-base)/dist))));
    pitch=fmaxf(pitch,asinf(fmaxf(-.96f,fminf(.96f,(cam_floor-base)/dist))));
    bool night=light.stars>110;
    Color water=grotto?0x162f65:night?0x0e2a59:0x0c6e98;
    full_daylight=false;
    light.stone=night?0x4e8baf:grotto?0x8ebefe:0x86dace;light.ambient=0x052339;
    light.leaf=0x42b9bd;light.leaf_shade=0x042836;
    light.actor=night?0x849ab3:0xd4e7f1;
    light.bounce=0x05142a;
    // Pulling in within a narrow tunnel should not crop the rider.
    float widen=ride_ease((7.85f-dist)/3.54f)*(1-close);
    float fov=54+18*widen;
    begin_stage(g,surface,P(u,base,v),yaw,pitch,dist,fov,false);
    // Cover the entire water backdrop when a nearby bank widens the lens.
    float tangent=tanf(T3D_DEG_TO_RAD(fov)*.5f);
    rdpq_mode_zbuf(false,false);
    rdpq_mode_combiner(RDPQ_COMBINER_SHADE);
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_NO_LIGHT);
    gradient(screen_at(-5,-5,36,tangent),screen_at(325,-5,36,tangent),
             screen_at(325,245,36,tangent),screen_at(-5,245,36,tangent),
             water,water);
    submit();
    rdpq_mode_zbuf(true,true);
    travel_fog(water,grotto?5.6f:8.34f,grotto?22.f:30.3f);
    sea_roof(m);
    sea_sand(m);
    deep_banks(m);
    deep_gate(m);
    sea_garden(m);
    deep_objects(m);
}
