#include "boxes.h"
#include "battle.h"
#include <stdlib.h>
#include <string.h>

// macros/ram.asm: savemon_struct occupies 52 bytes. Keep its exact payload
// while a Pokémon is stored, so a page takes only 1,080 bytes when present.
typedef struct {
    uint8_t entry, bank;
    uint8_t raw[BOX_RECORD_SIZE];
} BoxSlot;
struct BoxPage { BoxSlot slot[BOX_CAPACITY]; };
enum {
    SM_HIGH = PM_LEVEL+1, SM_NICK = SM_HIGH+2, SM_OT = SM_NICK+10,
    META_STRIDE = BOX_METADATA_SIZE/BOX_COUNT, DB_SLOTS = BOX_BANK_COUNT*BOX_BANK_ENTRIES
};
_Static_assert(SM_OT+7 == BOX_RECORD_SIZE && META_STRIDE == 50, "PC layouts");
_Static_assert(sizeof(struct BoxPage) == 1080, "box page");
_Static_assert(DB_SLOTS >= BOX_COUNT * BOX_CAPACITY + 10, "PC database slack");

// engine/pc/bills_pc.asm, EncodeBufferMon and ChecksumBufferMon.
// A 16-bit additive checksum occupies the high bits of the 17 encoded
// name bytes, most significant first. The final (padding) bit must be zero.
// The source increments the multiplier twice at the start of the nickname.
static uint16_t checksum(const uint8_t *record) {
    unsigned sum = 127;
    for (unsigned i = 0; i < SM_NICK; ++i) sum += (i+1) * record[i];
    for (unsigned i = SM_NICK; i < BOX_RECORD_SIZE; ++i) sum += (i+2) * (record[i] & 127);
    return (uint16_t)sum;
}

static uint8_t compact_char(uint8_t c) {
    return c == 0x7f ? 0x46 : c == 0x50 ? 0x47 : c == 0 ? 0x48 : c & 127;
}

static uint8_t expand_char(uint8_t c) {
    c &= 127;
    return c == 0x46 ? 0x7f : c == 0x47 ? 0x50 : c == 0x48 ? 0 : c | 128;
}

static uint16_t raw_species(const uint8_t *r) {
    return (uint16_t)(r[0] | ((unsigned)r[SM_HIGH] << 8));
}

static void seal_record(uint8_t *r) {
    uint16_t sum = checksum(r);
    for (unsigned i = 0; i < 16; ++i)
        r[SM_NICK+i] = (r[SM_NICK+i] & 127) | ((sum & (0x8000u >> i)) ? 128 : 0);
}

bool boxes_encode(uint8_t r[BOX_RECORD_SIZE], const PartyMon *m) {
    if (!r || !m || !bd_species(party_species(m)) || !m->bytes[PM_LEVEL] ||
        m->bytes[PM_LEVEL] > BD_LEVEL_CAP) return false;
    memcpy(r, m->bytes, SM_HIGH);
    // The party uses local handles and a separate index list. A savemon
    // stores all six source indices in the record itself.
    for (int i = 0; i < 6; ++i) {
        r[i] = m->index[2*i];
        uint8_t hi = m->index[2*i+1];
        if (i < PM_MOVES) r[SM_HIGH+i] = hi;
        else {
            unsigned move = r[i] | ((unsigned)hi << 8);
            if (move > BD_NUM_ATTACKS) return false;
            int pp = PM_PP+i-PM_MOVES;
            r[pp] = (uint8_t)((m->bytes[pp] & 0xc0) | hi);
        }
    }
    for (int i = 0; i < 10; ++i) r[SM_NICK+i] = compact_char(m->nickname[i]);
    for (int i = 0; i < 7; ++i) r[SM_OT+i] = compact_char(m->ot[i]);
    seal_record(r);
    return true;
}

static bool valid_record(const uint8_t *r) {
    if (!r || !bd_species(raw_species(r)) || !r[PM_LEVEL] ||
        r[PM_LEVEL] > BD_LEVEL_CAP || (r[BOX_RECORD_SIZE-1] & 128)) return false;
    uint16_t sum = checksum(r);
    for (unsigned i = 0; i < 16; ++i)
        if (!!(r[SM_NICK+i] & 128) != !!(sum & (0x8000u >> i))) return false;

    for (int i = 0; i < BD_MOVE_SLOTS; ++i)
        if ((r[PM_MOVES+i] | ((r[PM_PP+i] & 63) << 8)) > BD_NUM_ATTACKS) return false;
    return true;
}

