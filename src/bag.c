#include "bag.h"
#include "battle.h"
#include "care.h"
#include "teach.h"
#include "word_archive.h"
#include <stdio.h>
#include <string.h>
#ifdef __mips__
#include <libdragon.h>
#define ITEM_NOTE(text)
#else
#define ITEM_NOTE(text) text,
#endif
#include "bag_data.inc"
#undef ITEM_NOTE

// ram/sram.asm reserves a fixed-size region for every pocket. The first
// byte is the active stack count. A single $ff follows the last stack.
// Items, held items and the PC store full, big-endian item indices. Other
// pockets imply the high byte and never contain local game item handles.
typedef struct {
    const char *name;
    uint16_t offset;
    uint8_t capacity, stride, page;
} Pocket;

static const Pocket pockets[BAG_PC+1]={
    [BAG_ITEMS]     ={"Items",       0x000, 80,3,0},
    [BAG_HELD]      ={"Held Items",  0x0f2,192,3,0},
    [BAG_KEY]       ={"Key Items",   0x334, 64,1,1},
    [BAG_BALLS]     ={"Poke Balls",  0x376, 40,2,2},
    [BAG_BERRIES]   ={"Berries",     0x3c8, 96,2,3},
    [BAG_MEDICINE]  ={"Medicine",    0x48a, 80,2,4},
    [BAG_VALUABLES] ={"Valuables",   0x52c, 64,2,5},
    [BAG_PC]        ={"PC Items",    0x5ae,100,3,0},
    [BAG_TMS]       ={"TMs & HMs",  0, BAG_TM_SIZE,0,6},
};
enum { DISC_BASE=0x0600, ITEM_COUNT=sizeof(items)/sizeof(items[0]) };
_Static_assert(sizeof(Bag)==BAG_DATA_SIZE+BAG_TM_SIZE+BAG_SHELL_SIZE,"Bag size");
_Static_assert((int)DISC_BASE==BD_FIRST_TMHM_ITEM && BAG_TM_SIZE==BD_NUM_TMS+BD_NUM_HMS,
               "machine IDs must map to the saved TM pocket");

static uint16_t be16(const uint8_t *p) {
    return (uint16_t)(p[0]<<8 | p[1]);
}

void bag_init(Bag *bag) {
    memset(bag,0,sizeof(*bag));
    for (int i=0;i<=BAG_PC;i++)
        if (i!=BAG_TMS) bag->data[pockets[i].offset+1]=0xff;
    bag->shells[0]=0x53;
    bag->shells[1]=0x48;
}

// Cache the selected row so a still-open Bag does no cartridge work.
const char *bag_description(uint16_t id) {
    const BagItem *it=bag_item(id);
    if(!it)return "";
#if defined(__mips__) || defined(IW_CART_WORDS)
    static uint16_t current;
    static char row[112];
    if(current!=id) {
        current=0;
        unsigned n=word_record(WORD_NOTES,ITEM_COUNT,it-items,row,sizeof row);
        if(!n || row[n-1])return "";
        current=id;
    }
    return row;
#else
    return it->description;
#endif
}

unsigned bag_num_items(void) {return ITEM_COUNT;}
const BagItem *bag_at(unsigned i) {return i<ITEM_COUNT?items+i:NULL;}
const BagItem *bag_item(uint16_t id) {
    unsigned lo=0,hi=ITEM_COUNT;
    while(lo<hi) {
        unsigned i=(lo+hi)/2;
        if(items[i].id==id)return &items[i];
        if(items[i].id<id)lo=i+1;
        else hi=i;
    }
    return NULL;
}

const char *bag_display_name(uint16_t id) {
    _Static_assert(sizeof(display_names)/sizeof(display_names[0])==ITEM_COUNT,"Item name count");
    const BagItem *item=bag_item(id);
    return item?display_names[item-items]:"";
}

const char *bag_pocket_name(int p) {
    return (unsigned)p<=BAG_PC?pockets[p].name:"";
}

uint16_t bag_find(const char *label) {
    // The quest's GS Ball comes before the identically named capture Ball.
    if (label && !strcmp(label,"Town Map")) return BAG_SEA_MAP;
    if (label) for (int i=0;i<ITEM_COUNT;i++)
        if (!strcmp(label,items[i].name)) return items[i].id;
    return BAG_NONE;
}

static int pocket_for(uint16_t id) {
    if (id>=DISC_BASE && id<DISC_BASE+BAG_TM_SIZE) return BAG_TMS;
    // A high byte of $ff cannot be represented in the full-width format.
    if (id==BAG_NONE || id>=0xff00) return -1;
    if (id<256 && (held_items[id/8] & (1u<<(id%8)))) return BAG_HELD;
    if ((id&255)!=0xff) {
        switch (id>>8) {
        case 1: return BAG_KEY;
        case 2: return BAG_BALLS;
        case 3: return BAG_BERRIES;
        case 4: return BAG_MEDICINE;
        case 5: return BAG_VALUABLES;
        }
    }
    // Keep unknown extension indices intact in a full-width slot.
    return BAG_ITEMS;
}

static uint16_t entry_id(const Pocket *p,const uint8_t *entry) {
    return p->stride==3?be16(entry):(uint16_t)(p->page<<8 | entry[0]);
}

static int entry_quantity(const Pocket *p,const uint8_t *entry) {
    return p->stride==1?1:entry[p->stride-1];
}

static uint8_t *write_entry(const Pocket *p,uint8_t *dst,uint16_t id,int n) {
    if(p->stride==3)*dst++=id>>8;
    *dst++=(uint8_t)id;
    if(p->stride>1)*dst++=n;
    return dst;
}

