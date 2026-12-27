// Kinnow's streets, tree belt and garden shadows come from the Fly atlas.
// Only tall structures and the promenade palms need a separate pass.
// All positions use the field lots translated by sky_offset(KINNOW).
#include "kinnow_hills.h"
#pragma GCC push_options
#pragma GCC optimize ("Os")

// Only the first set is inside the playable street grid. Both take
// part in flight visibility and roof clearance, including the camera.
enum {
    AIR_CITY_BLOCKS=sizeof(city_lots)/sizeof(*city_lots),
    AIR_CITY_TOTAL=AIR_CITY_BLOCKS+sizeof(city_hills)/sizeof(*city_hills)
};
static const CityLot *air_city_lot(unsigned i) {
    return i<AIR_CITY_BLOCKS ? &city_lots[i] : &city_hills[i-AIR_CITY_BLOCKS];
}

// Terrain samples use six bits of clearance in the directory. The north
// towers rise well above that range. Follow their roofs without changing
// the mount's altitude controls or the landing test. Keep a level patch
// around each building wide enough for the trailing camera to pass too.
static float air_city_lift(float x,float z,float w,float d,float roof) {
    float u=fmaxf(0,fabsf(x-w*.5f)-w*.5f);
    float v=fmaxf(0,fabsf(z-d*.5f)-d*.5f);
    float dist2=u*u+v*v;
    if(dist2>=54*54)return 0;
    float a=(54-sqrtf(dist2))*(1.f/41);
    return (roof+4.9f-SKY_FLOOR)*ride_ease(a);
}
static float air_kinnow_rise(const Mount *m) {
    Opening o=sky_offset(KINNOW);
    float x=m->x-o.x,z=m->z-o.z;
    if(x<37 || x>246 || z< -42 || z>158)return 0;
    float lift=air_city_lift(x-163,z-93,2,9,12.37f);
    for(unsigned i=0;i<AIR_CITY_TOTAL;i++) {
        const CityLot *b=air_city_lot(i);
        float roof=1+b->h;
        if(b->style==CITY_CENTER)roof=10.2f;
        else if(roof>14)roof+=(b->x&4) || b->h>24?4.1f:1.11f;
        lift=fmaxf(lift,air_city_lift(x-b->x,z-b->z,b->w,b->d,roof));
    }
    // Altitude still increases across the whole stick range, even above
    // the tallest aerial. High flight passes the lower towers level.
    return fmaxf(0,lift-.87f*(m->y-SKY_FLOOR));
}

static void air_city_tower(const CityLot *b,float x,float z,bool near) {
    float w=b->w,d=b->d,top=1+b->h,y=.84f;
    int style=b->style;
    Color trim=city_trim[style],stone=(style&1)?0xf7e3d4:0xe3eef0;
    if(b->h>15) {
        float sill=style==2?7.15f:9.4f;
        city_windows((style+1)&3,x,z,w,d,y,sill-y);
        box(x-.08f,sill,z-.08f,w+.16f,.32f,d+.16f,stone);
        y=sill+.32f;
        float setback=style&1?.26f:.53f;
        x+=setback;z+=setback;w-=2*setback;d-=2*setback;
    }
    city_windows(style,x,z,w,d,y,top-y-.44f);
    box(x-.08f,top-.44f,z-.08f,w+.16f,.44f,d+.16f,style==2?trim:stone);
    if(near)floor_rect(x+.32f,top+.022f,z+.32f,w-.64f,d-.64f,0xb0bbca);
    if(top<=14)return;
    box(x+w*.15f,top,z+d*.26f,w*.64f,1.11f,d*.52f,stone);
    floor_rect(x+w*.15f,top+1.14f,z+d*.26f,w*.64f,d*.52f,trim);
    if((b->x&4) || b->h>24) {
        float u=x+w*.65f,v=z+d*.52f;
        boat_wire(P(u,top+1,v),P(u,top+4.1f,v),.078f,0x485976);
        if(near)boat_wire(P(u,top+3.79f,v),P(u,top+4.1f,v),.152f,0xff5935);
    }
}
static void air_city_store(const CityLot *b,float x,float z,bool near) {
    float w=b->w,d=b->d,f=z+d,m=x+w*.5f;
    bool mail=b->style==CITY_MAIL,skate=b->style==CITY_SKATE;
    Color trim=city_trim[b->style];
    city_windows(4,x,z,w,d,.84f,3.46f);
    box(x-.1f,4.29f,z-.1f,w+.2f,.54f,d+.2f,trim);
    city_windows(mail?1:skate?2:0,x+.25f,z+.25f,w-.5f,d-.5f,4.82f,1.79f);
    box(x+.12f,6.61f,z+.12f,w-.24f,.36f,d-.24f,trim);
    box(x+1.32f,6.97f,z+1,w-2.64f,.48f,d-2.05f,0xffeed8);
    if(b->style==CITY_CENTER) {
        float u=m+3.85f,v=f+.24f;
        if(near)city_beacon(u,9.2f,v);
        else {
            boat_wire(P(u,1,v),P(u,9,v),.21f,SB_CRIMSON);
            for(int i=0;i<8;i++) {
                int j=(i+1)&7;
                Pt a=P(u+dx[i],9.2f,v+dz[i]),c=P(u+dx[j],9.2f,v+dz[j]);
                tri(a,c,P(u,10.2f,v),i<4?0xf74035:0xbc2b32);
                tri(a,c,P(u,8.2f,v),i<4?SB_IVORY:SB_SHADE);
            }
        }
    }
    if(eye_z<f)return;
    city_facing(5+b->style-CITY_CENTER,m-2.41f,f+.22f,m+2.41f,f+.22f,4.61f,6.32f,64,32,0xffffff,0xe1f7ff);
    wall(m-1.32f,1,f+.14f,2.64f,2.97f,SB_IRON);
    int n=(mail||skate)&&near?9:1;
    for(int i=0;i<n;i++) {
        float l=m-2.88f+5.76f*i/n,r=l+5.76f/n;
        Color c=i&1?0xffedb5:trim;
        gradient(P(l,4.7f,f),P(r,4.7f,f),P(r,4.1f,f+1.26f),P(l,4.1f,f+1.26f),c,shade(c,216));
    }
    if(near && mail)city_letter(m,6.95f,f+.21f);
    if(near && skate)city_deck(m,6.96f,f+.19f);
}

