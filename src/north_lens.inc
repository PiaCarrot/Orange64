#include "island_text.h"

// The partner scene has five speaking parts. Source IDs are stable, while
// the compact slots change when Team Rocket vanishes and Looker leaves.
static int radio_slot(const Story *s,int count,int id) {
    for(int i=1;i<count;i++)if(s->source[i-1]==id)return i;
    return 0;
}
static Lens studio_view(const Story *s,int *object,const StoryActor *partner) {
    float t=s->elapsed,p=ease(t,.04f,1.38f);
    if(s->wait>0 && s->stage) {
        float walk=1-s->wait*1000.f/s->stage;
        switch(s->script) {
        case N_PULL_BACK: {
            float k=ease(walk,0,1);
            return (Lens){6+(.84f*s->hero.x-4.96f)*k,1.54f-.735f*k,2.68f+8.09f*k,
                          -.08f+.08f*k,.75f+.085f*k,3.39f+10.6f*k};
        }
        case N_ESCORT:return (Lens){6.14f,1.09f,5.5f,2.34f,.54f,5.18f};
        case N_STUDIO_OUT:return (Lens){6.55f,1.07f,5.02f,-.23f,.42f,3.59f};
        case N_BANG2:case N_BREAK_IN: {
            // Two blows at the east entrance. Each has its own reaction
            // and a short, damped jolt, without moving anyone's feet.
            bool first=s->script==N_BANG2;
            *object=first?2:1;
            float pan=(first?0:.5f)+.5f*walk;
            float shake=.065f*sinf(t*46)*(1-ease(t,0,.25f));
            return (Lens){6.62f,1.28f+shake,4.01f,.36f+.26f*pan,.33f,4.53f};
        }
        case N_SIGNAL:
            // Follow Yellow past the racks to the hypnotised Voltorb.
            if(partner)return (Lens){partner->x-.25f,.94f,partner->z,
                                     -.56f+.29f*walk,.39f,4.29f+.28f*walk};
            break;
        case N_SAVE:
            return (Lens){6.86f,.82f,5.28f-.47f*walk,.39f-.08f*walk,.69f,8.82f-1.31f*walk};
        case N_SAVED:
            return (Lens){5.58f+.55f*walk,.8f,5.85f-.44f*walk,.34f+.25f*walk,.59f,8.21f-1.61f*walk};
        }
        return (Lens){0};
    }
    switch(s->talk_line) {
    case ISLE_RaticateRadioB2F_TrapText:
        // The original detaches the camera and pans up five tiles.
        *object=2;
        return (Lens){6.47f+(.84f*s->hero.x-5.43f)*(1-p),.805f+.265f*p,
                      10.77f-6.44f*p,.38f*p,.835f-.295f*p,13.99f-7.79f*p};
    case ISLE_RaticateRadioB2F_BroadcastText:
        *object=1;
        return (Lens){6.25f-.25f*p,1.43f+.11f*p,3.32f-.64f*p,-.29f+.21f*p,.61f+.14f*p,5.26f-1.87f*p};
    case ISLE_RaticateRadioB2FLookerText1:
    case ISLE_RaticateRadioB2FLookerText1_Part3:
    case ISLE_RaticateRadioB2F_NeedMonText:
        *object=3;
        return (Lens){4.09f,.88f,6.56f,.89f-.05f*p,.39f,4.58f-.44f*p};
    case ISLE_RaticateRadioB2FLookerText1_Part2:
        *object=1;
        return (Lens){6.35f,1.11f,3.93f,-.66f-.08f*p,.31f,4.12f-.27f*p};
    case ISLE_RaticateRadioB2FLookerText2:
        *object=2;
        return (Lens){6.89f,1.15f,4.03f,.62f+.06f*p,.31f,4.19f-.42f*p};
    case ISLE_RaticateRadioB2FLookerText2_Part2:
    case ISLE_RaticateRadioB2FYellowText_Part2:
    case ISLE_RaticateRadioB2FLookerText3:
        *object=3;
        return (Lens){4.44f,1.08f,6.94f,.78f-.08f*p,.33f,4.35f-.37f*p};
    case ISLE_RaticateRadioB2FLookerText2_Part3:
    case ISLE_RaticateRadioB2FYellowText2_Part3:
        *object=1;
        return (Lens){6.32f,1.15f,4.09f,.32f+.04f*p,.28f,3.93f-.26f*p};
    case ISLE_RaticateRadioB2FYellowText:
        *object=8;
        return (Lens){11.79f,1.19f,4.01f,-.68f-.21f*p,.29f,3.79f-.67f*p};
    case ISLE_RaticateRadioB2FYellowText2:
        *object=2;
        return (Lens){7.88f,.84f,4.68f,.16f+.105f*p,.411f,5.91f-.45f*p};
    case ISLE_RaticateRadioB2FYellowText2_Part2:
        *object=8;
        return (Lens){8.69f,.94f,5,-.5f-.11f*p,.37f,4.09f-.34f*p};
    case ISLE_RaticateRadioB2FButchCassidyText:
    case ISLE_RaticateRadioB2FButchCassidyText_Part2:
        *object=s->talk_line==ISLE_RaticateRadioB2FButchCassidyText?1:2;
        return (Lens){*object==1?6.31f:6.5f+.23f*p,1.32f,3.88f,
                      .45f,.56f,*object==1?3.69f-.33f*p:3.4f-.22f*p};
    case ISLE_RaticateRadioB2FLookerText4:
        *object=3;
        return (Lens){6.14f,1.09f,5.5f,2.24f+.1f*p,.54f,5.52f-.34f*p};
    case ISLE_RaticateRadioB2FYellowPartnerText:
    case ISLE_RaticateRadioB2FYellowText3:
    case ISLE_RaticateRadioB2FYellowText3_Part2:
    case ISLE_YellowGivesPokegearText:
    case ISLE_ReceivedItemText:
        if(s->talk_line==ISLE_ReceivedItemText && s->script!=N_CONTACTS)break;
        *object=s->speaker[0]?8:0;
        if(s->script==N_FIGHT)return (Lens){6.55f,1.31f,4.89f,.46f-.06f*p,.67f,4.19f-.14f*p};
        return (Lens){6.55f,1.07f,5.02f,-.17f-.06f*p,.42f,3.82f-.23f*p};
    }
    return (Lens){0};
}
static Lens radio_lens(const Story *s,const StoryActor *const *actors,int count,int *speaker) {
    if(s->line!=LINE_COUNT)return (Lens){0};
    int object=0;
    int yellow=radio_slot(s,count,8);
    Lens shot=studio_view(s,&object,yellow?actors[yellow]:NULL);
    if(shot.distance>0)*speaker=object?radio_slot(s,count,object):0;
    return shot;
}
static void radio_reaction(const Story *s,int object,StoryActor *actor,bool speaks) {
    if(s->line!=LINE_COUNT)return;
    if(object==1 || object==2) {
        if(s->script==N_BANG || (object==1 && s->script==N_BANG2))
            actor->dir=object==1?-.59f:-.78f;
        if(s->startled || s->script==N_YELLOW || s->script==N_PARTNERS)
            actor_expression(actor->role,FACE_SURPRISED);
        else if(speaks)actor_expression(actor->role,FACE_FOCUSED);
    } else if(object==3 && speaks) {
        if(s->script==N_BANG)actor->dir=2.36f;
        actor_expression(actor->role,s->script==N_PHONE?FACE_SMILE:FACE_FOCUSED);
    } else if(object==8 && speaks)actor_expression(actor->role,FACE_SMILE);
}

// The service maze has cutaway edges for play. Ground-level dialogue
// can see beyond those edges. Continue the equipment bays in the distance.
static void studio_shell(void) {
    float u=room_x(6.5f),v=room_z(6.5f);
    floor_rect(u-11,-.99f,v-11,22,22,0x222637);
    for(int i=0;i<8;i+=2) {
        float a=dx[i],b=dz[i];
        float x=u+11*b,z=v-11*a;
        if((eye_x-x)*b-(eye_z-z)*a>=0)continue;
        for(int j=-4;j<4;j++) {
            float left=x+a*2.75f*j,back=z+b*2.75f*j;
            float right=left+a*2.75f,near=back+b*2.75f;
            if(!in_frustum((left+right)*.5f,2.4f,(back+near)*.5f,3.9f,.405f))continue;
            room_surface(IT_RF_WALL,P(left,1.98f,back),P(right,1.98f,near),
                         P(right,-1,near),P(left,-1,back),0x63788e,0x363e76);
            room_surface(j%3?IT_RF_RACK:IT_RF_METER,
                         P(left,6,back),P(right,6,near),
                         P(right,1.98f,near),P(left,1.98f,back),0x333961,0x8e9dbc);
        }
    }
}
