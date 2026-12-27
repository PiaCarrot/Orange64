#include "gbc_cart.h"
#include "battle.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Synthetic SRAM for host-side transport tests. No ROM, original save,
// emulator, or private trainer data is required. This models the cartridge
// storage structures, not a playable GBC overworld.
static uint16_t sum16(const uint8_t *p, unsigned n) {
    unsigned sum=0;
    while(n--) sum+=*p++;
    return (uint16_t)sum;
}

static void little(uint8_t *p, uint16_t value) {
    p[0]=(uint8_t)value;
    p[1]=(uint8_t)(value>>8);
}

static PartyMon member(unsigned species, unsigned held) {
    PartyMon m;
    assert(party_generate(&m,species,32,0x12345678u+species));
    party_owner(&m,"Coral",0x1245,true,2,5);
    party_set_item(&m,held);
    return m;
}

static void boxed(uint8_t *sram, unsigned box, unsigned slot, unsigned bank,
                  unsigned entry, const PartyMon *m) {
    const unsigned banks[]={0,2,3,6,7};
    uint8_t *page=sram+0x8000+50*box;
    page[slot]=entry;
    page[20+slot]=bank;
    assert(boxes_encode(sram+banks[bank]*8192+52*(entry-1),m));
}

static void checksums(uint8_t *sram, unsigned copy) {
    uint8_t *data=sram+(copy?0x1309:0x2009);
    uint8_t *birds=sram+(copy?0x8d5a:0x8d00);
    uint8_t *bag=sram+(copy?0xafba:0xa8dc);
    uint16_t conv=sum16(sram+(copy?0xf00:0xd00),512);
    if(data[0x6e7]) conv+=sum16(sram+(copy?0x1eb0:0x3d60),256);
    little(data+0xb9f,conv);
    uint16_t inventory=sum16(bag,1756);
    little(bag+1756,inventory);
    uint16_t core=sum16(data,0xba1)+inventory;
    little(data+0xba1,core);
    little(birds+3,core);
    little(birds+86,sum16(birds+5,81));
}

static void fill_core(uint8_t *sram, unsigned copy) {
    uint8_t *data=sram+(copy?0x1309:0x2009);
    uint8_t *party=data+0x747;
    uint8_t *tables[]={data+0xa9f,sram+(copy?0x1200:0x3100),sram+(copy?0xf00:0xd00)};
    uint8_t *birds=sram+(copy?0x8d5a:0x8d00);
    uint8_t *trees=sram+(copy?0xa1c0:0xa1a1);
    data[-1]=101;
    data[0xba3]=129;
    data[0]=0x12; data[1]=0x45;
    data[0x3a3]=0x87; data[0x3a4]=0x65;
    data[0x3b]=6; data[0x3c]=12;
    data[0x6e7]=1;
    sram[(copy?0x1eb0:0x3d60)+12]=5;
    party[0]=2;
    party[3]=0xff;
    for(unsigned slot=0;slot<2;slot++) {
        PartyMon m=member(slot?BD_SLOWPOKE_GALAR:BD_PIKACHU,slot?BD_ORAN_BERRY:0);
        memcpy(data+2,m.ot,11);
        for(unsigned i=0;i<6;i++) {
            unsigned id=m.index[2*i]+256u*m.index[2*i+1];
            if(!id) continue;
            uint8_t *t=tables[i<2?i:2];
            unsigned j=1;
            while(j<=t[0] && t[2*j]+256u*t[2*j+1]!=id) j++;
            if(j>t[0]) {
                t[0]=t[1]=j;
                little(t+2*j,id);
            }
            m.bytes[i]=j;
        }
        party[1+slot]=m.bytes[0];
        memcpy(party+8+49*slot,m.bytes,49);
        memcpy(party+302+11*slot,m.ot,11);
        memcpy(party+368+11*slot,m.nickname,11);
    }
    for(unsigned i=0;i<128;i++) data[0x400+i]=0xfc;
    trees[0]=0xf1; trees[1]=1; trees[2]=trees[30]=0x45;
    birds[0]=birds[88]='R'; birds[1]='M'; birds[89]='E';
    birds[2]=2; birds[22]=0x1b;
    Bag bag;
    bag_init(&bag);
    assert(bag_add(&bag,BD_POTION,7));
    memcpy(sram+(copy?0xafba:0xa8dc),bag.data,1756);
    checksums(sram,copy);
}

