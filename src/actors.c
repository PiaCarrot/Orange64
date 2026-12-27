#include "scene.h"
#include "battle_data.h"
#include "light.h"
#include "atlas.h"
#include "rig_data.h"
#include "people_data.h"
#include "coaches.inc"
#include "coach_stream.h"
#include "outfits.h"
#include <t3d/t3d.h>
#include <math.h>
#include <string.h>

// The compiler in tools/characters/cast.py orders batches by material. Their vertex
// indices are local to a single RSP DMA. All multi-byte fields are big endian.
__asm__(".pushsection .rodata\n.balign 16\n"
        "hero_close:\n.incbin \"art/hero_close.mesh\"\n.balign 16\n"
        "hero_far:\n.incbin \"art/hero_far.mesh\"\n.balign 16\n"
        "hero_wide:\n.incbin \"art/hero_wide.mesh\"\n.balign 16\n"
        "coral_eye:\n.incbin \"art/coral_eye.mesh\"\n.balign 16\n"
        "sea_ruby:\n.incbin \"art/sea_ruby.mesh\"\n.balign 16\n"
        "hero_mesh:\n.incbin \"art/hero.mesh\"\n.popsection");
extern uint8_t coral_eye[],sea_ruby[];
extern uint8_t hero_mesh[],hero_close[],hero_far[],hero_wide[];
enum { FACE_W=64, FACE_H=32 };
#include "actor_mesh.h"
typedef struct {float m[3][4];} Mat;
typedef struct {float q[4],p[3];} Transform;
#include "actor_keys.h"
_Static_assert((int)BONES==CAST_JOINTS,"Actor frame layout");
typedef struct {const Key *key,*next;} FramePair;
enum { KEY_CACHE=16 };
static pi_addr_t key_bank;
static ActorIndex frame_index;
static Key samples[KEY_CACHE][BONES] __attribute__((aligned(16)));
static uint16_t loaded[KEY_CACHE];

// Keep the same 16 frame slots, indexed individually. A walking character
// usually has the first frame resident from its previous interpolation.
static void load_keys(unsigned frame,unsigned slot,unsigned count) {
    bool ok=actor_read(&frame_index,key_bank,frame,count,samples[slot]);
    if(!ok) {
        assertf(false,"Invalid actor frame %u",frame);
        memset(samples[slot],0,sizeof(samples[0])*count);
        return;
    }
    for(unsigned i=0;i<count;i++) loaded[slot+i]=frame+i+1;
}
static FramePair keys_for(unsigned start) {
    unsigned a=start%KEY_CACHE,b=(start+1)%KEY_CACHE;
    bool first=loaded[a]!=start+1,second=loaded[b]!=start+2;
    if(first && second && b) {
        load_keys(start,a,2);
    } else {
        if(first) load_keys(start,a,1);
        if(second) load_keys(start+1,b,1);
    }
    return (FramePair){samples[a],samples[b]};
}

_Static_assert(sizeof(Point)==16 && sizeof(Batch)==8 && sizeof(Key)==16,"Mesh packer ABI");
// RSP matrices cannot be overwritten until the queued DMA completes.
enum { ACTORS=ACTOR_CAPACITY };
static T3DMat4FP transforms[ACTORS][BONES];
static int instance;

// A slow breath moves less than a pixel at walking distance. In a crowd
// or across the field, stagger pose sampling over four frames. Eyes and
// materials still update every frame. Keep the actual mesh and matrices
// for each slot, including up to 626 skinned vertices for a close trainer.
static bool crowded_field;
enum { FIELD_IDLE_SLOTS=6, FIELD_IDLE_VERTS=640 };
typedef struct {
    int role,stamp;
    bool distant,across_field,has_lips;
    float x,y,z,dir,lips[6];
    T3DVertPacked verts[FIELD_IDLE_VERTS/2] __attribute__((aligned(16)));
} FieldIdle;
static FieldIdle *idle;


static void prepare(uint8_t *mesh) { actor_prepare(mesh,false); }
#include "outfit_mesh.inc"
// Keep both blink and open pages immutable. A change of outfit can
// change the eyes while the same mouth animation continues across a cut.
static inline bool read_player_face(uint16_t *page,int expr,int last,bool shut) {
    static const uint8_t *prior;
    const uint8_t *eyes=outfit_page(shut);
    if(last==expr && eyes==prior)return false;
    prior=eyes;
    if(eyes) {
        memcpy(page,eyes,FACE_W*FACE_H*sizeof(*page));
        return true;
    }
    atlas_read_rgba16(ATLAS_HERO+shut,page);
    return true;
}
// Only the player is resident. Keep geometry and expression pages separate:
// the RSP consumes the former, the RDP can still be reading the latter.
// Two maximum-size outfits also hold a group of smaller sideline
// meshes. Keep them packed so a crowded room does not DMA each resident
// every frame. The RAM budget is the same as two fixed-size slots.
enum { CACHE_COUNT=10, WARDROBE=2*ACTOR_BYTES };
#include "cast_stream.h"
static pi_addr_t people,coaches;
static CastDirectory people_index;
int actor_costume(unsigned id) {
    if(!id || id>COACH_COUNT)return ACT_TRAVELER;
    return coach_asset[id].bytes?ACT_COUNT+(int)id:coach_asset[id].face;
}
int actor_trainer(unsigned id) {
    return id<=TRAINER_CLASS_COUNT?actor_costume(id):ACT_TRAVELER;
}
int actor_opponent(const Trainer *t,bool partner) {
    if(partner)return actor_trainer(t->partner_class);
    // SCIENTIST 1 is Namba. The other scientists keep their lab outfits.
    if(t->class_id==COACH_SCIENTIST && t->id==1)return actor_costume(COACH_LOCAL_NAMBA);
    return actor_trainer(t->class_id);
}
static const CoachAsset *kit(int role) {
    // Use the same packed trainer in the story, catching lesson and battles.
    // Keep the field role for dialogue, movement and facial expressions.
    if(role==ACT_CROSS)return &coach_asset[COACH_CROSS];
    if(role==ACT_PRIMA)return &coach_asset[COACH_LORELEI];
    return role>ACT_COUNT && role<=ACT_COUNT+COACH_COUNT?&coach_asset[role-ACT_COUNT]:NULL;
}
static unsigned age;
static uint8_t *mesh_cache,*wardrobe;
static unsigned wardrobe_bytes=WARDROBE;
typedef struct {unsigned code,at,end,last;} MeshTag;
static MeshTag mesh_tag[CACHE_COUNT];
// A compressed 4 KiB page ends at the back of its own buffer. Up to 15
// bytes of DMA alignment leave the 48 bytes libdragon requires in place.
enum { PAGE_SIZE=FACE_W*FACE_H*2, PAGE_MARGIN=64 };
typedef uint16_t ActorPages[2][(PAGE_SIZE+PAGE_MARGIN)/2];
static ActorPages *cloth;
static struct {int who,expr,palette; unsigned last;bool used;} look[ACTORS-1];
static bool issued[CACHE_COUNT];
static void fetch_fabric(void *target,unsigned role,unsigned page) {
    assert(role && role<=CAST_ROWS && page<5);
    CastPacket p=people_index.packets[role-1][page+2];
    if(p.bytes!=PAGE_SIZE || !packet_fetch(target,PAGE_SIZE+PAGE_MARGIN,people+p.line*16u,
                                         PAGE_SIZE,p.packed==PAGE_SIZE?0:p.packed))
        assertf(false,"Bad costume %u page %u",role,page);
    data_cache_hit_writeback(target,PAGE_SIZE);
}
// All ranges start on cache-line boundaries. Discard stale meshes
// before active ones and fence the RSP only when reusing a live range.
static int room_for_mesh(unsigned size,unsigned *base) {
    assert(size<=wardrobe_bytes);
    for(;;) {
        unsigned start=0;
        int free=-1,victim=-1;
        for(int i=0;i<CACHE_COUNT;i++) {
            if(!mesh_tag[i].code) {free=i;continue;}
            if(victim<0 || mesh_tag[i].last<mesh_tag[victim].last)victim=i;
        }
        while(free>=0 && start+size<=wardrobe_bytes) {
            unsigned next=start;
            for(int j=0;j<CACHE_COUNT;j++) {
                MeshTag m=mesh_tag[j];
                if(m.code && m.at<start+size && start<m.end && next<m.end)next=m.end;
            }
            if(start==next) {*base=start;return free;}
            start=next;
        }
        assert(victim>=0);
        if(issued[victim]) {rspq_wait();memset(issued,0,sizeof(issued));}
        mesh_tag[victim].code=0;
    }
}
// Modular outfits arrive with their shirt page just after the mesh.
// The RDP reads that page from cloth[] only. Reuse the 4 KiB tail after
// expression_page has copied it, even when a second NPC has a different
// expression. If every copy has expired, reload the pair together.
static int fabric_slot(int role) {
    for(int k=0;k<ACTORS-1;k++)if(look[k].who==role)return k;
    return -1;
}
static uint8_t *costume(int role,bool far,bool wide,bool across_field,unsigned *mesh_bytes) {
    const CoachAsset *a=kit(role);
    unsigned bytes,at,packed=0;
    bool small=far && !a;
    if(a) {
        at=a->at;bytes=a->bytes+(a->face?4096u:0);packed=a->packed;
        if(across_field || (!a->face && wide))for(unsigned k=0;k<sizeof(wide_coaches)/sizeof(*wide_coaches);k++) {
            const WideCoach *w=wide_coaches+k;
            if(w->full!=a->at)continue;
            at=w->at;bytes=w->bytes+(a->face?4096u:0);packed=w->packed;
            small=true;
            break;
        }
    } else {
        assert(role>0 && role<=CAST_ROWS);
        CastPacket p=people_index.packets[role-1][far?1:0];
        at=p.line*16u;
        bytes=p.bytes;
        packed=p.packed==bytes?0:p.packed;
    }
    // The cloth follows the selected mesh in its own compressed packet.
    // A cached far kit and a close kit use identical cloth and portraits.
    *mesh_bytes=a && a->face?bytes-4096u:bytes;
    const unsigned code=role*2+small;
    for(int k=0;k<CACHE_COUNT;k++) {
        if(mesh_tag[k].code==code) {
            if(a && a->face && fabric_slot(role)<0) {
                // Every issued mesh pins at least one expression slot.
                assert(!issued[k]);
                mesh_tag[k].code=0;
                break;
            }
            mesh_tag[k].last=++age;
            issued[k]=true;
            return wardrobe+mesh_tag[k].at;
        }
    }
    // The packed source lives at the end of the temporary loan. After
    // expansion the gap and any fabric can be reused by the next actor.
    unsigned span=(bytes+15u)&~15u,base,capacity=packet_room(bytes,packed);
    int i=room_for_mesh(capacity,&base);
    uint8_t *dest=wardrobe+base;
    assert(at+(((packed?packed:bytes)+15u)&~15u)<=(a?COACH_BANK_BYTES:people_index.length));
    if(!packet_fetch(dest,capacity,(a?coaches:people)+at,bytes,packed) ||
       (a && !coach_restore(dest,*mesh_bytes)))
        assertf(false,"Actor mesh at %lu",(unsigned long)at);
    actor_prepare(dest,a!=NULL);
    unsigned kept=a && a->face?*mesh_bytes:span;
    mesh_tag[i]=(MeshTag){code,base,base+kept,++age};
    issued[i]=true;
    return dest;
}
static void fetch_portrait(void *dest,const CoachAsset *a,unsigned page) {
    assert(page<4 && !a->face);
    // A shared portrait may belong to an earlier costume.
    uint32_t desc=coach_pages[a-coach_asset][page];
    unsigned off=(desc>>12)*16,n=(desc&4095)+1;
    assert(off && off+((n+15u)&~15u)<=COACH_BANK_BYTES);
    if(!packet_fetch(dest,PAGE_SIZE+PAGE_MARGIN,coaches+off,PAGE_SIZE,n<PAGE_SIZE?n:0))
        assertf(false,"Trainer texture at %lu",(unsigned long)off);
    if(n<PAGE_SIZE)data_cache_hit_writeback(dest,PAGE_SIZE);
}
// The low two bits select the supplied open, shut or talking page. Mood
// changes are drawn into the existing cached portrait only on a cache miss.
// All the field faces use the same 64 x 32 projection, including Orange.
enum { PAGE_OPEN, PAGE_SHUT, PAGE_TALK };
static uint16_t face_ink(unsigned r,unsigned g,unsigned b) {
    return (r>>3)<<11 | (g>>3)<<6 | (b>>3)<<1 | 1;
}
static uint16_t half_ink(uint16_t a,uint16_t b) {
    return (((unsigned)a&0xf7bc)+((unsigned)b&0xf7bc))/2+1;
}

