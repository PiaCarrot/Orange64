// Each district has a small precomposed sea chart. The projection accompanies
// the pixels so that a player position and a landing on different sheets
// are never compared as if they shared an origin.
#include "menu_pages.h"
enum { CHART_X=16, CHART_Y=41, CHART_W=160, CHART_H=144, CHART_ROWS=6 };
typedef struct {
    uint32_t id;
    uint16_t district,cx2,cz2,step,w,h;
    uint16_t ink[16];
    uint8_t pixels[CHART_H][CHART_W/2];
} SeaSheet;
_Static_assert(sizeof(SeaSheet)==11568 && sizeof(SeaSheet)<12*1024,"Sea Map packet ABI");
// Depth is idle while the map is open. All other screens that reuse
// that buffer invalidate this pointer before their first write.
static SeaSheet *chart;

static void chart_page(surface_t *screen,int district) {
    assert((unsigned)district<DISTRICTS);
    if(!chart || chart->id!=0x49574331 || chart->district!=district) {
        static MenuPages bank;
        chart=CachedAddr(display_get_zbuf()->buffer);
        if(!menu_page(&bank,"chart.bin",DISTRICTS,sizeof(*chart),district,chart,chart+1)) {
            chart=NULL;
            assertf(false,"Bad Sea Map sheet %d",district);
            return;
        }
        data_cache_hit_writeback(chart,sizeof(*chart));
        assert(chart->id==0x49574331 && chart->district==district && chart->step &&
               chart->w==CHART_W && chart->h==CHART_H);
    }
    rdpq_attach(screen,NULL);
    // These four RDP fills replace the original full-screen bitmap.
    rdpq_set_mode_fill(RGBA32(22,36,61,255));
    rdpq_fill_rectangle(0,0,320,240);
    rdpq_set_mode_fill(RGBA32(255,244,206,255));
    rdpq_fill_rectangle(10,10,310,230);
    rdpq_set_mode_fill(RGBA32(22,36,61,255));
    rdpq_fill_rectangle(14,39,178,187);
    rdpq_set_mode_fill(RGBA32(255,254,251,255));
    rdpq_fill_rectangle(182,39,307,185);
    rdpq_set_mode_standard();
    rdpq_mode_combiner(RDPQ_COMBINER_TEX);
    rdpq_mode_dithering(DITHER_NONE_NONE);
    rdpq_mode_tlut(TLUT_RGBA16);
    rdpq_tex_upload_tlut(chart->ink,0,16);
    surface_t tex=surface_make_linear(chart->pixels,FMT_CI4,CHART_W,CHART_H);
    rdpq_tex_blit(&tex,CHART_X,CHART_Y,NULL);
    rdpq_mode_tlut(TLUT_NONE);
    rdpq_detach_wait();
}

// The route controls use the same 5x7 alphabet as the field HUD. Their
// bounds are fixed, so the console can write a whole column of dots
// directly instead of checking a rectangle for each opaque text pixel.
static void chart_label(int x,int y,const char *s,uint16_t color,int scale) {
    if(scale!=1) {label(x,y,s,color,scale);return;}
    for(;*s;s++,x+=6) {
        char c=*s;
        if(c>='a' && c<='z')c-=32;
        if(c==' ')continue;
        unsigned n=c>='A' && c<='Z'?c-'A':c>='0' && c<='9'?c-'0'+26:
                   c=='/'?40:c=='-'?41:c=='.'?37:c==':'?44:43;
        assert(x>=0 && x+5<=320 && y>=0 && y+7<=240);
        for(int i=0;i<5;i++) {
            unsigned dots=letters[n][i];
            uint16_t *d=fb+y*320+x+i;
            if(dots&1)d[0]=color;
            if(dots&2)d[320]=color;
            if(dots&4)d[640]=color;
            if(dots&8)d[960]=color;
            if(dots&16)d[1280]=color;
            if(dots&32)d[1600]=color;
            if(dots&64)d[1920]=color;
        }
    }
}