void gbc_test_fixture(uint8_t sram[GBC_SRAM_SIZE]) {
    memset(sram,0,GBC_SRAM_SIZE);
    Boxes pc;
    boxes_init(&pc);
    assert(boxes_set_name(&pc,0,"Lagoon"));
    for(unsigned box=0;box<30;box++) {
        memcpy(sram+0x8000+box*50+40,pc.names[box],9);
        sram[0x8000+box*50+49]=pc.theme[box];
    }
    boxes_free(&pc);
    PartyMon m=member(BD_LAPRAS,BD_ORAN_BERRY);
    BattleMon b;
    party_read(&m,&b);
    b.move[0]=BD_WAVE_CRASH;
    party_write(&m,&b);
    m.bytes[PM_PP]|=0xc0;
    m.bytes[PM_PERSONALITY]|=PARTY_SHINY;
    party_set_nickname(&m,"Sea Breeze");
    boxed(sram,0,0,1,1,&m);
    m=member(BD_SLOWPOKE_GALAR,0);
    boxed(sram,0,1,2,5,&m);
    m=member(BD_MAGIKARP,0);
    m.bytes[PM_FORM]=PARTY_FEMALE|PARTY_PINK|BD_MAGIKARP_APRICOT_TIGER;
    boxed(sram,0,2,3,60,&m);
    m=member(BD_VILEPLUME_VALENCIA,BD_LEFTOVERS);
    boxed(sram,0,19,4,7,&m);
    m=member(BD_MOLTRES_GALAR,0);
    boxed(sram,29,19,4,157,&m);
    memcpy(sram+0x85dc,sram+0x8000,1500);
    fill_core(sram,0);
    fill_core(sram,1);
}

#ifndef GBC_FIXTURE_ONLY
static uint8_t mem[GBC_SRAM_SIZE], previous[GBC_SRAM_SIZE], partial[GBC_SRAM_SIZE];

static GbcCart fresh(void) {
    GbcCart cart;
    gbc_test_fixture(mem);
    assert(gbc_open(&cart,mem,sizeof(mem))==GBC_OK && cart.writable);
    return cart;
}

