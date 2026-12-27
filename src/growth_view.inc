static void registered_catch(const Adventure *a,const PartyMon *raw) {
    const Progression *p=&a->growth;
    unsigned id=p->source,family=bd_base_species(id);
    const BdSpecies *sp=bd_species(id);
    char label[FORM_LABEL_SIZE],detail[48];
    unsigned mark=bd_dex_mark(family);
    DexCount n=dex_counts(&a->book,DEX_GROUP_NUMBERED+mark);
    snprintf(detail,sizeof(detail),"Caught  %u / %u",n.caught,n.total);
    menu_bars(p->new_form?"New form registered":"New Pokédex entry",detail,a->female);
    fill(9,7,21,20,a->female?TANGERINE:VIOLET);
    if(!bag_icon(party_ball(raw),fb,8,5,1))dex_icon(a);
    ui_left(14,36,form_label(id,label),DEEP,PAGE,true);
    if(mark) {
        const char *title=mark==1?"Black Star":"White Star";
        dex_star(291-text_width(title,false),36,mark,GILT,DEEP);
        ui_right(306,37,title,DEEP,GILT,false);
    } else {
        snprintf(detail,sizeof(detail),"No. %03u",bd_dex_number(family));
        ui_right(306,37,detail,DEEP,GILT,false);
    }
    fill(0,163,149,50,SEA);
    show_types(75-type_width(sp)/2,170,sp);
    snprintf(detail,sizeof(detail),"%sLv. %d",party_shiny(raw)?"Shiny    ":"",raw->bytes[PM_LEVEL]);
    ui_center(75,192,detail,SEA,party_shiny(raw)?GILT:MINT,false);
    fill(149,53,171,160,SKY_INK);
    dex_profile(id,p->imperial);
    menu_footer(a->female,"C-Up Cry     Z Units     C Rotate","Next",false);
}

void hud_growth(const Adventure *a,surface_t *frame) {
    const Progression *p=&a->growth;
    fb=frame->buffer;
    chart=NULL;
    const PartyMon *m=progression_member(a);
    if(p->screen==GROW_ENTRY) {registered_catch(a,m);return;}
    char nick[PARTY_NAME_SIZE],text[78],second[58]="";
    party_name(m,nick);
    const char *yesno[]={"Yes","No"};
    bool choices=false;
    switch(p->screen) {
    case GROW_LOOK:
        snprintf(text,sizeof(text),"What? %s is evolving!",nick);
        break;
    case GROW_CHANGE: {
        float t=p->elapsed;
        wash(frame,247,255,255,255*smooth_unit((t-2.45f)/.47f)*(1-smooth_unit((t-3.04f)/.37f)));
        if(!p->context.item && t<2.55f) {
            round_rect(222,202,81,18,DEEP);
            ui_center(263,205,"B   Stop",DEEP,PAGE,false);
        }
        return;
    }
    case GROW_RESULT:
        snprintf(text,sizeof(text),"Congratulations! Your %s",bd_species(p->source)->name);
        snprintf(second,sizeof(second),"evolved into %s!",bd_species(p->target)->name);
        break;
    case GROW_STOPPED:snprintf(text,sizeof(text),"%s stopped evolving.",nick);break;
    case GROW_LEVEL:snprintf(text,sizeof(text),"%s grew to Lv. %d!",nick,m->bytes[PM_LEVEL]);break;
    case GROW_OFFER:
        snprintf(text,sizeof(text),"%s wants to learn %s.",nick,bd_move(p->moves[p->next])->name);
        strcpy(second,"Forget an old move?");
        choices=true;
        break;
    case GROW_FORGET: {
        const char *labels[4];
        BattleMon mon;
        party_read(m,&mon);
        for(int k=0;k<4;k++)labels[k]=bd_move(mon.move[k])->name;
        command_list(171,85,129,labels,4,p->choice);
        const char *desc=info_move(mon.move[p->choice]);
        snprintf(text,sizeof(text),"Forget %s?",labels[p->choice]);
        snprintf(second,sizeof(second),"%s",bd_hm_move(mon.move[p->choice])?
            "An HM move can't be forgotten here.":desc?desc:"");
        break;
    }
    case GROW_LEARNED:
        snprintf(text,sizeof(text),"%s learned %s!",nick,bd_move(p->moves[p->next])->name);
        break;
    case GROW_SKIP:
        snprintf(text,sizeof(text),"Give up on learning %s?",bd_move(p->moves[p->next])->name);
        choices=true;
        break;
    case GROW_HATCH:strcpy(text,"Huh?");break;
    case GROW_EMERGE:
        wash(frame,255,255,242,240*smooth_unit((p->elapsed-1.2f)/.32f)*
             (1-smooth_unit((p->elapsed-1.6f)/.50f)));
        return;
    case GROW_HATCHED:snprintf(text,sizeof(text),"%s came out of its Egg!",nick);break;
    case GROW_NAME:
        snprintf(text,sizeof(text),"Give a nickname to %s?",nick);
        choices=true;
        break;
    case GROW_TYPING: {
        Story entry={.naming=true,.choice=p->choice};
        memcpy(entry.name,p->name,sizeof(p->name));
        story_keyboard(&entry);
        return;
    }
    case GROW_BOXED:
        snprintf(text,sizeof(text),"%s was sent to the PC.",nick);
        break;
    default:return;
    }
    if(choices)command_list(216,132,83,yesno,2,p->choice);
    announce(text,second);
}