static void air_planter(float x,float z,unsigned n,bool quay) {
    float dist=(eye_x-x)*(eye_x-x)+(eye_z-z)*(eye_z-z);
    if(dist<24*24) {
        // The easternmost palm straddles the last sloped row before the
        // seawall. Recess its footing slightly behind the concrete face.
        if(quay)box(x-.98f,.10f,z-.98f,1.96f,.915f,1.96f,0x98a8b1);
        box(x-1,1,z-1,2,.36f,2,0xe8e7da);
        floor_rect(x-.83f,1.39f,z-.83f,1.66f,1.66f,0x659843);
        air_palm(x,1.42f,z,n);
        return;
    }
    // Four wide fronds retain the crown from overhead. Keep the same
    // trunk tip and leaf angles when crossing into the nearer pass.
    float h=4.53f+(n&15)*.109f;
    float u=x+.16f*((int)(n>>4&7)-3),v=z+.12f*((int)(n>>5&7)-3);
    boat_wire(P(x,1,z),P(u,h,v),.174f,0xa78350);
    for(int j=0;j<8;j+=2) {
        int i=(j+n)&7;
        float a=dx[i],b=dz[i];
        Pt p=P(u+a*2.76f,h-.74f,v+b*2.76f);
        tex(12,(i&1)*32,0,32,32,P(u-b*.74f,h,v+a*.74f),P(u+b*.74f,h,v-a*.74f),
            P(p.x+b*.75f,p.y,p.z-a*.75f),P(p.x-b*.75f,p.y,p.z+a*.75f),0xe6ffb8,0x8ebe7a);
    }
}

