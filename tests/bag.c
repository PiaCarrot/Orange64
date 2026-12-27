// Run from the project root for the filesystem/bag.icons check.
// Link the common RPG test objects.
#include "battle.h"
#include "care.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static const uint16_t ids[]={
    BAG_GS_BALL_KEY,BAG_TOWN_MAP,BAG_SHELL_BOX,BAG_POKE_BALL,BAG_GS_BALL,
    BAG_PECHA_BERRY,BAG_ORAN_BERRY,BAG_SITRUS_BERRY,BAG_MICLE_BERRY,
    BAG_DRASH_BERRY,BAG_POTION,BAG_REVIVE,BAG_FRESH_WATER,BAG_ETHER,
    BAG_TINYMUSHROOM,BAG_BIG_PEARL,BAG_STAR_PIECE,BAG_BEACH_GLASS,
    BAG_TM_FALSE_SWIPE
};
enum { N=sizeof(ids)/sizeof(ids[0]) };

static bool restore(Bag *bag,const Bag *raw) {
    return bag_import(bag,raw->data,sizeof(raw->data),raw->tmhm,
                      sizeof(raw->tmhm),raw->shells,sizeof(raw->shells));
}

static void layout(void) {
    Bag bag,raw,out;
    bag_init(&bag);
    assert(sizeof(Bag)==1861 && sizeof(bag.data)==0x6dc);
    int offsets[]={0,0xf2,0x334,0x376,0x3c8,0x48a,0x52c,0x5ae};
    for (int i=0;i<8;i++)
        assert(bag.data[offsets[i]]==0 && bag.data[offsets[i]+1]==0xff);
    for (int i=0;i<=BAG_PC;i++) {
        assert(bag_pocket_name(i)[0] && !bag_count(&bag,i));
        assert(!bag_id(&bag,i,0) && !bag_stack(&bag,i,-1));
    }
    assert(!bag_pocket_name(-1)[0] && !bag_pocket_name(BAG_PC+1)[0]);
    assert(!bag_id(&bag,-1,0) && !bag_stack(&bag,INT_MAX,1));
    assert(!bag_item(0x8234) && !bag_find("Signpost"));
    assert(BAG_GS_BALL_KEY==0x010c && BAG_GS_BALL==0x0227);
    assert(BAG_POKE_BALL==0x0203 && BAG_ORAN_BERRY==0x0310);
    assert(BAG_TOWN_MAP==0x0117 && BAG_TM_FALSE_SWIPE==0x0635);
    assert(bag_add(&bag,0xabcd,73));
    assert(bag_add(&bag,0x0001,2)); // BrightPowder is a held item
    assert(bag_add(&bag,BAG_TOWN_MAP,1));
    assert(bag_add(&bag,BAG_POKE_BALL,5));
    assert(bag_add(&bag,BAG_ORAN_BERRY,9));
    assert(bag_add(&bag,BAG_POTION,3));
    assert(bag_add(&bag,BAG_BIG_PEARL,4));
    assert(bag_add(&bag,BAG_TM_FALSE_SWIPE,1));
    assert(bag_add(&bag,0x0600,2) && bag_add(&bag,0x0664,1));
    assert(!memcmp(bag.data,"\x01\xab\xcd\x49\xff",5));
    assert(!memcmp(bag.data+0xf2,"\x01\x00\x01\x02\xff",5));
    assert(!memcmp(bag.data+0x334,"\x01\x17\xff",3));
    assert(!memcmp(bag.data+0x376,"\x01\x03\x05\xff",4));
    assert(!memcmp(bag.data+0x3c8,"\x01\x10\x09\xff",4));
    assert(!memcmp(bag.data+0x48a,"\x01\x09\x03\xff",4));
    assert(!memcmp(bag.data+0x52c,"\x01\x07\x04\xff",4));
    assert(bag.tmhm[53]==1 && bag_count(&bag,BAG_TMS)==3);
    assert(bag_id(&bag,BAG_TMS,0)==0x600 && bag_stack(&bag,BAG_TMS,0)==2);
    assert(bag_id(&bag,BAG_TMS,1)==0x635 && bag_id(&bag,BAG_TMS,2)==0x664);
    assert(!bag_id(&bag,BAG_TMS,3));
    // Simulate a cartridge save with unrelated padding and an unknown
    // item in PC storage. No translation or truncation during round trip.
    raw=bag;
    raw.data[191]=0xce;
    raw.data[BAG_DATA_SIZE-1]=0xad;
    memcpy(raw.data+0x5ae,"\x02\xab\xcd\x09\x91\xff\x0c\xff",8);
    assert(restore(&bag,&raw));
    assert(bag_id(&bag,BAG_PC,1)==0x91ff && bag_stack(&bag,BAG_PC,1)==12);
    assert(bag_quantity(&bag,0xabcd)==73 && !bag_quantity(&bag,0x91ff));
    assert(bag_export(&bag,out.data,sizeof(out.data),out.tmhm,sizeof(out.tmhm),
                      out.shells,sizeof(out.shells)));
    assert(!memcmp(&out,&raw,sizeof(out)));
    assert(!bag_export(&bag,out.data,1,out.tmhm,sizeof(out.tmhm),out.shells,sizeof(out.shells)));
    assert(!bag_import(&bag,out.data,sizeof(out.data),out.tmhm,1,out.shells,sizeof(out.shells)));
    // Corrupt counts, quantities or terminators must not alter a live Bag.
    out=raw;out.data[0]=81;assert(!restore(&bag,&out));
    out=raw;out.data[3]=100;assert(!restore(&bag,&out));
    out=raw;out.data[4]=0;assert(!restore(&bag,&out));
    out=raw;out.data[0x377]=0xff;assert(!restore(&bag,&out));
    out=raw;out.tmhm[53]=100;assert(!restore(&bag,&out));
    out=raw;out.shells[2]=0x28;assert(!restore(&bag,&out));
    assert(!memcmp(&bag,&raw,sizeof(bag)));
}

static void collection(void) {
    Bag bag;
    bag_init(&bag);
    assert(!bag_collect(&bag,NULL) && !bag_collect(&bag,"Mysterious Shell"));
    assert(!bag_find("Mysterious Shell") && bag_find("GS Ball")==BAG_GS_BALL_KEY);
    assert(bag_find("Sea Map")==BAG_SEA_MAP && bag_find("Town Map")==BAG_TOWN_MAP);
    assert(bag_find("TM 54")==BAG_TM_FALSE_SWIPE);
    assert(!strcmp(bag_display_name(BAG_TM_FALSE_SWIPE),"TM54 False Swipe"));
    assert(!strcmp(bag_display_name(BAG_TINYMUSHROOM),"Tiny Mushroom"));
    assert(!strcmp(bag_display_name(BAG_POKE_BALL),"Poké Ball"));
    assert(!bag_display_name(0xabcd)[0]);
    for (int i=0;i<N;i++) {
        const BagItem *item=bag_item(ids[i]);
        assert(item && item->name && item->description[0]);
        assert(bag_display_name(ids[i])[0]);
        assert(!strpbrk(item->description,"#@"));
        int last=bag_count(&bag,item->pocket);
        if (ids[i]==BAG_GS_BALL) assert(bag_add(&bag,ids[i],1));
        else assert(bag_collect(&bag,item->name));
        assert(bag_count(&bag,item->pocket)==last+1);
        assert(bag_id(&bag,item->pocket,last)==ids[i]);
        assert(bag_stack(&bag,item->pocket,last)==1 && bag_quantity(&bag,ids[i])==1);
    }
    assert(!bag_item(BAG_GS_BALL_KEY)->can_hold && !bag_item(BAG_TOWN_MAP)->can_hold);
    assert(bag_item(BAG_FRESH_WATER)->param==50 && bag_item(BAG_POTION)->price==300);
    // The raw item attribute differs from the manual-use HP table.
    assert(bag_item(BAG_FRESH_WATER)->manual==30);
    assert(!strcmp(bag_item(BAG_FRESH_WATER)->description,
                   "Restores 30 HP to one Pokémon. Cannot revive a fainted Pokémon."));
    assert(!strcmp(bag_item(BAG_SHELL_BOX)->description,
                   "A box for storing mysterious shells found around the islands. "
                   "Use it to check how many you have collected."));
    assert(!strcmp(bag_item(BAG_POKE_BALL)->description,
                   "A standard Poké Ball used to catch wild Pokémon. Throw it at a weakened target."));
    assert(!strcmp(bag_item(BAG_PECHA_BERRY)->description,bag_item(BAG_DRASH_BERRY)->description));
    assert(!strcmp(bag_item(BAG_TM_FALSE_SWIPE)->description,"Leaves the foe with at least 1HP."));
    assert(bag_item(BAG_DRASH_BERRY)->can_hold && !bag_item(BAG_TM_FALSE_SWIPE)->can_hold);
    // Untagged old saves start their count on the first successful pickup.
    memset(bag.shells,0xde,sizeof(bag.shells));
    assert(!bag_shells(&bag));
    for (int i=1;i<=BAG_SHELL_MAX;i++) {
        assert(bag_collect(&bag,"Mysterious Shell"));
        assert(bag_shells(&bag)==i);
    }
    assert(!memcmp(bag.shells,"\x53\x48\x27\x0f",4));
    assert(!bag_collect(&bag,"Mysterious Shell"));
    assert(bag_remove(&bag,BAG_SHELL_BOX,1) && bag_shells(&bag)==BAG_SHELL_MAX);
}

