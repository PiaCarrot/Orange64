// The storage grid and the Pokédex never coexist. The shared scratch
// party holds only the inspected box member, never a withdrawn Pokémon.
_Static_assert(sizeof(PcBrowse)<=sizeof(DexBrowse),"PC viewer workspace");

static bool pc_preview(Adventure *a,int slot) {
    Records *r=&a->records;
    Pack *p=&r->pc.viewer;
    if(r->team) {
        if(!party_peek(&a->party,slot))return false;
        p->mon=r->selection=slot;
    } else {
        PartyMon mon;
        if(!boxes_get(&a->boxes,a->boxes.active,slot,&mon))return false;
        party_init(p->party);
        if(!party_add(p->party,&mon))return false;
        p->storage=&a->boxes;
        p->box=a->boxes.active;
        p->slot=r->row=slot;
        p->mon=0;
    }
    p->yaw=0;
    p->topic=0;
    if(party_is_egg(party_peek(p->party,p->mon)))p->detail=false;
    return true;
}

static void pc_member(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Records *r=&a->records;
    PcBrowse *v=&r->pc;
    Pack *p=&v->viewer;
    if(v->panel==PC_SUMMARY) {
        summary_controls(p,g,c,&k,dt);
        if(k.x && !k.back && !k.start) {
            int n=r->team?party_count(&a->party):BOX_CAPACITY;
            int first=current_slot(r);
            for(int i=1;i<n;i++) {
                int slot=cycle(first,k.x*i,n);
                if(pc_preview(a,slot)) {
                    g->cry=summary_cry(p);
                    break;
                }
            }
            k.x=0;
        }
    }
    if(k.back || k.ok)g->sfx=SFX_READ_TEXT_2;
    pack_update(p,&k);
    if(v->panel==PC_ITEM && p->screen==PACK_MOVE_ITEM) {
        // Carry a reference only. The source is unchanged until A places it.
        r->from_team=r->team;
        r->from=a->boxes.active;
        r->source=current_slot(r);
        r->action=RECORD_HELD_ITEM;
        v->panel=PC_GRID;
        g->sfx=SFX_CHOOSE_PC_OPTION;
        return;
    }
    // Item uses the same Give/Take, Bag and exchange dialogs as the party.
    // Stay on a successful transaction until its receipt is acknowledged.
    if(!p->notice && (p->screen==PACK_PARTY || p->screen==PACK_MEMBER ||
                     p->screen==PACK_CLOSED))v->panel=PC_GRID;
}

