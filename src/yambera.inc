// Negative roles are costume indices from the same trainer bank as the
// regular overworld. Positive ones use the core cast.
enum { YAM_POKEFAN_M=-59, YAM_POKEFAN_F=-62, YAM_ELDER=-114, YAM_GENTLEMAN=-32 };
// The original 30 x 30 blocks and four collision quadrants per block are
// kept intact, including the bridge decks over the two arms of the pond.
#include "yambera_data.inc"
typedef struct {uint8_t op,a;uint16_t b;} YamCommand;
enum { YM_STANDING_UP, YM_SPINRANDOM_SLOW, YM_WANDER, YM_WALK_LEFT_RIGHT };
typedef struct {uint8_t motion,rx,rz;} YamRoutine;
#include "yambera_events.inc"

const YamSpot yam_spots[YAM_LANDMARKS]={
    {0},
    {YAM_HOUSE,24,24,0,0,"Emily's House"},
    {YAM_HOUSE,32,24,0,0,"Ralph's House"},
    {YAM_CLINIC,16,40,0,0,"Pokémon Center"},
    {YAM_MART,24,40,0,0,"Poké Mart"},
    {YAM_HOUSE,48,40,0,0,"Yambera"},
    {YAM_CHURCH,68,40,0,0,"Yambera Church"},
    {YAM_HOUSE,12,64,0,0,"Yambera"},
    {YAM_HOUSE,20,64,0,0,"Yambera"},
    {YAM_HOUSE,20,80,0,0,"Yambera"},
    {YAM_TUTOR,36,108,0,0,"Move Reminder"},
    {YAM_SIGN,43,27,0,0,"Yambera Town"},
    {YAM_SIGN,31,107,0,0,"Move Reminder"},
    {YAM_SIGN,19,23,0,0,"Emily's House"},
    {YAM_SIGN,37,23,0,0,"Ralph's House"},
    {YAM_SIGN,71,63,0,0,"Dyna Tree"},
    {YAM_TREE,70,58,0,0,"Dyna Tree"},
    [YAM_FIRST_LOCAL]={YAM_LOCAL,YAM_NPC1_AT,0,YAM_POKEFAN_M,"Poké Fan"},
    {YAM_LOCAL,YAM_NPC2_AT,0,YAM_ELDER,"Gramps"},
    {YAM_LOCAL,YAM_NPC3_AT,0,ACT_FISHER,"Fisher"},
    {YAM_LOCAL,YAM_NPC4_AT,0,YAM_GENTLEMAN,"Gentleman"},
    {YAM_LOCAL,YAM_NPC5_AT,0,YAM_GENTLEMAN,"Gentleman"},
    {YAM_LOCAL,YAM_NPC6_AT,0,YAM_POKEFAN_F,"Poké Fan"},
    {YAM_CAVE,53,12,0,0,"Mountain pass"},
    {YAM_CAVE,101,14,0,0,"Mountain pass"},
    {YAM_BERRY,101,69,0,0,"Chople Berry"},
    {YAM_OWNER,9,13,1,ACT_LASS,"Emily"},
    {YAM_PET,11,13,1,0,"Maria"},
    {YAM_SAPLING,45,23,0,0,"Cut"},
    {YAM_SAPLING,77,71,0,0,"Cut"},
    {YAM_TM,59,85,0,0,"TM"},
    {YAM_PET,58,97,0,0,"Slowpoke"},
};

// Scene loading and interaction must select the same form, even after
// leaving a house with a different pet still in the model slot.
uint16_t yam_companion(const Yambera *y) {
    if(y->room==YAM_DOWNSTAIRS && yam_at_home(y))return y->house==YAM_EMILY?BD_NIDORAN_F:BD_NIDORAN_M;
    return y->room?0:BD_SLOWPOKE_GALAR;
}

int yam_block(int col,int row) {
    return (unsigned)col<30 && (unsigned)row<30?yam_blocks[row][col]:0;
}
char yam_tile(int room,int x,int z) {
    if(room==YAM_DOWNSTAIRS)return (unsigned)x<12 && (unsigned)z<8?yam_ground[z][x]:'#';
    if(room==YAM_UPSTAIRS)return (unsigned)x<8 && (unsigned)z<6?yam_upper[z][x]:'#';
    return (unsigned)x<60 && (unsigned)z<60?yam_field[z][x]:'#';
}

