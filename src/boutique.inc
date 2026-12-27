// The left-hand rack is 161 pixels wide, leaving the fitting stage uncovered.
#include "boutique.h"

#define SHOP_TEAL RGB(0x07585d)
#define SHOP_DARK RGB(0x143e49)
#define SHOP_PAPER RGB(0xfff8df)
#define SHOP_LINE RGB(0xdaceac)
#define SHOP_STITCH RGB(0xaadbc7)
#define SHOP_RED RGB(0xb23635)

static void citrus_mark(int x,int y) {
    for(int j=-7;j<=7;j++) {
        int w=abs(j)>5?4:abs(j)>3?6:7;
        fill(x-w,y+j,2*w+1,1,j>3?RGB(0xe46826):RGB(0xffa62f));
    }
    fill(x-5,y-4,3,2,SHOP_PAPER);fill(x-6,y-2,2,2,SHOP_PAPER);
    fill(x+3,y+2,2,1,RGB(0xe46826));fill(x,y+4,1,1,RGB(0xbb4323));
    fill(x,y-9,2,4,SHOP_DARK);
    for(int j=0;j<5;j++)fill(x+5-j,y-11+j,6-abs(j-2),1,j<3?MINT:RGB(0x52bc7b));
}

static void boutique_header(uint32_t money) {
    fill(0,0,320,29,SHOP_TEAL);
    fill(0,0,320,3,GILT);
    citrus_mark(21,17);
    ui_left(37,10,"Citrus Boutique",SHOP_TEAL,PAGE,true);
    char cash[16];
    snprintf(cash,sizeof(cash),"$%u",(unsigned)money);
    round_rect(221,6,88,20,SHOP_DARK);
    ui_right(300,10,cash,SHOP_DARK,GILT,true);
    // Scalloped sunshade, with a separate shaded hem on each fold.
    for(int i=0;i<20;i++) {
        int x=16*i;
        uint16_t bg=i&1?SHOP_PAPER:RGB(0xfa7555);
        uint16_t hem=i&1?RGB(0xe8ce93):SHOP_RED;
        fill(x,29,16,4,bg);fill(x+1,33,14,2,bg);
        fill(x+3,35,10,2,hem);fill(x+6,37,4,1,hem);
    }
}

// Two-colour shirt swatches. The narrow white placket, sailor collar,
// belt and red chest marks stay distinct on the small native display.
static void outfit_swatch(int x,int y,unsigned id,uint16_t bg) {
    static const uint16_t cloth[OUTFIT_COUNT][2]={
        [OUTFIT_BASE]={RGB(0xf57931),RGB(0xffecae)},
        [OUTFIT_SEIFUKU]={PAGE,RGB(0x28346b)},
        [OUTFIT_SANTA]={RGB(0xe32e41),PAGE},
        [OUTFIT_INDIGO]={RGB(0x5e58c4),RGB(0xfaeaca)},
        [OUTFIT_ROCKET]={RGB(0x33304c),RGB(0xf04a45)},
        [OUTFIT_ROCKET_WHITE]={PAGE,RGB(0xe03546)},
        [OUTFIT_LAGOON]={RGB(0x23cbbe),RGB(0x11616b)},
        [OUTFIT_BLOSSOM]={RGB(0xff86ac),RGB(0x973f69)},
        [OUTFIT_CITRUS]={RGB(0xffe460),RGB(0x428249)},
        [OUTFIT_MIDNIGHT]={RGB(0x383666),RGB(0xbbabff)}
    };
    uint16_t body=cloth[id][0],trim=cloth[id][1];
    fill(x+3,y,10,14,SHOP_DARK);fill(x+1,y+1,14,6,SHOP_DARK);fill(x,y+3,16,4,SHOP_DARK);
    fill(x+4,y+1,8,12,body);fill(x+2,y+2,12,4,body);fill(x+1,y+4,14,2,body);
    fill(x+6,y,4,1,bg);fill(x+6,y+1,4,1,SHOP_DARK);
    fill(x+2,y+5,2,1,trim);fill(x+12,y+5,2,1,trim);
    if(id==OUTFIT_ROCKET || id==OUTFIT_ROCKET_WHITE) {
        fill(x+6,y+4,1,6,trim);fill(x+7,y+4,2,1,trim);fill(x+9,y+5,1,2,trim);
        fill(x+7,y+7,2,1,trim);fill(x+8,y+8,1,1,trim);fill(x+9,y+9,1,1,trim);
    } else {
        fill(x+5,y+1,1,2,trim);fill(x+10,y+1,1,2,trim);
        fill(x+6,y+3,4,1,trim);fill(x+4,y+11,8,2,trim);
        if(id==OUTFIT_SEIFUKU)fill(x+7,y+4,2,4,SHOP_RED);
        if(id==OUTFIT_SANTA) {
            fill(x+7,y+3,2,8,trim);fill(x+4,y+8,8,2,INK);fill(x+7,y+8,2,2,GILT);
        }
    }
}

