#include "save.h"
#include <stdio.h>

// This state belongs to the cartridge session. Leaving a rental battle
// can rebuild the entire Adventure without losing the title's save card.
static const char *problem(SaveResult status) {
    switch(status) {
    case SAVE_INCOMPATIBLE:return "This save needs a different game version.";
    case SAVE_NO_MEMORY:return "Not enough memory. Please try again.";
    case SAVE_UNAVAILABLE:return "No 128 KiB FlashRAM was detected.";
    case SAVE_DAMAGED:return "No readable save was found.";
    case SAVE_LINK_PENDING:return "Finish the Transfer Pak trade at the PC.";
    case SAVE_UNSAFE:return "Finish this activity before saving.";
    default:return "Could not verify the save. Please try again.";
    }
}
static void report(SaveMenu *m,const char *text) {
    m->page=SAVE_REPORT;m->message=text;
}
static void quiet(Game *g) {
    g->sfx=g->overlay_sfx=SFX_NONE;g->cry=0;g->sound=SILENT;
}

bool save_input(SaveMenu *m,const SaveDevice *dev,Adventure *a,Game *g,Controls c,float dt,int64_t stamp) {
    m->resumed=false;
    bool title=a->mode==PLAY_TITLE;
    if(title)m->linked=false;
    if(!m->page && title && m->info.status==SAVE_VALID && !c.reset && !c.hour_step) {
        MenuInput k=menu_keys(&m->keys,c.right,c.up,0,c.action,c.cancel,c.start,false,dt);
        if(k.x || k.y) {
            m->fresh=!m->fresh;
            quiet(g);g->sfx=SFX_MENU;
            return true;
        }
        if(k.ok || k.start) {
            if(m->fresh) {m->fresh=false;return false;}
            quiet(g);
            SaveResult code=save_resume(dev,&m->info,a,g,stamp);
            if(code==SAVE_VALID) {
                m->linked=m->resumed=true;g->sfx=SFX_READ_TEXT_2;
                if(m->info.recovered)a->notice="The backup save was restored.";
            } else report(m,problem(code));
            return true;
        }
    }
    if(!m->page) {
        bool home=(a->mode==PLAY_ROOM || (a->mode==PLAY_FIELD && g->map)) && a->menu.page==START_LIST;
        bool pressed=home && c.action && a->menu.cursor==START_SAVE;
        bool chart=a->mode==PLAY_FIELD && g->map && (!a->menu.page || a->menu.page==START_MAP);
        bool pc=a->mode==PLAY_RECORDS && a->records.screen==RECORD_HOME && !a->records.action;
        if((!pressed && (c.hour_step>=0 || (!home && !chart && !pc))) ||
           a->pack.screen || a->notice || a->views.active ||
           a->pond.phase || g->fishing.rod || a->trials.active || a->trials.show_case || a->mart.active)return false;
        m->close_start=pressed;
        quiet(g);g->sfx=SFX_MENU;
        if(m->retry || m->info.status==SAVE_UNAVAILABLE || m->info.status==SAVE_NO_MEMORY) {
            SaveInfo checked=save_probe(dev);
            if(checked.status==SAVE_VALID || checked.status==SAVE_EMPTY || checked.status==SAVE_DAMAGED ||
               checked.status==SAVE_INCOMPATIBLE) {
                // Require Replace if storage changed while it could not
                // be verified, even if the trainer name happens to match.
                if(m->info.status!=checked.status || m->info.generation!=checked.generation ||
                   m->info.slot!=checked.slot || m->info.checksum!=checked.checksum)m->linked=false;
                m->info=checked;
                m->retry=false;
            } else {
                report(m,problem(checked.status));
                return true;
            }
        }
        if(a->practice.active || a->practice.field_test)report(m,"Practice sessions are temporary.");
        else if(a->mode==PLAY_RECORDS && a->story.chair.state!=SEAT_FREE)
            report(m,"Stand up before saving.");
        else if(!save_allowed(a,g))report(m,problem(SAVE_UNSAFE));
        else if(m->info.protected)report(m,problem(SAVE_INCOMPATIBLE));
        else if(m->info.status!=SAVE_VALID && m->info.status!=SAVE_EMPTY && m->info.status!=SAVE_DAMAGED)
            report(m,problem(m->info.status));
        else if(a->quick && m->info.status==SAVE_VALID && !m->info.quick)
            report(m,"A field test cannot replace your adventure.");
        else {
            m->page=SAVE_ASK;m->choice=true;
            m->keys=(MenuRepeat){0};
        }
        return true;
    }
    quiet(g);
    if(m->page==SAVE_WRITING) {
        SaveResult code=save_store(dev,&m->info,a,g,stamp);
        if(code==SAVE_VALID) {
            m->linked=true;
            if(m->close_start)start_close(a,g);
            snprintf(a->report,sizeof(a->report),"%s saved the game!",a->name);
            report(m,a->report);
            g->sfx=SFX_SAVE;
        } else {
            m->retry=code==SAVE_FAILED || code==SAVE_UNAVAILABLE;
            report(m,problem(code));
        }
        return true;
    }
    MenuInput k=menu_keys(&m->keys,c.right,c.up,0,c.action,c.cancel,c.start,false,dt);
    if(k.back || k.start || (k.ok && (m->page==SAVE_REPORT || !m->choice))) {
        m->page=SAVE_CLOSED;
        m->message=NULL;
        g->sfx=SFX_READ_TEXT_2;
    } else if(m->page!=SAVE_REPORT) {
        if(k.x || k.y) {m->choice=!m->choice;g->sfx=SFX_MENU;}
        else if(k.ok) {
            g->sfx=SFX_READ_TEXT_2;
            if(m->page==SAVE_ASK && !m->linked && m->info.status!=SAVE_EMPTY) {
                m->page=SAVE_OVERWRITE;m->choice=false;
            } else m->page=SAVE_WRITING;
        }
    }
    return true;
}
