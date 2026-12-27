#include "adventure.h"
#include <stdio.h>
#include <string.h>

static bool add_bit(uint8_t *set,unsigned id) {
    unsigned b=1u<<(id&7);
    bool added=!(set[id>>3]&b);
    set[id>>3]|=b;
    return added;
}
static bool has_bit(const uint8_t *set,unsigned id) {
    return set[id>>3]&(1u<<(id&7));
}
// ResolveBattleFormDexIndex maps Shield, Busted, Sunshine and Megas to
// their immediate parent. This can itself be a regional form.
static uint16_t flag_index(uint16_t id) {
    _Static_assert(BD_AEGISLASH_SHIELD+3==BD_FIRST_MEGA_POKEMON,"Check the shared Dex forms");
    return id<BD_AEGISLASH_SHIELD?id:bd_parent_species(id);
}
bool dex_registered(const FieldDex *d,uint16_t id,bool owned) {
    if(!d || !id || id>BD_NUM_POKEMON)return false;
    const uint8_t *set=owned?d->owned:d->seen;
    unsigned index=flag_index(id);
    if(has_bit(set,index))return true;
    unsigned family=bd_base_species(index);
    if(!has_bit(owned?d->family_owned:d->family_seen,family))return false;
    // Keep separate battle-form sightings for the 64's gallery without
    // giving their base species an extra entry in GBC script counts.
    for(unsigned form=bd_next_form(family);form;form=bd_next_form(form))
        if(form>=BD_AEGISLASH_SHIELD && has_bit(set,form) && flag_index(form)==index)return true;
    return false;
}
void dex_see(FieldDex *d,uint16_t id,bool owned) {
    if(!d || !id || id>BD_NUM_POKEMON)return;
    unsigned base=bd_base_species(id);
    // Match the GBC Trainer Card and Oak. Check the shared flag before
    // recording the appearance. A Mega can be the first sighting.
    if(flag_index(id)<=BD_CERULEDGE && !dex_registered(d,id,false))d->numbered_seen++;
    add_bit(d->seen,id);
    if(add_bit(d->family_seen,base)) {
        d->seen_count++;
        if(!bd_dex_mark(base))d->dex_seen++;
    }
    if(!owned || has_bit(d->owned,id))return;
    if(!dex_registered(d,id,true)) {
        d->registered_count++;
        // VAR_DEXCAUGHT and TryCriticalCapture both stop at the end of
        // NUM_DEX_BEFORE_FORMS_BYTES, 18 species before the form table.
        _Static_assert(BD_FORM_POKEMON-1-18==BD_CERULEDGE,"Check the critical capture cutoff");
        if(flag_index(id)<=BD_CERULEDGE)d->capture_count++;
    }
    add_bit(d->owned,id);
    if(add_bit(d->family_owned,base)) {
        d->caught_count++;
        if(!bd_dex_mark(base))d->dex_caught++;
    }
}
bool dex_known(const FieldDex *d,uint16_t id,bool owned) {
    if(!d || !id || id>BD_NUM_POKEMON)return false;
    if(id<BD_FORM_POKEMON)return has_bit(owned?d->family_owned:d->family_seen,id);
    return has_bit(owned?d->owned:d->seen,id);
}
// The three main collections count families. The extra pages count
// appearances and share the same bounds as the corresponding Dex filters.
DexCount dex_counts(const FieldDex *d,unsigned group) {
    if(group==DEX_GROUP_BASE)return (DexCount){d->numbered_seen,d->capture_count,BD_CERULEDGE};
    if(group==DEX_GROUP_NUMBERED)return (DexCount){d->dex_seen,d->dex_caught,BD_CERULEDGE};
    DexCount n={0};
    if(group==DEX_GROUP_BLACK || group==DEX_GROUP_WHITE) {
        for(unsigned i=BD_CERULEDGE+1;i<=BD_NUM_DEX_POKEMON;i++) {
            if(bd_dex_mark(i)!=group-DEX_GROUP_NUMBERED)continue;
            n.total++;
            n.seen+=has_bit(d->family_seen,i);
            n.caught+=has_bit(d->family_owned,i);
        }
    } else if(group==DEX_GROUP_FORMS || group==DEX_GROUP_MEGA) {
        bool mega=group==DEX_GROUP_MEGA;
        int last=mega?BD_VICTREEBEL_VALENCIA_MEGA:BD_AEGISLASH_SHIELD-1;
        for(int i=mega?BD_FIRST_MEGA_POKEMON:BD_FORM_POKEMON;i<=last;i++) {
            n.total++;
            if(has_bit(d->seen,i)) {
                n.seen++;
                if(!mega)n.caught+=dex_registered(d,i,true);
            }
        }
    }
    return n;
}