static void outfit_label(char buf[16],const Wardrobe *w,unsigned id) {
    if(id==w->equipped)strcpy(buf,"Wearing");
    else if(wardrobe_owns(w,id))strcpy(buf,"Owned");
    else snprintf(buf,16,"$%u",(unsigned)outfit_tags[id].price);
}
static void boutique_rack(const Boutique *b,const Wardrobe *w) {
    uint8_t ids[OUTFIT_COUNT];
    int n=boutique_items(b,w,ids),row=0;
    while(row<n && ids[row]!=b->selected)row++;
    int first=row-2;
    if(first>n-BOUTIQUE_ROWS)first=n-BOUTIQUE_ROWS;
    if(first<0)first=0;
    round_rect(9,42,162,167,SHOP_DARK);
    round_rect(11,44,158,163,SHOP_PAPER);
    round_rect(13,46,154,20,SHOP_TEAL);
    ui_button(25,50,'Z',SHOP_TEAL,SHOP_PAPER);
    ui_left(40,50,"Shop",SHOP_TEAL,b->closet?SHOP_STITCH:GILT,true);
    fill(79,51,1,10,SHOP_STITCH);
    ui_left(90,50,"Wardrobe",SHOP_TEAL,b->closet?GILT:SHOP_STITCH,true);
    for(int i=0;i<BOUTIQUE_ROWS && first+i<n;i++) {
        int id=ids[first+i],y=69+24*i;
        uint16_t bg=first+i==row?GILT:SHOP_PAPER;
        if(bg==GILT) {
            round_rect(14,y,148,23,bg);
            choice_cursor(6,y+11);
        } else if(i && row!=first+i-1)fill(20,y-1,136,1,SHOP_LINE);
        outfit_swatch(18,y+4,id,bg);
        char tag[16];
        outfit_label(tag,w,id);
        int room=156-39-3-text_width(tag,false);
        const char *name=outfit_tags[id].name;
        bool big=text_width(name,true)<=room;
        ui_left(39,y+(big?5:7),name,bg,TYPE,big);
        ui_right(156,y+7,tag,bg,wardrobe_owns(w,id)?SHOP_TEAL:SHOP_DARK,false);
    }
    if(n>BOUTIQUE_ROWS) {
        int h=118*BOUTIQUE_ROWS/n;
        fill(164,69,2,118,SHOP_LINE);
        fill(164,69+first*(118-h)/(n-BOUTIQUE_ROWS),2,h,SHOP_TEAL);
    }
    char position[24];
    snprintf(position,sizeof(position),"%d / %d",row+1,n);
    fill(19,190,141,1,SHOP_LINE);
    ui_center(90,194,position,SHOP_PAPER,SHOP_TEAL,false);
    for(int i=0;i<4;i++) {
        fill(53-i,196+i,2*i+1,1,SHOP_TEAL);
        fill(126-i,200-i,2*i+1,1,SHOP_TEAL);
    }
}

