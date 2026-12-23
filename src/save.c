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
    uint8_t female,quick,mega,mom,cross,dex,mission,prima,share,partner;
    uint8_t lure,repel,chain,steps[4],care_steps,poison,happiness;
    uint8_t unclaimed_count,unclaimed[PARTY_CAPACITY*2][2];
    uint8_t money[4],savings[4],coins[2],saving,fruit;
    uint8_t area,room,downstairs,wingull,selecting,door_lock,dragon;
    uint8_t x[4],z[4],dir[4],facing[4],yaw[4],tilt[4],distance[4];
    uint8_t surfing,muted,shadows,found,taken[8];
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
typedef struct {
    uint8_t flags[4], wins[4], cave_block[2], held_block[2];
    uint8_t marill, center, last_heal, best, gifts, district, visited[2];
    uint8_t stored[DISTRICTS][8];
} SavedIslands;
enum { ISLAND_FORMAT=2, ISLAND_BYTES=sizeof(Record)+sizeof(SavedIslands) };

typedef struct {
    uint8_t magic[8],version[2],length[2],generation[4],db_bytes[2],crc[4];
    uint8_t reserved[SAVE_PAGE-22];
} Commit;
typedef struct {
    Record data;
    SavedIslands islands;
    uint8_t padding[SAVE_COMMIT-ISLAND_BYTES];
    Commit end;
    uint8_t spare[SAVE_SECTOR-SAVE_COMMIT-SAVE_PAGE];
    uint8_t db[BOX_DATABASE_SIZE],tail[2*SAVE_SECTOR-BOX_DATABASE_SIZE];
} SaveImage;
typedef struct {
    Party party;
    Bag bag;
    Boxes boxes;
    FieldDex book;
} Decoded;
_Static_assert(sizeof(float)==4 && sizeof(SaveImage)==3*SAVE_SECTOR,"FlashRAM layout");
_Static_assert(sizeof(Commit)==SAVE_PAGE && offsetof(SaveImage,end)==SAVE_COMMIT,"Commit page");
_Static_assert(sizeof(SaveImage)<=SAVE_BANK && sizeof(Record)<SAVE_COMMIT,"FlashRAM capacity");
_Static_assert(BD_NUM_POKEMON==552 && BOX_DATABASE_SIZE==32656 && PARTY_CAPACITY==6,"Review save migration");
_Static_assert(sizeof(Record)==4198,"Update version before changing save fields");
_Static_assert(SAVE_FORMAT==1 && DISTRICTS==6 && AREAS<=16 && ISLAND_BYTES==4266 &&
               offsetof(SaveImage,islands)==4198 && (int)ISLAND_BYTES<=SAVE_COMMIT,"Island save layout");
static const uint8_t signature[8]={'I','W','6','4','S','A','V','E'};

unsigned save_payload_bytes(void) {return ISLAND_BYTES+sizeof(Commit)+BOX_DATABASE_SIZE;}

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
static uint32_t image_crc(const SaveImage *im) {
    uint32_t c=checksum(UINT32_MAX,&im->end,offsetof(Commit,crc));
    c=checksum(c,im,u16(im->end.length));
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
       a->challenger || a->trials.active || a->trials.show_case || a->mart.active ||
       a->story.jump || a->story.hop_height || a->story.script || a->story.talk_line ||
       a->story.wait>0 || g->crossing || on_excursion(g) || g->mount.launch ||
       a->ambush || a->notice || a->pack.screen || g->flight.active || g->gathering ||
       g->hop || g->climb || g->dialog>=0 || g->clock.editing || a->story.length ||
       a->story.ask || a->story.line || a->story.chair.state!=SEAT_FREE)return false;
    if(a->mode==PLAY_RECORDS && (a->records.screen!=RECORD_HOME || a->records.action))return false;
    if(origin(a)==PLAY_ROOM && a->story.room==ROOM_HOME_1F && a->story.host.sit<1)return false;
    return origin(a)==PLAY_FIELD || (origin(a)==PLAY_ROOM && (unsigned)a->story.room<ROOM_COUNT);
}