int bag_count(const Bag *bag,int pocket) {
    if (!bag || (unsigned)pocket>BAG_PC) return 0;
    if (pocket==BAG_TMS) {
        int count=0;
        for (int i=0;i<BAG_TM_SIZE;i++) count+=bag->tmhm[i]!=0;
        return count;
    }
    const Pocket *p=pockets+pocket;
    int n=bag->data[p->offset];
    return n<=p->capacity?n:0;
}

uint16_t bag_id(const Bag *bag,int pocket,int slot) {
    if (!bag || slot<0) return BAG_NONE;
    if (pocket==BAG_TMS) {
        for (int i=0;i<BAG_TM_SIZE;i++)
            if (bag->tmhm[i] && !slot--) return DISC_BASE+i;
        return BAG_NONE;
    }
    if (slot>=bag_count(bag,pocket)) return BAG_NONE;
    const Pocket *p=pockets+pocket;
    return entry_id(p,bag->data+p->offset+1+p->stride*slot);
}

// CheckSelectableItem reads CANT_SELECT independently of CANT_TOSS.
// Keep the original ID rather than the pocket position or a one-byte handle.
bool bag_selectable(uint16_t id) {
    switch(id) {
    case BAG_SKATEBOARD:case BAG_ITEMFINDER:case BAG_BAMBOO_ROD:
    case BAG_GOOD_ROD:case BAG_SUPER_ROD:case BAG_POKESCAN:return true;
    default:return false;
    }
}

static unsigned sort_letter(const char **s) {
    unsigned n=(unsigned char)*(*s)++;
    if(n==0xc3 && (unsigned char)**s==0xa9) {++*s;return 'E';}
    return n>='a' && n<='z'?n-32:n;
}
static bool name_before(const char *a,const char *b) {
    for(;;) {
        unsigned x=sort_letter(&a),y=sort_letter(&b);
        if(!x || x!=y)return x<y;
    }
}

// Move a whole record. Quantities, split stacks and the $ff terminator
// survive both hand placement and the stable, per-pocket alphabetic sort.
bool bag_move(Bag *bag,int pocket,int from,int to) {
    if(!bag || (unsigned)pocket>BAG_PC || pocket==BAG_TMS)return false;
    const Pocket *p=&pockets[pocket];
    uint8_t *start=bag->data+p->offset;
    if((unsigned)from>=start[0] || (unsigned)to>=start[0] || start[0]>p->capacity)return false;
    unsigned width=p->stride;
    uint8_t temp[3],*old=start+1+from*width,*dest=start+1+to*width;
    memcpy(temp,old,width);
    if(to>from)memmove(old,old+width,(to-from)*width);
    else if(to<from)memmove(dest+width,dest,(from-to)*width);
    memcpy(dest,temp,width);
    return true;
}
bool bag_sort(Bag *bag,int pocket) {
    if(!bag || (unsigned)pocket>BAG_PC || pocket==BAG_TMS)return false;
    const Pocket *p=&pockets[pocket];
    unsigned count=bag->data[p->offset];
    if(count>p->capacity)return false;
    for(unsigned i=1;i<count;i++) {
        unsigned lo=0,hi=i;
        const char *name=bag_display_name(bag_id(bag,pocket,i));
        while(lo<hi) {
            unsigned mid=(lo+hi)/2;
            if(name_before(name,bag_display_name(bag_id(bag,pocket,mid))))hi=mid;
            else lo=mid+1;
        }
        if(lo!=i)bag_move(bag,pocket,i,lo);
    }
    return true;
}

int bag_stack(const Bag *bag,int pocket,int slot) {
    if (slot<0 || slot>=bag_count(bag,pocket)) return 0;
    if (pocket==BAG_TMS) return bag->tmhm[bag_id(bag,pocket,slot)-DISC_BASE];
    const Pocket *p=pockets+pocket;
    return entry_quantity(p,bag->data+p->offset+1+p->stride*slot);
}

int bag_quantity(const Bag *bag,uint16_t id) {
    if (!bag || !id) return 0;
    int total=0;
    for (int i=0;i<BAG_POCKETS;i++) {
        if (i==BAG_TMS) {
            if (id>=DISC_BASE && id<DISC_BASE+BAG_TM_SIZE)
                total+=bag->tmhm[id-DISC_BASE];
            continue;
        }
        const Pocket *p=pockets+i;
        if (p->stride!=3 && p->page!=id>>8) continue;
        const uint8_t *entry=bag->data+p->offset+1;
        for (int n=bag_count(bag,i);n>0;n--,entry+=p->stride)
            if (entry_id(p,entry)==id) total+=entry_quantity(p,entry);
    }
    return total;
}

// Use the same capacity test for quotes and actual transfers. A full
// pocket can still take items in partially filled stacks.
static int free_units(const Bag *bag,int pocket,uint16_t id) {
    if (!bag || pocket<0) return 0;
    if (pocket==BAG_TMS) return BAG_STACK_MAX-bag->tmhm[id-DISC_BASE];
    const Pocket *p=pockets+pocket;
    const uint8_t *count=bag->data+p->offset;
    if (*count>p->capacity) return 0;
    int limit=p->stride==1?1:BAG_STACK_MAX;
    int room=(p->capacity-*count)*limit;
    if (p->stride>1) {
        const uint8_t *end=count+1+*count*p->stride;
        for (const uint8_t *e=count+1;e!=end;e+=p->stride)
            if (entry_id(p,e)==id) room+=limit-entry_quantity(p,e);
    }
    return room;
}
int bag_space(const Bag *bag,uint16_t id) {
    return free_units(bag,pocket_for(id),id);
}

