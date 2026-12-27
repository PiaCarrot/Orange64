// Query the same compressed rows, terrain overlays and movement substeps
// used on the cartridge. The source comparison lives in route_audit.py.
#include <stdio.h>
#include <stdlib.h>
#include "../src/world.c"

static const int routes[]={ROUTE,NORTH,ROUTE50,ROUTE51,ROUTE52,ROUTE53,
                            ROUTE54,ROUTE68_SOUTH,ROUTE55,ROUTE55_COVE,
                            ROUTE56_WEST,FUKUHARA,ROUTE56_EAST,ROUTE57,OVALE,
                            GRAPEFRUITS,ROUTE58,ROUTE58_EAST,NAVEL,ROUTE59,MORO};
static const int directions[4][2]={{0,1},{0,-1},{-1,0},{1,0}};

static char edge(Game g,int dir) {
    int dx=directions[dir][0],dz=directions[dir][1];
    float x=g.x,z=g.z;
    if(!clear(&g,x,z))return '-';
    // Each field update is divided into steps of at most .12 units.
    for(int i=0;i<20;i++) {
        // Exercise real bank crossings as well as continuous terrain.
        // Restore the bank before probing another edge of this square.
        bool north=(g.area==NORTH && dz<0) || (g.area==ROUTE51 && dz>0);
        if(north || (g.area>=ROUTE56_WEST && g.area<=ROUTE59)) {
            int home=g.area;
            bool crossed=shore_edge(&g,.1f*dx,.1f*dz);
            spot_count=0;
            if(crossed) {
                select_shore(shores[home].district);
                spot_count=0;
                bool linked=north?g.area==(home==NORTH?ROUTE51:NORTH):coast_join(home,g.area);
                return linked?'+':'#';
            }
        }
        move_local(&g,.1f*dx,.1f*dz,false);
        if(g.hop)return 'J';
    }
    return (g.x-x)*dx+(g.z-z)*dz>1.01f?'+':'#';
}

static unsigned drops, seams, diagonals;
static void failure(int area,int x,int z,int d,int pace,int rate,const Game *g) {
    fprintf(stderr,"route %d at (%d,%d), DULR[%d], pace %d at %d Hz: (%g,%g), hop %g\n",
            area,x,z,d,pace,rate,g->x,g->z,g->hop);
    exit(EXIT_FAILURE);
}

// A narrow analog approach, a run and a board at speed. Reverse the stick
// while airborne, then keep leaning into the face from the low side.
static void jump(Game from,int i,int j,int d,int rate,int pace,int lane,float slant) {
    int dx=directions[d][0],dz=directions[d][1];
    Game g=from;
    float speed=pace==0?.51f:1,dt=1.f/rate;
    g.x+=lane*.5f*dz;g.z+=lane*.5f*dx;
    if(pace==2)g.mount.kind=RIDE_BOARD;
    Controls c={.right=speed*(dx+dz*slant),.up=-speed*(dz+dx*slant)};
    for(int k=0;!g.hop && k<rate;k++)update(&g,c,dt);
    if(g.hop!=1 || g.sfx!=SFX_JUMP_OVER_LEDGE || g.hop_x*dx+g.hop_z*dz<2.6f ||
       (dx?g.hop_z:g.hop_x)!=0)failure(from.area,i,j,d,pace,rate,&g);
    float cross=dz?g.x:g.z;
    c=(Controls){.right=-dx,.up=dz};
    for(int k=0;g.hop && k<rate;k++)update(&g,c,dt);
    float progress=(g.x-from.x)*dx+(g.z-from.z)*dz;
    if(g.hop || fabsf(progress-3.5f)>.002f || (dz?g.x:g.z)!=cross ||
       !clear(&g,g.x,g.z))failure(from.area,i,j,d,pace,rate,&g);
    for(int k=0;k<rate/2;k++)update(&g,c,dt);
    if(g.hop || (g.x-from.x)*dx+(g.z-from.z)*dz<3.2f)
        failure(from.area,i,j,d,pace,rate,&g);
    drops++;
}

// Test both directions across a half-height wall. The 0.21-unit foot
// radius must stop even an approach just outside the quadrant's corner.
static void rim(Game from,int i,int j,int d,int rate,int side) {
    int dz=directions[d][1];
    float edge=from.z+dz;
    for(int rev=0;rev<2;rev++) {
        Game g=from;
        int dir=rev?-dz:dz;
        g.z=edge-.5f*dir;
        g.x+=side*.54f;
        if(!clear(&g,g.x,g.z))continue;
        Controls c={.up=-dir,.right=side*.2f};
        for(int k=0;k<rate/5;k++) {
            update(&g,c,1.f/rate);
            if(g.hop || (edge-g.z)*dir<.2099f)failure(from.area,i,j,d,1,rate,&g);
        }
        seams++;
    }
    for(int end=-1;end<=1;end+=2) {
        float x=from.x+end*1.12f;
        if(clear(&from,x,edge+.17f) || clear(&from,x,edge-.17f))
            failure(from.area,i,j,d,1,rate,&from);
    }
}