#include "held_breath.inc"

// Cissy squeezes both lids shut. The brows meet low over the nose and
// the shallow downward sweep of the lashes keeps the eyes looking tired.
static void cissy_sigh(uint16_t p[][FACE_W],bool exhale) {
    const uint16_t lash=face_ink(68,35,41),brow=face_ink(118,55,45);
    const uint16_t skin=p[10][31],crease=half_ink(skin,half_ink(skin,brow));
    for(int side=-1;side<=1;side+=2)for(int d=-8;d<=8;d++) {
        int x=side<0?19-d:44+d;
        for(int j=2;j<=19;j++)p[j][x]=skin;
        static const uint8_t arch[]={10,11,11,11,11,10,10,9,9,8,8,7,7,6,6,5,5};
        int y=arch[d+8];
        p[y][x]=d==8?half_ink(skin,brow):brow;
        if(d<5)p[y+1][x]=half_ink(skin,brow);
        if(d==-8)p[y-1][x]=crease;
        y=d<-4?14:d<0?15:16;
        if(d>=-6 && d<8) {
            p[y-2][x]=crease;
            p[y][x]=lash;
            if(d>=-3 && d<=6)p[y+1][x]=half_ink(skin,lash);
            if(d==7)p[y-1][x]=lash;
        }
    }
    // Briefly purse the lips on the out-breath, then settle into a frown.
    for(int x=24;x<=39;x++)for(int y=23;y<=28;y++)p[y][x]=p[y][x<32?23:40];
    uint16_t lip=face_ink(119,51,55);
    if(exhale) {
        for(int x=30;x<=33;x++)p[25][x]=lip;
        p[26][31]=p[26][32]=half_ink(skin,lip);
    } else for(int x=-4;x<4;x++) {
        int y=x<-2 || x>1?26:25;
        p[y][32+x]=lip;
        p[y==25?26:25][32+x]=half_ink(skin,lip);
    }
}

static void expression_ink(uint16_t *page,int role,int expr) {
    const int mood=expr>>2;
    const int frame=expr&3;
    bool talking=role==ACT_ORANGE && frame==PAGE_TALK;
    if(mood<=FACE_CLOSED && !talking)return;
    // Keep Danny's own relaxed brows and closed smile in the VS shot.
    if(role==ACT_COUNT+COACH_DANNY && mood==FACE_FOCUSED)return;
    uint16_t (*p)[FACE_W]=(uint16_t (*)[FACE_W])page;
    if(talking && mood!=FACE_SURPRISED) {
        // Orange's base atlas has a closed smile but no dialogue page.
        // Open the same mouth, leaving the nose and cheek tint untouched.
        for(int y=-2;y<=2;y++)for(int x=-5;x<=5;x++) {
            if(x*x+6*y*y<=27)
                p[25+y][32+x]=y>0?face_ink(222,100,86):face_ink(103,39,52);
        }
    }
    if((mood==FACE_JOY || mood==FACE_WINK) && role==ACT_ORANGE) {
        if(mood==FACE_WINK) {
            // The near eye closes into a lifted arc with a little outer lash.
            // Keep the other eye, cheek colour and hair from the open page.
            const uint16_t lash=face_ink(51,30,37);
            for(int i=-7;i<=7;i++) {
                int x=19+i;
                for(int y=10;y<=19;y++)p[y][x]=p[20][x];
                int y=14+(i*i+6)/16;
                p[y][x]=lash;
                p[y+1][x]=half_ink(lash,p[y+1][x]);
                if(i>4)p[y-1][x]=lash;
            }
        }
        // Preserve the eyes and nose from the open and blink pages.
        const uint16_t lip=face_ink(141,63,52),tongue=face_ink(236,118,94);
        for(int x=24;x<40;x++)for(int y=23;y<=28;y++)p[y][x]=p[y][x<32?23:40];
        for(int i=0;i<5;i++)for(int x=31-i;x<=32+i;x+=1+2*i) {
            p[i==4?24:25][x]=i==4?half_ink(p[24][x],lip):lip;
            if(i<3)p[26][x]=i==2?lip:tongue;
            if(i<2)p[27][x]=half_ink(p[27][x],lip);
        }
    } else if(mood==FACE_CHILLY && role==ACT_ORANGE) {
        // A little pursed exhale. Keep the nose and the cheek patches.
        for(int x=24;x<40;x++)for(int y=23;y<=28;y++)p[y][x]=p[y][x<32?23:40];
        const uint16_t lip=face_ink(139,63,50);
        for(int x=29;x<35;x++) {
            p[25][x]=x==29 || x==34?half_ink(p[25][x],lip):lip;
            if(x>=31 && x<=32)p[26][x]=half_ink(p[26][x],lip);
        }
    } else if(mood==FACE_WARM) {
        if(frame!=PAGE_TALK) {
            for(int x=24;x<40;x++)for(int y=23;y<=28;y++)p[y][x]=p[y][x<32?23:40];
            uint16_t lip=face_ink(149,64,58);
            for(int i=-4;i<=4;i++) {
                int y=i*i>9?24:25;
                p[y][32+i]=i*i>9?half_ink(p[y][32+i],lip):lip;
            }
        }
    } else if(mood>=FACE_WEARY && role==ACT_COUNT+COACH_CISSY) {
        cissy_sigh(p,mood==FACE_EXHALE);
    } else if(mood==FACE_GLANCE) {
        // Move the irises alone. Keep the original lids, brow and mouth.
        if(frame!=PAGE_SHUT)for(int y=12;y<=19;y++) {
            int shift=y==12 || y>=18?1:role==ACT_CROSS?3:2;
            for(int eye=0;eye<2;eye++) {
                int center=eye?44:19;
                for(int d=-5;d<=5;d++) {
                    int edge=6-(d<0?-d:d);
                    int x=center+d;
                    p[y][x]=p[y][x+(shift<edge?shift:edge)];
                }
            }
        }
    } else if(mood>FACE_CLOSED) {
        uint16_t ink=face_ink(56,30,42),lip=face_ink(120,46,46);
        if(frame!=PAGE_SHUT || mood==FACE_SMILE) {
            for(int i=-6;i<=6;i++)for(int side=-1;side<=1;side+=2) {
                int x=side<0?19-i:44+i;
                if(mood==FACE_SMILE) {
                    // The smiling eyes are curved upward on the closed
                    // page. Clear the old eyelids using the adjacent cheek.
                    for(int y=11;y<=19;y++)p[y][x]=p[20][x];
                    int y=14+(i*i+6)/14;
                    p[y][x]=ink;
                    p[y+1][x]=half_ink(ink,p[y+1][x]);
                } else if(mood==FACE_SURPRISED) {
                    // Raise brow and upper lash together without moving
                    // the catchlight or distorting the iris.
                    for(int y=4;y<=(role==ACT_IVY?15:12);y++)p[y][x]=p[y+2][x];
                } else if(mood==FACE_FOCUSED && role!=ACT_CROSS) {
                    // Drop the inner end of each eyebrow. Preserve the
                    // athlete's eye shape and the shading above the brow.
                    bool high=role==ACT_MOM || role==ACT_AIDE;
                    int base=high?5:role==ACT_IVY || role==ACT_COUNT+COACH_CISSY?8:6;
                    if(high)for(int j=3;j<=5;j++)p[j][x]=p[6][x];
                    int y=base-i/3;
                    p[y][x]=ink;
                    p[y-1][x]=half_ink(ink,p[y-1][x]);
                }
            }
        }
        // Keep the natural talking mouth for dialogue. A surprised face
        // holds the little O until the director changes the expression.
        if(frame!=PAGE_TALK || mood==FACE_SURPRISED) {
            for(int y=23;y<=28;y++)for(int x=24;x<=39;x++)
                p[y][x]=p[y][x<32?23:40];
            if(mood==FACE_SURPRISED) {
                for(int y=-2;y<=2;y++)for(int x=-3;x<=3;x++)
                    if(x*x+y*y<=7)p[25+y][32+x]=y>0?face_ink(212,100,87):ink;
            } else {
                int span=mood==FACE_SMILE?6:4;
                for(int i=-span;i<=span;i++) {
                    int y=mood==FACE_SMILE?26-(i*i+6)/12:25+(i*i>12);
                    p[y][32+i]=lip;
                    if(mood==FACE_SMILE)p[y+1][32+i]=half_ink(p[y+1][32+i],lip);
                }
            }
        }
    }
    data_cache_hit_writeback(page,4096);
}

