// Keep the race clock and progress at the top. The two lanes show the
// true lead even when the chase camera keeps both riders in the shot.
static void wave_clock(int right,int y,unsigned time,uint16_t colour,bool large) {
    char line[14];
    snprintf(line,sizeof(line),"%u:%02u.%02u",time/6000,time/100%60,time%100);
    ui_right(right,y,line,DEEP,colour,large);
}
static void wave_guide(const WaveRace *r) {
    round_rect(136,30,174,178,DEEP);
    round_rect(138,32,170,174,MINT);
    round_rect(139,33,168,172,DEEP);
    ui_center(223,42,"Wave Race",DEEP,CREAM,true);
    fill(140,61,166,96,PAGE);
    ui_button(155,69,'A',TYPE,GILT);
    ui_left(169,71,"Jump at a crest",PAGE,TYPE,false);
    ui_button(155,89,'+',TYPE,PALE);
    ui_left(169,91,"Flick to dive in midair",PAGE,TYPE,false);
    ui_button(155,109,'B',PAGE,LAGOON);
    ui_left(169,111,"Ice Beam at 8 PP",PAGE,TYPE,false);
    ui_center(223,135,"START   Stop racing",PAGE,LAGOON,false);
    if(r->best) {
        ui_left(169,163,"Best",DEEP,PALE,false);
        wave_clock(278,163,r->best,MINT,false);
    } else ui_center(223,163,"Each clean dive earns 2 PP",DEEP,MINT,false);
    ui_button(171,183,'A',DEEP,GILT);ui_left(182,185,"Race",DEEP,PAGE,false);
    ui_button(244,183,'B',DEEP,PAGE);ui_left(255,185,"Back",DEEP,PAGE,false);
}
static void wave_result_view(const Trials *t) {
    const WaveRace *r=&t->race;
    int k=r->won?trials_wave_medal(trials_wave_time(r)):0;
    round_rect(149,43,158,154,DEEP);
    round_rect(151,45,154,150,k?trial_inks[k][1]:PALE);
    round_rect(152,46,152,148,DEEP);
    ui_center(228,54,!r->landed?"Stopped":k?"You win!":"Cissy wins!",DEEP,CREAM,true);
    if(k) {
        trial_medal(181,74,k);
        ui_center(244,89,trial_tiers[k],DEEP,trial_inks[k][1],true);
    } else ui_center(228,90,"Wave Race",DEEP,MINT,true);
    fill(162,122,132,1,SKY_INK);
    ui_left(167,129,"Time",DEEP,PALE,false);
    ui_left(167,146,"Best",DEEP,PALE,false);
    if(r->landed)wave_clock(286,129,trials_wave_time(r),PAGE,false);
    else ui_right(286,129,"---",DEEP,PALE,false);
    if(r->best)wave_clock(286,146,r->best,MINT,false);
    else ui_right(286,146,"---",DEEP,PALE,false);
    if(t->timer>=TRIAL_FLASH) {
        ui_button(175,171,'A',DEEP,GILT);ui_left(186,173,"Retry",DEEP,PAGE,false);
        ui_button(246,171,'B',DEEP,PAGE);ui_left(257,173,"Exit",DEEP,PAGE,false);
    }
}
static void wave_lanes(const WaveRace *r) {
    round_rect(12,11,197,24,DEEP);
    round_rect(232,11,76,24,DEEP);
    wave_clock(299,16,trials_wave_time(r),CREAM,true);
    for(int lane=0;lane<2;lane++) {
        int y=18+10*lane;
        int u=(lane?r->distance:r->opponent)*170/(8*WAVE_FINISH);
        uint16_t colour=lane?RGB(0xff963e):MINT;
        fill(22,y-1,172,3,SKY_INK);
        if(u)fill(22,y-1,u,3,colour);
        diamond(22+u,y,4,colour);
        fill(21+u,y-1,3,3,PAGE);
    }
    for(int i=0;i<3;i++)for(int j=0;j<5;j++)if((i+j)%2==0)
        fill(196+3*i,15+3*j,3,3,PAGE);
}
static void wave_view(const Trials *t) {
    const WaveRace *r=&t->race;
    if(t->phase==TRIAL_GUIDE){wave_guide(r);return;}
    if(t->phase==TRIAL_RESULTS){wave_result_view(t);return;}
    if(t->phase==TRIAL_DRAIN) {
        if(t->timer<72) {
            label(108,17,"FINISH",DEEP,3);
            label(108,14,"FINISH",r->won?GILT:PAGE,3);
        }
        return;
    }
    if(t->phase==TRIAL_COUNT) {
        static const char *const digit[]={"GO!","1","2","3"};
        int step=(t->timer-1)/48,x=step?150:126;
        label(x,48,digit[step],DEEP,4);
        label(x,45,digit[step],step?PAGE:GILT,4);
        return;
    }
    wave_lanes(r);
    bool full=r->pp==WAVE_CHARGE;
    round_rect(12,203,121,25,DEEP);
    ui_button(24,209,'B',DEEP,full?GILT:PALE);
    if(full)ui_left(36,211,"Ice Beam",DEEP,GILT,false);
    else ui_left(36,211,"PP",DEEP,PAGE,false);
    for(int i=0;i<8;i++) {
        uint16_t c=i<r->pp?(full?GILT:MINT):SKY_INK;
        int w=full?4:8;
        fill(127-8*w+w*i,211,w-1,9,c);
        if(i<r->pp)fill(127-8*w+w*i,211,w-1,2,PAGE);
    }
    int dx=trials_wave_crest(r->distance>>3);
    bool now=dx>=-WAVE_WINDOW && dx<=WAVE_WINDOW;
    if(r->stunt && !r->trick) {
        round_rect(213,203,95,25,DEEP);
        ui_center(260,209,"Dive!",DEEP,r->jump>12?GILT:PALE,true);
    } else if(!r->jump && dx>=-WAVE_WINDOW && dx<=76) {
        round_rect(213,203,95,25,DEEP);
        ui_button(229,209,'A',DEEP,now?GILT:PALE);
        ui_center(271,209,now?"Jump!":"Ready",DEEP,now?GILT:PAGE,true);
    } else if(r->drag>24 || r->flash || r->boost) {
        round_rect(213,203,95,25,DEEP);
        ui_center(260,209,r->drag?"Splash!":r->flash?(full?"Ready!":"+2 PP"):"Ice Beam",DEEP,
                  r->drag?PALE:r->flash?GILT:MINT,true);
    }
}
