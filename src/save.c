#include "save.h"
#include "challengers.h"
#include <stdlib.h>
#include <string.h>

// Version 1. Only byte arrays cross the cartridge boundary. The four
// IslandWalker databases below keep their original byte order and indices.
// N64 fields use big-endian integers and IEEE-754 single precision.
typedef struct {
    uint8_t x[4],z[4],dir[4],sit[4],role;
} SavedActor;
typedef struct {
    uint8_t name[8],trainer[2],starter[2],doll[2],seed[4],played[4];
    // Byte 24 is reserved so every subsequent field keeps its cartridge offset.
    uint8_t female,quick,reserved24,mom,cross,dex,mission,prima,share,partner;
    uint8_t lure,repel,chain,steps[4],care_steps,poison,happiness;
    uint8_t unclaimed_count,unclaimed[PARTY_CAPACITY*2][2];
    uint8_t money[4],savings[4],coins[2],saving,fruit;
    uint8_t area,room,downstairs,wingull,selecting,door_lock,dragon;
    uint8_t x[4],z[4],dir[4],facing[4],yaw[4],tilt[4],distance[4];
    uint8_t travel,muted,shadows,found,taken[8];
    SavedActor hero,host,helper;
    uint8_t weekday,time[4],rtc[8];
    uint8_t active_box,seen[DEX_BYTES],owned[DEX_BYTES];
    uint8_t party[PARTY_DATA_SIZE],indices[PARTY_INDEX_SIZE];
    uint8_t bag[BAG_DATA_SIZE],discs[BAG_TM_SIZE],shells[BAG_SHELL_SIZE];
    uint8_t boxes[BOX_METADATA_SIZE];
} Record;

// Version 2 appends a fixed 68 bytes in previously erased space. The
// active district uses Record.taken. Each stored[] entry is the snapshot
// from its last exit, which can differ even for the active district.
enum {
    PINKAN_DISTRICTS=10, PINKAN_AREAS=27, PINKAN_ROOMS=54, PINKAN_FLAGS=(1u<<17)-1,
    ISLAND_DISTRICTS=20, ISLAND_AREAS=51, ISLAND_ROOMS=69
};
typedef struct {
    uint8_t flags[4], wins[4], cave_block[2], held_block[2];
    uint8_t marill, center, last_heal, best, gifts, district, visited[2];
    uint8_t stored[PINKAN_DISTRICTS][8];
    // Byte 4266 starts the v3 appendage inside stored[6]. The original
    // six snapshots and their field IDs never move.
    uint8_t visited_hi[2],wins_hi[4],curio[2],wave_best[2],east[4],pinkan_block[2];
    NorthStory north;
    StoneShift stones[CAVE_STONES];
    // v4 only. Never insert new district slots into the old snapshots.
    uint8_t outer[ISLAND_DISTRICTS-PINKAN_DISTRICTS][8];
    // Only one map is resident. Reuse the v4 gym byte for Dig's return
    // warp in caves. Earlier v4 saves left it zero outside the gym.
    uint8_t visits[4],trainers[4],dive_items,local;
} SavedIslands;

// Optional v5 suffix. The earlier save layouts and fixed FlashRAM
// addresses stay intact. No cursor, active screen or controller state.
typedef struct {
    uint8_t item[2], options, berries[BAG_LOG_BYTES];
} SavedMenu;
// Version 8 uses an independent run of bytes after the original commit.
// Counts identify a valid save made by a larger game. Such a save must
// never be mistaken for a damaged slot that this game may overwrite.
typedef struct {
    uint8_t areas,districts,rooms,found_hi,trainers[2],dig[2];
    uint8_t visits[VISIT_WORDS-1][8],stored[FIELD_DISTRICT_LIMIT-ISLAND_DISTRICTS][8];
    uint8_t wins[56];
} SavedWorld;
enum { MENU_SET=4, MENU_QUIET=8, MENU_OAK=16, MENU_FLAGS=31 };
enum {
    MIKAN_FORMAT=2, MIKAN_AREAS=13, MIKAN_ROOMS=35, MIKAN_DISTRICTS=6,
    MIKAN_TRAINERS=25, MIKAN_BYTES=sizeof(Record)+offsetof(SavedIslands,stored[MIKAN_DISTRICTS]),
    PINKAN_FORMAT=3, PINKAN_BYTES=sizeof(Record)+offsetof(SavedIslands,outer),
    ISLAND_FORMAT=4, ISLAND_BYTES=sizeof(Record)+sizeof(SavedIslands),
    MENU_FORMAT=5, MENU_BYTES=ISLAND_BYTES+sizeof(SavedMenu),
    OPTIONS_FORMAT=6, OPTIONS_BYTES=MENU_BYTES+2,
    WARDROBE_FORMAT=7, CLOTHES_END=OPTIONS_BYTES+WARDROBE_BYTES,
    WORLD_FORMAT=8, WORLD_BYTES=CLOTHES_END+sizeof(SavedWorld)
};
static const uint16_t body_length[]={
    [SAVE_FORMAT]=sizeof(Record), [MIKAN_FORMAT]=MIKAN_BYTES,
    [PINKAN_FORMAT]=PINKAN_BYTES, [ISLAND_FORMAT]=ISLAND_BYTES,
    [MENU_FORMAT]=MENU_BYTES, [OPTIONS_FORMAT]=OPTIONS_BYTES,
    [WARDROBE_FORMAT]=CLOTHES_END, [WORLD_FORMAT]=WORLD_BYTES
};
// Zero is the exact behaviour of a v5 cartridge. The upper seven bits
// hold a frame index, with all unknown indices reserved for future use.
enum {
    OPT_AUTORUN_BIT=1, OPT_RENEW_BIT=2, OPT_SKIPNAME_BIT=4, OPT_CAP_BIT=8,
    OPT_INVERSE_BIT=16, OPT_SKIPFX_BIT=32, OPT_BATTLE_BIT=64, OPT_TEXT_BIT=128,
    OPT_ALERT_BIT=256, OPT_FRAME_SHIFT=9
};

typedef struct {
    uint8_t magic[8],version[2],length[2],generation[4],db_bytes[2],crc[4];
    uint8_t reserved[SAVE_PAGE-22];
} Commit;
typedef struct {
    Record data;
    SavedIslands islands;
    SavedMenu menu;
    uint8_t settings[2];
    uint8_t wardrobe[WARDROBE_BYTES];
    uint8_t padding[SAVE_COMMIT-CLOTHES_END];
    Commit end;
    SavedWorld world;
    uint8_t spare[SAVE_SECTOR-SAVE_WORLD-sizeof(SavedWorld)];
    uint8_t db[BOX_DATABASE_SIZE],tail[2*SAVE_SECTOR-BOX_DATABASE_SIZE];
} SaveImage;
typedef struct {
    Party party;
    Bag bag;
    Boxes boxes;
    FieldDex book;
    Wardrobe wardrobe;
} Decoded;
_Static_assert(sizeof(float)==4 && sizeof(SaveImage)==3*SAVE_SECTOR,"FlashRAM layout");
_Static_assert(sizeof(Commit)==SAVE_PAGE && offsetof(SaveImage,end)==SAVE_COMMIT,"Commit page");
_Static_assert(sizeof(SaveImage)<=SAVE_BANK && sizeof(Record)<SAVE_COMMIT,"FlashRAM capacity");
_Static_assert(BD_NUM_POKEMON==552 && BOX_DATABASE_SIZE==32656 && PARTY_CAPACITY==6,"Review save migration");
_Static_assert(sizeof(Record)==4198,"Update version before changing save fields");
_Static_assert(SAVE_FORMAT==1 && MIKAN_BYTES==4266 &&
               sizeof(StoneShift)==2 && PINKAN_BYTES==4414 && ISLAND_BYTES==4504 &&
               offsetof(SaveImage,islands)==4198 && MENU_BYTES==4518 &&
               offsetof(SaveImage,settings)==4518 && OPTIONS_BYTES==4520 &&
               offsetof(SaveImage,wardrobe)==4520 && CLOTHES_END==4524 && (int)CLOTHES_END<=SAVE_COMMIT,"Island save layout");
