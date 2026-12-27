// Start menu, at the native 320 x 240 field resolution. The left
// margin is open so Orange and the current island remain in view.
static void start_glass(int x,int y,int w,int h,uint16_t color) {
    for(int j=0;j<h;j++) {
        int edge=j==0 || j==h-1?3:j<3 || j>=h-3?1:0;
        uint16_t *p=fb+(y+j)*320+x;
        // Keep one eighth of the live scene, in separate 5-bit channels.
        unsigned rb=(color&0xf83e)*7,green=(color&0x07c0)*7;
        for(int i=edge;i<w-edge;i++) {
            unsigned c=p[i];
            p[i]=(((rb+(c&0xf83e))>>3)&0xf83e) | (((green+(c&0x07c0))>>3)&0x07c0) | 1;
        }
    }
}

// Icons are drawn on the pixel grid. A common 13-pixel box prevents
// individual rows from shifting when new entries unlock.
static void start_icon(int id,int x,int y,uint16_t color) {
    static const uint16_t strokes[START_ROWS][13]={
        [START_DEX]={0xffc,0x1002,0x16fa,0x1602,0x1ffe,0x1002,0x13e2,0x142a,0x142a,0x13e2,0x1002,0x1002,0xffc},
        [START_PARTY]={0x1f0,0x60c,0x802,0x802,0x10e1,0x1111,0x1e4f,0x1111,0x10e1,0x802,0x802,0x60c,0x1f0},
        [START_PACK]={0x1f0,0x110,0x7fc,0x802,0x9f2,0x802,0x1fff,0x1803,0x19f3,0x1913,0x19f3,0x802,0x7fc},
        [START_CALL]={0x1c00,0x1210,0x120c,0x1242,0x118a,0x1009,0x881,0x840,0x46e,0x211,0x101,0xc1,0x3e},
        [START_SEA]={0x604,0x99c,0x1063,0x1111,0x1111,0x1111,0x1111,0x1111,0x1111,0x1111,0x1c23,0x3cc,0x30},
        [START_TRAINER]={0xe0,0x110,0x208,0x208,0x208,0x110,0xe0,0,0x3f8,0x404,0x802,0x802,0xffe},
        [START_SAVE]={0xffc,0x1912,0x1911,0x19f1,0x1801,0x1fff,0x1001,0x17fd,0x1405,0x15f5,0x1405,0x1405,0xffe},
        [START_SETTINGS]={0xe0,0x110,0x71c,0x802,0x18e3,0x1111,0x1111,0x1111,0x18e3,0x802,0x71c,0x110,0xe0},
        [START_EXIT]={0x1ff0,0x1010,0x1000,0x1008,0x1004,0x1002,0x13ff,0x1002,0x1004,0x1008,0x1000,0x1010,0x1ff0},
    };
    for(int j=0;j<13;j++)for(int i=0;i<13;i++)
        if(strokes[id][j]&(0x1000>>i))fb[(y+j)*320+x+i]=color;
}

static void start_list(const Adventure *a,const Game *g) {
    static const char *const label[START_ROWS]={
        "Pokédex","Pokémon","Pack","Call","Sea Map",NULL,"Save","Options","Exit"
    };
    static const char *const help[START_ROWS]={
        "Look up the Pokémon you've seen.","Check your team or use a field move.",
        "Use, give or register an item.","Check your contacts and make a call.",
        "Travel to an island you've visited.","View your Trainer Card and Gym Badges.",
        "Save your adventure.","Adjust game settings.","Return to your adventure."
    };
    uint8_t rows[START_ROWS];
    int count=start_entries(a,rows),sel=a->menu.cursor;
    int step=count==9?23:25,top=12;
    start_glass(191,top-4,121,count*step+8,INK);
    for(int i=0;i<count;i++) {
        int row=rows[i],y=top+i*step;
        bool active=sel==row;
        uint16_t bg=active?GILT:INK,fg=active?TYPE:PAGE;
        if(active) {
            round_rect(193,y,117,step-1,bg);
            choice_cursor(183,y+step/2);
        } else if(i && rows[i-1]!=sel)fill(201,y-1,100,1,SKY_INK);
        start_icon(row,201,y+(step-13)/2,active?TYPE:PALE);
        ui_left(222,y+(step-12)/2,label[row]?label[row]:a->name,bg,fg,true);
    }

    char line[64];
    int sec=island_seconds(&g->clock);
    const char *location=save_place(g->area,a->mode==PLAY_ROOM?a->story.room:ROOM_OUTSIDE);
    start_glass(9,8,154,43,INK);
    time_icon(24,20,island_phase(sec));
    snprintf(line,sizeof(line),"%s",weekday_names[(g->clock.weekday+7)%7]);
    ui_left(38,15,line,INK,PAGE,true);
    snprintf(line,sizeof(line),"%02d:%02d",sec/3600,sec/60%60);
    ui_right(154,15,line,INK,GILT,true);
    ui_left(17,33,location,INK,PALE,text_width(location,true)<=138);

    uint16_t item=pack_registered(&a->pack);
    if(item) {
        start_glass(9,148,158,28,INK);
        bag_icon(item,fb,13,150,1);
        ui_left(41,157,bag_display_name(item),INK,PAGE,false);
        ui_right(160,157,"L + R",INK,GILT,false);
    }
    start_glass(9,180,165,50,INK);
    ui_paragraph(17,185,152,2,help[sel],INK,PAGE,false);
    ui_left(17,214,"Z   PC",INK,MINT,false);
    if(a->mode==PLAY_FIELD)ui_left(69,214,"<  >   Sea Map",INK,GILT,false);
    else ui_left(69,214,"L   Save",INK,GILT,false);
}