static void boutique_counter(const Boutique *b,uint32_t wallet) {
    const OutfitTag *tag=outfit_tags+b->selected;
    bool ask=b->screen==BOUTIQUE_BUY,shortfall=b->screen==BOUTIQUE_SHORT;
    uint16_t ink=shortfall?SHOP_RED:SHOP_TEAL;
    round_rect(9,56,162,139,SHOP_DARK);
    round_rect(11,58,158,135,SHOP_PAPER);
    round_rect(13,60,154,22,ink);
    ui_center(90,65,ask?"Buy this outfit?":shortfall?"Not enough money.":"Added to wardrobe!",ink,PAGE,true);
    outfit_swatch(21,92,b->selected,SHOP_PAPER);
    ui_left(43,93,tag->name,SHOP_PAPER,TYPE,true);
    char value[24];
    snprintf(value,sizeof(value),"$%u",(unsigned)tag->price);
    ui_left(22,116,"Price",SHOP_PAPER,SHOP_DARK,false);
    ui_right(157,115,value,SHOP_PAPER,SHOP_DARK,true);
    for(int i=0;i<23;i++)fill(22+6*i,133,4,1,SHOP_LINE);
    if(ask || shortfall) {
        snprintf(value,sizeof(value),"$%u",(unsigned)(ask?wallet-tag->price:tag->price-wallet));
        ui_left(22,144,ask?"Money left":"Still needed",SHOP_PAPER,ink,true);
        ui_right(157,144,value,SHOP_PAPER,ink,true);
    } else ui_center(90,144,"Wear it now?",SHOP_PAPER,ink,true);
    if(shortfall)ui_center(90,172,"Try another outfit.",SHOP_PAPER,SHOP_DARK,false);
    else {
        ui_button(34,170,'A',SHOP_PAPER,SHOP_TEAL);
        ui_left(46,172,ask?"Buy":"Wear",SHOP_PAPER,SHOP_DARK,false);
        ui_button(98,170,'B',SHOP_PAPER,SHOP_RED);
        ui_left(110,172,ask?"Cancel":"Later",SHOP_PAPER,SHOP_DARK,false);
    }
}
static void boutique_controls(const Boutique *b,const Wardrobe *w) {
    fill(0,213,320,27,SHOP_TEAL);fill(0,213,320,2,GILT);
    bool rack=b->screen==BOUTIQUE_RACK,look=b->screen==BOUTIQUE_LOOK;
    if(b->screen==BOUTIQUE_LEAVE) {
        ui_button(30,221,'A',SHOP_TEAL,GILT);
        ui_left(43,222,"Shop again",SHOP_TEAL,PAGE,true);
        ui_button(166,221,'Z',SHOP_TEAL,SHOP_PAPER);
        ui_left(179,222,"Refill test wallet",SHOP_TEAL,PAGE,true);
    } else if(rack || look) {
        ui_button(16,221,'L',SHOP_TEAL,SHOP_PAPER);ui_button(32,221,'R',SHOP_TEAL,SHOP_PAPER);
        ui_left(44,223,"Turn",SHOP_TEAL,PAGE,false);
        round_rect(84,221,37,12,SHOP_PAPER);
        ui_center(103,223,"Start",SHOP_PAPER,SHOP_TEAL,false);
        ui_left(127,223,look?"List":"View",SHOP_TEAL,PAGE,false);
        ui_button(177,221,'A',SHOP_TEAL,GILT);
        const char *action=b->selected==w->equipped?"Pose":
                           wardrobe_owns(w,b->selected)?"Wear":"Buy";
        ui_left(189,223,action,SHOP_TEAL,PAGE,false);
        ui_button(249,221,'B',SHOP_TEAL,SHOP_PAPER);
        ui_left(261,223,rack?"Leave":"Back",SHOP_TEAL,PAGE,false);
    } else if(b->screen==BOUTIQUE_SHORT) {
        ui_button(131,221,'B',SHOP_TEAL,SHOP_PAPER);
        ui_left(144,223,"Back",SHOP_TEAL,PAGE,false);
    } else {
        unsigned owned=0;
        for(int i=0;i<OUTFIT_COUNT;i++)owned+=wardrobe_owns(w,i);
        char total[48];
        snprintf(total,sizeof(total),"Outfits in your wardrobe    %u / %d",owned,OUTFIT_COUNT);
        ui_center(160,222,total,SHOP_TEAL,PAGE,true);
    }
}
void boutique_hud(surface_t *frame,const Boutique *b,const Wardrobe *w,uint32_t wallet) {
    fb=frame->buffer;
    boutique_header(wallet);
    if(b->screen==BOUTIQUE_RACK)boutique_rack(b,w);
    else if(b->screen==BOUTIQUE_LOOK || b->screen==BOUTIQUE_LEAVE) {
        char tag[16];
        outfit_label(tag,w,b->selected);
        round_rect(10,47,107,40,SHOP_DARK);
        ui_left(18,54,outfit_tags[b->selected].name,SHOP_DARK,PAGE,true);
        ui_left(18,71,tag,SHOP_DARK,GILT,false);
    } else boutique_counter(b,wallet);
    boutique_controls(b,w);
}
