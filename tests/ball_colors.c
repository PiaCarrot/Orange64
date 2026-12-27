// Link with ball_colors.c, party.c, battle.c, battle_data.c and bag.c.
#include "ball_colors.h"
#include "bag.h"
#include "battle.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "pickup.inc"

enum { VERTICES=sizeof(pickup_mesh)/sizeof(pickup_mesh[0]) };
_Static_assert(VERTICES==125,"The Ball markings use the closed pickup mesh");

static void caught_data(void) {
    PartyMon m;
    assert(party_generate(&m,BD_EEVEE_PARTNER,5,117));
    assert(party_ball(&m)==0x0203 && party_ball(NULL)==0x0203);
    party_set_item(&m,BAG_GS_BALL_KEY);
    for (int raw=0;raw<256;raw++) {
        m.bytes[PM_CAUGHT_BALL]=raw;
        PartyMon before=m;
        int n=raw%64;
        uint16_t expected=n>=1 && n<=40?0x01ff+n:0x0203;
        assert(party_ball(&m)==expected);
        assert(!memcmp(&before,&m,sizeof(m)));
    }

    // Active slot two follows a fainted lead and an egg. The held item
    // and time of capture must not influence the Ball that gets thrown.
    Party party;
    Bag bag;
    Battle b;
    party_init(&party);
    bag_init(&bag);
    for (int i=0;i<4;i++) {
        m.bytes[PM_CAUGHT_BALL]=0xc0|(i==2?40:i+1);
        assert(party_add(&party,&m));
    }
    party.slot[0].bytes[PM_HP]=0;
    party.slot[0].bytes[PM_HP+1]=0;
    party.slot[1].bytes[PM_FORM]|=PARTY_EGG;
    PartyMon wild;
    assert(party_generate(&wild,BD_PIDGEY,3,12));
    battle_init(&b,&party,&bag,13);
    assert(battle_begin(&b,&wild) && b.active==2);
    assert(party_ball(party_peek(b.party,b.active))==BAG_GS_BALL);
    while (b.phase==BATTLE_EVENT) assert(battle_advance(&b));
    assert(battle_choose(&b,BATTLE_SWITCH,3));
    while (b.phase==BATTLE_EVENT) assert(battle_advance(&b));
    assert(b.active==3 && party_ball(party_peek(b.party,b.active))==BAG_POKE_BALL);
}

static int red(uint32_t c) { return (c>>16)&255; }
static int green(uint32_t c) { return (c>>8)&255; }
static int blue(uint32_t c) { return c&255; }

static void finishes(void) {
    static uint32_t samples[40][VERTICES];
    for (int i=0;i<40;i++) {
        uint16_t id=0x0200+i;
        assert(ball_color(id,INT_MIN,0x123456)==0x123456);
        assert(ball_color(id,-1,0x123456)==0x123456);
        assert(ball_color(id,125,0x123456)==0x123456);
        assert(ball_color(id,INT_MAX,0x123456)==0x123456);
        int changed=0;
        for (int v=0;v<VERTICES;v++) {
            uint32_t orig=pickup_mesh[v].color;
            uint32_t color=ball_color(id,v,orig);
            samples[i][v]=color;
            changed+=color!=orig;
            assert(!(color>>24) && color==ball_color(id,v,orig));
            if (i==3) assert(orig==color);
        }
        assert(i==3?!changed:changed>0);
        assert(samples[i][124]==0xffffff);
        for (int j=0;j<i;j++) assert(memcmp(samples[j],samples[i],sizeof(samples[i])));
    }

    // Only the permanent Ball pocket is accepted. In particular, neither
    // GS_BALL_KEY nor the one-byte capture code is treated as GS_BALL.
    for (int id=0;id<65536;id++) {
        if (id>=0x0200 && id<=0x0227) continue;
        for (int v=0;v<VERTICES;v++)
            assert(ball_color(id,v,0x12ab34)==0x12ab34);
    }
    uint32_t c=samples[0][2]; // purple cap on Master
    assert(blue(c)>red(c) && red(c)>green(c));
    c=samples[0][16]; // pink shoulder
    assert(red(c)>blue(c) && blue(c)>green(c));
    c=samples[1][3]; // Ultra's yellow horseshoe
    assert(red(c)>green(c) && green(c)>blue(c)*2);
    assert(red(samples[1][4])<80);
    c=samples[2][5]; // Great's blue shell
    assert(blue(c)>red(c)*2 && blue(c)>green(c));
    c=samples[2][16]; // Great's red wing
    assert(red(c)>green(c)*2 && red(c)>blue(c)*2);
    c=samples[11][5];
    assert(red(c)==green(c) && red(c)==blue(c));
    assert(red(samples[11][62])>green(samples[11][62])*2);
    c=samples[39][2]; // GS gold and silver
    assert(red(c)>green(c) && green(c)>blue(c)*2);
    c=samples[39][33];
    assert(red(c)==green(c) && blue(c)>green(c));
    for (int i=28;i<=36;i++) {
        c=samples[i][33];
        assert(red(c)>green(c) && green(c)>blue(c));
    }
}

static void pickup_colors(void) {
    int count=0;
    for(int id=0;id<=UINT16_MAX;id++) {
        uint32_t c=pickup_lid(id,0xff3415);
        if(id>=BAG_TM_FOCUS_PUNCH && id<=BAG_TM_TRICK_ROOM) {
            assert(red(c)>240 && green(c)>210 && blue(c)<40);
            count++;
        } else assert(c==0xff3415);
    }
    assert(count==92);
    for(int v=0;v<31;v++) {
        uint32_t base=pickup_mesh[v].color, gold=pickup_lid(BAG_TM_FOCUS_BLAST,base);
        assert(red(gold)>=green(gold) && green(gold)>blue(gold));
        assert(red(gold)+1==red(base));
        assert(pickup_lid(BAG_GREAT_BALL,base)==base);
    }
}

int main(void) {
    caught_data();
    finishes();
    pickup_colors();
    puts("Ball checks passed: 256 caught bytes, all 16-bit IDs, 40 finishes, 92 yellow TMs, active slot and switch");
}