_Static_assert((int)DISTRICTS>=ISLAND_DISTRICTS && (int)AREAS>=ISLAND_AREAS &&
               (int)ROOM_COUNT>=ISLAND_ROOMS && ROOM_COUNT<=255,"Append new world IDs");
_Static_assert(sizeof(SavedWorld)==952 && offsetof(SaveImage,world)==SAVE_WORLD &&
               offsetof(SaveImage,db)==SAVE_SECTOR && WORLD_BYTES==5476 &&
               sizeof(((SavedWorld*)0)->wins)==sizeof(((Islands*)0)->wins_extra),"World save layout");
static const uint8_t signature[8]={'I','W','6','4','S','A','V','E'};

unsigned save_payload_bytes(void) {return WORLD_BYTES+sizeof(Commit)+BOX_DATABASE_SIZE;}

static void put16(uint8_t *d,uint16_t n) {d[0]=n>>8;d[1]=n;}
static uint16_t u16(const uint8_t *d) {return (d[0]<<8)|d[1];}
static void put32(uint8_t *d,uint32_t n) {put16(d,n>>16);put16(d+2,n);}
static uint32_t u32(const uint8_t *d) {return ((uint32_t)u16(d)<<16)|u16(d+2);}
static void put64(uint8_t *d,uint64_t n) {put32(d,n>>32);put32(d+4,n);}
static uint64_t u64(const uint8_t *d) {return ((uint64_t)u32(d)<<32)|u32(d+4);}
static void putf(uint8_t *d,float x) {uint32_t n;memcpy(&n,&x,4);put32(d,n);}
static float real(const uint8_t *d) {float x;uint32_t n=u32(d);memcpy(&x,&n,4);return x;}
static bool between(const uint8_t *d,float lo,float hi) {
    // Keep hostile NaN/Inf bits away from float-to-tile casts even with
    // the N64 compiler's finite-math optimization.
    if((u32(d)&0x7f800000u)==0x7f800000u)return false;
    float f=real(d);
    return f>=lo && f<=hi;
}

static uint32_t checksum(uint32_t v,const void *data,unsigned length) {
    // Reflected CRC-32, four bits at a time to keep the table small.
    static const uint32_t table[]={
        0,0x1db71064,0x3b6e20c8,0x26d930ac,0x76dc4190,0x6b6b51f4,0x4db26158,0x5005713c,
        0xedb88320,0xf00f9344,0xd6d6a3e8,0xcb61b38c,0x9b64c2b0,0x86d3d2d4,0xa00ae278,0xbdbdf21c
    };
    const uint8_t *p=data;
    while(length--) {
        v^=*p++;
        v=(v>>4)^table[v&15];
        v=(v>>4)^table[v&15];
    }
    return v;
}
uint32_t save_crc32(const void *data,unsigned length) {
    return ~checksum(UINT32_MAX,data,length);
}

const uint8_t save_link_magic[8]={'I','W','6','4','L','I','N','K'};

SaveResult save_link_state(const SaveDevice *dev) {
    uint8_t marker[SAVE_PAGE] __attribute__((aligned(16)));
    if(!dev || !dev->read || !dev->read(marker,SAVE_LINK_LOCK,sizeof(marker)))return SAVE_UNAVAILABLE;
    return !memcmp(marker+SAVE_PAGE-8,save_link_magic,8)?SAVE_LINK_PENDING:SAVE_EMPTY;
}
static uint32_t image_crc(const SaveImage *im) {
    uint32_t c=checksum(UINT32_MAX,&im->end,offsetof(Commit,crc));
    unsigned length=u16(im->end.length);
    if(length==WORLD_BYTES) {
        c=checksum(c,im,CLOTHES_END);
        c=checksum(c,&im->world,sizeof(im->world));
    } else c=checksum(c,im,length);
    return ~checksum(c,im->db,u16(im->end.db_bytes));
}

static void pack_actor(SavedActor *d,const StoryActor *a) {
    putf(d->x,a->x);putf(d->z,a->z);putf(d->dir,a->dir);
    putf(d->sit,a->sit);d->role=a->role;
}
static bool valid_actor(const SavedActor *p,int room) {
    return p->role<ACT_COUNT && between(p->x,-.5f,indoor_width(room)-.5f)
        && between(p->z,-.5f,indoor_height(room)-.5f)
        && between(p->dir,-1000000,1000000) && between(p->sit,0,1);
}
static StoryActor actor(const SavedActor *p) {
    return (StoryActor){.role=p->role,.x=real(p->x),.z=real(p->z),.dir=real(p->dir),.sit=real(p->sit)};
}
static int origin(const Adventure *a) {
    return a->mode==PLAY_RECORDS?(int)a->records.back:(int)a->mode;
}

bool save_allowed(const Adventure *a,const Game *g) {
    if(!a || !g || a->practice.active || a->practice.field_test || a->transition>0 ||
       a->challenger || a->pond.phase || g->fishing.rod || a->trials.active || a->trials.show_case || a->mart.active ||
       a->story.jump || a->story.hop_height || a->story.script || a->story.talk_line ||
       a->story.wait>0 || g->crossing || on_excursion(g) || g->mount.launch ||
       a->ambush || a->notice || a->views.active || a->pack.screen || g->flight.active || g->gathering ||
       g->hop || g->climb || ice_moving(g) || (origin(a)==PLAY_FIELD && on_rail(g)) || g->dialog>=0 || g->clock.editing || a->story.length ||
       a->story.ask || a->story.line || a->story.chair.state!=SEAT_FREE)return false;
    if(a->mode==PLAY_RECORDS && (a->records.screen!=RECORD_HOME || a->records.action))return false;
    if(origin(a)==PLAY_ROOM && a->story.room==ROOM_HOME_1F && a->story.host.sit<1)return false;
    return origin(a)==PLAY_FIELD || (origin(a)==PLAY_ROOM && (unsigned)a->story.room<ROOM_COUNT);
}