bool boxes_decode(PartyMon *out, const uint8_t r[BOX_RECORD_SIZE]) {
    if (!out || !valid_record(r)) return false;
    PartyMon mon = {0};
    memcpy(mon.bytes, r, SM_HIGH);
    for (int i = 0; i < 6; ++i) {
        uint8_t hi = i < PM_MOVES ? r[SM_HIGH+i] : (r[PM_PP+i-PM_MOVES] & 63);
        unsigned id = r[i] | ((unsigned)hi << 8);
        mon.index[2*i] = r[i];
        mon.index[2*i+1] = hi;
        mon.bytes[i] = id ? (uint8_t)(1 + (id-1)%252) : 0;
    }
    memset(mon.ot, 0x50, sizeof(mon.ot));
    for (int i = 0; i < 7; ++i) mon.ot[i] = expand_char(r[SM_OT+i]);
    for (int i = 0; i < 10; ++i) mon.nickname[i] = expand_char(r[SM_NICK+i]);
    mon.nickname[10] = 0x50;

    // SetTempPartyMonData heals HP, status and PP. Eggs retain zero HP.
    BattleMon battler;
    party_read(&mon, &battler);
    battle_recalc(&battler);
    battler.hp = (mon.bytes[PM_FORM] & PARTY_EGG) ? 0 : battler.max_hp;
    for (int k = 0; k < BD_MOVE_SLOTS; ++k) battler.pp[k] = (uint8_t)party_pp_max(&mon, k);
    party_write(&mon, &battler);
    *out = mon;
    return true;
}

static const BoxSlot *occupied(const Boxes *pc, unsigned box, unsigned slot) {
    if (!pc || box >= BOX_COUNT || slot >= BOX_CAPACITY || !pc->page[box]) return NULL;
    const BoxSlot *s = &pc->page[box]->slot[slot];
    return s->entry ? s : NULL;
}

static void stored_item(uint8_t *raw, uint16_t item) {
    raw[PM_ITEM] = (uint8_t)item;
    raw[SM_HIGH+PM_ITEM] = item >> 8;
    seal_record(raw);
}

bool boxes_equip(Boxes *pc, unsigned box, unsigned slot, Bag *bag,
                 PartyMon *preview, uint16_t item) {
    return boxes_equip_selected(pc, box, slot, bag, preview, item, -1);
}

bool boxes_equip_selected(Boxes *pc, unsigned box, unsigned slot, Bag *bag,
                          PartyMon *preview, uint16_t item, int row) {
    const BoxSlot *s = occupied(pc, box, slot);
    if (!s || !bag || !preview || !valid_record(s->raw) || bag_is_mail(item)) return false;
    uint16_t old = s->raw[PM_ITEM] | ((unsigned)s->raw[SM_HIGH+PM_ITEM] << 8);
    if (raw_species(s->raw) != party_species(preview) || old != party_item(preview) ||
        (s->raw[PM_FORM] & PARTY_EGG) || bag_is_mail(old)) return false;
    if (!(item ? bag_give_selected(bag,item,preview,row) : bag_take(bag,preview))) return false;
    // No allocations after a successful Bag transaction. Preserve the exact
    // original names, PP Ups, bank and entry, even on a completely full PC.
    stored_item(pc->page[box]->slot[slot].raw, item);
    return true;
}

typedef struct {
    PartyMon *member;
    uint8_t *raw;
    uint16_t item;
} Holder;

static BoxResult find_holder(Boxes *pc, Party *party, unsigned box, unsigned slot, Holder *h) {
    if (box == BOX_PARTY) {
        if (!party || slot >= PARTY_CAPACITY) return BOX_INVALID;
        h->member = party_at(party, slot);
        if (!h->member) return BOX_EMPTY;
        if (party_is_egg(h->member)) return BOX_EGG;
        h->item = party_item(h->member);
    } else {
        const BoxSlot *s = occupied(pc, box, slot);
        if (!s) return BOX_EMPTY;
        if (!valid_record(s->raw)) return BOX_CORRUPT;
        if (s->raw[PM_FORM] & PARTY_EGG) return BOX_EGG;
        h->raw = pc->page[box]->slot[slot].raw;
        h->item = h->raw[PM_ITEM] | ((unsigned)h->raw[SM_HIGH+PM_ITEM] << 8);
    }
    if (bag_is_mail(h->item)) return BOX_MAIL;
    if (h->item) {
        const BagItem *item = bag_item(h->item);
        if (!item || !item->can_hold) return BOX_INVALID;
    }
    return BOX_OK;
}

