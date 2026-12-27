#include "transfer.h"
#include <stdlib.h>
#include <string.h>

// Both original save generations remain valid while the GBC write is in
// progress. A separate FlashRAM sector holds the lock, so a failed erase
// cannot destroy the only recovery record. All integers on flash are BE.
typedef struct {
    uint8_t page[2], before[GBC_PAGE_SIZE], after[GBC_PAGE_SIZE];
} Change;
typedef struct {
    uint8_t magic[8], identity[4], before[4], after[4], generation[4], original[4], next[4];
    uint8_t slot, count;
    Change changes[GBC_MAX_DIRTY];
} Journal;
static const uint8_t journal_magic[8]={'I','W','6','4','T','P','0','1'};
_Static_assert(sizeof(Journal)==34+66*GBC_MAX_DIRTY && sizeof(Journal)<SAVE_SECTOR,"Link log layout");

static void set32(uint8_t *p,uint32_t v) {
    p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;
}
static uint32_t get32(const uint8_t *p) {
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}
static unsigned number(const Change *c) {
    return c->page[0]*256u+c->page[1];
}
static bool same_save(const SaveInfo *a,const SaveInfo *b) {
    return a->status==SAVE_VALID && b->status==SAVE_VALID && a->generation==b->generation &&
           a->slot==b->slot && a->checksum==b->checksum;
}
static void disconnect(LinkReader *r) {
    if(r->connected)r->owner->close();
    r->connected=false;
    r->owner=NULL;
}
void transfer_close(LinkReader *r) {
    disconnect(r);
    free(r->data);
    *r=(LinkReader){0};
}

LinkResult transfer_read(LinkReader *r,const TransferDevice *d,unsigned port,bool verify,unsigned pages) {
    if(!d || !d->open || !d->read || !d->close || !pages)return LINK_INVALID;
    if(!r->connected) {
        if(verify && (!r->data || r->page!=GBC_PAGE_COUNT))return LINK_INVALID;
        if(!r->data && !(r->data=malloc(GBC_SRAM_SIZE)))return LINK_NO_MEMORY;
        if(!d->open(port)){d->close();return LINK_READ_FAILED;}
        r->owner=d;
        r->connected=true;
        r->verifying=verify;
        r->page=0;
    } else if(verify!=r->verifying || d!=r->owner || r->page==GBC_PAGE_COUNT) {
        disconnect(r);
        return LINK_INVALID;
    }
    uint8_t data[GBC_PAGE_SIZE] __attribute__((aligned(16)));
    for(;pages && r->page<GBC_PAGE_COUNT;pages--,r->page++) {
        uint8_t *slot=r->data+r->page*GBC_PAGE_SIZE;
        if(!d->read(r->page,data)) {
            disconnect(r);
            return LINK_READ_FAILED;
        }
        if(!verify)memcpy(slot,data,sizeof(data));
        else if(memcmp(slot,data,sizeof(data))) {
            disconnect(r);
            return LINK_DIFFERENT;
        }
    }
    if(r->page!=GBC_PAGE_COUNT)return LINK_BUSY;
    // A torn save may fail to open. Keep the bytes for a recovery attempt.
    if(!verify)disconnect(r);
    r->error=gbc_open(&r->cart,r->data,GBC_SRAM_SIZE);
    return LINK_OK;
}

LinkResult transfer_validate(const GbcCart *gb,const Boxes *pc,TransferPlan p,GbcResult *err) {
    if(!gb || !pc || !err || p.source>=BOX_COUNT || p.target>=BOX_COUNT ||
       p.from>=BOX_CAPACITY || p.to>=BOX_CAPACITY)return LINK_INVALID;
    PartyMon mon;
    *err=GBC_OK;
    if(!p.import) {
        if(!gb->writable){*err=GBC_RECOVERY;return LINK_CART;}
        if(!boxes_get(pc,p.target,p.to,&mon))return LINK_EMPTY;
        if(party_is_egg(&mon) || bag_is_mail(party_item(&mon))) {
            *err=GBC_INCOMPATIBLE;return LINK_CART;
        }
        *err=gbc_get(gb,p.source,p.from,&mon);
        return *err==GBC_OK?LINK_OK:LINK_CART;
    }
    if(boxes_count(pc,p.target))return LINK_NOT_EMPTY;
    if(!gbc_box_count(gb,p.source))return LINK_EMPTY;
    for(unsigned i=0;i<BOX_CAPACITY;i++) {
        GbcResult result=gbc_get(gb,p.source,i,&mon);
        if(result!=GBC_EMPTY && result!=GBC_OK){*err=result;return LINK_CART;}
    }
    return LINK_OK;
}