// Keep the directed copy separate from the regular, indexed pages. Never
// draw a smile, wink or underwater cheek shading onto the source artwork.
static void player_expression(int expr) {
    static uint16_t page[FACE_W*FACE_H] __attribute__((aligned(16)));
    static int last=-1;
    if(read_player_face(page,expr,last,(expr&3)==PAGE_SHUT)) {
        if(expr&PAGE_BREATH) {
            holding_breath((uint16_t (*)[FACE_W])page);
            data_cache_hit_writeback(page,sizeof(page));
        } else expression_ink(page,ACT_ORANGE,expr);
        last=expr;
    }
    atlas_end();
    surface_t img=surface_make_linear(page,FMT_RGBA16,FACE_W,FACE_H);
    rdpq_tex_upload(TILE0,&img,NULL);
}

static unsigned expression_page(int role,int expr,int palette,const uint8_t *fabric) {
    int slot=-1;
    for(int k=0;k<ACTORS-1;k++) {
        if(look[k].who==role && look[k].expr==expr && look[k].palette==palette) {slot=k;break;}
        if(!look[k].used && (slot<0 || look[k].last<look[slot].last || look[k].who==role))slot=k;
        if(!look[k].used && look[k].who==role)break;
    }
    assert(slot>=0);
    const CoachAsset *a=kit(role);
    unsigned source=a?a->face:role;
    if(look[slot].who!=role || look[slot].expr!=expr) {
        unsigned frame=expr&3;
        if(a && !a->face)fetch_portrait(cloth[slot][0],a,frame);
        else fetch_fabric(cloth[slot][0],source,frame);
        expression_ink(cloth[slot][0],role,expr);
    }
    if(look[slot].who!=role || look[slot].palette!=palette) {
        if(a && !a->face)fetch_portrait(cloth[slot][1],a,3);
        else if(a) {
            // The RDP may still sample this page after the RSP has
            // finished the mesh. Keep it in the expression cache.
            int from=fabric_slot(role);
            if(from<0)memcpy(cloth[slot][1],fabric,4096);
            else if(from!=slot)memcpy(cloth[slot][1],cloth[from][1],4096);
            data_cache_hit_writeback(cloth[slot][1],4096);
        } else fetch_fabric(cloth[slot][1],source,3+palette);
    }
    look[slot].who=role;look[slot].expr=expr;look[slot].palette=palette;
    look[slot].used=true;look[slot].last=++age;
    return slot;
}
void actors_init(void) {
    // These caches are only used after the Expansion Pak check. Keep
    // them out of the boot image so the 4 MiB notice can always run.
    if(!mesh_cache) {
        _Static_assert(!(WARDROBE%16) && !(sizeof(ActorPages)%16),"PI alignment");
        size_t bytes=WARDROBE+(ACTORS-1)*sizeof(ActorPages)+FIELD_IDLE_SLOTS*sizeof(FieldIdle);
        mesh_cache=memalign(16,bytes);
        assert(mesh_cache);
        wardrobe=mesh_cache;
        cloth=(ActorPages *)(mesh_cache+WARDROBE);
        idle=(FieldIdle *)(cloth+ACTORS-1);
        memset(idle,0,FIELD_IDLE_SLOTS*sizeof(*idle));
    }
    _Static_assert(sizeof(actor_assets)/sizeof(*actor_assets)==ACT_COUNT,"NPC directory");
    coaches=dfs_rom_addr("coaches.bin");
    assert(coaches && dfs_rom_size("coaches.bin")==COACH_BANK_BYTES);
    people=dfs_rom_addr("people.bin");
    if(!cast_open(&people_index,people,dfs_rom_size("people.bin")))
        assertf(false,"Missing or invalid cast bank");
    key_bank=dfs_rom_addr("motion.bin");
    unsigned frames=clips[MOTIONS-1].first+clips[MOTIONS-1].steps+1;
    if(!actor_index(&frame_index,key_bank,dfs_rom_size("motion.bin"),frames))
        assertf(false,"Missing or invalid actor motion bank");
    memset(loaded,0,sizeof(loaded));
    prepare(hero_mesh); prepare(hero_far); prepare(hero_close); prepare(hero_wide);
    prepare(coral_eye);prepare(sea_ruby);
}
static uint8_t face_override[ACT_COUNT+COACH_COUNT+1];
static float cissy_loss_time;
static float badge_reach;
void actor_expression(int role,ActorExpression expression) {
    assert((unsigned)role<sizeof(face_override) && (unsigned)expression<=FACE_EXHALE);
    assert(expression<FACE_WEARY || role==ACT_COUNT+COACH_CISSY);
    face_override[role]=expression;
}
void actor_cissy_loss(float elapsed) {
    cissy_loss_time=elapsed;
    actor_expression(ACT_COUNT+COACH_CISSY,elapsed>=.13f && elapsed<.61f?FACE_EXHALE:FACE_WEARY);
}
void actor_badge(float reach) {
    badge_reach=reach;
    if(reach>.57f)actor_expression(ACT_ORANGE,FACE_JOY);
}
void actors_begin(void) {
    actors_begin_cast(mesh_cache,WARDROBE);
}
void actors_begin_cast(void *cache,unsigned bytes) {
    // A dedicated portrait scene can borrow the empty stage's model
    // storage. Drop its tags as soon as we return to the field cache.
    if(wardrobe!=cache || wardrobe_bytes!=bytes) {
        assert(cache && !((uintptr_t)cache&15));
        memset(mesh_tag,0,sizeof(mesh_tag));
        wardrobe=cache;
        wardrobe_bytes=bytes;
    }
    badge_reach=0;
    crowded_field=false;
    memset(face_override,FACE_AUTO,sizeof(face_override));
    memset(issued,0,sizeof(issued));
    for(int i=0;i<ACTORS-1;i++)look[i].used=false;
    light_ink(light.actor,light.bounce);
    instance=0;
    rdpq_mode_alphacompare(0);
    rdpq_mode_filter(FILTER_BILINEAR);
}

void actors_begin_field(unsigned count) {
    actors_begin();
    crowded_field=count>=4;
}

// The field can queue seven characters. Reserve the last matrix slot
// for a single reflected silhouette until those commands have run.
void actors_begin_reflection(void) {
    actors_begin();
    instance=ACTORS-1;
}

// Blend local rotations in the same hemisphere before walking the skeleton.
// The generated keys already choose the shortest arc within each clip.
static void sample_bones(Transform *out,int id,float t,float weight,int begin,int end) {
    if(weight<.001f) return;
    float at=fminf(1.f,fmaxf(0,t))*clips[id].steps;
    int i=(int)at;
    if(i>=clips[id].steps) i--;
    float b=at-i,a=1-b;
    FramePair frames=keys_for(clips[id].first+i);
    const Key *key=frames.key,*next=frames.next;
    for(int j=begin;j<end;j++) {
        float q[4];
        for(int k=0;k<4;k++) q[k]=(key[j].q[k]*a+next[j].q[k]*b)*(1.f/16384);
        if(weight>.999f) {
            for(int k=0;k<4;k++) out[j].q[k]=q[k];
            for(int k=0;k<3;k++) out[j].p[k]=(key[j].p[k]*a+next[j].p[k]*b)*(1.f/4096);
        } else {
            float d=0;
            for(int k=0;k<4;k++) d+=out[j].q[k]*q[k];
            float w=d<0?-weight:weight;
            for(int k=0;k<4;k++) out[j].q[k]=out[j].q[k]*(1-weight)+q[k]*w;
            for(int k=0;k<3;k++) {
                float r=(key[j].p[k]*a+next[j].p[k]*b)*(1.f/4096);
                out[j].p[k]+=(r-out[j].p[k])*weight;
            }
        }
    }
}

static void sample(Transform *out,int id,float t,float weight) {
    sample_bones(out,id,t,weight,0,BONES);
}

static float cycle(float t,int id) {
    float v=t/clips[id].seconds;
    return v-floorf(v);
}

// Extend the opposite hand as a knee rises. Blend from/to a planted
// stance, reusing the walk cycle's foot roll, shoulders and ponytail.
static void climb_pose(Transform *p,const Game *g) {
    float k=fminf(1,5*fminf(g->climb,1-g->climb));
    float turn=g->phase*.15915494f;
    sample(p,MOTION_IDLE,cycle(g->time,MOTION_IDLE),1);
    sample(p,MOTION_WALK,turn-floorf(turn),k);
    // Follow the visible stone treads above the underlying terrain.
    p[BONE_ROOT].p[1]+=.28f*sinf(3.14159265f*(1-g->climb));
    p[BONE_SPINE].q[0]+=.092f*k;
    p[BONE_HEAD].q[0]-=.159f*k;
    float wave=cosf(g->phase);
    for(int i=0;i<2;i++) {
        int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
        int leg=i?BONE_THIGH_R:BONE_THIGH_L;
        float reach=.5f+(i?-.5f:.5f)*wave;
        float *q=p[arm].q;
        q[0]+=k*(-.51f-.37f*reach-q[0]);
        q[3]+=k*(.86f-.39f*reach-q[3]);
        p[i?BONE_SHOULDER_L:BONE_SHOULDER_R].p[1]+=.055f*k*reach;
        p[arm+1].q[0]-=k*(.35f-.22f*reach);
        p[leg].q[0]-=.30f*k*reach;
        p[leg+1].q[0]+=.30f*k*reach;
    }
}

#include "navel_gym_pose.inc"
#include "riding.inc"
#include "fishing.h"
#include "fishing_pose.inc"
#include "strength_pose.inc"

// Feet keep taking real steps. Blend the spine and the two planted hands
// together only for as long as the player keeps up with the sliding stone.
static void brace_pose(Transform *p,const Game *g) {
    float k=g->strength.brace;
    for(int i=BONE_SPINE;i<=BONE_HAND_L;i++) {
        const int16_t *b=brace[i-BONE_SPINE];
        float dot=0;
        for(int j=0;j<4;j++)dot+=b[j]*p[i].q[j];
        float w=(dot<0?-k:k)/16384;
        for(int j=0;j<4;j++)p[i].q[j]=(1-k)*p[i].q[j]+w*b[j];
        for(int j=0;j<3;j++)p[i].p[j]=(1-k)*p[i].p[j]+k*b[j+4]/4096;
    }
    p[BONE_SPINE].q[0]+=k*.023f*cosf(2*g->phase);
    p[BONE_HEAD].q[0]-=k*.019f*cosf(2*g->phase);
}

