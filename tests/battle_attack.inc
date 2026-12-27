// Direct comparisons for attack-time items. The first side is always the
// attacker. The target holds the item except when using Natural Gift.
enum { HIT_SUB=1, HIT_EMBARGO=2, HIT_ENDURE=4, HIT_HEAL_BLOCK=8, HIT_KNOCKED=16, HIT_PROTECT=32 };

static void attack_row(const char *group,int s,int attacker,int defender,int item,int flags,
                       int move,int factor,int damage,int hp,int max_hp,int random) {
    int d=s^1;
    bool gift=!strcmp(group,"gift");
    int owner=gift?s:d;
    pair(s,attacker);
    b.mon[d].ability=defender;
    b.mon[d].hp=hp;
    b.mon[d].max_hp=max_hp;
    b.mon[owner].item=item;
    b.effect[owner].embargo=!!(flags&HIT_EMBARGO);
    b.effect[d].endured=!!(flags&HIT_ENDURE);
    b.effect[d].heal_block=!!(flags&HIT_HEAL_BLOCK);
    b.effect[d].protected=!!(flags&HIT_PROTECT);
    if (flags&HIT_SUB) b.effect[d].substitute=max_hp/4;
    if (flags&HIT_KNOCKED) b.knocked_off[s][0]=item;
    const BdMove *m=bd_move(move);
    b.move=move;
    b.attack_type=move_type(&b,s,m);
    b.attack_category=m->category;
    int result=0;
    if (gift) {
        b.choice[s].move=b.mon[s].move[0]=move;
        b.choice[s].target=d;
        b.mon[s].pp[0]=m->pp;
        begin_move(&b,s);
        assert(b.step==USE_MOVE);
        execute_move(&b);
        if (b.item) {
            Strike x={.actor=s,.target=d,.item=b.item};
            result=256*(b.attack_type|b.attack_category)+variable_power(&b,m,&x);
        }
    } else if (!strcmp(group,"resist")) {
        result=resist_berry(&b,d,damage,factor,m);
    } else if (!strcmp(group,"survival")) {
        // Supply the exact byte compared with Focus Band's threshold.
        b.rng=random==24?1536:random==25?1600:random==255?15872:1;
        uint32_t seed=b.rng;
        assert(byte_roll(&b)==random);
        uint32_t advanced=b.rng;
        b.rng=seed;
        apply_hit(&b,m,factor,damage);
        assert(b.rng==seed || b.rng==advanced);
        result=2*(b.mon[d].hp*256+b.effect[d].substitute)+(b.rng==advanced);
    } else if (!strcmp(group,"confusion")) {
        // A zero byte forces confusion damage. Level 50 and equal
        // Attack/Defense produce 19 HP in the port. The item comparison
        // starts from that amount in the ROM (see iw_attack.rs).
        b.acting=d;
        b.mon[d].level=50;
        b.mon[d].atk=b.mon[d].def=100;
        b.effect[d].confused=true;
        b.effect[d].confusing=2;
        assert(damage==19);
        b.rng=1;
        bool stopped=self_blocked(&b,d,m);
        assert(stopped);
        result=b.mon[d].hp*256+b.effect[d].substitute;
    } else if (!strcmp(group,"trigger")) {
        b.damage=damage;
        hit_items(&b,d,factor,fixed_damage(m->effect));
        result=stat_result(d);
    } else {
        // These checks run after damage has already been applied. Damage
        // zero and HP zero distinguish a decoy hit from a lethal hit.
        b.damage=damage;
        hit_items(&b,d,factor,false);
        retaliation_berry(&b,s,d,m);
        result=((b.mon[s].hp*256+b.mon[d].hp)*16+b.effect[d].stage[DEF]+7)*16+
               b.effect[d].stage[SPD]+7;
    }
    bool consumed=item && !b.mon[owner].item;
    assert(b.lost_item[owner][0]==(consumed?item:0));
    if (consumed) result=-1-result;
    printf("%s %d %d %d %d %d %d %d %d %d %d %d %d %d | %d\n",group,s,attacker,defender,
           item,flags,move,m->type|m->category,m->effect,factor,damage,hp,max_hp,random,result);
}

