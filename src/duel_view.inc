// Shared 320x240 battle HUD and party indicators.
#define MARINE RGB(0x132130)
#define RED_HEART RGB(0xd82952)
static void small_ball(int x,int y,bool healthy) {
    for(int i=-3;i<=3;i++) {
        int w=abs(i)==3?1:abs(i)==2?2:3;
        fill(x-w,y+i,w*2+1,1,MARINE);
        if(i && w>1)fill(x-w+1,y+i,w*2-1,1,i<0?(healthy?CORAL:RGB(0x65798d)):PAGE);
    }
    fill(x,y,1,1,PAGE);
}
static void sex_icon(int x,int y,bool female) {
    uint16_t color=female?RGB(0xd8324a):RGB(0x2478c8);
    if(female) {
        fill(x+3,y+4,1,6,color);fill(x+1,y+7,5,1,color);
    } else {
        fill(x+5,y,4,1,color);fill(x+8,y,1,4,color);
        fill(x+6,y+1,2,2,color);fill(x+5,y+2,2,2,color);
        y+=3;
    }
    fill(x+1,y,4,1,color);fill(x,y+1,1,4,color);
    fill(x+5,y+1,1,4,color);fill(x+1,y+5,4,1,color);
    fill(x+1,y+1,1,1,color);fill(x+4,y+1,1,1,color);
    fill(x+1,y+4,1,1,color);fill(x+4,y+4,1,1,color);
}
#include "command_art.inc"
static void practice_glove(int x,int y) {
    const uint16_t *pen=practice_emblem;
    for(int j=0;j<ACTION_H;j++) {
        uint16_t *out=fb+(y+j)*320+x;
        for(int k=0;k<ACTION_W/2;k++) {
            unsigned pair=practice_pixels[j][k];
            if(pair>>4)out[2*k]=pen[pair>>4];
            if(pair&15)out[2*k+1]=pen[pair&15];
        }
    }
}
#include "duel_tiles.inc"
static void command_info(const Duel *d,bool struggle) {
    if(!d->details)return;
    const Battle *b=&d->battle;
    const BattleMon *m=&b->mon[b->chooser];
    const BdMove *mv=d->choosing?bd_move(struggle?BD_STRUGGLE:m->move[d->move]):NULL;
    int y=b->doubles?58:12;
    const char *name=mv?mv->name:bd_ability_name(m->ability);
    const char *description=mv?info_move(mv->id):info_ability(m->ability);
    round_rect(10,y,144,b->doubles?104:113,MARINE);
    ui_left(18,y+6,name,MARINE,GILT,text_width(name,true)<126);
    char line[50];
    if(mv) {
        int type=battle_move_type(b,b->chooser,mv->id);
        type_badge(18,y+18,type<0?mv->type:type);
        ui_left(94,y+21,move_class(mv),MARINE,MINT,false);
        move_values(mv,line,sizeof(line));
        ui_left(18,y+36,line,MARINE,PALE,false);
    } else {
        ui_left(18,y+22,"Ability",MARINE,MINT,false);
        ui_left(18,y+36,m->item?bag_display_name(m->item):"No held item",MARINE,PALE,false);
    }
    if(description)ui_paragraph(18,y+52,129,4,description,MARINE,PAGE,false);
    // Read the real timers, which may be extended by items or indefinite.
    static const char *const skies[]={"","Rain","Harsh sunlight","Sandstorm","Hail","Snow","Fog"};
    static const char *const floors[]={"","Electric Terrain","Grassy Terrain","Misty Terrain","Psychic Terrain"};
    const char *what[]={skies[b->weather],floors[b->terrain],b->trick_room?"Trick Room":""};
    int turns[]={b->weather_turns,b->terrain_turns,b->trick_room};
    int ty=64;
    for(int i=0;i<3;i++)if(*what[i]) {
        round_rect(170,ty,140,16,MARINE);
        ui_left(177,ty+3,what[i],MARINE,PAGE,false);
        if(turns[i] && turns[i]<255) {
            snprintf(line,sizeof(line),"%d",turns[i]);
            ui_right(302,ty+2,line,MARINE,MINT,true);
        }
        ty+=18;
    }
}
static void duel_commands(const Duel *d) {
    const Battle *b=&d->battle;
    bool learn=b->phase==BATTLE_LEARN_REQUIRED;
    if(b->safari.active) {
        char count[15];
        snprintf(count,sizeof(count),"Ball  x%d",b->safari.balls);
        const char *const label[]={count,"Bait","Rock","Run"};
        static const uint8_t icon[]={1,4,5,3};
        for(int i=0;i<CMD_COUNT;i++)command_bar(137+i*23,i==d->command,label[i],icon[i]);
        return;
    }
    bool struggle=!learn && d->choosing && battle_must_struggle(b);
    if(!learn)command_info(d,struggle);
    if(!d->choosing && !learn) {
        if(!d->details)command_keys(d,b->boss_weakened?183:137);
        const char *const label[]={"Battle","Pok\x7fmon","Bag",d->practice && b->trainer?"Quit":"Run"};
        for(int i=b->boss_weakened?2:0;i<4;i++) {
            int icon=i==3 && d->practice && b->trainer?6:i;
            command_bar(137+i*23,i==d->command,label[i],icon);
        }
        return;
    }
    if(struggle) {
        if(!d->details)command_keys(d,MOVE_BOTTOM);
        technique_bar(d,-1,MOVE_BOTTOM,true,bd_move(BD_STRUGGLE),"--");
        return;
    }
    BattleMon m=b->mon[b->chooser];
    if(learn)party_read(party_peek(b->party,b->recipient),&m);
    int count=0;
    while(count<4 && m.move[count])count++;
    if(!learn && !d->details)command_keys(d,MOVE_BOTTOM-(count-1)*MOVE_STEP);
    for(int i=0;i<count;i++) {
        const BdMove *mv=bd_move(m.move[i]);
        if(!mv)continue;
        char value[20];
        const PartyMon *origin=learn?party_peek(b->party,b->recipient):duel_member(d,b->chooser);
        int maxpp=origin?party_pp_max(origin,i):mv->pp;
        if(!maxpp || (!learn && b->effect[b->chooser].transformed))maxpp=mv->pp;
        if(learn && bd_hm_move(m.move[i]))strcpy(value,"HM");
        else snprintf(value,sizeof(value),"%d/%d",m.pp[i],maxpp);
        technique_bar(d,i,MOVE_BOTTOM-(count-1-i)*MOVE_STEP,i==d->move,mv,value);
    }
}
static void announce(const char *one,const char *two) {
    int width=text_width(one,true)+30,n=text_width(two,true)+30;
    if(n>width)width=n;
    if(width<170)width=170;
    if(width>296)width=296;
    round_rect(12,189,width,39,DEEP);
    round_rect(12,187,width,39,PAGE);
    dialogue_trim(12,187,width,39);
    ui_left(26,*two?192:200,one,PAGE,TYPE,text_width(one,true)<=265);
    if(*two)ui_left(26,209,two,PAGE,TYPE,text_width(two,true)<=265);
}
// Keep the two existing EXP meters visible in doubles. Long nicknames
// and boosted awards get the full line above the plates.
static void battle_page(const Duel *d,bool meter) {
    const Battle *b=&d->battle;
    bool confirm=duel_page(d);
    bool portrait=d->trainer && (d->ending || b->event.kind==BE_APPEARED);
    int x=12,y=portrait?181:187,w=296,pad=14,h=portrait?44:39;
    int reserve=confirm?25:8;
    if(meter) {
        for(int i=0;i<(b->doubles?4:2);i+=2)if(d->visible[i])status_panel(d,i);
        int width=b->doubles?137:158;
        if(text_width(d->line[0],false)<=width-8-reserve &&
           text_width(d->line[1],false)<=width-8-reserve) {
            pad=8;
            x=311-width;w=width;
            if(b->doubles)y=168;
        } else y=b->doubles?118:139;
    }
    const Story *reply=d->ending==DUEL_REPLY?d->reply:NULL;
    const char *first=reply?reply->page[0]:d->line[0];
    const char *second=reply?reply->page[1]:d->line[1];
    bool body=text_width(first,true)<=w-pad-reserve &&
              text_width(second,true)<=w-pad-reserve;
    round_rect(x,y+2,w,h,DEEP);
    round_rect(x,y,w,h,PAGE);
    dialogue_trim(x,y,w,h);
    int top=y+h/2-(body?14:12);
    if(reply) {
        const char *name=reply->speaker[0]?reply->speaker:d->trainer->name;
        int length=text_width(name,false),width=length<40?66:length+26;
        fill(x,y-13,width,15,frames[text_frame].dark);
        ui_left(x+(width-length)/2,y-10,name,frames[text_frame].dark,PAGE,false);
    }
    ui_left(x+pad,top+(*second?0:8),first,PAGE,TYPE,body);
    if(*second)ui_left(x+pad,top+16,second,PAGE,TYPE,body);
    if(duel_prompt(d))
        ui_button(x+w-15,y+h/2+((int)(d->clock*3)&1),'A',PAGE,MARINE);
}

