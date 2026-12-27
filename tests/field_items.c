// Drive field-use menus through the real Pack and adventure input paths.
#include "adventure.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Game g;
static Adventure a;
#define KEY(...) adventure_update(&a,&g,(Controls){__VA_ARGS__},.10f)
#define A() KEY(.action=true)
#define B() KEY(.cancel=true)

static PartyMon *reset(unsigned species) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,89);
    a.dex=a.mom=a.prima=a.quick=true;
    g.dialog=-1;
    bag_init(&a.bag);
    PartyMon mon;
    assert(party_generate(&mon,species,25,1234));
    party_owner(&mon,a.name,a.trainer,a.female,1,1);
    assert(party_add(&a.party,&mon));
    return party_at(&a.party,0);
}

static int choice(Pack *p,const char *label) {
    const char *labels[PACK_CHOICES];
    int n=pack_choices(p,labels);
    for(int i=0;i<n;i++)if(!strcmp(labels[i],label))return i;
    return -1;
}

static void all_items(void) {
    reset(BD_EEVEE);
    Pack *p=&a.pack;
    const MenuInput ok={.ok=true};
    Party empty;
    party_init(&empty);
    unsigned registered=0,teachers=0,stones=0,direct=0,no_effect=0,tools=0;
    for(unsigned i=0;i<bag_num_items();i++) {
        const BagItem *it=bag_at(i);
        unsigned id=it->id;
        bag_init(&a.bag);
        assert(bag_add(&a.bag,id,1));
        Bag before=a.bag;
        Party party=a.party;
        pack_init(p,&a.party,&a.bag);
        pack_open(p,NULL,true);
        assert(p->pocket==it->pocket && pack_item(p)==id);
        pack_update(p,&ok);
        assert(p->screen==PACK_ACTION);
        // Only these six entries omit CANT_SELECT in data/items/attributes.asm.
        bool can_register=id==BAG_SKATEBOARD || id==BAG_ITEMFINDER || id==BAG_POKESCAN ||
                          id==BAG_BAMBOO_ROD || id==BAG_GOOD_ROD || id==BAG_SUPER_ROD;
        assert(bag_selectable(id)==can_register);
        assert((choice(p,"Register")>=0)==can_register);
        assert((choice(p,"Give")>=0)==it->can_hold);
        assert((choice(p,"Toss")>=0)==it->can_hold);
        if(can_register) {
            p->choice=choice(p,"Register");
            pack_update(p,&ok);
            assert(pack_registered(p)==id);
            pack_update(p,&ok);
            pack_update(p,&ok);
            assert(choice(p,"Register")<0 && choice(p,"Deselect")>=0);
            p->choice=choice(p,"Deselect");
            pack_update(p,&ok);
            assert(!pack_registered(p));
            pack_update(p,&ok);
            pack_update(p,&ok);
            registered++;
        }
        int use=choice(p,"Use");
        assert((use>=0)==(it->field_menu || !it->can_hold));
        if(use>=0) {
            p->choice=use;
            pack_update(p,&ok);
            if(it->effect==BAG_FX_NO) {
                // NoEffect shows Oak's warning immediately, even on Party rows.
                assert(p->notice && p->screen!=PACK_USE && !p->pending);
                if(it->field_menu==5)no_effect++;
            } else if(it->effect==BAG_FX_TEACH) {
                assert(p->screen==PACK_TEACH && p->machine==id);
                teachers++;
            } else if(it->field_menu==5) {
                assert(p->screen==PACK_USE && !p->notice);
                if(it->effect==BAG_FX_EVO_STONE)stones++;
                else direct++;
            } else {
                if(id==BAG_SACRED_ASH)assert(p->notice && !p->pending);
                else if(id==BAG_ESCAPE_ROPE)assert(p->field_action==PACK_ROPE);
                else if(id==BAG_SEA_MAP)assert(p->open_map);
                else assert(p->pending==id);
                tools++;
            }
        }
        if(it->field_menu==5) {
            // UseItem.Party checks for a party before the effect dispatcher.
            Pack no_team;
            pack_init(&no_team,&empty,&a.bag);
            pack_open(&no_team,NULL,true);
            pack_update(&no_team,&ok);
            pack_update(&no_team,&ok);
            assert(no_team.screen==PACK_ACTION && no_team.notice && !no_team.pending);
            assert(strstr(no_team.notice,"first"));
        }
        assert(!memcmp(&a.bag,&before,sizeof before));
        assert(!memcmp(&a.party,&party,sizeof party));
    }
    assert(bag_num_items()==633 && registered==6 && teachers==101 && stones==36);
    assert(direct==116 && no_effect==66 && tools==27);
    puts("633 field menus, 6 registrations, 101 machines, 36 evolution items, "
         "116 party items, 66 immediate warnings and 27 field tools.");
}

