#include "battle.h"
#include "care.h"
#include <string.h>

_Static_assert(PM_SPD+2==PARTY_MON_SIZE,"party_struct size");
_Static_assert(PARTY_DATA_SIZE==8+PARTY_CAPACITY*(PARTY_MON_SIZE+2*PARTY_NAME_SIZE),"wPokemonData");
_Static_assert(PARTY_INDEX_SIZE==PARTY_CAPACITY*PARTY_MON_INDICES,"LINK_INDEX_DATA_LENGTH");

static unsigned word(const uint8_t *p) {return (p[0]<<8)|p[1];}
static void put(uint8_t *p,unsigned n) {p[0]=n>>8;p[1]=n;}

// The Game Boy assigns local 8-bit handles dynamically. Only the six
// 16-bit indices travel between different ID tables. Preserve handles on
// round trips. New indices receive a provisional non-reserved handle.
static uint16_t index_at(const PartyMon *m,int field) {
    const uint8_t *p=m->index+field*2;
    return p[0]|(p[1]<<8);
}
static void set_index(PartyMon *m,int field,uint16_t value) {
    if (index_at(m,field)==value) return;
    m->bytes[field]=value?1+(value-1)%252:0;
    m->index[field*2]=value;
    m->index[field*2+1]=value>>8;
}
static void reconcile(Party *party,int slot) {
    PartyMon *m=&party->slot[slot];
    for(int field=0;field<6;field++) {
        unsigned id=index_at(m,field);
        if(!id)continue;
        uint8_t taken[32]={0},same=0;
        int start=field<2?field:2,stop=field<2?field+1:6;
        for(int i=0;i<=slot;i++) {
            const PartyMon *prev=party->slot+i;
            for(int j=start;j<stop && (i<slot || j<field);j++) {
                unsigned old=prev->bytes[j];
                if(!old)continue;
                taken[old>>3]|=1u<<(old&7);
                if(index_at(prev,j)==id)same=old;
            }
        }
        unsigned handle=m->bytes[field];
        if(same)handle=same;
        else {
            if(!handle || handle>=PARTY_EGG_ID) handle=1;
            while(taken[handle>>3]&(1u<<(handle&7))) handle=handle<252?handle+1:1;
        }
        m->bytes[field]=handle;
    }
    party->species[slot]=(m->bytes[PM_FORM]&PARTY_EGG)?PARTY_EGG_ID:m->bytes[PM_SPECIES];
}
uint16_t party_species(const PartyMon *m) {return m?index_at(m,PM_SPECIES):0;}
static uint16_t caught_ball(const PartyMon *m) {
    // SetBoxmonOrEggmonCaughtData puts time in bits 7..6 and the Ball's
    // one-based pocket index in 5..0. This is unrelated to the held item.
    unsigned code=m?m->bytes[PM_CAUGHT_BALL]&0x3f:0;
    enum { FIRST_BALL=0x0200, BALL_COUNT=BAG_GS_BALL-FIRST_BALL+1 };
    return code && code<=BALL_COUNT?FIRST_BALL+code-1:0;
}
uint16_t party_ball(const PartyMon *m) {
    uint16_t ball=caught_ball(m);
    return ball?ball:BD_POKE_BALL;
}
bool party_shiny(const PartyMon *m) {return m && (m->bytes[PM_PERSONALITY]&PARTY_SHINY);}
uint16_t party_item(const PartyMon *m) {return m?index_at(m,PM_ITEM):0;}
void party_set_item(PartyMon *m,uint16_t item) {set_index(m,PM_ITEM,item);}

