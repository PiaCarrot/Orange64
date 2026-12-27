#include "gbc_cart.h"
#include "bag.h"
#include "battle_data.h"
#include <string.h>

// IslandWalker dc2ab13c, pokeiw.sym. Offsets are bank * $2000 + address -
// $a000. The older 32 KiB IslandWalkerCodex cartridge has a different layout.
enum {
    MAIN = 0x2009, BACKUP = 0x1309,
    BOXES = 0x8000, SAVED_BOXES = 0x85dc, PHASE = 0x8bb8,
    BOX_STRIDE = 50,
    // Relative to sPlayerData or sBackupPlayerData.
    SECRET = 0x3a3, START = 0x3b, ACTIVE_BOX = 0x6a3, SPRITE_VERSION = 0x6e7,
    TEAM = 0x747, CAUGHT = TEAM+PARTY_DATA_SIZE, DEX_BYTES_GBC = 63,
    SEEN = CAUGHT+DEX_BYTES_GBC,
    SPECIES_TABLE = 0xa9f, CONVERSION_SUM = 0xb9f, CORE_SUM = 0xba1,
    OT = 8+PARTY_CAPACITY*PARTY_MON_SIZE, NICK = OT+PARTY_CAPACITY*PARTY_NAME_SIZE,
    DB_BITS = (BOX_BANK_COUNT*BOX_BANK_ENTRIES+7)/8,
    BATTLE_FORM = BD_AEGISLASH_SHIELD
};

_Static_assert(BOX_METADATA_SIZE == SAVED_BOXES-BOXES && BOX_METADATA_SIZE == PHASE-SAVED_BOXES &&
               BOX_RECORD_SIZE == 52 && BOX_COUNT == 30 && BOX_CAPACITY == 20 &&
               BOX_BANK_ENTRIES == 157 && BOX_BANK_COUNT == 4, "IslandWalker PC format");
_Static_assert(BAG_DATA_SIZE == 1756 && PARTY_DATA_SIZE == 434 &&
               BD_AEGISLASH_SHIELD == 499 && BD_FIRST_MEGA_POKEMON == 502 &&
               BD_NUM_POKEMON == 552 && BD_NUM_ATTACKS == 569, "IslandWalker link IDs");
_Static_assert(3+2*2+2*4 <= GBC_MAX_DIRTY, "Transfer Pak page budget");

typedef struct {
    unsigned core, items, moves, sprites, inventory, trees, roamers;
} Copy;

// SaveIndexTables and LoadIndexTables access sItemIndexTable while bank 1
// (sPokemonIndexTable) is still selected, even though its label is in bank 0.
static const Copy saves[] = {
    {MAIN,   0x3100,0x0d00,0x3d60,0xa8dc,0xa1a1,0x8d00},
    {BACKUP, 0x1200,0x0f00,0x1eb0,0xafba,0xa1c0,0x8d5a}
};

static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1]<<8));
}

static void put16(uint8_t *p, uint16_t n) {
    p[0]=(uint8_t)n;
    p[1]=(uint8_t)(n>>8);
}

static uint16_t sum16(const uint8_t *p, unsigned n) {
    unsigned total=0;
    while(n--) total+=*p++;
    return (uint16_t)total;
}

bool gbc_header_valid(const uint8_t header[GBC_HEADER_SIZE]) {
    // Includes the 15-byte title, CGB-only flag, licensee, MBC3+RTC+RAM,
    // 4 MiB ROM, 64 KiB RAM and header checksum. Skip the build-specific
    // global checksum. The standard and debug builds share this header.
    static const uint8_t id[]="PM_ORANGEIWBYTE\xc0" "01\0\x10\x07\x05\x01\x33\0\xea";
    _Static_assert(sizeof(id)-1 == 0x4e - 0x34,"Game Boy cartridge header");
    return header && !memcmp(header+0x34,id,sizeof(id)-1);
}

static uint32_t trainer_key(const uint8_t *p) {
    // Trainer ID and seven name bytes, start day/time, then secret ID.
    uint32_t id=2166136261u;
    for(unsigned i=0;i<9;i++) id=(id^p[i])*16777619u;
    for(unsigned i=0;i<4;i++) id=(id^p[START+i])*16777619u;
    for(unsigned i=0;i<2;i++) id=(id^p[SECRET+i])*16777619u;
    return id?id:1u;
}

uint32_t gbc_identity(const uint8_t *sram, size_t size) {
    if(!sram || size!=GBC_SRAM_SIZE) return 0;
    // None of these bytes share a page with any Transfer Pak write, even
    // after a disconnect that interrupts a core checksum update.
    return trainer_key(sram+MAIN);
}

