#include "world.h"
#ifdef IW_STREAM_ROWS
#include "overworld.h"
#endif
#include "maps.h"
#include "mikan.h"
#include "battle_data.h"
#include "bag.h"
#include <string.h>
#include <math.h>

#include <assert.h>

const int16_t reef_nodes[49][49]={
#include "reef_profile.inc"
};

FieldCell field_cells[256];
_Alignas(16) uint8_t tiles[HEIGHT][WIDTH];
static unsigned next_cell;
static uint8_t layered(char tile,char ground) {
    if(tile==ground)return (uint8_t)tile;
    for(unsigned i=128;i<next_cell;i++)
        if(field_cells[i].tile==tile && field_cells[i].ground==ground)return i;
    assert(next_cell<256);
    field_cells[next_cell]=(FieldCell){tile,ground};
    return next_cell++;
}
static void place(int x,int z,char object) {
    tiles[z][x]=layered(object,ground_at(x,z));
}
unsigned field_district;
const char *const names[] = {"Valencia Island", "Route 49", "Route 49 North", "Blimp Hangar",
    "Tangelo Island", "Route 50", "Route 51", "Tangelo Jungle", "Route 52", "Mikan Island",
    "Mikan Ranch", "Mikan Thicket", "Altering Cave",
    "Route 53", "Route 54", "Mandarin North", "Route 68 South", "Millsweet Camp",
    "Sunburst Island", "Crystal Cave 1F", "Crystal Cave B1F", "Crystal Cave Gate",
    "Crystal Cave B2F", "Crystal Treasury", "Route 55", "Route 55 Cove", "Pinkan Island",
    "Route 56 West","Fukuhara No. 4","Route 56 East","Kinnow Island","Route 57",
    "Ovale Island","Grapefruit Cluster","Route 58","Route 58 East","Navel Island",
    "Route 59","Moro Island","Fukuhara 1F","Fukuhara Tunnel","Fukuhara 2F",
    "Fukuhara B1F","Fukuhara B2F","Fukuhara B3F","Ancient Fukuhara","Ancient Cave",
    "Mt. Navel 1F","Mt. Navel 2F","Mt. Navel B1F","Navel Gym"};
const int landing[][2] = {{WEST+115,135},{WEST+69,137},{WEST+23,91},{17,169},
    {79,135},{93,77},{143,51},{139,141},{115,187},{125,57},{85,57},{113,129},{115,129},
    {45,93},{137,27},{101,143},{105,93},{109,61},{113,141},{35,53},
    {159,41},{103,93},{45,191},{175,181},{49,83},{59,47},{147,153},
    {45,93},{183,107},{131,119},{145,79},{101,193},{113,71},{89,113},
    {47,147},{101,115},{149,107},{115,105},{97,149},{21,35},{93,13},
    {161,21},{71,127},{123,85},{31,187},{49,63},{125,53},
    {17,71},{137,89},{57,131},{111,139}};
_Static_assert(sizeof(names)/sizeof(*names)==AREAS && sizeof(landing)/sizeof(*landing)==AREAS,"Destination list");

// Original movement-tile coordinates. Islanders step aside to leave the roads clear.
#define V(x,z) TOWN_X+FIELD_UNIT(x),TOWN_Z+FIELD_UNIT(z)
#define R(x,z) ROUTE_X+FIELD_UNIT(x),ROUTE_Z+FIELD_UNIT(z)
#define N(x,z) FIELD_X(x),FIELD_UNIT(z)

static const Building island_homes[BUILDING_COUNT]={
    {WEST+113,127,6,5,2,HOME_STYLE}, // Home
    {WEST+121,147,6,5,2,HOME_STYLE}, // Ivy residence
    {WEST+93,156,6,4,2,LOW_STYLE},  // West house
    {WEST+137,142,11,6,6,LAB_STYLE},  // Ivy Research
    {10,143,22,8,10,HANGAR_STYLE}
};

const Building *buildings=island_homes;
int building_count=BUILDING_COUNT;
static const Spot island_spots[] = {
    {V(13,5), SIGN,"Home","Your house","Valencia Island"},
    {V(17,15),SIGN,"Bayview","Philena Ivy Residence","No. 1 Bayview"},
    {V(27,13),SIGN,"Bayview","Ivy Research","No. 2 Bayview"},
    {V(8,12),SIGN,"Valencia Island","Ivy Research is on the south","side of the village."},
    {R(31,11),SIGN,"Route 49","Valencia Island lies east.","The tidal flats are west."},
    {R(23,15),SIGN,"Trainer Tips","Some items sparkle on the","ground. Look closely!"},
    {V(11,6),LOCAL,"Youngster","Yo, Orange!","Take care on your travels!"},
    {V(17,22),LOCAL,"Fisher","Technology is incredible!","Now we can make our own games!"},
    {V(32,5),LOCAL,"Lass","Splish! I love the sound of","splashing through the puddles!"},
    {R(34,10),LOCAL,"Traveler","Hey! Good luck out there, bud!","Your board floats on deep water."},
    {N(8,47),LOCAL,"Lass","Those spooky shadows! You see","them on land and in the water!"},
    {V(3,27),SHELL,"Mysterious Shell","You found a mysterious shell!","It went into the Shell Box."},
    {N(7,2),SHELL,"Mysterious Shell","You found a mysterious shell!","It went into the Shell Box."},
    {V(26,32),DIG,"Shell Box","You dug up a Shell Box!",""},
    {R(5,12),ITEM,"Potion","You picked up a Potion!",""},
    {R(25,24),ITEM,"Fresh Water","You found Fresh Water!",""},
    {R(34,38),ITEM,"TM 54","You found TM 54!","It contains False Swipe."},
    {N(20,6),ITEM,"Beach Glass","You picked up Beach Glass!",""},
    {N(24,32),ITEM,"Ether","You picked up an Ether!",""},
    {R(24,4),BERRY,"Oran Berry","You picked an Oran Berry!",""},
    {R(12,24),BERRY,"Micle Berry","You picked a Micle Berry!",""},
    {N(10,20),BERRY,"Oran Berry","You picked an Oran Berry!",""},
    {N(24,48),BERRY,"Drash Berry","You picked a Drash Berry!",""},
    // The wider ledge and reef leave these on the nearest accessible side.
    {R(17,18),DIG,"Potion","You found a hidden Potion!",""},
    {R(4,42),DIG,"Star Piece","You found a hidden Star Piece!",""},
    {R(6,31),DIG,"Revive","You found a hidden Revive!",""},
    {R(18,6),BURIED,"Tiny Mushroom","You dug up a Tiny Mushroom!",""},
    {R(20,38),BURIED,"Big Pearl","You dug up a Big Pearl!",""},
    {N(4,14),DIG,"Beach Glass","You found hidden Beach Glass!",""},
    {R(24,21),TREE,"Cut","You cut a path through the","trees to the beach!"},
    {V(15,5),DOOR,"Home","Your house",""},
    {V(5,19),DOOR,"Valencia Island","Your neighbor's house",""},
    {V(19,15),DOOR,"Bayview","Philena Ivy Residence","No. 1 Bayview"},
    {V(29,13),DOOR,"Bayview","Ivy Research","No. 2 Bayview"},
    {WEST+145,146,DOOR,"Ivy Research","Ivy Research","Side entrance"},
    {WEST+11,168,SIGN,"Route 49","West to the Blimp Hangar.","East to Valencia Island."},
    {20,150,DOOR,"Blimp Hangar","Blimp Hangar","Passenger entrance"},
    {26,150,DOOR,"Blimp Hangar","Blimp Hangar airship bay","Keep the doors clear."},
    {V(18,27),TREE,"Cut","You cleared a path to the","southern shore!"},
    {N(2,9),WHIRLPOOL,"Whirlpool","The whirlpool subsided!","You can surf through now."},
    {V(38,7),WHIRLPOOL,"Whirlpool","The whirlpool subsided!","You can surf through now."},
    // Append, never insert. Earlier pickups retain their cartridge bits.
    [V_SEASHELL]={V(26,32),SHELL,"Mysterious Shell","You found a mysterious shell!","It went into the Shell Box."},
};
const Spot *spots=island_spots;
int spot_count = sizeof(island_spots)/sizeof(*island_spots);
_Static_assert(sizeof(island_spots)/sizeof(*island_spots) <= 64, "Pickup flags exhausted");

typedef struct {
    const Building *homes;
    int count;
    const Spot *events;
    int total;
    const ShoreEvent *info;
    uint64_t berries,rocks;
} ShoreBank;
#include "shore_data.inc"
const ShoreEvent *shore_events;
static void select_shore(unsigned id);
static int shore_block(int x,int z);

// A return across the sea checks the destination before switching banks.
// Decode North against Valencia even while Tangelo is still resident.
static int home_block(int x,int z) {
    if ((unsigned)x >= WIDTH || (unsigned)z >= HEIGHT) return 255;
    if (x<WEST) return 4;
    return blocks[z/(2*SPAN)][(x-WEST)/(2*SPAN)];
}

int block_at(int x, int z) {
    return field_district?shore_block(x,z):home_block(x,z);
}

// A source lip is walkable. The bracket variants can also launch
// sideways. Only their neighbouring wall becomes a one-way bank.
static bool drops_south(char t) {return t=='v' || t=='[' || t==']';}
static bool bank_face(char t) {return t=='v' || t=='>' || t=='<';}

bool solid(char t) {
    return t==' ' || t=='T' || t=='F' || t=='m' || t=='#' || t=='H' || t=='s' || t=='b' ||
           t=='c' || t=='w' || bank_face(t) || t=='o' || t=='n' || forest(t);
}