static void change_holder(Holder *h, uint16_t item) {
    if (h->member) party_set_item(h->member, item);
    else stored_item(h->raw, item);
}

BoxResult boxes_move_item(Boxes *pc, Party *party, unsigned from_box, unsigned from_slot,
                          unsigned to_box, unsigned to_slot, uint16_t expected) {
    Holder from = {0}, to = {0};
    BoxResult status = find_holder(pc, party, from_box, from_slot, &from);
    if (status != BOX_OK) return status;
    if (!expected || from.item != expected) return BOX_INVALID;
    status = find_holder(pc, party, to_box, to_slot, &to);
    if (status != BOX_OK) return status;
    if (from.item == to.item) return BOX_SAME_ITEM;
    // No slot allocations, temporary Bag slots, or unsealed intermediate
    // records survive a frame. Both stores are infallible after validation.
    change_holder(&from, to.item);
    change_holder(&to, from.item);
    if (from.member || to.member) party_reconcile(party);
    return BOX_OK;
}

const char *boxes_item_problem(BoxResult result) {
    switch (result) {
    case BOX_OK: return NULL;
    case BOX_EGG: return "An Egg can't hold an item.";
    case BOX_EMPTY: return "Choose a Pokémon first.";
    case BOX_MAIL: return "Please remove its Mail first.";
    case BOX_SAME_ITEM: return "Already holding that item.";
    default: return "That item can't be moved.";
    }
}

unsigned boxes_count(const Boxes *pc, unsigned box) {
    unsigned n = 0;
    if (pc && box < BOX_COUNT && pc->page[box])
        for (int i = 0; i < BOX_CAPACITY; ++i) n += pc->page[box]->slot[i].entry != 0;
    return n;
}

uint16_t boxes_species(const Boxes *pc, unsigned box, unsigned slot) {
    const BoxSlot *s = occupied(pc, box, slot);
    return s ? raw_species(s->raw) : 0;
}

bool boxes_icon(const Boxes *pc, unsigned box, unsigned slot, BoxIcon *icon) {
    const BoxSlot *s = occupied(pc, box, slot);
    if (!icon || !s || !valid_record(s->raw)) return false;
    icon->species = raw_species(s->raw);
    icon->item = s->raw[PM_ITEM] | ((unsigned)s->raw[SM_HIGH+PM_ITEM] << 8);
    icon->egg = (s->raw[PM_FORM] & PARTY_EGG) != 0;
    icon->shiny = (s->raw[PM_PERSONALITY] & PARTY_SHINY) != 0;
    return true;
}

bool boxes_get(const Boxes *pc, unsigned box, unsigned slot, PartyMon *out) {
    const BoxSlot *s = occupied(pc, box, slot);
    return s && boxes_decode(out, s->raw);
}

void boxes_name(const Boxes *pc, unsigned box, char out[BOX_NAME_SIZE]) {
    if (!out) return;
    out[0] = 0;
    if (!pc || box >= BOX_COUNT) return;
    PartyMon name = {0};
    char text[PARTY_NAME_SIZE];
    memcpy(name.nickname, pc->names[box], BOX_NAME_SIZE-1);
    name.nickname[BOX_NAME_SIZE-1] = 0x50;
    party_name(&name, text);
    memcpy(out, text, strlen(text)+1);
}

bool boxes_set_name(Boxes *pc, unsigned box, const char *name) {
    if (!pc || box >= BOX_COUNT || !name || !name[0] || strlen(name) >= BOX_NAME_SIZE) return false;
    PartyMon value = {0};
    party_set_nickname(&value, name);
    memcpy(pc->names[box], value.nickname, BOX_NAME_SIZE-1);
    return true;
}

