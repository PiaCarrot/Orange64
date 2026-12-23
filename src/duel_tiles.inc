// Compact nameplates and command tiles for the 320 x 240 battle field.
// Rasterize on a menu change. Opaque texels and the terrain window's
// one-bit cutouts can then be copied by the RDP without blending each frame.
#define SLATE RGB(0x232e46)
#define BUTTON RGB(0x17243b)
#define GOLDEN RGB(0xffd422)

static void outlined_label(int x,int y,const char *s,bool large,uint16_t ink) {
    // One pass over the glyph masks leaves a 1 px keyline. This works
    // over either the open sky or the alternating columns of an HP bar.
    int cursor=x,base=y+(large?10:8);
    for(const char *c=s;*c;c++) {
        char letter=*c;
        if((unsigned char)letter==0xc3 && (unsigned char)c[1]==0xa9) {letter=127;c++;}
        const Glyph *g=glyph(letter,large);
        const uint8_t *mask=(const uint8_t *)dialogue_font+g->offset;
        int u=cursor+g->left,v=base+g->top;
        if(u>=1 && u+g->w<320 && v>=1 && v+g->h<232) {
            for(int j=0;j<g->h;j++) {
                uint16_t *p=fb+(v+j)*320+u;
                for(int i=0;i<g->w;i++)if(coverage(mask,j*g->w+i)>=5) {
                    p[i-1]=p[i+1]=p[i-320]=p[i+320]=MARINE;
                }
            }
        }
        cursor+=g->advance;
    }
    ui_left(x,y,s,MARINE,ink,large);
}
#include "duel_glass.inc"

