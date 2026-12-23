#include "airways.h"

static void ride_hint(int middle,int y,const char *s,bool active) {
    int wide=text_width(s,false)+18;
    uint16_t bg=active?GILT:INK;
    round_rect(middle-wide/2,y,wide,18,bg);
    ui_center(middle,y+3,s,bg,active?INK:PAPER,false);
}

// A fixed compass rotates the pilot arrow. An amber pip is the nearest
// landing or surface opening. The view can swing without changing north.
static void ride_compass(const Mount *m,bool air) {
    int x=31,y=31;
    for(int j=-16;j<=16;j++) {
        int w=16;
        while(w*w+j*j>263)w--;
        fill(x-w,y+j,2*w+1,1,INK);
        if(w>3 && abs(j)<15)fill(x-w+2,y+j,2*w-3,1,SEA);
    }
    int n=air?SKY_PLACES:m->openings;
    for(int i=0;i<n;i++) {
        if(air && i==ALTERING_CAVE)continue;
        Opening p=air?fly_landing(i):m->opening[i];
        float sx=p.x-m->x,sz=p.z-m->z;
        float r=air?.151f:.332f;
        if(sx*sx+sz*sz>171/(r*r))continue;
        int a=x+(int)lrintf(sx*r),b=y+(int)lrintf(sz*r);
        bool nearby=!air || i==m->place;
        fill(a-1,b-1,3,3,nearby?SUN:MINT);
        if(i>=AREAS && air)fill(a,b,1,1,TANGERINE);
    }
    fill(x-2,y-16,5,2,CORAL);
    float sn=sinf(m->heading),cs=cosf(m->heading);
    for(int i=-2;i<=8;i++) {
        int a=x+(int)lrintf(i*sn),b=y+(int)lrintf(i*cs);
        fill(a-1,b-1,3,3,i>5?SUN:PAPER);
    }
    fill(x-2,y-2,5,5,INK);fill(x-1,y-1,3,3,PAPER);
}

static void hud_excursion(const Game *g) {
    const Mount *m=&g->mount;
    bool air=m->kind==RIDE_FLY;
    bool stop=m->kind==RIDE_COVE || m->kind==RIDE_GLADE;
    if(m->returning) {
        round_rect(30,163,260,58,INK);
        ui_center(160,171,"Return to where you started?",INK,PAPER,true);
        ui_center(160,194,"A   Return       B   Stay",INK,SUN,false);
        return;
    }
    if(stop) {
        if(m->clock<3.6f)ride_hint(160,17,sky_name(m->place),false);
        if(m->alert>0 && m->alert<=2.24f)ride_hint(160,202,m->fruit==3?"Sky Oranges   2 / 2":"Sky Orange found!   1 / 2",true);
        else if(m->hint)ride_hint(160,202,m->hint==1?"A   Pick up":"A   Take off",true);
        return;
    }
    if(m->portrait>.42f)return;
    ride_compass(m,air);
    if(m->clock<5.2f || m->hint || m->alert>0) {
        char location[48];
        if(air)snprintf(location,sizeof(location),"%s",sky_name(m->place));
        else snprintf(location,sizeof(location),"Depth   %d m",(int)fmaxf(1,roundf(-m->y)));
        ride_hint(60+text_width(location,false)/2,22,location,false);
    }
    if(m->alert>0)ride_hint(160,191,air?"Fly closer to land.":"Look for a shaft of light.",false);
    else if(m->hint)ride_hint(160,190,air?"A   Land":"R   Surface",true);
    if(m->clock<5.2f)ride_hint(160,211,"R   Rise     Z   Lower     B   Boost     Start   Return",false);
}
