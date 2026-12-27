// Uses the PC's native type, item names and live party icon cache.
#include "transfer_menu.h"

static void link_badge(int x,int y,bool orange) {
    // The different cartridge silhouettes distinguish the two sides even
    // without the teal and orange accents.
    uint16_t accent=orange?GILT:MINT;
    int w=orange?54:36;
    round_rect(x-w/2,y+3,w,37,DEEP);
    round_rect(x-w/2,y,w,37,PALE);
    if(orange) {
        fill(x-22,y-3,44,4,PALE);
        fill(x-25,y+7,4,26,SKY_INK);
        fill(x+21,y+7,4,26,SKY_INK);
    } else {
        fill(x-16,y+2,32,5,SKY_INK);
        fill(x+14,y,4,3,SEA);
    }
    round_rect(x-14,y+9,28,22,accent);
    ui_center(x,y+14,orange?"64":"GB",accent,TYPE,true);
    fill(x-8,y+34,16,3,SKY_INK);
}

static void link_route(const char *left,const char *right) {
    link_badge(78,69,false);
    link_badge(242,69,true);
    ui_center(78,115,left,SEA,MINT,false);
    ui_center(242,115,right,SEA,GILT,false);
    for(int i=0;i<13;i++)fill(106+i*8,85,5,3,i<7?MINT:GILT);
    round_rect(149,76,21,21,DEEP);
    round_rect(152,79,15,15,PAGE);
    fill(152,85,15,3,DEEP);
    round_rect(156,83,7,7,DEEP);
    round_rect(158,85,3,3,PAGE);
}

static void link_grid(const TransferMenu *m,const Adventure *a,bool target) {
    const GbcCart *gb=&m->reader.cart;
    const TransferPlan *p=&m->plan;
    bool active=m->page==(target?PAK_TARGET:PAK_SOURCE);
    unsigned box=target?p->target:p->source,pick=target?p->to:p->from;
    bool party=box==BOX_PARTY;
    unsigned n=target?boxes_count(&a->boxes,box):gbc_box_count(gb,box);
    char name[BOX_NAME_SIZE],title[40];
    if(target)boxes_name(&a->boxes,box,name);
    else if(party)snprintf(name,sizeof(name),"Party");
    else gbc_box_name(gb,box,name);
    if(party)snprintf(title,sizeof(title),"Party    %u / 6",n);
    else snprintf(title,sizeof(title),"%02d   %s    %u / 20",(int)box+1,name,n);
    uint16_t accent=target?GILT:MINT,trim=active?accent:SKY_INK;
    int left=target?162:6;
    round_rect(left,57,152,116,trim);
    fill(left+2,77,148,94,DEEP);
    ui_center(left+76,62,title,trim,active?TYPE:PAGE,false);
    for(unsigned i=0;i<(party?PARTY_CAPACITY:BOX_CAPACITY);i++) {
        int x=left+(party?11+i%3*45:5+i%5*29),y=party?87+i/3*39:79+i/5*23;
        int w=party?40:26,h=party?35:21;
        bool focus=i==pick && active,held=!target && !active && !p->import && i==pick;
        uint16_t bg=focus?accent:held?MINT:SKY_INK;
        round_rect(x,y,w,h,bg);
        if(target) {
            BoxIcon icon;
            if(boxes_icon(&a->boxes,box,i,&icon)) {
                if(icon.egg)egg_icon(x+5,y+2,1,0);
                else monster_stamp(fb,icon.species,icon.shiny,x+2,y,22,21,0);
                if(icon.item)diamond(x+w-4,y+4,2,focus?TYPE:GILT);
            } else if(focus)diamond(x+w/2,y+h/2,2,TYPE);
        } else {
            PartyMon mon;
            GbcResult r=gbc_get(gb,box,i,&mon);
            if(r==GBC_OK) {
                party_stamp(&mon,x+2,y,w-4,h,0);
                if(party_item(&mon))diamond(x+w-4,y+4,2,focus?TYPE:GILT);
            } else if(r!=GBC_EMPTY)ui_center(x+w/2,y+5,"?",bg,focus?TYPE:PAGE,true);
            else if(focus)diamond(x+w/2,y+h/2,2,TYPE);
        }
    }
}

