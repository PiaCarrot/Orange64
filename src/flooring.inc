// Floors use room coordinates for a continuous material at odd cuts.
enum { PLANK_FLOOR=-1, CURIO_SOLD=-2 };
typedef struct {
    int left,back,right,front;
} RoomEdges;

static inline Color floor_light(RoomEdges e,int x,int z,Color paint) {
    int dx=x-e.left<e.right-x?x-e.left:e.right-x;
    int dz=z-e.back;
    int gain=256-(dx<=0?44:dx==1?10:0)-(dz<=0?57:dz==1?19:0);
    if(z==e.front)gain-=13;
    return shade(paint,gain);
}

static void paving(RoomEdges e,int mat,int x0,int z0,int x1,int z1,Color paint) {
    int page=ASH_BOARDS;
    if(mat!=PLANK_FLOOR) {
        // The lab has two finishes visible together. Upload each crop
        // on its own so the filter wraps in the same material.
        int slot=mat==IT_POOL_FLOOR;
        floor_cut[slot]=indoor_tex[mat];
        page=FLOOR_BASE+slot;
    }
    bool stagger=mat==PLANK_FLOOR || mat==IT_GL_STONE;
    // Cut geometry for visibility and wall light independently of the
    // texture period. Partial courses use the same units as full ones.
    for(int j=z0;j<z1;) {
        int h=2-((j-e.back)&1);
        if(j+h>z1)h=z1-j;
        int shift=stagger?((j-e.back)/2&1):0;
        float b=room_z(j-.5f),f=room_z(j+h-.5f);
        for(int i=x0;i<x1;) {
            int w=x1-i<3?x1-i:3;
            if(room_visible(i+(w-1)*.5f,j+(h-1)*.5f,0,2.38f)) {
                int s=(i-e.left+shift)*512-16,r=s+w*512;
                int top=(j-e.back)*512-16,bot=top+h*512;
                float l=room_x(i-.5f),q=room_x(i+w-.5f);
                T3DVertPacked *p=next_quad(page);
                put_corner(p,0,P(q,0,b),floor_light(e,i+w,j,paint),r,top);
                put_corner(p,1,P(q,0,f),floor_light(e,i+w,j+h,paint),r,bot);
                put_corner(p,2,P(l,0,b),floor_light(e,i,j,paint),s,top);
                put_corner(p,3,P(l,0,f),floor_light(e,i,j+h,paint),s,bot);
            }
            i+=w;
        }
        j+=h;
    }
}

// A solid front lip closes the gap where the floor meets the fascia.
static void floor_edge(int x,int z,int cells,Color tint) {
    float l=room_x(x-.5f),r=room_x(x+cells-.5f),v=room_z(z-.5f);
    float f=v+.052f;
    Color lip=color_mix(tint,0xffe2ae,87);
    gradient(P(l,0,v),P(r,0,v),P(r,-.052f,f),P(l,-.052f,f),lip,tint);
    gradient(P(l,-.052f,f),P(r,-.052f,f),P(r,-.143f,f),P(l,-.143f,f),
             tint,shade(tint,184));
    gradient(P(l,-.143f,f),P(r,-.143f,f),P(r,-.388f,v),P(l,-.388f,v),
             shade(tint,125),shade(tint,65));
}

// Three rows of planks in the kitchen and stair bays meet the continuous
// floor to the south. The upstairs stairwell opens north of row one.
static void house_boards(int room,int width,int depth) {
    bool kitchen=room==ROOM_HOME_1F || room==ROOM_IVY_HOUSE;
    RoomEdges area={0,1,width,depth};
    Color tint=room==ROOM_HOME_2F?0xfff2dc:room==ROOM_NEIGHBOR?0xf4ecea:0xffebd3;
    if(kitchen) {
        paving(area,IT_TILE_FLOOR,0,1,3,4,0xfff9f0);
        paving(area,PLANK_FLOOR,3,1,room==ROOM_HOME_1F?width-2:width,4,tint);
        // Brass and dark oak divider at the change in material.
        cuboid(1,3.502f,0,3,.084f,.022f,0x754331);
        cuboid(1,3.502f,.022f,3,.029f,.009f,0xe5ae62);
    }
    paving(area,PLANK_FLOOR,0,kitchen?4:1,width,depth,tint);
}