// Flash writes have a whole-sector erase and 128-byte page granularity.
// Check the actual bytes even when hardware reports a lost acknowledgement.
static bool program(const SaveDevice *dev,const uint8_t *data,unsigned at) {
    uint8_t verify[512] __attribute__((aligned(16)));
    dev->write_sector(data,at);
    for(unsigned i=0;i<SAVE_SECTOR;i+=sizeof(verify))
        if(!dev->read(verify,at+i,sizeof(verify)) || memcmp(verify,data+i,sizeof(verify)))return false;
    return true;
}
static bool reserved(const SaveDevice *dev,unsigned off,const uint8_t *magic) {
    // Only reuse former link space or erased storage. Never appropriate
    // another save extension even when neither story generation uses it.
    uint8_t page[SAVE_PAGE] __attribute__((aligned(16)));
    if(!dev->read(page,off,sizeof(page)))return false;
    if(!memcmp(page,magic,8))return true;
    // An interruption during the very first page can leave a prefix
    // followed by erased bytes. A retry may reclaim that space.
    unsigned prefix=0;
    while(prefix<8 && page[prefix]==magic[prefix])prefix++;
    uint8_t blank=prefix?255:page[0];
    if(blank!=0 && blank!=255)return false;
    for(unsigned pos=0;pos<SAVE_SECTOR;pos+=sizeof(page)) {
        if(pos && !dev->read(page,off+pos,sizeof(page)))return false;
        for(unsigned i=pos?0:prefix;i<sizeof(page);i++)if(page[i]!=blank)return false;
    }
    return true;
}

static bool changes(Journal *j,const uint8_t *before,const uint8_t *after) {
    j->count=0;
    for(unsigned page=0;page<GBC_PAGE_COUNT;page++) {
        const uint8_t *a=before+page*GBC_PAGE_SIZE,*b=after+page*GBC_PAGE_SIZE;
        if(!memcmp(a,b,GBC_PAGE_SIZE))continue;
        unsigned priority=gbc_page_order(page);
        if(priority>=9 || j->count>=GBC_MAX_DIRTY)return false;
        unsigned i=j->count++;
        while(i && gbc_page_order(number(&j->changes[i-1]))>priority) {
            j->changes[i]=j->changes[i-1];
            i--;
        }
        Change *c=j->changes+i;
        c->page[0]=page>>8;c->page[1]=page;
        memcpy(c->before,a,GBC_PAGE_SIZE);
        memcpy(c->after,b,GBC_PAGE_SIZE);
    }
    return j->count!=0;
}

static bool apply_changes(const TransferDevice *d,const Journal *j,const uint8_t *expected,bool forward) {
    uint8_t page[GBC_PAGE_SIZE] __attribute__((aligned(16)));
    for(unsigned i=0;i<j->count;i++) {
        const Change *c=&j->changes[forward?i:j->count-1-i];
        const uint8_t *target=forward?c->after:c->before;
        unsigned n=number(c);
        if(!d->read(n,page) || memcmp(page,expected+n*GBC_PAGE_SIZE,sizeof(page)))return false;
        if(!memcmp(page,target,sizeof(page)))continue;
        if(!d->write(n,target) || !d->read(n,page) || memcmp(page,target,sizeof(page)))return false;
    }
    return true;
}

typedef struct {
    const SaveDevice *dev;
    const TransferDevice *gb;
    const uint8_t *old;
    uint8_t *sector;
    Journal journal;
    SaveInfo next;
    bool activated;
} Transaction;