static unsigned legacy_visits(unsigned area) {
    return (1u<<VALENCIA)|(1u<<area);
}
static bool extended(const Adventure *a,const Game *g) {
    const Islands *m=&a->islands;
    if(m->flags || m->wins || m->cave_block || m->held_block || m->marill ||
       m->center || m->last_heal || m->best || a->island_gifts ||
       g->district || g->visited!=legacy_visits(g->area) ||
       (origin(a)==PLAY_ROOM && a->story.room>=ROOM_POKECENTER_2F))return true;
    for(unsigned i=0;i<DISTRICTS;i++)if(g->stored[i])return true;
    return false;
}
static void pack_islands(SavedIslands *x,const Adventure *a,const Game *g) {
    const Islands *m=&a->islands;
    put32(x->flags,m->flags);put32(x->wins,m->wins);
    put16(x->cave_block,m->cave_block);put16(x->held_block,m->held_block);
    x->marill=m->marill;x->center=m->center;x->last_heal=m->last_heal;
    x->best=m->best;x->gifts=a->island_gifts;
    x->district=g->district;put16(x->visited,g->visited);
    for(unsigned i=0;i<DISTRICTS;i++)put64(x->stored[i],g->stored[i]);
}
static bool valid_block(unsigned n) {
    return !n || (n>=BAG_GRASSY_BLOCK && n<=BAG_CRUNCHYBLOCK);
}
static bool valid_center(unsigned n) {
    return !n || n==ROOM_TANGELO_CENTER || n==ROOM_MIKAN_CENTER || n==ROOM_ROUTE_52_CENTER;
}
static bool valid_islands(const SaveImage *im) {
    const Record *r=&im->data;
    const SavedIslands *x=&im->islands;
    unsigned district=shores[r->area].district;
    if(u64(r->taken)&~shore_allowed(district))return false;
    if(u16(im->end.version)==SAVE_FORMAT)
        return district==DIST_VALENCIA && r->room<=ROOM_POKECENTER_2F;
    unsigned visited=u16(x->visited);
    if(district!=x->district || visited>>AREAS || !(visited&(1u<<r->area)) ||
       u32(x->wins)>>CH_ORDINARY || (!r->quick && (u32(x->flags)&~IS_FLAGS_MAX)) ||
       !valid_block(u16(x->cave_block)) || !valid_block(u16(x->held_block)) ||
       !valid_center(x->center) || !valid_center(x->last_heal) ||
       x->best>TRIAL_PERFECT || x->marill>2 || x->gifts>7)return false;
    for(unsigned i=0;i<DISTRICTS;i++)if(u64(x->stored[i])&~shore_allowed(i))return false;
    if(r->room>ROOM_POKECENTER_2F &&
       !indoor_walkable(r->room-1,(int)(real(r->hero.x)+.5f),(int)(real(r->hero.z)+.5f)))return false;
    return shore_area(district,real(r->x),real(r->z))==r->area;
}

// The corners of small round trunks, signs and flowers are walkable,
// even though their tile is solid for the rest of the field logic.
static bool safe_ground(const Record *r) {
    float x=real(r->x),z=real(r->z);
    char t=tile(x,z);
    if(t=='T' || t=='F' || t=='s' || t=='m') {
        x-=(int)x+.5f;z-=(int)z+.5f;
        float radius=t=='s'?.57f:t=='m'?.48f:.49f;
        return x*x+z*z>=radius*radius;
    }
    return !solid(t);
}

