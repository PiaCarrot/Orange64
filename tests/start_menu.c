// Real field inputs with an isolated two-bank FlashRAM image.
#include "adventure.h"
#include "mikan.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "fixture_cart.h"

static Adventure a;
static Game g;
static SaveMenu save;
static const SaveDevice dev={read_at,write_at};
static const float tick=1.f/30;
static Pack *const p=&a.pack;

static void init(void) {
    adventure_free(&a);
    start_game(&g);
    adventure_init(&a,&g,218);
    adventure_quick(&a,&g);
    field_arrive(&g,VALENCIA);
    save=(SaveMenu){.info=save_probe(&dev)};
}

static void step(Controls c) {
    if(!save_input(&save,&dev,&a,&g,c,tick,-1))
        adventure_update(&a,&g,c,tick);
}
static void tap(char key) {
    Controls c={.start=key=='S',.action=key=='A',.cancel=key=='B',.reset=key=='Z',
                .up=(key=='U')-(key=='D'),.right=(key=='>')-(key=='<'),
                .team=key=='T',.bag=key=='P',.edit_time=key=='C',.toggle_music=key=='M',
                .hour_step=(key=='R')-(key=='L'),.zoom=(key=='L')-(key=='R'),
                .shortcut=key=='*',.camera_hold=key=='*' || key=='L',.rise=key=='*' || key=='R'};
    step(c);
    step((Controls){0});
}
static void select_row(int row) {
    assert(a.menu.page==START_LIST);
    for(int i=0;i<START_ROWS && a.menu.cursor!=row;i++)tap('D');
    assert(a.menu.cursor==row);
    tap('A');
}
static void choose_item(unsigned id) {
    assert(p->screen==PACK_LIST);
    const BagItem *it=bag_item(id);
    for(int i=0;i<BAG_POCKETS && p->pocket!=it->pocket;i++)tap('R');
    for(int i=0;i<bag_count(p->bag,p->pocket) && pack_item(p)!=id;i++)tap('D');
    assert(pack_item(p)==id);
    tap('A');
    assert(p->screen==PACK_ACTION);
}
static void choose_action(const char *action) {
    const char *labels[PACK_CHOICES];
    int n=pack_choices(p,labels);
    for(int i=0;i<n && strcmp(labels[p->choice],action);i++)tap('D');
    assert(!strcmp(labels[p->choice],action));
    tap('A');
}
static void menu(void) {
    uint8_t rows[START_ROWS];
    int n=start_entries(&a,rows);
    assert(n==8 && rows[0]==START_DEX && rows[1]==START_PARTY && rows[2]==START_PACK &&
           rows[3]==START_SEA && rows[4]==START_TRAINER && rows[7]==START_EXIT);
    a.north.gear|=NORTH_PHONE;
    assert(start_entries(&a,rows)==9 && rows[3]==START_CALL);
    a.north.gear=0;
    a.mode=PLAY_ROOM;
    assert(start_entries(&a,rows)==7 && rows[3]==START_TRAINER);
    a.mode=PLAY_FIELD;
    tap('S');
    assert(g.map && a.menu.page==START_LIST && a.menu.cursor==START_DEX);
    tap('U');assert(a.menu.cursor==START_EXIT);
    tap('A');assert(!g.map && !a.menu.page);
    tap('S');select_row(START_TRAINER);
    assert(a.menu.page==START_STATUS && !a.menu.dex_totals);
    tap('Z');assert(a.menu.page==START_STATUS && a.menu.dex_totals && g.map);
    tap('Z');assert(!a.menu.dex_totals);
    tap('Z');assert(a.menu.dex_totals);
    tap('A');tap('U');
    assert(a.menu.page==START_BADGES && a.menu.badge==3 && !a.menu.dex_totals);
    tap('B');select_row(START_SEA);
    assert(a.menu.page==START_MAP && g.selection==g.area);
    tap('B');assert(a.menu.page==START_LIST && g.map);
    tap('T');assert(p->screen==PACK_PARTY);
    tap('B');assert(p->screen==PACK_CLOSED);
    tap('Z');assert(a.mode==PLAY_RECORDS && a.records.screen==RECORD_HOME);
    tap('B');assert(a.mode==PLAY_FIELD && a.menu.page==START_LIST);
    select_row(START_SETTINGS);
    assert(a.menu.page==START_OPTIONS);
    tap('L');assert(a.menu.option==OPT_OAK);
    tap('R');assert(a.menu.option==OPT_REPEL);
    for(int tab=0;tab<OPTIONS_TABS;tab++) {
        tap('U');assert(a.menu.option==option_first(tab+1)-1);
        tap('D');
        for(unsigned i=option_first(tab);i<option_first(tab+1);i++) {
            assert(a.menu.option==i);
            tap('>');tap('D');
        }
        assert(a.menu.option==option_first(tab));
        tap('R');
    }
    assert(a.menu.text_rate==TEXT_FAST && a.menu.set_style && a.menu.oak && a.menu.quiet_camera);
    assert((a.islands.flags&IS_CHALLENGE_MODE) && g.mute_music && g.area_on_board);
    assert(a.menu.auto_run && a.menu.auto_repel && a.menu.skip_nicknames && a.menu.skip_scene);
    assert(a.menu.low_hp_alert && a.menu.quiet_text && a.menu.quiet_battle);
    assert(a.menu.frame==FRAME_LAGOON && a.menu.level_limits && a.menu.inverse);
    assert(!start_auto_run(&a,&g));
    tap('B');assert(a.menu.page==START_LIST);
    tap('B');assert(!g.map && !a.menu.page);
    assert(start_auto_run(&a,&g));
    g.sailing=true;assert(!start_auto_run(&a,&g));g.sailing=false;
    g.mount.kind=RIDE_BOARD;assert(!start_auto_run(&a,&g));g.mount.kind=RIDE_NONE;
    a.mode=PLAY_ROOM;assert(start_auto_run(&a,&g));
    a.mode=PLAY_YAMBERA;assert(start_auto_run(&a,&g));
    a.mode=PLAY_FIELD;
}
static void items(void) {
    static const unsigned active[]={BAG_SKATEBOARD,BAG_ITEMFINDER,BAG_BAMBOO_ROD,
                                    BAG_GOOD_ROD,BAG_SUPER_ROD,BAG_POKESCAN};
    int n=0;
    for(int i=0;i<=65535;i++)n+=bag_selectable(i);
    assert(n==6);
    tap('*');assert(a.notice && !p->screen);tap('B');
    for(int i=0;i<n;i++)assert(bag_add(&a.bag,active[i],1));
    assert(bag_add(&a.bag,BAG_SHELL_BOX,1) && bag_add(&a.bag,BAG_BERRY_LOG,1));
    tap('S');select_row(START_PACK);
    for(int i=0;i<n;i++) {
        choose_item(active[i]);choose_action("Register");
        assert(p->screen==PACK_LIST && p->notice && pack_registered(p)==active[i]);
        tap('A');
    }
    choose_item(BAG_POKESCAN);choose_action("Deselect");
    assert(!pack_registered(p));tap('A');
    choose_item(BAG_POKESCAN);choose_action("Register");tap('A');
    tap('T');assert(p->screen==PACK_MOVE);
    tap('D');tap('A');assert(p->screen==PACK_LIST && pack_item(p)==BAG_POKESCAN);
    tap('C');assert(pack_registered(p)==BAG_POKESCAN);
    choose_item(BAG_SHELL_BOX);choose_action("Use");
    assert(p->notice && strstr(p->notice,"0 Mysterious Shells"));tap('B');
    choose_item(BAG_POTION);choose_action("Toss");assert(p->screen==PACK_TOSS);
    tap('Z');assert(p->quantity==3);
    tap('A');tap('A');assert(bag_quantity(&a.bag,BAG_POTION)==3);
    choose_item(BAG_POTION);choose_action("Toss");
    tap('U');tap('A');assert(p->screen==PACK_DISCARD && p->choice==1);
    tap('D');tap('A');assert(bag_quantity(&a.bag,BAG_POTION)==1);tap('B');
    tap('S');assert(!p->screen && !g.map);
    tap('*');assert(a.views.active && a.views.item==BAG_POKESCAN && !p->screen);
    tap('B');assert(!a.views.active && !g.map);
}
static void save_reload(void) {
    tap('S');select_row(START_SAVE);
    assert(save.page==SAVE_ASK);
    tap('B');assert(!save.page && g.map && a.menu.page==START_LIST);
    tap('A');tap('A');
    assert(save.page==SAVE_REPORT && save.info.status==SAVE_VALID && !g.map && !a.menu.page);
    assert(cartridge[save.info.slot*SAVE_BANK+SAVE_COMMIT+9]==6);
    tap('A');assert(!save.page);
    init();
    assert(save_resume(&dev,&save.info,&a,&g,-1)==SAVE_VALID);
    assert(a.menu.text_rate==TEXT_FAST && a.menu.set_style && a.menu.oak && a.menu.quiet_camera);
    assert(!a.menu.page && p->registered==BAG_POKESCAN);
    assert((a.islands.flags&IS_CHALLENGE_MODE) && g.mute_music && g.area_on_board);
    assert(a.menu.frame==FRAME_LAGOON && a.menu.auto_repel && a.menu.auto_run && a.menu.skip_scene);
    assert(a.menu.skip_nicknames && a.menu.low_hp_alert && a.menu.quiet_text && a.menu.quiet_battle);
    assert(a.menu.level_limits && a.menu.inverse);
    assert(bag_quantity(&a.bag,BAG_POTION)==1);
    tap('*');assert(a.views.active && a.views.item==BAG_POKESCAN);tap('B');
    assert(bag_remove(&a.bag,BAG_POKESCAN,1));
    assert(!pack_registered(p));
    tap('*');assert(a.notice && !p->registered);tap('A');
}
static void zoom(void) {
    init();
    field_arrive(&g,MIKAN);
    bool path=false;
    for(int z=8;z<36 && !path;z++)for(int x=104;x<168;x++)if(bamboo_walk(x,z)) {
        g.x=x+.5f;g.z=z+.5f;path=true;break;
    }
    assert(path);
    for(int i=0;i<32;i++)step((Controls){0});
    assert(g.grove==1);
    for(int i=0;i<22;i++) {
        step((Controls){.zoom=-1,.rise=true});
        assert(g.overlay_sfx!=SFX_CAMERA_CLOSE);
    }
    init();
    Controls in={.zoom=-1,.rise=true};
    int hits=0;
    for(int i=0;i<58;i++) {
        step(in);
        hits+=g.overlay_sfx==SFX_CAMERA_CLOSE;
    }
    assert(hits==1);
    for(int i=0;i<22;i++) {
        step((Controls){.zoom=1,.camera_hold=true});
        assert(g.overlay_sfx!=SFX_CAMERA_CLOSE);
    }
    step(in);assert(!g.overlay_sfx);
    step((Controls){.camera_hold=true,.rise=true,.shortcut=true});
    assert(a.notice && !g.overlay_sfx);
    step((Controls){.cancel=true,.zoom=-1,.rise=true});
    for(int i=0;i<22;i++) {step(in);assert(g.overlay_sfx!=SFX_CAMERA_CLOSE);}
    for(int i=0;i<22;i++)step((Controls){0});
    a.menu.quiet_camera=true;
    for(int i=0;i<22;i++) {step(in);assert(g.overlay_sfx!=SFX_CAMERA_CLOSE);}
}
// Run the same real turn with every scene and audio combination. Skipping
// the presentation must not consume RNG, lose PP or alter the HP result.
static void battle_options(void) {
    uint32_t rng=0;
    int hp[2]={0};
    for(int mode=0;mode<4;mode++) {
        init();
        a.menu.skip_scene=mode&1;a.menu.quiet_battle=mode&2;
        a.menu.low_hp_alert=true;
        PartyMon lead,wild;
        party_init(&a.party);
        assert(party_generate(&lead,BD_SQUIRTLE,35,81));
        assert(party_generate(&wild,BD_RATTATA,34,73));
        BattleMon raw;
        party_read(&lead,&raw);
        raw.move[0]=BD_WATER_GUN;
        raw.pp[0]=15;
        party_write(&lead,&raw);
        assert(party_add(&a.party,&lead));
        assert(duel_start(&a.duel,p,&g,"Orange",&wild,47));
        a.mode=PLAY_BATTLE;
        Battle *b=&a.duel.battle;
        bool cry=false;
        for(int i=0;i<900 && b->phase==BATTLE_EVENT;i++) {
            step((Controls){0});
            if(g.cry)cry=true;
            if(a.menu.quiet_battle)assert(!g.cry && !g.sfx && !g.overlay_sfx);
        }
        assert(b->phase==BATTLE_CHOICE && cry!=a.menu.quiet_battle);
        uint16_t full=b->mon[0].hp;
        b->mon[0].hp=b->mon[0].max_hp/5+1;
        for(int i=0;i<60;i++) {step((Controls){0});assert(!g.sfx);}
        b->mon[0].hp=b->mon[0].max_hp/5;
        int beeps=0;
        for(int i=0;i<90;i++) {
            step((Controls){0});
            if(g.sfx==SFX_SECOND_PART_OF_ITEMFINDER)beeps++;
        }
        assert(beeps==(a.menu.quiet_battle?0:3));
        b->mon[0].hp=full;
        tap('A');tap('A');
        bool move=false,hit=false;
        for(int i=0;i<1500 && b->phase==BATTLE_EVENT;i++) {
            if(b->event.kind==BE_USED && !b->event.side) {
                move=true;
                assert(b->event.move==BD_WATER_GUN && a.duel.line[0][0]);
                if(a.menu.skip_scene)assert(!a.duel.fx.data && !a.duel.ordering && !a.duel.motion[0]);
                else assert(a.duel.fx.data);
            }
            if(b->event.kind==BE_DAMAGE && b->event.side==1)hit=true;
            step((Controls){0});
            if(a.menu.quiet_battle)assert(!g.cry && !g.sfx && !g.overlay_sfx);
        }
        assert(move && hit && b->phase==BATTLE_CHOICE && b->mon[0].pp[0]==14);
        if(mode)assert(rng==b->rng && hp[0]==b->mon[0].hp && hp[1]==b->mon[1].hp);
        else {rng=b->rng;hp[0]=b->mon[0].hp;hp[1]=b->mon[1].hp;}
    }
}
static void text_speed(void) {
    init();
    Story *s=&a.story;
    s->line=LINE_LAB_HEAL;
    strcpy(s->text,"Pokémon ♀…\nAnother line.\nNext page!");
    story_page(s);
    a.menu.text_rate=TEXT_SLOW;
    assert(story_printing(s));
    for(int i=0;i<4;i++)step((Controls){0});
    assert(s->shown[0]==3 && s->shown[1]==0);
    step((Controls){0});assert(s->shown[0]==5);
    tap('A');assert(!story_printing(s) && s->page_number==1);
    a.menu.quiet_text=true;
    step((Controls){.action=true});assert(!g.sfx && g.sound==SILENT);
    step((Controls){0});assert(story_printing(s) && s->page_number==2);
    tap('B');assert(!story_printing(s) && s->page_number==2);
}
int main(void) {
    memset(cartridge,255,sizeof(cartridge));
    init();menu();items();save_reload();zoom();text_speed();battle_options();
    adventure_free(&a);
    puts("Start menu: chart, card, options, six registrations, shortcuts, sorting, toss, zoom, text, battle presentation and v6 reload");
}