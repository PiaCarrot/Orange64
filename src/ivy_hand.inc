// Two tapered shapes in the local frame of Ivy's palm. The thumb
// sits in front of the white shell. The fingers extend on release and
// close on the catch without changing the bind pose of the field model.
static void cradle(const Mat *hand,float open) {
    T3DVertPacked *v=scene_actor_vertices(24);
    // Across the palm, up and towards the thumb, in thousandths of
    // a model unit, then half-width and half-depth for each knuckle.
    static const int8_t knuckles[2][3][5]={
        {{39,-6,4,28,46},{73,16,5,24,38},{83,49,3,15,28}},
        {{-14,0,53,26,24},{-4,26,74,24,20},{13,51,82,16,14}}
    };
    static const uint32_t colors[]={0xffdbc6,0xffd4bd,0xe1a186,0xf2b298};
    for(int group=0;group<2;group++)for(int i=0;i<3;i++) {
        const int8_t *row=knuckles[group][i];
        float extend=.5f*i*open;
        for(int j=0;j<4;j++) {
            int index=group*12+i*4+j;
            int16_t *pos=t3d_vertbuffer_get_pos(v,index);
            float a=row[0]+(j==0?-row[3]:j==2?row[3]:0)+(group?-21:24)*extend;
            float b=row[1]-extend*(group?39:50);
            float c=row[2]+(j==1?row[4]:j==3?-row[4]:0);
            float x=.290f+.001f*(.044f*a+.731f*b-.682f*c);
            float y=.801f+.001f*(-.951f*a+.221f*b+.195f*c);
            float z=.065f+.001f*(.304f*a+.648f*b+.704f*c);
            for(int k=0;k<3;k++)
                pos[k]=transform(hand->m[k],2048*x,2048*y,2048*z);
            *t3d_vertbuffer_get_color(v,index)=(colors[j]<<8)|255;
        }
    }
    light_solid();
    t3d_state_set_drawflags(T3D_FLAG_SHADED|T3D_FLAG_DEPTH|T3D_FLAG_NO_LIGHT);
    data_cache_hit_writeback(v,24*16);
    t3d_vert_load(v,0,24);
    for(int base=0;base<24;base+=12) {
        for(int ring=base;ring<base+8;ring+=4)for(int j=0;j<4;j++) {
            int k=ring+j,next=ring+((j+1)&3);
            t3d_tri_draw(k,next,k+4);
            t3d_tri_draw(next,k+4,next+4);
        }
        t3d_tri_draw(base+8,base+9,base+10);
        t3d_tri_draw(base+8,base+10,base+11);
    }
    t3d_tri_sync();
}
