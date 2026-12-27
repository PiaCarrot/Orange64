// Drive the same event interpreter used by the N64. Tests for individual
// branches place Orange on a specific side of the target, never change a flag.
static char log_text[4096];
static int log_used;
static int calls[6];
static int hearts;
// A speaker tag belongs on the plate, including on continuation pages.
// Also check names spoken about someone else on either line.
static void check_dialogue_line(const char *line) {
    assert(line && *line && story_width(line)<=STORY_WIDTH);
    assert(!strstr(line,"Emily:") && !strstr(line,"Ralph:"));
    assert(!strstr(line,"EMILY") && !strstr(line,"RALPH"));
    assert(!strstr(line,"TONY") && !strstr(line,"MARIA"));
}
static void visit_page(void) {
    const YamPage *p=yam_page(y);
    assert(p);
    check_dialogue_line(p->first);
    if(p->second)check_dialogue_line(p->second);
    assert((p->voice==YA_EMILY)==(p->speaker && !strcmp(p->speaker,"Emily")));
    assert((p->voice==YA_RALPH)==(p->speaker && !strcmp(p->speaker,"Ralph")));
    log_used+=snprintf(log_text+log_used,sizeof(log_text)-log_used,"%s%s%s%s%s\n",
                       p->speaker?p->speaker:"",p->speaker?": ":"",
                       p->first,p->second?" ":"",p->second?p->second:"");
    assert(log_used<(int)sizeof(log_text));
}
static int play_event(void) {
    int pages=0;
    log_text[log_used=0]=0;
    memset(calls,0,sizeof(calls));
    hearts=0;
    for(int i=0;i<1800;i++) {
        if(game.cry==BD_NIDORAN_F)calls[0]++;
        if(game.cry==BD_NIDORAN_M)calls[1]++;
        if(game.cry>=BD_ARTICUNO_GALAR && game.cry<=BD_MOLTRES_GALAR)
            calls[2+game.cry-BD_ARTICUNO_GALAR]++;
        if(y->event.heart==YA_MARIA || y->event.heart==YA_TONY)hearts|=1<<y->event.heart;
        if(y->event.quiet)assert(game.cue==MUSIC_NONE);
        if(y->talking) {
            visit_page();
            pages++;
            int n=y->page;
            wait_frames(5);
            assert(y->talking && y->page==n); // pages never autoadvance
            if(pages%2)act();else press((Controls){.cancel=true});
        } else if(y->event.active || y->event.fade>0 || y->contact>0)wait_frames(1);
        else {wait_frames(2);return pages;}
    }
    assert(!"Yambera event stuck");
    return -1;
}
static void check_pos(int i,int x,int z) {
    const YamFigure *p=y->event.cast+i;
    if(!p->visible || p->x!=x*2+1 || p->z!=z*2+1) {
        fprintf(stderr,"Actor %d wanted %d,%d got %.2f,%.2f (%d)\n",i,x,z,(p->x-1)/2,(p->z-1)/2,p->visible);
        assert(false);
    }
}
static void encounter(int i,int x,int z) {
    place(2*x+1,2*z+1);
    if(y->look!=YAM_ACTOR+i) {
        fprintf(stderr,"Actor %d missing at %d,%d, prompt %d\n",i,x,z,y->look);
        assert(false);
    }
    act();play_event();
}
static void start_chase(int col) {
    assert(!yam_at_home(y) && !yam_chasing(y));
    y->yaw=0;
    assert(y->x==53 && y->z==13);
    int old=game.clock.source;
    game.clock.source=12*3600;
    for(int i=0;i<12;i++)press((Controls){.up=-.5f});
    assert(game.cue==MUSIC_YAMBERA);
    assert(game.speed>2.39f && game.speed<2.41f && game.gait<.01f);
    game.clock.source=22*3600;
    for(int i=0;i<17;i++)press((Controls){.up=-.5f,.fast=true});
    assert(game.cue==MUSIC_YAMBERA_NIGHT);
    assert(game.speed>7.49f && game.gait>.97f);
    game.clock.source=old;
    if(col==27)for(int i=0;i<8;i++)press((Controls){.right=1});
    for(int f=0;f<22 && !y->event.active;f++)press((Controls){.up=-1});
    assert(y->event.scene==YS_ENTRANCE && y->event.col==col);
    assert(play_event()==7);
    assert(strstr(log_text,"Emily: Oh! Did you see her?\nEmily: That was Maria, my Nidoran♀! Please, help me find her!"));
    assert(strstr(log_text,"Emily: First? You saw Maria run!\nRalph: And I saw Tony up above the ledge!"));
    assert(strstr(log_text,"Ralph: My Nidoran♂ ran off too. Help me find him first!"));
    assert(strstr(log_text,"Emily: Fine! I'll look down by the Move Reminder!"));
    assert(calls[0]==1 && game.speed==0 && y->x==53 && y->z==25 && yam_chasing(y));
    check_pos(YA_RALPH,19,12);check_pos(YA_EMILY,20,20);
    check_pos(YA_MARIA,18,54);check_pos(YA_TONY,5,9);
    encounter(YA_RALPH,18,12);assert(strstr(log_text,"Ralph: Tony! Where are you?"));
    encounter(YA_EMILY,21,20);assert(strstr(log_text,"Emily: I hope Maria's okay…"));
}
static void pursue_maria(bool mistakes) {
    if(mistakes) {
        encounter(YA_MARIA,18,55);check_pos(YA_MARIA,14,51);
        encounter(YA_MARIA,14,52);assert(strstr(log_text,"Maybe try the other side?"));
        encounter(YA_MARIA,13,51);check_pos(YA_MARIA,18,54);
    }
    encounter(YA_MARIA,17,54);check_pos(YA_MARIA,49,34);
    if(mistakes) {
        encounter(YA_MARIA,49,35);check_pos(YA_MARIA,18,54);
        encounter(YA_MARIA,17,54);
    }
    encounter(YA_MARIA,48,34);check_pos(YA_MARIA,43,24);
    if(mistakes) {
        encounter(YA_MARIA,42,24);check_pos(YA_MARIA,49,34);
        encounter(YA_MARIA,48,34);
    }
    encounter(YA_MARIA,43,25);check_pos(YA_MARIA,19,29);
    if(mistakes) {
        encounter(YA_MARIA,19,30);check_pos(YA_MARIA,43,24);
        encounter(YA_MARIA,43,25);
    }
    encounter(YA_MARIA,18,29);
}
static void pursue_tony(bool mistakes) {
    if(mistakes) {
        encounter(YA_TONY,5,8);check_pos(YA_TONY,5,3);
        encounter(YA_TONY,5,4);assert(strstr(log_text,"Tony looks down the path. You're blocking his way!"));
        encounter(YA_TONY,5,2);check_pos(YA_TONY,5,9);
    }
    encounter(YA_TONY,4,9);check_pos(YA_TONY,12,13);
    if(mistakes) {
        encounter(YA_TONY,11,13);check_pos(YA_TONY,5,9);
        encounter(YA_TONY,4,9);
    }
    encounter(YA_TONY,12,12);check_pos(YA_TONY,35,20);
    if(mistakes) {
        encounter(YA_TONY,35,21);check_pos(YA_TONY,12,13);
        encounter(YA_TONY,12,12);
        encounter(YA_TONY,34,20);check_pos(YA_TONY,12,13);
        encounter(YA_TONY,12,12);
    }
    encounter(YA_TONY,36,20);check_pos(YA_TONY,24,29);
    if(mistakes) {
        encounter(YA_TONY,24,28);check_pos(YA_TONY,35,20);
        encounter(YA_TONY,36,20);
    }
    encounter(YA_TONY,25,29);
}
static void reunion(void) {
    assert(hearts==((1<<YA_MARIA)|(1<<YA_TONY)));
    assert(calls[0] && calls[1]);
    assert(strstr(log_text,"Ralph: Tony! Hey, look at them…"));
    assert(strstr(log_text,"Ralph: I'm sorry, Emily. I made it a contest."));
    assert(strstr(log_text,"Emily: Together!\nEmily: Thanks, trainer!"));
    assert(strstr(log_text,"I guess Tony knew how he felt before I did."));
    assert(strstr(log_text,"Orange received TM45 Attract."));
    assert(bag_quantity(&y->bag,BAG_TM_ATTRACT)==1);
    assert(yam_at_home(y) && !yam_chasing(y) && y->x==47 && y->z==57);
    for(int id=YA_MARIA;id<=YA_RALPH;id++)assert(!y->event.cast[id].visible);
    place(53,23);assert(!y->event.active);
}
static void test_chase(void) {
    start_chase(26);
    pursue_maria(true);check_pos(YA_MARIA,21,29);
    assert(strstr(log_text,"It pricks up its ears. Waiting for someone?"));
    place(24,25);act();
    assert(y->room==YAM_DOWNSTAIRS && !yam_companion(y));
    place(9,11.5f);assert(!y->look);
    place(6,14);act();
    check_pos(YA_MARIA,21,29);check_pos(YA_TONY,5,9);
    pursue_tony(true);reunion();
    press((Controls){.start=true});press((Controls){.team=true});act();
    assert(!bag_quantity(&y->bag,BAG_TM_ATTRACT));
    start_chase(27);
    pursue_tony(false);check_pos(YA_TONY,22,29);
    assert(strstr(log_text,"Waiting for someone?"));
    pursue_maria(false);reunion();
}
static void test_tree(int col) {
    for(int i=0;i<6;i++) {
        place(2*col+1,61);
        assert(y->look && yam_spots[y->look].kind==YAM_TREE);
        act();assert(y->shake>0);
        play_event();
        assert(y->shakes==(i==5?5:i+1));
        if(i<4)assert(!strcmp(log_text,"The tree glows softly.\n"));
        else assert(strstr(log_text,"The tree hums with a strange power, and there are large fruits growing."));
        assert(yam_birds_released(y)==(i>=4));
        for(int k=0;k<3;k++) {
            assert(calls[k+2]==(i==4));
            assert(!y->event.cast[YA_ARTICUNO+k].visible);
        }
        assert(game.cue==(island_period(&game.clock)==IW_NITE?MUSIC_YAMBERA_NIGHT:MUSIC_YAMBERA));
    }
}

