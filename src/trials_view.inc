// The shooting range shares its medal, colours and names with the Key
// Item. Each three-tile ribbon uses the original mirrored PracticeSprites.
static const char *const trial_tiers[]={"----","Bronze","Silver","Gold","Platinum"};
static const uint16_t trial_inks[][4]={
    {0,RGB(0x214279),RGB(0x214279),RGB(0x395987)},
    {0,RGB(0xffbd6b),RGB(0xce6321),RGB(0x522931)},
    {0,PAGE,RGB(0xadc6e7),RGB(0x425a84)},
    {0,RGB(0xffffa5),RGB(0xffbd10),RGB(0x733908)},
    {0,PAGE,RGB(0x63e7ff),RGB(0x296bc6)}
};
static void trial_medal(int x,int y,int tier) {
    static const uint16_t image[]={
        0x3f0f,0x3bfe,0x3afa,0x0efa,0x0faa,0x03ab,0x03ff,0x00ff,
        0x003f,0x03d5,0x0d6a,0x35a9,0x36a5,0xda55,0xda95,0xdaa5,
        0xda95,0xda5a,0xea6a,0x3aaa,0x3aaa,0x0eaa,0x03ea,0x003f
    };
    for(int j=0;j<24;j++) {
        if(j==8 || j==16)y-=2;
        unsigned row=image[j];
        for(int i=0;i<8;i++,row>>=2)if(row&3) {
            uint16_t col=trial_inks[tier][row&3];
            fill(x+i*2,y+j*2,2,2,col);
            fill(x-2-i*2,y+j*2,2,2,col);
        }
    }
}
static void trial_case_view(const Trials *t) {
    static const char *const games[]={"Shooting Gallery","River Safari","Wave Race","Sled Race",
                                      "Dance Off!","Sushi Go-Round","Pikachu's Beach"};
    uint16_t brass=RGB(0xc67b29),gold=RGB(0xffe784),cloth=RGB(0x102961),rim=RGB(0x639cd6);
    fill(0,0,320,240,RGB(0x081031));
    round_rect(7,6,306,228,brass);
    round_rect(9,8,302,224,gold);
    round_rect(11,10,298,220,cloth);
    for(int x=13;x<307;x+=6) {
        fill(x,13,3,1,brass);
        fill(x,226,3,1,brass);
    }
    for(int i=0;i<2;i++) {
        int x=i?263:57,y=i?124:55;
        diamond(x,33,4,brass);diamond(x,32,3,gold);
        round_rect(x-8,3,16,13,brass);round_rect(x-5,3,10,10,gold);
        fill(x-2,4,4,7,brass);
        int game=t->top+i,k=!game?t->rank:game==2?trials_wave_medal(t->race.best):0;
        round_rect(24,y,272,65,rim);
        round_rect(25,y+1,270,63,SEA);
        round_rect(27,y+3,266,59,cloth);
        fill(94,y+5,1,55,SEA);fill(95,y+5,1,55,rim);
        trial_medal(61,y+11,k);
        ui_left(113,y+14,games[game],cloth,PAGE,true);
        ui_left(113,y+37,trial_tiers[k],cloth,k?trial_inks[k][1]:rim,true);
        if(game==2 && k) {
            unsigned time=t->race.best;
            char line[12];
            snprintf(line,sizeof(line),"%u:%02u.%02u",time/6000,time/100%60,time%100);
            ui_right(272,y+39,line,cloth,MINT,false);
        }
    }
    ui_center(160,27,"Medal Case",cloth,CREAM,true);
    for(int i=0;i<5;i++) {
        fill(41-i,201+i,1+2*i,1,t->top?gold:SEA);
        fill(56-i,207-i,1+2*i,1,t->top<5?gold:SEA);
    }
    ui_left(70,199,"Scroll",cloth,CREAM,true);
    ui_button(228,199,'B',cloth,CREAM);
    ui_left(240,199,"Back",cloth,CREAM,true);
}

