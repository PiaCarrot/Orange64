#include <math.h>

// Native-size icons for the two unlocks. Neither one has a bag item.
static void gear_icon(int x,int y) {
    round_rect(x-7,y-7,15,16,DEEP);
    fill(x+3,y-9,3,4,DEEP);
    fill(x-5,y-5,11,8,PAGE);
    fill(x-4,y-4,9,6,MINT);
    fill(x-4,y+5,5,2,PALE);
    fill(x+3,y+4,2,3,SUN);
}
static void jump_icon(int x,int y) {
    uint16_t orange=RGB(0xf46528);
    diamond(x-2,y,7,DEEP);
    for(int i=0;i<6;i++)fill(x+4+i,y-i,1,2*i+1,DEEP);
    for(int i=0;i<4;i++)fill(x+5+i,y-i,1,2*i+1,SUN);
    round_rect(x-9,y-5,14,11,DEEP);
    round_rect(x-8,y-4,12,9,orange);
    fill(x-6,y-3,4,4,PAGE);
    fill(x-5,y-2,2,2,INK);
    fill(x-8,y+2,3,1,CREAM);
    fill(x,y-1,3,3,CREAM);
    fill(x-4,y-7,5,3,SUN);
    fill(x-4,y-8,1,1,DEEP);
    fill(x,y-8,1,1,DEEP);
}
static void desk_north_info(const Adventure *a) {
    char text[24];
    if(a->records.section==RECORD_JUMP) {
        ui_left(207,67,"Magikarp",SEA,GILT,true);
        ui_left(207,83,"Patterns",SEA,PALE,false);
        for(int i=0;i<2;i++) {
            int n=north_patterns(i?a->north.caught:a->north.seen);
            int y=105+i*31;
            ui_left(207,y,i?"Caught":"Seen",SEA,PAGE,false);
            snprintf(text,sizeof(text),"%d / 32",n);
            ui_right(302,y,text,SEA,PALE,false);
            fill(207,y+14,96,3,DEEP);
            if(n)fill(207,y+14,n*3,3,i?MINT:GILT);
        }
    } else {
        int count=0;
        for(int i=0;i<GEAR_COUNT;i++)count+=gear_contact(a,i);
        snprintf(text,sizeof(text),"%d contacts",count);
        ui_left(207,67,"Phone",SEA,GILT,true);
        ui_left(207,85,text,SEA,PALE,false);
        ui_paragraph(207,111,96,4,"Check the time or give someone a call.",SEA,PAGE,false);
    }
}

static void desk_jump(const Adventure *a,surface_t *surface) {
    const Records *r=&a->records;
    const NorthStory *n=&a->north;
    int form=r->row;
    bool seen=n->seen[form/8]&(1<<(form%8));
    bool own=n->caught[form/8]&(1<<(form%8));
    if(seen) {
        PartyMon raw={.index={BD_MAGIKARP&255,BD_MAGIKARP>>8}};
        raw.bytes[PM_FORM]=form;
        scene_preview(&raw,a->seconds,r->yaw,surface);
    } else {
        fill(0,53,149,110,SEA);
        ui_center(75,105,"?",SEA,PALE,true);
    }
    char text[44];
    snprintf(text,sizeof(text),"Seen  %d    Caught  %d",north_patterns(n->seen),north_patterns(n->caught));
    menu_bars("Jump Dex",text,a->female);
    fill(9,7,21,20,a->female?TANGERINE:VIOLET);
    jump_icon(19,17);
    snprintf(text,sizeof(text),"Magikarp    No. %02d",form+1);
    ui_left(14,36,text,DEEP,PAGE,true);
    ui_right(306,37,own?"Caught":seen?"Seen":"Unknown",DEEP,own?MINT:PALE,false);
    fill(0,163,149,50,SEA);
    ui_center(75,171,seen?jump_name(form):"----",SEA,PAGE,true);
    // Each tick represents one pattern. Keep seen and caught distinct.
    for(int i=0;i<32;i++) {
        int bit=1<<(i%8),x=10+4*i+i/8;
        uint16_t color=n->caught[i/8]&bit?MINT:n->seen[i/8]&bit?PALE:DEEP;
        fill(x,193,3,6,i==form?GILT:color);
        if(i==form)fill(x,201,3,2,GILT);
    }
    fill(149,53,171,160,SKY_INK);
    for(int i=0;i<8;i++) {
        int row=r->first+i,y=56+19*i,bit=1<<(row%8);
        bool on=row==form,known=n->seen[row/8]&bit;
        uint16_t bg=on?GILT:SKY_INK;
        if(on) {round_rect(155,y,155,18,bg);choice_cursor(151,y+9);}
        snprintf(text,sizeof(text),"%02d",row+1);
        ui_left(161,y+4,text,bg,on?TYPE:PALE,false);
        if(n->caught[row/8]&bit)diamond(180,y+8,3,on?INK:MINT);
        ui_left(189,y+4,known?jump_name(row):"----",bg,on?TYPE:known?PAGE:PALE,false);
    }
    menu_footer(a->female,"C-Left / Right   Rotate",seen?"Cry":"",true);
}

