// The eastern map sequence uses the controller, real dialogue pages, battle
// requests and source warp destinations. Skip only the walks between fixtures.
#define main existing_journey_tests
#include "journey.c"
#undef main
#include "fixture_cart.h"
#include "cave_details.h"

static void until_prompt(void) {
    for(int n=0;s->line && (!s->ask || s->text[s->offset]);n++) {REQUIRE(n<210);ok();}
    REQUIRE(s->ask==ASK_YES);
}
static void stand_at(int x,int z,float dir) {
    g.x=shore_x(g.area,x);g.z=shore_z(g.area,z);
    g.dir=g.facing=dir;g.yaw=0;g.sailing=false;
    g.speed=0;g.nearby=-1;
    REQUIRE(!solid(tile(g.x,g.z)));
    idle();
}
static void walk_in(int x,int z,int dx,int dz) {
    g.x=shore_x(g.area,x)-(dx>0?1.04f:dx<0?-1.04f:0);
    g.z=shore_z(g.area,z)-(dz>0?1.04f:dz<0?-1.04f:0);
    g.yaw=0;g.dir=g.facing=atan2f(dx,dz);g.sailing=false;
    g.speed=0;g.nearby=-1;
    for(int i=0;i<7 && !s->line;i++)frame((Controls){.up=-dz,.right=dx});
    REQUIRE(s->line);
}
static void fight_wild(int species,bool trapped) {
    REQUIRE(a.mode==PLAY_BATTLE && a.duel.battle.fixed_trap==trapped);
    REQUIRE(party_species(&a.duel.battle.wild)==species);
    for(int n=0;a.mode==PLAY_BATTLE;n++) {REQUIRE(n<18000);ok();}
    REQUIRE(a.duel.battle.result==BATTLE_WON);
    dismiss();
}
static void guide(void) {
    reset(true);
    coast(FUKUHARA_1F);
    walk_in(16,4,1,0);
    duel(CH_FUKUHARA_TRACEY,true);
    REQUIRE(seen[ISLE_FukuharaTraceyChallengeText] && seen[ISLE_FukuharaTraceyRoute56Text]);
    REQUIRE((a.islands.east&EAST_FUKUHARA_TRACEY) && shore_hidden(&g,shore_find(g.area,LOCAL,1)));
    coast(ROUTE56_EAST);
    stand_at(8,10,0);
    for(int i=0;i<8;i++)frame((Controls){.up=-1});
    REQUIRE(a.mode==PLAY_FIELD && !s->line && g.area==ROUTE56_EAST);
    REQUIRE(!shore_gate(g.area,shore_x(g.area,12),shore_z(g.area,14)));
    REQUIRE(shore_exit(g.area,1)->to==shores[FUKUHARA_1F].map);
}
// A battle-type trap blocks Run. PokeDollEffect still allows escape
// and the script must finish the time trip after either outcome.
static void ancient_escape(void) {
    Battle *b=&a.duel.battle;
    REQUIRE(a.mode==PLAY_BATTLE && b->fixed_trap && party_species(&b->wild)==BD_URSALUNA_BLOODMOON);
    REQUIRE(bag_add(&a.bag,BAG_POKE_DOLL,1));
    for(int i=0;b->phase!=BATTLE_CHOICE;i++) {REQUIRE(i<1000);idle();}
    for(int i=0;a.duel.command!=CMD_RUN;i++) {REQUIRE(i<CMD_COUNT);frame((Controls){.up=-1});idle();}
    ok();
    REQUIRE(b->event.kind==BE_NO_ESCAPE);
    for(int i=0;b->phase!=BATTLE_CHOICE;i++) {REQUIRE(i<1000);idle();}
    REQUIRE(!b->turn);
    for(int i=0;a.duel.command!=CMD_BAG;i++) {REQUIRE(i<CMD_COUNT);frame((Controls){.up=-1});idle();}
    ok();
    REQUIRE(a.pack.screen==PACK_LIST);
    for(int i=0;a.pack.pocket!=bag_item(BAG_POKE_DOLL)->pocket;i++) {
        REQUIRE(i<BAG_POCKETS);frame((Controls){.right=1});idle();
    }
    for(int i=0;pack_item(&a.pack)!=BAG_POKE_DOLL;i++) {
        REQUIRE(i<100);frame((Controls){.up=-1});idle();
    }
    ok();ok();
    for(int i=0;a.mode==PLAY_BATTLE;i++) {REQUIRE(i<900);ok();}
    REQUIRE(b->result==BATTLE_FLED && !bag_quantity(&a.bag,BAG_POKE_DOLL));
    dismiss();
}
static void ancient(bool doll) {
    reset(true);coast(FUKUHARA_B3F);
    outside(g.area,SIGN,3);until_prompt();cancel();dismiss();
    REQUIRE(!(a.islands.east&EAST_BLOOD_MOON));
    outside(g.area,SIGN,4);dismiss();
    REQUIRE(g.blood_moon && a.islands.east&EAST_BLOOD_MOON);
    outside(g.area,SIGN,3);dismiss();
    REQUIRE(seen[ISLE_FukuharaOldAmberEmptyText] && bag_quantity(&a.bag,BAG_OLD_AMBER)==1);
    PartyMon p;
    REQUIRE(party_generate(&p,BD_CELEBI,45,101));
    party_set_nickname(&p,"Thyme");
    REQUIRE(party_add(&a.party,&p));
    coast(FUKUHARA_2F);
    walk_in(4,5,0,-1);until_prompt();REQUIRE(strstr(s->text,"Thyme"));cancel();dismiss();
    REQUIRE(g.celebi_declined && g.area==FUKUHARA_2F);
    coast(FUKUHARA_2F);
    walk_in(5,5,0,-1);dismiss();
    REQUIRE(g.area==FUKUHARA_PAST);
    near_spot(shore_find(g.area,DOOR,1));ok();
    REQUIRE(g.area==FUKUHARA_2F_PAST);
    near_spot(shore_find(g.area,CREATURE,1));ok();
    if(doll) ancient_escape();
    else fight_wild(BD_URSALUNA_BLOODMOON,true);
    REQUIRE(g.area==FUKUHARA_2F && (a.islands.east&EAST_TRAVEL_COMPLETE));
}
// Resolve each source quadrant independently. Press screen-up with an
// oblique camera, then try to steer backwards and rotate it throughout
// the slide. No move may turn, cut a corner or end between centers.
// Check what an ice cell represents as well as where it stops a slide.
// The little boulders and the crystal beds have identical collision.
static void landmark_tiles(void) {
    int ledges=0,rock=0,gems=0,glow=0,fossils=0,basalt=0,chips=0;
    for(int i=FUKUHARA_1F;i<=NAVEL_B1F;i++) {
        if(i>FUKUHARA_B3F && i<NAVEL_1F)continue;
        reset(true);coast(i);
        const ShoreArea *m=shores+i;
        for(int x=m->x;x<m->x+m->w;x+=SPAN)
        for(int z=m->z;z<m->z+m->d;z+=SPAN) {
            if(shore_base(i,x,z)!='#')continue;
            const uint8_t *shape=i>=NAVEL_1F?ice_quadrants:basalt_quadrants;
            int kind=(shape[block_at(x,z)]>>((z&2)+(x>>1&1)))&17;
            if(i>=NAVEL_1F){rock+=kind==1;gems+=kind==16;}
            else {basalt+=kind==1;chips+=kind==16;}
        }
    }
    for(unsigned j=0;j<sizeof(ice_beds)/sizeof(*ice_beds);j++) {
        IceBed b=ice_beds[j];
        REQUIRE(shore_base(b.area,b.x,b.z)=='#');
        glow+=b.cells;
    }
    for(unsigned j=0;j<sizeof(ice_falls)/sizeof(*ice_falls);j++) {
        IceFall f=ice_falls[j];
        REQUIRE(f.area==NAVEL_B1F || f.area==NAVEL_2F);
        ledges+=f.width;
    }
    for(unsigned j=0;j<sizeof(buried_shells)/sizeof(*buried_shells);j++) {
        BuriedShell b=buried_shells[j];
        REQUIRE(shore_base(b.area,b.x,b.z)=='#' && shore_base(b.area,b.x,b.z+2*b.side)!='#');
        if(!j || buried_shells[j-1].x!=b.x || buried_shells[j-1].z!=b.z)fossils++;
    }
    REQUIRE(rock==101 && gems==24 && glow==gems && ledges==12);
    REQUIRE(sizeof(ice_beds)/sizeof(*ice_beds)==4 && sizeof(ice_falls)/sizeof(*ice_falls)==2);
    REQUIRE(fossils==12 && basalt==127 && chips==100);
    REQUIRE(BALL_X==45 && BALL_Z==41 && SLOW_X==62 && SLOW_Z==54);
    REQUIRE(shore_base(NAVEL_1F,BALL_X,BALL_Z)=='I');
    for(int dx=-1;dx<=1;dx+=2)for(int dz=-1;dz<=1;dz+=2)
        REQUIRE(shore_base(NAVEL_1F,SLOW_X+dx,SLOW_Z+dz)=='I');
}
static void snow_trail(void) {
    // The walk and run cycles plant the leading foot at different
    // phases. Check position and spacing on a level stretch in town.
    for(int hz=20;hz<=60;hz+=10)for(int run=0;run<=1;run++) {
        float dt=1.f/hz,step=run?RUN_STEP:WALK_STEP;
        reset(true);coast(NAVEL);
        g.x=140;g.z=107;g.yaw=0;g.dir=g.facing=1.5707963f;
        g.sailing=false;g.mount=(Mount){0};
        for(int n=0;n<2*hz;n++) {
            unsigned prev=g.print_count;
            update(&g,(Controls){.right=run?1:.5f},dt);
            REQUIRE(g.print_count==prev+(g.sound==STEP));
        }
        REQUIRE(g.area==NAVEL && g.print_count>=5);
        REQUIRE(fabsf(g.x-140-2*(run?RUN_SPEED:WALK_SPEED))<.003f);
        for(unsigned i=0;i<g.print_count;i++) {
            const Footprint *p=&g.prints[i];
            REQUIRE(p->snow && p->left==!(i&1) && (p->z<107)==p->left);
            REQUIRE(fabsf(p->dx-1)<.001f && fabsf(p->dz)<.001f);
            if(i)REQUIRE(fabsf(p->x-g.prints[i-1].x-step)<.002f);
        }
        unsigned n=g.print_count;
        Footprint first=g.prints[0];
        for(int i=0;i<6*hz;i++)update(&g,(Controls){.orbit=1},dt);
        REQUIRE(g.print_count==n && g.time-g.prints[n-1].time>SNOW_PRINT_SECONDS);
        REQUIRE(g.prints[0].x==first.x && g.prints[0].z==first.z && g.prints[0].time==first.time);
        coast(NAVEL);REQUIRE(!g.print_count);
        g.x=142;g.z=107;g.yaw=0;g.mount.kind=RIDE_BOARD;
        for(int i=0;i<hz;i++)update(&g,(Controls){.right=.5f},dt);
        REQUIRE(g.x>144 && !g.print_count);
    }
    // The route on the other side of the gate uses different collision
    // tiles for snow. The gate transition itself clears the old tracks.
    reset(true);coast(ROUTE58_EAST);
    g.x=101;g.z=119;g.yaw=0;g.dir=g.facing=3.14159265f;
    g.sailing=false;g.mount=(Mount){0};
    for(int i=0;i<46;i++)update(&g,(Controls){.up=1},1.f/30);
    REQUIRE(g.z<109 && g.print_count>3);
    for(unsigned i=0;i<g.print_count;i++)REQUIRE(g.prints[i].snow);
    // Two open stairways and the snowy landing in between them.
    coast(NAVEL);REQUIRE(!g.print_count);
    g.x=185;g.z=125;g.yaw=0;g.dir=g.facing=3.14159265f;
    unsigned steps=0;
    for(int i=0;i<105;i++) {
        update(&g,(Controls){.up=.5f},1.f/30);
        steps+=g.sound==STEP;
    }
    REQUIRE(g.z<118 && g.print_count && g.print_count<steps);
    for(unsigned i=0;i<g.print_count;i++) {
        const Footprint *p=&g.prints[i];
        REQUIRE(p->snow && (p->z>=124 || (p->z>=120 && p->z<122) || p->z<118));
    }
}
static void cold_idle(void) {
    // Let the real field clock run through two shivers, one of the
    // standard gestures between them, and an interruption at full fold.
    const int towns[]={NAVEL,NAVEL_1F,NAVEL_2F,NAVEL_B1F,NAVEL_GYM,MORO};
    for(unsigned j=0;j<sizeof(towns)/sizeof(*towns);j++) {
        int area=towns[j];
        bool cold=j<4;
        REQUIRE(navel_cold(area)==cold);
        for(int rate=0;rate<3;rate++) {
            int hz=(int[]){20,30,60}[rate];
            reset(true);coast(area);
            float x=g.x,z=g.z;
            unsigned next=g.next_idle;
            for(int n=1;n<=hz*20;n++) {
                update(&g,(Controls){0},1.f/hz);
                REQUIRE(g.x==x && g.z==z);
                if(n==4*hz || n==20*hz) {
                    REQUIRE((g.idle_variant==COLD_IDLE && g.long_idle_mix>.99f)==cold);
                    if(cold)REQUIRE(g.long_idle>.28f && g.long_idle<.31f);
                }
                if(n==7*hz)REQUIRE(!g.long_idle_mix && g.next_idle==next);
                if(n==10*hz)REQUIRE(g.long_idle_mix>.99f && g.idle_variant==next);
            }
            REQUIRE(g.next_idle==(next+1)%IDLE_VARIANTS);
            if(!cold)continue;
            if(rate==0) {
                REQUIRE(spot_count>0);
                g.dialog=0;
                update(&g,(Controls){0},1.f/hz);
                REQUIRE(g.still_time==0 && g.long_idle_mix==0);
            } else {
                for(int n=0;n<hz/4;n++)update(&g,(Controls){.up=1},1.f/hz);
                REQUIRE(g.long_idle_mix==0);
            }
        }
    }
}

