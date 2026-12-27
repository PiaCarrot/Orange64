#include "boxes.h"
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Build with -DBOX_TEST_OOM -Wl,--wrap=calloc to test failed allocations.
#ifdef BOX_TEST_OOM
static int allow = -1;
void *__real_calloc(size_t, size_t);
void *__wrap_calloc(size_t count, size_t size) {
    if (allow == 0) return NULL;
    if (allow > 0) --allow;
    return __real_calloc(count, size);
}
#endif

static PartyMon generate(uint16_t id) {
    PartyMon m;
    assert(party_generate(&m, id, 25, 0x51f16634u+id));
    party_set_item(&m, 0);
    return m;
}

static void research(void) {
    Boxes pc;
    Party party,before;
    Bag bag,full;
    IvyOffer preview;
    boxes_init(&pc);
    party_init(&party);
    bag_init(&bag);
    PartyMon lead=generate(BD_CHARMANDER),meltan=generate(BD_MELTAN),other=generate(BD_PIDGEY);
    assert(party_add(&party,&lead));
    assert(boxes_research(&pc,&party,BOX_PARTY,0,&preview)==BOX_LAST_HEALTHY);
    assert(party_add(&party,&meltan) && party_add(&party,&other));
    assert(boxes_research(&pc,&party,BOX_PARTY,1,&preview)==BOX_OK);
    assert(preview.reward==BAG_EXP_CANDY_XL);
    assert(party_swap(&party,1,2));
    before=party;
    assert(boxes_send(&pc,&party,&bag,&preview)!=BOX_OK);
    assert(!memcmp(&before,&party,sizeof(party)) && !bag_quantity(&bag,BAG_EXP_CANDY_XL));
    assert(party_swap(&party,1,2));
    assert(boxes_send(&pc,&party,&bag,&preview)==BOX_OK);
    assert(bag_quantity(&bag,BAG_EXP_CANDY_XL)==1 && party.count==2);
    assert(party_species(party_at(&party,1))==BD_PIDGEY && party.species[2]==255);
    assert(boxes_send(&pc,&party,&bag,&preview)!=BOX_OK && bag_quantity(&bag,BAG_EXP_CANDY_XL)==1);
    assert(boxes_store(&pc,&meltan));
    assert(boxes_research(&pc,&party,0,0,&preview)==BOX_OK);
    while(bag_add(&bag,BAG_EXP_CANDY_XL,99)) {}
    while(bag_add(&bag,BAG_EXP_CANDY_XL,1)) {}
    full=bag;
    assert(boxes_send(&pc,&party,&bag,&preview)==BOX_REWARD_FULL);
    assert(!memcmp(&bag,&full,sizeof(bag)) && boxes_species(&pc,0,0)==BD_MELTAN);
    assert(bag_remove(&bag,BAG_EXP_CANDY_XL,1));
    assert(boxes_send(&pc,&party,&bag,&preview)==BOX_OK);
    assert(!memcmp(&bag,&full,sizeof(bag)) && !boxes_count(&pc,0));
    assert(boxes_send(&pc,&party,&bag,&preview)==BOX_EMPTY);
    // Every source HM is protected, including a move in the fourth slot.
    uint16_t hm[]={BD_CUT,BD_FLY,BD_SURF,BD_STRENGTH,BD_WHIRLPOOL,BD_ROCK_SMASH,BD_WATERFALL,BD_DIVE,BD_ROCK_CLIMB};
    BattleMon b;
    party_read(&other,&b);
    for(unsigned i=0;i<sizeof(hm)/sizeof(hm[0]);i++) {
        b.move[3]=hm[i];
        party_write(&party.slot[1],&b);
        assert(boxes_research(&pc,&party,BOX_PARTY,1,&preview)==BOX_HM);
    }
    party.slot[1]=other;
    party_set_item(&party.slot[1],BAG_GARDEVOIRITE);
    assert(boxes_research(&pc,&party,BOX_PARTY,1,&preview)==BOX_HAS_ITEM);
    party_set_item(&party.slot[1],BAG_FLOWER_MAIL);
    assert(boxes_research(&pc,&party,BOX_PARTY,1,&preview)==BOX_MAIL);
    party_set_item(&party.slot[1],0);
    party.slot[1].bytes[PM_FORM]|=PARTY_EGG;
    assert(boxes_research(&pc,&party,BOX_PARTY,1,&preview)==BOX_EGG);
    assert(boxes_research(&pc,&party,BOX_PARTY,0,&preview)==BOX_LAST_HEALTHY);
    // Check all species and high item indices with a fresh pocket.
    for(int id=1;id<=BD_NUM_POKEMON;id++) {
        PartyMon m=generate(id);
        party_read(&m,&b);
        b.move[0]=BD_TACKLE;
        b.move[1]=b.move[2]=b.move[3]=0;
        party_write(&m,&b);
        bag_init(&bag);
        assert(boxes_store(&pc,&m) && boxes_research(&pc,&party,0,0,&preview)==BOX_OK);
        int expect=id==BD_MELTAN?BAG_EXP_CANDY_XL:bd_species(id)->drop;
        assert(preview.reward==expect);
        assert(boxes_send(&pc,&party,&bag,&preview)==BOX_OK);
        assert(!boxes_count(&pc,0) && (!expect || bag_quantity(&bag,expect)==1));
    }
    boxes_free(&pc);
}