int bag_space_after(const Bag *bag,uint16_t first,int quantity,uint16_t next) {
    int pocket=pocket_for(first);
    int room=free_units(bag,pocket,first);
    if (quantity<1 || quantity>room) return 0;
    if (first==next) return room-quantity;
    int available=bag_space(bag,next);
    if (pocket!=pocket_for(next) || pocket==BAG_TMS) return available;
    // Both items compete for empty slots. Existing stacks of the first
    // item are filled before it claims any of them.
    const Pocket *p=pockets+pocket;
    int limit=p->stride==1?1:BAG_STACK_MAX;
    int empty=p->capacity-bag->data[p->offset];
    int extra=quantity-(room-empty*limit);
    if (extra>0) available-=((extra+limit-1)/limit)*limit;
    return available;
}

static bool add_to(Bag *bag,int pocket,uint16_t id,int quantity) {
    if (quantity<=0 || quantity>free_units(bag,pocket,id)) return false;
    if (pocket==BAG_TMS) {
        bag->tmhm[id-DISC_BASE]+=quantity;
        return true;
    }
    const Pocket *p=pockets+pocket;
    uint8_t *count=bag->data+p->offset;
    int limit=p->stride==1?1:BAG_STACK_MAX;
    uint8_t *end=count+1+*count*p->stride;
    if (p->stride>1) {
        for (uint8_t *e=count+1;e!=end && quantity;e+=p->stride) {
            if (entry_id(p,e)!=id) continue;
            uint8_t *q=e+p->stride-1;
            int n=limit-*q;
            if (n>quantity) n=quantity;
            *q+=n;
            quantity-=n;
        }
    }
    while (quantity) {
        int n=quantity>limit?limit:quantity;
        end=write_entry(p,end,id,n);
        quantity-=n;
        (*count)++;
    }
    *end=0xff;
    return true;
}

bool bag_add(Bag *bag,uint16_t id,int quantity) {
    return add_to(bag,pocket_for(id),id,quantity);
}

int bag_pc_quantity(const Bag *bag,uint16_t id) {
    int sum=0;
    for(int i=0,n=bag_count(bag,BAG_PC);i<n;i++)
        if(bag_id(bag,BAG_PC,i)==id)sum+=bag_stack(bag,BAG_PC,i);
    return sum;
}

bool bag_pc_add(Bag *bag,uint16_t id,int quantity) {
    int p=pocket_for(id);
    if(p<0 || p==BAG_TMS || p==BAG_KEY)return false;
    return add_to(bag,BAG_PC,id,quantity);
}

// The caller has checked that the quantity fits this single stack.
static void take_entry(const Pocket *p,uint8_t *count,uint8_t *e,int quantity) {
    if (quantity<entry_quantity(p,e)) {
        e[p->stride-1]-=quantity;
        return;
    }
    (*count)--;
    uint8_t *end=count+1+*count*p->stride;
    memmove(e,e+p->stride,(size_t)(end-e)+1); // includes terminator
}

static void take_stack(Bag *bag,int pocket,int slot,int quantity) {
    const Pocket *p=pockets+pocket;
    uint8_t *count=bag->data+p->offset;
    take_entry(p,count,count+1+p->stride*slot,quantity);
}

bool bag_remove_stack(Bag *bag,int pocket,int slot,int quantity) {
    if ((unsigned)pocket>=BAG_POCKETS || quantity<1 || quantity>bag_stack(bag,pocket,slot))
        return false;
    if (pocket==BAG_TMS) {
        bag->tmhm[bag_id(bag,pocket,slot)-DISC_BASE]-=quantity;
    } else {
        take_stack(bag,pocket,slot,quantity);
    }
    return true;
}

// Both endpoints are disjoint. Preflight the source, then the destination,
// before removing any stacks. No 1.8 KiB scratch copy on the N64 stack.
static void take_from(Bag *bag,int first,int last,uint16_t id,int quantity) {
    for (int i=first;i<=last && quantity;i++) {
        if (i==BAG_TMS) {
            if (id<DISC_BASE || id>=DISC_BASE+BAG_TM_SIZE) continue;
            uint8_t *q=bag->tmhm+(id-DISC_BASE);
            int n=*q>quantity?quantity:*q;
            *q-=n;
            quantity-=n;
            continue;
        }
        const Pocket *p=pockets+i;
        uint8_t *count=bag->data+p->offset;
        uint8_t *e=count+1;
        uint8_t *end=e+bag_count(bag,i)*p->stride;
        while (e!=end && quantity) {
            if (entry_id(p,e)!=id) {
                e+=p->stride;
                continue;
            }
            int n=entry_quantity(p,e);
            take_entry(p,count,e,quantity<n?quantity:n);
            if (quantity<n) return;
            quantity-=n;
            end-=p->stride;
        }
    }
}

bool bag_remove(Bag *bag,uint16_t id,int quantity) {
    if(quantity<=0 || quantity>bag_quantity(bag,id))return false;
    take_from(bag,0,BAG_POCKETS-1,id,quantity);
    return true;
}

bool bag_remove_selected(Bag *bag,uint16_t id,int row,int quantity) {
    // RemoveItemFromPocketLow and RemoveItemFromPocket both prefer the
    // selected row, but fall back to an ID search when it has moved.
    int pocket=pocket_for(id);
    if(pocket<0 || !id)return false;
    if(bag_id(bag,pocket,row)!=id) {
        int n=bag_count(bag,pocket);
        for(row=0;row<n;row++)if(bag_id(bag,pocket,row)==id)break;
        if(row==n)return false;
    }
    return bag_remove_stack(bag,pocket,row,quantity);
}