static void dialogue_panel(const char *speaker,const char *line,const char *extra);
static void duel_paint(const Duel *d) {
    memset(marks,0,sizeof(marks));
    chart=NULL;
    const Battle *b=&d->battle;
    if(d->ending) {
        if(duel_page(d))battle_page(d,false);
        return;
    }
    if(b->phase==BATTLE_LEARN_REQUIRED) {
        if(d->declining) {
            announce("Give up on the new move?","A  Yes       B  Back");
        } else {
            duel_commands(d);
            round_rect(8,154,144,72,PAGE);
            int y=ui_paragraph(16,162,128,2,d->line[0],PAGE,TYPE,false);
            ui_paragraph(16,y,128,2,d->line[1],PAGE,TYPE,false);
            if(!battle_can_choose(b,BATTLE_LEARN,d->move))
                ui_left(16,211,"Can't forget an HM",PAGE,TYPE,false);
            else ui_left(16,211,"B   Keep old moves",PAGE,TYPE,false);
        }
        return;
    }
    if(d->ordering) {
        const Story *s=d->last_mon;
        if(s && b->event.kind==BE_SEND)
            dialogue_panel(s->speaker,s->page[0],s->page[1][0]?s->page[1]:NULL);
        else announce(d->line[0],d->line[1]);
        return;
    }
    bool waiting=b->phase==BATTLE_CHOICE;
    bool sending=b->phase==BATTLE_EVENT && b->event.kind==BE_SEND;
    bool portrait=sending && d->elapsed<d->duration-.20f;
    if(d->forfeit) {announce("Leave this practice battle?","A   Yes       B   Keep battling");return;}
    bool mega=!waiting && b->event.kind==BE_MEGA;
    if(mega && d->elapsed<MEGA_HOLD)return;
    bool crossing=!waiting && b->event.kind==BE_USED && d->fx.data &&
        (move_fx_path(d->fx.move)==PATH_TOSS || move_fx_path(d->fx.move)==PATH_FLY);
    if(!d->demo && !portrait && !mega && !crossing && (waiting || b->event.kind!=BE_APPEARED)) {
        for(int i=1;i<(b->doubles?4:2);i+=2)if(d->visible[i])status_panel(d,i);
    }
    if(sending && d->elapsed>=(d->incoming?DUEL_TEAM_THROW+.1f:duel_full_draw(d)?DUEL_SWAP_THROW:.99f))return;
    if(b->phase==BATTLE_SWITCH_REQUIRED || b->phase==BATTLE_SHIFT_OFFER) {
        bool shift=b->phase==BATTLE_SHIFT_OFFER;
        int top=shift?167:183;
        round_rect(12,top+2,190,227-top,DEEP);
        round_rect(12,top,190,227-top,PAGE);
        if(shift && d->trainer) {
            const char *name=d->trainer->name;
            int width=text_width(name,false)+26;
            fill(12,top-13,width,15,TAB);
            ui_left(25,top-10,name,TAB,PAGE,false);
        }
        ui_left(25,top+6,d->line[0],PAGE,TYPE,text_width(d->line[0],true)<=165);
        if(shift)ui_left(25,189,d->line[1],PAGE,TYPE,true);
        ui_button(31,209,'A',PAGE,MARINE);
        ui_left(43,211,"Choose",PAGE,TYPE,false);
        ui_button(121,209,'B',PAGE,MARINE);
        ui_left(133,211,shift?"Stay":"Run",PAGE,TYPE,false);
        command_bar(183,!d->move,"Switch",CMD_TEAM);
        command_bar(206,d->move,shift?"Stay":"Run",shift?CMD_FIGHT:CMD_RUN);
        return;
    }
    if(waiting) {
        for(int i=0;i<(b->doubles?4:2);i+=2)if(d->visible[i])status_panel(d,i);
        if(d->aiming) {
            int s=d->target;
            FxPoint pos=d->anchor[s];
            int x=pos.x,y=pos.y-47;
            if(y<54)y=54;
            if(y>169)y=169;
            if(x<19)x=19;
            if(x>300)x=300;
            for(int j=0;j<10;j++) {
                int n=9-j;
                fill(x-n-1,y+j,2*n+3,1,MARINE);
                if(j<9)fill(x-n,y+j,2*n+1,1,GILT);
            }
            const BdMove *mv=bd_move(battle_must_struggle(b)?BD_STRUGGLE:b->mon[b->chooser].move[d->move]);
            char text[59];
            snprintf(text,sizeof(text),"Choose target    %s",mv?mv->name:"Struggle");
            int w=text_width(text,false)+20;
            round_rect(160-w/2,214,w,16,MARINE);
            ui_center(160,217,text,MARINE,PAGE,false);
        } else duel_commands(d);
    } else if(duel_page(d)) {
        if(b->event.kind==BE_APPEARED && d->elapsed<1.05f)return;
        battle_page(d,b->event.kind==BE_XP || (b->event.kind==BE_LEVEL &&
                    (b->index[0]==b->recipient || (b->doubles && b->index[2]==b->recipient))));
    } else if(!d->demo && b->event.kind==BE_DAMAGE) {
        for(int i=0;i<(b->doubles?4:2);i+=2)if(d->visible[i])status_panel(d,i);
    } else if(*d->line[0] && (b->event.kind!=BE_APPEARED ||
              d->elapsed>(duel_wild_intro(d)?1.04f:.61f))) {
        if(d->sent && d->visible[0] && !d->demo && !b->doubles &&
           (b->event.kind==BE_HEAL || b->event.kind==BE_RESIDUAL) && !b->event.side)
            battle_page(d,true);
        else announce(d->line[0],d->line[1]);
    }
}