static void records(void) {
    // Independent savemon fixture: Lv5 partner Pikachu, Drash Berry,
    // move IDs 569, 1, 0, 556. Checksum 0x84a1 occupies bits 35..50.
    const uint8_t record[BOX_RECORD_SIZE] = {
        230,67,57,1,0,44,18,52,0,0,135,4,0,0,252,252,0,127,255,127,255,194,128,
        194,64,0,130,70,0,132,133,1,5,1,3,128,70,1,71,71,199,71,71,199,71,142,72,71,71,71,199,71
    };
    PartyMon m, copy;
    assert(boxes_decode(&m, record));
    BattleMon b;
    party_read(&m, &b);
    assert(b.species == BD_PIKACHU_PARTNER && b.item == BD_DRASH_BERRY && b.level == 5);
    assert(b.move[0] == BD_HELPING_HAND && b.move[1] == BD_POUND && !b.move[2] && b.move[3] == BD_DRAGON_TAIL);
    assert(b.hp && b.hp == b.max_hp && !b.status && b.exp == 135 && party_shiny(&m));
    assert((m.bytes[PM_PP] & 0xc0) == 192 && (m.bytes[PM_PP+3] & 0xc0) == 128);
    assert(b.pp[0] == party_pp_max(&m, 0) && b.pp[3] == party_pp_max(&m, 3));
    char text[PARTY_NAME_SIZE];
    party_name(&m, text);
    assert(!strcmp(text, "A B") && m.ot[0] == 0x8e && !m.ot[1] && m.ot[7] == 0x50);
    uint8_t raw[BOX_RECORD_SIZE], again[BOX_RECORD_SIZE];
    assert(boxes_encode(raw, &m) && !memcmp(raw, record, sizeof(raw)));
    for (unsigned i = 0; i < sizeof(raw); ++i) {
        raw[i] ^= 128;
        assert(!boxes_decode(&copy, raw));
        raw[i] ^= 128;
    }
    for (int i = 1; i <= BD_NUM_POKEMON; ++i) {
        m = generate((uint16_t)i);
        m.bytes[PM_STATUS] = BS_POISON;
        m.bytes[PM_HP] = m.bytes[PM_HP+1] = 0;
        m.bytes[PM_PP] = 192;
        m.bytes[PM_FORM] |= PARTY_PINK;
        if (i % 3 == 0) m.bytes[PM_FORM] |= PARTY_EGG;
        party_set_item(&m, BD_SITRUS_BERRY);
        assert(boxes_encode(raw, &m) && boxes_decode(&copy, raw));
        assert(boxes_encode(again, &copy) && !memcmp(raw, again, sizeof(raw)));
        party_read(&copy, &b);
        assert(b.species == i && b.item == BD_SITRUS_BERRY && !b.status);
        assert(b.hp == (i%3 ? b.max_hp : 0) && b.pp[0] == party_pp_max(&copy, 0));
        assert(!memcmp(m.index, copy.index, sizeof(m.index)));
    }
}