static uint64_t legacy_visits(unsigned area) {
    return area_bit(VALENCIA)|area_bit(area);
}
static bool extended(const Adventure *a,const Game *g) {
    const Islands *m=&a->islands;
    if(m->flags || m->wins || m->cave_block || m->held_block || m->marill ||
       m->center || m->last_heal || m->best || a->island_gifts ||
       g->district || g->visited.word[0]!=legacy_visits(g->area) ||
       (origin(a)==PLAY_ROOM && a->story.room>=ROOM_POKECENTER_2F))return true;
    for(unsigned i=0;i<DISTRICTS;i++)if(g->stored[i])return true;
    return false;
}
// Keep v1/v2 saves byte-compatible until an extension field is needed.
static bool eastern(const Adventure *a,const Game *g) {
    const Islands *m=&a->islands;
    const NorthStory blank={0};
    if((g->visited.word[0]>>MIKAN_AREAS) || (m->wins>>MIKAN_TRAINERS) ||
       m->wave_best || m->curio || m->east || m->pinkan_block ||
       m->center>=MIKAN_ROOMS || m->last_heal>=MIKAN_ROOMS ||
       (origin(a)==PLAY_ROOM && a->story.room>=MIKAN_ROOMS) ||
       memcmp(&a->north,&blank,sizeof(blank)))return true;
    for(int i=MIKAN_DISTRICTS;i<DISTRICTS;i++)if(g->stored[i])return true;
    return false;
}
static bool outer_islands(const Adventure *a,const Game *g) {
    const Islands *m=&a->islands;
    if((g->visited.word[0]>>PINKAN_AREAS) || (m->east&~PINKAN_FLAGS) || m->wins_east || m->dive_items || g->dig_warp ||
       g->district>=PINKAN_DISTRICTS || m->center>=PINKAN_ROOMS || m->last_heal>=PINKAN_ROOMS ||
       (origin(a)==PLAY_ROOM && a->story.room>=PINKAN_ROOMS))return true;
    for(int i=PINKAN_DISTRICTS;i<DISTRICTS;i++)if(g->stored[i])return true;
    return false;
}
static bool needs_world(const Adventure *a,const Game *g) {
    if(g->area>=ISLAND_AREAS || g->district>=ISLAND_DISTRICTS ||
       a->islands.center>=ISLAND_ROOMS || a->islands.last_heal>=ISLAND_ROOMS ||
       (origin(a)==PLAY_ROOM && a->story.room>=ISLAND_ROOMS) ||
       !visits_fit(&g->visited,ISLAND_AREAS) || g->found>255 ||
       (g->dig_warp&255)>=ISLAND_AREAS || (g->dig_warp>>8)>3)return true;
    for(unsigned i=ISLAND_DISTRICTS;i<DISTRICTS;i++)if(g->stored[i])return true;
    for(unsigned i=0;i<sizeof(a->islands.wins_extra);i++)if(a->islands.wins_extra[i])return true;
    return false;
}
static void pack_world(SavedWorld *w,const FieldVisits *visited,const uint64_t *masks,
                       const uint8_t *wins,unsigned areas,unsigned districts,unsigned rooms,
                       unsigned trainers,unsigned found,unsigned dig) {
    *w=(SavedWorld){.areas=areas,.districts=districts,.rooms=rooms,.found_hi=found>>8};
    put16(w->trainers,trainers);
    put16(w->dig,dig);
    for(unsigned i=1;i<VISIT_WORDS;i++)put64(w->visits[i-1],visited->word[i]);
    for(unsigned i=ISLAND_DISTRICTS;i<districts;i++)put64(w->stored[i-ISLAND_DISTRICTS],masks[i]);
    memcpy(w->wins,wins,sizeof(w->wins));
}
static void restore_visits(FieldVisits *set,const SavedWorld *w) {
    for(unsigned i=1;i<VISIT_WORDS;i++)set->word[i]=u64(w->visits[i-1]);
}
static unsigned loaded_finds(const SaveImage *im) {
    unsigned high=u16(im->end.version)==WORLD_FORMAT?im->world.found_hi:0;
    return high*256+im->data.found;
}
static uint16_t loaded_dig(const SaveImage *im) {
    if(u16(im->end.version)==WORLD_FORMAT)return u16(im->world.dig);
    unsigned old=im->islands.local;
    return (old&63)|((old>>6)<<8);
}
static void pack_islands(SavedIslands *x,const Adventure *a,const Game *g,bool east,bool outer,bool world) {
    const Islands *m=&a->islands;
    put32(x->flags,m->flags);put32(x->wins,m->wins);
    put16(x->cave_block,m->cave_block);put16(x->held_block,m->held_block);
    x->marill=m->marill;x->center=m->center;x->last_heal=m->last_heal;
    x->best=m->best;x->gifts=a->island_gifts;
    x->district=g->district;put16(x->visited,g->visited.word[0]);
    for(unsigned i=0;i<(east?(unsigned)PINKAN_DISTRICTS:MIKAN_DISTRICTS);i++)
        put64(x->stored[i],g->stored[i]);
    if(!east)return;
    put16(x->visited_hi,g->visited.word[0]>>16);
    put32(x->wins_hi,m->wins>>32);
    put16(x->curio,m->curio);put16(x->wave_best,m->wave_best);
    put32(x->east,m->east);put16(x->pinkan_block,m->pinkan_block);
    x->north=a->north;
    memcpy(x->stones,g->strength.offset,sizeof(x->stones));
    if(!outer)return;
    for(unsigned i=PINKAN_DISTRICTS;i<ISLAND_DISTRICTS;i++)
        put64(x->outer[i-PINKAN_DISTRICTS],g->stored[i]);
    put32(x->visits,g->visited.word[0]>>32);
    put32(x->trainers,m->wins_east);
    x->dive_items=m->dive_items;
    // v4–7 store a six-bit return area and two-bit door in the same
    // byte as the Navel switches. v8 has a separate two-byte return.
    x->local=g->district==DIST_NAVEL_GYM?g->gym_colors:
             world?0:(g->dig_warp&63)|((g->dig_warp>>8)<<6);
}
static bool valid_block(unsigned n) {
    return !n || (n>=BAG_GRASSY_BLOCK && n<=BAG_CRUNCHYBLOCK);
}
static bool valid_center(unsigned n) {
    return !n || pokemon_center(n);
}
static SaveResult world_limits(const SavedWorld *w) {
    unsigned trainers=u16(w->trainers);
    if(w->areas<ISLAND_AREAS || w->districts<ISLAND_DISTRICTS || w->rooms<ISLAND_ROOMS ||
       trainers<CH_LEGACY_ORDINARY || w->areas>FIELD_AREA_LIMIT ||
       w->districts>FIELD_DISTRICT_LIMIT || trainers>CH_ORDINARY_CAPACITY)return SAVE_DAMAGED;
    if(w->areas>AREAS || w->districts>DISTRICTS || w->rooms>ROOM_COUNT ||
       trainers>CH_ORDINARY)return SAVE_INCOMPATIBLE;
    return SAVE_VALID;
}
static bool world_flags(const SavedWorld *w) {
    unsigned n=u16(w->trainers)-CH_LEGACY_ORDINARY;
    for(unsigned i=n;i<8*sizeof(w->wins);i++)
        if(w->wins[i>>3]&(1u<<(i&7)))return false;
    for(unsigned i=ISLAND_DISTRICTS;i<FIELD_DISTRICT_LIMIT;i++) {
        uint64_t bits=u64(w->stored[i-ISLAND_DISTRICTS]);
        if(bits && (i>=w->districts || (bits&~shore_allowed(i))))return false;
    }
    return true;
}
static bool valid_islands(const SaveImage *im) {
    const Record *r=&im->data;
    const SavedIslands *x=&im->islands;
    unsigned district=shores[r->area].district;
    if(u64(r->taken)&~shore_allowed(district))return false;
    if(u16(im->end.version)==SAVE_FORMAT)
        return district==DIST_VALENCIA && r->room<=ROOM_POKECENTER_2F;
    bool outer=u16(im->end.version)>=ISLAND_FORMAT;
    bool east=u16(im->end.version)>=PINKAN_FORMAT;
    bool world=u16(im->end.version)==WORLD_FORMAT;
    FieldVisits visits={{u16(x->visited)}};
    unsigned areas=ISLAND_AREAS,rooms=ISLAND_ROOMS,districts=ISLAND_DISTRICTS;
    if(world) {
        const SavedWorld *w=&im->world;
        if(world_limits(w)!=SAVE_VALID || !world_flags(w))return false;
        restore_visits(&visits,w);
        areas=w->areas;rooms=w->rooms;districts=w->districts;
    }
    if(district>=districts || r->room>rooms || x->center>=rooms || x->last_heal>=rooms)return false;
    uint64_t wins=u32(x->wins);
    if(east) {
        visits.word[0]|=(unsigned)u16(x->visited_hi)<<16;
        wins|=(uint64_t)u32(x->wins_hi)<<32;
        if((u16(x->curio)&~0x2fcu) || (u32(x->east)&~EAST_MAX) ||
           !valid_block(u16(x->pinkan_block)) || (u16(x->pinkan_block) && u16(x->cave_block)) ||
           !north_valid(&x->north) ||
           !field_stones_valid(r->area,x->stones,real(r->x),real(r->z)))return false;
        if(outer) {
            visits.word[0]|=(uint64_t)u32(x->visits)<<32;
            if((uint64_t)u32(x->trainers)>>CH_EAST_ORDINARY || (x->dive_items&~31u))return false;
            if(district==DIST_NAVEL_GYM) {
                if(world && loaded_dig(im))return false;
                if(x->local && (x->local>12 || __builtin_popcount(x->local)!=2))return false;
            } else {
                uint16_t dig=loaded_dig(im);
                if((world && x->local) || (dig && ((dig&255)>=areas || !shore_dig_exit(r->area,dig))))return false;
            }
            for(unsigned i=PINKAN_DISTRICTS;i<ISLAND_DISTRICTS;i++)
                if(u64(x->outer[i-PINKAN_DISTRICTS])&~shore_allowed(i))return false;
        } else if(r->area>=PINKAN_AREAS || r->room>PINKAN_ROOMS || x->center>=PINKAN_ROOMS ||
                  x->last_heal>=PINKAN_ROOMS || (visits.word[0]>>PINKAN_AREAS) ||
                  (u32(x->east)&~PINKAN_FLAGS))return false;
    } else if(r->area>=MIKAN_AREAS || r->room>MIKAN_ROOMS || x->center>=MIKAN_ROOMS ||
              x->last_heal>=MIKAN_ROOMS || (visits.word[0]>>MIKAN_AREAS) || (wins>>MIKAN_TRAINERS))return false;
    if(district!=x->district || !visits_fit(&visits,areas) || !field_visited(&visits,r->area) ||
       wins>>CH_OLD_ORDINARY || (!r->quick && (u32(x->flags)&~IS_FLAGS_MAX)) ||
       !valid_block(u16(x->cave_block)) || !valid_block(u16(x->held_block)) ||
       !valid_center(x->center) || !valid_center(x->last_heal) ||
       x->best>TRIAL_PERFECT || x->marill>2 || x->gifts>7)return false;
    for(unsigned i=0;i<(east?(unsigned)PINKAN_DISTRICTS:MIKAN_DISTRICTS);i++)
        if(u64(x->stored[i])&~shore_allowed(i))return false;
    if(r->room>ROOM_POKECENTER_2F &&
       !indoor_walkable(r->room-1,(int)(real(r->hero.x)+.5f),(int)(real(r->hero.z)+.5f)))return false;
    return shore_area(district,real(r->x),real(r->z))==r->area;
}

