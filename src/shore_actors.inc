#include "resident_outfits.inc"
// The opponents on the field wear their battle outfits. Resolve them
// through trainer class data so that rematches and alternate teams share a look.
static int shore_costume(int code,int fallback) {
    if(!code || code==CH_CROSS)return fallback;
    const EncounterTrainer *r=challenger_row(code);
    const Trainer *t=trainer_at(r?r->index:encounter_story(code-CH_GRUNT,game->challenge));
    return t?actor_trainer(t->class_id):fallback;
}

// Source STANDING directions for residents who are already acting out a
// scene before the player reaches it. Proximity is only an A-button hint.
static float resident_direction(int index,int challenger,float x,float z,float idle) {
    if(shore_events) {
        const ShoreEvent *e=shore_events+index;
        int n=e->index;
        if(challenger && challenger<=CH_ORDINARY) {
            idle=(float[]){0,3.141593f,-1.570796f,1.570796f}[challenger_facing(challenger,game->trainer_time)];
        } else if(e->area==JUNGLE && n>=6 && n<=10) {
            // Cross and Rockruff watch the other trainer until CUT_GLANCE.
            // Only shore_pose can take control of this scripted group.
            return n==7?-1.570796f:n==9?-.82f:n==10?0:1.570796f;
        } else if(e->area==TANGELO) {
            if(n==3 || (n>=4 && n<=6))idle=-1.570796f;
            if(n==7 || n==11)idle=1.570796f;
            if(n==9)idle=3.141593f;
        }
    }
    if(game->dialog!=index)return idle;
    float delta=atan2f(game->x-x,game->z-z)-idle;
    return idle+atan2f(sinf(delta),cosf(delta))*ease(game->conversation,0,.52f);
}

// Marill and Lapras (Tangelo), Miltank and Tauros (Mikan) can share
// one pair of decoded rigs. Keep the contact shadows with the terrain.
typedef struct {
    float x,y,z,facing,size;
    int species,side;
} FieldPet;
static FieldPet pets[5];
static unsigned pet_count;
static void field_pet(int index,float x,float y,float z,const ShorePose *pose) {
    float u=game->x-x,v=game->z-z;
    if(u*u+v*v>33*33 || pet_count>=5)return;
    int species=shore_events[index].value;
    int side=species==BD_TAUROS || species==BD_LAPRAS || species==BD_ROCKRUFF;
    // A trainer measures about two field units. Include Tauros's high
    // tails in the rig bounds and keep Miltank just below Orange's eyes.
    float k=species==BD_LAPRAS?2.22f:species==BD_TAUROS?2.73f:species==BD_MILTANK?2.08f:
            species==BD_ROCKRUFF?.95f:species==BD_CATERPIE?.72f:.61f;
    unsigned h=seed(x,z);
    float dir=resident_direction(index,0,x,z,
        .7f+((int)(h%434)-217)*.01f+.19f*wave_sin(clock_s*1.14f+index));
    char t=ground_at(x,z);
    if(wet(t)) {
        y+=.048f+.041f*wave_sin(clock_s*2.47f+index);
        ripple(x,z,k*.36f,.093f,0xc0f1ff,0x42);
    } else disc(x,y+.024f,z,.40f*k,.31f*k,field_district==DIST_MIKAN || field_district==DIST_JUNGLE?0x59833e:0xcda160);
    pets[pet_count++]=(FieldPet){x,y+pose->lift,z,pose->face?pose->dir:dir,k,species,side};
}

// The eastern Marill can come into view on the first frame in Tangelo.
// In the expanded view, keep its rig on both sides of this beach. It
// still draws only when its actual map event is visible. The spare slot
// is released when Orange leaves the bay or begins a Dive or Fly.
static bool on_marill_beach(void) {
    if(!banks_detail)return false;
    if(game->area==NORTH)return game->x<WEST+17 && game->z<50;
    return game->area==TANGELO && game->x>shores[TANGELO].x+shores[TANGELO].w-36;
}

static void draw_pets(void) {
    // Append bone matrices behind the submitted terrain and actors.
    // A draw reserves at most 90 matrices and 20 extra vertex slots.
    if(RING-cursor<380) {rspq_wait();cursor=0;}
    monsters_begin(vtx+cursor/2,RING-cursor);
    monsters_eye(eye_x-origin_x,eye_y,eye_z-origin_z);
    if(field_mount)render_partner(&game->mount,field_feet,field_saddle,game->facing,0);
    for(unsigned i=0;i<pet_count;i++) {
        const FieldPet *a=pets+i;
        // At most one distinct species per slot in a district. Repeated
        // residents share immutable geometry and use separate pose matrices.
        if(!monster_load_field(a->side,a->species,false))continue;
        monster_draw(a->side,a->x-origin_x,a->y,a->z-origin_z,a->facing,a->size,
                     clock_s+.13f*a->x);
    }
}

// A low, uneven pile with a deep cleft and two pale chips. Use solid
// triangles so the crack still reads in the cool cave light.
static void cracked_rock(float x,float y,float z) {
    disc(x,y+.03f,z,.91f,.79f,0x433644);
    for(int s=-1;s<=1;s+=2) {
        float h=s==1?.86f:.69f;
        Pt foot[6],top[6];
        for(int j=0;j<6;j++) {
            float a=1.04719755f*j;
            foot[j]=P(x+s*.39f+.402f*cosf(a),y-.14f,z+.726f*sinf(a));
            top[j]=P(x+s*.335f+.28f*cosf(a),y+h+.083f*wave_sin(3.5f*j+s),z+.512f*sinf(a));
        }
        for(int j=0;j<6;j++) {
            int k=(j+1)%6;
            Color c=(Color[]){0xb29378,0xcda783,0xc19986,0x926f69,0x734e56,0x807077}[j];
            gradient(top[j],top[k],foot[k],foot[j],c,shade(c,123));
        }
        gradient(top[0],top[1],top[2],top[3],0xffe4bb,0xc7a890);
        gradient(top[3],top[4],top[5],top[0],0xc7a890,0xf4d9b0);
    }
}
