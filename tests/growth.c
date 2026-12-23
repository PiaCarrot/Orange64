#include "growth.h"
#include "battle.h"
#include "world.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static PartyMon *add(Party *p, uint16_t species, uint8_t level) {
    PartyMon src;
    assert(party_generate(&src, species, level, 42));
    party_set_item(&src, 0);
    assert(party_add(p, &src));
    return &p->slot[p->count-1];
}

static PartyMon *start(Party *p, uint16_t species, uint8_t level) {
    party_init(p);
    return add(p, species, level);
}

static void moves(PartyMon *m, uint16_t a, uint16_t b) {
    BattleMon mon;
    party_read(m, &mon);
    memset(mon.move, 0, sizeof(mon.move));
    memset(mon.pp, 0, sizeof(mon.pp));
    mon.move[0] = a;
    mon.move[1] = b;
    if (a) mon.pp[0] = bd_move(a)->pp;
    if (b) mon.pp[1] = bd_move(b)->pp;
    party_write(m, &mon);
}

static uint8_t time_for(unsigned mask) {
    for (int i = 0; i < 4; ++i)
        if (mask & (1u << i)) return (uint8_t)i;
    assert(0);
    return 0;
}

static void all_rules(void) {
    unsigned applied = 0, disabled = 0, needs_stone = 0;
    for (uint16_t id = 1; id <= BD_NUM_POKEMON; ++id) {
        unsigned n;
        const BdEvolution *rows = bd_evolutions(id, &n);
        for (unsigned k = 0; k < n; ++k) {
            const BdEvolution *e = &rows[k];
            Bag bag;
            bag_init(&bag);
            Party p;
            PartyMon *m = start(&p, id, 1);
            moves(m, BD_TACKLE, 0);
            GrowthContext c = {.bag=&bag, .period=IW_DAY};
            bool unavailable = false, consumes = false;
            switch (e->method) {
            case BD_EVOLVE_NEVER: unavailable = true; break;
            case BD_EVOLVE_LEVEL_LANDMARK:
                m->bytes[PM_LEVEL] = e->param;
                c.landmark = 0xff;
                unavailable = true;
                break;
            case BD_EVOLVE_ITEM_LANDMARK:
                c.item = e->param;
                c.landmark = 0xff;
                unavailable = true;
                break;
            case BD_EVOLVE_LEVEL: case BD_EVOLVE_LEVEL_MALE: case BD_EVOLVE_LEVEL_FEMALE:
            case BD_EVOLVE_LEVEL_TIME: case BD_EVOLVE_LEVEL_RAIN: case BD_EVOLVE_PANCHAM:
            case BD_EVOLVE_INKAY:
                m->bytes[PM_LEVEL] = e->param-1;
                assert(growth_evolution(&p, 0, &c) != e->species);
                ++m->bytes[PM_LEVEL];
                if (e->method == BD_EVOLVE_LEVEL_FEMALE) m->bytes[PM_FORM] |= PARTY_FEMALE;
                if (e->method == BD_EVOLVE_LEVEL_MALE) m->bytes[PM_FORM] &= ~PARTY_FEMALE;
                if (e->method == BD_EVOLVE_LEVEL_TIME) c.period = time_for(e->extra);
                if (e->method == BD_EVOLVE_LEVEL_RAIN) c.rain = true;
                if (e->method == BD_EVOLVE_INKAY) c.inverse = true;
                if (e->method == BD_EVOLVE_PANCHAM) add(&p, BD_UMBREON, 15);
                break;
            case BD_EVOLVE_HAPPINESS: case BD_EVOLVE_HAPPINESS_TIME: case BD_EVOLVE_HAPPINESS_MOVE_TYPE:
                m->bytes[PM_HAPPINESS] = 219;
                assert(!growth_evolution(&p, 0, &c));
                m->bytes[PM_HAPPINESS] = 220;
                if (e->method == BD_EVOLVE_HAPPINESS_TIME)
                    c.period = e->param == BD_TR_MORNDAY ? IW_DAY : IW_EVE;
                if (e->method == BD_EVOLVE_HAPPINESS_MOVE_TYPE) moves(m, BD_FAIRY_WIND, 0);
                break;
            case BD_EVOLVE_ITEM: case BD_EVOLVE_ITEM_MALE: case BD_EVOLVE_ITEM_FEMALE:
            case BD_EVOLVE_ITEM_TIME: case BD_EVOLVE_ITEM_MOVE_TYPE:
                c.item = e->param;
                if (e->method == BD_EVOLVE_ITEM_FEMALE) m->bytes[PM_FORM] |= PARTY_FEMALE;
                if (e->method == BD_EVOLVE_ITEM_MALE) m->bytes[PM_FORM] &= ~PARTY_FEMALE;
                if (e->method == BD_EVOLVE_ITEM_TIME) c.period = time_for(e->extra);
                if (e->method == BD_EVOLVE_ITEM_MOVE_TYPE) moves(m, BD_SURF, BD_PSYCHIC_M);
                break;
            case BD_EVOLVE_TRADE:
                c.trade = true;
                if (e->param != UINT16_MAX) {
                    party_set_item(m, e->param);
                    consumes = true;
                }
                break;
            case BD_EVOLVE_HOLD:
                party_set_item(m, e->param);
                c.period = time_for(e->extra);
                consumes = true;
                break;
            case BD_EVOLVE_PARTY: add(&p, e->param, 20); break;
            case BD_EVOLVE_MOVE: moves(m, e->param, 0); break;
            case BD_EVOLVE_STAT: {
                BattleMon b;
                party_read(m, &b);
                b.level = e->extra;
                b.atk = 30;
                b.def = e->param == BD_ATK_EQ_DEF ? 30 : e->param == BD_ATK_LT_DEF ? 31 : 29;
                party_write(m, &b);
                break;
            }
            case BD_EVOLVE_COINS: c.coins = e->param; break;
            case BD_EVOLVE_CRITICAL_HITS: c.critical_hits = e->param; break;
            default: assert(!"uncovered evolution method");
            }
            if (unavailable) {
                assert(growth_evolution(&p, 0, &c) != e->species);
                ++disabled;
                continue;
            }
            if (c.item) {
                assert(bag_add(&bag, c.item, 2));
                ++needs_stone;
            }
            Party before = p;
            uint16_t target = growth_evolution(&p, 0, &c);
            if (target != e->species)
                fprintf(stderr, "species %u method %u expected %u got %u\n", id, e->method, e->species, target);
            assert(target == e->species);
            assert(!growth_apply(&p, 0, 0, &c) && !memcmp(&before, &p, sizeof(p)));
            party_set_item(m, BD_EVERSTONE);
            assert(!growth_evolution(&p, 0, &c) && !growth_apply(&p, 0, target, &c));
            p = before;
            assert(growth_apply(&p, 0, target, &c));
            assert(party_species(m) == target && p.species[0] == m->bytes[PM_SPECIES]);
            assert(m->bytes[PM_PERSONALITY] == before.slot[0].bytes[PM_PERSONALITY]);
            assert(!memcmp(m->ot, before.slot[0].ot, PARTY_NAME_SIZE));
            if (consumes) assert(!m->bytes[PM_ITEM]);
            if (c.item) assert(bag_quantity(&bag, c.item) == 1);
            assert(!c.coins);
            ++applied;
        }
    }
    assert(applied == 266 && disabled == 9 && needs_stone == 64);
}