static void rod_stance(Transform *p,const Game *g,bool angler) {
    RodPose key=angler?waiting_rod(g->time):rod_pose(g);
    sample(p,MOTION_BREATHING,cycle(g->time,MOTION_BREATHING),1);
    for(int i=BONE_SPINE;i<=BONE_HAND_L;i++) {
        const int16_t *a=fishing_keys[key.from][i-BONE_SPINE];
        const int16_t *b=fishing_keys[key.to][i-BONE_SPINE];
        int dot=0;
        for(int j=0;j<4;j++)dot+=a[j]*b[j];
        for(int j=0;j<4;j++)
            p[i].q[j]=((1-key.mix)*a[j]+key.mix*(dot<0?-b[j]:b[j]))*(1.f/16384);
        for(int j=0;j<3;j++)
            p[i].p[j]=((1-key.mix)*a[j+4]+key.mix*b[j+4])*(1.f/4096);
    }
    float work=!angler && g->fishing.bite && !g->fishing.landing?1.f:.12f;
    p[BONE_HAND_L].q[0]+=.17f*work*sinf(13*g->time);
    p[BONE_FOREARM_L].q[0]+=.044f*work*cosf(13*g->time);
    p[BONE_PONYTAIL].q[0]-=.057f*sinf(4*g->time)+.22f*key.bend;
    p[BONE_HEAD].q[0]+=.012f*sinf(3.2f*g->time);
    p[BONE_THIGH_R].q[0]+=.09f;
    p[BONE_SHIN_R].q[0]-=.13f;
    p[BONE_THIGH_L].q[0]-=.09f;
}
// Both wrists and the elbow pole are solved in tools/riding.py. Keep the
// grip fixed while the legs trail in the water or under the flying partner.
static void ride_grip(Transform *p,int pose,float k) {
    if(k<1)sample(p,MOTION_JUMP,.45f+.33f*k,1);
    for(int i=0;i<BONES;i++) {
        const int16_t *v=riding_pose[pose][i];
        if(k>=1) {
            for(int j=0;j<4;j++)p[i].q[j]=v[j]*(1.f/16384);
            for(int j=0;j<3;j++)p[i].p[j]=v[4+j]*(1.f/4096);
        } else {
            float d=0;
            for(int j=0;j<4;j++)d+=p[i].q[j]*v[j];
            float amount=k*(d<0?-1.f:1.f)/16384;
            for(int j=0;j<4;j++)p[i].q[j]=(1-k)*p[i].q[j]+amount*v[j];
            for(int j=0;j<3;j++)p[i].p[j]=(1-k)*p[i].p[j]+k*v[4+j]*(1.f/4096);
        }
    }
}
static void lapras_pose(Transform *p,const Game *g) {
    float k=g->mount.kind==RIDE_DIVE?1:g->mount.blend;
    ride_grip(p,GRIP_SHELL,k);
    float t=g->mount.clock;
    p[BONE_SPINE].q[0]+=k*(.013f*sinf(3*t)+.036f*g->ride);
    p[BONE_HEAD].q[0]-=k*(.023f+.026f*sinf(2.16f*t));
    p[BONE_HEAD].q[1]-=k*.24f*g->bank;
    p[BONE_PONYTAIL].q[0]-=k*(.16f*g->ride+.049f*sinf(5.3f*t));
    p[BONE_PONYTAIL].q[2]-=k*.22f*g->bank;
    for(int j=0;j<2;j++) {
        int shin=j?BONE_SHIN_L:BONE_SHIN_R;
        p[shin].q[0]+=k*.054f*sinf(t*3.2f+j*1.97f);
        p[shin+1].q[0]-=k*.036f*sinf(t*3.2f+j*1.97f);
    }
}
static void swim_pose(Transform *p,const Game *g) {
    float speed=g->ride;
    float beat=g->mount.clock*5.8f+g->phase*.61f;
    float k=g->mount.kind==RIDE_DIVE?1:g->mount.blend;
    ride_grip(p,GRIP_TRAIL,k);
    p[BONE_ROOT].p[1]+=k*(.019f*sinf(beat*2)+.021f*speed);
    p[BONE_HEAD].q[1]-=k*.115f*g->bank;
    p[BONE_PONYTAIL].q[0]+=k*(.45f+.09f*sinf(beat));
    p[BONE_PONYTAIL].q[1]+=k*.21f*g->bank;
    for(int i=0;i<2;i++) {
        int leg=i?BONE_THIGH_L:BONE_THIGH_R;
        float side=i?k:-k;
        p[leg].q[0]+=side*sinf(beat)*(.075f+.13f*speed);
        p[leg+1].q[0]+=side*.10f*cosf(beat);
        p[leg+2].q[0]+=.093f*side*sinf(beat-1.f);
    }
}

static void sky_grip(Transform *p,const Game *g) {
    bool bar=g->mount.rig==MOUNT_GLIDER;
    float t=g->mount.clock,wind=g->ride;
    ride_grip(p,bar?GRIP_GLIDE:GRIP_CARRY,1);
    p[BONE_NECK].q[0]+=.02f*sinf(t*2.6f);
    p[BONE_HEAD].q[1]-=.214f*g->bank;
    p[BONE_PONYTAIL].q[0]+=(bar?.295f:-.11f)+.075f*sinf(t*6.61f);
    p[BONE_PONYTAIL].q[2]-=.247f*g->bank;
    if(!bar)p[BONE_UPPER_ARM_L].q[2]+=.18f*wind+.126f*sinf(t*1.83f);
    for(int i=0;i<2;i++) {
        int leg=i?BONE_THIGH_L:BONE_THIGH_R;
        float sign=i?1:-1;
        p[leg].q[0]+=.085f*sign*sinf(t*3.12f)+(bar?0:.183f*wind);
        p[leg].q[2]+=.19f*g->bank;
        p[leg+1].q[0]+=.065f*sign*cosf(t*3.12f);
    }
}

// Plant the leading foot, flex the other knee and balance on the slide.
// The lagging wrist and the loose braid follow the weight shift.
static void ice_stance(Transform *p,const Game *g) {
    float k=g->ice_balance;
    float rock=sinf(g->time*5.2f),sway=sinf(g->time*5.2f-.72f);
    p[BONE_ROOT].p[1]-=.042f*k;
    p[BONE_HIPS].q[1]+=.071f*k;
    p[BONE_SPINE].q[0]+=.117f*k;
    p[BONE_SPINE].q[2]+=.054f*k*rock;
    p[BONE_HEAD].q[0]-=.106f*k;
    p[BONE_HEAD].q[1]-=.078f*k;
    p[BONE_PONYTAIL].q[0]-=(.25f+.06f*sway)*k;
    p[BONE_PONYTAIL].q[2]+=.085f*k*sway;
    for(int i=0;i<2;i++) {
        int leg=i?BONE_THIGH_L:BONE_THIGH_R;
        int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
        float s=i?1:-1;
        p[leg].q[0]-=k*(i?.22f:.037f);
        p[leg].q[2]+=k*s*.069f;
        p[leg+1].q[0]+=k*(i?.206f:.245f);
        p[leg+2].q[0]+=k*(i?.02f:-.101f);
        p[arm].q[0]-=k*s*.19f;
        p[arm].q[2]+=k*(s*.443f-.091f*rock);
        p[arm+1].q[0]-=k*(.09f+.046f*s*sway);
        p[arm+2].q[2]+=k*(.072f*sway-.08f*s);
    }
}

// Underwater, the root, hips and feet keep moving even when an arm
// stops sculling to hand off a ball. The release socket uses this same
// clock and pose. Blend both ends of the upper-body action into the swim.
static void underwater_battle(Transform *p,const Game *g) {
    sample(p,MOTION_TREAD_WATER,cycle(g->time,MOTION_TREAD_WATER),1);
    bool casting=g->throw_ball>=0;
    int action=casting?MOTION_SEND_OUT:MOTION_BATTLE_ORDER;
    float t=casting?g->throw_ball/clips[action].seconds:g->gesture;
    if(t<=0 || t>=1)return;
    float w=fminf(1,fminf(t,1-t)*(casting?6.f:5.f));
    sample_bones(p,action,t,w*w*(3-2*w),BONE_SPINE,BONE_THIGH_R);
}