// Depositing from a selected row must leave any other matching stacks
// where the player put them. add_to checks the full quantity before writing.
// PC and field pockets are disjoint, so a successful addition can't move e.
bool bag_transfer_stack(Bag *bag,int pocket,int slot,int quantity) {
    if ((unsigned)pocket>BAG_PC || pocket==BAG_KEY || pocket==BAG_TMS ||
        quantity<=0 || quantity>bag_stack(bag,pocket,slot)) return false;
    uint16_t id=bag_id(bag,pocket,slot);
    int target=pocket_for(id);
    if(target<0 || target==BAG_KEY || target==BAG_TMS ||
       (pocket!=BAG_PC && target!=pocket))return false;
    if(!add_to(bag,pocket==BAG_PC?target:BAG_PC,id,quantity))return false;
    take_stack(bag,pocket,slot,quantity);
    return true;
}

bool bag_pc_toss(Bag *bag,int slot,int quantity) {
    if(quantity<=0 || quantity>bag_stack(bag,BAG_PC,slot))return false;
    const BagItem *it=bag_item(bag_id(bag,BAG_PC,slot));
    if(!it || !it->can_hold)return false;
    take_stack(bag,BAG_PC,slot,quantity);
    return true;
}

bool bag_deposit(Bag *bag,uint16_t id,int quantity) {
    if(quantity<=0 || quantity>bag_quantity(bag,id) || !bag_pc_add(bag,id,quantity))return false;
    take_from(bag,0,BAG_POCKETS-1,id,quantity);
    return true;
}

bool bag_withdraw(Bag *bag,uint16_t id,int quantity) {
    if(quantity<=0 || quantity>bag_pc_quantity(bag,id) || !bag_add(bag,id,quantity))return false;
    take_from(bag,BAG_PC,BAG_PC,id,quantity);
    return true;
}

int bag_shells(const Bag *bag) {
    // The tag is absent in older saves. Initialize on the next collection.
    return bag && be16(bag->shells)==0x5348?be16(bag->shells+2):0;
}

bool bag_collect(Bag *bag,const char *label) {
    if (!bag || !label) return false;
    if (strcmp(label,"Mysterious Shell")) return bag_add(bag,bag_find(label),1);
    int n=bag_shells(bag);
    if (!bag_quantity(bag,BAG_SHELL_BOX) || n>=BAG_SHELL_MAX) return false;
    bag->shells[0]=0x53;
    bag->shells[1]=0x48;
    bag->shells[2]=(n+1)>>8;
    bag->shells[3]=(uint8_t)(n+1);
    return true;
}

static bool eligible(const PartyMon *p) {
    return bd_species(party_species(p)) && !party_is_egg(p);
}

// The machine list previews up to six members every frame. Only the
// species and four move IDs matter. No battle stat calculation is needed.
LessonStatus bag_lesson(const Bag *bag,uint16_t id,const PartyMon *target) {
    uint16_t move=bd_tm_move(id);
    if (!move || !bag || !bag->tmhm[id-DISC_BASE] || !target) return LESSON_UNABLE;
    if (party_is_egg(target)) return LESSON_EGG;
    bool open=false,replace=false;
    for(int i=0;i<BD_MOVE_SLOTS;i++) {
        uint16_t old=party_move_id(target,i);
        if(old==move)return LESSON_KNOWN;
        if(!old)open=true;
        else if(!bd_hm_move(old))replace=true;
    }
    if(!bd_can_learn_tm(party_species(target),move))return LESSON_UNABLE;
    if(open)return LESSON_OPEN;
    return replace?LESSON_REPLACE:LESSON_LOCKED;
}
bool bag_can_teach(const Bag *bag,uint16_t id,const PartyMon *target) {
    LessonStatus status=bag_lesson(bag,id,target);
    return status==LESSON_OPEN || status==LESSON_REPLACE;
}

static bool tutor(const PartyMon *target,uint16_t move,int slot,BattleMon *m,bool preview) {
    if(!eligible(target) || !bd_can_learn_tm(party_species(target),move))return false;
    for(unsigned i=0;i<BD_TUTOR_COUNT;++i) {
        if(bd_tutor_move(i)!=move)continue;
        party_read(target,m);
        return teach_move(m,move,slot,preview);
    }
    return false;
}

bool bag_can_tutor(const PartyMon *target,uint16_t move) {
    BattleMon m;
    return tutor(target,move,-1,&m,true);
}

bool bag_tutor(PartyMon *target,uint16_t move,int slot) {
    BattleMon m;
    if(!tutor(target,move,slot,&m,false))return false;
    party_write(target,&m);
    care_change(target,CARE_LEARNMOVE);
    return true;
}

// Field-only rides leave IslandWalker's TM lists and battle moves intact.
static bool field_compatible(uint16_t species,uint16_t move) {
    if(move==BD_FLY && (species==BD_PIKACHU || species==BD_PIKACHU_PARTNER ||
                         species==BD_EEVEE_PARTNER))return true;
    if(move==BD_SURF && species==BD_GHOLDENGO)return true;
    return bd_can_learn_tm(species,move);
}

typedef struct {uint16_t move,disc;} FieldMove;
static const FieldMove menu_moves[]={
    {BD_CUT,BAG_HM_CUT},{BD_FLY,BAG_HM_FLY},{BD_SURF,BAG_HM_SURF},
    {BD_DIVE,BAG_HM_DIVE},{BD_STRENGTH,BAG_HM_STRENGTH},{BD_FLASH,BAG_TM_FLASH},
    {BD_WATERFALL,BAG_HM_WATERFALL},{BD_WHIRLPOOL,BAG_HM_WHIRLPOOL},
    {BD_DIG,BAG_TM_DIG},{BD_TELEPORT,0},{BD_SOFTBOILED,0},{BD_HEADBUTT,0},
    {BD_ROCK_SMASH,BAG_HM_ROCK_SMASH},{BD_MILK_DRINK,0},{BD_SWEET_SCENT,0},
    {BD_DEFOG,0},{BD_ROCK_CLIMB,BAG_HM_ROCK_CLIMB}
};
_Static_assert(sizeof(menu_moves)/sizeof(*menu_moves)==BAG_FIELD_MOVES,"Field move list");

