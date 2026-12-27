// The ward faces directly onto Route 68. Save the source map flags
// independently of which surrounding coast is resident in memory.
static void mandarin_meet(Story *s,Game *g) {
    north_place(g,1,14,8,UP);
    north_pause(s,g,N_WATCH,.72f);
}
static bool north_field_pass(Adventure *a,Game *g,float old_x,float old_z) {
    if(g->area!=MANDARIN || g->sailing || on_excursion(g) || (g->x==old_x && g->z==old_z))return false;
    const ShoreArea *map=&shores[MANDARIN];
    int x=((int)g->x-map->x)/SPAN,z=((int)g->z-map->z)/SPAN;
    unsigned e=a->north.events;
    int id=0;
    if(!(e&N_MET) && x==15 && (z==10 || z==11))id=1;
    else if((e&(N_VACATED|N_CROSS))==N_VACATED && x==25 && z==20)id=4;
    else if((e&(N_CROSS|N_GRANNY))==N_CROSS && x==8 && z==24) {
        for(int i=0;i<spot_count;i++)if(spots[i].type==TREE && spots[i].x==map->x+17 &&
            spots[i].z==map->z+49 && collected(g,i))id=3;
    }
    if(!id)return false;
    int i=shore_find(MANDARIN,LOCAL,id);
    if(i<0)return false;
    if(g->mount.kind==RIDE_BOARD)g->mount=(Mount){0};
    g->hidden&=~(UINT64_C(1)<<i);
    coast_face(g,i);
    Story *s=&a->story;
    s->object=id;s->interact_area=MANDARIN;s->focus=0;s->options=0;
    if(id==1)mandarin_meet(s,g);
    else if(id==4) {
        g->cue=MUSIC_NONE;g->sfx=SFX_EXIT_BUILDING;
        north_place(g,4,25,19,DOWN);
        g->dir=g->facing=UP;
        north_pause(s,g,N_SHOVE,.38f);
    } else {
        north_place(g,3,9,25,UP);
        north_pause(s,g,N_THANKS,.38f);
    }
    return true;
}
static void mandarin_end(Adventure *a,Game *g) {
    g->subject=g->guest=0;
    g->npc_stride=g->speed=g->stride=0;
    g->cue=0;g->dialog=-1;
    island_flags(a,g);
}
static bool mandarin_talk(Adventure *a,Game *g,int area,int room,int obj,bool bg) {
    Story *s=&a->story;
    NorthStory *n=&a->north;
    bool saved=n->events&N_VACATED;
    IslandLine line=ISLE_NONE;
    if(room==ROOM_OUTSIDE) {
        if(area==ROUTE53 && !bg && obj>0 && obj<=3) {
            tell(a,ISLE_Route53JennyText,N_JENNY);
            return true;
        }
        if(area==ROUTE68_SOUTH && bg && obj==1)line=ISLE_Route68SouthSignText;
        if(area==MILLSWEET) {
            if(bg && obj>=1 && obj<=3)line=ISLE_MillsweetCampSignText+obj-1;
            if(!bg && (obj==1 || obj==3))line=ISLE_MillsweetCampFisherText+obj-1;
            if(!bg && obj==2) {
                ask(a,n->jobs&N_NORMAL_FISHING?ISLE_MillsweetEnablePondText:ISLE_MillsweetDisablePondText,N_POND_TOGGLE);
                return true;
            }
        }
        if(area==MANDARIN && bg && obj>=1 && obj<=4)line=ISLE_MandarinNorthSignText+obj-1;
        if(area==MANDARIN && !bg)switch(obj) {
        case 1:mandarin_meet(s,g);return true;
        case 2:line=saved?ISLE_MandarinNorthCooltrainerText2:ISLE_MandarinNorthCooltrainerText1;break;
        case 3:line=ISLE_MandarinNorthZoruaText;break;
        case 5:line=saved?ISLE_MandarinNorthTeacherMText2:ISLE_MandarinNorthTeacherMText1;break;
        case 6:line=!(n->events&N_MET)?ISLE_MandarinNorthPokefanFText1:
                    saved?ISLE_MandarinNorthPokefanFText2:ISLE_MandarinNorthPokefanFText3;break;
        case 7:case 8:case 9:case 10: {
            static const uint16_t species[]={BD_GROWLITHE,BD_VOLTORB,BD_POLIWAG,BD_GRIMER};
            line=ISLE_MandarinNorthGrowlitheText+obj-7;
            g->cry=species[obj-7];break;
        }
        }
    } else if(!bg)switch(room) {
    case ROOM_MANDARIN_HOUSE:
        if(obj==1)line=(n->events&N_ZORUA)?ISLE_MandarinNorthHouseRockerText3:
                north_granny_helped(a)?ISLE_MandarinNorthHouseRockerText2:ISLE_MandarinNorthHouseRockerText1;
        break;
    case ROOM_MANDARIN_CENTER:
        if(obj==2)line=ISLE_MandarinNorthPokecenter1FPCGuyText;
        if(obj==3)line=ISLE_MandarinNorthPCBugCatcherFText;
        break;
    case ROOM_MANDARIN_MART:
        if(obj==3)line=ISLE_MandarinNorthMartCooltrainerMText;
        break;
    case ROOM_CUT_MASTER_HOUSE:
        if(obj==1) {
            if((n->jobs&N_CUT) || bag_quantity(&a->bag,BAG_HM_CUT))line=ISLE_MandarinNorthCutMasterText2;
            else if(!saved)line=ISLE_MandarinNorthCutMasterText1;
            else {tell(a,ISLE_MandarinNorthCutMasterText3,N_CUT_GIFT);return true;}
        } else if(obj==2) {g->cry=BD_FARFETCH_D;line=ISLE_MandarinNorthFarfetchdText;}
        else if(obj==3)line=ISLE_CutMasterHouseCrossText;
        break;
    case ROOM_ABANDONED_HOUSE:
        if(obj==1 && (radio_layout(a)&RADIO_ZORUA)) {
            s->offer=NORTH_ZORUA;
            g->cue=MUSIC_NONE;g->cry=BD_ZORUA;
            tell(a,ISLE_AbandonedHouseZoruaText,N_FIGHT);
            return true;
        }
        break;
    }
    if(!line)return false;
    tell(a,line,END_ISLE);
    return true;
}
static void mandarin_answer(Adventure *a,Game *g,int action,int choice) {
    Story *s=&a->story;
    NorthStory *n=&a->north;
    switch(action) {
    case N_FAITH:
        if(choice) {say(a,LINE_FAITH);break;}
        n->gear|=NORTH_FAITH;
        g->sfx=SFX_REGISTER_PHONE_NUMBER;
        tell(a,ISLE_FaithRegisteredNumberText,N_FAITH_TIME);
        break;
    case N_FAITH_TIME:say(a,LINE_FAITH);break;
    case N_JENNY:
        north_place(g,4,32,11,LEFT);
        north_pause(s,g,N_JENNY_END,25.f/60.f);
        break;
    case N_JENNY_END:
        g->guest_dir=UP;g->subject=0;
        break;
    case N_WATCH:
        g->facing=g->dir=UP;
        north_pause(s,g,N_NERVOUS,1.82f);break;
    case N_NERVOUS:
        tell(a,ISLE_MandarinNorthLookerText1,N_NOTICE);break;
    case N_NOTICE:
        g->guest_dir=DOWN;g->cue=MUSIC_LOOKER;
        tell(a,ISLE_MandarinNorthLookerText2,N_EXPLAIN);break;
    case N_EXPLAIN:north_pause(s,g,N_FOLLOW,.83f);break;
    case N_FOLLOW:
        g->dir=g->facing=LEFT;g->guest_dir=RIGHT;
        tell(a,ISLE_MandarinNorthLookerText3,N_DOOR);break;
    case N_DOOR:north_pause(s,g,N_GONE,.83f);break;
    case N_GONE:
        g->sfx=SFX_ENTER_DOOR;n->events|=N_MET;
        mandarin_end(a,g);break;
    case N_SHOVE:
        g->sfx=SFX_TACKLE;g->cue=MUSIC_CROSS_ENCOUNTER;
        north_pause(s,g,N_SHOVED,.64f);break;
    case N_SHOVED:
        g->facing=g->dir=LEFT;
        tell(a,ISLE_MandarinNorthCrossText,N_RUN);break;
    case N_RUN:north_pause(s,g,N_RUN_DONE,1.65f);break;
    case N_RUN_DONE:n->events|=N_CROSS;mandarin_end(a,g);break;
    case N_THANKS:
        g->guest_dir=LEFT;g->dir=g->facing=RIGHT;
        tell(a,ISLE_MandarinNorthZoruaHelpedText,N_HELP);break;
    case N_HELP:north_pause(s,g,N_HOME,.63f);break;
    case N_HOME:g->dir=g->facing=UP;north_pause(s,g,N_HOME_DONE,2.07f);break;
    case N_HOME_DONE:
        g->sfx=SFX_ENTER_DOOR;n->events|=N_GRANNY;
        mandarin_end(a,g);break;
    case N_SCOPE:
        if(!choice && bag_quantity(&a->bag,BAG_EXCEL_SCOPE)) {
            n->events|=N_EXPOSED;g->sfx=SFX_BOOT_PC;island_cast(a,g);
        }
        break;
    case N_CUT_GIFT:
        if(!bag_add(&a->bag,BAG_HM_CUT,1)) {
            caption(a,NULL,"There's no room in that pocket.",END_ISLE,false);
            break;
        }
        n->jobs|=N_CUT;
        gift_text(a,g,BAG_HM_CUT,N_CUT_DONE);g->sfx=SFX_GET_TM;
        break;
    case N_CUT_DONE:tell(a,ISLE_MandarinNorthCutMasterText2,END_ISLE);break;
    }
}
