#include "resident_outfits.inc"
// The opponents on the field wear their battle outfits. Resolve them
// through trainer class data so that rematches and alternate teams share a look.
static int shore_costume(int code,int fallback) {
    if(!code || code==CH_CROSS)return fallback;
    const EncounterTrainer *r=challenger_row(code);
    const Trainer *t=trainer_at(r?r->index:encounter_story(code-CH_GRUNT,game->challenge));
    return t?actor_opponent(t,false):fallback;
}

static int shore_role(const ShoreEvent *e,int *c) {
    int area=e->area,obj=e->index,role=e->value;
    *c=area==TANGELO && obj>=4 && obj<=6?CH_GRUNT:challenger_id(area,obj);
    if(!*c && (unsigned)obj<16 && shore_outfits[area][obj])
        role=actor_costume(shore_outfits[area][obj]);
    return shore_costume(*c,role);
}

static float trainer_angle(int c) {
    static const float angle[]={0,3.141593f,-1.570796f,1.570796f};
    return angle[challenger_facing(c,game->trainer_time)];
}

// Source STANDING directions for residents who are already acting out a
// scene before the player reaches it. Proximity is only an A-button hint.
static float resident_direction(int index,int challenger,float x,float z,float idle) {
    if(shore_events) {
        const ShoreEvent *e=shore_events+index;
        int n=e->index;
        if(challenger && challenger<=CH_ORDINARY) {
            idle=trainer_angle(challenger);
        } else if(e->area==ROUTE53 && n<=4) {
            // Both officers watch the approach. Jenny and Looker confer.
            idle=n<=2?-1.570796f:n==3?0:3.141593f;
        } else if(e->area==MILLSWEET && n<=3) {
            idle=n==1?1.570796f:n==2?0:-1.570796f;
        } else if(e->area==PINKAN && n==4) {
            idle=1.570796f;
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

// Give each visible species a stable mesh slot. Mandarin can put four
// distinct species in one shot, in addition to a possible Surf partner.
typedef struct {
    float x,y,z,facing,size;
    int species,side;
} FieldPet;
static FieldPet pets[5];
static unsigned pet_count;
static int resident_slot(int species) {
    // Repeated residents share geometry, never their pose matrices.
    // Preserve side 0 for Marill across the Tangelo channel.
    int preferred=species==BD_TAUROS || species==BD_LAPRAS || species==BD_ROCKRUFF ||
                  species==BD_ONIX_CRYSTAL || species==BD_VOLTORB?1:
                  species==BD_POLIWAG?3:species==BD_GRIMER?2:0;
    unsigned free_slots=get_memory_size()>=8*1024*1024?15u:3u;
    if(game->mount.kind==RIDE_SURF)free_slots&=~4u;
    if(helper.active)free_slots&=~(1u<<helper.side);
    for(unsigned i=0;i<pet_count;i++) {
        if(pets[i].species==species)return pets[i].side;
        free_slots&=~(1u<<pets[i].side);
    }
    if(free_slots&(1u<<preferred))return preferred;
    if(free_slots)return __builtin_ctz(free_slots);
    // No fourth slot while surfing, or only the two smaller-budget
    // buffers. draw_pets fences the rare same-frame replacement.
    return preferred&1;
}
static void field_pet(int index,float x,float y,float z,const ShorePose *pose,const ShoreEvent *peer) {
    float u=game->x-x,v=game->z-z;
    if(u*u+v*v>33*33 || pet_count>=5)return;
    int species=peer?peer->value:shore_events[index].value;
    int side=resident_slot(species);
    // A trainer measures about two field units. Include Tauros's high
    // tails in the rig bounds and keep Miltank just below Orange's eyes.
    float k=species==BD_LAPRAS?2.22f:species==BD_TAUROS?2.73f:species==BD_MILTANK?2.08f:
            species==BD_ROCKRUFF?.95f:species==BD_CATERPIE?.72f:species==BD_ONIX_CRYSTAL?4.82f:
            species==BD_URSALUNA_BLOODMOON?3.49f:species==BD_SNORLAX?3.07f:
            species==BD_CELEBI?1.07f:species==BD_FERROSEED?.94f:
            species==BD_GROWLITHE?1.08f:species==BD_GRIMER?1.21f:species==BD_POLIWAG?.749f:.61f;
    unsigned h=peer?seed(x-coast_dx,z-coast_dz):seed(x,z);
    float idle=.7f+((int)(h%434)-217)*.01f+.19f*wave_sin(clock_s*1.14f+index);
    float dir=peer?idle:resident_direction(index,0,x,z,idle);
    if(species==BD_CELEBI)y+=.83f+.108f*wave_sin(2.39f*clock_s);
    if(species==BD_URSALUNA_BLOODMOON)dir=.12f;
    if(species==BD_SNORLAX)dir=-.21f;
    char t=peer?shore_base(peer->area,x-coast_dx,z-coast_dz):ground_at(x,z);
    if(wet(t)) {
        y+=.048f+.041f*wave_sin(clock_s*2.47f+index);
        ripple(x,z,k*.36f,.093f,0xc0f1ff,0x42);
        if(species==BD_ONIX_CRYSTAL && game->direction==CUT_CRYSTAL) {
            // Two expanding wave fronts and droplets raised by the head.
            float t=game->shot_time;
            for(int j=0;j<2;j++) {
                float u=(t-.18f-.29f*j)*.76f;
                if(u>0 && u<1)ripple(x,z,1.07f+3.63f*u,.18f*(1-u),0xd8ffff,j?0x20:0x04);
            }
            for(unsigned j=0;j<30;j++) {
                unsigned n=seed(j,251);
                float u=(t-.14f-.027f*(n&15))*(.86f+.027f*((n>>4)&15));
                if(u<=0 || u>=1)continue;
                float a=j*2.39996f,r=1.13f+(1.79f+.12f*((n>>8)&15))*u;
                float h=(4.38f+.36f*((n>>12)&15))*u*(1-u);
                crystal_flash(x+cosf(a)*r,y+h,z+sinf(a)*r,.15f*(1-u*u));
            }
        }
    } else disc(x,y+.024f,z,.40f*k,.31f*k,field_district==DIST_MIKAN || field_district==DIST_JUNGLE || field_district==DIST_GRAPEFRUITS?
                 0x59833e:eastern_cavern()?0x472433:0xcda160);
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
    const RoofFlight *b=&game->flight;
    bool gull=b->active && (b->landing || b->time<GULL_LAUNCH+GULL_SPAN);
    bool dratini=game->dratini && visible(193.5f,195.5f,1.5f);
    if(!gull && !dratini && !pet_count && !field_mount && !helper.active)return;

    // Append bone matrices behind the submitted terrain and actors.
    // A draw reserves at most 90 matrices and 20 extra vertex slots.
    if(RING-cursor<380) {rspq_wait();cursor=0;}
    monsters_begin(vtx+cursor/2,RING-cursor);
    monsters_eye(eye_x-origin_x,eye_y,eye_z-origin_z);
    if(field_mount)render_partner(&game->mount,field_feet,field_saddle,game->facing,0);
    if(helper.active)assist_draw(game);
    // Story actors use the same free space as residents. Restarting at
    // vertex zero here forced an RSP fence on every frame of the roof shot.
    int submitted[4]={0};
    if(gull || dratini) {
        submitted[1]=gull?BD_WINGULL:BD_DRATINI_PARTNER;
        bool loaded=monster_load_field(1,submitted[1],false);
        assert(loaded);
        if(gull)
            monster_draw(1,b->x-origin_x,home_ridge()+b->y,b->z-origin_z,b->yaw,GULL_HEIGHT,b->seconds);
        else
            monster_draw(1,193.5f-origin_x,field_height(193.5f,195.5f),195.5f-origin_z,1.22f,.91f,clock_s);
    }
    for(unsigned i=0;i<pet_count;i++) {
        const FieldPet *a=pets+i;
        int slot=a->side;
        // Loading a different species frees its predecessor's display
        // list, texture pages and geometry. Both processors must finish
        // reading that storage before it can be reused.
        if(submitted[slot] && submitted[slot]!=a->species)rspq_wait();
        if(!monster_load_field(slot,a->species,false))continue;
        submitted[slot]=a->species;
        monster_draw(slot,a->x-origin_x,a->y,a->z-origin_z,a->facing,a->size,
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