static void inspect(void) {
    uint8_t header[GBC_HEADER_SIZE]={0};
    memcpy(header+0x34,"PM_ORANGEIWBYTE\xc0" "01\0\x10\x07\x05\x01\x33\0\xea",26);
    assert(!gbc_header_valid(NULL) && gbc_header_valid(header));
    header[0x4e]=0x87; header[0x4f]=0xff;
    assert(gbc_header_valid(header));
    for(unsigned i=0x34;i<=0x4d;i++) {
        header[i]^=1;
        assert(!gbc_header_valid(header));
        header[i]^=1;
    }
    header[0x48]=6; header[0x49]=3; // older 32 KiB branch
    assert(!gbc_header_valid(header));
    GbcCart c=fresh();
    assert(c.identity && c.identity==gbc_identity(mem,sizeof(mem)));
    assert(c.trainer_id==0x1245 && !strcmp(c.trainer_name,"Coral"));
    assert(c.active_box==0 && c.party_count==2 && gbc_box_count(&c,BOX_PARTY)==2);
    assert(gbc_box_count(&c,0)==4 && gbc_box_count(&c,1)==0 && gbc_box_count(&c,29)==1);
    assert(gbc_box_count(&c,BOX_ANY)==0);
    char name[PARTY_NAME_SIZE];
    gbc_box_name(&c,0,name); assert(!strcmp(name,"Lagoon"));
    gbc_box_name(&c,29,name); assert(!strcmp(name,"BOX 30"));
    gbc_box_name(&c,BOX_ANY,name); assert(!name[0]);
    PartyMon a,b;
    assert(gbc_get(&c,0,0,&a)==GBC_OK && party_species(&a)==BD_LAPRAS);
    assert(party_item(&a)==BD_ORAN_BERRY && party_shiny(&a));
    assert(party_move_id(&a,0)==BD_WAVE_CRASH && (a.bytes[PM_PP]&0xc0)==0xc0);
    party_name(&a,name); assert(!strcmp(name,"Sea Breeze"));
    assert(party_origin(&a).trainer==0x1245 && !strcmp(party_origin(&a).name,"Coral"));
    assert(gbc_get(&c,0,1,&a)==GBC_OK && party_species(&a)==BD_SLOWPOKE_GALAR);
    assert(gbc_get(&c,0,2,&a)==GBC_OK && party_species(&a)==BD_MAGIKARP &&
           a.bytes[PM_FORM]==(PARTY_FEMALE|PARTY_PINK|BD_MAGIKARP_APRICOT_TIGER));
    assert(gbc_get(&c,0,19,&a)==GBC_OK && party_species(&a)==BD_VILEPLUME_VALENCIA);
    assert(gbc_get(&c,29,19,&a)==GBC_OK && party_species(&a)==BD_MOLTRES_GALAR);
    assert(gbc_slot_species(&c,BOX_PARTY,1)==BD_SLOWPOKE_GALAR);
    assert(gbc_get(&c,BOX_PARTY,1,&a)==GBC_OK && party_item(&a)==BD_ORAN_BERRY);
    b=member(BD_SLOWPOKE_GALAR,BD_ORAN_BERRY);
    assert(!memcmp(a.index,b.index,sizeof(a.index)));
    assert(gbc_get(&c,BOX_PARTY,2,&a)==GBC_EMPTY);
    assert(gbc_get(&c,0,3,&a)==GBC_EMPTY && gbc_get(&c,1,0,&a)==GBC_EMPTY);
    assert(gbc_get(&c,0,20,&a)==GBC_INVALID && gbc_get(&c,30,0,&a)==GBC_INVALID);
    assert(gbc_get(&c,BOX_PARTY,6,&a)==GBC_INVALID && gbc_get(&c,0,0,NULL)==GBC_INVALID);
    assert(gbc_get(NULL,0,0,&a)==GBC_INVALID && !gbc_slot_species(NULL,0,0));
    assert(!gbc_slot_species(&c,BOX_PARTY,~0u) && !gbc_slot_species(&c,~0u,0));
    assert(gbc_open(&c,mem,sizeof(mem)-1)==GBC_INVALID && !c.sram);
    assert(!gbc_identity(mem,sizeof(mem)-1) && !gbc_identity(NULL,sizeof(mem)));
    assert(gbc_open(&c,NULL,sizeof(mem))==GBC_INVALID && !c.sram);
    memset(mem,0,sizeof(mem));
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_NO_SAVE);
    memset(mem,255,sizeof(mem));
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_NO_SAVE);
}

