// Behind the sill, the same sea as the field. The four rays through the
// opening bound one trapezoid. Its UVs stay in world space as the eye
// moves past the frame. The extra distance gives the hills parallax.
static bool outside_daylight;

static void bay_water(float l,float r,float z,float y,float h,int panes) {
    if(!in_view((l+r)*.5f,y+.5f*h,z,(r-l+h)*.55f))return;
    float depth=z-eye_z;
    if(fabsf(depth)<.115f)return;
    float reach=2.94f;
    float far_z=eye_z+reach*depth;
    float left=eye_x+(l-eye_x)*reach,right=eye_x+(r-eye_x)*reach;
    float span=right-left;
    float horizon=fminf(y+h,fmaxf(y+.163f*h,eye_y+(y-eye_y)/reach));
    float sea_y=eye_y+(horizon-eye_y)*reach;
    float top=eye_y+(y+h-eye_y)*reach;
    if(horizon<y+h) {
        // Upper sky and distant islands end exactly at the offshore edge.
        gradient(P(left,top,far_z),P(right,top,far_z),P(right,sea_y,far_z),
                 P(left,sea_y,far_z),light.sky,light.horizon);
        float dz=depth>0?-.053f:.053f;
        float peak=fminf(top-sea_y,h*.57f);
        int n=panes+1;
        for(int i=0;i<n;i++) {
            float u=left+span*i/n,v=u+span/n,point=u+(v-u)*(.37f+.12f*(i%3));
            float ridge=sea_y+peak*(.46f+.113f*((i*7+4)%5));
            float shoulder=u+.68f*(point-u);
            float spur=point+.53f*(v-point);
            Pt a=P(u,sea_y,far_z+dz),b=P(shoulder,sea_y+.68f*(ridge-sea_y),far_z+dz);
            Pt c=P(point,ridge,far_z+dz),d=P(spur,sea_y+.41f*(ridge-sea_y),far_z+dz);
            Pt e=P(v,sea_y,far_z+dz);
            Pt base=P(point-.086f,sea_y,far_z+dz);
            quad(a,b,c,base,light.ridge);
            quad(base,c,d,e,light.ridge_shade);
        }
    }
    submit();
    full_daylight=outside_daylight;
    bind_ocean();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_TEXTURED|T3D_FLAG_NO_LIGHT);
    // Reduce the scale of the sea units by half. Rebase the texture
    // coordinates in whole repeats so even oblique views fit Q10.5.
    int s0=(int)floorf((left-origin_x)*.25f)*64;
    int t0=(int)floorf((z-origin_z)*14/32)*32;
    int near_t=(int)(((z-origin_z)*14-t0)*32);
    int far_t=(int)(((far_z-origin_z)*14-t0)*32);
    int far_l=(int)(((left-origin_x)*16-s0)*32),far_r=far_l+(int)(span*512);
    int near_l=(int)(((l-origin_x)*16-s0)*32),near_r=near_l+(int)((r-l)*512);
    uv_point(P(right,sea_y,far_z),far_r,far_t,0x62c9ed);
    uv_point(P(r,y,z),near_r,near_t,0x8cf5fb);
    uv_point(P(left,sea_y,far_z),far_l,far_t,0x62c9ed);
    uv_point(P(l,y,z),near_l,near_t,0x8cf5fb);
    submit();
    atlas_end();
    full_daylight=true;
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
}

// Cut out the real aperture instead of putting a painted pane on a wall.
static void window_wall(float x,float z,float w,float d,float height,
                        float window_x,float width,float y,float h,Color color) {
    float a=x-w*.5f,b=x+w*.5f,l=window_x-width*.5f,r=window_x+width*.5f;
    if(l>a)cuboid((a+l)*.5f,z,0,l-a,d,height,color);
    if(b>r)cuboid((r+b)*.5f,z,0,b-r,d,height,color);
    if(y>0)cuboid(window_x,z,0,width,d,y,color);
    if(y+h<height)cuboid(window_x,z,y+h,width,d,height-y-h,color);
}

static void vista_frame(float x,float z,float y,float w,float h,int panes) {
    float u=room_x(x-w*.5f),v=room_z(z),span=w*CELL;
    float dir=eye_z>v?1:-1;
    Color frame=panes>2?0x58748e:0x774028;
    Color trim=panes>2?0xc5d7e2:0xe0a35b;
    v+=.038f*dir;
    for(int i=0;i<=panes;i++) {
        float a=u+span*i/panes;
        wall(a-.047f,y,v,.094f,h,frame);
        wall(a-.029f,y,v+dir*.012f,.031f,h,trim);
    }
    cuboid(x,z+dir*.034f,y-.055f,w+.103f,.167f,.117f,trim);
    cuboid(x,z+dir*.020f,y+h-.047f,w+.059f,.132f,.087f,frame);
}

static void vista(float x,float z,float y,float w,float h,int panes) {
    bay_water(room_x(x-w*.5f),room_x(x+w*.5f),room_z(z),y,h,panes);
    vista_frame(x,z,y,w,h,panes);
}