static char decode(int x, int z) {
    int b=home_block(WEST+x*SPAN,z*SPAN);
    if (b==255) return ' ';
    if (b==0x3c) return '|';
    if (b>=0x7c && b<=0x93) return b>=0x88 && b<=0x8e?':':'.';
    char c=collision[b][(z%2)*2+x%2];
    if (c=='#' && b<=0x27) return 'o';
    if (b==0xbb && c=='=') return '.';
    if (b==0xf3 || b==0xf4) return '.';
    if (b==0xf8) return ':';
    return c;
}

// Taller palms break the broadleaf silhouette along the island roads.
static const uint8_t palms[][2]={
    // Valencia. The first two palms frame the way out of the village.
    {51,64}, {54,61}, {46,65}, {43,71}, {47,74}, {45,78}, {44,82},
    {62,64}, {66,68}, {74,76}, {69,79}, {73,81}, {80,96},
    {51,83}, {55,86}, {48,86}, {46,92}, {55,94}, {63,85}, {68,84}, {72,90},
    // Route 49. The palms mark the bends, the cut-through, and the lagoon.
    {39,65}, {40,59}, {36,57}, {31,65}, {25,61}, {22,56}, {17,60}, {16,63},
    {5,58}, {3,64}, {11,69}, {15,71}, {21,67}, {26,65}, {37,71}, {40,74},
    {4,72}, {8,75}, {6,78}, {17,74}, {22,77}, {30,76}, {34,75}, {40,81},
    {12,80}, {29,82}, {29,86}, {23,88}, {14,89}, {6,88},
    // The northern islets and both banks of the channel.
    {7,1}, {13,18}, {9,21}, {18,33}, {12,38}, {19,40},
    {29,46}, {27,51}, {20,53}, {3,53},
};

// Retain the imported footprint of each island, the buildings, bridges,
// beaches, ledges and channel. Paint the ground beneath the canopy too.
static char cover(int x,int z) {
    char t=decode(x,z);
    if (t=='T') {
        if (z<46 || (x>=73 && z>=76) || (z>=90 && x<30)) t=':';
        else t='.';
    }
    if (t=='c') t='.';
    if (t=='w') t='~';
    int b=home_block(WEST+x*SPAN,z*SPAN);
    if (t=='#' && b==0x4b) t='.';
    if (t=='#' && b==0x4f) t=':';
    if (t=='#' && b==0xf0) t='=';
    // One movement tile is the high side you can actually walk on. Only
    // its downhill neighbour is steep. The corner at 99 faces both ways.
    bool reef=b==0xbe || b==0xc2;
    if (drops_south(t) || t=='>') return reef?',':'.';
    if (t=='#') {
        if (reef) return 'o';
        if (collision[b][0]==']' && (x&1)) return '>';
        int q=2*(z&1)+(x&1);
        if ((z&1) && drops_south(collision[b][q-2])) return 'v';
        if ((x&1) && collision[b][q-1]=='>') return '>';
    }
    return t;
}

// West of the imported map. Each row describes two field units of coast.
// The last four columns cross the old blank map margin to meet Route 49
// at the lookout. The approach and the grass apron stay unobstructed.
static char headland(int x,int z) {
    static const uint8_t banks[][2]={
        {18,26},{14,30},{12,32},{12,36}, // 124
        {10,38},{8,38},{8,40},{6,40},
        {6,42},{6,42},{6,40},{4,40},
        {4,42},{4,42},{6,42},{6,44},
        {6,42},{6,42},{4,44},{4,46},
        {4,48},{6,52},{6,52},{6,52},   // 164
        {8,52},{8,46},{10,42},{12,40},
        {14,36},{20,30}
    };
    if (z<116 || z>=202 || x<2) return ' ';
    if (z>=124 && z<184) {
        const uint8_t *row=banks[(z-124)/2];
        if (x>=row[0] && x<row[1]) {
            if (x>=40 && z>=168 && z<172) return '=';
            if (x>=9 && x<40 && z>=143 && z<176) return 'l';
            if (z<140 && (x<16 || x>=28)) return 'g';
            if (z<132 && x>=16 && x<24) return ':';
            return '.';
        }
    }
    if (z<118 || x<4 || z>=200) return 'o';
    if (z>=120 && z<132 && x>=14 && x<30) return ',';
    return '~';
}

static char terrain_cell(int x,int z) {
    if (x<WEST || (x<ROUTE_X && z>=116 && z<176)) return headland(x,z);
    if (z>=169 && z<171 && x>=ROUTE_X && x<WEST+14) return '=';
    return cover((x-WEST)/SPAN,z/SPAN);
}

// Route49.asm, object events 5 and 6. Both wander along X. The three
// dimensional shore narrows each lane between its two impassable ends.
// Rendering and contact use the same position and never roll the battle RNG.
bool route_shadow(const Game *g,int kind,RouteShadow *out) {
    if(!g->roaming || g->area!=ROUTE || (kind!=SHADOW_SKY && kind!=SHADOW_DEPTHS) ||
       (g->shadows_taken&kind))return false;
    bool sky=kind==SHADOW_SKY;
    float phase=g->time*(sky?.534f:.837f)+(sky?.74f:1.87f);
    float range=sky?6.72f:2.08f;
    out->x=ROUTE_X+FIELD_UNIT(sky?7:30)+.5f+sinf(phase)*range;
    out->z=ROUTE_Z+FIELD_UNIT(sky?8:34)+.5f;
    out->dir=cosf(phase)<0?-1:1;
    return true;
}

// Scripted contact objects share the Route 49 disappearance bits. The
// draw pass, A prompt and step trigger sample the same path without using
// battle RNG. A second swimmer can remain in the water after the first.
int shore_shadow(const Game *g,int i,RouteShadow *out) {
    if((unsigned)i>=(unsigned)spot_count || spots[i].type!=DEPTH ||
       !shore_events || shore_events[i].area!=g->area || shore_hidden(g,i) ||
       collected(g,i))return SHADOW_NONE;
    unsigned path=shore_events[i].value;
    if(g->shadows_taken&shadow_bit(path))return SHADOW_NONE;
    int kind=path&3;
    float phase=g->time*(kind==SHADOW_SKY?.86f:.59f)+shore_events[i].index*1.73f;
    float dx=((path>>4)&15)*SPAN,dz=((path>>8)&15)*SPAN;
    float facing=cosf(phase);
    out->x=spots[i].x+sinf(phase)*dx;
    out->z=spots[i].z+facing*dz;
    out->dir=facing<0?-1:1;
    return kind;
}

// data/maps/weather.asm and engine/events/weather.asm. Neither playable
// route has authored weather. On a route entry or the start of night, draw
// one number in [0,20). Keep this stream separate from wild encounters.
static bool falling_stars_roll(Game *g) {
    uint32_t x=g->weather.random;
    if(!x)x=0xa7963c1du+(uint32_t)(g->clock.weekday*DAY_SECONDS+g->clock.source);
    do {
        x^=x<<13;x^=x>>17;x^=x<<5;
    } while(x>UINT32_MAX-15u); // xorshift cycles over 1..2^32-1
    g->weather.random=x;
    return x%20==0;
}

static void weather_rules(Game *g,bool entry) {
    FieldWeather *w=&g->weather;
    bool night=island_period(&g->clock)==IW_NITE;
    entry=entry || w->area!=g->area;
    if(!entry && w->night==night)return;
    if(entry || !night) {g->drop.item=0;g->drop.time=0;}
    if(entry)w->defogged=false;
    if(entry || w->choice==SKY_STARFALL)w->choice=SKY_AUTO;
    w->area=g->area;
    w->night=night;
    // Only unlisted routes roll on entry and at dusk. Towns, the blank
    // Kinnow crossing and the authored storm/snow maps skip that roll.
    bool route=g->area==ROUTE || g->area==NORTH || g->area==ROUTE50 ||
               g->area==ROUTE51 || g->area==ROUTE52 || g->area==JUNGLE ||
               g->area==ROUTE53 || g->area==ROUTE54 || g->area==ROUTE68_SOUTH ||
               g->area==MILLSWEET || g->area==ROUTE55 || g->area==ROUTE55_COVE ||
               g->area==PINKAN || g->area==ROUTE56_WEST || g->area==FUKUHARA ||
               g->area==ROUTE56_EAST || g->area==ROUTE57 || g->area==OVALE ||
               g->area==GRAPEFRUITS || g->area==ROUTE58 || g->area==ROUTE59;
    w->automatic=g->area==ALTERING_CAVE && !w->defogged?SKY_FOG:
                 g->area==FUKUHARA_PAST?SKY_STORM:
                 (g->area==NAVEL || g->area==ROUTE58_EAST)?SKY_SNOW:
                 night && route && falling_stars_roll(g)?SKY_STARFALL:SKY_AUTO;
}

const char *field_weather_name(const Game *g) {
    static const char *const labels[SKY_WEATHERS]={
        "AUTO","FALLING STARS","RAIN","THUNDERSTORM","SNOW","SANDSTORM","HAIL","FOG","SUNLIGHT"
    };
    return labels[g->clock.editing?g->weather.preview:g->weather.choice];
}

static void weather_select(Game *g,int direction) {
    FieldWeather *w=&g->weather;
    bool night=island_phase(island_display(&g->clock))==LIGHT_NIGHT;
    if(direction) {
        do {
            w->preview=(w->preview+direction+SKY_WEATHERS)%SKY_WEATHERS;
        } while(w->preview==SKY_STARFALL && !night);
        g->sound=PING;
    } else if(!night && w->preview==SKY_STARFALL)w->preview=SKY_AUTO;
}

