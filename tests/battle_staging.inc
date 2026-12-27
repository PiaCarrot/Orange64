#include "capture_replay.inc"

static void catch_sequence(unsigned seed,bool critical,bool success,unsigned shakes) {
    scripted_catch(&party,&bag,&pack,&duel,&field,seed);
    Battle *b=&duel.battle;
    unsigned serial=0,tossed=0,rocks=0,whistle=0,bounces=0;
    for(int i=0;i<420;i++) {
        if(serial!=duel.serial) {
            serial=duel.serial;
            BattleEvent e=b->event;
            if(e.kind==BE_THROW) {
                assert(critical==!!e.detail && duel.ball==BAG_POKE_BALL);
                tossed++;
            }
            if(e.kind==BE_SHAKE) {
                assert(!duel.visible[1]);
                rocks++;
            }
            if(e.kind==BE_BREAK_FREE || e.kind==BE_CAUGHT) {
                assert(success==(e.kind==BE_CAUGHT));
                assert(!success==duel.visible[1]);
                assert(tossed==1 && rocks==shakes && whistle==critical && bounces==1);
                assert(party.count==1+success && bag_quantity(&bag,BAG_POKE_BALL)==2);
                if(success)assert(party_ball(&party.slot[1])==BAG_POKE_BALL);
                return;
            }
        }
        duel_update(&duel,(MenuInput){0},1.f/30);
        assert(isfinite(duel.camera.x+duel.camera.z+duel.camera.distance));
        whistle+=duel.sfx==SFX_RAZOR_WIND;
        bounces+=duel.sfx==SFX_BALL_BOUNCE;
    }
    assert(0 && "Capture should stop on one result");
}

// Check apparent size at the camera as well as scale in world space.
// Use the y coordinates of the stage mark and the idle top at 42 degrees.
static float projected_height(int id,int side,int partner,int opponent) {
    Duel d={.battle={.doubles=partner!=0}};
    for(int j=0;j<(partner?4:2);j++) {
        d.battle.index[j]=j/2;
        d.battle.mon[j].species=j==side?id:(j&1)==(side&1)?partner:opponent;
    }
    duel_arrange(&d);
    float x,z;
    duel_position(&d,side,&x,&z);
    Lens c=d.home;
    float sn=sinf(c.pitch),cs=cosf(c.pitch);
    float dz=c.distance-z*cs,y=duel_size(id).top;
    float high=((y-c.y)*cs-z*sn)/(dz-(y-c.y)*sn);
    float low=(-c.y*cs-z*sn)/(dz+c.y*sn);
    return (high-low)*312.61f;
}

static void stage_anchors(void) {
    assert(duel_footing(BD_CHARIZARD)==DUEL_REEF);
    assert(duel_footing(BD_CHARIZARD_MEGA_Y)==DUEL_REEF);
    assert(duel_footing(BD_DRAGONITE_PARTNER)==DUEL_REEF);
    assert(duel_footing(BD_MAGIKARP)==DUEL_SWIM);
    assert(duel_footing(BD_ONIX_CRYSTAL)==DUEL_SWIM);
    assert(duel_footing(BD_WINGULL)==DUEL_HOVER);
    assert(duel_footing(BD_ZAPDOS_GALAR)==DUEL_REEF);
    assert(duel_footing(BD_ZAPDOS)==DUEL_HOVER);
    // Compare landmarks measured on the decoded neutral loops. The
    // fighter inside a formation keeps its diameter on its teammates.
    float lead=duel_size(BD_FALINKS).height*.403f;
    float stack=duel_size(BD_FALINKS_MEGA).height*.374f;
    assert(fabsf(stack/lead-1)<.03f);
    assert(duel_size(BD_FALINKS_MEGA).top>duel_size(BD_FALINKS).top*1.72f);
    float head=duel_size(BD_VENUSAUR).height*.88f;
    float flower=duel_size(BD_VENUSAUR_MEGA).height*.629f;
    assert(flower>=head && flower<head*1.08f);
    float shell=duel_size(BD_BLASTOISE).height*.712f;
    float cannon=duel_size(BD_BLASTOISE_MEGA).height*.637f;
    assert(cannon>=shell && cannon<shell*1.25f);
    float width=duel_size(BD_RAICHU).height*.273f;
    assert(fabsf(duel_size(BD_RAICHU_MEGA_X).height*.303f/width-1)<.07f);
    assert(fabsf(duel_size(BD_RAICHU_MEGA_Y).height*.327f/width-1)<.07f);
    static const int lineup[]={0,BD_PIKACHU,BD_CHARIZARD,BD_WAILORD,BD_ARTICUNO,
        BD_ONIX,BD_ZAPDOS,BD_GIMMIGHOUL_ROAMING,BD_LAPRAS,BD_LATIOS,BD_VENUSAUR_MEGA};
    unsigned checks=0;
    for(int i=BD_FIRST_MEGA_POKEMON;i<=BD_VICTREEBEL_VALENCIA_MEGA;i++) {
        int base=bd_parent_species(i);
        if(duel_stature(i)<duel_stature(base) && i!=BD_FALINKS_MEGA)continue;
        for(unsigned j=0;j<sizeof lineup/sizeof *lineup;j++)
        for(unsigned k=1;k<sizeof lineup/sizeof *lineup;k++)
        for(int side=0;side<(j?4:2);side++) {
            float before=projected_height(base,side,lineup[j],lineup[k]);
            float after=projected_height(i,side,lineup[j],lineup[k]);
            // A pitch correction may cost a pixel or two, even for the
            // same stance. Never lose 3% just from moving a wing.
            assert(before>0 && after>=before*.97f);
            checks++;
        }
    }
    printf("Checked %u camera comparisons across singles and doubles.\n",checks);
}

