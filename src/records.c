#include "adventure.h"

static bool add_bit(uint8_t *set,unsigned id) {
    unsigned b=1u<<(id&7);
    bool added=!(set[id>>3]&b);
    set[id>>3]|=b;
    return added;
}
static void mark(uint8_t *set,uint16_t *count,uint16_t id) {
    unsigned base=bd_base_species(id);
    if(add_bit(set,base))(*count)++;
    add_bit(set,id);
}
void dex_see(FieldDex *d,uint16_t id,bool owned) {
    if(!d || !id || id>BD_NUM_POKEMON)return;
    mark(d->seen,&d->seen_count,id);
    if(owned)mark(d->owned,&d->caught_count,id);
}
bool dex_known(const FieldDex *d,uint16_t id,bool owned) {
    if(!d || !id || id>BD_NUM_POKEMON)return false;
    return ((owned?d->owned:d->seen)[id>>3]>>(id&7))&1u;
}

unsigned dex_capture_count(const FieldDex *d) {
    if (!d) return 0;
    // TryCriticalCapture counts NUM_DEX_BEFORE_FORMS_BYTES. In the
    // supplied game this ends at Ceruledge, 18 before the form table.
    _Static_assert(BD_FORM_POKEMON-1-18==BD_CERULEDGE,"Check the critical capture cutoff");
    unsigned count=d->caught_count;
    for(int id=BD_CERULEDGE+1;id<BD_FORM_POKEMON && count;id++)
        if (dex_known(d,id,true)) count--;
    return count;
}
static int cycle(int n,int step,int count) {
    return count?(n+step%count+count)%count:0;
}
static void scroll(Records *r,int n,int height) {
    if(r->row>=n)r->row=n?n-1:0;
    if(r->first>n-height)r->first=n>height?n-height:0;
    if(r->first>r->row)r->first=r->row;
    if(r->row>=r->first+height)r->first=1+r->row-height;
}

uint16_t records_species(const Adventure *a,int row) {
    if(row<0)return 0;
    if(a->records.all)return bd_dex_species((unsigned)row+1);
    for(int k=1;k<=BD_NUM_POKEMON;k++) {
        unsigned id=bd_dex_species(k);
        if(dex_known(&a->book,id,false) && !row--)return id;
    }
    return 0;
}
int records_count(const Adventure *a) {
    if(a->records.all)return BD_NUM_POKEMON;
    int n=0;
    for(int i=1;i<=BD_NUM_POKEMON;i++)if(dex_known(&a->book,i,false))n++;
    return n;
}
const char *records_tab(int i) {
    static const char *const names[]={"PC","Pokédex","Pokémon Boxes","Item Storage","Savings","Training","Challenge Mode"};
    return (unsigned)i<=RECORD_CHALLENGE?names[i]:"";
}
const char *records_option(int i) {
    static const char *const names[]={"Deposit","Withdraw","Automatic savings"};
    return (unsigned)i<3?names[i]:"";
}

void records_open(Adventure *a,Game *g) {
    a->records=(Records){.back=a->mode,.section=RECORD_DEX,.area=g->area};
    a->mode=PLAY_RECORDS;
    g->sfx=SFX_BOOT_PC;
}
static void exit_screen(Adventure *a,Game *g) {
    Records *r=&a->records;
    if(r->screen==RECORD_HOME) {
        a->mode=r->back;
        g->sfx=SFX_SHUT_DOWN_PC;
    } else {
        *r=(Records){.section=r->screen,.back=r->back,.area=r->area};
        g->sfx=SFX_READ_TEXT_2;
    }
}
static void pokedex(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Records *r=&a->records;
    if(k.back || k.start) {exit_screen(a,g);return;}
    int before=r->row;
    if(k.z) {
        unsigned held=records_species(a,r->row);
        r->all=!r->all;
        r->row=r->first=0;
        if(held && dex_known(&a->book,held,false)) {
            for(int i=1;i<=BD_NUM_POKEMON;i++) {
                unsigned id=bd_dex_species(i);
                if(id==held)break;
                if(r->all || dex_known(&a->book,id,false))r->row++;
            }
        }
        g->sfx=SFX_CHANGE_DEX_MODE;
    }
    int n=records_count(a);
    r->row=cycle(r->row,k.y+8*k.x,n);
    scroll(r,n,8);
    if(before!=r->row) {
        r->yaw=0;
        r->alternate=false;
    }
    r->yaw+=dt*c.orbit*2.24f;
    if(c.team)r->alternate=!r->alternate;
    unsigned id=records_species(a,r->row);
    if(k.ok && dex_known(&a->book,id,false))g->cry=id;
}