static void trial_guide(void) {
    round_rect(87,24,214,152,DEEP);
    round_rect(89,26,210,148,PAGE);
    round_rect(90,27,208,146,DEEP);
    ui_center(194,36,"Shooting Gallery",DEEP,CREAM,true);
    fill(91,56,206,72,PAGE);
    static const char *const controls[]={"Stick / D-pad","A","START"};
    static const char *const actions[]={"Aim","Water Gun","Finish early"};
    for(int i=0;i<3;i++) {
        int y=65+22*i;
        ui_center(142,y,controls[i],PAGE,LAGOON,false);
        ui_left(196,y-1,actions[i],PAGE,TYPE,true);
    }
    ui_center(194,133,"Hit the cans and flying plates!",DEEP,MINT,false);
    ui_button(136,151,'A',DEEP,GILT);ui_left(149,153,"Play",DEEP,PAGE,false);
    ui_button(214,151,'B',DEEP,PAGE);ui_left(227,153,"Back",DEEP,PAGE,false);
}
static void trial_sight(const Trials *t) {
    int x=32+(t->aim.x*8+2)/5,y=4+(t->aim.y*8+2)/5;
    // Leave the centre hollow so the target's pose remains visible.
    static const uint8_t arc[]={12,12,12,12,11,11,10,10,9,8};
    for(int k=0;k<2;k++)for(int u=-1;u<=1;u+=2)for(int v=-1;v<=1;v+=2) {
        uint16_t c=!k?RGB(0x101021):t->grip?PAGE:GILT;
        int off=2-k;
        for(int j=4;j<10;j++) {
            fill(x+u*arc[j]-off,y+v*j-off,off*2,off*2,c);
            fill(x+u*j-off,y+v*arc[j]-off,off*2,off*2,c);
        }
        fill(x-off,y+v*11-off-2,2*off,2*off+4,c);
        fill(x+u*11-off-2,y-off,2*off+4,2*off,c);
    }
    fill(x-1,y-1,2,2,PAGE);
}
#include "wave_view.inc"

static void trials_view(const Adventure *a,const Game *g) {
    (void)g;
    const Trials *t=&a->trials;
    if(t->show_case){trial_case_view(t);return;}
    if(t->racing){wave_view(t);return;}
    if(t->phase==TRIAL_GUIDE){trial_guide();return;}
    char line[24];
    bool result=t->phase==TRIAL_RESULTS;
    round_rect(121,158,186,68,DEEP);
    round_rect(123,160,182,64,MINT);
    round_rect(124,161,180,62,DEEP);
    if(result) {
        snprintf(line,sizeof(line),"%d / 45",t->hits);
        ui_left(140,171,"Hits",DEEP,PALE,true);
        ui_right(286,171,line,DEEP,CREAM,true);
        int k=trials_medal(t->hits);
        round_rect(80,40,160,90,DEEP);
        round_rect(82,42,156,86,PAGE);
        round_rect(83,43,154,84,DEEP);
        if(k) {
            trial_medal(160,51,k);
            snprintf(line,sizeof(line),"%s Medal",trial_tiers[k]);
            ui_center(160,106,line,DEEP,trial_inks[k][1],true);
        } else ui_center(160,80,"Good try!",DEEP,CREAM,true);
        if(t->timer>=TRIAL_FLASH+(k==4?TRIAL_EVOLVE:0)) {
            ui_button(146,199,'A',DEEP,GILT);ui_left(158,200,"Retry",DEEP,PAGE,false);
            ui_button(225,199,'B',DEEP,PAGE);ui_left(237,200,"Cancel",DEEP,PAGE,false);
        } else if(k==4)ui_center(214,199,"Perfect!",DEEP,MINT,true);
        return;
    }
    static const char *const captions[]={"Round","Shots","Hits"};
    for(int i=0;i<3;i++) {
        int x=154+60*i;
        ui_center(x,171,captions[i],DEEP,PALE,false);
        if(i)fill(x-30,173,1,36,SKY_INK);
        if(i==2)snprintf(line,sizeof(line),"%d / 45",t->hits);
        else snprintf(line,sizeof(line),"%d",i?t->shots:t->round+1);
        ui_center(x,193,line,DEEP,i==1?GILT:i?MINT:PAGE,true);
    }
    trial_sight(t);
    if(t->phase==TRIAL_COUNT) {
        static const char *const words[]={"GO!","1","2","3"};
        int step=(t->timer-1)/48;
        int x=step?150:126;
        label(x,57,words[step],INK,4);
        label(x,54,words[step],step?PAGE:GILT,4);
    }
}