// The exposed upper blades, open wheel faces and central axle identify
// the paddle steamer even in a steep bank above the stern.
static void air_boat_wheel(float x,float z,bool near) {
    float v=z+(eye_z>z?4.19f:-4.19f);
    for(int i=0;i<8;i++) {
        int j=(i+1)&7;
        if(dz[i]<-.46f && dz[j]<-.46f)continue;
        float a=x+2.46f*dx[i],b=.81f+2.46f*dz[i];
        float c=x+2.46f*dx[j],e=.81f+2.46f*dz[j];
        gradient(P(a,b,z-4.16f),P(a,b,z+4.16f),P(c,e,z+4.16f),P(c,e,z-4.16f),0xf44545,SB_WINE);
        if(near) {
            boat_wire(P(a,b,z-4.15f),P(a,b,z+4.15f),.13f,SB_CRIMSON);
            boat_wire(P(x,.81f,v),P(a,b,v),.126f,SB_CRIMSON);
        }
        boat_wire(P(a,b,v),P(c,e,v),.22f,0xef3538);
    }
    boat_wire(P(x,.81f,v),P(x-3.75f,4.11f,v),.15f,SB_IRON);
    box(x-.32f,.49f,v-.19f,.64f,.64f,.38f,SB_BRASS);
}
static void air_showboat(float x,float z) {
    if(!air_visible(x+175,5.6f,z+95,20,93))return;
    float sx=eye_x-x-175,sz=eye_z-z-96;
    bool near=sx*sx+sz*sz<58*58;
    floor_rect(x+174,1.041f,z+86,4,4.1f,0xe2a267);
    for(int j=0;j<2;j++) {
        float p=x+174+j*4;
        boat_face(p,z+86,p,z+90,1.042f,.52f,SB_OAK,SB_WINE);
        boat_wire(P(p,1.91f,z+86),P(p,1.91f,z+90),.084f,SB_CRIMSON);
        if(near)for(int i=0;i<3;i++)boat_wire(P(p,1,z+86+2*i),P(p,1.94f,z+86+2*i),.083f,SB_IRON);
    }
    for(int i=0;i<15;i++) {
        float a=x+boat_waterline[i][0],b=z+boat_waterline[i][1];
        float c=x+boat_waterline[i+1][0],e=z+boat_waterline[i+1][1];
        tri(P(x+174,1.035f,z+96),P(a,1.035f,b),P(c,1.035f,e),0xe2a267);
        if((e-b)*(eye_x-a)<(c-a)*(eye_z-b))continue;
        boat_face(a,b,c,e,1.035f,-.38f,SB_IVORY,0x829cbe);
        if(i!=4 && near) {
            boat_wire(P(a,1.91f,b),P(c,1.91f,e),.083f,SB_CRIMSON);
            int n=1+(int)((fabsf(a-c)+fabsf(b-e))*.28f);
            for(int j=0;j<n;j++) {
                float t=(float)j/n,p=a+t*(c-a),q=b+t*(e-b);
                boat_wire(P(p,1,q),P(p,1.91f,q),.064f,SB_WINE);
            }
        }
    }
    air_boat_wheel(x+189.12f,z+96,near);
    // Twelve bays of windows sit behind both balcony fascias.
    float back=eye_z<z+97.44f?z+94.32f:z+100.56f;
    float side=eye_x<x+174?x+161.56f:x+186.66f;
    city_facing(0,x+161.56f,back,x+186.66f,back,1.03f,7.05f,192,32,0xffffff,0xd8ecf7);
    city_facing(0,side,z+94.32f,side,z+100.56f,1.03f,7.05f,48,32,0xe4eefc,0x9db9cb);
    if(eye_z<z+94.3f) {
        wall(x+174.41f,1.05f,z+94.1f,3.18f,2.89f,SB_WINE);
        wall(x+174,3.16f,z+93.61f,4,.77f,SB_BRASS);
        floor_rect(x+174.65f,1.063f,z+92,2.7f,2.2f,SB_CRIMSON);
        if(near)for(int j=0;j<2;j++) {
            float a=x+164+20*j;
            boat_wire(P(a,1.91f,z+90),P(a,1.91f,z+94),.081f,SB_CRIMSON);
            boat_wire(P(a,1,z+94),P(a,1.91f,z+94),.066f,SB_WINE);
            float p=x+174.27f+3.46f*j;
            boat_wire(P(p,1,z+94),P(p,3.2f,z+94),.154f,SB_IVORY);
        }
    }
    for(int i=0;i<16;i++) {
        float a=x+boat_rim[i][0],b=z+boat_rim[i][1];
        float c=x+boat_rim[i+1][0],e=z+boat_rim[i+1][1];
        tri(P(x+174,7.29f,z+97.3f),P(a,7.29f,b),P(c,7.29f,e),0xffecd0);
        if((e-b)*(eye_x-a)<(c-a)*(eye_z-b))continue;
        boat_face(a,b,c,e,7.29f,6.96f,SB_IVORY,SB_SHADE);
        boat_face(a,b,c,e,4.32f,3.99f,SB_IVORY,SB_WINE);
        if(!near)continue;
        boat_wire(P(a,8.2f,b),P(c,8.2f,e),.085f,SB_IRON);
        boat_wire(P(a,5.23f,b),P(c,5.23f,e),.085f,SB_CRIMSON);
        int n=1+(int)((fabsf(a-c)+fabsf(b-e))*.32f);
        for(int j=0;j<n;j++) {
            float t=(float)j/n,p=a+t*(c-a),q=b+t*(e-b);
            boat_wire(P(p,4.26f,q),P(p,8.2f,q),.07f,SB_SHADE);
        }
    }
    city_windows(4,x+165.58f,z+95.39f,4.61f,4.02f,7.27f,2.46f);
    box(x+165.35f,9.69f,z+95.21f,5.04f,.35f,4.39f,SB_CRIMSON);
    for(int j=0;j<2;j++) {
        float p=x+163.97f,q=z+93.96f+6.79f*j;
        boat_wire(P(p,7.27f,q),P(p,11.66f,q),.42f,SB_IRON);
        boat_wire(P(p,11.55f,q),P(p,12.37f,q),.57f,SB_WINE);
        float a=x+177.1f+8.12f*j,c=x+181.16f;
        gradient(P(a,8.77f,z+95.18f),P(a,8.77f,z+99.66f),
                 P(c,9.28f,z+99.66f),P(c,9.28f,z+95.18f),SB_SHADE,SB_IVORY);
        boat_wire(P(a,7.27f,z+95.18f),P(a,8.77f,z+95.18f),.076f,SB_SHADE);
        boat_wire(P(a,7.27f,z+99.66f),P(a,8.77f,z+99.66f),.076f,SB_SHADE);
    }
    if(near) {
        if(eye_z>z+100.56f) {
            boat_wire(P(x+165.4f,1,z+101.9f),P(x+170.4f,4.32f,z+101.9f),.19f,SB_IRON);
            boat_wire(P(x+170.4f,4.32f,z+101.9f),P(x+165.4f,7.29f,z+101.9f),.19f,SB_IRON);
        }
        boat_wire(P(x+163.97f,11.28f,z+93.96f),P(x+163.97f,11.28f,z+100.75f),.067f,SB_IRON);
        box(x+171.42f,7.28f,z+96.16f,2.58f,.29f,2.36f,SB_SHADE);
        floor_rect(x+171.6f,7.58f,z+96.34f,2.22f,2,SB_GLASS);
        boat_flag(x+180.23f,z+94.4f,10.34f);
        boat_flag(x+184.22f,z+100.36f,10.71f);
    }
}
static void air_kinnow(const Mount *m) {
    Opening o=sky_offset(KINNOW);
    float x=origin_x+o.x-m->x,z=origin_z+o.z-m->z;
    if(!air_visible(x+142,12,z+56,73,94))return;
    for(unsigned i=0;i<AIR_CITY_TOTAL;i++) {
        const CityLot *b=air_city_lot(i);
        float u=x+b->x+b->w*.5f,v=z+b->z+b->d*.5f;
        if(!air_visible(u,2.75f+.5f*b->h,v,6+.5f*b->h,93))continue;
        bool near=(eye_x-u)*(eye_x-u)+(eye_z-v)*(eye_z-v)<38*38;
        if(b->style>=CITY_CENTER)air_city_store(b,x+b->x,z+b->z,near);
        else air_city_tower(b,x+b->x,z+b->z,near);
    }
    for(unsigned i=0;i<sizeof(city_palms)/sizeof(*city_palms);i++) {
        int px=city_palms[i][0],pz=city_palms[i][1];
        float u=x+px,v=z+pz;
        if(!air_visible(u,3.7f,v,3.7f,74))continue;
        air_planter(u,v,(px*37^pz*51)&255,px==189 && pz==81);
    }
    if(air_visible(x+191,4,z+46,6,88)) {
        for(int i=0;i<2;i++)box(x+190,1,z+42+i*6,3,4.42f,2,0xe5dfc7);
        box(x+189.57f,5.35f,z+41.62f,3.9f,1.31f,8.76f,0x398879);
        if(eye_x<x+190)
            city_facing(9,x+189.52f,z+43.69f,x+189.52f,z+48.31f,4.72f,6.1f,64,32,0xfffff5,0xffebc7);
    }
    if(air_visible(x+170,.5f,z+88,26,93)) {
        boat_face(x+150,z+104,x+150,z+86,1,-.36f,0xc6cdd1,0x486781);
        boat_face(x+150,z+86,x+190,z+86,1,-.36f,0xc6cdd1,0x486781);
        boat_face(x+190,z+86,x+190,z+74,1,-.36f,0xc6cdd1,0x486781);
    }
    air_showboat(x,z);
}
#pragma GCC pop_options