static void gear_disc(int x,int y,int radius,uint16_t ink) {
    int w=radius;
    for(int j=0;j<=radius;j++) {
        while(w*w+j*j>radius*radius)w--;
        fill(x-w,y+j,2*w+1,1,ink);
        if(j)fill(x-w,y-j,2*w+1,1,ink);
    }
}
static void gear_dial(int x,int y,int t) {
    gear_disc(x,y,37,DEEP);
    gear_disc(x,y,35,PALE);
    gear_disc(x,y,33,INK);
    // Twelve ticks on a 29-pixel radius, starting at twelve o'clock.
    static const int8_t tick[12]={0,15,25,29,25,15,0,-15,-25,-29,-25,-15};
    for(int i=0;i<12;i++) {
        int u=x+tick[i],v=y-tick[(i+3)%12];
        if(i%3)fill(u-1,v-1,2,2,PALE);
        else diamond(u,v,2,PAGE);
    }
    for(int i=0;i<3;i++) {
        int interval=i==0?43200:i==1?3600:60;
        float angle=(t%interval)*(6.2831853f/interval);
        float dx=sinf(angle),dy=-cosf(angle);
        int length=i==0?17:i==1?25:28,size=3-i;
        for(int j=0;j<=length;j++)fill(x+(int)(dx*j)-size/2,y+(int)(dy*j)-size/2,
                                        size,size,i==2?SUN:i?MINT:PAGE);
    }
    gear_disc(x,y,3,SUN);
}
static void desk_gear(const Adventure *a) {
    const Records *r=&a->records;
    bool offline=r->area==ALTERING_CAVE;
    bool edit=r->action==GEAR_CLOCK;
    int h=r->number/3600,m=r->number/60%60;
    char text[GEAR_TEXT];
    snprintf(text,sizeof(text),"%s     %d:%02d %s",weekday_names[r->source],h%12?h%12:12,m,h>=12?"PM":"AM");
    menu_frame(records_tab(RECORD_GEAR),text,a->female);
    fill(9,7,21,20,a->female?TANGERINE:VIOLET);
    gear_icon(19,17);
    ui_left(14,36,"Phone",DEEP,PAGE,true);
    for(int i=0;i<4;i++)fill(62+i*4,43-i*3,3,3+i*3,offline?RGB(0x606e8c):MINT);
    ui_right(306,37,offline?"No signal":names[r->area<AREAS?r->area:VALENCIA],DEEP,offline?SUN:PALE,false);
    static const char *const roles[GEAR_COUNT]={"Home","Research Lab","Interpol","Interpol","Ivy's aide"};
    int y=58;
    for(int i=0;i<GEAR_COUNT;i++) {
        if(!gear_contact(a,i))continue;
        bool on=i==r->row;
        uint16_t bg=on?GILT:SKY_INK;
        round_rect(18,y,113,28,bg);
        if(on)choice_cursor(11,y+14);
        ui_left(28,y+2,gear_name(i),bg,on?TYPE:PAGE,true);
        ui_left(28,y+15,roles[i],bg,on?INK:PALE,false);
        y+=30;
    }
    round_rect(139,58,171,148,DEEP);
    const char *action="Call",*hint="Up / Down   Contact";
    if(!r->action || edit) {
        gear_dial(224,101,r->number);
        if(edit) {
            for(int i=0;i<3;i++) {
                uint16_t bg=r->menu==i?GILT:SKY_INK;
                int x=i==0?150:i==1?227:269,w=i==0?74:i==1?39:29;
                round_rect(x,151,w,24,bg);
                if(!i)snprintf(text,sizeof(text),"%s",weekday_names[r->source]);
                else if(i==1)snprintf(text,sizeof(text),"%d %s",h%12?h%12:12,h>=12?"PM":"AM");
                else snprintf(text,sizeof(text),"%02d",m);
                ui_center(x+w/2,158,text,bg,i==r->menu?TYPE:PAGE,false);
            }
            ui_center(224,184,"Up / Down   Adjust",DEEP,PALE,false);
            action="Set";hint="Left / Right   Field";
        } else {
            int phase=island_phase(r->number);
            time_icon(186,156,phase);
            ui_left(203,151,phase_names[phase],DEEP,MINT,true);
            ui_center(224,181,r->row<0?"No contacts.":"Who do you want to call?",DEEP,PAGE,false);
            if(r->row<0)action="";
        }
    } else {
        ui_left(152,71,gear_name(r->row),DEEP,MINT,true);
        fill(152,91,145,1,RGB(0x607995));
        hint="";
        if(r->action==GEAR_RING) {
            ui_center(224,120,"Calling",DEEP,PAGE,true);
            int beat=(int)(r->yaw*7)%3;
            for(int i=0;i<3;i++)gear_disc(211+i*13,148,3,i==beat?GILT:PALE);
            action="Skip";
        } else {
            bool more=gear_message(a,text);
            ui_paragraph(152,102,145,6,text,DEEP,PAGE,true);
            action=more?"Next":"End";
            if(r->action==GEAR_OFFLINE)action="OK";
            else if(r->row==GEAR_FAITH && !r->menu) {
                for(int i=0;i<2;i++) {
                    uint16_t bg=r->selection==i?GILT:SKY_INK;
                    round_rect(160+i*69,173,60,22,bg);
                    ui_center(190+i*69,178,i?"No":"Yes",bg,r->selection==i?TYPE:PAGE,true);
                }
                action="OK";hint="Left / Right   Choose";
            }
        }
    }
    menu_footer(a->female,hint,action,true);
}
