#include "adventure.h"
#include <math.h>
#include <string.h>

static int cycle(int i,int step,int count) {
    if(count<1)return 0;
    return (i+(step%count)+count)%count;
}
static uint32_t next_seed(Adventure *a) {
    a->seed=1664525u*a->seed+1013904223u;
    return a->seed;
}

uint16_t practice_stone(uint16_t species) {
    return bd_mega_item(species);
}
static bool make_rental(PartyMon *m,unsigned id,uint16_t item,const uint16_t moves[4]) {
    if(!party_generate(m,id,100,42u*id+1))return false;
    m->bytes[PM_PERSONALITY]=0;
    BattleMon raw;
    party_read(m,&raw);
    memset(raw.iv,31,sizeof(raw.iv));
    raw.ev[0]=6;raw.ev[3]=252;
    raw.ev[raw.atk>raw.spa?1:4]=252;
    raw.item=item;
    if(moves)for(int j=0;j<4;j++) {
        const BdMove *mv=bd_move(moves[j]);
        if(!mv)return false;
        raw.move[j]=mv->id;raw.pp[j]=mv->pp;
    }
    battle_recalc(&raw);
    raw.hp=raw.max_hp;
    party_write(m,&raw);
    return true;
}

const Trainer *practice_trainer(const Practice *p) {
    return p->format<=TEST_DOUBLE?trainer_at(p->trainer[p->format]):NULL;
}
const char *practice_format(unsigned format) {
    static const char *const labels[]={"Single battle","Double battle","Wild battle","Wild doubles","Wild Mega","Safari"};
    return format<TEST_FORMATS?labels[format]:"Practice";
}
static void refresh(Adventure *a) {
    Practice *p=&a->practice;
    const Trainer *tr=practice_trainer(p);
    if(tr) {
        trainer_party(p->trainer[p->format],&p->opponent,a->seed);
        return;
    }
    party_init(&p->opponent);
    for(int n=0;n<1+(p->format==TEST_PAIR);n++) {
        PartyMon m;
        if(!party_generate(&m,p->wild[n],p->level,7+n+p->wild[n]*151u))continue;
        if(p->format==TEST_BOSS)party_set_item(&m,practice_stone(p->wild[n]));
        party_add(&p->opponent,&m);
    }
}
static void set_format(Adventure *a,int dir) {
    Practice *p=&a->practice;
    bool was_safari=p->format==TEST_SAFARI;
    p->format=cycle(p->format,dir,TEST_FORMATS);
    // Changing the Safari target should leave the regular wild pair alone.
    if(was_safari!=(p->format==TEST_SAFARI)) {
        unsigned id=p->wild[0];
        p->wild[0]=p->reserve_wild;
        p->reserve_wild=id;
    }
    if(p->format==TEST_BOSS && !practice_stone(p->wild[0]) && p->wild[0]!=BD_MARSHADOW)
        p->wild[0]=BD_GENGAR;
    refresh(a);
}

void practice_enter(Adventure *a,Game *g) {
    Practice *p=&a->practice;
    *p=(Practice){.active=true,.trainer={TRAINER_BLUE,TRAINER_BLUE_RED},
        .wild={BD_RATTATA,BD_PIDGEY},.reserve_wild=BD_RHYHORN,.demo_move=BD_FLAMETHROWER,.level=50,.target=1,.use_mega=true};
    a->mode=PLAY_PRACTICE;
    static const uint16_t starters[][6]={
        {BD_CHARIZARD,BD_CHARIZARDITE_X,BD_FLAMETHROWER,BD_DRAGON_CLAW,BD_EARTHQUAKE,BD_PROTECT},
        {BD_BLASTOISE,BD_BLASTOISINITE,BD_WATER_PULSE,BD_ICE_BEAM,BD_SURF,BD_PROTECT},
        {BD_VENUSAUR,BD_VENUSAURITE,BD_GIGA_DRAIN,BD_SLUDGE_BOMB,BD_SLEEP_POWDER,BD_PROTECT},
        {BD_PIKACHU,BD_LIGHT_BALL,BD_THUNDERBOLT,BD_QUICK_ATTACK,BD_IRON_TAIL,BD_THUNDER_WAVE},
        {BD_GENGAR,BD_GENGARITE,BD_SHADOW_BALL,BD_DAZZLING_GLEAM,BD_HYPNOSIS,BD_DESTINY_BOND},
        {BD_LUCARIO,BD_LUCARIONITE,BD_AURA_SPHERE,BD_DARK_PULSE,BD_DRAGON_PULSE,BD_PROTECT}
    };
    party_init(&p->roster);
    for(int i=0;i<6;i++) {
        PartyMon m;
        if(make_rental(&m,starters[i][0],starters[i][1],starters[i]+2))party_add(&p->roster,&m);
    }
    g->sfx=SFX_MENU;
    g->cue=MUSIC_LAB;
    refresh(a);
}