static void weather_step(Game *g,float dt) {
    FieldWeather *w=&g->weather;
    bool editing=g->clock.editing;
    unsigned target=editing?w->preview:w->choice;
    if(!target)target=w->automatic;
    if(g->district==DIST_CRYSTAL)target=SKY_AUTO;
    if(editing && target==SKY_STARFALL && island_phase(island_display(&g->clock))!=LIGHT_NIGHT)
        target=SKY_AUTO;
    // Connected routes drain the outgoing art over 64 source frames.
    // Retargeting never restarts the fade. Both rain modes share drops.
    if(w->visible!=target) {
        bool rain=(w->visible==SKY_RAIN || w->visible==SKY_STORM) &&
                  (target==SKY_RAIN || target==SKY_STORM);
        if(!rain && w->strength>0) {
            w->strength=fmaxf(0,w->strength-dt*(editing?6.f:60.f/64));
            if(w->strength>0) {w->age+=dt;return;}
        }
        if(!rain)w->age=0;
        w->visible=target;
    }
    if(target) {
        w->age+=dt;
        w->strength=fminf(1,w->strength+dt*(editing?4.f:1.6f));
    }
}

void field_arrive(Game *g,int area) {
    if((unsigned)area>=AREAS)area=VALENCIA;
    g->dig_warp=0;
    g->strength=(Strength){0};
    g->celebi_declined=false;
    g->cable=g->tremor=g->portal=g->summit_pan=0;
    shore_switch(g,shores[area].district);
    field_visit(&g->visited,area);
    g->peer_hidden=g->hidden=0;
    g->shadows_taken=0;
    g->flight=(RoofFlight){0};
    g->mount=(Mount){0};
    g->guest=0;g->guest_speaking=g->dratini=false;g->npc_stride=g->cross_turn=0;
    g->area=g->selection=area;
    g->trainer_time=0;
    weather_rules(g,true);
    g->weather.visible=SKY_AUTO;
    g->weather.strength=g->weather.age=0;
    g->x=landing[area][0]+.5f;
    g->z=landing[area][1]+.5f;
    static const float view[AREAS]={1.16f,-.19f,.56f,-.178f,
        .13f,.20f,.46f,-.60f,-.12f,.07f,-.46f,.19f,0,
        1.28f,.18f,.12f,.18f,.21f,.07f,-.11f,-.22f,-.12f,.19f,.04f,-.28f,.26f,-.15f};
    g->yaw=view[area];
    g->grove=0;
    g->dir=g->facing=g->yaw+.24f; g->speed=g->stride=0; g->distance=DEFAULT_DISTANCE;
    g->tilt=area==HANGAR?.087f:DEFAULT_PITCH;
    g->sailing=tile(g->x,g->z)=='~';
    g->bank=g->ride=0;
    g->title_time=LOCATION_SECONDS;
    g->nearby=g->dialog=g->effect=-1;
    g->hop=g->climb=0;
    g->ice=(IceMotion){0};g->ice_view=g->ice_balance=0;
    g->spin=(Spin){0};
    g->unearthed=(Spot){0};g->shell_time=0;
    g->gathering=false;
    g->conversation=g->framing=g->talk_turn=g->talk_x=g->talk_z=0;
    g->direction=CUT_FREE;g->shot_time=g->subject=0;
    g->step_timer=g->phase=0;
    g->wake_count=g->print_count=0;
    for(int i=0;i<WAKE_COUNT;i++) g->wake[i].time=-1;
    g->still_time=g->long_idle=g->gait=g->long_idle_mix=g->pickup_time=g->wave_time=0;
}

// Translate the source's tree masses, including the two narrow southern
// trails. One original movement tile occupies two units in each direction.
// Give the camera, the turning circle and the side of a road a little room.
static bool keep_clearing(int x,int z) {
    // A winding public path connects the western airfield to the grassy
    // bend on Route 49 without entering the woods behind the Cut tree.
    if(z>=139 && z<=161) {
        int center=63-(z>149?(z-149)/2:0);
        if(x>=center-3 && x<=center+2) return true;
    }
    // Clear the two trails up to either side of their saplings.
    if(z>=151 && z<=160 && x>=99 && x<=103)
        return (x>=100 && x<=102) || z!=155;
    if(z>=164 && z<=177 && x>=167 && x<=171)
        return (x>=168 && x<=170) || z!=175;
    if(x>=79 && x<=84 && z>=172 && z<=183) return true;
    // Keep the path along the west bank, the foot of each jump and the
    // approach to the terminal clear. Do not connect across the south ridge.
    if(x>=52 && x<=67 && z>=160 && z<=171) return true;
    if(z>=135 && z<=140 && x>=103 && x<=164) return true;
    if(z>=144 && z<=147 && x>=84 && x<=108) return true;
    if(z>=140 && z<=163 && x>=148 && x<=154) return true;
    if(z>=146 && z<=152 && x>=82 && x<=108) return true;
    if(z>=156 && z<=164 && x>=140 && x<=152) return true;
    if(z>=132 && z<=135 && x>=151 && x<=171) return true;
    for(int i=0;i<spot_count;i++) {
        const Spot *s=&spots[i];
        if(s->type==TREE || s->type==WHIRLPOOL) continue;
        int u=x-s->x,v=z-s->z;
        if(u*u+v*v<=6) return true;
    }
    return false;
}

static void crowns(void);
static void plant_forest(void) {
    for(int z=0;z<HEIGHT;z++) for(int x=WEST;x<WIDTH;x++) {
        char t=tile(x,z);
        if((t!='.' && t!=':' && t!='T') || decode((x-WEST)/SPAN,z/SPAN)!='T') continue;
        if(keep_clearing(x,z)) continue;
        place(x,z,t=='T'?'P':'W');
    }
    // Close the short gap between the western footpath and the end of
    // the ridge. This used to let the new hangar road bypass Cut.
    for(int z=172;z<174;z++) for(int x=64;x<68;x++) place(x,z,'W');
    // Stagger the crowns in each four-unit patch. Smaller pockets can
    // share a neighbour's crown. Use the same roots for shade and drawing.
    crowns();
}
static void crowns(void) {
    for(int z=0;z<HEIGHT;z+=4) for(int x=field_district?0:WEST;x<WIDTH;x+=4) {
        bool bend=thicket_bend(x,z);
        unsigned seed=((bend?x-CANE_SHIFT_X:x)*1511u+(bend?z-CANE_SHIFT_Z:z)*937u)*2654435769u;
        int best=-100,px=0,pz=0;
        for(int k=0;k<16;k++) {
            int u=x+k%4,v=z+k/4;
            if(tile(u,v)!='W') continue;
            int score=0;
            for(int j=-3;j<=3;j++) for(int i=-3;i<=3;i++) {
                char t=tile(u+i,v+j);
                int d=i*i+j*j;
                if((t=='K' || t=='T' || t=='P') && d<12) score-=d<=6?300:24;
                if(t=='W' && d<=2) score+=4;
                if((t=='H' || t=='n' || t=='c') && d<6) score-=300;
            }
            int dx=2*(k%4)-3,dz=2*(k/4)-3;
            score-=dx*dx+dz*dz;
            score+=(seed>>(k*2))&15;
            if(score>best) {px=u;pz=v;best=score;}
        }
        if(best>=0) place(px,pz,'K');
    }
}

// Span the actual passage, not just the event's center point. The
// original Whirlpool quadrant is a two by two square between reef rocks.
static void obstacle(const Spot *s,bool active) {
    int x=s->x,z=s->z;
    if(s->type==TREE && field_district) {
        for(int v=z-1;v<=z;v++)for(int u=x-1;u<=x;u++)
            place(u,v,active?'c':ground_at(u,v));
    } else if(s->type==TREE) {
        for(int i=x-1;i<=x+1;i++) place(i,z,active?'c':ground_at(i,z));
    } else if(s->type==WHIRLPOOL) {
        for(int v=z-1;v<=z;v++) for(int u=x-1;u<=x;u++)
            place(u,v,active?'w':ground_at(u,v));
    }
}

void field_clear_tree(Game *g,int i) {
    assert(i>=0 && i<spot_count && spots[i].type==TREE);
    obstacle(&spots[i],false);
    g->taken|=UINT64_C(1)<<i;
    g->effect=i;
    g->pickup_time=1.12f;
    g->sound=SILENT;
    g->sfx=SFX_CUT;
}

// During the alternate starter walk the source temporarily replaces
// the Cut tree on Valencia. Keep the permanent pickup flag separate.
void field_open_pass(Game *g,bool open) {
    if(field_district)return;
    for(int i=0;i<spot_count;i++)if(spots[i].type==TREE && spots[i].x>=TOWN_X) {
        obstacle(&spots[i],!open);
        if(open)g->taken|=UINT64_C(1)<<i;
        else g->taken&=~(UINT64_C(1)<<i);
    }
}

// Only Cut and Whirlpool alter the collision map during play. Rebuilding
// the static forest on a trial reset can exhaust the entire audio queue.
static void layout_stones(const Game *g);
void field_restore_obstacles(const Game *g) {
    if(field_district==DIST_CRYSTAL)layout_stones(g);
    if(field_district==DIST_NAVEL_GYM)navel_gym_restore(g);
    for(int i=0;i<spot_count;i++)obstacle(&spots[i],!collected(g,i));
}
// The rock in Crystal Cave Gate is a source block change, independent
// of the Strength stones downstairs. Restore it as well when loading
// a different save in the same district.
void field_crystal_pass(bool open) {
    if(field_district!=DIST_CRYSTAL)return;
    for(int z=88;z<92;z++)for(int x=116;x<120;x++)
        tiles[z][x]=open?'a':'#';
}
void field_reset(Game *g) {
    *g=(Game){.clock.source=LOCAL_NOON};
    shore_reset(g);
    field_restore_obstacles(g);
    field_arrive(g,VALENCIA);
}

