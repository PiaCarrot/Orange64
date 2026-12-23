#include "pack.h"
#include "care.h"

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
    p->choice=0;
    p->pending=0;
    p->mon=battle?battle->index[battle->chooser]:0;
    if(p->mon>=party_count(p->party))p->mon=0;
    if (battle && show_bag) p->pocket=BAG_BALLS;
    if (show_bag && !bag_count(p->bag,p->pocket)) {
        for (int i=0;i<BAG_POCKETS;i++) {
            if (bag_count(p->bag,i)) {p->pocket=i;break;}
        }
    }
    align_cursor(p);
}
// Stop the selector at the first quantity which would reach the cap.
// The game uses the unrestricted level table unless level limits are enabled.
int pack_candy_limit(const Pack *p) {
    const PartyMon *raw=party_peek(p->party,p->mon);
    const BagItem *it=bag_item(pack_item(p));
    if(!raw || party_is_egg(raw) || !it || p->battle)return 0;
    BattleMon m;
    party_read(raw,&m);
    unsigned cap=bag_level_cap(false,0);
    if(m.level>=cap)return 0;
    unsigned need=cap-m.level;
    if(it->effect==BAG_FX_EXP_CANDY && it->manual) {
        unsigned max=bd_xp(m.species,cap);
        if(m.exp>=max)return 0;
        need=(max-m.exp+it->manual-1)/it->manual;
    } else if(it->effect!=BAG_FX_RARE_CANDY)return 0;
    unsigned count=bag_quantity(p->bag,it->id);
    if(count>BAG_STACK_MAX)count=BAG_STACK_MAX;
    return need<count?need:count;
}
unsigned pack_candy_level(const Pack *p) {
    const PartyMon *raw=party_peek(p->party,p->mon);
    const BagItem *it=bag_item(pack_item(p));
    if(!raw || !it)return 0;
    BattleMon m;
    party_read(raw,&m);
    unsigned cap=bag_level_cap(false,0);
    if(it->effect==BAG_FX_RARE_CANDY) {
        unsigned n=m.level+p->quantity;
        return n>cap?cap:n;
    }
    unsigned xp=m.exp+it->manual*p->quantity;
    while(m.level<cap && xp>=bd_xp(m.species,m.level+1))m.level++;
    return m.level;
}
enum { USE, GIVE, CANCEL, SUMMARY, SWITCH, TAKE, SOFTBOILED, MILK_DRINK, DIG_MOVE, TELEPORT, SWEET_SCENT, SURF_MOVE, FLY_MOVE, DIVE_MOVE };
static void append_field(int *out,int *n,int action) {
    for(int i=0;i<*n;i++)if(out[i]==action)return;
    out[(*n)++]=action;
}
static int options(const Pack *p,int *out) {
    int n=0;
    if (p->screen==PACK_MEMBER) {
        if (p->battle && !party_is_egg(party_peek(p->party,p->mon))) out[n++]=SWITCH;
        out[n++]=SUMMARY;
        if (!p->battle) {
            if (party_count(p->party)>1) out[n++]=SWITCH;
            BattleMon m;
            party_read(party_peek(p->party,p->mon),&m);
            if (!party_is_egg(party_peek(p->party,p->mon))) {
                if(m.item)out[n++]=TAKE;
                // GetMonFieldMoveItems preserves move order. The two HP
                // donors share one action, even if the user knows both.
                bool donor=false;
                for(int i=0;i<BD_MOVE_SLOTS;i++)switch(m.move[i]) {
                    case BD_SOFTBOILED:case BD_MILK_DRINK:
                        if(!donor && party_count(p->party)>1)
                            out[n++]=m.move[i]==BD_MILK_DRINK?MILK_DRINK:SOFTBOILED;
                        donor=true;
                        break;
                    case BD_DIG:append_field(out,&n,DIG_MOVE);break;
                    case BD_TELEPORT:append_field(out,&n,TELEPORT);break;
                    case BD_SWEET_SCENT:append_field(out,&n,SWEET_SCENT);break;
                }
                // A compatible machine can enable a field action without
                // taking a battle move slot. HMs must still be in the Bag.
                if(bag_quantity(p->bag,BAG_TM_DIG) && bd_can_learn_tm(m.species,BD_DIG))
                    append_field(out,&n,DIG_MOVE);
                static const uint16_t hm[]={BD_SURF,BD_FLY,BD_DIVE};
                for(int i=0;i<3;i++)if(bag_ride_user(p->bag,party_peek(p->party,p->mon),hm[i]))
                    append_field(out,&n,SURF_MOVE+i);
            }
        }
    } else {
        const BagItem *it=bag_item(pack_item(p));
        if (it) {
            out[n++]=USE;
            if (it->can_hold && !p->battle && party_count(p->party)) out[n++]=GIVE;
        }
    }
    out[n++]=CANCEL;
    return n;
}
int pack_choices(const Pack *p,const char *labels[PACK_CHOICES]) {
    int opt[PACK_CHOICES],n=options(p,opt);
    static const char *const words[]={"Use","Give","Back","Summary","Switch","Take item",
        "Softboiled","Milk Drink","Dig","Teleport","Sweet Scent","Surf","Fly","Dive"};
    for (int i=0;i<n;i++) labels[i]=words[opt[i]];
    return n;
}
static void use_item(Pack *p,uint16_t id) {
    const BagItem *item=bag_item(id);
    if(!item)return;
    if(p->battle) {
        Battle *b=p->battle;
        if(item->pocket==BAG_BALLS) {
            if(b->trainer)p->notice="You can't catch a Trainer's Pokemon.";
            else if(battle_choose_target(b,BATTLE_BALL,0,-1,id,false))p->screen=PACK_CLOSED;
            else if(b->doubles && b->mon[1].hp && b->mon[3].hp)p->notice="There are two targets!";
            else if(!b->allow_box && party_count(p->party)==PARTY_CAPACITY)p->notice="The party and Boxes are full.";
            else p->notice="You can't throw this Ball now.";
        } else if(!item->battle_menu)p->notice="You can't use that in this battle.";
        else if(item->battle_menu==5)p->screen=PACK_USE;
        else if(battle_choose_target(b,BATTLE_ITEM,b->index[b->chooser],-1,id,false))
            p->screen=PACK_CLOSED;
        else p->notice="It won't have any effect.";
    } else if(id==BAG_ESCAPE_ROPE) {
        p->field_action=PACK_ROPE;
        p->screen=PACK_LIST;
    } else if(id==BAG_SHELL_BOX) {
        p->screen=PACK_LIST;
    } else if(id==BAG_SEA_MAP) {
        p->open_map=true;
        p->screen=PACK_CLOSED;
    } else if(id==BAG_SACRED_ASH) {
        p->notice=bag_use_team(p->bag,id,p->party)?"Revived the team!":"It won't have any effect.";
        p->screen=PACK_LIST;
        align_cursor(p);
    } else if(item->field_menu==5 || item->effect==BAG_FX_EVO_STONE) {
        if(!party_count(p->party))p->notice="You need a Pokemon first.";
        else p->screen=PACK_USE;
    } else if(item->field_menu && item->effect!=BAG_FX_NO) {
        p->pending=id;
        p->screen=PACK_LIST;
    } else p->notice="You can't use that here.";
}