static void link_boxes(const TransferMenu *m,const Adventure *a) {
    const TransferPlan *p=&m->plan;
    const GbcCart *gb=&m->reader.cart;
    bool target=m->page==PAK_TARGET;
    char info[64];
    snprintf(info,sizeof(info),"%s",p->source==BOX_PARTY?"Your Game Boy party":
             p->import?(target?"Pick an empty box":"Choose a box"):
             (target?"Offer from Orange 64":"Take from IslandWalker"));
    ui_left(12,36,info,DEEP,PAGE,false);
    snprintf(info,sizeof(info),"%s    ID %05u",gb->trainer_name,gb->trainer_id);
    ui_right(306,36,info,DEEP,MINT,false);
    link_grid(m,a,false);
    link_grid(m,a,true);
    if(m->text[0])ui_center(160,187,m->text,SEA,GILT,false);
    else if(p->import) {
        ui_center(160,178,"A copy goes into an empty Orange 64 box.",SEA,PAGE,false);
        ui_center(160,194,"The Game Boy keeps the originals.",SEA,MINT,false);
    } else {
        PartyMon mon;
        bool valid=target?boxes_get(&a->boxes,p->target,p->to,&mon):
                   gbc_get(gb,p->source,p->from,&mon)==GBC_OK;
        if(valid && !party_is_egg(&mon)) {
            char nick[PARTY_NAME_SIZE],label[FORM_LABEL_SIZE];
            party_name(&mon,nick);
            PartyOrigin owner=party_origin(&mon);
            snprintf(info,sizeof(info),"%s   Lv. %u",nick,mon.bytes[PM_LEVEL]);
            member_name(13,178,146,info,SEA,PAGE);
            const char *species=form_label(party_species(&mon),label);
            if(!strcmp(species,nick)) {
                snprintf(info,sizeof(info),"%s nature",party_nature_name(mon.bytes[PM_PERSONALITY]&31));
                species=info;
            }
            ui_left(13,195,species,SEA,PALE,false);
            snprintf(info,sizeof(info),"OT  %s   %05u",owner.name,owner.trainer);
            ui_left(168,179,info,SEA,PALE,false);
            ui_left(168,195,party_item(&mon)?bag_display_name(party_item(&mon)):"No held item",SEA,GILT,false);
        } else ui_center(160,187,p->source==BOX_PARTY?"Party is for viewing only.":
                           target?"Pick an Orange 64 Pokémon.":"Pick an IslandWalker Pokémon.",SEA,PAGE,false);
    }
    menu_footer(a->female,p->import?"L R  Box    Z  Trade":"L R  Box    Z  Import",target?"Review":"Select",true);
}

static void link_offer(const TransferMenu *m,const Adventure *a,bool target) {
    int x=target?164:8;
    uint16_t accent=target?GILT:MINT;
    const TransferPlan *p=&m->plan;
    round_rect(x,59,148,103,DEEP);
    ui_center(x+74,65,target?"Orange 64":"IslandWalker",DEEP,accent,false);
    if(p->import) {
        char name[BOX_NAME_SIZE],info[32];
        if(target)boxes_name(&a->boxes,p->target,name);
        else gbc_box_name(&m->reader.cart,p->source,name);
        snprintf(info,sizeof(info),"Box %02u",(target?p->target:p->source)+1);
        ui_center(x+74,86,info,DEEP,PALE,false);
        ui_center(x+74,105,name,DEEP,PAGE,true);
        snprintf(info,sizeof(info),"%u Pokémon",gbc_box_count(&m->reader.cart,p->source));
        ui_center(x+74,134,target?"Empty":info,DEEP,accent,false);
    } else {
        PartyMon mon;
        if(target) {
            if(!boxes_get(&a->boxes,p->target,p->to,&mon))return;
        } else if(gbc_get(&m->reader.cart,p->source,p->from,&mon)!=GBC_OK)return;
        party_stamp(&mon,x+3,80,39,36,0);
        char name[PARTY_NAME_SIZE],line[40],label[FORM_LABEL_SIZE];
        party_name(&mon,name);
        member_name(x+45,84,100,name,DEEP,PAGE);
        snprintf(line,sizeof(line),"Lv. %u",mon.bytes[PM_LEVEL]);
        ui_left(x+45,100,line,DEEP,PALE,false);
        const char *species=form_label(party_species(&mon),label);
        if(!strcmp(name,species)) {
            snprintf(line,sizeof(line),"%s nature",party_nature_name(mon.bytes[PM_PERSONALITY]&31));
            species=line;
        }
        ui_center(x+74,116,species,DEEP,PAGE,false);
        PartyOrigin owner=party_origin(&mon);
        snprintf(line,sizeof(line),"OT  %s  %05u",owner.name,owner.trainer);
        ui_center(x+74,131,line,DEEP,PALE,false);
        ui_center(x+74,146,party_item(&mon)?bag_display_name(party_item(&mon)):"No held item",DEEP,accent,false);
    }
}

