// Leave the whole cast and the four swim lanes visible. The gauge
// changes color while the fish is pulling, then gives the all clear.
void hud_pond(const Adventure *a,surface_t *surface) {
    fb=surface->buffer;
    const MillsweetPond *p=&a->pond;
    bool hooked=p->phase==POND_HOOK;
    bool fight=hooked && (p->fight&127)<POND_STRUGGLE;
    bool slack=hooked && p->slack>=96;
    if(hooked) {
        round_rect(12,10,131,26,DEEP);
        uint16_t ink=slack || p->tension>72?RGB(0xff7e61):fight?GILT:MINT;
        ui_left(20,11,slack?"Slack!":fight?"Tension":"Reel in!",DEEP,ink,false);
        fill(21,27,113,5,SKY_INK);
        int w=slack?113*p->slack/180:113*p->tension/POND_TENSION;
        if(w)fill(21,27,w,5,ink);
        for(int x=37;x<134;x+=16)fill(x,27,1,5,DEEP);
    }
    if(p->phase==POND_LAND || p->phase==POND_CAST)return;
    round_rect(12,207,296,21,DEEP);
    if(p->phase==POND_AIM) {
        ui_left(22,210,"Left / Right   Aim",DEEP,PAGE,false);
        ui_button(157,209,'A',DEEP,GILT);
        ui_left(169,210,"Cast",DEEP,PAGE,false);
    } else {
        ui_button(26,209,'A',DEEP,fight?GILT:MINT);
        ui_left(39,210,slack?"Reel in now!":fight?"Release while it pulls":"Hold to reel in",DEEP,PAGE,false);
    }
    ui_button(254,209,'B',DEEP,PAGE);
    ui_left(267,210,"Quit",DEEP,PAGE,false);
}