static void animate(Transform *p,const Game *g,int role,bool speaking,float dir,float step) {
    float t=g->time+role*.71f;
    if(g->seat>0) {
        // The transition ends in a stable rest. Breathe and turn the
        // upper body toward a visitor without rotating the legs.
        sample(p,MOTION_SIT_DOWN,g->seat,1);
        float mix=g->seat*g->seat*(3-2*g->seat);
        p[BONE_SPINE].q[0]+=.012f*sinf(t*2.21f)*mix;
        p[BONE_CHEST].q[1]+=.154f*g->gaze*mix;
        p[BONE_HEAD].q[1]+=(.345f*g->gaze+.053f*sinf(t*1.13f))*mix;
        p[BONE_HEAD].q[0]+=(.022f*sinf(t*2.06f)-(speaking?.115f:.016f))*mix;
        p[BONE_PONYTAIL].q[0]+=.053f*sinf(t*1.95f)*mix;
        return;
    }
    if(!role && g->at_desk) {
        sample(p,MOTION_WAKE_AT_DESK,g->desk_pose,1);
        p[BONE_SPINE].q[0]+=.012f*sinf(t*2.21f);
        p[BONE_HEAD].q[1]+=g->gaze*.5f;
        p[BONE_HEAD].q[0]-=.045f*g->desk_pose;
        return;
    }
    if(role==ACT_IVY && g->professor) {
        if(g->pocket>0)sample(p,MOTION_IVY_POCKET,g->pocket,1);
        else sample(p,MOTION_IVY_TOSS,g->gesture,1);
        p[BONE_SPINE].q[0]+=.012f*sinf(t*2.43f);
        p[BONE_HEAD].q[1]+=g->gaze*.5f;
        p[BONE_HEAD].q[0]+=.016f*sinf(t*3.84f)+.106f*(1-g->desk_pose);
        return;
    }
    if(!role && !g->challenge && navel_gym_clinging(g)) {
        navel_gym_pose(p,g);
        return;
    }
    if(!role && g->climb && !g->sailing) {
        climb_pose(p,g);
    } else if(!role && g->underwater && g->challenge) {
        underwater_battle(p,g);
    } else if(g->challenge) {
        if(g->throw_ball>=0) {
            sample(p,MOTION_SEND_OUT,g->throw_ball/clips[MOTION_SEND_OUT].seconds,1);
            float settle=fminf(1,fmaxf(0,(g->throw_ball-2.75f)*4));
            if(settle>0)sample(p,MOTION_BATTLE_GUARD,cycle(t,MOTION_BATTLE_GUARD),settle);
        } else {
            sample(p,MOTION_BATTLE_GUARD,cycle(t,MOTION_BATTLE_GUARD),1);
            if(g->gesture>0 && g->gesture<1)sample(p,MOTION_BATTLE_ORDER,g->gesture,1);
        }
    } else if(role) {
        int state=speaking?MOTION_TALK:MOTION_IDLE;
        sample(p,state,cycle(t,state),1);
        if(g->direction==CUT_EAST) {
            if(step>0)sample(p,MOTION_WALK,g->npc_phase,step);
        } else if(step>0)sample(p,MOTION_WALK,fmodf(step,1.f),.98f);
        else if(g->npc_stride>0 && (!g->guest || g->guest==role))sample(p,MOTION_WALK,g->npc_phase,g->npc_stride);
        if(speaking && g->wave_time>0) sample(p,MOTION_WAVE,1-g->wave_time/1.84f,.96f);
        if(role==ACT_CROSS && g->cross_turn>0) {
            p[BONE_HEAD].q[1]-=.451f*g->gaze;
            p[BONE_HEAD].q[0]+=.052f*g->gaze;
            p[BONE_NECK].q[1]-=.103f*g->gaze;
            p[BONE_CHEST].q[1]-=.112f*g->gaze*g->gaze;
        }
    } else if(g->mount.kind>=RIDE_COVE && g->mount.alert>1.84f) {
        sample(p,MOTION_PICK_UP,(2.8f-g->mount.alert)/.96f,1);
    } else if (g->gathering) {
        bool berry=spots[g->dialog].type==BERRY;
        sample(p,berry?MOTION_PICK_BERRY:MOTION_PICK_UP,g->reach,1);
        if(g->reach<0) {
            float step=1+g->reach/STEP_TO_PICKUP;
            float dist=sqrtf(g->step_x*g->step_x+g->step_z*g->step_z);
            float k=fminf(1,dist*1.55f);
            sample(p,MOTION_WALK,.25f+.50f*step,k*sinf(step*3.14159265f));
        }
    } else if (g->mount.kind==RIDE_FLY && (g->mount.rig==MOUNT_GLIDER || g->mount.rig==MOUNT_CARRY)) {
        sky_grip(p,g);
    } else if (g->mount.tow && (g->mount.kind==RIDE_SURF || g->mount.kind==RIDE_DIVE)) {
        swim_pose(p,g);
    } else if ((g->mount.kind==RIDE_SURF || g->mount.kind==RIDE_DIVE) &&
               (g->mount.species==BD_LAPRAS || g->mount.species==BD_LAPRAS_PARTNER)) {
        lapras_pose(p,g);
    } else if (g->mount.kind>=RIDE_SURF && g->mount.kind<=RIDE_DIVE &&
               g->mount.rig!=MOUNT_TANDEM && g->mount.rig!=MOUNT_COINS) {
        // Start at the seated pose. Open the knees around the saddle,
        // bring the wrists forward, and counter-lean through a bank.
        float k=g->mount.kind==RIDE_SURF?g->mount.blend:1;
        bool deep=g->mount.kind==RIDE_DIVE;
        float grip=(deep?.90f:.32f)+g->ride*.47f;
        if(k<1)sample(p,MOTION_JUMP,.45f+.33f*k,1);
        sample(p,MOTION_SIT_DOWN,1,k);
        p[BONE_ROOT].p[1]-=.45f*k;
        p[BONE_ROOT].p[2]-=.077f*k;
        p[BONE_SPINE].q[0]+=grip*.16f*k;
        p[BONE_CHEST].q[0]+=grip*.07f*k;
        p[BONE_HEAD].q[0]-=grip*.16f*k;
        p[BONE_HEAD].q[1]-=g->bank*.16f*k;
        p[BONE_SPINE].q[2]+=.09f*g->bank*k;
        p[BONE_PONYTAIL].q[0]-=(.08f*grip+.075f*sinf(t*4.6f))*k;
        bool wide=g->mount.kind==RIDE_FLY && g->mount.rig==MOUNT_BACK;
        bool slow=g->mount.kind==RIDE_SURF &&
                  (g->mount.species==BD_SLOWPOKE || g->mount.species==BD_SLOWPOKE_GALAR);
        for(int i=0;i<2;i++) {
            int leg=i?BONE_THIGH_L:BONE_THIGH_R;
            int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
            float side=i?1:-1;
            if(slow) {
                p[leg].q[0]-=.055f*k;
                p[leg+1].q[2]+=side*.28f*k;
            }
            p[leg].q[1]+=side*(slow?.48f:wide?.45f:.34f)*k;
            p[leg].q[2]+=side*(slow?.57f:wide?.33f:.26f)*k;
            p[leg+1].q[0]+=.083f*k;
            p[arm].q[0]-=grip*.27f*k;
            p[arm].q[2]+=side*.08f*k;
            p[arm+1].q[0]+=grip*.08f*k;
        }
    } else if ((g->sailing && g->mount.kind<RIDE_COVE) || g->mount.kind==RIDE_BOARD || g->mount.landing) {
        float phase=cycle(t,MOTION_SURF);
        float k=g->mount.kind==RIDE_SURF?g->mount.blend:1;
        sample(p,MOTION_SURF,phase,k);
        sample(p,MOTION_SURF_RIDE,phase,g->ride*k);
        // Look through the turn. Let the back hand and hair trail it,
        // leaving both planted legs in the board's coordinate system.
        p[BONE_SPINE].q[2]-=.064f*g->bank;
        p[BONE_CHEST].q[1]+=.069f*g->bank;
        p[BONE_HEAD].q[1]+=.15f*g->bank;
        p[BONE_HEAD].q[2]+=.096f*g->bank;
        p[BONE_PONYTAIL].q[2]-=.24f*g->bank;
        p[BONE_UPPER_ARM_R].q[2]+=.22f*g->bank;
        p[BONE_UPPER_ARM_L].q[2]+=.16f*g->bank;
        float slide=board_slide(g);
        if(slide>0) {
            // Keep looking down the line as the hips turn with the deck.
            p[BONE_SPINE].q[1]-=.113f*slide;
            p[BONE_CHEST].q[1]-=.185f*slide;
            p[BONE_NECK].q[1]-=.186f*slide;
            p[BONE_HEAD].q[1]-=.247f*slide;
            p[BONE_UPPER_ARM_R].q[2]-=.19f*slide;
            p[BONE_UPPER_ARM_L].q[2]+=.18f*slide;
            p[BONE_PONYTAIL].q[2]+=.28f*slide;
        }
        if(rail_transfer(g)) {
            float air=4*g->hop*(1-g->hop);
            float flick=air*(2*g->hop-1);
            p[BONE_THIGH_R].q[0]-=.21f*air+.22f*flick;
            p[BONE_SHIN_R].q[0]+=.38f*air;
            p[BONE_THIGH_L].q[0]-=.26f*air-.18f*flick;
            p[BONE_SHIN_L].q[0]+=.43f*air;
            p[BONE_UPPER_ARM_R].q[2]-=.21f*air;
            p[BONE_UPPER_ARM_L].q[2]+=.18f*air;
            p[BONE_HEAD].q[0]+=.14f*air;
            p[BONE_PONYTAIL].q[0]-=.53f*flick;
        }
        if(riding_circuit(g) && g->mount.alert>RAIL_GRAB_SECONDS-.42f) {
            float f=(RAIL_GRAB_SECONDS-g->mount.alert)/.42f;
            float reach=fminf(1,f*4)*(1-f*f);
            p[BONE_UPPER_ARM_R].q[0]-=.20f*reach;
            p[BONE_UPPER_ARM_R].q[2]-=.51f*reach;
            p[BONE_HEAD].q[0]+=.10f*reach;
            p[BONE_HEAD].q[1]-=.23f*reach;
        }
    } else if (g->spin.direction) {
        const Spin *s=&g->spin;
        if (s->brake && s->stop>=s->brake) {
            sample(p,MOTION_PEACE_SIGN,(s->stop-s->brake)/SPIN_POSE_SECONDS,1);
        } else {
            float mix=fminf(1,s->time*7.5f);
            if (mix<1) sample(p,MOTION_RUN,g->phase*.15915494f,1);
            float phase=cycle(s->time,MOTION_SPIN);
            float speed=s->brake?1-s->stop/s->brake:1;
            if(phase>.5f) phase-=1;
            phase*=speed;
            sample(p,MOTION_SPIN,phase<0?1+phase:phase,mix);
            // Reverse the loose equipment with the turn, keeping the
            // final right-handed gesture independent of spin direction.
            p[BONE_PONYTAIL].q[1]*=s->direction*speed;
            p[BONE_PONYTAIL].q[2]*=s->direction*speed;
            p[BONE_DAYPACK].q[1]*=s->direction*speed;
        }
    } else if (g->hop>.16f && g->hop<.84f) {
        sample(p,MOTION_JUMP,1-g->hop,1);
    } else {
        float move=g->stride>.998f?1:g->stride;
        float gait=g->gait>.998f?1:g->gait;
        float phase=g->phase*.15915494f;
        if(!role && step<0) {
            // Field partners supply a reversible step as Orange makes
            // room, without turning her back or moving her collision body.
            phase=-step;
            gait=0;
            move=fmaxf(move,sinf(phase*3.14159265f));
        }
        if (move<.999f) {
            int state=g->dialog>=0?MOTION_BREATHING:MOTION_IDLE;
            sample(p,state,cycle(t,state),1);
            if(g->long_idle_mix>.001f && g->idle_variant<IDLE_VARIANTS && g->dialog<0) {
                static const uint8_t rest[IDLE_VARIANTS]={
                    [FIX_HAIR]=MOTION_LONG_IDLE,
                    [HANDS_ON_HIPS]=MOTION_HANDS_ON_HIPS,
                    [WRISTBAND]=MOTION_WRISTBAND
                };
                sample(p,rest[g->idle_variant],g->long_idle,g->long_idle_mix);
            }
        }
        if(move>.001f) {
            // With a fully extended stride only one cycle needs decoding.
            if(gait<.999f) sample(p,MOTION_WALK,phase,move);
            sample(p,MOTION_RUN,phase,gait*move);
        }
        // Let the current stride push off and blend back into a planted
        // foot over the first and final two frames at 30 Hz.
        if (g->hop>0)
            sample(p,MOTION_JUMP,1-g->hop,fminf(1,fminf(g->hop,1-g->hop)*6.25f));
        if(g->pickup_time>0 && g->dialog>=0)
            sample(p,MOTION_FOUND,1-g->pickup_time/1.12f,1);
    }
    // Lift the chin just enough for an overhead camera, preserving the
    // hand position in each long idle.
    float look=fmaxf(0,cosf(dir-g->yaw));
    if(!role && g->mount.kind==RIDE_DIVE) {
        // Follow the underwater portrait camera with a slight head turn.
        float q=g->mount.portrait;
        bool shell=g->mount.species==BD_LAPRAS || g->mount.species==BD_LAPRAS_PARTNER;
        p[BONE_HEAD].q[1]-=(shell?.615f:.374f)*q;
        p[BONE_HEAD].q[0]-=.04f*q;
        p[BONE_PONYTAIL].q[0]-=.14f+.083f*sinf(t*2.1f);
    } else if(role || !g->gathering)
        p[BONE_HEAD].q[0]-=.109f*look*fminf(1,g->tilt*1.9f)*(role?1:1-g->long_idle_mix);
    if(!role && g->flight.active) {
        float lift=g->flight.look;
        p[BONE_SPINE].q[0]-=.038f*lift;
        p[BONE_NECK].q[0]-=.076f*lift;
        p[BONE_HEAD].q[0]-=.172f*lift;
        p[BONE_HEAD].q[1]+=.42f*g->flight.turn;
        p[BONE_PONYTAIL].q[0]+=.225f*lift;
    }
    if (!role && g->spin.stop>g->spin.brake) {
        float k=fminf(1,(g->spin.stop-g->spin.brake)*5);
        float wide=fmaxf(0,(g->distance-DEFAULT_DISTANCE)/(HIGH_DISTANCE-DEFAULT_DISTANCE));
        p[BONE_HEAD].q[0]-=k*fminf(.29f,.19f*wide+.22f*fmaxf(0,g->tilt-.31f));
        p[BONE_PONYTAIL].q[1]*=k;
        p[BONE_PONYTAIL].q[2]*=k;
        p[BONE_DAYPACK].q[1]*=k;
    }
}

