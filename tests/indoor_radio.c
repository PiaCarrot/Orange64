// Actual room controls, including stick-release latching on the southern
// pads. An independent tile-by-tile walk supplies the expected endpoints.
#include "adventure.h"
#include "island_text.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static Game g;
static Adventure a;

static Story *at(int room,int x,int z) {
    a.mode=PLAY_ROOM;
    a.story=(Story){.room=room,.period=island_period(&g.clock),
                    .hero={.x=x,.z=z,.role=ACT_ORANGE},.panel_x=-1,.panel_z=-1};
    return &a.story;
}

static void tick(Controls input,float dt) {
    story_update(&a,&g,input,(MenuInput){0},dt);
    assert(a.mode==PLAY_ROOM && !a.story.line && !a.story.ask);
}

static int path(int x,int z,float dt) {
    Story *s=at(ROOM_RADIO_B1,x,z);
    int dx=0,dz=0,steps=0;
    for(;;) {
        int col=indoor_collision(ROOM_RADIO_B1,x,z);
        if(col==IN_STOP_SPIN)break;
        if(col==IN_SPIN_LEFT || col==IN_SPIN_RIGHT) {
            dx=col==IN_SPIN_LEFT?-1:1;dz=0;
        } else if(col==IN_SPIN_UP || col==IN_SPIN_DOWN) {
            dx=0;dz=col==IN_SPIN_UP?-1:1;
        }
        assert(dx || dz);
        if(!indoor_walkable(ROOM_RADIO_B1,x+dx,z+dz))break;
        x+=dx;z+=dz;steps++;
        assert(steps<=80);
    }
    tick((Controls){0},dt);
    int frames=1;
    while(s->jump>0) {
        // A held direction, menu or interaction may not break a slide.
        tick((Controls){.action=true,.start=true,.right=1},dt);
        frames++;
        assert(frames<600);
    }
    assert(s->room==ROOM_RADIO_B1 && s->hero.x==x && s->hero.z==z);
    assert(fabsf(frames*dt-steps/7.5f)<=dt+.0001f);
    return steps;
}

static void menu(MenuInput key) {
    story_update(&a,&g,(Controls){0},key,1.f/30);
    assert(a.mode==PLAY_ROOM);
}

static void appliances(void) {
    static const uint16_t forms[]={BD_ROTOM_HEAT,BD_ROTOM_WASH,BD_ROTOM_FROST,BD_ROTOM_FAN,BD_ROTOM_MOW};
    static const uint16_t moves[]={BD_OVERHEAT,BD_HYDRO_PUMP,BD_BLIZZARD,BD_AIR_SLASH,BD_LEAF_STORM};
    assert(party_count(&a.party)==1);
    assert(!adventure_gift(&a,&g,BD_ROTOM));
    Story *s=&a.story;
    for(int i=0;i<5;i++) {
        int x=home_appliances[i].x,z=home_appliances[i].z;
        at(ROOM_HOME_1F,x,z+1);
        s->hero.dir=3.14159f;
        assert(story_target(&a)!=LINE_COUNT+1);
        a.islands.curio|=1u<<(i+2);
        assert(story_target(&a)==LINE_COUNT+1);
        for(int commit=0;commit<4;commit++) {
            story_update(&a,&g,(Controls){.action=true},(MenuInput){0},1.f/30);
            assert(s->ask==ASK_ISLAND && s->options==3);
            if(commit)menu((MenuInput){.y=1});
            menu((MenuInput){.ok=true});
            if(!commit)assert(s->talk_line==ISLE_RotomFormChangeFailedText);
            else {
                assert(s->ask==ASK_YES);
                if(commit==1) {
                    menu((MenuInput){.back=true});
                    assert(!s->line && party_species(&a.party.slot[1])==BD_ROTOM);
                    continue;
                }
                menu((MenuInput){.ok=true});
                assert(s->talk_line==ISLE_RotomFormChangeSucceededText);
                int form=commit==2?forms[i]:BD_ROTOM;
                assert(party_species(&a.party.slot[1])==form && dex_known(&a.book,form,true));
                BattleMon b;
                party_read(&a.party.slot[1],&b);
                uint16_t move=commit==2?moves[i]:BD_THUNDERSHOCK;
                int k=0;
                while(k<4 && b.move[k]!=move)k++;
                assert(k<4 && b.pp[k]==bd_move(move)->pp);
            }
            menu((MenuInput){.ok=true});
            assert(!s->line && !s->ask);
        }
        for(int j=0;j<12;j++)tick((Controls){.up=1},1.f/30);
        assert(s->hero.z>z+.5f);
    }
    puts("Curio Shop deliveries, five Rotom forms, cancellation, reversion and move/PP checks");
}