// A perfect diagonal at a convex corner selects one bank. It must never
// walk through a gap or jump along both axes at once.
static void corner(Game from,int i,int j,int sign,int rate) {
    Game g=from;
    for(int k=0;k<rate && !g.hop;k++)
        update(&g,(Controls){.right=sign,.up=-1},1.f/rate);
    if(!g.hop || !((g.hop_x==0 && g.hop_z>0) || (g.hop_z==0 && g.hop_x*sign>0)))
        failure(from.area,i,j,0,1,rate,&g);
    diagonals++;
}

static void moves(Game g,int i,int j,char raw) {
    if(raw!='^' && raw!='d' && raw!='v' && raw!='>' && raw!='[' && raw!=']')return;
    for(int rate=20;rate<=60;rate+=10) {
        if(raw=='^' || raw=='d') {
            for(int lane=-1;lane<=1;lane++)rim(g,i,j,raw=='^',rate,lane);
            continue;
        }
        if(raw=='[' || raw==']')corner(g,i,j,raw=='['?-1:1,rate);
        for(int d=0;d<4;d++) {
            if(!((d==0 && raw!='>') || (d==2 && raw=='[') || (d==3 && (raw==']'||raw=='>'))))continue;
            for(int pace=0;pace<3;pace++) {
                for(int lane=-1;lane<=1;lane++)jump(g,i,j,d,rate,pace,lane,0);
                for(int sign=-1;sign<=1;sign+=2)jump(g,i,j,d,rate,pace,0,sign*.4f);
            }
        }
    }
}

// The tree touches the outside bank corner. Test both approaches
// with a running diagonal and a board, including a sweep along the seam.
static void soft_sand(Game from) {
    for(int dir=-1;dir<=1;dir+=2)for(int rate=20;rate<=60;rate+=10) {
        for(int lean=-1;lean<=1;lean++)for(int board=0;board<=1;board++) {
            Game g=from;
            g.x=100-dir;g.z=160-dir;
            if(board)g.mount.kind=RIDE_BOARD;
            Controls c={.right=dir*(lean<0?.65f:1),.up=-dir*(lean>0?.65f:1)};
            for(int k=0;k<rate;k++) {
                update(&g,c,1.f/rate);
                if(g.hop || (100-g.x)*dir<.2099f || (160-g.z)*dir<.2099f)
                    failure(ROUTE55,39,46,dir>0?0:1,board+1,rate,&g);
            }
        }
    }
}

static void probe(int area,bool report) {
    const ShoreArea *m=shores+area;
    select_shore(m->district);
    // Moving actors and story unlocks have separate tests in shore_walk.
    // Leave all fixed cover, buildings, Cut and Whirlpool in place.
    spot_count=0;
    for(int j=0;j<m->d/2;j++)for(int i=0;i<m->w/2;i++) {
        int x=m->x+2*i,z=m->z+2*j;
        Game g={.area=area,.district=m->district,.x=x+1,.z=z+1,.dialog=-1};
        g.sailing=tile(x+1,z+1)=='~';
        int block=block_at(x,z);
        char raw=m->district?shore_base(area,x,z):collision[block][(z&2)+((x&2)>>1)];
        moves(g,i,j,raw);
        if(!report)continue;
        char t[5]={0},b[5]={0},edges[5]={0};
        unsigned open=0;
        for(int k=0;k<4;k++) {
            int u=x+(k&1),v=z+(k>>1);
            t[k]=tile(u,v); b[k]=ground_at(u,v);
            if(clear(&g,u+.5f,v+.5f))open|=1u<<k;
            edges[k]=edge(g,k);
        }
        if(area==ROUTE55 && i==39 && j==46)soft_sand(g);
        printf("%d %d %d %d %c %s %s %x %s\n",area,i,j,block,raw,t,b,open,edges);
    }
}

int main(void) {
    // Exercise every district. Emit the connected routes and eastern islands for the source audit.
    for(int a=0;a<AREAS;a++) {
        bool report=false;
        for(unsigned i=0;i<sizeof(routes)/sizeof(*routes);i++)report|=routes[i]==a;
        if(a!=HANGAR)probe(a,report);
    }
    fprintf(stderr,"Field: %u descents and reverse pushes, %u perfect diagonals, %u wall pushes at 20-60 Hz\n",drops,diagonals,seams);
    // 170 launch directions, eight convex corners, five update rates.
    if(drops!=170*5*3*5 || diagonals!=8*5 || seams<9700)return EXIT_FAILURE;
    return fflush(stdout)!=0 || ferror(stdout);
}