#define HIT_COUNT(x) (int)(sizeof(x)/sizeof(*(x)))
static void resistance_checks(int s) {
    static const int hits[][2]={
        {BAG_OCCA_BERRY,BD_EMBER},{BAG_PASSHO_BERRY,BD_WATER_GUN},
        {BAG_WACAN_BERRY,BD_THUNDERSHOCK},{BAG_RINDO_BERRY,BD_VINE_WHIP},
        {BAG_YACHE_BERRY,BD_ICE_BEAM},{BAG_CHOPLE_BERRY,BD_MACH_PUNCH},
        {BAG_KEBIA_BERRY,BD_POISON_STING},{BAG_SHUCA_BERRY,BD_EARTHQUAKE},
        {BAG_COBA_BERRY,BD_GUST},{BAG_PAYAPA_BERRY,BD_PSYCHIC_M},
        {BAG_TANGA_BERRY,BD_BUG_BITE},{BAG_CHARTI_BERRY,BD_ROCK_THROW},
        {BAG_KASIB_BERRY,BD_SHADOW_BALL},{BAG_HABAN_BERRY,BD_DRAGON_CLAW},
        {BAG_COLBUR_BERRY,BD_BITE},{BAG_BABIRI_BERRY,BD_METAL_CLAW},
        {BAG_CHILAN_BERRY,BD_TACKLE},{BAG_ROSELI_BERRY,BD_FAIRY_WIND},
        // Enigma has the same parameter as Yache but heals after the hit.
        {BAG_ENIGMA_BERRY,BD_ICE_BEAM}
    };
    static const int modes[][5]={
        {5,93,0,0,0},{10,93,0,0,0},{20,93,0,0,0},{40,407,0,0,0},
        {20,0,0,0,0},{20,1,0,0,0},{20,3,0,BD_RIPEN,0},{20,79,0,BD_RIPEN,0},
        {20,93,BD_UNNERVE,0,0},{20,93,0,0,HIT_EMBARGO},
        {20,93,0,0,HIT_SUB},{20,93,BD_INFILTRATOR,0,HIT_SUB}
    };
    for (int j=0;j<HIT_COUNT(hits);j++) {
        int item=hits[j][0],move=hits[j][1];
        for (int k=0;k<HIT_COUNT(modes);k++) {
            const int *a=modes[k];
            attack_row("resist",s,a[2]?a[2]:BD_ILLUMINATE,a[3]?a[3]:BD_ILLUMINATE,
                       item,a[4],move,a[0],a[1],100,100,0);
        }
        attack_row("resist",s,BD_ILLUMINATE,BD_ILLUMINATE,item,0,
                   move==BD_EMBER?BD_WATER_GUN:BD_EMBER,20,93,100,100,0);
    }
    // Struggle uses the special typeless branch of BattleCommand_Stab.
    attack_row("resist",s,BD_ILLUMINATE,BD_ILLUMINATE,BAG_CHILAN_BERRY,0,BD_STRUGGLE,10,77,100,100,0);
    static const int bypass[][2]={{BAG_CHILAN_BERRY,BD_HYPER_VOICE},{BAG_TANGA_BERRY,BD_BUG_BUZZ},
        {BAG_COLBUR_BERRY,BD_SNARL},{BAG_KASIB_BERRY,BD_SPECTRAL_THIEF},{BAG_PAYAPA_BERRY,BD_EERIE_SPELL}};
    for (int j=0;j<HIT_COUNT(bypass);j++) {
        int item=bypass[j][0];
        attack_row("resist",s,BD_ILLUMINATE,BD_ILLUMINATE,item,HIT_SUB,bypass[j][1],
                   item==BAG_CHILAN_BERRY?10:20,77,100,100,0);
    }
}

static void survival_checks(int s) {
    static const int modes[][6]={
        {100,100,99,0,0,0},{100,100,100,0,0,0},{100,100,101,0,0,0},{99,100,101,0,0,0},
        {1,1,1,0,0,0},{256,256,257,0,0,0},{100,100,101,HIT_EMBARGO,0,0},
        {100,100,101,HIT_ENDURE,0,0},{10,100,15,HIT_SUB,0,0},{10,100,15,HIT_SUB|HIT_ENDURE,0,0},
        {100,100,101,HIT_SUB,0,0},{10,100,15,HIT_SUB,0,BD_FALSE_SWIPE},
        {100,100,101,0,0,BD_FALSE_SWIPE},{100,100,101,HIT_SUB,BD_INFILTRATOR,0},{100,100,101,HIT_SUB,0,BD_HYPER_VOICE}
    };
    static const int rolls[]={0,24,25,255};
    for (int k=0;k<HIT_COUNT(modes);k++) {
        const int *a=modes[k];
        int ab=a[4]?a[4]:BD_ILLUMINATE;
        int move=a[5]?a[5]:BD_TACKLE;
        attack_row("survival",s,ab,BD_ILLUMINATE,BAG_FOCUS_SASH,a[3],move,10,a[2],a[0],a[1],0);
        int draws=a[3]&(HIT_ENDURE|HIT_EMBARGO)?1:HIT_COUNT(rolls);
        for (int j=0;j<draws;j++)
            attack_row("survival",s,ab,BD_ILLUMINATE,BAG_FOCUS_BAND,a[3],move,10,a[2],a[0],a[1],rolls[j]);
    }
    // Compare both HP and the number of RNG draws. Sturdy stops the
    // Band check on lethal hits only, and checks the raw Substitute flag.
    for (int n=99;n<=101;n++)
        attack_row("survival",s,BD_ILLUMINATE,BD_STURDY,BAG_FOCUS_BAND,0,BD_TACKLE,10,n,100,100,24);
    attack_row("survival",s,BD_INFILTRATOR,BD_STURDY,BAG_FOCUS_BAND,HIT_SUB,BD_TACKLE,10,101,100,100,25);
    attack_row("survival",s,BD_ILLUMINATE,BD_STURDY,BAG_FOCUS_SASH,0,BD_TACKLE,10,101,100,100,0);
    attack_row("survival",s,BD_ILLUMINATE,BD_STURDY,BAG_FOCUS_SASH,HIT_SUB,BD_HYPER_VOICE,10,101,100,100,0);
    attack_row("survival",s,BD_INFILTRATOR,BD_STURDY,BAG_FOCUS_SASH,HIT_SUB,BD_TACKLE,10,101,100,100,0);
}