// The corners of small round trunks, signs and flowers are walkable,
// even though their tile is solid for the rest of the field logic.
static bool safe_ground(const Record *r) {
    float x=real(r->x),z=real(r->z);
    if(skate_map(r->area) && skate_rail(x,z))return false;
    char t=tile(x,z);
    if(t=='T' || t=='F' || t=='s' || t=='m') {
        x-=(int)x+.5f;z-=(int)z+.5f;
        float radius=t=='s'?.57f:t=='m'?.48f:.49f;
        return x*x+z*z>=radius*radius;
    }
    return !solid(t);
}

static uint16_t pack_settings(const StartMenu *m) {
    return (m->auto_run?OPT_AUTORUN_BIT:0) | (m->auto_repel?OPT_RENEW_BIT:0) |
           (m->skip_nicknames?OPT_SKIPNAME_BIT:0) | (m->level_limits?OPT_CAP_BIT:0) |
           (m->inverse?OPT_INVERSE_BIT:0) | (m->skip_scene?OPT_SKIPFX_BIT:0) |
           (m->quiet_battle?OPT_BATTLE_BIT:0) | (m->quiet_text?OPT_TEXT_BIT:0) |
           (m->low_hp_alert?OPT_ALERT_BIT:0) | (m->frame<<OPT_FRAME_SHIFT);
}
static void unpack_settings(StartMenu *m,uint16_t bits) {
    m->auto_run=bits&OPT_AUTORUN_BIT;
    m->auto_repel=bits&OPT_RENEW_BIT;
    m->skip_nicknames=bits&OPT_SKIPNAME_BIT;
    m->level_limits=bits&OPT_CAP_BIT;
    m->inverse=bits&OPT_INVERSE_BIT;
    m->skip_scene=bits&OPT_SKIPFX_BIT;
    m->quiet_battle=bits&OPT_BATTLE_BIT;
    m->quiet_text=bits&OPT_TEXT_BIT;
    m->low_hp_alert=bits&OPT_ALERT_BIT;
    m->frame=bits>>OPT_FRAME_SHIFT;
}