// engine/events/fruit_tree_storage.asm, ValidateExtendedFruitTreeCopy.
static bool valid_trees(const uint8_t *p) {
    if(*p==0 || *p==0xff) {
        for(unsigned i=1;i<31;i++) if(p[i]!=p[0]) return false;
        return true;
    }
    return p[0]==0xf1 && p[1]==1 && (uint8_t)sum16(p+2,28)==p[30];
}

static bool tagged(const uint8_t *p) {
    return p[0]=='R' && p[1]=='M';
}

// engine/menus/save.asm, LoadRoamerDetails. A footer on its own indicates
// a torn header. Legacy saves have neither tag and no mirrored checksum.
static bool valid_roamers(const uint8_t *p, uint16_t core) {
    if(!tagged(p)) return p[88]!='R' || (p[89]!='E' && p[89]!='M');
    return (p[2]==1 || p[2]==2) && le16(p+3)==core && le16(p+86)==sum16(p+5,81) &&
           p[88]=='R' && p[89]==(p[2]==1?'M':'E');
}

static bool marked(const uint8_t *p) {
    return p[-1]==101 && p[CORE_SUM+2]==129;
}

// VerifyChecksum and VerifyBackupChecksum. The inventory checksum is added
// numerically. The conversion checksum is included in the core as two bytes.
static bool valid_copy(const uint8_t *sram, const Copy *copy) {
    const uint8_t *p=sram+copy->core, *bag=sram+copy->inventory;
    if(!marked(p) || !valid_trees(sram+copy->trees)) return false;
    uint16_t inventory=sum16(bag,BAG_DATA_SIZE);
    if(inventory!=le16(bag+BAG_DATA_SIZE)) return false;
    uint16_t conv=sum16(sram+copy->moves,512);
    if(p[SPRITE_VERSION]) conv+=sum16(sram+copy->sprites,256);
    uint16_t core=sum16(p,CORE_SUM)+inventory;
    return conv==le16(p+CONVERSION_SUM) && core==le16(p+CORE_SUM) &&
           valid_roamers(sram+copy->roamers,core);
}

// engine/pc/bills_pc.asm, OpenPokeDB. Both entry and bank are one-based.
// The last 28 bytes of each bank are outside the database.
static unsigned db_offset(unsigned bank, unsigned entry) {
    static const uint8_t banks[BOX_BANK_COUNT]={2,3,6,7};
    if(!bank || bank>BOX_BANK_COUNT || !entry || entry>BOX_BANK_ENTRIES) return 0;
    return banks[bank-1]*GBC_BANK_SIZE+(entry-1)*BOX_RECORD_SIZE;
}

static unsigned slot_offset(const uint8_t *p, unsigned slot) {
    return db_offset(p[BOX_CAPACITY+slot],p[slot]);
}

static bool in_use(const uint8_t *bits, unsigned bank, unsigned entry) {
    unsigned n=(bank-1)*BOX_BANK_ENTRIES+entry-1;
    return (bits[n>>3] & (1u<<(n&7)))!=0;
}

static bool scan_boxes(const uint8_t *p, uint8_t *bits, bool committed) {
    for(unsigned b=0;b<BOX_COUNT;b++,p+=BOX_STRIDE) {
        if(committed && p[BOX_STRIDE-1]>=BOX_THEME_COUNT) return false;
        for(unsigned i=0;i<BOX_CAPACITY;i++) {
            unsigned entry=p[i], bank=p[i+BOX_CAPACITY];
            if(!entry) continue; // null pointer, bank byte ignored by BillsPC
            if(!db_offset(bank,entry)) {
                if(committed) return false;
                continue;
            }
            if(committed && in_use(bits,bank,entry)) return false;
            unsigned n=(bank-1)*BOX_BANK_ENTRIES+entry-1;
            bits[n>>3]|=(uint8_t)(1u<<(n&7));
        }
    }
    return true;
}

static void read_name(const uint8_t *src, unsigned n, char *out) {
    PartyMon text={0};
    char name[PARTY_NAME_SIZE];
    memcpy(text.nickname,src,n);
    text.nickname[n]=0x50;
    party_name(&text,name);
    memcpy(out,name,strlen(name)+1);
}