static void conditions(void) {
    Party p;
    GrowthContext c = {.period=IW_EVE};
    PartyMon *m = start(&p, BD_ROCKRUFF_OWN_TEMPO, 25);
    assert(growth_evolution(&p, 0, &c) == BD_LYCANROC_DUSK);
    c.period = IW_NITE;
    assert(growth_evolution(&p, 0, &c) == BD_LYCANROC_MIDNIGHT);
    c.period = 250;
    assert(!growth_evolution(&p, 0, &c));
    c.period = IW_DAY;
    m->bytes[PM_FORM] |= PARTY_EGG;
    assert(!growth_evolution(&p, 0, &c));
    start(&p, BD_PANCHAM, 32);
    assert(!growth_evolution(&p, 0, &c));
    m = add(&p, BD_UMBREON, 1);
    m->bytes[PM_FORM] |= PARTY_EGG;
    assert(!growth_evolution(&p, 0, &c));
    m->bytes[PM_FORM] &= ~PARTY_EGG;
    assert(growth_evolution(&p, 0, &c) == BD_PANGORO);
    start(&p, BD_SLIGGOO, 50);
    assert(!growth_evolution(&p, 0, &c));
    start(&p, BD_INKAY, 30);
    assert(!growth_evolution(&p, 0, &c));
    start(&p, BD_GLIGAR, 30);
    party_set_item(&p.slot[0], BD_RAZOR_FANG);
    assert(!growth_evolution(&p, 0, &c));
    m = start(&p, BD_FARFETCH_D_GALAR, 30);
    c.critical_hits = 2;
    assert(!growth_evolution(&p, 0, &c));
    c.critical_hits = 3;
    m->bytes[PM_HP] = m->bytes[PM_HP+1] = 0;
    assert(!growth_evolution(&p, 0, &c));
    start(&p, BD_GIMMIGHOUL, 30);
    c.coins = 998;
    assert(!growth_evolution(&p, 0, &c));
    start(&p, BD_PIKACHU, 50);
    c.item = BD_THUNDERSTONE;
    moves(&p.slot[0], BD_SURF, 0);
    assert(growth_evolution(&p, 0, &c) == BD_RAICHU);
    assert(!growth_apply(&p, 0, BD_RAICHU, &c)); // no bag
    moves(&p.slot[0], BD_SURF, BD_PSYCHIC_M);
    assert(growth_evolution(&p, 0, &c) == BD_RAICHU_ALOLA);
    c.trade = true;
    assert(!growth_evolution(&p, 0, &c));
    assert(!growth_evolution(NULL, 0, &c) && !growth_evolution(&p, ~0u, &c));
}