static bool capture(SaveImage *im,const Adventure *a,const Game *g,int64_t stamp,uint32_t generation) {
    if((unsigned)g->area>=AREAS || g->district!=shores[g->area].district ||
       (unsigned)g->found>(unsigned)shore_total() || g->found>UINT16_MAX ||
       (g->district==DIST_NAVEL_GYM && g->dig_warp))return false;
    uint16_t item=pack_registered(&a->pack);
    uint8_t options=a->menu.text_rate | (a->menu.set_style?MENU_SET:0) |
        (a->menu.quiet_camera?MENU_QUIET:0) | (a->menu.oak?MENU_OAK:0);
    if(a->menu.text_rate>=TEXT_RATES || a->menu.frame>=TEXT_FRAMES)return false;
    uint16_t settings=pack_settings(&a->menu);
    // Classic alone fits every previous layout. Once an outfit is purchased
    // keep the entire wardrobe, even after changing back to Classic.
    bool world=needs_world(a,g);
    bool clothes=world || a->wardrobe.owned!=(1u<<OUTFIT_BASE) || a->wardrobe.equipped!=OUTFIT_BASE;
    bool menu=clothes || settings || item || options || dex_needs_exact(&a->book) ||
              memcmp(a->views.berries,(uint8_t[BAG_LOG_BYTES]){0},BAG_LOG_BYTES);
    bool outer=menu || outer_islands(a,g),east=outer || eastern(a,g),more=east || extended(a,g);
    memset(im,255,sizeof(*im));
    Record *r=&im->data;
    memset(r,0,sizeof(*r));
    // Keep unused control pages erased so the driver can skip programming them.
    memcpy(r->name,a->name,sizeof(r->name));
    put16(r->trainer,a->trainer);put16(r->starter,a->starter);put16(r->doll,a->doll);
    put32(r->seed,a->seed);put32(r->played,a->played);
    r->female=a->female;r->quick=a->quick;r->reserved24=1;r->mom=a->mom;r->cross=a->cross;
    r->dex=a->dex;r->mission=a->mission;r->prima=a->prima;r->share=a->exp_share;
    r->partner=a->partner_event;r->lure=a->lure;r->repel=a->repel;r->chain=a->chain;
    putf(r->steps,a->steps);
    r->care_steps=a->care.steps;r->poison=a->care.poison;r->happiness=a->care.happiness;
    if(a->unclaimed_count>PARTY_CAPACITY*2)return false;
    r->unclaimed_count=a->unclaimed_count;
    for(unsigned i=0;i<r->unclaimed_count;i++)put16(r->unclaimed[i],a->unclaimed[i]);
    put32(r->money,a->rewards.money);put32(r->savings,a->rewards.mom);
    put16(r->coins,a->rewards.coins);r->saving=a->rewards.saving;r->fruit=a->rewards.fruit;
    r->area=g->area;r->room=origin(a)==PLAY_ROOM?a->story.room+1:0;
    r->downstairs=a->story.downstairs;r->wingull=a->story.wingull;
    r->selecting=a->story.selecting;r->door_lock=a->story.door_lock;r->dragon=a->story.dragon;
    putf(r->x,g->x);putf(r->z,g->z);putf(r->dir,g->dir);putf(r->facing,g->facing);
    putf(r->yaw,g->yaw);putf(r->tilt,g->tilt);putf(r->distance,g->distance);
    // Old records use only bit zero. Keep their default skateboard theme.
    // Travel kept only the Surf bit before Kinnow. Bits 1-3 hold the
    // equipped deck and 4-7 the four optional finishes. The base deck
    // has no ownership bit and all old recordings select it.
    if(g->deck_style>=DECK_COUNT || g->owned_decks>15 ||
       (g->deck_style && !(g->owned_decks&(1u<<(g->deck_style-1)))))return false;
    r->travel=g->sailing | (g->deck_style<<1) | (g->owned_decks<<4);
    r->muted=g->mute_music | (g->area_on_board<<1);
    r->shadows=g->shadows_taken;r->found=g->found;
    put64(r->taken,g->taken);
    if(more)pack_islands(&im->islands,a,g,east,outer,world);
    if(world)pack_world(&im->world,&g->visited,g->stored,a->islands.wins_extra,
                        AREAS,DISTRICTS,ROOM_COUNT,CH_ORDINARY,g->found,g->dig_warp);
    if(clothes && !wardrobe_encode(&a->wardrobe,im->wardrobe))return false;
    if(settings || clothes)put16(im->settings,settings);
    if(menu) {
        put16(im->menu.item,item);
        im->menu.options=options;
        memcpy(im->menu.berries,a->views.berries,BAG_LOG_BYTES);
    }
    if(r->room) {
        pack_actor(&r->hero,&a->story.hero);
        // The new rooms rebuild their residents for the loaded clock.
        if(a->story.room<ROOM_POKECENTER_2F) {
            pack_actor(&r->host,&a->story.host);pack_actor(&r->helper,&a->story.helper);
        }
    }
    r->weekday=g->clock.weekday;put32(r->time,island_seconds(&g->clock));
    put64(r->rtc,g->clock.hardware && stamp>=0?(uint64_t)stamp:UINT64_MAX);
    r->active_box=a->boxes.active;
    memcpy(r->seen,a->book.seen,DEX_BYTES);memcpy(r->owned,a->book.owned,DEX_BYTES);
    if(!party_export(&a->party,r->party,sizeof(r->party),r->indices,sizeof(r->indices)) ||
       !bag_export(&a->bag,r->bag,sizeof(r->bag),r->discs,sizeof(r->discs),r->shells,sizeof(r->shells)) ||
       !boxes_export(&a->boxes,r->boxes,sizeof(r->boxes),im->db,sizeof(im->db)))return false;
    // Empty database suffixes have a defined value of zero on load. Skip
    // them entirely, especially on a new game with no deposits yet.
    unsigned bytes=sizeof(im->db);
    while(bytes && !im->db[bytes-1])bytes--;
    bytes=(bytes+BOX_RECORD_SIZE-1)/BOX_RECORD_SIZE*BOX_RECORD_SIZE;
    memset(im->db+bytes,255,sizeof(im->db)-bytes);
    Commit *e=&im->end;
    unsigned format=world?WORLD_FORMAT:clothes?WARDROBE_FORMAT:settings?OPTIONS_FORMAT:menu?MENU_FORMAT:
                    outer?ISLAND_FORMAT:east?PINKAN_FORMAT:more?MIKAN_FORMAT:SAVE_FORMAT;
    memcpy(e->magic,signature,sizeof(signature));
    put16(e->version,format);put16(e->length,body_length[format]);
    put32(e->generation,generation);put16(e->db_bytes,bytes);
    put32(e->crc,image_crc(im));
    return true;
}

static SaveResult unpack(SaveImage *im,Decoded *d,bool restore) {
    const Record *r=&im->data;
    if(!r->name[0] || !memchr(r->name,0,sizeof(r->name)) ||
       u16(r->starter)>BD_NUM_POKEMON || u16(r->doll)>BD_NUM_POKEMON ||
       !u32(r->seed) || r->weekday>=7 || u32(r->time)>=DAY_SECONDS ||
       r->active_box>=BOX_COUNT || r->area>=AREAS || r->room>ROOM_COUNT ||
       u32(r->money)>REWARD_MAX_MONEY || u32(r->savings)>REWARD_MAX_MONEY ||
       u16(r->coins)>REWARD_MAX_COINS || r->saving>REWARD_SAVE_ALL || r->saving==3 ||
       r->unclaimed_count>PARTY_CAPACITY*2 || loaded_finds(im)>(unsigned)shore_total() ||
       !between(r->steps,0,SPAN) || !between(r->x,0,WIDTH-.001f) || !between(r->z,0,HEIGHT-.001f) ||
       !between(r->dir,-1000000,1000000) || !between(r->facing,-1000000,1000000) ||
       !between(r->yaw,-1000000,1000000) || !between(r->tilt,0,1.56f) || !between(r->distance,1,32))
        return SAVE_DAMAGED;
    if(r->room && (!valid_actor(&r->hero,r->room-1) || !valid_actor(&r->host,r->room-1) ||
        !valid_actor(&r->helper,r->room-1) || r->hero.role!=ACT_ORANGE))return SAVE_DAMAGED;
    unsigned deck=(r->travel>>1)&7;
    if(deck>=DECK_COUNT || (deck && !((r->travel>>4)&(1u<<(deck-1)))))return SAVE_DAMAGED;
    if(!valid_islands(im))return SAVE_DAMAGED;
    // The two optional finds share unused bits in a Field Test file.
    // Ordinary stories and legacy saves still reject unknown flag bits.
    for(unsigned i=0;i<r->unclaimed_count;i++)if(!bag_item(u16(r->unclaimed[i])))return SAVE_DAMAGED;
    if(!party_import(&d->party,r->party,sizeof(r->party),r->indices,sizeof(r->indices)) ||
       !bag_import(&d->bag,r->bag,sizeof(r->bag),r->discs,sizeof(r->discs),r->shells,sizeof(r->shells)))
        return SAVE_DAMAGED;
    if(u16(im->end.version)>=WARDROBE_FORMAT) {
        if(!wardrobe_decode(&d->wardrobe,im->wardrobe))return SAVE_DAMAGED;
    } else wardrobe_init(&d->wardrobe);
    if(u16(im->end.version)>=OPTIONS_FORMAT &&
       (u16(im->settings)>>OPT_FRAME_SHIFT)>=TEXT_FRAMES)return SAVE_DAMAGED;
    if(u16(im->end.version)>=MENU_FORMAT) {
        unsigned item=u16(im->menu.item);
        if((item && (!bag_selectable(item) || !bag_quantity(&d->bag,item))) ||
           (im->menu.options&~MENU_FLAGS) || (im->menu.berries[BAG_LOG_BYTES-1]&~1u))return SAVE_DAMAGED;
    }
    if(u16(im->end.version)>=MIKAN_FORMAT && (u32(im->islands.flags)&~IS_FLAGS_MAX) &&
       !bag_quantity(&d->bag,BAG_HM_FLY))return SAVE_DAMAGED;
    for(int i=0;i<d->party.count;i++) {
        const PartyMon *m=d->party.slot+i;
        if(party_species(m)>BD_NUM_POKEMON || !m->bytes[PM_LEVEL] || m->bytes[PM_LEVEL]>BD_LEVEL_CAP)
            return SAVE_DAMAGED;
        for(int j=2;j<6;j++)if((m->index[j*2]|m->index[j*2+1]<<8)>BD_NUM_ATTACKS)return SAVE_DAMAGED;
    }
    d->book=(FieldDex){0};
    for(unsigned i=1;i<=BD_NUM_POKEMON;i++) {
        unsigned mask=1u<<(i&7);
        if(r->seen[i>>3]&mask)dex_see(&d->book,i,(r->owned[i>>3]&mask)!=0);
    }
    if((u16(im->end.version)<MENU_FORMAT && dex_needs_exact(&d->book)) ||
       memcmp(d->book.owned,r->owned,DEX_BYTES) || memcmp(d->book.seen,r->seen,DEX_BYTES))
        return SAVE_DAMAGED;
    unsigned bytes=u16(im->end.db_bytes);
    memset(im->db+bytes,0,sizeof(im->db)-bytes);
    // Inspecting both banks and verifying the new one must not create
    // a second 600-slot PC. Only Continue needs to own another set.
    if(!restore)return boxes_validate(r->boxes,sizeof(r->boxes),im->db,sizeof(im->db))?
        SAVE_VALID:SAVE_DAMAGED;
    d->boxes.active=r->active_box;
    BoxResult box=boxes_import_result(&d->boxes,r->boxes,sizeof(r->boxes),im->db,sizeof(im->db));
    return box==BOX_OK?SAVE_VALID:box==BOX_NO_MEMORY?SAVE_NO_MEMORY:SAVE_DAMAGED;
}