// The only reachable rock floor is the path beyond the climbing face.
// Other ROCK components are separated by walls, even where their
// tops are visible from a neighbouring bend.
bool yam_trail(int x,int z) {
    return (unsigned)(z-4)<11 && (unsigned)(x-30)<25 && (yam_path[z-4]&(1u<<(x-30)));
}

// Piecewise planar grades, with a nearly level apron on either bank.
// Kept at multiples of the four-unit mesh spacing for matching footsteps.
float yam_height(float x,float z) {
    float north=fminf(1.f,fmaxf(0.f,(40.f-z)/16.f));
    float west=fminf(1.f,fmaxf(0.f,(88.f-x)/24.f));
    float bank=fminf(1.f,fmaxf(0.f,(76.f-z)/32.f));
    float ledge=fminf(1,fmaxf(0,(24-z)*.25f))*fminf(1,fmaxf(0,(20-x)*.125f));
    float ground=.66f+1.26f*ledge+west*(1.26f*bank+1.66f*north)+fmaxf(0.f,16.f-z)*.051f;
    if(x<48 || x>120 || z<0 || z>32)return ground;
    int i=(int)(x*.5f)-24,j=(int)(z*.5f);
    if(i==36)i=35;
    if(j==16)j=15;
    float u=x*.5f-i-24,v=z*.5f-j;
    // Interpolate along the NW to SE diagonal used by the terrain mesh.
    int a=yam_heights[j][i],b=yam_heights[j][i+1];
    int c=yam_heights[j+1][i+1],d=yam_heights[j+1][i];
    float rise=u>v?a+u*(b-a)+v*(c-b):a+u*(c-d)+v*(d-a);
    return ground+rise*(1.f/16.f);
}

#include "yambera_chase.inc"

static bool yam_open(const Yambera *y,int x,int z) {
    char t=yam_tile(y->room,x,z);
    if(y->sailing)return t=='~';
    if(!y->room && (t=='M' || t=='C'))return yam_trail(x,z);
    if(t=='x')return y->cleared & (x==22?1:2);
    return t=='.' || t=='g' || t=='w' || t=='E' || t=='v';
}
bool yam_here(const Yambera *y,int i) {
    const YamSpot *s=yam_spots+i;
    if(s->room!=y->room)return false;
    if(s->room && (s->kind==YAM_OWNER || s->kind==YAM_PET))return yam_at_home(y);
    if(i==18 && (y->event.quiet || yam_birds_released(y)))return false; // Gramps leaves the fruiting tree.
    if(i==YAM_DISC)return !y->found;
    if(s->kind==YAM_SAPLING)return !(y->cleared&(1u<<(i-YAM_WEST)));
    return true;
}
static bool yam_solid(const Yambera *y,float x,float z) {
    if(x<.31f || z<.31f)return true;
    float radius=y->sailing?.93f:.31f;
    int i=(int)((x-radius)*.5f),j=(int)((z-radius)*.5f);
    int r=(int)((x+radius)*.5f),b=(int)((z+radius)*.5f);
    if(!yam_open(y,i,j) || !yam_open(y,r,j) ||
       !yam_open(y,i,b) || !yam_open(y,r,b))return true;
    if(y->sailing)return false;
    if(!y->room)for(int id=YA_MARIA;id<=YA_RALPH;id++) {
        const YamFigure *p=&y->event.cast[id];
        if(!p->visible)continue;
        float u=x-p->x,v=z-p->z;
        if(u*u+v*v<.86f)return true;
    }
    for(int k=1;k<YAM_LANDMARKS;k++) {
        const YamSpot *s=yam_spots+k;
        if(!yam_here(y,k) || (s->kind!=YAM_LOCAL && s->kind!=YAM_OWNER &&
            s->kind!=YAM_PET && s->kind!=YAM_BERRY &&
            s->kind!=YAM_TM))continue;
        float sx,sz;
        yam_location(y,k,&sx,&sz);
        float u=x-sx,v=z-sz;
        if(u*u+v*v<.68f)return true;
    }
    return false;
}
#include "yambera_walk.inc"

