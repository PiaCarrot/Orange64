// Millsweet's pool is a vertical slice through the pier. Screen positions
// reproduce the source interaction plane with 3D banks in front and behind.
static Pt pond_at(float x,float y,float d) {
    return screen_at(8.f+1.9f*x,8.f+1.64f*y,d,.4f);
}

// Sloping basalt shelves. The lit top and dark chamfers use the actual
// reef tile, so a bank can be shaded without another material upload.
static void pond_rock(PondBank *bank,float x,float y,float d,float w,float h,int i) {
    assert(bank->shelves<42);
    T3DVertPacked *dst=bank->rock+8*bank->shelves++;
    float p=(i&1)?.38f:-.19f,q=(i%3)*.18f;
    Pt a=pond_at(x-w,y+.11f*h,d),b=pond_at(x-.63f*w,y-h,d-.08f);
    Pt c=pond_at(x+.32f*w,y-(.82f+p)*h,d-.13f),e=pond_at(x+w,y-.17f*h,d-.06f);
    Pt f=pond_at(x+.78f*w,y+.88f*h,d),g=pond_at(x-.89f*w,y+h,d+.07f);
    Pt l=pond_at(x-.42f*w,y-h*(.17f+q),d-.37f),r=pond_at(x+.39f*w,y-h*.19f,d-.34f);
    Color lightest=i%2?0xa8e4d6:0x93cecb;
    Color middle=i%3?0x608b9f:0x7496ab;
    quad_vertices(dst+6,0,0,29,15,b,c,r,l,lightest,0x86bfbe);
    quad_vertices(dst+4,4,1,24,26,a,b,l,g,0x698fa6,0x234767);
    quad_vertices(dst+2,1,5,27,23,l,r,f,g,middle,0x345576);
    quad_vertices(dst+0,2,2,23,26,c,e,f,r,0x6893a2,0x344664);
}
static void pond_bed(float t) {
    // Reflected sky behind the surface break, then a continuous slope
    // from the bright upper shallows to the cool blue of the deep pocket.
    gradient(pond_at(-8,35,26),pond_at(168,35,26),pond_at(168,81,26),pond_at(-8,81,26),0x68dbd5,0x1988a5);
    gradient(pond_at(-8,81,26),pond_at(168,81,26),pond_at(168,150,26),pond_at(-8,150,26),0x1988a5,0x113966);
    for(int i=0;i<6;i++) {
        float x=14+i*33+2.7f*sinf(t*.62f+i*2);
        float w=(i&1)?7:13;
        gradient(pond_at(x,36,23),pond_at(x+w,36,23),
                 pond_at(x+w-17,77,23),pond_at(x-25,77,23),0x8cdecd,0x218fa7);
        gradient(pond_at(x-25,77,23),pond_at(x+w-17,77,23),
                 pond_at(x+w-38,116,23),pond_at(x-50,116,23),0x218fa7,0x165a82);
    }
    // Fronds and bubbles from small vents. Keep heavy silhouettes
    // behind the swim plane so even a dark-backed fish stays visible.
    for(int bank=0;bank<9;bank++) {
        float x=bank==8?162:bank*22-1,y=123+(bank%3);
        for(int j=0;j<5;j++) {
            float h=(j==2?21:10)+(bank*5+j*3)%8;
            if(!bank || bank==8)h+=26;
            float pull=(j-2)*2.1f+1.7f*sinf(1.61f*t+j+bank);
            Pt c=pond_at(x+pull,y-.54f*h,13);
            Pt a=pond_at(x-1+j,y,13),b=pond_at(x+1+j,y,13);
            Pt d=pond_at(x+pull+2.5f,y-.54f*h,13);
            Pt e=pond_at(x+1.4f*pull,y-h,13);
            gradient(c,d,b,a,j&1?0x269e8c:0x3faaa1,0x144769);
            tri(c,d,e,j&1?0x439f83:0x63baa4);
        }
    }
    for(int j=0;j<23;j++) {
        float u=unit_cycle(t*(.109f+.021f*(j%3))+j*.6176f);
        float x=(j*71)%151+5+1.56f*sinf(3*t+j),y=119-81*u;
        Pt p=pond_at(x,y,12.34f);
        float w=.032f+.012f*(j%4);
        gem(p.x,p.y,p.z,w,w,w,0x90dbef);
        if(j%3==0)glint(P(p.x-w*.35f,p.y+w*.27f,p.z+.02f),w*.83f,.38f,0xdaffff);
    }
}

