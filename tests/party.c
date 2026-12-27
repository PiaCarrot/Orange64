#include "battle.h"
#include "island_time.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Offsets taken independently from the supplied pokeiw.sym. Deliberately
// include foreign local handles, spare bytes, a partner index greater than
// 255, a held Oran Berry, PP Ups, and the two auxiliary bits of the IVs.
static void fixture(void) {
    enum {
        BASE=0xdbd0, FIRST=0xdbd8 - BASE, OT=0xdcfe - BASE,
        NICK=0xdd40 - BASE, END=0xdd82 - BASE, LENGTH=0xdc09 - 0xdbd8
    };
    uint8_t input[END],ids[72],out[END],index[72];
    for(int i=0;i<END;i++)input[i]=(unsigned)(23*i+81);
    for(int i=0;i<72;i++)ids[i]=(unsigned)(31*i+47);
    input[0]=1;input[1]=0x41;input[2]=0xff;
    uint8_t r[]={
        0x41,0x56,0x22,0x33,0x78,0x19,0x12,0x34,0x01,0x23,0x45,
        0,1,2,3,4,5,0xe3,0xb8,0x9c,0xe7,0xaf,0xa0,
        0xc7,0x88,0x4b,0x1b,96,12,0xc4,0x85,2,5,0x10,0xed,
        0,13,0,22,0,12,0,8,0,20,0,9,0,13
    };
    assert(sizeof(r)==LENGTH);
    memcpy(input+FIRST,r,LENGTH);
    uint8_t ix[]={0xe6,1,0x10,3,1,0,45,0,0xd3,1,39,0};
    memcpy(ids,ix,sizeof(ix));
    memcpy(input+OT,(uint8_t[]){0x8e,0xb1,0xa0,0xad,0xa6,0xa4,0x50},7);
    memcpy(input+NICK,(uint8_t[]){0x8f,0xa8,0xaa,0xa0,0x50},5);
    Party p;
    assert(party_import(&p,input,sizeof(input),ids,sizeof(ids)));
    PartyMon *lead=party_at(&p,0);
    assert(lead && !party_at(&p,1) && !party_at(&p,-1));
    assert(!memcmp(lead->bytes,r,sizeof(r)));
    assert(!memcmp(lead->ot,input+OT,11));
    assert(!memcmp(lead->nickname,input+NICK,11));
    assert(party_shiny(lead));
    char name[11];
    party_name(lead,name);assert(!strcmp(name,"Pika"));
    BattleMon mon;
    party_read(lead,&mon);
    assert(mon.species==BD_PIKACHU_PARTNER && mon.item==BD_ORAN_BERRY);
    assert(mon.hp==13 && mon.max_hp==22 && mon.status==16 && mon.level==5);
    assert(mon.atk==12 && mon.def==8 && mon.spe==20 && mon.spa==9 && mon.spd==13);
    assert(mon.exp==0x12345 && mon.nature==15 && mon.move[2]==0x1d3);
    assert(!memcmp(mon.pp,(uint8_t[]){7,8,11,27},4));
    assert(!memcmp(mon.iv,(uint8_t[]){7,3,24,29,28,7},6));
    party_write(lead,&mon);
    assert(party_export(&p,out,sizeof(out),index,sizeof(index)));
    assert(!memcmp(out,input,sizeof(input)) && !memcmp(ids,index,sizeof(ids)));
    mon.hp=12;mon.pp[0]=6;
    party_write(lead,&mon);
    input[FIRST+36]=12;input[FIRST+23]=0xc6;
    assert(party_export(&p,out,sizeof(out),index,sizeof(index)));
    assert(!memcmp(out,input,sizeof(input)) && !memcmp(ids,index,sizeof(ids)));
    mon.move[2]=BD_TACKLE;mon.pp[2]=30;
    party_write(lead,&mon);
    assert(lead->bytes[PM_PP+2]==30);
    Party saved=p;
    assert(!party_import(&p,input,sizeof(input)-1,ids,sizeof(ids)));
    assert(!party_import(&p,input,sizeof(input),ids,sizeof(ids)-1));
    input[2]=1;
    assert(!party_import(&p,input,sizeof(input),ids,sizeof(ids)));
    input[0]=7;
    assert(!party_import(&p,input,sizeof(input),ids,sizeof(ids)));
    assert(!memcmp(&saved,&p,sizeof(p)));
}