// Select the small stack even if it sits after an unrelated item.
static void select_row(unsigned id,int row) {
    Pack *p=&a.pack;
    pack_open(p,NULL,true);
    p->pocket=bag_item(id)->pocket;
    p->row[p->pocket]=row;
    assert(pack_item(p)==id);
    A();
    assert(p->screen==PACK_ACTION && choice(p,"Use")==0);
    A();
}

static void check_split(unsigned id,int left) {
    int pocket=bag_item(id)->pocket;
    assert(bag_id(&a.bag,pocket,0)==id && bag_stack(&a.bag,pocket,0)==99);
    assert(bag_quantity(&a.bag,id)==99+left);
    assert(bag_count(&a.bag,pocket)==(left?2:1));
    if(left)assert(bag_stack(&a.bag,pocket,1)==left);
}

static void medicine(void) {
    PartyMon *mon=reset(BD_EEVEE);
    assert(bag_add(&a.bag,BAG_POTION,100));
    Bag before=a.bag;
    PartyMon healthy=*mon;
    select_row(BAG_POTION,1);
    assert(a.pack.screen==PACK_USE);
    A();
    assert(a.pack.notice && !memcmp(mon,&healthy,sizeof healthy));
    assert(!memcmp(&a.bag,&before,sizeof before));
    A();
    B();
    assert(a.pack.screen==PACK_LIST);
    BattleMon view;
    party_read(mon,&view);
    view.hp=1;
    party_write(mon,&view);
    select_row(BAG_POTION,1);
    A();
    party_read(mon,&view);
    assert(view.hp==21);
    check_split(BAG_POTION,0);

    mon=reset(BD_EEVEE);
    mon->bytes[PM_PP]=0;
    assert(bag_add(&a.bag,BAG_ETHER,101));
    select_row(BAG_ETHER,1);
    A();
    assert(a.pack.screen==PACK_PP);
    B();
    assert(a.pack.screen==PACK_USE && !mon->bytes[PM_PP]);
    check_split(BAG_ETHER,2);
    A();
    A();
    assert(mon->bytes[PM_PP]==10);
    check_split(BAG_ETHER,1);

    mon=reset(BD_EEVEE);
    assert(bag_add(&a.bag,BAG_SACRED_ASH,100));
    select_row(BAG_SACRED_ASH,1);
    assert(a.pack.notice);
    check_split(BAG_SACRED_ASH,1);
    party_read(mon,&view);
    view.hp=0;
    party_write(mon,&view);
    mon->bytes[PM_PP]=0;
    select_row(BAG_SACRED_ASH,1);
    party_read(mon,&view);
    assert(view.hp==view.max_hp && mon->bytes[PM_PP]==party_pp_max(mon,0));
    check_split(BAG_SACRED_ASH,0);
}

static void advance(void) {
    for(int i=0;i<600 && a.mode==PLAY_GROWTH;i++) {
        if(a.growth.screen==GROW_NAME || a.growth.screen==GROW_OFFER)B();
        else A();
    }
    assert(a.mode==PLAY_FIELD);
}