unsigned dex_registered_count(const FieldDex *d) {
    return d?d->registered_count:0;
}
unsigned dex_capture_count(const FieldDex *d) {
    return d?d->capture_count:0;
}
bool dex_needs_exact(const FieldDex *d) {
    // v1–4 also stored each encountered form's base. When any of those
    // automatic base flags are absent, an older reader would reject it.
    for(int i=0;i<DEX_FAMILY_BYTES;i++)
        if((d->family_seen[i]&~d->seen[i]) || (d->family_owned[i]&~d->owned[i]))return true;
    return false;
}
const char *dex_rating(unsigned caught) {
    // data/events/pokedex_ratings.asm and data/text/common_2.asm. Keep the
    // last encouragement until all 400 numbered entries are registered.
    static const struct { uint16_t limit; const char *line; } ratings[]={
        {9,"Look for Pokémon in grassy areas!"},
        {19,"Good. I see you understand how to use Poké Balls."},
        {34,"You're getting good at this. But you have a long way to go."},
        {49,"You need to fill up the Pokédex. Catch different kinds of Pokémon!"},
        {64,"You're trying... I can see that. Your Pokédex is coming together."},
        {79,"To evolve, some Pokémon grow, others use the effects of stones."},
        {94,"Have you gotten a fishing rod? You can catch Pokémon by fishing."},
        {109,"Excellent! You seem to like collecting things!"},
        {124,"Some Pokémon only appear during certain times of the day."},
        {139,"Your Pokédex is filling up. Keep up the good work!"},
        {154,"I'm impressed. You're evolving Pokémon, not just catching them."},
        {169,"Have you met Kurt? His custom Balls should help."},
        {184,"Wow. You've found more Pokémon than the last Pokédex research project."},
        {199,"Are you trading your Pokémon? It's tough to do this alone!"},
        {214,"Wow! You've hit 200! Your Pokédex is looking great!"},
        {229,"You've found so many Pokémon! You've really helped my studies!"},
        {239,"Magnificent! You could become a Pokémon professor right now!"},
        {BD_CERULEDGE-1,"Your Pokédex is amazing! You're ready to turn professional!"}
    };
    for(unsigned i=0;i<sizeof(ratings)/sizeof(ratings[0]);i++)
        if(caught<=ratings[i].limit)return ratings[i].line;
    return "Whoa! A perfect Pokédex! I've dreamt about this! Congratulations!";
}