static void stacks(void) {
    Bag bag;
    bag_init(&bag);
    assert(!bag_add(NULL,BAG_POTION,1) && !bag_add(&bag,0,1));
    assert(!bag_add(&bag,BAG_ORAN_BERRY,0) && !bag_remove(&bag,BAG_POTION,-1));
    assert(!bag_add(&bag,0xff02,1));
    assert(!bag_add(&bag,BAG_POTION,INT_MAX));
    assert(bag_add(&bag,BAG_POKE_BALL,199));
    assert(bag_count(&bag,BAG_BALLS)==3 && bag_stack(&bag,BAG_BALLS,2)==1);
    assert(bag_remove(&bag,BAG_POKE_BALL,100));
    assert(bag_count(&bag,BAG_BALLS)==2 && bag_quantity(&bag,BAG_POKE_BALL)==99);
    assert(bag_add(&bag,BAG_POKE_BALL,98));
    assert(bag_stack(&bag,BAG_BALLS,0)==99 && bag_stack(&bag,BAG_BALLS,1)==98);
    assert(bag_add(&bag,BAG_POTION,80*99-2));
    assert(bag_count(&bag,BAG_MEDICINE)==80);
    Bag saved=bag;
    assert(!bag_add(&bag,BAG_POTION,3) && !bag_add(&bag,BAG_REVIVE,1));
    assert(!bag_remove(&bag,BAG_POTION,80*99));
    assert(!memcmp(&bag,&saved,sizeof(bag)));
    assert(bag_add(&bag,BAG_POTION,2) && bag_remove(&bag,BAG_POTION,80*99));
    assert(bag_add(&bag,BAG_TM_FALSE_SWIPE,99));
    assert(!bag_add(&bag,BAG_TM_FALSE_SWIPE,1));
    assert(bag_remove(&bag,BAG_TM_FALSE_SWIPE,99));
    assert(bag_add(&bag,0x0001,192*99) && !bag_add(&bag,0x0001,1));
    assert(bag_count(&bag,BAG_HELD)==192);
    assert(bag_remove(&bag,0x0001,192*99));
    assert(bag_add(&bag,0x0100,64) && !bag_add(&bag,0x0100,1));
    assert(bag_remove(&bag,0x0100,64) && !bag_count(&bag,BAG_KEY));
    assert(bag_add(&bag,0x91ff,80*99));
    assert(bag_remove(&bag,0x91ff,80*99) && !bag_count(&bag,BAG_ITEMS));
    assert(restore(&saved,&bag) && !memcmp(&bag,&saved,sizeof(bag)));
}

static void pc_stacks(void) {
    Bag b,saved;
    bag_init(&b);
    assert(bag_add(&b,BAG_REVIVE,103) && bag_add(&b,BAG_BAMBOO_ROD,1));
    assert(bag_add(&b,BAG_TM_FALSE_SWIPE,1));
    assert(bag_transfer_stack(&b,BAG_MEDICINE,1,3));
    assert(bag_stack(&b,BAG_MEDICINE,0)==99 && bag_stack(&b,BAG_MEDICINE,1)==1);
    assert(bag_pc_add(&b,BAG_REVIVE,100) && bag_pc_add(&b,BAG_ORAN_BERRY,6));
    assert(bag_transfer_stack(&b,BAG_PC,1,2));
    assert(bag_stack(&b,BAG_PC,0)==99 && bag_stack(&b,BAG_PC,1)==2);
    assert(bag_pc_toss(&b,1,1) && bag_stack(&b,BAG_PC,1)==1);
    assert(bag_move(&b,BAG_PC,0,2) && bag_sort(&b,BAG_PC));
    assert(bag_id(&b,BAG_PC,0)==BAG_ORAN_BERRY);
    assert(bag_stack(&b,BAG_PC,1)==1 && bag_stack(&b,BAG_PC,2)==99);
    assert(restore(&saved,&b) && !memcmp(&b,&saved,sizeof(b)));
    assert(!bag_transfer_stack(&b,BAG_KEY,0,1) && !bag_transfer_stack(&b,BAG_TMS,0,1));
    assert(!bag_transfer_stack(&b,BAG_PC,3,1) && !bag_transfer_stack(NULL,BAG_PC,0,1));
    assert(!bag_pc_toss(&b,-1,1) && !bag_pc_toss(&b,1,2) && !bag_pc_toss(&b,1,0));
    assert(!bag_transfer_stack(&b,BAG_PC,1,-1) && !bag_transfer_stack(&b,BAG_PC,1,INT_MAX));
    assert(!bag_move(&b,BAG_PC,0,3) && !bag_sort(&b,BAG_PC+1));
    assert(!memcmp(&saved,&b,sizeof(b)));
    assert(bag_pc_toss(&b,1,1) && bag_count(&b,BAG_PC)==2);
    assert(bag_stack(&b,BAG_PC,1)==99 && restore(&saved,&b));
    bag_init(&b);
    assert(bag_add(&b,BAG_POTION,80*99-1));
    assert(bag_pc_add(&b,BAG_POTION,100*99-1));
    saved=b;
    assert(!bag_transfer_stack(&b,BAG_PC,0,2) && !bag_transfer_stack(&b,BAG_MEDICINE,0,2));
    assert(!memcmp(&saved,&b,sizeof(b)));
    assert(bag_transfer_stack(&b,BAG_PC,0,1) && bag_quantity(&b,BAG_POTION)==80*99);
    assert(bag_transfer_stack(&b,BAG_MEDICINE,0,2) && bag_pc_quantity(&b,BAG_POTION)==100*99);
    assert(restore(&saved,&b));
}

static BattleMon read_mon(const PartyMon *p) {
    BattleMon m;
    party_read(p,&m);
    return m;
}

static PartyMon generated(uint16_t species,unsigned level) {
    PartyMon m;
    assert(party_generate(&m,species,level,42));
    party_set_item(&m,0);
    return m;
}

static void held_exchange(void) {
    PartyMon m=generated(BD_SQUIRTLE,7);
    unsigned held=0;
    Bag bag;
    for(unsigned i=0;i<bag_num_items();++i) {
        const BagItem *item=bag_at(i);
        bag_init(&bag);
        assert(bag_add(&bag,item->id,1));
        assert(bag_give(&bag,item->id,&m)==item->can_hold);
        if(item->can_hold) {
            ++held;
            assert(!bag_quantity(&bag,item->id) && read_mon(&m).item==item->id);
            assert(bag_take(&bag,&m));
        }
        assert(bag_quantity(&bag,item->id)==1 && !read_mon(&m).item);
    }
    assert(held==494);
    // A full split stack can have a final one-copy entry even when the
    // first entry has 99 items. Returning into that pocket is still legal.
    bag_init(&bag);
    party_set_item(&m,BAG_REVIVE);
    assert(bag_add(&bag,BAG_POTION,79*99+1));
    assert(bag_give(&bag,BAG_POTION,&m) && read_mon(&m).item==BAG_POTION);
    assert(bag_quantity(&bag,BAG_POTION)==79*99 && bag_quantity(&bag,BAG_REVIVE)==1);
    assert(bag_id(&bag,BAG_MEDICINE,79)==BAG_REVIVE);
    assert(!bag_give(&bag,BAG_POTION,&m));
    bag_init(&bag);
    party_set_item(&m,BAG_POWER_WEIGHT);
    assert(bag_add(&bag,BAG_SOOTHE_BELL,191*99+1));
    assert(bag_give(&bag,BAG_SOOTHE_BELL,&m));
    assert(bag_id(&bag,BAG_HELD,191)==BAG_POWER_WEIGHT);
    assert(bag_quantity(&bag,BAG_SOOTHE_BELL)==191*99);
    bag_init(&bag);
    party_set_item(&m,0);
    assert(bag_add(&bag,BAG_POSTCARD,1) && bag_add(&bag,BAG_ORAN_BERRY,1));
    assert(bag_give(&bag,BAG_POSTCARD,&m));
    Bag before=bag;
    PartyMon original=m;
    assert(!bag_give(&bag,BAG_ORAN_BERRY,&m) && !memcmp(&before,&bag,sizeof bag));
    assert(!memcmp(&m,&original,sizeof m) && bag_take(&bag,&m));
    assert(bag_give(&bag,BAG_ORAN_BERRY,&m));
}