static SaveInfo describe(const SaveImage *im,const Decoded *d,unsigned slot) {
    SaveInfo info={.status=SAVE_VALID,.generation=u32(im->end.generation),.slot=slot,
        .checksum=u32(im->end.crc),.trainer=u16(im->data.trainer),.played=u32(im->data.played),
        .count=d->party.count,.caught=dex_capture_count(&d->book),.area=im->data.area,
        .room=im->data.room-1,.quick=im->data.quick};
    memcpy(info.name,im->data.name,sizeof(info.name));
    return info;
}
// Length is the logical checksum span. Never read over the separately
// acquired commit or include erased alignment in the checksum.
static bool read_body(const SaveDevice *dev,SaveImage *im,unsigned off,unsigned length) {
    if(length==WORLD_BYTES)return dev->read(im,off,CLOTHES_END) &&
                                 dev->read(&im->world,off+SAVE_WORLD,sizeof(im->world));
    return length<=CLOTHES_END && dev->read(im,off,length);
}
static SaveResult read_slot(const SaveDevice *dev,unsigned slot,SaveImage *im,Decoded *d,bool restore) {
    const unsigned off=slot*SAVE_BANK;
    Commit *e=&im->end;
    if(!dev->read(e,off+SAVE_COMMIT,sizeof(*e)))return SAVE_UNAVAILABLE;
    if(memcmp(e->magic,signature,sizeof(signature))) {
        const uint8_t *p=(const uint8_t *)e;
        for(unsigned i=0;i<sizeof(*e);i++)if(p[i]!=p[0])return SAVE_DAMAGED;
        return p[0]==0 || p[0]==255?SAVE_EMPTY:SAVE_DAMAGED;
    }
    unsigned version=u16(e->version),length=u16(e->length);
    if(version<SAVE_FORMAT || version>WORLD_FORMAT || length!=body_length[version]) {
        // Loss of power between the magic and length can leave just a
        // supported prefix and erased suffix. A future format with actual
        // header data must still protect the slot against overwriting.
        const uint8_t *p=(const uint8_t *)e;
        unsigned end=sizeof(*e);
        while(end>8 && p[end-1]==255)end--;
        if(end<12)for(unsigned v=SAVE_FORMAT;v<=WORLD_FORMAT;v++) {
            uint8_t prefix[4];
            put16(prefix,v);put16(prefix+2,body_length[v]);
            if(!memcmp(prefix,p+8,end-8))return SAVE_DAMAGED;
        }
        return SAVE_INCOMPATIBLE;
    }
    unsigned bytes=u16(e->db_bytes);
    if(bytes>BOX_DATABASE_SIZE || bytes%BOX_RECORD_SIZE)return SAVE_DAMAGED;
    if(!read_body(dev,im,off,length) ||
        (bytes && !dev->read(im->db,off+SAVE_SECTOR,bytes)))return SAVE_UNAVAILABLE;
    if(image_crc(im)!=u32(e->crc))return SAVE_DAMAGED;
    if(version==WORLD_FORMAT) {
        SaveResult limits=world_limits(&im->world);
        if(limits!=SAVE_VALID)return limits;
    }
    // Repair old positions in the verified RAM copy only.
    Record *r=&im->data;
    if(version==PINKAN_FORMAT && (r->area==CRYSTAL_TREASURE || r->area==ROUTE55) &&
       between(r->x,0,WIDTH-.001f) && between(r->z,0,HEIGHT-.001f)) {
        float x=real(r->x),z=real(r->z);
        if(r->area==ROUTE55) {
            // Early v3 opened a trail through a tree at (39,46). Return
            // saves in that quadrant to the open approach one step north.
            float u=shore_x(ROUTE55,39),v=shore_z(ROUTE55,46);
            bool column=x>=u-1 && x<u+1,row=z>=v-1 && z<v+1;
            if(column && row) {
                putf(r->x,u);putf(r->z,v-2);
            } else {
                // An old position just outside the tree can still overlap
                // it by the 0.21-unit foot radius. Keep the original side.
                if(row && x>=u+1 && x<u+1.21f)putf(r->x,u+1.22f);
                if(column && z<v-1 && z>v-1.21f)putf(r->z,v-1.22f);
            }
        } else if(shore_area(DIST_CRYSTAL,x,z)==r->area && field_repair_vault(im->islands.stones,&x,&z)) {
            putf(r->x,x);putf(r->z,z);
        }
    }
    return unpack(im,d,restore);
}

typedef struct {
    SaveImage image;
    Decoded decoded;
    Game next;
} Scratch;
static Scratch *scratch(void) {
#ifdef __mips__
    _Static_assert(sizeof(Scratch)<=9*16384/2,"Save scratch exceeds a model slot");
    Scratch *s=save_stage(sizeof(*s));
#else
    Scratch *s=malloc(sizeof(*s));
#endif
    if(s)s->decoded.boxes=(Boxes){0};
    return s;
}
static void release(Scratch *s) {
    boxes_free(&s->decoded.boxes);
#ifndef __mips__
    free(s);
#endif
}

