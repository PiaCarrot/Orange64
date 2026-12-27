// Opaque menu screens. All positions and the 1:1 item art are native 320x240.
#define SEA RGB(0x2b3e59)
#define DEEP RGB(0x1b2a44)
#define SKY_INK RGB(0x344865)
#define PALE RGB(0xc1d5ef)
#define GILT RGB(0xffd42c)
#define MINT RGB(0x64f4ce)
#define VIOLET RGB(0x76299e)
#define TANGERINE RGB(0xd4511c)
static int ui_left(int x,int y,const char *text,uint16_t base,uint16_t ink,bool large) {
    return ink_text(x,y,text,base,large,ink);
}
static void ui_center(int center,int y,const char *text,uint16_t base,uint16_t ink,bool large) {
    ui_left(center-text_width(text,large)/2,y,text,base,ink,large);
}
static void ui_right(int x,int y,const char *s,uint16_t base,uint16_t ink,bool large) {
    ui_left(x-text_width(s,large),y,s,base,ink,large);
}
// Names from the 10-character party record all fit in the normal faces
// except unusual custom nicknames. Resample just those glyph masks by
// area so even ten wide letters stay inside one player's doubles card.
static void member_name(int x,int y,int width,const char *s,uint16_t bg,uint16_t ink) {
    int large=text_width(s,true);
    if(large<=width || text_width(s,false)<=width) {
        ui_left(x,y,s,bg,ink,large<=width);
        return;
    }
    int len=text_width(s,false);
    uint16_t pen[16];
    text_palette(pen,bg,ink);
    for(int j=0;j<12;j++) {
        unsigned sum=0;
        int at=0,u=0;
        for(const char *c=s;*c;c++) {
            char ch=*c;
            if((unsigned char)ch==0xc3 && (unsigned char)c[1]==0xa9) {ch=127;c++;}
            const Glyph *g=glyph(ch,false);
            const uint8_t *mask=(const uint8_t *)dialogue_font+g->offset;
            unsigned v=j-8-g->top;
            for(int k=0;k<g->advance;k++) {
                unsigned i=k-g->left;
                int a=v<g->h && i<g->w?coverage(mask,v*g->w+i):0;
                int take=width;
                if(at+take>=len) {
                    sum+=(len-at)*a;
                    unsigned code=(sum+len/2)/len;
                    if(code)fb[(y+j)*320+x+u]=pen[code];
                    u++;
                    take-=len-at;
                    sum=at=0;
                }
                sum+=take*a;
                at+=take;
            }
        }
    }
}
static void ui_button(int x,int y,char c,uint16_t bg,uint16_t color) {
    char mark[2]={c,0};
    round_rect(x-6,y,13,12,color);
    ui_center(x,y+2,mark,color,bg,false);
}
// Wrap at an actual glyph advance. Return the unconsumed portion. Each
// newline authored in the source starts a fresh paragraph.
static const char *text_wrap(const char *s,char *dest,int cap,int width,bool large) {
    int n=0,word=0,line=0;
    while (*s==' ')s++;
    while(s[n] && s[n]!='\n' && n<cap-1) {
        if (s[n]==' ')word=n;
        bool acute=(unsigned char)s[n]==0xc3 && (unsigned char)s[n+1]==0xa9;
        int size=acute?2:1;
        line+=glyph(acute?127:s[n],large)->advance;
        if(line>width || n+size>=cap) {
            if(word)n=word;
            break;
        }
        n+=size;
    }
    memcpy(dest,s,n);
    dest[n]=0;
    s+=n;
    while(*s==' ')s++;
    if(*s=='\n')s++;
    return s;
}
static int ui_paragraph(int x,int y,int w,int lines,const char *text,uint16_t bg,uint16_t ink,bool large) {
    char buf[72];
    int dy=large?16:14;
    for(int i=0;*text && i<lines;i++,y+=dy) {
        text=text_wrap(text,buf,sizeof(buf),w,large);
        ui_left(x,y,buf,bg,ink,large);
    }
    return y;
}
// The backpack marks the whole menu. Pocket symbols come from
// DrawPocketGFX and the separate Held Items tile in the original pack.
static void pack_symbol(int x,int y,uint16_t ink) {
    static const uint16_t icon[]={0x0f0,0x090,0x3fc,0x602,0x4f2,0xc03,0xfff,0xc03,0xcf3,0xcf3,0x402,0x7fe};
    for(int j=0;j<12;j++)for(int k=0;k<12;k++)if(icon[j]&(0x800>>k))fb[(y+j)*320+x+k]=ink;
}
static void menu_bars(const char *title,const char *detail,bool female) {
    uint16_t trim=female?TANGERINE:VIOLET;
    fill(0,0,320,29,trim);
    fill(0,0,320,4,GILT);
    fill(0,4,320,2,female?RGB(0xfe9234):RGB(0xb360ce));
    pack_symbol(14,11,PAGE);
    ui_left(33,12,title,trim,PAGE,true);
    ui_right(306,13,detail,trim,PAGE,false);
    fill(0,29,320,24,DEEP);
    fill(0,213,320,27,trim);
    fill(0,236,320,4,GILT);
}
static void menu_frame(const char *title,const char *detail,bool female) {
    menu_bars(title,detail,female);
    fill(0,53,320,160,SEA);
}
static void menu_footer(bool female,const char *hint,const char *action,bool back) {
    uint16_t trim=female?TANGERINE:VIOLET;
    int action_x=back?239:292;
    int from=action_x-text_width(action,false);
    if(hint && *hint)ui_left(14,220,hint,trim,PAGE,false);
    if(*action) {
        ui_button(from-12,218,'A',trim,PAGE);
        ui_left(from,220,action,trim,PAGE,false);
    }
    if(back) {
        ui_button(267,218,'B',trim,PAGE);
        ui_left(279,220,"Back",trim,PAGE,false);
    }
}
static void command_list(int x,int y,int width,const char *const *choices,int count,int current) {
    round_rect(x-2,y-2,width+4,count*18+10,DEEP);
    round_rect(x,y,width,count*18+6,PAGE);
    for(int i=0;i<count;i++) {
        uint16_t c=i==current?GILT:PAGE;
        int row=y+3+i*18;
        if(i==current) {
            round_rect(x+2,row,width-4,18,c);
            choice_cursor(x-4,row+9);
        }
        ui_left(x+11,row+4,choices[i],c,TYPE,true);
    }
}
static void health_meter(int x,int y,int w,int h,const BattleMon *m) {
    int hp=m->hp,max_hp=m->max_hp;
    int n=max_hp>0?(hp*(w-2)+max_hp-1)/max_hp:0;
    uint16_t c=hp*5<=max_hp?RGB(0xff5664):hp*2<=max_hp?GILT:MINT;
    fill(x,y,w,h,RGB(0x101d2e));
    if(n>0)fill(x+1,y+1,n,h-2,c);
}
// EggIcon from IslandWalker, two 16x16 frames packed at two bits per
// pixel. Use the standard RED entry of PartyMenuOBPals for every egg.
static void egg_icon(int x,int y,int scale,int frame) {
    static const uint32_t rows[]={
        0x00000000,0x00000000,0x00000000,0x00ff0000,
        0x0355f000,0x0d556c00,0x0d555b00,0x35555b00,
        0x35555ac0,0x35555ac0,0x0d556ac0,0x0d556b00,
        0x0355ab00,0x00fabc00,0x000fc000,0x00000000,
        0x00000000,0x00000000,0x00000000,0x0000ff00,
        0x000f55c0,0x00355570,0x00d55570,0x00d5556c,
        0x0355556c,0x035555ac,0x035555b0,0x00d556b0,
        0x00d56ac0,0x003eaf00,0x0003f000,0x00000000,
    };
    static const uint16_t ink[]={0,RGB(0xf89850),RGB(0xf83808),RGB(0)};
    for(int r=0;r<16;r++) {
        uint32_t bits=rows[(frame&1)*16+r];
        for(int c=15;bits;c--,bits>>=2)
            if(bits&3)fill(x+c*scale,y+r*scale,scale,scale,ink[bits&3]);
    }
}

