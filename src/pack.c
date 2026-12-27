#include "pack.h"
#include "care.h"
#include "boxes.h"
#include <stdio.h>

MenuInput menu_keys(MenuRepeat *last,float horizontal,float up,int shoulder,
                    bool action,bool cancel,bool start,bool z,float dt) {
    int x=(horizontal>.42f)-(horizontal<-.42f);
    int y=(up<-.42f)-(up>.42f);
    if (x && y) {
        if (horizontal*horizontal>up*up) y=0;
        else x=0;
    }
    bool changed=last->x!=x || last->y!=y;
    last->x=x;
    last->y=y;
    last->remaining-=dt;
    if (!changed && last->remaining>0) x=y=0;
    else last->remaining=changed?.33f:.114f;
    if (shoulder) {x=shoulder;y=0;}
    return (MenuInput){x,y,action,cancel,start,z,false};
}

static int step(int i,int dir,int count) {
    return count>0?(i+dir+count)%count:0;
}

const char *pack_status(const BattleMon *m) {
    if (!m->hp) return "FNT";
    if (m->status & BS_SLEEP) return "SLP";
    if (m->status & (BS_POISON|BS_TOXIC)) return "PSN";
    if (m->status & BS_BURN) return "BRN";
    if (m->status & BS_FREEZE) return "FRZ";
    if (m->status & BS_PARALYSIS) return "PAR";
    return "";
}
uint16_t pack_item(const Pack *p) {
    return bag_id(p->bag,p->pocket,p->row[p->pocket]);
}

static void align_cursor(Pack *p) {
    int k=p->pocket,n=bag_count(p->bag,k);
    if (p->row[k]>=n) p->row[k]=n?n-1:0;
    if (p->first[k]>n-PACK_ROWS) p->first[k]=n>PACK_ROWS?n-PACK_ROWS:0;
    if (p->row[k]<p->first[k]) p->first[k]=p->row[k];
    if (p->row[k]>=p->first[k]+PACK_ROWS) p->first[k]=p->row[k]-PACK_ROWS+1;
}
static void open_pocket(Pack *p) {
    if(!bag_count(p->bag,p->pocket)) {
        for(int i=0;i<BAG_POCKETS;i++) {
            if(bag_count(p->bag,i)) {p->pocket=i;break;}
        }
    }
    align_cursor(p);
}
void pack_init(Pack *p,Party *party,Bag *bag) {
    *p=(Pack){.party=party,.bag=bag,.pocket=BAG_MEDICINE};
}
void pack_open(Pack *p,Battle *battle,bool show_bag) {
    p->screen=show_bag?PACK_LIST:PACK_PARTY;
    p->battle=battle;
    p->notice=NULL;
    p->page=0;
    p->open_map=false;
    p->field_action=PACK_NO_FIELD;
    p->field_move=0;
    p->choice=0;
    p->pending=0;
    p->mon=battle?battle->index[battle->chooser]:0;
    if(p->mon>=party_count(p->party))p->mon=0;
    if (battle && show_bag) p->pocket=BAG_BALLS;
    if(show_bag)open_pocket(p);
    else align_cursor(p);
}
static unsigned candy_cap(const Pack *p) {
    return p->level_cap?p->level_cap:BD_LEVEL_CAP;
}
// Stop the selector at the first quantity which would reach the cap.
// The game uses the unrestricted level table unless level limits are enabled.
int pack_candy_limit(const Pack *p) {
    const PartyMon *raw=party_peek(p->party,p->mon);
    const BagItem *it=bag_item(pack_item(p));
    if(!raw || party_is_egg(raw) || !it || p->battle)return 0;
    BattleMon m;
    party_read(raw,&m);
    unsigned cap=candy_cap(p);
    if(m.level>=cap)return 0;
    unsigned need=cap-m.level;
    if(it->effect==BAG_FX_EXP_CANDY && it->manual) {
        unsigned max=bd_xp(m.species,cap);
        if(m.exp>=max)return 0;
        need=(max-m.exp+it->manual-1)/it->manual;
    } else if(it->effect!=BAG_FX_RARE_CANDY)return 0;
    unsigned count=bag_stack(p->bag,p->pocket,p->row[p->pocket]);
    return need<count?need:count;
}
unsigned pack_candy_level(const Pack *p) {
    const PartyMon *raw=party_peek(p->party,p->mon);
    const BagItem *it=bag_item(pack_item(p));
    if(!raw || !it)return 0;
    BattleMon m;
    party_read(raw,&m);
    unsigned cap=candy_cap(p);
    if(m.level>=cap)return m.level;
    if(it->effect==BAG_FX_RARE_CANDY) {
        unsigned n=m.level+p->quantity;
        return n>cap?cap:n;
    }
    unsigned xp=m.exp+it->manual*p->quantity;
    while(m.level<cap && xp>=bd_xp(m.species,m.level+1))m.level++;
    return m.level;
}
enum { USE, GIVE, CANCEL, SUMMARY, SWITCH, TAKE, REGISTER, UNREGISTER, TOSS,
       MOVES, ITEM, MOVE_ITEM, FIELD_MENU, MOVE_OPTION };