static void pc_rename(Boxes *pc,PcBrowse *v,Game *g,MenuInput k) {
    int x=cycle(v->cursor%STORY_COLUMNS,k.x,STORY_COLUMNS);
    int y=cycle(v->cursor/STORY_COLUMNS,k.y,STORY_ROWS);
    v->cursor=x+y*STORY_COLUMNS;
    size_t n=strlen(v->name);
    if(k.back) {
        if(n)v->name[n-1]=0;
        else v->panel=PC_SETTINGS;
        g->sfx=SFX_READ_TEXT_2;
    } else if(k.z) {
        v->panel=PC_SETTINGS;
        g->sfx=SFX_READ_TEXT_2;
    } else if(k.start) {
        while(n && v->name[n-1]==' ')v->name[--n]=0;
        if(n && boxes_set_name(pc,pc->active,v->name)) {
            v->panel=PC_GRID;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
    } else if(k.ok && n<BOX_NAME_SIZE-1) {
        char ch=story_letter(v->cursor);
        if(!n && ch==' ')return;
        v->name[n]=ch;
        v->name[n+1]=0;
        if(!n && v->cursor<26)v->cursor+=26;
        g->sfx=SFX_READ_TEXT_2;
    }
}

static void pc_research(Adventure *a,Game *g,MenuInput k) {
    PcBrowse *v=&a->records.pc;
    if(v->panel==PC_FAREWELL || k.back || k.start) {
        if(k.ok || k.back || k.start) {
            v->panel=PC_GRID;
            g->sfx=SFX_READ_TEXT_2;
        }
        return;
    }
    if(k.x || k.y) {
        v->cursor=!v->cursor;
        return;
    }
    if(!k.ok)return;
    if(!v->cursor) {
        v->panel=PC_GRID;
        g->sfx=SFX_READ_TEXT_2;
        return;
    }
    BoxResult status=boxes_send(&a->boxes,&a->party,&a->bag,&v->ivy);
    if(status!=BOX_OK) {
        a->notice=problem(status);
        v->panel=PC_GRID;
        return;
    }
    if(a->records.team && a->records.selection>=party_count(&a->party))
        a->records.selection=party_count(&a->party)-1;
    v->panel=PC_FAREWELL;
    g->cry=party_species(&v->ivy.mon);
    g->sfx=SFX_CHOOSE_PC_OPTION;
}

static bool pc_input(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Boxes *pc=&a->boxes;
    Records *r=&a->records;
    PcBrowse *v=&r->pc;
    if(v->panel==PC_GRID) {
        if(k.back || k.start)return false;
        if(c.edit_time) {
            v->panel=PC_SETTINGS;
            v->choice=0;
            g->sfx=SFX_MENU;
        } else if(c.team || c.bag) {
            Pack *p=&v->viewer;
            pack_init(p,r->team?&a->party:&v->preview,&a->bag);
            if(!pc_preview(a,current_slot(r)))a->notice=problem(BOX_EMPTY);
            else if(c.bag && party_is_egg(party_peek(p->party,p->mon)))
                a->notice="An Egg can't use or hold items.";
            else if(c.bag) {
                v->panel=PC_ITEM;
                p->screen=PACK_ITEM;
                g->sfx=SFX_MENU;
            } else {
                v->panel=PC_SUMMARY;
                p->screen=PACK_SUMMARY;
                g->cry=summary_cry(p);
            }
        } else return false;
    } else if(v->panel==PC_SUMMARY || v->panel==PC_ITEM)pc_member(a,g,c,k,dt);
    else if(v->panel==PC_IVY || v->panel==PC_FAREWELL)pc_research(a,g,k);
    else if(v->panel==PC_NAME)pc_rename(pc,v,g,k);
    else if(k.back || k.start) {
        v->panel=k.start || v->panel==PC_SETTINGS?PC_GRID:PC_SETTINGS;
        g->sfx=SFX_READ_TEXT_2;
    } else if(v->panel==PC_SETTINGS) {
        v->choice=cycle(v->choice,k.y,BOX_OPTIONS);
        if(k.ok) {
            switch(v->choice) {
            case BOX_RENAME:v->panel=PC_NAME;v->name[0]=0;v->cursor=0;break;
            case BOX_PALETTE:v->panel=PC_THEME;v->cursor=pc->theme[pc->active];break;
            case BOX_SELECT:v->panel=PC_JUMP;v->cursor=pc->active;break;
            case BOX_IVY: {
                BoxResult status=boxes_research(pc,&a->party,r->team?BOX_PARTY:pc->active,
                                                 current_slot(r),&v->ivy);
                a->notice=problem(status);
                v->panel=status==BOX_OK?PC_IVY:PC_GRID;
                v->cursor=0; // No, even after choosing Yes for another member.
                break;
            }
            default:v->panel=PC_GRID;break;
            }
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
    } else if(v->panel==PC_THEME) {
        v->cursor=cycle(v->cursor,k.x+5*k.y,BOX_THEME_COUNT);
        if(k.ok) {
            pc->theme[pc->active]=v->cursor;
            v->panel=PC_GRID;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
    } else if(v->panel==PC_JUMP) {
        v->cursor=cycle(v->cursor,k.x+6*k.y,BOX_COUNT);
        if(k.ok) {
            pc->active=v->cursor;
            v->panel=PC_GRID;
            g->sfx=SFX_SWITCH_POCKETS;
        }
    }
    return true;
}