GbcResult gbc_open(GbcCart *cart, uint8_t *sram, size_t size) {
    if(!cart) return GBC_INVALID;
    *cart=(GbcCart){0};
    if(!sram || size!=GBC_SRAM_SIZE) return GBC_INVALID;
    if(!marked(sram+MAIN) && !marked(sram+BACKUP)) return GBC_NO_SAVE;
    bool main=valid_copy(sram,saves), backup=valid_copy(sram,saves+1);
    if(!main && !backup) return GBC_DAMAGED;
    // TryLoadSaveFile discards the active PC directory on an ordinary
    // load. If interrupted mid-save it may instead copy active to backup.
    // Only IslandWalker should decide how to finish that transaction.
    if(sram[PHASE]==1) return GBC_RECOVERY;
    unsigned core=main?MAIN:BACKUP;
    const uint8_t *data=sram+core, *party=data+TEAM;
    uint8_t used[DB_BITS]={0};
    if(data[ACTIVE_BOX]>=BOX_COUNT || party[0]>PARTY_CAPACITY ||
       party[party[0]+1]!=0xff || !scan_boxes(sram+SAVED_BOXES,used,true)) return GBC_DAMAGED;
    if(main && backup && trainer_key(sram+MAIN)!=trainer_key(sram+BACKUP)) return GBC_RECOVERY;
    *cart=(GbcCart){.sram=sram,.identity=trainer_key(data),
        .trainer_id=(uint16_t)((data[0]<<8)|data[1]),.party_count=party[0],
        .active_box=data[ACTIVE_BOX],.core=core,.metadata=SAVED_BOXES,
        .writable=main && backup && sram[PHASE]==0};
    read_name(data+2,7,cart->trainer_name);
    return GBC_OK;
}

static bool opened(const GbcCart *cart) {
    return cart && cart->sram && (cart->core==MAIN || cart->core==BACKUP) &&
           cart->metadata==SAVED_BOXES && cart->party_count<=PARTY_CAPACITY;
}

static const uint8_t *directory(const GbcCart *cart, unsigned box) {
    return cart->sram+cart->metadata+BOX_STRIDE*box;
}

unsigned gbc_box_count(const GbcCart *cart, unsigned box) {
    if(!opened(cart)) return 0;
    if(box==BOX_PARTY) return cart->party_count;
    if(box>=BOX_COUNT) return 0;
    const uint8_t *p=directory(cart,box);
    unsigned count=0;
    for(unsigned i=0;i<BOX_CAPACITY;i++) count+=p[i]!=0;
    return count;
}

void gbc_box_name(const GbcCart *cart, unsigned box, char out[BOX_NAME_SIZE]) {
    if(!out) return;
    out[0]=0;
    if(!opened(cart)) return;
    if(box==BOX_PARTY) memcpy(out,"Party",6);
    else if(box<BOX_COUNT) read_name(directory(cart,box)+2*BOX_CAPACITY,BOX_NAME_SIZE-1,out);
}

// The GBC party uses local handles. w*IndexTableEntries starts after two
// bookkeeping bytes, so a nonzero handle h addresses bytes 2*h, 2*h+1.
static unsigned local_index(const GbcCart *cart, unsigned field, unsigned handle) {
    if(!handle || handle>(field<PM_MOVES?100u:230u)) return 0;
    const Copy *copy=&saves[cart->core==BACKUP];
    unsigned base=field==PM_SPECIES?cart->core+SPECIES_TABLE:
                  field==PM_ITEM?copy->items:copy->moves;
    return le16(cart->sram+base+2*handle);
}

uint16_t gbc_slot_species(const GbcCart *cart, unsigned box, unsigned slot) {
    if(!opened(cart)) return 0;
    if(box==BOX_PARTY) {
        if(slot>=cart->party_count) return 0;
        unsigned id=cart->sram[cart->core+TEAM+8+slot*PARTY_MON_SIZE];
        return local_index(cart,PM_SPECIES,id);
    }
    if(box>=BOX_COUNT || slot>=BOX_CAPACITY) return 0;
    unsigned offset=slot_offset(directory(cart,box),slot);
    if(!offset) return 0;
    const uint8_t *r=cart->sram+offset;
    return (uint16_t)(r[0]|(r[33]<<8));
}

static bool same_name(const uint8_t *a, const uint8_t *b, unsigned n) {
    for(unsigned i=0;i<=n;i++) {
        if(a[i]!=b[i]) return false;
        if(a[i]==0x50) return true; // padding after @ is ignored by the game
    }
    return false;
}

static bool supported(const PartyMon *mon) {
    unsigned species=party_species(mon), item=party_item(mon);
    // 1..498 includes the partner and regional species. The last three
    // non-Mega forms are battle-only and have no independent save flags.
    if(!species || species>=BATTLE_FORM || party_is_egg(mon) ||
       !mon->bytes[PM_LEVEL] || mon->bytes[PM_LEVEL]>BD_LEVEL_CAP ||
       (mon->bytes[PM_PERSONALITY]&31)>=25) return false;
    if(species==BD_UNOWN && (mon->bytes[PM_FORM]&PARTY_FORM_MASK)>28) return false;
    if(item) {
        const BagItem *held=bag_item(item);
        if(!held || !held->can_hold || bag_is_mail(item)) return false;
    }
    for(unsigned i=0;i<BD_MOVE_SLOTS;i++) if(party_move_id(mon,i)>BD_NUM_ATTACKS) return false;
    return true;
}

