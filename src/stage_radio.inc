// The Rocket installation reuses the room's resident CI4 pages. The eight
// rack faces stay in world space during the throws, cuts and manual orbit.
static bool radio_stage(const Duel *d) {
    return d->trainer && !d->practice &&
           d->challenger>=NORTH_AGENT && d->challenger<=NORTH_PAIR;
}
static void radio_arena(int terrain,float now) {
    const float u=origin_x,v=origin_z;
    indoor_set_atlas(2);
    static const Color tint[]={0xc1e2ff,0xffda83,0x93ffaf,0xffb6d1,0xe596ff};
    for(int i=-4;i<4;i++)for(int j=-4;j<4;j++) {
        float x=u+3*i,z=v+3*j;
        if(!in_frustum(x+1.5f,0,z+1.5f,2.16f,.385f))continue;
        int r=i*(i+1)+j*(j+1);
        Color c=color_mix(tint[terrain],0x505987,r<4?0:r<10?64:r<16?133:197);
        pool_top(IT_RF_DECK,x,z,0,3,3,c);
    }
    // The wall nearest the camera is cut away on the establishing shot.
    // Adjacent panels share their corners even at the diagonal joins.
    const float radius=9.66f;
    for(int i=0;i<8;i++) {
        float a=dx[i],b=dz[i];
        if((eye_x-u)*b-(eye_z-v)*a>=radius)continue;
        float x=u+b*radius,z=v-a*radius;
        if(!in_frustum(x,3.4f,z,5.9f,.385f))continue;
        #define BAY(offset,y,depth) P(x+a*(offset)-b*(depth),y,z+b*(offset)+a*(depth))
        #define FACE(m,l,r,y,t,d,h,k) room_surface(m,BAY(l,t,d),BAY(r,t,d),BAY(r,y,d),BAY(l,y,d),h,k)
        gradient(BAY(-4,10,0),BAY(4,10,0),BAY(4,3.16f,0),BAY(-4,3.16f,0),0x080f25,0x354062);
        FACE(IT_RF_WALL,-4,0,0,3.16f,0,0xb9cafa,0x747ab8);
        FACE(IT_RF_WALL,0,4,0,3.16f,0,0xb9cafa,0x747ab8);
        // A row of fluorescent tubes hangs under the cable tray.
        FACE(IT_RF_DUCT,-4,4,3.16f,4.46f,.035f,0x676fa4,0xd9e4ff);
        gradient(BAY(-3.6f,3.47f,.07f),BAY(3.6f,3.47f,.07f),
                 BAY(3.6f,3.32f,.07f),BAY(-3.6f,3.32f,.07f),0x5d9ebe,0xc7fbff);
        for(int j=-1;j<=1;j+=2) {
            float l=2.16f*j-.67f,r=l+1.34f;
            FACE((i+j+1)%3?IT_RF_RACK:IT_RF_METER,l,r,0,3.12f,.39f,0xf5faff,0x7881b3);
            for(int k=0;k<2;k++) {
                float end=k?l:r;
                gradient(BAY(end,3.12f,0),BAY(end,3.12f,.39f),
                         BAY(end,0,.39f),BAY(end,0,0),0x555977,0x191f38);
            }
            quad(BAY(l,3.12f,0),BAY(r,3.12f,0),BAY(r,3.12f,.39f),BAY(l,3.12f,.39f),0x667297);
        }
        // B2's broadcast sign, Rocket insignia and tracing displays.
        int icon=(i&1)?IT_RF_TRACE:i%4?IT_RF_MARK:IT_RF_ON_AIR;
        float w=icon==IT_RF_MARK?.77f:1.44f;
        FACE(icon,-w,w,1.43f,2.93f,.092f,0xffffff,0xffe9ef);
        FACE(IT_RF_METER,-1.44f,0,0,.95f,.72f,0xd1ddff,0x5d68a5);
        FACE(IT_RF_METER,0,1.44f,0,.95f,.72f,0xd1ddff,0x5d68a5);
        room_surface(IT_RF_KEYS,BAY(-1.44f,1.34f,.09f),BAY(1.44f,1.34f,.09f),
                     BAY(1.44f,.95f,.72f),BAY(-1.44f,.95f,.72f),0xdff7ff,0x8a95c1);
        int lamp=(int)(now*4+i)%6;
        for(int k=0;k<6;k++) {
            float l=-1.39f+k*.475f;
            quad(BAY(l,.72f,.78f),BAY(l+.388f,.72f,.78f),
                 BAY(l+.388f,.815f,.78f),BAY(l,.815f,.78f),lamp==k?0x7cffe0:0x327e89);
        }
        #undef FACE
        #undef BAY
    }
}