void boxes_init(Boxes *pc) {
    if (!pc) return;
    // data/pc/default_box_themes.asm, constants/pc_constants.asm
    static const uint8_t themes[] = {
        18, 16, 17, 19, 8, 20, 7, 9, 13, 10, 11, 12, 21, 14, 22, 23, 24, 25, 26, 27, 28
    };
    memset(pc, 0, sizeof(*pc));
    for (unsigned i = 0; i < BOX_COUNT; ++i) {
        pc->theme[i] = themes[i % sizeof(themes)];
        char name[BOX_NAME_SIZE] = "BOX ";
        int j = 4;
        if (i+1 >= 10) name[j++] = (char)('0'+(i+1)/10);
        name[j] = (char)('0'+(i+1)%10);
        boxes_set_name(pc, i, name);
    }
}

void boxes_free(Boxes *pc) {
    if (!pc) return;
    for (int i = 0; i < BOX_COUNT; ++i) free(pc->page[i]);
    free(pc->reserve);
    memset(pc, 0, sizeof(*pc));
}

static unsigned free_slot(const Boxes *pc, unsigned box) {
    for (unsigned i = 0; i < BOX_CAPACITY; ++i)
        if (!occupied(pc, box, i)) return i;
    return BOX_ANY;
}

static unsigned catch_box(const Boxes *pc) {
    if (!pc || pc->active >= BOX_COUNT) return BOX_ANY;
    for (unsigned n = 0; n < BOX_COUNT; ++n) {
        unsigned box = (pc->active+n) % BOX_COUNT;
        if (free_slot(pc, box) != BOX_ANY) return box;
    }
    return BOX_ANY;
}

static struct BoxPage *new_page(void) {
    return calloc(1, sizeof(struct BoxPage));
}

bool boxes_clone(Boxes *dst, const Boxes *src) {
    if (!dst || !src || dst == src) return false;
    Boxes next = {.active=src->active};
    memcpy(next.names, src->names, sizeof(next.names));
    memcpy(next.theme, src->theme, sizeof(next.theme));
    for (int i=0; i<BOX_COUNT; ++i) if (src->page[i]) {
        if (!(next.page[i]=new_page())) {
            boxes_free(&next);
            return false;
        }
        *next.page[i]=*src->page[i];
    }
    boxes_free(dst);
    *dst=next;
    return true;
}

static bool ensure_page(Boxes *pc, unsigned box) {
    if (pc->page[box]) return true;
    pc->page[box] = pc->reserve ? pc->reserve : new_page();
    pc->reserve = NULL;
    return pc->page[box] != NULL;
}

static void release_empty(Boxes *pc, unsigned box) {
    if (pc->page[box] && !boxes_count(pc, box)) {
        free(pc->page[box]);
        pc->page[box] = NULL;
    }
}

bool boxes_can_store(const Boxes *pc) {
    return catch_box(pc) != BOX_ANY;
}

bool boxes_prepare(Boxes *pc) {
    unsigned box = catch_box(pc);
    if (box == BOX_ANY) return false;
    if (!pc->page[box] && !pc->reserve) pc->reserve = new_page();
    return pc->page[box] || pc->reserve;
}

static unsigned db_index(unsigned bank, unsigned entry) {
    return (bank-1)*BOX_BANK_ENTRIES + entry-1;
}

static bool allocate_entry(const Boxes *pc, BoxSlot *s) {
    // NewStoragePointer searches the four bank/entry pairs in order.
    // RAM-only changes release old entries immediately. No backup save
    // references are live, so no database flush is needed between swaps.
    uint8_t used[(DB_SLOTS+7)/8] = {0};
    for (int box = 0; box < BOX_COUNT; ++box) {
        const struct BoxPage *page = pc->page[box];
        if (!page) continue;
        for (int i = 0; i < BOX_CAPACITY; ++i) {
            const BoxSlot *old = &page->slot[i];
            if (!old->entry) continue;
            unsigned j = db_index(old->bank, old->entry);
            if (j >= DB_SLOTS) return false;
            used[j/8] |= (uint8_t)(1u << (j%8));
        }
    }
    for (unsigned j = 0; j < DB_SLOTS; ++j) {
        if (used[j/8] & (1u << (j%8))) continue;
        s->bank = (uint8_t)(1+j/BOX_BANK_ENTRIES);
        s->entry = (uint8_t)(1+j%BOX_BANK_ENTRIES);
        return true;
    }
    return false;
}

