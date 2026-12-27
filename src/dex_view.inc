// Search is a modal page. Editing filters never moves the gallery cursor.
static void desk_search(const Adventure *a) {
    const DexBrowse *v=&a->records.dex;
    const DexQuery *q=&v->draft;
    static const char *const labels[]={"Collection","Status","Type 1","Type 2","Order"};
    static const char *const groups[]={"All forms","Orange families","Black Star","White Star","Base 400","Other forms","Mega Dex"};
    static const char *const status[]={"All sightings","Caught","Uncaught"};
    char line[36];
    snprintf(line,sizeof(line),"%u %s",v->matches,v->matches==1?"match":"matches");
    desk_frame(a,"Pokédex search",line);
    _Static_assert(sizeof(groups)/sizeof(*groups)==DEX_GROUPS,"search collections");
    const char *hint=q->group==DEX_GROUP_BASE?"Entries for Oak's rating":
                     q->group==DEX_GROUP_NUMBERED?"Forms of the 400 families":
                     q->group==DEX_GROUP_BLACK?"Forms of the 11 Black Stars":
                     q->group==DEX_GROUP_WHITE?"Forms of the 7 White Stars":"Search the forms you've seen";
    ui_left(15,36,hint,DEEP,PAGE,false);
    ui_right(303,36,"Z   Reset",DEEP,GILT,false);
    int end=(a->north.jobs&NORTH_JUMP_DEX)?DEX_JUMP:DEX_GO;
    for(int i=0;i<=end;i++) {
        int y=57+i*22;
        bool here=v->cursor==i;
        uint16_t bg=here?GILT:i<DEX_GO?SKY_INK:TAB,pen=here?TYPE:PAGE;
        round_rect(22,y,276,20,bg);
        if(here)choice_cursor(12,y+10);
        if(i>=DEX_GO) {
            ui_center(160,y+4,i==DEX_JUMP?"Jump Dex":"Show results",bg,
                      here?TYPE:i==DEX_GO && !v->matches?PALE:MINT,true);
            continue;
        }
        ui_left(33,y+4,labels[i],bg,pen,true);
        if(here) {
            ui_left(142,y+4,"<",bg,TYPE,true);
            ui_right(286,y+4,">",bg,TYPE,true);
        }
        if((i==DEX_TYPE_A || i==DEX_TYPE_B) && q->type[i-DEX_TYPE_A]) {
            type_badge(215-TYPE_W/2,y+3,records_type(q->type[i-DEX_TYPE_A]));
            continue;
        }
        const char *name=i==DEX_COLLECTION?groups[q->group]:i==DEX_STATUS?status[q->status]:
                         i==DEX_ORDER?(q->abc?"A to Z":"Regional"):"Any type";
        ui_center(215,y+4,name,bg,here?TYPE:MINT,true);
    }
    menu_footer(a->female,"Left / Right   Change",v->cursor==DEX_JUMP?"Open":"Search",true);
}

// Use the original district chart for known habitats. Pins are area
// landmarks, never a promised spawn tile or a fast-travel destination.
static void desk_habitat(const Adventure *a,surface_t *surface) {
    const Records *r=&a->records;
    const DexBrowse *v=&r->dex;
    const char *const times[]={"All times","Morning","Day","Evening","Night"};
    char label[FORM_LABEL_SIZE],line[48];
    const char *name=form_label(records_species(a,r->row),label);
    if(!v->places) {
        desk_frame(a,"Habitats",times[v->time]);
        ui_left(15,35,name,DEEP,PAGE,true);
        ui_center(160,103,"No known habitat",SEA,GILT,true);
        ui_center(160,128,"No records for this time in the",SEA,PAGE,false);
        ui_center(160,142,"places you've visited.",SEA,PAGE,false);
        menu_footer(a->female,"Left / Right   Time","",true);
        return;
    }
    const EncounterHabitat *place=&v->habitat[v->top];
    int area=place->area,district=shores[area].district;
    chart_page(surface,district);
    fb=CachedAddr(surface->buffer);
    round_rect(13,12,294,23,TAB);
    ui_left(21,18,name,TAB,PAGE,text_width(name,true)<=187);
    snprintf(line,sizeof(line),"<   %s   >",times[v->time]);
    ui_right(299,19,line,TAB,GILT,false);
    chart_compass(CHART_X+14,CHART_Y+14);
    for(int i=0;i<v->places;i++) {
        int k=v->habitat[i].area;
        if(k!=area && shores[k].district==district)
            chart_marker(landing[k][0]+.5f,landing[k][1]+.5f,false,false);
    }
    chart_marker(landing[area][0]+.5f,landing[area][1]+.5f,true,false);
    fill(182,39,125,146,PAGE);
    fill(182,39,125,20,DEEP);
    ui_center(244,44,names[area],DEEP,PAGE,text_width(names[area],true)<=118);
    static const char *const method[]={"On foot","Surf","Fishing","Headbutt","Rock Smash",
        "In the sky","Deep water","Dive","Underwater rocks","Pond fishing"};
    int y=67;
    for(unsigned i=0;i<sizeof(method)/sizeof(*method);i++)if(place->methods&(1u<<i)) {
        diamond(192,y+4,3,LAGOON);
        ui_left(201,y,method[i],PAGE,TYPE,false);
        y+=15;
    }
    snprintf(line,sizeof(line),"Habitat %d / %d",v->top+1,v->places);
    ui_center(244,193,line,PAPER,INK,false);
    ui_left(17,193,"Visited areas",PAPER,INK,false);
    round_rect(13,207,294,20,TAB);
    ui_left(23,212,"Up / Down   Area",TAB,PAGE,false);
    ui_center(187,212,"Left / Right   Time",TAB,PAGE,false);
    ui_right(296,212,"B   Back",TAB,GILT,false);
}
