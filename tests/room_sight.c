// For each floor position, draw the same instant with and without
// Orange. Keep the camera, shadows, furniture and other actors intact.
// The linker wrapper is local to this diagnostic cartridge.
#include "room_fixture.h"

static bool skip_hero;
void __real_actor_draw_step(const Game *,int,float,float,float,float,bool,bool,bool,float,FieldStance);
void __wrap_actor_draw_step(const Game *g,int role,float x,float y,float z,float dir,
                            bool speaks,bool far,bool across,float step,FieldStance stance) {
    if(!skip_hero || role!=ACT_ORANGE)
        __real_actor_draw_step(g,role,x,y,z,dir,speaks,far,across,step,stance);
}

static Game game;
static unsigned serial;

static void picture(const Look *v,int state,int seat) {
    surface_t *f=display_get();
    skip_hero=state==0;
    scene_story(&game,&a,f);
    uint16_t *pixels=f->buffer;
    // Six 12-bit marks fit the top row. Carry the high bits of the
    // position index in the state word, reserving its two low bits.
    unsigned words[]={0x9c1,serial,state==2?ROOM_COUNT:v->room,v->x+64*v->z,
                      (serial>>12)*4+state,seat};
    for(int k=0;k<6;k++)for(int i=0;i<12;i++) {
        uint16_t c=words[k]&(1u<<i)?0xffff:1;
        for(int x=0;x<4;x++)pixels[12+k*48+i*4+x]=c;
    }
    display_show(f);
}

static bool occupied(const Story *s,int x,int z) {
    for(int i=0;i<2+s->visitors;i++) {
        const StoryActor *m=i==0?&s->host:i==1?&s->helper:&s->visitor[i-2];
        if(m->role && m->x==x && m->z==z)return true;
    }
    return false;
}

int main(void) {
    debug_init_isviewer();
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    joypad_init();rdpq_init();
    start_game(&game);
    adventure_init(&a,&game,8);adventure_quick(&a,&game);
    scene_init();hud_init();kernel_init();
    a.mode=PLAY_ROOM;a.female=true;game.clock.source=13*3600;game.time=10;
    Look v={0};
    for(int r=0;r<ROOM_COUNT;r++)
        for(int z=0;z<indoor_height(r);z++)
            for(int x=0;x<indoor_width(r);x++) {
                if(!indoor_walkable(r,x,z))continue;
                v=(Look){r,x,z,0};
                Story *s=&a.story;
                memset(s,0,sizeof(*s));
                cast(s,&v,&game);
                // The establishing shot is only used at the bed. Free
                // movement and the stair landing use the settled camera.
                s->room_reveal=3;
                if(occupied(s,x,z))continue;
                int seat=indoor_chair(r,x,z);
                if(seat) {s->hero.sit=1;s->hero.dir=seat==2?0:seat*1.5707963f;}
                picture(&v,0,seat!=0);
                picture(&v,1,seat!=0);
                serial++;
            }
    for(;;)picture(&v,2,0);
}
