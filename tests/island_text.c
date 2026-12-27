#include "island_text.h"
#include "indoors.h"
#include "world.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static char text[713], speaker[24];

static void expect(IslandLine line,const char *who,const char *what,const char *extra) {
    assert(island_read(line,text,sizeof(text),speaker,"Orange",extra));
    assert(!strcmp(speaker,who) && !strcmp(text,what));
}

static void all_lines(void) {
    unsigned count=0,max=0;
    for (IslandLine line=1;line<ISLE_COUNT;line++) {
        assert(island_read(line,text,sizeof(text),speaker,"Orange","Pokémon\npocket\n1234"));
        size_t n=strlen(text);
        assert(n && n<sizeof(text) && strlen(speaker)<sizeof(speaker));
        assert(text[0]!=' ' && text[n-1]!=' ' && !strstr(text,"\n\n") && !strstr(text,"  "));
        assert(!strpbrk(text,"#@{}>") && !strpbrk(speaker,"\n@#{}"));
        if (!strstr(text,"<-")) assert(!strchr(text,'<'));
        for (unsigned i=0;i<n;i++) {
            unsigned v=(unsigned char)text[i];
            if (v==0xc3) {assert((unsigned char)text[++i]==0xa9);continue;}
            assert(v=='\n' || (v>=32 && v<=126));
        }
        if (n>max) max=(unsigned)n;
        IslandLine next=island_next(line);
        if (next!=ISLE_NONE) {
            assert(next>line && next<ISLE_COUNT);
            count++;
        }
        char copy[713],name[24];
        assert(island_read(line,copy,(unsigned)n+1,name,"Orange","Pokémon\npocket\n1234"));
        assert(!strcmp(text,copy) && !strcmp(name,speaker));
        assert(!island_read(line,copy,(unsigned)n,name,"Orange","Pokémon\npocket\n1234"));
        assert(!copy[0] && !name[0]);
    }
    assert(ISLE_COUNT==1014 && count==34 && max==676);
    assert(!island_read(ISLE_NONE,text,sizeof(text),speaker,"Orange",NULL));
    assert(!island_read(ISLE_COUNT,text,sizeof(text),speaker,"Orange",NULL));
    assert(!island_read(ISLE_LaprasText,text,0,speaker,"Orange",NULL));
    assert(!island_read(ISLE_LaprasText,NULL,7,speaker,"Orange",NULL));
    assert(!island_read(ISLE_ReceivedItemText,text,sizeof(text),speaker,"Orange",NULL));
    assert(!island_read(ISLE_ReceivedItemText,text,sizeof(text),speaker,NULL,"Berry"));
    assert(!island_read(ISLE_MartFinalPriceText,text,sizeof(text),speaker,NULL,"1\nBerry"));
    assert(!text[0] && !speaker[0]);
}

static void field_events(void) {
    unsigned count=0,trainers=0;
    for (unsigned i=0;i<AREAS+ROOM_COUNT;i++) {
        int area=i<AREAS?(int)i:-1;
        int room=i<AREAS?ROOM_OUTSIDE:(int)i-AREAS;
        assert(!island_default(area,room,true,0) && !island_default(area,room,false,0));
        for (unsigned j=1;j<=128;j++) {
            IslandLine object=island_default(area,room,false,j);
            IslandLine bg=island_default(area,room,true,j);
            count+=(object!=0)+(bg!=0);
            assert(object<ISLE_COUNT && bg<ISLE_COUNT);
            IslandLine seen=island_trainer(area,room,j,ISLE_SEEN);
            if (seen!=ISLE_NONE) {
                assert(seen==object);
                assert(island_trainer(area,room,j,ISLE_BEATEN)==seen+1);
                assert(island_trainer(area,room,j,ISLE_AFTER)==seen+2);
                trainers++;
            }
        }
    }
    assert(count==476 && trainers==77);
    assert(!island_default(-1,ROOM_OUTSIDE,true,1));
    assert(!island_default(AREAS,ROOM_OUTSIDE,false,1));
    assert(!island_default(MIKAN,ROOM_COUNT,false,1));
    assert(!island_default(ROUTE51,ROOM_OUTSIDE,false,~0u));
    assert(!island_trainer(ROUTE51,ROOM_OUTSIDE,8,3));
    assert(island_default(MIKAN,ROOM_OUTSIDE,false,7)==ISLE_MikanBlackbeltText);
    assert(island_default(MIKAN,ROOM_OUTSIDE,true,7)==ISLE_MikanIslandRanchSignText);
    assert(island_default(TANGELO,ROOM_OUTSIDE,true,2)==ISLE_TangeloCenterSignText);
    assert(island_default(TANGELO,ROOM_OUTSIDE,false,10)==ISLE_LaprasText);
    assert(island_default(TANGELO,ROOM_TANGELO_NORTH_HOUSE,false,1)==ISLE_TangeloNorthHouseOfficerJennyText1);
    assert(island_default(TANGELO,ROOM_TANGELO_EAST_HOUSE,false,2)==ISLE_TangeloEastHouseGentlemanText);
    assert(island_default(0,ROOM_MIKAN_GYM,false,4)==ISLE_CissyBeforeBattleText);
    assert(island_trainer(0,ROOM_MIKAN_GYM,5,ISLE_AFTER)==ISLE_SwimmerFAllieAfterText);
    assert(island_trainer(JUNGLE,ROOM_OUTSIDE,11,ISLE_BEATEN)==ISLE_BugCatcherFMicaBeatenText);
    assert(island_trainer(ROUTE51,ROOM_OUTSIDE,8,ISLE_SEEN)==ISLE_YoungsterAlexSeenText);
    assert(island_default(0,ROOM_ROUTE_53_GATE,false,4)==ISLE_PokeScanTextIntroduction);
    assert(island_default(0,ROOM_ROUTE_53_GATE_2F,false,1)==ISLE_CharlieTradeIntroText);
    assert(island_default(0,ROOM_ROUTE_52_CENTER,false,1)==ISLE_NurseDayText);
    assert(island_default(0,ROOM_TANGELO_MART,false,1)==ISLE_MartWelcomeText);
    assert(island_default(ALTERING_CAVE,ROOM_OUTSIDE,true,1)==ISLE_AlteringCaveStrangeDeviceText);
}