static void play(void) {
    const uint16_t starters[]={BD_BULBASAUR,BD_CHARMANDER,BD_SQUIRTLE,
        BD_PIKACHU_PARTNER,BD_EEVEE_PARTNER,BD_DRATINI_PARTNER};
    Party p;party_init(&p);
    assert(!party_count(&p));
    PartyMon m;
    for(int i=0;i<6;i++) {
        assert(party_generate(&m,starters[i],5,7+i));
        party_owner(&m,"Orange",0x5a2c,true,i%4,1);
        party_set_item(&m,BD_ORAN_BERRY);
        assert(m.bytes[6]==0x5a && m.bytes[7]==0x2c);
        assert(m.bytes[29]==(4|(((i+1)&3)<<6)) && m.bytes[30]==0x85);
        assert(m.bytes[31]==1 && m.bytes[27]==70);
        assert(party_add(&p,&m) && p.count==i+1 && p.species[p.count]==255);
        BattleMon b;
        party_read(&p.slot[i],&b);
        assert(b.hp==b.max_hp && b.hp>10 && b.status==0 && b.level==5);
        assert(b.move[0] && b.pp[0]==bd_move(b.move[0])->pp);
        assert(b.exp==bd_xp(starters[i],5));
        b.hp=0;b.pp[0]=0;b.status=8;
        party_write(&p.slot[i],&b);
    }
    assert(!party_add(&p,&m) && !party_swap(&p,-1,0) && !party_swap(&p,0,6));
    party_heal(&p);
    for(int i=0;i<6;i++) {
        BattleMon b;party_read(&p.slot[i],&b);
        assert(b.hp==b.max_hp && b.status==0 && b.pp[0]==bd_move(b.move[0])->pp);
        assert(b.item==BD_ORAN_BERRY && b.species==starters[i]);
    }
    assert(party_swap(&p,0,3));
    assert(party_species(party_peek(&p,0))==BD_PIKACHU_PARTNER);
    uint8_t bytes[434],aux[72];
    assert(party_export(&p,bytes,sizeof(bytes),aux,sizeof(aux)));
    assert(aux[0]==0xe6 && aux[1]==1 && aux[2]==0x10 && aux[3]==3);
    Party again;
    assert(party_import(&again,bytes,sizeof(bytes),aux,sizeof(aux)));
    assert(!memcmp(&p,&again,sizeof(p)));
    int shinies=0;
    for(int i=1;i<=65536;i++) {
        assert(party_generate(&m,i&1?BD_NIDORAN_F:BD_NIDORAN_M,3,i));
        assert(!!(m.bytes[PM_FORM]&PARTY_FEMALE)==(i&1));
        shinies+=party_shiny(&m);
        BattleMon b;
        PartyMon first=m;
        party_read(&m,&b);party_write(&m,&b);
        assert(!memcmp(&m,&first,sizeof(m)));
    }
    assert(shinies>0 && shinies<100);
    assert(!party_generate(&m,0,3,7) && !party_generate(&m,BD_PIDGEY,0,7));
}

static void caught_data(void) {
    PartyMon mon;
    assert(party_generate(&mon,BD_MEOWTH_GALAR,18,17));
    party_owner(&mon,"AliciaX",402,true,2,19);
    mon.ot[7]=0x80; // imported padding is not an eighth trainer character
    mon.bytes[PM_CAUGHT_BALL]=0xc0|((BAG_GREAT_BALL+1)&63);
    party_set_item(&mon,BAG_ORAN_BERRY);
    mon.bytes[PM_LEVEL]=46;
    PartyMon before=mon;
    PartyOrigin o=party_origin(&mon);
    assert(!strcmp(o.name,"AliciaX") && o.trainer==402);
    assert(o.female && o.gender_known && !o.hatched);
    assert(o.location==19 && o.level==18 && o.ball==BAG_GREAT_BALL);
    assert(!memcmp(&before,&mon,sizeof(mon)));
    mon.bytes[PM_CAUGHT_LEVEL]=1;
    o=party_origin(&mon);
    assert(o.hatched && !o.female && o.gender_known && o.level==5);
    mon.bytes[PM_CAUGHT_BALL]=0x40;
    mon.bytes[PM_CAUGHT_LEVEL]=0;
    o=party_origin(&mon);
    assert(!o.ball && !o.level && !o.gender_known && !o.hatched);
    assert(party_ball(&mon)==BD_POKE_BALL);
    mon.bytes[PM_CAUGHT_BALL]=0xff;
    mon.bytes[PM_CAUGHT_LEVEL]=0x7f;
    assert(!party_origin(&mon).ball && !party_origin(&mon).gender_known);
    mon.bytes[PM_FORM]|=PARTY_EGG;
    assert(!party_origin(&mon).name[0] && !party_origin(NULL).location);
}

int main(void) {
    caught_data();
    for(int boosts=0;boosts<=3;boosts++) {
        assert(party_boosted_pp(40,boosts)==40+7*boosts);
        assert(party_boosted_pp(35,boosts)==35+7*boosts);
        assert(party_boosted_pp(1,boosts)==1);
    }
    fixture();
    play();
    puts("Verified 49-byte members, six party slots, names, flags, IV packing and all 72 index bytes");
    puts("Preserved a 434-byte original-layout fixture and 65,536 generated records across battle conversion");
    return 0;
}