static const char *problem(BoxResult result) {
    switch(result) {
    case BOX_NO_MEMORY:return "No room for another box.";
    case BOX_PARTY_FULL:return "Your party is full.";
    case BOX_FULL:return "There's no room in that box.";
    case BOX_LAST_HEALTHY:return "Keep a healthy Pokémon with you.";
    case BOX_MAIL:return "Please remove its Mail first.";
    case BOX_EMPTY:return "Choose a Pokémon first.";
    case BOX_OK:return NULL;
    default:return "That Pokémon can't move there.";
    }
}
static int current_slot(const Records *r) {
    return r->team?r->selection:r->row;
}
static void boxes(Adventure *a,Game *g,Controls c,MenuInput k) {
    Boxes *pc=&a->boxes;
    Records *r=&a->records;
    Party *p=&a->party;
    bool carry=r->action==RECORD_CARRY;
    if(k.back || k.start) {
        if(carry) {r->action=0;g->sfx=SFX_READ_TEXT_2;}
        else exit_screen(a,g);
        return;
    }
    if(c.hour_step) {
        pc->active=cycle(pc->active,c.hour_step,BOX_COUNT);
        g->sfx=SFX_SWITCH_POCKETS;
    } else if(k.z)r->team=!r->team;
    else if(r->team) {
        if(k.x) {
            r->team=false;
            r->row=(r->selection*4/6)*5+(k.x>0?0:4);
        } else r->selection=cycle(r->selection,k.y,PARTY_CAPACITY);
    } else {
        int x=r->row%5+k.x,y=cycle(r->row/5,k.y,4);
        if(x<0 || x>=5) {r->team=true;r->selection=y*6/4;}
        else r->row=y*5+x;
    }
    int slot=current_slot(r);
    uint16_t id=r->team?party_species(party_peek(p,slot)):boxes_species(pc,pc->active,slot);
    if(!carry && k.more && id) {
        BoxResult result=r->team?boxes_deposit(pc,p,slot,pc->active,BOX_ANY):
                                 boxes_withdraw(pc,p,pc->active,slot);
        a->notice=problem(result);
        if(!a->notice)g->sfx=SFX_SWITCH_POKEMON;
        return;
    }
    if(!k.ok)return;
    if(!carry) {
        if(!id)return;
        r->from_team=r->team;
        r->source=slot;
        r->from=pc->active;
        r->action=RECORD_CARRY;
        g->sfx=SFX_CHOOSE_PC_OPTION;
        return;
    }
    BoxResult result;
    if(r->from_team) {
        if(r->team) {
            if(slot>=party_count(p))slot=party_count(p)-1;
            result=slot==r->source || party_swap(p,r->source,slot)?BOX_OK:BOX_INVALID;
        } else result=boxes_swap(pc,p,r->source,pc->active,slot);
    } else {
        if(r->team) {
            result=id?boxes_swap(pc,p,slot,r->from,r->source):
                     boxes_withdraw(pc,p,r->from,r->source);
        } else result=boxes_move(pc,r->from,r->source,pc->active,slot);
    }
    a->notice=problem(result);
    if(!a->notice) {r->action=0;g->sfx=SFX_SWITCH_POKEMON;}
}

static void quantity(Records *r,MenuInput k,unsigned limit) {
    // Horizontal presses change a stack ten at a time. Z selects all.
    if(k.z)r->number=limit;
    else if(k.x || k.y) {
        int amount=(int)r->number-k.y+10*k.x;
        r->number=amount<1?(r->number==1?limit:1):amount>(int)limit?
            (r->number==limit?1:limit):(unsigned)amount;
    }
}

