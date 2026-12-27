#pragma once
// Shared population and camera setup for the native room tests.
#include "../src/scene.h"
#include "../src/light.h"
#include <string.h>
#include <math.h>

static Adventure a;
typedef struct {int room,x,z,target;} Look;

static StoryActor resident(float x,float z,int role,float dir) {
    return (StoryActor){.x=x,.z=z,.role=role,.dir=dir};
}
static void cast(Story *s,const Look *v,Game *g) {
    int target=v->target<0?-v->target:v->target;
    a.female=v->target>=0;
    s->hero=resident(v->x,v->z,0,target?3.142f:-.29f);
    s->room=v->room;
    s->look=s->focus=target?1:0;
    switch(v->room) {
    case ROOM_HOME_1F:
        s->host=resident(7,4,ACT_MOM,-1.5707963f);
        s->host.sit=1;
        break;
    case ROOM_LAB:s->host=resident(2,4,ACT_IVY,0);break;
    case ROOM_LAB_B1:s->helper=resident(6,4,ACT_AIDE,-1.5707963f);break;
    case ROOM_NEIGHBOR:
        s->host=resident(2,3,ACT_LASS,1.5707963f);
        s->host.sit=1;
        break;
    case ROOM_IVY_HOUSE:
        s->host=resident(6,3,ACT_AIDE,1.5707963f);
        s->host.sit=1;
        s->helper=resident(1,2,ACT_AIDE,0);
        break;
    default:
        if(v->room>=ROOM_POKECENTER_2F) {
            a.islands.flags=IS_ROCKETS|(v->room==ROOM_CISSYS_HOUSE?IS_SENTA_LEFT:0);
            island_restore(&a,g);
            if((v->room==ROOM_MIKAN_GYM ||
                (v->room>=ROOM_KINNOW_CENTER && v->room<=ROOM_KINNOW_MAIL)) && target) {
                int i=0;
                while(i<2+s->visitors && s->source[i]!=target)i++;
                assert(i<2+s->visitors);
                s->focus=i+1;
            }
        }
        break;
    }
    if(target) {
        StoryActor *m=s->focus==1?&s->host:s->focus==2?&s->helper:&s->visitor[s->focus-3];
        int chair=indoor_chair(v->room,v->x,v->z);
        s->hero.sit=chair?1:0;
        s->hero.dir=chair==2?0:chair?chair*1.5707963f:atan2f(m->x-s->hero.x,m->z-s->hero.z);
        if(!m->sit)m->dir=s->hero.dir+3.14159f;
    }
}