static void home_tiles(void) {
    for (int z=0;z<HEIGHT;++z)
        for (int x=0;x<WIDTH;++x) {
            char t=terrain_cell(x,z);
            // These are tidal ledges in the source map. They share the
            // sea-level reef art and retain a southbound crossing.
            int b=t=='o'?block_at(x,z):0;
            tiles[z][x]=b==0xbe || b==0xc2?layered('v',t):t;
        }
    for (unsigned i=0;i<BUILDING_COUNT;i++) {
        Building b=buildings[i];
        for(int z=b.z;z<b.z+b.d;z++) for(int x=b.x;x<b.x+b.w;x++) {
            // Leave the Bayview sign clear on the west and a two-step
            // stone patio in front of the shorter east wing.
            if (b.style==LAB_STYLE) {
                if (x<b.x+4 && z==b.z+b.d-1) continue;
                if (x>=b.x+9 && z>=b.z+b.d-2) {
                    // The baked beach continues under the paving stones.
                    tiles[z][x]=layered('=',':');
                    continue;
                }
            }
            if (b.style==HANGAR_STYLE && x>=b.x+19 && z==b.z+b.d-1) continue;
            tiles[z][x]='H';
        }
    }
    for (unsigned i=0;i<sizeof(palms)/sizeof(*palms);i++)
        place(FIELD_X(palms[i][0]),FIELD_UNIT(palms[i][1]),'T');
    static const uint8_t west_palms[][2]={
        {19,139},{25,135},{36,136},{38,144},{7,160},{41,161},{43,173},
        {53,161},{59,164}
    };
    for (unsigned i=0;i<sizeof(west_palms)/sizeof(*west_palms);i++)
        place(west_palms[i][0],west_palms[i][1],'T');
    static const uint8_t grove[][2]={
        {8,142},{11,138},{13,140},{15,135},{17,138},{13,132},
        {26,140},{28,135},{31,138},{33,134},{35,140},
        {6,146},{7,151},{6,155},{6,164},{7,168},{8,172}
    };
    for (unsigned i=0;i<sizeof(grove)/sizeof(*grove);i++)
        place(grove[i][0],grove[i][1],'F');
    place(11,152,'m');place(33,151,'m');place(16,173,'m');
    // Keep the landing clear at the bend, with a low rail on the drop.
    for(int z=160;z<166;z++)place(ROUTE_X,z,'m');
    for (int i=0;i<spot_count;++i) {
        const Spot *s=&spots[i];
        if (s->type==SIGN) place(s->x,s->z,'s');
        obstacle(s,true);
        if (s->type==BERRY) place(s->x,s->z,'b');
        if (s->type==LOCAL) place(s->x,s->z,'n');
    }
    plant_forest();
}

static bool clear(const Game *g,float x,float z);
#include "shore.inc"

void start_game(Game *g) {
    *g=(Game){.clock.source=LOCAL_NOON};
    select_shore(DIST_VALENCIA);
    field_arrive(g,VALENCIA);
}

static void nearby(Game *g) {
    g->nearby=-1;
    float best=1.0f;
    for (int i=0;i<spot_count;++i) {
        if (collected(g,i) || field_spot_hidden(g,i)) continue;
        const Spot *s=field_spot(g,i);
        float x=spot_x(s)-g->x, z=spot_z(s)-g->z;
        if(s->type==DEPTH) {
            RouteShadow p;
            int kind=shore_shadow(g,i,&p);
            if(!kind || (kind==SHADOW_DEPTHS)!=g->sailing)continue;
            x=p.x-g->x;z=p.z-g->z;
        }
        if(fabsf(x)>6.f || fabsf(z)>6.f)continue; // Even the lake encounter has a 5.93-unit reach.
        if(above_vault_wall(g,s))continue;
        // A buried item on the lip of a ledge can be reached from its base.
        // The landmark is set inside a four-unit slab. Tracey stands
        // immediately opposite it until the workshop scene starts.
        bool studying=s->type==MONUMENT && x*sinf(g->facing)+z*cosf(g->facing)>2.08f;
        float range=s->type==MONUMENT?3.85f:spots[i].type==DIG || dig_required(g,i)?2.42f:spots[i].type==DOOR?2.1f:
                    spots[i].type==WHIRLPOOL?2.55f:(s->type==TREE || s->type==SMASH)?2.14f:PICKUP_RANGE;
        if(s->type==CREATURE && g->area==CRYSTAL_B1F && shore_events[i].value==BD_ONIX_CRYSTAL)
            range=5.93f;
        float dist=(x*x+z*z)/(range*range);
        if(studying && dist<1)dist*=.17f;
        if (dist<best) { best=dist; g->nearby=i; }
    }
}

static bool clear(const Game *g,float x,float z) {
    // An unassigned gap between new maps is scenery, even at sea.
    if(field_district>DIST_NAVEL_GYM && shore_area(field_district,x,z)<0)return false;
    // Feet can straddle the bamboo seam. Only shore_edge may transfer
    // the player's centre onto the neighbouring part of the trail.
    if((g->area==MIKAN && z<CANE_NORTH_Z) ||
       (g->area==THICKET && z>=CANE_SOUTH_Z))return false;
    if(rail_bank() && skate_rail(x,z)) {
        if(g->mount.kind!=RIDE_BOARD || rail_gap(x,z))return false;
    }
    if(eastern_shore(field_district)) {
        // A gatehouse is the only path through these joins, even when a
        // beach touches water just outside the facade.
        if(field_district==DIST_NAVEL && (x<shores[NAVEL].x)!=(g->x<shores[NAVEL].x))return false;
        if(field_district==DIST_MORO && (z<shores[MORO].z)!=(g->z<shores[MORO].z))return false;
        if(field_district==DIST_KINNOW && (z<shores[ROUTE56_EAST].z)!=(g->z<shores[ROUTE56_EAST].z) &&
           (x<134.21f || x>=137.79f))return false;
    }
    // Older saves may already have Orange inside a newly raised rail.
    if(spring_rail(x,z) && !spring_rail(g->x,g->z))return false;
    if(g->guest) {
        float dx=x-g->guest_x,dz=z-g->guest_z;
        if(dx*dx+dz*dz<.74f*.74f) return false;
    }
    if(field_district) {
        // A side wall occupies the edge shared by two quadrants. Check
        // both sides across the full width of Orange's feet at a corner.
        int v=(int)(z+.21f)&~1;
        if(z<v+.21f)
            for(int u=(int)(x-.21f);u<=(int)(x+.21f);u++)
                if(tile(u,v)=='u' || tile(u,v-1)=='d')return false;
        for(int i=0;i<spot_count;i++) {
            const Spot *s=&spots[i];
            if(s->type==BOULDER) {
                if(fabsf(field_rock_x(g,i)-x)<1.15f && fabsf(field_rock_z(g,i)-z)<1.15f)return false;
                continue;
            }
            if((s->type!=LOCAL && s->type!=CREATURE && s->type!=SMASH) ||
               shore_hidden(g,i) || collected(g,i))continue;
            float dx=x-spot_x(s),dz=z-spot_z(s);
            // The cracked rock guards a full metatile in the thin
            // passage. A round NPC footprint leaves a lane to the ladder.
            if(s->type==SMASH && shore_events[i].area==FUKUHARA_1F &&
               fabsf(s->x-x)<1.12f && fabsf(s->z-z)<1.12f)return false;
            // The two rows of officers on 53 close the whole road.
            // Their smaller walking radii leave a gap between each pair.
            if(s->type==LOCAL && shore_events[i].area==ROUTE53 && shore_events[i].index<=4 &&
               fabsf(dx)<.92f && fabsf(dz)<1.43f)return false;
            float radius=s->type==CREATURE?.72f:.61f;
            if(s->type==CREATURE && shore_events[i].area==RANCH)
                radius=shore_events[i].value==BD_TAUROS?1.14f:.94f;
            if(s->type==CREATURE && g->area==CRYSTAL_B1F && shore_events[i].value==BD_ONIX_CRYSTAL)
                radius=4.82f;
            if(dx*dx+dz*dz<radius*radius)return false;
        }
    }
    bool bluff=on_bluff(x,z);
    float r=bluff && g->sailing?.84f:.21f;
    if (x<r || z<r || x>=WIDTH-r || z>=HEIGHT-r) return false;
    for(int j=(int)(z-r);j<=(int)(z+r);j++)
        for(int i=(int)(x-r);i<=(int)(x+r);i++) {
            char t=tile(i,j);
            if(t==' ' && ((mandarin_link(field_district) && (int)z!=j) ||
                         (eastern_shore(field_district) && ((int)x!=i || (int)z!=j)))) {
                t=adjoining_cell(g->area,i,j);
                if(g->shore_lock && !g->sailing && t=='~')return false;
            }
            if (bluff && crosses_bluff(g->x,g->z,i,j)) return false;
            if (t=='T' || t=='F' || t=='s' || t=='m') {
                float a=x-i-.5f,b=z-j-.5f;
                float radius=t=='s'?.57f:t=='m'?.48f:.49f;
                if(a*a+b*b<radius*radius) return false;
            } else if (solid(t)) return false;
        }
    return true;
}

bool field_open_water(const Game *g,float x,float z) {
    return x>=1 && z>=1 && x<WIDTH-1 && z<HEIGHT-1 && tile(x,z)=='~' && clear(g,x,z);
}

// In tight spots like the landing between Brock and Mateo, let Orange
// face the lake for Surf and turn back toward either person to talk.
bool surf_approach(const Game *g,float *x,float *z) {
    if(g->nearby>=0) {
        const Spot *s=field_spot(g,g->nearby);
        if(s->type!=LOCAL)return false;
        float dx=spot_x(s)-g->x,dz=spot_z(s)-g->z;
        if(dx*sinf(g->facing)+dz*cosf(g->facing)>.05f)return false;
    }
    return surf_destination(g,x,z);
}