static int options(const Pack *p,int *out) {
    int n=0;
    if(p->screen==PACK_FIELD_MENU) {
        if(!p->battle) {
            uint16_t moves[BAG_FIELD_MOVES];
            n=bag_field_moves(p->bag,party_peek(p->party,p->mon),party_count(p->party)>1,moves);
            for(int i=0;i<n;i++)out[i]=MOVE_OPTION+moves[i];
        }
    } else if(p->screen==PACK_ITEM) {
        if(!p->battle && !party_is_egg(party_peek(p->party,p->mon))) {
            out[n++]=GIVE;
            out[n++]=TAKE;
            uint16_t held=party_item(party_peek(p->party,p->mon));
            if(held && !bag_is_mail(held))out[n++]=MOVE_ITEM;
        }
    } else if (p->screen==PACK_MEMBER) {
        if (p->battle && !party_is_egg(party_peek(p->party,p->mon))) out[n++]=SWITCH;
        out[n++]=SUMMARY;
        if (!p->battle) {
            if (party_count(p->party)>1) out[n++]=SWITCH;
            const PartyMon *mon=party_peek(p->party,p->mon);
            if(!party_is_egg(mon)) {
                out[n++]=MOVES;
                out[n++]=ITEM;
                if(bag_field_moves(p->bag,mon,party_count(p->party)>1,NULL))out[n++]=FIELD_MENU;
            }
        }
    } else {
        const BagItem *it=bag_item(pack_item(p));
        if (it) {
            if(p->battle || it->field_menu || !it->can_hold)out[n++]=USE;
            if(!p->battle) {
                if(it->can_hold && party_count(p->party))out[n++]=GIVE;
                if(it->can_hold)out[n++]=TOSS;
                if(bag_selectable(it->id))out[n++]=it->id==p->registered?UNREGISTER:REGISTER;
            }
        }
    }
    out[n++]=CANCEL;
    return n;
}
int pack_choices(const Pack *p,const char *labels[PACK_CHOICES]) {
    int opt[PACK_CHOICES],n=options(p,opt);
    static const char *const words[]={"Use","Give","Back","Summary","Switch","Take",
        "Register","Deselect","Toss","Moves","Item","Move","Field"};
    for(int i=0;i<n;i++)
        labels[i]=opt[i]<MOVE_OPTION?words[opt[i]]:bd_move(opt[i]-MOVE_OPTION)->name;
    return n;
}
static void use_item(Pack *p,uint16_t id) {
    const BagItem *item=bag_item(id);
    if(!item)return;
    if(p->battle) {
        Battle *b=p->battle;
        int row=p->row[p->pocket];
        if(item->pocket==BAG_BALLS) {
            if(battle_choose_item(b,id,row,0,-1))p->screen=PACK_CLOSED;
            else if(b->trainer)p->notice="You can't throw this Ball now.";
            else if(b->doubles && b->mon[1].hp && b->mon[3].hp)p->notice="There are two targets!";
            else if(!b->allow_box && party_count(p->party)==PARTY_CAPACITY)p->notice="The party and Boxes are full.";
            else p->notice="You can't throw this Ball now.";
        } else if(!item->battle_menu)p->notice="You can't use that in this battle.";
        else if(item->battle_menu==5)p->screen=PACK_USE;
        else if(battle_choose_item(b,id,row,b->index[b->chooser],-1))
            p->screen=PACK_CLOSED;
        else p->notice="It won't have any effect.";
    } else if(id==BAG_ESCAPE_ROPE) {
        p->field_action=PACK_ROPE;
        p->screen=PACK_LIST;
    } else if(id==BAG_SHELL_BOX) {
        p->pending=id;
        p->screen=PACK_LIST;
    } else if(id==BAG_SEA_MAP) {
        p->open_map=true;
        p->screen=PACK_CLOSED;
    } else if(id==BAG_SACRED_ASH) {
        bool used=bag_use_team_selected(p->bag,id,p->party,p->row[p->pocket]);
        p->notice=used?"Revived the team!":"It won't have any effect.";
        p->screen=PACK_LIST;
        align_cursor(p);
    } else if(item->field_menu==5 && !party_count(p->party)) {
        p->notice="You need a Pokémon first.";
    } else if(item->effect==BAG_FX_TEACH) {
        p->machine=id;
        p->screen=PACK_TEACH;
        p->choice=0;
    } else if(item->effect==BAG_FX_NO) {
        // DoItemEffect dispatches NoEffect before asking for a party member.
        p->notice="You can't use that here.";
    } else if(item->field_menu==5) {
        p->screen=PACK_USE;
    } else if(item->field_menu) {
        p->pending=id;
        p->screen=PACK_LIST;
    } else p->notice="You can't use that here.";
}