static GbcResult party_member(const GbcCart *cart, unsigned slot, PartyMon *out) {
    if(slot>=PARTY_CAPACITY) return GBC_INVALID;
    if(slot>=cart->party_count) return GBC_EMPTY;
    const uint8_t *team=cart->sram+cart->core+TEAM;
    PartyMon mon;
    memcpy(mon.bytes,team+8+PARTY_MON_SIZE*slot,PARTY_MON_SIZE);
    memcpy(mon.ot,team+OT+PARTY_NAME_SIZE*slot,PARTY_NAME_SIZE);
    memcpy(mon.nickname,team+NICK+PARTY_NAME_SIZE*slot,PARTY_NAME_SIZE);
    if(team[1+slot]==PARTY_EGG_ID) return GBC_INCOMPATIBLE;
    if(!mon.bytes[PM_SPECIES] || team[1+slot]!=mon.bytes[PM_SPECIES]) return GBC_DAMAGED;
    for(unsigned i=0;i<6;i++) {
        unsigned id=local_index(cart,i,mon.bytes[i]);
        if(mon.bytes[i] && !id) return GBC_DAMAGED;
        put16(mon.index+2*i,id);
    }
    if(!supported(&mon)) return GBC_INCOMPATIBLE;
    *out=mon;
    return GBC_OK;
}

GbcResult gbc_get(const GbcCart *cart, unsigned box, unsigned slot, PartyMon *out) {
    if(!opened(cart) || !out) return GBC_INVALID;
    if(box==BOX_PARTY) return party_member(cart,slot,out);
    if(box>=BOX_COUNT || slot>=BOX_CAPACITY) return GBC_INVALID;
    const uint8_t *p=directory(cart,box);
    if(!p[slot]) return GBC_EMPTY;
    unsigned offset=slot_offset(p,slot);
    if(!offset) return GBC_DAMAGED;
    const uint8_t *raw=cart->sram+offset;
    if(!bd_species(gbc_slot_species(cart,box,slot))) return GBC_INCOMPATIBLE;
    for(unsigned i=0;i<BD_MOVE_SLOTS;i++) {
        unsigned id=raw[PM_MOVES+i]+256u*(raw[PM_PP+i]&63);
        if(id>BD_NUM_ATTACKS) return GBC_INCOMPATIBLE;
    }
    PartyMon mon;
    if(!boxes_decode(&mon,raw)) return GBC_DAMAGED;
    if(!supported(&mon)) return GBC_INCOMPATIBLE;
    // The encoded PC representation must survive a native import exactly,
    // including all stable indices, PP Ups and the compact names' high bits.
    uint8_t check[BOX_RECORD_SIZE];
    if(!boxes_encode(check,&mon) || memcmp(check,raw,sizeof(check))) return GBC_INCOMPATIBLE;
    *out=mon;
    return GBC_OK;
}

// Reserve another database slot before changing any pointer. Favor a
// one-byte pointer change when possible, even in nearly-full boxes.
static GbcResult available(const GbcCart *cart, unsigned *bank, unsigned *entry) {
    uint8_t used[DB_BITS]={0};
    if(!scan_boxes(cart->sram+SAVED_BOXES,used,true)) return GBC_DAMAGED;
    scan_boxes(cart->sram+BOXES,used,false);
    unsigned best=0, old_bank=*bank, old_entry=*entry;
    for(unsigned b=1;b<=BOX_BANK_COUNT;b++) {
        for(unsigned e=1;e<=BOX_BANK_ENTRIES;e++) {
            if(in_use(used,b,e)) continue;
            unsigned score=(b==old_bank || e==old_entry)?2:1;
            if(score>best) {
                best=score;
                *bank=b;
                *entry=e;
                if(best==2) return GBC_OK;
            }
        }
    }
    return best?GBC_OK:GBC_FULL;
}

static void register_species(uint8_t *sram, const Copy *copy, unsigned id) {
    uint8_t *p=sram+copy->core, *roam=sram+copy->roamers;
    // FlagActionBaseOne uses the stable species ID, not Orange Dex order.
    unsigned at=(id-1)>>3, bit=1u<<((id-1)&7);
    p[CAUGHT+at]|=(uint8_t)bit;
    p[SEEN+at]|=(uint8_t)bit;
    uint16_t inventory=le16(sram+copy->inventory+BAG_DATA_SIZE);
    uint16_t core=sum16(p,CORE_SUM)+inventory;
    put16(p+CORE_SUM,core);
    if(tagged(roam)) put16(roam+3,core);
}