static bool mail(const PartyMon *m) {
    // data/items/mail_items.asm, including POSTCARD
    uint16_t id = (uint16_t)(m->index[2*PM_ITEM] | ((unsigned)m->index[2*PM_ITEM+1] << 8));
    return id == BD_FLOWER_MAIL || (id >= BD_SURF_MAIL && id <= BD_MIRAGE_MAIL) ||
           (id >= BD_GLITTER_MAIL && id <= BD_ZIGZAG_MAIL);
}

static BoxResult write_slot(Boxes *pc, unsigned box, unsigned slot, const PartyMon *m) {
    if (mail(m)) return BOX_MAIL;
    BoxSlot saved;
    if (!boxes_encode(saved.raw, m) || !allocate_entry(pc, &saved)) return BOX_CORRUPT;
    if (!ensure_page(pc, box)) return BOX_NO_MEMORY;
    pc->page[box]->slot[slot] = saved;
    return BOX_OK;
}

BoxResult boxes_receive(Boxes *pc, unsigned box, unsigned slot, const PartyMon *mon, bool replace) {
    if (!pc || !mon || box >= BOX_COUNT || slot >= BOX_CAPACITY) return BOX_INVALID;
    const BoxSlot *existing = occupied(pc, box, slot);
    if (replace != (existing != NULL)) return existing ? BOX_FULL : BOX_EMPTY;
    if (party_is_egg(mon)) return BOX_EGG;
    if (existing) {
        // Keep the existing bank index, even if the PC is completely full.
        if (mail(mon)) return BOX_MAIL;
        uint8_t raw[BOX_RECORD_SIZE];
        if (!boxes_encode(raw, mon)) return BOX_CORRUPT;
        memcpy(pc->page[box]->slot[slot].raw, raw, sizeof(raw));
        return BOX_OK;
    }
    return write_slot(pc, box, slot, mon);
}

bool boxes_store(Boxes *pc, const PartyMon *m) {
    unsigned box = catch_box(pc);
    if (!m || box == BOX_ANY || write_slot(pc, box, free_slot(pc, box), m) != BOX_OK) return false;
    // CurBoxFullCheck updates the active box only after a successful catch.
    pc->active = (uint8_t)box;
    return true;
}

static bool healthy(const PartyMon *m) {
    return !(m->bytes[PM_FORM] & PARTY_EGG) && (m->bytes[PM_HP] || m->bytes[PM_HP+1]);
}

static bool healthy_without(const Party *p, unsigned slot) {
    for (unsigned i = 0; i < p->count; ++i)
        if (i != slot && healthy(&p->slot[i])) return true;
    return false;
}

static void remove_member(Party *p, unsigned slot) {
    PartyMon *outgoing = p->slot + slot;
    --p->count;
    memmove(outgoing, outgoing+1, (p->count-slot)*sizeof(*outgoing));
    memset(p->slot+p->count, 0, sizeof(*outgoing));
    p->species[p->count] = 0xff;
}

static void clear_slot(Boxes *pc, unsigned box, unsigned slot) {
    memset(&pc->page[box]->slot[slot], 0, sizeof(BoxSlot));
    release_empty(pc, box);
}

BoxResult boxes_research(const Boxes *pc, const Party *party, unsigned box, unsigned slot,
                         IvyOffer *offer) {
    if (!offer) return BOX_INVALID;
    PartyMon mon;
    if (box == BOX_PARTY) {
        if (!party || slot >= party->count || slot >= PARTY_CAPACITY) return BOX_EMPTY;
        if (!healthy_without(party,slot)) return BOX_LAST_HEALTHY;
        mon = party->slot[slot];
    } else {
        if (!occupied(pc,box,slot)) return BOX_EMPTY;
        if (!boxes_get(pc,box,slot,&mon)) return BOX_CORRUPT;
    }
    if (party_is_egg(&mon)) return BOX_EGG;
    if (mail(&mon)) return BOX_MAIL;
    if (party_item(&mon)) return BOX_HAS_ITEM;
    BattleMon m;
    party_read(&mon,&m);
    const BdSpecies *base = bd_species(m.species);
    if (!base) return BOX_CORRUPT;
    for (unsigned i = 0; i < BD_MOVE_SLOTS; ++i)
        if (bd_hm_move(m.move[i])) return BOX_HM;
    // BillsPC_AdjustDropItemForIvy applies only to research, not wild drops.
    uint16_t reward = m.species == BD_MELTAN ? BAG_EXP_CANDY_XL : base->drop;
    *offer = (IvyOffer){mon,reward,box,slot};
    return BOX_OK;
}