static void restore_team(void) {
    Bag bag;
    bag_init(&bag);
    assert(bag_add(&bag,BAG_SACRED_ASH,2));
    Party team;
    party_init(&team);
    PartyMon a=generated(BD_CHANSEY,75),b=generated(BD_MILTANK,75),c=generated(BD_PICHU,5);
    c.bytes[PM_FORM]|=PARTY_EGG;
    c.bytes[PM_HP]=c.bytes[PM_HP+1]=c.bytes[PM_PP]=0;
    assert(party_add(&team,&a) && party_add(&team,&b) && party_add(&team,&c));
    PartyMon *first=party_at(&team,0),*second=party_at(&team,1);
    first->bytes[PM_STATUS]=BS_PARALYSIS;
    first->bytes[PM_UNUSED]=7;
    first->bytes[PM_PP]=0x80;
    first->bytes[PM_HP]=0;
    first->bytes[PM_HP+1]=1;
    Party intact=team;
    assert(!bag_use_team(&bag,BAG_SACRED_ASH,&team)); // a zero-HP egg is not fainted
    assert(!memcmp(&team,&intact,sizeof team) && bag_quantity(&bag,BAG_SACRED_ASH)==2);
    second->bytes[PM_HP]=second->bytes[PM_HP+1]=0;
    second->bytes[PM_STATUS]=BS_BURN;
    second->bytes[PM_PP]=0xc0;
    assert(bag_use_team(&bag,BAG_SACRED_ASH,&team) && bag_quantity(&bag,BAG_SACRED_ASH)==1);
    assert(!bag_use_team(&bag,BAG_SACRED_ASH,&team) && !bag_use_team(&bag,BAG_POTION,&team));
    assert(!memcmp(&team.slot[2],&intact.slot[2],sizeof c));
    for(int i=0;i<2;++i) {
        const PartyMon *m=party_peek(&team,i);
        BattleMon x=read_mon(m);
        assert(x.hp==x.max_hp && !x.status && !m->bytes[PM_UNUSED]);
        assert(x.pp[0]==party_pp_max(m,0) && (m->bytes[PM_PP]>>6)==i+2);
    }

    BattleMon user=read_mon(first),patient=read_mon(second);
    unsigned cost=user.max_hp/5;
    memset(user.move,0,sizeof user.move);
    user.move[0]=BD_TACKLE;
    user.pp[0]=0;
    patient.hp=1;
    party_write(first,&user);
    party_write(second,&patient);
    assert(!care_share_hp(&team,0,1));
    user.move[0]=BD_SOFTBOILED;
    user.hp=cost;
    party_write(first,&user);
    assert(!care_share_hp(&team,0,1));
    user.hp++;
    party_write(first,&user);
    assert(!care_share_hp(&team,0,0) && !care_share_hp(&team,0,2));
    assert(!care_share_hp(&team,UINT_MAX,0) && !care_share_hp(NULL,0,1));
    assert(care_share_hp(&team,0,1));
    assert(read_mon(first).hp==1 && read_mon(second).hp==1+cost && !read_mon(first).pp[0]);
    patient.move[0]=BD_MILK_DRINK;
    patient.hp=patient.max_hp;
    patient.pp[0]=3;
    party_write(second,&patient);
    user.hp=user.max_hp-1;
    party_write(first,&user);
    assert(care_share_hp(&team,1,0) && read_mon(first).hp==user.max_hp);
    assert(read_mon(second).hp==patient.hp-patient.max_hp/5 && read_mon(second).pp[0]==3);
    assert(!care_share_hp(&team,1,0));
    first->bytes[PM_HP]=first->bytes[PM_HP+1]=0;
    assert(!care_share_hp(&team,1,0));
}

static void pp_and_medicine(void) {
    Bag bag;
    bag_init(&bag);
    uint16_t supplies[]={BAG_PP_UP,BAG_PP_MAX,BAG_ELIXIR,BAG_MAX_ELIXIR,BAG_FRESH_WATER,
        BAG_SITRUS_BERRY,BAG_FIGY_BERRY,BAG_FULL_RESTORE,BAG_RAZZ_BERRY,BAG_ENERGY_ROOT};
    for(unsigned i=0;i<sizeof supplies/sizeof *supplies;++i)assert(bag_add(&bag,supplies[i],4));
    PartyMon p=generated(BD_CHANSEY,90);
    BattleMon m=read_mon(&p);
    m.move[0]=BD_FALSE_SWIPE;
    m.move[1]=BD_SKETCH;
    m.pp[0]=5;
    m.pp[1]=1;
    m.hp=1;
    party_write(&p,&m);
    assert(m.max_hp>300 && !bag_use(&bag,BAG_PP_UP,&p,1));
    assert(!bag_use(&bag,BAG_PP_MAX,&p,1) && !bag_use(&bag,BAG_PP_MAX,&p,4));
    assert(bag_use(&bag,BAG_PP_UP,&p,0) && party_pp_max(&p,0)==47 && p.bytes[PM_PP]==(64|12));
    assert(bag_use(&bag,BAG_PP_MAX,&p,0) && party_pp_max(&p,0)==61 && p.bytes[PM_PP]==(192|26));
    assert(!bag_use(&bag,BAG_PP_UP,&p,0) && !bag_use(&bag,BAG_PP_MAX,&p,0));
    p.bytes[PM_PP+2]=64;
    assert(bag_use(&bag,BAG_ELIXIR,&p,-1) && p.bytes[PM_PP]==(192|36));
    assert(bag_use(&bag,BAG_MAX_ELIXIR,&p,-1) && p.bytes[PM_PP]==(192|61));
    assert((p.bytes[PM_PP+2]&63)==party_pp_max(&p,2));
    assert(!bag_use(&bag,BAG_MAX_ELIXIR,&p,-1));
    assert(bag_use(&bag,BAG_FRESH_WATER,&p,-1) && read_mon(&p).hp==31);
    assert(bag_use(&bag,BAG_SITRUS_BERRY,&p,-1) && read_mon(&p).hp==31+m.max_hp/4);
    assert(bag_use(&bag,BAG_FIGY_BERRY,&p,-1) && read_mon(&p).hp==31+m.max_hp/4+m.max_hp/2);
    unsigned happy=p.bytes[PM_HAPPINESS]=80;
    assert(bag_use(&bag,BAG_ENERGY_ROOT,&p,-1) && p.bytes[PM_HAPPINESS]==happy-10);
    p.bytes[PM_STATUS]=BS_BURN;
    p.bytes[PM_UNUSED]=1;
    p.bytes[PM_HP]=0;
    assert(bag_use(&bag,BAG_FULL_RESTORE,&p,-1) && read_mon(&p).hp==m.max_hp);
    assert(!p.bytes[PM_STATUS] && !p.bytes[PM_UNUSED]);
    assert(bag_use(&bag,BAG_RAZZ_BERRY,&p,-1) && p.bytes[PM_HAPPINESS]==90);
    p.bytes[PM_HAPPINESS]=255;
    assert(!bag_use(&bag,BAG_RAZZ_BERRY,&p,-1));
    p.bytes[PM_CAUGHT_BALL]=(BAG_ROCKET_BALL+1)&63;
    p.bytes[PM_HAPPINESS]=0;
    assert(party_ball(&p)==BAG_ROCKET_BALL);
    assert(!bag_can_use(&bag,BAG_RAZZ_BERRY,&p,-1) && !bag_use(&bag,BAG_RAZZ_BERRY,&p,-1));
    assert(bag_quantity(&bag,BAG_RAZZ_BERRY)==3);
}