enum { TEAM_WIDTH=11, TEAM_GAP=1, PLATE_PAD=3, MENU_END=310 };
static void roster_dots(const Party *party,int edge,int top,bool pair,bool enemy) {
    if(!party)return;
    // Mirror a single strip around the adjacent edge of the status card.
    int step=pair?8:9;
    int x=edge+(enemy?TEAM_GAP+TEAM_WIDTH/2:-TEAM_GAP-TEAM_WIDTH/2-1);
    int y=top+4;
    glass_plate(x-TEAM_WIDTH/2,y-5,TEAM_WIDTH,step*5+11);
    for(int i=0;i<PARTY_CAPACITY;i++,y+=step) {
        const PartyMon *m=party_peek(party,i);
        if(m)small_ball(x,y,m->bytes[PM_HP] || m->bytes[PM_HP+1]);
        else {
            fill(x-2,y-1,5,3,MARINE);
            fill(x-1,y-2,3,5,MARINE);
        }
    }
}
static void gender_disc(int x,int y,bool female) {
    uint16_t base=female?RGB(0xdb4259):RGB(0x2474ce);
    for(int n=-6;n<=6;n++) {
        int w=abs(n)==6?2:abs(n)==5?3:abs(n)==4?4:abs(n)>2?5:6;
        fill(x+6-w,y+6+n,2*w+1,1,base);
    }
    x+=female?3:2;
    y+=2;
    if(female) {
        fill(x+2,y+4,1,6,PAGE);fill(x,y+7,5,1,PAGE);
    } else {
        fill(x+5,y,4,1,PAGE);fill(x+8,y,1,4,PAGE);
        fill(x+6,y+1,2,2,PAGE);fill(x+5,y+2,2,2,PAGE);
        y+=3;
    }
    fill(x+1,y,4,1,PAGE);fill(x,y+1,1,4,PAGE);
    fill(x+5,y+1,1,4,PAGE);fill(x+1,y+5,4,1,PAGE);
}
static void level_tab(const BattleMon *m,int x,int y) {
    const char *tag=pack_status(m);
    uint16_t bg=BUTTON,ink=PAGE;
    char level[16];
    if(!*tag) {
        snprintf(level,sizeof(level),"Lv. %d",m->level);
        tag=level;
    } else if(!m->hp)bg=RGB(0x93354b);
    else if(m->status&BS_SLEEP)bg=RGB(0x626890);
    else if(m->status&(BS_POISON|BS_TOXIC))bg=RGB(0x9c40ac);
    else if(m->status&BS_BURN)bg=RGB(0xd34e20);
    else if(m->status&BS_FREEZE) {bg=RGB(0x7fe6ff);ink=MARINE;}
    else {bg=GOLDEN;ink=MARINE;}
    round_rect(x,y,45,13,bg);
    ui_center(x+22,y+2,tag,bg,ink,false);
}
static void status_panel(const Duel *d,int side) {
    const Battle *b=&d->battle;
    const PartyMon *raw=duel_appearance(d,side);
    BattleMon m;
    duel_health(d,side,&m);
    if(!raw || !m.species)return;
    char name[PARTY_NAME_SIZE],hp[20];
    party_name(raw,name);
    bool duo=b->doubles,enemy=side&1;
    bool focus=duo && b->phase==BATTLE_CHOICE && side==(d->aiming?d->target:b->chooser);
    bool active=d->aiming && (d->targets&(1<<side));
    // Match the player's nameplate in trainer battles. A wild PokÃ©mon
    // needs neither a party strip nor the extra room for a large meter.
    bool team=b->trainer && b->enemy;
    bool wild=enemy && !team;
    int w=duo?68:wild?76:85;
    int right=team?MENU_END-TEAM_WIDTH-TEAM_GAP:MENU_END;
    int x=enemy?right-w-PLATE_PAD-(side==1 && duo && d->visible[3]?76:0):side==0?22:98;
    int top=enemy?7:duo?164:173;
    int y=top+2;
    int h=wild?41:duo?48:55;
    glass_plate(x-PLATE_PAD,top,w+2*PLATE_PAD,h);
    if(focus || active)plate_edge(x-PLATE_PAD,top,w+2*PLATE_PAD,h,focus?GOLDEN:MINT);
    // Keep the level visible in the same spot when the ailment cycles.
    BattleMon header=m;
    if(m.hp && ((int)(d->clock*.75f)&1))header.status=0;
    level_tab(&header,x,y);
    if(bd_species(m.species)->gender!=255)
        gender_disc(x+47,y,(raw->bytes[PM_FORM]&PARTY_FEMALE)!=0);
    if(duel_shiny(d,side))diamond(x-1,y+1,3,GILT);
    if(duel_mega_badge(d,side))
        mega_badge(d,side,x+(duo?61:wild?62:64),y+(duo?3:-1),duo?1:2);
    member_name(x,y+(duo?14:15),w,name,SLATE,PAGE);
    int line=y+(duo?26:29)+(enemy && team?2:0);
    if(!duo)fill(x-1,line-1,w+2,wild?9:16,PAGE);
    ribbed(x,line,w,wild?7:14,m.hp,m.max_hp,false);
    if(!enemy) {
        snprintf(hp,sizeof(hp),"%d/%d",m.hp,m.max_hp);
        outlined_label(x+w-4-text_width(hp,false),line+3,hp,false,PAGE);
        xp_meter(x,line+(duo?14:17),w,&m);
        if(!side || !d->visible[0])roster_dots(b->party,22-PLATE_PAD,top,duo,false);
    } else if(team && (side==1 || !d->visible[1])) {
        roster_dots(b->enemy,right,top,duo,true);
    }
}
#include "field_badges.inc"
static void field_icon(int id,int x,int y) {
    const uint16_t *pen=field_badges[id].pen;
    for(int j=0;j<16;j++) {
        uint16_t *p=fb+(y+j)*320+x;
        for(int k=0;k<8;k++) {
            unsigned pair=field_badges[id].pixels[j][k];
            p[2*k]=pen[pair>>4];
            p[2*k+1]=pen[pair&15];
        }
    }
}

static void pick_arrow(int x,int y) {
    // Open green and gold triangle. Keep the underlying menu visible.
    for(int j=0;j<13;j++) {
        int r=(12-j)*3/5,inner=r-3;
        uint16_t c=j<3?RGB(0xffff4a):j<6?RGB(0xb8ff51):j<9?RGB(0x71f388):RGB(0x37d5e0);
        fill(x+j,y+r,1,2,MARINE);
        fill(x+j,y-r-1,1,1,MARINE);
        if(j<3 || inner<=0)fill(x+j,y-r,1,r*2+1,c);
        else {
            fill(x+j,y-r,1,3,c);
            fill(x+j,y+r-2,1,3,c);
        }
    }
    fill(x-1,y-7,1,16,MARINE);
}
static void command_bar(int y,bool on,const char *name,int symbol) {
    int x=218;
    uint16_t bg=on?GOLDEN:SLATE;
    if(on)round_rect(x,y,92,21,bg);
    else glass_plate(x,y,92,21);
    if(on) {
        // Quiet, cropped ball watermark in the corner.
        for(int j=-9;j<=9;j++)for(int i=-11;i<=8;i++) {
            int r=i*i+j*j;
            if((r<95 && r>21 && abs(j-i/2)>1) || r<8)
                fb[(y+10+j)*320+x+81+i]=RGB(0xffe03c);
        }
    }
    fill(x+3,y+1,18,18,on?PAGE:RGB(0x4a5b72));
    field_icon(symbol,x+4,y+2);
    ui_left(x+26,y+5,name,bg,on?MARINE:PAGE,true);
    if(on)pick_arrow(x-9,y+10);
}