static const char *enabled(bool flag) {return flag?"On":"Off";}

static void start_settings(const Adventure *a,const Game *g) {
    static const char *const tabs[OPTIONS_TABS]={"Gameplay","Sound","Text","Challenges"};
    static const char *const rates[TEXT_RATES]={"Instant","Fast","Medium","Slow"};
    static const char *const frame_names[TEXT_FRAMES]={"Classic","Lagoon","Orange","Forest","Dusk"};
    static const char *const titles[]={
        "Auto Repel / Lure","Auto Run","Battle scene","Battle style","Nicknames",
        "Music","Low HP beep","Skateboard","Battle SFX","Textbox SFX","Zoom sound",
        "Text speed","Frame",
        "Oak Challenge","Challenge Mode","Level limits","Inverse battles"
    };
    static const char *const notes[]={
        "When one wears off, use the longest lasting one of the same kind.",
        "Run with the D-pad. Tilt the stick gently to walk.",
        "Show attack animations in battle.",
        "Shift lets you switch before the next opponent enters.",
        "Ask for a nickname when you get a Pokémon.",
        "Play background music.",
        "Sound a warning when your Pokémon has very little HP left.",
        "Play the board theme or keep the music of the current area.",
        "Play sound effects during battles.",
        "Play the sound when you advance dialogue.",
        "Play a short cue when you zoom in on Orange.",
        "Set how quickly text appears. Press A or B to finish a line.",
        "This is how the frame will look when someone talks to you.",
        "Catch the required species before challenging Cissy.",
        "Fight tougher teams in selected Trainer battles.",
        "Limit levels to 16 before Cissy and 33 before Danny.",
        "Reverse type matchups. Immunities become weaknesses."
    };
    const StartMenu *m=&a->menu;
    const char *values[]={
        enabled(m->auto_repel),enabled(m->auto_run),enabled(!m->skip_scene),
        m->set_style?"Set":"Shift",enabled(!m->skip_nicknames),
        enabled(!g->mute_music),enabled(m->low_hp_alert),g->area_on_board?"Area":"Board",
        enabled(!m->quiet_battle),enabled(!m->quiet_text),enabled(!m->quiet_camera),
        rates[m->text_rate],frame_names[m->frame],
        enabled(m->oak),enabled(a->islands.flags&IS_CHALLENGE_MODE),
        enabled(m->level_limits),enabled(m->inverse)
    };
    _Static_assert(sizeof(notes)==sizeof(values) && sizeof(titles)==sizeof(notes) &&
                   sizeof(values)/sizeof(*values)==OPT_COUNT,"Option rows");
    int tab=option_tab(m->option),first=option_first(tab),end=option_first(tab+1);
    uint16_t trim=a->female?TANGERINE:VIOLET;
    start_glass(22,9,276,160,INK);
    round_rect(24,11,272,22,trim);
    start_icon(START_SETTINGS,35,15,PAGE);
    ui_left(58,16,"Options",trim,PAGE,true);
    ui_right(283,17,"B   Back",trim,PAGE,false);
    ui_button(36,38,'L',INK,PALE);
    ui_button(283,38,'R',INK,PALE);
    static const uint8_t center[]={82,140,185,241};
    for(int t=0;t<OPTIONS_TABS;t++) {
        ui_center(center[t],39,tabs[t],INK,t==tab?GILT:PALE,false);
        if(t==tab) {
            int width=text_width(tabs[t],false)+8;
            fill(center[t]-width/2,51,width,2,GILT);
        }
    }
    for(int i=first;i<end;i++) {
        int y=57+(i-first)*18;
        bool here=m->option==i;
        uint16_t bg=here?GILT:INK;
        if(here) {round_rect(31,y,257,17,bg);choice_cursor(22,y+8);}
        ui_left(41,y+3,titles[i],bg,here?TYPE:PAGE,true);
        if(here) {
            ui_left(193,y+3,"<",bg,TYPE,true);
            ui_right(278,y+3,">",bg,TYPE,true);
        }
        ui_center(235,y+3,values[i],bg,here?TYPE:MINT,true);
    }
    if(tab==OPTIONS_TEXT) {
        fill(42,103,236,1,SKY_INK);
        for(int i=0;i<TEXT_FRAMES;i++) {
            int x=46+i*48;
            if(i==m->frame)round_rect(x-4,116,44,36,GILT);
            round_rect(x-1,119,38,30,INK);
            round_rect(x,120,36,28,PAGE);
            dialogue_pattern(x,120,36,28,i);
            ui_center(x+18,129,"Aa",PAGE,TYPE,false);
        }
    }
    char first_line[72];
    const char *more=text_wrap(notes[m->option],first_line,sizeof(first_line),STORY_WIDTH,true);
    if(m->option==OPT_TEXT && m->text_rate && m->since<3.f) {
        // Reveal the two pre-wrapped ASCII lines at story speed.
        char tail[72];
        unsigned shown=(unsigned)(m->since*text_per_second(m->text_rate));
        unsigned n=strlen(first_line);
        if(shown<n)first_line[shown]=0;
        snprintf(tail,sizeof(tail),"%.*s",shown>n?(int)(shown-n):0,more);
        dialogue_panel(NULL,first_line,*more?tail:NULL);
    } else dialogue_panel(NULL,first_line,*more?more:NULL);
}