// Check the selected-row transaction for every usable party item. The preview,
// out-of-stock and egg paths must not change either original, even for actions
// which rewrite stats, clear status, or begin a multi-level gain.
static uint16_t exercised[116];
static int tested;
static void check_party_item(uint16_t id,PartyMon *p,bool allowed) {
    int pocket=bag_item(id)->pocket,slot=bag_pp_target(id)?0:-1;
    PartyMon saved=*p;
    Bag bag;
    bag_init(&bag);
    assert(!bag_can_use(&bag,id,p,slot));
    assert(!bag_use_selected(&bag,id,p,slot,1,100,1));
    assert(!memcmp(p,&saved,sizeof saved));
    assert(bag_add(&bag,id,101));
    Bag before=bag;
    PartyMon egg=*p;
    egg.bytes[PM_FORM]|=PARTY_EGG;
    PartyMon original=egg;
    assert(!bag_can_use(&bag,id,&egg,slot));
    assert(!bag_use_selected(&bag,id,&egg,slot,1,100,1));
    assert(!memcmp(&egg,&original,sizeof egg));
    assert(bag_can_use(&bag,id,p,slot)==allowed);
    assert(!memcmp(&bag,&before,sizeof bag) && !memcmp(p,&saved,sizeof saved));
    assert(bag_use_selected(&bag,id,p,slot,1,100,1)==(unsigned)allowed);
    if(!allowed) {
        assert(!memcmp(&bag,&before,sizeof bag) && !memcmp(p,&saved,sizeof saved));
        return;
    }
    assert(bag_remove_stack(&before,pocket,1,1));
    assert(!memcmp(&bag,&before,sizeof bag));
    for(int i=0;i<tested;i++)if(exercised[i]==id)return;
    assert(tested<116);
    exercised[tested++]=id;
}

static void healing_tables(void) {
    // data/items/heal_hp.asm plus ItemRestoreHP's fractional overrides.
    static const struct { uint16_t id; int hp; } healing[]={
        {BAG_FRESH_WATER,30},{BAG_SODA_POP,50},{BAG_LEMONADE,70},
        {BAG_HYPER_POTION,120},{BAG_SUPER_POTION,60},{BAG_POTION,20},
        {BAG_MAX_POTION,999},{BAG_FULL_RESTORE,999},{BAG_MOOMOO_MILK,100},
        {BAG_ORAN_BERRY,10},{BAG_SITRUS_BERRY,-4},{BAG_FIGY_BERRY,-2},
        {BAG_WIKI_BERRY,-2},{BAG_MAGO_BERRY,-2},{BAG_AGUAV_BERRY,-2},
        {BAG_IAPAPA_BERRY,-2},{BAG_ENERGYPOWDER,60},{BAG_ENERGY_ROOT,120},
        {BAG_RAGECANDYBAR,20},{BAG_BERRY_JUICE,20}
    };
    PartyMon healthy=generated(BD_CHANSEY,90);
    int max=read_mon(&healthy).max_hp;
    for(unsigned i=0;i<sizeof healing/sizeof *healing;i++) {
        unsigned id=healing[i].id;
        int n=healing[i].hp;
        if(n<0)n=max/-n;
        PartyMon p=healthy;
        check_party_item(id,&p,false);
        p.bytes[PM_HP]=p.bytes[PM_HP+1]=0;
        check_party_item(id,&p,false);
        p.bytes[PM_HP+1]=1;
        check_party_item(id,&p,true);
        assert(read_mon(&p).hp==(1+n>max?max:1+n));
    }

    // data/items/heal_status.asm. Sweep all ailments and a healthy target.
    enum { PSN=BS_POISON|BS_TOXIC };
    static const struct { uint16_t id; int mask; } cures[]={
        {BAG_ANTIDOTE,PSN},{BAG_BURN_HEAL,BS_BURN},{BAG_ICE_HEAL,BS_FREEZE},
        {BAG_AWAKENING,BS_SLEEP},{BAG_PARLYZ_HEAL,BS_PARALYSIS},
        {BAG_FULL_HEAL,255},{BAG_FULL_RESTORE,255},{BAG_HEAL_POWDER,255},
        {BAG_PECHA_BERRY,PSN},{BAG_CHERI_BERRY,BS_PARALYSIS},
        {BAG_ASPEAR_BERRY,BS_FREEZE},{BAG_RAWST_BERRY,BS_BURN},
        {BAG_CHESTO_BERRY,BS_SLEEP},{BAG_LUM_BERRY,255},
        {BAG_PUMKIN_BERRY,BS_FREEZE},{BAG_YAGO_BERRY,BS_BURN},
        {BAG_DRASH_BERRY,PSN},{BAG_PEWTER_ARARE,255},{BAG_SEVENTH_HEAVEN,255}
    };
    static const uint8_t status[]={0,1,6,BS_POISON,BS_TOXIC,BS_BURN,BS_FREEZE,BS_PARALYSIS};
    for(unsigned i=0;i<sizeof cures/sizeof *cures;i++) {
        for(unsigned j=0;j<sizeof status;j++) {
            PartyMon p=healthy;
            p.bytes[PM_STATUS]=status[j];
            bool valid=(status[j]&cures[i].mask)!=0;
            check_party_item(cures[i].id,&p,valid);
            assert(p.bytes[PM_STATUS]==(valid?0:status[j]));
        }
    }
    const uint16_t revive[]={BAG_REVIVE,BAG_MAX_REVIVE,BAG_REVIVAL_HERB};
    for(int i=0;i<3;i++) {
        PartyMon p=healthy;
        check_party_item(revive[i],&p,false);
        p.bytes[PM_HP]=p.bytes[PM_HP+1]=0;
        check_party_item(revive[i],&p,true);
        assert(read_mon(&p).hp==(i?max:max/2));
    }
    PartyMon shedinja=generated(BD_SHEDINJA,25);
    shedinja.bytes[PM_HP+1]=0;
    check_party_item(BAG_REVIVE,&shedinja,true);
    assert(read_mon(&shedinja).hp==1);
}

static void pp_tables(void) {
    // RestorePP, plus the documented PP Max correction.
    const uint16_t pp[]={BAG_LEPPA_BERRY,BAG_HOPO_BERRY,BAG_ETHER,BAG_MAX_ETHER,
                         BAG_ELIXIR,BAG_MAX_ELIXIR,BAG_PP_UP,BAG_PP_MAX};
    for(int i=0;i<8;i++) {
        PartyMon p=generated(BD_EEVEE,25);
        BattleMon view=read_mon(&p);
        view.move[0]=BD_FALSE_SWIPE;
        view.move[1]=BD_TACKLE;
        view.pp[0]=view.pp[1]=0;
        party_write(&p,&view);
        bool all=pp[i]==BAG_ELIXIR || pp[i]==BAG_MAX_ELIXIR;
        bool max=pp[i]==BAG_MAX_ETHER || pp[i]==BAG_MAX_ELIXIR;
        assert(bag_pp_target(pp[i])==!all);
        check_party_item(pp[i],&p,true);
        if(pp[i]==BAG_PP_UP)assert(p.bytes[PM_PP]==(64|7));
        else if(pp[i]==BAG_PP_MAX)assert(p.bytes[PM_PP]==(192|21));
        else assert(p.bytes[PM_PP]==(max?40:10));
        assert(p.bytes[PM_PP+1]==(all?(max?party_pp_max(&p,1):10):0));
    }
}