// The Excel Scope unmasks Zorua in the abandoned house. Keep the blue
// night palette, broken panes and salt-stained timber of the exploration
// room, leaving enough clearance for the battle camera and the party.
static bool haunted_stage(const Duel *d) {
    return d->challenger==NORTH_ZORUA && !d->practice;
}
static void derelict_light(void) {
    full_daylight=false;
    light.stone=light.leaf=0x8495d5;
    light.leaf_shade=light.ambient=0x101329;
    light.actor=0xced5ff;
    light.bounce=0x191b35;
}
static void derelict_arena(int terrain,float now) {
    const float u=origin_x,v=origin_z;
    static const Color tint[]={0xe0e9ff,0xffce62,0x7aff95,0xffaacf,0xe18cff};
    indoor_set_atlas(1);
    painted_floor(WEATHERED_WOOD,u-9,v-9,18,18,tint[terrain]);
    for(int i=0;i<8;i+=2) {
        float a=dx[i],b=dz[i];
        if((eye_x-u)*b-(eye_z-v)*a>=8.73f)continue;
        for(int j=-2;j<=2;j++) {
            float x=u+9*b+3.6f*j*a,z=v-9*a+3.6f*j*b;
            if(!in_frustum(x,2.07f,z,5.58f,.385f))continue;
            #define HALL(side,y,depth) P(x+a*(side)-b*(depth),y,z+b*(side)+a*(depth))
            room_surface(IT_IS_DERELICT,
                         HALL(-1.8f,4.13f,0),HALL(1.8f,4.13f,0),
                         HALL(1.8f,0,0),HALL(-1.8f,0,0),0xded1ed,0x9ab7dc);
            gradient(HALL(-1.8f,9,0),HALL(1.8f,9,0),HALL(1.8f,4.13f,0),HALL(-1.8f,4.13f,0),
                     0x181425,0x504362);
            // Frame each cracked plaster panel with a solid upright.
            box(x+1.69f*a-.125f-.072f*b,0,z+1.69f*b-.125f+.072f*a,.25f,4.34f,.25f,0x61506a);
            if(j==-1 || j==1) {
                room_surface(IT_IS_BROKEN_PANE,
                             HALL(-1.09f,3.51f,.1f),HALL(1.09f,3.51f,.1f),
                             HALL(1.09f,1.07f,.1f),HALL(-1.09f,1.07f,.1f),0xf2ffff,0xa8dcff);
                gradient(HALL(-1.21f,1.19f,.24f),HALL(1.21f,1.19f,.24f),
                         HALL(1.21f,.96f,.24f),HALL(-1.21f,.96f,.24f),0xaaaeca,0x555374);
                if(j>0)for(int k=0;k<2;k++) {
                    float y=1.54f+.91f*k;
                    gradient(HALL(-1.36f,y,.2f),HALL(1.29f,y+.45f,.2f),
                             HALL(1.29f,y+.74f,.2f),HALL(-1.36f,y+.29f,.2f),0x543e54,0x97666a);
                }
                // A few motes drift over the patches of light below.
                for(int k=0;k<4;k++) {
                    float q=now*.74f+i+j+1.71f*k;
                    float drift=.87f*wave_sin(q),y=1.15f+.97f*wave_sin(q*.75f+k);
                    float d=1.13f+.48f*k;
                    tri(HALL(drift-.028f,y,d),HALL(drift+.032f,y-.015f,d),
                        HALL(drift,y+.046f,d),0x99daea);
                }
            }
            #undef HALL
        }
    }
    for(int side=-1;side<=1;side+=2) {
        float x=u+side*3.58f,z=v-7.93f;
        if(!in_frustum(x,.11f,z+1.48f,2.7f,.385f))continue;
        // Broken moonlight from the two panes along the rear wall.
        for(int j=0;j<2;j++)for(int k=0;k<2;k++) {
            float l=x-1.04f+1.1f*k-.43f*j,f=z+j*1.39f;
            gradient(P(l,.024f,f),P(l+1,.024f,f),P(l+.58f,.024f,f+1.26f),P(l-.42f,.024f,f+1.26f),
                     side<0?0x8dbbd5:0x63829e,side<0?0x687792:0x584f6a);
        }
    }
    for(int i=-1;i<=1;i+=2) {
        float x=u+i*6.89f,z=v-i*7.68f;
        if(!arena_background(x,z) || !in_frustum(x,1,z,2.1f,.385f))continue;
        box(x-.96f,0,z-.66f,1.92f,1.78f,1.32f,0x756279);
        float dir=z<eye_z?1:-1,f=z+.69f*dir;
        room_surface(IT_IS_DRESSER,P(x-.94f*dir,1.77f,f),P(x+.94f*dir,1.77f,f),
                     P(x+.94f*dir,0,f),P(x-.94f*dir,0,f),0xcdcdf1,0xa4a9dd);
    }
}
