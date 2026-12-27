#include "transfer_menu.h"
#include <stdio.h>

void transfer_boot(TransferMenu *m,const SaveDevice *dev) {
    if(save_link_state(dev)==SAVE_LINK_PENDING)
        *m=(TransferMenu){.page=PAK_CONNECT,.port=4,.recovery=true};
}
static void report(TransferMenu *m,Game *g,const char *text,bool done,bool retry) {
    m->page=PAK_REPORT;
    snprintf(m->text,sizeof(m->text),"%s",text);
    m->done=done;
    m->retry=retry;
    g->sfx=done?SFX_SAVE:SFX_READ_TEXT_2;
}
static void finish(TransferMenu *m,Game *g,LinkResult result,const TransferDevice *pak) {
    bool ok=result==LINK_SAVED || result==LINK_FINISHED || result==LINK_UNDONE;
    const char *text=result==LINK_SAVED?(m->plan.import?"Box imported to Orange 64!":"Trade complete!"):
                     result==LINK_READ_FAILED && pak->error && pak->error()[0]?pak->error():
                     transfer_message(result,m->reader.error);
    report(m,g,text,ok,!ok && result!=LINK_RESTART && result!=LINK_CORRUPT);
    transfer_close(&m->reader);
}
static void grid_input(TransferMenu *m,const Adventure *a,Game *g,Controls c,MenuInput k) {
    bool target=m->page==PAK_TARGET;
    TransferPlan *p=&m->plan;
    unsigned *box=target?&p->target:&p->source,*slot=target?&p->to:&p->from;
    const GbcCart *cart=&m->reader.cart;
    if(k.back || k.start) {
        if(target)m->page=PAK_SOURCE;
        else {
            transfer_close(&m->reader);
            m->page=PAK_CONNECT;
        }
        m->text[0]=0;
        g->sfx=SFX_READ_TEXT_2;
        return;
    }
    if(k.z || c.hour_step || k.x || k.y) {
        m->text[0]=0;
        if(k.z) {
            p->import=!p->import;
            m->page=PAK_SOURCE;
            if(p->source==BOX_PARTY)p->source=cart->active_box;
        } else if(c.hour_step) {
            int count=BOX_COUNT+(!target && !p->import);
            int current=*box==BOX_PARTY?BOX_COUNT:(int)*box;
            unsigned next=(current+c.hour_step+count)%count;
            *box=next==BOX_COUNT?BOX_PARTY:next;
            *slot=0;
        } else {
            int width=*box==BOX_PARTY?3:5,height=*box==BOX_PARTY?2:4;
            int x=*slot%width,y=*slot/width;
            *slot=(y+k.y+height)%height*width+(x+k.x+width)%width;
        }
        g->sfx=SFX_MENU;
        return;
    }
    if(!k.ok)return;
    g->sfx=SFX_READ_TEXT_2;
    GbcResult err=GBC_OK;
    LinkResult status=LINK_OK;
    if(!target) {
        if(p->source==BOX_PARTY){err=GBC_READ_ONLY;status=LINK_CART;}
        else if(p->import) {
            unsigned i=0;
            while(i<BOX_COUNT && boxes_count(&a->boxes,(p->target+i)%BOX_COUNT))i++;
            if(i==BOX_COUNT){snprintf(m->text,sizeof(m->text),"All Orange 64 boxes are in use.");return;}
            p->target=(p->target+i)%BOX_COUNT;
            status=transfer_validate(cart,&a->boxes,*p,&err);
        } else {
            PartyMon mon;
            err=cart->writable?gbc_get(cart,p->source,p->from,&mon):GBC_RECOVERY;
            if(err!=GBC_OK)status=LINK_CART;
        }
        if(status==LINK_OK)m->page=PAK_TARGET;
    } else {
        status=transfer_validate(cart,&a->boxes,*p,&err);
        if(status==LINK_OK){m->page=PAK_CONFIRM;m->yes=false;}
    }
    if(status!=LINK_OK)snprintf(m->text,sizeof(m->text),"%s",transfer_message(status,err));
}
bool transfer_input(TransferMenu *m,const TransferDevice *pak,const SaveDevice *dev,
                    SaveMenu *s,Adventure *a,Game *g,Controls c,float dt,int64_t stamp) {
    if(!m->page) {
        if(c.hour_step<=0 || s->page || a->mode!=PLAY_RECORDS || a->records.screen!=RECORD_HOME ||
           a->records.action || a->notice || a->practice.active || a->practice.field_test)return false;
        *m=(TransferMenu){.page=PAK_CONNECT,.port=4,.recovery=save_link_state(dev)==SAVE_LINK_PENDING};
        g->sound=SILENT;g->sfx=SFX_MENU;
        if(!m->recovery) {
            if(s->info.protected)report(m,g,"A newer save needs another version.",false,false);
            else if(!s->linked || s->info.status!=SAVE_VALID)
                report(m,g,"Press L at the PC to save first.",false,false);
            else if(!save_allowed(a,g))report(m,g,"Stand up and finish your activity.",false,false);
        }
        return true;
    }
    g->sfx=g->overlay_sfx=SFX_NONE;g->cry=0;g->sound=SILENT;
    s->resumed=false;
    MenuInput k=menu_keys(&m->keys,c.right,c.up,0,c.action,c.cancel,c.start,c.reset,dt);
    switch(m->page) {
    case PAK_CONNECT:
        if(k.back || k.start) {m->page=PAK_OFF;g->sfx=SFX_READ_TEXT_2;}
        else if(k.x || c.hour_step) {
            int dir=c.hour_step?c.hour_step:k.x;
            m->port=(m->port+5+dir)%5;g->sfx=SFX_MENU;
        } else if(k.ok) {
            m->page=PAK_READING;
            g->sfx=SFX_READ_TEXT_2;
        }
        break;
    case PAK_READING:
    case PAK_VERIFY: {
        if(k.back || k.start) {transfer_close(&m->reader);m->page=PAK_CONNECT;break;}
        bool verify=m->page==PAK_VERIFY;
        LinkResult result=transfer_read(&m->reader,pak,m->port,verify,32);
        if(result==LINK_BUSY)break;
        if(result!=LINK_OK)finish(m,g,result,pak);
        else if(verify)m->page=PAK_SAVING;
        else if(m->recovery){m->page=PAK_CONFIRM;m->yes=false;}
        else if(m->reader.error!=GBC_OK)finish(m,g,LINK_CART,pak);
        else {
            m->plan=(TransferPlan){.source=m->reader.cart.active_box,.target=a->boxes.active};
            m->page=PAK_SOURCE;
            m->text[0]=0;
            g->sfx=SFX_CHOOSE_PC_OPTION;
        }
        break;
    }
    case PAK_SOURCE:case PAK_TARGET:
        grid_input(m,a,g,c,k);
        break;
    case PAK_CONFIRM:
        if(k.back || k.start || (k.ok && !m->yes)) {
            if(m->recovery){transfer_close(&m->reader);m->page=PAK_CONNECT;}
            else m->page=PAK_TARGET;
            g->sfx=SFX_READ_TEXT_2;
        } else if(k.x || k.y) {m->yes=!m->yes;g->sfx=SFX_MENU;}
        else if(k.ok) {m->page=PAK_VERIFY;g->sfx=SFX_READ_TEXT_2;}
        break;
    case PAK_SAVING: {
        LinkResult result=m->recovery?transfer_recover(&m->reader,pak,dev,&s->info):
            transfer_commit(&m->reader,pak,dev,s,a,g,stamp,m->plan);
        if(result==LINK_INTERRUPTED)m->recovery=true;
        finish(m,g,result,pak);
        break;
    }
    case PAK_REPORT:
        if(k.ok || k.back || k.start) {
            bool retry=k.ok && m->retry;
            *m=(TransferMenu){.page=retry?PAK_CONNECT:PAK_OFF,.port=m->port,
                              .recovery=retry && save_link_state(dev)==SAVE_LINK_PENDING};
            g->sfx=SFX_READ_TEXT_2;
        }
        break;
    }
    return true;
}