static SaveInfo best(const SaveDevice *dev,Scratch *s) {
    SaveInfo v[2]={0};
    bool stamped[2]={false,false};
    for(unsigned i=0;i<2;i++) {
        SaveResult code=read_slot(dev,i,&s->image,&s->decoded,false);
        if(code==SAVE_VALID)v[i]=describe(&s->image,&s->decoded,i);
        else if(code==SAVE_NO_MEMORY || code==SAVE_UNAVAILABLE)return (SaveInfo){.status=code};
        else {
            v[i].status=code;
            if(code==SAVE_DAMAGED && !memcmp(s->image.end.magic,signature,sizeof(signature))) {
                // This counter is only a hint for the label. A bad slot
                // never wins selection, even if its number looks newer.
                stamped[i]=true;
                v[i].generation=u32(s->image.end.generation);
            }
        }
        boxes_free(&s->decoded.boxes);
    }
    // The counter rolls over after UINT32_MAX. With alternating commits
    // two valid copies can never be more than one generation apart.
    uint32_t delta=v[1].generation-v[0].generation;
    unsigned newest=v[1].status==SAVE_VALID && (v[0].status!=SAVE_VALID || (delta && delta<0x80000000u));
    SaveInfo result=v[newest];
    SaveResult other=v[1-newest].status;
    if(result.status==SAVE_VALID) {
        unsigned old=1-newest;
        result.recovered=other==SAVE_DAMAGED &&
            (!stamped[old] || v[old].generation+1u!=result.generation);
        result.protected=other==SAVE_INCOMPATIBLE;
    } else {
        // Do not seed a new file with an unverified counter.
        result.generation=0;
        if(other==SAVE_INCOMPATIBLE || result.status==SAVE_EMPTY)result.status=other;
    }
    return result;
}
SaveInfo save_probe(const SaveDevice *dev) {
    if(!dev || !dev->read)return (SaveInfo){.status=SAVE_UNAVAILABLE};
    Scratch *s=scratch();
    if(!s)return (SaveInfo){.status=SAVE_NO_MEMORY};
    SaveInfo info=best(dev,s);
    release(s);
    return info;
}

static bool same_save(const SaveInfo *a,const SaveInfo *b) {
    return a->status==b->status && a->generation==b->generation && a->slot==b->slot &&
        a->checksum==b->checksum && a->protected==b->protected;
}

static bool write_block(const SaveDevice *dev,const uint8_t *src,unsigned off,unsigned length) {
    // Don't erase and reprogram an unchanged PC bank. Always check the
    // significant bytes in flash before committing the next generation.
    uint8_t buffer[512] __attribute__((aligned(16)));
    for(int pass=0;pass<=1;pass++) {
        unsigned pos=0;
        while(pos<length) {
            unsigned n=length-pos>sizeof(buffer)?sizeof(buffer):length-pos;
            if(!dev->read(buffer,off+pos,n))return false;
            if(memcmp(src+pos,buffer,n))break;
            pos+=n;
        }
        if(pos==length)return true;
        if(pass || !dev->write_sector(src,off))return false;
    }
    return false;
}
static SaveResult write_new(const SaveDevice *dev,SaveInfo *info,const Adventure *a,
                             const Game *g,int64_t stamp,Scratch *s,SavePrepare prepare,void *ctx) {
    SaveInfo current=best(dev,s);
    if(current.protected || current.status==SAVE_INCOMPATIBLE)return SAVE_INCOMPATIBLE;
    if(current.status!=SAVE_VALID && current.status!=SAVE_EMPTY && current.status!=SAVE_DAMAGED)
        return current.status;
    if(!same_save(info,&current))return SAVE_FAILED;
    SaveImage *im=&s->image;
    if(!capture(im,a,g,stamp,info->generation+1))return SAVE_UNSAFE;
    SaveResult checked=unpack(im,&s->decoded,false);
    if(checked!=SAVE_VALID)return checked==SAVE_NO_MEMORY?SAVE_NO_MEMORY:SAVE_UNSAFE;
    if(u16(im->end.version)>=MIKAN_FORMAT &&
       (field_district!=g->district || !safe_ground(&im->data)))return SAVE_UNSAFE;
    unsigned slot=current.status==SAVE_VALID?1-current.slot:0;
    SaveInfo next=describe(im,&s->decoded,slot);
    boxes_free(&s->decoded.boxes);
    unsigned off=slot*SAVE_BANK;
    unsigned bytes=u16(im->end.db_bytes);
    unsigned length=u16(im->end.length);
    memset(im->db+bytes,255,sizeof(im->db)-bytes);
    // Program the PC first. The cartridge writes the fixed commit page
    // last, including when there are world pages beyond that address.
    const uint8_t *base=(const uint8_t *)im;
    if(prepare && !prepare(ctx,&next))return SAVE_FAILED;
    for(unsigned pos=0;pos<bytes;pos+=SAVE_SECTOR) {
        unsigned n=bytes-pos>SAVE_SECTOR?SAVE_SECTOR:bytes-pos;
        if(!write_block(dev,base+SAVE_SECTOR+pos,off+SAVE_SECTOR+pos,n))return SAVE_FAILED;
    }
    bool programmed=write_block(dev,base,off,SAVE_WORLD+(length==WORLD_BYTES?sizeof(SavedWorld):0));
    // Re-read the signed-off bytes, checking the same CRC as on cold boot.
    if(!programmed || !read_body(dev,im,off,length) ||
       !dev->read(&im->end,off+SAVE_COMMIT,SAVE_PAGE) ||
       (bytes && !dev->read(im->db,off+SAVE_SECTOR,bytes)) ||
       u16(im->end.db_bytes)!=bytes || u16(im->end.length)!=length || u32(im->end.crc)!=next.checksum ||
       image_crc(im)!=next.checksum) {
        // A completed commit can outlive a failed acknowledgement or a
        // transient read error. Recheck the exact candidate from scratch
        // once, without ever issuing a second erase or write.
        SaveInfo observed=best(dev,s);
        if(!same_save(&next,&observed))return SAVE_FAILED;
        next=observed;
    }
    *info=next;
    return SAVE_VALID;
}
SaveResult save_store(const SaveDevice *dev,SaveInfo *info,const Adventure *a,const Game *g,int64_t stamp) {
    return save_store_if(dev,info,a,g,stamp,NULL,NULL);
}
SaveResult save_store_if(const SaveDevice *dev,SaveInfo *info,const Adventure *a,const Game *g,
                         int64_t stamp,SavePrepare prepare,void *ctx) {
    if(!dev || !dev->write_sector || !dev->read || !info)return SAVE_UNAVAILABLE;
    if(!save_allowed(a,g))return SAVE_UNSAFE;
    Scratch *s=scratch();
    if(!s)return SAVE_NO_MEMORY;
    SaveResult result=save_link_state(dev);
    if(result==SAVE_EMPTY)result=write_new(dev,info,a,g,stamp,s,prepare,ctx);
    release(s);
    return result;
}

