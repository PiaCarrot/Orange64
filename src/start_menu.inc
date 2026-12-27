// StartMenu.SetUpMenuItems in IslandWalker. The Sea Map stays available
// outdoors, with the same C-button, Z and shoulder shortcuts as the chart.
int start_entries(const Adventure *a,uint8_t rows[START_ROWS]) {
    int n=0;
    if(a->dex)rows[n++]=START_DEX;
    if(party_count(&a->party))rows[n++]=START_PARTY;
    rows[n++]=START_PACK;
    if((a->north.gear&NORTH_PHONE)==NORTH_PHONE)rows[n++]=START_CALL;
    if(a->mode==PLAY_FIELD)rows[n++]=START_SEA;
    rows[n++]=START_TRAINER;
    rows[n++]=START_SAVE;
    rows[n++]=START_SETTINGS;
    rows[n++]=START_EXIT;
    return n;
}

void start_open(Adventure *a,Game *g) {
    StartMenu *m=&a->menu;
    m->page=START_LIST;
    m->since=0;
    uint8_t rows[START_ROWS];
    int count=start_entries(a,rows);
    int i=0;
    while(i<count && rows[i]!=m->cursor)i++;
    if(i==count)m->cursor=rows[0];
    a->input=(MenuRepeat){0};
    g->sound=SILENT;
    g->sfx=SFX_MENU;
}
void start_close(Adventure *a,Game *g) {
    a->menu.page=START_CLOSED;
    g->map=false;
}

void registered_use(Adventure *a,Game *g) {
    Pack *p=&a->pack;
    p->registered=pack_registered(p);
    if(!p->registered) {
        a->notice="Register a Key Item in the Pack to use it with L + R.";
        g->sfx=SFX_MENU;
        return;
    }
    // The registered item never borrows the current Bag row. Each of
    // these six effects is shared with Use, except where to return.
    p->notice=NULL;
    field_item(a,g,p->registered);
    if(p->notice) {
        a->notice=p->notice;
        p->notice=NULL;
    }
}

bool start_auto_run(const Adventure *a,const Game *g) {
    if(!a->menu.auto_run || a->pack.screen || a->menu.page)return false;
    if(a->mode==PLAY_YAMBERA)return !a->yambera.sailing;
    if(a->mode==PLAY_ROOM)return true;
    return a->mode==PLAY_FIELD && !g->map && !g->sailing && g->mount.kind==RIDE_NONE;
}

static bool dialogue_active(const Adventure *a,const Game *g) {
    if(a->notice || a->pack.notice)return true;
    if(a->pack.screen || a->menu.page)return false;
    if(a->mode==PLAY_BATTLE)
        return a->duel.battle.phase==BATTLE_EVENT || a->duel.ending;
    if(a->mode==PLAY_YAMBERA)return a->yambera.talking;
    return (a->story.line && a->story.ask!=ASK_KEYBOARD) || g->dialog>=0;
}

static void low_hp_warning(Adventure *a,Game *g,float dt) {
    Duel *d=&a->duel;
    const Battle *b=&d->battle;
    // Match the red segment on the HP meter. Exclude the visiting
    // trainer's partner, a fainted slot and borrowed Safari equipment.
    bool low=false;
    if(b->phase==BATTLE_CHOICE && !d->demo && !d->showcase && !b->safari.active &&
       !a->pack.screen && !d->details && !d->forfeit) {
        for(int i=0;i<(b->doubles && !b->guest_class?4:2);i+=2) {
            const BattleMon *mon=&b->mon[i];
            if(d->visible[i] && mon->hp && mon->hp*5<=mon->max_hp)low=true;
        }
    }
    if(!low) {d->low_hp_timer=0;return;}
    d->low_hp_timer+=dt;
    if(d->low_hp_timer>=.5f && !g->sfx && !g->overlay_sfx && !g->cry && g->sound==SILENT) {
        g->sfx=SFX_SECOND_PART_OF_ITEMFINDER;
        d->low_hp_timer=-.65f;
    }
}

