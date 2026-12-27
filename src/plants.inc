// One copy of each sapling and fruit tree, even when several are in
// view. The RSP transforms their paired vertices directly. The little
// fruit can detach independently and follow the animated hand.
#include "plants_data.h"
__asm__(".pushsection .data\n.balign 16\nplant_data:\n.incbin \"art/plants.bin\"\n.popsection");
extern uint8_t plant_data[PLANT_BYTES];
typedef struct {
    uint16_t vertices,indices,faces,unused;
    T3DVertPacked pairs[];
} PlantBatch;
typedef struct {
    T3DMat4FP matrix;
    uint16_t mesh;
    uint8_t kind,alpha;
} PlantPose;
static PlantPose plant_pose[6];
static int plant_count;
static int16_t *plant_strip(PlantBatch *b) {
    return (int16_t*)&b->pairs[b->vertices/2];
}
static PlantBatch *next_plant(PlantBatch *b) {
    return (PlantBatch*)(((uintptr_t)(plant_strip(b)+b->indices)+7)&~(uintptr_t)7);
}
static void init_plants(void) {
    const unsigned offsets[]={CUT_NEAR,CUT_FAR,BERRY_NEAR,BERRY_FAR};
    for(int i=0;i<4;i++) {
        PlantBatch *b=(PlantBatch*)&plant_data[offsets[i]];
        for(;b->vertices;b=next_plant(b)) {
            assert(b->vertices<=56 && !(b->vertices&1) && b->indices<=216);
            t3d_indexbuffer_convert(plant_strip(b),b->indices);
        }
        assert((uint8_t*)(b+1)<=plant_data+PLANT_BYTES);
    }
    data_cache_hit_writeback(plant_data,PLANT_BYTES);
}
static void ripe_berry(Pt at,float radius,Color ink) {
    if(radius<.012f)return;
    if(count>BATCH-10)submit();
    int k=count;
    float s=radius/127;
    for(int i=0;i<10;i++) {
        const int8_t *p=berry_geo[i];
        Color color=shade(ink,2*p[3]+14);
        if(p[3]>110)color=color_mix(color,0xfff4cc,127);
        vertex(P(at.x+p[0]*s,at.y+p[1]*s,at.z+p[2]*s),color);
    }
    for(int i=0;i<16;i++)face(k+berry_faces[i][0],k+berry_faces[i][1],k+berry_faces[i][2]);
}
// Low branches hang below the crown. Higher fruit stays in the leaf
// texture on Pinkan. Only the small trees from each map can be harvested.
static void fruit_clusters(float x,float y,float z,float k,unsigned h,float d2,float opacity) {
    if(d2>=15*15 || opacity<.2f)return;
    bool citrus=field_district==DIST_GRAPEFRUITS;
    float scale=k*opacity*(1-ease(d2,9*9,15*15));
    if(scale<.1f)return;
    for(int j=h&1;j<6;j+=2) {
        float a=j*1.04719755f+(h&7)*.23f;
        float u=cosf(a),v=sinf(a);
        float toward=(eye_x-x)*u+(eye_z-z)*v;
        if(toward<0)continue;
        float high=y+(2.22f-.09f*((int)(h>>(4*j)&7)-3))*k;
        float sway=.035f*wave_sin(2.7f*clock_s+x+4*j);
        float px=x+1.58f*k*u+sway,pz=z+1.58f*k*v;
        if(!in_view(px,high,pz,.76f))continue;
        float r=(citrus?.28f:.23f)*scale*ease(toward,0,1.8f);
        ripe_berry(P(px,high-.072f*k,pz),r,citrus?0xff9d20:0xff408e);
        ripe_berry(P(px+k*(.34f*v-.14f*u),high+.054f*k,pz-k*(.34f*u+.14f*v)),r*.84f,citrus?0xffcf36:0xff70aa);
    }
}
static void harvest(int i,Pt p,float sway,float d2,float visible) {
    bool reach=game->gathering && game->dialog==i;
    if(!reach && collected(game,i))return;
    // Oran, Micle and Drash use the dominant inks from their Bag icons.
    char initial=spots[i].label[0];
    bool pink=shore_events && shore_events[i].area==PINKAN;
    bool grepa=shore_events && shore_events[i].area==GRAPEFRUITS;
    Color color=grepa?0xffbf23:pink?0xff589d:initial=='O'?0x539bff:initial=='M'?0x88e937:0xff789a;
    float radius=(grepa?.213f:pink?.224f:.135f)*(1-ease(d2,16*16,24*24))*visible;
    if(radius<.008f)return;
    Pt grip={0};
    int picked=-1;
    if(reach) {
        actor_grip(game,&grip.x,&grip.y,&grip.z);
        grip.y+=field_height(game->x,game->z)+.021f;
        float best=1e5f;
        for(int j=0;j<FRUIT_COUNT;j++) {
            const float *fruit=fruit_joints[j];
            float x=p.x+fruit[0]-game->x,z=p.z+fruit[2]-game->z;
            float score=x*x+z*z+1.7f*(fruit[1]-1.26f);
            if(score<best){picked=j;best=score;}
        }
    }
    for(int j=0;j<FRUIT_COUNT;j++) {
        const float *q=fruit_joints[j];
        Pt at=P(p.x+q[0]+sway*q[1],p.y+q[1],p.z+q[2]);
        float r=radius;
        if(j==picked) {
            float k=ease(game->reach,.286f,GRASP_TIME);
            at.x+=(grip.x-at.x)*k;at.y+=(grip.y-at.y)*k;at.z+=(grip.z-at.z)*k;
            r*=1-ease(game->reach,.695f,.879f);
        } else if(reach)r*=1-ease(game->reach,GRASP_TIME,.68f);
        ripe_berry(at,r,color);
    }
}
static void cut_leaves(Pt p,float t) {
    // The slash and the airborne leaves live only for the cut animation.
    float k=1-ease(t,.48f,.675f);
    for(int i=0;i<11;i++) {
        float a=i*2.4f+2.11f*t,r=.26f+(.89f+.34f*(i%3))*t;
        float h=p.y+.63f+.25f*(i%4)+t*(1.72f+.44f*(i%3)-5.59f*t);
        if(h<p.y+.03f)continue;
        float x=p.x+r*dx[i&7],z=p.z+r*dz[i&7];
        float u=.136f*k*sinf(a),v=.136f*k*cosf(a);
        Color c=i%3==0?0x60c343:i&1?0xd2f158:0x178f57;
        quad(P(x-u,h,z-v),P(x-.49f*v,h+.055f*k,z+.49f*u),
             P(x+u,h+.039f,z+v),P(x+.49f*v,h-.06f*k,z-.49f*u),c);
    }
    float arc=ease(t,0,.14f),tail=ease(t,.12f,.29f);
    if(tail>=1)return;
    float a=-.96f+1.92f*tail,b=-.96f+1.92f*arc;
    float z=p.z+cs*.42f,x=p.x+sn*.42f;
    Pt l=P(x+cs*a,p.y+.94f+a*.73f,z-sn*a),r=P(x+cs*b,p.y+.94f+b*.73f,z-sn*b);
    Pt m=P((l.x+r.x)*.5f,(l.y+r.y)*.5f,(l.z+r.z)*.5f);
    quad(l,P(m.x,m.y+.11f,m.z),r,P(m.x,m.y-.11f,m.z),0xfff4b9);
}
// The title's standalone valley uses the same two meshes. The
// caller owns placement and collection state, including contact shadow.
static void queue_plant(Pt base,bool berries,float d2,float sway,float size,float visibility) {
    float x=base.x,y=base.y,z=base.z;
    assert(plant_count<(int)(sizeof(plant_pose)/sizeof(*plant_pose)));
    PlantPose *m=&plant_pose[plant_count++];
    m->kind=berries;
    m->alpha=(uint8_t)(255*visibility+.5f);
    m->mesh=berries?(d2>15*15?BERRY_FAR:BERRY_NEAR):(d2>14*14?CUT_FAR:CUT_NEAR);
    float k=size*(SCALE/512.f);
    T3DMat4 mat={.m={{k,0,0,0},{k*sway,k,0,0},{0,0,k,0},
                     {(x-origin_x)*SCALE,y*SCALE,(z-origin_z)*SCALE,1}}};
    t3d_mat4_to_fixed_3x4(&m->matrix,&mat);
    data_cache_hit_writeback(&m->matrix,sizeof(m->matrix));
}
static void plant_at(int i,float x,float y,float z) {
    bool berries=i>=0 && spots[i].type==BERRY;
    bool felled=i>=0 && !berries && collected(game,i);
    float t=1.12f-game->pickup_time;
    if(felled && (game->effect!=i || t>=.675f))return;
    float u=x-eye_x,v=z-eye_z,d2=u*u+v*v;
    if(d2>46*46 || !in_view(x,y+1.23f,z,2.16f))return;
    float visibility=1-ease(d2,38*38,46*46);
    float depth=-u*sn-v*cs;
    float ahead=(x-game->x)*sn+(z-game->z)*cs;
    if(ahead>0 && depth<cam_dist+1.7f) {
        float side=fabsf(u*cs-v*sn);
        float h=depth*st+(y+(berries?2.6f:1.95f)-eye_y)*ct;
        float mask=ease(ahead,.08f,.97f)*ease(depth,-1.16f,.42f)*ease(h,-.63f,.37f);
        visibility*=1-mask*(1-ease(side,.37f,1.34f));
    }
    if(visibility<.025f)return;
    Pt base=P(x,y,z);
    float size=felled?1-ease(t,.084f,.43f):1;
    float sway=.013f*sinf(clock_s*2.34f+x);
    if(felled) {
        cut_leaves(base,t);
        sway+=.69f*ease(t,0,.52f);
    } else if(berries) {
        if(game->gathering && game->dialog==i)
            sway+=.064f*sinf(18*game->reach)*ease(game->reach,.23f,.48f)*(1-ease(game->reach,.53f,1));
        harvest(i,base,sway,d2,visibility);
    }
    if(size<.02f)return;
    // Fit the roots to sloping ground. The baked field already supplies
    // the softer outer canopy shade.
    if(d2<22*22) {
        if(count>BATCH-9)submit();
        int start=count;
        vertex(P(x,y+.022f,z),0x425630);
        for(int j=0;j<8;j++) {
            float a=x+.475f*size*dx[j],b=z+.36f*size*dz[j];
            float h=i<0?ground_y(a-coast_dx,b-coast_dz):field_height(a,b);
            vertex(P(a,h+.029f,b),0x619341);
            face(start,start+1+j,start+1+((j+1)&7));
        }
    }
    queue_plant(base,berries,d2,sway,size,visibility);
}
static void draw_plants(bool fade) {
    if(!plant_count)return;
    int page=-1;
    for(int i=0;i<plant_count;i++) {
        PlantPose *m=&plant_pose[i];
        if(fade!=(m->alpha<255))continue;
        if(page<0) {
            if(fade)rdpq_mode_blender(RDPQ_BLENDER_MULTIPLY_CONST);
            light_texture(true);
            light_ink(light.leaf,light.leaf_shade);
            rdpq_mode_filter(FILTER_BILINEAR);
            rdpq_mode_alphacompare(100);
            t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
            t3d_matrix_push_pos(1);
        }
        if(page!=m->kind) {
            page=m->kind;
            surface_t image=surface_make_linear(plant_data+4096*page,FMT_RGBA16,64,32);
            rdpq_tex_upload(TILE0,&image,NULL);
        }
        if(fade)rdpq_set_fog_color(light_rgba(light.fog,m->alpha));
        t3d_matrix_set(&m->matrix,true);
        for(PlantBatch *b=(PlantBatch*)&plant_data[m->mesh];b->vertices;b=next_plant(b)) {
            t3d_vert_load(b->pairs,0,b->vertices);
            t3d_tri_draw_strip_and_sync(plant_strip(b),b->indices);
        }
    }
    if(page>=0) {
        t3d_matrix_pop(1);
        rdpq_mode_alphacompare(0);
        if(fade) {
            rdpq_set_fog_color(light_rgba(light.fog,255));
            rdpq_mode_blender(0);
        }
    }
}
