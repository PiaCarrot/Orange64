// Cases for the optional direct command replay. A negative result encodes
// consumption as -(value+1), so a consumed Lum Berry and a retained berry
// remain distinguishable even if the battler's final status is zero.
#include <assert.h>
#define NCASES(xs) (int)(sizeof(xs)/sizeof(*(xs)))
enum { NO_BLOCK, HEAL_BLOCK, EMBARGO, UNNERVE };

static void holding(int s,int ab,int item,int block,int hp,int max_hp) {
    pair(s,ab);
    b.mon[s].item=item;
    b.mon[s].hp=hp;
    b.mon[s].max_hp=max_hp;
    b.effect[s].heal_block=block==HEAL_BLOCK;
    b.effect[s].embargo=block==EMBARGO;
    if (block==UNNERVE) b.mon[s^1].ability=BD_UNNERVE;
}

static void held_row(const char *kind,int s,int ab,int item,int block,int hp,int max_hp,
                     int x,int y,int result) {
    printf("%s %d %d %d %d %d %d %d %d | %d\n",kind,s,ab,item,block,hp,max_hp,x,y,
           b.mon[s].item?result:-1-result);
}

static void held_recovery(int s) {
    static const int items[]={BAG_LEFTOVERS,BAG_BLACK_SLUDGE,BAG_STICKY_BARB};
    static const int health[][2]={{0,100},{1,13},{1,100},{49,100},{99,100},{100,100},{227,415}};
    static const int types[]={BD_NORMAL,BD_POISON,BD_FLYING};
    for (int i=0;i<NCASES(items);i++) for (int k=0;k<NCASES(health);k++) {
        int item=items[i],hp=health[k][0],max_hp=health[k][1];
        bool late=item==BAG_STICKY_BARB;
        for (int j=0;j<(late?1:NCASES(types));j++) for (int grass=0;grass<(late?1:2);grass++)
        for (int block=NO_BLOCK;block<=EMBARGO;block++) for (int guard=0;guard<=1;guard++) {
            int ab=guard?BD_MAGIC_GUARD:BD_ILLUMINATE;
            holding(s,ab,item,block,hp,max_hp);
            b.effect[s].type[1]=types[j];
            if (grass) b.terrain=BT_GRASSY;
            if (hp) residual_phase(&b,s,late?RT_LATE:RT_EARLY);
            held_row(late?"barb":"recovery",s,ab,item,block,hp,max_hp,types[j],grass,b.mon[s].hp);
        }
    }
}

static void held_orbs(int s) {
    static const int items[]={BAG_FLAME_ORB,BAG_TOXIC_ORB};
    static const int abilities[]={BD_ILLUMINATE,BD_CORROSION,BD_IMMUNITY,BD_PASTEL_VEIL,
                                  BD_WATER_VEIL,BD_LEAF_GUARD,BD_LEVITATE};
    static const int types[]={BD_NORMAL,BD_POISON,BD_STEEL,BD_FIRE,BD_FLYING};
    // Include a preexisting status, plus both weather and terrain blockers.
    for (int i=0;i<NCASES(items);i++) for (int a=0;a<NCASES(abilities);a++)
    for (int j=0;j<NCASES(types);j++) for (int field=0;field<5;field++) {
        int item=items[i],ab=abilities[a],block=field==4?EMBARGO:NO_BLOCK;
        holding(s,ab,item,block,100,100);
        b.effect[s].type[1]=types[j];
        if (field==1) b.weather=BW_SUN;
        if (field==2) b.terrain=BT_MISTY;
        if (field==3) b.mon[s].status=BS_PARALYSIS;
        b.team[s].safeguard=1;
        residual_phase(&b,s,RT_LATE);
        held_row("orb",s,ab,item,block,100,100,types[j],field,b.mon[s].status);
    }
}

static void held_hp(int s) {
    static const int items[]={BAG_ORAN_BERRY,BAG_SITRUS_BERRY,BAG_FIGY_BERRY,BAG_WIKI_BERRY,
                              BAG_MAGO_BERRY,BAG_AGUAV_BERRY,BAG_IAPAPA_BERRY,BAG_BERRY_JUICE};
    static const int abilities[]={BD_ILLUMINATE,BD_RIPEN,BD_GLUTTONY};
    static const int health[][2]={{0,101},{1,1},{1,11},{25,101},{26,101},{50,101},{51,101},{135,540}};
    for (int i=0;i<NCASES(items);i++) for (int a=0;a<NCASES(abilities);a++)
    for (int k=0;k<NCASES(health);k++) for (int block=NO_BLOCK;block<=UNNERVE;block++) {
        int item=items[i],ab=abilities[a],hp=health[k][0],max_hp=health[k][1];
        holding(s,ab,item,block,hp,max_hp);
        eat(&b,s);
        held_row("hpberry",s,ab,item,block,hp,max_hp,0,0,b.mon[s].hp);
    }
}

// Custap checks the same Gluttony threshold, but grants move priority
// and consumes itself before action selection instead of during eat().
static void held_priority(int s) {
    static const int health[][2]={{1,1},{25,101},{26,101},{50,101},{51,101}};
    for (int k=0;k<NCASES(health);k++) for (int gluttony=0;gluttony<=1;gluttony++)
    for (int block=NO_BLOCK;block<=UNNERVE;block++) {
        int ab=gluttony?BD_GLUTTONY:BD_ILLUMINATE,hp=health[k][0],max_hp=health[k][1];
        holding(s,ab,BAG_CUSTAP_BERRY,block,hp,max_hp);
        int result=acceleration(&b,s);
        held_row("custap",s,ab,BAG_CUSTAP_BERRY,block,hp,max_hp,0,0,result);
    }
}