// GBC movement radii are in cells. Interpolate a single legal step at
// a time. This visit never consumes the story's random number stream.
static void yam_street(Yambera *y,float dt) {
    for(int i=0;i<YAM_RESIDENTS;i++) {
        const YamRoutine *r=yam_routines+i;
        const YamSpot *s=yam_spots+YAM_FIRST_LOCAL+i;
        YamWalker *w=y->locals+i;
        if(r->motion==YM_STANDING_UP)continue;
        if(w->wait>0) {w->wait-=dt;continue;}
        if(w->dx==w->tx && w->dz==w->tz) {
            w->seed=w->seed*73+41;
            w->wait=1.26f+(w->seed&31)*.066f;
            int dir=w->seed>>6;
            if(r->motion==YM_SPINRANDOM_SLOW) {w->dir=dir;continue;}
            if(r->motion==YM_WALK_LEFT_RIGHT) {
                dir=w->dir==YD_LEFT?YD_LEFT:YD_RIGHT;
                if(w->tx>=2*r->rx)dir=YD_LEFT;
                if(w->tx<=-2*r->rx)dir=YD_RIGHT;
            }
            int u=w->tx+2*yam_dx[dir],v=w->tz+2*yam_dz[dir];
            if(abs(u)>2*r->rx || abs(v)>2*r->rz)continue;
            int x=s->x+u,z=s->z+v;
            char tile=yam_tile(YAM_TOWN,x/2,z/2);
            if(tile!='g' && tile!='.')continue;
            float a=x-y->x,b=z-y->z;
            if(a*a+b*b<3.24f)continue;
            w->tx=u;w->tz=v;w->dir=dir;w->wait=0;
        }
        float t=2.24f*dt;
        float u=w->dx+fmaxf(-t,fminf(t,w->tx-w->dx));
        float v=w->dz+fmaxf(-t,fminf(t,w->tz-w->dz));
        float a=s->x+u-y->x,b=s->z+v-y->z;
        if(a*a+b*b<1.21f) {w->walk=0;continue;}
        w->dx=u;w->dz=v;w->walk+=dt*1.12f;
        if(u==w->tx && v==w->tz) {
            w->walk=0;
            w->wait=r->motion==YM_WALK_LEFT_RIGHT?.43f:1.08f+(w->seed&31)*.056f;
        }
    }
}
static bool yam_at_lookout(const Yambera *y) {
    return y->x>=106 && y->x<108 && y->z>=28 && y->z<30;
}
static int yam_target(Yambera *y) {
    if(y->room) {
        bool upper=y->room==YAM_UPSTAIRS;
        if(y->x>(upper?13:21) && y->z<4.1f)return upper?YAM_STEPS_DOWN:YAM_STEPS_UP;
        if(!upper && fabsf(y->x-6)<2.12f && y->z>13.25f)return YAM_HOME_EXIT;
        if(upper && fabsf(y->x-11)<1.3f && y->z<6.3f)return YAM_BOOKCASE;
        if(fabsf(y->x-(upper?9:13))<1.35f && y->z<6.35f)return YAM_SCREEN;
    }
    if(y->sailing)return yam_bank_step(y);
    if(!y->room && yam_at_climb(y))return YAM_CLIMB;
    float best=1e6f;
    int target=0;
    if(!y->room) {
        for(int i=YA_MARIA;i<=YA_RALPH;i++) {
            const YamFigure *p=&y->event.cast[i];
            if(!p->visible)continue;
            float a=p->x-y->x,b=p->z-y->z,d=a*a+b*b;
            if(d>7.45f || (fabsf(a)>1.24f && fabsf(b)>1.24f))continue;
            float score=d-.84f*(a*sinf(y->facing)+b*cosf(y->facing));
            if(score<best) {best=score;target=YAM_ACTOR+i;}
        }
        if(target)return target;
        // Only the two squares south of the trunk can shake it.
        if(y->x>=68 && y->x<72 && y->z>=60 && y->z<62 &&
           cosf(y->facing)<-.42f)return YAM_DYNA;
    }
    for(int i=1;i<YAM_LANDMARKS;i++) {
        const YamSpot *p=yam_spots+i;
        if(!yam_here(y,i) || p->kind==YAM_TREE)continue;
        // Exterior-only doors and the two passes have no warp or dialogue
        // in this version of the GBC map. Keep the entrance art intact.
        if((i>YAM_RALPH && i<=10) || p->kind==YAM_CAVE)continue;
        float sx,sz;
        yam_location(y,i,&sx,&sz);
        float a=sx-y->x,b=sz-y->z;
        bool door=i<=10;
        float d=a*a+b*b;
        if(door && (b>.05f || fabsf(a)>2.08f))continue;
        if(d>(p->kind==YAM_TREE?20.f:door?8.9f:6.8f))continue;
        float f=a*sinf(y->facing)+b*cosf(y->facing);
        float score=d-f*.84f;
        if(score<best) {best=score;target=i;}
    }
    if(target || y->room)return target;
    int dir=yam_direction(sinf(y->facing),cosf(y->facing));
    int x=(int)(y->x*.5f)+yam_dx[dir],z=(int)(y->z*.5f)+yam_dz[dir];
    for(unsigned i=0;i<sizeof(yam_hidden)/sizeof(*yam_hidden);i++)
        if(!(y->hidden&(1u<<i)) && x==yam_hidden[i].x && z==yam_hidden[i].z)return YAM_HIDDEN+i;
    // The GBC Calcium is in the rock immediately south of the last
    // tread. Don't let the new lookout action swallow that interaction.
    if(yam_at_lookout(y))return YAM_RIDGE;
    return yam_bank_step(y);
}
const char *yam_prompt(const Yambera *y) {
    if(!y->look || y->talking || y->event.active || y->contact>0 || y->view || y->trip || y->fly<1.f)return NULL;
    if(y->look>=YAM_HIDDEN) {
        if(!yam_hidden[y->look-YAM_HIDDEN].item)return "Dig";
        return yam_at_lookout(y)?"Check":NULL;
    }
    if(y->look>=YAM_ACTOR)return "Talk";
    if(y->look==YAM_CLIMB)return "Rock Climb";
    if(y->look==YAM_RIDGE)return "Look out";
    if(y->look==YAM_BOARD)return "Surf";
    if(y->look==YAM_DOCK)return "Land";
    if(y->look==YAM_WEST || y->look==YAM_EAST)return "Cut";
    if(y->look==YAM_DISC)return "Pick up";
    if(y->look==YAM_EMILY || y->look==YAM_RALPH)return "Enter";
    if(y->look==YAM_STEPS_UP)return "Upstairs";
    if(y->look==YAM_STEPS_DOWN)return "Downstairs";
    if(y->look==YAM_HOME_EXIT)return "Leave";
    if(y->look>=YAM_LANDMARKS)return "Check";
    int kind=yam_spots[y->look].kind;
    return kind==YAM_LOCAL || kind==YAM_OWNER || kind==YAM_PET?"Talk":
           kind==YAM_TREE?"Shake":kind==YAM_SIGN?"Read":"Look";
}
static void yam_warp(Yambera *y,Game *g) {
    int id=y->look;
    if(id==YAM_EMILY || id==YAM_RALPH) {
        y->house=id;
        y->return_yaw=y->yaw;y->return_tilt=y->tilt;y->return_distance=y->distance;
        y->room=YAM_DOWNSTAIRS;y->x=6;y->z=13.2f;y->facing=3.14159f;
    } else if(id==YAM_HOME_EXIT) {
        y->x=yam_spots[y->house].x;y->z=25.25f;y->facing=0;
        y->room=YAM_TOWN;y->yaw=y->return_yaw;y->tilt=y->return_tilt;y->distance=y->return_distance;
    } else {
        y->room=id==YAM_STEPS_UP?YAM_UPSTAIRS:YAM_DOWNSTAIRS;
        y->x=y->room==YAM_UPSTAIRS?15:23;y->z=3.5f;y->facing=0;
    }
    if(y->room) {y->yaw=0;y->tilt=.68f;y->distance=9.6f;}
    y->age=y->arm=y->focus=0;y->look=y->speaker=0;y->talking=false;
    g->stride=g->speed=g->gait=0;
    g->sfx=id==YAM_HOME_EXIT?SFX_EXIT_BUILDING:SFX_READ_TEXT_2;
}