static void storage(Adventure *a,Game *g,MenuInput k) {
    Records *r=&a->records;
    Bag *b=&a->bag;
    if(r->action==RECORD_AMOUNT) {
        if(k.back || k.start) {r->action=0;return;}
        quantity(r,k,bag_stack(b,r->pocket,r->row));
        if(!k.ok)return;
        uint16_t id=bag_id(b,r->pocket,r->row);
        bool ok=r->pocket==BAG_PC?bag_withdraw(b,id,r->number):bag_deposit(b,id,r->number);
        if(!ok)a->notice="No room for that many items.";
        else g->sfx=SFX_SWITCH_POKEMON;
        r->action=0;
    } else {
        if(k.back || k.start) {exit_screen(a,g);return;}
        if(k.x || k.z) {
            do {
                r->pocket=k.z?(r->pocket==BAG_PC?BAG_ITEMS:BAG_PC):
                              cycle(r->pocket,k.x,BAG_PC+1);
            } while(r->pocket==BAG_KEY || r->pocket==BAG_TMS);
            r->row=r->first=0;
            g->sfx=SFX_SWITCH_POCKETS;
        }
        int n=bag_count(b,r->pocket);
        r->row=cycle(r->row,k.y,n);
        if(k.ok && n) {
            r->action=RECORD_AMOUNT;
            r->number=1;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
    }
    scroll(r,bag_count(b,r->pocket),8);
}
static void savings(Adventure *a,Game *g,MenuInput k) {
    Records *r=&a->records;
    Rewards *w=&a->rewards;
    if(r->action==RECORD_AMOUNT) {
        unsigned balance=r->row?w->mom:w->money;
        if(k.back || k.start) {r->action=0;return;}
        if(k.x)r->selection=cycle(r->selection,-k.x,7);
        if(k.z)r->number=balance;
        if(k.y) {
            int step=1;
            for(int i=0;i<r->selection;i++)step*=10;
            int next=(int)r->number-k.y*step;
            r->number=next<0?0:(unsigned)next>balance?balance:(unsigned)next;
        }
        if(k.ok) {
            if(!rewards_bank(w,!r->row,r->number))a->notice="That amount can't be transferred.";
            else g->sfx=SFX_ITEM;
            r->action=0;
        }
    } else {
        if(k.back || k.start) {exit_screen(a,g);return;}
        r->row=cycle(r->row,k.y,3);
        if(r->row==2 && (k.ok || k.x)) {
            const uint8_t modes[]={0,1,2,4};
            w->saving=modes[cycle(w->saving==4?3:w->saving,k.x?k.x:1,4)];
            g->sfx=SFX_READ_TEXT_2;
        } else if(k.ok) {
            if(!(r->row?w->mom:w->money)) {a->notice="There's no money to transfer.";return;}
            r->action=RECORD_AMOUNT;
            r->number=0;
            r->selection=0;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
    }
}

#include "training.inc"

void records_update(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Records *r=&a->records;
    switch(r->screen) {
    case RECORD_HOME:
        if(a->practice.field_test) {
            if(r->action==RECORD_CONFIRM) {
                if(k.back || k.start)r->action=0;
                else if(k.ok)practice_leave_field(a,g);
                return;
            }
            if(c.bag) {r->action=RECORD_CONFIRM;g->sfx=SFX_MENU;return;}
        }
        if(k.back || k.start) {exit_screen(a,g);return;}
        int row=r->section<=RECORD_MONEY?r->section:RECORD_ROWS;
        r->section=records_entry(1+cycle(row-1,k.y,RECORD_ROWS),a->practice.field_test);
        if(k.ok) {
            if(r->section==RECORD_CHALLENGE) {
                a->islands.flags^=IS_CHALLENGE_MODE;
                g->sfx=SFX_CHOOSE_PC_OPTION;
                return;
            }
            if(r->section==RECORD_DEX && !a->dex) {
                a->notice="Professor Ivy has your Pokédex.";
                return;
            }
            r->screen=r->section;
            r->pocket=BAG_PC;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
        break;
    case RECORD_DEX:pokedex(a,g,c,k,dt);break;
    case RECORD_BOX:boxes(a,g,c,k);break;
    case RECORD_ITEMS:storage(a,g,k);break;
    case RECORD_MONEY:savings(a,g,k);break;
    case RECORD_TRAINING:training(a,g,k);break;
    }
}