static void supply(Bag *bag) {
    bag_init(bag);
    // Keep regular pocket limits. Include the standard Ball and remedies
    // first, then fill from the source battle-use menu classifications.
    static const uint16_t basics[]={BAG_POKE_BALL,BAG_ULTRA_BALL,BAG_QUICK_BALL,BAG_POTION,
        BAG_FULL_RESTORE,BAG_REVIVE,BAG_FULL_HEAL,BAG_MAX_ETHER,BAG_X_ATTACK,BAG_X_SP_ATK};
    for(unsigned i=0;i<sizeof(basics)/sizeof(*basics);i++)bag_add(bag,basics[i],5);
    for(unsigned i=0;i<bag_num_items();i++) {
        const BagItem *it=bag_at(i);
        if((it->battle_menu || it->pocket==BAG_BALLS) && !bag_quantity(bag,it->id))
            bag_add(bag,it->id,3);
    }
    bag_add(bag,BAG_MEGA_CHARM,1);
}
// Field trials are explicitly temporary. They never write changes back to
// the rental editor, and start with a fresh inventory and PC every time.
void practice_leave_field(Adventure *a,Game *g) {
    Practice saved=a->practice;
    unsigned best=a->islands.best,race=a->islands.wave_best;
    IslandClock clock=g->clock;
    uint32_t seed=a->seed;
    bool muted=g->mute_music;
    adventure_free(a);
    field_reset(g);
    g->clock=clock;
    g->mute_music=muted;
    adventure_init(a,g,seed);
    a->practice=saved;
    a->practice.field_test=false;
    a->mode=PLAY_PRACTICE;
    g->cue=MUSIC_LAB;
    g->sfx=SFX_SHUT_DOWN_PC;
    if(saved.screen==TEST_GAMES) {
        // Records last until B returns to the title. Never touch FlashRAM.
        a->islands.best=best;
        a->islands.wave_best=race;
        g->cue=MUSIC_MIKAN_ISLAND;
        g->sfx=SFX_READ_TEXT_2;
    }
    refresh(a);
}
static void copy_team(Adventure *a,Game *g,unsigned level) {
    a->party=a->practice.roster;
    pack_init(&a->pack,&a->party,&a->bag);
    for(int i=0;i<a->party.count;i++) {
        PartyMon *m=&a->party.slot[i];
        BattleMon raw;
        party_read(m,&raw);
        raw.level=level;
        raw.exp=bd_xp(raw.species,raw.level);
        battle_recalc(&raw);
        raw.hp=raw.max_hp;
        party_write(m,&raw);
        party_owner(m,a->name,a->trainer,true,island_period(&g->clock),2);
    }
}
static void field_trial(Adventure *a,Game *g) {
    Practice *p=&a->practice;
    p->field_test=true;
    a->mode=PLAY_FIELD;
    a->quick=a->mom=a->mission=a->prima=a->dex=true;
    a->exp_share=true;
    a->rewards.money=3000;
    g->cue=0;
    field_arrive(g,p->screen==TEST_GAMES?MILLSWEET:ROUTE);
    copy_team(a,g,p->level);
    a->starter=party_species(a->party.slot);
    for(int i=0;i<a->party.count;i++)dex_see(&a->book,party_species(&a->party.slot[i]),true);
    bag_init(&a->bag);
    static const uint16_t tools[]={
        BAG_SEA_MAP,BAG_BAMBOO_ROD,BAG_GOOD_ROD,BAG_SUPER_ROD,BAG_ITEMFINDER,
        BAG_SHELL_BOX,BAG_EXP_SHARE,BAG_TM_FALSE_SWIPE,
        // Try field actions without changing story progress or owned discs.
        BAG_TM_DIG,BAG_SKATEBOARD
    };
    static const uint16_t kit[]={
        BAG_POKE_BALL,BAG_ULTRA_BALL,BAG_MASTER_BALL,BAG_QUICK_BALL,BAG_LURE_BALL,
        BAG_POTION,BAG_FULL_RESTORE,BAG_REVIVE,BAG_MAX_ETHER,BAG_FULL_HEAL,
        BAG_RARE_CANDY,BAG_EXP_CANDY_S,BAG_EXP_CANDY_XL,BAG_ABILITY_UP,BAG_ABILITY_PLUS,
        BAG_ADAMANT_MINT,BAG_MODEST_MINT,BAG_WATER_STONE,BAG_FIRE_STONE,
        BAG_LEAF_STONE,BAG_THUNDERSTONE,BAG_MOON_STONE,BAG_LURE,BAG_MAX_REPEL,
        BAG_ORAN_BERRY,BAG_SITRUS_BERRY,BAG_LUCKY_EGG,BAG_AMULET_COIN,BAG_EVERSTONE,
        BAG_HEART_SCALE,BAG_GOLD_CAP,BAG_SILVER_CAP,BAG_SACRED_ASH
    };
    for(unsigned i=0;i<sizeof(tools)/sizeof(*tools);i++)bag_add(&a->bag,tools[i],1);
    if(p->use_mega)bag_add(&a->bag,BAG_MEGA_CHARM,1);
    adventure_test_hms(&a->bag);
    if(!collected(g,V_BOX)) {
        g->taken|=UINT64_C(1)<<V_BOX;
        g->found++;
    }
    for(unsigned i=0;i<sizeof(kit)/sizeof(*kit);i++)bag_add(&a->bag,kit[i],10);
    PartyMon sample;
    if(party_generate(&sample,BD_CHARMANDER,15,next_seed(a))) {
        party_set_item(&sample,0);
        boxes_store(&a->boxes,&sample);
        dex_see(&a->book,BD_CHARMANDER,true);
    }
    if(party_generate(&sample,BD_EEVEE,12,next_seed(a))) {
        party_set_item(&sample,0);
        boxes_store(&a->boxes,&sample);
        dex_see(&a->book,BD_EEVEE,true);
    }
    if(party_generate(&sample,BD_CATERPIE,CARE_EGG_LEVEL,next_seed(a)) && care_make_egg(&sample,false)) {
        sample.bytes[PM_HAPPINESS]=1;
        boxes_store(&a->boxes,&sample);
    }
    a->notice="Field trial. Use the PC to return to practice. Trial catches are temporary.";
}