static void candy_and_moves(void) {
    Bag bag;
    bag_init(&bag);
    GrowthContext context = {.bag=&bag, .period=IW_DAY};
    Party p;
    PartyMon *m = start(&p, BD_BULBASAUR, 15);
    assert(bag_add(&bag, BAG_RARE_CANDY, 1) && bag_use(&bag, BAG_RARE_CANDY, m, -1));
    assert(m->bytes[PM_LEVEL] == 16 && !bag_quantity(&bag, BAG_RARE_CANDY));
    uint16_t out[32];
    assert(growth_moves(m, 15, false, out, 32) == 1 && out[0] == BD_RAZOR_LEAF);
    assert(growth_moves(m, 16, false, out, 32) == 0);
    BattleMon b;
    party_read(m, &b);
    b.hp -= 5;
    party_write(m, &b);
    assert(growth_apply(&p, 0, BD_IVYSAUR, &context));
    char name[PARTY_NAME_SIZE];
    party_name(m, name);
    assert(!strcmp(name, "Ivysaur"));
    party_read(m, &b);
    assert(b.hp+5 == b.max_hp);
    m = start(&p, BD_BULBASAUR, 13);
    moves(m, BD_TACKLE, BD_GROWL);
    assert(growth_moves(m, 5, false, NULL, 0) == 4);
    assert(growth_moves(m, 5, false, out, 2) == 4 && out[0] == BD_LEECH_SEED && out[1] == BD_VINE_WHIP);
    assert(growth_moves(m, 5, false, out, 32) == 4 && out[2] == BD_POISONPOWDER && out[3] == BD_SLEEP_POWDER);
    m = start(&p, BD_NIDORAN_F, 16);
    assert(growth_apply(&p, 0, BD_NIDORINA, &context));
    party_name(m, name);
    assert(!strcmp(name, "Nidorina"));
}