static void transfers(void) {
    Boxes pc;
    boxes_init(&pc);
    char s[BOX_NAME_SIZE];
    boxes_name(&pc, 0, s);
    assert(!strcmp(s, "BOX 1") && pc.theme[0] == 18);
    boxes_name(&pc, 29, s);
    assert(!strcmp(s, "BOX 30") && pc.theme[29] == 13);
    assert(boxes_set_name(&pc, 12, "Valencia") && !boxes_set_name(&pc, 30, "Invalid"));
    assert(!boxes_set_name(&pc, 0, "Too long.."));
    boxes_name(&pc, 12, s);
    assert(!strcmp(s, "Valencia"));
    Party team;
    party_init(&team);
    PartyMon a = generate(BD_NINJASK), b = generate(BD_EEVEE_PARTNER), c = generate(BD_RALTS);
    assert(party_add(&team, &a));
    assert(boxes_deposit(&pc, &team, 0, 0, BOX_ANY) == BOX_LAST_HEALTHY);
    assert(boxes_store(&pc, &b) && boxes_swap(&pc, &team, 0, 0, 0) == BOX_OK);
    assert(party_species(&team.slot[0]) == BD_EEVEE_PARTNER && boxes_species(&pc, 0, 0) == BD_NINJASK);
    assert(party_add(&team, &c) && party_add(&team, &a));
    party_set_item(&team.slot[1], BD_POSTCARD);
    assert(boxes_deposit(&pc, &team, 1, 0, 1) == BOX_MAIL);
    party_set_item(&team.slot[1], 0);
    assert(boxes_deposit(&pc, &team, 1, 0, 0) == BOX_FULL);
    assert(boxes_deposit(&pc, &team, 1, 0, BOX_ANY) == BOX_OK);
    assert(boxes_count(&pc, 0) == 2 && team.count == 2 && team.species[2] == 0xff);
    assert(party_species(&team.slot[1]) == BD_NINJASK && boxes_species(&pc, 0, 1) == BD_RALTS);
    assert(boxes_move(&pc, 0, 1, 2, 19) == BOX_OK);
    assert(boxes_move(&pc, 0, 0, 2, 19) == BOX_OK);
    assert(boxes_species(&pc, 0, 0) == BD_RALTS && boxes_species(&pc, 2, 19) == BD_NINJASK);
    assert(boxes_move(&pc, 0, 0, 1, BOX_ANY) == BOX_OK && !pc.page[0]);
    assert(boxes_move(&pc, 2, 19, 2, 19) == BOX_OK);
    assert(boxes_withdraw(&pc, &team, 0, 0) == BOX_EMPTY);
    assert(boxes_withdraw(&pc, &team, 2, 19) == BOX_OK && !pc.page[2]);
    assert(team.count == 3 && party_species(&team.slot[2]) == BD_NINJASK);
    while (team.count < PARTY_CAPACITY) assert(party_add(&team, &a));
    assert(boxes_withdraw(&pc, &team, 1, 0) == BOX_PARTY_FULL);
    assert(boxes_swap(&pc, &team, 0, 1, 0) == BOX_OK && team.count == PARTY_CAPACITY);
    party_init(&team);
    assert(party_add(&team, &a));
    b.bytes[PM_FORM] |= PARTY_EGG;
    assert(boxes_store(&pc, &b));
    assert(boxes_swap(&pc, &team, 0, 0, 0) == BOX_LAST_HEALTHY);
    assert(boxes_withdraw(&pc, &team, 0, 0) == BOX_OK && team.species[1] == PARTY_EGG_ID);
    assert(boxes_deposit(&pc, &team, 0, 0, 1) == BOX_LAST_HEALTHY);
    assert(boxes_deposit(&pc, &team, 1, 0, 1) == BOX_OK);
    assert(boxes_deposit(&pc, &team, 9, 0, 0) == BOX_INVALID);
    assert(boxes_move(&pc, 0, 0, 1, 1) == BOX_EMPTY && boxes_count(&pc, BOX_COUNT) == 0);
    boxes_free(&pc);
}