// Star entries have no ordinal. Keep the filled and outlined symbols
// distinct even when a highlight inverts the row.
static void dex_star(int x,int y,unsigned mark,uint16_t ink,uint16_t bg) {
    static const uint16_t star[11]={32,32,112,2047,1022,508,508,476,910,774,1025};
    static const uint16_t hollow[11]={0,0,0,32,508,248,248,136,0,0,0};
    for(int j=0;j<11;j++)for(int i=0;i<11;i++)if(star[j]&(1<<i))
        fill(x+i,y+j,1,1,mark==2 && (hollow[j]&(1<<i))?bg:ink);
}
static void dex_icon(const Adventure *a) {
    fill(9,7,21,20,a->female?TANGERINE:VIOLET);
    start_icon(START_DEX,14,10,PAGE);
}

static void card_totals(const Adventure *a) {
    static const char *const label[]={"Base","Families","Black","White","Forms","Mega"};
    static const uint8_t group[]={DEX_GROUP_BASE,DEX_GROUP_NUMBERED,DEX_GROUP_BLACK,
                                  DEX_GROUP_WHITE,DEX_GROUP_FORMS,DEX_GROUP_MEGA};
    _Static_assert(sizeof(group)==DEX_GROUPS-1 && sizeof(group)==sizeof(label)/sizeof(*label),
                   "card collections");
    char line[24];
    ui_left(164,44,"Collection",DEEP,PALE,false);
    ui_right(264,44,"Seen",DEEP,PALE,false);
    ui_right(306,44,"Caught",DEEP,PALE,false);
    fill(162,62,144,1,SKY_INK);
    for(unsigned i=0;i<sizeof(group);i++) {
        DexCount n=dex_counts(&a->book,group[i]);
        int y=68+24*i;
        bool star=group[i]==DEX_GROUP_BLACK || group[i]==DEX_GROUP_WHITE;
        if(star)dex_star(163,y,group[i]-DEX_GROUP_NUMBERED,GILT,DEEP);
        snprintf(line,sizeof(line),"%s  %u",label[i],n.total);
        ui_left(star?179:163,y,line,DEEP,PAGE,false);
        snprintf(line,sizeof(line),"%u",n.seen);
        ui_right(262,y,line,DEEP,MINT,false);
        if(group[i]==DEX_GROUP_MEGA)strcpy(line,"-"); // Mega forms are observed in battle.
        else snprintf(line,sizeof(line),"%u",n.caught);
        ui_right(303,y,line,DEEP,GILT,false);
        fill(163,y+15,140,3,SKY_INK);
        if(n.seen)fill(163,y+15,(140*n.seen+n.total-1)/n.total,3,MINT);
        if(n.caught)fill(163,y+15,(140*n.caught+n.total-1)/n.total,3,GILT);
    }
}