void actor_grip(const Game *g,float *x,float *y,float *z) {
    float t=fminf(31.999f,fmaxf(0,g->reach*32));
    int i=(int)t;
    const int16_t (*p)[3]=held_item[spots[g->dialog].type==BERRY];
    float a=(1-(t-i))/4096,b=(t-i)/4096;
    float u=a*p[i][0]+b*p[i+1][0],v=a*p[i][2]+b*p[i+1][2];
    float c=cosf(g->facing),s=sinf(g->facing);
    *x=g->x+u*c+v*s;
    *y=a*p[i][1]+b*p[i+1][1];
    *z=g->z+v*c-u*s;
}

#include "cissy_pose.inc"
#include "cold_pose.inc"
#include "danny_pose.inc"
#include "looker_pose.inc"
#include "namba_pose.inc"
#include "quackenpoker_pose.inc"
#include "badge_pose.inc"

// Keep the left hand on the hip. The attachment and all three fingertips
// travel with the wrist through the reach, breathing and the return.
static void badge_pose(Transform *p,const Game *g,float k) {
    Transform show[BONES];
    sample(show,MOTION_PEACE_SIGN,.50f+.092f*sinf(2.8f*g->time),1);
    static const int arm[]={BONE_SHOULDER_R,BONE_UPPER_ARM_R,BONE_FOREARM_R,BONE_HAND_R};
    for(int j=0;j<4;j++) {
        for(int i=0;i<4;i++)show[arm[j]].q[i]=show_badge[j].q[i]*(1.f/16384);
        for(int i=0;i<3;i++)show[arm[j]].p[i]=show_badge[j].p[i]*(1.f/4096);
    }
    show[BONE_HEAD].q[0]+=.123f;
    show[BONE_HEAD].q[1]+=.021f;
    show[BONE_HAND_R].q[1]+=.020f*sinf(3.2f*g->time);
    for(int j=0;j<BONES;j++) {
        float dot=0;
        for(int i=0;i<4;i++)dot+=p[j].q[i]*show[j].q[i];
        float w=dot<0?-k:k;
        for(int i=0;i<4;i++)p[j].q[i]=p[j].q[i]*(1-k)+show[j].q[i]*w;
        for(int i=0;i<3;i++)p[j].p[i]+=(show[j].p[i]-p[j].p[i])*k;
    }
}

static void chest_pose(Transform *local,const Key *arm,float mix) {
    mix=fminf(1,mix);
    mix=mix*mix*(3-2*mix);
    for(int j=BONE_SHOULDER_R;j<=BONE_HAND_L;j++) {
        const Key *target=&arm[j-BONE_SHOULDER_R];
        Transform *p=&local[j];
        float dot=0;
        for(int k=0;k<4;k++)dot+=p->q[k]*target->q[k];
        float a=(dot<0?-mix:mix)/16384;
        for(int k=0;k<4;k++)p->q[k]=p->q[k]*(1-mix)+a*target->q[k];
        for(int k=0;k<3;k++)p->p[k]=p->p[k]*(1-mix)+mix*target->p[k]/4096;
    }
}

static bool cold_rest(const Game *g) {
    return g->idle_variant==COLD_IDLE && g->long_idle_mix>.001f &&
           navel_cold(g->area) && !g->challenge && !g->versus && !g->seat &&
           !g->direction && !g->climb && !g->fishing.rod && !g->spin.direction &&
           !g->sailing && !g->assist.kind && !g->portal && g->dialog<0;
}

// Fold in front of the shirt before reaching across. The shoulders
// move together with the chest, keeping each hand on the opposite arm.
static void cold_pose(Transform *p,const Game *g) {
    float t=g->long_idle*COLD_SECONDS;
    float in=fminf(t,COLD_SECONDS-t);
    float w=g->long_idle_mix*(1-g->stride);
    float reach=fminf(1,in*3.7f)*w;
    float hug=fminf(1,fmaxf(0,(in-.19f)*2.62f))*w;
    if(reach<=0)return;
    chest_pose(p,cold_reach,reach);
    if(hug>0)chest_pose(p,cold_hug,hug);
    float k=hug*hug*(3-2*hug);
    // Two short huddles, the second smaller. A lagging ponytail carries
    // the motion after the head comes to rest. The feet stay planted.
    float a=fmaxf(0,1-fabsf(t-.96f)*2.70f);
    float b=fmaxf(0,1-fabsf(t-1.71f)*3.03f);
    float pulse=(a*(2-a)+.76f*b*(2-b))*k;
    float bob=pulse*sinf(t*35.2f),rock=pulse*cosf(t*35.2f);
    p[BONE_SPINE].q[0]+=.047f*k+.013f*bob;
    p[BONE_CHEST].q[0]+=.034f*k+.014f*bob;
    p[BONE_CHEST].q[1]+=.033f*rock;
    p[BONE_CHEST].q[2]+=.016f*bob;
    p[BONE_CHEST].p[1]+=.018f*k+.014f*bob;
    p[BONE_NECK].q[0]-=.033f*k;
    p[BONE_HEAD].q[0]+=.023f*k+.020f*pulse+.014f*rock;
    p[BONE_HEAD].q[2]-=.054f*k+.016f*rock;
    p[BONE_PONYTAIL].q[0]-=.057f*k+.048f*rock;
    p[BONE_PONYTAIL].q[2]+=.048f*bob;
    for(int j=BONE_SHOULDER_R;j<=BONE_SHOULDER_L;j++)
        p[j].p[1]+=.010f*bob+.007f*pulse;
}

// Release the upper-body stance as the trainer reaches for a ball or
// points. Legs, breathing and head turns keep their original tracks.
static void trainer_stance(Transform *local,const Game *g,int role,float step) {
    bool leader=role==ACT_COUNT+COACH_CISSY;
    bool danny=role==ACT_COUNT+COACH_DANNY;
    bool cassidy=role==ACT_COUNT+COACH_CASSIDY;
    bool namba=role==ACT_COUNT+COACH_LOCAL_NAMBA;
    bool professor=role==ACT_COUNT+COACH_LOCAL_QUACKENPOKER;
    if(!leader && !danny && !cassidy && !namba && !professor &&
       role!=ACT_COUNT+COACH_BUTCH && role!=ACT_COUNT+COACH_BUTCHCASSIDY)return;
    float mix=1;
    if(g->challenge && !g->versus) {
        if(g->throw_ball>=0)mix=fmaxf(1-4*g->throw_ball,(g->throw_ball-2.70f)*3.34f);
        else if(g->gesture>0 && g->gesture<1)mix=1-6*fminf(g->gesture,1-g->gesture);
    } else if(step>0 || (g->direction!=CUT_EAST && g->npc_stride>0 && (!g->guest || g->guest==role)))return;
    if(mix<=0)return;
    float k=fminf(1,mix);
    k=k*k*(3-2*k);
    if(namba || danny || professor) {
        chest_pose(local,danny?danny_hips:professor?quackenpoker_clasped:namba_clasped,mix);
        return;
    }
    if(cassidy) {
        unsigned at=clips[MOTION_HANDS_ON_HIPS].first+clips[MOTION_HANDS_ON_HIPS].steps/2;
        chest_pose(local,keys_for(at).key+BONE_SHOULDER_R,mix);
        local[BONE_HEAD].q[2]-=.066f*k;
        return;
    }
    chest_pose(local,cissy_folded,mix);
    if(!leader) {
        // Butch crosses his wrists just below the emblem.
        local[BONE_UPPER_ARM_R].p[0]-=.009f*k;
        local[BONE_UPPER_ARM_L].p[0]+=.009f*k;
        local[BONE_UPPER_ARM_R].p[1]-=.101f*k;
        local[BONE_UPPER_ARM_L].p[1]-=.105f*k;
    } else if(g->challenge && face_override[role]>=FACE_WEARY) {
        // A single sigh, even if the player holds the dialogue open. Move the
        // folded arms together so the hands stay in contact as she slumps.
        float t=cissy_loss_time;
        float inhale=fminf(1,t/.15f);
        float drop=fminf(1,fmaxf(0,(t-.13f)/.42f));
        float rest=fminf(1,fmaxf(0,(t-.64f)/.67f));
        drop=drop*drop*(3-2*drop);
        rest=rest*rest*(3-2*rest);
        float shrug=inhale*(1-drop),slump=drop-.53f*rest;
        float lift=.026f*shrug-.034f*slump;
        local[BONE_SHOULDER_R].p[1]+=lift;
        local[BONE_SHOULDER_L].p[1]+=lift;
        local[BONE_SPINE].q[0]+=.035f*slump;
        local[BONE_NECK].q[0]+=.033f*slump;
        local[BONE_HEAD].q[0]+=.105f*slump-.017f*shrug;
        local[BONE_HEAD].q[2]-=.045f*slump;
        local[BONE_PONYTAIL].q[0]-=.075f*slump;
    }
}
#include "versus_pose.inc"