static void shedinja(void) {
    Party p;
    GrowthContext ctx = {.period=IW_NITE};
    PartyMon *m = start(&p, BD_NINCADA, 20);
    party_set_nickname(m, "Midge");
    party_set_item(m, BD_SITRUS_BERRY);
    m->bytes[PM_PERSONALITY] |= PARTY_SHINY;
    assert(growth_apply(&p, 0, BD_NINJASK, &ctx));
    assert(ctx.shedinja_added && p.count == 2);
    char name[PARTY_NAME_SIZE];
    party_name(m, name);
    assert(!strcmp(name, "Midge"));
    party_name(&p.slot[1], name);
    assert(!strcmp(name, "Shedinja"));
    BattleMon shell;
    party_read(&p.slot[1], &shell);
    assert(shell.species == BD_SHEDINJA && shell.hp == 1 && shell.max_hp == 1 && !shell.item);
    assert(party_shiny(&p.slot[1]) && p.slot[1].bytes[PM_LOCATION] == 0xfe);
    uint16_t offered[32];
    unsigned n = growth_moves(m, 0, true, offered, 32);
    assert(n >= 3 && offered[0] == BD_DOUBLE_TEAM && offered[1] == BD_FURY_CUTTER && offered[2] == BD_SCREECH);
    moves(m, BD_DOUBLE_TEAM, BD_FURY_CUTTER);
    assert(growth_sync_shedinja(&p, 0));
    party_read(&p.slot[1], &shell);
    assert(shell.move[0] == BD_DOUBLE_TEAM && shell.move[1] == BD_FURY_CUTTER);
    assert(!growth_sync_shedinja(&p, 1));
    start(&p, BD_NINCADA, 20);
    for (int i = 1; i < PARTY_CAPACITY; ++i) add(&p, BD_PIDGEY, 5);
    assert(growth_apply(&p, 0, BD_NINJASK, &ctx));
    assert(!ctx.shedinja_added && p.count == PARTY_CAPACITY);
}

static void candy_quantity(void) {
    assert(bag_level_cap(false,0)==100 && bag_level_cap(false,1)==100);
    assert(bag_level_cap(true,0)==16 && bag_level_cap(true,1)==33);
    assert(bag_level_cap(true,2)==100 && bag_level_cap(true,UINT_MAX)==100);
    Party p;
    PartyMon *m=start(&p,BD_BULBASAUR,5);
    BattleMon b;
    party_read(m,&b);
    b.hp=0;
    party_write(m,&b);
    unsigned oldmax=b.max_hp;
    Bag bag;
    bag_init(&bag);
    assert(bag_add(&bag,BAG_RARE_CANDY,25) && bag_add(&bag,BAG_EXP_CANDY_XS,10));
    assert(bag_add(&bag,BAG_EXP_CANDY_XL,4) && bag_add(&bag,BAG_POTION,2));
    Bag before=bag;
    PartyMon original=*m;
    assert(!bag_candy(&bag,BAG_RARE_CANDY,m,0,16));
    assert(!bag_candy(&bag,BAG_RARE_CANDY,m,26,16));
    assert(!bag_candy(&bag,BAG_RARE_CANDY,m,1,0));
    assert(!bag_candy(&bag,BAG_RARE_CANDY,m,1,101));
    assert(!bag_candy(&bag,BAG_POTION,m,1,16));
    assert(!bag_candy(&bag,BAG_EXP_CANDY_XL,m,UINT_MAX,100));
    assert(!bag_candy(&bag,BAG_RARE_CANDY,NULL,1,100));
    assert(!memcmp(&before,&bag,sizeof bag) && !memcmp(&original,m,sizeof *m));
    // Rare Candy consumes only enough to reach the active cap. Previous HP
    // loss is preserved, including from zero, before the evolution offer.
    assert(bag_candy(&bag,BAG_RARE_CANDY,m,25,16)==11);
    party_read(m,&b);
    assert(b.level==16 && b.exp==bd_xp(BD_BULBASAUR,16) && b.hp+oldmax==b.max_hp);
    assert(bag_quantity(&bag,BAG_RARE_CANDY)==14 && m->bytes[PM_HAPPINESS]==70);
    assert(!bag_candy(&bag,BAG_EXP_CANDY_XL,m,1,16) && !bag_candy(&bag,BAG_RARE_CANDY,m,1,16));
    uint16_t out[32];
    assert(growth_moves(m,5,false,out,32)==6 && out[0]==BD_LEECH_SEED && out[5]==BD_RAZOR_LEAF);
    // Exp. Candy adds a single product, preserving partial progress at
    // exactly the cap and clamping when a higher level would be reached.
    m=start(&p,BD_BULBASAUR,15);
    party_read(m,&b);
    b.exp=bd_xp(BD_BULBASAUR,16)-10;
    party_write(m,&b);
    assert(bag_candy(&bag,BAG_EXP_CANDY_XS,m,1,16)==1);
    party_read(m,&b);
    assert(b.level==16 && b.exp==bd_xp(BD_BULBASAUR,16)+90);
    assert(bag_candy(&bag,BAG_EXP_CANDY_XL,m,3,33)==3);
    party_read(m,&b);
    assert(b.level==33 && b.exp==bd_xp(BD_BULBASAUR,33) && bag_quantity(&bag,BAG_EXP_CANDY_XL)==1);
    assert(!bag_candy(&bag,BAG_EXP_CANDY_XS,m,1,16));
    assert(bag_candy(&bag,BAG_EXP_CANDY_XS,m,2,100)==2);
    BattleMon after;
    party_read(m,&after);
    assert(after.exp==b.exp+200 && after.level==b.level && after.hp==b.hp);
    m=start(&p,BD_BULBASAUR,99);
    assert(bag_candy(&bag,BAG_RARE_CANDY,m,14,100)==1);
    assert(!bag_use(&bag,BAG_RARE_CANDY,m,-1) && m->bytes[PM_LEVEL]==100);
    // Verify every growth curve, both alternate starter families and forms.
    for (unsigned id=1;id<=BD_NUM_POKEMON;id++) {
        bag_init(&bag);
        m=start(&p,id,5);
        assert(bag_add(&bag,BAG_EXP_CANDY_XL,99));
        m->bytes[PM_FORM]|=PARTY_EGG;
        assert(!bag_candy(&bag,BAG_EXP_CANDY_XL,m,99,100));
        m->bytes[PM_FORM]&=~PARTY_EGG;
        assert(bag_candy(&bag,BAG_EXP_CANDY_XL,m,99,100)==99);
        party_read(m,&b);
        assert(b.exp==bd_xp(id,100) && b.level==100 && b.hp==b.max_hp);
    }
}