static void start(Adventure *a,Game *g) {
    Practice *p=&a->practice;
    const Trainer *tr=practice_trainer(p);
    uint32_t seed=next_seed(a);
    refresh(a);
    supply(&a->bag);
    copy_team(a,g,tr?tr->level:p->level);
    Duel *d=&a->duel;
    if(tr) {
        if(!duel_trainer(d,&a->pack,g,a->name,tr,&p->opponent,seed))return;
    } else if(p->format==TEST_SAFARI) {
        if(!duel_safari(d,&a->pack,g,a->name,party_peek(&p->opponent,0),seed))return;
        d->battle.allow_box=true;
    } else {
        if(!duel_wild_pair(d,&a->pack,g,a->name,party_peek(&p->opponent,0),
                           party_peek(&p->opponent,1),seed))return;
        d->battle.wild_mega=p->format==TEST_BOSS;
        if(d->battle.wild_mega)d->song=MUSIC_MARSHADOW_BATTLE;
        else if(!d->battle.doubles)d->song=duel_special_music(p->wild[0],d->song);
        d->battle.allow_box=true; // catches are previewed, then released when leaving practice
    }
    d->practice=true;
    progression_prepare(a);
    // Start behind the closed wipe. Practice has no field map loaded.
    unsigned card=duel_card(tr);
    if(card)a->transition=duel_transition_seconds(d,false)-
                          (card==DUEL_ROCKET?DUEL_ROCKET_CUT:DUEL_VS_CUT);
    d->battle.mega_key[0]=p->use_mega && !d->battle.safari.active;
    d->battle.environment=BENV_GRASS;
    a->mode=PLAY_BATTLE;
    g->cue=d->song;
}
void practice_finish(Adventure *a,Game *g) {
    Practice *p=&a->practice;
    p->screen=TEST_RESULTS;
    p->result=a->duel.battle.result;
    a->mode=PLAY_PRACTICE;
    g->cue=p->result==BATTLE_WON?a->duel.song:MUSIC_LAB;
    pack_init(&a->pack,&a->party,&a->bag);
}
void practice_preview(Adventure *a,Game *g) {
    Practice *p=&a->practice;
    a->party=p->roster;
    unsigned near=p->reverse?p->target:p->actor;
    unsigned far=p->reverse?p->actor:p->target;
    if(near)party_swap(&a->party,0,near);
    pack_init(&a->pack,&a->party,&a->bag);
    if(duel_start(&a->duel,&a->pack,g,a->name,&p->roster.slot[far],41)) {
        duel_show_move_from(&a->duel,p->demo_move,p->reverse,!p->reverse);
        p->screen=TEST_FILM;
    }
}
static bool candidate(const Practice *p,int list,unsigned i) {
    if(list==PICK_TRAINER)return trainer_at(i)->doubles==(p->format==TEST_DOUBLE);
    if(list==PICK_ITEM)return !i || bag_at(i-1)->can_hold;
    if(list==PICK_MOVE)return true;
    if(list==PICK_WILD && p->format==TEST_BOSS)return practice_stone(i)!=0;
    return i>0 && i<BD_FIRST_MEGA_POKEMON;
}
static int limit(int list) {
    switch(list) {
        case PICK_TRAINER:return (int)trainer_count();
        case PICK_ITEM:return (int)bag_num_items()+1;
        case PICK_MOVE:return BD_NUM_ATTACKS;
        default:return BD_FIRST_MEGA_POKEMON;
    }
}
int practice_count(const Practice *p) {
    int n=0;
    for(int j=0;j<limit(p->list);j++)n+=candidate(p,p->list,j);
    return n;
}
unsigned practice_key(const Practice *p,int row) {
    for(int j=0;j<limit(p->list);j++) {
        if(!candidate(p,p->list,j) || row--!=0)continue;
        if(p->list==PICK_ITEM)return j?bag_at(j-1)->id:0;
        return j+(p->list==PICK_MOVE);
    }
    return 0;
}
const char *practice_option(const Practice *p,int row) {
    int key=practice_key(p,row);
    static char label[FORM_LABEL_SIZE];
    switch(p->list) {
        case PICK_TRAINER:return trainer_at(key)->name;
        case PICK_ITEM:return key?bag_display_name(key):"No item";
        case PICK_MOVE:return bd_move(key)?bd_move(key)->name:"";
        default:return form_label(key,label);
    }
}
static void open_list(Practice *p,int list,unsigned key) {
    p->screen=TEST_LIST;p->list=list;
    p->row=0;
    for(int j=0,row=0;j<limit(list);j++) {
        if(!candidate(p,list,j))continue;
        unsigned option=list==PICK_ITEM?(j?bag_at(j-1)->id:0):j+(list==PICK_MOVE);
        if(option==key) {p->row=row;break;}
        row++;
    }
    p->first=p->row>3?p->row-3:0;
}
static void accept_list(Adventure *a,Game *g) {
    Practice *p=&a->practice;
    unsigned id=practice_key(p,p->row);
    PartyMon *m=&p->roster.slot[p->member];
    BattleMon raw;
    party_read(m,&raw);
    switch(p->list) {
        case PICK_TRAINER:p->trainer[p->format]=id;break;
        case PICK_WILD:case PICK_PARTNER:
            if(p->format==TEST_BOSS && !practice_stone(id) && id!=BD_MARSHADOW) {
                a->notice="Choose a species with a Mega form.";return;
            }
            p->wild[p->list==PICK_PARTNER]=id;
            break;
        case PICK_SPECIES:
            if(!make_rental(m,id,practice_stone(id),NULL))return;
            g->cry=id;
            break;
        case PICK_ITEM:party_set_item(m,id);break;
        case PICK_MOVE: {
            int slot=p->field-FIELD_MOVE1;
            // Swapping a known move avoids duplicates. Fill any gap on
            // species with fewer than four natural level-up moves.
            for(int j=0;j<slot;j++)if(!raw.move[j]) {slot=j;break;}
            for(int j=0;j<4;j++)if(raw.move[j]==id) {
                if(!raw.move[slot]) {slot=j;break;}
                raw.move[j]=raw.move[slot];raw.pp[j]=raw.pp[slot];
            }
            raw.move[slot]=id;raw.pp[slot]=bd_move(id)->pp;
            party_write(m,&raw);
            break;
        }
    }
    party_reconcile(&p->roster);
    refresh(a);
    p->screen=p->list<=PICK_PARTNER?TEST_LOBBY:TEST_MEMBER;
}