static void option_step(Adventure *a,Game *g,MenuInput k,int tab_step) {
    StartMenu *m=&a->menu;
    int tab=option_tab(m->option),first=option_first(tab),count=option_first(tab+1)-first;
    if(k.back) {
        m->page=START_LIST;
        g->sfx=SFX_READ_TEXT_2;
        return;
    }
    if(tab_step || k.y || k.x || k.ok)m->since=0;
    if(tab_step) {
        m->option=option_first((tab+OPTIONS_TABS+tab_step)%OPTIONS_TABS);
        g->sfx=SFX_SWITCH_POCKETS;
    } else if(k.y) {
        m->option=first+(m->option-first+count+k.y)%count;
        g->sfx=SFX_READ_TEXT_2;
    } else if(k.x || k.ok) {
        switch(m->option) {
        case OPT_REPEL:m->auto_repel=!m->auto_repel;break;
        case OPT_RUN:m->auto_run=!m->auto_run;break;
        case OPT_SCENE:m->skip_scene=!m->skip_scene;break;
        case OPT_NAMES:m->skip_nicknames=!m->skip_nicknames;break;
        case OPT_BEEP:m->low_hp_alert=!m->low_hp_alert;break;
        case OPT_BATTLE:m->quiet_battle=!m->quiet_battle;break;
        case OPT_TEXTBOX:m->quiet_text=!m->quiet_text;break;
        case OPT_LIMITS:m->level_limits=!m->level_limits;break;
        case OPT_INVERSE:m->inverse=!m->inverse;break;
        case OPT_FRAME:m->frame=(m->frame+TEXT_FRAMES+(k.x?k.x:1))%TEXT_FRAMES;break;
        case OPT_TEXT:m->text_rate=(m->text_rate+TEXT_RATES+(k.x?k.x:1))%TEXT_RATES;break;
        case OPT_STYLE:m->set_style=!m->set_style;break;
        case OPT_CHALLENGE:a->islands.flags^=IS_CHALLENGE_MODE;break;
        case OPT_OAK:m->oak=!m->oak;break;
        case OPT_MUSIC:g->mute_music=!g->mute_music;break;
        case OPT_SKATE:g->area_on_board=!g->area_on_board;break;
        case OPT_CAMERA:m->quiet_camera=!m->quiet_camera;break;
        default:return;
        }
        g->sfx=SFX_MENU;
    }
}

// True if Start handled this frame. When a quick direction enters the
// Sea Map the original chart receives that first input in the same tick.
static bool start_step(Adventure *a,Game *g,Controls c,MenuInput k,float dt) {
    StartMenu *m=&a->menu;
    if(!m->page || (a->mode!=PLAY_FIELD && a->mode!=PLAY_ROOM))return false;
    if(a->mode==PLAY_FIELD && !g->map) {m->page=START_CLOSED;return false;}
    m->since+=dt;
    if(k.start) {start_close(a,g);g->sfx=SFX_READ_TEXT_2;return true;}
    if(m->page==START_MAP) {
        if(k.back) {start_open(a,g);return true;}
        return false;
    }
    if(m->page==START_OPTIONS) {option_step(a,g,k,c.hour_step);return true;}
    if(m->page==START_STATUS || m->page==START_BADGES) {
        if(k.back) {m->page=START_LIST;m->dex_totals=false;g->sfx=SFX_READ_TEXT_2;}
        else if(m->page==START_STATUS && k.z && a->dex) {
            m->dex_totals=!m->dex_totals;
            g->sfx=SFX_CHANGE_DEX_MODE;
        } else if(m->page==START_BADGES && k.y) {
            m->badge=(m->badge+k.y+4)%4;
            g->sfx=SFX_READ_TEXT_2;
        } else if(k.ok || k.x || k.y) {
            m->dex_totals=false;
            m->page=m->page==START_STATUS?START_BADGES:START_STATUS;
            g->sfx=SFX_SWITCH_POCKETS;
        }
        return true;
    }
    if(k.back) {start_close(a,g);g->sfx=SFX_READ_TEXT_2;return true;}
    if(c.reset) {records_open(a,g);return true;}
    if(c.team || c.bag) {
        pack_open(&a->pack,NULL,c.bag || !a->party.count);
        g->sound=OPEN;
        return true;
    }
    if(g->map && (k.x || c.phase_step || c.edit_time)) {
        m->page=START_CLOSED;
        return false;
    }
    if(c.toggle_music) {
        if(g->map)return false;
        g->mute_music=!g->mute_music;
        g->sound=PING;
    } else if(k.y) {
        uint8_t rows[START_ROWS];
        int n=start_entries(a,rows),i=0;
        while(i<n && rows[i]!=m->cursor)i++;
        m->cursor=rows[(i+n+k.y)%n];
        g->sfx=SFX_READ_TEXT_2;
    } else if(k.ok) {
        g->sfx=SFX_MENU;
        switch(m->cursor) {
        case START_DEX:
            if(!a->book.seen_count)a->notice="You haven't seen any Pokémon yet.";
            else records_direct(a,g,RECORD_DEX);
            break;
        case START_PARTY:case START_PACK:
            pack_open(&a->pack,NULL,m->cursor==START_PACK);
            break;
        case START_CALL:records_direct(a,g,RECORD_GEAR);break;
        case START_SEA:g->selection=g->area;m->page=START_MAP;break;
        case START_TRAINER:m->page=START_STATUS;m->dex_totals=false;m->badge=(a->islands.east&EAST_DANNY)?1:0;break;
        case START_SAVE:break; // save_input owns FlashRAM and confirmation.
        case START_SETTINGS:m->page=START_OPTIONS;break;
        case START_EXIT:start_close(a,g);break;
        }
    }
    return true;
}