// Trace the actual eye line. An arch is solid only at its crossbeam,
// doorways start at the back of their walk cell. The ordinary trees
// fade separately so the lens can track through a row without bouncing.
static float yam_boom(const Yambera *town,float x,float y,float z,float sx,float sz,float p,float distance) {
    float cp=cosf(p),sp=sinf(p);
    for(float q=.22f;q<distance+1.4f;q+=.32f) {
        float u=x+sx*cp*q,v=z+sz*cp*q,h=y+sp*q-yam_height(u,v);
        if(fabsf(u-54)<4.31f && (fabsf(v-55)<1.14f || fabsf(v-23)<1.14f)
           && h>2.95f && h<4.31f)return q-.62f;
        float tree=(u-70)*(u-70)+(v-58)*(v-58);
        if(tree<86 && h<17.6f &&
           (tree<3.f || h>2.5f+tree*.033f))return q-1.18f;
        if(u<0 || v<0 || u>=120 || v>=120)return q-.42f;
        int i=(int)(u*.25f),j=(int)(v*.25f),c=yam_block(i,j);
        // The eastern approach faces the camera. Follow the real
        // sapling crown until Cut starts its own side view.
        if(c==0x51 && !town->trip && !(town->cleared&(i==11?1:2))) {
            float a=u-i*4-1,b=v-j*4-3;
            if(h<1.99f && a*a+b*b<.75f)return q-.46f;
        }
        if(yam_rock(i,j)) {
            if(h<(i>=12 && j<8?.69f:10.f))return q-.43f;
        }
        else if((c>=7 && c<=0x12) || (c>=0x1c && c<=0x1f) ||
                (c>=0x31 && c<=0x34)) {
            if(h<10.6f)return q-.78f;
        }
    }
    return distance;
}
void yam_camera_clear(const Yambera *town,float x,float y,float z,float yaw,float *pitch,float *distance) {
    float sx=sinf(yaw),sz=cosf(yaw);
    float d=*distance,p=*pitch;
    float best=-1e6f,zoom=4.f,angle=p;
    for(int pass=0;pass<9;pass++) {
        float t=p+(1.504f-p)*pass*.125f;
        float free=yam_boom(town,x,y,z,sx,sz,t,d);
        // Keep the skyline in view where possible. A steep look down is
        // reserved for standing directly in front of a foreground wall.
        float score=fminf(5.6f,free)+.11f*free-5.75f*(t-p);
        if(free<3.88f)score-=4.2f*(3.88f-free);
        if(score>best) {best=score;zoom=free;angle=t;}
        if(free>=d-.2f || (!pass && free>5.84f))break;
    }
    *distance=fmaxf(3.7f,zoom);
    *pitch=angle;
}