// Commands and attack announcements can linger across dozens of frames.
// Cache their transparent panels in the unused terrain window. Keep live
// HP numbers, tile effects and target arrows dynamic. The RDP's copy mode
// tests the one-bit alpha and draws the same 5551 texels in groups of four.
static void copy_region(uint16_t *pixels,int x,int y,int w,int h) {
    surface_t image=surface_make(pixels+y*320+x,FMT_RGBA16,w,h,640);
    rdpq_tex_blit(&image,x,y,NULL);
}
static bool fixed_announcement(const Duel *d) {
    if(d->battle.phase!=BATTLE_EVENT || d->battle.event.kind!=BE_USED)return false;
    if(d->ordering)return true;
    for(int i=1;i<(d->battle.doubles?4:2);i+=2)
        if(d->old_hp[i]!=d->battle.mon[i].hp && d->elapsed<d->start[i]+.43f)return false;
    return true;
}
static bool cached_panels(const Duel *d,surface_t *frame) {
    static unsigned serial,key;
    static float clock;
    static bool ready;
    const Battle *b=&d->battle;
    bool message=fixed_announcement(d);
    if((b->phase!=BATTLE_CHOICE && !message) || d->aiming || d->forfeit || d->demo || d->showcase) {
        ready=false;
        return false;
    }
    bool valid;
    uint16_t *pixels=scene_command_pixels(&valid);
    unsigned state=d->command | (d->move<<3) | (d->choosing<<6) | (d->details<<7) |
        (d->mega<<8) | (b->chooser<<9) | (b->doubles<<11) | (b->safari.balls<<12);
    if(message)state=0x80000000u|(unsigned)d->ordering;
    for(int i=0;i<(b->doubles?4:2);i++)if(b->mon[i].status && d->visible[i]) {
        state|=((unsigned)(d->clock*.75f)&1u)<<26;
        break;
    }
    unsigned top=d->details?160:64;
    if(!ready || !valid || serial!=d->serial || key!=state || d->clock<clock) {
        ready=true;serial=d->serial;key=state;
        fb=pixels;
        memset(pixels,0,top*640);
        if(message)memset(pixels+184*320,0,48*640);
        else memset(pixels+96*320,0,136*640);
        plate_count=0;
        show_prompt=false;
        caching_hud=true;
        duel_paint(d);
        caching_hud=false;
        data_cache_writeback_invalidate_all();
    }
    else if((marks[0].scale || marks[1].scale) &&
            ((unsigned)(clock*15.f)&31u)!=badge_phase(d)) {
        // Keep command panels cached. Patch only the occupied glyph rows
        // before the RDP copies them to the next framebuffer.
        fb=pixels;
        for(int i=0;i<2;i++)if(marks[i].scale)paint_badge(marks[i],badge_phase(d),true);
    }
    clock=d->clock;
    rdpq_attach(frame,NULL);
    glass_backing(d);
    rdpq_set_mode_copy(true);
    if(!message || !d->ordering)copy_region(pixels,0,0,320,64);
    if(message) {
        copy_region(pixels,0,184,320,48);
    } else {
        if(top>64)copy_region(pixels,0,64,160,top-64);
        if(d->details && (b->weather || b->terrain || b->trick_room))
            copy_region(pixels,160,64,160,52);
        if(show_prompt)copy_region(pixels,116,116,d->choosing?56:80,44);
        // Include the top pixel of the active doubles card (y=163).
        copy_region(pixels,0,160,208,72);
        if(d->choosing)copy_region(pixels,172,96,140,136);
        else copy_region(pixels,208,116,104,116);
    }
    rdpq_detach_wait();
    fb=frame->buffer;
    return true;
}