// Same four lit facets as gem(), packed once for the distant tree line.
static void pond_tree(T3DVertPacked *v,float x,float y,float z,float w,float h,float d,Color color) {
    for(int i=0;i<8;i+=2) {
        int j=(i+2)&7,k=3*i/2;
        Color c=shade(color,(unsigned[]){208,254,226,172}[i/2]);
        put_corner(v,k,P(x+dx[i]*w,y,z+dz[i]*d),c,0,0);
        put_corner(v,k+1,P(x+dx[j]*w,y,z+dz[j]*d),c,0,0);
        put_corner(v,k+2,P(x-.12f*w,y+h,z),c,0,0);
    }
}

// The camera stays fixed even during the catch. Share the tree buffer
// with the field so switching to a battle costs no extra RDRAM.
static void bake_pond(PondBank *bank) {
    bank->shelves=0;
    for(int j=0;j<2;j++) {
        float x=origin_x+(j?10.7f:-10.6f);
        bake_stage_palm(bank->palm+j,x,origin_z-8,j?3.98f:3.65f,j?.48f:-.47f);
    }
    for(int i=0;i<10;i++) {
        float x=i*20-10;
        float y=114-3*cosf(i*.83f)-i%3;
        quad_vertices(bank->floor+2*(9-i),0,0,64,32,pond_at(x,y,19),pond_at(x+21,y,19),
            pond_at(x+30,149,12.8f),pond_at(x-5,149,12.8f),0x588f99,0x164664);
        for(int j=0;j<2;j++) {
            pond_rock(bank,x+4+j*6,y+2+6*j,16-j*2,9+i%5,4+i%3+j,i+j);
        }
    }
    for(int i=0;i<22;i++) {
        int row=i/4;
        float x=(row==2 || row==3?148:row==4?123:128)+i%4*12+3*sinf(1.4f*i);
        float y=48+row*14+2*cosf(i);
        if(x<171)pond_rock(bank,x,y,12.62f-.13f*(i%3),9+(i%3)*1.3f,8+i%4,i);
    }
    for(int i=0;i<8;i++) {
        float x=origin_x+3.9f+.33f*i,z=origin_z+.575f;
        quad_vertices(bank->pier+2*(7-i),0,22,46,10,P(x,.218f,z-1.38f),P(x,.218f,z),
            P(x+.322f,.218f,z),P(x+.322f,.218f,z-1.38f),0xffe6bc,0xe8b074);
    }
    for(int i=0;i<20;i++) {
        float x=i*10-13;
        float y=22+2*sinf(i);
        Pt a=pond_at(x,y,24);
        pond_tree(bank->canopy+12*i,a.x,a.y,a.z,1.26f,.81f+.126f*(i%4),.95f,i%2?0x619c63:0x609253);
        pond_tree(bank->canopy+12*i+6,a.x+.52f,a.y-.21f,a.z+.8f,1.38f,.72f,.71f,i%2?0x407b53:0x477f48);
    }
    data_cache_hit_writeback(bank,sizeof(*bank));
    grove_use=GROVE_POND;
}