static void ice_lanes(void) {
    static const int dx[]={0,-1,0,1},dz[]={-1,0,1,0};
    int tiles=0,approaches=0,falls=0;
    for(int area=NAVEL_1F;area<=NAVEL_B1F;area++) {
        reset(true);coast(area);
        g.hidden=UINT64_MAX;
        const ShoreArea *m=shores+area;
        for(int x=m->x+1;x<m->x+m->w;x+=SPAN)
        for(int z=m->z+1;z<m->z+m->d;z+=SPAN) {
            if(shore_base(area,x,z)!='I')continue;
            tiles++;
            for(int j=0;j<4;j++) {
                int u=x,v=z;
                for(;;) {
                    char c=shore_base(area,u+SPAN*dx[j],v+SPAN*dz[j]);
                    if(c=='#' || c==' ')break;
                    u+=SPAN*dx[j];v+=SPAN*dz[j];
                    if(c=='u')falls++;
                    if(c!='I')break;
                }
                for(int rate=0;rate<3;rate++) {
                    int hz=(int[]){20,30,60}[rate];
                    g.x=x;g.z=z;g.yaw=j*1.570796327f+(hz==20?-.56f:.56f);
                    g.ice_view=0;g.ice=(IceMotion){0};
                    update(&g,(Controls){.up=1,.right=.12f},1.f/hz);
                    for(int count=0;ice_moving(&g);count++) {
                        REQUIRE(count<430);
                        REQUIRE(g.ice.dx==dx[j] && g.ice.dz==dz[j]);
                        REQUIRE(dx[j]?g.z==z:g.x==x);
                        update(&g,(Controls){.up=-1,.right=1,.orbit=-1},1.f/hz);
                    }
                    REQUIRE(!g.print_count);
                    if(g.x!=u || g.z!=v)fprintf(stderr,"ice %d from (%d,%d) want (%d,%d) got %.2f,%.2f\n",area,x,z,u,v,g.x,g.z);
                    REQUIRE(g.x==u && g.z==v);
                }
                // A shallow approach from the adjacent dry tile must take
                // this lane even with a larger sideways stick component.
                if(shore_base(area,x-SPAN*dx[j],z-SPAN*dz[j])!='a')continue;
                approaches++;
                g.yaw=0;g.x=x-1.01f*dx[j];g.z=z-1.01f*dz[j];
                update(&g,(Controls){.up=-.44f*dz[j]+dx[j],.right=.44f*dx[j]+dz[j]},1.f/30);
                REQUIRE(g.ice.dx==dx[j] && g.ice.dz==dz[j]);
                for(int i=0;ice_moving(&g);i++) {
                    REQUIRE(i<242);
                    update(&g,(Controls){0},1.f/30);
                }
                REQUIRE(g.x==u && g.z==v);
            }
        }
    }
    REQUIRE(tiles==1076 && approaches>0 && falls>=3);
    printf("%d ice tiles, %d cardinal pushes at three rates, %d grazing entries verified.\n",tiles,tiles*4,approaches);
}

