// Keep the original 160 by 64 image on the cartridge. Point sampling and
// alpha test duplicate each opaque texel exactly into a two-by-two square.
__asm__(".pushsection .rodata\n.balign 16\niw_mark:\n.incbin \"build/title.ci4\"\n.popsection");
extern uint16_t iw_mark[];
void hud_title_mark(void) {
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_TEX);
    rdpq_mode_alphacompare(1);
    rdpq_mode_dithering(DITHER_NONE_NONE);
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut(iw_mark,0,16);
    surface_t mark=surface_make_linear(iw_mark+16,FMT_CI4,160,64);
    rdpq_tex_blit(&mark,0,10,&(rdpq_blitparms_t){.scale_x=2,.scale_y=2});
    rdpq_mode_tlut(TLUT_NONE);
}
static void story_center(int x,int y,const char *name,uint16_t canvas,uint16_t ink,bool body) {
    ink_text(x-text_width(name,body)/2,y,name,canvas,body,ink);
}
static void story_list(int x,int y,int w,const char **options,int n,int k) {
    round_rect(x-2,y-1,w+4,n*19+8,RGB(0x657388));
    round_rect(x,y,w,n*19+5,PAGE);
    for(int i=0;i<n;i++) {
        int top=y+3+i*19;
        if(k==i) {
            round_rect(x+2,top,w-4,18,SELECTED);
            choice_cursor(x-5,top+9);
        }
        ink_text(x+11,top+3,options[i],i==k?SELECTED:PAGE,true,TYPE);
    }
}
static void title_screen(const Adventure *a) {
    if(a->mode==PLAY_TITLE) {
        const char *start="Press START";
        int w=text_width(start,true);
        round_rect(160-w/2-15,179,w+30,21,TAB);
        story_center(160,183,start,TAB,(int)(a->seconds*2)&1?PAGE:SELECTED,true);
        round_rect(62,205,196,15,TAB);
        story_center(160,208,"Z   Field test        R   Battle practice",TAB,RGB(0xc3e8f6),false);
    } else {
        round_rect(75,76,170,21,TAB);
        story_center(160,80,"Choose a timeline",TAB,PAGE,true);
        const char *options[]={"Original Timeline","Mega Timeline"};
        story_list(75,97,170,options,2,a->story.choice);
        round_rect(64,150,192,16,TAB);
        story_center(160,153,"This choice cannot be changed later.",TAB,PAGE,false);
    }
}
static void story_keyboard(const Story *s) {
    int x=137,y=24,w=166;
    round_rect(x-1,y-1,w+2,195,TAB);
    round_rect(x,y,w,192,PAGE);
    fill(x+2,y+2,w-4,19,TAB);
    story_center(x+w/2,y+5,s->naming?"Nickname":"Your name",TAB,PAGE,true);
    int length=strlen(s->name);
    for(int i=0;i<(s->naming?10:7);i++) {
        int xx=x+(s->naming?20:40)+14*i;
        fill(xx-6,y+38,12,1,i==length?CORAL:INK);
        if(i<length)story_center(xx,y+23,(char[]){s->name[i],0},PAGE,TYPE,true);
    }
    for(int i=0;i<STORY_ROWS*STORY_COLUMNS;i++) {
        int xx=x+15+17*(i%STORY_COLUMNS);
        int yy=y+51+16*(i/STORY_COLUMNS);
        if(i==s->choice)round_rect(xx-8,yy-7,16,16,SELECTED);
        char c=story_letter(i);
        if(c==' ')fill(xx-5,yy+3,10,1,INK);
        else story_center(xx,yy-6,(char[]){c,0},i==s->choice?SELECTED:PAGE,TYPE,true);
    }
    fill(x+2,y+172,w-4,18,TAB);
    story_center(x+w/2,y+176,"B  Delete     START  Finish",TAB,PAGE,false);
}
static void dialogue_panel(const char *speaker,const char *line,const char *extra) {
    int x=25,y=180,w=270;
    round_rect(x-2,y+1,w+4,47,RGB(0x687184));
    round_rect(x-1,y-1,w+2,47,RGB(0xd4dae4));
    round_rect(x,y,w,44,PAGE);
    if(speaker) {
        int width=text_width(speaker,false)+26;
        if(width<66)width=66;
        fill(x-5,y-13,width,15,TAB);
        story_center(x-5+width/2,y-10,speaker,TAB,PAGE,false);
    }
    assert(text_width(line,true)<=STORY_WIDTH);
    print_text(x+13,y+(extra?7:15),line,PAGE,true);
    if(extra) {
        assert(text_width(extra,true)<=STORY_WIDTH);
        print_text(x+13,y+23,extra,PAGE,true);
    }
}
#include "wake_view.inc"

