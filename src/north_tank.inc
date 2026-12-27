// data/events/incubator_berries.asm, in nature stat order. Each strength
// is in 0..5, so all five fit in one cartridge halfword.
#define BERRY(item,a,d,s,x,y) [BAG_##item-BAG_PECHA_BERRY]=((a)|((d)<<3)|((s)<<6)|((x)<<9)|((y)<<12))
static const uint16_t incubator_flavors[]={
    BERRY(PECHA_BERRY,0,0,1,0,0),
    BERRY(CHERI_BERRY,1,0,0,0,0),
    BERRY(ASPEAR_BERRY,0,1,0,0,0),
    BERRY(RAWST_BERRY,0,0,0,0,1),
    BERRY(PERSIM_BERRY,1,1,1,1,1),
    BERRY(CHESTO_BERRY,0,0,0,1,0),
    BERRY(LUM_BERRY,1,1,1,1,1),
    BERRY(LEPPA_BERRY,1,1,1,1,1),
    BERRY(ORAN_BERRY,1,1,1,1,1),
    BERRY(SITRUS_BERRY,1,1,1,1,0),
    BERRY(FIGY_BERRY,2,0,0,0,0),
    BERRY(WIKI_BERRY,0,1,0,2,0),
    BERRY(MAGO_BERRY,0,0,2,0,0),
    BERRY(AGUAV_BERRY,0,0,0,0,2),
    BERRY(IAPAPA_BERRY,0,2,0,0,0),
    BERRY(POMEG_BERRY,1,0,1,0,1),
    BERRY(KELPSY_BERRY,0,1,0,1,1),
    BERRY(QUALOT_BERRY,1,1,1,0,0),
    BERRY(HONDEW_BERRY,1,0,0,1,1),
    BERRY(GREPA_BERRY,0,1,1,1,0),
    BERRY(TAMATO_BERRY,3,0,0,1,0),
    BERRY(OCCA_BERRY,2,0,1,0,0),
    BERRY(PASSHO_BERRY,0,0,0,2,1),
    BERRY(WACAN_BERRY,0,1,2,0,0),
    BERRY(RINDO_BERRY,1,0,0,0,2),
    BERRY(YACHE_BERRY,0,2,0,1,0),
    BERRY(CHOPLE_BERRY,2,0,0,0,1),
    BERRY(KEBIA_BERRY,0,1,0,2,0),
    BERRY(SHUCA_BERRY,1,0,2,0,0),
    BERRY(COBA_BERRY,1,0,0,0,2),
    BERRY(PAYAPA_BERRY,0,2,1,0,0),
    BERRY(TANGA_BERRY,3,1,0,0,0),
    BERRY(CHARTI_BERRY,1,0,0,3,0),
    BERRY(KASIB_BERRY,0,0,3,1,0),
    BERRY(HABAN_BERRY,0,0,1,0,3),
    BERRY(COLBUR_BERRY,0,3,0,0,1),
    BERRY(BABIRI_BERRY,3,0,0,1,0),
    BERRY(CHILAN_BERRY,0,0,1,3,0),
    BERRY(ROSELI_BERRY,0,0,3,0,1),
    BERRY(LIECHI_BERRY,4,0,4,0,0),
    BERRY(GANLON_BERRY,0,0,1,4,4),
    BERRY(SALAC_BERRY,0,4,4,0,1),
    BERRY(PETAYA_BERRY,4,1,0,0,4),
    BERRY(APICOT_BERRY,1,4,0,4,0),
    BERRY(LANSAT_BERRY,4,4,4,0,0),
    BERRY(STARF_BERRY,4,4,1,1,1),
    BERRY(KEE_BERRY,4,1,1,4,1),
    BERRY(MARANGABERRY,1,1,4,1,4),
    BERRY(ENIGMA_BERRY,5,0,0,1,0),
    BERRY(MICLE_BERRY,0,0,1,5,0),
    BERRY(CUSTAP_BERRY,0,0,5,0,1),
    BERRY(JABOCA_BERRY,0,1,0,0,5),
    BERRY(ROWAP_BERRY,1,5,0,0,0),
    BERRY(EGGANT_BERRY,0,0,0,4,0),
    BERRY(NIONIO_BERRY,0,3,0,3,0),
    BERRY(HOPO_BERRY,0,0,0,0,0),
    BERRY(PUMKIN_BERRY,0,4,0,0,0),
    BERRY(REPED_BERRY,4,0,0,0,0),
    BERRY(YAGO_BERRY,0,0,0,0,4),
    BERRY(DRASH_BERRY,0,0,4,0,0),
    BERRY(RAZZ_BERRY,1,0,0,1,0),
    BERRY(BLUK_BERRY,0,0,1,1,0),
    BERRY(NANAB_BERRY,0,0,1,0,1),
    BERRY(WEPEAR_BERRY,0,1,0,0,1),
    BERRY(PINAP_BERRY,1,1,0,0,0),
    BERRY(CORNN_BERRY,0,0,1,2,0),
    BERRY(MAGOST_BERRY,0,0,2,0,1),
    BERRY(RABUTA_BERRY,0,1,0,0,2),
    BERRY(NOMEL_BERRY,1,2,0,0,0),
    BERRY(SPELON_BERRY,4,0,0,1,0),
    BERRY(PAMTRE_BERRY,0,0,1,4,0),
    BERRY(WATMEL_BERRY,0,0,4,0,1),
    BERRY(DURIN_BERRY,0,1,0,0,4),
    BERRY(BELUE_BERRY,1,4,0,0,0),
    BERRY(STRIB_BERRY,3,0,0,0,3),
    BERRY(ZUKIHO_BERRY,3,0,3,0,0),
    BERRY(NUTPEA_BERRY,1,1,1,1,1),
    BERRY(RAOK_BERRY,1,1,1,1,1),
    BERRY(GARIC_BERRY,0,0,0,3,3),
    BERRY(POTOTO_BERRY,0,3,3,0,0),
    BERRY(PINKAN_BERRY,0,0,0,0,0),
};
#undef BERRY
_Static_assert(IS_COUNT(incubator_flavors)==BAG_PINKAN_BERRY-BAG_PECHA_BERRY+1,"berry log");
static bool north_fish(const PartyMon *m) {
    return m && !party_is_egg(m) && party_species(m)==BD_MAGIKARP;
}
void north_observe(Adventure *a,const PartyMon *m,bool caught) {
    if(!a || !north_fish(m))return;
    int pattern=m->bytes[PM_FORM]&PARTY_FORM_MASK;
    a->north.seen[pattern>>3]|=1u<<(pattern&7);
    if(caught)a->north.caught[pattern>>3]|=1u<<(pattern&7);
}
void north_record(Adventure *a) {
    if(!a)return;
    for(int i=0;i<party_count(&a->party);i++)north_observe(a,party_peek(&a->party,i),true);
    // A full-party catch is only copied to the reserved box slot after
    // the nickname prompt. The caught record remains in Battle until then.
    const Battle *b=&a->duel.battle;
    if(b->boxed && b->result==BATTLE_CAUGHT && !a->duel.practice && !a->duel.demo)
        north_observe(a,&b->wild,true);
}
int north_patterns(const uint8_t map[4]) {
    int count=0;
    for(int i=0;i<4;i++)for(unsigned bits=map[i];bits;bits&=bits-1)count++;
    return count;
}
static int north_inches(const BattleMon *m) {
    int sum=0;
    for(int i=0;i<6;i++)sum+=m->iv[i];
    return 12+sum/2;
}
static void tank_exp(NorthStory *n,uint32_t exp) {
    n->growth[0]=exp>>16;n->growth[1]=exp>>8;n->growth[2]=exp;
}
void north_step(Adventure *a) {
    if(!a || !north_occupied(&a->north))return;
    // One EXP per daycare step, independent of menu refreshes. Use the
    // current training cap, as the bag does. Never lower over-cap EXP.
    unsigned cap=progression_cap(a);
    uint32_t exp=north_growth(&a->north);
    if(exp<bd_xp(BD_MAGIKARP,cap))tank_exp(&a->north,exp+1);
}
static bool tank_read(const NorthStory *n,PartyMon *raw,BattleMon *m) {
    if(!north_occupied(n) || !boxes_decode(raw,n->tank) || !north_fish(raw))return false;
    party_read(raw,m);
    unsigned prev=m->level;
    m->exp=north_growth(n);
    while(m->level<BD_LEVEL_CAP && m->exp>=bd_xp(BD_MAGIKARP,m->level+1))m->level++;
    if(m->level>prev) {
        // FillMoves only considers newly reached levels. At four moves
        // the oldest slot rolls off together with its PP-Up bits.
        uint16_t moves[32];
        raw->bytes[PM_LEVEL]=m->level;
        unsigned count=growth_moves(raw,prev,false,moves,IS_COUNT(moves));
        for(unsigned i=0;i<count && i<IS_COUNT(moves);i++) {
            int k=0;
            while(k<4 && m->move[k])k++;
            if(k==4) {
                memmove(m->move,m->move+1,3*sizeof(m->move[0]));
                memmove(raw->index+2*PM_MOVES,raw->index+2*(PM_MOVES+1),6);
                memmove(raw->bytes+PM_PP,raw->bytes+PM_PP+1,3);
                k=3;
            }
            m->move[k]=moves[i];
            raw->bytes[PM_PP+k]=0;
        }
    }
    battle_recalc(m);m->hp=m->max_hp;m->status=0;
    for(int i=0;i<4;i++) {
        const BdMove *move=bd_move(m->move[i]);
        m->pp[i]=move?party_boosted_pp(move->pp,raw->bytes[PM_PP+i]>>6):0;
    }
    party_write(raw,m);
    return true;
}
static IslandLine tank_deposit(Adventure *a,int slot) {
    Party *p=&a->party;
    NorthStory *n=&a->north;
    PartyMon *m=party_at(p,slot);
    if(!m)return ISLE_IncubatorCancelledText;
    if(!north_fish(m))return ISLE_IncubatorOnlyMagikarpText;
    if(!north_healthy(p,slot))return ISLE_IncubatorLastHealthyMonText;
    BattleMon b;
    party_read(m,&b);
    if(bag_is_mail(b.item))return ISLE_IncubatorRemoveMailText;
    uint8_t record[BOX_RECORD_SIZE];
    if(north_occupied(n) || !boxes_encode(record,m))return ISLE_IncubatorCorruptText;
    north_observe(a,m,true);
    memcpy(n->tank,record,sizeof(record));tank_exp(n,b.exp);
    memmove(m,m+1,(p->count-slot-1)*sizeof(*m));
    p->count--;p->species[p->count]=0xff;
    p->slot[p->count]=(PartyMon){0};
    party_reconcile(p);
    return ISLE_IncubatorDepositedText;
}
static IslandLine tank_withdraw(Adventure *a) {
    NorthStory *n=&a->north;
    PartyMon raw;
    BattleMon m;
    if(!tank_read(n,&raw,&m))return ISLE_IncubatorCorruptText;
    if(!party_add(&a->party,&raw))return ISLE_IncubatorPartyFullText;
    memset(n->tank,0,sizeof(n->tank));tank_exp(n,0);
    return ISLE_IncubatorWithdrawnText;
}
static IslandLine tank_feed(Adventure *a,unsigned berry) {
    unsigned row=berry-BAG_PECHA_BERRY;
    PartyMon raw;
    BattleMon m;
    if(row>=IS_COUNT(incubator_flavors) || !tank_read(&a->north,&raw,&m))
        return ISLE_IncubatorCorruptText;
    bool changed=false,liked=false;
    unsigned fav=m.nature/5,avoid=m.nature%5;
    for(unsigned i=0;i<5;i++) {
        unsigned power=(incubator_flavors[row]>>(i*3))&7;
        if(m.nature<25 && fav!=avoid) {
            if(i==avoid)power=0;
            if(i==fav && power) {power*=2;liked=true;}
        }
        if(power && m.iv[i+1]<31) {
            changed=true;
            unsigned iv=m.iv[i+1]+power;
            m.iv[i+1]=iv>31?31:iv;
        }
    }
    if((changed || berry==BAG_HOPO_BERRY || berry==BAG_PINKAN_BERRY) && m.iv[0]<31) {
        m.iv[0]++;changed=true;
    }
    // An unhelpful flavor still spends one berry. Never remove the berry
    // if encoding fails or if the player backed out of the selection.
    uint8_t record[BOX_RECORD_SIZE];
    if(changed) {
        party_write(&raw,&m);
        if(!boxes_encode(record,&raw))return ISLE_IncubatorCorruptText;
    }
    if(!bag_remove(&a->bag,berry,1))return ISLE_IncubatorCorruptText;
    if(!changed)return ISLE_IncubatorNoEffectText;
    memcpy(a->north.tank,record,sizeof(record));
    return liked?ISLE_IncubatorLovedText:ISLE_IncubatorGrewText;
}