// constants/charmap.asm. The OT allows 7 characters, but each OT slot in
// wPartyMonOTs has all 11 bytes. Treat padding as opaque during import.
static uint8_t encode(unsigned char c) {
    if(c>='A' && c<='Z')return c-'A'+0x80;
    if(c>='a' && c<='z')return c-'a'+0xa0;
    if(c>='0' && c<='9')return c-'0'+0xf6;
    switch(c) {
    case '\'':return 0xe0; case '-':return 0xe3;
    case '?':return 0xe6;  case '!':return 0xe7;
    case '.':return 0xe8;  case '/':return 0xf3;
    case ',':return 0xf4;  case ':':return 0x9c;
    case '&':return 0xe9;  default:return 0x7f;
    }
}
static char decode(unsigned c) {
    if(c>=0x80 && c<=0x99)return 'A'+c-0x80;
    if(c>=0xa0 && c<=0xb9)return 'a'+c-0xa0;
    if(c>=0xf6)return '0'+c-0xf6;
    switch(c) {
    case 0xe0:return '\''; case 0xe3:return '-';
    case 0xe6:return '?';  case 0xe7:return '!';
    case 0xe8:return '.';  case 0xf3:return '/';
    case 0xf4:return ',';  case 0x9c:return ':';
    case 0xe9:return '&';  case 0x7f:return ' ';
    case 0xef:return 'M';  case 0xf5:return 'F';
    default:return '?';
    }
}
static void name_bytes(uint8_t *dest,const char *name,int limit) {
    memset(dest,0x50,PARTY_NAME_SIZE);
    for(int i=0;name && i<limit && name[i];i++)dest[i]=encode((unsigned char)name[i]);
}
void party_set_nickname(PartyMon *m,const char *name) {
    name_bytes(m->nickname,name,10);
}
static void read_name(const uint8_t *src,int limit,char *out) {
    int n=0;
    while(n<limit && src && src[n]!=0x50) {
        out[n]=decode(src[n]);
        n++;
    }
    out[n]=0;
}
void party_name(const PartyMon *m,char out[PARTY_NAME_SIZE]) {
    read_name(m?m->nickname:NULL,10,out);
}
PartyOrigin party_origin(const PartyMon *m) {
    PartyOrigin o={0};
    if(!m || party_is_egg(m))return o;
    read_name(m->ot,7,o.name);
    o.trainer=word(m->bytes+PM_ID);
    o.location=m->bytes[PM_LOCATION];
    o.ball=caught_ball(m);
    // LoadOrangePageCaughtData treats level 1 as a hatch marker.
    uint8_t capture=m->bytes[PM_CAUGHT_LEVEL];
    unsigned level=capture&0x7f;
    o.gender_known=capture && capture!=0x7f;
    o.female=(capture&0x80)!=0;
    o.hatched=level==CARE_CAUGHT_EGG_LEVEL;
    o.level=o.hatched?CARE_EGG_LEVEL:level<=100?level:0;
    return o;
}
void party_owner(PartyMon *m,const char *name,uint16_t id,bool female,int period,uint8_t location) {
    name_bytes(m->ot,name,7);
    put(&m->bytes[PM_ID],id);
    // SetBoxmonOrEggmonCaughtData adds one to both the time ID and
    // the ball pocket index. Gifts from Ivy are in ordinary Poke Balls.
    m->bytes[PM_CAUGHT_BALL]=(((period+1)&3)<<6)|((BD_POKE_BALL+1)&63);
    m->bytes[PM_CAUGHT_LEVEL]=(female?0x80:0)|m->bytes[PM_LEVEL];
    m->bytes[PM_LOCATION]=location;
}

void party_init(Party *p) {
    memset(p,0,sizeof(*p));
    p->species[0]=0xff;
}
int party_count(const Party *p) {
    return p && p->count<=PARTY_CAPACITY?p->count:0;
}
PartyMon *party_at(Party *p,int slot) {
    return (unsigned)slot<(unsigned)party_count(p)?p->slot+slot:NULL;
}
const PartyMon *party_peek(const Party *p,int slot) {
    return (unsigned)slot<(unsigned)party_count(p)?p->slot+slot:NULL;
}
bool party_add(Party *p,const PartyMon *m) {
    if(!p || p->count>=PARTY_CAPACITY || !party_species(m))return false;
    int i=p->count++;
    p->slot[i]=*m;
    reconcile(p,i);
    p->species[p->count]=0xff;
    return true;
}
bool party_swap(Party *p,int a,int b) {
    if(!party_at(p,a)||!party_at(p,b))return false;
    PartyMon copy=p->slot[a];
    p->slot[a]=p->slot[b]; p->slot[b]=copy;
    uint8_t species=p->species[a];
    p->species[a]=p->species[b];p->species[b]=species;
    return true;
}