static void enhancements(void) {
    // MintEffect.get_nature, sorted by the packed nature number.
    static const uint16_t mint[]={
        BAG_HARDY_MINT,BAG_LONELY_MINT,BAG_BRAVE_MINT,BAG_ADAMANT_MINT,BAG_NAUGHTY_MINT,
        BAG_BOLD_MINT,BAG_DOCILE_MINT,BAG_RELAXED_MINT,BAG_IMPISH_MINT,BAG_LAX_MINT,
        BAG_TIMID_MINT,BAG_HASTY_MINT,BAG_SERIOUS_MINT,BAG_JOLLY_MINT,BAG_NAIVE_MINT,
        BAG_MODEST_MINT,BAG_MILD_MINT,BAG_QUIET_MINT,BAG_BASHFUL_MINT,BAG_RASH_MINT,
        BAG_CALM_MINT,BAG_GENTLE_MINT,BAG_SASSY_MINT,BAG_CAREFUL_MINT,BAG_QUIRKY_MINT
    };
    PartyMon p=generated(BD_BULBASAUR,25);
    p.bytes[PM_PERSONALITY]=PARTY_SHINY|0x20;
    for(int i=0;i<25;i++) {
        check_party_item(mint[i],&p,true);
        assert(p.bytes[PM_PERSONALITY]==(PARTY_SHINY|0x20|i));
    }
    p.bytes[PM_PERSONALITY]=PARTY_SHINY|0x60|3;
    check_party_item(BAG_ABILITY_UP,&p,true);
    assert(p.bytes[PM_PERSONALITY]==(PARTY_SHINY|3));
    check_party_item(BAG_ABILITY_PLUS,&p,true);
    assert(p.bytes[PM_PERSONALITY]==(PARTY_SHINY|0x40|3));
    check_party_item(BAG_ABILITY_UP,&p,false);
    check_party_item(BAG_ABILITY_PLUS,&p,false);
    p.bytes[PM_FORM]=PARTY_FEMALE;
    check_party_item(BAG_PINKAN_BERRY,&p,true);
    assert(p.bytes[PM_FORM]==(PARTY_FEMALE|PARTY_PINK));
    check_party_item(BAG_PINK_CURE,&p,true);
    assert(p.bytes[PM_FORM]==PARTY_FEMALE);

    for(unsigned id=BAG_RAZZ_BERRY;id<=BAG_BELUE_BERRY;id++) {
        p.bytes[PM_HAPPINESS]=70;
        check_party_item(id,&p,true);
        assert(p.bytes[PM_HAPPINESS]==(id<=BAG_PINAP_BERRY?90:80));
        p.bytes[PM_HAPPINESS]=255;
        check_party_item(id,&p,false);
    }
    const unsigned xp[]={100,800,3000,10000,30000};
    for(int i=0;i<5;i++) {
        p=generated(BD_BULBASAUR,25);
        check_party_item(BAG_EXP_CANDY_XS+i,&p,true);
        assert(read_mon(&p).exp==bd_xp(BD_BULBASAUR,25)+xp[i]);
    }
    p=generated(BD_BULBASAUR,25);
    check_party_item(BAG_RARE_CANDY,&p,true);
    assert(read_mon(&p).exp==bd_xp(BD_BULBASAUR,26));
}

static void selected_stacks(void) {
    Bag bag;
    bag_init(&bag);
    assert(bag_add(&bag,BAG_RARE_CANDY,102) && bag_add(&bag,BAG_POTION,7));
    PartyMon p=generated(BD_EEVEE,25);
    Bag before=bag;
    PartyMon saved=p;
    assert(!bag_remove_selected(&bag,BAG_RARE_CANDY,1,4));
    assert(!bag_use_selected(&bag,BAG_RARE_CANDY,&p,-1,4,100,1));
    assert(!bag_use_selected(&bag,BAG_RARE_CANDY,&p,-1,3,25,1));
    assert(!bag_use_selected(&bag,BAG_POTION,&p,-1,2,100,2));
    assert(!memcmp(&bag,&before,sizeof bag) && !memcmp(&p,&saved,sizeof p));
    // RemoveItemFromPocket stops on the first ID match when the row moved.
    assert(bag_move(&bag,BAG_MEDICINE,1,0));
    before=bag;
    assert(!bag_remove_selected(&bag,BAG_RARE_CANDY,2,4));
    assert(!bag_remove_selected(&bag,BAG_RARE_CANDY,INT_MAX,4));
    assert(!memcmp(&bag,&before,sizeof bag));
    assert(bag_remove_selected(&bag,BAG_RARE_CANDY,2,1));
    assert(bag_remove_selected(&bag,BAG_RARE_CANDY,-1,1));
    assert(bag_stack(&bag,BAG_MEDICINE,0)==1 && bag_stack(&bag,BAG_MEDICINE,1)==99);
    assert(bag_stack(&bag,BAG_MEDICINE,2)==7 && bag_id(&bag,BAG_MEDICINE,2)==BAG_POTION);
}

static void stat_changes(void) {
    const uint16_t vitamins[]={BAG_HP_UP,BAG_PROTEIN,BAG_IRON,BAG_CARBOS,BAG_CALCIUM,BAG_ZINC};
    const uint16_t reduce[]={BAG_POMEG_BERRY,BAG_KELPSY_BERRY,BAG_QUALOT_BERRY,
                             BAG_TAMATO_BERRY,BAG_HONDEW_BERRY,BAG_GREPA_BERRY};
    const uint16_t reset[]={BAG_RAOK_BERRY,BAG_GARIC_BERRY,BAG_POTOTO_BERRY,
                            BAG_ZUKIHO_BERRY,BAG_NUTPEA_BERRY,BAG_STRIB_BERRY};
    Bag bag;
    bag_init(&bag);
    for(int k=0;k<6;k++) {
        PartyMon p=generated(BD_BULBASAUR,100);
        check_party_item(vitamins[k],&p,true);
        check_party_item(reduce[k],&p,true);
        assert(!read_mon(&p).ev[k]);
        p.bytes[PM_EVS+k]=12;
        check_party_item(reset[k],&p,true);
        assert(!read_mon(&p).ev[k]);
        p=generated(BD_BULBASAUR,100);
        BattleMon base=read_mon(&p);
        assert(bag_add(&bag,vitamins[k],5) && bag_add(&bag,reduce[k],2) && bag_add(&bag,reset[k],2));
        assert(!bag_use(&bag,reduce[k],&p,-1) && !bag_use(&bag,reset[k],&p,-1));
        assert(bag_use(&bag,vitamins[k],&p,-1));
        BattleMon m=read_mon(&p);
        assert(m.ev[k]==10 && p.bytes[PM_HAPPINESS]==75 && m.hp==base.hp);
        if(!k)assert(m.max_hp==base.max_hp+2);
        assert(bag_use(&bag,reduce[k],&p,-1));
        assert(!read_mon(&p).ev[k] && p.bytes[PM_HAPPINESS]==85);
        p.bytes[PM_EVS+k]=250;
        assert(bag_use(&bag,vitamins[k],&p,-1) && read_mon(&p).ev[k]==252);
        assert(!bag_use(&bag,vitamins[k],&p,-1));
        m=read_mon(&p);
        // Reset neither heals nor revives, and clamps HP when needed.
        m.hp=k?0:m.max_hp-3;
        party_write(&p,&m);
        assert(bag_use(&bag,reset[k],&p,-1) && !read_mon(&p).ev[k]);
        assert(read_mon(&p).hp==(k?0:base.max_hp) && p.bytes[PM_HAPPINESS]==90);
        p.bytes[PM_EVS+(k+1)%6]=252;
        p.bytes[PM_EVS+(k+2)%6]=252;
        p.bytes[PM_EVS+(k+3)%6]=5;
        assert(bag_use(&bag,vitamins[k],&p,-1) && read_mon(&p).ev[k]==1);
        assert(!bag_use(&bag,vitamins[k],&p,-1));
        p=generated(BD_SHEDINJA,45);
        assert(!bag_use(&bag,vitamins[k],&p,-1)); // VitaminEffect rejects base HP=1
    }
    assert(bag_add(&bag,BAG_BRAVE_MINT,1) && bag_add(&bag,BAG_PINKAN_BERRY,2));
    assert(bag_add(&bag,BAG_PINK_CURE,2) && bag_add(&bag,BAG_ABILITY_PLUS,3));
    assert(bag_add(&bag,BAG_ABILITY_UP,2));
    PartyMon m=generated(BD_BULBASAUR,42);
    m.bytes[PM_PERSONALITY]=PARTY_SHINY;
    m.bytes[PM_FORM]=PARTY_FEMALE|17;
    assert(bag_use(&bag,BAG_ABILITY_UP,&m,-1) && m.bytes[PM_PERSONALITY]==0xa0);
    assert(bag_use(&bag,BAG_ABILITY_PLUS,&m,-1) && m.bytes[PM_PERSONALITY]==0xc0);
    assert(read_mon(&m).ability==BD_CHLOROPHYLL && !bag_use(&bag,BAG_ABILITY_PLUS,&m,-1));
    assert(!bag_use(&bag,BAG_ABILITY_UP,&m,-1));
    assert(bag_use(&bag,BAG_BRAVE_MINT,&m,-1) && m.bytes[PM_PERSONALITY]==0xc2);
    assert(bag_use(&bag,BAG_PINKAN_BERRY,&m,-1) && m.bytes[PM_FORM]==(PARTY_FEMALE|17|PARTY_PINK));
    assert(!bag_use(&bag,BAG_PINKAN_BERRY,&m,-1) && bag_use(&bag,BAG_PINK_CURE,&m,-1));
    assert(m.bytes[PM_FORM]==(PARTY_FEMALE|17) && !bag_use(&bag,BAG_PINK_CURE,&m,-1));
    m=generated(BD_ROTOM,18);
    assert(!bag_use(&bag,BAG_ABILITY_PLUS,&m,-1) && bag_quantity(&bag,BAG_ABILITY_PLUS)==2);
}