static bool prepare(void *context,const SaveInfo *next) {
    Transaction *t=context;
    Journal *j=&t->journal;
    t->next=*next;
    set32(j->next,next->checksum);
    if(!reserved(t->dev,SAVE_LINK_LOG,journal_magic) ||
       !reserved(t->dev,SAVE_LINK_LOCK,save_link_magic))return false;
    memset(t->sector,255,SAVE_SECTOR);
    memcpy(t->sector,j,sizeof(*j));
    if(!program(t->dev,t->sector,SAVE_LINK_LOG))return false;
    memset(t->sector,255,SAVE_SECTOR);
    memcpy(t->sector,save_link_magic,8);
    memcpy(t->sector+SAVE_PAGE-8,save_link_magic,8);
    set32(t->sector+8,save_crc32(j,sizeof(*j)));
    t->activated=true;
    return program(t->dev,t->sector,SAVE_LINK_LOCK) && apply_changes(t->gb,j,t->old,true);
}

static bool unlock(const SaveDevice *dev,uint8_t *sector) {
    memset(sector,255,SAVE_SECTOR);
    return program(dev,sector,SAVE_LINK_LOCK);
}

static LinkResult stage(Boxes *pc,FieldDex *dex,const GbcCart *gb,TransferPlan p) {
    for(unsigned i=0;i<BOX_CAPACITY;i++) {
        if(!p.import && i!=p.from)continue;
        PartyMon mon;
        GbcResult r=gbc_get(gb,p.source,i,&mon);
        if(p.import && r==GBC_EMPTY)continue;
        if(r!=GBC_OK)return LINK_INVALID;
        BoxResult put=boxes_receive(pc,p.target,p.import?i:p.to,&mon,!p.import);
        if(put!=BOX_OK)return put==BOX_NO_MEMORY?LINK_NO_MEMORY:LINK_INVALID;
        dex_see(dex,party_species(&mon),true);
    }
    if(p.import) {
        char name[BOX_NAME_SIZE];
        gbc_box_name(gb,p.source,name);
        if(name[0])boxes_set_name(pc,p.target,name);
    }
    return LINK_OK;
}

static LinkResult plan_trade(Transaction *t,LinkReader *r,const SaveInfo *info,
                             const Boxes *pc,TransferPlan p) {
    PartyMon mon,received;
    if(!boxes_get(pc,p.target,p.to,&mon))return LINK_INVALID;
    uint8_t *image=malloc(GBC_SRAM_SIZE);
    if(!image)return LINK_NO_MEMORY;
    memcpy(image,r->data,GBC_SRAM_SIZE);
    GbcCart copy;
    LinkResult result=LINK_CART;
    r->error=gbc_open(&copy,image,GBC_SRAM_SIZE);
    if(r->error==GBC_OK)r->error=gbc_put(&copy,p.source,p.from,&mon);
    if(r->error==GBC_OK)r->error=gbc_open(&copy,image,GBC_SRAM_SIZE);
    if(r->error==GBC_OK)r->error=gbc_get(&copy,p.source,p.from,&received);
    if(r->error==GBC_OK) {
        Journal *j=&t->journal;
        memcpy(j->magic,journal_magic,8);
        set32(j->identity,r->cart.identity);
        set32(j->before,save_crc32(r->data,GBC_SRAM_SIZE));
        set32(j->after,save_crc32(image,GBC_SRAM_SIZE));
        set32(j->generation,info->generation);
        set32(j->original,info->checksum);
        j->slot=info->slot;
        result=copy.writable && copy.identity==r->cart.identity &&
               changes(j,r->data,image)?LINK_OK:LINK_INVALID;
    }
    free(image);
    return result;
}

static bool verified(const LinkReader *r) {
    return r && r->data && r->connected && r->verifying && r->page==GBC_PAGE_COUNT;
}