static const char *effect_scale(int f) {
    return f==0?"0x":f<5?"1/4x":f<10?"1/2x":f==10?"1x":f==20?"2x":"4x";
}
static void matchup_hint(int x,int y,int left,int right,uint16_t bg,uint16_t ink) {
    if(left<0)left=right;
    if(left<0)return;
    if(right>=0 && left!=right) {
        char label[22];
        snprintf(label,sizeof(label),"%s  /  %s",effect_scale(left),effect_scale(right));
        ui_left(x+1,y,label,bg,ink,false);
        return;
    }
    int v=y+4;
    if(!left) {
        for(int j=-3;j<=3;j++) {
            fill(x+4+j,v+j,1,1,ink);fill(x+4+j,v-j,1,1,ink);
        }
    } else {
        fill(x+2,v-3,5,1,ink);fill(x+2,v+3,5,1,ink);
        fill(x+1,v-2,1,5,ink);fill(x+7,v-2,1,5,ink);
        if(left>10)fill(x+3,v-1,3,3,ink);
        if(left<10)fill(x+2,v,5,1,ink);
    }
    const char *text=!left?"No effect":left<10?"Resisted":left>10?"Super effective":"Effective";
    ui_left(x+11,y,text,bg,ink,false);
}
enum { MOVE_BOTTOM=203, MOVE_STEP=26 };
static void technique_bar(const Duel *d,int slot,int y,bool on,const BdMove *mv,const char *pp) {
    const Battle *b=&d->battle;
    bool learn=b->phase==BATTLE_LEARN_REQUIRED;
    int x=182,w=128;
    uint16_t bg=on?GOLDEN:SLATE,ink=on?MARINE:PAGE;
    if(on)round_rect(x,y,w,MOVE_STEP-1,bg);
    else glass_plate(x,y,w,MOVE_STEP-1);
    int type=learn?mv->type:battle_move_type(b,b->chooser,mv->id);
    const TypeArt *art=type_emblem(type<0?mv->type:type);
    if(art)type_mark(art,x+3,y+1,art->pen);
    else {
        fill(x+3,y+1,14,14,BUTTON);
        ui_center(x+10,y+2,"?",BUTTON,PAGE,true);
    }
    // One size, one origin and one baseline for every attack name.
    ui_left(x+21,y+2,mv->name,bg,ink,true);
    uint16_t stripe=on?BUTTON:RGB(0x465771);
    fill(x+w-39,y+13,37,12,stripe);
    ui_right(x+w-4,y+15,pp,stripe,PAGE,false);
    uint16_t second=on?MARINE:RGB(0xc5d4ee);
    if(learn)ui_left(x+5,y+15,move_class(mv),bg,second,false);
    else if(slot>=0 && !battle_can_choose(b,BATTLE_MOVE,slot)) {
        const char *why=b->mon[b->chooser].pp[slot]?"Unavailable":"No PP left";
        ui_left(x+5,y+15,why,bg,on?MARINE:RGB(0xffab92),false);
    } else {
        int a=battle_matchup(b,b->chooser,1,mv->id);
        int c=b->doubles?battle_matchup(b,b->chooser,3,mv->id):-1;
        matchup_hint(x+2,y+15,a,c,bg,second);
    }
    if(on)pick_arrow(x-9,y+13);
}

// C-Up is part of the list it describes. The edge echoes the slanted
// keycap on the reference, with the N64 button name kept at full width.
static void command_keys(const Duel *d,int top) {
    const Battle *b=&d->battle;
    int x=d->choosing?196:218,y=top-19;
    glass_plate(x+13,y,MENU_END-x-13,17);
    for(int j=0;j<17;j++) {
        int dx=(16-j)/2;
        fill(x+dx,y+j,39,1,BUTTON);
        fill(x+dx+39,y+j,1,1,RGB(0x65758c));
        // An inked ball in the right margin stays behind the lettering.
        int v=j-8;
        for(int i=-7;i<=7;i++) {
            int r=i*i+v*v;
            if((r>=14 && r<49 && abs(v)>1) || r<5)
                fb[(y+j)*320+MENU_END-10+i]=RGB(0x47566e);
        }
    }
    ui_left(x+11,y+4,"C-Up",BUTTON,GILT,false);
    ui_center(x+(d->choosing?71:60),y+4,d->choosing?"Move Info":"Info",SLATE,PAGE,false);
    if(battle_can_mega(b,b->chooser) && (d->choosing || d->mega))prompt_ink(d);
}