static void bottle_caps(void) {
    // engine/events/bottle_cap_training.asm, .Masks. The two unused bits
    // survive changes to both of the split HP and Speed IV fields.
    const uint8_t masks[7][4]={{127,255,127,255},{0,0,96,224},{31,0,0,0},{0,31,0,0},
                                {0,0,31,0},{0,0,0,31},{96,224,0,0}};
    Bag bag;
    bag_init(&bag);
    for(unsigned choice=0;choice<7;choice++) {
        unsigned item=choice?BAG_SILVER_CAP:BAG_GOLD_CAP;
        PartyMon m=generated(BD_SQUIRTLE,100);
        BattleMon b=read_mon(&m);
        memset(b.iv,0,sizeof b.iv);
        battle_recalc(&b);
        b.hp=b.max_hp-5;
        party_write(&m,&b);
        m.bytes[PM_IVS]=128;
        m.bytes[PM_IVS+2]=128;
        PartyMon before=m;
        assert(bag_train(&bag,&m,choice)==BAG_TRAIN_MISSING && !memcmp(&m,&before,sizeof m));
        assert(bag_add(&bag,item,1));
        assert(bag_train(&bag,&m,choice)==BAG_TRAINED && !bag_quantity(&bag,item));
        for(int k=0;k<4;k++)assert(m.bytes[PM_IVS+k]==(before.bytes[PM_IVS+k]|masks[choice][k]));
        assert(read_mon(&m).hp==b.hp);
        if(choice<2)assert(read_mon(&m).max_hp==b.max_hp+31);
        assert(bag_train(&bag,&m,choice)==BAG_TRAIN_MAX);
        assert(bag_train(&bag,&m,UINT_MAX)==BAG_TRAIN_INVALID);
        m.bytes[PM_FORM]|=PARTY_EGG;
        assert(bag_train(&bag,&m,0)==BAG_TRAIN_INVALID);
    }
    assert(bag_train(&bag,NULL,1)==BAG_TRAIN_INVALID);
}

static void machine_labels(void) {
    Bag bag;
    bag_init(&bag);
    for(int i=0;i<BAG_TM_SIZE;i++) {
        uint16_t id=BD_FIRST_TMHM_ITEM+i;
        assert(bag_add(&bag,id,1));
        const char *label=bag_display_name(id);
        assert(strlen(label)>5 && !strcmp(label+5,bd_move(bd_tm_move(id))->name));
        assert(!strstr(bag_item(id)->description,"- "));
    }
    const Bag original=bag;
    unsigned total=0;
    for(int species=1;species<=BD_NUM_POKEMON;species++) {
        PartyMon m=generated(species,38);
        for(int i=0;i<BAG_TM_SIZE;i++) {
            uint16_t id=BD_FIRST_TMHM_ITEM+i,move=bd_tm_move(id);
            LessonStatus label=bag_lesson(&bag,id,&m);
            bool known=false;
            int slot=-1;
            for(int j=0;j<BD_MOVE_SLOTS;j++) {
                uint16_t old=party_move_id(&m,j);
                if(old==move)known=true;
                if(!bd_hm_move(old))slot=j;
            }
            if(known)assert(label==LESSON_KNOWN);
            PartyMon copy=m;
            bool learned=bag_use(&bag,id,&copy,slot);
            assert(learned==(label==LESSON_OPEN || label==LESSON_REPLACE));
            assert(learned==bag_can_teach(&bag,id,&m));
            if(learned)assert(bag_lesson(&bag,id,&copy)==LESSON_KNOWN);
            else assert(!memcmp(&m,&copy,sizeof(m)));
            ++total;
        }
    }
    assert(!memcmp(&original,&bag,sizeof(bag)));
    printf("Checked %u machine labels against actual teaching, all discs retained.\n",total);
}
static void teaching(void) {
    machine_labels();
    Bag bag;
    bag_init(&bag);
    const unsigned compatible[]={135,173,187,43,43,43,0,0,0,13,0,0,0,0,0,59,126};
    assert(sizeof compatible/sizeof *compatible==BD_TUTOR_COUNT && !bd_tutor_move(BD_TUTOR_COUNT));
    assert(bd_tutor_move(0)==BD_FLAMETHROWER && bd_tutor_move(1)==BD_THUNDERBOLT);
    assert(bd_tutor_move(2)==BD_ICE_BEAM && bd_tutor_move(3)==BD_HIDDEN_POWER);
    for(unsigned i=0;i<BD_TUTOR_COUNT;++i) {
        uint16_t move=bd_tutor_move(i);
        unsigned count=0;
        for(unsigned id=1;id<=BD_NUM_POKEMON;++id) {
            PartyMon p=generated(id,7);
            BattleMon b=read_mon(&p);
            memset(b.move,0,sizeof b.move);
            memset(b.pp,0,sizeof b.pp);
            party_write(&p,&b);
            p.bytes[PM_HAPPINESS]=60;
            bool allowed=bd_can_learn_tm(id,move);
            assert(bag_can_tutor(&p,move)==allowed && bag_tutor(&p,move,-1)==allowed);
            if(!allowed)continue;
            ++count;
            assert(p.bytes[PM_HAPPINESS]==61 && read_mon(&p).move[0]==move);
            assert(read_mon(&p).pp[0]==bd_move(move)->pp && !bag_tutor(&p,move,1));
        }
        assert(count==compatible[i]);
    }
    unsigned hms=0;
    for(uint16_t i=1;i<=BD_NUM_ATTACKS;++i)hms+=bd_hm_move(i);
    assert(hms==BD_NUM_HMS && !bd_hm_move(0) && !bd_hm_move(UINT16_MAX));
    for(int i=0;i<BD_NUM_HMS;++i)assert(bd_hm_move(bd_tm_move(BAG_HM_CUT+i)));
    assert(bag_add(&bag,BAG_TM_FALSE_SWIPE,1));
    PartyMon p=generated(BD_CHARIZARD,12);
    BattleMon m=read_mon(&p);
    m.move[0]=BD_CUT;m.move[1]=BD_FLY;m.move[2]=BD_STRENGTH;m.move[3]=BD_ROCK_SMASH;
    party_write(&p,&m);
    assert(bag_lesson(&bag,BAG_TM_FALSE_SWIPE,&p)==LESSON_LOCKED);
    assert(!bag_can_tutor(&p,BD_FLAMETHROWER) && !bag_can_teach(&bag,BAG_TM_FALSE_SWIPE,&p));
    m.move[3]=BD_GROWL;
    party_write(&p,&m);
    p.bytes[PM_PP+3]=0xc2;
    PartyMon before=p;
    assert(!bag_tutor(&p,BD_FALSE_SWIPE,3) && !bag_tutor(&p,BD_FLAMETHROWER,0));
    assert(!bag_tutor(&p,BD_FLAMETHROWER,-1) && !bag_use(&bag,BAG_TM_FALSE_SWIPE,&p,1));
    assert(!memcmp(&before,&p,sizeof p) && bag_can_tutor(&p,BD_FLAMETHROWER));
    assert(bag_tutor(&p,BD_FLAMETHROWER,3) && p.bytes[PM_PP+3]==bd_move(BD_FLAMETHROWER)->pp);
    assert(bag_use(&bag,BAG_TM_FALSE_SWIPE,&p,3) && bag_quantity(&bag,BAG_TM_FALSE_SWIPE)==1);
    p.bytes[PM_FORM]|=PARTY_EGG;
    assert(!bag_tutor(&p,BD_FLAMETHROWER,3) && !bag_can_tutor(&p,BD_FLAMETHROWER));
}