static void chart_disc(int x,int y,int r,uint16_t c) {
    for(int j=-r;j<=r;j++) {
        int half=r;
        while(half*half+j*j>r*r+r/2)--half;
        fill(x-half,y+j,2*half+1,1,c);
    }
}

static void chart_player(int x,int y) {
    chart_disc(x,y,5,INK);
    chart_disc(x,y,4,PAPER);
    chart_disc(x,y,3,CORAL);
    fill(x-1,y-2,2,1,RGB(0xffaf92));
}

static void chart_marker(float x,float z,bool selected,bool current) {
    int u=(int)(CHART_W*.5f+(x-.5f*chart->cx2)*chart->step*(1.f/256.f));
    int v=(int)(CHART_H*.5f+(z-.5f*chart->cz2)*chart->step*(1.f/256.f));
    int i=CHART_X+(u<8?8:u>=CHART_W-8?CHART_W-9:u);
    int j=CHART_Y+(v<8?8:v>=CHART_H-8?CHART_H-9:v);
    if(current) {
        // Lift the pin off the location itself so the yellow destination
        // stays legible even when reopened exactly on the landing spot.
        int dy=v<16?1:-1;
        for(int k=0;k<6;k++) {
            fill(i-k/2,j+dy*k,k/2*2+1,1,INK);
            if(k>=2)fill(i-k/2+1,j+dy*k,k/2*2-1,1,PAPER);
        }
        chart_player(i,j+dy*9);
    }
    else if(selected) {
        diamond(i,j,8,INK);
        diamond(i,j,7,SELECTED);
        diamond(i,j,4,INK);
        diamond(i,j,2,PAPER);
    } else {
        diamond(i,j,4,INK);diamond(i,j,2,PAPER);
    }
}

static void chart_compass(int x,int y) {
    chart_disc(x,y,10,INK);
    fill(x-9,y,19,1,CREAM);
    for(int j=0;j<8;j++) {
        fill(x-j/3,y-8+j,1+2*(j/3),1,SELECTED);
        fill(x-j/3,y+8-j,1+2*(j/3),1,PAPER);
    }
    diamond(x,y,2,INK);
    fill(x-4,y+10,9,10,INK);chart_label(x-2,y+11,"N",PAPER,1);
}

static void chart_key(int x,const char *glyph,const char *text,uint16_t color) {
    chart_disc(x,214,7,color);
    chart_label(x-2,211,glyph,PAPER,1);
    chart_label(x+11,211,text,PAPER,1);
}

static void chart_c(int x,int direction,const char *text) {
    chart_disc(x,214,7,SUN);
    for(int i=0;i<5;i++)fill(x-i,214+(i-2)*direction,1+2*i,1,INK);
    chart_label(x+11,211,text,PAPER,1);
}

static void chart_header(const Game *g) {
    round_rect(12,12,296,23,TAB);
    chart_label(17,17,"SEA MAP",PAPER,2);
    fill(102,16,1,15,RGB(0x456076));
    chart_player(112,23);
    ink_text(121,17,names[g->area],TAB,text_width(names[g->area],true)<=96,PAPER);
    fill(218,16,1,15,RGB(0x456076));
    int t=island_seconds(&g->clock),phase=island_phase(t);
    time_icon(230,23,phase);
    char line[20];
    snprintf(line,sizeof(line),"%.3s %02d:%02d",weekday_names[g->clock.weekday],t/3600,t/60%60);
    chart_label(242,15,line,PAPER,1);
    chart_label(242,25,phase_names[phase],SUN,1);
}

static bool chart_locked(const Game *g,int area) {
    return g->shore_lock && !field_visited(&g->visited,area);
}

static void chart_lock(int x,int y,uint16_t paper,uint16_t ink) {
    // The shackle and keyhole must survive at 320 by 240, including
    // on the yellow cursor row where the gray label alone loses contrast.
    fill(x-1,y-4,3,1,ink);
    fill(x-2,y-3,1,2,ink);
    fill(x+2,y-3,1,2,ink);
    fill(x-3,y-1,7,5,ink);
    fill(x,y,1,2,paper);
}