static void validation(void) {
    GbcCart c=fresh();
    PartyMon a;
    // Mutate each separately checked region. The other copy is for
    // inspection only. If it too is damaged, nothing can be imported.
    const unsigned bad[]={0x2008,0x2bac,0x2020,0x2baa,0x2aa8,0x2ba8,0xd12,
                          0x3d7f,0xa8dc,0xafb8,0xa1a1,0xa1a3,0xa1bf,0x8d00,
                          0x8d02,0x8d03,0x8d25,0x8d56,0x8d59};
    for(unsigned i=0;i<sizeof(bad)/sizeof(bad[0]);i++) {
        mem[bad[i]]^=1;
        assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && !c.writable);
        assert(gbc_get(&c,BOX_PARTY,1,&a)==GBC_OK && party_item(&a)==BD_ORAN_BERRY);
        assert(gbc_put(&c,0,0,NULL)==GBC_RECOVERY);
        mem[0x1eaa]^=1;
        assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED && !c.sram);
        mem[0x1eaa]^=1;
        mem[bad[i]]^=1;
    }
    mem[0x1eaa]^=1;
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && !c.writable);
    mem[0x1eaa]^=1;
    mem[0x8bb8]=1;
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_RECOVERY);
    mem[0x8bb8]=0;
    mem[0x8000]=0; // unsaved active box edits must not hide saved slots
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && gbc_slot_species(&c,0,0)==BD_LAPRAS);
    mem[0x85dd]=1; mem[0x85dd+20]=1; // duplicate committed database entry
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED);
    c=fresh();
    mem[0x85dc]=158;
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED);
    mem[0x85dc]=1; mem[0x85dc+20]=0;
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED);
    mem[0x85dc+20]=5;
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED);
    mem[0x85dc+20]=1; mem[0x85dc+49]=29;
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED);
    c=fresh();
    mem[0x2750]=7; checksums(mem,0);
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED);
    mem[0x2750]=2; mem[0x2753]=0; checksums(mem,0);
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_DAMAGED);
    c=fresh();
    mem[0x2751]=mem[0x2758]=101; checksums(mem,0);
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && gbc_get(&c,BOX_PARTY,0,&a)==GBC_DAMAGED);
    mem[0x1309]^=1; checksums(mem,1);
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_RECOVERY);
    c=fresh();
    mem[0x408]^=1;
    assert(gbc_identity(mem,sizeof(mem))==c.identity);
    mem[0x2009]^=1;
    assert(gbc_identity(mem,sizeof(mem))!=c.identity);
    assert(gbc_put(&c,0,0,NULL)==GBC_RECOVERY);
}

static void rejected(GbcCart *cart, const PartyMon *m) {
    assert(gbc_put(cart,0,0,m)==GBC_INCOMPATIBLE);
    assert(!memcmp(previous,mem,sizeof(mem)));
}

static void invalid_transfers(void) {
    GbcCart c=fresh();
    PartyMon m=member(BD_PIKACHU,0);
    memcpy(previous,mem,sizeof(mem));
    assert(gbc_put(&c,BOX_PARTY,0,&m)==GBC_READ_ONLY);
    assert(gbc_put(&c,0,20,&m)==GBC_INVALID);
    assert(gbc_put(&c,BOX_ANY,0,&m)==GBC_INVALID);
    assert(gbc_put(&c,2,0,NULL)==GBC_EMPTY);
    assert(!memcmp(previous,mem,sizeof(mem)));
    m.bytes[PM_FORM]|=PARTY_EGG; rejected(&c,&m);
    m.bytes[PM_FORM]&=~PARTY_EGG;
    party_set_item(&m,BD_FLOWER_MAIL); rejected(&c,&m);
    party_set_item(&m,0xffff); rejected(&c,&m);
    party_set_item(&m,0);
    m.bytes[PM_LEVEL]=101; rejected(&c,&m);
    m.bytes[PM_LEVEL]=32;
    m.index[5]=64; rejected(&c,&m);
    m=member(BD_CHARIZARD_MEGA_X,0); rejected(&c,&m);
    m=member(BD_MIMIKYU_BUSTED,0); rejected(&c,&m);
    m=member(BD_UNOWN,0); m.bytes[PM_FORM]=31; rejected(&c,&m);
    m=member(BD_LAPRAS,0);
    m.nickname[0]=0xc7; rejected(&c,&m);
    m=member(BD_LAPRAS,0);
    memset(m.ot,0x80,sizeof(m.ot)); rejected(&c,&m);
    m=member(BD_LAPRAS,0);
    mem[0x4000+13]^=1;
    memcpy(previous,mem,sizeof(mem));
    assert(gbc_get(&c,0,0,&m)==GBC_DAMAGED);
    assert(gbc_put(&c,0,0,NULL)==GBC_DAMAGED);
    assert(!memcmp(previous,mem,sizeof(mem)));
    mem[0x4000+13]^=1;
    m.bytes[PM_FORM]|=PARTY_EGG;
    boxed(mem,0,0,1,1,&m);
    assert(gbc_get(&c,0,0,&m)==GBC_INCOMPATIBLE);
    assert(gbc_put(&c,0,0,NULL)==GBC_INCOMPATIBLE);
}