bool surf_destination(const Game *g,float *x,float *z) {
    // Check the entire trip out from waist-deep shallows. Never vault
    // over an intervening person, ledge, rock or sea wall.
    if(g->sailing) {*x=g->x;*z=g->z;return true;}
    float dx=sinf(g->facing),dz=cosf(g->facing);
    for(int i=1;i<=26;i++) {
        float u=g->x+.11f*i*dx,v=g->z+.11f*i*dz;
        if(!clear(g,u,v) || crosses_bluff(g->x,g->z,(int)u,(int)v))return false;
        char t=tile(u,v);
        if(t=='~' && i>=6) {*x=u;*z=v;return true;}
        // Piers, cave floors and open rock are shores too. Pinkan rails
        // share the pier tile but must be crossed on the board.
        if(t=='=' && rail_bank() && skate_rail(u,v))return false;
        // Route 53's open quays use bridge planks without bridge railings.
        if(t=='|' && field_district==DIST_SUNBURST)continue;
        if(t!='.' && t!=',' && t!=':' && t!='g' && t!='-' && t!='~' &&
           t!='=' && t!='a' && t!='r')return false;
    }
    return false;
}

// Test the whole sweep, including fences, people and both shores. The
// script may ask Orange to step aside from any angle in front of a local.
float field_sidestep(const Game *g,float amount) {
    if(g->sailing)return g->x;
    float end=g->x;
    for(int i=1;i<=20;i++) {
        float x=g->x+amount*(i*.05f);
        char t=tile(x,g->z);
        if(!clear(g,x,g->z) || t=='~' || t==',' || bank_face(t))break;
        end=x;
    }
    return end;
}

// Take a short positioning step before squatting. Test the whole step,
// including a step back if the item is directly under Orange's feet.
static void approach_item(Game *g,const Spot *s) {
    float x=s->x+.5f-g->x,z=s->z+.5f-g->z;
    float distance=sqrtf(x*x+z*z);
    if (distance<.01f) g->dir=g->facing;
    float amount=distance-(s->type==BERRY?1.19f:.63f);
    float a=sinf(g->dir)*amount,b=cosf(g->dir)*amount;
    g->step_x=g->step_z=0;
    for(int i=1;i<=18;i++) {
        float u=a*i/18.f,v=b*i/18.f;
        if (!clear(g,g->x+u,g->z+v) || tile(g->x+u,g->z+v)=='~') break;
        g->step_x=u;g->step_z=v;
    }
    g->reach=-STEP_TO_PICKUP;
    g->gathering=true;
    g->long_idle_mix=0;
    g->sound=SILENT;
}

void field_pickup(Game *g,int i) {
    const Spot *s=field_spot(g,i);
    g->dialog=i;
    g->speed=g->stride=0;
    g->dir=atan2f(spot_x(s)-g->x,spot_z(s)-g->z);
    approach_item(g,s);
}

static void reach_item(Game *g,float dt) {
    float prev=g->reach;
    g->reach+=dt;
    if (prev<0) {
        float step=(fminf(0,g->reach)-prev)/STEP_TO_PICKUP;
        g->x+=g->step_x*step;
        g->z+=g->step_z*step;
    }
    if (prev<GRASP_TIME && g->reach>=GRASP_TIME) {
        g->taken|=UINT64_C(1)<<g->dialog;
        g->found++;
        g->sound=GOT;
    }
    if (g->reach>=1) {
        g->gathering=false;
        if(dig_shell(g->dialog))g->unearthed=(Spot){0};
    }
}

// A story crossing into deep water needs Surf. Keep collision probes
// independent so the player can still inspect and board from the shore.
static bool traversable(const Game *g,float x,float z) {
    return !(g->shore_lock && !g->sailing && tile(x,z)=='~') && clear(g,x,z);
}
static int rail_side(int x,int z) {
    return skate_rail(x+2,z)=='V'?1:-1;
}
int rail_jump_control(const Game *g) {
    // Pick the cardinal stick input with the largest projection across the
    // gap using the same yaw convention as move_local's movement input.
    int side=rail_side(g->x,g->z);
    float right=side*cosf(g->yaw),up=-side*sinf(g->yaw);
    if(fabsf(right)>=fabsf(up))return right>0?RAIL_RIGHT:RAIL_LEFT;
    return up>0?RAIL_UP:RAIL_DOWN;
}
const SkateRail skate_tracks[PINKAN_RAILS]={
    {161,134,10,false,false,{{0,0},{-2,6},{-6,12},{-9,18},{-8,22},{-3,23},
                            {3,21},{7,17},{7,11},{3,5},{0,0}}},
    {158,153,12,true,false,{{0,0},{2,5},{6,11},{9,16},{10,20},{6,22},{0,22},
                            {-5,20},{-9,16},{-9,13},{-6,10},{-2,5},{0,0}}},
    {181,162,4,false,true,{{0,0},{0,8},{0,RAIL_LIP},{0,RAIL_LIP},{0,RAIL_LIP}}},
    {185,158,8,false,true,{{0,0},{3,6},{7,10},{9,11},{7,10},{3,13},
                           {0,RAIL_LIP},{0,RAIL_LIP},{0,RAIL_LIP}}}
};

// The south span follows a shallow crown over open water. The north
// line has opposing takeoff plates, then a turnout to the eastern grove.
// Lift at the turnout must match on both tracks, in both directions.
const SkateRail grove_tracks[GROVE_RAILS]={
    {90,129,20,true,false,{{0,0},{0,2},{1,4},{2,7},{3,11},{4,14},{5,16},{6,18},
        {6,19},{6,20},{5,20},{4,19},{2,18},{0,16},{-2,14},{-3,12},{-3,9},{-2,6},
        {-1,3},{0,1},{0,0}}},
    {149,82,7,false,true,{{0,0},{0,2},{1,5},{2,9},{2,13},{1,16},{0,17},{0,17}}},
    {145,89,16,false,true,{{0,17},{0,17},{-1,16},{-2,14},{-3,13},{-4,12},{-4,11},
        {-3,10},{-2,9},{-1,7},{0,5},{0,4},{0,4},{0,4},{0,5},{0,7},{0,9}}},
    {145,101,9,true,false,{{0,4},{0,4},{0,5},{1,7},{2,8},{2,7},{1,5},{0,3},{0,1},{0,0}}}
};
static const SkateRail *rail_at(int x,int z) {
    bool grove=field_district==DIST_GRAPEFRUITS;
    if(grove && z==89 && x/2==74)return grove_tracks+1;
    if(grove && z==88 && x/2==72)return grove_tracks+2;
    if(grove && z==105 && x/2==72)return grove_tracks+2;
    for(int i=0;i<(grove?GROVE_RAILS:PINKAN_RAILS);i++) {
        const SkateRail *r=(grove?grove_tracks:skate_tracks)+i;
        int a=x-r->x,b=z-r->z;
        if(r->horizontal?((unsigned)a<r->length && (unsigned)(b+1)<2):
                         ((unsigned)b<r->length && (unsigned)(a+1)<2))return r;
    }
    return NULL;
}

// A grind constrains motion across the rail but allows braking, reversing
// and a running start. Recenter over the wheels on the inclines.
static bool grind(Game *g,float dx,float dz,bool jump) {
    char t=on_rail(g);
    if(!t || g->mount.kind!=RIDE_BOARD)return false;
    int mid_x=((int)g->x&~1)+1,mid_z=((int)g->z&~1)+1;
    float step=sqrtf(dx*dx+dz*dz);
    const SkateRail *r=rail_at(g->x,g->z);
    if(!r)return true; // The space between the two lips has no deck.
    bool grove=g->area==GRAPEFRUITS;
    if(grove && mid_x==145 && mid_z==101 && fabsf(dx)>fabsf(dz)) {
        r=grove_tracks+3;
        dx=fmaxf(dx,145-g->x);
    }
    if(t=='V' && (!grove || mid_z==89)) {
        int side=rail_side(mid_x,mid_z);
        if(jump && dx*side>.57f*step && rail_gap(mid_x+side*2,mid_z) &&
           traversable(g,mid_x+side*4,mid_z)) {
            g->hop=1;g->hop_x=mid_x+side*4-g->x;g->hop_z=mid_z-g->z;
            g->dir=side*1.570796f;g->sfx=SFX_JUMP_OVER_LEDGE;
            return true;
        }
        if(grove && mid_x==145) {
            if(dz<0)dz=fmaxf(dz,mid_z-g->z);
        } else if(dz>0)dz=fminf(dz,mid_z-g->z);
    }
    if(grove && mid_x==145 && mid_z==105 && dz>0)dz=fminf(dz,105-g->z);
    bool across=r->horizontal;
    float delta=across?dx:dz;
    float next=(across?g->x:g->z)+delta;
    float s=fminf(r->length,fmaxf(0,next-(across?r->x:r->z)));
    int k=(int)s;
    if(k==r->length)k--;
    float bend=(r->point[k+1].bend-r->point[k].bend)/16.f;
    float center=(across?r->z:r->x)+r->point[k].bend/16.f+(s-k)*bend;
    float old=across?g->z:g->x;
    float lateral=old+fminf(step,fmaxf(-step,center-old));
    float x=across?next:lateral,z=across?lateral:next;
    if(traversable(g,x,z)) {g->x=x;g->z=z;}
    if(fabsf(delta)>.25f*step)
        g->dir=across?copysignf(1.570796f,dx)-bend:(dz>0?0:3.141593f)+bend;
    return true;
}
#include "mountain_walk.inc"
#include "navel_gym_walk.inc"
static void move_local(Game *g,float dx,float dz,bool jump) {
    if(g->area==NAVEL_GYM && navel_gym_move(g,dx,dz))return;
    if(skate_map(g->area) && grind(g,dx,dz,jump))return;
    if (traversable(g,g->x+dx,g->z)) g->x+=dx;
    if (traversable(g,g->x,g->z+dz)) g->z+=dz;
    // Keep the lateral position continuous, even with an analog approach.
    // The same collision test protects the landing and the return paths.
    int x=g->x,z=g->z;
    if (dz>0 && dz>=fabsf(dx) && tile(x,z+1)=='v' && z+1-g->z<=.21f+dz &&
        traversable(g,g->x,z+BANK_WIDTH+1.5f)) {
        g->sfx=SFX_JUMP_OVER_LEDGE;
        g->hop=1; g->hop_x=0; g->hop_z=z+BANK_WIDTH+1.5f-g->z; g->dir=0;
    } else if (dx && fabsf(dx)>=fabsf(dz)) {
        int side=dx>0?1:-1;
        float gap=side>0?x+1-g->x:g->x-x;
        float land=x+.5f+side*(BANK_WIDTH+1);
        if(gap<=.21f+fabsf(dx) && tile(x+side,z)==(side>0?'>':'<') &&
           traversable(g,land,g->z)) {
            g->sfx=SFX_JUMP_OVER_LEDGE;
            g->hop=1; g->hop_x=land-g->x; g->hop_z=0; g->dir=side*1.57079633f;
        }
    }
}