static void icefalls(void) {
    for(int col=24;col<=25;col++) {
        reset(true);coast(NAVEL_2F);
        walk_in(col,31,0,1);
        duel(CH_NAVEL_CROSS,true);
        REQUIRE((a.islands.east&EAST_NAVEL_CROSS) && seen[ISLE_MtNavelCrossEncounter_Farewell]);
        REQUIRE(fabsf(g.x-shore_x(NAVEL_2F,49-col))<.6f);
    }
    for(int i=3;i<=5;i++) {
        coast(NAVEL_2F);
        const ShoreWarp *pit=shore_exit(g.area,i);
        const ShoreWarp *landing=shore_exit(NAVEL_1F,i+2);
        walk_in(pit->x,pit->z,0,1);dismiss();
        REQUIRE(g.area==NAVEL_1F && !solid(tile(g.x,g.z)));
        REQUIRE(g.x==shore_x(g.area,landing->x) && g.z==shore_z(g.area,landing->z));
    }
}
static void return_from_danny(int id) {
    REQUIRE(!g.npc_stride && g.dialog<0 && g.conversation>0);
    for(int i=0;i<12;i++) {
        if(g.conversation>0)REQUIRE(g.direction==CUT_EAST && g.subject==id);
        idle();
    }
    REQUIRE(!g.conversation && !g.subject && !g.direction);
}
static void summit_detour(void) {
    // Approach from the west, once on either half of Danny's ledge.
    // He has to use the left Gym door without stepping onto the drop.
    for(int i=0;i<2;i++) {
        reset(true);
        a.islands.east|=EAST_DANNY_CAVE|EAST_DANNY_CALLED;
        coast(NAVEL);
        g.x=168.15f;g.z=i?76.53f:77.49f;
        g.yaw=0;g.dir=g.facing=atan2f(169.5f-g.x,77.5f-g.z);
        // The north approach is closer to the locked right-hand door.
        // It must redirect to Danny and play the same introduction.
        idle();REQUIRE(g.nearby==(i?shore_find(NAVEL,DOOR,9):shore_find(NAVEL,LOCAL,3)));
        ok();REQUIRE(s->line);
        int steps=0;
        for(int n=0;s->line || a.notice;n++) {
            REQUIRE(n<360);ok();
            if(g.npc_stride>0) {
                REQUIRE(g.guest_z<78 && !solid(tile(g.guest_x,g.guest_z)));
                REQUIRE(hypotf(g.x-g.guest_x,g.z-g.guest_z)>.84f);
                steps++;
            }
        }
        REQUIRE(steps>=40 && g.print_count>=3 && g.guest_x<166 && g.guest_z<74.5f);
        REQUIRE(a.islands.east&EAST_DANNY_GYM);
        return_from_danny(3);
    }
}
static void cable(void) {
    reset(true);
    door(NAVEL,1);face(6,7,3.14159f);ok();dismiss();
    REQUIRE(seen[ISLE_NavelCableLocked_Text]);
    coast(NAVEL);
    outside(g.area,LOCAL,4);dismiss();
    REQUIRE(a.islands.east&EAST_DANNY_CAVE);
    REQUIRE(g.print_count==1 && g.prints[0].snow && g.prints[0].left);
    REQUIRE(g.prints[0].dz<-.99f && g.prints[0].z>96 && g.prints[0].z<97);
    REQUIRE(fabsf(g.guest_x-153)<.01f && g.guest_z<95);
    return_from_danny(4);
    walk_in(18,16,0,1);dismiss();
    REQUIRE(seen[ISLE_NavelIslandDannyCallsDown_Dialogue]);
    outside(g.area,LOCAL,3);dismiss();
    REQUIRE(g.print_count>=2 && g.prints[0].snow && g.prints[1].snow);
    REQUIRE((a.islands.east&EAST_DANNY_GYM) && bag_quantity(&a.bag,BAG_HM_ROCK_CLIMB));
    REQUIRE(seen[ISLE_NavelSummitDanny_CableCar] && seen[ISLE_NavelSummitDanny_Farewell]);
    REQUIRE(fabsf(g.guest_x-166)<1 && g.guest_z<74.5f);
    return_from_danny(3);
    door(NAVEL,1);
    for(int i=0;i<2;i++) {
        face(6,7,3.14159f);
        ok();until_prompt();ok();
        unsigned riding=0;
        while(s->line) {
            REQUIRE(riding<150);
            if(g.cable) {
                REQUIRE((g.cable>0)==(i==0) && g.area==NAVEL && a.mode==PLAY_FIELD);
                riding++;
            }
            idle();
        }
        REQUIRE(riding>120 && s->room==(i?ROOM_NAVEL_LOWER:ROOM_NAVEL_UPPER));
        REQUIRE(s->hero.z==7 && s->hero.x==6 && s->host.x==6 && s->host.z==6);
    }
    PartyMon p;
    REQUIRE(party_generate(&p,BD_RHYDON,40,77) && party_add(&a.party,&p));
    static const uint8_t walls[][4]={{NAVEL,14,13,1},{NAVEL,12,15,1},{NAVEL,6,17,1},{NAVEL,22,17,1},{FUKUHARA,37,14,2}};
    for(unsigned i=0;i<sizeof(walls)/sizeof(*walls);i++) {
        const uint8_t *f=walls[i];
        coast(f[0]);
        for(int dir=1;dir>=-1;dir-=2) {
            stand_at(f[1],f[2]+f[3]*dir,dir>0?3.14159f:0);
            ok();until_prompt();dismiss();
            REQUIRE(g.climb && g.assist.kind==ASSIST_CLIMB);
            for(int n=0;g.climb;n++) {REQUIRE(n<200);idle();}
            REQUIRE(!solid(tile(g.x,g.z)) && g.z==shore_z(g.area,f[2]-f[3]*dir));
        }
    }
}
static void grind_lines(void) {
    reset(true);
    a.islands.wins_east=UINT32_MAX;
    coast(GRAPEFRUITS);
    for(int i=0;i<GROVE_RAILS;i++) {
        const SkateRail *r=grove_tracks+i;
        for(int k=0;k<r->length;k++) {
            float bend=r->point[k].bend/16.f;
            float x=r->x+(r->horizontal?k:bend),z=r->z+(r->horizontal?bend:k);
            REQUIRE(skate_rail(x,z) && !rail_gap(x,z) && ground_at(x,z)=='~');
            REQUIRE(skate_lift(x,z)==r->point[k].lift/16.f);
        }
    }
    REQUIRE(rail_gap(147,89));
    stand_at(28,32,1.57f);
    REQUIRE(g.mount.hint==PACK_BOARD || g.mount.hint==PACK_LOAN);
    ok();
    REQUIRE(g.mount.kind==RIDE_BOARD);
    for(int j=0;j<175 && g.x<110.25f;j++)frame((Controls){.right=1,.fast=true});
    REQUIRE(g.x>=110 && !on_rail(&g));
    coast(GRAPEFRUITS);
    stand_at(58,8,0);
    ok();
    REQUIRE(g.mount.kind==RIDE_BOARD);
    for(int j=0;j<62;j++)frame((Controls){.up=-1});
    REQUIRE(fabsf(g.z-89)<.05f);
    frame((Controls){.right=-1,.fast=true});
    REQUIRE(rail_transfer(&g));
    for(int j=0;g.hop;j++) {REQUIRE(j<30);idle();}
    REQUIRE(fabsf(g.x-145)<.05f);
    for(int j=0;j<90 && g.z<100.9f;j++)frame((Controls){.up=-1});
    for(int j=0;j<90 && g.x<154.2f;j++)frame((Controls){.right=1});
    REQUIRE(g.x>=154 && !on_rail(&g));
}
static void leave_cave(bool rope) {
    int count=bag_quantity(&a.bag,BAG_ESCAPE_ROPE);
    frame((Controls){.start=true});REQUIRE(g.map);
    frame((Controls){.team=!rope,.bag=rope});
    if(rope) {
        REQUIRE(a.pack.screen==PACK_LIST);
        for(int j=0;j<BAG_POCKETS && a.pack.pocket!=BAG_ITEMS;j++)
            frame((Controls){.hour_step=1});
        for(int j=0;pack_item(&a.pack)!=BAG_ESCAPE_ROPE;j++) {
            REQUIRE(j<bag_count(&a.bag,BAG_ITEMS));
            frame((Controls){.up=-1});idle();
        }
        ok();REQUIRE(a.pack.screen==PACK_ACTION);
    } else {
        REQUIRE(a.pack.screen==PACK_PARTY);
        ok();REQUIRE(a.pack.screen==PACK_MEMBER);
        const char *options[PACK_CHOICES];
        int n=pack_choices(&a.pack,options);
        for(int j=0;strcmp(options[a.pack.choice],"Field");j++) {
            REQUIRE(j<n);
            frame((Controls){.up=-1});idle();
        }
        ok();REQUIRE(a.pack.screen==PACK_FIELD_MENU);
        n=pack_choices(&a.pack,options);
        for(int j=0;strcmp(options[a.pack.choice],"Dig");j++) {
            REQUIRE(j<n);
            frame((Controls){.up=-1});idle();
        }
    }
    ok();REQUIRE(a.notice && a.pack.field_action==(rope?PACK_ROPE:PACK_DIG));
    ok();REQUIRE(g.sfx==SFX_WARP_TO);
    for(int j=0;a.pack.field_action;j++) {REQUIRE(j<20);idle();}
    REQUIRE(g.sfx==SFX_WARP_FROM && !g.dig_warp && !g.map && !solid(tile(g.x,g.z)));
    REQUIRE(bag_quantity(&a.bag,BAG_ESCAPE_ROPE)==count-rope);
}
static void cave_returns(void) {
    static const struct {int area,door,ladder;} routes[]={
        {FUKUHARA,1,3},{ROUTE56_EAST,1,3},{FUKUHARA,3,2},{FUKUHARA,4,0},
        {NAVEL,6,2},{NAVEL,7,-1},{SUNBURST,5,2},{SUNBURST,6,2},{ROUTE55,1,2},
        {FUKUHARA_PAST,1,0}
    };
    const SaveDevice device={read_at,write_at};
    memset(cartridge,255,sizeof(cartridge));
    for(unsigned i=0;i<sizeof(routes)/sizeof(*routes);i++)for(int rope=0;rope<2;rope++) {
        reset(false);
        a.islands.east|=EAST_FUKUHARA_TRACEY|EAST_B1F_END|
                        EAST_DANNY_CAVE|EAST_DANNY_GYM|EAST_NAVEL_CROSS;
        REQUIRE(bag_add(&a.bag,BAG_TM_DIG,1) && bag_add(&a.bag,BAG_ESCAPE_ROPE,2));
        int area=routes[i].area,index=routes[i].door,ladder=routes[i].ladder;
        door(area,index);
        if(ladder>0) {
            int next=shore_by_id(shore_exit(g.area,ladder)->to);
            near_spot(shore_find(g.area,DOOR,ladder));ok();
            REQUIRE(g.area==next);
        } else if(ladder<0) {
            const ShoreWarp *pit=shore_exit(g.area,3);
            walk_in(pit->x,pit->z,0,1);dismiss();
            REQUIRE(g.area==NAVEL_1F);
        }
        if(rope) {
            SaveInfo info=save_probe(&device);
            REQUIRE(save_allowed(&a,&g));
            REQUIRE(save_store(&device,&info,&a,&g,-1)==SAVE_VALID);
            reset(false);
            REQUIRE(save_resume(&device,&info,&a,&g,-1)==SAVE_VALID);
            idle();
        }
        leave_cave(rope);
        REQUIRE(g.area==area && shore_gate(area,g.x,g.z)==shore_exit(area,index));
    }
}
int main(void) {
    guide();ancient(false);ancient(true);landmark_tiles();snow_trail();cold_idle();ice_lanes();icefalls();summit_detour();cable();grind_lines();cave_returns();
    adventure_free(&a);
    printf("East: Tracey, Amber, Celebi, Ursaluna victory and Doll, both Cross approaches, three pits, cable car, ten climbs and 20 cave returns (%u frames)\n",frames);
    return 0;
}