static void field_actions(void) {
    // data/mon_menu.asm in IslandWalker, excluding Cancel.
    static const uint16_t moves[]={BD_CUT,BD_FLY,BD_SURF,BD_DIVE,BD_STRENGTH,BD_FLASH,
        BD_WATERFALL,BD_WHIRLPOOL,BD_DIG,BD_TELEPORT,BD_SOFTBOILED,BD_HEADBUTT,
        BD_ROCK_SMASH,BD_MILK_DRINK,BD_SWEET_SCENT,BD_DEFOG,BD_ROCK_CLIMB};
    static const uint16_t machines[]={BAG_HM_CUT,BAG_HM_FLY,BAG_HM_SURF,BAG_HM_DIVE,
        BAG_HM_STRENGTH,BAG_TM_FLASH,BAG_HM_WATERFALL,BAG_HM_WHIRLPOOL,BAG_TM_DIG,
        0,0,0,BAG_HM_ROCK_SMASH,0,0,0,BAG_HM_ROCK_CLIMB};
    uint16_t out[BAG_FIELD_MOVES];
    Bag all,none;
    bag_init(&all);bag_init(&none);
    assert(sizeof(moves)/sizeof(*moves)==BAG_FIELD_MOVES && sizeof(machines)==sizeof(moves));
    for(int k=0;k<BAG_FIELD_MOVES;k++) {
        unsigned id=machines[k];
        assert(bag_field_disc(moves[k])==id);
        if(id)assert(bd_tm_move(id)==moves[k] && bag_add(&all,id,1));
    }
    assert(!bag_field_moves(&all,NULL,true,out) && !bag_field_disc(0));
    for(int i=1;i<=BD_NUM_POKEMON;i++) {
        PartyMon p=generated(i,10);
        BattleMon m=read_mon(&p);
        memset(m.move,0,sizeof m.move);
        party_write(&p,&m);
        assert(!bag_field_moves(&none,&p,true,out));
        int n=bag_field_moves(&all,&p,true,out),count=0;
        assert(bag_field_moves(&all,&p,true,NULL)==(n>0));
        for(int k=0;k<BAG_FIELD_MOVES;k++) {
            bool ok=machines[k] && bd_can_learn_tm(i,moves[k]);
            if(moves[k]==BD_FLY && (i==BD_PIKACHU || i==BD_PIKACHU_PARTNER || i==BD_EEVEE_PARTNER))ok=true;
            if(moves[k]==BD_SURF && i==BD_GHOLDENGO)ok=true;
            if(ok)assert(count<n && out[count++]==moves[k]);
        }
        assert(count==n);
        p.bytes[PM_FORM]|=PARTY_EGG;
        assert(!bag_field_moves(&all,&p,true,out));
    }
    PartyMon p=generated(BD_MEW,40);
    BattleMon m=read_mon(&p);
    for(int k=0;k<BAG_FIELD_MOVES;k++) {
        m.move[0]=m.move[1]=moves[k];
        m.move[2]=BD_MILK_DRINK;
        m.move[3]=BD_SOFTBOILED;
        party_write(&p,&m);
        bool heal=moves[k]==BD_MILK_DRINK || moves[k]==BD_SOFTBOILED;
        bool blocked=bd_hm_move(moves[k]) && moves[k]!=BD_ROCK_SMASH;
        int n=bag_field_moves(&none,&p,true,out);
        assert(n==(blocked || heal?1:2) && out[0]==(blocked?BD_MILK_DRINK:moves[k]));
        assert(bag_field_moves(&none,&p,false,out)==(!blocked && !heal));
        n=bag_field_moves(&all,&p,true,out);
        assert(n>0 && n<=BAG_FIELD_MOVES && out[0]==moves[k]);
        for(int i=0;i<n;i++)for(int j=0;j<i;j++)assert(out[i]!=out[j]);
    }
}

static void field_machine(void) {
    Bag bag;
    bag_init(&bag);
    Party team;
    party_init(&team);
    PartyMon m=generated(BD_SQUIRTLE,7);
    assert(party_add(&team,&m));
    assert(bag_field_user(&bag,&team,BD_SURF)<0);
    assert(bag_add(&bag,BAG_HM_SURF,1) && bag_field_user(&bag,&team,BD_SURF)==0);
    PartyMon taught=m;
    assert(bag_use(&bag,BAG_HM_SURF,&taught,0) && bag_quantity(&bag,BAG_HM_SURF)==1);
    assert(taught.bytes[PM_HAPPINESS]==m.bytes[PM_HAPPINESS]); // HM skips the TM happiness bonus
    assert(bag_field_user(&bag,&team,BD_DIG)<0);
    BattleMon b=read_mon(&m);
    b.move[0]=BD_SURF;
    b.move[1]=BD_DIG;
    b.pp[0]=b.pp[1]=b.hp=0;
    party_write(&m,&b);
    assert(party_add(&team,&m));
    assert(bag_field_user(&bag,&team,BD_SURF)==1 && bag_field_user(&bag,&team,BD_DIG)==1);
    assert(bag_remove(&bag,BAG_HM_SURF,1) && bag_field_user(&bag,&team,BD_SURF)<0);
    team.slot[1].bytes[PM_FORM]|=PARTY_EGG;
    assert(bag_field_user(&bag,&team,BD_DIG)<0);
    assert(bag_add(&bag,BAG_TM_DIG,1) && bag_field_user(&bag,&team,BD_DIG)==0);
    assert(bag_field_user(&bag,&team,0)<0 && bag_field_user(&bag,NULL,BD_DIG)<0);
}