// Packed snow and stairs can both be coded as paths. Look up the
// original quadrant under the shoe before crossing a riser or a gate.
static bool snow_underfoot(int x,int z) {
    if(!snow_belt(field_district,x,z) || solid(tile(x,z)))return false;
    int area=shore_area(field_district,x,z);
    char t=shore_base(area,x,z);
    if(area==NAVEL)return t=='s' || t=='g' || t=='L' || t=='^' || t=='d';
    return area==ROUTE58_EAST && (t=='=' || t=='g' || t=='R');
}

// The walk and run keys in tools/rig.py place the planted ankle forward
// of the hips. Interpolate to the strike within this simulation tick so
// consecutive steps keep their spacing even at low frame rates.
static void stamp(Game *g,float x,float z,float dir,float run,bool left) {
    float side=left?.132f:-.132f;
    float reach=.354f-.032f*run;
    float dx=sinf(dir),dz=cosf(dir);
    x+=reach*dx+side*dz;
    z+=reach*dz-side*dx;
    bool snow=snow_belt(g->district,x,z);
    if(snow) {
        // Reject a toe or heel across a riser or the shore. The inset
        // matches the opaque portion of the tread, with a little margin.
        if(!snow_underfoot(x,z))return;
        for(int i=0;i<4;i++) {
            float u=i&1?.105f:-.105f,v=i&2?.193f:-.193f;
            if(!snow_underfoot(x+u*dz+v*dx,z-u*dx+v*dz))return;
        }
    } else if(tile(x,z)!=':' || tile(x+.18f*dx,z+.18f*dz)!=':' ||
                                 tile(x-.18f*dx,z-.18f*dz)!=':')return;
    g->prints[g->print_count++%PRINT_COUNT]=(Footprint){x,z,g->time,dx,dz,left,snow};
}

// Stage directions store a walk cycle in turns, with contacts at 1/4
// and 3/4. Ignore teleports. Use the moving guest's own heading and
// phase so a cutscene never advances the player's stride.
void guest_snow_step(Game *g,float x,float z,float dir,float phase) {
    float before=g->npc_phase;
    if(phase<before)phase+=1;
    float strike=before<.25f?.25f:before<.75f?.75f:1.25f;
    if(phase<strike || phase-before>.5f)return;
    float dx=x-g->guest_x,dz=z-g->guest_z;
    if(dx*dx+dz*dz>WALK_STEP*WALK_STEP)return;
    float hit=(strike-before)/(phase-before);
    stamp(g,g->guest_x+hit*dx,g->guest_z+hit*dz,dir,0,before<.25f || before>=.75f);
}

void movement_input(Controls *c,int stick_x,int stick_y,int pad_x,int pad_y,bool fast_pad) {
    c->digital=pad_x || pad_y;
    if (c->digital) {
        // The D-pad has no magnitude. Keep its precision walk and the
        // existing optional dash for controllers without an analog stick.
        float k=(fast_pad?1.f:.5f)*(pad_x && pad_y?.70710678f:1.f);
        c->right=k*pad_x; c->up=k*pad_y;
    } else {
        c->right=stick_x/75.f; c->up=stick_y/75.f;
    }
}

float stick_speed(float r) {
    // A small walking band makes it easy to hold a steady pace on a
    // worn stick. Saturate before the rim, including the diagonal gates.
    if (r<=STICK_CENTER)return 0;
    if (r<.48f) return WALK_SPEED*(r-STICK_CENTER)/(.48f-STICK_CENTER);
    if (r<=.56f) return WALK_SPEED;
    float t=fminf(1,(r-.56f)/.36f);
    return WALK_SPEED+(RUN_SPEED-WALK_SPEED)*t*t*(3-2*t);
}

// One complete cycle is two steps. Always wrap the phase before sampling
// the bounded motion clip, including on the two small Fly landings.
Footfall advance_stride(Game *g,float travel,float dt) {
    if(!g->hop)g->speed=dt>0?travel/dt:0;
    float run=fminf(1,fmaxf(0,(g->speed-WALK_SPEED)/(RUN_SPEED-WALK_SPEED)));
    float step_length=WALK_STEP+run*(RUN_STEP-WALK_STEP);
    float advance=travel*(3.14159265f/step_length);
    float before=g->phase;
    g->phase=fmodf(before+advance,6.2831853f);
    // Heel strike is at frame 6/24 of a walk and 10/24 of a run.
    float strike=1.5707963f+run*1.0471976f;
    float since=fmodf(before-strike+3.14159265f,3.14159265f);
    float hit=advance>0 && since+advance>=3.14159265f?(3.14159265f-since)/advance:-1;
    return (Footfall){run,hit,before<strike || before>=strike+3.14159265f};
}

static bool spin_step(Game *g,Controls c,float radius,float dt) {
    const float tau=6.28318531f,rate=tau/.30f;
    Spin *s=&g->spin;
    if (g->hop || g->sailing || navel_gym_clinging(g) || g->mount.kind==RIDE_BOARD || c.digital || c.action) {
        *s=(Spin){0};
        return false;
    }
    bool extended=radius>.62f;
    float delta=0;
    if (extended) {
        float angle=atan2f(c.right,-c.up);
        if (s->tracking) {
            delta=angle-s->stick;
            if (delta>tau*.5f) delta-=tau;
            if (delta<-tau*.5f) delta+=tau;
        }
        s->stick=angle;
    }
    s->tracking=extended;
    if (!s->direction) {
        // Require two seconds of continuous circling at the rim. Count
        // controller motion only, so orbiting the camera cannot arm a spin.
        // A short dwell at an octagon corner is fine, a held tilt is not.
        if (!extended || fabsf(delta)>1.86f) {
            s->window=s->arc=s->pause=0;
            return false;
        }
        if (fabsf(delta)<dt*1.2f) {
            s->pause+=dt;
            if (s->pause>.14f) s->arc=s->window=0;
            return false;
        }
        if (delta*s->arc<0 && fabsf(delta)>.09f) s->arc=s->window=0;
        if (s->arc) s->window+=s->pause;
        s->window+=dt;
        s->pause=0;
        s->arc+=delta;
        // Don't bank slow, meandering turns toward a later spin.
        if (s->window>=1 && fabsf(s->arc)<tau*s->window-.25f) {
            s->window=s->arc=0;
            return false;
        }
        if (s->window+.0001f<SPIN_WINDUP_SECONDS || fabsf(s->arc)<2*tau) return false;
        s->direction=copysignf(1,s->arc);
        s->time=s->pause=0;
    }

    if (s->stop>0 && radius>STICK_CENTER) {
        *s=(Spin){0};
        return false;
    }
    s->time+=dt;
    if (!s->stop) {
        if (radius<=STICK_CENTER) {
            // Continue in the same direction, easing to a stop facing
            // the current camera. Its bearing is never changed for a pose.
            float remaining=fmodf((g->yaw-g->facing)*s->direction,tau);
            if (remaining<0) remaining+=tau;
            if (remaining<1.4f) remaining+=tau;
            s->end_angle=remaining*s->direction;
            s->brake=2*remaining/rate;
        } else {
            g->facing=fmodf(g->facing+dt*rate*s->direction,tau);
        }
    }
    if (s->brake>0) {
        s->stop+=dt;
        float k=fmaxf(0,1-s->stop/s->brake);
        g->facing=g->yaw-s->end_angle*k*k;
        if (s->stop>=s->brake+SPIN_POSE_SECONDS) *s=(Spin){0};
    }
    g->dir=g->facing;
    g->speed=g->still_time=g->long_idle_mix=0;
    g->nearby=-1;
    return true;
}

// The rider, mount, board and its passengers pivot together about
// their normal points of contact. Ease both ends onto the flat pools.
float surf_pitch(const Game *g) {
    float flat=-.03f*g->ride;
    if(!g->climb || !g->sailing)return flat;
    float k=4*g->climb*(1-g->climb);
    bool seat=g->mount.kind==RIDE_SURF && g->mount.rig==MOUNT_BACK;
    float slope=seat && !g->mount.tow?.49f:.652f;
    if(g->area==MILLSWEET)slope=seat && !g->mount.tow?.88f:.97f;
    return flat+((fabsf(g->dir)>2.f?-slope:slope)-flat)*k*k;
}

// The scene owns the active terrain bank. Host map tools can still run
// without loading it, and the steel rails supply their own elevation.
static float (*board_surface)(float,float);
void board_set_surface(float (*height)(float,float)) {
    board_surface=height;
}
static float board_height(float x,float z) {
    float y=board_surface?board_surface(x,z):0;
    return rail_bank() && skate_rail(x,z)?y+skate_lift(x,z):y;
}

// Accumulate only the descent actually travelled. Limit sharp changes in
// height at tile seams and bleed the extra speed away on level ground.
static void coast_board(Mount *m,float drop,float travel,float dt) {
    if(travel<=.0001f) {m->velocity=0;return;}
    float dh=fmaxf(-.55f*travel,fminf(.55f*travel,drop));
    float gain=(m->velocity+dh*.36f)/(1+dt*1.84f);
    m->velocity=fminf(.31f,fmaxf(-.078f,gain));
}
#include "rail_course.inc"