static void chart_list(const Game *g,int district) {
    fill(182,185,125,2,RGB(0xc7b581));
    chart_label(188,44,"TRAVEL TO",LAGOON,1);
    char n[32];
    snprintf(n,sizeof(n),"%02d / %d",g->selection+1,AREAS);
    chart_label(256,44,n,INK,1);
    fill(188,55,111,1,RGB(0xeadfca));
    int first=g->selection-2;
    if(first>AREAS-CHART_ROWS)first=AREAS-CHART_ROWS;
    if(first<0)first=0;
    int top=59;
    for(int j=0;j<CHART_ROWS;j++) {
        int i=first+j,y=top+j*18;
        bool selected=i==g->selection;
        uint16_t paper=selected?SELECTED:PAGE;
        if(selected) {
            round_rect(185,y,113,17,SELECTED);
            choice_cursor(180,y+8);
        }
        if(i==g->area)chart_disc(193,y+8,2,CORAL);
        bool locked=chart_locked(g,i);
        uint16_t pen=locked?(selected?RGB(0x514134):RGB(0x607184)):INK;
        if(locked)chart_lock(193,y+8,paper,pen);
        bool wide=text_width(names[i],true)<=98;
        ink_text(199,y+2,names[i],paper,wide,pen);
    }
    round_rect(301,top,3,107,RGB(0xd9dfdf));
    fill(301,top+first*107/AREAS,3,CHART_ROWS*107/AREAS,LAGOON);
    fill(188,168,111,1,RGB(0xeadfca));
    for(int i=0;i<5;i++) {
        fill(190+i,176-i,1,i*2+1,LAGOON);
        fill(298-i,176-i,1,i*2+1,LAGOON);
    }
    snprintf(n,sizeof(n),"DISTRICT %d/%d",district+1,DISTRICTS);
    chart_label(244-3*(int)strlen(n),173,n,LAGOON,1);
}

static void draw_map(const Game *g,surface_t *surface,bool travelling) {
    int district=shores[g->selection].district;
    chart_page(surface,district);
    if(!chart)return;
    fb=CachedAddr(surface->buffer);
    chart_header(g);
    chart_compass(CHART_X+14,CHART_Y+14);
    for(int i=0;i<AREAS;i++) {
        if(i==g->selection || shores[i].district!=district)continue;
        chart_marker(landing[i][0]+.5f,landing[i][1]+.5f,false,false);
    }
    chart_marker(landing[g->selection][0]+.5f,landing[g->selection][1]+.5f,true,false);
    if(district==g->district)chart_marker(g->x,g->z,false,true);
    chart_list(g,district);
    chart_disc(19,195,3,CORAL);
    chart_label(26,192,"YOU",INK,1);
    diamond(56,195,4,INK);diamond(56,195,3,SELECTED);
    chart_label(64,192,"GOAL",INK,1);
    char line[32];
    snprintf(line,sizeof(line),"FINDS %02d/%02d",g->found,finds);
    chart_label(92,192,line,LAGOON,1);
    chart_label(174,192,"C-L TIME",INK,1);
    const char *music=g->mute_music?"C-R MUSIC OFF":g->mount.kind!=RIDE_BOARD?
        "C-R MUSIC ON":g->area_on_board?"C-R AREA BGM":"C-R SKATE BGM";
    chart_label(227,192,music,LAGOON,1);
    round_rect(12,204,296,23,TAB);
    if(travelling) {
        chart_label(127,212,"ARRIVING...",SUN,1);
    } else {
        bool locked=chart_locked(g,g->selection);
        chart_key(25,"A","GO",locked?RGB(0x617085):RGB(0x2e69c1));
        chart_key(65,"B","BACK",RGB(0x108966));
        chart_key(116,"L","SAVE",RGB(0x5c6881));
        chart_key(167,"Z","PC",RGB(0x685bac));
        chart_c(207,1,"TEAM");
        chart_c(261,-1,"BAG");
    }
    data_cache_writeback_invalidate_all();
    fb=surface->buffer;
}