static void held_status(int s) {
    static const int items[]={BAG_PECHA_BERRY,BAG_CHERI_BERRY,BAG_ASPEAR_BERRY,BAG_RAWST_BERRY,
                              BAG_PERSIM_BERRY,BAG_CHESTO_BERRY,BAG_LUM_BERRY,BAG_PUMKIN_BERRY,
                              BAG_REPED_BERRY,BAG_YAGO_BERRY,BAG_DRASH_BERRY};
    static const int statuses[]={0,3,BS_BURN,BS_POISON,BS_POISON|BS_TOXIC,BS_FREEZE,BS_PARALYSIS};
    for (int i=0;i<NCASES(items);i++) for (int j=0;j<NCASES(statuses);j++)
    for (int confuse=0;confuse<=1;confuse++) for (int block=NO_BLOCK;block<=UNNERVE;block++) {
        int item=items[i],ab=BD_ILLUMINATE;
        holding(s,ab,item,block,75,100);
        b.mon[s].status=statuses[j];
        b.effect[s].confused=confuse;
        eat(&b,s);
        held_row("statusberry",s,ab,item,block,75,100,statuses[j],confuse,
                 b.mon[s].status+256*!!b.effect[s].confused);
    }
}

static void held_pp(int s) {
    static const int items[]={BAG_LEPPA_BERRY,BAG_HOPO_BERRY};
    static const int moves[]={BD_SPLASH,BD_PROTECT,BD_FLAMETHROWER,BD_HYPER_BEAM};
    // Restore exhausted slots only. Test first, second and neither slot
    // empty, with both zero and three PP Ups on the second move.
    for (int i=0;i<NCASES(items);i++) for (int j=0;j<NCASES(moves);j++)
    for (int ripen=0;ripen<=1;ripen++) for (int block=NO_BLOCK;block<=UNNERVE;block++)
    for (int ups=0;ups<=3;ups+=3) for (int empty=0;empty<=2;empty++) {
        int ab=ripen?BD_RIPEN:BD_ILLUMINATE,item=items[i];
        holding(s,ab,item,block,75,100);
        Party party={.count=1};
        b.trainer=true;
        b.party=b.enemy=&party;
        party.slot[0].bytes[PM_PP+1]=ups<<6;
        BattleMon *m=b.mon+s;
        m->move[0]=BD_TACKLE;
        m->move[1]=moves[j];
        m->pp[0]=empty==0?0:4;
        m->pp[1]=empty==2?1:0;
        eat(&b,s);
        held_row("ppberry",s,ab,item,block,75,100,moves[j],4*ups+empty,64*m->pp[0]+m->pp[1]);
    }
}

static int stat_result(int s) {
    // Pack the seven stages as nibbles in GBC order, with Lansat's
    // critical bonus in bit 28. A wrong stat cannot pass as a boost.
    BattleEffects *e=b.effect+s;
    int result=!!e->focus_bonus;
    for (int k=0;k<7;k++) result=16*result+e->stage[k]+7;
    return result;
}

static void held_stats(int s) {
    static const int items[]={BAG_LIECHI_BERRY,BAG_GANLON_BERRY,BAG_SALAC_BERRY,BAG_PETAYA_BERRY,
                              BAG_APICOT_BERRY,BAG_MICLE_BERRY,BAG_LANSAT_BERRY,BAG_NIONIO_BERRY};
    static const int abilities[]={BD_ILLUMINATE,BD_GLUTTONY,BD_RIPEN,BD_SIMPLE,BD_CONTRARY};
    static const int state[][3]={{1,7,0},{25,7,0},{26,7,0},{50,7,0},{51,7,0},{25,1,0},{25,12,0},
                                 {25,13,HEAL_BLOCK},{25,7,EMBARGO},{25,7,UNNERVE},{99,6,0}};
    for (int i=0;i<NCASES(items);i++) for (int a=0;a<NCASES(abilities);a++)
    for (int j=0;j<NCASES(state);j++) {
        int item=items[i],ab=abilities[a],hp=state[j][0],stage=state[j][1],block=state[j][2];
        int max_hp=hp==1?1:101;
        holding(s,ab,item,block,hp,max_hp);
        BattleEffects *e=b.effect+s;
        for (int k=0;k<7;k++) e->stage[k]=stage-7;
        eat(&b,s);
        held_row("statberry",s,ab,item,block,hp,max_hp,stage,0,stat_result(s));
    }
    // These seeds start with rolls 0..7. Rolls 5..7 are rejected by the
    // cartridge, then draw a valid stat on the second byte. Include cases
    // where the chosen stat alone is capped.
    static const int seeds[]={1,64,128,192,256,320,384,449};
    for (int a=0;a<NCASES(abilities);a++) for (int k=0;k<NCASES(seeds);k++)
    for (int stage=1;stage<=13;stage+=6) {
        int ab=abilities[a],item=BAG_STARF_BERRY;
        holding(s,ab,item,NO_BLOCK,25,101);
        b.rng=seeds[k];
        int first=byte_roll(&b),second=byte_roll(&b);
        int which=k<=SPD?k:second&7;
        assert((first&7)==k && which<=SPD);
        b.effect[s].stage[which]=stage-7;
        b.rng=seeds[k];
        eat(&b,s);
        held_row("starf",s,ab,item,NO_BLOCK,25,101,stage,first+(second<<8),stat_result(s));
    }
}

static void held_cases(int side) {
    held_recovery(side);
    held_orbs(side);
    held_hp(side);
    held_priority(side);
    held_status(side);
    held_stats(side);
    held_pp(side);
}
#undef NCASES