static void start_card(const Adventure *a) {
    char line[54];
    bool badges=a->menu.page==START_BADGES;
    bool totals=!badges && a->dex && a->menu.dex_totals;
    uint16_t stripe=a->female?TANGERINE:VIOLET;
    fill(0,0,320,30,INK);
    fill(0,0,320,3,GILT);
    start_icon(START_TRAINER,14,10,GILT);
    ui_left(35,11,"Trainer Card",INK,PAGE,true);
    ui_right(305,12,totals?"Pokédex totals":"Orange League",INK,PALE,false);
    for(int j=0;j<184;j++) {
        int x=155-j/11;
        fill(x-3,j+30,3,1,GILT);
        fill(x,j+30,320-x,1,DEEP);
    }
    if(totals)card_totals(a);
    else {
        ui_left(167,42,a->name,DEEP,PAGE,true);
        snprintf(line,sizeof(line),"ID %05d",a->trainer);
        ui_right(305,43,line,DEEP,GILT,false);
        fill(166,62,139,1,SKY_INK);
    }
    if(!badges && !totals) {
        const char *const title[]={"Money","Play time","Badges","Seen","Caught"};
        const int top[]={72,96,120,164,187};
        DexCount n=dex_counts(&a->book,DEX_GROUP_BASE);
        fill(239,149,66,1,SKY_INK);
        ui_left(164,144,"Base Pokédex",DEEP,GILT,false);
        for(int i=0;i<5;i++) {
            int y=top[i];
            switch(i) {
            case 0:snprintf(line,sizeof(line),"$%u",(unsigned)a->rewards.money);break;
            case 1:snprintf(line,sizeof(line),"%u:%02u",(unsigned)(a->played/3600),(unsigned)(a->played/60%60));break;
            case 2:snprintf(line,sizeof(line),"%u / 4",island_badges(&a->islands));break;
            default:
                if(a->dex)snprintf(line,sizeof(line),"%u / %u",i==3?n.seen:n.caught,n.total);
                else strcpy(line,"-");
                break;
            }
            ui_left(164,y,title[i],DEEP,PALE,true);
            ui_right(305,y,line,DEEP,PAGE,true);
        }
    } else if(badges) {
        static const char *const leaders[]={"Cissy","Danny","Rudy","Luana"};
        static const char *const names[]={"Coral-Eye","Sea Ruby","Spike Shell","Jade Star"};
        for(int i=0;i<4;i++) {
            int y=69+i*35;
            bool on=a->menu.badge==i;
            bool earned=i==0?(a->islands.flags&IS_CISSY)!=0:i==1 && (a->islands.east&EAST_DANNY);
            uint16_t bg=on?GILT:SEA;
            round_rect(164,y,144,32,bg);
            if(on)choice_cursor(155,y+16);
            ui_left(171,y+3,leaders[i],bg,on?TYPE:PAGE,true);
            ui_left(171,y+18,names[i],bg,on?TYPE:PALE,false);
            ui_right(301,y+11,earned?"Won":"-",bg,on?TYPE:MINT,false);
        }
    }
    fill(0,214,320,26,stripe);
    fill(0,237,320,3,GILT);
    const char *hint=badges?"Up / Down   Badge":totals?"Z   Card":a->dex?"Z   Dex totals":"Orange Islands";
    ui_left(14,220,hint,stripe,PAGE,false);
    ui_right(304,220,badges?"A   Card      B   Back":"A   Badges      B   Back",stripe,PAGE,false);
}

void hud_start(const Adventure *a,const Game *g,surface_t *frame) {
    fb=CachedAddr(frame->buffer);
    chart=NULL;
    if(a->menu.page==START_LIST)start_list(a,g);
    else if(a->menu.page==START_OPTIONS)start_settings(a,g);
    else start_card(a);
    data_cache_writeback_invalidate_all();
    fb=frame->buffer;
}