uint16_t bag_field_disc(uint16_t move) {
    for(int i=0;i<BAG_FIELD_MOVES;i++)
        if(menu_moves[i].move==move)return menu_moves[i].disc;
    return 0;
}

// This build accepts a naturally learned Rock Smash on land and underwater
// even before HM06 is available. The other eight HMs need their discs.
static bool needs_disc(uint16_t move,uint16_t item) {
    return item>=BAG_HM_CUT && move!=BD_ROCK_SMASH;
}

int bag_field_moves(const Bag *bag,const PartyMon *p,bool can_share,uint16_t *out) {
    if(!eligible(p))return 0;
    // Preserve the learned order first, then the original machine order.
    unsigned seen=0;
    int n=0;
    for(int slot=0;slot<BD_MOVE_SLOTS;slot++) {
        unsigned known=party_move_id(p,slot);
        if(!known)continue;
        for(int i=0;i<BAG_FIELD_MOVES;i++) {
            if(menu_moves[i].move!=known || (seen&(1u<<i)))continue;
            uint16_t item=menu_moves[i].disc;
            if(needs_disc(known,item) && (!bag || !bag_quantity(bag,item)))break;
            if(known==BD_SOFTBOILED || known==BD_MILK_DRINK) {
                if(!can_share)break;
                can_share=false;
            }
            if(!out)return 1;
            out[n++]=known;
            seen|=1u<<i;
            break;
        }
    }
    if(bag)for(int i=0;i<BAG_FIELD_MOVES;i++) {
        FieldMove f=menu_moves[i];
        if(!f.disc || (seen&(1u<<i)) || !bag_quantity(bag,f.disc))continue;
        if(!field_compatible(party_species(p),f.move))continue;
        if(!out)return 1;
        out[n++]=f.move;
    }
    return n;
}

bool bag_ride_user(const Bag *bag,const PartyMon *p,uint16_t move) {
    if(!bag || !p || !eligible(p))return false;
    uint16_t id=move==BD_SURF?BAG_HM_SURF:move==BD_FLY?BAG_HM_FLY:move==BD_DIVE?BAG_HM_DIVE:0;
    if(!id || !bag_quantity(bag,id))return false;
    if(field_compatible(party_species(p),move))return true;
    for(int j=0;j<BD_MOVE_SLOTS;j++)if(party_move_id(p,j)==move)return true;
    return false;
}

int bag_field_user(const Bag *bag,const Party *party,uint16_t move) {
    // engine/events/field_move_hms.asm gives a learned move priority.
    if(!bd_move(move))return -1;
    bool owned=false;
    for(int i=0;i<BAG_TM_SIZE;++i) {
        if(bd_tm_move(DISC_BASE+i)!=move)continue;
        owned=bag && bag->tmhm[i];
        if(!owned && needs_disc(move,DISC_BASE+i))return -1;
        break;
    }
    int compatible=-1;
    for(int i=0;i<party_count(party);++i) {
        const PartyMon *p=party_peek(party,i);
        if(!eligible(p))continue;
        for(int k=0;k<BD_MOVE_SLOTS;k++)if(party_move_id(p,k)==move)return i;
        if(owned && compatible<0 && field_compatible(party_species(p),move))compatible=i;
    }
    return compatible;
}

bool bag_pp_target(uint16_t id) {
    const BagItem *it=bag_item(id);
    return it && it->effect==BAG_FX_RESTORE_PP && id!=BAG_ELIXIR && id!=BAG_MAX_ELIXIR;
}
static bool pp_item(PartyMon *p,const BattleMon *m,int k,uint16_t id) {
    if((unsigned)k>=4)return false;
    const BdMove *move=bd_move(m->move[k]);
    if(!move)return false;
    int ups=p->bytes[PM_PP+k]>>6;
    int limit=party_pp_max(p,k),n=m->pp[k];
    if(id==BAG_PP_UP || id==BAG_PP_MAX) {
        // Follow PP Max's item description here. The original RestorePPEffect
        // dispatch accidentally routes it through the ordinary Ether branch.
        if(ups>=3 || move->pp<5)return false;
        ups=id==BAG_PP_UP?ups+1:3;
        int new_limit=party_boosted_pp(move->pp,ups);
        n+=new_limit-limit;
        limit=new_limit;
    } else {
        if(n>=limit)return false;
        n+=id==BAG_MAX_ETHER || id==BAG_MAX_ELIXIR?63:10;
    }
    p->bytes[PM_PP+k]=(uint8_t)((ups<<6)|(n>limit?limit:n));
    return true;
}

unsigned bag_level_cap(bool limits,unsigned badges) {
    // engine/pokemon/level_cap.asm, LevelCapBadgeTable
    if(!limits || badges>=2)return BD_LEVEL_CAP;
    return badges?33:16;
}

static void update_stats(BattleMon *m) {
    // UpdateStatsAfterItem recalculates stats only. HP EV removal
    // clamps current HP to the new maximum without healing or reviving.
    unsigned hp=m->hp;
    battle_recalc(m);
    m->hp=hp<m->max_hp?hp:m->max_hp;
}

int bag_train(Bag *bag,PartyMon *target,unsigned choice) {
    // engine/events/bottle_cap_training.asm. Edit the inherited IVs in the
    // original packed fields, retaining both spare bits via party_write.
    static const uint8_t stat[7]={0,0,1,2,4,5,3};
    if(choice>=7 || !eligible(target) || !target->bytes[PM_LEVEL] ||
       target->bytes[PM_LEVEL]>BD_LEVEL_CAP)return BAG_TRAIN_INVALID;
    BattleMon m;
    party_read(target,&m);
    bool changed=false;
    for(unsigned i=0;i<6;++i) {
        if(choice && i!=stat[choice])continue;
        if(m.iv[i]<31)changed=true;
        m.iv[i]=31;
    }
    if(!changed)return BAG_TRAIN_MAX;
    if(!bag_remove(bag,choice?BAG_SILVER_CAP:BAG_GOLD_CAP,1))return BAG_TRAIN_MISSING;
    update_stats(&m);
    party_write(target,&m);
    return BAG_TRAINED;
}