float skate_lift(float x,float z) {
    const SkateRail *r=rail_at(x,z);
    if(!r)return rail_gap(x,z)?RAIL_LIP/16.f:0;
    float s=fminf(r->length,fmaxf(0,r->horizontal?x-r->x:z-r->z));
    if(s==r->length)return r->point[r->length].lift/16.f;
    int k=(int)s;
    return (r->point[k].lift+(s-k)*(r->point[k+1].lift-r->point[k].lift))/16.f;
}
// A 50-50 runs along both trucks. Pop into a boardslide on the
// downhills and come back in line before a takeoff or the end stop.
static void slide_stance(Game *g,float dt) {
    Mount *m=&g->mount;
    if(g->hop || !on_rail(g)) {m->slide=0;return;}
    bool down=false;
    float turn=dt*4.5f;
    if(riding_circuit(g)) {
        const RailCircuit *c=pinkan_circuit();
        float left=c->nodes[c->count-1].at-m->circuit;
        down=m->pitch>.035f && left>4.9f;
        turn=dt*3.25f;
    } else {
        const SkateRail *r=rail_at(g->x,g->z);
        if(r) {
            float at=r->horizontal?g->x-r->x:g->z-r->z;
            bool reverse=(r->horizontal?sinf(g->dir):cosf(g->dir))<0;
            float left=reverse?at:r->length-at;
            // Keep the two short transfer rails straight at the gap.
            down=left>2.9f && left<r->length*.55f && (!r->gap || reverse);
        }
    }
    m->slide=down?fminf(1,m->slide+turn):fmaxf(0,m->slide-turn);
}
BoardTilt board_tilt(const Game *g) {
    if(g->mount.kind>=RIDE_SURF) {
        float roll=(g->mount.kind==RIDE_FLY?-.43f:-.20f)*g->bank;
        float pitch=g->mount.pitch;
        if(g->mount.kind==RIDE_SURF)pitch=surf_pitch(g);
        return (BoardTilt){cosf(roll),sinf(roll),cosf(pitch),sinf(pitch)};
    }
    float roll=-.18f*g->bank+.025f*sinf(g->time*2.38f);
    float pitch=g->climb && g->sailing?surf_pitch(g):-.042f*g->ride+.019f*sinf(g->time*4.76f);
    if(g->mount.kind==RIDE_BOARD && on_rail(g)) {
        if(riding_circuit(g)) {
            roll=-.39f*g->bank;
            pitch=g->mount.pitch;
        } else if(!g->hop) {
            float x=.51f*sinf(g->facing),z=.51f*cosf(g->facing);
            pitch=skate_lift(g->x-x,g->z-z)-skate_lift(g->x+x,g->z+z);
        }
        if(g->hop)pitch-=1.06f*(g->hop-.5f)*4*g->hop*(1-g->hop);
        float slide=board_slide(g);
        if(slide>0) {
            // Express the same rail normal in the pivoting deck's frame.
            float a=slide*1.5707963f,c=cosf(a),s=sinf(a);
            float x=-sinf(roll),y=cosf(pitch)*cosf(roll),z=sinf(pitch)*cosf(roll);
            float along=x*s+z*c,across=z*s-x*c;
            float cr=sqrtf(y*y+along*along);
            return (BoardTilt){cr,across,y/cr,along/cr};
        }
    }
    return (BoardTilt){cosf(roll),sinf(roll),cosf(pitch),sinf(pitch)};
}