void hud_transfer(const TransferMenu *m,const Adventure *a,surface_t *surface) {
    fb=CachedAddr(surface->buffer);
    chart=NULL;
    const char *mode=m->recovery?"Recovery":(m->page==PAK_CONNECT || m->page==PAK_READING ||
                     (m->page==PAK_REPORT && !m->done))?"IslandWalker":
                     m->plan.import?"Import Box":"Trade";
    desk_frame(a,"Transfer Pak",mode);
    char line[56];
    switch(m->page) {
    case PAK_CONNECT:
        ui_center(160,35,m->recovery?"Interrupted trade":"Connect your Game Boy game",DEEP,PAGE,true);
        link_route("IslandWalker","Orange 64");
        ui_center(160,135,m->recovery?"Reconnect the same IslandWalker cartridge.":
                  "Insert IslandWalker in the Transfer Pak.",SEA,PAGE,false);
        ui_center(160,151,m->recovery?"Finish recovery before saving again.":
                  "Trade boxed Pokémon or import a box.",SEA,PALE,false);
        if(m->port==4)snprintf(line,sizeof(line),"<   Auto detect   >");
        else snprintf(line,sizeof(line),"<   Controller %u   >",m->port+1);
        round_rect(83,175,154,25,GILT);
        ui_center(160,182,line,GILT,TYPE,true);
        menu_footer(a->female,"Left / Right   Port","Connect",true);
        break;
    case PAK_READING:case PAK_VERIFY:case PAK_SAVING: {
        bool reading=m->page==PAK_READING,saving=m->page==PAK_SAVING;
        ui_center(160,35,reading?"Reading IslandWalker":saving?"Saving...":"Checking both saves",DEEP,PAGE,true);
        link_route("IslandWalker","Orange 64");
        int progress=reading && !m->reader.connected?0:(int)m->reader.page;
        round_rect(42,141,236,13,DEEP);
        if(progress)fill(45,144,230*progress/GBC_PAGE_COUNT,7,MINT);
        ui_center(160,168,"Keep both cartridges connected.",SEA,PAGE,false);
        ui_center(160,184,"Do not turn off the power.",SEA,GILT,false);
        if(!saving)menu_footer(a->female,"","",true);
        break;
    }
    case PAK_SOURCE:case PAK_TARGET:
        link_boxes(m,a);
        break;
    case PAK_CONFIRM:
        ui_center(160,35,m->recovery?"Repair the interrupted trade?":
                  m->plan.import?"Copy this box and save?":"Trade these Pokémon?",DEEP,PAGE,true);
        if(m->recovery) {
            link_route("IslandWalker","Orange 64");
            ui_center(160,140,"The last verified save decides the trade.",SEA,PAGE,false);
        } else {
            link_offer(m,a,false);
            link_offer(m,a,true);
        }
        ui_center(160,168,m->recovery?"This may update both cartridges.":m->plan.import?
                  "Copies the box name. The GBC keeps its Pokémon.":"This will save changes to both games.",SEA,GILT,false);
        for(unsigned i=0;i<2;i++) {
            uint16_t bg=m->yes==(i==0)?GILT:PALE;
            int x=85+i*78;
            round_rect(x,185,72,21,bg);
            ui_center(x+36,190,i?"Cancel":"Yes",bg,TYPE,true);
        }
        menu_footer(a->female,"Keep connected","OK",true);
        break;
    case PAK_REPORT:
        ui_center(160,35,m->done?"Complete":m->recovery?"Recovery needed":"Connection",DEEP,PAGE,true);
        link_route("IslandWalker","Orange 64");
        ui_center(160,144,m->text,SEA,m->done?MINT:GILT,true);
        if(!m->done && m->recovery)ui_center(160,166,"Finish recovery before saving.",SEA,PAGE,false);
        else if(m->done && !m->recovery)ui_center(160,166,m->plan.import?
                 "Your Game Boy save is unchanged.":"Both games have been saved.",SEA,PAGE,false);
        menu_footer(a->female,"",m->retry?"Retry":"OK",m->retry);
        break;
    }
    data_cache_writeback_invalidate_all();
    fb=surface->buffer;
}