static SaveResult apply(Adventure *a,Game *g,Scratch *s,int64_t stamp) {
    const Record *r=&s->image.data;
    Decoded *d=&s->decoded;
    bool outer=u16(s->image.end.version)>=ISLAND_FORMAT;
    bool east=u16(s->image.end.version)>=PINKAN_FORMAT;
    bool more=u16(s->image.end.version)>=MIKAN_FORMAT;
    const SavedIslands *x=&s->image.islands;
    // Restore the chosen island time relative to this machine's source.
    // A missing or backwards clock must never age the party.
    IslandClock old=g->clock;
    uint64_t saved=u64(r->rtc),elapsed=0;
    if(old.hardware && stamp>=0 && (uint64_t)stamp>saved)elapsed=(uint64_t)stamp-saved;
    uint64_t local=elapsed+u32(r->time),days=local/DAY_SECONDS;
    IslandClock clock={.hardware=old.hardware,.source=old.source,.fraction=old.fraction,
        .weekday=(r->weekday+days)%7,.offset=((int)(local%DAY_SECONDS)+DAY_SECONDS-old.source)%DAY_SECONDS};
    // Do not test the destination against the title screen's map. Select
    // its own district and restore its Cut / Whirlpool state first. No live
    // party or PC ownership changes until the last check succeeds.
    Game *next=&s->next;
    *next=(Game){.clock=clock,.taken=u64(r->taken),.found=loaded_finds(&s->image),
        .mute_music=(r->muted&1)!=0,.area_on_board=(r->muted&2)!=0,
                 .district=shores[r->area].district,.visited.word[0]=more?u16(x->visited):legacy_visits(r->area)};
    if(east)next->visited.word[0]|=(unsigned)u16(x->visited_hi)<<16;
    if(more)for(unsigned i=0;i<(east?(unsigned)PINKAN_DISTRICTS:MIKAN_DISTRICTS);i++)
        next->stored[i]=u64(x->stored[i]);
    if(outer) {
        next->visited.word[0]|=(uint64_t)u32(x->visits)<<32;
        if(next->district==DIST_NAVEL_GYM)next->gym_colors=x->local;
        for(unsigned i=PINKAN_DISTRICTS;i<ISLAND_DISTRICTS;i++)
            next->stored[i]=u64(x->outer[i-PINKAN_DISTRICTS]);
    }
    if(u16(s->image.end.version)==WORLD_FORMAT) {
        restore_visits(&next->visited,&s->image.world);
        for(unsigned i=ISLAND_DISTRICTS;i<DISTRICTS;i++)
            next->stored[i]=u64(s->image.world.stored[i-ISLAND_DISTRICTS]);
    }
    unsigned previous=field_district;
    FieldCell layers[128];
    if(more && previous!=next->district)memcpy(layers,field_cells+128,sizeof(layers));
    field_arrive(next,r->area);
    if(outer && next->district!=DIST_NAVEL_GYM)next->dig_warp=loaded_dig(&s->image);
    if(east && next->district==DIST_CRYSTAL) {
        field_crystal_pass(u32(x->east)&EAST_B1F_END);
        memcpy(next->strength.offset,x->stones,sizeof(x->stones));
        field_restore_obstacles(next);
    }
    if(more && !safe_ground(r)) {
        next->taken=shore_objects(g,previous);
        next->district=previous;
        next->strength=g->strength;
        next->gym_colors=g->gym_colors;
        shore_switch(next,previous);
        if(previous==DIST_CRYSTAL)field_crystal_pass(a->islands.east&EAST_B1F_END);
        if(previous!=x->district)memcpy(field_cells+128,layers,sizeof(layers));
        return SAVE_DAMAGED;
    }
    adventure_free(a);
    *g=*next;
    adventure_init(a,g,u32(r->seed));
    a->seed=u32(r->seed);a->played=u32(r->played);
    memcpy(a->name,r->name,sizeof(a->name));
    a->trainer=u16(r->trainer);a->starter=u16(r->starter);a->doll=u16(r->doll);
    a->female=r->female;a->quick=r->quick;a->mom=r->mom;
    a->cross=r->cross;a->dex=r->dex;a->mission=r->mission;a->prima=r->prima;
    a->exp_share=r->share;a->partner_event=r->partner;
    a->lure=r->lure;a->repel=r->repel;a->chain=r->chain;a->steps=real(r->steps);
    a->care=(CareState){r->care_steps,r->poison,r->happiness};
    a->unclaimed_count=r->unclaimed_count;
    for(unsigned i=0;i<r->unclaimed_count;i++)a->unclaimed[i]=u16(r->unclaimed[i]);
    a->rewards=(Rewards){u32(r->money),u32(r->savings),u16(r->coins),r->saving,r->fruit};
    if(more) {
        a->islands=(Islands){.flags=u32(x->flags),.wins=u32(x->wins),
            .cave_block=u16(x->cave_block),.held_block=u16(x->held_block),
            .marill=x->marill,.center=x->center,.last_heal=x->last_heal,.best=x->best};
        a->island_gifts=x->gifts;
        if(east) {
            a->islands.wins|=(uint64_t)u32(x->wins_hi)<<32;
            a->islands.east=u32(x->east);
            a->islands.curio=u16(x->curio);
            a->islands.wave_best=u16(x->wave_best);
            a->islands.pinkan_block=u16(x->pinkan_block);
            a->north=x->north;
            if(outer) {
                a->islands.wins_east=u32(x->trainers);
                if(u16(s->image.end.version)==WORLD_FORMAT)
                    memcpy(a->islands.wins_extra,s->image.world.wins,sizeof(s->image.world.wins));
                a->islands.dive_items=x->dive_items;
            }
        }
    }
    a->party=d->party;a->bag=d->bag;a->book=d->book;
    a->wardrobe=d->wardrobe;
    unpack_settings(&a->menu,u16(s->image.end.version)>=OPTIONS_FORMAT?u16(s->image.settings):0);
    if(u16(s->image.end.version)>=MENU_FORMAT) {
        const SavedMenu *prefs=&s->image.menu;
        a->pack.registered=u16(prefs->item);
        a->menu.text_rate=prefs->options&3;
        a->menu.set_style=(prefs->options&MENU_SET)!=0;
        a->menu.quiet_camera=(prefs->options&MENU_QUIET)!=0;
        a->menu.oak=(prefs->options&MENU_OAK)!=0;
        memcpy(a->views.berries,prefs->berries,BAG_LOG_BYTES);
    }
    a->boxes=d->boxes;d->boxes=(Boxes){0};
    g->x=real(r->x);g->z=real(r->z);g->dir=real(r->dir);g->facing=real(r->facing);
    g->yaw=real(r->yaw);g->tilt=real(r->tilt);g->distance=real(r->distance);
    g->sailing=(r->travel&1)!=0;
    g->deck_style=(r->travel>>1)&7;g->owned_decks=r->travel>>4;
    g->shadows_taken=r->shadows;
    Story *story=&a->story;
    story->room=r->room-1;story->downstairs=r->downstairs;story->wingull=r->wingull;
    story->selecting=r->selecting;story->door_lock=r->door_lock;story->dragon=r->dragon;
    if(r->room) {
        a->mode=PLAY_ROOM;
        story->hero=actor(&r->hero);story->host=actor(&r->host);story->helper=actor(&r->helper);
        story->room_reveal=3;story->fade=.33f;
        g->cue=story->room==ROOM_LAB || story->room==ROOM_LAB_B1?MUSIC_LAB:MUSIC_VALENCIA;
        g->title_time=0;
    }
    adventure_days(a,g,days>255?255:(unsigned)days);
    island_restore(a,g);
    return SAVE_VALID;
}

SaveResult save_resume(const SaveDevice *dev,const SaveInfo *info,Adventure *a,Game *g,int64_t stamp) {
    if(!dev || !dev->read)return SAVE_UNAVAILABLE;
    if(!info || info->status!=SAVE_VALID || info->slot>1 || !g || !a)return SAVE_UNSAFE;
    Scratch *s=scratch();
    if(!s)return SAVE_NO_MEMORY;
    SaveResult result=read_slot(dev,info->slot,&s->image,&s->decoded,true);
    if(result==SAVE_VALID) {
        SaveInfo found=describe(&s->image,&s->decoded,info->slot);
        if(info->generation!=found.generation || info->checksum!=found.checksum)
            result=SAVE_FAILED;
        else result=apply(a,g,s,stamp);
    }
    release(s);
    return result;
}