// Both Give paths share the same transaction. In particular, wait until
// Yes before removing anything, even when the old pocket looks full.
// bag_give can return the old item to the slot vacated by the last copy.
static void give_item(Pack *p,bool confirmed) {
    PartyMon *mon=party_at(p->party,p->mon);
    uint16_t id=pack_item(p),old=party_item(mon);
    const BagItem *it=bag_item(id);
    if(p->battle || !mon)return;
    if(party_is_egg(mon)) {p->notice="An Egg can't use or hold items.";return;}
    if(confirmed && (id!=p->offered || old!=p->held)) {
        p->notice="The items have changed.";
        return;
    }
    if(!it || !it->can_hold) {p->notice="That item can't be held.";return;}
    if(p->storage && bag_is_mail(id)) {p->notice="Mail can't be stored in a box.";return;}
    if(bag_is_mail(old)) {p->notice="Take the Mail first.";return;}
    if(old==id) {p->notice="Already holding that item.";return;}
    if(old && !confirmed) {
        p->give_screen=p->screen;
        p->offered=id;
        p->held=old;
        p->screen=PACK_EXCHANGE;
        p->choice=1;
        return;
    }
    int row=p->row[p->pocket];
    if(!(p->storage ? boxes_equip_selected(p->storage,p->box,p->slot,p->bag,mon,id,row) :
                      bag_give_selected(p->bag,id,mon,row))) {
        p->notice=old?"No room for the old item.":"Can't give that item.";
        return;
    }
    party_reconcile(p->party);
    char name[PARTY_NAME_SIZE];
    party_name(mon,name);
    snprintf(p->item_notice,sizeof(p->item_notice),"%s now holds %s.",name,bag_display_name(id));
    p->notice=p->item_notice;
    p->page=0;
    p->screen=p->screen==PACK_OFFER?PACK_PARTY:PACK_LIST;
    align_cursor(p);
}
static void take_item(Pack *p) {
    PartyMon *mon=party_at(p->party,p->mon);
    uint16_t id=party_item(mon);
    if(p->battle || !mon || party_is_egg(mon))return;
    if(!id) {p->notice="Not holding an item.";return;}
    if(!(p->storage ? boxes_equip(p->storage,p->box,p->slot,p->bag,mon,BAG_NONE) :
                      bag_take(p->bag,mon))) {p->notice="No room in your Bag.";return;}
    party_reconcile(p->party);
    snprintf(p->item_notice,sizeof(p->item_notice),"Put %s in the Bag.",bag_display_name(id));
    p->notice=p->item_notice;
    p->screen=PACK_PARTY;
}
static void target(Pack *p,uint16_t id) {
    PartyMon *m=party_at(p->party,p->mon);
    const BagItem *item=bag_item(id);
    if(!m || !item)return;
    if(party_is_egg(m)) {p->notice="An Egg can't use or hold items.";return;}
    // A machine must go through the lesson and replacement prompts.
    if(item->effect==BAG_FX_TEACH)return;
    if(p->screen!=PACK_PP && bag_pp_target(id)) {
        p->move=0;
        p->screen=PACK_PP;
        return;
    }
    int slot=p->screen==PACK_PP?p->move:-1;
    if(p->battle) {
        if(battle_choose_item(p->battle,id,p->row[p->pocket],p->mon,slot))
            p->screen=PACK_CLOSED;
        else p->notice="It won't have any effect.";
        return;
    }
    if(item->effect==BAG_FX_EVO_STONE) {
        p->pending=id;
        return;
    }
    unsigned before=m->bytes[PM_LEVEL];
    bool candy=item->effect==BAG_FX_RARE_CANDY || item->effect==BAG_FX_EXP_CANDY;
    if(candy && p->screen!=PACK_QUANTITY) {
        p->quantity=1;
        if(pack_candy_limit(p)>1) {
            p->screen=PACK_QUANTITY;
            return;
        }
    }
    if(!bag_use_selected(p->bag,id,m,slot,candy?p->quantity:1,candy_cap(p),p->row[p->pocket])) {
        p->notice="It won't have any effect.";
        return;
    }
    if(before!=m->bytes[PM_LEVEL]) {
        p->from_level=before;
        p->pending=id;
    } else p->notice="Used the item.";
    party_reconcile(p->party);
    p->screen=PACK_LIST;
    align_cursor(p);
}
static void lesson(Pack *p,MenuInput key) {
    int n=party_count(p->party);
    if(p->battle || !n || pack_item(p)!=p->machine || !bd_tm_move(p->machine)) {
        p->screen=PACK_LIST;
        align_cursor(p);
        return;
    }
    if(p->screen==PACK_TEACH)p->mon=step(p->mon,key.y,n);
    PartyMon *raw=party_at(p->party,p->mon);
    LessonStatus status=bag_lesson(p->bag,p->machine,raw);
    bool replace=status==LESSON_REPLACE;
    if(p->screen==PACK_TEACH) {
        if(key.back) {p->screen=PACK_LIST;return;}
        if(!key.ok)return;
        if(status==LESSON_KNOWN)p->notice="Already knows this move.";
        else if(status==LESSON_LOCKED)p->notice="HM moves can't be forgotten here.";
        else if(status==LESSON_EGG)p->notice="An Egg can't learn moves.";
        else if(!replace && status!=LESSON_OPEN)p->notice="Can't learn this move.";
        else {
            for(p->move=0;p->move<BD_MOVE_SLOTS;p->move++) {
                uint16_t old=party_move_id(raw,p->move);
                if(!old || (replace && !bd_hm_move(old)))break;
            }
            p->screen=PACK_COMPARE;
        }
        return;
    }
    if((unsigned)p->move>=BD_MOVE_SLOTS || (!replace && status!=LESSON_OPEN)) {
        p->screen=PACK_TEACH;
        return;
    }
    if(p->screen==PACK_COMPARE) {
        if(key.back) {p->screen=PACK_TEACH;return;}
        if(replace)p->move=step(p->move,key.y?key.y:key.x,BD_MOVE_SLOTS);
        if(!key.ok)return;
        p->forget=party_move_id(raw,p->move);
        if(replace) {
            if(bd_hm_move(p->forget)) {
                p->notice="HM moves can't be forgotten here.";
                return;
            }
            p->choice=1;
            p->screen=PACK_FORGET;
            return;
        }
    } else {
        if(key.back || (key.ok && p->choice)) {p->screen=PACK_COMPARE;return;}
        if(key.x || key.y) {p->choice^=1;return;}
        if(!key.ok)return;
    }
    if(replace!=(p->screen==PACK_FORGET) || p->forget!=party_move_id(raw,p->move) ||
       (!replace && p->forget) || !bag_use(p->bag,p->machine,raw,p->move)) {
        p->notice="The moves have changed.";
        p->screen=PACK_TEACH;
        return;
    }
    party_reconcile(p->party);
    char name[PARTY_NAME_SIZE];
    party_name(raw,name);
    snprintf(p->item_notice,sizeof(p->item_notice),"%s learned %s!",name,
             bd_move(bd_tm_move(p->machine))->name);
    p->notice=p->item_notice;
    p->screen=PACK_LIST;
    align_cursor(p);
}
static void option(Pack *p,MenuInput key) {
    int opt[PACK_CHOICES],n=options(p,opt);
    p->choice=step(p->choice,key.y,n);
    if(!key.back && !key.ok)return;
    int action=key.back?CANCEL:opt[p->choice];
    if(action>=MOVE_OPTION) {
        uint16_t move=action-MOVE_OPTION;
        switch(move) {
            case BD_SURF:p->field_action=PACK_SURF;break;
            case BD_FLY:p->field_action=PACK_FLY;break;
            case BD_DIVE:p->field_action=PACK_DIVE;break;
            case BD_DIG:p->field_action=PACK_DIG;break;
            case BD_TELEPORT:p->field_action=PACK_TELEPORT;break;
            case BD_SWEET_SCENT:p->field_action=PACK_SCENT;break;
            case BD_SOFTBOILED:case BD_MILK_DRINK: {
                BattleMon giver;
                party_read(party_peek(p->party,p->mon),&giver);
                if(giver.hp<=giver.max_hp/5) {
                    p->notice="Not enough HP to share.";
                    break;
                }
                p->origin=p->mon;
                p->mon=step(p->origin,1,party_count(p->party));
                p->screen=PACK_SHARE;
                break;
            }
            default:p->field_move=move;p->field_action=PACK_ASSIST;break;
        }
        return;
    }
    switch(action) {
        case CANCEL:
            if(p->screen==PACK_ITEM || p->screen==PACK_FIELD_MENU) {
                int parent=p->screen==PACK_ITEM?ITEM:FIELD_MENU;
                p->screen=PACK_MEMBER;
                n=options(p,opt);
                p->choice=0;
                for(int i=0;i<n;i++)if(opt[i]==parent)p->choice=i;
            } else p->screen=p->screen==PACK_MEMBER?PACK_PARTY:PACK_LIST;
            break;
        case GIVE:
            if(p->screen==PACK_ITEM) {
                p->screen=PACK_OFFER;
                p->page=0;
                open_pocket(p);
            } else p->screen=PACK_GIVE;
            break;
        case MOVE_ITEM:
            p->origin=p->mon;
            p->held=party_item(party_peek(p->party,p->mon));
            p->screen=PACK_MOVE_ITEM;
            break;
        case FIELD_MENU:p->screen=PACK_FIELD_MENU;p->choice=0;p->yaw=0;break;
        case ITEM:p->screen=PACK_ITEM;p->choice=0;break;
        case MOVES:p->screen=PACK_MOVES;p->move=0;p->origin=-1;break;
        case USE:use_item(p,pack_item(p));break;
        case REGISTER:case UNREGISTER:
            p->registered=opt[p->choice]==REGISTER?pack_item(p):BAG_NONE;
            p->screen=PACK_LIST;
            p->notice=p->registered?"Registered! Press L + R to use.":"Registration cleared.";
            break;
        case TOSS:
            p->quantity=1;
            p->screen=bag_stack(p->bag,p->pocket,p->row[p->pocket])>1?PACK_TOSS:PACK_DISCARD;
            p->choice=1;
            break;
        case SUMMARY:p->screen=PACK_SUMMARY;p->summary_page=SUMMARY_MOVES;p->detail=false;p->topic=0;p->yaw=0;break;
        case SWITCH:
            if(p->battle) {
                if (battle_choose(p->battle,BATTLE_SWITCH,p->mon)) p->screen=PACK_CLOSED;
                else p->notice="That Pokemon can't switch in.";
            } else {
                p->origin=p->mon;
                p->screen=PACK_SWAP;
            }
            break;
        case TAKE:take_item(p);break;
    }
}
uint16_t pack_registered(const Pack *p) {
    return bag_selectable(p->registered) && bag_quantity(p->bag,p->registered)?p->registered:BAG_NONE;
}