// MoveScreenLoop swaps a move and its complete PP byte. Move the stable
// index with the original local handle so exports still use the same IDs.
uint16_t party_move_id(const PartyMon *mon,int slot) {
    return mon && (unsigned)slot<BD_MOVE_SLOTS?index_at(mon,PM_MOVES+slot):0;
}

bool party_swap_moves(PartyMon *m,int a,int b) {
    if(!m || party_is_egg(m) || (unsigned)a>=BD_MOVE_SLOTS || (unsigned)b>=BD_MOVE_SLOTS ||
       !index_at(m,PM_MOVES+a) || !index_at(m,PM_MOVES+b))return false;
    uint8_t *x=m->index+2*(PM_MOVES+a),*y=m->index+2*(PM_MOVES+b);
    uint8_t id=m->bytes[PM_MOVES+a],pp=m->bytes[PM_PP+a];
    m->bytes[PM_MOVES+a]=m->bytes[PM_MOVES+b];
    m->bytes[PM_MOVES+b]=id;
    m->bytes[PM_PP+a]=m->bytes[PM_PP+b];
    m->bytes[PM_PP+b]=pp;
    for(int i=0;i<2;i++) {
        uint8_t byte=x[i];x[i]=y[i];y[i]=byte;
    }
    return true;
}

const char *party_nature_name(unsigned nature) {
    static const char names[25][8]={
        "Hardy","Lonely","Brave","Adamant","Naughty",
        "Bold","Docile","Relaxed","Impish","Lax",
        "Timid","Hasty","Serious","Jolly","Naive",
        "Modest","Mild","Quiet","Bashful","Rash",
        "Calm","Gentle","Sassy","Careful","Quirky",
    };
    return nature<25?names[nature]:"?";
}

