static const char *save_place(int area,int room) {
    // Short forms share the line with the player's name on both cards.
    static const char *const inside[]={
        "Home","Your room","Ivy's Lab","Ivy's Lab B1F","Neighbor's house","Ivy's house",
        "Poké Center 2F","Trade Center","Colosseum","Time Capsule",
        "North house","East house","West house","South house",
        "Tangelo Center","Tangelo Mart","Route 51 Gate","Route 51 Gate 2F",
        "Route 52 Gate","Route 52 Gate 2F","Jungle house","Route 52 Center",
        "Mikan Center","Mikan Mart","Mikan house","Berry Master","Mikan Gym",
        "Ranch barn","Ranch house","Aria's house","Thicket house","Cissy's house",
        "Route 53 Gate","Route 53 Gate 2F","Blimp Hangar",
        "Abandoned house","Mandarin house","Cut Master's","Name Rater's",
        "Mandarin Center","Mandarin Mart","Radio B1F","Radio B2F","Radio lobby",
        "Millsweet Lab","Magikarp house","Sunburst Center","Mateo's house",
        "Glass studio","Glass workshop","Curio Shop","Sunburst house",
        "Maniac's house","Pinkan house",
        "Fukuhara Center","Route 56 Gate","Route 57 Gate","Shell house","Route 58 Gate",
        "Valley Station","Peak Station","Navel house","Navel Center","Navel Mart","Route 59 Gate",
        "Kinnow Center","Kinnow Mart","Skateboard Shop","Mail Store"
    };
    _Static_assert(sizeof(inside)/sizeof(*inside)==ROOM_COUNT,"Add save card names for new rooms");
    if((unsigned)room<ROOM_COUNT)return inside[room];
    return (unsigned)area<AREAS?names[area]:"";
}

static void save_stats(int y,const char *name,const char *area,unsigned time,unsigned team,unsigned caught) {
    char line[42];
    ui_left(59,y,name,DEEP,PAGE,true);
    ui_right(261,y,area,DEEP,PAGE,true);
    snprintf(line,sizeof(line),"Party  %u      Caught  %u / 400",team,caught);
    ui_left(59,y+17,line,DEEP,PALE,false);
    snprintf(line,sizeof(line),"%u:%02u",time/3600,time/60%60);
    ui_right(261,y+17,line,DEEP,MINT,false);
}
static void save_buttons(int y,const char *left,const char *right,int selected) {
    for(int i=0;i<2;i++) {
        int x=53+i*108;
        uint16_t bg=selected==i?GILT:SKY_INK;
        round_rect(x,y,106,20,bg);
        ui_center(x+53,y+4,i?right:left,bg,i==selected?TYPE:PAGE,true);
    }
}
void hud_save(const SaveMenu *m,const Adventure *a,const Game *g,surface_t *surface) {
    fb=surface->buffer;
    const SaveInfo *info=&m->info;
    if(a->mode==PLAY_TITLE) {
        if(info->status==SAVE_VALID) {
            round_rect(50,144,220,58,DEEP);
            save_buttons(147,info->recovered?"Load backup":"Continue","New Game",m->fresh);
            save_stats(170,info->name,save_place(info->area,info->room),info->played,info->count,info->caught);
            if(info->quick) {
                int x=65+text_width(info->name,true);
                if(x+32<260-text_width(save_place(info->area,info->room),true)) {
                    round_rect(x,170,32,13,TANGERINE);
                    ui_center(x+16,172,"Test",TANGERINE,PAGE,false);
                }
            }
        } else if(info->status!=SAVE_EMPTY) {
            const char *warning=info->status==SAVE_INCOMPATIBLE?"This save needs a different game version.":
                info->status==SAVE_DAMAGED?"The save could not be read.":"Save storage is unavailable.";
            round_rect(44,156,232,17,DEEP);
            ui_center(160,160,warning,DEEP,GILT,false);
        }
    }
    if(!m->page)return;
    if(m->page==SAVE_REPORT) {hud_notice(surface,m->message);return;}
    if(m->page==SAVE_WRITING) {hud_notice(surface,"Saving... Please leave the power on.");return;}
    bool overwrite=m->page==SAVE_OVERWRITE;
    bool old=overwrite && info->status==SAVE_VALID;
    const char *question=overwrite?(old?"Replace this adventure?":"Replace the damaged save?"):"Save your adventure?";
    round_rect(48,68,224,102,RGB(0x60748d));
    round_rect(50,70,220,98,DEEP);
    round_rect(50,70,220,24,a->female?TANGERINE:VIOLET);
    fill(50,87,220,7,a->female?TANGERINE:VIOLET);
    ui_center(160,76,question,a->female?TANGERINE:VIOLET,PAGE,true);
    int room=(a->mode==PLAY_ROOM || (a->mode==PLAY_RECORDS && a->records.back==PLAY_ROOM))?
        a->story.room:ROOM_OUTSIDE;
    if(old)save_stats(101,info->name,save_place(info->area,info->room),info->played,info->count,info->caught);
    else save_stats(101,a->name,save_place(g->area,room),a->played,a->party.count,dex_capture_count(&a->book));
    fill(59,134,202,1,SKY_INK);
    save_buttons(143,overwrite?"Replace":"Save","Cancel",!m->choice);
}