static void interrupted_swap(void) {
    GbcCart c=fresh();
    uint32_t identity=c.identity;
    PartyMon m=member(BD_RAICHU_ALOLA,BD_LEFTOVERS),a;
    memcpy(previous,mem,sizeof(mem));
    assert(gbc_put(&c,0,0,&m)==GBC_OK && gbc_get(&c,0,0,&a)==GBC_OK);
    assert(!memcmp(m.index,a.index,sizeof(a.index)));
    assert(!memcmp(previous+0x4000,mem+0x4000,52)); // old record survives
    unsigned off=(BD_RAICHU_ALOLA-1)/8, bit=1u<<((BD_RAICHU_ALOLA-1)%8);
    assert((mem[0x2902+off]&bit) && (mem[0x2941+off]&bit));
    assert((mem[0x1c02+off]&bit) && (mem[0x1c41+off]&bit));
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && c.writable && c.identity==identity);
    memcpy(partial,previous,sizeof(mem));
    unsigned count=0;
    for(unsigned order=0;order<9;order++) for(unsigned page=0;page<GBC_PAGE_COUNT;page++) {
        unsigned pos=page*GBC_PAGE_SIZE;
        if(gbc_page_order(page)!=order || !memcmp(mem+pos,previous+pos,32)) continue;
        count++;
        assert(count<=GBC_MAX_DIRTY);
        // The first/last byte of a hardware transfer may be torn, including
        // either checksum. The old/new journal can still identify the cart.
        for(unsigned len=1;len<=GBC_PAGE_SIZE;len++) {
            memcpy(partial+pos,mem+pos,len);
            assert(gbc_identity(partial,sizeof(partial))==identity);
        }
        assert(gbc_open(&c,partial,sizeof(partial))==GBC_OK);
        assert(gbc_get(&c,0,0,&a)==GBC_OK);
        assert(party_species(&a)==(order==8?BD_RAICHU_ALOLA:BD_LAPRAS));
    }
    assert(count>=10 && !memcmp(mem,partial,sizeof(mem)));
    assert(gbc_page_order(GBC_PAGE_COUNT)==9 && gbc_page_order(0)==9);
    assert(gbc_put(&c,0,0,NULL)==GBC_OK && gbc_get(&c,0,0,&a)==GBC_EMPTY);
    assert(gbc_open(&c,partial,sizeof(partial))==GBC_OK && c.writable);
    assert(gbc_box_count(&c,0)==3 && !gbc_slot_species(&c,0,0));
}

static void legacy(void) {
    GbcCart c=fresh();
    mem[0x2009+0x6e7]=0; mem[0x1309+0x6e7]=0;
    checksums(mem,0); checksums(mem,1);
    memset(mem+0xa1a1,0,31);
    memset(mem+0xa1c0,0xff,31);
    memset(mem+0x8d00,0xff,90);
    mem[0x8d5a+2]=1;
    mem[0x8d5a+89]='M';
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && c.writable);
    PartyMon m=member(BD_LAPRAS,BD_ORAN_BERRY);
    assert(gbc_put(&c,4,10,&m)==GBC_OK);
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && c.writable);
    for(unsigned i=0;i<90;i++) assert(mem[0x8d00+i]==0xff);
    assert(!memcmp(mem+0x8d5a+3,mem+0x1eaa,2));
}