// Keep small CPU glyph and shape writes on cached scanlines. The RDP
// owns the surface again as soon as the pending lines are flushed.
static void cinema_bars(surface_t *frame,float amount) {
    int n=(int)(14*amount+.5f);
    if(n<1)return;
    rdpq_attach(frame,NULL);
    rdpq_set_mode_fill(RGBA32(0,0,0,255));
    rdpq_fill_rectangle(0,0,320,n);
    rdpq_fill_rectangle(0,240-n,320,240);
    rdpq_detach_wait();
}
void hud_duel(const Duel *d,surface_t *frame) {
    if(d->look.held)return;
    if(cached_panels(d,frame))return;
    fb=CachedAddr(frame->buffer);
    duel_paint(d);
    data_cache_writeback_invalidate_all();
    fb=frame->buffer;
    if(d->ending==DUEL_FADE) {
        float q=1.f-(d->duration-d->elapsed)/DUEL_FADE_TIME;
        wash(frame,0,0,0,(int)(255*smooth_unit(q)));
    } else if(d->trainer && d->battle.phase==BATTLE_EVENT && d->battle.event.kind==BE_APPEARED) {
        int c=duel_card(d->trainer)==DUEL_VS?255:0;
        wash(frame,c,c,c,(int)(255*(1-smooth_unit(d->elapsed/.24f))));
    } else if(d->battle.phase==BATTLE_EVENT && d->battle.event.kind==BE_MEGA) {
        float t=d->elapsed;
        float link=smooth_unit((t-.66f)/.15f)*(1-smooth_unit((t-.96f)/.23f));
        float breakage=smooth_unit((t-1.80f)/.12f)*(1-smooth_unit((t-1.96f)/.095f));
        float glow=smooth_unit((t-2.24f)/.13f)*(1-smooth_unit((t-2.38f)/.31f));
        int cover=(int)(255*link+123*breakage+97*glow);
        int c=d->battle.event.amount==BD_MARSHADOW_ZENITH?0:255;
        wash(frame,c,c,c,cover);
    }
    if(d->trainer) {
        if(d->ending && d->battle.result==BATTLE_WON)cinema_bars(frame,1);
        else if(d->battle.phase==BATTLE_EVENT && d->battle.event.kind==BE_APPEARED)cinema_bars(frame,1);
        else if(!d->sent && d->incoming && d->battle.event.side==1)
            cinema_bars(frame,1-smooth_unit(d->elapsed/.44f));
    }
}