static void capacity(void) {
    Boxes pc, restored;
    boxes_init(&pc);
    boxes_init(&restored);
    pc.active = 29;
    PartyMon m = generate(BD_KINGAMBIT);
    for (int i = 0; i < 600; ++i) {
        assert(boxes_can_store(&pc) && boxes_prepare(&pc));
        m.bytes[PM_ID] = (uint8_t)(i >> 8);
        m.bytes[PM_ID+1] = (uint8_t)i;
        assert(boxes_store(&pc, &m));
        assert(pc.active == (29+i/20)%30);
    }
    assert(!boxes_can_store(&pc) && !boxes_prepare(&pc) && !boxes_store(&pc, &m));
    uint8_t meta[BOX_METADATA_SIZE], db[BOX_DATABASE_SIZE];
    uint8_t meta2[BOX_METADATA_SIZE], db2[BOX_DATABASE_SIZE];
    assert(sizeof(meta) == 1500 && sizeof(db) == 32656);
    assert(boxes_export(&pc, meta, sizeof(meta), db, sizeof(db)));
    assert(meta[29*50] == 1 && meta[29*50+20] == 1);
    assert(meta[28*50+19] == 129 && meta[28*50+39] == 4);
    assert(boxes_import(&restored, meta, sizeof(meta), db, sizeof(db)));
    for (int i = 0; i < 600; ++i) {
        assert(boxes_get(&restored, (29+i/20)%30, i%20, &m));
        assert(party_species(&m) == BD_KINGAMBIT && m.bytes[PM_ID]*256 + m.bytes[PM_ID+1] == i);
    }
    assert(boxes_export(&restored, meta2, sizeof(meta2), db2, sizeof(db2)));
    assert(!memcmp(meta, meta2, sizeof(meta)) && !memcmp(db, db2, sizeof(db)));
    meta2[1] = meta2[0]; // alias
    assert(!boxes_import(&restored, meta2, sizeof(meta2), db, sizeof(db)));
    meta2[1] = 158;
    assert(!boxes_import(&restored, meta2, sizeof(meta2), db, sizeof(db)));
    db2[34] ^= 16;
    assert(!boxes_import(&restored, meta, sizeof(meta), db2, sizeof(db2)));
    assert(!boxes_import(&restored, meta, sizeof(meta)-1, db, sizeof(db)));
    assert(!boxes_export(&restored, meta, sizeof(meta), db, sizeof(db)-1));
    assert(!boxes_can_store(&restored)); // all unsuccessful imports preserved the old party
#ifdef BOX_TEST_OOM
    allow = 7;
    assert(!boxes_import(&restored, meta, sizeof(meta), db, sizeof(db)));
    assert(!boxes_can_store(&restored));
    allow = -1;
#endif
    boxes_free(&restored);
    boxes_free(&pc);
}

#ifdef BOX_TEST_OOM
static void oom(void) {
    Boxes pc;
    boxes_init(&pc);
    Party p;
    party_init(&p);
    PartyMon a = generate(BD_PIKACHU), b = generate(BD_BULBASAUR);
    assert(party_add(&p, &a) && party_add(&p, &b));
    Party before = p;
    allow = 0;
    assert(!boxes_prepare(&pc) && !boxes_store(&pc, &a));
    assert(boxes_deposit(&pc, &p, 0, 2, BOX_ANY) == BOX_NO_MEMORY);
    assert(!memcmp(&before, &p, sizeof(p)));
    allow = 1;
    assert(boxes_prepare(&pc) && boxes_prepare(&pc) && !allow);
    assert(boxes_store(&pc, &a) && boxes_store(&pc, &b));
    assert(boxes_move(&pc, 0, 0, 29, 19) == BOX_NO_MEMORY);
    assert(boxes_count(&pc, 0) == 2 && !boxes_count(&pc, 29));
    assert(boxes_withdraw(&pc, &p, 0, 1) == BOX_OK);
    assert(boxes_move(&pc, 0, 0, 29, 19) == BOX_OK); // transfers the whole page
    assert(!pc.page[0] && boxes_species(&pc, 29, 19) == BD_PIKACHU);
    boxes_free(&pc);
    allow = -1;
}
#endif

int main(void) {
    research();
    records();
    transfers();
    capacity();
#ifdef BOX_TEST_OOM
    oom();
#endif
    puts("Verified savemon packing, 552 round trips, PC transfers, full 30x20 storage and atomic imports");
    return 0;
}