static void capacity(void) {
    GbcCart c=fresh();
    PartyMon m=member(BD_PIKACHU,0),a;
    uint8_t record[52];
    assert(boxes_encode(record,&m));
    for(unsigned i=0;i<600;i++) {
        unsigned b=i/157, e=i%157;
        unsigned index=0x8000+i/20*50+i%20;
        mem[index]=1+e;
        mem[index+20]=1+b;
        memcpy(mem+(b<2?b+2:b+4)*8192+e*52,record,52);
    }
    memcpy(mem+0x85dc,mem+0x8000,1500);
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && c.writable);
    // All 28 spare records are referenced in the unsaved active table.
    for(unsigned i=0;i<28;i++) {
        unsigned index=0x8000+i/20*50+i%20;
        mem[index]=130+i;
        mem[index+20]=4;
    }
    memcpy(previous,mem,sizeof(mem));
    assert(gbc_put(&c,0,0,&m)==GBC_FULL && !memcmp(previous,mem,sizeof(mem)));
    memcpy(mem+0x8000,mem+0x85dc,1500);
    assert(gbc_put(&c,0,0,&m)==GBC_OK);
    assert(mem[0x85dc]==130 && mem[0x85dc+20]==4);
    assert(gbc_open(&c,mem,sizeof(mem))==GBC_OK && c.writable);
    for(unsigned b=0;b<30;b++) for(unsigned s=0;s<20;s++)
        assert(gbc_get(&c,b,s,&a)==GBC_OK && party_species(&a)==BD_PIKACHU);
}

static void registry(void) {
    GbcCart c=fresh();
    for(unsigned id=1;id<BD_AEGISLASH_SHIELD;id++) {
        PartyMon m=member(id,0),out;
        if(id==BD_UNOWN) m.bytes[PM_FORM]=28;
        unsigned b=id%BOX_COUNT, s=id%BOX_CAPACITY;
        assert(gbc_put(&c,b,s,&m)==GBC_OK);
        assert(gbc_get(&c,b,s,&out)==GBC_OK);
        assert(!memcmp(m.index,out.index,sizeof(m.index)));
        uint8_t r[52],q[52];
        assert(boxes_encode(r,&m) && boxes_encode(q,&out) && !memcmp(r,q,sizeof(r)));
    }
    // Every move stable ID, including both high bytes and all PP Up values.
    for(unsigned first=1;first<=BD_NUM_ATTACKS;first+=4) {
        PartyMon m=member(BD_SMEARGLE,0),out;
        for(unsigned i=0;i<4;i++) {
            little(m.index+4+i*2,first+i<=BD_NUM_ATTACKS?first+i:0);
            m.bytes[PM_PP+i]=(uint8_t)(i<<6);
        }
        assert(gbc_put(&c,3,11,&m)==GBC_OK && gbc_get(&c,3,11,&out)==GBC_OK);
        assert(!memcmp(m.index,out.index,sizeof(m.index)));
        for(unsigned i=0;i<4;i++) assert((out.bytes[PM_PP+i]&192)==i*64);
    }
    for(unsigned i=0;i<bag_num_items();i++) {
        const BagItem *it=bag_at(i);
        if(!it || !it->can_hold || bag_is_mail(it->id)) continue;
        PartyMon m=member(BD_EEVEE,it->id),out;
        assert(gbc_put(&c,2,5,&m)==GBC_OK && gbc_get(&c,2,5,&out)==GBC_OK);
        assert(party_item(&out)==it->id);
    }
}

int main(int argc, char **argv) {
    if(argc==2 && !strcmp(argv[1],"--fixture")) {
        gbc_test_fixture(mem);
        return fwrite(mem,1,sizeof(mem),stdout)==sizeof(mem)?0:1;
    }
    assert(argc==1);
    inspect();
    validation();
    invalid_transfers();
    interrupted_swap();
    legacy();
    capacity();
    registry();
    puts("IslandWalker SRAM passed. Two cores, 600 PC slots, all storable species, moves and held items.");
    return 0;
}
#endif