// Evaluate a prospective action on a private copy. Failed actions must leave
// status, IV packing, unrelated PP Up counts and the Bag byte-for-byte intact.
static unsigned apply_item(const Bag *bag,uint16_t id,PartyMon *p,int slot,
                           unsigned quantity,unsigned cap) {
    const BagItem *it=bag_item(id);
    if(!it || !eligible(p) || !quantity || quantity>BAG_STACK_MAX ||
       quantity>(unsigned)bag_quantity(bag,id))return 0;
    BattleMon m;
    party_read(p,&m);
    const BdSpecies *base=bd_species(m.species);
    if(!m.max_hp || m.hp>m.max_hp || !m.level || m.level>BD_LEVEL_CAP)return 0;
    int amount=it->manual;
    bool recalc=false;
    switch(it->effect) {
    case BAG_FX_TEACH: {
        uint16_t move=bd_tm_move(id);
        if(!bd_can_learn_tm(m.species,move) || !teach_move(&m,move,slot,false))return 0;
        break;
    }
    case BAG_FX_RESTORE_PP:
        if(bag_pp_target(id))return pp_item(p,&m,slot,id);
        else {
            bool changed=false;
            for(int i=0;i<4;i++)changed|=pp_item(p,&m,i,id);
            return changed;
        }
    case BAG_FX_REVIVE: case BAG_FX_REVIVAL_HERB:
        if(m.hp)return false;
        m.hp=id==BAG_REVIVE?m.max_hp/2:m.max_hp;
        if(!m.hp)m.hp=1;
        m.status=0;
        break;
    case BAG_FX_STATUS_HEALING: case BAG_FX_HEAL_POWDER:
        if(!m.hp || !(m.status&amount))return false;
        m.status=0;
        break;
    case BAG_FX_FULL_RESTORE:
        if(!m.hp || (m.hp==m.max_hp && !m.status))return false;
        if(m.hp<m.max_hp)p->bytes[PM_UNUSED]=0;
        m.hp=m.max_hp;
        m.status=0;
        break;
    case BAG_FX_RESTORE_HP: case BAG_FX_ENERGYPOWDER: case BAG_FX_ENERGY_ROOT:
        if(!m.hp || m.hp==m.max_hp)return false;
        // ItemRestoreHP handles these fractions after GetHealingItemAmount.
        if(id==BAG_SITRUS_BERRY)amount=m.max_hp/4;
        else if(!amount)amount=m.max_hp/2;
        if(!amount)amount=1;
        if(amount>m.max_hp-m.hp)amount=m.max_hp-m.hp;
        m.hp+=amount;
        break;
    case BAG_FX_VITAMIN: {
        int room=510;
        for(int i=0;i<6;i++)room-=m.ev[i];
        if(room<=0 || m.ev[amount]>=252 || base->hp==1)return false;
        if(room>10)room=10;
        if(room>252-m.ev[amount])room=252-m.ev[amount];
        m.ev[amount]+=room;
        recalc=true;
        break;
    }
    case BAG_FX_POMEG_TAMATO_BERRY: case BAG_FX_EVRESET_BERRY:
        if(!m.ev[amount])return false;
        if(it->effect==BAG_FX_EVRESET_BERRY)m.ev[amount]=0;
        else {
            m.ev[amount]=m.ev[amount]<10?0:m.ev[amount]-10;
        }
        recalc=true;
        break;
    case BAG_FX_BERRY_HAPPINESS:
        // Rocket Ball can also prevent a change at zero happiness.
        return care_item(p,id)!=0;
    case BAG_FX_MINT:
        m.nature=amount;
        recalc=true;
        break;
    case BAG_FX_ABILITY_UP: {
        // AbilityUp clears the full ability mask on a nonzero normal slot.
        // A reserved slot in imported data must not turn into a hidden one.
        unsigned slot=p->bytes[PM_PERSONALITY]&0x60;
        if(slot==0x40)return false;
        p->bytes[PM_PERSONALITY]=(p->bytes[PM_PERSONALITY]&~0x60)|(slot?0:0x20);
        return true;
    }
    case BAG_FX_ABILITY_PLUS:
        if(!base->ability[2] || (p->bytes[PM_PERSONALITY]&0x60)==0x40)return false;
        p->bytes[PM_PERSONALITY]=(p->bytes[PM_PERSONALITY]&~0x60)|0x40;
        return true;
    case BAG_FX_PINKAN_BERRY: case BAG_FX_PINK_CURE:
        if(((p->bytes[PM_FORM]&PARTY_PINK)!=0)==(id==BAG_PINKAN_BERRY))return false;
        p->bytes[PM_FORM]^=PARTY_PINK;
        return true;
    case BAG_FX_EXP_CANDY: case BAG_FX_RARE_CANDY: {
        if(cap>BD_LEVEL_CAP || m.level>=cap)return 0;
        unsigned old=m.level;
        if(id==BAG_RARE_CANDY) {
            if(quantity>cap-old)quantity=cap-old;
            m.level+=quantity;
            m.exp=bd_xp(m.species,m.level);
        } else {
            m.exp+=quantity*amount;
            while(m.level<BD_LEVEL_CAP && m.exp>=bd_xp(m.species,m.level+1))m.level++;
            if(m.level>cap || m.level==BD_LEVEL_CAP) {
                m.level=cap;
                m.exp=bd_xp(m.species,cap);
            }
        }
        if(m.level!=old) {
            // Both candy routines add the HP difference even from zero.
            int lost=m.max_hp-m.hp;
            battle_recalc(&m);
            m.hp=m.max_hp>lost?m.max_hp-lost:0;
        }
        break;
    }
    default:return false;
    }
    if(recalc)update_stats(&m);
    party_write(p,&m);
    care_item(p,id);
    return quantity;
}

