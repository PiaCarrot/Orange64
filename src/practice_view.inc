// Title-screen rentals are separate from the field save. Use the same
// orange bars, native party art and menu typography as the Bag.
static void practice_header(const char *title,const char *info,bool viewport) {
    if(viewport)menu_bars(title,info,true);
    else menu_frame(title,info,true);
    fill(9,7,21,20,TANGERINE);
    practice_glove(7,7);
}
static void practice_lobby_view(const Adventure *a,const Game *g,surface_t *frame) {
    const Practice *p=&a->practice;
    const Trainer *tr=practice_trainer(p);
    bool results=p->screen==TEST_RESULTS,safari=p->format==TEST_SAFARI;
    int pulse=(int)(a->seconds*3)&1;
    char detail[48],form[FORM_LABEL_SIZE];
    snprintf(detail,sizeof(detail),"Lv. %d    %s",tr?tr->level:p->level,
             safari?"Safari":(p->format==TEST_DOUBLE || p->format==TEST_PAIR)?"Doubles":"Singles");
    scene_rental(g,p,a->seconds,frame);
    practice_header("BATTLE PRACTICE",detail,true);
    const char *opponent=tr?tr->name:form_label(p->wild[0],form);
    const char *title=tr?(tr->challenge?"Challenge":tr->title):
        safari?"Safari Zone":p->format==TEST_BOSS?"Wild Mega":p->format==TEST_PAIR?"Wild pair":"Wild";
    fill(13,35,3,12,GILT);
    ui_left(22,36,opponent,DEEP,PAGE,text_width(opponent,true)<150);
    if(text_width(title,false)<145)ui_right(304,37,title,DEEP,PALE,false);
    for(int i=0;i<p->opponent.count;i++)
        party_stamp(&p->opponent.slot[i],84-12*p->opponent.count+24*i,187,22,23,pulse);
    if(!results)ui_center(86,56,"C-down   Music room",SEA,MINT,false);
    if(results) {
        const char *outcome=p->result==BATTLE_WON?"Victory!":p->result==BATTLE_LOST?"Defeat":
            p->result==BATTLE_CAUGHT?"Caught!":"Battle over";
        ui_center(238,86,outcome,SEA,GILT,true);
        ui_center(238,108,safari?"Safari practice":"Practice complete",SEA,PAGE,false);
        round_rect(183,144,112,21,GILT);
        ui_center(239,149,"Rematch",GILT,TYPE,true);
        menu_footer(true,"Practice team restored","Rematch",true);
        return;
    }
    char level[32];
    if(tr)snprintf(level,sizeof(level),"Mega     %s",p->use_mega?"On":"Off");
    else if(p->format==TEST_PAIR)snprintf(level,sizeof(level),"+ %s",bd_species(p->wild[1])->name);
    else snprintf(level,sizeof(level),"Level    %d",p->level);
    char trial[29];
    snprintf(trial,sizeof(trial),"Field trial    Lv. %d",p->level);
    const char *label[]={practice_format(p->format),tr?"Opponent":"Wild species","My team","Move viewer",level,"Form viewer",trial};
    for(int i=0;i<7;i++) {
        int y=55+i*19;
        bool on=i==p->menu;
        uint16_t bg=on?GILT:SKY_INK;
        round_rect(176,y,131,18,bg);
        if(on)choice_cursor(170,y+9);
        ui_left(186,y+4,label[i],bg,on?TYPE:PAGE,text_width(label[i],true)<110);
    }
    if(safari) {
        snprintf(detail,sizeof(detail),"Solo + %d Safari Balls",SAFARI_BALLS);
        ui_center(240,194,detail,SEA,MINT,false);
    }
    else for(int i=0;i<6;i++)party_stamp(&p->roster.slot[i],179+i*21,187,20,23,pulse);
    const char *hint=p->menu==0?(safari?"L / R   Format":"L / R   Format    Z   Mega"):((p->menu==4 && !tr) || p->menu==6)?"Left / Right   Level":p->menu==5?"C-Up   Switch group":"START   Begin";
    menu_footer(true,hint,p->menu==0?"Battle":"Select",true);
}
static void practice_team_view(const Adventure *a) {
    const Practice *p=&a->practice;
    practice_header("RENTAL TEAM","Practice only",false);
    fill(13,35,3,12,GILT);
    ui_left(22,36,"Choose a team member",DEEP,PAGE,true);
    ui_right(304,37,"Held item",DEEP,PALE,false);
    for(int i=0;i<6;i++) {
        const PartyMon *m=&p->roster.slot[i];
        BattleMon b;
        party_read(m,&b);
        bool on=p->member==i;
        int top=55+i*26;
        uint16_t bg=on?GILT:SEA;
        if(on) {round_rect(13,top,292,25,bg);choice_cursor(9,top+12);}
        party_stamp(m,18,top+1,26,23,(int)(a->seconds*3)&1);
        ui_left(47,top+2,bd_species(b.species)->name,bg,on?TYPE:PAGE,true);
        ui_left(47,top+15,bd_ability_name(b.ability),bg,on?TYPE:PALE,false);
        if(i==0)ui_right(156,top+8,"Lead",bg,on?TYPE:MINT,false);
        if(b.item)bag_icon(b.item,fb,165,top,1);
        const char *name=b.item?bag_display_name(b.item):"None";
        ui_right(298,top+8,name,bg,on?TYPE:PAGE,false);
    }
    menu_footer(true,"Z   Make lead","Edit",true);
}
static void practice_member_view(const Adventure *a,surface_t *frame) {
    const Practice *p=&a->practice;
    const PartyMon *raw=&p->roster.slot[p->member];
    BattleMon b;
    party_read(raw,&b);
    scene_preview(raw,a->seconds,p->yaw,frame);
    // Keep the live 3D viewport and replace just the summary panels.
    practice_header("SUMMARY","Rental team",true);
    const BdSpecies *sp=bd_species(b.species);
    char label[FORM_LABEL_SIZE];
    const char *name=form_label(sp->id,label);
    int edge=306-type_width(sp);
    bool large=text_width(name,true)<edge-30;
    int w=ui_left(14,large?36:37,name,DEEP,PAGE,large);
    if(sp->gender!=255 && 29+w<edge)
        sex_icon(18+w,37,(raw->bytes[PM_FORM]&PARTY_FEMALE)!=0);
    show_types(edge,34,sp);
    fill(0,163,149,50,SEA);
    fill(149,53,171,160,SKY_INK);
    if(b.item)bag_icon(b.item,fb,12,167,1);
    ui_left(40,172,b.item?bag_display_name(b.item):"No item",SEA,PAGE,false);
    unsigned mega=bd_mega(b.species,b.item);
    ui_left(14,194,mega?"Mega Evolution ready":"Rental moves allowed",SEA,mega?MINT:PALE,false);
    for(int i=0;i<FIELD_COUNT;i++) {
        int y=54+19*i+(i>=4?5:0);
        bool on=p->field==i;
        uint16_t bg=on?GILT:SKY_INK;
        if(on) {round_rect(155,y,155,18,bg);choice_cursor(151,y+9);}
        const BdMove *mv=i>=4?bd_move(b.move[i-4]):NULL;
        const char *text=i==0?"Change species":i==1?"Held item":i==2?bd_ability_name(b.ability):
            i==3?party_shiny(raw)?"Shiny":"Normal color":mv?mv->name:"Add move";
        ui_left(164,y+4,text,bg,on?TYPE:i==2?MINT:PAGE,text_width(text,true)<134);
    }
    menu_footer(true,sp->gender && sp->gender<254?"C Up   Gender     Z   Cry":"C   Rotate    Z   Cry","Change",true);
}
static void practice_list_view(const Adventure *a) {
    const Practice *p=&a->practice;
    const char *heading[]={"OPPONENTS","WILD SPECIES","SECOND WILD","SPECIES","HELD ITEM","MOVE"};
    int n=practice_count(p);
    char info[48];
    snprintf(info,sizeof(info),"%d / %d",p->row+1,n);
    practice_header(heading[p->list],info,false);
    fill(13,35,3,12,GILT);
    const char *hint=p->list==PICK_TRAINER?practice_format(p->format):
        p->list==PICK_MOVE?"Practice moves":p->list==PICK_ITEM?"Held items":"IslandWalker roster";
    ui_left(22,36,hint,DEEP,PAGE,true);
    for(int j=0;j<8 && j+p->first<n;j++) {
        int row=p->first+j,id=practice_key(p,row),top=54+20*j;
        const char *name=practice_option(p,row);
        bool on=p->row==row;
        uint16_t bg=on?GILT:SEA;
        if(on) {round_rect(15,top,290,19,bg);choice_cursor(10,top+9);}
        int x=22;
        if(p->list==PICK_TRAINER) {
            const Trainer *tr=trainer_at(id);
            const char *tag=tr->challenge?"Challenge":tr->title;
            snprintf(info,sizeof(info),"Lv. %d",tr->level);
            // Leave the full six-Ball strip clear, even for Pokémon Master.
            enum { TAG_X=116, LAST_BALL=248 };
            member_name(x,top+4,TAG_X-x-6,name,bg,on?TYPE:PAGE);
            int available=LAST_BALL-7*(tr->count-1)-8-TAG_X;
            if(text_width(tag,false)<=available)ui_left(TAG_X,top+5,tag,bg,on?TYPE:PALE,false);
            else member_name(TAG_X,top+5,available,tag,bg,on?TYPE:PALE);
            for(int i=0;i<tr->count;i++)small_ball(LAST_BALL+7*(i-5),top+9,true);
            ui_right(297,top+5,info,bg,on?TYPE:PALE,false);
            continue;
        } else if(p->list==PICK_ITEM) {
            snprintf(info,sizeof(info),"%s",id?bag_pocket_name(bag_item(id)->pocket):"");
        } else if(p->list==PICK_MOVE) {
            const BdMove *mv=bd_move(id);
            type_badge(181,top+2,mv->type);
            snprintf(info,sizeof(info),"%d PP",mv->pp);
        } else {
            const BdSpecies *sp=bd_species(id);
            monster_stamp(fb,id,false,19,top,24,19,(int)(a->seconds*3)&1);
            x=46;
            int edge=298-type_width(sp);
            show_types(edge,top+2,sp);
            ui_left(x,top+4,name,bg,on?TYPE:PAGE,text_width(name,true)<edge-x-3);
            continue;
        }
        ui_left(x,top+4,name,bg,on?TYPE:PAGE,text_width(name,true)<170);
        ui_right(297,top+5,info,bg,on?TYPE:PALE,false);
    }
    menu_footer(true,"Left / Right   Page    L / R   50","Choose",true);
}
static void gallery_view(const Practice *p,Game *g,surface_t *frame) {
    scene_gallery(g,p,frame);
    fb=CachedAddr(frame->buffer);
    const char *action[]={"Idle","Attack","Second attack","Recoil","Faint","Special"};
    bool pair=practice_palette_pair(p);
    char text[64],label[FORM_LABEL_SIZE];
    fill(0,0,320,29,TANGERINE);
    fill(0,0,320,4,GILT);
    fill(0,4,320,2,RGB(0xfe9234));
    practice_glove(7,7);
    ui_left(33,12,practice_gallery_title(p),TANGERINE,PAGE,true);
    ui_right(211,12,"C-Up   Group",TANGERINE,PAGE,false);
    snprintf(text,sizeof(text),"%02u / %02u",p->gallery+1,practice_model_count(p));
    ui_button(224,10,'L',TANGERINE,PAGE);
    ui_center(264,12,text,TANGERINE,PAGE,true);
    ui_button(298,10,'R',TANGERINE,PAGE);
    fill(0,29,320,22,DEEP);
    fill(0,179,320,34,DEEP);
    fill(0,213,320,27,TANGERINE);
    fill(0,236,320,4,GILT);
    for(int i=0;i<2;i++) {
        uint16_t id=practice_model(p,i);
        const BdSpecies *s=bd_species(id);
        const char *title=form_label(id,label);
        int x=i?239:81;
        ui_center(x,35,title,DEEP,i?GILT:PAGE,text_width(title,true)<148);
        show_types(x-type_width(s)/2,181,s);
        unsigned dm=duel_stature(id);
        snprintf(text,sizeof(text),"%u.%u m",dm/10,dm%10);
        ui_center(i?284:36,199,text,DEEP,PALE,false);
    }
    const char *move=p->motion==GALLERY_EXTRA && practice_model(p,true)==BD_KANGASKHAN_MEGA?
                     "Child strike":action[p->motion];
    ui_center(160,199,move,DEEP,GILT,true);
    int w=text_width(move,true)/2+11;
    for(int i=0;i<4;i++) {
        fill(160-w-i,201+i,2*i+1,1,GILT);
        fill(160+w-i,207-i,2*i+1,1,GILT);
    }
    if(practice_model_shiny(p,false)) {diamond(19,63,5,GILT);diamond(27,69,3,PAGE);}
    if(practice_model_shiny(p,true)) {diamond(301,63,5,GILT);diamond(293,69,3,PAGE);}
    snprintf(text,sizeof(text),"Z %s   C Turn   Start %s",pair?"Swap":p->gallery_shiny?"Normal":"Shiny",
             p->gallery_zoom?"Scale":"Zoom");
    menu_footer(true,text,p->motion?"Replay":"Cry",true);
}
static void score_note(int x,int y,uint16_t ink) {
    fill(x,y+7,6,4,ink);fill(x+1,y+6,5,6,ink);
    fill(x+4,y,2,8,ink);fill(x+6,y+1,3,2,ink);fill(x+8,y+3,2,2,ink);
}
static void practice_music_view(const Practice *p,const Game *g) {
    MusicView view=sound_track();
    char info[40],title[32];
    snprintf(info,sizeof(info),"Track %02d / %d",p->row+1,MUSIC_COUNT);
    menu_frame("MUSIC ROOM",info,true);
    fill(10,8,21,17,TANGERINE);
    score_note(14,11,PAGE);
    fill(13,35,3,12,GILT);
    sound_title(view.cue,title);
    ui_left(22,36,title,DEEP,PAGE,true);
    ui_right(305,37,g->mute_music?"Muted":"Now playing",DEEP,g->mute_music?PALE:MINT,false);
    for(int i=0;i<8;i++) {
        int n=p->first+i,y=56+19*i;
        bool on=n==p->row,playing=n==(int)view.cue;
        uint16_t bg=on?GILT:SEA;
        if(on) {
            round_rect(14,y,170,18,bg);
            choice_cursor(10,y+9);
        }
        snprintf(info,sizeof(info),"%02d",n+1);
        ui_left(22,y+5,info,bg,on?TYPE:playing?MINT:PALE,false);
        sound_title(n,title);
        ui_left(44,y+4,title,bg,on?TYPE:playing?MINT:PAGE,text_width(title,true)<136);
    }
    fill(188,57,1,149,SKY_INK);
    fill(187,57+(p->row*123)/(MUSIC_COUNT-1),3,26,PAGE);
    int beat=0;
    for(int j=0;j<8;j++)if(beat<view.notes[j])beat=view.notes[j];
    int hop=beat/28;
    monster_stamp(fb,BD_CHATOT,false,225,63-hop,54,52,beat>59);
    if(!g->mute_music) {
        score_note(213,76-hop,MINT);
        score_note(280,66+hop,GILT);
    }
    round_rect(201,119,102,51,DEEP);
    for(int j=0;j<8;j++) {
        int w=(view.notes[j]*10+126)/127;
        if(w>10)w=10;
        for(int k=0;k<10;k++)fill(209+j*11,161-k*4,8,3,
            k>=w?SEA:k>=8?RGB(0xff9256):k>=6?GILT:MINT);
    }
    snprintf(info,sizeof(info),"%02u:%02u",view.elapsed/60,view.elapsed%60);
    ui_center(252,177,info,SEA,PAGE,true);
    if(view.cue==MUSIC_OPENING || view.cue==MUSIC_TITLE)
        snprintf(info,sizeof(info),"Plays once");
    else if(view.cue==MUSIC_HEAL || (view.cue>=MUSIC_MEDAL_NONE && view.cue<=MUSIC_MEDAL_PLATINUM))
        snprintf(info,sizeof(info),"Fanfare");
    else snprintf(info,sizeof(info),"Loop %u",view.loops+1);
    ui_center(252,195,info,SEA,PALE,false);
    menu_footer(true,g->mute_music?"L / R   Page     Z   Unmute":"L / R   Page     Z   Mute",
                view.cue==p->row?"Replay":"Play",true);
}
// Let each stage run behind the selector. No thumbnails, texture atlases or
// offscreen frame buffers are needed, even for the underwater preview.
static void island_games_view(const Adventure *a,const Game *g,surface_t *frame) {
    const char *const title[]={"Wave Race","Millsweet Fishing","Shooting Gallery"};
    const char *const hint[]={"Outrun Cissy's Blastoise on Lapras.",
                             "Hold A to reel. Let go when the fish pulls.",
                             "Hit 45 targets with Water Gun."};
    int n=a->practice.row;
    scene_story(g,a,frame);
    fb=CachedAddr(frame->buffer);
    round_rect(13,13,184,19,DEEP);
    fill(20,17,3,11,GILT);
    ui_left(29,17,"Island Games",DEEP,PAGE,true);
    fill(117,18,1,9,LAGOON);
    ui_center(157,18,"Practice only",DEEP,MINT,false);
    int mid=n==GAME_SHOOT?203:160;
    int span=n==GAME_SHOOT?102:124;
    round_rect(mid-span,166,span*2,39,DEEP);
    ui_center(mid,171,title[n],DEEP,GILT,true);
    ui_center(mid,188,hint[n],DEEP,PAGE,false);
    // Small chevrons keep the navigation independent of the font encoding.
    for(int side=-1;side<=1;side+=2)for(int i=-4;i<=4;i++) {
        int x=mid+side*(span-16-abs(i));
        fill(x-1,177+i,3,1,GILT);
    }
    round_rect(mid-80,208,160,18,DEEP);
    ui_button(mid-65,211,'A',DEEP,PAGE);
    ui_left(mid-54,213,"Play",DEEP,PAGE,false);
    ui_button(mid+34,211,'B',DEEP,PAGE);
    ui_left(mid+45,213,"Back",DEEP,PAGE,false);
    for(int i=0;i<ISLAND_GAMES;i++)round_rect(mid-13+10*i,214,6,6,i==n?GILT:LAGOON);
}
void hud_practice(Adventure *a,Game *g,surface_t *frame) {
    const Practice *p=&a->practice;
    fb=CachedAddr(frame->buffer);chart=NULL;
    switch(p->screen) {
        case TEST_LOBBY:case TEST_RESULTS:practice_lobby_view(a,g,frame);break;
        case TEST_TEAM:practice_team_view(a);break;
        case TEST_MEMBER:practice_member_view(a,frame);break;
        case TEST_LIST:practice_list_view(a);break;
        case TEST_MODELS:gallery_view(p,g,frame);break;
        case TEST_MUSIC:practice_music_view(p,g);break;
        case TEST_GAMES:island_games_view(a,g,frame);break;
        case TEST_FILM: {
            Duel *d=&a->duel;
            scene_duel(g,d,frame);
            fb=CachedAddr(frame->buffer);
            const BdMove *mv=bd_move(p->demo_move);
            char name[55];
            snprintf(name,sizeof(name),"%03d    %s%s",mv->id,mv->name,d->fx.charge?"    Charge":"");
            int w=text_width(name,true)+22;
            round_rect(10,11,w,20,MARINE);
            ui_left(21,16,name,MARINE,PAGE,true);
            round_rect(10,211,300,17,MARINE);
            ui_center(160,215,"L/R  Move    Z  User    C>  Target    C^  Flip    A  Play    B  Back",MARINE,PAGE,false);
            break;
        }
    }
    data_cache_writeback_invalidate_all();
    fb=frame->buffer;
}