static void story_window(const Story *s) {
    int x=25,y=180,w=270;
    dialogue_panel(s->line==LINE_COUNT?(s->speaker[0]?s->speaker:NULL):story_speaker(s->line),s->page[0],s->page[1][0]?s->page[1]:NULL);
    if(s->ask && !s->text[s->offset]) {
        int n=s->ask==ASK_ISLAND?s->options:story_options(s->ask),width=61;
        const char *options[7];
        for(int j=0;j<n;j++) {
            options[j]=s->ask==ASK_ISLAND?s->labels[j]:story_choice(s->ask,j);
            int item=text_width(options[j],true)+26;
            if(item>width)width=item;
        }
        story_list(294-width,155-19*n,width,options,n,s->choice);
    } else if(s->text[s->offset]) {
        for(int j=0;j<4;j++)fill(x+w-15+j,y+34+j,7-2*j,1,RGB(0x63778b));
    }
}
// Two overlapping apertures. Step out to the edge of each circle
// incrementally, keeping the reticle clear of the reading window.
static void lookout_mask(void) {
    const uint16_t black=RGB(0x070a14),edge=RGB(0x203047);
    const int r=100,cx=109,cy=106;
    fill(0,0,320,cy-r,black);
    fill(0,cy+r+1,320,239-cy-r,black);
    int x=r;
    for(int y=0;y<=r;y++) {
        while(x*x+y*y>r*r)x--;
        int w=cx-x,gap=160-cx-x;
        for(int j=0;j<=(y!=0);j++) {
            int row=cy+(j?-y:y);
            fill(0,row,w,1,black);
            fill(320-w,row,w,1,black);
            fill(w,row,1,1,edge);
            fill(319-w,row,1,1,edge);
            if(gap>0) {
                fill(160-gap,row,2*gap,1,black);
                fill(159-gap,row,1,1,edge);
                fill(160+gap,row,1,1,edge);
            }
        }
    }
}
// Keep the framing tied to the camera, including the return to walking.
// The bars stop at y=226 so the same two-line dialogue panel fits below
// the action. Everyday information and shops stay at full height.
static float story_framing(const Adventure *a,const Game *g) {
    const Story *s=&a->story;
    if(g->clock.editing || s->preview || s->ask==ASK_KEYBOARD || g->map)return 0;
    if(g->flight.active) {
        const RoofFlight *b=&g->flight;
        return b->landing?1:smooth_unit(b->time/.36f)*(1-smooth_unit((b->time-GULL_LAUNCH-1.94f)/1.26f));
    }
    if(a->mode==PLAY_LECTURE)return smooth_unit(s->lesson_time/.41f);
    if(a->mode==PLAY_TOUR)return smooth_unit(g->framing);
    if(a->mode==PLAY_FIELD && g->direction)return smooth_unit(g->conversation);
    if(a->mode==PLAY_ROOM && (s->room==ROOM_LAB || s->room==ROOM_LAB_B1 ||
       s->room==ROOM_HOME_1F || (s->room==ROOM_MIKAN_GYM && s->object==4)))
        return smooth_unit(s->look);
    return 0;
}

void hud_story(const Game *g,const Adventure *a,surface_t *surface) {
    fb=surface->buffer;
    chart=NULL;
    if(a->trials.active || a->trials.show_case) {trials_view(a,g);return;}
    if(a->mart.active) {mart_view(a,g);return;}
    const Story *s=&a->story;
    cinema_bars(surface,story_framing(a,g));
    if(a->mode==PLAY_ROOM && story_lookout(s))lookout_mask();
    if(a->mode==PLAY_TITLE || a->mode==PLAY_TIMELINE)title_screen(a);
    else if(a->mode==PLAY_CLOCK)wake_view(s);
    else if(g->clock.editing)draw_clock(g,false);
    else if(s->ask==ASK_KEYBOARD)story_keyboard(s);
    else if(s->line) {
        if(!(s->line==LINE_COUNT && s->wait>0 && !s->talk_line) &&
           (s->line!=LINE_IVY_SPEECH_4 || s->display_time>=IVY_REVEAL))story_window(s);
    }
    else if(a->mode==PLAY_ROOM && !s->length) {
        int id=story_target(a);
        if(id) {
            const char *hint=id==LINE_GOT_GS?"A   Take":id>=LINE_TAKE_CHARMANDER && id<=LINE_TAKE_BULBASAUR?
                             "A   Look":(id==LINE_COUNT || story_speaker(id))?"A   Talk":"A   Check";
            round_rect(238,201,65,18,TAB);
            story_center(270,204,hint,TAB,PAGE,true);
        }
    } else if(a->mode==PLAY_FIELD) {
        if(g->guest==ACT_CROSS && !g->map && g->dialog<0 &&
           (g->guest_x-g->x)*(g->guest_x-g->x)+(g->guest_z-g->z)*(g->guest_z-g->z)<4.08f) {
            round_rect(238,201,65,18,TAB);
            story_center(270,204,"A   Talk",TAB,PAGE,true);
        } else hud_draw(g,surface);
    }
    if(s->fade>0) {
        int cover=story_cover(s);
        if(cover>0) {fill(0,0,320,cover,INK);fill(0,240-cover,320,cover,INK);}
    }
}