bool bag_can_use(const Bag *bag,uint16_t id,const PartyMon *target,int slot) {
    if(!target)return false;
    PartyMon next=*target;
    return apply_item(bag,id,&next,slot,1,BD_LEVEL_CAP)!=0;
}

unsigned bag_use_selected(Bag *bag,uint16_t id,PartyMon *target,int slot,
                          unsigned quantity,unsigned cap,int row) {
    const BagItem *it=bag_item(id);
    if(!target || !it)return 0;
    if(quantity!=1 && it->effect!=BAG_FX_RARE_CANDY && it->effect!=BAG_FX_EXP_CANDY)return 0;
    PartyMon next=*target;
    unsigned used=apply_item(bag,id,&next,slot,quantity,cap);
    if(!used || (it->effect!=BAG_FX_TEACH && !bag_remove_selected(bag,id,row,used)))return 0;
    *target=next;
    return used;
}

bool bag_use(Bag *bag,uint16_t id,PartyMon *target,int slot) {
    return bag_use_selected(bag,id,target,slot,1,BD_LEVEL_CAP,-1)!=0;
}

unsigned bag_candy(Bag *bag,uint16_t id,PartyMon *target,unsigned quantity,unsigned cap) {
    const BagItem *item=bag_item(id);
    if(!item || (item->effect!=BAG_FX_EXP_CANDY && item->effect!=BAG_FX_RARE_CANDY))return 0;
    return bag_use_selected(bag,id,target,-1,quantity,cap,-1);
}

bool bag_use_team(Bag *bag,uint16_t id,Party *team) {
    return bag_use_team_selected(bag,id,team,-1);
}
bool bag_use_team_selected(Bag *bag,uint16_t id,Party *team,int row) {
    if(id!=BAG_SACRED_ASH || !team || !bag_quantity(bag,id))return false;
    // _SacredAsh first checks for one fainted member, then calls HealParty
    // on the entire team. This also restores PP and cures status.
    for(int i=0;i<party_count(team);i++) {
        PartyMon *mon=party_at(team,i);
        if(!eligible(mon) || be16(mon->bytes+PM_HP) || !be16(mon->bytes+PM_MAX_HP))continue;
        if(!bag_remove_selected(bag,id,row,1))return false;
        party_heal(team);
        return true;
    }
    return false;
}

bool bag_is_mail(uint16_t id) {
    // data/items/mail_items.asm includes Postcard between Breeze and Rocket Mail.
    return id==BAG_FLOWER_MAIL || (id>=BAG_SURF_MAIL && id<=BAG_MIRAGE_MAIL) ||
           (id>=BAG_GLITTER_MAIL && id<=BAG_ZIGZAG_MAIL);
}
static bool exchange_held(Bag *bag,uint16_t id,uint16_t old,int row) {
    // TryGiveItemToPartymon requires removing attached mail first.
    if(bag_is_mail(old))return false;
    if(!bag_quantity(bag,id))return false;
    int pocket=pocket_for(id);
    if(bag_add(bag,old,1)) {
        // Adding a different item can only top up or append, so the source
        // row checked by bag_give_selected has not moved.
        if(row>=0)take_stack(bag,pocket,row,1);
        else take_from(bag,0,BAG_POCKETS-1,id,1);
        return true;
    }
    // A full pocket can still accept the previous item when the gift
    // removes a whole stack. Move that entry to the end, matching a toss
    // followed by a receive. No temporary copy of the entire inventory.
    if(pocket<0 || pocket==BAG_TMS || pocket==BAG_KEY || pocket_for(old)!=pocket)return false;
    const Pocket *p=pockets+pocket;
    if(bag_count(bag,pocket)!=p->capacity)return false;
    uint8_t *start=bag->data+p->offset+1;
    uint8_t *last=start+(p->capacity-1)*p->stride;
    // GiveItemToPokemon tosses one from the selected row before receiving
    // the old item. A singleton elsewhere cannot make room for this swap.
    uint8_t *first=row<0?start:start+row*p->stride;
    uint8_t *end=row<0?last:first;
    for(uint8_t *e=first;e<=end;e+=p->stride) {
        if(entry_id(p,e)!=id || entry_quantity(p,e)!=1)continue;
        memmove(e,e+p->stride,(size_t)(last-e));
        write_entry(p,last,old,1);
        return true;
    }
    return false;
}

bool bag_give(Bag *bag,uint16_t id,PartyMon *target) {
    return bag_give_selected(bag,id,target,-1);
}

bool bag_give_selected(Bag *bag,uint16_t id,PartyMon *target,int row) {
    const BagItem *item=bag_item(id);
    if (!bag || !item || !item->can_hold || !eligible(target)) return false;
    int pocket=item->pocket;
    if(row>=0 && (bag_id(bag,pocket,row)!=id || !bag_stack(bag,pocket,row)))return false;
    uint16_t old=party_item(target);
    if(old==id)return false;
    if(old) {
        if(!exchange_held(bag,id,old,row))return false;
    } else if(!(row<0?bag_remove(bag,id,1):bag_remove_stack(bag,pocket,row,1)))return false;
    party_set_item(target,id);
    return true;
}

bool bag_take(Bag *bag,PartyMon *target) {
    if (!eligible(target)) return false;
    BattleMon m;
    party_read(target,&m);
    if (!m.item || !bag_add(bag,m.item,1)) return false;
    party_set_item(target,BAG_NONE);
    return true;
}

