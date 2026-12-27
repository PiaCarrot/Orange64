// The Gym's hop state and the Radio Tower's spinner state cannot coexist.
// Keep the previous grid centre for the incoming direction. The actor may
// enter an arrow off-centre, so inferring a turn from its facing is unsafe.
static bool radio_spin(Story *s,Game *g,float dt) {
    if(s->room!=ROOM_RADIO_B1)return false;
    StoryActor *p=&s->hero;
    bool travelling=s->jump>0;
    float amount=dt*7.5f; // Tiles per second independent of the display rate.
    for(;;) {
        if(s->jump>0) {
            float step=fminf(amount,s->jump);
            amount-=step;
            s->jump-=step;
            p->x=s->jump_x+(s->jump_from_x-s->jump_x)*s->jump;
            p->z=s->jump_z+(s->jump_from_z-s->jump_z)*s->jump;
            p->dir+=step*(PI*.625f);
            if(p->dir>PI)p->dir-=2*PI;
            p->stride=0;
            if(s->jump>0)return true;
        }
        int x=roundf(p->x),z=roundf(p->z);
        int tile=indoor_collision(ROOM_RADIO_B1,x,z);
        bool arrow=tile>=IN_SPIN_UP && tile<=IN_SPIN_RIGHT;
        if(!travelling) {
            if(!arrow) {s->panel_x=s->panel_z=-1;return false;}
            if(x==s->panel_x && z==s->panel_z)return false;
        }
        int dx=arrow?(tile==IN_SPIN_RIGHT)-(tile==IN_SPIN_LEFT):x-s->panel_x;
        int dz=arrow?(tile==IN_SPIN_DOWN)-(tile==IN_SPIN_UP):z-s->panel_z;
        s->panel_x=x;s->panel_z=z;
        int tx=x+dx,tz=z+dz;
        // STOP_SPIN brakes immediately. Bumps into scenery, trainers or
        // still-uncollected items also finish the move at this square.
        if(tile==IN_STOP_SPIN || !indoor_walkable(s->room,tx,tz) ||
           occupant(s,tx,tz) || island_prop(s,tx,tz))return travelling;
        s->jump=1;
        s->jump_from_x=p->x;s->jump_from_z=p->z;
        s->jump_x=tx;s->jump_z=tz;
        travelling=true;
        g->sfx=SFX_SQUEAK;
        if(amount<=0)return true;
    }
}