static void stage_sizes(void) {
    stage_anchors();
    assert(duel_size(BD_CHARIZARD).height>2.4f*duel_size(BD_CHARMANDER).height);
    assert(duel_size(BD_CHARIZARD_MEGA_X).height>duel_size(BD_CHARIZARD).height);
    assert(duel_size(BD_RATTATA).height<duel_size(BD_PIKACHU).height);
    assert(duel_size(BD_RHYPERIOR).top>duel_size(BD_CHARIZARD).top);
    assert(duel_size(BD_MAMOSWINE).top>duel_size(BD_PILOSWINE).top);
    assert(duel_size(BD_LUCARIO).top>duel_size(BD_RIOLU).top);
    assert(duel_size(BD_LUXRAY).top>duel_size(BD_LUXIO).top);
    assert(duel_size(BD_LUXIO).top>duel_size(BD_SHINX).top);
    float coin=duel_size(BD_GIMMIGHOUL_ROAMING).height/duel_size(BD_GIMMIGHOUL).height;
    assert(coin>.54f && coin<.55f);
    assert(duel_stature(BD_GIMMIGHOUL)==3 && duel_stature(BD_GIMMIGHOUL_ROAMING)==1);
    assert(duel_stature(BD_EXEGGUTOR_ALOLA)==109);
    assert(!duel_size(0).height && !duel_size(BD_NUM_POKEMON+1).height);
    for(int n=1;n<=BD_NUM_POKEMON;n++) {
        DuelSize a=duel_size(n);
        assert(a.height>.1f && a.top>0 && a.shadow>0);
        if(n==BD_EXEGGUTOR_ALOLA) {
            // Deliberately let the palm canopy clear the top of the shot.
            assert(a.height>8.8f && a.height<9.f && a.center<.2f && a.height*a.shadow<.7f);
        } else assert(a.height<4.5f);
        if(n>=BD_FIRST_MEGA_POKEMON && n<=BD_VICTREEBEL_VALENCIA_MEGA) {
            uint16_t parent=bd_parent_species(n);
            assert(parent);
            if(duel_stature(n)>=duel_stature(parent))
                assert(a.top+.0001f>=duel_size(parent).top);
            else
                assert(n==BD_ALAKAZAM_MEGA || n==BD_GENGAR_MEGA ||
                       n==BD_MEWTWO_MEGA_Y || n==BD_FALINKS_MEGA);
        }
        for(int doubles=0;doubles<2;doubles++) {
            Duel d={.battle={.doubles=doubles}};
            int count=doubles?4:2;
            for(int j=0;j<count;j++) {
                d.battle.index[j]=j/2;
                d.battle.mon[j].species=1+(n-1+137*j)%BD_NUM_POKEMON;
                d.visible[j]=true;
            }
            duel_arrange(&d);
            assert(d.home.distance>5 && d.home.distance<18 && d.mark[0]<d.mark[1]);
            assert(d.home.pitch>=.17f && d.home.pitch<=.384f);
            // For every silhouette, the front shot pushes in on slot 1.
            // The camera must be back on the exact throw view before the
            // ball leaves the bag. A second wild lead never repeats it.
            d.pack=&pack;
            d.duration=DUEL_ENTRANCE;
            d.battle.phase=BATTLE_EVENT;
            d.battle.event=(BattleEvent){.kind=BE_APPEARED,.side=1};
            assert(duel_wild_intro(&d));
            duel_update(&d,(MenuInput){0},.033f);
            float wide=d.camera.distance;
            float px,pz;
            duel_position(&d,1,&px,&pz);
            for(int frame=1;frame<20;frame++)duel_update(&d,(MenuInput){0},.033f);
            assert(fabsf(d.camera.x-px)<.001f && fabsf(d.camera.z-pz)<.001f);
            assert(d.camera.distance<wide && d.camera.distance>1.70f);
            assert(d.camera.distance>=duel_size(duel_species(&d,1)).top*2.f);
            for(int frame=20;frame<53;frame++)duel_update(&d,(MenuInput){0},.033f);
            assert(fabsf(d.camera.distance-7.31f)<.001f && fabsf(d.camera.yaw-.045f)<.001f);
            d.battle.event.side=3;
            assert(!duel_wild_intro(&d));
            d.battle.event.side=1;
            d.battle.safari.active=true;
            assert(!duel_wild_intro(&d));
            d.battle.safari.active=false;
            d.demo=DUEL_PARTNER;
            assert(!duel_wild_intro(&d));
            if(doubles)assert(d.mark[0]<d.mark[2] && d.mark[1]<d.mark[3]);
            for(int j=0;j<count;j++) {
                float x,z;
                duel_position(&d,j,&x,&z);
                assert(isfinite(x+z) && (j&1?z<0:z>0));
            }
        }
    }
}