int main(void) {
    start_game(&g);adventure_init(&a,&g,12);
    adventure_quick(&a,&g);
    assert(ROOM_HANGAR==34 && ROOM_ABANDONED_HOUSE==35 && ROOM_PINKAN_HOUSE==53);
    for(int room=ROOM_ABANDONED_HOUSE;room<=ROOM_PINKAN_HOUSE;room++) {
        assert(indoor_map(room) && indoor_by_map(indoor_map(room))==room);
        assert(indoor_at(room,1));
        for(int i=1;indoor_at(room,i);i++) {
            const IndoorWarp *w=indoor_at(room,i);
            assert(indoor_warp(room,w->x,w->z)==w && indoor_walkable(room,w->x,w->z));
            if(w->target!=ROOM_OUTSIDE)assert(indoor_at(w->target,w->index));
        }
    }
    assert(radio_collision(ROOM_RADIO_LOBBY,11,10,0)==IN_WALL);
    assert(radio_collision(ROOM_RADIO_LOBBY,11,10,RADIO_STAIRS)==IN_STAIRCASE);
    assert(radio_collision(ROOM_RADIO_B1,32,31,RADIO_STAIRS)==IN_FLOOR);
    assert(radio_collision(ROOM_RADIO_B1,32,31,RADIO_PANEL)==IN_WARP_PANEL);
    int starts=0,longest=0;
    for(int z=0;z<indoor_height(ROOM_RADIO_B1);z++)
        for(int x=0;x<indoor_width(ROOM_RADIO_B1);x++) {
            int t=indoor_collision(ROOM_RADIO_B1,x,z);
            if(t<IN_SPIN_UP || t>IN_SPIN_RIGHT)continue;
            int length=path(x,z,.03333333f);
            assert(length==path(x,z,.052f));
            if(length>longest)longest=length;
            starts++;
        }
    assert(starts==83 && longest==46);
    // A trainer in the way arrests momentum on the last open square.
    Story *s=at(ROOM_RADIO_B1,1,6);
    s->host=(StoryActor){.x=1,.z=9,.role=ACT_YOUNGSTER};
    for(int i=0;i<21;i++)tick((Controls){0},1.f/30);
    assert(!s->jump && s->hero.x==1 && s->hero.z==8);

    for(int i=2;i<=11;i++) {
        const IndoorWarp *from=indoor_at(ROOM_RADIO_B1,i);
        const IndoorWarp *to=indoor_at(ROOM_RADIO_B1,from->index);
        assert(to && to->index==i);
        s=at(ROOM_RADIO_B1,from->x,from->z);
        tick((Controls){0},1.f/30);
        assert(s->door_lock && s->hero.x==to->x && s->hero.z==to->z);
        for(int j=0;j<24;j++)tick((Controls){0},1.f/30);
        assert(s->door_lock && s->hero.x==to->x && s->hero.z==to->z);
    }
    appliances();
    adventure_free(&a);
    printf("Radio Tower, %d spinner starts at two input rates, longest %d tiles, 10 paired teleports\n",starts,longest);
    return 0;
}