static void reminder(void) {
    Party p;
    PartyMon *m=start(&p,BD_RALTS,15);
    moves(m,BD_GROWL,BD_CONFUSION);
    uint16_t list[GROWTH_REMINDER_MAX];
    // Ralts's level-15 entry appears after levels 17 and 21 in the source.
    assert(growth_reminder(m,list,GROWTH_REMINDER_MAX)==4);
    assert(list[0]==BD_DOUBLE_TEAM && list[1]==BD_DISARMING_VOICE);
    assert(list[2]==BD_TELEPORT && list[3]==BD_DRAINING_KISS && list[3]>255);
    Bag bag;
    bag_init(&bag);
    assert(!growth_remind(&bag,m,BD_DRAINING_KISS,-1));
    assert(bag_add(&bag,BAG_HEART_SCALE,3));
    unsigned happy=m->bytes[PM_HAPPINESS];
    assert(growth_remind(&bag,m,BD_DRAINING_KISS,-1));
    assert(!growth_remind(&bag,m,BD_DRAINING_KISS,-1));
    assert(!growth_remind(&bag,m,BD_LUCKY_CHANT,-1));
    assert(growth_remind(&bag,m,BD_DISARMING_VOICE,-1));
    assert(m->bytes[PM_HAPPINESS]==happy && bag_quantity(&bag,BAG_HEART_SCALE)==1);
    BattleMon b;
    party_read(m,&b);
    assert(b.move[2]==BD_DRAINING_KISS && b.move[3]==BD_DISARMING_VOICE);
    b.move[0]=BD_CUT;
    party_write(m,&b);
    m->bytes[PM_PP+1]=0xc1;
    PartyMon original=*m;
    assert(!growth_remind(&bag,m,BD_GROWL,0) && !growth_remind(&bag,m,BD_GROWL,-1));
    assert(!memcmp(m,&original,sizeof *m) && bag_quantity(&bag,BAG_HEART_SCALE)==1);
    assert(growth_remind(&bag,m,BD_GROWL,1) && !bag_quantity(&bag,BAG_HEART_SCALE));
    assert(m->bytes[PM_PP+1]==bd_move(BD_GROWL)->pp);
    m->bytes[PM_FORM]|=PARTY_EGG;
    assert(!growth_reminder(m,list,32) && !growth_forget(m,0));
    m->bytes[PM_FORM]&=~PARTY_EGG;
    m->bytes[PM_PP+2]=0x82;
    assert(growth_forget(m,0)); // Only the Move Deleter can remove an HM.
    party_read(m,&b);
    assert(b.move[0]==BD_GROWL && b.move[1]==BD_DRAINING_KISS && b.move[2]==BD_DISARMING_VOICE);
    assert(!b.move[3] && !m->bytes[PM_PP+3] && m->bytes[PM_PP+1]==0x82);
    assert(!growth_forget(m,3) && !growth_forget(m,4) && !growth_forget(NULL,-1));
    assert(growth_forget(m,1) && growth_forget(m,1) && !growth_forget(m,0));
    // Compare the entire 16-bit registry against the source list order.
    unsigned lessons=0,unique=0;
    for(unsigned id=1;id<=BD_NUM_POKEMON;id++) {
        m=start(&p,id,100);
        moves(m,0,0);
        unsigned n=growth_reminder(m,list,GROWTH_REMINDER_MAX);
        assert(n && n<=GROWTH_REMINDER_MAX && growth_reminder(m,NULL,0)==n);
        uint16_t first[2]={0,0xbeef};
        assert(growth_reminder(m,first,1)==n && first[0]==list[0] && first[1]==0xbeef);
        bool seen[BD_NUM_ATTACKS+1]={0};
        unsigned j=0;
        for(unsigned i=0;;++i) {
            unsigned level;
            uint16_t move=bd_level_entry(id,i,&level);
            if(!move) {assert(!level);break;}
            assert(level>0 && level<=100 && bd_move(move));
            ++lessons;
            if(seen[move])continue;
            seen[move]=true;
            assert(j<n && list[j++]==move);
        }
        assert(j==n && !bd_level_entry(id,UINT_MAX,NULL));
        unique+=n;
    }
    assert(lessons==8228 && unique==7904 && !bd_level_entry(0,0,NULL));
}