static void actions(void) {
    Bag bag;
    PartyMon p;
    bag_init(&bag);
    assert(party_generate(&p,BD_CHARMANDER,17,17));
    party_set_item(&p,0);
    for (int i=0;i<N;i++) assert(bag_add(&bag,ids[i],1));
    assert(!bag_use(&bag,BAG_POTION,&p,-1));
    assert(!bag_use(&bag,BAG_REVIVE,&p,-1));
    p.bytes[PM_HP+1]=0;
    int max=read_mon(&p).max_hp;
    assert(!bag_use(&bag,BAG_FRESH_WATER,&p,0));
    assert(bag_use(&bag,BAG_REVIVE,&p,0) && read_mon(&p).hp==max/2);
    p.bytes[PM_HP+1]=1;
    assert(bag_use(&bag,BAG_POTION,&p,-1) && read_mon(&p).hp==21);
    assert(!bag_use(&bag,BAG_POTION,&p,-1));
    assert(bag_use(&bag,BAG_FRESH_WATER,&p,0) && read_mon(&p).hp==max);
    p.bytes[PM_HP+1]=1;
    assert(bag_use(&bag,BAG_ORAN_BERRY,&p,1) && read_mon(&p).hp==11);
    assert(bag_use(&bag,BAG_SITRUS_BERRY,&p,1) && read_mon(&p).hp==11+max/4);
    assert(!bag_use(&bag,BAG_PECHA_BERRY,&p,1));
    p.bytes[PM_STATUS]=BS_POISON|BS_TOXIC;
    assert(bag_use(&bag,BAG_DRASH_BERRY,&p,0) && !p.bytes[PM_STATUS]);
    assert(!bag_use(&bag,BAG_ETHER,&p,-1) && !bag_use(&bag,BAG_ETHER,&p,4));
    p.bytes[PM_PP]=0xc1;
    assert(bag_use(&bag,BAG_ETHER,&p,0) && p.bytes[PM_PP]==0xcb);
    assert(!bag_give(&bag,BAG_TOWN_MAP,&p) && !bag_give(&bag,BAG_TM_FALSE_SWIPE,&p));
    assert(bag_give(&bag,BAG_MICLE_BERRY,&p) && read_mon(&p).item==BAG_MICLE_BERRY);
    assert(bag_give(&bag,BAG_PECHA_BERRY,&p) && bag_quantity(&bag,BAG_MICLE_BERRY)==1);
    assert(bag_take(&bag,&p) && !read_mon(&p).item && !bag_take(&bag,&p));
    p.bytes[PM_FORM]|=PARTY_EGG;
    assert(!bag_give(&bag,BAG_PECHA_BERRY,&p) && !bag_can_teach(&bag,BAG_TM_FALSE_SWIPE,&p));
    p.bytes[PM_FORM]&=~PARTY_EGG;
    // Only replace on explicit choice. Replacing a move resets its PP Ups.
    assert(bag_can_teach(&bag,BAG_TM_FALSE_SWIPE,&p));
    assert(!bag_use(&bag,BAG_TM_FALSE_SWIPE,&p,-1));
    assert(bag_use(&bag,BAG_TM_FALSE_SWIPE,&p,0));
    assert(read_mon(&p).move[0]==BD_FALSE_SWIPE && p.bytes[PM_PP]==40);
    assert(p.bytes[PM_HAPPINESS]==71 && !bag_can_teach(&bag,BAG_TM_FALSE_SWIPE,&p));
    assert(!bag_use(&bag,BAG_TM_FALSE_SWIPE,&p,1) && bag_quantity(&bag,BAG_TM_FALSE_SWIPE)==1);
    assert(party_generate(&p,BD_EEVEE_PARTNER,5,123));
    assert(!bag_can_teach(&bag,BAG_TM_FALSE_SWIPE,&p));
    assert(party_generate(&p,BD_BULBASAUR,5,123));
    assert(bag_use(&bag,BAG_TM_FALSE_SWIPE,&p,-1));
    assert(read_mon(&p).move[2]==BD_FALSE_SWIPE);

    // Reject a swap with no space for the former item, preserving every byte.
    bag_init(&bag);
    party_set_item(&p,0xabcd);
    assert(bag_add(&bag,0x91ef,80*99) && bag_add(&bag,BAG_POTION,1));
    Bag saved=bag;
    PartyMon before=p;
    assert(!bag_give(&bag,BAG_POTION,&p) && !bag_take(&bag,&p));
    assert(!memcmp(&p,&before,sizeof(p)) && !memcmp(&bag,&saved,sizeof(bag)));
    assert(bag_remove(&bag,0x91ef,99) && bag_give(&bag,BAG_POTION,&p));
    assert(bag_quantity(&bag,0xabcd)==1 && read_mon(&p).item==BAG_POTION);
    bag_init(&bag);
    party_set_item(&p,BAG_REVIVE);
    assert(bag_add(&bag,BAG_POTION,79*99+1));
    // Remove the last one-copy stack at the front of a full pocket.
    bag.data[0x48a+2]=1;
    bag.data[0x48a+160]=99;
    assert(bag_give(&bag,BAG_POTION,&p) && read_mon(&p).item==BAG_POTION);
    assert(bag_quantity(&bag,BAG_REVIVE)==1 && bag_quantity(&bag,BAG_POTION)==79*99);
}

static void icons(void) {
    static uint16_t fb[320*240],reference[320*240];
    assert(!bag_icon(0,fb,0,0,1) && !bag_icon(0xa123,fb,0,0,1));
    assert(!bag_icon(BAG_POTION,NULL,0,0,1) && !bag_icon(BAG_POTION,fb,0,0,3));
    assert(!bag_icon(BAG_POTION,fb,INT_MAX,INT_MIN,2));
    assert(!bag_pocket_icon(-1,fb,0,0,1) && !bag_pocket_icon(BAG_PC,fb,0,0,1));
    assert(!bag_pocket_icon(BAG_ITEMS,fb,INT_MIN,INT_MAX,2));
    for (int pocket=0;pocket<BAG_POCKETS;pocket++) {
        memset(fb,0,sizeof(fb));
        memset(reference,0,sizeof(reference));
        assert(bag_pocket_icon(pocket,reference,0,0,1));
        assert(bag_pocket_icon_color(pocket,fb,1,1,2,0xf801));
        int visible=0;
        for (int y=0;y<16;y++) for (int x=0;x<16;x++) {
            uint16_t pixel=reference[y/2*320+x/2];
            assert(pixel==0 || pixel==0xffff);
            assert(fb[(y+1)*320+x+1]==(pixel?0xf801:0));
            visible+=pixel!=0;
        }
        assert(visible>0 && visible<256 && !fb[0]);
        assert(bag_pocket_icon(pocket,fb,-5,-3,1));
        assert(bag_pocket_icon(pocket,fb,314,233,2));
    }
    FILE *notes=fopen("filesystem/bag.notes","rb");
    assert(notes && bag_num_items()==633 && !bag_at(633));
    unsigned prior=0;
    for(unsigned i=0;i<bag_num_items();i++) {
        const BagItem *item=bag_at(i);
        uint16_t id=item->id;
        assert(bag_item(id)==item && id>prior);
        prior=id;
        char row[112];
        assert(fread(row,1,sizeof(row),notes)==sizeof(row) && !row[111]);
        assert(row[0] && !strcmp(row,bag_description(id)) && *bag_display_name(id));
        Bag one;
        bag_init(&one);
        assert(bag_add(&one,id,1) && bag_quantity(&one,id)==1);
        assert(bag_remove(&one,id,1) && !bag_quantity(&one,id));
        memset(fb,0,sizeof(fb));
        assert(bag_icon(id,fb,0,0,1));
        int visible=0;
        for (int j=0;j<320*240;j++) if (fb[j]) {
            assert(j/320<24 && j%320<24 && (fb[j]&1));
            visible++;
        }
        assert(visible>40 && visible<24*24 && !fb[0]);
        if (id==BAG_POKE_BALL) assert(visible==256);
        memcpy(reference,fb,sizeof(fb));
        memset(fb,0,sizeof(fb));
        assert(bag_icon(id,fb,1,1,2));
        for (int y=0;y<48;y++) for (int x=0;x<48;x++)
            assert(fb[(y+1)*320+x+1]==reference[(y/2)*320+x/2]);
        assert(bag_icon(id,fb,-23,-23,2));
        assert(bag_icon(id,fb,315,235,1));
    }
    assert(fgetc(notes)==EOF);
    fclose(notes);
}

static void transfers(void) {
    Bag bag,old;
    bag_init(&bag);
    assert(!bag_pc_add(&bag,0,1) && !bag_pc_add(&bag,0xffff,1));
    assert(!bag_pc_add(&bag,BAG_SEA_MAP,1) && !bag_pc_add(&bag,0x600,1));
    assert(bag_add(&bag,BAG_POTION,120));
    assert(bag_deposit(&bag,BAG_POTION,110));
    assert(bag_count(&bag,BAG_PC)==2 && bag_stack(&bag,BAG_PC,1)==11);
    assert(bag_pc_quantity(&bag,BAG_POTION)==110 && bag_quantity(&bag,BAG_POTION)==10);
    assert(bag_withdraw(&bag,BAG_POTION,99));
    assert(bag_pc_quantity(&bag,BAG_POTION)==11 && bag_quantity(&bag,BAG_POTION)==109);
    old=bag;
    assert(!bag_withdraw(&bag,BAG_POTION,12) && !bag_deposit(&bag,BAG_POTION,110));
    assert(!memcmp(&old,&bag,sizeof(bag)));
    assert(bag_pc_add(&bag,0x9123,99*99));
    old=bag;
    assert(!bag_deposit(&bag,BAG_POTION,89) && !memcmp(&old,&bag,sizeof(bag)));
    assert(bag_deposit(&bag,BAG_POTION,88));
    assert(bag_withdraw(&bag,0x9123,80*99));
    old=bag;
    assert(!bag_withdraw(&bag,0x9123,1) && !memcmp(&old,&bag,sizeof(bag)));
    assert(bag_withdraw(&bag,BAG_POTION,99) && !bag_pc_quantity(&bag,BAG_POTION));
    assert(bag_quantity(&bag,BAG_POTION)==120);
}

int main(void) {
    transfers();
    layout();
    collection();
    stacks();pc_stacks();
    held_exchange();
    restore_team();
    pp_and_medicine();
    selected_stacks();
    healing_tables();
    pp_tables();
    enhancements();
    stat_changes();
    assert(tested==116);
    puts("All 116 direct party items passed preview, selected-stack use, egg and no-stock checks.");
    bottle_caps();
    teaching();
    field_machine();field_actions();
    actions();
    icons();
    printf("Bag checks passed (%zu bytes, %d item records and icons)\n",sizeof(Bag),(int)bag_num_items());
}