bool pack_arrange(Pack *p,bool sort) {
    if(p->battle || p->screen!=PACK_LIST || p->notice || !pack_item(p) || p->pocket==BAG_TMS)return false;
    p->page=0;
    if(sort) {
        if(!bag_sort(p->bag,p->pocket))return false;
        p->row[p->pocket]=p->first[p->pocket]=0;
    } else {
        p->origin=p->row[p->pocket];
        p->screen=PACK_MOVE;
    }
    return true;
}

static void manage_moves(Pack *p,MenuInput key) {
    PartyMon *mon=party_at(p->party,p->mon);
    if(!mon || party_is_egg(mon) || p->battle) {p->screen=PACK_PARTY;return;}
    if(key.back) {
        if(p->origin<0)p->screen=PACK_PARTY;
        else {p->move=p->origin;p->origin=-1;}
        return;
    }
    // The source cursor can cross Eggs, but a move in hand stays with
    // its owner. Stop at the first and last eligible member.
    if(key.x && p->origin<0) {
        int dir=key.x<0?-1:1;
        for(int i=p->mon+dir;i>=0 && i<party_count(p->party);i+=dir) {
            if(party_is_egg(party_peek(p->party,i)))continue;
            p->mon=i;
            p->move=0;
            break;
        }
        return;
    }
    BattleMon current;
    party_read(mon,&current);
    int count=0;
    while(count<BD_MOVE_SLOTS && current.move[count])count++;
    p->move=step(p->move,key.y,count);
    if(key.ok && count>1) {
        if(p->origin<0)p->origin=p->move;
        else {
            party_swap_moves(mon,p->origin,p->move);
            p->origin=-1;
        }
    }
}