static void trainer_cases(void) {
    Party enemy;
    unsigned matches=0,teams=0;
    for(unsigned k=0;k<trainer_count();k++) {
        const Trainer *tr=trainer_at(k);
        assert(tr && trainer_party(k,&enemy,55));
        assert(trainer_party(TRAINER_BLUE,&party,71));
        bag_init(&bag);
        pack_init(&pack,&party,&bag);
        assert(duel_trainer(&duel,&pack,&field,"Orange",tr,&enemy,118));
        Battle *b=&duel.battle;
        assert(!duel_wild_intro(&duel));
        assert(duel_owner(&duel,-1)==-1 && duel_owner(&duel,4)==-1);
        unsigned card=duel_card(tr);
        if(!strcmp(tr->name,"Cross") || !strcmp(tr->name,"Cissy") || tr->tournament)
            assert(card==DUEL_VS && duel_transition_seconds(&duel,true)==DUEL_VS_END);
        if(!strcmp(tr->name,"Jessie") || !strcmp(tr->name,"James"))assert(card==DUEL_ROCKET);
        if(!strcmp(tr->title,"Youngster"))assert(card==DUEL_BALL);
        unsigned serial=duel.serial,seed=b->rng;
        assert(!duel_prompt(&duel) && duel_page(&duel));
        // Hammer A while the trainer slides, then stop. No buffered
        // input can dismiss the challenge while the camera settles.
        for(int n=0;n<80;n++)duel_update(&duel,(MenuInput){.ok=n<10},.10f);
        assert(duel_prompt(&duel) && duel.serial==serial && b->rng==seed);
        assert(b->event.kind==BE_APPEARED && duel.camera.distance<4.6f);
        assert(strstr(duel.line[0],tr->name) && strstr(duel.line[1],"to battle!"));
        duel_update(&duel,(MenuInput){.back=true},.066f);
        assert(duel.sfx==SFX_READ_TEXT_2 && b->event.kind==BE_SEND && !duel.elapsed);
        unsigned seen=0;
        for(int frame=0;frame<550 && b->phase==BATTLE_EVENT;frame++) {
            if(b->event.kind==BE_SEND) {
                unsigned j=b->event.side;
                seen|=1u<<j;
                assert(j<4 && !!duel.incoming==!!j);
                assert(duel_owner(&duel,j)==(j&1?j==3 && tr->partner_class?2:1:0));
                assert(duel_launch(&duel)>0 && duel_launch(&duel)<duel.duration);
            }
            duel_update(&duel,(MenuInput){0},.066f);
            Lens c=duel.camera;
            assert(isfinite(c.x+c.y+c.z+c.distance+c.yaw+c.pitch) && c.distance>0);
        }
        assert(b->phase==BATTLE_CHOICE && seen==(b->doubles?15u:3u));
        uint32_t rng=b->rng;
        unsigned before=b->turn;
        duel.elapsed=5.1f;
        duel_update(&duel,(MenuInput){0},1.f/30);
        assert(duel.wide && duel.camera.distance>=10.f);
        duel_update(&duel,(MenuInput){.y=1},1.f/30);
        assert(!duel.wide && duel.camera.yaw==duel.home.yaw);
        assert(before==b->turn && rng==b->rng);
        if(tr->split) {
            uint8_t swap=b->index[1];
            b->index[1]=b->index[3];b->index[3]=swap;
            assert(duel_owner(&duel,1)==2 && duel_owner(&duel,3)==1);
        }
        matches++;
        teams+=b->doubles;
    }
    printf("Checked %u trainer entrances, %u doubles, %d sizes and four capture outcomes.\n",
           matches,teams,BD_NUM_POKEMON);
}
static void staging(void) {
    catch_sequence(1,true,true,1);
    catch_sequence(7,true,false,1);
    catch_sequence(11,false,false,1);
    catch_sequence(13,false,true,3);
    stage_sizes();
    trainer_cases();
}