// home/ivs.asm packs four low five-bit fields, plus Speed and HP in the
// high bits of each successive pair. Preserve the two unused high bits.
static int split_iv(const uint8_t *v) {return ((v[0]&0x60)>>2)|(v[1]>>5);}
static void pack_iv(uint8_t *v,unsigned a,unsigned b,unsigned split) {
    v[0]=(v[0]&0x80)|(a&31)|((split&24)<<2);
    v[1]=(b&31)|((split&7)<<5);
}
void party_read(const PartyMon *src,BattleMon *m) {
    memset(m,0,sizeof(*m));
    if(!src)return;
    const uint8_t *v=src->bytes;
    m->species=party_species(src); m->item=index_at(src,PM_ITEM);
    const BdSpecies *base=bd_species(m->species);
    m->nature=v[PM_PERSONALITY]&31;
    if(base) {
        int slot=(v[PM_PERSONALITY]>>5)&3;
        m->ability=slot<3 && base->ability[slot]?base->ability[slot]:base->ability[0];
    }
    m->exp=((uint32_t)v[PM_EXP]<<16)|word(v+PM_EXP+1);
    memcpy(m->ev,v+PM_EVS,6);
    const uint8_t *iv=v+PM_IVS;
    m->iv[0]=split_iv(iv+2);m->iv[1]=iv[0]&31;m->iv[2]=iv[1]&31;
    m->iv[3]=split_iv(iv);m->iv[4]=iv[2]&31;m->iv[5]=iv[3]&31;
    for(int i=0;i<4;i++) {
        m->move[i]=index_at(src,PM_MOVES+i);
        m->pp[i]=v[PM_PP+i]&63;
    }
    m->level=v[PM_LEVEL];m->status=v[PM_STATUS];
    m->hp=word(v+PM_HP);m->max_hp=word(v+PM_MAX_HP);
    m->atk=word(v+PM_ATK);m->def=word(v+PM_DEF);m->spe=word(v+PM_SPE);
    m->spa=word(v+PM_SPA);m->spd=word(v+PM_SPD);
}
void party_write(PartyMon *dst,const BattleMon *m) {
    uint8_t *v=dst->bytes;
    set_index(dst,PM_SPECIES,m->species);
    party_set_item(dst,m->item);
    v[PM_PERSONALITY]=(v[PM_PERSONALITY]&0xe0)|(m->nature&31);
    v[PM_EXP]=m->exp>>16;put(v+PM_EXP+1,m->exp);
    memcpy(v+PM_EVS,m->ev,6);
    pack_iv(v+PM_IVS,m->iv[1],m->iv[2],m->iv[3]);
    pack_iv(v+PM_IVS+2,m->iv[4],m->iv[5],m->iv[0]);
    for(int i=0;i<4;i++) {
        int keep=index_at(dst,PM_MOVES+i)==m->move[i]?v[PM_PP+i]&0xc0:0;
        set_index(dst,PM_MOVES+i,m->move[i]);
        v[PM_PP+i]=keep|(m->pp[i]&63);
    }
    v[PM_LEVEL]=m->level;v[PM_STATUS]=m->status;
    put(v+PM_HP,m->hp);put(v+PM_MAX_HP,m->max_hp);
    put(v+PM_ATK,m->atk);put(v+PM_DEF,m->def);put(v+PM_SPE,m->spe);
    put(v+PM_SPA,m->spa);put(v+PM_SPD,m->spd);
}
static uint32_t next_random(uint32_t *seed) {
    uint32_t x=*seed;
    x^=x<<13;x^=x>>17;x^=x<<5;
    return *seed=x;
}
bool party_generate(PartyMon *mon,uint16_t id,uint8_t level,uint32_t seed) {
    const BdSpecies *s=bd_species(id);
    if(!mon || !s || !level || level>BD_LEVEL_CAP)return false;
    memset(mon,0,sizeof(*mon));
    if(!seed)seed=0x313749u;
    set_index(mon,PM_SPECIES,id);
    uint8_t *r=mon->bytes;
    for(int i=0;i<4;i++) r[PM_IVS+i]=next_random(&seed)>>24;
    r[PM_PERSONALITY]=next_random(&seed)%25;
    r[PM_PERSONALITY]|=next_random(&seed)&0x20;
    if((next_random(&seed)>>16)<BD_SHINY_NUMERATOR) r[PM_PERSONALITY]|=PARTY_SHINY;
    unsigned roll=next_random(&seed)>>24;
    if(s->gender==254 || (s->gender && s->gender<254 && roll<=s->gender))
        r[PM_FORM]=PARTY_FEMALE;
    r[PM_HAPPINESS]=s->happiness;
    r[PM_LEVEL]=level;
    unsigned item=next_random(&seed)%100;
    party_set_item(mon,item<5?s->item[1]:item<55?s->item[0]:0);
    party_owner(mon,"Orange",0,true,1,1);
    party_set_nickname(mon,s->name);
    if(id==BD_NIDORAN_M || id==BD_NIDORAN_F) {
        mon->nickname[7]=id==BD_NIDORAN_M?0xef:0xf5;
        mon->nickname[8]=0x50;
    }
    BattleMon m;
    party_read(mon,&m);
    m.exp=bd_xp(id,level);
    int moves=bd_level_moves(id,level,m.move);
    for(int i=0;i<moves;i++) {
        const BdMove *move=bd_move(m.move[i]);
        if(!move)return false;
        m.pp[i]=move->pp;
    }
    battle_recalc(&m);
    m.hp=m.max_hp;
    party_write(mon,&m);
    return moves>0 && m.hp;
}
// ComputeMaxPP in engine/items/item_effects.asm caps each increase
// individually. A 40 PP move gains 7 per PP Up and peaks at 61.
int party_boosted_pp(int base,int boosts) {
    int gain=base/5;
    int maximum=base+boosts*(gain>7?7:gain);
    return maximum>63?63:maximum;
}
int party_pp_max(const PartyMon *m,int slot) {
    if(!m || (unsigned)slot>=4)return 0;
    const BdMove *mv=bd_move(index_at(m,PM_MOVES+slot));
    if(!mv)return 0;
    return party_boosted_pp(mv->pp,m->bytes[PM_PP+slot]>>6);
}
void party_reconcile(Party *p) {
    for(int i=0;i<party_count(p);i++)reconcile(p,i);
}
void party_heal(Party *p) {
    for(int i=0;i<party_count(p);i++) {
        PartyMon *m=&p->slot[i];
        if(m->bytes[PM_FORM]&PARTY_EGG)continue;
        uint8_t *r=m->bytes;
        r[PM_STATUS]=r[PM_UNUSED]=0;
        put(r+PM_HP,word(r+PM_MAX_HP));
        for(int j=0;j<4;j++) {
            int max=party_pp_max(m,j);
            if(max)r[PM_PP+j]=(r[PM_PP+j]&0xc0)|max;
        }
    }
}

