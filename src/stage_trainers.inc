#include "island_text.h"
// A trainer keeps the same spot behind the team through the whole turn.
// Render only those intersecting this shot. Orange and up to two opponents
// share the field animation cache and the two existing streamed mesh slots.
typedef struct {
    float x,z,dir,arm,call;
    int role;
    bool visible;
} TrainerPose;

static Game trainer_frame(const Duel *d,const TrainerPose *p) {
    return (Game){.time=d->clock,.challenge=true,.distance=p->role?9.f:6.1f,
                  .dialog=-1,.throw_ball=p->arm,.gesture=p->call};
}

static void draw_trainer(const Duel *d,const TrainerPose *p) {
    Game frame=trainer_frame(d,p);
    if(p->role && d->ending==DUEL_REPLY) {
        if(d->challenger==CH_CISSY) {
            if(d->reply->page_number==1)actor_expression(p->role,FACE_SURPRISED);
            else actor_cissy_loss(d->clock-d->order_time);
        }
        else if(d->challenger==CH_CROSS)actor_expression(p->role,FACE_GLANCE);
        else if(d->reply->talk_line==ISLE_YoungsterDonnyBeatenText)
            actor_expression(p->role,FACE_CLOSED);
    } else if(p->role && d->ending>=DUEL_MONEY && d->challenger==CH_CISSY &&
              d->battle.result==BATTLE_WON)
        actor_cissy_loss(d->clock-d->order_time);
    else if(p->role && (d->challenger==CH_CROSS || d->challenger==CH_CISSY) &&
            d->battle.phase==BATTLE_EVENT && d->battle.event.kind==BE_APPEARED &&
            d->elapsed>DUEL_SLIDE)actor_expression(p->role,FACE_FOCUSED);
    // Only the separate sideline cut uses the small trainer meshes.
    // Preserve the normal detail for commands, throws and switches.
    if(d->wide && d->battle.doubles)frame.distance=cam_dist;
    actor_draw(&frame,p->role,p->x,0,p->z,p->dir,p->call>.09f && p->call<.62f,true);
}

static void arrange_trainers(TrainerPose line[3],const Duel *d,bool entry,float progress,
                             bool throwing,bool sea,uint16_t shell) {
    const Battle *b=&d->battle;
    int side=b->event.side<4?b->event.side:0;
    int owner=duel_owner(d,side);
    bool send=b->phase==BATTLE_EVENT && b->event.kind==BE_SEND && d->incoming;
    bool call=b->phase==BATTLE_EVENT && (b->event.kind==BE_USED || b->event.kind==BE_RECALL);
    int count=d->trainer?d->trainer->partner_class?3:2:1;
    float t=d->elapsed;
    if(d->demo || d->showcase || (b->phase==BATTLE_EVENT && b->event.kind==BE_MEGA))return;
    for(int j=0;j<count;j++) {
        TrainerPose *p=&line[j];
        bool casting=send && j==owner;
        if(!j && (entry || throwing))continue;
        if(send && !casting)continue;
        p->role=j?actor_trainer(j==1?d->trainer->class_id:d->trainer->partner_class):ACT_ORANGE;
        duel_stand(d,j,&p->x,&p->z);
        p->arm=-1;
        if(entry) {
            p->x=(count==2?1.87f:j==1?.38f:2.42f)-(1-progress)*8.54f;
            p->z=j==2?-.37f:.02f;
            p->dir=j==2?-.61f:-.37f;
        } else {
            float x,z;
            duel_position(d,j?0:1,&x,&z);
            p->dir=atan2f(x-p->x,z-p->z);
        }
        if(casting) {
            float x,z;
            duel_position(d,side,&x,&z);
            p->dir=atan2f(x-p->x,z-p->z);
            p->arm=DUEL_COCK+DUEL_RELEASE+t-DUEL_TEAM_THROW;
        } else if(call && j==owner) {
            p->call=(d->order_time+t)/1.08f;
            if(p->call>=1)p->call=0;
        }
        // A reverse view may pass another trainer's back. Cull that
        // foreground occluder, without making them slide along the ground.
        float dx=origin_x+p->x-eye_x,dz=origin_z+p->z-eye_z;
        float depth=st*(eye_y-1.02f)-ct*(sn*dx+cs*dz);
        bool looking=d->look.held || d->look.focus || d->look.returning;
        if(looking) {
            if(d->look.focus!=LOOK_TRAINER+j && depth<cam_dist-.45f &&
               fabsf(cs*dx-sn*dz)<.72f)continue;
        } else if(!b->safari.active && !d->wide && !entry && !casting && depth<cam_dist-.53f)continue;
        if(depth<.6f || fabsf(cs*dx-sn*dz)>depth*.515f+.76f)continue;
        p->visible=true;
        if(sea) {
            if(!j && b->surfing)surfboard(origin_x+p->x,-.011f,origin_z+p->z,p->dir);
            else battle_reef(origin_x+p->x,origin_z+p->z,1.02f,.94f,j+4);
        }
        disc(origin_x+p->x,.008f,origin_z+p->z,.42f,.29f,
             b->environment==BENV_CAVE?0x180e23:mikan_stage(d)?0x755138:sea?0x6f665b:
             jungle_stage(d)?0x315d3c:0x507c3d);
        if(!casting || t>=DUEL_TEAM_LAND)continue;
        Game frame=trainer_frame(d,p);
        float hand[3];
        frame.throw_ball=fminf(frame.throw_ball,DUEL_COCK+DUEL_RELEASE);
        actor_throw_grip(&frame,p->role,p->dir,p->x,p->z,hand);
        float x,z;
        duel_position(d,side,&x,&z);
        float u=fminf(1,fmaxf(0,(t-DUEL_TEAM_THROW)/(DUEL_TEAM_LAND-DUEL_TEAM_THROW)));
        float w=(.17f+.33f*ease(t,0,.19f))*(1-ease(u,.92f,1.f));
        ball_spin(origin_x+hand[0]+u*(x-hand[0]),hand[1]+u*(.56f-hand[1])+u*(1-u)*2.57f,
                  origin_z+hand[2]+u*(z-hand[2]),w,shell,u*12.56637f);
    }
}

static void trainer_order(const Game *g,Duel *d,surface_t *surface,bool sea,bool beach,int side) {
    Lens c=d->camera;
    int owner=duel_owner(d,side);
    TrainerPose p={.arm=-1,.dir=owner?-.87f:2.57f,.call=d->order_time/1.08f};
    p.role=owner?actor_trainer(owner==1?d->trainer->class_id:d->trainer->partner_class):ACT_ORANGE;
    duel_stand(d,owner,&p.x,&p.z);
    light_update(g);
    LightSet day=light;
    bool noon=full_daylight;
    ArenaSky sky=arena_sky(d);
    bool cave=d->battle.environment==BENV_CAVE;
    bool gym=mikan_stage(d);
    bool jungle=!sea && jungle_stage(d);
    if(cave)chamber_light();
    if(gym)full_daylight=true;
    sky_light(sky);
    if(jungle)canopy_light();
    begin_stage(g,surface,P(c.x,c.y,c.z),c.yaw,c.pitch,c.distance,42,!cave && !gym && !jungle);
    if(sea)sea_arena(d);
    else battle_ground(g->area,c.yaw,sky.terrain,beach,d);
    draw_materials();
    submit();
    actors_begin();
    draw_trainer(d,&p);
    finish_display();
    light=day;full_daylight=noon;
}