BoxResult boxes_send(Boxes *pc, Party *party, Bag *bag, const IvyOffer *offer) {
    if (!offer || !bag) return BOX_INVALID;
    IvyOffer now;
    BoxResult status = boxes_research(pc,party,offer->box,offer->slot,&now);
    if (status != BOX_OK) return status;
    if (now.reward != offer->reward || memcmp(&now.mon,&offer->mon,sizeof(now.mon)))
        return BOX_INVALID;
    // bag_add checks capacity before changing the pocket. Once it succeeds
    // clearing this one validated slot requires no allocation or disk access.
    if (now.reward && !bag_add(bag,now.reward,1)) return BOX_REWARD_FULL;
    if (now.box == BOX_PARTY) {
        remove_member(party,now.slot);
        party_reconcile(party);
    } else clear_slot(pc,now.box,now.slot);
    return BOX_OK;
}

BoxResult boxes_swap(Boxes *pc, Party *p, unsigned party_slot, unsigned box, unsigned slot) {
    if (!pc || box >= BOX_COUNT || slot >= BOX_CAPACITY ||
        party_slot >= (unsigned)party_count(p)) return BOX_INVALID;
    PartyMon *outgoing = &p->slot[party_slot];
    if (mail(outgoing)) return BOX_MAIL;
    PartyMon incoming;
    bool swap = occupied(pc, box, slot) != NULL;
    if (swap && !boxes_get(pc, box, slot, &incoming)) return BOX_CORRUPT;
    if (!(swap && healthy(&incoming)) && !healthy_without(p,party_slot)) return BOX_LAST_HEALTHY;
    BoxResult result = write_slot(pc, box, slot, outgoing);
    if (result != BOX_OK) return result;
    if (swap) *outgoing = incoming;
    else remove_member(p, party_slot);
    party_reconcile(p);
    return BOX_OK;
}

BoxResult boxes_deposit(Boxes *pc, Party *p, unsigned party_slot, unsigned box, unsigned slot) {
    if (!pc || box >= BOX_COUNT || party_slot >= (unsigned)party_count(p)) return BOX_INVALID;
    if (slot == BOX_ANY) {
        slot = free_slot(pc, box);
        if (slot == BOX_ANY) return BOX_FULL;
    }
    if (slot >= BOX_CAPACITY) return BOX_INVALID;
    if (occupied(pc, box, slot)) return BOX_FULL;
    return boxes_swap(pc, p, party_slot, box, slot);
}

BoxResult boxes_withdraw(Boxes *pc, Party *p, unsigned box, unsigned slot) {
    if (!pc || !p || box >= BOX_COUNT || slot >= BOX_CAPACITY) return BOX_INVALID;
    if (!occupied(pc, box, slot)) return BOX_EMPTY;
    if (p->count >= PARTY_CAPACITY) return BOX_PARTY_FULL;
    PartyMon mon;
    if (!boxes_get(pc, box, slot, &mon) || !party_add(p, &mon)) return BOX_CORRUPT;
    clear_slot(pc, box, slot);
    return BOX_OK;
}

BoxResult boxes_move(Boxes *pc, unsigned from, unsigned src, unsigned to, unsigned dst) {
    if (!pc || from >= BOX_COUNT || to >= BOX_COUNT || src >= BOX_CAPACITY) return BOX_INVALID;
    if (!occupied(pc, from, src)) return BOX_EMPTY;
    if (dst == BOX_ANY) {
        dst = free_slot(pc, to);
        if (dst == BOX_ANY) return BOX_FULL;
    }
    if (dst >= BOX_CAPACITY) return BOX_INVALID;
    if (from == to && src == dst) return BOX_OK;
    if (!pc->page[to] && boxes_count(pc, from) == 1) {
        // Reuse a page on a last-occupant move, even on a full heap.
        pc->page[to] = pc->page[from];
        pc->page[from] = NULL;
        from = to;
    }
    if (!ensure_page(pc, to)) return BOX_NO_MEMORY;
    BoxSlot tmp = pc->page[from]->slot[src];
    pc->page[from]->slot[src] = pc->page[to]->slot[dst];
    pc->page[to]->slot[dst] = tmp;
    release_empty(pc, from);
    return BOX_OK;
}