static void pond_shore(float t) {
    PondBank *bank=pond_geometry;
    if(grove_use!=GROVE_POND)bake_pond(bank);
    runs=arena_pages=0;
    memset(head,0,sizeof(head));
    for(int j=0;j<2;j++) {
        queue_span(7,bank->palm[j].bark,6);
        queue_span(12,bank->palm[j].leaf,16);
    }
    queue_span(8,bank->pier,8);
    queue_span(10,bank->floor,10);
    for(int i=0;i<bank->shelves;i+=4) {
        int n=bank->shelves-i;
        queue_span(BASALT,bank->rock+8*i,n<4?4*n:16);
    }
    submit();
    for(int i=0;i<40;i+=5) {
        t3d_vert_load(bank->canopy+6*i,0,60);
        t3d_tri_draw_unindexed(0,20);
        t3d_tri_sync();
    }
    for(int j=0;j<5;j++)for(int k=0;k<3;k++) {
        float x=j*39-20+2.48f*sinf(k+t*.8f);
        float y=18+6*k,d=24-4*k;
        tex(10,0,0,64,32,pond_at(x,y,d),pond_at(x+40,y,d),
            pond_at(x+40,y+7,d-4),pond_at(x,y+7,d-4),k?0x489ab8:0x86c88f,0x62cdcf);
    }
    for(int j=0;j<19;j++) {
        float x=(j*77)%152+2.9f*cosf(t+j),y=24+j%12;
        float w=(j%3)+1.5f;
        silk(pond_at(x,y,11.93f),pond_at(x+w,y-.19f,11.93f),.017f,0xbcfaf2);
    }
    // The mouth of the hiding place is open toward the lure.
    // A shallow basalt ledge surrounds the resting pocket on three sides.
    // Its mouth is clear at y=80 for the returning fish.
    gradient(pond_at(131,38,14),pond_at(170,38,14),
             pond_at(170,126,14),pond_at(138,122,14),0x256574,0x173c5b);
    for(int i=0;i<3;i++) {
        float x=origin_x+4.17f+1.13f*i;
        box(x,-3.92f,origin_z-.6f,.185f,4.12f,.17f,0x496672);
        box(x-.027f,.217f,origin_z-.627f,.227f,.33f,.22f,0xbf8052);
    }
    box(origin_x+3.94f,.027f,origin_z-.67f,2.71f,.168f,1.19f,0x8b542f);
    for(int i=0;i<8;i++) {
        float x=origin_x+3.9f+.33f*i,z=origin_z+.575f;
        wall(x,.122f,z,.318f,.096f,0xe5a665);
    }
    disc(origin_x+4.69f,.223f,origin_z,.43f,.31f,0x8c6339);
}

static void pond_bait(const MillsweetPond *p,Game *actor,float lift) {
    CastLine *f=&actor->fishing;
    *f=(CastLine){.rod=p->rod,.pond=true,.stop=2,.time=1};
    if(p->phase==POND_AIM) {
        f->time=0;
        float y=32+1.3f*sinf(5*clock_s),x=p->aim;
        tri(pond_at(x-3.3f,y-3,10.6f),pond_at(x+3.3f,y-3,10.6f),
            pond_at(x,y+1.5f,10.6f),0x22546a);
        tri(pond_at(x-3.1f,y-4,10.5f),pond_at(x+3.1f,y-4,10.5f),
            pond_at(x,y+.2f,10.5f),0xffdd38);
        range_ripples(pond_at(x,36,10.54f),clock_s);
    } else if(p->phase==POND_CAST) {
        float age=(p->velocity+12)/26.f;
        f->time=age<.36f?.29f*age/.36f:.29f+.5f*(age-.36f)/.64f;
    } else if(p->phase>=POND_HOOK) {
        f->bite=true;f->tension=p->tension/(float)POND_TENSION;
        if(p->phase==POND_LAND){f->stop=1;f->time+=p->landing/60.f;f->landing=true;}
    }
    Pt target=pond_at(p->x,p->y,10.61f-6.57f*lift);
    if(p->phase==POND_LAND)target.x+=.39f;
    if(p->phase==POND_HOOK)target.x+=(p->fish[p->hook].right?1.f:-1.f)*.351f;
    if(p->phase==POND_CAST && p->velocity<-4)f->time=fmaxf(.001f,f->time);
    if(p->phase==POND_SINK && p->y<44)range_ripples(pond_at(p->x,36,10.56f),clock_s);
    rod_draw(actor,origin_x+4.69f,.23f,origin_z,-1.34f,target);
}

