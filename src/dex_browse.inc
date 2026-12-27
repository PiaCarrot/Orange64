// IslandWalker's Pokedex_SearchForMons checks sightings, not the global
// species list. Keep both type checks on a single appearance. A family can
// have a Dark regional form and a Normal original without a Dark/Normal form.
unsigned records_type(unsigned slot) {
    static const uint8_t type[DEX_SEARCH_TYPES]={
        255,BD_NORMAL,BD_FIRE,BD_WATER,BD_GRASS,BD_ELECTRIC,BD_ICE,
        BD_FIGHTING,BD_POISON,BD_GROUND,BD_FLYING,BD_PSYCHIC_TYPE,
        BD_BUG,BD_ROCK,BD_GHOST,BD_DRAGON,BD_DARK,BD_STEEL,BD_FAIRY
    };
    return slot<DEX_SEARCH_TYPES?type[slot]:255;
}
bool records_mega(const FieldDex *d) {
    for(int id=BD_FIRST_MEGA_POKEMON;id<=BD_VICTREEBEL_VALENCIA_MEGA;id++)
        if(has_bit(d->seen,id))return true;
    return false;
}

static bool dex_match(const FieldDex *d,const DexQuery *q,unsigned id) {
    // The base list is a view of the exact flags used by Oak. A shared
    // battle form sets its parent flag, a regional form has its own.
    if(q->group==DEX_GROUP_BASE) {
        if(id>BD_CERULEDGE || !dex_registered(d,id,false))return false;
    } else if(!has_bit(d->seen,id))return false;
    if(q->status && (q->status==1)!=dex_registered(d,id,true))return false;
    if(q->group>=DEX_GROUP_NUMBERED && q->group<=DEX_GROUP_WHITE &&
       bd_dex_mark(bd_base_species(id))!=q->group-DEX_GROUP_NUMBERED)return false;
    if(q->group==DEX_GROUP_FORMS && (id<BD_FORM_POKEMON || id>=BD_AEGISLASH_SHIELD))return false;
    if(q->group==DEX_GROUP_MEGA &&
       (id<BD_FIRST_MEGA_POKEMON || id>BD_VICTREEBEL_VALENCIA_MEGA))return false;
    const BdSpecies *s=bd_species(id);
    for(int t=0;t<2;t++)if(q->type[t]) {
        unsigned type=records_type(q->type[t]);
        if(type!=s->type[0] && type!=s->type[1])return false;
    }
    return true;
}

static unsigned dex_tally(const FieldDex *d,const DexQuery *q) {
    unsigned count=0;
    for(unsigned id=1;id<=BD_NUM_POKEMON;id++)if(dex_match(d,q,id))count++;
    return count;
}

// Build once at Apply, keeping entries in regional order within each group.
// A-Z collates forms under the species' name, even when their labels have
// prefixes. Results are exact IDs so scrolling costs no extra type scans.
static void dex_collect(const FieldDex *d,DexBrowse *v) {
    v->count=0;
    if(v->active.abc) {
        for(unsigned k=1;k<=BD_NUM_POKEMON;k++) {
            unsigned id=bd_dex_alphabetical(k);
            if(dex_match(d,&v->active,id))v->result[v->count++]=id;
        }
        return;
    }
    for(unsigned k=1;k<=BD_NUM_DEX_POKEMON;k++) {
        unsigned family=bd_dex_species(k);
        if(!has_bit(d->family_seen,family))continue;
        if(dex_match(d,&v->active,family))v->result[v->count++]=family;
        if(v->active.group==DEX_GROUP_BASE)continue;
        for(unsigned id=bd_next_form(family);id;id=bd_next_form(id))
            if(dex_match(d,&v->active,id))v->result[v->count++]=id;
    }
}

static void dex_location(Adventure *a,const Game *g) {
    static const int period[DEX_TIMES]={-1,IW_MORN,IW_DAY,IW_EVE,IW_NITE};
    Records *r=&a->records;
    DexBrowse *v=&r->dex;
    unsigned id=records_species(a,r->row);
    // A Mega or in-battle state lives where its immediate parent lives.
    // Regional forms have their own habitat. Do not collapse them further.
    FieldVisits seen=g->visited;
    if(!(a->islands.east&EAST_BLOOD_MOON))
        for(int i=FUKUHARA_1F;i<=FUKUHARA_B3F;i++)field_forget(&seen,i);
    v->top=0;
    v->places=encounter_habitats(flag_index(id),period[v->time],&seen,v->habitat,AREAS);
}

// Keep the currently inspected appearance selected when returning from
// exact search results to the one-row-per-family gallery, or toggling Z.
static void dex_anchor(Adventure *a,unsigned id) {
    Records *r=&a->records;
    unsigned family=bd_base_species(id);
    r->row=r->first=r->dex_form=0;
    if(id && (r->all || dex_known(&a->book,id,false))) {
        for(int i=1;i<=BD_NUM_DEX_POKEMON;i++) {
            unsigned entry=bd_dex_species(i);
            if(entry==family)break;
            if(r->all || dex_known(&a->book,entry,false))r->row++;
        }
        int count=records_forms(&a->book,family);
        for(int i=0;i<count;i++)
            if(gallery_form(&a->book,family,i,NULL)==id) {r->dex_form=i;break;}
    }
    scroll(r,records_count(a),8);
}