GbcResult gbc_put(GbcCart *cart, unsigned box, unsigned slot, const PartyMon *mon) {
    if(!opened(cart) || slot>=(box==BOX_PARTY?PARTY_CAPACITY:BOX_CAPACITY)) return GBC_INVALID;
    if(box==BOX_PARTY) return GBC_READ_ONLY;
    if(box>=BOX_COUNT) return GBC_INVALID;
    if(!cart->writable) return GBC_RECOVERY;
    // Never recalculate a checksum over a stale or partially replaced
    // snapshot, even if the caller retained an open view across a retry.
    GbcCart current;
    GbcResult open=gbc_open(&current,cart->sram,GBC_SRAM_SIZE);
    if(open!=GBC_OK) return open;
    if(!current.writable || current.identity!=cart->identity) return GBC_RECOVERY;
    // Never replace a corrupted or unsupported Pokémon. Keep all fallible
    // checks before the first store, including in a nearly full database.
    PartyMon check;
    GbcResult status=gbc_get(cart,box,slot,&check);
    if(status!=GBC_OK && !(status==GBC_EMPTY && mon)) return status;
    unsigned pos=BOX_STRIDE*box+slot;
    uint8_t *sram=cart->sram;
    unsigned entry=0, bank=0;
    if(mon) {
        uint8_t raw[BOX_RECORD_SIZE];
        if(!supported(mon) || !boxes_encode(raw,mon) || !boxes_decode(&check,raw) ||
           memcmp(check.index,mon->index,sizeof(check.index)) ||
           !same_name(mon->nickname,check.nickname,10) || !same_name(mon->ot,check.ot,7))
            return GBC_INCOMPATIBLE;
        entry=sram[SAVED_BOXES+pos];
        bank=sram[SAVED_BOXES+pos+BOX_CAPACITY];
        status=available(cart,&bank,&entry);
        if(status!=GBC_OK) return status;
        memcpy(sram+db_offset(bank,entry),raw,sizeof(raw));
        register_species(sram,saves,party_species(&check));
        register_species(sram,saves+1,party_species(&check));
    }
    // Removal only clears the references. The prior 52-byte record stays
    // intact until the cartridge or a later transaction reuses that slot.
    sram[BOXES+pos+BOX_CAPACITY]=sram[SAVED_BOXES+pos+BOX_CAPACITY]=(uint8_t)bank;
    sram[BOXES+pos]=sram[SAVED_BOXES+pos]=(uint8_t)entry;
    return GBC_OK;
}

unsigned gbc_page_order(unsigned page) {
    if(page>=GBC_PAGE_COUNT) return 9;
    unsigned bank=page/(GBC_BANK_SIZE/GBC_PAGE_SIZE);
    if(bank==2 || bank==3 || bank==6 || bank==7) return 0;
    // Keep one good core throughout (including its roamer checksum).
    for(unsigned i=0;i<2;i++) {
        const Copy *save=saves+i;
        if(page==save->roamers/GBC_PAGE_SIZE) return 2+3*i;
        if(page==(save->core+CORE_SUM)/GBC_PAGE_SIZE) return 3+3*i;
        if(page>=(save->core+CAUGHT)/GBC_PAGE_SIZE &&
           page<=(save->core+SEEN+DEX_BYTES_GBC-1)/GBC_PAGE_SIZE) return 1+3*i;
    }
    if(page>=BOXES/GBC_PAGE_SIZE && page<=(PHASE-1)/GBC_PAGE_SIZE)
        return page<SAVED_BOXES/GBC_PAGE_SIZE?7:8;
    return 9;
}

const char *gbc_result_text(GbcResult result) {
    switch(result) {
    case GBC_OK: return "Ready.";
    case GBC_EMPTY: return "That slot is empty.";
    case GBC_INVALID: return "Invalid save or slot.";
    case GBC_DAMAGED: return "Save or box data is damaged.";
    case GBC_INCOMPATIBLE: return "This Pokemon can't transfer.";
    case GBC_FULL: return "Save on GBC to free PC space.";
    case GBC_NO_SAVE: return "No IslandWalker save.";
    case GBC_RECOVERY: return "Save again on the Game Boy.";
    case GBC_READ_ONLY: return "Move it to a PC box first.";
    default: return "Unknown transfer error.";
    }
}