static LinkResult commit_checked(LinkReader *r,const TransferDevice *gb,const SaveDevice *dev,
                           SaveMenu *menu,Adventure *a,const Game *g,int64_t stamp,TransferPlan p) {
    if(!verified(r) || gb!=r->owner || !dev || !dev->read || !dev->write_sector || !gb ||
       (!p.import && !gb->write) || !menu || !menu->linked || menu->info.status!=SAVE_VALID ||
       menu->info.protected || !save_allowed(a,g) || a->mode!=PLAY_RECORDS ||
       a->trainer!=menu->info.trainer || a->quick!=menu->info.quick)return LINK_LOCKED;
    if(r->error!=GBC_OK)return LINK_CART;
    LinkResult status=transfer_validate(&r->cart,&a->boxes,p,&r->error);
    if(status!=LINK_OK)return status;
    Transaction t={.gb=gb,.dev=dev,.old=r->data};
    if(!p.import) {
        status=plan_trade(&t,r,&menu->info,&a->boxes,p);
        if(status!=LINK_OK)return status;
        t.sector=malloc(SAVE_SECTOR);
        if(!t.sector)return LINK_NO_MEMORY;
    }
    // Move ownership to a rollback copy. Menu and world stay frozen
    // until either the entire transaction succeeds or we restore both.
    Boxes staged={0};
    FieldDex book=a->book;
    if(!boxes_clone(&staged,&a->boxes))status=LINK_NO_MEMORY;
    else status=stage(&staged,&book,&r->cart,p);
    if(status==LINK_OK) {
        Boxes prior=a->boxes;
        FieldDex previous=a->book;
        a->boxes=staged;
        a->book=book;
        SaveResult result=save_store_if(dev,&menu->info,a,g,stamp,p.import?NULL:prepare,&t);
        if(result!=SAVE_VALID && t.activated) {
            SaveInfo now=save_probe(dev);
            if(same_save(&now,&t.next)) {
                result=SAVE_VALID;
                menu->info=now;
            }
        }
        if(result==SAVE_VALID) {
            boxes_free(&prior);
            status=p.import || unlock(dev,t.sector)?LINK_SAVED:LINK_INTERRUPTED;
        } else {
            a->boxes=prior;
            a->book=previous;
            boxes_free(&staged);
            status=result==SAVE_LINK_PENDING || (t.activated && save_link_state(dev)!=SAVE_EMPTY)
                ?LINK_INTERRUPTED:LINK_WRITE_FAILED;
        }
    } else boxes_free(&staged);
    free(t.sector);
    return status;
}

LinkResult transfer_commit(LinkReader *r,const TransferDevice *gb,const SaveDevice *dev,
                           SaveMenu *menu,Adventure *a,const Game *g,int64_t stamp,TransferPlan p) {
    LinkResult result=commit_checked(r,gb,dev,menu,a,g,stamp,p);
    if(r)disconnect(r);
    return result;
}

static bool valid_journal(const Journal *j) {
    if(memcmp(j->magic,journal_magic,8) || j->slot>1 || !j->count ||
       j->count>GBC_MAX_DIRTY)return false;
    for(unsigned i=0;i<j->count;i++) {
        unsigned n=number(j->changes+i);
        if(gbc_page_order(n)>=9)return false;
        if(i && gbc_page_order(n)<gbc_page_order(number(j->changes+i-1)))return false;
        for(unsigned k=0;k<i;k++)if(number(j->changes+k)==n)return false;
    }
    return true;
}