void update(Game *g, Controls c, float dt) {
    g->sound=SILENT;
    g->sfx=SFX_NONE;
    if (!g->map) {
        g->time+=dt;
        if(g->dialog<0)g->trainer_time+=dt;
        if(g->shell_time>0)g->shell_time=fmaxf(0,g->shell_time-dt);
        g->wave_time=fmaxf(0,g->wave_time-dt);
        g->pickup_time=fmaxf(0,g->pickup_time-dt);
        bool talking=g->dialog>=0 && (spots[g->dialog].type==LOCAL || g->direction);
        if(g->direction) {
            if(talking)g->shot_time+=dt;
            else if(!g->conversation) {
                if(g->direction==CUT_EAST)g->subject=0;
                g->direction=CUT_FREE;
            }
        }
        g->conversation=fmaxf(0,fminf(1,g->conversation+dt*(talking?2.5f:-3.4f)));
        if(g->dialog>=0) {
            g->still_time=0;
            if(g->idle_variant==COLD_IDLE)g->long_idle_mix=0;
        }
        float target=g->dialog>=0?(g->gathering && c.zoom<0?CLOSE_DISTANCE:5.9f):c.zoom<0?CLOSE_DISTANCE:
                     c.zoom>0?HIGH_DISTANCE:DEFAULT_DISTANCE+fmaxf(0,g->speed-4)*.31f;
        g->distance+=(target-g->distance)*fminf(1,dt*7.5f);
        float d=g->dir-g->facing;
        float turn=atan2f(sinf(d),cosf(d));
        if(g->sailing || g->mount.kind==RIDE_BOARD) {
            float speed=fminf(1,g->speed/(RUN_SPEED*1.22f));
            g->ride+=(speed-g->ride)*fminf(1,dt*6);
            float lean=fminf(1,fmaxf(-1,turn*1.25f))*g->ride;
            g->bank+=(lean-g->bank)*fminf(1,dt*7);
        } else g->bank=g->ride=0;
        g->facing+=turn*fminf(1,dt*(g->sailing?10:16));
        float stride=g->dialog<0?fminf(1,g->speed/1.24f):0;
        g->stride+=(stride-g->stride)*fminf(1,dt*12);
    }
    if (g->clock.editing) {
        if (c.action || c.cancel || c.start) {
            weather_select(g,0); // The live RTC may have just crossed dawn.
            island_finish(&g->clock,c.action);
            weather_rules(g,false);
            if(c.action)g->weather.choice=g->weather.preview;
            if(!field_starfall(g)) {g->drop.item=0;g->drop.time=0;}
            g->map=c.cancel;
            g->sfx=SFX_READ_TEXT_2;
        } else if (c.reset) {
            g->clock.preview=-1;
            g->clock.held=0;
            g->sound=PING;
        } else {
            island_adjust(&g->clock,c.phase_step,c.hour_step,c.minute_step,dt);
            if (c.phase_step || c.hour_step) g->sound=PING;
        }
        if(g->clock.editing)weather_select(g,c.team-c.bag);
        weather_step(g,dt);
        return;
    }
    weather_rules(g,false);
    if(!g->map && g->dialog<0)weather_step(g,dt);
    if (g->dialog>=0) {
        if (g->gathering) {reach_item(g,dt);return;}
        if (c.action || c.cancel || c.start) { g->dialog=-1; nearby(g); g->sfx=SFX_READ_TEXT_2; }
        return;
    }
    if (g->map) {
        if (c.start || c.cancel) g->map=false;
        else if (c.action) { field_arrive(g,g->selection); g->map=false; g->sound=OPEN; }
        else if (c.edit_time) {
            island_edit(&g->clock);
            g->weather.preview=g->weather.choice;
            g->map=false;
            g->speed=0;
            g->sound=PING;
        }
        else if (c.toggle_music) {
            // On the board, offer the GBC area-music option before muting.
            if(g->mount.kind==RIDE_BOARD) {
                if(g->mute_music)g->mute_music=g->area_on_board=false;
                else if(g->area_on_board)g->mute_music=true;
                else g->area_on_board=true;
            } else g->mute_music=!g->mute_music;
            g->sound=PING;
        }
        else if(c.phase_step) {
            // The travel list follows the story. Sunburst shares a chart with
            // Routes 53 and 54, even though Mandarin comes between them.
            int dir=c.phase_step>0 ? 1 : -1;
            int side=(shores[g->selection].district+DISTRICTS+dir)%DISTRICTS;
            int i=g->selection;
            for(int n=0;n<AREAS;n++) {
                i=(i+AREAS+dir)%AREAS;
                if(shores[i].district==side) {g->selection=i;break;}
            }
            g->sound=PING;
        }
        else if (c.next || c.prev) {
            g->selection=(g->selection+AREAS+c.next-c.prev)%AREAS;
            g->sound=PING;
        }
        return;
    }
    if (c.start) { g->spin=(Spin){0}; g->selection=g->area; g->map=true; g->sound=OPEN; return; }
    if (g->title_time>0) g->title_time=fmaxf(0,g->title_time-dt);
    // Start at the edge of the bamboo, then ease up into a north-up view.
    // Movement follows the actual orbit during the turn. The lens blend
    // leaves hand-set pitch intact and never locks the map in the Thicket.
    bool grove=g->area==MIKAN && !g->sailing && bamboo_walk(g->x,g->z);
    bool bend=grove && g->x>=CANE_NORTH_X-14 && g->z<CANE_NORTH_Z+4;
    float prior=g->grove;
    // The first frame after a district load may account for several
    // simulation ticks. Do not spend the whole turn on that one frame.
    float orbit_dt=bend && prior<.15f?fminf(dt,.05f):dt;
    if(!bamboo_link(g->area))g->grove=0;
    else g->grove=fminf(1,fmaxf(0,g->grove+orbit_dt*(grove?1.85f:-1.65f)));
    bool on_ice=ice_moving(g) || (!g->hop && navel_ice(g));
    ice_view(g,dt,on_ice);
    if(grove) {
        if(g->mount.kind==RIDE_BOARD)g->mount=(Mount){0};
        if(g->grove==1)g->yaw=0;
        else if(bend) {
            // Follow the same smoothstep as the rising lens. Its
            // remaining fraction is (1-t)^2*(1+2t), so a partial turn
            // can resume from any free-camera bearing at the crossing.
            float left=(1-g->grove)/(1-prior);
            float keep=left*left*(1+2*g->grove)/(1+2*prior);
            g->yaw=atan2f(sinf(g->yaw),cosf(g->yaw))*keep;
        }
        else g->yaw=atan2f(sinf(g->yaw),cosf(g->yaw))*fmaxf(0,1-dt*8);
    } else if(!on_ice) {
        g->yaw+=c.orbit*dt*1.8f;
        g->tilt=fmaxf(.085f,fminf(1.19f,g->tilt+c.tilt*dt));
        if(c.reset){g->yaw=0;g->tilt=DEFAULT_PITCH;}
    }
    float len=sqrtf(c.up*c.up+c.right*c.right);
    if(riding_circuit(g) || (c.action && circuit_entry(g))) {
        run_circuit(g,c,dt);
        slide_stance(g,dt);
        return;
    }
    if(g->strength.moving || g->strength.brace)slide_stone(g,dt);
    if(ice_moving(g)) {glide(g,dt);return;}
    if(on_ice && len>STICK_CENTER) {ice_push(g,c,dt);return;}
    if (spin_step(g,c,len,dt)) return;
    if (g->hop>0) {
        float step=fminf(g->hop,dt/(rail_transfer(g)?.6f:HOP_SECONDS));
        g->x+=g->hop_x*step; g->z+=g->hop_z*step;
        g->hop-=step;
        if (!g->hop) {
            char t=on_rail(g)?'=':ground_at(g->x,g->z);
            g->sound=t==',' || t=='~'?SPLASH:t=='g'?RUSTLE:STEP;
            if (g->sound==SPLASH)
                g->wake[g->wake_count++%WAKE_COUNT]=(Wake){g->x,g->z,g->time,g->dir,t=='~'};
            g->phase=1.5707963f+g->gait*1.0471976f;
        }
    } else {
        float sx=g->x,sz=g->z;
        if (len>STICK_CENTER) {
            float co=cosf(g->yaw),si=sinf(g->yaw);
            float x=(c.right*co-c.up*si)/len,z=(-c.up*co-c.right*si)/len;
            float speed=stick_speed(len);
            if (tile(sx,sz)=='g') speed*=.89f;
            if (g->sailing) {
                // Keep precise docking speed at the shallow end of the
                // stick. Species Speed affects only the cruising range.
                if(g->mount.kind==RIDE_SURF)
                    speed+=(g->mount.pace-1)*RUN_SPEED*fmaxf(0,(speed-WALK_SPEED)/(RUN_SPEED-WALK_SPEED));
                else speed*=1.22f;
            }
            else if(g->mount.kind==RIDE_BOARD) {
                if(x*sinf(g->dir)+z*cosf(g->dir)<0)g->mount.velocity=0;
                speed*=1.52f*(1+g->mount.velocity);
            }
            g->dir=atan2f(x,z);
            if(g->strength.ready)push_stone(g,x,z);
        int steps=1+(int)(speed*dt/.12f);
            float u=x*speed*dt/steps,v=z*speed*dt/steps;
            for (int i=0;i<steps && !g->hop;i++) {
                float px=g->x,pz=g->z;
                if (shore_edge(g,u,v)) {
                    // Carry the frame origin into the destination's coordinates.
                    // Count this step, but exclude the map offset and landing inset
                    // from speed, camera follow, stride and wake spacing.
                    sx=g->x-((px-sx)+u);
                    sz=g->z-((pz-sz)+v);
                } else if(g->district==DIST_MT_NAVEL) {
                    ice_approach(g,u,v);
                    if(ice_moving(g))break;
                } else move_local(g,u,v,c.fast);
            }
        }
        float dx=g->x-sx,dz=g->z-sz;
        float travel=sqrtf(dx*dx+dz*dz);
        if(g->mount.kind==RIDE_BOARD) {
            if(g->hop || g->crossing || !travel)g->mount.velocity=0;
            else coast_board(&g->mount,board_height(sx,sz)-board_height(g->x,g->z),travel,dt);
        }
        Footfall foot=advance_stride(g,travel,dt);
        bool contact=foot.hit>=0;
        if (g->sailing || g->mount.kind==RIDE_BOARD) {
            g->step_timer-=travel;
            contact=g->step_timer<=0;
            if (contact) g->step_timer+=1.37f;
        } else g->step_timer=0;
        if (travel>0 && contact && !g->hop) {
            char t=on_rail(g)?'=':ground_at(g->x,g->z);
            g->sound=t=='~' || t==',' ? SPLASH : t=='g'?RUSTLE:STEP;
            if (g->sound==SPLASH) {
                // Keep the last few contacts in world space. A quick turn
                // should leave the previous trail where the board passed.
                bool board=t=='~' || (g->sailing && g->mount.kind==RIDE_SURF);
                float side=board?0:(g->phase<3.14159265f?.143f:-.143f);
                float x=g->x+side*cosf(g->dir),z=g->z-side*sinf(g->dir);
                g->wake[g->wake_count++%WAKE_COUNT]=(Wake){x,z,g->time,g->dir,board};
            } else if (!g->sailing && g->mount.kind==RIDE_NONE &&
                       (t==':' || g->district==DIST_NAVEL)) {
                stamp(g,sx+foot.hit*dx,sz+foot.hit*dz,g->facing,foot.run,foot.left);
            }
        }
    }
    // Shallow bars break up open water. Carry an existing ride across
    // them, but let a swimmer step off by stopping in the shallows.
    if(g->mount.kind==RIDE_BOARD)slide_stance(g,dt);
    char under=tile(g->x,g->z);
    bool skim=g->sailing && g->mount.kind==RIDE_SURF && under==',';
    g->mount.shallows=skim && g->speed<.16f?g->mount.shallows+dt:0;
    g->sailing=!g->hop && (under=='~' || (skim && g->mount.shallows<.24f));
    if(g->speed>.12f || g->hop>0 || g->sailing || c.action) g->still_time=0;
    else g->still_time+=dt;
    // The temperature-specific gesture fits in the quiet space before
    // each ordinary idle and leaves the hair / hip / wrist cycle intact.
    bool gesture=g->still_time>8 && fmodf(g->still_time-8,16)<5;
    float cold=navel_cold(g->area) && g->still_time>3.2f &&
        g->mount.kind==RIDE_NONE && !g->direction && !g->assist.kind &&
        !g->fishing.rod && !g->climb && !g->spin.direction && !g->cable &&
        !g->portal && g->dialog<0?fmodf(g->still_time-3.2f,16):-1;
    if(cold>=0 && cold<COLD_SECONDS) {
        g->idle_variant=COLD_IDLE;
        g->long_idle=cold/COLD_SECONDS;
        gesture=true;
    } else if(gesture) {
        // Advance only when a new gesture starts. The next one survives
        // walking or travel, and the current one can finish blending out.
        if(!g->long_idle_mix) {
            g->idle_variant=g->next_idle;
            g->next_idle=(g->next_idle+1)%IDLE_VARIANTS;
        }
        g->long_idle=fmodf(g->still_time-8,16)*.2f;
    }
    g->long_idle_mix=fminf(1,fmaxf(0,g->long_idle_mix+(gesture?5.f:-9.f)*dt));
    float gait=fminf(1,fmaxf(0,(g->speed-WALK_SPEED)/(RUN_SPEED-WALK_SPEED)));
    g->gait+=(gait-g->gait)*fminf(1,dt*9);
    int area=area_at(g->x,g->z);
    if(area<0) {g->nearby=-1;return;}
    if (g->area!=area) {
        g->area=area; field_visit(&g->visited,area); g->title_time=LOCATION_SECONDS;
        g->trainer_time=0;
        weather_rules(g,true);
    }
    if (g->hop>0 || ice_moving(g)) {g->nearby=-1;return;}
    int previous=g->nearby;
    nearby(g);
    // The script checks the party before digging. A simultaneous step and
    // A press must never bypass that check by entering range on this tick.
    if (g->nearby<0 || !c.action || dig_required(g,g->nearby)) return;
    // With an active party, the HM01 check already ran before movement.
    // A new target must wait for that check, even in the test modes.
    // The standalone field has no party or script to handle this input.
    if(spots[g->nearby].type==TREE &&
       (g->shore_lock || (g->roaming && previous!=g->nearby)))return;
    // On the eastern routes only the HM05 confirmation removes a whirlpool.
    // Pressing A on the same frame as entering range must wait for the script.
    if(g->district>=DIST_FUKUHARA && spots[g->nearby].type==WHIRLPOOL)return;
    // Moving contacts are consumed only by the encounter script, including
    // on a frame where the nearest target changes with the button press.
    if(spots[g->nearby].type==DEPTH)return;
    g->title_time=0; // A message dismisses the arrival title.
    int i=g->dialog=g->nearby;
    const Spot *s=field_spot(g,i);
    g->dir=atan2f(spot_x(s)-g->x,spot_z(s)-g->z);
    g->speed=0;
    if(s->type==LOCAL) {
        g->wave_time=1.84f;
        // Pick the nearer of the two three-quarter views. Leave the
        // player's bearing intact for the return to field controls.
        g->talk_x=(s->x+.5f-g->x)*.5f;
        g->talk_z=(s->z+.5f-g->z)*.5f;
        float angle=atan2f(-g->talk_x,-g->talk_z)-g->yaw;
        angle=atan2f(sinf(angle),cosf(angle));
        g->talk_turn=angle-copysignf(1.276f,angle);
    }
    if (s->type<SHELL || s->type>WHIRLPOOL) g->sfx=SFX_READ_TEXT_2;
    if(s->type==TREE)field_clear_tree(g,i);
    else if (s->type>=SHELL && s->type<=WHIRLPOOL) {
        if (s->type<=DIG && !g->sailing) {
            approach_item(g,s);
            return;
        }
        g->taken|=UINT64_C(1)<<i;
        if (s->type==WHIRLPOOL) obstacle(s,false);
        else ++g->found;
        g->effect=i;
        g->pickup_time=1.12f;
        g->sound=s->type==WHIRLPOOL?SPLASH:GOT;
    }
}