// A proper 2:1 mat has only two bound edges. Turn pairs in adjoining
// bays to break the grid. Keep the timber entrance flush, with just one
// raised threshold between the mats and the adjoining wood.
static void tatami_floor(RoomEdges e,bool warm) {
    int hall=e.front-2;
    paving(e,PLANK_FLOOR,e.left,hall,e.right,e.front,0xe9c7b7);
    Color dye=warm?0xffeddb:0xf7f7ed;
    for(int z=e.back;z<hall;z+=2)for(int x=e.left;x<e.right;x+=2) {
        if(!room_visible(x+.5f,z+.5f,0,1.9f))continue;
        bool turn=((x^z)&2)!=0;
        for(int i=0;i<2;i++) {
            int a=x+(turn?i:0),b=z+(turn?0:i);
            float l=room_x(a-.5f),r=room_x(a+(turn?.5f:1.5f));
            float n=room_z(b-.5f),s=room_z(b+(turn?1.5f:.5f));
            Color high=floor_light(e,a,b,dye),low=floor_light(e,a+(turn?1:2),b+(turn?2:1),dye);
            if(turn)room_surface(IT_IS_TATAMI_SMALL,P(r,0,n),P(r,0,s),P(l,0,s),P(l,0,n),low,high);
            else room_surface(IT_IS_TATAMI_SMALL,P(l,0,n),P(r,0,n),P(r,0,s),P(l,0,s),high,low);
        }
    }
    cuboid(3.5f,hall-.5f,0,8,.104f,.062f,0x985128);
    cuboid(3.5f,hall-.48f,.061f,8,.045f,.016f,0xeba75d);
}

// A bound wool carpet is fitted between courses of exposed hardwood.
// Draw the boards up to the binding to keep the feet and contact
// shadows on a single depth plane, even under a low dialogue camera.
static void cottage_floor(RoomEdges e,Color binding) {
    int l=e.left,b=e.back,r=e.right,f=e.front;
    Color boards=0xf1dfcd;
    paving(e,PLANK_FLOOR,l,b,r,b+1,boards);
    paving(e,PLANK_FLOOR,l,f-1,r,f,boards);
    paving(e,PLANK_FLOOR,l,b+1,l+1,f-1,boards);
    paving(e,PLANK_FLOOR,r-1,b+1,r,f-1,boards);
    paving(e,IT_IS_PINK_WEAVE,l+1,b+1,r-1,f-1,0xfff7f4);
    float center=(l+r-1)*.5f,middle=(b+f-1)*.5f;
    for(int i=-1;i<=1;i+=2) {
        float x=center+i*(r-l-2)*.5f,z=middle+i*(f-b-2)*.5f;
        cuboid(center,z,0,r-l-1.92f,.083f,.018f,binding);
        cuboid(x,middle,0,.084f,f-b-2.084f,.018f,binding);
        cuboid(center,z-i*.119f,0,r-l-2.19f,.046f,.015f,0xe1a874);
        cuboid(x-i*.119f,middle,0,.047f,f-b-2.29f,.015f,0xe1a874);
    }
}

static int room_finish(int room,int tile) {
    switch(tile) {
    case IT_IS_CLINIC_TILE:return room==ROOM_POKECENTER_2F?CENTER_UPPER:CENTER_LOBBY;
    case IT_IS_MARKET_TILE:return room==ROOM_KINNOW_MART?CITY_MART_FLOOR:MART_FLOOR;
    case IT_IS_DUST:return WEATHERED_WOOD;
    case IT_IS_BARN_TILE:return BARN_EARTH;
    case IT_GL_SPECKLE:return CURIO_WOOL;
    case CURIO_SOLD:return CURIO_CLEAN;
    default:return -1;
    }
}

static void island_floor(int room,int tile,int x,int z,int w,int d,Color trim) {
    RoomEdges e={x,z,x+w,z+d};
    int finish=room_finish(room,tile);
    if(finish>=0) {
        painted_floor(finish,room_x(x-.5f),room_z(z-.5f),w*CELL,d*CELL,0xffffff);
    } else if(tile==IT_IS_TATAMI || tile==IT_IS_TATAMI_SMALL) {
        tatami_floor(e,tile==IT_IS_TATAMI_SMALL);
    } else if(tile==IT_IS_PINK_WEAVE) {
        cottage_floor(e,room==ROOM_TANGELO_WEST_HOUSE || room==ROOM_SUNBURST_HOUSE?
                         0x658273:0xae5654);
    } else {
        Color tint=0xffffff;
        if(tile==IT_IS_PARQUET || tile==IT_IS_DECK) {
            tint=room==ROOM_KINNOW_MAIL?0xfff4ea:room==ROOM_KINNOW_SKATE?0xfce2cb:0xe3cbbe;
            tile=PLANK_FLOOR;
        }
        paving(e,tile,x,z,x+w,z+d,tint);
    }
    floor_edge(x,e.front,w,trim);
}

// A woven mat needs a shadow along the underside, especially under a
// low dialogue camera. Keep its top below the actor's projection shadow.
static void bound_mat(int mat,float x,float z,float height,float w,float d,Color tint) {
    float l=room_x(x-w*.5f),r=room_x(x+w*.5f),f=room_z(z+d*.5f),b=room_z(z-d*.5f);
    float u=eye_x<l?l:r;
    Color piping=mat==IT_IS_SKY_RUG || mat==IT_WOVEN_RUG?0x285267:0x82333a;
    gradient(P(l,height,f),P(r,height,f),P(r,0,f+.032f),P(l,0,f+.032f),piping,shade(piping,148));
    if(eye_x<l || eye_x>r) {
        float side=u+(u==l?-.032f:.032f);
        gradient(P(u,height,b),P(u,height,f),P(side,0,f+.032f),P(side,0,b),piping,shade(piping,156));
    }
    top_tile(mat,x,z,height,w,d,tint);
}