void scene_pond(const Game *g,const Adventure *a,surface_t *surface) {
    MillsweetPond catch=a->pond;
    if(a->mode==PLAY_PRACTICE) {
        // Title previews swim in a loop without rolling the next catch.
        catch=(MillsweetPond){.phase=POND_AIM,.rod=BAG_BAMBOO_ROD,.x=58,.aim=58,.y=36};
        for(int i=0;i<POND_COUNT;i++) {
            float s=g->time*.34f+2.16f*i;
            catch.fish[i]=(PondFish){.x=68+46*sinf(s),.y=55+11*i,
                .right=cosf(s)>0,.form=6*i,.feebas=i==3};
        }
    }
    const MillsweetPond *p=&catch;
    bool reveal=a->mode==PLAY_BATTLE;
    float age=reveal?1-a->transition/duel_field_seconds(a->scatter):0;
    float lift=ease(age,0,.83f);
    if(reveal) {
        // Keep the pier in view as the fish breaks the surface. Move
        // along the arc toward the camera, then dissolve into battle.
        catch.phase=POND_LAND;
        catch.x=132-(int)(54*lift);
        catch.y=32+(int)(29*lift-11*sinf(3.141593f*lift));
        catch.fish[catch.hook].x=catch.x;
        catch.fish[catch.hook].y=catch.y;
    }
    // Repainting the first school can take longer than the audio queue.
    // Keep the mixer between completed frames, before attaching the RDP.
    bool ready[POND_COUNT];
    for(int i=0;i<POND_COUNT;i++) {
        const PondFish *f=p->fish+i;
        ready[i]=monster_load_form(i,f->feebas?BD_FEEBAS:BD_MAGIKARP,f->shiny,f->form);
        assert(ready[i]);
        sound_service();
    }
    light_update(g);
    bool daytime=full_daylight;
    full_daylight=true;
    begin_stage(g,surface,P(0,-2.04f,0),0,.041f,11.6f,43.60282f,true);
    pond_bed(g->time);
    pond_shore(g->time);
    Game actor={.time=g->time,.dialog=-1,.costume=ACT_ORANGE,.distance=8};
    pond_bait(p,&actor,lift);
    if(p->phase==POND_LAND) {
        float u=fminf(1,(p->landing/60.f+age*.68f)*1.37f);
        for(int j=0;j<13;j++) {
            float x=132+u*(j-7)*3.49f;
            float y=36-(26+(j*53)%39)*u*(1-u);
            Pt spot=pond_at(x,y,10.81f-.38f*sinf(j*3.14f/13));
            float radius=.084f*(1-u);
            gem(spot.x,spot.y,spot.z,radius,radius*1.49f,radius,0x9fffff);
        }
    }
    for(int i=0;i<POND_COUNT;i++) {
        const PondFish *f=p->fish+i;
        bool active=p->phase>=POND_HOOK && i==p->hook;
        if(active || f->shiny) {
            float t=g->time*(active?4.15f:1.14f)+i;
            Pt spark=pond_at(f->x+5*sinf(t),f->y-5+2*cosf(t),10.15f);
            glint(spark,.075f+.084f*fabsf(cosf(3*t)),.24f,active?0xfcffff:0xffde60);
        }
    }
    begin_models();
    for(int i=0;i<POND_COUNT;i++)if(ready[i]) {
        const PondFish *f=p->fish+i;
        bool active=p->phase>=POND_HOOK && i==p->hook;
        float d=active?10.93f-6.57f*lift:11.31f+.32f*cosf(g->time*.84f+i);
        Pt c=pond_at(f->x,f->y,d);
        float height=(f->feebas?.8f:1.026f)*(active?1.17f:1.f);
        float yaw=(f->right?1.34f:-1.34f)+.085f*sinf(i+g->time*3.41f);
        if(active)yaw-=lift*.33f;
        monster_play(i,MONSTER_IDLE,0);
        monster_swim(i,active && (p->fight&127)<POND_STRUGGLE);
        monster_draw(i,c.x-origin_x,c.y-height*.48f,c.z-origin_z,yaw,height,g->time*(active?2:1)+i*.49f);
    }
    actors_begin();
    actor_expression(ACT_ORANGE,p->phase==POND_HOOK && p->fight<20?FACE_SURPRISED:
                     p->phase==POND_LAND?FACE_SMILE:FACE_FOCUSED);
    actor_draw(&actor,ACT_ORANGE,4.69f,.23f,0,-1.34f,false,false);
    if(reveal) {
        float hit=ease(age,0,.18f)*(1-ease(age,.18f,.38f));
        wild_light(8+1.9f*p->x,8+1.64f*p->y,age*1.36f,1,.23f*hit+ease(age,.54f,.94f));
    }
    finish_display();
    full_daylight=daytime;
}