static void confusion_checks(int s) {
    static const int cases[][3]={{1,1,0},{18,18,0},{19,19,0},{20,20,0},{18,19,0},
                                 {18,18,HIT_SUB},{18,18,HIT_EMBARGO}};
    for (int j=0;j<HIT_COUNT(cases);j++) for (int band=0;band<=1;band++) {
        int item=band?BAG_FOCUS_BAND:BAG_FOCUS_SASH;
        attack_row("confusion",s,BD_ILLUMINATE,BD_ILLUMINATE,item,cases[j][2],BD_TACKLE,
                   10,19,cases[j][0],cases[j][1],0);
    }
}

static void triggered_stats(int s) {
    static const int items[][2]={{BAG_WEAKNESS_POLICY,BD_EMBER},{BAG_ABSORB_BULB,BD_WATER_GUN},
        {BAG_LUMINOUS_MOSS,BD_WATER_GUN},{BAG_CELL_BATTERY,BD_THUNDERSHOCK},{BAG_SNOWBALL,BD_ICE_BEAM}};
    static const int modes[][5]={
        {0,0,10,17,83},{0,0,20,17,83},{0,0,20,0,83},{0,0,20,100,0},
        {BD_SIMPLE,0,20,17,83},{BD_CONTRARY,0,20,17,83},{0,HIT_EMBARGO,20,17,83}
    };
    for (int i=0;i<HIT_COUNT(items);i++) {
        for (int k=0;k<HIT_COUNT(modes);k++) {
            const int *a=modes[k];
            attack_row("trigger",s,BD_ILLUMINATE,a[0]?a[0]:BD_ILLUMINATE,items[i][0],a[1],
                       items[i][1],a[2],a[3],a[4],100,0);
        }
        // An unrelated type and fixed damage both exercise exclusion paths.
        attack_row("trigger",s,BD_ILLUMINATE,BD_ILLUMINATE,items[i][0],0,BD_SEISMIC_TOSS,
                   20,17,83,100,0);
    }
}

static void reactive_checks(int s) {
    static const int items[]={BAG_ENIGMA_BERRY,BAG_KEE_BERRY,BAG_MARANGABERRY,
                              BAG_JABOCA_BERRY,BAG_ROWAP_BERRY};
    static const int modes[][6]={
        {0,0,0,10,17,83},{0,0,0,20,17,83},{0,0,0,40,57,43},{0,0,0,20,0,83},{0,0,0,20,100,0},
        {BD_UNNERVE,0,0,20,17,83},{BD_MAGIC_GUARD,0,0,20,17,83},{0,BD_RIPEN,0,20,57,43},
        {0,BD_CONTRARY,0,20,17,83},{0,BD_SIMPLE,0,20,17,83},
        {0,0,HIT_HEAL_BLOCK,20,17,83},{0,0,HIT_EMBARGO,20,17,83}
    };
    for (int j=0;j<HIT_COUNT(items);j++) for (int k=0;k<HIT_COUNT(modes);k++) {
        const int *a=modes[k];
        for (int special=0;special<=1;special++)
            attack_row("reactive",s,a[0]?a[0]:BD_ILLUMINATE,a[1]?a[1]:BD_ILLUMINATE,items[j],a[2],
                       special?BD_EMBER:BD_MACH_PUNCH,a[3],a[4],a[5],100,0);
    }
}

static void gift_checks(int s) {
    for (int id=BAG_PECHA_BERRY;id<=BAG_PINKAN_BERRY;id++)
        attack_row("gift",s,BD_ILLUMINATE,BD_ILLUMINATE,id,0,BD_NATURAL_GIFT,10,0,100,100,0);
    static const int extra[][3]={{0,0,0},{BAG_BERRY_JUICE,0,0},{BAG_RED_APRICORN,0,0},
        {BAG_ORAN_BERRY,HIT_EMBARGO,0},{BAG_ORAN_BERRY,HIT_KNOCKED,0},
        {BAG_ORAN_BERRY,HIT_PROTECT,0},{BAG_ORAN_BERRY,0,BD_UNNERVE}};
    for (int j=0;j<HIT_COUNT(extra);j++)
        attack_row("gift",s,BD_ILLUMINATE,extra[j][2]?extra[j][2]:BD_ILLUMINATE,
                   extra[j][0],extra[j][1],BD_NATURAL_GIFT,10,0,100,100,0);
}

static void attack_cases(int s) {
    resistance_checks(s);
    survival_checks(s);
    confusion_checks(s);
    triggered_stats(s);
    reactive_checks(s);
    gift_checks(s);
}
#undef HIT_COUNT