static bool valid_blocks(const uint8_t *data,const uint8_t *tmhm,const uint8_t *shells) {
    for (int i=0;i<=BAG_PC;i++) {
        if (i==BAG_TMS) continue;
        const Pocket *p=pockets+i;
        int n=data[p->offset];
        if (n>p->capacity) return false;
        const uint8_t *e=data+p->offset+1;
        for (;n>0;n--,e+=p->stride) {
            int q=entry_quantity(p,e);
            if (*e==0xff || !entry_id(p,e) || q<1 || q>BAG_STACK_MAX) return false;
        }
        if (*e!=0xff) return false;
    }
    for (int i=0;i<BAG_TM_SIZE;i++) if (tmhm[i]>BAG_STACK_MAX) return false;
    return be16(shells)!=0x5348 || be16(shells+2)<=BAG_SHELL_MAX;
}

bool bag_import(Bag *bag,const uint8_t *data,size_t len,const uint8_t *tmhm,
                size_t tm_len,const uint8_t *shells,size_t shell_len) {
    if (!bag || !data || !tmhm || !shells || len<BAG_DATA_SIZE ||
        tm_len<BAG_TM_SIZE || shell_len<BAG_SHELL_SIZE ||
        !valid_blocks(data,tmhm,shells)) return false;
    memmove(bag->data,data,BAG_DATA_SIZE);
    memmove(bag->tmhm,tmhm,BAG_TM_SIZE);
    memmove(bag->shells,shells,BAG_SHELL_SIZE);
    return true;
}

bool bag_export(const Bag *bag,uint8_t *data,size_t len,uint8_t *tmhm,
                size_t tm_len,uint8_t *shells,size_t shell_len) {
    if (!bag || !data || !tmhm || !shells || len<BAG_DATA_SIZE ||
        tm_len<BAG_TM_SIZE || shell_len<BAG_SHELL_SIZE ||
        !valid_blocks(bag->data,bag->tmhm,bag->shells)) return false;
    memmove(data,bag->data,BAG_DATA_SIZE);
    memmove(tmhm,bag->tmhm,BAG_TM_SIZE);
    memmove(shells,bag->shells,BAG_SHELL_SIZE);
    return true;
}

// Keep the last few visible icons. Each record has eight big-endian
// RGBA5551 colors followed by 24x24 row-major CI4 pixels, high index first.
#include "menu_pages.h"
enum { ICON_BYTES=16+BAG_ICON_SIZE*BAG_ICON_SIZE/2, ICON_SLOTS=6 };

static const uint8_t *load_icon(uint16_t id) {
    static uint8_t records[ICON_SLOTS][ICON_BYTES] __attribute__((aligned(16)));
    static uint16_t cached[ICON_SLOTS];
    static int next;
    if (!id) return NULL;
    for (int i=0;i<ICON_SLOTS;i++) if (id==cached[i]) return records[i];
    const BagItem *item=bag_item(id);
    if (!item) return NULL;
    uint8_t *icon=records[next];
    cached[next]=0;
    static MenuPages bank;
    uint8_t scratch[ICON_BYTES] __attribute__((aligned(16)));
#ifdef __mips__
    const char *file="bag.icons";
#else
    const char *file="filesystem/bag.icons";
#endif
    if(!menu_page(&bank,file,ITEM_COUNT,ICON_BYTES,item-items,icon,scratch))return NULL;
    cached[next]=id;
    next=(next+1)%ICON_SLOTS;
    return icon;
}

bool bag_icon(uint16_t id,uint16_t *fb,int x,int y,int scale) {
    if (!fb || scale<1 || scale>2 || x>=320 || y>=240 ||
        x<=-BAG_ICON_SIZE*scale || y<=-BAG_ICON_SIZE*scale) return false;
    const uint8_t *icon=load_icon(id);
    if (!icon) return false;
    for (int j=0;j<BAG_ICON_SIZE;j++) {
        for (int i=0;i<BAG_ICON_SIZE;i++) {
            uint8_t pair=icon[16+(j*BAG_ICON_SIZE+i)/2];
            int index=i&1?pair&15:pair>>4;
            if (!index || index>=8) continue;
            uint16_t color=be16(icon+index*2);
            for (int dy=0;dy<scale;dy++) for (int dx=0;dx<scale;dx++) {
                int u=x+i*scale+dx, v=y+j*scale+dy;
                if ((unsigned)u<320 && (unsigned)v<240) fb[v*320+u]=color;
            }
        }
    }
    return true;
}

bool bag_pocket_icon_color(int pocket,uint16_t *fb,int x,int y,int scale,uint16_t color) {
    if (!fb || (unsigned)pocket>=BAG_POCKETS || scale<1 || scale>2 ||
        x>=320 || y>=240 || x<=-BAG_POCKET_ICON_SIZE*scale || y<=-BAG_POCKET_ICON_SIZE*scale)
        return false;
    for (int j=0;j<BAG_POCKET_ICON_SIZE;j++) {
        unsigned row=pocket_icons[pocket][j];
        for (int i=0;i<BAG_POCKET_ICON_SIZE;i++) {
            if (!(row&(0x80u>>i))) continue;
            for (int dy=0;dy<scale;dy++) for (int dx=0;dx<scale;dx++) {
                int u=x+i*scale+dx, v=y+j*scale+dy;
                if ((unsigned)u<320 && (unsigned)v<240) fb[v*320+u]=color;
            }
        }
    }
    return true;
}

bool bag_pocket_icon(int pocket,uint16_t *fb,int x,int y,int scale) {
    return bag_pocket_icon_color(pocket,fb,x,y,scale,0xffff);
}
