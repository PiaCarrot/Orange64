#include "bag.h"
#include "battle.h"
#include "care.h"
#include "teach.h"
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

// Item descriptions are only read by the selected Bag row. Keep the
// English notes in ROM alongside their icons, with identical row order.
const char *bag_description(uint16_t id) {
    const BagItem *it=bag_item(id);
    if(!it)return "";
#ifdef __mips__
    enum { BYTES=112 };
    static pi_addr_t base;
    static uint16_t current;
    static _Alignas(16) char row[BYTES];
    if(!base) {
        if(dfs_rom_size("bag.notes")!=ITEM_COUNT*BYTES)return "";
        base=dfs_rom_addr("bag.notes");
        if(!base)return "";
    }
    if(current!=id) {
        data_cache_hit_invalidate(row,sizeof(row));
        dma_wait_finished(dma_read_async(row,base+(it-items)*BYTES,BYTES));
        row[BYTES-1]=0;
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

static bool add_to(Bag *bag,int pocket,uint16_t id,int quantity) {
    if (!bag || pocket<0 || quantity<=0) return false;
    if (pocket==BAG_TMS) {
        uint8_t *q=bag->tmhm+(id-DISC_BASE);
        if (quantity>BAG_STACK_MAX-*q) return false;
        *q+=quantity;
        return true;
    }
    const Pocket *p=pockets+pocket;
    uint8_t *count=bag->data+p->offset;
    if (*count>p->capacity) return false;
    int limit=p->stride==1?1:BAG_STACK_MAX;
    int room=(p->capacity-*count)*limit;
    uint8_t *end=count+1+*count*p->stride;
    if (p->stride>1) {
        // Check the whole request before changing any partly filled stack.
        for (uint8_t *e=count+1;e!=end;e+=p->stride)
            if (entry_id(p,e)==id) room+=limit-entry_quantity(p,e);
    }
    if (quantity>room) return false;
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

bool bag_remove_stack(Bag *bag,int pocket,int slot,int quantity) {
    if ((unsigned)pocket>=BAG_POCKETS || quantity<1 || quantity>bag_stack(bag,pocket,slot))
        return false;
    if (pocket==BAG_TMS) {
        bag->tmhm[bag_id(bag,pocket,slot)-DISC_BASE]-=quantity;
    } else {
        const Pocket *p=pockets+pocket;
        uint8_t *count=bag->data+p->offset;
        take_entry(p,count,count+1+p->stride*slot,quantity);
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

bool bag_can_teach(const Bag *bag,uint16_t id,const PartyMon *target) {
    if(!eligible(target) || !bag_quantity(bag,id))return false;
    uint16_t move=bd_tm_move(id);
    if(!move || !bd_can_learn_tm(party_species(target),move))return false;
    BattleMon m;
    party_read(target,&m);
    return teach_move(&m,move,-1,true);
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

bool bag_ride_user(const Bag *bag,const PartyMon *p,uint16_t move) {
    if(!bag || !p || !eligible(p))return false;
    uint16_t id=move==BD_SURF?BAG_HM_SURF:move==BD_FLY?BAG_HM_FLY:move==BD_DIVE?BAG_HM_DIVE:0;
    if(!id || !bag_quantity(bag,id))return false;
    if(field_compatible(party_species(p),move))return true;
    BattleMon m;
    party_read(p,&m);
    for(int j=0;j<BD_MOVE_SLOTS;j++)if(m.move[j]==move)return true;
    return false;
}

int bag_field_user(const Bag *bag,const Party *party,uint16_t move) {
    // engine/events/field_move_hms.asm. Even a natural HM user needs the
    // corresponding disc. Non-HM moves can be known without a machine.
    if(!bd_move(move))return -1;
    bool owned=false;
    for(int i=0;i<BAG_TM_SIZE;++i) {
        if(bd_tm_move(DISC_BASE+i)!=move)continue;
        owned=bag && bag->tmhm[i];
        if(!owned && i>=BD_NUM_TMS)return -1;
        break;
    }
    int compatible=-1;
    for(int i=0;i<party_count(party);++i) {
        const PartyMon *p=party_peek(party,i);
        if(!eligible(p))continue;
        BattleMon m;
        party_read(p,&m);
        for(int k=0;k<BD_MOVE_SLOTS;++k)if(m.move[k]==move)return i;
        if(owned && compatible<0 && field_compatible(m.species,move))compatible=i;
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
    case BAG_FX_ABILITY_UP:
        if((p->bytes[PM_PERSONALITY]&0x60)==0x40)return false;
        p->bytes[PM_PERSONALITY]^=0x20;
        return true;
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

static unsigned use_item(Bag *bag,uint16_t id,PartyMon *target,int slot,
                         unsigned quantity,unsigned cap) {
    if(!target)return 0;
    PartyMon next=*target;
    unsigned used=apply_item(bag,id,&next,slot,quantity,cap);
    if(!used || (bag_item(id)->effect!=BAG_FX_TEACH && !bag_remove(bag,id,used)))return 0;
    *target=next;
    return used;
}

bool bag_use(Bag *bag,uint16_t id,PartyMon *target,int slot) {
    return use_item(bag,id,target,slot,1,BD_LEVEL_CAP)!=0;
}

unsigned bag_candy(Bag *bag,uint16_t id,PartyMon *target,unsigned quantity,unsigned cap) {
    const BagItem *item=bag_item(id);
    if(!item || (item->effect!=BAG_FX_EXP_CANDY && item->effect!=BAG_FX_RARE_CANDY))return 0;
    return use_item(bag,id,target,-1,quantity,cap);
}

bool bag_use_team(Bag *bag,uint16_t id,Party *team) {
    if(id!=BAG_SACRED_ASH || !team || !bag_quantity(bag,id))return false;
    // _SacredAsh first checks for one fainted member, then calls HealParty
    // on the entire team. This also restores PP and cures status.
    for(int i=0;i<party_count(team);i++) {
        PartyMon *mon=party_at(team,i);
        if(!eligible(mon) || be16(mon->bytes+PM_HP) || !be16(mon->bytes+PM_MAX_HP))continue;
        if(!bag_remove(bag,id,1))return false;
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
static bool exchange_held(Bag *bag,uint16_t id,uint16_t old) {
    // TryGiveItemToPartymon requires removing attached mail first.
    if(bag_is_mail(old))return false;
    if(!bag_quantity(bag,id))return false;
    if(bag_add(bag,old,1)) {
        take_from(bag,0,BAG_POCKETS-1,id,1);
        return true;
    }
    // A full pocket can still accept the previous item when the gift
    // removes a whole stack. Move that entry to the end, matching a toss
    // followed by a receive. No temporary copy of the entire inventory.
    int pocket=pocket_for(id);
    if(pocket<0 || pocket==BAG_TMS || pocket==BAG_KEY || pocket_for(old)!=pocket)return false;
    const Pocket *p=pockets+pocket;
    if(bag_count(bag,pocket)!=p->capacity)return false;
    uint8_t *start=bag->data+p->offset+1;
    uint8_t *last=start+(p->capacity-1)*p->stride;
    for(uint8_t *e=start;e<=last;e+=p->stride) {
        if(entry_id(p,e)!=id || entry_quantity(p,e)!=1)continue;
        memmove(e,e+p->stride,(size_t)(last-e));
        write_entry(p,last,old,1);
        return true;
    }
    return false;
}

bool bag_give(Bag *bag,uint16_t id,PartyMon *target) {
    const BagItem *item=bag_item(id);
    if (!bag || !item || !item->can_hold || !eligible(target)) return false;
    BattleMon m;
    party_read(target,&m);
    if (m.item==id) return false;
    if (m.item ? !exchange_held(bag,id,m.item) : !bag_remove(bag,id,1)) return false;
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
#ifdef __mips__
    static pi_addr_t base;
    if(!base) {
        if(dfs_rom_size("bag.icons")!=ITEM_COUNT*ICON_BYTES)return NULL;
        base=dfs_rom_addr("bag.icons");
        if(!base)return NULL;
    }
    data_cache_hit_invalidate(icon,ICON_BYTES);
    dma_wait_finished(dma_read_async(icon,base+(item-items)*ICON_BYTES,ICON_BYTES));
#else
    FILE *in=fopen("filesystem/bag.icons","rb");
    if (!in) return NULL;
    bool ok=!fseek(in,(long)(item-items)*ICON_BYTES,SEEK_SET) &&
            fread(icon,1,ICON_BYTES,in)==ICON_BYTES;
    fclose(in);
    if (!ok) return NULL;
#endif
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