bool boxes_export(const Boxes *pc, uint8_t *meta, size_t nm, uint8_t *db, size_t nd) {
    if (!pc || !meta || !db || nm != BOX_METADATA_SIZE || nd != BOX_DATABASE_SIZE) return false;
    memset(meta, 0, nm);
    memset(db, 0, nd);
    for (unsigned box = 0; box < BOX_COUNT; ++box, meta += META_STRIDE) {
        memcpy(meta + 2*BOX_CAPACITY, pc->names[box], BOX_NAME_SIZE-1);
        meta[META_STRIDE-1] = pc->theme[box];
        for (unsigned i = 0; i < BOX_CAPACITY; ++i) {
            const BoxSlot *s = occupied(pc, box, i);
            if (!s) continue;
            unsigned j = db_index(s->bank, s->entry);
            if (j >= DB_SLOTS) return false;
            meta[i] = s->entry;
            meta[i+BOX_CAPACITY] = s->bank;
            memcpy(db+j*BOX_RECORD_SIZE, s->raw, BOX_RECORD_SIZE);
        }
    }
    return true;
}

static BoxResult parse_boxes(Boxes *pc, const uint8_t *meta, size_t nm, const uint8_t *db, size_t nd) {
    if (!meta || !db || nm != BOX_METADATA_SIZE || nd != BOX_DATABASE_SIZE) return BOX_INVALID;
    // Build separately so a malformed slot or a failed allocation cannot
    // discard the player's current storage.
    Boxes next = {0};
    if (pc) next.active = pc->active;
    uint8_t used[(DB_SLOTS+7)/8] = {0};
    for (unsigned box = 0; box < BOX_COUNT; ++box, meta += META_STRIDE) {
        memcpy(next.names[box], meta+2*BOX_CAPACITY, BOX_NAME_SIZE-1);
        next.theme[box] = meta[META_STRIDE-1];
        if (next.theme[box] >= BOX_THEME_COUNT) goto invalid;
        for (unsigned i = 0; i < BOX_CAPACITY; ++i) {
            unsigned entry = meta[i], bank = meta[i+BOX_CAPACITY];
            if (!entry && !bank) continue;
            if (!entry || !bank || entry > BOX_BANK_ENTRIES || bank > BOX_BANK_COUNT) goto invalid;
            unsigned j = db_index(bank, entry);
            if (used[j/8] & (1u << (j%8))) goto invalid;
            used[j/8] |= (uint8_t)(1u << (j%8));
            const uint8_t *raw = db+j*BOX_RECORD_SIZE;
            // Retain the exact bytes. Stats and healed PP are only needed
            // when a stored member is actually viewed or withdrawn.
            if (!valid_record(raw)) goto invalid;
            if (!pc) continue;
            if (!ensure_page(&next, box)) {
                boxes_free(&next);
                return BOX_NO_MEMORY;
            }
            BoxSlot *s = &next.page[box]->slot[i];
            s->entry = (uint8_t)entry;
            s->bank = (uint8_t)bank;
            memcpy(s->raw, raw, BOX_RECORD_SIZE);
        }
    }
    if (!pc) return BOX_OK;
    boxes_free(pc);
    *pc = next;
    return BOX_OK;
invalid:
    boxes_free(&next);
    return BOX_CORRUPT;
}

bool boxes_validate(const uint8_t *meta, size_t nm, const uint8_t *db, size_t nd) {
    return parse_boxes(NULL,meta,nm,db,nd)==BOX_OK;
}
BoxResult boxes_import_result(Boxes *pc, const uint8_t *meta, size_t nm, const uint8_t *db, size_t nd) {
    return pc?parse_boxes(pc,meta,nm,db,nd):BOX_INVALID;
}
bool boxes_import(Boxes *pc, const uint8_t *meta, size_t nm, const uint8_t *db, size_t nd) {
    return boxes_import_result(pc,meta,nm,db,nd)==BOX_OK;
}