static void pose(Mat *m,const Game *g,int role,float dir,float x,float y,float z,bool speaking,float step,FieldStance stance) {
    Transform local[BONES];
    // Only the Wave Race stage marks the riders as both sailing and
    // challenging. Keep the hands braced while the shell banks on a crest.
    bool racing=g->challenge && g->sailing && g->mount.kind==RIDE_SURF &&
        ((!role && (g->mount.species==BD_LAPRAS || g->mount.species==BD_LAPRAS_PARTNER)) ||
         (role==ACT_COUNT+COACH_CISSY && g->mount.species==BD_BLASTOISE));
    if(role==ACT_ORANGE && fitting) {
        // Open the arms just enough to show the waist and cuffs in profile.
        // The caller rotates the whole figure about her planted feet.
        sample(local,MOTION_BREATHING,cycle(g->time,MOTION_BREATHING),1);
        float sway=sinf(g->time*1.65f);
        local[BONE_HEAD].q[2]-=.034f+.013f*sway;
        local[BONE_HEAD].q[1]-=.032f*sway;
        local[BONE_CHEST].q[1]+=.024f*sway;
        local[BONE_PONYTAIL].q[2]+=.057f*sway;
        local[BONE_UPPER_ARM_L].q[2]+=.138f+.023f*sway;
        local[BONE_UPPER_ARM_R].q[2]-=.162f+.023f*sway;
        local[BONE_FOREARM_L].q[0]-=.075f;
        local[BONE_FOREARM_R].q[0]-=.107f;
    } else
    if(racing) {
        lapras_pose(local,g);
        if(role) {
            local[BONE_SPINE].q[0]+=.064f;
            local[BONE_HEAD].q[0]-=.074f;
            for(int i=0;i<2;i++) {
                int leg=i?BONE_THIGH_L:BONE_THIGH_R,arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
                float side=i?1:-1;
                local[leg].q[2]+=.103f*side;
                local[leg+1].q[0]+=.09f;
                local[arm].q[2]+=.06f*side;
                local[arm+1].q[0]-=.052f;
            }
        }
    } else {
        if(stance==STANCE_ANGLE || (!role && g->fishing.rod))rod_stance(local,g,stance==STANCE_ANGLE);
        else if(g->versus)versus_pose(local,g,role);
        else animate(local,g,role,speaking,dir,step);
        if(!role && g->ice_balance>0 && g->district==DIST_MT_NAVEL && !g->challenge &&
           !g->versus && !g->direction && !g->fishing.rod)ice_stance(local,g);
        if(!role && cold_rest(g))cold_pose(local,g);
        if(!role && badge_reach>0)badge_pose(local,g,badge_reach);
        if(!role && g->strength.brace>0 && !g->challenge)brace_pose(local,g);
        trainer_stance(local,g,role,step);
        // Resolve the costume first. An undercover agent still looks and
        // moves like a grunt until the story reveals him.
        if(role==ACT_COUNT+COACH_LOOKER && speaking && stance==STANCE_GROUND &&
           !step && !g->npc_stride && !g->seat && !g->wave_time && !g->gesture &&
           !g->versus && !g->challenge && g->conversation>0)
            chest_pose(local,looker_thinking,g->conversation);
    }
    if(stance==STANCE_SWIM) {
        // Scull with the forearms. Keep the face high while the body bobs.
        float beat=g->time*3.06f+.48f*x;
        local[BONE_SPINE].q[0]+=.075f;
        local[BONE_HEAD].q[0]-=.066f;
        for(int i=0;i<2;i++) {
            int arm=i?BONE_UPPER_ARM_L:BONE_UPPER_ARM_R;
            float side=i?1:-1;
            local[arm].q[0]-=.28f+.095f*sinf(beat);
            local[arm].q[2]+=side*(.35f+.095f*cosf(beat));
            local[arm+1].q[0]-=.32f-.094f*sinf(beat);
        }
    }
    const CoachAsset *a=kit(role);
    float scale=(a?a->scale*.01f:actor_scale[role])*SCALE;
    float c=cosf(dir)*scale,s=sinf(dir)*scale;
    Mat world={{{c,0,s,x*SCALE},{0,scale,0,y*SCALE},{-s,0,c,z*SCALE}}};
    if((!role || racing) && g->mount.kind<RIDE_COVE && (g->sailing || g->mount.kind>=RIDE_BOARD)) {
        BoardTilt t=board_tilt(g);
        if(racing){t.cp=cosf(g->mount.pitch);t.sp=sinf(g->mount.pitch);}
        if(g->climb && g->sailing && !g->mount.tow) {
            // Keep the hips planted and counterbalance from the waist.
            float lean=t.sp;
            local[BONE_SPINE].q[0]-=.159f*lean;
            local[BONE_CHEST].q[0]-=.082f*lean;
            local[BONE_HEAD].q[0]-=.116f*lean;
            if(g->mount.rig==MOUNT_BACK) {
                local[BONE_UPPER_ARM_L].q[0]+=.18f*lean;
                local[BONE_UPPER_ARM_R].q[0]+=.18f*lean;
            }
        }
        for(int i=0;i<3;i++) {
            float *p=world.m[i],a=p[0],b=p[1],d=p[2];
            float vertical=b*t.cp+d*t.sp;
            p[0]=a*t.cr+vertical*t.sr;
            p[1]=-a*t.sr+vertical*t.cr;
            p[2]=d*t.cp-b*t.sp;
        }
    }
    // Concatenate the bind inverse, joint transform and world transform
    // once per bone. Vertices are packed in Q11 movement coordinates.
    for(int j=0;j<BONES;j++) {
        float *q=local[j].q;
        float a=q[0],b=q[1],d=q[2],w=q[3];
        float k=2/(a*a+b*b+d*d+w*w);
        float r[3][3]={
            {1-k*(b*b+d*d),k*(a*b-w*d),k*(a*d+w*b)},
            {k*(a*b+w*d),1-k*(a*a+d*d),k*(b*d-w*a)},
            {k*(a*d-w*b),k*(b*d+w*a),1-k*(a*a+b*b)}
        };
        const Mat *parent=j?&m[rig[j].parent]:&world;
        float u=rig[j].x,v=rig[j].y,l=rig[j].z;
        float *shift=local[j].p;
        for(int row=0;row<3;row++) {
            const float *p=parent->m[row];
            float *t=m[j].m[row];
            for(int col=0;col<3;col++)
                t[col]=p[0]*r[0][col]+p[1]*r[1][col]+p[2]*r[2][col];
            t[3]=p[3]+p[0]*(u+shift[0])+p[1]*(v+shift[1])+p[2]*(l+shift[2])
                -t[0]*u-t[1]*v-t[2]*l;
        }
    }
    for(int j=0;j<BONES;j++) for(int row=0;row<3;row++) {
        for(int col=0;col<3;col++) m[j].m[row][col]*=1.f/2048;
        m[j].m[row][3]+=.5f;
    }
}

static inline float transform(const float *mat,float x,float y,float z) {
    return x*mat[0]+y*mat[1]+z*mat[2]+mat[3];
}

static inline __attribute__((always_inline))
void skin_vertex(int16_t *pos,const Mat *bone,unsigned joint,float x,float y,float z) {
    const Mat *a=&bone[joint&31];
    if(joint<32) {
        pos[0]=transform(a->m[0],x,y,z);
        pos[1]=transform(a->m[1],x,y,z);
        pos[2]=transform(a->m[2],x,y,z);
    } else {
        const Mat *b=&bone[(joint>>5)&31];
        float k=(joint>>10)*(1.f/64);
        for(int j=0;j<3;j++) {
            float t=transform(a->m[j],x,y,z);
            pos[j]=t+(transform(b->m[j],x,y,z)-t)*k;
        }
    }
}

// The closed fist needs no extra vertices on ordinary frames. Only
// extend these two small solids during the held right-handed gesture.
static void peace_sign(const Mat *hand,float t) {
    float stretch=fminf(1,fminf((t-.208f)*15,(.818f-t)*15));
    if (stretch<=0) return;
    T3DVertPacked *v=scene_actor_vertices(16);
    for (int i=0;i<16;i++) {
        int16_t *pos=t3d_vertbuffer_get_pos(v,i);
        for (int k=0;k<3;k++)
            pos[k]=transform(hand->m[k],finger_base[0]+fingers[i].x*stretch,
                             finger_base[1]+fingers[i].y*stretch,finger_base[2]+fingers[i].z*stretch);
        *t3d_vertbuffer_get_color(v,i)=(fingers[i].color<<8)|255;
    }
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    data_cache_hit_writeback(v,16*16);
    t3d_vert_load(v,0,16);
    for (unsigned i=0;i<sizeof(finger_faces)/sizeof(*finger_faces);i++)
        t3d_tri_draw(finger_faces[i][0],finger_faces[i][1],finger_faces[i][2]);
    t3d_tri_sync();
}

// Each blink has exactly two states. Hold the shut texture for about
// four NTSC game frames. Stagger the intervals across the cast.
static bool eyes_closed(float seconds,int role) {
    const float at[]={2.40f,6.08f,8.95f,13.36f,16.97f};
    float t=fmodf(seconds+role*1.71f,19.14f);
    for(int i=0;i<5;i++) if(t>=at[i] && t<at[i]+.134f) return true;
    return false;
}

#include "ivy_hand.inc"

void actor_ivy_grip(const Game *g,float dir,float x,float z,float out[3]) {
    Mat bones[BONES];
    pose(bones,g,ACT_IVY,dir,x,0,z,true,0,STANCE_GROUND);
    // Center the shell over the palm ring, between wrist and knuckles.
    // Its bottom sinks just into the curled hand at the catch.
    for(int j=0;j<3;j++) {
        const float *v=bones[BONE_HAND_L].m[j];
        out[j]=(transform(v,.290f*2048,.801f*2048,.065f*2048)-.5f)/SCALE;
    }
    out[1]+=.107f;
}

void actor_rod_grip(const Game *g,int role,float dir,float x,float y,float z,float out[3]) {
    Mat bones[BONES];
    pose(bones,g,role,dir,x,y,z,false,0,role?STANCE_ANGLE:STANCE_GROUND);
    for(int k=0;k<3;k++)
        out[k]=(transform(bones[BONE_HAND_R].m[k],-.287f*2048,.779f*2048,.065f*2048)-.5f)/SCALE;
}