// Let the boom extend gradually back into open space. Trace the
// interpolated pitch too, as a clear steep and a clear shallow shot can
// still have a roof between them. Obstruction takes precedence over easing.
static void yam_follow(Yambera *y,float dt) {
    if(y->room || y->view || y->fly<1)return;
    float pitch=y->tilt,d=y->distance,h=yam_height(y->x,y->z)+1.22f;
    yam_camera_clear(y,y->x,h,y->z,y->yaw,&pitch,&d);
    if(y->arm>0) {
        float k=fminf(1.f,dt*9.f);
        float p=y->pitch+(pitch-y->pitch)*k;
        float reach=y->arm+(d-y->arm)*k;
        float clear=yam_boom(y,y->x,h,y->z,sinf(y->yaw),cosf(y->yaw),p,reach);
        if(clear>=3.56f) {
            pitch=p;
            d=fminf(reach,clear);
        }
    }
    y->pitch=pitch;
    y->arm=d;
}

static void yam_advance(Adventure *a,Game *g,Controls c,float dt) {
    Yambera *y=&a->yambera;
    g->sound=SILENT;g->sfx=g->overlay_sfx=SFX_NONE;g->cry=0;
    if(a->mode==PLAY_TITLE) {
        memset(y,0,sizeof(*y));
        y->x=53;y->z=13;y->tilt=.295f;y->distance=8.6f;y->return_cue=g->cue;
        y->event.voice=y->event.heart=YA_NONE;
        bag_init(&y->bag);
        for(int i=0;i<YAM_RESIDENTS;i++) {
            y->locals[i].seed=i*37+19;
            y->locals[i].wait=.46f+i*.47f;
            y->locals[i].dir=yam_routines[i].motion==YM_STANDING_UP?YD_UP:YD_DOWN;
        }
        a->mode=PLAY_YAMBERA;
        g->stride=g->speed=g->gait=0;
        g->cue=yam_music(g);
        return;
    }
    if(c.start) {
        a->mode=PLAY_TITLE;g->cue=y->return_cue;
        g->stride=g->speed=g->phase=g->gait=0;
        return;
    }
    YamEvent *event=&y->event;
    if(!event->quiet)g->cue=yam_music(g);
    g->time+=dt;y->age+=dt;y->shake=fmaxf(0,y->shake-dt);
    float len=sqrtf(c.right*c.right+c.up*c.up);
    if(y->fly<1) {
        y->fly=c.action || c.cancel || len>STICK_CENTER?1.f:fminf(1.f,y->fly+dt/3.4f);
        if(y->fly<1.f)return;
        c.action=false;
    }
    event->fade=fminf(1,fmaxf(0,event->fade+dt*(event->fading?2.7f:-2.15f)));
    if(!event->active && event->fade>0)return;
    if(!event->active && !y->room && !y->view && !y->trip &&
       !yam_flag(event,YF_CHASE_STARTED) &&
       y->x>=52 && y->x<56 && y->z>=22 && y->z<24) {
        yam_begin_event(y,g,YP_CHASE_ENTRANCE,YS_ENTRANCE,YA_MARIA);
        yam_align(y,(int)(y->x*.5f),11);
    }
    event->mix=fminf(1,fmaxf(0,event->mix+dt*(event->active?3.1f:-2.75f)));
    if(!event->mix && !event->active)event->scene=YS_FREE;
    y->contact=fmaxf(0,y->contact-dt);
    if(y->contact>0 && (len>STICK_CENTER || c.cancel))y->contact=0;
    // Keep the wide view between consecutive shakes. Returning the camera
    // to Orange on every page made it jump in and out four times.
    y->tree_hold=fmaxf(0,y->tree_hold-dt);
    if(len>STICK_CENTER || c.orbit || c.tilt || c.zoom || c.reset ||
       (!y->talking && c.cancel) || y->speaker!=YAM_DYNA)y->tree_hold=0;
    bool focus=y->talking || y->contact>0 || y->tree_hold>0;
    y->focus=fmaxf(0,fminf(1,y->focus+(focus?1.95f:-2.35f)*dt));
    if(!y->focus && !focus && !event->active)y->speaker=0;
    if(y->talking) {
        if(!c.action && !c.cancel)return;
        yam_next_page(y,g);
        if(y->talking || !event->active)return;
    }
    if(event->active) {
        yam_script(y,g,dt);
        yam_position(y);
        return;
    }
    if(y->contact>0)return;
    if(y->sailing || y->trip==YAM_BOARD) {
        float head=y->facing-y->yaw;
        float t=fminf(1.f,fmaxf(0.f,(cosf(head)-.55f)/.43f));
        t=t*t*(3.f-2.f*t);
        if(y->trip)y->paddle=t;
        else {
            float side=fabsf(y->paddle)>.12f?y->paddle:-sinf(head);
            y->paddle+=((side<0?-t:t)-y->paddle)*fminf(1.f,dt*5.21f);
        }
    } else y->paddle=0;
    if(y->trip) {yam_trip(y,g,dt);return;}
    if(!y->talking && !y->room) {
        if(c.reset) {y->view=y->view?0:1;y->pan=0;}
        else if(y->view) {
            if(len>STICK_CENTER || c.cancel)y->view=0;
            else if(c.action || c.next || c.prev) {
                if(y->view==YAM_RIDGE_VIEW)y->view=c.prev?YAM_OVERLOOKS:1;
                else y->view=1+(y->view+(c.prev?YAM_OVERLOOKS-2:0))%YAM_OVERLOOKS;
                y->pan=0;
            }
            c.action=false;
        }
    }
    if(y->view) {y->pan+=dt;g->speed=g->stride=0;return;}
    if(c.action && y->look) {
        if(y->look==YAM_RIDGE) {
            y->view=YAM_RIDGE_VIEW;y->pan=0;
            g->speed=g->stride=0;
            return;
        }
        if(yam_start_trip(y,g,y->look))return;
        if(y->look<=YAM_RALPH || (y->look>=YAM_STEPS_UP && y->look<=YAM_HOME_EXIT)) {
            yam_warp(y,g);return;
        }
        if(y->look>=YAM_HIDDEN) {
            unsigned i=y->look-YAM_HIDDEN;
            if(!yam_hidden[i].item)yam_say(y,g,yam_hidden[i].page);
            else {
                yam_give(y,g,yam_hidden[i].item,yam_hidden[i].page);
                if(y->talking)y->hidden|=1u<<i;
            }
            y->look=0;
        } else {
            yam_read_spot(y,g);
            if(event->active) {yam_script(y,g,dt);yam_position(y);}
        }
        return;
    }
    if(!y->room) {
        yam_street(y,dt);
        y->yaw+=c.orbit*dt*1.8f;
        y->tilt=fmaxf(.1f,fminf(1.24f,y->tilt+c.tilt*dt));
        y->distance=fminf(HIGH_DISTANCE,fmaxf(CLOSE_DISTANCE,y->distance+c.zoom*dt*8));
    }
    float oldx=y->x,oldz=y->z;
    if(len>STICK_CENTER) {
        float si=sinf(y->yaw),co=cosf(y->yaw);
        float x=(c.right*co-c.up*si)/len,z=(-c.up*co-c.right*si)/len;
        float run=stick_speed(c.fast && !y->sailing?1.f:len)*(y->room?.84f:1.f);
        char tile=yam_tile(y->room,(int)(y->x*.5f),(int)(y->z*.5f));
        if(tile=='w')run*=.89f;
        if(y->sailing)run*=1.f+bd_species(BD_LAPRAS_PARTNER)->spe*.0037f;
        if(tile=='v' && z>.5f && y->z>20.31f) {
            yam_start_trip(y,g,YAM_DROP);
            return;
        }
        float turn=atan2f(x,z)-y->facing;
        y->facing+=atan2f(sinf(turn),cosf(turn))*fminf(1,dt*16);
        // The two garden paths are only one GBC tile wide. A small
        // correction shoulders Orange into the gap when her centre is
        // inside it but one foot catches on a tree. Keep the collision
        // check on the correction itself, even at the back of the ledge.
        if(!y->room && !y->sailing && fabsf(z)>.985f) {
            for(int gate=YAM_WEST;gate<=YAM_EAST;gate++) {
                const YamSpot *s=yam_spots+gate;
                float a=s->x-y->x,b=(s->z-y->z)*z;
                if(fabsf(a)>=1.f || b>4.5f || b<.5f)continue;
                float u=y->x+a*fminf(1,dt*run*1.27f);
                if(!yam_solid(y,u,y->z))y->x=u;
            }
        }
        int n=1+(int)(run*dt/.12f);
        for(int i=0;i<n;i++) {
            float u=y->x+x*dt*run/n,v=y->z+z*dt*run/n;
            if(!yam_solid(y,u,y->z))y->x=u;
            if(!yam_solid(y,y->x,v))y->z=v;
        }
    }
    advance_stride(g,hypotf(y->x-oldx,y->z-oldz),dt);
    g->stride+=(fminf(1,g->speed/1.24f)-g->stride)*fminf(1,dt*12);
    float gait=fminf(1,fmaxf(0,(g->speed-WALK_SPEED)/(RUN_SPEED-WALK_SPEED)));
    g->gait+=(gait-g->gait)*fminf(1,dt*9);
    y->look=yam_target(y);
    if(y->look==YAM_HOME_EXIT && y->z>15.6f && c.up<-.2f)yam_warp(y,g);
}

static void yam_update(Adventure *a,Game *g,Controls c,float dt) {
    yam_advance(a,g,c,dt);
    if(a->mode==PLAY_YAMBERA)yam_follow(&a->yambera,dt);
}