enum { TEAM=8, OTS=TEAM+6*PARTY_MON_SIZE, NICKS=OTS+6*PARTY_NAME_SIZE };
bool party_import(Party *party,const uint8_t *data,size_t len,const uint8_t *indices,size_t size) {
    if(!party || !data || !indices || len!=PARTY_DATA_SIZE || size!=PARTY_INDEX_SIZE ||
       data[0]>PARTY_CAPACITY || data[data[0]+1]!=0xff)return false;
    Party copy={.count=data[0]};
    memcpy(copy.species,data+1,sizeof(copy.species));
    for(int i=0;i<PARTY_CAPACITY;i++) {
        PartyMon *m=copy.slot+i;
        memcpy(m->bytes,data+TEAM+i*PARTY_MON_SIZE,PARTY_MON_SIZE);
        memcpy(m->ot,data+OTS+i*PARTY_NAME_SIZE,PARTY_NAME_SIZE);
        memcpy(m->nickname,data+NICKS+i*PARTY_NAME_SIZE,PARTY_NAME_SIZE);
        memcpy(m->index,indices+i*PARTY_MON_INDICES,PARTY_MON_INDICES);
        if(i>=copy.count)continue;
        if(!party_species(m) || !m->bytes[PM_SPECIES] ||
           (copy.species[i]!=m->bytes[PM_SPECIES] && copy.species[i]!=PARTY_EGG_ID))
            return false;
    }
    *party=copy;
    return true;
}
bool party_export(const Party *p,uint8_t *data,size_t len,uint8_t *indices,size_t size) {
    if(!p || !data || !indices || len!=PARTY_DATA_SIZE || size!=PARTY_INDEX_SIZE ||
       p->count>PARTY_CAPACITY || p->species[p->count]!=0xff)return false;
    data[0]=p->count;
    memcpy(data+1,p->species,sizeof(p->species));
    for(int i=0;i<PARTY_CAPACITY;i++) {
        const PartyMon *m=p->slot+i;
        memcpy(data+TEAM+i*PARTY_MON_SIZE,m->bytes,PARTY_MON_SIZE);
        memcpy(data+OTS+i*PARTY_NAME_SIZE,m->ot,PARTY_NAME_SIZE);
        memcpy(data+NICKS+i*PARTY_NAME_SIZE,m->nickname,PARTY_NAME_SIZE);
        memcpy(indices+i*PARTY_MON_INDICES,m->index,PARTY_MON_INDICES);
    }
    return true;
}
