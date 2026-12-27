// Title shortcut, actual controller movement and isolation from adventure data.
#include "adventure.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static Game game;
static Adventure a;
static Yambera *y=&a.yambera;

static void press(Controls c) {adventure_update(&a,&game,c,1.f/30);}
static void wait_frames(int n) {while(n--)press((Controls){0});}
static void place(float x,float z) {
    y->x=x;y->z=z;y->facing=3.14159f;wait_frames(1);
}
static void act(void) {press((Controls){.action=true});}

static void walk_to(float x,float z) {
    for(int f=0;f<116;f++) {
        float dx=x-y->x,dz=z-y->z;
        if(fabsf(dx)<.14f && fabsf(dz)<.14f)return;
        assert(yam_trail((int)(y->x*.5f),(int)(y->z*.5f)));
        if(fabsf(dx)>.14f)press((Controls){.right=dx>0?1:-1});
        else press((Controls){.up=dz>0?-1:1});
    }
    assert(!"Blocked mountain trail");
}

// Each broad crown spans four collision quadrants. The narrower trees
// overlap from north to south. Partial crowns on gables have no trunks.
static void test_plantings(void) {
    bool covered[60][60]={0};
    int broad=0,narrow=0,overhang=0;
    for(int k=0;k<yam_tree_count;k++) {
        YamPlant p=yam_plantings[k];
        assert(!(p.z&1) && (p.x&1)==p.narrow);
        if(p.narrow)narrow++;else broad++;
        for(int z=p.z/2-1;z<=p.z/2;z++)
        for(int x=(p.x-1)/2;x<=p.x/2;x++) {
            assert(yam_tile(0,x,z)=='T');
            covered[z][x]=true;
        }
    }
    for(int z=0;z<60;z++)for(int x=0;x<60;x++) {
        if(yam_tile(0,x,z)!='T' || covered[z][x])continue;
        int b=yam_block(x/2,z/2);
        assert(b==9 || b==10 || b==0x1c);
        overhang++;
    }
    assert(broad==124 && narrow==202 && overhang==9);
}

#include "yambera_events.inc"

