// Timing and input hand-off at the cut between the opening and the save UI.
#include "opening.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static TitleFilm cold(void) {
    return (TitleFilm){.active=true,.t=-CURRENT_TIME,.launch=-1};
}

int main(void) {
    const float cuts[]={-CURRENT_TIME,FLOCK_END,PORT_END,ORANGE_END,VALENCIA_END,
                        FRIENDS_END,WANTED_END,TITLE_START};
    for(int i=0;i<FILM_OFF;i++) {
        assert((int)film_shot(cuts[i])==i);
        if(i)assert((int)film_shot(nextafterf(cuts[i],-INFINITY))==i-1);
    }
    assert(film_music(-.0001f)==MUSIC_NONE && film_music(0)==MUSIC_OPENING);
    assert(film_music(BALL_CUE-.001f)==MUSIC_OPENING && film_music(BALL_CUE)==MUSIC_TITLE);
    assert(fabsf(FRIENDS_END-88*.461471f)<.0001f);
    assert(fabsf(BALL_CUE-49.838868f)<.002f);
    // Overlap the last ring of the second one-shot with the fade up.
    float tail=BALL_CUE+14.729412f-TITLE_START;
    assert(tail>0 && tail<.2f);
    TitleFilm film=cold();
    Controls c={.right=1};
    assert(!film_step(&film,&c,1) && !c.right);
    c=(Controls){.up=-1,.cancel=true};
    assert(!film_step(&film,&c,.03f) && film.t==TITLE_START && !c.up && !c.cancel);
    c.right=1;
    assert(!film_step(&film,&c,.3f) && !c.right);
    c.right=1;
    assert(!film_step(&film,&c,.4f) && c.right==1);
    c.action=true;
    assert(!film_step(&film,&c,.03f) && film.launch==0 && !c.action && !c.right);
    c.start=true;
    assert(!film_step(&film,&c,.05f) && !c.start);
    c.cancel=true;
    assert(!film_step(&film,&c,.3f) && film.launch<0 && !c.cancel);
    c.start=true;
    assert(!film_step(&film,&c,.03f) && film.launch==0 && !c.start);
    c=(Controls){.reset=true,.up=1};
    assert(!film_step(&film,&c,1) && !c.reset && !c.up);
    c.start=true;
    assert(film_step(&film,&c,.03f) && c.action && !c.start && film.launch<0);
    assert(!film_step(&film,&c,.03f) && film.launch==0 && !c.action);
    assert(film_step(&film,&c,DRAGONITE_END) && c.action && film.launch<0);
    for(int i=0;i<6;i++) {
        TitleFilm early=cold();
        c=(Controls){.up=1,.right=1,.action=i!=1,.start=i==1,.team=i==2,
                     .reset=i==3,.hour_step=i==4?-1:i==5?1:0};
        assert(film_step(&early,&c,.03f));
        assert(!c.right && !c.up && c.action==(i==0) && c.start==(i==1));
        assert(c.team==(i==2) && c.reset==(i==3) && c.hour_step==(i==4?-1:i==5?1:0));
    }
    film.active=false;
    c=(Controls){.action=true,.right=1};
    assert(!film_step(&film,&c,.3f) && c.right && c.action);
    puts("Opening cuts, music handoff, save selector, flyby and six shortcuts passed.");
    return 0;
}