static void mon_icon(const PartyMon *m,int x,int y,int scale,int frame) {
    if(party_is_egg(m))egg_icon(x,y,scale,frame);
    else monster_stamp(fb,party_species(m),party_shiny(m),x,y,16*scale,16*scale,frame);
}

static void party_stamp(const PartyMon *m,int x,int y,int w,int h,int pulse) {
    if(!party_is_egg(m)) {
        monster_stamp(fb,party_species(m),party_shiny(m),x,y,w,h,pulse);
        return;
    }
    int scale=(w<h?w:h)/16;
    if(scale)egg_icon(x+(w-16*scale)/2,y+(h-16*scale)/2,scale,pulse);
}

static void pack_member_view(const Pack *p,int i,BattleMon *m) {
    if(p->battle && p->battle->index[0]==i)*m=p->battle->mon[0];
    else if(p->battle && p->battle->doubles && p->battle->index[2]==i)*m=p->battle->mon[2];
    else party_read(party_peek(p->party,i),m);
}
static void bag_yes_no(int y,int choice) {
    for(int i=0;i<2;i++) {
        int x=160+59*i;
        uint16_t bg=choice==i?GILT:PALE;
        round_rect(x,y,54,21,bg);
        ui_center(x+27,y+5,i?"No":"Yes",bg,TYPE,true);
    }
}
static void display_bag(const Pack *p,bool female,int pulse) {
    int k=p->pocket,n=bag_count(p->bag,k),sel=p->row[k];
    char info[60];
    bool offer=p->screen==PACK_OFFER;
    if(offer || p->screen==PACK_EXCHANGE) {
        char name[PARTY_NAME_SIZE];
        party_name(party_peek(p->party,p->mon),name);
        snprintf(info,sizeof(info),"Give to %s",name);
    } else if(p->screen==PACK_GIVE) strcpy(info,"Give to which Pokemon?");
    else if(p->screen==PACK_USE || p->screen==PACK_PP || p->screen==PACK_QUANTITY) strcpy(info,"Use on which Pokemon?");
    else if(bag_quantity(p->bag,BAG_SHELL_BOX)) snprintf(info,sizeof(info),"Shells   %d",bag_shells(p->bag));
    else snprintf(info,sizeof(info),"Party   %d / 6",party_count(p->party));
    menu_frame("BAG",info,female);
    fill(14,35,3,12,GILT);
    ui_left(22,36,k==BAG_BALLS?"Pok\x7f Balls":bag_pocket_name(k),DEEP,PAGE,true);
    ui_button(106,35,'L',DEEP,PALE);
    ui_button(297,35,'R',DEEP,PALE);
    for(int i=0;i<BAG_POCKETS;i++) {
        int x=128+i*21;
        bag_pocket_icon_color(i,fb,x-8,33,2,k==i?GILT:bag_count(p->bag,i)?PALE:RGB(0x667a95));
        if(i==k)fill(x-8,51,16,2,GILT);
        else if (bag_count(p->bag,i))fill(x+6,33,2,2,MINT);
    }
    fill(0,53,38,160,RGB(0x243550));
    fill(38,53,1,160,RGB(0x425578));
    fill(190,53,130,160,SKY_INK);
    fill(188,59,2,148,RGB(0x526889));
    if(n>0) {
        int h=n>PACK_ROWS?148*PACK_ROWS/n:148;
        if(h<7)h=7;
        int offset=n>PACK_ROWS?(148-h)*p->first[k]/(n-PACK_ROWS):0;
        fill(188,59+offset,2,h,n>PACK_ROWS?PAGE:RGB(0x607594));
    }
    bool target=p->screen==PACK_USE || p->screen==PACK_GIVE || p->screen==PACK_PP || p->screen==PACK_QUANTITY || p->screen==PACK_EXCHANGE;
    for(int i=0;i<PACK_ROWS;i++) {
        int y=55+i*26;
        const PartyMon *raw=party_peek(p->party,i);
        if(raw) {
            BattleMon m;
            pack_member_view(p,i,&m);
            if((target || offer) && i==p->mon) round_rect(8,y,28,25,GILT);
            if(party_is_egg(raw))mon_icon(raw,14,y+4,1,pulse);
            else {
                monster_stamp(fb,m.species,party_shiny(raw),6,y,28,19,m.hp?pulse:0);
                health_meter(11,y+19,22,4,&m);
                if(m.item)diamond(32,y+6,2,RGB(0xffba43));
            }
        }
        int index=i+p->first[k];
        if(index>=n)continue;
        uint16_t id=bag_id(p->bag,k,index);
        const BagItem *it=bag_item(id);
        bool chosen=index==sel;
        uint16_t bg=chosen?GILT:SEA,fg=chosen?TYPE:PAGE;
        if(chosen) {
            round_rect(42,y,142,25,bg);
            if(!target)choice_cursor(36,y+12);
        }
        const char *name=it?bag_display_name(id):"Unknown";
        if(text_width(name,false)>105)ui_paragraph(48,y+1,105,2,name,bg,fg,false);
        else ui_left(48,y+7,name,bg,fg,text_width(name,true)<=105);
        int q=bag_stack(p->bag,k,index);
        if(p->screen==PACK_MOVE && index==p->origin) {
            fill(43,y+2,3,21,MINT);
        }
        if(k==BAG_KEY && id==p->registered) {
            uint16_t hot=chosen?DEEP:GILT;
            round_rect(151,y+5,29,15,hot);
            ui_center(165,y+8,"L+R",hot,chosen?PAGE:TYPE,false);
        }
        if(k!=BAG_KEY) {
            snprintf(info,sizeof(info),"%d",q);
            ui_right(179,y+8,info,bg,fg,false);
            ui_left(156,y+8,"x",bg,chosen?fg:PALE,false);
        }
    }
    if(!n) {
        ui_center(112,125,"No items",SEA,PALE,true);
        ui_paragraph(203,111,101,5,"This pocket is empty.",SKY_INK,PALE,true);
    } else if (target) {
        const PartyMon *raw=party_peek(p->party,p->mon);
        if(party_is_egg(raw)) {
            mon_icon(raw,235,65,2,pulse);
            ui_center(252,103,"Egg",SKY_INK,PAGE,true);
            ui_paragraph(206,126,98,5,"An Egg can't use or hold items.",SKY_INK,PALE,true);
        } else if(raw) {
            BattleMon m;
            char name[PARTY_NAME_SIZE];
            party_name(raw,name);
            pack_member_view(p,p->mon,&m);
            monster_stamp(fb,m.species,party_shiny(raw),232,62,40,36,m.hp?pulse:0);
            ui_center(252,103,name,SKY_INK,PAGE,true);
            snprintf(info,sizeof(info),"Lv. %d    %s",m.level,pack_status(&m));
            ui_left(206,122,info,SKY_INK,PALE,false);
            health_meter(205,137,95,6,&m);
            snprintf(info,sizeof(info),"HP   %d / %d",m.hp,m.max_hp);
            ui_right(300,148,info,SKY_INK,PAGE,false);
            ui_left(206,170,"Held item",SKY_INK,GILT,false);
            const BagItem *held=bag_item(m.item);
            ui_paragraph(206,183,104,2,held?bag_display_name(m.item):"None",SKY_INK,PAGE,false);
        }
    } else {
        uint16_t id=pack_item(p);
        const BagItem *it=bag_item(id);
        if(it) {
            const char *name=bag_display_name(id);
            bag_icon(id,fb,240,57,1);
            fill(200,83,3,12,GILT);
            int after=ui_paragraph(208,84,96,2,name,SKY_INK,PAGE,text_width(name,true)<=96);
            int per=after>101?6:7;
            const char *page=bag_description(id);
            unsigned pages=0;
            char line[72];
            do {
                for(int i=0;i<per && *page;i++)page=text_wrap(page,line,sizeof(line),104,false);
                pages++;
            } while(*page);
            unsigned now=p->page%pages;
            page=bag_description(id);
            for(unsigned j=0;j<per*now;j++)page=text_wrap(page,line,sizeof(line),104,false);
            ui_paragraph(201,after+3,104,per,page,SKY_INK,PAGE,false);
            if(pages>1) {
                snprintf(info,sizeof(info),"C >   %u / %u",now+1,pages);
                ui_right(304,199,info,SKY_INK,GILT,false);
            }
            if(id==BAG_SHELL_BOX && pages==1) {
                snprintf(info,sizeof(info),"%d / %d",bag_shells(p->bag),BAG_SHELL_MAX);
                ui_left(201,199,info,SKY_INK,GILT,false);
            }
        }
    }
    if(offer) {
        menu_footer(female,"L / R   Pockets",n?"Give":"",true);
        return;
    }
    if(p->screen==PACK_EXCHANGE) {
        char name[PARTY_NAME_SIZE];
        party_name(party_peek(p->party,p->mon),name);
        round_rect(27,60,266,144,DEEP);
        round_rect(29,62,262,140,PAGE);
        snprintf(info,sizeof(info),"Swap %s's held item?",name);
        ui_center(160,73,info,PAGE,TYPE,text_width(info,true)<238);
        for(int i=0;i<2;i++) {
            int y=93+34*i;
            uint16_t id=i?p->offered:p->held;
            ui_left(44,y+8,i?"Give":"Holding",PAGE,TYPE,false);
            bag_icon(id,fb,96,y,1);
            member_name(130,y+7,146,bag_display_name(id),PAGE,TYPE);
        }
        fill(44,158,232,1,PALE);
        bag_yes_no(169,p->choice);
        menu_footer(female,"Left / Right   Choose","OK",true);
        return;
    }
    if(p->screen==PACK_PP) {
        BattleMon m;
        pack_member_view(p,p->mon,&m);
        const char *words[4];
        char values[4][40];
        int count=0;
        for(int j=0;j<4 && m.move[j];j++) {
            const BdMove *mv=bd_move(m.move[j]);
            snprintf(values[j],sizeof(values[j]),"%s   %d PP",mv?mv->name:"",m.pp[j]);
            words[count++]=values[j];
        }
        command_list(42,111,164,words,count,p->move);
    }
    if(p->screen==PACK_MOVE) {
        snprintf(info,sizeof(info),"Place %s",bag_display_name(bag_id(p->bag,k,p->origin)));
        menu_footer(female,info,"Place",true);
        return;
    }
    if(p->screen==PACK_TOSS || p->screen==PACK_DISCARD) {
        bool ask=p->screen==PACK_DISCARD;
        round_rect(32,78,256,80,DEEP);
        round_rect(34,80,252,76,PAGE);
        bag_icon(pack_item(p),fb,45,88,1);
        ui_left(76,93,bag_display_name(pack_item(p)),PAGE,TYPE,true);
        snprintf(info,sizeof(info),"x %u",p->quantity);
        ui_right(270,93,info,PAGE,TYPE,true);
        if(ask) {
            ui_left(48,128,"Throw away?",PAGE,TYPE,true);
            bag_yes_no(123,p->choice);
        } else {
            ui_center(160,117,"Toss how many?",PAGE,TYPE,true);
            ui_center(160,137,"Up / Down    1        Left / Right    10",PAGE,TYPE,false);
        }
        menu_footer(female,ask?"":"Z   Maximum","OK",true);
        return;
    }
    if(p->screen==PACK_QUANTITY) {
        const PartyMon *raw=party_peek(p->party,p->mon);
        char who[PARTY_NAME_SIZE];
        party_name(raw,who);
        round_rect(35,78,250,86,DEEP);
        round_rect(37,80,246,82,PAGE);
        bag_icon(pack_item(p),fb,50,87,1);
        ui_left(81,93,bag_display_name(pack_item(p)),PAGE,TYPE,true);
        snprintf(info,sizeof(info),"x %u / %u",p->quantity,pack_candy_limit(p));
        ui_right(267,93,info,PAGE,TYPE,true);
        snprintf(info,sizeof(info),"%s     Lv. %u   >   Lv. %u",who,raw->bytes[PM_LEVEL],pack_candy_level(p));
        ui_center(160,119,info,PAGE,TYPE,true);
        ui_center(160,141,"Up / Down    1        Left / Right    10",PAGE,TYPE,false);
        menu_footer(female,"Z   Maximum","Use",true);
        return;
    }
    menu_footer(female,target?(p->screen==PACK_PP?"Choose a move":"Choose a member"):
        p->battle?"L / R    Pockets":k==BAG_TMS || n<2?"Z   Party     L / R   Pockets":
        "Z Party   C< Sort   C-Up Move",n?"Select":"",true);
}