void pack_update(Pack *p,const MenuInput *input) {
    const MenuInput key=*input;
    int n=party_count(p->party);
    bool required=p->battle && p->battle->phase==BATTLE_SWITCH_REQUIRED;
    if(p->notice) {
        if(key.ok || key.back || key.start || key.x || key.y) p->notice=NULL;
        return;
    }
    if(key.start && !required) {p->screen=PACK_CLOSED;return;}
    switch(p->screen) {
        case PACK_OFFER:
        case PACK_LIST: {
            bool giving=p->screen==PACK_OFFER;
            if(key.back) {p->screen=giving?PACK_ITEM:PACK_CLOSED;p->choice=0;break;}
            if(key.z && !giving && !p->battle) {p->screen=PACK_PARTY;break;}
            if(key.x || key.y) p->page=0;
            if(key.more) p->page++;
            p->pocket=step(p->pocket,key.x,BAG_POCKETS);
            int k=p->pocket;
            // Only up/down wraps. Returning to a pocket whose last stack
            // was spent in battle lets align_cursor keep the nearest row.
            if(key.y)p->row[k]=step(p->row[k],key.y,bag_count(p->bag,k));
            align_cursor(p);
            if(key.ok && pack_item(p)) {
                if(giving)give_item(p,false);
                else {p->screen=PACK_ACTION;p->choice=0;}
            }
            break;
        }
        case PACK_EXCHANGE:
            if(key.back)p->screen=p->give_screen;
            else if(key.x || key.y)p->choice^=1;
            else if(key.ok) {
                p->screen=p->give_screen;
                if(!p->choice)give_item(p,true);
            }
            break;
        case PACK_MOVE: {
            int pocket=p->pocket;
            if(key.back) {p->row[pocket]=p->origin;p->screen=PACK_LIST;}
            else if(key.ok) {
                bag_move(p->bag,pocket,p->origin,p->row[pocket]);
                p->screen=PACK_LIST;
            } else p->row[pocket]=step(p->row[pocket],key.y,bag_count(p->bag,pocket));
            align_cursor(p);
            break;
        }
        case PACK_TOSS: {
            if(key.back) {p->screen=PACK_LIST;break;}
            int maximum=bag_stack(p->bag,p->pocket,p->row[p->pocket]);
            int count=p->quantity-key.y+10*key.x;
            if(key.z)count=maximum;
            if(count<1)count=(key.y && p->quantity==1)?maximum:1;
            if(count>maximum)count=(key.y && p->quantity==maximum)?1:maximum;
            p->quantity=count;
            if(key.ok) {p->choice=1;p->screen=PACK_DISCARD;}
            break;
        }
        case PACK_DISCARD: {
            if(key.back) {p->screen=PACK_LIST;break;}
            if(key.x || key.y)p->choice^=1;
            else if(key.ok) {
                const BagItem *item=bag_item(pack_item(p));
                if(!p->choice && !p->battle && item && item->can_hold &&
                   bag_remove_stack(p->bag,p->pocket,p->row[p->pocket],p->quantity))
                    p->notice="Threw away the item.";
                p->screen=PACK_LIST;
                p->page=0;
                align_cursor(p);
            }
            break;
        }
        case PACK_ACTION:
        case PACK_ITEM:
        case PACK_FIELD_MENU:
        case PACK_MEMBER:option(p,key);break;
        case PACK_MOVES:manage_moves(p,key);break;
        case PACK_TEACH:case PACK_COMPARE:case PACK_FORGET:
            lesson(p,key);
            break;
        case PACK_PP: {
            if(key.back) {p->screen=PACK_USE;break;}
            BattleMon m;
            party_read(party_peek(p->party,p->mon),&m);
            int count=0;
            while(count<4 && m.move[count]) count++;
            p->move=step(p->move,key.y,count);
            if(key.ok && count) target(p,pack_item(p));
            break;
        }
        case PACK_QUANTITY: {
            if(key.back) {p->screen=PACK_USE;break;}
            int limit=pack_candy_limit(p);
            if(!limit) {p->screen=PACK_USE;break;}
            int q=p->quantity-key.y+10*key.x;
            if(key.z)q=limit;
            p->quantity=q<1?1:q>limit?limit:q;
            if(key.ok)target(p,pack_item(p));
            break;
        }
        case PACK_GIVE:
        case PACK_USE:
            p->mon=step(p->mon,key.y,n);
            if(key.back) p->screen=PACK_LIST;
            else if(key.ok && p->screen==PACK_GIVE)give_item(p,false);
            else if(key.ok) target(p,pack_item(p));
            break;
        case PACK_PARTY:
            if(key.back && !required) {p->screen=PACK_CLOSED;break;}
            if(key.z && !p->battle) {p->screen=PACK_LIST;p->page=0;open_pocket(p);break;}
            p->mon=step(p->mon,key.y,n);
            if(key.ok && n) {p->screen=PACK_MEMBER;p->choice=0;}
            break;
        case PACK_SUMMARY:
            if (key.x) {p->mon=step(p->mon,key.x,n);p->yaw=0;}
            if(party_is_egg(party_peek(p->party,p->mon))) {
                p->detail=false;
                if(key.back)p->screen=PACK_PARTY;
                break;
            }
            if(p->detail) {
                const PartyMon *mon=party_peek(p->party,p->mon);
                int size=1;
                if(mon) {
                    BattleMon view;
                    party_read(mon,&view);
                    while(size<=4 && view.move[size-1])size++;
                }
                if(p->topic>=size)p->topic=0;
                p->topic=step(p->topic,key.y,size);
                if(key.back || key.z)p->detail=false;
            } else {
                if(key.y || key.z)p->summary_page=step(p->summary_page,key.z?1:key.y,SUMMARY_PAGES);
                if(key.ok || key.back)p->screen=PACK_PARTY;
            }
            break;
        case PACK_SHARE:
            if(key.back) {p->mon=p->origin;p->screen=PACK_PARTY;break;}
            p->mon=step(p->mon,key.y,n);
            if(key.ok) {
                if(!care_share_hp(p->party,p->origin,p->mon))p->notice="Can't share HP with this member.";
                else {
                    p->notice="Shared some HP!";
                    p->mon=p->origin;
                    p->screen=PACK_PARTY;
                }
            }
            break;
        case PACK_MOVE_ITEM: {
            if(key.back) {p->mon=p->origin;p->screen=PACK_ITEM;break;}
            p->mon=step(p->mon,key.y,n);
            if(!key.ok)break;
            if(p->mon==p->origin) {p->screen=PACK_ITEM;break;}
            BoxResult result=boxes_move_item(NULL,p->party,BOX_PARTY,p->origin,
                                              BOX_PARTY,p->mon,p->held);
            p->notice=boxes_item_problem(result);
            if(!p->notice)p->screen=PACK_PARTY;
            break;
        }
        case PACK_SWAP:
            if(key.back) {p->mon=p->origin;p->screen=PACK_PARTY;break;}
            p->mon=step(p->mon,key.y,n);
            if(key.ok) {party_swap(p->party,p->origin,p->mon);p->screen=PACK_PARTY;}
            break;
        default:break;
    }
}