static void dex_query(Adventure *a,Game *g,MenuInput k) {
    Records *r=&a->records;
    DexBrowse *v=&r->dex;
    DexQuery *q=&v->draft;
    bool jump=(a->north.jobs&NORTH_JUMP_DEX)!=0;
    if(k.back || k.start) {
        v->panel=DEX_LIST;
        g->sfx=SFX_READ_TEXT_2;
        return;
    }
    if(k.z) {
        *q=(DexQuery){0};
        v->cursor=0;
    } else if(k.y) {
        v->cursor=cycle(v->cursor,k.y,DEX_GO+1+jump);
        g->sfx=SFX_READ_TEXT_2;
        return;
    } else if(k.x) {
        switch(v->cursor) {
        case DEX_COLLECTION:q->group=cycle(q->group,k.x,DEX_GROUP_MEGA+records_mega(&a->book));break;
        case DEX_STATUS:q->status=cycle(q->status,k.x,3);break;
        case DEX_TYPE_A:case DEX_TYPE_B: {
            int t=v->cursor-DEX_TYPE_A;
            do q->type[t]=cycle(q->type[t],k.x,DEX_SEARCH_TYPES);
            while(q->type[t] && q->type[t]==q->type[t^1]);
            break;
        }
        case DEX_ORDER:q->abc=!q->abc;break;
        default:return;
        }
    } else if(k.ok) {
        if(jump && v->cursor==DEX_JUMP) {
            v->last_row=r->row;v->last_first=r->first;v->jump=true;
            r->screen=RECORD_JUMP;r->row=r->first=0;r->yaw=0;
            north_record(a);
        } else {
            if(!v->matches) {a->notice="No matches. Try a different filter.";return;}
            v->active=*q;
            dex_collect(&a->book,v);
            v->filtered=true;v->panel=DEX_LIST;
            r->row=r->first=r->dex_form=0;
            r->yaw=0;r->alternate=false;
        }
        g->sfx=SFX_CHOOSE_PC_OPTION;
        return;
    } else return;
    v->matches=dex_tally(&a->book,q);
    g->sfx=SFX_CHANGE_DEX_MODE;
}

static void pokedex(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    Records *r=&a->records;
    DexBrowse *v=&r->dex;
    if(v->panel==DEX_QUERY) {dex_query(a,g,k);return;}
    if(v->panel==DEX_AREA) {
        if(k.back || c.bag || k.start) {
            v->panel=DEX_LIST;
            g->sfx=SFX_READ_TEXT_2;
        } else if(k.x) {
            v->time=cycle(v->time,k.x,DEX_TIMES);
            dex_location(a,g);
            g->sfx=SFX_SWITCH_POCKETS;
        } else if(k.y && v->places>1) {
            v->top=cycle(v->top,k.y,v->places);
            g->sfx=SFX_READ_TEXT_2;
        }
        return;
    }
    unsigned id=records_species(a,r->row);
    if(k.start) {
        v->panel=DEX_QUERY;v->draft=v->active;v->cursor=0;
        v->matches=dex_tally(&a->book,&v->draft);
        g->sfx=SFX_MENU;
        return;
    }
    if(k.z && r->alternate && dex_registered(&a->book,id,true)) {
        v->imperial=!v->imperial;
        g->sfx=SFX_CHANGE_DEX_MODE;
        return;
    }
    if(v->filtered && (k.z || k.back)) {
        v->filtered=false;r->alternate=false;
        index_families(a);
        dex_anchor(a,id);
        g->sfx=SFX_CHANGE_DEX_MODE;
        return;
    }
    if(k.back) {exit_screen(a,g);return;}
    if(k.z) {
        r->all=!r->all;
        dex_anchor(a,id);
        g->sfx=SFX_CHANGE_DEX_MODE;
        return;
    }
    if(c.bag && dex_known(&a->book,id,false)) {
        v->panel=DEX_AREA;v->time=0;
        dex_location(a,g);
        g->sfx=SFX_MENU;
        return;
    }
    int n=records_count(a);
    int row=cycle(r->row,k.y+(c.hour_step?0:8*k.x),n);
    if(row!=r->row) {
        r->row=row;
        scroll(r,n,8);
        r->yaw=0;
        r->alternate=false;
        r->dex_form=0;
    } else if(c.hour_step && !v->filtered) {
        int count=records_forms(&a->book,id);
        if(count>1) {
            r->dex_form=cycle(r->dex_form,c.hour_step,count);
            g->sfx=SFX_SWITCH_POCKETS;
        }
    }
    r->yaw+=dt*c.orbit*2.24f;
    if(c.team)r->alternate=!r->alternate;
    if(k.ok) {
        id=records_species(a,r->row);
        if(dex_known(&a->book,id,false))g->cry=id;
    }
}
