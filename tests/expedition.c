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
    if(leader || !strcmp(key,"cissy") || !strcmp(key,"platform") || !strcmp(key,"gym")) {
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
    } else if(!strcmp(key,"ride") && argc==10) {
        coast(atoi(argv[2]));
        unsigned which=atoi(argv[9]);
        PartyMon *p=party_at(&a.party,0);
        REQUIRE(party_generate(p,which,32,83));
        party_owner(p,a.name,a.trainer,a.female,IW_DAY,1);
        party_set_item(p,0);
        a.party.species[0]=p->bytes[PM_SPECIES];
        field_at(atof(argv[3]),atof(argv[4]),atof(argv[5]),atof(argv[6]),atof(argv[7]),atof(argv[8]));
        REQUIRE(bag_add(&a.bag,BAG_HM_SURF,1));
        REQUIRE(bag_add(&a.bag,BAG_HM_FLY,1));
        REQUIRE(bag_add(&a.bag,BAG_HM_DIVE,1));
        REQUIRE(bag_add(&a.bag,BAG_SKATEBOARD,1));
        a.repel=250;
    } else if(!strcmp(key,"field") && argc>=3) {
        int area=atoi(argv[2]);
        REQUIRE((unsigned)area<AREAS);
        coast(area);
        if(argc>=9)field_at(atof(argv[3]),atof(argv[4]),atof(argv[5]),atof(argv[6]),atof(argv[7]),atof(argv[8]));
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