static void candy(unsigned id) {
    PartyMon *mon=reset(BD_EEVEE);
    assert(bag_add(&a.bag,id,102));
    Bag before=a.bag;
    PartyMon raw=*mon;
    select_row(id,1);
    A();
    assert(a.pack.screen==PACK_QUANTITY && pack_candy_limit(&a.pack)==3);
    KEY(.reset=true);
    assert(a.pack.quantity==3);
    B();
    assert(a.pack.screen==PACK_USE && !memcmp(&a.bag,&before,sizeof before));
    assert(!memcmp(mon,&raw,sizeof raw));
    A();
    KEY(.reset=true);
    A();
    check_split(id,0);
    advance();
    if(id==BAG_RARE_CANDY)assert(mon->bytes[PM_LEVEL]==28);
    else {
        BattleMon m;
        party_read(mon,&m);
        assert(m.exp==bd_xp(BD_EEVEE,25)+300);
    }
}

static void sprays(void) {
    static const unsigned spray[]={BAG_REPEL,BAG_SUPER_REPEL,BAG_MAX_REPEL,
                                   BAG_LURE,BAG_SUPER_LURE,BAG_MAX_LURE};
    static const int steps[]={100,200,250,100,200,250};
    for(int i=0;i<6;i++) {
        reset(BD_EEVEE);
        assert(bag_add(&a.bag,spray[i],101));
        select_row(spray[i],1);
        assert(a.repel==(i<3?steps[i]:0) && a.lure==(i<3?0:steps[i]));
        check_split(spray[i],1);
        Bag before=a.bag;
        select_row(spray[i],1);
        assert(a.pack.notice && !memcmp(&a.bag,&before,sizeof before));
    }
}

static void stones(void) {
    PartyMon *mon=reset(BD_EEVEE);
    assert(bag_add(&a.bag,BAG_WATER_STONE,100));
    assert(bag_add(&a.bag,BAG_FIRE_STONE,7));
    assert(bag_move(&a.bag,BAG_ITEMS,2,1));
    Bag before=a.bag;
    PartyMon raw=*mon;
    select_row(BAG_WATER_STONE,2);
    B();
    assert(a.pack.screen==PACK_LIST && !memcmp(mon,&raw,sizeof raw));
    assert(!memcmp(&a.bag,&before,sizeof before));

    // Reject stale or invalid requests without mutating either side.
    GrowthContext ctx={.bag=&a.bag,.item=BAG_WATER_STONE,.item_row=3};
    assert(growth_evolution(&a.party,0,&ctx)==BD_VAPOREON);
    assert(!growth_apply(&a.party,0,BD_FLAREON,&ctx));
    assert(!memcmp(&a.bag,&before,sizeof before) && !memcmp(mon,&raw,sizeof raw));
    bag_init(&a.bag);
    Bag empty=a.bag;
    assert(!growth_apply(&a.party,0,BD_VAPOREON,&ctx));
    assert(!memcmp(&a.bag,&empty,sizeof empty) && !memcmp(mon,&raw,sizeof raw));
    a.bag=before;
    party_set_item(mon,BAG_EVERSTONE);
    PartyMon held=*mon;
    assert(!growth_apply(&a.party,0,BD_VAPOREON,&ctx));
    select_row(BAG_WATER_STONE,2);
    A();
    assert(a.mode==PLAY_FIELD && a.pack.notice && !memcmp(mon,&held,sizeof held));
    assert(!memcmp(&a.bag,&before,sizeof before));

    party_set_item(mon,BAG_NONE);
    select_row(BAG_WATER_STONE,2);
    A();
    assert(a.mode==PLAY_GROWTH && a.growth.target==BD_VAPOREON);
    assert(a.growth.context.item_row==3 && !memcmp(&a.bag,&before,sizeof before));
    B();B(); // A stone evolution can't be cancelled once it starts.
    advance();
    assert(party_species(mon)==BD_VAPOREON && dex_registered(&a.book,BD_VAPOREON,true));
    assert(bag_count(&a.bag,BAG_ITEMS)==2);
    assert(bag_id(&a.bag,BAG_ITEMS,0)==BAG_WATER_STONE && bag_stack(&a.bag,BAG_ITEMS,0)==99);
    assert(bag_id(&a.bag,BAG_ITEMS,1)==BAG_FIRE_STONE && bag_stack(&a.bag,BAG_ITEMS,1)==7);
}