static bool capture(SaveImage *im,const Adventure *a,const Game *g,int64_t stamp,uint32_t generation) {
    if((unsigned)g->area>=AREAS || g->district!=shores[g->area].district ||
       (unsigned)g->found>(unsigned)shore_total())return false;
    bool more=extended(a,g);
    memset(im,255,sizeof(*im));
    Record *r=&im->data;
    memset(r,0,sizeof(*r));
    // Keep unused control pages erased so the driver can skip programming them.
    memcpy(r->name,a->name,sizeof(r->name));
    put16(r->trainer,a->trainer);put16(r->starter,a->starter);put16(r->doll,a->doll);
    put32(r->seed,a->seed);put32(r->played,a->played);
    r->female=a->female;r->quick=a->quick;r->mega=a->mega;r->mom=a->mom;r->cross=a->cross;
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
    r->surfing=g->sailing;r->muted=g->mute_music;r->shadows=g->shadows_taken;r->found=g->found;
    put64(r->taken,g->taken);
    if(more)pack_islands(&im->islands,a,g);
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
    memcpy(e->magic,signature,sizeof(signature));put16(e->version,more?ISLAND_FORMAT:SAVE_FORMAT);
    put16(e->length,more?ISLAND_BYTES:sizeof(Record));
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
       r->unclaimed_count>PARTY_CAPACITY*2 || r->found>shore_total() ||
       !between(r->steps,0,SPAN) || !between(r->x,0,WIDTH-.001f) || !between(r->z,0,HEIGHT-.001f) ||
       !between(r->dir,-1000000,1000000) || !between(r->facing,-1000000,1000000) ||
       !between(r->yaw,-1000000,1000000) || !between(r->tilt,0,1.56f) || !between(r->distance,1,32))
        return SAVE_DAMAGED;
    if(r->room && (!valid_actor(&r->hero,r->room-1) || !valid_actor(&r->host,r->room-1) ||
        !valid_actor(&r->helper,r->room-1) || r->hero.role!=ACT_ORANGE))return SAVE_DAMAGED;
    if(!valid_islands(im))return SAVE_DAMAGED;
    // The two optional finds share unused bits in a Field Test file.
    // Ordinary stories and legacy saves still reject unknown flag bits.
    for(unsigned i=0;i<r->unclaimed_count;i++)if(!bag_item(u16(r->unclaimed[i])))return SAVE_DAMAGED;
    if(!party_import(&d->party,r->party,sizeof(r->party),r->indices,sizeof(r->indices)) ||
       !bag_import(&d->bag,r->bag,sizeof(r->bag),r->discs,sizeof(r->discs),r->shells,sizeof(r->shells)))
        return SAVE_DAMAGED;
    if(u16(im->end.version)==ISLAND_FORMAT && (u32(im->islands.flags)&~IS_FLAGS_MAX) &&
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
    if(memcmp(d->book.owned,r->owned,DEX_BYTES) || memcmp(d->book.seen,r->seen,DEX_BYTES))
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
        .count=d->party.count,.caught=d->book.caught_count,.area=im->data.area,
        .room=im->data.room-1,.quick=im->data.quick,.mega=im->data.mega};
    memcpy(info.name,im->data.name,sizeof(info.name));
    return info;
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
    if(!(version==SAVE_FORMAT && length==sizeof(Record)) &&
       !(version==ISLAND_FORMAT && length==ISLAND_BYTES))return SAVE_INCOMPATIBLE;
    unsigned bytes=u16(e->db_bytes);
    if(bytes>BOX_DATABASE_SIZE || bytes%BOX_RECORD_SIZE)return SAVE_DAMAGED;
    if(!dev->read(im,off,length) ||
        (bytes && !dev->read(im->db,off+SAVE_SECTOR,bytes)))return SAVE_UNAVAILABLE;
    if(image_crc(im)!=u32(e->crc))return SAVE_DAMAGED;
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
                             const Game *g,int64_t stamp,Scratch *s) {
    SaveInfo current=best(dev,s);
    if(current.protected || current.status==SAVE_INCOMPATIBLE)return SAVE_INCOMPATIBLE;
    if(current.status!=SAVE_VALID && current.status!=SAVE_EMPTY && current.status!=SAVE_DAMAGED)
        return current.status;
    if(!same_save(info,&current))return SAVE_FAILED;
    SaveImage *im=&s->image;
    if(!capture(im,a,g,stamp,info->generation+1))return SAVE_UNSAFE;
    SaveResult checked=unpack(im,&s->decoded,false);
    if(checked!=SAVE_VALID)return checked==SAVE_NO_MEMORY?SAVE_NO_MEMORY:SAVE_UNSAFE;
    if(u16(im->end.version)==ISLAND_FORMAT &&
       (field_district!=g->district || !safe_ground(&im->data)))return SAVE_UNSAFE;
    unsigned slot=current.status==SAVE_VALID?1-current.slot:0;
    SaveInfo next=describe(im,&s->decoded,slot);
    boxes_free(&s->decoded.boxes);
    unsigned off=slot*SAVE_BANK;
    unsigned bytes=u16(im->end.db_bytes);
    unsigned length=u16(im->end.length);
    memset(im->db+bytes,255,sizeof(im->db)-bytes);
    // Program the PC first. In sector zero the driver writes in ascending
    // page order and leaves erased padding alone, so the commit is last.
    const uint8_t *base=(const uint8_t *)im;
    for(unsigned pos=0;pos<bytes;pos+=SAVE_SECTOR) {
        unsigned n=bytes-pos>SAVE_SECTOR?SAVE_SECTOR:bytes-pos;
        if(!write_block(dev,base+SAVE_SECTOR+pos,off+SAVE_SECTOR+pos,n))return SAVE_FAILED;
    }
    bool programmed=write_block(dev,base,off,SAVE_COMMIT+SAVE_PAGE);
    // Re-read the signed-off bytes, checking the same CRC as on cold boot.
    if(!programmed || !dev->read(im,off,length) ||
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
    if(!dev || !dev->write_sector || !dev->read || !info)return SAVE_UNAVAILABLE;
    if(!save_allowed(a,g))return SAVE_UNSAFE;
    Scratch *s=scratch();
    if(!s)return SAVE_NO_MEMORY;
    SaveResult result=write_new(dev,info,a,g,stamp,s);
    release(s);
    return result;
}

static SaveResult apply(Adventure *a,Game *g,Scratch *s,int64_t stamp) {
    const Record *r=&s->image.data;
    Decoded *d=&s->decoded;
    bool more=u16(s->image.end.version)==ISLAND_FORMAT;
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
    *next=(Game){.clock=clock,.taken=u64(r->taken),.found=r->found,.mute_music=r->muted,
                 .district=shores[r->area].district,.visited=more?u16(x->visited):legacy_visits(r->area)};
    if(more)for(int i=0;i<DISTRICTS;i++)next->stored[i]=u64(x->stored[i]);
    unsigned previous=field_district;
    FieldCell layers[128];
    if(more && previous!=next->district)memcpy(layers,field_cells+128,sizeof(layers));
    field_arrive(next,r->area);
    if(more && !safe_ground(r)) {
        next->taken=shore_objects(g,previous);
        next->district=previous;
        shore_switch(next,previous);
        if(previous!=x->district)memcpy(field_cells+128,layers,sizeof(layers));
        return SAVE_DAMAGED;
    }
    adventure_free(a);
    *g=*next;
    adventure_init(a,g,u32(r->seed));
    a->seed=u32(r->seed);a->played=u32(r->played);
    memcpy(a->name,r->name,sizeof(a->name));
    a->trainer=u16(r->trainer);a->starter=u16(r->starter);a->doll=u16(r->doll);
    a->female=r->female;a->quick=r->quick;a->mega=r->mega;a->mom=r->mom;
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
    }
    a->party=d->party;a->bag=d->bag;a->book=d->book;
    a->boxes=d->boxes;d->boxes=(Boxes){0};
    g->x=real(r->x);g->z=real(r->z);g->dir=real(r->dir);g->facing=real(r->facing);
    g->yaw=real(r->yaw);g->tilt=real(r->tilt);g->distance=real(r->distance);
    g->sailing=r->surfing;g->shadows_taken=r->shadows;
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
