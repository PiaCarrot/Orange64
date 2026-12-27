#include "deep.h"

static void ride_hint(int middle,int y,const char *s,bool active) {
    int wide=text_width(s,false)+18;
    uint16_t bg=active?GILT:INK;
    round_rect(middle-wide/2,y,wide,18,bg);
    ui_center(middle,y+3,s,bg,active?INK:PAPER,false);
}

// A fixed compass rotates the pilot arrow. An amber pip is the nearest
// landing or surface opening. The view can swing without changing north.
static void ride_compass(const Mount *m,bool air,const FieldVisits *visited) {
    int x=31,y=31;
    for(int j=-16;j<=16;j++) {
        int w=16;
        while(w*w+j*j>263)w--;
        fill(x-w,y+j,2*w+1,1,INK);
        if(w>3 && abs(j)<15)fill(x-w+2,y+j,2*w-3,1,SEA);
    }
    if(!air) {
        // A tiny plan of the nearby passage stays north-up. Amber is
        // the tunnel, pale turquoise is daylight, and green is kelp.
        int u=deep_i(m->place,m->x),v=deep_j(m->place,m->z);
        for(int j=-6;j<=6;j++)for(int i=-6;i<=6;i++) {
            if(i*i+j*j>38)continue;
            char c=dive_cell(m->place,u+i,v+j);
            if(c=='=')continue;
            uint16_t color=deep_wall(c)?INK:c=='j'?MINT:c=='g'?RGB(0x1ea57d):SUN;
            fill(x+2*i-1,y+2*j-1,2,2,color);
        }
        for(int k=0;k<DIVE_SITES;k++)if(deep_active(m,k) && !dive_sites[k].hidden) {
            int i=dive_sites[k].col-u,j=dive_sites[k].row-v;
            if(i*i+j*j<=38)fill(x+2*i-1,y+2*j-1,3,3,dive_sites[k].item?CORAL:SUN);
        }
    }
    else for(int i=0;i<SKY_PLACES;i++) {
        if(!sky_waypoint(i))continue;
        Opening p=fly_landing(i);
        float sx=p.x-m->x,sz=p.z-m->z;
        float r=.151f;
        if(sx*sx+sz*sz>171/(r*r))continue;
        int a=x+(int)lrintf(sx*r),b=y+(int)lrintf(sz*r);
        bool nearby=i==m->place;
        fill(a-1,b-1,3,3,nearby?SUN:MINT);
        if(!sky_landable(visited,i))fill(a,b,1,1,SEA);
        else if(sky_clearing(i) && !(m->fruit&clearings[i-AREAS].fruit))fill(a,b,1,1,TANGERINE);
    }
    fill(x-2,y-16,5,2,CORAL);
    float sn=sinf(m->heading),cs=cosf(m->heading);
    for(int i=-2;i<=8;i++) {
        int a=x+(int)lrintf(i*sn),b=y+(int)lrintf(i*cs);
        fill(a-1,b-1,3,3,i>5?SUN:PAPER);
    }
    fill(x-2,y-2,5,5,INK);fill(x-1,y-1,3,3,PAPER);
}

static const char *deep_name(int area) {
    switch(area) {
    case ROUTE55:return "Route 55 Reef";
    case ROUTE56_WEST:return "Route 56 West Reef";
    case GRAPEFRUITS:return "Seven Grapefruits Reef";
    case ROUTE58:return "Route 58 Channel";
    default:return "Crystal Passage";
    }
}
static void hud_excursion(const Game *g) {
    const Mount *m=&g->mount;
    bool air=m->kind==RIDE_FLY;
    if(m->returning) {
        round_rect(30,163,260,58,INK);
        ui_center(160,171,"Return to where you started?",INK,PAPER,true);
        ui_center(160,194,"A   Return       B   Stay",INK,SUN,false);
        return;
    }
    if(m->kind==RIDE_DIVE && m->dive_action==DIVE_ASK) {
        round_rect(30,163,260,58,INK);
        ui_center(160,171,"Use Rock Smash?",INK,PAPER,true);
        ui_center(160,194,"A   Smash       B   Cancel",INK,SUN,false);
        return;
    }
    if(in_hideaway(m)) {
        if(m->clock<3.6f)ride_hint(160,17,sky_name(m->place),false);
        if(m->alert>0 && m->alert<=2.24f)ride_hint(160,202,sky_orange_total(m->fruit),true);
        else if(m->hint)ride_hint(160,202,m->hint==1?"A   Pick up":"A   Take off",true);
        return;
    }
    if(m->portrait>.42f)return;
    ride_compass(m,air,&g->visited);
    if(air && m->powered) {
        round_rect(278,16,28,28,INK);
        for(int j=0;j<24;j++)for(int i=0;i<24;i++)
            if(mega_prompt[j][i]&1)fb[(18+j)*320+280+i]=mega_prompt[j][i];
    }
    bool prompt=m->hint && (air || m->y>-5.5f);
    if(m->clock<5.2f || prompt || m->alert>0) {
        char location[48];
        if(air)snprintf(location,sizeof(location),"%s",sky_name(m->place));
        else snprintf(location,sizeof(location),"%s    %d m",deep_name(m->place),(int)fmaxf(1,roundf(-m->y)));
        ride_hint(60+text_width(location,false)/2,22,location,false);
    }
    if(air && m->hint==2)ride_hint(160,190,"Visit this area first.",false);
    else if(!air && m->dive_target) {
        const DiveSite *site=dive_sites+m->dive_target-1;
        if(!m->dive_action)ride_hint(160,190,site->item?(site->hidden?"A   Search":"A   Pick up"):"A   Rock Smash",true);
    }
    else if(m->alert>0)ride_hint(160,191,air?"Fly closer to land.":"Look for a shaft of light.",false);
    else if(prompt)ride_hint(160,190,air?"A   Land":"R   Surface",true);
    else if(!air && m->clock>1 && deep_tunnel(m->place) &&
            reef_dist2(m->x,m->z,deep_pass(m->place))<104)
        ride_hint(160,190,m->place==ROUTE55?"To Crystal Cave":"To Route 55",false);
    else if(!air && m->clock>1 && m->place==GRAPEFRUITS &&
            deep_i(m->place,m->x)<4 && deep_j(m->place,m->z)<4)
        ride_hint(160,190,"North to Route 58",false);
    else if(!air && m->clock>1 && m->place==ROUTE58 && deep_j(m->place,m->z)>=24)
        ride_hint(160,190,"South to Seven Grapefruits",false);
    if(m->clock<5.2f)ride_hint(160,211,air && m->mega?
        "R   Rise    Z   Lower    B   Mega Boost    Start   Return":
        "R   Rise     Z   Lower     B   Boost     Start   Return",false);
}