static void appliances(void) {
    static const uint16_t forms[]={BD_ROTOM,BD_ROTOM_HEAT,BD_ROTOM_WASH,BD_ROTOM_FROST,
                                   BD_ROTOM_FAN,BD_ROTOM_MOW};
    static const uint16_t exclusive[]={BD_THUNDERSHOCK,BD_OVERHEAT,BD_HYDRO_PUMP,
                                      BD_BLIZZARD,BD_AIR_SLASH,BD_LEAF_STORM};
    Party p;
    PartyMon *m=start(&p,BD_ROTOM,50);
    party_set_nickname(m,"Spark");
    moves(m,BD_GROWL,BD_THUNDERSHOCK);
    BattleMon original;
    party_read(m,&original);
    original.hp-=7;
    party_write(m,&original);
    assert(!growth_rotom(&p,0,0) && !growth_rotom(&p,0,6) && !growth_rotom(&p,1,2));
    for(unsigned i=1;i<=5;i++) {
        m->bytes[PM_PP+1]=0xc4;
        assert(growth_rotom(&p,0,i)==forms[i] && party_species(m)==forms[i]);
        BattleMon b;
        party_read(m,&b);
        assert(b.move[0]==BD_GROWL && b.move[1]==exclusive[i]);
        assert(m->bytes[PM_PP+1]==bd_move(exclusive[i])->pp);
        assert(b.hp==original.hp && b.def>original.def && b.spe<original.spe);
        assert(p.species[0]==m->bytes[PM_SPECIES]);
        assert(growth_rotom(&p,0,i)==BD_ROTOM);
        party_read(m,&b);
        assert(b.move[1]==exclusive[0] && b.def==original.def);
    }
    moves(m,BD_GROWL,BD_TACKLE);
    assert(growth_rotom(&p,0,1)==BD_ROTOM_HEAT && growth_rotom(&p,0,2)==BD_ROTOM_WASH);
    BattleMon current;
    party_read(m,&current);
    assert(current.move[0]==BD_HYDRO_PUMP && current.move[1]==BD_TACKLE);
    char name[PARTY_NAME_SIZE];
    party_name(m,name);
    assert(!strcmp(name,"Spark"));
    m->bytes[PM_FORM]|=PARTY_EGG;
    assert(!growth_rotom(&p,0,3));
    start(&p,BD_PIKACHU,7);
    assert(!growth_rotom(&p,0,1) && !growth_rotom(NULL,0,1));
}

int main(void) {
    all_rules();
    conditions();
    candy_and_moves();
    candy_quantity();
    reminder();
    appliances();
    shedinja();
    puts("Verified 266 active evolution branches, 9 disabled branches, items, move prompts and Shedinja");
    return 0;
}
