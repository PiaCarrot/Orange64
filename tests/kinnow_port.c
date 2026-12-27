// Touch every street conversation and exercise the real service with
// regular story access. Test that the Field Test desk stays inaccessible.
#define main prior_journey
#include "journey.c"
#undef main

static void appointment(void) {
    outside(KINNOW,LOCAL,1);
    REQUIRE(strstr(s->text,"James") && strstr(s->text,"Silver Cap") &&
            strstr(s->text,"permanent") && !strcmp(s->speaker,"James's father"));
    dismiss();
    REQUIRE(a.mode==PLAY_RECORDS && a.records.screen==RECORD_TRAINING);
    REQUIRE(a.records.direct && a.records.menu==TRAIN_CAP);
}

static void choose(int dx,int dy) {
    records_update(&a,&g,(Controls){0},(MenuInput){.x=dx,.y=dy},1.f/30.f);
}
int main(void) {
    reset(true);
    a.quick=a.practice.field_test=false;
    coast(KINNOW);
    REQUIRE(!g.sailing && !solid(tile(g.x,g.z)));
    for(int id=2;id<=9;id++) {
        outside(KINNOW,LOCAL,id);
        REQUIRE(*s->speaker && *s->text && !strstr(s->text,"nothing else"));
        dismiss();
        REQUIRE(a.mode==PLAY_FIELD && g.dialog<0);
    }
    PartyMon extra;
    REQUIRE(party_generate(&extra,BD_RHYDON,36,17));
    REQUIRE(party_add(&a.party,&extra));
    PartyMon *p=party_at(&a.party,0);
    BattleMon mon;
    party_read(p,&mon);
    for(int i=0;i<6;i++)mon.iv[i]=i+1;
    party_write(p,&mon);
    REQUIRE(bag_add(&a.bag,BAG_GOLD_CAP,1));
    REQUIRE(bag_add(&a.bag,BAG_SILVER_CAP,1));
    PartyMon start=*p;
    appointment();
    choose(1,0);
    REQUIRE(a.records.selection==1 && a.records.row==0);
    choose(-1,0);
    ok();
    REQUIRE(a.records.action==RECORD_CONFIRM);
    // A changed direction cannot swap the recipient after confirming.
    choose(1,1);
    REQUIRE(a.records.selection==0 && a.records.row==0);
    cancel();cancel();
    REQUIRE(!memcmp(p,&start,sizeof(start)) && a.mode==PLAY_FIELD && g.dialog<0);
    appointment();
    choose(0,-1);
    REQUIRE(a.records.row==6);
    ok();ok();
    REQUIRE(a.notice && a.records.menu==TRAIN_CAP && !a.records.action);
    REQUIRE(bag_quantity(&a.bag,BAG_SILVER_CAP)==0);
    REQUIRE(bag_quantity(&a.bag,BAG_GOLD_CAP)==1);
    party_read(p,&mon);
    for(int i=0;i<6;i++)REQUIRE(mon.iv[i]==(i==3?31:i+1));
    ok();
    ok();
    REQUIRE(a.notice && strstr(a.notice,"maximum"));
    ok();
    choose(0,1);
    ok();ok();
    REQUIRE(a.notice && a.records.menu==TRAIN_CAP && !a.records.action);
    REQUIRE(bag_quantity(&a.bag,BAG_GOLD_CAP)==0);
    party_read(p,&mon);
    for(int i=0;i<6;i++)REQUIRE(mon.iv[i]==31);
    ok();cancel();idle();
    REQUIRE(a.mode==PLAY_FIELD && g.dialog<0 && !a.practice.field_test);
    puts("Kinnow Port passed all nine residents, training, cancel, Silver and Gold Caps and direct exit");
    adventure_free(&a);
    return 0;
}