static void change_ability(PartyMon *m,int dir) {
    const BdSpecies *s=bd_species(party_species(m));
    int k=(m->bytes[PM_PERSONALITY]>>5)&3;
    int previous=k>2?0:s->ability[k];
    for(int i=0;i<3;i++) {
        k=cycle(k,dir,3);
        if(s->ability[k]!=BD_NO_ABILITY && s->ability[k]!=previous) {
            m->bytes[PM_PERSONALITY]=(m->bytes[PM_PERSONALITY]&~0x60)|(k<<5);
            break;
        }
    }
}

// Keep the published preview order stable. These IDs also order the
// offline Mega field guide, including the two regional evolutions.
static const uint16_t showcases[]={
    BD_VENUSAUR_MEGA,BD_CHARIZARD_MEGA_X,BD_CHARIZARD_MEGA_Y,BD_BLASTOISE_MEGA,
    BD_BEEDRILL_MEGA,BD_PIDGEOT_MEGA,BD_RAICHU_MEGA_X,BD_RAICHU_MEGA_Y,
    BD_CLEFABLE_MEGA,BD_ALAKAZAM_MEGA,BD_VICTREEBEL_MEGA,BD_SLOWBRO_MEGA,
    BD_GENGAR_MEGA,BD_STARMIE_MEGA,BD_PINSIR_MEGA,BD_GYARADOS_MEGA,
    BD_AERODACTYL_MEGA,BD_DRAGONITE_MEGA,BD_MEWTWO_MEGA_X,BD_MEWTWO_MEGA_Y,
    BD_MEGANIUM_MEGA,BD_FERALIGATR_MEGA,BD_AMPHAROS_MEGA,BD_STEELIX_MEGA,
    BD_SCIZOR_MEGA,BD_HERACROSS_MEGA,BD_SKARMORY_MEGA,BD_HOUNDOOM_MEGA,
    BD_TYRANITAR_MEGA,BD_GARDEVOIR_MEGA,BD_SHARPEDO_MEGA,BD_CAMERUPT_MEGA,
    BD_ALTARIA_MEGA,BD_CHIMECHO_MEGA,BD_LUCARIO_MEGA,BD_LUCARIO_MEGA_Z,
    BD_GALLADE_MEGA,BD_FROSLASS_MEGA,BD_STEELIX_CRYSTAL_MEGA,BD_VICTREEBEL_VALENCIA_MEGA,
    BD_KANGASKHAN_MEGA,BD_AGGRON_MEGA,BD_BANETTE_MEGA,BD_GLALIE_MEGA,
    BD_LATIAS_MEGA,BD_LATIOS_MEGA,BD_MALAMAR_MEGA,BD_BARBARACLE_MEGA,
    BD_DRAGALGE_MEGA,BD_FALINKS_MEGA
};
static const uint16_t special_forms[]={
    BD_LAPRAS_PARTNER,BD_URSALUNA_BLOODMOON,BD_DRATINI_PARTNER,BD_EEVEE_PARTNER,
    BD_PIKACHU_PARTNER,BD_DRAGONAIR_PARTNER,BD_DRAGONITE_PARTNER,BD_ROCKRUFF_OWN_TEMPO,
    BD_LYCANROC_MIDNIGHT,BD_LYCANROC_DUSK,BD_GIMMIGHOUL_ROAMING,BD_MEOWTH_ROCKET,
    BD_ROTOM_HEAT,BD_ROTOM_WASH,BD_ROTOM_FROST,BD_ROTOM_FAN,BD_ROTOM_MOW,
    BD_AEGISLASH_SHIELD,BD_MIMIKYU_BUSTED,BD_CHERRIM_SUNSHINE,BD_MARSHADOW_ZENITH
};
#define RANGE(title,first,last) {title,NULL,first,(last)-(first)+1}
#define LIST(title,ids) {title,ids,0,sizeof(ids)/sizeof(*(ids))}
static const struct { const char *title; const uint16_t *ids; uint16_t first,count; } groups[]={
    LIST("MEGA VIEWER",showcases),
    RANGE("ISLAND FORMS",BD_CATERPIE_VALENCIA,BD_STEELIX_CRYSTAL),
    RANGE("ALOLA",BD_RATTATA_ALOLA,BD_PERSIAN_ALOLA),
    RANGE("GALAR",BD_PONYTA_GALAR,BD_MOLTRES_GALAR),
    RANGE("HISUI",BD_GROWLITHE_HISUI,BD_TYPHLOSION_HISUI),
    RANGE("PALDEA",BD_WOOPER_PALDEA,BD_TAUROS_AQUA),
    LIST("SPECIAL",special_forms),
    // Internal IslandWalker indices. C-Down from the first page jumps
    // directly to the newest group. Keep each range under 100 rows.
    RANGE("IW 001-085",BD_BULBASAUR,BD_DODRIO),
    RANGE("IW 086-170",BD_SEEL,BD_LANTURN),
    RANGE("IW 171-255",BD_PICHU,BD_PELIPPER),
    RANGE("IW 256-342",BD_RALTS,BD_ROTOM),
    RANGE("IW 343-418",BD_FERROSEED,BD_UNOWN)
};
#undef RANGE
#undef LIST
enum { GROUPS=sizeof(groups)/sizeof(*groups) };
unsigned practice_model_count(const Practice *p) {return groups[p->gallery_group].count;}
const char *practice_gallery_title(const Practice *p) {return groups[p->gallery_group].title;}
uint16_t practice_model(const Practice *p,bool evolved) {
    unsigned group=p->gallery_group,slot=p->gallery%practice_model_count(p);
    const uint16_t *ids=groups[group].ids;
    uint16_t id=ids?ids[slot]:groups[group].first+slot;
    return evolved || id<BD_FORM_POKEMON?id:bd_parent_species(id);
}
bool practice_palette_pair(const Practice *p) {
    return practice_model(p,true)<BD_FORM_POKEMON;
}
bool practice_model_shiny(const Practice *p,bool right) {
    return p->gallery_shiny!=(right && practice_palette_pair(p));
}
static void model_gallery(Practice *p,Game *g,Controls c,MenuInput k,float dt) {
    if(k.back) {p->screen=TEST_LOBBY;return;}
    p->pose_time+=dt;
    p->yaw+=dt*2.16f*c.orbit;
    if(c.team!=c.bag) {
        p->gallery_group=cycle(p->gallery_group,c.team?1:-1,GROUPS);
        p->gallery=0;
        p->yaw=p->pose_time=0;
    } else if(k.x)p->gallery=cycle(p->gallery,k.x*(c.hour_step?10:1),practice_model_count(p));
    if(k.y)p->motion=cycle(p->motion,k.y,GALLERY_ACTIONS);
    if(k.z)p->gallery_shiny=!p->gallery_shiny;
    if(k.ok || k.start || k.x || k.y || k.z)p->pose_time=0;
    if(k.ok && p->motion==GALLERY_IDLE)g->cry=practice_model(p,true);
    if(k.start) {p->yaw=0;p->gallery_zoom=!p->gallery_zoom;}
}
static void lobby(Adventure *a,Game *g,MenuInput key) {
    Practice *p=&a->practice;
    if(key.back) {
        // Everything live here is a title-screen rental. Clear all reward
        // and capture scratch before the next story or field session.
        uint32_t seed=a->seed;
        adventure_free(a);
        adventure_init(a,g,seed);
        story_open(a,g);
        g->sfx=SFX_READ_TEXT_2;
        return;
    }
    if(key.start) {start(a,g);return;}
    p->menu=cycle(p->menu,key.y,7);
    if(key.z && p->format!=TEST_SAFARI)p->use_mega=!p->use_mega;
    if(p->menu==5 && key.ok) {
        p->screen=TEST_MODELS;
        p->pose_time=p->yaw=0;
        return;
    }
    if(p->menu==6) {
        if(key.x) {p->level=5+5*cycle(p->level/5-1,key.x,20);refresh(a);}
        if(key.ok)field_trial(a,g);
        return;
    }
    if(p->menu==0) {
        if(key.x)set_format(a,key.x);
        if(key.ok)start(a,g);
    } else if(p->menu==1) {
        const Trainer *tr=practice_trainer(p);
        if(key.ok) {
            if(tr)open_list(p,PICK_TRAINER,p->trainer[p->format]);
            else open_list(p,PICK_WILD,p->wild[0]);
        }
        if(tr && key.x) {
            unsigned index=p->trainer[p->format];
            do index=cycle(index,key.x,trainer_count());
            while(trainer_at(index)->doubles!=(p->format==TEST_DOUBLE));
            p->trainer[p->format]=index;
            refresh(a);
        }
    } else if(p->menu==2 && key.ok) {
        p->screen=TEST_TEAM;
    } else if(p->menu==3 && key.ok)practice_preview(a,g);
    else if(p->menu==4) {
        if(practice_trainer(p)) {
            if(key.ok || key.x)p->use_mega=!p->use_mega;
        } else {
            if(key.x) {p->level=5+5*cycle(p->level/5-1,key.x,20);refresh(a);}
            if(key.ok && p->format==TEST_PAIR)open_list(p,PICK_PARTNER,p->wild[1]);
            else if(key.ok) {p->level=5+5*cycle(p->level/5-1,1,20);refresh(a);}
        }
    }
}

