// Produce an isolated FlashRAM fixture for controller runs on the ordinary
// cartridge. Never opens a player save. The sole output is the raw image.
#define main journey_checks
#include "journey.c"
#undef main
#include "fixture_cart.h"
static void field_at(float x,float z,float facing,float yaw,float tilt,float distance) {
    g.x=x;g.z=z;g.dir=g.facing=facing;
    g.yaw=yaw;g.tilt=tilt;g.distance=distance;
    g.sailing=tile(x,z)=='~';
    g.nearby=-1;
    REQUIRE(!solid(tile(x,z)));
}
int main(int argc,char **argv) {
    if(argc<2)return 2;
    const char *key=argv[1];
    reset(true);
    s->downstairs=s->wingull=true;
    g.clock.source=12*3600;
    bool leader=!strcmp(key,"leader");
    if(!strcmp(key,"storage") || !strcmp(key,"complete")) {
        coast(VALENCIA);
        a.dex=true;
        if(!strcmp(key,"complete")) {
            a.rewards.mom=REWARD_MAX_MONEY-205;
            a.rewards.money=REWARD_MAX_MONEY-273;
            for(int i=1;i<=BD_CERULEDGE;i++)dex_see(&a.book,i,true);
        } else {
            for(int i=1;i<=259;i++)dex_see(&a.book,i,i<=178);
            REQUIRE(bag_pc_add(&a.bag,BAG_RARE_CANDY,112));
            REQUIRE(bag_pc_add(&a.bag,BAG_ORAN_BERRY,6));
            REQUIRE(bag_pc_add(&a.bag,BAG_POTION,24));
            REQUIRE(bag_pc_add(&a.bag,BAG_HEART_SCALE,3));
            REQUIRE(bag_pc_add(&a.bag,BAG_REVIVE,4));
            REQUIRE(bag_pc_add(&a.bag,BAG_AMULET_COIN,1));
            REQUIRE(bag_pc_add(&a.bag,BAG_GREAT_BALL,11));
            REQUIRE(bag_add(&a.bag,BAG_POTION,21));
        }
    } else if(!strcmp(key,"habitat") || !strcmp(key,"catalog")) {
        coast(VALENCIA);
        for(int k=0;k<AREAS;k++)field_visit(&g.visited,k);
        a.north.jobs|=NORTH_JUMP_DEX;
        if(!strcmp(key,"catalog")) {
            for(int id=1;id<=BD_NUM_POKEMON;id++)dex_see(&a.book,id,id%3!=0);
        } else {
            dex_see(&a.book,BD_MAGIKARP,true);
            dex_see(&a.book,BD_MEOWTH,true);
            dex_see(&a.book,BD_MEOWTH_ALOLA,true);
            dex_see(&a.book,BD_MEOWTH_GALAR,false);
            dex_see(&a.book,BD_PIKACHU,true);
            dex_see(&a.book,BD_URSALUNA,true);
        }
    } else if(!strcmp(key,"dex")) {
        coast(VALENCIA);
        dex_see(&a.book,BD_MEOWTH_ALOLA,true);
        dex_see(&a.book,BD_MEOWTH_GALAR,false);
        dex_see(&a.book,BD_URSALUNA,true);
        dex_see(&a.book,BD_MELTAN,true);
        dex_see(&a.book,BD_MEW,false);
    } else if(!strcmp(key,"lesson")) {
        coast(VALENCIA);
        a.dex=true;
        party_init(&a.party);
        bag_init(&a.bag);
        const unsigned team[]={BD_LAPRAS_PARTNER,BD_CHARIZARD,BD_MEW,BD_PIKACHU,BD_MAGIKARP,BD_BLASTOISE};
        for(int i=0;i<6;i++) {
            PartyMon m;
            REQUIRE(party_generate(&m,team[i],41-i,19+i));
            party_owner(&m,a.name,a.trainer,a.female,IW_DAY,1);
            BattleMon b;
            party_read(&m,&b);
            const int moves[]={BD_WATER_PULSE,BD_SURF,BD_BODY_SLAM,BD_ICE_BEAM};
            if(!i)for(int j=0;j<4;j++) {
                b.move[j]=moves[j];b.pp[j]=bd_move(moves[j])->pp;
            }
            if(i==2)b.move[3]=b.pp[3]=0;
            if(i==3) {b.move[1]=BD_THUNDERBOLT;b.pp[1]=bd_move(BD_THUNDERBOLT)->pp;}
            party_write(&m,&b);
            if(!i)m.bytes[PM_PP]|=0x40;
            REQUIRE(party_add(&a.party,&m));
        }
        REQUIRE(bag_add(&a.bag,BAG_TM_THUNDERBOLT,1));
        REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1));
        REQUIRE(bag_add(&a.bag,BAG_HM_WATERFALL,1));
    } else if(!strcmp(key,"fieldteam")) {
        coast(ALTERING_CAVE);
        a.repel=245;
        adventure_test_hms(&a.bag);
        REQUIRE(bag_add(&a.bag,BAG_TM_DIG,1));
        REQUIRE(bag_add(&a.bag,BAG_TM_FLASH,1));
        party_init(&a.party);
        const unsigned team[]={BD_MEW,BD_LAPRAS_PARTNER,BD_CHARIZARD};
        for(int i=0;i<3;i++) {
            PartyMon m;
            REQUIRE(party_generate(&m,team[i],42-i*5,19+i));
            party_owner(&m,a.name,a.trainer,a.female,IW_DAY,1);
            if(!i) {
                BattleMon b;
                party_read(&m,&b);
                const int id[]={BD_DEFOG,BD_HEADBUTT,BD_TELEPORT,BD_SOFTBOILED};
                for(int j=0;j<4;j++) {b.move[j]=id[j];b.pp[j]=bd_move(id[j])->pp;}
                party_write(&m,&b);
            }
            REQUIRE(party_add(&a.party,&m));
        }
    } else if(!strcmp(key,"cabinet") || !strcmp(key,"memo")) {
        coast(VALENCIA);
        party_init(&a.party);
        const uint16_t team[]={BD_CHARIZARD,BD_LAPRAS_PARTNER,BD_VILEPLUME_VALENCIA,
                              BD_GARDEVOIR,BD_MEOWTH_GALAR,BD_MAGIKARP};
        for(int i=0;i<6;i++) {
            PartyMon m;
            REQUIRE(party_generate(&m,team[i],44-3*i,32+i));
            party_owner(&m,a.name,a.trainer,a.female,IW_DAY,1);
            REQUIRE(party_add(&a.party,&m));
        }
        for(int i=0;i<32;i++) {
            PartyMon m;
            REQUIRE(party_generate(&m,i==0?BD_GARDEVOIR:i==1?BD_MEOWTH_GALAR:1+9*i,35,112+i));
            party_owner(&m,a.name,a.trainer,a.female,IW_DAY,1);
            if(!strcmp(key,"memo")) {
                const uint8_t place[]={57,39,0xfe,0xff,0,127};
                const uint8_t level[]={15,1,22,0,0,7};
                const uint16_t ball[]={BAG_GREAT_BALL,BAG_LOVE_BALL,BAG_ULTRA_BALL,
                                      BAG_MASTER_BALL,0,BAG_DIVE_BALL};
                int j=i%6;
                party_owner(&m,j==2?"Charlie":j==1?"WWWwwWW":a.name,
                            j==2?42464:8,j!=2,IW_DAY,place[j]);
                m.bytes[PM_CAUGHT_LEVEL]=level[j]|(j==2?0:128);
                m.bytes[PM_CAUGHT_BALL]=ball[j]?(ball[j]+1)&63:0;
            }
            if(!(i%4))party_set_item(&m,i==0?BAG_GARDEVOIRITE:BAG_ORAN_BERRY);
            REQUIRE(boxes_store(&a.boxes,&m));
        }
        a.boxes.active=0;
        if(!bag_quantity(&a.bag,BAG_ORAN_BERRY))REQUIRE(bag_add(&a.bag,BAG_ORAN_BERRY,2));
    } else if(!strcmp(key,"menu")) {
        coast(VALENCIA);
        const int items[]={BAG_SKATEBOARD,BAG_ITEMFINDER,BAG_BAMBOO_ROD,BAG_GOOD_ROD,
                           BAG_SUPER_ROD,BAG_POKESCAN,BAG_BERRY_LOG,BAG_SHELL_BOX,
                           BAG_ANTIDOTE,BAG_PARLYZ_HEAL,BAG_SUPER_POTION,
                           BAG_CHERI_BERRY,BAG_PECHA_BERRY,BAG_ORAN_BERRY};
        for(unsigned i=0;i<sizeof(items)/sizeof(*items);i++)
            if(!bag_quantity(&a.bag,items[i]))REQUIRE(bag_add(&a.bag,items[i],1));
        a.islands.flags|=IS_CISSY;
        a.islands.east|=EAST_DANNY;
        if(argc>2) {
            a.pack.registered=BAG_POKESCAN;
            a.menu.text_rate=TEXT_MEDIUM;
            a.menu.set_style=a.menu.quiet_camera=a.menu.oak=true;
        }
    } else if(!strcmp(key,"gallery")) {
        a.islands.flags|=IS_CISSY|IS_TM_SCALD|IS_SENTA_LEFT|IS_PRACTICE;
        door(THICKET,4); face(1,3,1.5708f);
    } else if(leader || !strcmp(key,"cissy") || !strcmp(key,"platform") || !strcmp(key,"gym")) {
        if(leader) {
            // Use a capped local party for the in-game introduction,
            // independent of the level-100 script runner in journey.c.
            const uint16_t roster[]={BD_CHARMELEON,BD_FLAAFFY,BD_POOCHYENA,
                                     BD_LUXIO,BD_BELLSPROUT_VALENCIA,BD_LAPRAS_PARTNER};
            party_init(&a.party);
            for(int i=0;i<6;i++) {
                PartyMon m;
                REQUIRE(party_generate(&m,roster[i],16,762+i));
                party_set_item(&m,BAG_ORAN_BERRY);
                party_owner(&m,a.name,a.trainer,a.female,IW_DAY,i+1);
                REQUIRE(party_add(&a.party,&m));
                dex_see(&a.book,roster[i],true);
            }
            a.islands.flags=IS_TRACEY_CENTER|IS_TRACEY_BATTLE|IS_CROSS|IS_LAPRAS|IS_ROCKETS;
            a.islands.wins=7u<<19;
        }
        door(MIKAN,7);
        if(strcmp(key,"gym")) {
            bool top=leader || !strcmp(key,"cissy");
            face(top?9:2,top?2:15,3.14159f);
            for(int i=0;i<10;i++)idle();
        }
    } else if(!strcmp(key,"donny")) {
        // A single knockout crosses level 16. Saving a quarter of the
        // prize gives the ordinary payout page both of its lines.
        coast(ROUTE50);
        PartyMon *m=party_at(&a.party,0);
        REQUIRE(party_generate(m,BD_PIDGEOTTO,15,37));
        party_owner(m,a.name,a.trainer,a.female,IW_DAY,1);
        BattleMon b;
        party_read(m,&b);
        b.move[0]=BD_AERIAL_ACE;
        b.pp[0]=bd_move(b.move[0])->pp;
        b.exp=bd_xp(BD_PIDGEOTTO,16)-15;
        party_write(m,&b);
        a.party.species[0]=m->bytes[PM_SPECIES];
        a.rewards.saving=REWARD_SAVE_SOME;
        near_spot(shore_find(ROUTE50,LOCAL,1));
    } else if(!strcmp(key,"strand") || !strcmp(key,"bluff")) {
        bool pink=!strcmp(key,"bluff");
        coast(pink?PINKAN:SUNBURST);
        field_at(pink?161.5f:76.5f,pink?100.5f:204.5f,3.14159f,0,.25f,7.55f);
        if(!bag_quantity(&a.bag,BAG_HM_FLY))REQUIRE(bag_add(&a.bag,BAG_HM_FLY,1));
        a.repel=250;
    } else if(!strcmp(key,"hangar")) {
        coast(HANGAR);
        field_at(20.5f,152.5f,3.14159f,.08f,.22f,7.f);
    } else if(!strcmp(key,"rocket") || !strcmp(key,"marill")) {
        bool rockets=!strcmp(key,"rocket");
        a.islands.marill=rockets?2:0;
        coast(TANGELO);
        field_at(shore_x(TANGELO,rockets?15:31)-1.20f,
                 shore_z(TANGELO,rockets?25:10)+.04f,1.571f,0,.22f,8.6f);
    } else if(!strcmp(key,"cross") || !strcmp(key,"jenny")) {
        coast(JUNGLE);
        set_lead(!strcmp(key,"cross"));
        near_spot(shore_find(JUNGLE,LOCAL,6));
    } else if(!strcmp(key,"shell") || !strcmp(key,"dig") || !strcmp(key,"no-box")) {
        bool dig=!strcmp(key,"dig");
        int area=argc>2?atoi(argv[2]):VALENCIA;
        coast(area);
        if(strcmp(key,"no-box")) {
            REQUIRE(bag_add(&a.bag,BAG_SHELL_BOX,1));
            if(!g.district)g.taken|=UINT64_C(1)<<V_BOX;
            else g.stored[0]|=UINT64_C(1)<<V_BOX;
            g.found++;
        }
        if(dig) {
            set_lead(false);
            REQUIRE(bag_add(&a.bag,BAG_TM_DIG,1));
            REQUIRE(bag_field_user(&a.bag,&a.party,BD_DIG)>=0);
        }
        int i=dig?V_SEASHELL:area==ROUTE52?shore_find(ROUTE52,SHELL,11):area==NORTH?12:11;
        near_spot(i);
        g.yaw=argc>3?atof(argv[3]):.11f;
        g.tilt=argc>4?atof(argv[4]):.27f;
        g.distance=argc>5?atof(argv[5]):5.12f;
        if(argc>7)field_at(atof(argv[6]),atof(argv[7]),atan2f(spot_x(spots+i)-atof(argv[6]),
                          spot_z(spots+i)-atof(argv[7])),g.yaw,g.tilt,g.distance);
    } else if(!strcmp(key,"register") || !strcmp(key,"faint")) {
        // The Lv. 20 lake encounter supports both the catch and the
        // Memento / retreat test with no special cartridge test hooks.
        a.islands.east=EAST_MATEO|EAST_TREES|EAST_1F|EAST_B1F|EAST_BROCK;
        coast(CRYSTAL_B1F);
        a.seed=48;
        party_init(&a.party);
        for(int i=0;i<2;i++) {
            PartyMon raw;
            REQUIRE(party_generate(&raw,i?BD_SQUIRTLE:BD_JUMPLUFF,i?20:52,90+i));
            party_owner(&raw,a.name,a.trainer,a.female,IW_DAY,1);
            party_set_item(&raw,0);
            if(!i) {
                BattleMon lead;
                party_read(&raw,&lead);
                memset(lead.move,0,sizeof(lead.move));
                memset(lead.pp,0,sizeof(lead.pp));
                lead.move[0]=BD_MEMENTO;
                lead.pp[0]=bd_move(BD_MEMENTO)->pp;
                party_write(&raw,&lead);
            }
            REQUIRE(party_add(&a.party,&raw));
            dex_see(&a.book,party_species(&raw),true);
        }
        if(!strcmp(key,"register")) {
            while(bag_count(&a.bag,BAG_BALLS))
                REQUIRE(bag_remove_stack(&a.bag,BAG_BALLS,0,bag_stack(&a.bag,BAG_BALLS,0)));
            REQUIRE(bag_add(&a.bag,BAG_MASTER_BALL,1));
            a.dex=true;
            a.book=(FieldDex){0};
            for(int i=0;i<a.party.count;i++)dex_see(&a.book,party_species(&a.party.slot[i]),true);
            if(argc>2) {
                a.menu.skip_nicknames=true;
                for(int i=2;i<6;i++) {
                    PartyMon raw;
                    REQUIRE(party_generate(&raw,BD_GARDEVOIR,20+i,110+i));
                    party_owner(&raw,a.name,a.trainer,a.female,IW_DAY,2);
                    REQUIRE(party_add(&a.party,&raw));
                    dex_see(&a.book,BD_GARDEVOIR,true);
                }
            }
        }
        near_spot(shore_find(CRYSTAL_B1F,CREATURE,3));
    } else if(!strcmp(key,"tracey")) {
        a.islands.marill=2;
        a.islands.flags=IS_ROCKETS|IS_TRACEY_CENTER;
        coast(TANGELO);
        near_spot(shore_find(TANGELO,LOCAL,9));
    } else if(!strcmp(key,"lapras")) {
        a.islands.marill=2;
        a.islands.flags=IS_ROCKETS|IS_TRACEY_CENTER;
        coast(TANGELO);
        near_spot(shore_find(TANGELO,CREATURE,10));
    } else if(!strcmp(key,"door") && argc==4) {
        int area=atoi(argv[2]),idx=atoi(argv[3]);
        coast(area);
        near_spot(shore_find(area,DOOR,idx));
    } else if(!strcmp(key,"pond") || !strcmp(key,"rod") || !strcmp(key,"jumpdex")) {
        coast(MILLSWEET);
        field_at(shore_x(MILLSWEET,17),shore_z(MILLSWEET,13),argc>4?atof(argv[4]):0,
                 argc>5?atof(argv[5]):1.06f,.26f,6.1f);
        REQUIRE(bag_add(&a.bag,BAG_BAMBOO_ROD,1));
        if(!strcmp(key,"rod"))a.north.jobs|=16;
        if(!strcmp(key,"jumpdex")) {
            a.north.jobs|=NORTH_JUMP_DEX;
            PartyMon fish;
            REQUIRE(party_generate(&fish,BD_MAGIKARP,8,15));
            for(int i=0;i<=PARTY_FORM_MASK;i++) {
                fish.bytes[PM_FORM]=i;
                north_observe(&a,&fish,true);
            }
        }
        if(argc>2) a.seed=strtoul(argv[2],NULL,10);
        if(argc>3 && atoi(argv[3]))millsweet_shiny_reward(&a);
    } else if(!strcmp(key,"ride") && (argc==10 || argc==11)) {
        coast(atoi(argv[2]));
        unsigned which=atoi(argv[9]);
        PartyMon *p=party_at(&a.party,0);
        REQUIRE(party_generate(p,which,32,83));
        party_owner(p,a.name,a.trainer,a.female,IW_DAY,1);
        party_set_item(p,argc==11?atoi(argv[10]):0);
        if(argc==11)REQUIRE(bag_add(&a.bag,BAG_MEGA_CHARM,1));
        a.party.species[0]=p->bytes[PM_SPECIES];
        field_at(atof(argv[3]),atof(argv[4]),atof(argv[5]),atof(argv[6]),atof(argv[7]),atof(argv[8]));
        REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1));
        REQUIRE(bag_add(&a.bag,BAG_HM_FLY,1));
        REQUIRE(bag_add(&a.bag,BAG_HM_DIVE,1));
        REQUIRE(bag_add(&a.bag,BAG_SKATEBOARD,1));
        a.repel=250;
    } else if(!strcmp(key,"shore") && argc==9) {
        // No fast travel or automatic remount. Exercise the story A prompt.
        int area=atoi(argv[2]);
        REQUIRE(area==ROUTE53 || area==CRYSTAL_B1F);
        a.quick=false;
        a.islands.flags|=IS_ROCKETS|IS_TRACEY_CENTER|IS_TRACEY_BATTLE|IS_LAPRAS|IS_CROSS|IS_CISSY;
        if(area==CRYSTAL_B1F)a.islands.east=EAST_MATEO|EAST_TREES|EAST_1F|EAST_B1F|EAST_BROCK;
        party_init(&a.party);
        PartyMon ride;
        REQUIRE(party_generate(&ride,BD_LAPRAS_PARTNER,31,762));
        party_owner(&ride,a.name,a.trainer,a.female,IW_DAY,2);
        REQUIRE(party_add(&a.party,&ride));
        if(!bag_quantity(&a.bag,BAG_HM_SURF))REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1));
        a.repel=245;
        coast(area);
        field_at(atof(argv[3]),atof(argv[4]),atof(argv[5]),atof(argv[6]),atof(argv[7]),atof(argv[8]));
    } else if((!strcmp(key,"crystal") || !strcmp(key,"deep")) && argc>=9) {
        int area=atoi(argv[2]);
        REQUIRE(area==ROUTE55 || area==MILLSWEET || cave_area(area) ||
                area==ROUTE56_WEST || area==GRAPEFRUITS || area==ROUTE58);
        coast(area);
        field_at(atof(argv[3]),atof(argv[4]),atof(argv[5]),atof(argv[6]),atof(argv[7]),atof(argv[8]));
        const int kit[]={BAG_HM_SURF,BAG_HM_DIVE,BAG_HM_STRENGTH,BAG_HM_WATERFALL};
        for(int k=0;k<4;k++)if(!bag_quantity(&a.bag,kit[k]))REQUIRE(bag_add(&a.bag,kit[k],1));
        adventure_gift(&a,&g,BD_LAPRAS_PARTNER);
        if(area==ROUTE55)a.islands.east|=EAST_PRIMA;
        a.repel=245;
        if(!strcmp(key,"deep")) {
            PartyMon *p=party_at(&a.party,0);
            unsigned which=argc>9?atoi(argv[9]):BD_LAPRAS_PARTNER;
            REQUIRE(party_generate(p,which,28,83));
            party_owner(p,a.name,a.trainer,a.female,IW_DAY,1);
            a.party.species[0]=p->bytes[PM_SPECIES];
            if(argc>10){a.repel=0;a.lure=250;party_set_item(p,BAG_SMOKE_BALL);a.seed=strtoul(argv[10],NULL,10);}
        }
    } else if(!strcmp(key,"partner") && argc>=3) {
        int task=atoi(argv[2]);
        int which=argc>3?atoi(argv[3]):task==1?BD_SCYTHER:task==2?BD_MACHOKE:task==3?BD_MACHAMP:BD_RHYDON;
        int option=argc>4?atoi(argv[4]):0;
        int style=argc>5?atoi(argv[5]):0;
        a.quick=false;
        a.islands.wins=(UINT64_C(1)<<CH_OLD_ORDINARY)-1;
        a.repel=245;
        coast(task==1?(option?ROUTE53:VALENCIA):task==2?ALTERING_CAVE:task==3?CRYSTAL_TREASURE:
            (option?MANDARIN:ROUTE51));
        party_init(&a.party);
        PartyMon p;
        REQUIRE(party_generate(&p,which,39,88));
        party_owner(&p,a.name,a.trainer,a.female,IW_DAY,1);
        if(task==2) {
            BattleMon b;party_read(&p,&b);
            b.move[0]=BD_ROCK_SMASH;b.pp[0]=bd_move(BD_ROCK_SMASH)->pp;
            party_write(&p,&b);
        }
        if(style&1)p.bytes[PM_PERSONALITY]|=PARTY_SHINY;
        if(style&2)p.bytes[PM_FORM]|=PARTY_PINK;
        REQUIRE(party_add(&a.party,&p));
        if(task!=2) {
            int item=task==1?BAG_HM_CUT:task==3?BAG_HM_STRENGTH:BAG_HM_ROCK_CLIMB;
            if(!bag_quantity(&a.bag,item))REQUIRE(bag_add(&a.bag,item,1));
        }
        if(task==1 || task==2) {
            int i=task==2?option:0;
            while(i<spot_count && spots[i].type!=(task==2?SMASH:TREE))i++;
            REQUIRE(i<spot_count);near_spot(i);
            g.yaw=atan2f(sinf(g.dir+3.58f),cosf(g.dir+3.58f));g.tilt=.32f;
        } else if(task==3)field_at(177,173.5f,0,0,.49f,7.55f);
        else field_at(option?77:157,(option?135:51)+(task==5?-2:2),task==5?0:3.14159f,.19f,.25f,7.55f);
        if(argc>6)g.yaw=atof(argv[6]);
        if(argc>7)g.tilt=atof(argv[7]);
        if(argc>9)field_at(atof(argv[8]),atof(argv[9]),g.dir,g.yaw,g.tilt,7.55f);
        fprintf(stderr,"Partner rehearsal at %.2f %.2f dir %.2f yaw %.2f\n",g.x,g.z,g.dir,g.yaw);
    } else if(!strcmp(key,"climb") && (argc==2 || argc==8)) {
        // HM09 is awarded later. Supply it only to this isolated test save.
        coast(ROUTE51);
        party_init(&a.party);
        PartyMon ridge;
        REQUIRE(party_generate(&ridge,BD_RHYDON,30,88));
        party_owner(&ridge,a.name,a.trainer,a.female,IW_DAY,1);
        REQUIRE(party_add(&a.party,&ridge));
        REQUIRE(bag_add(&a.bag,BAG_HM_ROCK_CLIMB,1));
        a.repel=245;
        field_at(157,53,3.14159f,0,.23f,7.55f);
        if(argc==8)field_at(atof(argv[2]),atof(argv[3]),atof(argv[4]),atof(argv[5]),atof(argv[6]),atof(argv[7]));
    } else if(!strcmp(key,"gondola")) {
        a.islands.east|=EAST_DANNY_CAVE|EAST_DANNY_CALLED|EAST_DANNY_GYM;
        door(NAVEL,argc>2?2:1);
        face(6,7,3.14159f);
    } else if(!strcmp(key,"sea-ruby")) {
        // Stand at the end of the twelve-switch route. The ordinary
        // camera, duel and dialogue advance the Sea Ruby presentation.
        a.islands.flags|=IS_CISSY;
        a.islands.east|=EAST_DANNY_CAVE|EAST_DANNY_CALLED|EAST_DANNY_GYM;
        coast(NAVEL_GYM);
        g.gym_colors=9;
        navel_gym_restore(&g);
        near_spot(shore_find(NAVEL_GYM,LOCAL,1));
        if(argc>2 && !strcmp(argv[2],"won")) {
            ok();dismiss();
            REQUIRE(a.mode==PLAY_BATTLE && a.challenger==CH_DANNY);
            int budget=18000;
            while(a.mode==PLAY_BATTLE) {REQUIRE(--budget>0);ok();}
            REQUIRE(s->talk_line==ISLE_NavelGymDanny_Badge);
            for(int j=0;j<33;j++)idle();
            REQUIRE(navel_gym_presentation(&g)==1);
            dismiss();
            for(int j=0;j<20;j++)idle();
            REQUIRE(!navel_gym_presentation(&g) && (a.islands.east&EAST_TM_AVALANCHE));
        }
    } else if(!strcmp(key,"navel-return")) {
        coast(NAVEL_1F);
        g.dig_warp=(2<<8)|NAVEL_2F;
        REQUIRE(shore_dig_exit(g.area,g.dig_warp));
    } else if(!strcmp(key,"volcano")) {
        coast(FUKUHARA_B3F);
        near_spot(shore_find(g.area,SIGN,4));
        g.tilt=.36f;
    } else if(!strcmp(key,"bamboo") || !strcmp(key,"thicket")) {
        bool north=!strcmp(key,"bamboo");
        coast(north?MIKAN:THICKET);
        if(north)field_at(162,10.8f,3.14159f,0,.26f,8.f);
        else field_at(114,129.5f,0,0,.26f,8.f);
    } else if(!strcmp(key,"centuries")) {
        PartyMon p;
        REQUIRE(party_generate(&p,BD_CELEBI,45,101));
        REQUIRE(party_add(&a.party,&p));
        a.islands.east|=EAST_BLOOD_MOON;
        coast(FUKUHARA_2F);
        field_at(shore_x(g.area,4),shore_z(g.area,6),3.14159f,0,.29f,7.5f);
    } else if(!strcmp(key,"summit") || !strcmp(key,"foothills")) {
        bool summit=!strcmp(key,"summit");
        if(summit)a.islands.east|=EAST_DANNY_CALLED|EAST_DANNY_CAVE;
        coast(NAVEL);
        near_spot(shore_find(g.area,LOCAL,summit?3:4));
    } else if(!strcmp(key,"field") && argc>=3) {
        int area=atoi(argv[2]);
        REQUIRE((unsigned)area<AREAS);
        coast(area);
        if(argc>=9)field_at(atof(argv[3]),atof(argv[4]),atof(argv[5]),atof(argv[6]),atof(argv[7]),atof(argv[8]));
        if(argc>=10) {
            int block=atoi(argv[9]);
            REQUIRE(block>=0 && block<=6);
            a.islands.flags|=IS_FEEDERS;
            for(int i=BAG_GRASSY_BLOCK;i<=BAG_CRUNCHYBLOCK;i++)REQUIRE(bag_add(&a.bag,i,1));
            if(block) {
                if(area==PINKAN)a.islands.pinkan_block=block+BAG_GRASSY_BLOCK-1;
                else if(area==ALTERING_CAVE)a.islands.cave_block=block+BAG_GRASSY_BLOCK-1;
            }
            if(argc>10){a.repel=0;a.lure=250;a.seed=strtoul(argv[10],NULL,10);}
        }
    } else if(!strcmp(key,"boutique")) {
        coast(KINNOW);
        a.rewards.money=16800;
        field_at(KINNOW_BOUTIQUE_X,KINNOW_BOUTIQUE_Z+(argc>2?atof(argv[2]):1.0f),
                 3.14159f,0,.25f,8.3f);
    } else if(!strcmp(key,"wallet")) {
        coast(TANGELO);
        a.mode=PLAY_ROOM;
        s->room=ROOM_TANGELO_MART;
        island_restore(&a,&g);
        s->hero.role=ACT_ORANGE;
        face(3,3,-1.5708f);
        if(argc>2 && !strcmp(argv[2],"bonus")) {
            bag_init(&a.bag);
            REQUIRE(bag_add(&a.bag,BAG_GREAT_BALL,39*BAG_STACK_MAX));
            a.rewards.money=REWARD_MAX_MONEY;
        } else if(argc>2) {
            unsigned space=strtoul(argv[2],NULL,10);
            REQUIRE(space<=REWARD_MAX_MONEY);
            bag_init(&a.bag);
            REQUIRE(bag_add(&a.bag,BAG_REPEL,12));
            a.rewards.money=REWARD_MAX_MONEY-space;
        }
    } else if(!strcmp(key,"room") && argc==7) {
        coast(atoi(argv[2]));
        a.mode=PLAY_ROOM;
        s->room=atoi(argv[3]);
        REQUIRE((unsigned)s->room<ROOM_COUNT);
        island_restore(&a,&g);
        s->hero.role=ACT_ORANGE;
        face(atof(argv[4]),atof(argv[5]),atof(argv[6]));
    } else return 2;
    // Optional worst case for field rendering while all storage pages
    // and the full party are live. Use only the isolated fixture device.
    if(getenv("IW_FULL_PC") && !strcmp(getenv("IW_FULL_PC"),"1")) {
        PartyMon m;
        for(unsigned i=party_count(&a.party);i<6;i++) {
            REQUIRE(party_generate(&m,BD_GARDEVOIR,33+i,10+i));
            party_owner(&m,a.name,a.trainer,a.female,IW_DAY,2);
            REQUIRE(party_add(&a.party,&m));
        }
        for(unsigned i=0;i<BOX_CAPACITY*BOX_COUNT;i++) {
            REQUIRE(party_generate(&m,i%2?BD_SHINX:BD_BULBASAUR,5+i%91,4455+i));
            party_owner(&m,a.name,a.trainer,a.female,IW_DAY,2);
            if(i%2)party_set_item(&m,BAG_ORAN_BERRY);
            REQUIRE(boxes_store(&a.boxes,&m));
        }
        REQUIRE(!boxes_can_store(&a.boxes));
    }
    if(getenv("IW_OUTFIT")) {
        int selected=atoi(getenv("IW_OUTFIT"));
        REQUIRE(selected>=0 && selected<OUTFIT_COUNT);
        a.wardrobe.equipped=selected;
        a.wardrobe.owned|=1u<<selected;
    }
    if(getenv("IW_TIME"))g.clock.source=atoi(getenv("IW_TIME"))%86400;
    s->fade=0;
    s->period=island_period(&g.clock);
    memset(cartridge,255,sizeof(cartridge));
    const SaveDevice device={read_at,write_at};
    SaveInfo old=save_probe(&device);
    REQUIRE(save_allowed(&a,&g));
    REQUIRE(save_store(&device,&old,&a,&g,-1)==SAVE_VALID);
    REQUIRE(save_probe(&device).status==SAVE_VALID);
    if(fwrite(cartridge,sizeof(cartridge),1,stdout)!=1)return 1;
    adventure_free(&a);
    return 0;
}