int main(void) {
    all_lines();
    field_events();
    expect(ISLE_Route51SignText,"","Route 51",NULL);
    expect(ISLE_TangeloIslandSignText,"","Tangelo Island\nWhere all walks of life meet on soft sands.",NULL);
    expect(ISLE_CissyBeatenSignText,"","Mikan Island Gym\nCertified Trainers\nCross\nTracey\nOrange",NULL);
    expect(ISLE_MikanIslandGymSignText,"","Mikan Island Gym\nLeader: Cissy\nThe sincere, hot-blooded beauty!",NULL);
    expect(ISLE_ReceivedItemText,"","Orange received Bamboo Rod.","Bamboo Rod");
    expect(ISLE_UseWhirlpoolText,"","Lapras used Whirlpool!","Lapras");
    expect(ISLE_MayPassWhirlpoolText,"","It's a vicious whirlpool!\nA Pokémon may be able to pass it.",NULL);
    expect(ISLE_NavelIslandSignpost_3Text,"","Navel Island Gym\nLeader: Danny\nThe cool, down-to-earth Hiker!",NULL);
    expect(ISLE_UsedSurfText,"","Lapras used Surf!","Lapras");
    expect(ISLE_MartFinalPriceText,"Clerk","3 Poké Ball(s) will be $600.","3\nPoké Ball\n600");
    expect(ISLE_PutItemInPocketText,"","Orange put the Potion in the Bag.","Potion\nBag");
    expect(ISLE_PokeScanTextNeedMore,"Charity","Catch 20 kinds of Pokémon first.\nYou need 8 more!","8");
    expect(ISLE_SentaPracticeScript_PerfectText,"Senta","All 45! You earned that Platinum Medal!",NULL);
    expect(ISLE_HopeMenu_3,"","Special Pokémon",NULL);
    expect(ISLE_BerryGDColors_5,"","Pink",NULL);
    expect(ISLE_MakePokeblockFromBerry_ConfirmText,"Berry Master's Grandkid",
           "Use Oran Berry to make a Pokéblock?","Oran Berry");
    expect(ISLE_LaprasText,"Lapras","Gyuuoh!",NULL);
    expect(island_next(ISLE_LaprasText),"","Lapras seems to be ready to join you. Take Lapras?",NULL);
    assert(!island_next(ISLE_Gossip1Text2_Part3));
    assert(island_next(island_next(ISLE_Gossip1Text2))==ISLE_Gossip1Text2_Part3);
    assert(island_read(ISLE_Gossip6Text,text,sizeof(text),speaker,"Orange",NULL));
    assert(!strcmp(speaker,"Aria") && strstr(text,"stars fall like rain"));
    assert(island_read(island_next(ISLE_TangeloCrossEncounterText),text,sizeof(text),speaker,"Orange",NULL));
    assert(!strcmp(speaker,"Cross") && strstr(text,"I am Cross"));
    expect(island_next(ISLE_MateosHouseBrockText1),"Brock",
           "Fwahaha! No problem! Consider that Crystal Onix found!",NULL);
    expect(ISLE_PinkanIslandSignText,"",
           "Pinkan Island\nTrespassers will be detained. Only Pokémon trainers with a Pokédex will be permitted.",NULL);
    printf("Island dialogue: %d records, 34 continuations, 476 defaults and 77 trainer triples\n",ISLE_COUNT-1);
    return 0;
}