static LinkResult recover(const Journal *j,const SaveInfo *playing,LinkReader *r,
                           const TransferDevice *gb,const SaveDevice *dev,uint8_t *sector) {
    SaveInfo now=save_probe(dev);
    if(!same_save(playing,&now))return LINK_RESTART;
    bool forward=now.slot!=j->slot;
    if(now.generation!=get32(j->generation)+(unsigned)forward ||
       now.checksum!=get32(forward?j->next:j->original))return LINK_DIFFERENT;
    if(gbc_identity(r->data,GBC_SRAM_SIZE)!=get32(j->identity))return LINK_DIFFERENT;
    // Preserve the other records sharing an edited page. A cut may
    // leave any prefix of the intended write but never a third value.
    for(unsigned i=0;i<j->count;i++) {
        const Change *c=&j->changes[i];
        const uint8_t *data=r->data+number(c)*GBC_PAGE_SIZE;
        for(unsigned k=0;k<GBC_PAGE_SIZE;k++)
            if(data[k]!=c->before[k] && data[k]!=c->after[k])return LINK_DIFFERENT;
    }
    // Reconstruct both images without changing the cartridge. Every
    // unjournaled byte must still match, including the other 599 slots.
    uint8_t *copy=malloc(GBC_SRAM_SIZE);
    if(!copy)return LINK_NO_MEMORY;
    memcpy(copy,r->data,GBC_SRAM_SIZE);
    bool good=true;
    for(unsigned side=0;side<=1 && good;side++) {
        for(unsigned i=0;i<j->count;i++) {
            const Change *c=&j->changes[i];
            memcpy(copy+number(c)*GBC_PAGE_SIZE,side?c->after:c->before,GBC_PAGE_SIZE);
        }
        GbcCart cart;
        good=save_crc32(copy,GBC_SRAM_SIZE)==get32(side?j->after:j->before) &&
             gbc_open(&cart,copy,GBC_SRAM_SIZE)==GBC_OK && cart.writable &&
             cart.identity==get32(j->identity);
    }
    free(copy);
    if(!good)return LINK_DIFFERENT;
    if(!apply_changes(gb,j,r->data,forward) || !unlock(dev,sector))return LINK_INTERRUPTED;
    return forward?LINK_FINISHED:LINK_UNDONE;
}

static LinkResult recover_checked(LinkReader *r,const TransferDevice *gb,const SaveDevice *dev,
                            const SaveInfo *playing) {
    if(!verified(r) || gb!=r->owner || !gb || !gb->write || !dev || !dev->read || !dev->write_sector ||
       !playing)return LINK_LOCKED;
    uint8_t marker[SAVE_PAGE] __attribute__((aligned(16)));
    uint8_t *sector=malloc(SAVE_SECTOR);
    if(!sector)return LINK_NO_MEMORY;
    LinkResult result=LINK_READ_FAILED;
    if(dev->read(marker,SAVE_LINK_LOCK,SAVE_PAGE) && dev->read(sector,SAVE_LINK_LOG,SAVE_SECTOR)) {
        const Journal *j=(const Journal *)sector;
        if(memcmp(marker+SAVE_PAGE-8,save_link_magic,8) ||
           get32(marker+8)!=save_crc32(j,sizeof(*j)) || !valid_journal(j))result=LINK_CORRUPT;
        else result=recover(j,playing,r,gb,dev,sector);
    }
    free(sector);
    return result;
}

LinkResult transfer_recover(LinkReader *r,const TransferDevice *gb,const SaveDevice *dev,
                            const SaveInfo *playing) {
    LinkResult result=recover_checked(r,gb,dev,playing);
    if(r)disconnect(r);
    return result;
}

const char *transfer_message(LinkResult result,GbcResult error) {
    switch(result) {
    case LINK_OK:return "Ready.";
    case LINK_SAVED:return "Saved on Orange 64.";
    case LINK_LOCKED:return "Save your adventure first.";
    case LINK_NO_MEMORY:return "Not enough memory.";
    case LINK_DIFFERENT:return "The save changed or does not match.";
    case LINK_READ_FAILED:return "Could not read the cartridge.";
    case LINK_INVALID:return "This trade is unavailable.";
    case LINK_NOT_EMPTY:return "Choose an empty Orange 64 box.";
    case LINK_EMPTY:return "There's nothing here.";
    case LINK_CART:return gbc_result_text(error);
    case LINK_WRITE_FAILED:return "Could not save on Orange 64.";
    case LINK_INTERRUPTED:return "Reconnect to finish the trade.";
    case LINK_CORRUPT:return "The recovery record is damaged.";
    case LINK_RESTART:return "Restart Orange 64 before recovery.";
    case LINK_UNDONE:return "Both original saves restored.";
    case LINK_FINISHED:return "Both games have the new trade.";
    case LINK_BUSY:return "Checking your cartridge...";
    default:return "Try connecting again.";
    }
}
