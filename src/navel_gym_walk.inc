#include "navel_gym_map.inc"

void navel_gym_restore(const Game *g) {
    // The GBC sets bit zero on every colored metatile at once. Only the
    // hold quadrants change collision. Updating these strips also restores
    // grips off camera and allows a mid-climb save to resume in place.
    const ShoreArea *m=shores+NAVEL_GYM;
    unsigned colors=navel_gym_colors(g);
    for(int i=0;i<GYM_ROUTES;i++) {
        const uint8_t *r=navel_routes[i];
        int x=m->x+SPAN*r[0],z=m->z+SPAN*r[1];
        char t=colors&(1u<<r[3])?'C':'#';
        for(int j=0;j<SPAN*r[2];j++)tiles[z+j][x]=tiles[z+j][x+1]=t;
    }
    // The original top and bottom rows of sprites are one parked cabin.
    for(int j=0;j<SPAN*2;j++)memset(tiles[m->z+j]+m->x+SPAN*27,'#',SPAN*3);
}

static bool navel_gym_move(Game *g,float dx,float dz) {
    // Grip lanes are one square wide. Keep the direction and handhold
    // even when the stick is released or the player backs down the wall.
    // Movement remains reversible and entering a lane needs no HM.
    bool on=navel_gym_clinging(g);
    if(on)dz*=.59f;
    float next=g->z+dz;
    if(!on && tile(g->x,next)!='C')return false;
    float center=((int)g->x&~1)+1.f;
    float step=fabsf(dz)*.86f+fabsf(dx)*.18f;
    float x=g->x+fmaxf(-step,fminf(step,center-g->x));
    if(traversable(g,x,g->z))g->x=x;
    if(traversable(g,g->x,next))g->z=next;
    if(navel_gym_clinging(g)) {
        g->dir=3.14159265f;
        g->spin=(Spin){0};
    }
    return true;
}

static bool gym_facing(const Game *g,float x,float z,float fx,float fz) {
    // Accept the entire adjacent square in a cardinal approach. The
    // narrow console can also be pressed side-on from between its buttons.
    float u=x-g->x,v=z-g->z;
    float along=u*fx+v*fz,side=u*fz-v*fx;
    return along>.51f && along<=3.04f && fabsf(side)<=1.16f &&
           u*u+v*v<=9.36f && along>=.74f*fabsf(side);
}

int navel_gym_target(const Game *g) {
    if(g->area!=NAVEL_GYM || g->hop || navel_gym_clinging(g))return 0;
    float fx=sinf(g->dir),fz=cosf(g->dir);
    for(int i=0;i<GYM_PAIRS;i++) {
        const uint8_t *p=navel_pairs[i];
        float x=shore_x(NAVEL_GYM,p[0]),z=shore_z(NAVEL_GYM,p[1]);
        if(fabsf(z-g->z)>3.06f || g->x<x-3.06f || g->x>x+7.06f)continue;
        if(gym_facing(g,x,z,fx,fz) || gym_facing(g,x+2*SPAN,z,fx,fz))return i+1;
    }
    float x=shore_x(NAVEL_GYM,28),z=shore_z(NAVEL_GYM,1);
    if(fabsf(g->x-x)<5.06f && gym_facing(g,fminf(x+SPAN,fmaxf(x-SPAN,g->x)),z,fx,fz))return -1;
    return 0;
}