static bool oak_pc(Adventure *a,Game *g,Controls c,MenuInput k) {
    Records *r=&a->records;
    if(r->action!=RECORD_ASK_OAK && r->action!=RECORD_RATING) {
        if(r->action || !a->dex || !c.team || r->section!=RECORD_DEX)return false;
        r->selection=0;
        r->action=RECORD_ASK_OAK;
        g->sfx=SFX_CHOOSE_PC_OPTION;
        return true;
    }
    if(!k.back && !k.start && r->action==RECORD_ASK_OAK && (k.x || k.y)) {
        r->selection^=1;
    } else if(k.back || k.start || k.ok) {
        if(k.ok && !k.back && !k.start && !r->selection && r->action==RECORD_ASK_OAK) {
            r->rating=dex_counts(&a->book,DEX_GROUP_BASE);
            r->action=RECORD_RATING;
            g->sfx=r->rating.caught==r->rating.total?SFX_CAUGHT_MON:SFX_CHANGE_DEX_MODE;
        } else {
            *r=(Records){.section=RECORD_DEX,.back=r->back,.area=r->area};
            g->sfx=SFX_READ_TEXT_2;
        }
    }
    return true;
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

// Match BuildPokedexDisplayFamilies. Only one row per family, preferring
// the base if it was actually seen. Never synthesize a sighting to fill
// a row. This also keeps the full 3D battle-form gallery on L/R.
static unsigned gallery_form(const FieldDex *d,uint16_t family,int index,int *count) {
    int n=0;
    unsigned selected=0;
    if(has_bit(d->seen,family)) {
        if(!index && !count)return family;
        selected=family;
        n++;
    }
    for(unsigned k=bd_next_form(family);k;k=bd_next_form(k)) {
        if(!has_bit(d->seen,k))continue;
        if(n==index && !count)return k;
        if(!selected || n==index)selected=k;
        n++;
    }
    if(count)*count=n;
    return selected?selected:family;
}
int records_forms(const FieldDex *d,uint16_t id) {
    if(!dex_known(d,id,false))return 0;
    int count;
    gallery_form(d,bd_base_species(id),0,&count);
    return count;
}
// The family list and filtered results are mutually exclusive. Reuse
// the existing result buffer so every row on a page is a direct lookup.
static void index_families(Adventure *a) {
    DexBrowse *v=&a->records.dex;
    v->count=0;
    for(unsigned i=1;i<=BD_NUM_DEX_POKEMON;i++) {
        unsigned id=bd_dex_species(i);
        if(has_bit(a->book.family_seen,id))v->result[v->count++]=id;
    }
}
static unsigned family_at(const Adventure *a,int row) {
    if(row<0 || row>=records_count(a))return 0;
    if(a->records.dex.filtered)return bd_base_species(a->records.dex.result[row]);
    if(a->records.all)return bd_dex_species((unsigned)row+1);
    if(a->records.dex.count==a->book.seen_count)return a->records.dex.result[row];
    // A caller may append a sighting between updates.
    for(int k=1;k<=BD_NUM_DEX_POKEMON;k++) {
        unsigned id=bd_dex_species(k);
        if(has_bit(a->book.family_seen,id) && !row--)return id;
    }
    return 0;
}
uint16_t records_species(const Adventure *a,int row) {
    if(a->records.dex.filtered)
        return row>=0 && row<a->records.dex.count?a->records.dex.result[row]:0;
    unsigned family=family_at(a,row);
    if(!family || !has_bit(a->book.family_seen,family))return family;
    return gallery_form(&a->book,family,row==a->records.row?a->records.dex_form:0,NULL);
}
int records_count(const Adventure *a) {
    if(a->records.dex.filtered)return a->records.dex.count;
    return a->records.all?BD_NUM_DEX_POKEMON:a->book.seen_count;
}
const char *records_tab(int i) {
    static const char *const names[]={"PC","Pokédex","Pokémon Boxes","Item Storage","Savings","Training","Challenge Mode","Pok\303\251gear","Jump Dex"};
    return (unsigned)i<=RECORD_JUMP?names[i]:"";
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
    if(r->direct) {
        a->mode=r->back;
        g->sfx=SFX_READ_TEXT_2;
    } else if(r->screen==RECORD_HOME) {
        a->mode=r->back;
        g->sfx=SFX_SHUT_DOWN_PC;
    } else {
        *r=(Records){.section=r->screen,.back=r->back,.area=r->area};
        g->sfx=SFX_READ_TEXT_2;
    }
}
#include "dex_browse.inc"

static const char *problem(BoxResult result) {
    switch(result) {
    case BOX_NO_MEMORY:return "No room for another box.";
    case BOX_PARTY_FULL:return "Your party is full.";
    case BOX_FULL:return "There's no room in that box.";
    case BOX_LAST_HEALTHY:return "Keep a healthy Pokémon with you.";
    case BOX_MAIL:return "Please remove its Mail first.";
    case BOX_EMPTY:return "Choose a Pokémon first.";
    case BOX_EGG:return "You can't send an Egg!";
    case BOX_HM:return "You can't send Pokémon with HM moves!";
    case BOX_HAS_ITEM:return "Please take its held item first.";
    case BOX_REWARD_FULL:return "Make room in the Bag for Ivy's gift.";
    case BOX_OK:return NULL;
    default:return "That Pokémon can't move there.";
    }
}
static int current_slot(const Records *r) {
    return r->team?r->selection:r->row;
}
#include "pc_browse.inc"
static void boxes(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Boxes *pc=&a->boxes;
    Records *r=&a->records;
    Party *p=&a->party;
    bool item=r->action==RECORD_HELD_ITEM;
    bool carry=item || r->action==RECORD_CARRY;
    if(!carry && pc_input(a,g,c,k,dt))return;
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
    if(item) {
        unsigned from=r->from_team?BOX_PARTY:r->from;
        unsigned to=r->team?BOX_PARTY:pc->active;
        if(from==to && slot==r->source) {
            r->action=0;
            g->sfx=SFX_READ_TEXT_2;
            return;
        }
        BoxResult status=boxes_move_item(pc,p,from,r->source,to,slot,r->pc.viewer.held);
        a->notice=boxes_item_problem(status);
        if(!a->notice) {r->action=0;g->sfx=SFX_SWITCH_POKEMON;}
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

static void storage(Adventure *a,Game *g,Controls c,MenuInput k) {
    Records *r=&a->records;
    Bag *b=&a->bag;
    int pocket=r->pocket,n=bag_count(b,pocket);
    if(k.back || k.start) {
        if(!r->action) {exit_screen(a,g);return;}
        if(r->action==RECORD_CARRY)r->row=r->source;
        r->action=0;
    } else if(r->action==RECORD_READ) {
        if(k.ok || k.more)r->action=0;
    } else if(r->action==RECORD_CARRY) {
        if(k.ok) {
            if(bag_move(b,pocket,r->source,r->row))g->sfx=SFX_SWITCH_POKEMON;
            r->action=0;
        } else r->row=cycle(r->row,k.y,n);
    } else if(r->action==RECORD_CONFIRM) {
        if(k.x || k.y)r->selection^=1;
        else if(k.ok) {
            if(!r->selection && pocket==BAG_PC && r->source==r->row &&
               bag_id(b,pocket,r->row)==r->storage_item) {
                if(bag_pc_toss(b,r->row,r->number))g->sfx=SFX_READ_TEXT_2;
                else a->notice="That item can't be tossed.";
            }
            r->action=0;
        }
    } else if(r->action==RECORD_AMOUNT || r->action==RECORD_TOSS) {
        int limit=bag_stack(b,pocket,r->row);
        if(!limit) {r->action=0;return;}
        quantity(r,k,limit);
        if(!k.ok)return;
        if(r->action==RECORD_TOSS) {
            r->selection=1; // No
            r->action=RECORD_CONFIRM;
            return;
        }
        if(!bag_transfer_stack(b,pocket,r->row,r->number))a->notice="No room for that many items.";
        else g->sfx=SFX_SWITCH_POKEMON;
        r->action=0;
    } else {
        if(k.x || k.z) {
            if(k.z)r->pocket=pocket==BAG_PC?r->from:BAG_PC;
            else do {
                r->pocket=cycle(r->pocket,k.x,BAG_PC+1);
            } while(r->pocket==BAG_KEY || r->pocket==BAG_TMS);
            if(pocket!=BAG_PC)r->from=pocket;
            r->row=r->first=0;
            g->sfx=SFX_SWITCH_POCKETS;
        }
        pocket=r->pocket;
        n=bag_count(b,pocket);
        r->row=cycle(r->row,k.y,n);
        uint16_t id=bag_id(b,pocket,r->row);
        if(!n || !id)return;
        if(c.team) {
            r->action=RECORD_CARRY;
            r->source=r->row;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        } else if(c.edit_time) {
            // Track this copy when the same item occupies multiple rows.
            int copy=0;
            for(int row=0;row<r->row;row++)if(bag_id(b,pocket,row)==id)copy++;
            if(bag_sort(b,pocket)) {
                for(int row=0;row<n;row++)if(bag_id(b,pocket,row)==id && !copy--) {
                    r->row=row;
                    break;
                }
                g->sfx=SFX_SWITCH_POKEMON;
            }
        } else if(k.more) {
            r->action=RECORD_READ;
            g->sfx=SFX_READ_TEXT_2;
        } else if(c.bag && pocket==BAG_PC) {
            const BagItem *item=bag_item(id);
            if(!item || !item->can_hold) {a->notice="That item can't be tossed.";return;}
            r->action=bag_stack(b,pocket,r->row)>1?RECORD_TOSS:RECORD_CONFIRM;
            r->number=1;
            r->selection=1;
            r->source=r->row;
            r->storage_item=id;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        } else if(k.ok) {
            r->action=RECORD_AMOUNT;
            r->number=1;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
    }
    scroll(r,bag_count(b,r->pocket),7);
}
static void savings(Adventure *a,Game *g,MenuInput k) {
    Records *r=&a->records;
    Rewards *w=&a->rewards;
    if(r->action==RECORD_AMOUNT) {
        unsigned balance=rewards_bank_limit(w,!r->row);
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
            if(!r->number) {a->notice="Choose an amount first.";return;}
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
            if(!rewards_bank_limit(w,!r->row)) {
                a->notice=r->row?"Your wallet is full.":"Mom can't save any more money.";
                return;
            }
            r->action=RECORD_AMOUNT;
            r->number=0;
            r->selection=0;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
    }
}

#include "training.inc"
#include "records_north.inc"

void records_direct(Adventure *a,Game *g,int screen) {
    records_open(a,g);
    a->records.direct=true;
    a->records.screen=a->records.section=screen;
    if(screen==RECORD_GEAR)gear_open(a,g);
    if(screen==RECORD_DEX)index_families(a);
    g->sfx=SFX_CHOOSE_PC_OPTION;
}

void records_update(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Records *r=&a->records;
    switch(r->screen) {
    case RECORD_HOME: {
        if(oak_pc(a,g,c,k))return;
        if(a->practice.field_test) {
            if(r->action==RECORD_CONFIRM) {
                if(k.back || k.start)r->action=0;
                else if(k.ok)practice_leave_field(a,g);
                return;
            }
            if(c.bag) {r->action=RECORD_CONFIRM;g->sfx=SFX_MENU;return;}
        }
        if(k.back || k.start) {exit_screen(a,g);return;}
        uint8_t tabs[RECORD_ROWS];
        int n=records_tabs(a,tabs),row=0;
        while(row<n && tabs[row]!=r->section)row++;
        r->section=tabs[cycle(row==n?0:row,k.y,n)];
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
            if(r->screen==RECORD_GEAR)gear_open(a,g);
            if(r->screen==RECORD_DEX)index_families(a);
            if(r->screen==RECORD_JUMP)north_record(a);
            r->pocket=BAG_PC;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
        break;
    }
    case RECORD_GEAR:gear_update(a,g,k,dt);break;
    case RECORD_JUMP:jump_update(a,g,c,k,dt);break;
    case RECORD_DEX:pokedex(a,g,c,k,dt);break;
    case RECORD_BOX:boxes(a,g,c,k,dt);break;
    case RECORD_ITEMS:storage(a,g,c,k);break;
    case RECORD_MONEY:savings(a,g,k);break;
    case RECORD_TRAINING:training(a,g,k);break;
    }
}