static void target(Pack *p,uint16_t id) {
    PartyMon *m=party_at(p->party,p->mon);
    const BagItem *item=bag_item(id);
    if(!m || !item)return;
    if(party_is_egg(m)) {p->notice="An Egg can't use or hold items.";return;}
    if(p->screen==PACK_GIVE) {
        if(!bag_give(p->bag,id,m)) {p->notice="Couldn't change the held item.";return;}
        p->notice="Changed the held item.";
    } else {
        bool teach=item->effect==BAG_FX_TEACH;
        if(p->screen!=PACK_PP) {
            if(teach && !bag_can_teach(p->bag,id,m)) {p->notice="Can't learn this move.";return;}
            BattleMon current;
            party_read(m,&current);
            if(bag_pp_target(id) || (teach && current.move[3])) {
                p->move=0;
                p->screen=PACK_PP;
                return;
            }
        }
        int slot=p->screen==PACK_PP?p->move:-1;
        if(p->battle) {
            if(battle_choose_target(p->battle,BATTLE_ITEM,p->mon,slot,id,false))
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
        if(candy?!bag_candy(p->bag,id,m,p->quantity,bag_level_cap(false,0)):!bag_use(p->bag,id,m,slot)) {
            p->notice="It won't have any effect.";
            return;
        }
        if(before!=m->bytes[PM_LEVEL]) {
            p->from_level=before;
            p->pending=id;
        } else p->notice=teach?"Learned the move!":"Used the item.";
    }
    party_reconcile(p->party);
    p->screen=PACK_LIST;
    align_cursor(p);
}
static void option(Pack *p,MenuInput key) {
    int opt[PACK_CHOICES],n=options(p,opt);
    p->choice=step(p->choice,key.y,n);
    if(!key.back && !key.ok)return;
    switch(key.back?CANCEL:opt[p->choice]) {
        case CANCEL:p->screen=p->screen==PACK_MEMBER?PACK_PARTY:PACK_LIST;break;
        case GIVE:p->screen=PACK_GIVE;break;
        case USE:use_item(p,pack_item(p));break;
        case SURF_MOVE:p->field_action=PACK_SURF;break;
        case FLY_MOVE:p->field_action=PACK_FLY;break;
        case DIVE_MOVE:p->field_action=PACK_DIVE;break;
        case DIG_MOVE:p->field_action=PACK_DIG;break;
        case TELEPORT:p->field_action=PACK_TELEPORT;break;
        case SWEET_SCENT:p->field_action=PACK_SCENT;break;
        case SUMMARY:p->screen=PACK_SUMMARY;p->stats=p->detail=false;p->topic=0;p->yaw=0;break;
        case SWITCH:
            if(p->battle) {
                if (battle_choose(p->battle,BATTLE_SWITCH,p->mon)) p->screen=PACK_CLOSED;
                else p->notice="That Pokemon can't switch in.";
            } else {
                p->origin=p->mon;
                p->screen=PACK_SWAP;
            }
            break;
        case SOFTBOILED:case MILK_DRINK: {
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
        case TAKE:
            p->notice=bag_take(p->bag,party_at(p->party,p->mon))?
                "Put the held item in your Bag.":"No room in your Bag.";
            party_reconcile(p->party);
            p->screen=PACK_PARTY;
            break;
    }
}
void pack_update(Pack *p,MenuInput key) {
    int n=party_count(p->party);
    bool required=p->battle && p->battle->phase==BATTLE_SWITCH_REQUIRED;
    if(p->notice) {
        if(key.ok || key.back || key.start || key.x || key.y) p->notice=NULL;
        return;
    }
    if(key.start && !required) {p->screen=PACK_CLOSED;return;}
    switch(p->screen) {
        case PACK_LIST: {
            if(key.back) {p->screen=PACK_CLOSED;break;}
            if(key.z && !p->battle) {p->screen=PACK_PARTY;break;}
            if(key.x || key.y) p->page=0;
            if(key.more) p->page++;
            p->pocket=step(p->pocket,key.x,BAG_POCKETS);
            int k=p->pocket;
            p->row[k]=step(p->row[k],key.y,bag_count(p->bag,k));
            align_cursor(p);
            if(key.ok && pack_item(p)) {p->screen=PACK_ACTION;p->choice=0;}
            break;
        }
        case PACK_ACTION:
        case PACK_MEMBER:option(p,key);break;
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
            else if(key.ok) target(p,pack_item(p));
            break;
        case PACK_PARTY:
            if(key.back && !required) {p->screen=PACK_CLOSED;break;}
            if(key.z && !p->battle) {pack_open(p,NULL,true);break;}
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
                if(key.y || key.z)p->stats=!p->stats;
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
        case PACK_SWAP:
            p->mon=step(p->mon,key.y,n);
            if(key.ok) party_swap(p->party,p->origin,p->mon);
            if(key.ok || key.back) p->screen=PACK_PARTY;
            break;
        default:break;
    }
}