void actor_dive_lips(const Game *g,float x,float y,float z,float out[3]) {
    Mat bones[BONES];
    pose(bones,g,ACT_ORANGE,g->mount.heading,x,y,z,false,0,STANCE_GROUND);
    for(int k=0;k<3;k++)
        out[k]=(transform(bones[BONE_HEAD].m[k],0,2954,465)-.5f)/SCALE;
}

void actor_throw_grip(const Game *g,int role,float dir,float x,float z,float out[3]) {
    Mat bones[BONES];
    pose(bones,g,role,dir,x,0,z,false,0,STANCE_GROUND);
    for(int j=0;j<3;j++) {
        const float *v=bones[BONE_HAND_R].m[j],*w=bones[BONE_HAND_L].m[j];
        float left=((w[0]*.30f+w[1]*.723f+w[2]*.084f)*2048+w[3]-.5f)/SCALE;
        float right=((v[0]*-.30f+v[1]*.723f+v[2]*.084f)*2048+v[3]-.5f)/SCALE;
        float mix=fminf(1,fmaxf(0,(g->throw_ball-1.04f)/.07f));
        out[j]=left+mix*(right-left);
    }
}

void actor_draw(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant) {
    actor_draw_step(g,role,x,y,z,dir,speaking,distant,false,0,STANCE_GROUND);
}
void actor_draw_step(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant,bool across_field,float step,FieldStance stance) {
    actor_draw_field(g,role,x,y,z,dir,speaking,distant,across_field,step,stance,NULL);
}
void actor_draw_field(const Game *g,int role,float x,float y,float z,float dir,bool speaking,bool distant,bool across_field,float step,FieldStance stance,float lips[6]) {
    Mat bone[BONES];
    assert(instance<ACTORS);
    FieldIdle *slot=instance<FIELD_IDLE_SLOTS?idle+instance:NULL;
    bool standby=slot && role>ACT_COUNT && !speaking &&
                 ((across_field && distant) || (crowded_field && g->distance>5.9f)) &&
                 stance==STANCE_GROUND && !step && !g->direction && !g->npc_stride &&
                 !g->seat && !g->challenge && !g->versus;
    int stamp=standby?(int)(g->time*7.5f+instance*.23f):0;
    bool reuse=standby && slot->role==role && slot->stamp==stamp &&
               slot->distant==distant && slot->across_field==across_field &&
               (!lips || slot->has_lips) &&
               slot->x==x && slot->y==y && slot->z==z && fabsf(dir-slot->dir)<.033f;
    if(!reuse) {
        pose(bone,g,role,dir,x,y,z,speaking,step,stance);
        if(slot)slot->role=standby?role:0;
        if(standby) {
            slot->stamp=stamp;
            slot->distant=distant;slot->across_field=across_field;slot->has_lips=lips!=NULL;
            slot->x=x;slot->y=y;slot->z=z;slot->dir=dir;
        }
    }
    if(lips) {
        // Q11 bind point shared with the diving bubble attachment. Keep
        // the direction as well, so breaths follow glances and head dips.
        if(reuse)memcpy(lips,slot->lips,sizeof(slot->lips));
        else {
            for(int k=0;k<3;k++) {
                const float *h=bone[BONE_HEAD].m[k];
                lips[k]=(transform(h,0,2954,465)-.5f)/SCALE;
                lips[3+k]=h[2]*(2048.f/SCALE);
            }
            if(standby)memcpy(slot->lips,lips,sizeof(slot->lips));
        }
    }
    bool breath=role==ACT_ORANGE && (g->mount.kind==RIDE_DIVE || g->underwater);
    float pressure=g->underwater?1.f:breath?cheek_pressure(&g->mount):0;
    bool wide=(!role && instance==ACTORS-1 && across_field) ||
              (g->challenge && distant && g->distance>=10.5f);
    // Dive and Sea Ruby close-ups move independently of the field zoom.
    // The badge and the fingers around its rim use the same hand matrix.
    bool presenting=!role && badge_reach>0 && g->area==NAVEL_GYM;
    const uint8_t *model=presenting?hero_close:wide?hero_wide:breath?(g->mount.portrait>.28f || (g->challenge && g->distance<5.74f)?hero_close:hero_mesh):
                         g->distance<5.74f?hero_close:g->distance>13.f?hero_far:hero_mesh;
    if(!role && fitting)model=hero_close;
    if(!role && outfit) {
        int lod=model==hero_close?0:model==hero_mesh?1:model==hero_far?2:3;
        model=dressed_model[lod];
    }
    unsigned mesh_bytes=0;
    if(role) {
        assert(role>0 && (role<ACT_COUNT || kit(role)));
        bool far=distant && !speaking;
        if(!g->challenge || role==ACT_CROSS || role==ACT_PRIMA)wide=far;
        model=costume(role,far,wide,across_field && !speaking,&mesh_bytes);
    }
    const Batch *batch=(const Batch *)model;
    T3DMat4FP *matrices=transforms[instance++];
    uint32_t ready=reuse?UINT32_MAX:0;
    unsigned cached=0;
    unsigned material=UINT32_MAX,current=SKINNED;
    int mood=face_override[role];
    bool blink=mood!=FACE_WINK && mood<FACE_WEARY && eyes_closed(g->time,role);
    if(!role && mood==FACE_AUTO && cold_rest(g) && g->long_idle_mix>.5f) {
        float t=COLD_SECONDS*g->long_idle;
        if(t>.35f && t<COLD_SECONDS-.34f)mood=FACE_CHILLY;
        if((t>.68f && t<1.29f) || (t>1.52f && t<1.99f))blink=true;
    }
    int frame=(g->shut || mood==FACE_CLOSED || mood==FACE_SMILE || mood>=FACE_WEARY || blink)
              ?PAGE_SHUT:!breath && speaking && sinf(g->time*16)>-.41f?PAGE_TALK:PAGE_OPEN;
    int expr=frame|(mood<<2)|(breath?PAGE_BREATH:0);
    unsigned page_index=role?expression_page(role,expr,role==ACT_MOM && g->other_mom,model+mesh_bytes):0;
    const Batch *prop=!role && badge_reach>0?
        (const Batch *)(presenting?sea_ruby:coral_eye):NULL;
    while (batch->vertices || prop) {
        if(!batch->vertices) {batch=prop;prop=NULL;}
        if(material!=batch->material) {
            material=batch->material;
            int flags=T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT;
            if(material) {
                light_texture(false);
                flags|=T3D_FLAG_TEXTURED;
                if (role) {
                    uint16_t *page=cloth[page_index][material-1];
                    surface_t img=surface_make_linear(page,FMT_RGBA16,FACE_W,FACE_H);
                    rdpq_tex_upload(TILE0,&img,NULL);
                } else {
                    int page=material-2;
                    if(!page && (breath || mood>FACE_CLOSED || frame==PAGE_TALK))player_expression(expr);
                    else {
                        if(!page)page=frame==PAGE_SHUT?1:g->sleepy?8:0;
                        const uint8_t *fabric=outfit_page(page);
                        if(fabric) {
                            atlas_end();
                            surface_t img=surface_make_linear((void *)fabric,FMT_RGBA16,FACE_W,FACE_H);
                            rdpq_tex_upload(TILE0,&img,NULL);
                        } else
                        atlas_upload(ATLAS_HERO+page,NULL);
                    }
                }
            } else light_solid();
            t3d_state_set_drawflags(flags);
        }
        unsigned n=(batch->vertices+1)&~1;
        unsigned rigid=batch->triangles;
        if(rigid!=current) {
            if(rigid==SKINNED) {
                t3d_matrix_pop(1);
            } else {
                if(!(ready&(1u<<rigid))) {
                    // Tiny3D expects column-major local-to-world matrices.
                    // Remove the half-unit bias used only by CPU casts.
                    T3DMat4 mat;
                    for(int k=0;k<3;k++) for(int j=0;j<4;j++)
                        mat.m[j][k]=bone[rigid].m[k][j]-(j==3?.5f:0.f);
                    t3d_mat4_to_fixed_3x4(&matrices[rigid],&mat);
                    data_cache_hit_writeback(&matrices[rigid],sizeof(T3DMat4FP));
                    ready|=1u<<rigid;
                }
                if(current==SKINNED) t3d_matrix_push_pos(1);
                t3d_matrix_set(&matrices[rigid],true);
            }
            current=rigid;
        }
        if(rigid!=SKINNED) {
            const T3DVertPacked *mesh=(const T3DVertPacked*)batch->v;
            if(breath && material==2)mesh=puffed_face(batch,pressure);
            t3d_vert_load(mesh,0,n);
            t3d_tri_draw_strip_and_sync(strip(batch),batch->indices);
            batch=next_batch(batch);
            continue;
        }
        T3DVertPacked *buffer;
        if(standby && cached+n<=FIELD_IDLE_VERTS) {
            buffer=slot->verts+cached/2;
            cached+=n;
        } else {
            if(standby) {
                // An oversized new outfit simply goes back to live animation.
                assert(!reuse);
                slot->role=0;
                standby=false;
            }
            buffer=scene_actor_vertices(n);
        }
        if(!reuse) {
            const T3DVertPacked *src=(const T3DVertPacked *)batch->v;
            int pairs=batch->vertices/2;
            for(int i=0;i<pairs;i++) {
                const int16_t *a=src[i].posA,*b=src[i].posB;
                skin_vertex(buffer[i].posA,bone,src[i].normA,a[0],a[1],a[2]);
                skin_vertex(buffer[i].posB,bone,src[i].normB,b[0],b[1],b[2]);
                memcpy((uint8_t *)&buffer[i]+16,(const uint8_t *)&src[i]+16,16);
            }
            if(batch->vertices&1) {
                const Point *p=&batch->v[pairs*2];
                skin_vertex(buffer[pairs].posA,bone,p->joint,p->x,p->y,p->z);
                buffer[pairs].rgbaA=(p->rgb<<8)|255;
                buffer[pairs].stA[0]=p->u;
                buffer[pairs].stA[1]=p->v;
            }
            data_cache_hit_writeback(buffer,n*16);
        }
        t3d_vert_load(buffer,0,n);
        t3d_tri_draw_strip_and_sync(strip(batch),batch->indices);
        batch=next_batch(batch);
    }
    if(current!=SKINNED) t3d_matrix_pop(1);
    if(!role)atlas_end();
    if(role==ACT_IVY && g->professor && g->pocket<.23f)cradle(&bone[BONE_HAND_L],g->open_palm);
    if (!role && g->spin.stop>g->spin.brake)
        peace_sign(&bone[BONE_HAND_R],(g->spin.stop-g->spin.brake)/SPIN_POSE_SECONDS);
}