static void test_street(void) {
    unsigned moved=0;
    for(int n=0;n<60*30;n++) {
        wait_frames(1);
        for(int i=0;i<YAM_RESIDENTS;i++) {
            const YamWalker *w=y->locals+i;
            float x,z;
            assert(yam_location(y,YAM_FIRST_LOCAL+i,&x,&z)==w);
            assert(fabsf(w->dx)<=4 && fabsf(w->dz)<=4);
            if(i==1 || i==2)assert(w->dir==YD_UP && !w->walk);
            if(i==3)assert(w->dx==0 && w->dz==0);
            if(i==5)assert(fabsf(w->dx)<=2 && w->dz==0);
            if(!w->walk)continue;
            moved|=1u<<i;
            char tile=yam_tile(YAM_TOWN,(int)(x*.5f),(int)(z*.5f));
            assert(tile=='.' || tile=='g');
        }
    }
    assert(moved==((1<<0)|(1<<4)|(1<<5)));
    // Address the patrolling fan at her actual position and hold the
    // page open. Collision and the conversation should agree throughout.
    float x,z;
    yam_location(y,YAM_FIRST_LOCAL+5,&x,&z);
    place(x,z+2);assert(y->look==YAM_FIRST_LOCAL+5);
    act();assert(y->talking);
    YamWalker before=y->locals[5];
    wait_frames(90);
    assert(y->locals[5].dx==before.dx && y->locals[5].dz==before.dz);
    play_event();
    assert(strstr(log_text,"Poké Fan: Ralph and Emily are good kids"));
    // No Dig user in a title visit. Checking the two patches repeatedly
    // cannot collect a hidden item or change any save flag.
    for(int n=0;n<4;n++) {
        place(n%2?1:53,n%2?19:63);
        assert(y->look>=YAM_HIDDEN && !strcmp(yam_prompt(y),"Dig"));
        act();play_event();
        assert(strstr(log_text,"A Pokémon may be able to Dig here."));
        assert(!y->hidden);
    }
    place(23,31);y->facing=0;wait_frames(1);
    act();play_event();assert(bag_quantity(&y->bag,BAG_MAX_LURE)==1);
    place(33,47);y->facing=0;wait_frames(1);
    act();play_event();assert(bag_quantity(&y->bag,BAG_SWEET_APPLE)==1);
    place(29,63);act();play_event();assert(bag_quantity(&y->bag,BAG_CALM_MINT)==1);
}