int main(void) {
    test_plantings();
    start_game(&game);
    adventure_init(&a,&game,104729);
    story_open(&a,&game);
    assert(a.mode==PLAY_TITLE);
    static Party party;
    static Bag bag;
    static Boxes boxes;
    memcpy(&party,&a.party,sizeof party);
    memcpy(&bag,&a.bag,sizeof bag);
    memcpy(&boxes,&a.boxes,sizeof boxes);
    uint32_t seed=a.seed;
    FieldVisits visits=game.visited;
    float x=game.x,z=game.z;
    int area=game.area,original=game.cue;
    int doors=0,pond=0;
    for(int j=0;j<60;j++)for(int i=0;i<60;i++) {
        int b=yam_block(i/2,j/2);
        char c=yam_tile(0,i,j);
        assert(b>0 && b<0x71);
        assert(strchr("T.M#g w~YCRvudDx",c));
        doors+=c=='D';
        pond+=c=='~';
    }
    assert(doors==20 && pond==432);
    press((Controls){.team=true});
    assert(a.mode==PLAY_YAMBERA && !y->room);
    wait_frames(115);
    assert(y->fly==1 && !y->look);
    test_street();
    press((Controls){.reset=true});
    assert(y->view==1);
    for(int i=0;i<6;i++) {assert(y->view==i+1);act();}
    assert(y->view==1);
    press((Controls){.prev=true});
    assert(y->view==6);
    press((Controls){.cancel=true});
    assert(!y->view);
    y->yaw=0;
    place(85,42);
    for(int i=0;i<60;i++)press((Controls){.right=1});
    assert(y->x>98 && fabsf(y->z-42)<.001f);
    place(93,42);
    for(int i=0;i<42;i++)press((Controls){.up=1});
    assert(y->z>40 && y->z<40.5f);
    place(45,101);
    for(int i=0;i<60;i++)press((Controls){.right=1});
    assert(y->x<51 && y->x>49); // the angler occupies this side
    place(45,102.7f);
    for(int i=0;i<60;i++)press((Controls){.right=1});
    assert(y->x>57);
    press((Controls){.start=true});press((Controls){.team=true});act();
    test_chase();
    for(int k=YAM_EMILY;k<=YAM_RALPH;k++) {
        place(yam_spots[k].x,25);
        assert(y->look==k && !strcmp(yam_prompt(y),"Enter"));
        act();
        assert(y->room==YAM_DOWNSTAIRS && y->house==k);
        place(9,11.5f);
        assert(yam_spots[y->look].kind==YAM_OWNER);
        act();assert(y->talking);play_event();
        assert(strstr(log_text,k==YAM_EMILY?"Maria beats me to the door!":"Tony's been ready since breakfast!"));
        place(11,11.5f);
        assert(yam_spots[y->look].kind==YAM_PET);
        act();assert(!y->talking && game.cry==(k==YAM_EMILY?BD_NIDORAN_F:BD_NIDORAN_M));play_event();
        place(23,3);
        act();assert(y->room==YAM_UPSTAIRS);
        place(11,5);
        act();assert(y->talking && y->look==YAM_BOOKCASE);act();
        place(15,3);
        act();assert(y->room==YAM_DOWNSTAIRS);
        place(6,14);
        assert(y->look==YAM_HOME_EXIT);act();
        assert(!y->room && y->x==yam_spots[k].x && y->z>24);
    }
    // The two Cut gaps work independently. One opens the upper
    // clearing. Its south ledge only drops in the downhill direction.
    for(int gate=YAM_WEST;gate<=YAM_EAST;gate++) {
        float x=yam_spots[gate].x,z=yam_spots[gate].z;
        place(x,z+2);
        for(int i=0;i<10;i++)press((Controls){.up=1});
        assert(y->z>=z+1 && y->look==gate && !strcmp(yam_prompt(y),"Cut"));
        act();
        assert(y->trip==gate && !yam_prompt(y));
        wait_frames(20);
        assert(!(y->cleared&(1<<(gate-YAM_WEST))));
        wait_frames(28);
        assert(!y->trip && (y->cleared&(1<<(gate-YAM_WEST))));
        for(int i=0;i<16;i++)press((Controls){.up=1});
        assert(y->z<z-2.f);
    }
    place(10,19.7f);
    for(int i=0;i<9;i++)press((Controls){.up=-1});
    assert(y->trip==YAM_DROP);
    wait_frames(18);
    assert(!y->trip && y->z==25);
    for(int i=0;i<14;i++)press((Controls){.up=1});
    assert(y->z>=24.3f);

    // Trace the narrow path in both directions. The cave at the
    // elbow remains an inspection point while Yambera is isolated.
    int path=0;
    for(int j=0;j<60;j++)for(int i=0;i<60;i++)
        if(yam_trail(i,j)) {
            char t=yam_tile(0,i,j);
            assert(t=='C' || t=='M');
            path++;
        }
    assert(path==34 && yam_height(65,9)>yam_height(65,13)+5);
    place(65,13);
    assert(y->look==YAM_CLIMB && !strcmp(yam_prompt(y),"Rock Climb"));
    act();assert(y->trip==YAM_CLIMB);wait_frames(60);
    assert(!y->trip && y->x==65 && y->z==9);
    static const int trail[][2]={{65,9},{63,9},{75,9},{75,13},{91,13},{91,17},
        {101,17},{101,15},{101,17},{103,17},{103,21},{107,21},{107,29}};
    int last=(int)(sizeof(trail)/sizeof(*trail))-1;
    for(int i=1;i<=last;i++) {
        walk_to(trail[i][0],trail[i][1]);
        if(i==7) {
            act();assert(!y->talking && !y->room);
        }
    }
    for(int i=0;i<9;i++)press((Controls){.up=-1});
    assert(y->z<30 && !y->trip);
    assert(y->look>=YAM_HIDDEN && !strcmp(yam_prompt(y),"Check"));
    act();play_event();assert(bag_quantity(&y->bag,BAG_CALCIUM)==1);
    assert(y->look==YAM_RIDGE && !strcmp(yam_prompt(y),"Look out"));
    act();assert(y->view==YAM_RIDGE_VIEW);wait_frames(30);
    act();assert(y->view==1);
    press((Controls){.cancel=true});act();
    assert(y->view==YAM_RIDGE_VIEW);
    press((Controls){.prev=true});assert(y->view==YAM_OVERLOOKS);
    press((Controls){.reset=true});
    assert(!y->view && y->z>29 && y->x>106);
    for(int i=last;i>=0;i--)walk_to(trail[i][0],trail[i][1]);
    assert(y->look==YAM_CLIMB);
    act();wait_frames(60);
    assert(!y->trip && y->x==65 && y->z==13);
    // Enter from the grass, then land beside the yellow TM. This is a
    // temporary find. It must never enter the save's real Bag.
    place(83,75);y->facing=0;wait_frames(1);
    assert(y->look==YAM_BOARD && !strcmp(yam_prompt(y),"Surf"));
    act();wait_frames(21);
    assert(y->sailing && !y->trip && y->z==77);
    place(53,99);y->facing=0;wait_frames(1);
    assert(!y->look); // no dismount through the bridge railing
    // Approach from a real water tile. (59,87) is the island itself.
    assert(yam_tile(0,29,44)=='~' && yam_tile(0,29,43)=='g');
    place(59,89);
    assert(y->look==YAM_DOCK && !strcmp(yam_prompt(y),"Land"));
    act();wait_frames(21);
    assert(!y->sailing && y->look==YAM_DISC && !y->found && y->z==87 && y->x<58.1f);
    act();assert(y->found && y->talking);play_event();assert(bag_quantity(&y->bag,BAG_TM_CALM_MIND)==1);
    wait_frames(18);
    assert(y->look!=YAM_DISC);
    place(71,64.5f);
    assert(yam_spots[y->look].kind==YAM_SIGN);
    act();assert(y->talking);play_event();
    assert(strstr(log_text,"roots that will never be broken."));
    // Even after visiting Ralph's house, the animal beside the bridge
    // has its own cry and doesn't inherit Tony's dialogue.
    place(60.47f,97);
    assert(y->look==YAM_SLOWPOKE && yam_companion(y)==BD_SLOWPOKE_GALAR);
    act();assert(!y->talking && game.cry==BD_SLOWPOKE_GALAR);play_event();
    place(51,103);act();play_event();
    assert(strstr(log_text,"Bamboo Rod over on Mikan Island."));
    assert(bag_add(&y->bag,BAG_BAMBOO_ROD,1));
    act();play_event();assert(bag_quantity(&y->bag,BAG_GOOD_ROD)==1);
    assert(strstr(log_text,"I got a spare. Take it!") && strstr(log_text,"want results!"));
    act();play_event();assert(!strstr(log_text,"I got a spare."));
    place(27,45);act();play_event();assert(strstr(log_text,"The local Slowpoke seem to be quite fond of them."));
    place(101,71);act();play_event();assert(bag_quantity(&y->bag,BAG_CHOPLE_BERRY)==1);
    act();play_event();assert(strstr(log_text,"There's nothing here…"));
    test_tree(34);
    place(68,41);act();
    assert(!y->talking && !y->room);
    press((Controls){.start=true});
    assert(a.mode==PLAY_TITLE && game.cue==original);
    assert(game.x==x && game.z==z && game.area==area && !memcmp(&game.visited,&visits,sizeof(visits)));
    assert(a.seed==seed && !a.played && !a.practice.active && !a.island_gifts);
    assert(!memcmp(&party,&a.party,sizeof party) && !memcmp(&boxes,&a.boxes,sizeof boxes));
    assert(!memcmp(&bag,&a.bag,sizeof bag));
    press((Controls){.team=true});act();
    assert(y->fly==1 && !y->view && !y->talking && !y->room);
    assert(!y->cleared && !y->found && !y->sailing && !y->trip);
    assert(!y->shakes && !yam_birds_released(y));
    test_tree(35);
    press((Controls){.start=true});
    press((Controls){.reset=true});
    assert(a.mode==PLAY_FIELD && a.quick);
    adventure_free(&a);
    puts("Yambera: walk/run, day/night, both chases + detours, TM45, fifth shake from both sides, six views, two bridges, both homes and pets, Dyna Tree, Cut, ledge, Rock Climb, Surf, TM and story isolation passed");
}