// Exercise both Give entry points. In the PC the menu edits a preview, so
// verify the stored record independently after cancellation, failure and use.
static void give(bool storage,bool swap,bool full,int row) {
    PartyMon *mon=reset(BD_EEVEE);
    uint16_t old=swap?BAG_REVIVE:BAG_NONE;
    party_set_item(mon,old);
    int last=full?79:1;
    assert(bag_add(&a.bag,BAG_POTION,last*99+1));
    Bag before=a.bag;
    Pack p;
    Party preview;
    PartyMon stored;
    const MenuInput ok={.ok=true};
    if(storage) {
        assert(boxes_store(&a.boxes,mon) && boxes_get(&a.boxes,0,0,&stored));
        party_init(&preview);
        assert(party_add(&preview,&stored));
        mon=party_at(&preview,0);
        pack_init(&p,&preview,&a.bag);
        p.storage=&a.boxes;
        p.screen=PACK_ITEM;
        assert(choice(&p,"Give")==0);
        pack_update(&p,&ok);
        assert(p.screen==PACK_OFFER);
        p.row[BAG_MEDICINE]=row;
    } else {
        pack_init(&p,&a.party,&a.bag);
        pack_open(&p,NULL,true);
        p.row[BAG_MEDICINE]=row;
        pack_update(&p,&ok);
        assert(p.screen==PACK_ACTION && choice(&p,"Give")>=0);
        p.choice=choice(&p,"Give");
        pack_update(&p,&ok);
        assert(p.screen==PACK_GIVE);
    }
    PartyMon original=*mon;
    pack_update(&p,&ok);
    if(swap) {
        assert(p.screen==PACK_EXCHANGE && p.choice==1);
        pack_update(&p,&(MenuInput){.back=true});
        assert(!memcmp(&a.bag,&before,sizeof before) && !memcmp(mon,&original,sizeof original));
        if(storage) {
            assert(boxes_get(&a.boxes,0,0,&stored));
            assert(!memcmp(&stored,&original,sizeof original));
        }
        pack_update(&p,&ok);
        pack_update(&p,&(MenuInput){.x=1});
        assert(p.screen==PACK_EXCHANGE && !p.choice);
        pack_update(&p,&ok);
    }
    assert(p.notice);
    if(full && swap && row!=last) {
        // Returning Revive needs a slot. Only the selected singleton can free it.
        assert(strstr(p.notice,"room") && !memcmp(&a.bag,&before,sizeof before));
        assert(!memcmp(mon,&original,sizeof original));
    } else {
        assert(party_item(mon)==BAG_POTION);
        assert(bag_quantity(&a.bag,BAG_POTION)==last*99);
        assert(bag_stack(&a.bag,BAG_MEDICINE,0)==99);
        assert(bag_quantity(&a.bag,BAG_REVIVE)==(int)swap);
        if(swap)assert(bag_id(&a.bag,BAG_MEDICINE,last)==BAG_REVIVE);
    }
    if(storage) {
        assert(boxes_get(&a.boxes,0,0,&stored));
        assert(!memcmp(&stored,mon,sizeof stored));
    }
}

int main(void) {
    all_items();
    medicine();
    candy(BAG_RARE_CANDY);
    candy(BAG_EXP_CANDY_XS);
    sprays();
    stones();
    for(int pc=0;pc<2;pc++) {
        give(pc,false,false,1);
        give(pc,true,false,1);
        give(pc,true,true,0);
        give(pc,true,true,79);
    }
    adventure_free(&a);
    puts("Selected stacks, PP and quantity cancellation, team revival, sprays and stone rollbacks OK.");
    puts("Party and PC Give, swaps, cancellation and full-pocket rollback OK.");
    return 0;
}