void practice_update(Adventure *a,Game *g,Controls c,MenuInput key,float dt) {
    Practice *p=&a->practice;
    g->time+=dt;
    if(key.ok || key.back || key.start)g->sfx=SFX_READ_TEXT_2;
    else if(key.y || key.x || key.z)g->sfx=SFX_MENU;
    if(p->screen==TEST_GAMES) {
        if(key.back) {lobby(a,g,key);return;}
        p->row=cycle(p->row,key.x?key.x:key.y,ISLAND_GAMES);
        if(!key.ok && !key.start)return;
        if(p->row==GAME_WAVE)trials_wave_open(a,g,a->islands.wave_best);
        else if(p->row==GAME_SHOOT) {
            trials_open(a,g);
            a->trials.best=a->islands.best;
        } else {
            field_trial(a,g);
            a->notice=NULL;
            if(!millsweet_begin(a,g,BAG_BAMBOO_ROD))practice_leave_field(a,g);
        }
        return;
    }
    if(p->screen==TEST_RESULTS) {
        if(key.ok || key.start)start(a,g);
        else if(key.back) {refresh(a);p->screen=TEST_LOBBY;g->cue=MUSIC_LAB;}
        return;
    }
    if(p->screen==TEST_FILM) {
        if(key.back) {p->screen=TEST_LOBBY;return;}
        int dir=key.y*10+key.x;
        if(dir || key.ok || key.z || key.more || c.team) {
            if(c.team)p->reverse=!p->reverse;
            if(dir)p->demo_move=1+cycle(p->demo_move-1,dir,BD_NUM_ATTACKS);
            if(key.z)p->actor=cycle(p->actor,1,6);
            if(key.more)p->target=cycle(p->target,1,6);
            practice_preview(a,g);
        }
        duel_replay_move(&a->duel,dt);
        g->cry=a->duel.cry;g->sfx=a->duel.sfx;g->overlay_sfx=a->duel.overlay_sfx;
        return;
    }
    if(p->screen==TEST_MUSIC) {
        if(key.back) {
            p->screen=TEST_LOBBY;
            g->audition=0;
            g->mute_music=p->prior_mute;
            return;
        }
        p->row=cycle(p->row,8*key.x+key.y,MUSIC_COUNT);
        if(p->row<p->first)p->first=p->row;
        if(p->row>=p->first+8)p->first=p->row-7;
        if(p->first>MUSIC_COUNT-8)p->first=MUSIC_COUNT-8;
        if(key.ok) {
            // Leave the first attack of the selected track unobscured.
            // Scrolling, backing out and mute retain their own cues.
            g->sfx=SFX_NONE;
            g->audition=p->row+1;
            g->replay_music=true;
            g->mute_music=false;
        } else if(key.z || key.more) {
            g->mute_music=!g->mute_music;
            g->sfx=SFX_MENU;
        }
        return;
    }
    if(p->screen==TEST_MODELS) {model_gallery(p,g,c,key,dt);return;}
    if(p->screen==TEST_LOBBY) {
        if(c.team) {
            p->screen=TEST_MODELS;p->pose_time=p->yaw=0;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        } else if(c.bag) {
            p->screen=TEST_MUSIC;
            int cue=island_music(g);
            p->row=cue==MUSIC_NONE?0:cue;
            p->first=p->row/8*8;
            if(p->first>MUSIC_COUNT-8)p->first=MUSIC_COUNT-8;
            p->prior_mute=g->mute_music;
            g->audition=p->row+1;
            g->mute_music=false;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        } else lobby(a,g,key);
        return;
    }
    if(p->screen==TEST_LIST) {
        int n=practice_count(p);
        int dir=key.x*(c.hour_step?50:8)+key.y;
        p->row=cycle(p->row,dir,n);
        if(p->first>p->row)p->first=p->row;
        if(p->first+8<=p->row)p->first=p->row-7;
        if(p->first+8>n)p->first=n>8?n-8:0;
        if(key.back)p->screen=p->list<=PICK_PARTNER?TEST_LOBBY:TEST_MEMBER;
        else if(key.ok)accept_list(a,g);
        return;
    }
    if(p->screen==TEST_TEAM) {
        if(key.back) {p->screen=TEST_LOBBY;return;}
        p->member=cycle(p->member,key.x?key.x:key.y,p->roster.count);
        if(key.z) {
            party_swap(&p->roster,0,p->member);p->member=0;g->sfx=SFX_SWITCH_POKEMON;
        }
        if(key.ok) {p->screen=TEST_MEMBER;p->field=0;p->yaw=0;g->cry=party_species(&p->roster.slot[p->member]);}
        return;
    }
    if(key.back) {p->screen=TEST_TEAM;return;}
    p->yaw+=dt*c.orbit*2.15f;
    p->field=cycle(p->field,key.y,FIELD_COUNT);
    PartyMon *m=&p->roster.slot[p->member];
    BattleMon current;
    party_read(m,&current);
    if(key.z)g->cry=current.species;
    if(c.team) {
        unsigned ratio=bd_species(current.species)->gender;
        if(ratio && ratio<254) {
            m->bytes[PM_FORM]^=PARTY_FEMALE;
            g->sfx=SFX_MENU;
        }
    }
    if(key.ok || key.x) {
        if(p->field==FIELD_SPECIES)open_list(p,PICK_SPECIES,current.species);
        else if(p->field==FIELD_ITEM)open_list(p,PICK_ITEM,current.item);
        else if(p->field==FIELD_ABILITY)change_ability(m,key.x?key.x:1);
        else if(p->field==FIELD_SHINY)m->bytes[PM_PERSONALITY]^=PARTY_SHINY;
        else open_list(p,PICK_MOVE,current.move[p->field-FIELD_MOVE1]);
    }
}
